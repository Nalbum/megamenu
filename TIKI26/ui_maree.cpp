// ============================================================================
//  CALCUL DE MAREE (v70) — page INFOS A BORD — implementation.
//  v73c : decoupage MECANIQUE de interface.cpp (aucune ligne modifiee, seule
//  l'affectation au fichier change ; les globales restent dans interface.cpp).
// ============================================================================
#include <Arduino.h>
#include "interface.h"
#include "capteurs.h"


// ===========================================================================
//  SECTION CALCUL DE MAREE (v70) — page INFOS A BORD.
//  Methode des DOUZIEMES : l'utilisateur saisit 4 cases (heure + hauteur de
//  la PM/BM de reference, heure + hauteur de la maree opposee). Le tableau
//  des 12 intervalles se remplit tout seul : heure, hauteur, douzieme courant
//  et vitesse estimee du courant (regle des sixiemes : courant max ~ marnage/3).
//  La saisie vit dans le bloc memoire (EEPROM globale, tampon tournant) :
//  elle survit au redemarrage sans user la memoire.
// ===========================================================================
void ouvrirMaree() {
  modeEcran = EM_MAREE;
  mareeChamp = 0;
  mareeEdition = false;
}

void effacerMareeDepuisMenu() {
  effacerMaree();                    // bloc memoire : EEPROM remise a zero
  if (modeEcran == EM_MAREE) { mareeEdition = false; dessinerMaree(); }
}

// Les 4 cases de saisie, en grille 2 x 2 sous la barre d'entete.
void dessinerChampMaree(byte c) {
  if (c > 3) return;
  const int XM[2] = {4, 123};
  int x = XM[c & 1], y = (c < 2) ? 38 : 64;
  bool sel = (c == mareeChamp), edit = sel && mareeEdition;
  uint16_t bg = edit ? C_ORANGE_FIXE : (sel ? C_SELECT : C_PANNEAU);
  tft.fillRoundRect(x, y, 113, 22, 4, bg);
  tft.drawRoundRect(x, y, 113, 22, 4, edit ? C_ROUGE : (sel ? C_JAUNE : C_LIGNE));
  tft.setTextSize(1);
  char vs[8];
  if (c == 0) {                        // Heure PM/BM de reference
    tft.setTextColor(edit ? 0x0000 : (sel ? C_SEL_TXT : C_BLANC), bg);
    tft.setCursor(x + 7, y + 7);
    tft.print(F("REF"));
    snprintf(vs, sizeof(vs), "%02u:%02u", (unsigned)maree.hRef, (unsigned)maree.mRef);
    tft.setCursor(x + 63, y + 7);
    tft.print(vs);
  } else if (c == 1) {                 // Hauteur de reference
    tft.setTextColor(edit ? 0x0000 : (sel ? C_SEL_TXT : C_BLANC), bg);
    tft.setCursor(x + 7, y + 7);
    tft.print(F("HAUT"));
    dtostrf(maree.hRef10 / 10.0f, 1, 1, vs);
    tft.setCursor(x + 55, y + 7);
    tft.print(vs); tft.print(F(" m"));
  } else if (c == 2) {                 // Heure de la maree opposee
    tft.setTextColor(edit ? 0x0000 : (sel ? C_SEL_TXT : C_BLANC), bg);
    tft.setCursor(x + 7, y + 7);
    tft.print(F("OPP"));
    snprintf(vs, sizeof(vs), "%02u:%02u", (unsigned)maree.hOpp, (unsigned)maree.mOpp);
    tft.setCursor(x + 63, y + 7);
    tft.print(vs);
  } else {                             // Hauteur opposee
    tft.setTextColor(edit ? 0x0000 : (sel ? C_SEL_TXT : C_BLANC), bg);
    tft.setCursor(x + 7, y + 7);
    tft.print(F("HAUT"));
    dtostrf(maree.hOpp10 / 10.0f, 1, 1, vs);
    tft.setCursor(x + 55, y + 7);
    tft.print(vs); tft.print(F(" m"));
  }
}

