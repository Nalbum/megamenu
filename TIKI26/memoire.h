// ============================================================================
//  BLOC MEMOIRE - declarations
//  Tout ce qui est GRAVE : profils, zones EEPROM, journal, instantanes.
//  REGLE D'OR : seul ce bloc touche a l'EEPROM. Personne d'autre.
//
//  Plan EEPROM (version 36, v72h) — tailles SANS padding, comme sur le Mega :
//    0        : numero de version
//    1..5     : mode actif + 3 fusibles (copies aussi dans GLOBAUX)
//    6..356   : les 3 grilles (Basic, MEM 1, MEM 2) - 117 octets chacune.
//               NOUVEAU v31 : la Liste de fonctions et les durees du bouton
//               vivent DANS le profil (Basic = usine verrouillee, MEM 1/2
//               modifiables). Masques d'accueil elargis a 32 bits.
//    381..    : zone AUX (masques accueil 32 bits ; journal de bord supprime v63)
//    2960     : zone GLOBAUX (sig 0xDB) : fusibles, feux, mode, horloge
//    2980     : zone ROT (sig 0xD8) : masques secondaires + defilement
//    2800     : zone MAREE (v70, sig 0xE1 par emplacement) : calcul des
//               douziemes, 4 emplacements tournants de 10 octets. Zone
//               GLOBALE (hors profils) : la saisie survit au redemarrage.
//    3000..   : MOYENNES : 4 emplacements tournants de 264 octets (sig 0xD9)
//    4094-95  : theme actif (sig 0x72 + numero)
//  NOTE v31 : le journal de v60 debordait sur GLOBAUX/ROT/MOY (records de
//  40 o x 64 a partir de 346 -> jusqu'a 2906). Toutes les zones sont
//  recalees ici pour ne plus jamais se chevaucher.
// ============================================================================
#ifndef TIKI_MEMOIRE_H
#define TIKI_MEMOIRE_H

#include <Arduino.h>

const byte EEPROM_VERSION = 37;   // v75a : 48 seuils + masques 64 bits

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
  int8_t veille;         // v72d : extinction TOTALE = TEMPS EN PLUS apres l'ecran
                         // de veille (index MS_VEILLE2 : +10s/+30s/+1min/+2min)
  uint8_t etatRelais[NB_RELAIS];
  int16_t seuilAlarme[48];       // v75a : 48 seuils en DIXIEMES (47 fonctions + reserve)
  uint64_t alarmesMasque;        // v75a : 64 bits — bit i = 1 -> fonction i surveillee
  uint64_t seuilBasMasque;       // v75a : 64 bits — bit i = 1 -> alarme si SOUS le seuil
  int8_t delaiSilence;   // Duree du standby du son 0=1min 1=2min 2=5min
  // --- Nouveaux champs v31 (apposes EN FIN : migration v30 par simple copie) ---
  uint64_t masqueFonctions; // v75a : 64 bits — Fonctions actives (menus, alarmes, accueil)
  int8_t clicMs;         // Duree du clic sonore en millisecondes (1..60)
  int8_t miLong;         // v62 : NON UTILISE (mi-long remplace par double-clic).
                         // Champ conserve : ne PAS retirer (format EEPROM v31).
  int8_t tresLong;       // Seuil d'appui clic long = accueil, x100 ms (10..30)
  // --- Nouveaux champs v32 (apposes EN FIN : migration v31 par simple copie) ---
  // Sons individuels par geste (v63). Toutes les tonalites sont en CENTAINES
  // de Hz (20 = 2000 Hz) ; les durees en millisecondes ; dblFenetre en
  // DIZAINES de ms (35 = 350 ms). Compatibles MEM 1/2 + sauvegarde differee.
  int8_t dblFenetre;     // Fenetre du double-clic, x10 ms (10..60 -> 0,1..0,6 s)
  int8_t clicFreq;       // Tonalite du clic court, x100 Hz (5..40)
  int8_t dblDuree;       // Duree du bip de double-clic, ms (10..100)
  int8_t dblFreq;        // Tonalite du double-clic, x100 Hz (5..40)
  int8_t longDuree;      // Duree du bip de clic long, ms (30..120)
  int8_t longFreq;       // Tonalite du clic long, x100 Hz (5..40)
  int8_t alrmDuree;      // Duree du bip d'alarme, ms (50..120)
  int8_t alrmFreq;       // Tonalite de l'alarme, x100 Hz (5..40)
  // --- Nouveaux champs v33 (apposes EN FIN : migration v32 par simple copie) ---
  // v65 : chaque geste a son VOLUME propre (avant, double-clic et clic long
  // reutilisaient les volumes du clic et de l'alarme).
  int8_t dblVolume;      // Volume du bip de double-clic (1..10)
  int8_t longVolume;     // Volume du bip de clic long (1..10)
  // --- Nouveaux champs v34 (apposes EN FIN : migration v33 par simple copie) ---
  int8_t veille1;        // v72d : delai de l'ECRAN DE VEILLE (index MS_VEILLE1,
                         // 30 s..5 min). L'extinction totale reste 'veille', EN PLUS.
  // --- Nouveaux champ v36 (appose EN FIN : migration v35 par simple copie) ---
  // v72h : surveillance POSITIVE par fonction. bit i = 1 -> la fonction i
  // possede un second seuil, de sens OPPOSE a l'alarme (alarme "sous S" ->
  // positif "au-dessus de S") : la valeur s'affiche en BLEU et une
  // notification positive (jamais sonore) est affichee 4 s.
  uint64_t seuilPosMasque;      // v75a : 64 bits — seuil positif par fonction
};
// v75a : Params = 180 octets (v37 : seuilAlarme[48] + masques 64 bits).
#if defined(__AVR__)
static_assert(sizeof(Params) == 180, "Layout EEPROM v37 attendu (AVR) : 180 octets");
#else
static_assert(sizeof(Params) == 192, "Layout EEPROM v37 attendu (PC) : 192 octets");
#endif

