#include "capteurs.h"
#include "memoire.h"
#include "i2c_capteurs.h"
#include "nmea_passerelle.h"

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

// v74d : les six anciens simulateurs (GPS, meteo, navigation, energie,
// machine, NMEA2000) sont remplaces par le bloc nmea_passerelle.cpp —
// une passerelle serie simulee aux dynamiques coherentes et aleatoires.
// simulerHorloge() reste ici : la RTC (v74b) l'ecrase quand elle repond.

void lireDonnees() {
#if SIMULATION_ACTIVEE
  simulerHorloge();
  passerelleTic();      // v74d : passerelle simulee (dynamiques realistes)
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
// v75a : catalogue NMEA 2000 (15 nouveaux instruments)
const char IN_XTE[]     PROGMEM = "XTE";
const char IN_WPT[]     PROGMEM = "WAYPOINT";
const char IN_BARRE[]   PROGMEM = "BARRE";
const char IN_TAUX[]    PROGMEM = "TAUXROT";
const char IN_DECL[]    PROGMEM = "DECLINA";
const char IN_CONSO[]   PROGMEM = "CONSO";
const char IN_CARBT[]   PROGMEM = "TOTCARB";
const char IN_CHARG[]   PROGMEM = "CHARGEUR";
const char IN_ONDUL[]   PROGMEM = "ONDULEUR";
const char IN_UAC[]     PROGMEM = "AC ENTREE";
const char IN_UOND[]    PROGMEM = "AC SORTIE";
const char IN_PAC[]     PROGMEM = "PUISS AC";
const char IN_AIS[]     PROGMEM = "AIS";
const char IN_CPA[]     PROGMEM = "CPA";
const char IN_TCPA[]    PROGMEM = "TCPA";

const char UN_ND[]  PROGMEM = "nd";   const char UN_DG[]  PROGMEM = "dg";
const char UN_M[]   PROGMEM = "m";    const char UN_C[]   PROGMEM = "C";
const char UN_V[]   PROGMEM = "V";    const char UN_A[]   PROGMEM = "A";
const char UN_PC[]  PROGMEM = "%";    const char UN_W[]   PROGMEM = "W";
const char UN_RPM[] PROGMEM = "rpm";  const char UN_BAR[] PROGMEM = "bar";
const char UN_HPA[] PROGMEM = "hPa";  const char UN_NM[]  PROGMEM = "nm";
const char UN_LH[]  PROGMEM = "L/h";  const char UN_L[]   PROGMEM = "L";
const char UN_MIN[] PROGMEM = "min";

const char UL_ND[]   PROGMEM = "nd";   const char UL_DG[]   PROGMEM = "dg";
const char UL_M[]    PROGMEM = "m";    const char UL_C[]    PROGMEM = "C";
const char UL_VOLT[] PROGMEM = "Volt"; const char UL_AMP[]  PROGMEM = "Amp";
const char UL_PC[]   PROGMEM = "%";    const char UL_WATT[] PROGMEM = "Watt";
const char UL_RPM[]  PROGMEM = "tr/mn";const char UL_BAR[]  PROGMEM = "bar";
const char UL_HPA[]  PROGMEM = "hPa";  const char UL_NM[]   PROGMEM = "milles";
const char UL_LH[]   PROGMEM = "L/h";  const char UL_L[]    PROGMEM = "litres";
const char UL_MIN[]  PROGMEM = "min";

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
float lireXte()    { return d.xte;    }  float lireWpt()   { return d.wpt;    }
float lireBarre()  { return d.barre;  }  float lireTaux()  { return d.tauxRot;}
float lireDecl()   { return d.declMag;}  float lireConso() { return d.conso;  }
float lireCarbT()  { return d.carbT;  }  float lireCharg() { return d.iCharg; }
float lireOndul()  { return d.pOnd;   }  float lireUAC()   { return d.uAC;    }
float lireUOnd()   { return d.uOnd;   }  float lirePAC()   { return d.pAC;    }
float lireAis()    { return d.nbAis;  }  float lireCpa()   { return d.cpa;    }
float lireTcpa()   { return d.tcpa;   }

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
  {IN_VVRAI, UN_ND,  UL_ND,    1,   300,     0,   600,  &lireVVrai  },
  // --- v75a : catalogue NMEA 2000 (navigation, compas, moteur, energie, AC, AIS)
  {IN_XTE,   UN_M,   UL_M,     1,   500, -1000,  1000,  &lireXte    },  // 129283
  {IN_WPT,   UN_NM,  UL_NM,    1,     0,     0,  5000,  &lireWpt    },  // 129284/285
  {IN_BARRE, UN_DG,  UL_DG,    0,   300,  -450,   450,  &lireBarre  },  // 127245
  {IN_TAUX,  UN_DG,  UL_DG,    0,   300,  -900,   900,  &lireTaux   },  // 127251
  {IN_DECL,  UN_DG,  UL_DG,    1,     0,  -300,   300,  &lireDecl   },  // 127258
  {IN_CONSO, UN_LH,  UL_LH,    1,     0,     0,   500,  &lireConso  },  // 127497
  {IN_CARBT, UN_L,   UL_L,     0,     0,     0,  9999,  &lireCarbT  },  // 127497 voyage
  {IN_CHARG, UN_A,   UL_AMP,   1,     0,     0,  1000,  &lireCharg  },  // 127507
  {IN_ONDUL, UN_W,   UL_WATT,  0,     0,     0,  5000,  &lireOndul  },  // 127509
  {IN_UAC,   UN_V,   UL_VOLT,  0,  1800,     0,  3000,  &lireUAC    },  // 127747
  {IN_UOND,  UN_V,   UL_VOLT,  0,  1800,     0,  3000,  &lireUOnd   },  // 127748
  {IN_PAC,   UN_W,   UL_WATT,  0,     0,     0, 10000,  &lirePAC    },  // 127744
  {IN_AIS,   UN_PC,  UL_PC,    0,     0,     0,   200,  &lireAis    },  // 129038/39 : nb cibles
  {IN_CPA,   UN_M,   UL_M,     0,   500,     0, 10000,  &lireCpa    },  // CPA la plus proche
  {IN_TCPA,  UN_MIN, UL_MIN,   0,    50,     0,  1200,  &lireTcpa   }   // TCPA (min)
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
// v75c : RAM du Mega limitee -> profondeur 12 (au lieu de 30). La fenetre
// 1 devient la moyenne des 12 dernieres minutes ; la tendance 10 min et la
// tranche 30 min (fenetre 3 h) restent calculees a l'identique.
int16_t moyMinute[NB_FONCTIONS][MOY_MIN_DEPTH];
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
    for (byte k = 0; k < MOY_MIN_DEPTH; k++) moyMinute[i][k] = 0;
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
  moyMinPos = (moyMinPos + 1) % MOY_MIN_DEPTH;
  if (moyMinCount < MOY_MIN_DEPTH) moyMinCount++;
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
    // Fenetre 12 min : on "tapisse" toutes les cases avec la valeur
    // restauree, les nouvelles minutes la dilueront progressivement.
    for (byte k = 0; k < MOY_MIN_DEPTH; k++) moyMinute[i][k] = in.moy30[i];
    if (i == 0) { moyMinPos = 0; moyMinCount = MOY_MIN_DEPTH; }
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
uint64_t masqueAlarmePrecedent = 0;

// v74a : HYSTERESIS — une alarme declenchee reste ACCROCHEE tant que la
// valeur n'est pas rentree de 10 % au-dela du seuil. Une valeur qui oscille
// au ras du seuil ne fait plus sonner/eteindre l'alarme en rafale.
static uint64_t alertesAccrochees = 0;

void reinitialiserHysteresis() { alertesAccrochees = 0; }

bool enAlerte(byte i) {
  if (i >= NB_FONCTIONS) return false;
  uint64_t bit = 1ULL << i;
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
  int16_t recente  = moyMinute[i][(byte)((moyMinPos + MOY_MIN_DEPTH - 1) % MOY_MIN_DEPTH)];
  int16_t ancienne = moyMinute[i][(byte)((moyMinPos + MOY_MIN_DEPTH - 11) % MOY_MIN_DEPTH)];
  int16_t delta = (int16_t)(recente - ancienne);
  if (delta > 9)  return 1;    // plus de ~0,9 unite en 10 minutes
  if (delta < -9) return -1;
  return 0;
}

uint64_t causeAlarme() {           // Un bit par fonction, SANS les cales
  uint64_t m = 0;
  for (byte i = 0; i < NB_FONCTIONS; i++) if (enAlerte(i)) m |= (1ULL << i);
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
  if (!(courant->masqueFonctions & (1ULL << i))) return false; // Fonction desactivee
  if (!(courant->seuilPosMasque & (1ULL << i))) return false;  // Positif non active
  float seuil = courant->seuilAlarme[i] / 10.0f;
  float v = valeurInstrument(i);
  return (courant->seuilBasMasque & (1ULL << i)) ? (v > seuil) : (v < seuil);
}

uint64_t causePositif() {          // Un bit par fonction au seuil positif
  uint64_t m = 0;
  for (byte i = 0; i < NB_FONCTIONS; i++) if (seuilPosAtteint(i)) m |= (1ULL << i);
  return m;
}

bool alerteCales() { return caleBab || caleTri; }
bool alerteQuelconque() { return alerteCales() || (causeAlarme() != 0); }

bool popupAlarmeVisible() {
  return courant->alarmesActives && alerteQuelconque() && !silenceAlarmeJusquaNouvelle;
}

