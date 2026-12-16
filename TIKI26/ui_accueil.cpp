// ============================================================================
//  PAGE ACCUEIL + PICKER "AFFICH. ACCUEIL" — implementation.
//  v73c : decoupage MECANIQUE de interface.cpp (aucune ligne modifiee, seule
//  l'affectation au fichier change ; les globales restent dans interface.cpp).
// ============================================================================
#include <Arduino.h>
#include "interface.h"
#include "capteurs.h"


// ===========================================================================
//  SECTION PAGE ACCUEIL
// ===========================================================================
void dessinerBateau() {
  // v65 : plus d'heure, plus de date, plus de ligne graphique sous la barre :
  // la barre standard seule en tete, les 4 cartes agrandies occupent l'ecran.
  dessinerBandeau(T_PACCUEIL, dessinerIconeGauge, C_MENTHE);
}

void dessinerBarreSeuil(int x, int y, byte ins) {
  const int xb = x + 3, yb = y + 53, wb = 113, hb = 3;   // Ligne 3 (v67)
  float seuil = courant->seuilAlarme[ins] / 10.0f;
  float v = valeurInstrument(ins);
  bool seuilHaut = !(courant->seuilBasMasque & (1ULL << ins));
  bool surveille = (courant->alarmesMasque & (1ULL << ins)) != 0;
  bool posActif = (courant->seuilPosMasque & (1ULL << ins)) != 0;
  // v72h : rouge si alerte, BLEU si seuil positif atteint, orange si
  // surveillance sans depassement, bleu fonce sinon.
  uint16_t coul = enAlerte(ins) ? C_ROUGE
                : (seuilPosAtteint(ins) ? C_BLEU
                : (surveille ? C_ORANGE_FIXE : C_BLEU_BARRE));
  float ratio = 0.0f;
  if (seuil > 0.0f && v > 0.0f) {
    ratio = seuilHaut ? (v / seuil) : (seuil / v);
    ratio = constrain(ratio, 0.0f, 1.0f);
  }
  int remplie = (int)(ratio * wb + 0.5f);
  if (remplie < 1) remplie = 1;
  tft.fillRect(xb, yb, wb, hb, C_LIGNE);
  tft.fillRect(xb, yb, remplie, hb, coul);
  // v72h : marqueur BLEU du seuil positif (meme position que le seuil :
  // c'est le meme chiffre, pris dans le sens oppose).
  if (posActif) tft.fillRect(xb + wb - 2, yb - 1, 2, hb + 2, C_BLEU);
}

void dessinerEnteteCarte(int x, int y, byte ins) {
  bool surveille = (courant->alarmesMasque & (1ULL << ins)) != 0;
  char seuilTxt[14] = "";
  if (surveille) {
    char s[10], un[6];
    dtostrf(courant->seuilAlarme[ins] / 10.0f, 1, 1, s);
    lireUniteInstrument(ins, un, sizeof(un));
    snprintf(seuilTxt, sizeof(seuilTxt), "%s%s", s, un);
  }
  int wSeuil = strlen(seuilTxt) * 6;
  int wTitre = 113 - (wSeuil ? wSeuil + 4 : 0);   // v65 : carte 119 de large
  char nom[12];
  lireNomInstrument(ins, nom, sizeof(nom));
  tft.setTextSize(1);
  tft.fillRect(x + 3, y + 1, wTitre, 9, C_PANNEAU);
  tft.setTextColor(C_MENTHE, C_PANNEAU);
  tft.setCursor(x + 3, y + 2);
  int maxC = wTitre / 6;
  int lon = (int)strlen(nom);
  for (int c = 0; c < lon && c < maxC; c++) tft.print(nom[c]);
  if (wSeuil) {
    tft.setTextColor(C_ORANGE, C_PANNEAU);
    tft.setCursor(x + 116 - wSeuil, y + 2);
    tft.print(seuilTxt);
  }
}

