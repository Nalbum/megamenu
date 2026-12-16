// ============================================================================
//  BLOC CAPTEURS - declarations
//  Tout ce qui VIT : mesures du bateau, moyennes, alarmes. Change chaque
//  seconde, perdu au redemarrage (sauf instantane confie au bloc memoire).
// ============================================================================
#ifndef TIKI_CAPTEURS_H
#define TIKI_CAPTEURS_H

#include <Arduino.h>

#define SIMULATION_ACTIVEE 1

// Nombre total de FONCTIONS surveillables (instruments + capteurs NMEA 2000
// simules). La "Liste de fonctions" (bloc memoire : masqueFonctions) decide
// lesquelles apparaissent dans les menus Instruments et Alarmes.
// v75a : 47 fonctions — le catalogue NMEA 2000 du bateau (navigation, compas,
// moteur, energie, AC 230 V, AIS) s'ajoute aux 32 historiques. Les masques de
// fonctions passent en 64 bits (uint64_t) : NE JAMAIS utiliser 1UL, mais
// 1ULL pour deplacer un bit de fonction.
const byte NB_FONCTIONS = 47;
const byte MOY_MIN_DEPTH = 12;  // v75c : RAM du Mega limitee (moyennes-minute)

// Durees du standby du son (indexees par Params.delaiSilence : 0/1/2)
extern const unsigned long MS_SILENCE[];

// ---------------------------------------------------------------------------
//  DONNEES VIVANTES : toutes les mesures du bateau
// ---------------------------------------------------------------------------
struct Donnees {
  float vent, angle, vitesse, fond, cap, tEau;   // Meteo / navigation
  float v200, i200, soc, vMot, pPV, pEol;        // Energie
  float latitude, longitude, directionVent, carburant;
  // --- Capteurs NMEA 2000 simules (v60) ---
  float rpm, tMot, pHuil, vAlt;                  // Moteur (127488/127489)
  float tAir, pAtmo, humi, tFri;                 // Meteo / ambiance (130310+)
  float eauPot, saf, gite, tang, logm, derive;   // Bateau (127505/127245...)
  float tBat, iPV, iEol, route, ventVrai;        // Energie / navigation
  // --- v75a : catalogue NMEA 2000 complet (nouveaux instruments) ---
  float xte, wpt;                                // 129283/129284 : ecart route, waypoint
  float barre, tauxRot, declMag;                 // 127245/127251/127258 : compas
  float conso, carbT;                            // 127497 : carburant L/h, total voyage
  float iCharg, pOnd, uAC, uOnd, pAC;            // 127507/127509/AC : chargeur, onduleur, 230 V
  float nbAis, cpa, tcpa;                        // 129038/129039 : cibles AIS, CPA, TCPA
  uint8_t heure, minute, seconde, jour, mois;    // Horloge
  uint16_t annee;
  bool moteur;
};

extern Donnees d;                    // L'unique instance partagee partout
extern unsigned long startMillis;    // Depart de l'horloge (pris dans setup)
extern int heureBase, minuteBase;    // Base de l'horloge (reglable)
extern int8_t regHeure, regMinute, regJour, regMois, regAnnee; // Edition horloge

void lireDonnees();

// ---------------------------------------------------------------------------
//  INSTRUMENTS : descriptions des NB_FONCTIONS mesures (noms, unites, plages).
//  Familles de tableaux : ces tables sont FIXES (famille 3), elles decrivent
//  la physique -> elles vivent ici. Les SEUILS choisis par l'utilisateur,
//  eux, vivent dans le bloc memoire (struct Params).
// ---------------------------------------------------------------------------
float   valeurInstrument(byte i);
void    lireNomInstrument(byte i, char* buf, byte n);
void    lireUniteInstrument(byte i, char* buf, byte n);
void    lireUniteLongInstrument(byte i, char* buf, byte n);
byte    decimalesInstrument(byte i);
int16_t seuilDefautInstrument(byte i);   // Valeur d'usine (en dixiemes)
int16_t seuilMiniInstrument(byte i);     // Borne basse autorisee
int16_t seuilMaxiInstrument(byte i);     // Borne haute autorisee

