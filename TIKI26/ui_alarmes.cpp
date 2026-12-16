// ============================================================================
//  PAGE ALERTES EN COURS + PAGE ALARMES — implementation.
//  v73c : decoupage MECANIQUE de interface.cpp (aucune ligne modifiee, seule
//  l'affectation au fichier change ; les globales restent dans interface.cpp).
// ============================================================================
#include <Arduino.h>
#include "interface.h"
#include "capteurs.h"
#include "journal.h"


// ===========================================================================
//  SECTION PAGE ALERTES EN COURS
// ===========================================================================
uint16_t empreintesAlertes[5] = {0, 0, 0, 0, 0};
uint16_t empreinteCompteurAlertes = 0;

byte alertesListe(byte* liste) {
  byte n = 0;
  if (alerteCales()) liste[n++] = 255;
  for (byte i = 0; i < NB_FONCTIONS; i++) if (enAlerte(i) && n < 33) liste[n++] = i;
  return n;
}

// Compteur "X sur Y" : alertes en cours sur fonctions surveillees
void dessinerCompteurPageAlertes(byte nbAlertes) {
  byte surveillees = 0;
  for (byte i = 0; i < NB_FONCTIONS; i++)
    if (((courant->masqueFonctions) & (1ULL << i)) && (courant->alarmesMasque & (1ULL << i))) surveillees++;
  tft.fillRect(0, 38, 240, 14, C_NUIT);
  tft.setTextSize(1);
  tft.setTextColor(nbAlertes ? C_ROUGE : C_MENTHE, C_NUIT);
  tft.setCursor(10, 41);
  tft.print(nbAlertes);
  tft.setTextColor(C_GRIS, C_NUIT);
  tft.print(F(" ALERTE(S) SUR "));
  tft.print(surveillees);
  tft.print(F(" SURVEILLANCE(S)"));
}

void majCompteurPageAlertes() {
  byte liste[33];
  byte nb = alertesListe(liste);
  uint16_t h = (uint16_t)(nb * 31 + 11);
  if (h != empreinteCompteurAlertes) {
    empreinteCompteurAlertes = h;
    dessinerCompteurPageAlertes(nb);
  }
}

uint16_t hashLigneAlerte(byte code) {
  uint16_t h = (uint16_t)(code * 31 + 7);
  if (code != 255) {
    int v10 = (int)lround(valeurInstrument(code) * 10.0f);
    h = h * 31 + (uint16_t)(v10 + 30000);
    h = h * 31 + (uint16_t)courant->seuilAlarme[code];
  }
  return h;
}

void dessinerLigneAlerte(byte code, int y) {
  tft.fillRoundRect(6, y, 228, 30, 5, C_PANNEAU);
  tft.drawRoundRect(6, y, 228, 30, 5, C_LIGNE);
  if (code == 255) {                          // Cale mouillee : pas de mesure
    tft.setTextSize(2);
    tft.setTextColor(C_ROUGE, C_PANNEAU);
    tft.setCursor(12, y + 2);
    tft.print(F("CALE"));
    tft.setTextSize(1);
    tft.setTextColor(C_JAUNE, C_PANNEAU);
    tft.setCursor(118, y + 8);
    tft.print(F("EAU DETECTEE"));
    tft.fillRect(12, y + 22, 216, 5, C_LIGNE);
    tft.fillRect(12, y + 22, 216, 5, C_ROUGE);
    return;
  }
  char nom[12], un[6], vs[10], ss[10];
  lireNomInstrument(code, nom, sizeof(nom));
  lireUniteInstrument(code, un, sizeof(un));
  float v = valeurInstrument(code);
  float s = courant->seuilAlarme[code] / 10.0f;
  bool seuilHaut = !(courant->seuilBasMasque & (1ULL << code));
  tft.setTextSize(2);
  tft.setTextColor(C_ROUGE, C_PANNEAU);
  tft.setCursor(12, y + 2);
  int maxC = 100 / 12;
  int lon = (int)strlen(nom);
  for (int c = 0; c < lon && c < maxC; c++) tft.print(nom[c]);
  dtostrf(v, 1, decimalesInstrument(code), vs);
  dtostrf(s, 1, 1, ss);
  tft.setTextSize(1);
  tft.setTextColor(C_JAUNE, C_PANNEAU);
  tft.setCursor(118, y + 8);
  tft.print(vs); tft.print(un); tft.print(F(" / ")); tft.print(ss); tft.print(un);
  float ratio = 0.0f;
  if (s > 0.0f && v > 0.0f) ratio = constrain(seuilHaut ? (v / s) : (s / v), 0.0f, 1.0f);
  int remplie = (int)(ratio * 216.0f);
  if (remplie < 4) remplie = 4;
  tft.fillRect(12, y + 22, 216, 5, C_LIGNE);
  tft.fillRect(12, y + 22, remplie, 5, C_ROUGE);
}