void dessinerCarteFond(int x, int y, byte ins) {
  // v67 : carte 119 x 68 : les 2 x 2 cartes + cellules + indicateurs
  // remplissent TOUT l'ecran, bord a bord, sans bande perdue.
  tft.fillRoundRect(x, y, 119, 68, 7, C_PANNEAU);
  tft.drawRoundRect(x, y, 119, 68, 7, C_LIGNE);
  tft.fillRect(x + 3, y + 1, 113, 10, C_PANNEAU);   // L1 : nom + seuil
  dessinerEnteteCarte(x, y, ins);
  tft.fillRect(x + 3, y + 11, 113, 40, C_PANNEAU);  // L2 : grande valeur
  tft.fillRect(x + 3, y + 57, 113, 9, C_PANNEAU);   // L4 : moyennes
  dessinerBarreSeuil(x, y, ins);                    // L3 : barre de seuil
}

void majValeurCarte(byte slot, bool force) {
  static int anciennes[4] = {-32768, -32768, -32768, -32768};
  static uint16_t empreinteMoy[4] = {0, 0, 0, 0};
  int8_t ins = instrumentsAccueil[slot];
  if (ins < 0) return;
  float v = valeurInstrument((byte)ins);
  int scaled = (int)lround(v * (decimalesInstrument((byte)ins) ? 10.0f : 1.0f));
  // v72q : l'empreinte suit l'etat du seuil positif (couleur bleue)
  scaled = scaled * 4 + (enAlerte((byte)ins) ? 1 : 0) + (seuilPosAtteint((byte)ins) ? 2 : 0);
  char moy[20];
  construireMoyennesTxt((byte)ins, moy, sizeof(moy));
  uint16_t h = 0;
  for (const char* p = moy; *p; p++) h = h * 31 + (uint8_t)*p;
  h = (uint16_t)(h * 7 + tendanceInstrument((byte)ins));   // v74a : fleche incluse
  if (force || scaled != anciennes[slot] || h != empreinteMoy[slot]) {
    // v67 : cartes 119 x 68, collees aux bords (2 x 2)
    int x = (slot % 2 == 0) ? 0 : 121, y = (slot < 2) ? 38 : 110;
    tft.fillRect(x + 3, y + 11, 113, 40, C_PANNEAU);
    char nb[14], ul[8];
    dtostrf(v, 1, decimalesInstrument((byte)ins), nb);
    lireUniteLongInstrument((byte)ins, ul, sizeof(ul));
    tft.setTextSize(3);
    // v72q : rouge si seuil depasse, bleu si seuil positif depasse, sinon blanc
    tft.setTextColor(enAlerte((byte)ins) ? C_ROUGE
                     : (seuilPosAtteint((byte)ins) ? C_BLEU : C_BLANC), C_PANNEAU);
    tft.setCursor(x + 8, y + 19);
    tft.print(nb);
    tft.setTextSize(1);
    tft.setTextColor(C_GRIS, C_PANNEAU);
    tft.setCursor(tft.getCursorX() + 3, y + 35);
    tft.print(ul);
    // v74a : fleche de TENDANCE (variation sur 10 min) apres l'unite.
    // MENTHE = monte, ROSE = descend ; aucun lien avec les alarmes.
    int8_t tnd = tendanceInstrument((byte)ins);
    if (tnd) {
      int xa = tft.getCursorX() + 4;
      if (xa + 6 <= x + 110) {
        if (tnd > 0) tft.fillTriangle(xa, y + 42, xa + 5, y + 42, xa + 2, y + 37, C_MENTHE);
        else         tft.fillTriangle(xa, y + 37, xa + 5, y + 37, xa + 2, y + 42, C_ROSE);
      }
    }
    // Ligne 4 : MOYENNES en bas a droite, SOUS la barre de seuil
    tft.setTextSize(1);
    tft.setTextColor(C_BLEU, C_PANNEAU);
    int xm = x + 116 - (int)strlen(moy) * 6;
    if (xm < x + 4) xm = x + 4;
    tft.fillRect(x + 3, y + 57, 113, 9, C_PANNEAU);
    tft.setCursor(xm, y + 58);
    tft.print(moy);
    empreinteMoy[slot] = h;
    dessinerBarreSeuil(x, y, (byte)ins);
    anciennes[slot] = scaled;
  }
}