// v75a (version 36) : grille AVANT l'extension v37 (memes octets, meme ordre).
// La migration v36 -> v37 lit cette grille, etend seuilAlarme a 48 et elargit
// les masques a 64 bits (bits hauts = 0, nouveaux seuils = defauts).
struct LegacyParamsV36 {
  int8_t modePompe, feux, eclairage, alarmesActives;
  int8_t ledOn, ledForce, volumeClic, volumeAlarme, sonClic, lumiere, veille;
  uint8_t etatRelais[NB_RELAIS];
  int16_t seuilAlarme[32];
  uint32_t alarmesMasque, seuilBasMasque;
  int8_t delaiSilence;
  uint32_t masqueFonctions;
  int8_t clicMs, miLong, tresLong;
  int8_t dblFenetre, clicFreq, dblDuree, dblFreq, longDuree, longFreq, alrmDuree, alrmFreq;
  int8_t dblVolume, longVolume;
  int8_t veille1;
  uint32_t seuilPosMasque;
};
#if defined(__AVR__)
static_assert(sizeof(LegacyParamsV36) == 132, "Grille v36 attendue (AVR) : 132 octets");
#else
static_assert(sizeof(LegacyParamsV36) == 140, "Grille v36 attendue (PC) : 140 octets");
#endif
// v72h (version 36) : grille AVANT le champ seuilPosMasque (memes octets,
// dans le meme ordre -> copie directe par memcpy).
struct LegacyParamsV35 {
  int8_t modePompe, feux, eclairage, alarmesActives;
  int8_t ledOn, ledForce, volumeClic, volumeAlarme, sonClic, lumiere, veille;
  uint8_t etatRelais[NB_RELAIS];
  int16_t seuilAlarme[32];
  uint32_t alarmesMasque, seuilBasMasque;
  int8_t delaiSilence;
  uint32_t masqueFonctions;
  int8_t clicMs, miLong, tresLong;
  int8_t dblFenetre, clicFreq, dblDuree, dblFreq, longDuree, longFreq, alrmDuree, alrmFreq;
  int8_t dblVolume, longVolume;
  int8_t veille1;
};
#if defined(__AVR__)
static_assert(sizeof(LegacyParamsV35) == 128, "Grille v35 attendue (AVR) : 128 octets");
#else
static_assert(sizeof(LegacyParamsV35) == 136, "Grille v35 attendue (PC) : 136 octets");
#endif

