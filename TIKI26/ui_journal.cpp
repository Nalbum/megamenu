// ============================================================================
//  PAGE JOURNAL DE BORD (v63) + sous-menu v72u — implementation.
//  v73c : decoupage MECANIQUE de interface.cpp (aucune ligne modifiee, seule
//  l'affectation au fichier change ; les globales restent dans interface.cpp).
// ============================================================================
#include <Arduino.h>
#include "interface.h"
#include "capteurs.h"
#include "journal.h"


// ===========================================================================
//  SECTION PAGE JOURNAL DE BORD (v63) : VIDE pour le moment.
//  L'ancien journal de bord (categories, champs, saisies, 64 records EEPROM)
//  est entierement supprime. La page recevra plus tard une nouvelle
//  interface dediee (journal.h accueille deja le journal des alarmes).
// ===========================================================================
// ===========================================================================
//  v72t : JOURNAL DE BORD — tableau des 8 tranches de 3 h de la journee
//  affichee (0-3, 3-6, ... 21-24), avec les alarmes NEGATIVES (rouge) et les
//  depassements POSITIFS (bleu) horodates dans chaque tranche. Page de
//  lecture : la rotation fait toujours defiler les pages ; un CLIC revient
//  aux jours precedemment enregistres (jusqu'au plus ancien), puis revient
//  a aujourd'hui.
// ===========================================================================
byte journalJourAffiche = 0;           // 0 = journee en cours

static void dessinerTrancheJournal(byte t, int y) {
  char lbl[8];
  snprintf(lbl, sizeof(lbl), "%02u-%02u", (unsigned)(t * 3), (unsigned)(t * 3 + 3));
  tft.setTextSize(1);
  tft.setTextColor(C_GRIS, C_NUIT);
  tft.setCursor(6, y);
  tft.print(lbl);
  int x = 40;
  // Plus ancienne d'abord (ordre chronologique dans la tranche)
  for (byte p = 0; p < 2; p++) {
    byte nb = p ? journalPositifNombre() : journalAlarmesNombre();
    for (byte k = nb; k > 0; k--) {
      const EntreeJournal& e = p ? journalPositifEntree(k - 1) : journalAlarmesEntree(k - 1);
      byte j = e.jour ? e.jour : d.jour;
      if ((e.heure / 3) != t) continue;
      if (journalJourAffiche == 0 ? (j != d.jour) : (j != journalJourAffiche)) continue;
      char nom[12], v[8];
      bool ok = (e.fon >= 0 && e.fon < (int)NB_FONCTIONS);
      if (ok) {
        lireNomInstrument((byte)e.fon, nom, sizeof(nom));
        dtostrf(e.val10 / 10.0f, 1, decimalesInstrument((byte)e.fon), v);
      } else {
        snprintf(nom, sizeof(nom), "CALE");
        dtostrf(e.val10 / 10.0f, 1, 1, v);
      }
      int lon = (int)(strlen(nom) + strlen(v) + 2);
      if (x + lon * 6 > 236) return;             // tranche pleine
      tft.setTextColor(p ? C_BLEU : C_ROUGE, C_NUIT);
      tft.setCursor(x, y);
      tft.print(nom); tft.print(' '); tft.print(v);
      x += lon * 6 + 6;
    }
  }
  if (t < 7) tft.drawFastHLine(4, y + 15, 232, C_LIGNE);
}

void dessinerJournal() {
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_JOURNAL, dessinerIconeJournal, C_MENTHE);
  tft.setTextSize(1);
  tft.setTextColor(C_MENTHE, C_NUIT);
  tft.setCursor(10, 38);
  if (journalJourAffiche == 0) {
    tft.print(F("AUJOURD'HUI "));
    tft.print((unsigned)d.jour); tft.print('/');
    tft.print((unsigned)d.mois);
  } else {
    tft.print(F("LE "));
    tft.print((unsigned)journalJourAffiche); tft.print('/');
    tft.print((unsigned)d.mois);
  }
  for (byte t = 0; t < 8; t++) dessinerTrancheJournal(t, 52 + t * 21);
  dessinerAide(journalJourAffiche ? F("Clic: reglages | Tourner: pages")
                                  : F("Clic: reglages | Tourner: pages"));
}