// v63 : la page ALERTES est splittee en 2 parties.
//  PARTIE HAUTE : l'etat ACTUEL (tout va bien, ou les alarmes en cours, 3 lignes).
//  PARTIE BASSE : le JOURNAL des 10 dernieres alarmes horodatees (journal.h),
//  4 lignes visibles qui defilent TOUTES SEULES de 4 en 4 (comme le menu
//  principal defile d'une page) quand il y a plus de 4 entrees.
byte journalDebutAlertes = 0;          // 1re entree visible du journal
unsigned long tScrollJournal = 0;      // Timer du defilement automatique
uint16_t empreinteJournalAlertes = 0;  // Hash (nb entrees + debut) -> redessin
byte alertesSelection = 0;             // v72g : ligne choisie (alertes puis journal)
bool alertesChoix = false;             // v72m : mode choix actif (apres un clic)

// Une ligne du journal : "14:32:05  VENT  25,3 nd" (+ '<' si sous le seuil)
void dessinerLigneJournalAlerte(byte i, int y) {
  const EntreeJournal& e = journalAlarmesEntree(i);
  tft.fillRect(6, y, 228, 15, C_PANNEAU);
  tft.setTextSize(1);
  char vs[10];
  dtostrf(e.val10 / 10.0f, 1, 1, vs);
  // Heure de declenchement
  tft.setTextColor(C_JAUNE, C_PANNEAU);
  tft.setCursor(10, y + 4);
  char hs[10];
  snprintf(hs, sizeof(hs), "%02d:%02d:%02d", e.heure, e.minute, e.seconde);
  tft.print(hs);
  // Nom de la fonction
  char nom[12];
  if (e.fon >= 0 && e.fon < (int)NB_FONCTIONS) lireNomInstrument((byte)e.fon, nom, sizeof(nom));
  else snprintf(nom, sizeof(nom), "CALE");
  tft.setTextColor(C_BLANC, C_PANNEAU);
  tft.setCursor(72, y + 4);
  tft.print(nom);
  // Valeur au declenchement + sens (par rapport au seuil programme)
  char un[6];
  if (e.fon >= 0 && e.fon < (int)NB_FONCTIONS) lireUniteInstrument((byte)e.fon, un, sizeof(un));
  else un[0] = 0;
  tft.setTextColor(e.sousSeuil ? C_BLEU : C_ROUGE, C_PANNEAU);
  tft.setCursor(150, y + 4);
  tft.print(vs); tft.print(un);
  tft.print(e.sousSeuil ? '<' : '>');
}

// Titre + les 4 lignes de journal visibles (v72r : compactees a 12 px pour
// laisser la place au bandeau fin POSITIF au-dessus)
void dessinerZoneJournalAlertes() {
  byte nb = journalAlarmesNombre();
  tft.fillRect(0, 150, 240, 72, C_NUIT);
  tft.setTextSize(1);
  tft.setTextColor(C_MENTHE, C_NUIT);
  tft.setCursor(10, 162);
  tft.print(F("JOURNAL : "));
  tft.print(nb);
  tft.print(F(" ALARME(S) HORODATEE(S)"));
  tft.drawFastHLine(6, 170, 228, C_LIGNE);
  if (nb == 0) {
    tft.setTextColor(C_GRIS, C_NUIT);
    tft.setCursor(10, 176);
    tft.print(F("(vide)"));
    return;
  }
  byte visibles = min(nb, (byte)4);
  for (byte k = 0; k < visibles; k++) {
    byte idx = (journalDebutAlertes + k) % nb;
    dessinerLigneJournalAlerte(idx, 172 + k * 12);
  }
}

// v72s : bandeau TRES FIN des depassements POSITIFS HORODATES (page ALERTES,
// entre les alertes en cours et le journal). Ce ne sont PAS des alarmes :
// texte BLEU qui defile horizontalement. Historique dedie de 10 entrees
// (journal.h) : au-dela, la plus ancienne est ecrasee, comme le journal des
// alarmes rouges.
// v72u : UNE entree a la fois, rotation toutes les 3 s (le defilement etait
// trop lent et saccade). Fond PLUS CLAIR (C_PANNEAU) que les 2 zones
// au-dessus et en-dessous. Redessin seulement si l'entree affichee change.
static bool bandeauPosVisible = false;
static uint16_t bandeauPosEmpreinte = 0xFFFF;
static byte bandeauPosIndex = 0;
static unsigned long bandeauPosDebut = 0;