const uint16_t COULEURS_FEUX[4][3] PROGMEM = {
  {0xF800, 0xF800, 0xF800},
  {0xF800, 0xFFFF, 0x07E0},
  {0xFFFF, 0xFD20, 0xFFFF},
  {0xFFFF, 0x05FF, 0xFFFF}
};

void dessinerIndicateurs() {
  // v67 : 4 cases de 56 px sur toute la largeur (4..234), en bas d'ecran
  const int x0 = 4, y0 = 220, w = 56, h = 16;
  const uint16_t couleurs[3] = {(uint16_t)(masterVeille ? C_VERT : C_ROUGE),
                                (uint16_t)(masterNav ? C_VERT : C_ROUGE),
                                (uint16_t)(masterConfort ? C_VERT : C_ROUGE)};
  const char* labels[3] = {"VEILLE", "NAV", "CONF"};
  int slots[3] = {0, 1, 3};
  for (int j = 0; j < 3; j++) {
    int x = x0 + slots[j] * 58;
    bool actif = couleurs[j] == C_VERT;
    tft.fillRoundRect(x, y0, w, h, 4, couleurs[j]);
    tft.setTextSize(1);
    tft.setTextColor(actif ? 0x0000 : 0xFFFF, couleurs[j]);
    tft.setCursor(x + 8, y0 + 5);
    tft.print(labels[j]);
  }
  int x = x0 + 2 * 58;
  byte modeFeux = constrain(feuxActif, 0, 3);
  tft.fillRoundRect(x, y0, w, h, 3, C_PANNEAU);
  for (byte s = 0; s < 3; s++) {
    uint16_t coul = pgm_read_word(&COULEURS_FEUX[modeFeux][s]);
    tft.fillRect(x + 3 + s * 18, y0 + 3, 14, 10, coul);
  }
  tft.drawRoundRect(x, y0, w, h, 3, C_LIGNE);
}

// v67 : ecran d'accueil quand AUCUNE fonction n'est activee : une boite aux
// lettres + le rappel d'ou reactiver les fonctions.
void dessinerEcranSansFonctions() {
  tft.fillRect(0, 34, 240, 206, C_NUIT);
  tft.fillRoundRect(75, 92, 90, 56, 6, C_PANNEAU);
  tft.drawRoundRect(75, 92, 90, 56, 6, C_ORANGE);
  tft.fillRect(75, 112, 90, 6, C_LIGNE);                 // fente
  tft.fillRect(150, 66, 4, 40, C_LIGNE);                 // mat du drapeau
  tft.fillTriangle(154, 66, 154, 80, 176, 73, C_ROUGE);  // drapeau
  tft.setTextSize(2);
  tft.setTextColor(C_ORANGE, C_NUIT);
  tft.setCursor(42, 158);
  tft.print(F("AUCUNE FONCTION"));
  tft.setTextSize(1);
  tft.setTextColor(C_GRIS, C_NUIT);
  tft.setCursor(57, 182);
  tft.print(F("AJOUTEZ DES FONCTIONS"));
  tft.setCursor(24, 196);
  tft.print(F("REGLAGES -> LISTE FONCTIONS"));
}

int8_t celluleInsAffichee[4] = {-1, -1, -1, -1};
int celluleValAffichee[4] = {0, 0, 0, 0};

