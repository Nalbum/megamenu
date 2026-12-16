#include "capteurs.h"
#include "memoire.h"
#include "i2c_capteurs.h"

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
  // v63 : les SECONDES existent (journal des alarmes horodate a h:m:s).
  unsigned long totSec = (millis() - startMillis) / 1000UL;
  d.seconde = totSec % 60;
  unsigned long total = (unsigned long)minuteBase + totSec / 60;
  d.minute = total % 60;
  d.heure  = (heureBase + total / 60) % 24;
}

void simulerGPS(float t) {
  d.latitude  = 47.500000f + 0.00015f * sin(t / 90.0f);
  d.longitude = -3.000000f + 0.00020f * cos(t / 110.0f);
}

// v63 : OSCILLATIONS AMPLIFIEES pour les essais. Les valeurs balayent de
// larges plages (fortes <-> faibles) et croisent regulierement les seuils
// d'alarme par defaut : vent > 25 nd, fond < 3 m, batterie < 11,8 V, etc.
// Les periodes restent etalees pour que les alertes se declenchent l'une
// apres l'autre, pas toutes en meme temps.
void simulerMeteo(float t) {
  d.vent = 15.0f + 12.0f * sin(t / 9.0f);           // 3..27 nd : franchit 25
  d.angle = 90.0f + 80.0f * sin(t / 13.0f);         // 10..170 deg
  d.directionVent = 245.0f + 60.0f * sin(t / 23.0f);
}

void simulerNavigation(float t) {
  d.vitesse = 4.5f + 3.5f * sin(t / 11.0f);         // 1..8 nd
  d.fond = 9.0f + 7.5f * sin(t / 17.0f);            // 1.5..16.5 m : passe sous 3
  d.cap = 210.0f + 25.0f * sin(t / 7.0f);
}

void simulerEnergie(float t) {
  d.v200 = 12.5f + 1.1f * sin(t / 19.0f);           // 11.4..13.6 V : passe sous 11.8
  d.i200 = -2.0f + 9.0f * sin(t / 14.0f);           // -11..7 A
  d.soc = 60.0f + 25.0f * sin(t / 47.0f);           // 35..85 %
  d.vMot = 12.8f;
  d.pPV = 60.0f + 55.0f * sin(t / 21.0f);           // 5..115 W
  d.pEol = 25.0f + 24.0f * sin(t / 8.0f);           // 1..49 W
}

void simulerMachine(float t) {
  d.tEau = 14.0f + 0.5f * sin(t / 60.0f);
  d.moteur = false;
  d.carburant = 35.0f;
}

// ---------------------------------------------------------------------------
//  NOUVEAU v60 : capteurs NMEA 2000 simules (20 fonctions supplementaires).
//  Chaque PGN du bus est remplace par une valeur fictive plausible : le jour
//  ou le vrai bus sera branche, seule cette fonction changera.
// ---------------------------------------------------------------------------
void simulerNMEA2000(float t) {
  // PGN 127488/127489 : moteur (RPM, temperature, pression huile, alternateur)
  d.rpm   = 1500.0f + 400.0f * sin(t / 13.0f);
  d.tMot  = 78.0f + 4.0f * sin(t / 97.0f);
  d.pHuil = 3.2f + 0.4f * sin(t / 29.0f);
  d.vAlt  = 14.2f + 0.2f * sin(t / 37.0f);
  // PGN 130310/130311/130312 : meteo et ambiance
  d.tAir  = 18.0f + 3.0f * sin(t / 230.0f);
  d.pAtmo = 1013.0f + 6.0f * sin(t / 310.0f);
  d.humi  = 65.0f + 8.0f * sin(t / 140.0f);
  d.tFri  = 4.0f + 1.5f * sin(t / 180.0f);
  // PGN 127505 : niveaux de liquides
  d.eauPot = 70.0f + 15.0f * sin(t / 400.0f);
  // PGN 127245/127257 : safran, gite, tangage
  d.saf  = 10.0f * sin(t / 23.0f);
  d.gite = 12.0f * sin(t / 21.0f);
  d.tang = 4.0f * sin(t / 15.0f);
  // PGN 128275 : loch (distance totale cumulee, ~4.5 nd moyens)
  d.logm = 1240.0f + t * 0.00125f;
  // PGN 129291 : derive (courant)
  d.derive = 0.8f + 0.5f * sin(t / 45.0f);
  // PGN 127508 : temperature batteries
  d.tBat = 28.0f + 2.0f * sin(t / 260.0f);
  // Courants solaire / eolien (coherents avec les puissances simulees)
  d.iPV  = d.pPV / (d.v200 > 1.0f ? d.v200 : 12.0f);
  d.iEol = d.pEol / (d.v200 > 1.0f ? d.v200 : 12.0f);
  // PGN 130577 : route fond (COG) ; PGN 130306 : vent vrai
  d.route    = d.cap + 5.0f * sin(t / 17.0f);
  d.ventVrai = 14.0f + 6.0f * sin(t / 23.0f);
}