void majBandeauPositifAlertes() {
  byte nb = journalPositifNombre();
  if (!nb) {
    if (bandeauPosVisible) {
      tft.fillRect(0, 150, 240, 10, C_NUIT);
      bandeauPosVisible = false;
      bandeauPosEmpreinte = 0xFFFF;
      bandeauPosIndex = 0;
    }
    return;
  }
  if (!bandeauPosVisible) { bandeauPosDebut = millis(); bandeauPosIndex = 0; }
  else if (millis() - bandeauPosDebut >= 3000UL) {
    bandeauPosDebut = millis();
    bandeauPosIndex = (bandeauPosIndex + 1) % nb;
  }
  bandeauPosVisible = true;
  byte i = bandeauPosIndex % nb;
  const EntreeJournal& e = journalPositifEntree(i);
  char nom[12], un[6], v[10];
  bool ok = (e.fon >= 0 && e.fon < (int)NB_FONCTIONS);
  if (ok) {
    lireNomInstrument((byte)e.fon, nom, sizeof(nom));
    lireUniteInstrument((byte)e.fon, un, sizeof(un));
    dtostrf(e.val10 / 10.0f, 1, decimalesInstrument((byte)e.fon), v);
  } else {
    snprintf(nom, sizeof(nom), "?"); un[0] = 0;
    dtostrf(e.val10 / 10.0f, 1, 1, v);
  }
  uint16_t h = (uint16_t)((uint8_t)e.fon * 31 + e.val10 + e.heure * 7 + e.minute * 13 + i * 3);
  if (h == bandeauPosEmpreinte) return;          // rien de change : pas de dessin
  bandeauPosEmpreinte = h;
  char txt[48];
  snprintf(txt, sizeof(txt), "%u:%02u %s %s%s", (unsigned)e.heure, (unsigned)e.minute, nom, v, un);
  tft.fillRect(0, 150, 240, 10, C_PANNEAU);
  tft.setTextSize(1);
  tft.setTextColor(C_BLEU, C_PANNEAU);
  tft.setCursor(6, 151);
  tft.print(txt);
}

void dessinerPageAlertes() {
  appliquerTheme(themeActuel);
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  bandeauPosVisible = false;           // v72u : le bandeau se redessinera entier
  bandeauPosEmpreinte = 0xFFFF;
  alertesChoix = false;                // v72m : chaque affichage complet repart neutre
  dessinerBandeau(TT_ALERTES, dessinerIconeAlarme, C_ROSE);
  byte liste[33];
  byte nb = alertesListe(liste);
  dessinerCompteurPageAlertes(nb);
  empreinteCompteurAlertes = (uint16_t)(nb * 31 + 11);
  if (nb == 0) {
    for (byte r = 0; r < 4; r++) tft.drawCircle(42, 96, 22 + r, C_VERT);
    tft.drawLine(32, 96, 38, 104, C_VERT);
    tft.drawLine(33, 95, 39, 103, C_VERT);
    tft.drawLine(38, 104, 54, 82, C_VERT);
    tft.setTextSize(2);
    tft.setTextColor(C_VERT, C_NUIT);
    tft.setCursor(76, 88);
    tft.print(F("TOUT VA BIEN"));
    // v64 : on precise sous "TOUT VA BIEN" si l'alarme generale est
    // activee (son pret a sonner) ou desactivee (surveillance seule).
    tft.setTextSize(1);
    tft.setTextColor(courant->alarmesActives ? C_MENTHE : C_ROUGE, C_NUIT);
    tft.setCursor(76, 108);
    tft.print(courant->alarmesActives ? F("ALARME ACTIVEE") : F("ALARME DESACTIVEE"));
    memset(empreintesAlertes, 0, sizeof(empreintesAlertes));
  } else {
    byte affichees = min(nb, (byte)3);
    for (byte k = 0; k < affichees; k++) {
      dessinerLigneAlerte(liste[k], 54 + k * 32);
      empreintesAlertes[k] = hashLigneAlerte(liste[k]);
    }
    if (nb > 3) {
      tft.setTextSize(1);
      tft.setTextColor(C_ROUGE, C_NUIT);
      tft.setCursor(12, 142);
      tft.print(F("+")); tft.print(nb - 3); tft.print(F(" AUTRE(S) EN COURS"));
    }
  }
  journalDebutAlertes = 0;
  tScrollJournal = millis();
  empreinteJournalAlertes = 0xFFFF;      // Force le dessin de la zone journal
  majPageAlertes();
  dessinerAide(F("Clic: choisir | Tourner: pages | LONG: accueil"));
}