// v70 : une fonction deja affichee dans les 4 grandes cartes ne doit PAS
// reapparaitre dans les cellules secondaires (fini les infos en double).
bool insDansCartes(int8_t ins) {
  for (byte c = 0; c < 4; c++)
    if (instrumentsAccueil[c] == ins) return true;
  return false;
}

int8_t insCellule(byte i) {
  // v61 : la rotation AUTO balaire TOUTES les fonctions actives du profil
  // (par paquets de 4) au lieu des 12 instruments historiques.
  // v70 : les instruments des 4 grandes cartes sont SAUTES dans les deux modes.
  if (!defileActif) {
    byte rang = 0;
    for (byte k = 0; k < 4; k++) {
      int8_t ins = instrumentsAccueil2[k];
      if (ins < 0 || insDansCartes(ins)) continue;
      if (rang == i) return ins;
      rang++;
    }
    return -1;
  }
  byte nbActives = compterBits32(courant->masqueFonctions);
  byte cible = indexGrappe * 4 + i;
  byte rang = 0;
  for (byte k = 0; k < nbActives; k++) {
    int8_t ins = (int8_t)fonctionVisible(k);
    if (insDansCartes(ins)) continue;
    if (rang == cible) return ins;
    rang++;
  }
  return -1;
}

void dessinerCelluleSecondaire(byte i) {
  // v67 : cellules de 60 px, colles bord a bord sur toute la largeur
  int x = i * 60;
  tft.fillRoundRect(x, 182, 60, 34, 3, C_PANNEAU);
  tft.drawRoundRect(x, 182, 60, 34, 3, C_LIGNE);
  int8_t ins = insCellule(i);
  celluleInsAffichee[i] = ins;
  tft.setTextSize(1);
  if (ins < 0 || ins >= NB_FONCTIONS) {
    celluleValAffichee[i] = 0;
    tft.setTextColor(C_GRIS, C_PANNEAU);
    tft.setCursor(x + 4, 186); tft.print(F("--"));
    tft.setCursor(x + 4, 200); tft.print(F("--"));
    return;
  }
  char nom[12], un[6], nb[12];
  lireNomInstrument((byte)ins, nom, sizeof(nom));
  lireUniteInstrument((byte)ins, un, sizeof(un));
  dessinerTexteDefilant(x + 4, 186, 52, nom, C_GRIS, C_PANNEAU);
  float v = valeurInstrument((byte)ins);
  // v72q : empreinte identique a majValeursCellulesSecondaires (valeur + etats)
  celluleValAffichee[i] = (int)lround(v * (decimalesInstrument((byte)ins) ? 10.0f : 1.0f)) * 4
                        + (enAlerte((byte)ins) ? 1 : 0) + (seuilPosAtteint((byte)ins) ? 2 : 0);
  dtostrf(v, 1, decimalesInstrument((byte)ins), nb);
  tft.setTextColor(enAlerte((byte)ins) ? C_ROUGE
                   : (seuilPosAtteint((byte)ins) ? C_BLEU : C_BLANC), C_PANNEAU);
  tft.setCursor(x + 4, 200);
  tft.print(nb); tft.print(un);
}

void dessinerCellulesRotation() {
  for (byte i = 0; i < 4; i++) dessinerCelluleSecondaire(i);
}

