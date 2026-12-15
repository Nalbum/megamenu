#include "capteurs.h"
#include "memoire.h"

// ---------------------------------------------------------------------------
//  DONNEES VIVANTES + SIMULATION
//  Pour passer aux vrais capteurs : ne changer QUE les fonctions simuler*().
// ---------------------------------------------------------------------------
Donnees d;
unsigned long startMillis = 0;
int heureBase = 14, minuteBase = 32;
int8_t regHeure = 14, regMinute = 32;
int8_t regJour = 14, regMois = 12, regAnnee = 26;   // Annee - 2000

const unsigned long MS_SILENCE[] = {60000UL, 120000UL, 300000UL}; // 1/2/5 min

void simulerHorloge() { // Avance l'horloge a partir de la base reglable
  unsigned long ecoule = (millis() - startMillis) / 60000UL;
  unsigned long total = (unsigned long)minuteBase + ecoule;
  d.minute = total % 60;
  d.heure  = (heureBase + total / 60) % 24;
}

void simulerGPS(float t) {
  d.latitude  = 47.500000f + 0.00015f * sin(t / 90.0f);
  d.longitude = -3.000000f + 0.00020f * cos(t / 110.0f);
}

void simulerMeteo(float t) {
  d.vent = 12.0f + 5.0f * sin(t / 11.0f);
  d.angle = 60.0f + 20.0f * sin(t / 17.0f);
  d.directionVent = 245.0f + 25.0f * sin(t / 31.0f);
}

void simulerNavigation(float t) {
  d.vitesse = 4.5f + 1.2f * sin(t / 13.0f);
  d.fond = 8.0f + 6.0f * sin(t / 29.0f);
  d.cap = 210.0f + 10.0f * sin(t / 7.0f);
}

void simulerEnergie(float t) {
  d.v200 = 12.7f + 0.2f * sin(t / 41.0f);
  d.i200 = -4.0f + 6.0f * sin(t / 23.0f);
  d.soc = 82.0f + 3.0f * sin(t / 90.0f);
  d.vMot = 12.8f;
  d.pPV = 60.0f + 20.0f * sin(t / 31.0f);
  d.pEol = 25.0f + 15.0f * sin(t / 9.0f);
}

void simulerMachine(float t) {
  d.tEau = 14.0f + 0.5f * sin(t / 60.0f);
  d.moteur = false;
  d.carburant = 35.0f;
}

void lireDonnees() {
#if SIMULATION_ACTIVEE
  float t = millis() / 1000.0f;
  simulerHorloge(); simulerGPS(t); simulerMeteo(t);
  simulerNavigation(t); simulerEnergie(t); simulerMachine(t);
#endif
}

// ---------------------------------------------------------------------------
//  INSTRUMENTS : table unique en FLASH (PROGMEM).
//  Ajouter un instrument = une ligne ici + un champ dans struct Donnees.
// ---------------------------------------------------------------------------
const char IN_VENT[]    PROGMEM = "VENT";
const char IN_ANGLE[]   PROGMEM = "ANGLE";
const char IN_VITESSE[] PROGMEM = "VITESSE";
const char IN_PROF[]    PROGMEM = "PROFONDEUR";
const char IN_CAP[]     PROGMEM = "CAP";
const char IN_EAU[]     PROGMEM = "EAU";
const char IN_B200[]    PROGMEM = "BATT 200Ah";
const char IN_COUR[]    PROGMEM = "COURANT";
const char IN_CHARGE[]  PROGMEM = "CHARGE";
const char IN_BMOT[]    PROGMEM = "BATT MOTEUR";
const char IN_SOL[]     PROGMEM = "SOLAIRE";
const char IN_EOL[]     PROGMEM = "EOLIEN";
const char UN_ND[]  PROGMEM = "nd";   const char UN_DG[]  PROGMEM = "dg";
const char UN_M[]   PROGMEM = "m";    const char UN_C[]   PROGMEM = "C";
const char UN_V[]   PROGMEM = "V";    const char UN_A[]   PROGMEM = "A";
const char UN_PC[]  PROGMEM = "%";    const char UN_W[]   PROGMEM = "W";
const char UL_ND[]   PROGMEM = "nd";   const char UL_DG[]   PROGMEM = "dg";
const char UL_M[]    PROGMEM = "m";    const char UL_C[]    PROGMEM = "C";
const char UL_VOLT[] PROGMEM = "Volt"; const char UL_AMP[]  PROGMEM = "Amp";
const char UL_PC[]   PROGMEM = "%";    const char UL_WATT[] PROGMEM = "Watt";