void majPageAlertes() {
  byte liste[33];
  byte nb = alertesListe(liste);
  majCompteurPageAlertes();
  // v64 : la ligne "ALARME ACTIVEE / DESACTIVEE" suit le reglage en direct.
  if (nb == 0) {
    static int8_t dernierEtatAlarme = -2;
    if ((int8_t)courant->alarmesActives != dernierEtatAlarme) {
      dernierEtatAlarme = courant->alarmesActives;
      tft.fillRect(76, 106, 110, 10, C_NUIT);
      tft.setTextSize(1);
      tft.setTextColor(courant->alarmesActives ? C_MENTHE : C_ROUGE, C_NUIT);
      tft.setCursor(76, 108);
      tft.print(courant->alarmesActives ? F("ALARME ACTIVEE") : F("ALARME DESACTIVEE"));
    }
  }
  byte affichees = min(nb, (byte)3);
  for (byte k = 0; k < 3; k++) {
    if (k >= affichees) { empreintesAlertes[k] = 0; continue; }
    uint16_t h = hashLigneAlerte(liste[k]);
    if (h != empreintesAlertes[k]) {
      empreintesAlertes[k] = h;
      dessinerLigneAlerte(liste[k], 54 + k * 32);
    }
  }
  // --- Journal : defilement auto 4 par 4 + redessin si changement ---------
  byte nbj = journalAlarmesNombre();
  if (nbj > 4 && millis() - tScrollJournal > 4000) {
    tScrollJournal = millis();
    journalDebutAlertes = (journalDebutAlertes + 4) % nbj;
  }
  uint16_t h = (uint16_t)(nbj * 31 + journalDebutAlertes * 7 + 3);
  if (h != empreinteJournalAlertes) {
    empreinteJournalAlertes = h;
    dessinerZoneJournalAlertes();
  }
  // v72g : cadre de SELECTION autour de la ligne choisie (alertes en cours
  // d'abord, puis les 4 lignes de journal visibles). Quand la selection
  // bouge, les 2 lignes concernees sont redessinees pour effacer l'ancien
  // cadre, puis le nouveau cadre est trace.
  byte jvis = min(nbj, (byte)4);
  byte total = nb + jvis;
  if (total && alertesSelection >= total) alertesSelection = 0;
  static byte selPrecedente = 255;
  static bool etaitChoix = false;      // v72m : retrace les lignes au changement de mode
  if (etaitChoix != alertesChoix) { etaitChoix = alertesChoix; selPrecedente = 255; }
  if (selPrecedente != alertesSelection) {
    if (selPrecedente < nb) {
      dessinerLigneAlerte(liste[selPrecedente], 54 + selPrecedente * 32);
    } else if (selPrecedente < nb + jvis && nbj) {
      byte kp = selPrecedente - nb;
      dessinerLigneJournalAlerte((journalDebutAlertes + kp) % nbj, 172 + kp * 12);
    }
    if (alertesSelection < nb) {
      dessinerLigneAlerte(liste[alertesSelection], 54 + alertesSelection * 32);
    } else if (nbj) {
      byte k = alertesSelection - nb;
      dessinerLigneJournalAlerte((journalDebutAlertes + k) % nbj, 172 + k * 12);
    }
    selPrecedente = alertesSelection;
  }
  if (total && alertesChoix) {         // v72m : cadre seulement en mode choix
    int y, hb;
    if (alertesSelection < nb) { y = 54 + alertesSelection * 32 - 2; hb = 30; }
    else { byte k = alertesSelection - nb; y = 172 + k * 12 - 1; hb = 14; }
    tft.drawRoundRect(5, y, 230, hb, 3, C_JAUNE);
  }
  majBandeauPositifAlertes();          // v72r : bandeau POSITIF (bleu, defilant)
}
// ===========================================================================
//  SECTION PAGE ALARMES
// ===========================================================================
void dessinerCompteurAlarmes() {
  uint16_t masque = (uint16_t)causeAlarme();
  byte nb = compterBits(masque);
  // v64 : la barre fait 32 px ; ce compteur se dessine dans la zone libre
  // du bandeau, a droite du titre (le titre "ALARMES" s'arrete a x=106).
  tft.fillRect(108, 3, 70, 12, C_PANNEAU);
  tft.setTextSize(1);
  tft.setTextColor(nb ? C_ROUGE : (courant->alarmesActives ? C_MENTHE : C_ROSE), C_PANNEAU);
  tft.setCursor(110, 6);
  if (!courant->alarmesActives)      tft.print(F("DESACTIVEE"));
  else if (nb) { tft.print(nb); tft.print(F(" ALERTE(S)")); }
  else                               tft.print(F("VEILLE"));
}

void majSyntheseAlarmes() {
  if (profondeur || page != PAGE_ALARMES || alarmeMenuOuvert || editionAlarme) return;
  byte nb = compterBits32(causeAlarme());
  byte surveillances = 0;
  for (byte i = 0; i < NB_FONCTIONS; i++)
    if (((courant->masqueFonctions) & (1ULL << i)) && (courant->alarmesMasque & (1ULL << i))) surveillances++;

  tft.fillRect(18, 60, 200, 17, C_PANNEAU);
  tft.setTextSize(2);
  tft.setTextColor(courant->alarmesActives ? C_MENTHE : C_ROSE, C_PANNEAU);
  tft.setCursor(20, 62);
  tft.print(courant->alarmesActives ? F("ACTIVE") : F("DESACTIVEE"));

  tft.fillRect(18, 108, 204, 17, C_PANNEAU);
  tft.setTextSize(2);
  tft.setTextColor(nb ? C_ROUGE : C_BLANC, C_PANNEAU);
  tft.setCursor(20, 110);
  tft.print(nb);
  tft.setTextSize(1);
  tft.setTextColor(nb ? C_ROUGE : C_GRIS, C_PANNEAU);
  tft.setCursor(56, 116);
  tft.print(nb ? F("ALERTE(S) DETECTEE(S)") : F("AUCUNE ALERTE"));

  tft.fillRect(18, 156, 204, 17, C_PANNEAU);
  tft.setTextSize(2);
  tft.setTextColor(C_BLANC, C_PANNEAU);
  tft.setCursor(20, 158);
  tft.print(surveillances);
  tft.setTextColor(C_GRIS, C_PANNEAU);
  tft.print(F(" / "));
  tft.print(compterBits32(courant->masqueFonctions));

  tft.fillRect(18, 202, 200, 17, C_PANNEAU);
  tft.setTextSize(2);
  if (!courant->alarmesActives) {
    tft.setTextColor(C_ROSE, C_PANNEAU);
    tft.setCursor(20, 204);
    tft.print(F("DESACTIVEE"));
  } else {
    tft.setTextColor(silenceAlarmeJusquaNouvelle ? C_ORANGE : C_VERT, C_PANNEAU);
    tft.setCursor(20, 204);
    if (silenceAlarmeJusquaNouvelle) {
      char ns[6];
      lireTextePGM(NOM_SILENCE, courant->delaiSilence, ns, sizeof(ns));
      char txt[14];
      snprintf(txt, sizeof(txt), "COUPE %s", ns);
      tft.print(txt);
    } else {
      tft.print(F("PRET"));
    }
  }
}