void majValeursCellulesSecondaires() {
  for (byte i = 0; i < 4; i++) {
    int8_t ins = insCellule(i);
    // v70b : une cellule VIDE (ins = -1) ne doit JAMAIS atteindre les tables
    // de mesures : (byte)(-1) = 255 lisait hors tableau et appelait un
    // pointeur sauvage -> figeage du Mega. C'etait le plantage du scenario
    // "TOUT DESACTIVER puis re-activer".
    if (ins < 0 || ins >= (int)NB_FONCTIONS) {
      celluleInsAffichee[i] = -1;
      continue;
    }
    if (ins != celluleInsAffichee[i]) continue;
    float v = valeurInstrument((byte)ins);
    int scaled = (int)lround(v * (decimalesInstrument((byte)ins) ? 10.0f : 1.0f));
    // v72q : l'empreinte suit l'etat du seuil positif (couleur bleue)
    int empreinte = scaled * 4 + (enAlerte((byte)ins) ? 1 : 0) + (seuilPosAtteint((byte)ins) ? 2 : 0);
    if (empreinte == celluleValAffichee[i]) continue;
    int x = i * 60;
    tft.fillRect(x + 3, 198, 54, 11, C_PANNEAU);
    char nb[12], un[6];
    dtostrf(v, 1, decimalesInstrument((byte)ins), nb);
    lireUniteInstrument((byte)ins, un, sizeof(un));
    tft.setTextSize(1);
    tft.setTextColor(enAlerte((byte)ins) ? C_ROUGE
                     : (seuilPosAtteint((byte)ins) ? C_BLEU : C_BLANC), C_PANNEAU);
    tft.setCursor(x + 4, 200);
    tft.print(nb); tft.print(un);
    celluleValAffichee[i] = empreinte;
  }
}

bool alerteNonAffichee() {
  if (alerteCales()) return true;          // Une cale n'est jamais affichee en carte
  uint32_t mask = causeAlarme();
  if (!mask) return false;
  for (byte a = 0; a < NB_FONCTIONS; a++) {
    if (!(mask & (1ULL << a))) continue;
    bool affiche = false;
    for (byte i = 0; i < 4; i++) {
      if (instrumentsAccueil[i] == (int8_t)a) affiche = true;
      if (insCellule(i) == (int8_t)a) affiche = true;
    }
    if (!affiche) return true;
  }
  return false;
}

void majAccueil() {
  static bool oldBande = true;
  static int oldMasters = -1;
  static byte oldGrappe = 255;
  bool force = forceAccueil;

  // v67 : AUCUNE fonction active -> ecran "boite aux lettres" : ajoutez des
  // fonctions a surveiller. Ni cartes, ni cellules, ni indicateurs.
  static bool etaitVide = false;
  if (compterBits32(courant->masqueFonctions) == 0) {
    if (!etaitVide || force) dessinerEcranSansFonctions();
    etaitVide = true;
    forceAccueil = false;
    return;
  }
  etaitVide = false;

  for (byte i = 0; i < 4; i++) {
    if (instrumentsAccueil[i] < 0) continue;
    // v67 : cartes 119 x 68 sur 2 x 2, de la barre jusqu'aux cellules
    int x = (i % 2 == 0) ? 0 : 121, y = (i < 2) ? 38 : 110;
    if (force) dessinerCarteFond(x, y, (byte)instrumentsAccueil[i]);
    majValeurCarte(i, force);
  }

  bool bandeAlarme = alerteNonAffichee();
  if (force || bandeAlarme != oldBande || (!bandeAlarme && oldGrappe != indexGrappe)) {
    tft.fillRect(0, 182, 240, 34, C_NUIT);
    if (bandeAlarme) {
      tft.fillRoundRect(2, 184, 236, 30, 5, 0x5000);
      tft.setTextSize(1);
      tft.setTextColor(0xFFFF, 0x5000);
      tft.setCursor(8, 196);
      tft.print(F("ALARME"));
      int x = 54;
      char nomA[12];
      for (byte a = 0; a < NB_FONCTIONS && x < 214; a++) {
        if (!enAlerte(a)) continue;
        bool affiche = false;
        for (byte i = 0; i < 4; i++) {
          if (instrumentsAccueil[i] == (int8_t)a) affiche = true;
          if (insCellule(i) == (int8_t)a) affiche = true;
        }
        if (affiche) continue;
        tft.setCursor(x, 196); tft.print(F("*"));
        x += 9;
        lireNomInstrument(a, nomA, sizeof(nomA));
        tft.setCursor(x, 196); tft.print(nomA);
        x += (strlen(nomA) * 6) + 7;
      }
      if (causeAlarme() & 1) { tft.setCursor(216, 196); tft.print(F("CALE")); }
    } else {
      dessinerCellulesRotation();
    }
    oldBande = bandeAlarme;
    oldGrappe = indexGrappe;
  }
  if (!bandeAlarme) majValeursCellulesSecondaires();

  int masters = masterVeille | (masterNav << 1) | (masterConfort << 2) | (feuxActif << 3);
  if (force || masters != oldMasters) { dessinerIndicateurs(); oldMasters = masters; }

  // v65 : plus d'heure ni de date sur l'accueil (retires de la barre).
  forceAccueil = false;
}