void lireDonnees() {
#if SIMULATION_ACTIVEE
  float t = millis() / 1000.0f;
  simulerHorloge(); simulerGPS(t); simulerMeteo(t);
  simulerNavigation(t); simulerEnergie(t); simulerMachine(t);
  simulerNMEA2000(t);
#endif
  capteursI2C_tic();    // v74b : DS3231/BMP180 presentes -> ils ecrasent la simu
}

// ---------------------------------------------------------------------------
//  INSTRUMENTS : table unique en FLASH (PROGMEM).
//  Ajouter une fonction = une ligne ici + un champ dans struct Donnees.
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
const char IN_RPM[]     PROGMEM = "RPM";
const char IN_TMOT[]    PROGMEM = "TMOTEUR";
const char IN_HUILE[]   PROGMEM = "HUILE";
const char IN_VALT[]    PROGMEM = "VALT";
const char IN_TAIR[]    PROGMEM = "TAIR";
const char IN_BARO[]    PROGMEM = "BARO";
const char IN_HUMI[]    PROGMEM = "HUMID";
const char IN_TFRI[]    PROGMEM = "TFRIGO";
const char IN_EAUP[]    PROGMEM = "EAUPOT";
const char IN_CARB[]    PROGMEM = "CARBURANT";
const char IN_SAF[]     PROGMEM = "SAFRAN";
const char IN_GITE[]    PROGMEM = "GITE";
const char IN_TANG[]    PROGMEM = "TANGAGE";
const char IN_LOG[]     PROGMEM = "LOG";
const char IN_DERI[]    PROGMEM = "DERIVE";
const char IN_TBATT[]   PROGMEM = "TBATT";
const char IN_ISOL[]    PROGMEM = "COUR SOL";
const char IN_IEOL[]    PROGMEM = "COUR EOL";
const char IN_ROUTE[]   PROGMEM = "ROUTE";
const char IN_VVRAI[]   PROGMEM = "VENTVRAI";

const char UN_ND[]  PROGMEM = "nd";   const char UN_DG[]  PROGMEM = "dg";
const char UN_M[]   PROGMEM = "m";    const char UN_C[]   PROGMEM = "C";
const char UN_V[]   PROGMEM = "V";    const char UN_A[]   PROGMEM = "A";
const char UN_PC[]  PROGMEM = "%";    const char UN_W[]   PROGMEM = "W";
const char UN_RPM[] PROGMEM = "rpm";  const char UN_BAR[] PROGMEM = "bar";
const char UN_HPA[] PROGMEM = "hPa";  const char UN_NM[]  PROGMEM = "nm";

const char UL_ND[]   PROGMEM = "nd";   const char UL_DG[]   PROGMEM = "dg";
const char UL_M[]    PROGMEM = "m";    const char UL_C[]    PROGMEM = "C";
const char UL_VOLT[] PROGMEM = "Volt"; const char UL_AMP[]  PROGMEM = "Amp";
const char UL_PC[]   PROGMEM = "%";    const char UL_WATT[] PROGMEM = "Watt";
const char UL_RPM[]  PROGMEM = "tr/mn";const char UL_BAR[]  PROGMEM = "bar";
const char UL_HPA[]  PROGMEM = "hPa";  const char UL_NM[]   PROGMEM = "milles";