void carteSynthese(int y, const char* titre) {
  tft.fillRoundRect(9, y, 222, 42, 7, C_PANNEAU);
  tft.setTextSize(1);
  tft.setTextColor(C_MENTHE, C_PANNEAU);
  tft.setCursor(20, y + 6);
  tft.print(titre);
}

void dessinerSyntheseAlarmes() {
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_ALARMES, dessinerIconeAlarme, C_ROSE);
  carteSynthese(42,  "ALARME GENERALE");
  carteSynthese(90,  "ALERTES EN COURS");
  carteSynthese(138, "SURVEILLANCES EN COURS");
  carteSynthese(186, "SON ALARME (STANDBY)");
  majSyntheseAlarmes();
  dessinerAide(F("Clic: reglages | Tourner: pages"));
}

// La liste d'alarmes affiche SEULEMENT les fonctions actives de la
// "Liste de fonctions" : nbLignes = 1 (SON) + N fonctions + 3 (SON D'ALARME,
// DUREE COUPURE, RETOUR). Une ligne -> son instrument reel via ces helpers.
byte nbLignesAlarmes() { return 4 + compterBits32(courant->masqueFonctions); }

// v72q : tri de la liste — 1) fonctions SUIVIES negatives (les vraies
// alarmes, pastille rouge), 2) suivies POSITIVES (pastille bleue),
// 3) non suivies (pastille grise) ; ordre stable dans chaque groupe.
byte groupeAlarmeFonction(byte i) {
  if (!(courant->alarmesMasque & (1ULL << i))) return 2;   // Non suivie
  return (courant->seuilPosMasque & (1ULL << i)) ? 1 : 0;  // Positive / negative
}

byte fonctionAlarmeTri(byte k) {
  byte total = compterBits32(courant->masqueFonctions);
  for (byte g = 0; g < 3; g++) {
    for (byte j = 0; j < total; j++) {
      byte i = fonctionVisible(j);
      if (groupeAlarmeFonction(i) != g) continue;
      if (k == 0) return i;
      k--;
    }
  }
  return 255;
}

byte fonctionDeLigneAlarme(byte ligne) {
  if (ligne == 0 || ligne >= nbLignesAlarmes() - 2) return 255;
  return fonctionAlarmeTri(ligne - 1);
}

byte ligneDeFonctionAlarme(byte fon) {
  for (byte k = 0; k < compterBits32(courant->masqueFonctions); k++)
    if (fonctionAlarmeTri(k) == fon) return k + 1;
  return 255;
}

// v72g : ouvre DIRECTEMENT la fiche de reglages d'une fonction (depuis la
// page ALERTES : clic sur une alerte en cours ou sur une ligne du journal).
void ouvrirFicheAlarme(byte fon) {
  page = PAGE_ALARMES;
  alarmeMenuOuvert = true;
  editionAlarme = false;
  seuilAlarmeEnEdition = false;
  delaiEnEdition = false;
  alarmeChampSelection = 0;
  alertesSelection = 0;
  byte l = ligneDeFonctionAlarme(fon);
  if (l == 255) {                       // fonction inactive : simple liste
    alarmeInstrumentSelection = 0;
    premiereLigneAlarmes = 0;
    dessinerPageAlarmes();
    return;
  }
  alarmeInstrumentSelection = l;
  premiereLigneAlarmes = 0;
  while (yLigneAlarme(l) < 0 && premiereLigneAlarmes < l) premiereLigneAlarmes++;
  editionAlarme = true;                 // la fiche s'ouvre toute seule
  dessinerPageAlarmes();
}

int yLigneAlarme(byte l) {
  int y = 40;
  for (byte k = premiereLigneAlarmes; k < nbLignesAlarmes(); k++) {
    int h = (k == 0) ? HAUT_LIGNE0 : HAUT_LIGNE;
    if (y + h > 222) return -1;
    if (k == l) return y;
    y += h;
  }
  return -1;
}