float lireVent()   { return d.vent;  }  float lireAngle()  { return d.angle; }
float lireVitesse(){ return d.vitesse;}  float lireFond()   { return d.fond;  }
float lireCap()    { return d.cap;   }  float lireEau()    { return d.tEau;  }
float lireV200()   { return d.v200;  }  float lireCourant(){ return d.i200;  }
float lireCharge() { return d.soc;   }  float lireVMot()   { return d.vMot;  }
float lireSolaire(){ return d.pPV;   }  float lireEolien() { return d.pEol;  }

typedef float (*LireFn)();

struct Instrument {
  const char* nom;
  const char* unite;
  const char* uniteLong;
  byte dec;
  int16_t sDefaut, sMini, sMaxi;
  LireFn lire;
};

const Instrument INST[12] PROGMEM = {
  {IN_VENT,    UN_ND, UL_ND,   1,    250,    0,  600,  &lireVent   },
  {IN_ANGLE,   UN_DG, UL_DG,   0,    900,    0, 3600,  &lireAngle  },
  {IN_VITESSE, UN_ND, UL_ND,   1,     20,    0,  300,  &lireVitesse},
  {IN_PROF,    UN_M,  UL_M,    1,     30,    0, 3600,  &lireFond   },
  {IN_CAP,     UN_DG, UL_DG,   0,   3600,    0, 3600,  &lireCap    },
  {IN_EAU,     UN_C,  UL_C,    1,    800, -100,  500,  &lireEau    },
  {IN_B200,    UN_V,  UL_VOLT, 1,    118,   90,  160,  &lireV200   },
  {IN_COUR,    UN_A,  UL_AMP,  1,    100, -300,  300,  &lireCourant},
  {IN_CHARGE,  UN_PC, UL_PC,   0,    200,    0, 1000,  &lireCharge },
  {IN_BMOT,    UN_V,  UL_VOLT, 1,    118,   90,  160,  &lireVMot   },
  {IN_SOL,     UN_W,  UL_WATT, 0,      0,    0, 5000,  &lireSolaire},
  {IN_EOL,     UN_W,  UL_WATT, 0,      0,    0, 5000,  &lireEolien }
};

float valeurInstrument(byte i) {
  LireFn f = (LireFn)pgm_read_word(&INST[i].lire);
  return f();
}
void lireNomInstrument(byte i, char* buf, byte n) {
  strncpy_P(buf, (const char*)pgm_read_word(&INST[i].nom), n - 1);
  buf[n - 1] = 0;
}
void lireUniteInstrument(byte i, char* buf, byte n) {
  strncpy_P(buf, (const char*)pgm_read_word(&INST[i].unite), n - 1);
  buf[n - 1] = 0;
}
void lireUniteLongInstrument(byte i, char* buf, byte n) {
  strncpy_P(buf, (const char*)pgm_read_word(&INST[i].uniteLong), n - 1);
  buf[n - 1] = 0;
}
byte decimalesInstrument(byte i) { return pgm_read_byte(&INST[i].dec); }
int16_t seuilDefautInstrument(byte i) { return (int16_t)pgm_read_word(&INST[i].sDefaut); }
int16_t seuilMiniInstrument(byte i)   { return (int16_t)pgm_read_word(&INST[i].sMini); }
int16_t seuilMaxiInstrument(byte i)   { return (int16_t)pgm_read_word(&INST[i].sMaxi); }