// ---------------------------------------------------------------------------
//  v72u : SOUS-MENU (PROVISOIRE) DU JOURNAL DE BORD — le clic simple ouvre un
//  petit menu : navigation dans les jours + emplacement pour les futurs
//  reglages de la page. Double-clic ou RETOUR pour le fermer.
// ---------------------------------------------------------------------------
static byte journalJourLePlusAncien() {
  byte plusAncien = d.jour;
  for (byte i = 0; i < journalAlarmesNombre(); i++) {
    byte j = journalAlarmesEntree(i).jour;
    if (j && j < plusAncien) plusAncien = j;
  }
  for (byte i = 0; i < journalPositifNombre(); i++) {
    byte j = journalPositifEntree(i).jour;
    if (j && j < plusAncien) plusAncien = j;
  }
  return plusAncien;
}

void dessinerLigneJournalReglages(byte k) {
  static const char* LIGNES[JOURNAL_REGLAGES_LIGNES] = {
      "JOUR PRECEDENT", "JOUR SUIVANT", "REGLAGES : A VENIR", "RETOUR"};
  int y = 60 + k * 28;
  bool sel = (k == journalReglagesSel);
  tft.fillRect(8, y - 6, 224, 22, sel ? C_BLANC : C_NUIT);
  tft.setTextSize(1);
  tft.setTextColor(sel ? C_NUIT : (k == 2 ? C_GRIS : C_BLANC),
                   sel ? C_BLANC : C_NUIT);
  tft.setCursor(16, y + 4);
  tft.print(LIGNES[k]);
}

void dessinerJournalReglages() {
  appliquerTheme(themeActuel);
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_JOURNAL, dessinerIconeJournal, C_MENTHE);
  for (byte k = 0; k < JOURNAL_REGLAGES_LIGNES; k++) dessinerLigneJournalReglages(k);
}

void validerJournalReglages() {
  switch (journalReglagesSel) {
    case 0: {                                    // JOUR PRECEDENT
      byte plusAncien = journalJourLePlusAncien();
      if (journalJourAffiche == 0) {
        if (plusAncien < d.jour) journalJourAffiche = plusAncien;
      } else if (journalJourAffiche <= plusAncien) {
        journalJourAffiche = 0;                  // retour a aujourd'hui
      } else {
        journalJourAffiche--;                    // jour plus recent
      }
      modeEcran = EM_PAGE;
      dessinerJournal();
      break;
    }
    case 1: {                                    // JOUR SUIVANT
      if (journalJourAffiche) {
        journalJourAffiche =
            (byte)(journalJourAffiche + 1 >= d.jour ? 0 : journalJourAffiche + 1);
        modeEcran = EM_PAGE;
        dessinerJournal();
      }
      break;
    }
    case 2:                                      // provisoire : rien a regler
      break;
    default:                                     // RETOUR
      modeEcran = EM_PAGE;
      dessinerJournal();
      break;
  }
}

// v72u : EMPREINTE PAR TRANCHE — le tableau complet ne clignote plus. Une
// tranche n'est effacee/redessinee que si SON contenu a change.
static uint16_t empreinteTrancheJournal(byte t) {
  uint16_t h = (uint16_t)(journalJourAffiche * 31 + d.jour * 17 + t * 7 + 5);
  for (byte i = 0; i < journalAlarmesNombre(); i++) {
    const EntreeJournal& e = journalAlarmesEntree(i);
    if ((e.heure / 3) != t) continue;
    h = (uint16_t)(h * 31 + e.heure + e.minute + e.val10 + (uint16_t)(uint8_t)e.fon * 7 + e.jour * 11);
  }
  for (byte i = 0; i < journalPositifNombre(); i++) {
    const EntreeJournal& e = journalPositifEntree(i);
    if ((e.heure / 3) != t) continue;
    h = (uint16_t)(h * 31 + e.heure + e.minute + e.val10 + (uint16_t)(uint8_t)e.fon * 13 + e.jour * 17 + 1);
  }
  return h;
}

// Rafraichissement 1 Hz : redessin SEULEMENT des tranches modifiees.
void majJournalBord() {
  static uint16_t empreintes[8] = {0, 0, 0, 0, 0, 0, 0, 0};
  static bool pretes = false;
  if (!pretes) {
    for (byte t = 0; t < 8; t++) empreintes[t] = empreinteTrancheJournal(t);
    pretes = true;
    return;
  }
  for (byte t = 0; t < 8; t++) {
    uint16_t h = empreinteTrancheJournal(t);
    if (h == empreintes[t]) continue;
    empreintes[t] = h;
    int y = 52 + t * 21;
    tft.fillRect(0, y - 2, 240, 19, C_NUIT);   // tranche seule + son separateur
    dessinerTrancheJournal(t, y);
  }
}