void dessinerLigneListeAlarme(byte ligne, int y) {
  bool sel = (ligne == alarmeInstrumentSelection);
  byte nbL = nbLignesAlarmes();
  if (ligne == 0) {
    bool on = courant->alarmesActives;
    uint16_t bg = sel ? C_SELECT : C_PANNEAU;
    tft.fillRoundRect(4, y, 232, HAUT_LIGNE0 - 2, 5, bg);
    if (sel) tft.drawRoundRect(4, y, 232, HAUT_LIGNE0 - 2, 5, C_JAUNE);
    tft.setTextSize(2);
    tft.setTextColor(sel ? C_SEL_TXT : (on ? C_MENTHE : C_ROSE), bg);
    tft.setCursor(10, y + 10);
    tft.print(F("ALARME GENERALE"));
    uint16_t badge = on ? C_VERT : C_ROUGE;
    tft.fillRoundRect(184, y + 7, 46, 20, 4, badge);
    tft.setTextSize(1);
    tft.setTextColor(0x0000, badge);
    tft.setCursor(189, y + 13);
    tft.print(on ? F("SON ON") : F("SON OFF"));
  } else if (ligne == nbL - 3) {
    uint16_t bg = sel ? C_SELECT : C_PANNEAU;
    tft.fillRoundRect(4, y, 232, HAUT_LIGNE - 2, 4, bg);
    tft.setTextSize(2);
    tft.setTextColor(sel ? C_SEL_TXT : C_BLANC, bg);
    tft.setCursor(10, y + 5);
    tft.print(F("SON D'ALARME"));
    tft.setTextSize(1);
    tft.setCursor(150, y + 9);
    if (!courant->alarmesActives) {
      tft.setTextColor(sel ? C_SEL_TXT : C_ROSE, bg);
      tft.print(F("DESACTIVEE"));
    } else if (silenceAlarmeJusquaNouvelle) {
      char ns[6];
      lireTextePGM(NOM_SILENCE, courant->delaiSilence, ns, sizeof(ns));
      char txt[14];
      snprintf(txt, sizeof(txt), "VEILLE %s", ns);
      tft.setTextColor(sel ? C_SEL_TXT : C_ORANGE, bg);
      tft.print(txt);
    } else {
      tft.setTextColor(sel ? C_SEL_TXT : C_VERT, bg);
      tft.print(F("ACTIF"));
    }
  } else if (ligne == nbL - 2) {
    uint16_t bg = sel ? C_SELECT : C_PANNEAU;
    tft.fillRoundRect(4, y, 232, HAUT_LIGNE - 2, 4, bg);
    tft.setTextSize(2);
    tft.setTextColor(sel ? C_SEL_TXT : (delaiEnEdition ? C_ORANGE : C_BLANC), bg);
    tft.setCursor(10, y + 5);
    tft.print(F("DUREE COUPURE"));
    tft.setTextSize(1);
    tft.setTextColor(sel ? C_SEL_TXT : C_JAUNE, bg);
    tft.setCursor(204, y + 9);
    char ns[6];
    lireTextePGM(NOM_SILENCE, courant->delaiSilence, ns, sizeof(ns));
    tft.print(ns);
  } else if (ligne == nbL - 1) {
    uint16_t bg = sel ? C_SELECT : C_PANNEAU;
    tft.fillRoundRect(4, y, 232, HAUT_LIGNE - 2, 4, bg);
    tft.setTextSize(2);
    tft.setTextColor(sel ? C_SEL_TXT : C_ORANGE, bg);
    tft.setCursor(10, y + 5);
    tft.print(F("< RETOUR"));
  } else {
    byte i = fonctionDeLigneAlarme(ligne);
    bool en = (courant->alarmesMasque & (1ULL << i)) != 0;
    bool decl = enAlerte(i);
    bool posAt = seuilPosAtteint(i);
    uint16_t bg = sel ? C_SELECT : C_PANNEAU;
    tft.fillRoundRect(4, y, 232, HAUT_LIGNE - 2, 4, bg);
    // v72q : pastille d'etat — ROUGE = suivie (negatif), BLEU = suivie
    // positive, GRIS = non suivie (positive ou non).
    tft.fillRect(10, y + 8, 8, 8, en ? ((courant->seuilPosMasque & (1ULL << i)) ? C_BLEU : C_ROUGE) : C_GRIS);
    tft.drawRect(10, y + 8, 8, 8, C_LIGNE);
    char nom[12], un[6];
    lireNomInstrument(i, nom, sizeof(nom));
    lireUniteInstrument(i, un, sizeof(un));
    tft.setTextSize(2);
    // v72q : nom rouge si seuil depasse, bleu si seuil positif depasse,
    // sinon blanc — sur toutes les pages.
    tft.setTextColor(sel ? C_SEL_TXT : (decl ? C_ROUGE : (posAt ? C_BLEU : C_BLANC)), bg);
    tft.setCursor(26, y + 5);
    int maxC = (140 - 26) / 12;
    int lon = (int)strlen(nom);
    for (int c = 0; c < lon && c < maxC; c++) tft.print(nom[c]);
    char v[10];
    dtostrf(valeurInstrument(i), 1, decimalesInstrument(i), v);
    tft.setTextSize(1);
    tft.setCursor(148, y + 9);
    tft.setTextColor(sel ? C_SEL_TXT : (!en ? C_GRIS : (decl ? C_ROUGE : (posAt ? C_BLEU : C_BLANC))), bg);
    tft.print(v);
    tft.setTextColor(sel ? C_SEL_TXT : C_GRIS, bg);
    tft.print(un);
    if (decl) {
      tft.setTextColor(sel ? C_SEL_TXT : C_ROUGE, bg);
      tft.setCursor(206, y + 9);
      tft.print(F("ALERTE"));
    }
  }
}