float lireVent()   { return d.vent;  }  float lireAngle()  { return d.angle; }
float lireVitesse(){ return d.vitesse;}  float lireFond()   { return d.fond;  }
float lireCap()    { return d.cap;   }  float lireEau()    { return d.tEau;  }
float lireV200()   { return d.v200;  }  float lireCourant(){ return d.i200;  }
float lireCharge() { return d.soc;   }  float lireVMot()   { return d.vMot;  }
float lireSolaire(){ return d.pPV;   }  float lireEolien() { return d.pEol;  }
float lireRpm()    { return d.rpm;   }  float lireTMot()   { return d.tMot;  }
float lireHuil()   { return d.pHuil; }  float lireVAlt()   { return d.vAlt;  }
float lireTAir()   { return d.tAir;  }  float lireAtmo()   { return d.pAtmo; }
float lireHumi()   { return d.humi;  }  float lireTFri()   { return d.tFri;  }
float lireEAuP()   { return d.eauPot;}  float lireSaf()    { return d.saf;   }
float lireGite()   { return d.gite;  }  float lireTang()   { return d.tang;  }
float lireLog()    { return d.logm;  }  float lireDeri()   { return d.derive;}
float lireTBatt()  { return d.tBat;  }  float lireIPV()    { return d.iPV;   }
float lireIEol()   { return d.iEol;  }  float lireRoute()  { return d.route; }
float lireVVrai()  { return d.ventVrai; }

typedef float (*LireFn)();

struct Instrument {
  const char* nom;
  const char* unite;
  const char* uniteLong;
  byte dec;
  int16_t sDefaut, sMini, sMaxi;
  LireFn lire;
};

const Instrument INST[NB_FONCTIONS] PROGMEM = {
  // --- 12 fonctions historiques ---
  {IN_VENT,    UN_ND,  UL_ND,   1,   250,     0,   600,  &lireVent   },
  {IN_ANGLE,   UN_DG,  UL_DG,   0,   900,     0,  3600,  &lireAngle  },
  {IN_VITESSE, UN_ND,  UL_ND,   1,    20,     0,   300,  &lireVitesse},
  {IN_PROF,    UN_M,   UL_M,    1,    30,     0,  3600,  &lireFond   },
  {IN_CAP,     UN_DG,  UL_DG,   0,  3600,     0,  3600,  &lireCap    },
  {IN_EAU,     UN_C,   UL_C,    1,   800,  -100,   500,  &lireEau    },
  {IN_B200,    UN_V,   UL_VOLT, 1,   118,    90,   160,  &lireV200   },
  {IN_COUR,    UN_A,   UL_AMP,  1,   100,  -300,   300,  &lireCourant},
  {IN_CHARGE,  UN_PC,  UL_PC,   0,   200,     0,  1000,  &lireCharge },
  {IN_BMOT,    UN_V,   UL_VOLT, 1,   118,    90,   160,  &lireVMot   },
  {IN_SOL,     UN_W,   UL_WATT, 0,     0,     0,  5000,  &lireSolaire},
  {IN_EOL,     UN_W,   UL_WATT, 0,     0,     0,  5000,  &lireEolien },
  // --- 20 fonctions NMEA 2000 simulees ---
  {IN_RPM,   UN_RPM, UL_RPM,   0,  3000,     0,  6000,  &lireRpm    },
  {IN_TMOT,  UN_C,   UL_C,     0,   900,     0,  1500,  &lireTMot   },
  {IN_HUILE, UN_BAR, UL_BAR,   1,    10,     0,   100,  &lireHuil   },
  {IN_VALT,  UN_V,   UL_VOLT,  1,   135,   100,   180,  &lireVAlt   },
  {IN_TAIR,  UN_C,   UL_C,     0,   400,  -100,   600,  &lireTAir   },
  {IN_BARO,  UN_HPA, UL_HPA,   0,   980,   900,  1100,  &lireAtmo   },
  {IN_HUMI,  UN_PC,  UL_PC,    0,   900,     0,  1000,  &lireHumi   },
  {IN_TFRI,  UN_C,   UL_C,     1,    80,  -200,   300,  &lireTFri   },
  {IN_EAUP,  UN_PC,  UL_PC,    0,   200,     0,  1000,  &lireEAuP   },
  {IN_CARB,  UN_PC,  UL_PC,    0,   150,     0,  1000,  0           },
  {IN_SAF,   UN_DG,  UL_DG,    0,   350,     0,   900,  &lireSaf    },
  {IN_GITE,  UN_DG,  UL_DG,    0,   300,     0,   900,  &lireGite   },
  {IN_TANG,  UN_DG,  UL_DG,    0,   150,     0,   500,  &lireTang   },
  {IN_LOG,   UN_NM,  UL_NM,    1,     0,     0, 30000,  &lireLog    },
  {IN_DERI,  UN_ND,  UL_ND,    1,    30,     0,   100,  &lireDeri   },
  {IN_TBATT, UN_C,   UL_C,     0,   450,     0,   600,  &lireTBatt  },
  {IN_ISOL,  UN_A,   UL_AMP,   1,     0,  -300,   300,  &lireIPV    },
  {IN_IEOL,  UN_A,   UL_AMP,   1,     0,  -300,   300,  &lireIEol   },
  {IN_ROUTE, UN_DG,  UL_DG,    0,  3600,     0,  3600,  &lireRoute  },
  {IN_VVRAI, UN_ND,  UL_ND,    1,   300,     0,   600,  &lireVVrai  }
};