// ---------------------------------------------------------------------------
//  MOYENNES GLISSANTES
// ---------------------------------------------------------------------------
long moySomme1[12];              // Somme des 60 dernieres secondes
int moyCnt1 = 0;                 // Compteur de la fenetre 1 minute
int16_t moyMinute[12][30];       // 30 dernieres moyennes-minute (fenetre 30 min)
byte moyMinPos = 0, moyMinCount = 0;
int16_t moyDemieHeure[12][6];    // 6 dernieres moyennes-30min (fenetre 3 h)
byte moyDemiPos = 0, moyDemiCount = 0;
byte moyMinutesFermees = 0;
unsigned long tMoyenne = 0;
int16_t minInstrument[12];       // Mini historique (32000 = jamais mesure)
int16_t maxInstrument[12];       // Maxi historique

void initMoyennes() {
  for (byte i = 0; i < 12; i++) {
    moySomme1[i] = 0;
    for (byte k = 0; k < 30; k++) moyMinute[i][k] = 0;
    for (byte k = 0; k < 6; k++) moyDemieHeure[i][k] = 0;
    minInstrument[i] = 32000;
    maxInstrument[i] = -32000;
  }
  moyCnt1 = 0; moyMinPos = 0; moyMinCount = 0;
  moyDemiPos = 0; moyDemiCount = 0; moyMinutesFermees = 0;
}

void cumulerMoyennes() { // Tourne chaque seconde, VEILLE COMPRISE
  for (byte i = 0; i < 12; i++) {
    int v10 = constrain((int)lround(valeurInstrument(i) * 10.0f), -30000, 30000);
    moySomme1[i] += v10;
    if (v10 < minInstrument[i]) minInstrument[i] = v10;
    if (v10 > maxInstrument[i]) maxInstrument[i] = v10;
  }
  moyCnt1++;
  if (moyCnt1 < 60) return;

  for (byte i = 0; i < 12; i++) {
    moyMinute[i][moyMinPos] = (int16_t)constrain((int)(moySomme1[i] / moyCnt1), -32000, 32000);
    moySomme1[i] = 0;
  }
  moyCnt1 = 0;
  moyMinPos = (moyMinPos + 1) % 30;
  if (moyMinCount < 30) moyMinCount++;
  moyMinutesFermees++;

  if (moyMinutesFermees % 30 == 0) {   // Une fenetre de 3 h = 6 tranches de 30 min
    for (byte i = 0; i < 12; i++) {
      long s = 0;
      for (byte k = 0; k < moyMinCount; k++) s += moyMinute[i][k];
      moyDemieHeure[i][moyDemiPos] = (int16_t)constrain((int)(s / moyMinCount), -32000, 32000);
    }
    moyDemiPos = (moyDemiPos + 1) % 6;
    if (moyDemiCount < 6) moyDemiCount++;
  }
}

bool moyenneDispo(byte ins, byte fen) {
  if (ins >= 12) return false;
  if (fen == 0) return moyCnt1 > 0;
  if (fen == 1) return moyMinCount > 0;
  return moyDemiCount > 0;
}

float lireMoyenne(byte ins, byte fen) {
  if (!moyenneDispo(ins, fen)) return 0.0f;
  if (fen == 0) return (moySomme1[ins] / (float)moyCnt1) / 10.0f;
  if (fen == 1) {
    long s = 0;
    for (byte k = 0; k < moyMinCount; k++) s += moyMinute[ins][k];
    return (s / (float)moyMinCount) / 10.0f;
  }
  long s = 0;
  for (byte k = 0; k < moyDemiCount; k++) s += moyDemieHeure[ins][k];
  return (s / (float)moyDemiCount) / 10.0f;
}