// v71 (version 33) : grille AVANT le champ veille1 (memes octets, dans le
// meme ordre -> copie directe par memcpy).
struct LegacyParamsV33 {
  int8_t modePompe, feux, eclairage, alarmesActives;
  int8_t ledOn, ledForce, volumeClic, volumeAlarme, sonClic, lumiere, veille;
  uint8_t etatRelais[NB_RELAIS];
  int16_t seuilAlarme[32];
  uint32_t alarmesMasque, seuilBasMasque;
  int8_t delaiSilence;
  uint32_t masqueFonctions;
  int8_t clicMs, miLong, tresLong;
  int8_t dblFenetre, clicFreq, dblDuree, dblFreq, longDuree, longFreq, alrmDuree, alrmFreq;
  int8_t dblVolume, longVolume;
};
#if defined(__AVR__)
static_assert(sizeof(LegacyParamsV33) == 127, "Grille v33 attendue (AVR) : 127 octets");
#else
static_assert(sizeof(LegacyParamsV33) == 136, "Grille v33 attendue (PC) : 136 octets");
#endif

// v65 (version 32) : grille AVANT les volumes par geste v33 (memes octets,
// dans le meme ordre -> copie directe par memcpy).
struct LegacyParamsV32 {
  int8_t modePompe, feux, eclairage, alarmesActives;
  int8_t ledOn, ledForce, volumeClic, volumeAlarme, sonClic, lumiere, veille;
  uint8_t etatRelais[NB_RELAIS];
  int16_t seuilAlarme[32];
  uint32_t alarmesMasque, seuilBasMasque;
  int8_t delaiSilence;
  uint32_t masqueFonctions;
  int8_t clicMs, miLong, tresLong;
  int8_t dblFenetre, clicFreq, dblDuree, dblFreq, longDuree, longFreq, alrmDuree, alrmFreq;
};
#if defined(__AVR__)
static_assert(sizeof(LegacyParamsV32) == 125, "Grille v32 attendue (AVR) : 125 octets");
#else
static_assert(sizeof(LegacyParamsV32) == 132, "Grille v32 attendue (PC) : 132 octets");
#endif

// v62 (version 31) : grille AVANT les champs sonores v32 (memes octets, dans
// le meme ordre -> copie directe par memcpy).
struct LegacyParamsV31 {
  int8_t modePompe, feux, eclairage, alarmesActives;
  int8_t ledOn, ledForce, volumeClic, volumeAlarme, sonClic, lumiere, veille;
  uint8_t etatRelais[NB_RELAIS];
  int16_t seuilAlarme[32];
  uint32_t alarmesMasque, seuilBasMasque;
  int8_t delaiSilence;
  uint32_t masqueFonctions;
  int8_t clicMs, miLong, tresLong;
};
#if defined(__AVR__)
static_assert(sizeof(LegacyParamsV31) == 117, "Grille v31 attendue (AVR) : 117 octets");
#else
static_assert(sizeof(LegacyParamsV31) == 124, "Grille v31 attendue (PC) : 124 octets");
#endif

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
// v60 (version 30) : la grille 32 fonctions avec delaiSilence, AVANT les
// nouveaux champs v31 (memes octets, dans le meme ordre -> copie directe).
struct LegacyParamsV30 {
  int8_t modePompe, feux, eclairage, alarmesActives;
  int8_t ledOn, ledForce, volumeClic, volumeAlarme, sonClic, lumiere, veille;
  uint8_t etatRelais[NB_RELAIS];
  int16_t seuilAlarme[32];
  uint32_t alarmesMasque, seuilBasMasque;
  int8_t delaiSilence;
};
// (assertion de taille : voir le bloc conditionnel apres struct Params)
#if defined(__AVR__)
static_assert(sizeof(LegacyParamsV30) == 110, "Grille v30 attendue (AVR) : 110 octets");
#else
static_assert(sizeof(LegacyParamsV30) == 116, "Grille v30 attendue (PC) : 116 octets");
#endif