// v70b : GARDE-FOU SUR TOUTES LES FONCTIONS INDEXEES. Un appel avec un index
// invalide (ex : cellule vide -> -1 -> 255 en byte) lisait HORS du tableau
// PROGMEM : le pointeur de lecture devenait n'importe quoi et son appel
// figeait le Mega. La redondance est ici, a la source.
float valeurInstrument(byte i) {
  if (i >= NB_FONCTIONS) return 0.0f;
  LireFn f = (LireFn)pgm_read_word(&INST[i].lire);
  if (!f) return d.carburant;        // CARBURANT lit directement la donnee
  return f();
}
void lireNomInstrument(byte i, char* buf, byte n) {
  if (i >= NB_FONCTIONS || n < 2) { if (n) { buf[0] = '?'; buf[1] = 0; } return; }
  strncpy_P(buf, (const char*)pgm_read_word(&INST[i].nom), n - 1);
  buf[n - 1] = 0;
}
void lireUniteInstrument(byte i, char* buf, byte n) {
  if (i >= NB_FONCTIONS || n < 2) { if (n) { buf[0] = 0; } return; }
  strncpy_P(buf, (const char*)pgm_read_word(&INST[i].unite), n - 1);
  buf[n - 1] = 0;
}
void lireUniteLongInstrument(byte i, char* buf, byte n) {
  if (i >= NB_FONCTIONS || n < 2) { if (n) { buf[0] = 0; } return; }
  strncpy_P(buf, (const char*)pgm_read_word(&INST[i].uniteLong), n - 1);
  buf[n - 1] = 0;
}
byte decimalesInstrument(byte i) {
  if (i >= NB_FONCTIONS) return 1;
  return pgm_read_byte(&INST[i].dec);
}
int16_t seuilDefautInstrument(byte i) {
  if (i >= NB_FONCTIONS) return 0;
  return (int16_t)pgm_read_word(&INST[i].sDefaut);
}
int16_t seuilMiniInstrument(byte i) {
  if (i >= NB_FONCTIONS) return -32000;
  return (int16_t)pgm_read_word(&INST[i].sMini);
}
int16_t seuilMaxiInstrument(byte i) {
  if (i >= NB_FONCTIONS) return 32000;
  return (int16_t)pgm_read_word(&INST[i].sMaxi);
}

// ---------------------------------------------------------------------------
//  MOYENNES GLISSANTES (toutes les NB_FONCTIONS fonctions)
// ---------------------------------------------------------------------------
long moySomme1[NB_FONCTIONS];              // Somme des 60 dernieres secondes
int moyCnt1 = 0;                           // Compteur de la fenetre 1 minute
int16_t moyMinute[NB_FONCTIONS][30];       // 30 dernieres moyennes-minute
byte moyMinPos = 0, moyMinCount = 0;
int16_t moyDemieHeure[NB_FONCTIONS][6];    // 6 dernieres moyennes-30min (3 h)
byte moyDemiPos = 0, moyDemiCount = 0;
byte moyMinutesFermees = 0;
unsigned long tMoyenne = 0;
int16_t minInstrument[NB_FONCTIONS];       // Mini historique (32000 = jamais)
int16_t maxInstrument[NB_FONCTIONS];       // Maxi historique