void assurerLigneVisibleAlarmes() {
  // Saut de page, comme les menus : si la selection sort de la fenetre,
  // la nouvelle fenetre commence SUR la selection (selection en haut).
  if (alarmeInstrumentSelection < premiereLigneAlarmes) {
    // v72r : saut de page SYMETRIQUE en remontee — la selection finit EN BAS
    // de la fenetre (la descente, elle, la met EN HAUT). Avant, la remontee
    // ne defilait qu'une ligne par crang, beaucoup plus lente.
    byte deb = alarmeInstrumentSelection;
    int h = (deb == 0) ? HAUT_LIGNE0 : HAUT_LIGNE;
    while (deb > 0) {
      byte prec = deb - 1;
      int hp = (prec == 0) ? HAUT_LIGNE0 : HAUT_LIGNE;
      if (h + hp > 182) break;
      h += hp;
      deb = prec;
    }
    premiereLigneAlarmes = deb;
    return;
  }
  int h = 0;
  for (byte l = premiereLigneAlarmes; l <= alarmeInstrumentSelection && l < nbLignesAlarmes(); l++)
    h += (l == 0) ? HAUT_LIGNE0 : HAUT_LIGNE;
  if (h > 182) premiereLigneAlarmes = alarmeInstrumentSelection;  // Saut vers le bas
}

void dessinerListeAlarmes() {
  appliquerPaletteActive();
  tft.fillRect(0, 38, 240, 184, C_NUIT);
  assurerLigneVisibleAlarmes();
  int y = 40;
  for (byte l = premiereLigneAlarmes; l < nbLignesAlarmes(); l++) {
    int h = (l == 0) ? HAUT_LIGNE0 : HAUT_LIGNE;
    if (y + h > 222) break;
    dessinerLigneListeAlarme(l, y);
    y += h;
  }
  dessinerAide(F("Clic: regler | Tourner: liste"));
}

void majListeAlarmes() {
  static int anciennesValeurs[NB_FONCTIONS];
  static uint8_t anciensEtats[NB_FONCTIONS];
  for (byte k = 0; k < compterBits32(courant->masqueFonctions); k++) {
    byte i = fonctionAlarmeTri(k);        // Index reel (liste triee, v72q)
    int v10 = (int)lround(valeurInstrument(i) * 10.0f);
    // v72q : l'empreinte suit aussi le seuil positif (nom/valeur en bleu)
    uint8_t etat = ((courant->alarmesMasque >> i) & 1) | (enAlerte(i) ? 2 : 0)
                 | (seuilPosAtteint(i) ? 4 : 0);
    if (v10 == anciennesValeurs[i] && etat == anciensEtats[i]) continue;
    anciennesValeurs[i] = v10;
    anciensEtats[i] = etat;
    int y = yLigneAlarme(k + 1);          // Ligne 1..N de la liste
    if (y >= 0) dessinerLigneListeAlarme(k + 1, y);
  }
}

void dessinerFicheAlarme() {
  byte i = fonctionDeLigneAlarme(alarmeInstrumentSelection);
  char v[18], nom[12], un[6];
  dtostrf(valeurInstrument(i), 1, decimalesInstrument(i), v);
  lireNomInstrument(i, nom, sizeof(nom));
  lireUniteInstrument(i, un, sizeof(un));
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_ALARMES, dessinerIconeAlarme, C_ROSE);
  tft.fillRoundRect(7, 42, 226, 177, 6, C_PANNEAU);
  tft.setTextSize(2);
  tft.setTextColor(C_MENTHE, C_PANNEAU);
  tft.setCursor(14, 50);
  tft.print(nom);
  tft.setTextSize(1);
  tft.setTextColor(C_GRIS, C_PANNEAU);
  tft.setCursor(14, 72);
  tft.print(F("DONNEE SURVEILLEE"));
  tft.setTextSize(2);
  // v72q : rouge si seuil depasse, bleu si seuil positif depasse, sinon blanc
  tft.setTextColor(enAlerte(i) ? C_ROUGE
                   : (seuilPosAtteint(i) ? C_BLEU : C_BLANC), C_PANNEAU);
  tft.setCursor(14, 84);
  tft.print(v); tft.print(' '); tft.print(un);
  tft.setTextSize(1);
  tft.setTextColor(C_GRIS, C_PANNEAU);
  tft.setCursor(14, 108);
