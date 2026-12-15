// ============================================================================
//  BLOC JOURNAL DES ALARMES - implementation (v63)
//  Tampon circulaire en RAM. L'horodatage lit la donnee vivante (bloc
//  capteurs) ; aucune sauvegarde EEPROM demandee par l'utilisateur.
// ============================================================================
#include "journal.h"
#include "capteurs.h"

static EntreeJournal entrees[JOURNAL_ALARMES_MAX];
static byte tete = 0;      // Prochain emplacement a ecrire
static byte nombre = 0;    // Entrees valides (0..10)

void journalAlarmesAjouter(int8_t fon, bool sousSeuil, float valeur) {
  EntreeJournal &e = entrees[tete];
  e.heure = d.heure; e.minute = d.minute; e.seconde = d.seconde;
  e.fon = fon;
  e.sousSeuil = sousSeuil ? 1 : 0;
  e.val10 = (int16_t)lround(valeur * 10.0f);
  tete = (tete + 1) % JOURNAL_ALARMES_MAX;
  if (nombre < JOURNAL_ALARMES_MAX) nombre++;
}

void journalAlarmesVider() { tete = 0; nombre = 0; }

byte journalAlarmesNombre() { return nombre; }

// i = 0 -> la plus recente ; i = nombre-1 -> la plus ancienne.
const EntreeJournal& journalAlarmesEntree(byte i) {
  if (i >= nombre) i = nombre - 1;
  byte index = (byte)((tete + JOURNAL_ALARMES_MAX - 1 - i) % JOURNAL_ALARMES_MAX);
  return entrees[index];
}

// ---------------------------------------------------------------------------
//  v72s : JOURNAL DES DEPASSEMENTS POSITIFS — meme tampon circulaire (10 max,
//  on ecrase la plus ancienne), SEPARÉ du journal des alarmes rouges.
static EntreeJournal positifs[JOURNAL_ALARMES_MAX];
static byte tetePos = 0;     // Prochain emplacement a ecrire
static byte nombrePos = 0;   // Entrees valides (0..10)

void journalPositifAjouter(int8_t fon, float valeur) {
  EntreeJournal &e = positifs[tetePos];
  e.heure = d.heure; e.minute = d.minute; e.seconde = d.seconde;
  e.fon = fon;
  e.sousSeuil = 0;
  e.val10 = (int16_t)lround(valeur * 10.0f);
  tetePos = (tetePos + 1) % JOURNAL_ALARMES_MAX;
  if (nombrePos < JOURNAL_ALARMES_MAX) nombrePos++;
}

void journalPositifVider() { tetePos = 0; nombrePos = 0; }

byte journalPositifNombre() { return nombrePos; }

const EntreeJournal& journalPositifEntree(byte i) {
  if (i >= nombrePos) i = nombrePos - 1;
  byte index = (byte)((tetePos + JOURNAL_ALARMES_MAX - 1 - i) % JOURNAL_ALARMES_MAX);
  return positifs[index];
}