// Le tableau des 12 intervalles : hauteur, douzieme du moment, courant.
void dessinerTableMaree() {
  tft.fillRect(0, 90, 240, 146, C_NUIT);
  tft.setTextSize(1);
  tft.setTextColor(C_MENTHE, C_NUIT);
  tft.setCursor(8, 91);
  tft.print(F("TABLEAU (DOUZIEMES + COURANT)"));
  tft.drawFastHLine(6, 100, 228, C_LIGNE);

  bool saisieOK = (maree.hRef10 > 0 || maree.hOpp10 > 0);
  if (!saisieOK) {
    tft.setTextColor(C_GRIS, C_NUIT);
    tft.setCursor(26, 118);
    tft.print(F("REMPLISSEZ LES 4 CASES :"));
    tft.setCursor(26, 132);
    tft.print(F("heure + hauteur des 2 marees"));
    return;
  }

  int tRef = (int)maree.hRef * 60 + maree.mRef;
  int tOpp = (int)maree.hOpp * 60 + maree.mOpp;
  int T = tOpp - tRef;
  if (T <= 0) T += 1440;               // Maree opposee le lendemain
  if (T < 60) T = 360;                 // Garde-fou (saisie incoherente)
  bool montante = maree.hOpp10 > maree.hRef10;
  float marn = (maree.hOpp10 > maree.hRef10)
             ? (maree.hOpp10 - maree.hRef10) / 10.0f
             : (maree.hRef10 - maree.hOpp10) / 10.0f;
  float vmax = marn / 3.0f;            // Regle des sixiemes : courant max ~ m/3
  // Cumul des douziemes a la fin de chaque intervalle (demi-heures etalees),
  // stocke en DIXIEMES de douzieme (FLASH) ; idem pour le rythme.
  static const int8_t CUM10[12] PROGMEM = {5,15,30,45,55,60,65,75,90,105,115,120};
  static const int8_t TAUX10[12] PROGMEM = {5,10,15,15,10,5,5,10,15,15,10,5};
  char l[30], hs[8], vs[8], ds[8], ks[8];
  for (byte i = 0; i < 12; i++) {
    int y = 102 + i * 11;
    // Heure de fin de l'intervalle i (repartie sur la vraie duree T)
    int t = (tRef + (int)((long)T * (i + 1) / 12)) % 1440;
    snprintf(hs, sizeof(hs), "%02d:%02d", t / 60, t % 60);
    // Hauteur : ref +/- marnage * cumul
    float cum = pgm_read_byte(&CUM10[i]) / 120.0f;
    float h = maree.hRef10 / 10.0f + (montante ? marn * cum : -marn * cum);
    if (h < 0) h = 0;
    dtostrf(h, 1, 2, vs);
    // Douzieme courant (rythme de l'intervalle)
    float tx = pgm_read_byte(&TAUX10[i]) / 10.0f;
    if (tx == (float)(int)tx) snprintf(ds, sizeof(ds), "%d/12", (int)tx);
    else { dtostrf(tx, 1, 1, ds); strcat(ds, "/12"); }
    // Vitesse du courant a cet instant (etales aux PM/BM)
    float v = vmax * tx / 3.0f;
    dtostrf(v, 1, 1, ks);
    snprintf(l, sizeof(l), "%s  %sm %s %snd", hs, vs, ds, ks);
    bool enCours = (i == 0);           // 1er intervalle = depart de la maree
    tft.setTextColor(enCours ? C_JAUNE : C_BLANC, C_NUIT);
    tft.setCursor(8, y + 1);
    tft.print(l);
  }
}

void dessinerMaree() {
  appliquerTheme(themeActuel);
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_MAREE, dessinerIconeInfo, C_MENTHE);
  for (byte c = 0; c < 4; c++) dessinerChampMaree(c);
  dessinerTableMaree();
  dessinerAide(F("Clic: modifier | Tourner: case/valeur"));
}

// Reglage d'une case : heures par pas de 5 min, hauteurs par pas de 0,1 m.
void ajusterValeurMaree(byte c, int crans) {
  if (c == 0 || c == 2) {
    int total = (c == 0 ? (int)maree.hRef * 60 + maree.mRef
                        : (int)maree.hOpp * 60 + maree.mOpp);
    total = (total + crans * 5) % 1440;
    if (total < 0) total += 1440;
    if (c == 0) { maree.hRef = total / 60; maree.mRef = (total % 60) / 5 * 5; }
    else        { maree.hOpp = total / 60; maree.mOpp = (total % 60) / 5 * 5; }
  } else {
    int16_t &h10 = (c == 1) ? maree.hRef10 : maree.hOpp10;
    h10 = constrain((int)(h10 + crans), 0, 200);   // 0,0 a 20,0 m
  }
}
