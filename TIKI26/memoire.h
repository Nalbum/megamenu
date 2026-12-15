// ============================================================================
//  BLOC MEMOIRE - declarations
//  Tout ce qui est GRAVE : profils, zones EEPROM, journal, instantanes.
//  REGLE D'OR : seul ce bloc touche a l'EEPROM. Personne d'autre.
//
//  Plan EEPROM (version 30, v60 : 32 fonctions, zones recompactees) :
//    0        : numero de version
//    1..5     : mode actif + 3 fusibles (copies aussi dans GLOBAUX)
//    6..336   : les 3 grilles (Basic, MEM 1, MEM 2) - 110 octets chacune
//    336..    : zone AUX (masques accueil + entete journal, fin ~2650)
//    2660     : zone GLOBAUX (sig 0xDB+0xDC) : fusibles, feux, mode, horloge,
//               masqueFonctions (les fonctions vues dans les menus)
//    2700     : zone ROT (sig 0xD8) : masques secondaires + defilement
//    2740..   : MOYENNES : 4 emplacements tournants de 264 octets (sig 0xD9)
//    4094-95  : theme actif (sig 0x72 + numero)
// ============================================================================
#ifndef TIKI_MEMOIRE_H
#define TIKI_MEMOIRE_H

#include <Arduino.h>

const byte EEPROM_VERSION = 30;

// ---------------------------------------------------------------------------
//  NOMENCLATURE DES RELAIS (ordre de cablage sur les 2 MCP23017).
//  Cette enum sert aux profils (etatRelais) et aux menus ; l'ecriture I2C,
//  elle, reste dans TIKI26.ino (materiel physique).
// ---------------------------------------------------------------------------
enum {
  R_POMPE, R_VBAB, R_VTRI,                                             // Veille
  R_PILOTE, R_COMPAS, R_GPS, R_VHF, R_ANEMO, R_SPEED, R_SONDES, R_TAC, // Navigation
  R_POUPE, R_NAVRG, R_MATRG, R_MAT360,                                 // Feux
  R_FROID, R_EAU, R_SON, R_LUM1, R_LUM2, R_USB1, R_USB2, R_V1, R_V2,   // Confort
  R_ROUGE, R_VERT,                                                     // Eclairage
  NB_RELAIS                                                            // 26 au total
};

// ---------------------------------------------------------------------------
//  PROFILS : les 3 grilles de reglages (famille 1 : l'utilisateur regle,
//  et ca doit survivre au redemarrage -> memoire).
// ---------------------------------------------------------------------------
struct Params {
  int8_t modePompe;      // Pompe de cale : 0=AUTO, 1=OFF, 2=ON
  int8_t feux;           // (RESERVE) : l'etat des feux est GLOBAL (feuxActif)
  int8_t eclairage;      // Eclairage RVB : 0=OFF, 1=Rouge, 2=Vert
  int8_t alarmesActives; // 1 = le SON des alarmes est actif
  int8_t ledOn;          // 1 = LED d'etat allumee
  int8_t ledForce;       // Puissance de la LED (1..10)
  int8_t volumeClic;     // Volume du clic (0..10)
  int8_t volumeAlarme;   // Volume de l'alarme (0..10)
  int8_t sonClic;        // 1 = un clic sonore accompagne chaque action
  int8_t lumiere;        // Luminosite de l'ecran (1..10)
  int8_t veille;         // Delai de mise en veille (index dans MS_VEILLE)
  uint8_t etatRelais[NB_RELAIS];
  int16_t seuilAlarme[32];       // Seuils en DIXIEMES d'unite (32 fonctions)
  uint32_t alarmesMasque;        // bit i = 1 -> fonction i surveillee
  uint32_t seuilBasMasque;       // bit i = 1 -> alarme si valeur SOUS le seuil
  int8_t delaiSilence;   // Duree du standby du son 0=1min 1=2min 2=5min
};