// Noms des fonctions (symboles PROGMEM, partages avec l'interface)
extern const char IN_VENT[], IN_ANGLE[], IN_VITESSE[], IN_PROF[], IN_CAP[],
  IN_EAU[], IN_B200[], IN_COUR[], IN_CHARGE[], IN_BMOT[], IN_SOL[], IN_EOL[],
  IN_RPM[], IN_TMOT[], IN_HUILE[], IN_VALT[], IN_TAIR[], IN_BARO[], IN_HUMI[],
  IN_TFRI[], IN_EAUP[], IN_CARB[], IN_SAF[], IN_GITE[], IN_TANG[], IN_LOG[],
  IN_DERI[], IN_TBATT[], IN_ISOL[], IN_IEOL[], IN_ROUTE[], IN_VVRAI[];

// ---------------------------------------------------------------------------
//  MOYENNES GLISSANTES (5e memoire) : 3 fenetres (1min / 30min / 3h) + MIN/MAX
//  Recalculees CHAQUE SECONDE en RAM, y compris pendant la veille.
// ---------------------------------------------------------------------------
extern unsigned long tMoyenne;           // Chrono interne (utilise par loop)
void initMoyennes();
void cumulerMoyennes();                  // A appeler 1 fois par seconde
bool moyenneDispo(byte ins, byte fen);   // fen : 0=1min 1=30min 2=3h
float lireMoyenne(byte ins, byte fen);
void construireMoyennesTxt(byte ins, char* out, size_t n);  // "x x x"
void construireMinMaxTxt(byte ins, char* out, size_t n);    // "MIN x  MAX x"

// ---------------------------------------------------------------------------
//  INSTANTANE : le "pont" vers le bloc memoire. Le bloc capteurs ne sait pas
//  que ca finit en EEPROM : il remplit/lit simplement cette structure.
// ---------------------------------------------------------------------------
struct InstantaneMoyennes {
  byte seq;              // Numero d'ordre (le plus grand = le plus frais)
  byte magic;            // Signature posee par le bloc memoire
  int16_t moy30[NB_FONCTIONS];   // Moyenne 30 minutes, en dixiemes
  int16_t moy180[NB_FONCTIONS];  // Moyenne 3 heures, en dixiemes
  int16_t mins[NB_FONCTIONS];    // Mini historique (32000 = jamais mesure)
  int16_t maxs[NB_FONCTIONS];    // Maxi historique (-32000 = jamais mesure)
};
void capteursExporterMoyennes(InstantaneMoyennes &out);
void capteursImporterMoyennes(const InstantaneMoyennes &in);

// ---------------------------------------------------------------------------
//  ALARMES : logique pure (seuils, cales, silence). Aucun dessin ici.
//  L'alarme GENERALE ne coupe QUE le son : les alertes restent calculees.
//  causeAlarme() = mot de bits des INSTRUMENTS en alerte (bit i = fonction i).
//  Les cales sont hors masque : alerteCales() / alerteQuelconque().
// ---------------------------------------------------------------------------
extern bool caleBab, caleTri;              // Contacteurs de cales (lus par .ino)
extern bool silenceAlarmeJusquaNouvelle;   // Son coupe jusqu'a nouvelle alerte
extern unsigned long finSilenceAlarme;     // Expiration du standby
extern bool alarmeAcquitee;                // Sonnerie deja acquitee
extern int8_t alerteRecente;               // 0=cale, 1..32=instrument, -1=aucune
extern uint64_t masqueAlarmePrecedent;     // Memoire pour detecter changements

// La fonction i depasse-t-elle son seuil (avec hysteresis v74a) ?
bool enAlerte(byte i);
void reinitialiserHysteresis();      // v74a : remise a zero (changement de memoire)
int8_t tendanceInstrument(byte i);   // v74a : +1 monte, -1 descend, 0 stable (10 min)
uint64_t causeAlarme();          // bit i = fonction i en alerte (64 bits v75a)
bool seuilPosAtteint(byte i);    // v72h : seuil POSITIF atteint (sens oppose)
uint64_t causePositif();         // v72h : bit i = fonction i au seuil positif (64 bits)
bool alerteCales();              // Une cale est mouillee
bool alerteQuelconque();         // Cales OU instruments (LED, triangle, popup)
bool popupAlarmeVisible();       // La popup rouge doit-elle etre affichee ?

#endif