void dessinerAccueil() {
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  dessinerBateau();
  chargerInstrumentsAccueil();
  forceAccueil = true;
  majAccueil();
}


// ===========================================================================
//  SECTION PICKER "AFFICH. ACCUEIL"
// ===========================================================================
// v61 : le picker accueil liste TOUTES les fonctions (32), pas seulement les
// 12 instruments historiques. Une fonction desactivee (Liste de fonctions)
// est affichee grisée et refuse la selection.

void dessinerLignePickerAccueil(byte i) {
  if (i >= PICKER_NB_LIGNES) return;
  if (i < homePickerFenetre || i >= homePickerFenetre + PICKER_VISIBLES) return;
  int y = 28 + (i - homePickerFenetre) * 13;
  bool sel = (i == pickerSelection);
  uint16_t bg = sel ? C_SELECT : C_PANNEAU;
  tft.fillRect(5, y, 230, 12, bg);
  tft.setTextSize(1);
  tft.setTextColor(sel ? C_SEL_TXT : C_BLANC, bg);
  if (i == 0) {
    tft.setCursor(10, y + 3); tft.print(F("Defilement"));
    tft.setTextColor(sel ? C_SEL_TXT : (defileActif ? C_VERT_FIXE : C_GRIS), bg);
    tft.setCursor(150, y + 3);
    tft.print(defileActif ? F("AUTO") : F("FIXE"));
  } else if (i == 1) {
    tft.setCursor(10, y + 3); tft.print(F("Periode"));
    tft.setTextColor(sel ? C_SEL_TXT : (defileActif ? C_VERT_FIXE : C_GRIS), bg);
    tft.setCursor(150, y + 3);
    char tp[6];
    lireTextePGM(NOM_PERIODES_GRAPPE, periodeGrappe, tp, sizeof(tp));
    tft.print(tp);
  } else if (i == 2) {
    // v72e : ligne ORDRE remontee en 3e position (entre Periode et Selection)
    tft.setCursor(10, y + 3); tft.print(F("Ordre"));
    tft.setTextColor(sel ? C_SEL_TXT : (ordreSel ? C_JAUNE : C_GRIS), bg);
    tft.setCursor(150, y + 3);
    if (ordreSel)
      tft.print(F("ENCOURS"));
    else
      tft.print(F("CLIC"));
  } else if (i == 3) {
    tft.setCursor(10, y + 3); tft.print(F("Selection :"));
    tft.setTextColor(sel ? C_SEL_TXT : (groupeVert ? C_VERT_FIXE : C_ORANGE_FIXE), bg);
    tft.setCursor(150, y + 3);
    tft.print(groupeVert ? F("Principale") : F("Secondaire"));
  } else if (i == 4) {
    // v72 : activation de la fonction survolee (ligne sous Principale/Secondaire)
    tft.setCursor(10, y + 3); tft.print(F("Activation :"));
    tft.setTextColor(sel ? C_SEL_TXT : (pickerActiverMode ? C_VERT_FIXE : C_ROSE), bg);
    tft.setCursor(150, y + 3);
    tft.print(pickerActiverMode ? F("ACTIVEE") : F("DESACTIVEE"));
  } else if (i == PICKER_NB_LIGNES - 3) {
    tft.setTextColor(sel ? C_SEL_TXT : C_VERT_FIXE, bg);
    tft.setCursor(10, y + 3);
    tft.print(F(">>> TOUT ACTIVER <<<"));
  } else if (i == PICKER_NB_LIGNES - 2) {
    // v75b : confirmation en attente -> la ligne passe en rouge 4 s
    bool enConfirm = confirmRaz && (long)(millis() - confirmRazMs) < 0;
    tft.setTextColor(sel ? C_SEL_TXT : (enConfirm ? C_ROUGE : C_ROSE), bg);
    tft.setCursor(10, y + 3);
    tft.print(enConfirm ? F(">>> CONFIRMER ? <<<") : F(">>> TOUT DESACTIVER <<<"));
  } else if (i == PICKER_NB_LIGNES - 1) {
    tft.setTextColor(sel ? C_SEL_TXT : C_ORANGE, bg);
    tft.setCursor(10, y + 3);
    tft.print(F("< RETOUR"));
  } else if (familleDeLigne(i) >= 0) {
    // v75b : TITRE de famille — cliquable (active/desactive la famille entiere)
    uint16_t bgT = sel ? C_SELECT : C_NUIT;
    tft.fillRect(0, y, 240, 12, bgT);
    byte nbActives = 0, nbF = 0;
    for (byte k = i + 1; k < PICKER_NB_LIGNES - 3; k++) {
      byte fn = fonctionDeLigne(k);
      if (fn == 255) break;
      nbF++;
      if (courant->masqueFonctions & (1ULL << fn)) nbActives++;
    }
    tft.setTextSize(1);
    tft.setTextColor(sel ? C_SEL_TXT : C_JAUNE, bgT);
    tft.setCursor(10, y + 3);
    tft.print(nomFamille(familleDeLigne(i)));
    tft.setTextColor(sel ? C_SEL_TXT : (nbActives ? C_VERT_FIXE : C_GRIS), bgT);
    tft.setCursor(190, y + 3);
    tft.print(nbActives);
    tft.print('/');
    tft.print(nbF);
    tft.fillRect(5, y, 2, 12, sel ? C_SEL_TXT : C_JAUNE);
  } else {
    byte ins = fonctionDeLigne(i);
    bool fonctionOk = (courant->masqueFonctions & (1ULL << ins)) != 0;
    bool dansVert = (masqueAccueil[modeActuel] & (1ULL << ins)) != 0;
    bool dansOrange = (masqueAccueil2[modeActuel] & (1ULL << ins)) != 0;
    tft.setCursor(10, y + 3);
    if (dansVert)       { tft.setTextColor(sel ? C_SEL_TXT : C_VERT_FIXE, bg);   tft.print(F("[x]")); }
    else if (dansOrange){ tft.setTextColor(sel ? C_SEL_TXT : C_ORANGE_FIXE, bg); tft.print(F("[x]")); }
    else                { tft.setTextColor(sel ? C_SEL_TXT : C_GRIS, bg);        tft.print(F("[ ]")); }
    char nom[12];
    lireNomInstrument(ins, nom, sizeof(nom));
    tft.setTextColor(sel ? C_SEL_TXT : (fonctionOk ? C_BLANC : C_GRIS), bg);
    tft.setCursor(45, y + 3);
    tft.print(nom);
    if (!fonctionOk) {                    // Marqueur "fonction desactivee"
      tft.setTextColor(sel ? C_SEL_TXT : C_ROSE, bg);
      tft.setCursor(200, y + 3);
      tft.print(F("INACTIVE"));
    } else {
      // v72c : numeros d'ordre affiches EN PERMANENCE (vert = principal,
      // orange = secondaire). Pendant un reglage d'ordre, seules les cases
      // deja placees par CE reglage montrent leur numero (jaune).
      const uint8_t* ordre;
      if (ordreSel) {
        if ((ordreSel == 1 && dansVert) || (ordreSel == 2 && dansOrange)) {
          ordre = (ordreSel == 1) ? ordreAccueil[modeActuel] : ordreAccueil2[modeActuel];
          for (byte k = 0; k < ordreCpt; k++) {
            if (ordre[k] == ins) {
              tft.setTextColor(sel ? C_SEL_TXT : C_JAUNE, bg);
              tft.setCursor(203, y + 3);
              tft.print(char('1' + k));
              break;
            }
          }
        }
      } else {
        for (byte k = 0; k < 8; k++) {           // v72e : orange = 8 rangs (vert : 4)
          if (k < 4 && dansVert && ordreAccueil[modeActuel][k] == ins) {
            tft.setTextColor(sel ? C_SEL_TXT : C_VERT_FIXE, bg);
            tft.setCursor(203, y + 3);
            tft.print(char('1' + k));
            break;
          }
          if (k < 8 && dansOrange && ordreAccueil2[modeActuel][k] == ins) {
            tft.setTextColor(sel ? C_SEL_TXT : C_ORANGE_FIXE, bg);
            tft.setCursor(203, y + 3);
            tft.print(char('1' + k));
            break;
          }
        }
      }
    }
  }
}

