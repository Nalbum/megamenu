// ============================================================================
//  BLOC CAPTEURS - declarations
//  Tout ce qui VIT : mesures du bateau, moyennes, alarmes. Change chaque
//  seconde, perdu au redemarrage (sauf instantane confie au bloc memoire).
// ============================================================================
#ifndef TIKI_CAPTEURS_H
#define TIKI_CAPTEURS_H

#include <Arduino.h>

#define SIMULATION_ACTIVEE 1

// Durees du standby du son (indexees par Params.delaiSilence : 0/1/2)
extern const unsigned long MS_SILENCE[];

// ---------------------------------------------------------------------------
//  DONNEES VIVANTES : toutes les mesures du bateau
// ---------------------------------------------------------------------------
struct Donnees {
  float vent, angle, vitesse, fond, cap, tEau;   // Meteo / navigation
  float v200, i200, soc, vMot, pPV, pEol;        // Energie
  float latitude, longitude, directionVent, carburant;
  uint8_t heure, minute, jour, mois;             // Horloge
  uint16_t annee;
  bool moteur;
};

extern Donnees d;                    // L'unique instance partagee partout
extern unsigned long startMillis;    // Depart de l'horloge (pris dans setup)
extern int heureBase, minuteBase;    // Base de l'horloge (reglable)
extern int8_t regHeure, regMinute, regJour, regMois, regAnnee; // Edition horloge

void lireDonnees();

// ---------------------------------------------------------------------------
//  INSTRUMENTS : descriptions des 12 mesures (noms, unites, plages).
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
//  (NOUVEAU v59c : moyennes survivantes au redemarrage)
// ---------------------------------------------------------------------------
struct InstantaneMoyennes {
  byte seq;              // Numero d'ordre (le plus grand = le plus frais)
  byte magic;            // Signature posee par le bloc memoire
  int16_t moy30[12];     // Moyenne 30 minutes, en dixiemes
  int16_t moy180[12];    // Moyenne 3 heures, en dixiemes
  int16_t mins[12];      // Mini historique (32000 = jamais mesure)
  int16_t maxs[12];      // Maxi historique (-32000 = jamais mesure)
};
void capteursExporterMoyennes(InstantaneMoyennes &out);
void capteursImporterMoyennes(const InstantaneMoyennes &in);

// ---------------------------------------------------------------------------
//  ALARMES : logique pure (seuils, cales, silence). Aucun dessin ici.
//  L'alarme GENERALE ne coupe QUE le son : les alertes restent calculees.
// ---------------------------------------------------------------------------
extern bool caleBab, caleTri;              // Contacteurs de cales (lus par .ino)
extern bool silenceAlarmeJusquaNouvelle;   // Son coupe jusqu'a nouvelle alerte
extern unsigned long finSilenceAlarme;     // Expiration du standby
extern bool alarmeAcquitee;                // Sonnerie deja acquitee
extern int8_t alerteRecente;               // 0=cale, 1..12=instrument, -1=aucune
extern int masqueAlarmePrecedent;          // Memoire pour detecter changements

bool enAlerte(byte i);           // L'instrument i depasse-t-il son seuil ?
int  causeAlarme();              // bit0=cales, bits1..12=instruments
bool popupAlarmeVisible();       // La popup rouge doit-elle etre affichee ?
void basculerSilenceAlarme();    // Coupe / remet le son pour la duree reglee

#endif