// Anciens formats EEPROM (uniquement pour les migrations).
struct LegacyParamsV26 {
  int8_t modePompe, feux, eclairage, alarmesActives;
  int8_t fondMini, ventMaxi, battMini, ledOn, ledForce;
  int8_t volumeClic, volumeAlarme, sonClic, sonAlarme, lumiere, veille;
  uint8_t etatRelais[NB_RELAIS];
  int16_t seuilAlarme[12];
  uint16_t alarmesMasque, seuilBasMasque;
};
struct LegacyParamsV28 {
  int8_t modePompe, feux, eclairage, alarmesActives;
  int8_t ledOn, ledForce, volumeClic, volumeAlarme, sonClic, lumiere, veille;
  uint8_t etatRelais[NB_RELAIS];
  int16_t seuilAlarme[12];
  uint16_t alarmesMasque, seuilBasMasque;
};
struct LegacyParamsV29 {
  int8_t modePompe, feux, eclairage, alarmesActives;
  int8_t ledOn, ledForce, volumeClic, volumeAlarme, sonClic, lumiere, veille;
  uint8_t etatRelais[NB_RELAIS];
  int16_t seuilAlarme[12];
  uint16_t alarmesMasque, seuilBasMasque;
  int8_t delaiSilence;
};

extern Params basic;       // BASIC : toujours reecrite a l'usine
extern Params custom[2];   // MEM 1 et MEM 2 (autonomes)
extern Params* courant;    // Pointeur vers la grille active
extern int8_t modeActuel;  // 0=Basic, 1=MEM 1, 2=MEM 2
extern int8_t masterVeille, masterNav, masterConfort; // Grands fusibles (GLOBAUX)
extern int8_t feuxActif;   // Feux de route (GLOBAL)
extern int8_t relaisInternes[NB_RELAIS]; // Choix utilisateur, charge du profil
extern uint32_t masqueFonctions; // Fonctions actives dans les menus (GLOBAUX)

Params parametresUsine();
void normaliserParams(Params &p);
void chargerMode(int m);
void resetCustom(int n);
void copierRelaisDansProfilCourant();

// ---------------------------------------------------------------------------
//  LECTURE / ECRITURE / REGLES ANTI-USURE
// ---------------------------------------------------------------------------
void charger();               // Lecture + migrations au demarrage
void marquerDirty();          // Un reglage a change -> ecrire plus tard
void sauverForce();           // Ecriture immediate (reset profil, migration)
void sauverSiNecessaire();    // Ecriture 2 s apres le dernier changement
void sauverGlobaux();         // Fusibles + feux + mode + horloge + fonctions
void chargerGlobaux();
void appliquerHorloge();      // Applique l'horloge reglee + sauvegarde

extern const int EEPROM_ADDR_AUX;
extern const uint16_t MASQUE_ACCUEIL_DEFAUT, MASQUE_ACCUEIL2_DEFAUT;
extern uint16_t masqueAccueil[3];    // Un masque d'accueil par profil
extern uint16_t masqueAccueil2[3];   // Groupe secondaire (bande FIXE)
extern bool defileActif;             // true=AUTO, false=FIXE
extern byte periodeGrappe;           // 0=5s 1=12s 2=20s

void initialiserStockageAux();
void chargerRotation();
void sauverRotation();
void sauverMasqueAccueil();

// ---------------------------------------------------------------------------
//  JOURNAL DE BORD : les points gravees sont ici. Les textes des rubriques
//  (interface) sont dans interface.cpp.
// ---------------------------------------------------------------------------
extern const unsigned long INTERVALLE_JOURNAL_AUTO;   // Point auto : 15 min
void ajouterPointJournal(byte evenement);             // 2 = point automatique

// ---------------------------------------------------------------------------
//  INSTANTANES DES MOYENNES (tampon tournant de 4 emplacements)
//  Intervalle FIXE regle ici : 60 minutes -> duree de vie EEPROM ~45 ans.
//  (Le pire cas de perte apres coupure = 1 h d'evolution des moyennes.)
// ---------------------------------------------------------------------------
const unsigned long MS_INSTANTANE_MOYENNES = 3600000UL;  // 60 minutes
void memoireChargerMoyennes();       // Au demarrage : restitution
void memoireInstantaneMoyennes();    // Toutes les 60 min : photocopie de secours

#endif