void initMoyennes() {
  for (byte i = 0; i < NB_FONCTIONS; i++) {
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
  for (byte i = 0; i < NB_FONCTIONS; i++) {
    int v10 = constrain((int)lround(valeurInstrument(i) * 10.0f), -30000, 30000);
    moySomme1[i] += v10;
    if (v10 < minInstrument[i]) minInstrument[i] = v10;
    if (v10 > maxInstrument[i]) maxInstrument[i] = v10;
  }
  moyCnt1++;
  if (moyCnt1 < 60) return;

  for (byte i = 0; i < NB_FONCTIONS; i++) {
    moyMinute[i][moyMinPos] = (int16_t)constrain((int)(moySomme1[i] / moyCnt1), -32000, 32000);
    moySomme1[i] = 0;
  }
  moyCnt1 = 0;
  moyMinPos = (moyMinPos + 1) % 30;
  if (moyMinCount < 30) moyMinCount++;
  moyMinutesFermees++;

  if (moyMinutesFermees % 30 == 0) {   // Une fenetre de 3 h = 6 tranches de 30 min
    for (byte i = 0; i < NB_FONCTIONS; i++) {
      long s = 0;
      for (byte k = 0; k < moyMinCount; k++) s += moyMinute[i][k];
      moyDemieHeure[i][moyDemiPos] = (int16_t)constrain((int)(s / moyMinCount), -32000, 32000);
    }
    moyDemiPos = (moyDemiPos + 1) % 6;
    if (moyDemiCount < 6) moyDemiCount++;
  }
}

bool moyenneDispo(byte ins, byte fen) {
  if (ins >= NB_FONCTIONS) return false;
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
  if (ins >= NB_FONCTIONS || minInstrument[ins] >= 32000) { strcpy(out, "MIN --  MAX --"); return; }
  char sn[8], sx[8];
  dtostrf(minInstrument[ins] / 10.0f, 1, decimalesInstrument(ins), sn);
  dtostrf(maxInstrument[ins] / 10.0f, 1, decimalesInstrument(ins), sx);
  snprintf(out, n, "MIN %s  MAX %s", sn, sx);
}

// ---- Instantane : le pont vers le bloc memoire ----
void capteursExporterMoyennes(InstantaneMoyennes &out) {
  out.seq = 0;   // Le bloc memoire posera le numero d'ordre
  for (byte i = 0; i < NB_FONCTIONS; i++) {
    out.moy30[i]  = (int16_t)lround(lireMoyenne(i, 1) * 10.0f);   // 0 si vide
    out.moy180[i] = (int16_t)lround(lireMoyenne(i, 2) * 10.0f);
    out.mins[i] = minInstrument[i];
    out.maxs[i] = maxInstrument[i];
  }
}

void capteursImporterMoyennes(const InstantaneMoyennes &in) {
  for (byte i = 0; i < NB_FONCTIONS; i++) {
    if (i >= NB_FONCTIONS || in.mins[i] >= 32000) continue;  // Jamais mesuree
    // Fenetre 1 minute : on la laisse se reconstruire toute seule (60 s).
    // Fenetre 30 min : on "tapisse" les 30 cases avec la valeur restauree,
    // les nouvelles minutes la dilueront progressivement.
    for (byte k = 0; k < 30; k++) moyMinute[i][k] = in.moy30[i];
    if (i == 0) { moyMinPos = 0; moyMinCount = 30; }
    for (byte k = 0; k < 6; k++) moyDemieHeure[i][k] = in.moy180[i];
    if (i == 0) { moyDemiPos = 0; moyDemiCount = 6; }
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
uint32_t masqueAlarmePrecedent = 0;

// v74a : HYSTERESIS — une alarme declenchee reste ACCROCHEE tant que la
// valeur n'est pas rentree de 10 % au-dela du seuil. Une valeur qui oscille
// au ras du seuil ne fait plus sonner/eteindre l'alarme en rafale.
static uint32_t alertesAccrochees = 0;

void reinitialiserHysteresis() { alertesAccrochees = 0; }

bool enAlerte(byte i) {
  if (i >= NB_FONCTIONS) return false;
  uint32_t bit = 1UL << i;
  if (!(courant->masqueFonctions & bit)) { alertesAccrochees &= ~bit; return false; }
  if (!(courant->alarmesMasque & bit))   { alertesAccrochees &= ~bit; return false; }
  // v72r : POSITIF coche = l'alarme change de SENS pour cette fonction :
  // plus JAMAIS d'alerte negative (popup, journal, alarmes en cours). Le
  // depassement positif s'affiche en bleu + bandeau POSITIF de la page
  // ALERTES, ce n'est pas une alarme.
  if (courant->seuilPosMasque & bit)     { alertesAccrochees &= ~bit; return false; }
  float seuil = courant->seuilAlarme[i] / 10.0f;
  float v = valeurInstrument(i);
  bool bas = (courant->seuilBasMasque & bit) != 0;
  bool depasse = bas ? (v < seuil) : (v > seuil);
  if (depasse) { alertesAccrochees |= bit; return true; }
  float marge = fabsf(seuil) * 0.10f;      // 0 si seuil nul : pas d'hysteresis
  bool rentree = bas ? (v > seuil + marge) : (v < seuil - marge);
  if (rentree) alertesAccrochees &= ~bit;
  return (alertesAccrochees & bit) != 0;
}

// v74a : TENDANCE — variation sur les 10 dernieres minutes (moyennes-minute
// deja en RAM, aucun cout). +1 = monte nettement, -1 = descend, 0 = stable
// ou historique insuffisant. Sert aux fleches des cartes, sans alarme.
int8_t tendanceInstrument(byte i) {
  if (i >= NB_FONCTIONS || moyMinCount < 11) return 0;
  int16_t recente  = moyMinute[i][(byte)((moyMinPos + 29) % 30)];
  int16_t ancienne = moyMinute[i][(byte)((moyMinPos + 19) % 30)];
  int16_t delta = (int16_t)(recente - ancienne);
  if (delta > 9)  return 1;    // plus de ~0,9 unite en 10 minutes
  if (delta < -9) return -1;
  return 0;
}

uint32_t causeAlarme() {           // Un bit par fonction, SANS les cales
  uint32_t m = 0;
  for (byte i = 0; i < NB_FONCTIONS; i++) if (enAlerte(i)) m |= (1UL << i);
  return m;
}

// ---------------------------------------------------------------------------
//  v72h : SEUIL POSITIF — meme valeur que le seuil d'alarme, SENS OPPOSE.
//  Alarme "sous 11,8 V" -> positif atteint quand la valeur passe AU-DESSUS de
//  11,8 V. Ce n'est PAS une alerte : la valeur s'affiche en bleu et une
//  notification positive silencieuse apparait 4 s (interface).
// ---------------------------------------------------------------------------
bool seuilPosAtteint(byte i) {
  if (i >= NB_FONCTIONS) return false;
  if (!(courant->masqueFonctions & (1UL << i))) return false; // Fonction desactivee
  if (!(courant->seuilPosMasque & (1UL << i))) return false;  // Positif non active
  float seuil = courant->seuilAlarme[i] / 10.0f;
  float v = valeurInstrument(i);
  return (courant->seuilBasMasque & (1UL << i)) ? (v > seuil) : (v < seuil);
}

uint32_t causePositif() {          // Un bit par fonction au seuil positif
  uint32_t m = 0;
  for (byte i = 0; i < NB_FONCTIONS; i++) if (seuilPosAtteint(i)) m |= (1UL << i);
  return m;
}

bool alerteCales() { return caleBab || caleTri; }
bool alerteQuelconque() { return alerteCales() || (causeAlarme() != 0); }

bool popupAlarmeVisible() {
  return courant->alarmesActives && alerteQuelconque() && !silenceAlarmeJusquaNouvelle;
}