void dessinerPickerAccueil() {
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  tft.fillRect(0, 0, 240, 28, C_PANNEAU);
  tft.setTextSize(2);
  tft.setTextColor(C_BLANC, C_PANNEAU);
  tft.setCursor(30, 6);
  tft.print(F("LISTE FONCTION"));
  dessinerBadgeMemoire();
  for (byte i = homePickerFenetre; i < homePickerFenetre + PICKER_VISIBLES && i < PICKER_NB_LIGNES; i++)
    dessinerLignePickerAccueil(i);
}

// v70 : chaque ligne du selecteur affiche le LOGO de la page devant son nom.
// v72f : 9 lignes — les 8 pages + une ligne FONCTIONS tout en bas qui ouvre
// le navigateur de fonctions plein ecran (alarme retentissante ou pas).
void dessinerLigneSelectionPage(byte i) {
  int y = 42 + i * 20;
  bool sel = (i == pagePickerSelection);
  uint16_t bg = sel ? C_SELECT : C_PANNEAU;
  tft.fillRoundRect(7, y, 226, 18, 4, bg);
  if (sel) tft.drawRoundRect(7, y, 226, 18, 4, C_JAUNE);
  dessinerIconePageMini(i, 12, y + 3, sel ? C_SEL_TXT : C_MENTHE, bg);   // v72d : icônes fines
  tft.setTextSize(1);
  if (i >= NB_PAGES) {                    // v72f : la ligne du bas
    tft.setTextColor(sel ? C_SEL_TXT : C_ORANGE_FIXE, bg);
    tft.setCursor(32, y + 5);
    tft.print(F("PLEIN ECRAN"));
    tft.setTextColor(sel ? C_SEL_TXT : C_GRIS, bg);
    tft.setCursor(212, y + 5);
    tft.print(F(">"));
    return;
  }
  char np[14];
  lireTextePGM(NOMS_PAGES, i, np, sizeof(np));
  tft.setTextColor(sel ? C_SEL_TXT : C_BLANC, bg);
  tft.setCursor(32, y + 5);
  tft.print(np);
  tft.setTextColor(sel ? C_SEL_TXT : C_GRIS, bg);
  tft.setCursor(212, y + 5);
  tft.print(i + 1);
}

void dessinerSelectionPagePrincipale() {
  appliquerTheme(themeActuel);
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_CHOIXP, 0, 0);
  for (byte i = 0; i <= NB_PAGES; i++) dessinerLigneSelectionPage(i);   // v72f : + FONCTIONS
  tft.setTextColor(C_GRIS, C_NUIT);
  tft.setCursor(8, 228);
  tft.print(F("Tourner : choisir | Clic : valider"));
}