void construireMoyennesTxt(byte ins, char* out, size_t n) {
  char a[3][8];
  for (byte f = 0; f < 3; f++) {
    if (moyenneDispo(ins, f)) dtostrf(lireMoyenne(ins, f), 1, 1, a[f]);
    else strcpy(a[f], "--");
  }
  snprintf(out, n, "%s %s %s", a[0], a[1], a[2]);
}

void construireMinMaxTxt(byte ins, char* out, size_t n) {
  if (minInstrument[ins] >= 32000) { strcpy(out, "MIN --  MAX --"); return; }
  char sn[8], sx[8];
  dtostrf(minInstrument[ins] / 10.0f, 1, decimalesInstrument(ins), sn);
  dtostrf(maxInstrument[ins] / 10.0f, 1, decimalesInstrument(ins), sx);
  snprintf(out, n, "MIN %s  MAX %s", sn, sx);
}

// ---- Instantane : le pont vers le bloc memoire ----
void capteursExporterMoyennes(InstantaneMoyennes &out) {
  out.seq = 0;   // Le bloc memoire posera le numero d'ordre
  for (byte i = 0; i < 12; i++) {
    out.moy30[i]  = (int16_t)lround(lireMoyenne(i, 1) * 10.0f);   // 0 si vide
    out.moy180[i] = (int16_t)lround(lireMoyenne(i, 2) * 10.0f);
    out.mins[i] = minInstrument[i];
    out.maxs[i] = maxInstrument[i];
  }
}

void capteursImporterMoyennes(const InstantaneMoyennes &in) {
  for (byte i = 0; i < 12; i++) {
    if (in.mins[i] >= 32000) continue;         // Instrument jamais mesure
    // Fenetre 1 minute : on la laisse se reconstruire toute seule (60 s).
    // Fenetre 30 min : on "tapisse" les 30 cases avec la valeur restauree,
    // les nouvelles minutes la dilueront progressivement.
    for (byte k = 0; k < 30; k++) moyMinute[i][k] = in.moy30[i];
    moyMinPos = 0; moyMinCount = 30;
    for (byte k = 0; k < 6; k++) moyDemieHeure[i][k] = in.moy180[i];
    moyDemiPos = 0; moyDemiCount = 6;
    minInstrument[i] = in.mins[i];
    maxInstrument[i] = in.maxs[i];
  }
}

// ---------------------------------------------------------------------------
//  ALARMES : logique pure
// ---------------------------------------------------------------------------
bool caleBab = false, caleTri = false;
bool silenceAlarmeJusquaNouvelle = false;
unsigned long finSilenceAlarme = 0;
bool alarmeAcquitee = false;
int8_t alerteRecente = -1;
int masqueAlarmePrecedent = 0;

bool enAlerte(byte i) {
  if (i >= 12 || !(courant->alarmesMasque & (1U << i))) return false;
  float seuil = courant->seuilAlarme[i] / 10.0f;
  float v = valeurInstrument(i);
  return (courant->seuilBasMasque & (1U << i)) ? (v < seuil) : (v > seuil);
}

int causeAlarme() {
  int m = 0;
  if (caleBab || caleTri) m |= 1;
  for (byte i = 0; i < 12; i++) if (enAlerte(i)) m |= (1 << (i + 1));
  return m;
}

bool popupAlarmeVisible() {
  return courant->alarmesActives && (causeAlarme() != 0) && !silenceAlarmeJusquaNouvelle;
}

void basculerSilenceAlarme() {
  if (silenceAlarmeJusquaNouvelle) {
    silenceAlarmeJusquaNouvelle = false;
    finSilenceAlarme = 0;
    alarmeAcquitee = false;
  } else {
    silenceAlarmeJusquaNouvelle = true;
    finSilenceAlarme = millis() + MS_SILENCE[courant->delaiSilence];
    alarmeAcquitee = true;
  }
}
