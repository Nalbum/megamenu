// ============================================================================
//  BLOC JOURNAL DES ALARMES - implementation (v63, v72t)
//  Tampon circulaire en RAM. L'horodatage lit la donnee vivante (bloc
//  capteurs) ; aucune sauvegarde EEPROM demandee par l'utilisateur.
//  v72t : HORODATAGE SANS DOUBLONS — une seule entree par (fonction, jour,
//  tranche de 3 h). Une valeur PLUS severe (nouveau max/min selon le sens)
//  remplace l'entree (valeur + heure) ; sinon rien. Nouvelle ligne seulement
//  si la fonction n'a rien dans la tranche, ou a la tranche suivante.
// ============================================================================
#include "journal.h"
#include "capteurs.h"

extern int8_t modeActuel;   // 0=Basic, 1=MEM 1, 2=MEM 2 (memoire.cpp)

// v72u : chaque memoire (B/1/2) a SES journaux ; on ecrit/lit toujours dans
// celle qui est selectionnee.
static byte memCourante() {
  int8_t m = modeActuel;
  if (m < 0) m = 0;
  if (m > 2) m = 2;
  return (byte)m;
}

static byte tranche3h() { return d.heure / 3; }

static bool plusSevere(int16_t v, int16_t ref, bool max) {
  return max ? (v > ref) : (v < ref);
}

// ---------------------------------------------------------------------------
//  JOURNAL DES ALARMES (rouges)
// ---------------------------------------------------------------------------
static EntreeJournal entrees[3][JOURNAL_ALARMES_MAX];   // v72u : par memoire
static byte tete[3];
static byte nombre[3];

void journalAlarmesAjouter(int8_t fon, bool sousSeuil, float valeur) {
  byte m = memCourante();
  EntreeJournal &e = entrees[m][tete[m]];
  e.heure = d.heure; e.minute = d.minute; e.seconde = d.seconde;
  e.jour = d.jour;
  e.fon = fon;
  e.sousSeuil = sousSeuil ? 1 : 0;
  e.val10 = (int16_t)lround(valeur * 10.0f);
  tete[m] = (byte)((tete[m] + 1) % JOURNAL_ALARMES_MAX);
  if (nombre[m] < JOURNAL_ALARMES_MAX) nombre[m]++;
}

void journalAlarmesVider() { byte m = memCourante(); tete[m] = 0; nombre[m] = 0; }

byte journalAlarmesNombre() { return nombre[memCourante()]; }

// i = 0 -> la plus recente ; i = nombre-1 -> la plus ancienne.
const EntreeJournal& journalAlarmesEntree(byte i) {
  byte m = memCourante();
  if (i >= nombre[m]) i = nombre[m] - 1;
  byte index = (byte)((tete[m] + JOURNAL_ALARMES_MAX - 1 - i) % JOURNAL_ALARMES_MAX);
  return entrees[m][index];
}

bool journalAlarmesEnregistrer(int8_t fon, bool sousSeuil, float valeur) {
  int16_t v10 = (int16_t)lround(valeur * 10.0f);
  byte m = memCourante();
  for (byte i = 0; i < nombre[m]; i++) {
    EntreeJournal& e = entrees[m][i];
    if (e.fon == fon && e.jour == d.jour && (e.heure / 3) == tranche3h()) {
      if (!plusSevere(v10, e.val10, !sousSeuil)) return false;
      e.val10 = v10;
      e.heure = d.heure; e.minute = d.minute; e.seconde = d.seconde;
      return true;
    }
  }
  journalAlarmesAjouter(fon, sousSeuil, valeur);
  return true;
}

// ---------------------------------------------------------------------------
//  v72s : JOURNAL DES DEPASSEMENTS POSITIFS — meme tampon circulaire (10 max,
//  on ecrase la plus ancienne), SEPARÉ du journal des alarmes rouges.
// ---------------------------------------------------------------------------
static EntreeJournal positifs[3][JOURNAL_ALARMES_MAX];  // v72u : par memoire
static byte tetePos[3];
static byte nombrePos[3];

void journalPositifAjouter(int8_t fon, float valeur) {
  byte m = memCourante();
  EntreeJournal &e = positifs[m][tetePos[m]];
  e.heure = d.heure; e.minute = d.minute; e.seconde = d.seconde;
  e.jour = d.jour;
  e.fon = fon;
  e.sousSeuil = 0;
  e.val10 = (int16_t)lround(valeur * 10.0f);
  tetePos[m] = (byte)((tetePos[m] + 1) % JOURNAL_ALARMES_MAX);
  if (nombrePos[m] < JOURNAL_ALARMES_MAX) nombrePos[m]++;
}

void journalPositifVider() { byte m = memCourante(); tetePos[m] = 0; nombrePos[m] = 0; }

byte journalPositifNombre() { return nombrePos[memCourante()]; }

const EntreeJournal& journalPositifEntree(byte i) {
  byte m = memCourante();
  if (i >= nombrePos[m]) i = nombrePos[m] - 1;
  byte index = (byte)((tetePos[m] + JOURNAL_ALARMES_MAX - 1 - i) % JOURNAL_ALARMES_MAX);
  return positifs[m][index];
}

bool journalPositifEnregistrer(int8_t fon, float valeur, bool sensHaut) {
  int16_t v10 = (int16_t)lround(valeur * 10.0f);
  byte m = memCourante();
  for (byte i = 0; i < nombrePos[m]; i++) {
    EntreeJournal& e = positifs[m][i];
    if (e.fon == fon && e.jour == d.jour && (e.heure / 3) == tranche3h()) {
      if (!plusSevere(v10, e.val10, sensHaut)) return false;
      e.val10 = v10;
      e.heure = d.heure; e.minute = d.minute; e.seconde = d.seconde;
      return true;
    }
  }
  journalPositifAjouter(fon, valeur);
  return true;
}