#if SIMULATION_ACTIVEE
  tft.print(F("SOURCE : SIMULATION / FICTIF"));
#else
  tft.print(F("SOURCE : CAPTEUR / BUS"));
#endif
  // v72h : 5 champs (POSITIF ajoute), lignes de 19 px pour rester dans la carte
  const char* labels[5] = {"Surveillance", "Declenchement", "Seuil", "Positif", "Retour"};
  for (byte k = 0; k < 5; k++) {
    int y = 122 + k * 19;
    bool pointe = (k == alarmeChampSelection);
    uint16_t bg = pointe ? C_SELECT : C_PANNEAU;
    tft.fillRoundRect(12, y, 216, 17, 3, bg);
    tft.setTextSize(1);
    tft.setTextColor(pointe ? C_SEL_TXT : C_BLANC, bg);
    tft.setCursor(18, y + 5);
    tft.print(labels[k]);
    tft.setTextColor(pointe ? C_SEL_TXT : C_JAUNE, bg);
    tft.setCursor(143, y + 5);
    if (k == 0)      tft.print((courant->alarmesMasque & (1ULL << i)) ? F("ON") : F("OFF"));
    else if (k == 1) tft.print((courant->seuilBasMasque & (1ULL << i)) ? F("SOUS LE SEUIL") : F("AU-DESSUS"));
    else if (k == 2) { dtostrf(courant->seuilAlarme[i] / 10.0f, 1, 1, v); tft.print(v); tft.print(' '); tft.print(un); }
    else if (k == 3) tft.print((courant->seuilPosMasque & (1ULL << i)) ? F("OUI") : F("NON"));
    else             tft.print(F("RETOUR LISTE"));
  }
  dessinerAideFicheAlarme();
}

void dessinerPageAlarmes() {
  appliquerTheme(themeActuel);
  tft.setFont(NULL);
  if (editionAlarme) { dessinerFicheAlarme(); return; }
  if (!alarmeMenuOuvert) {
    dessinerSyntheseAlarmes();
    return;
  }
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_ALARMES, dessinerIconeAlarme, C_ROSE);
  dessinerListeAlarmes();
}

void dessinerChampAlarme(byte champ) {
  if (champ > 4 || !editionAlarme) return;
  byte i = fonctionDeLigneAlarme(alarmeInstrumentSelection);
  int y = 122 + champ * 19;
  bool pointe = (champ == alarmeChampSelection);
  uint16_t bg = pointe ? C_SELECT : C_PANNEAU;
  const char* labels[5] = {"Surveillance", "Declenchement", "Seuil", "Positif", "Retour"};
  tft.fillRoundRect(12, y, 216, 17, 3, bg);
  tft.setTextSize(1);
  tft.setTextColor(pointe ? C_SEL_TXT : C_BLANC, bg);
  tft.setCursor(18, y + 5);
  tft.print(labels[champ]);
  tft.setTextColor(pointe ? C_SEL_TXT : C_JAUNE, bg);
  tft.setCursor(143, y + 5);
  if (champ == 0)      tft.print((courant->alarmesMasque & (1ULL << i)) ? F("ON") : F("OFF"));
  else if (champ == 1) tft.print((courant->seuilBasMasque & (1ULL << i)) ? F("SOUS LE SEUIL") : F("AU-DESSUS"));
  else if (champ == 2) {
    char v[12], un[6];
    dtostrf(courant->seuilAlarme[i] / 10.0f, 1, 1, v);
    lireUniteInstrument(i, un, sizeof(un));
    tft.print(v); tft.print(' '); tft.print(un);
  } else if (champ == 3) tft.print((courant->seuilPosMasque & (1ULL << i)) ? F("OUI") : F("NON"));
  else                   tft.print(F("RETOUR LISTE"));
}

void dessinerValeurFicheAlarme() {
  if (!editionAlarme) return;
  byte i = fonctionDeLigneAlarme(alarmeInstrumentSelection);
  char v[18], un[6];
  dtostrf(valeurInstrument(i), 1, decimalesInstrument(i), v);
  lireUniteInstrument(i, un, sizeof(un));
  tft.fillRect(12, 82, 210, 22, C_PANNEAU);
  tft.setTextSize(2);
  // v72q : rouge si seuil depasse, bleu si seuil positif depasse, sinon blanc
  tft.setTextColor(enAlerte(i) ? C_ROUGE
                   : (seuilPosAtteint(i) ? C_BLEU : C_BLANC), C_PANNEAU);
  tft.setCursor(14, 84);
  tft.print(v); tft.print(' '); tft.print(un);
}

void dessinerAideFicheAlarme() {
  dessinerAide(seuilAlarmeEnEdition ? F("Tourner: seuil +/- 0.1")
                                    : F("Tourner: choisir / clic: modifier"));
}