extern Params basic;       // BASIC : toujours reecrite a l'usine
extern Params custom[2];   // MEM 1 et MEM 2 (autonomes)
extern Params* courant;    // Pointeur vers la grille active
extern int8_t modeActuel;  // 0=Basic, 1=MEM 1, 2=MEM 2
extern int8_t masterVeille, masterNav, masterConfort; // Grands fusibles (GLOBAUX)
extern int8_t feuxActif;   // Feux de route (GLOBAL)
extern int8_t relaisInternes[NB_RELAIS]; // Choix utilisateur, charge du profil

Params parametresUsine();
void normaliserParams(Params &p);
void chargerMode(int m);
void resetCustom(int n);
void copierRelaisDansProfilCourant();

// ---------------------------------------------------------------------------
//  LECTURE / ECRITURE / REGLES ANTI-USURE
// ---------------------------------------------------------------------------
void verifierIntegrite();            // v74a : CRC au boot (corruption -> usine)
void rafraichirCRC();                // v74a : CRC a rafraichir apres les ecritures
void charger();               // Lecture + migrations au demarrage
void marquerDirty();          // Un reglage a change -> ecrire plus tard
void sauverForce();           // Ecriture immediate (reset profil, migration)
void sauverSiNecessaire();    // Ecriture 2 s apres le dernier changement
void sauverGlobaux();         // Fusibles + feux + mode + horloge + fonctions
void chargerGlobaux();
void appliquerHorloge();      // Applique l'horloge reglee + sauvegarde

extern const int EEPROM_ADDR_AUX;
extern const uint64_t MASQUE_ACCUEIL_DEFAUT, MASQUE_ACCUEIL2_DEFAUT;
extern uint64_t masqueAccueil[3];    // v75a : bits = FONCTIONS affichees (64 bits)
extern uint64_t masqueAccueil2[3];   // Groupe secondaire (bande FIXE)
// v72 : ORDRE des cases de chaque groupe, par profil. 255 = non defini
// (l'ordre de principe reste celui des indices de fonctions).
// v72e : le groupe VERT (principal) garde 4 rangs ; le groupe ORANGE
// (secondaire) passe a 8 rangs (8 selections possibles).
extern uint8_t ordreAccueil[3][4];
extern uint8_t ordreAccueil2[3][8];
void sauverOrdreAccueil(bool vert);  // Sauve l'ordre du groupe du profil actif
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
// (journal de bord supprime en v63 : la page est vide, aucun point EEPROM)

// ---------------------------------------------------------------------------
//  MAREE (v70) : saisie du calcul des douziemes (page INFOS A BORD).
//  Zone GLOBALE de l'EEPROM : ni Basic ni MEM 1/2, tout le monde la partage.
//  Tampon tournant de 4 emplacements (memes regles anti-usure que les
//  moyennes) : une ecriture n'arrive qu'a chaque case validee, soit quelques
//  fois par jour -> duree de vie EEPROM de plusieurs decennies.
// ---------------------------------------------------------------------------
struct Maree {
  uint8_t hRef, mRef;    // Heure PM/BM de reference (minute : multiple de 5)
  int16_t hRef10;        // Hauteur de reference, en DIXIEMES de metre
  uint8_t hOpp, mOpp;    // Heure de la maree OPPOSEE
  int16_t hOpp10;        // Hauteur opposee, en dixiemes de metre
};
extern Maree maree;      // La saisie vivante (lue au demarrage)
void chargerMaree();     // Au demarrage : retrouve la saisie la plus recente
void sauverMaree();      // Apres chaque case validee (ecriture rare)
void effacerMaree();     // Remise a zero (menu INFOS A BORD)

// ---------------------------------------------------------------------------
//  INSTANTANES DES MOYENNES (tampon tournant de 4 emplacements)
//  Intervalle FIXE regle ici : 60 minutes -> duree de vie EEPROM ~45 ans.
//  (Le pire cas de perte apres coupure = 1 h d'evolution des moyennes.)
// ---------------------------------------------------------------------------
const unsigned long MS_INSTANTANE_MOYENNES = 3600000UL;  // 60 minutes
void memoireChargerMoyennes();       // Au demarrage : restitution
void memoireInstantaneMoyennes();    // Toutes les 60 min : photocopie de secours

#endif
