#include "memoire.h"
#include <EEPROM.h>
#include "capteurs.h"
#include "i2c_capteurs.h"

Params basic;
Params custom[2];
Params* courant = &basic;
int8_t modeActuel = 0;
int8_t masterVeille  = 1;
int8_t masterNav     = 1;
int8_t masterConfort = 1;
int8_t feuxActif     = 0;
int8_t relaisInternes[NB_RELAIS];

const int EEPROM_ADDR_VERSION = 0;
const int EEPROM_ADDR_MODE    = 1;
const int EEPROM_ADDR_PARAMS  = 6;
const int EEPROM_ADDR_AUX = EEPROM_ADDR_PARAMS + 3 * sizeof(Params);  // 357 sur AVR
const byte AUX_MAGIC = 0xD7;

const int EEPROM_ADDR_GLOB = 2960;   // 11 octets : fusibles, feux, mode, horloge
const byte GLOB_MAGIC = 0xDB;

const int EEPROM_ADDR_ROT = 610;     // v75a : sig + 3 masques 64 bits + defile + periode
const byte ROT_MAGIC = 0xD8;

// ---- Instantanes des moyennes : 4 emplacements tournants ----
// L'usure est repartie sur 4 copies ; on retrouve la plus fraiche grace au
// numero d'ordre (seq). Duree de vie calculee : ~45 ans.
const int  EEPROM_ADDR_MOY = 3000;
const byte MOY_MAGIC  = 0xD9;
const byte NB_SLOTS_MOY   = 4;
// v74a : INTEGRITE — un CRC8 des 4090 premiers octets est stocke a 4090-4091
// (zone jamais utilisee : les slots MOY s'arretent a 4056). Verifie au boot ;
// rafraichi en fin de setup puis toutes les 10 min. Une ecriture interrompue
// (coupure) ou une corruption -> remise a l'usine au demarrage suivant.
const int  EEPROM_ADDR_CRC  = 4090;
const byte CRC_MAGIC        = 0xC4;

static byte crc8EEPROM(int jusquA) {
  byte crc = 0;
  for (int a = 0; a < jusquA; a++) {
    crc ^= EEPROM.read(a);
    for (byte k = 0; k < 8; k++) crc = (crc & 0x80) ? (byte)((crc << 1) ^ 0x07) : (byte)(crc << 1);
  }
  return crc;
}

void verifierIntegrite() {
  if (EEPROM.read(EEPROM_ADDR_CRC) != CRC_MAGIC) return;  // premiere installation
  if (crc8EEPROM(EEPROM_ADDR_CRC) != EEPROM.read(EEPROM_ADDR_CRC + 1))
    EEPROM.update(EEPROM_ADDR_VERSION, 255);              // -> remise a l'usine
}

void rafraichirCRC() {
  if (EEPROM_ADDR_CRC + 2 > (int)EEPROM.length()) return;
  EEPROM.update(EEPROM_ADDR_CRC, CRC_MAGIC);
  EEPROM.update(EEPROM_ADDR_CRC + 1, crc8EEPROM(EEPROM_ADDR_CRC));
}
const int  TAILLE_SLOT_MOY = 264;    // sizeof(InstantaneMoyennes) = 258 < 264

const uint64_t MASQUE_ACCUEIL_DEFAUT  = (1ULL<<0) | (1ULL<<2) | (1ULL<<3) | (1ULL<<6);
const uint64_t MASQUE_ACCUEIL2_DEFAUT = (1ULL<<4) | (1ULL<<5) | (1ULL<<8) | (1ULL<<10);
uint64_t masqueAccueil[3]  = {MASQUE_ACCUEIL_DEFAUT,  MASQUE_ACCUEIL_DEFAUT,  MASQUE_ACCUEIL_DEFAUT};
uint64_t masqueAccueil2[3] = {MASQUE_ACCUEIL2_DEFAUT, MASQUE_ACCUEIL2_DEFAUT, MASQUE_ACCUEIL2_DEFAUT};
// v72 : ordre des cases de chaque groupe (255 = ordre automatique par indice)
// v72e : 4 rangs pour le groupe VERT, 8 rangs pour le groupe ORANGE.
uint8_t ordreAccueil[3][4]  = {{255,255,255,255},{255,255,255,255},{255,255,255,255}};
uint8_t ordreAccueil2[3][8] = {{255,255,255,255,255,255,255,255},
                               {255,255,255,255,255,255,255,255},
                               {255,255,255,255,255,255,255,255}};

bool defileActif = true;
byte periodeGrappe = 0;

bool eepromDirty = false;
unsigned long lastEepromChange = 0;
const unsigned long EEPROM_WRITE_DELAY = 2000UL;   // Regle anti-usure n.2

// ---------------------------------------------------------------------------
//  PROFILS
// ---------------------------------------------------------------------------
Params parametresUsine() {
  Params p;
  memset(&p, 0, sizeof(p));
  p.modePompe = 0;
  p.alarmesActives = 1;
  p.delaiSilence = 1;
  p.alarmesMasque   = (1ULL<<0) | (1ULL<<3) | (1ULL<<6);
  p.seuilBasMasque  = (1ULL<<3) | (1ULL<<6);
  for (byte a = 0; a < NB_FONCTIONS; a++) p.seuilAlarme[a] = seuilDefautInstrument(a);
  p.ledOn = 1;  p.ledForce = 5;
  p.volumeClic = 4;  p.volumeAlarme = 7;  p.sonClic = 1;
  p.lumiere = 8;  p.veille = 1;         // v72d : extinction +30 s apres l'ecran de veille
  p.masqueFonctions = 0xFFFFFFFFFFFFFFFFULL; // v75a : usine = TOUTES les fonctions (47)
  p.clicMs = 8;                     // Clic bref par defaut
  p.tresLong = 15;                  // v62 : clic long 1,5 s par defaut (1-3 s)
  // v63 : sons individuels par geste (voir memoire.h pour les unites)
  // v65 : durées d'usine plus COURTES, et toujours hiérarchisées :
  // clic (8) < double-clic (25) < clic long (60). L'alarme reste la plus
  // franche mais revient a 80 ms.
  p.dblFenetre = 30;                // Fenetre double-clic 300 ms
  p.clicFreq = 20;                  // Clic court 2000 Hz
  p.dblDuree = 25;   p.dblFreq = 15;   // Double-clic 25 ms a 1500 Hz
  p.longDuree = 60;  p.longFreq = 9;   // Clic long 60 ms a 900 Hz
  p.alrmDuree = 80;  p.alrmFreq = 18;  // Alarme 80 ms a 1800 Hz
  p.dblVolume = 4;  p.longVolume = 6;  // v65 : volumes par geste
  p.veille1 = 0;                       // v72d : ecran de veille apres 30 s (index 0)
  for (int i = 0; i < NB_RELAIS; i++) p.etatRelais[i] = 1;
  p.etatRelais[R_POMPE] = 0;      // La pompe est geree par le mode AUTO
  return p;
}

void normaliserParams(Params &p) {
  p.modePompe = constrain(p.modePompe, 0, 2);
  p.eclairage = constrain(p.eclairage, 0, 2);
  p.alarmesActives = p.alarmesActives ? 1 : 0;
  p.ledOn = p.ledOn ? 1 : 0;
  p.ledForce = constrain(p.ledForce, 1, 10);
  // v62 : volumes mini 1 (pour couper un son il y a une option dediee)
  p.volumeClic = constrain(p.volumeClic, 1, 10);
  p.volumeAlarme = constrain(p.volumeAlarme, 1, 10);
  p.sonClic = p.sonClic ? 1 : 0;
  p.lumiere = constrain(p.lumiere, 1, 10);
  p.veille = constrain(p.veille, 0, 3);   // v72d : 4 durees d'extinction (+10s..+2min)
  p.veille1 = constrain(p.veille1, 0, 3); // v72d : 4 durees d'ecran de veille (30s..5min)
  p.delaiSilence = constrain(p.delaiSilence, 0, 2);
  // v67 : 0 = aucune fonction (choix "TOUT DESACTIVER") est un etat VALIDE,
  // on ne le remplace plus par les 12 fonctions historiques.
  p.masqueFonctions = p.masqueFonctions;   // conserve tel quel
  p.clicMs = constrain(p.clicMs, 1, 60);
  p.tresLong = constrain(p.tresLong, 10, 30);   // v62 : clic long entre 1 et 3 s
  // v63 : sons par geste
  p.dblFenetre = constrain(p.dblFenetre, 10, 60);
  p.clicFreq   = constrain(p.clicFreq,   5, 40);
  p.dblDuree   = constrain(p.dblDuree,  10, 100);
  p.dblFreq    = constrain(p.dblFreq,    5, 40);
  p.longDuree  = constrain(p.longDuree, 30, 120);
  p.longFreq   = constrain(p.longFreq,   5, 40);
  p.alrmDuree  = constrain(p.alrmDuree, 50, 120);
  p.alrmFreq   = constrain(p.alrmFreq,   5, 40);
  // v65 : volumes par geste
  p.dblVolume  = constrain(p.dblVolume,  1, 10);
  p.longVolume = constrain(p.longVolume, 1, 10);
  // v65 : HIARCHIE DES DUREES garantie quel que soit le reglage :
  // bip clic court < bip double-clic < bip clic long (ecart mini 10 ms).
  if (p.dblDuree <= p.clicMs)    p.dblDuree   = min(100, p.clicMs + 10);
  if (p.longDuree <= p.dblDuree) p.longDuree  = min(120, p.dblDuree + 10);
  if (p.clicMs >= p.dblDuree)    p.clicMs     = max(1, p.dblDuree - 10);
  for (byte a = 0; a < 32; a++)
    p.seuilAlarme[a] = constrain(p.seuilAlarme[a], seuilMiniInstrument(a), seuilMaxiInstrument(a));
  for (int i = 0; i < NB_RELAIS; i++) p.etatRelais[i] = p.etatRelais[i] ? 1 : 0;
}

// Reprend une grille de 12 seuils vers la grille 32 fonctions : les 12
// premiers reprennent leurs seuils/masques, les nouvelles fonctions sont
// usine (seuil par defaut, non surveillees).
void etendreParams12vers32(Params &p, const int16_t seuils12[12],
                           uint16_t masque12, uint16_t bas12) {
  for (byte a = 0; a < 12; a++) {
    p.seuilAlarme[a] = seuils12[a];
    if (masque12 & (1U << a))  p.alarmesMasque  |= (1ULL << a);
    if (bas12 & (1U << a))     p.seuilBasMasque |= (1ULL << a);
  }
  for (byte a = 12; a < NB_FONCTIONS; a++) p.seuilAlarme[a] = seuilDefautInstrument(a);
}

// v75a : les fonctions 32..46 n'existaient pas avant v37 -> seuils d'usine.
void completerSeuilsEtendus(Params &p) {
  for (byte a = 32; a < NB_FONCTIONS; a++) p.seuilAlarme[a] = seuilDefautInstrument(a);
}

// v75a : conversion grille v36 -> Params v37 (48 seuils, masques 64 bits).
void convertirParamsV36(const LegacyParamsV36 &ancien, Params &nouveau) {
  memset(&nouveau, 0, sizeof(nouveau));
  nouveau.modePompe = ancien.modePompe;   nouveau.feux = ancien.feux;
  nouveau.eclairage = ancien.eclairage;   nouveau.alarmesActives = ancien.alarmesActives;
  nouveau.ledOn = ancien.ledOn;           nouveau.ledForce = ancien.ledForce;
  nouveau.volumeClic = ancien.volumeClic; nouveau.volumeAlarme = ancien.volumeAlarme;
  nouveau.sonClic = ancien.sonClic;       nouveau.lumiere = ancien.lumiere;
  nouveau.veille = ancien.veille;
  memcpy(nouveau.etatRelais, ancien.etatRelais, NB_RELAIS);
  for (byte a = 0; a < 32; a++) nouveau.seuilAlarme[a] = ancien.seuilAlarme[a];
  completerSeuilsEtendus(nouveau);
  nouveau.alarmesMasque   = ancien.alarmesMasque;
  nouveau.seuilBasMasque  = ancien.seuilBasMasque;
  nouveau.delaiSilence    = ancien.delaiSilence;
  nouveau.masqueFonctions = ancien.masqueFonctions;
  nouveau.clicMs = ancien.clicMs;  nouveau.miLong = ancien.miLong;
  nouveau.tresLong = ancien.tresLong;
  nouveau.dblFenetre = ancien.dblFenetre;  nouveau.clicFreq = ancien.clicFreq;
  nouveau.dblDuree = ancien.dblDuree;      nouveau.dblFreq = ancien.dblFreq;
  nouveau.longDuree = ancien.longDuree;    nouveau.longFreq = ancien.longFreq;
  nouveau.alrmDuree = ancien.alrmDuree;    nouveau.alrmFreq = ancien.alrmFreq;
  nouveau.dblVolume = ancien.dblVolume;    nouveau.longVolume = ancien.longVolume;
  nouveau.veille1 = ancien.veille1;
  nouveau.seuilPosMasque = ancien.seuilPosMasque;
  normaliserParams(nouveau);
}

// v75a : l'AUX change de layout (masques 64 bits : 61 o au lieu de 49 o) ET
// d'adresse (les grilles grandissent). Recopie l'ancien layout (magic + 3x4
// masques + 3x4 ordres + 3x8 ordre2) vers le nouveau, quelles que soient les
// adresses source/destination.
static void migrerAuxDepuis(int oldAux) {
  if (EEPROM.read(oldAux) != AUX_MAGIC) return;
  for (byte i = 0; i < 3; i++) {
    uint32_t m32;
    EEPROM.get(oldAux + 1 + i*4, m32);
    masqueAccueil[i] = m32;                       // RAM : prete pour la suite
    EEPROM.put(EEPROM_ADDR_AUX + 1 + i*8, (uint64_t)m32);
    for (byte k = 0; k < 4; k++) {
      byte o = EEPROM.read(oldAux + 13 + i*4 + k);
      if (o >= NB_FONCTIONS) o = 255;
      ordreAccueil[i][k] = o;
      EEPROM.update(EEPROM_ADDR_AUX + 25 + i*4 + k, o);
    }
    for (byte k = 0; k < 8; k++) {
      byte o = EEPROM.read(oldAux + 25 + i*8 + k);
      if (o >= NB_FONCTIONS) o = 255;
      ordreAccueil2[i][k] = o;
      EEPROM.update(EEPROM_ADDR_AUX + 37 + i*8 + k, o);
    }
  }
  EEPROM.update(EEPROM_ADDR_AUX, AUX_MAGIC);
}

void convertirParamsV28(const LegacyParamsV28 &ancien, Params &nouveau) {
  memset(&nouveau, 0, sizeof(nouveau));   // La grille 48 fonctions est plus grande
  nouveau.modePompe = ancien.modePompe;   nouveau.eclairage = ancien.eclairage;
  nouveau.alarmesActives = ancien.alarmesActives;
  nouveau.ledOn = ancien.ledOn;           nouveau.ledForce = ancien.ledForce;
  nouveau.volumeClic = ancien.volumeClic; nouveau.volumeAlarme = ancien.volumeAlarme;
  nouveau.sonClic = ancien.sonClic;       nouveau.lumiere = ancien.lumiere;
  nouveau.veille = ancien.veille;
  memcpy(nouveau.etatRelais, ancien.etatRelais, NB_RELAIS);
  nouveau.delaiSilence = 1;
  nouveau.masqueFonctions = 0x00000FFF;   // Les 12 fonctions historiques
  nouveau.clicMs = 8;  nouveau.tresLong = 15;   // v62 : clic long 1,5 s
  etendreParams12vers32(nouveau, ancien.seuilAlarme, ancien.alarmesMasque, ancien.seuilBasMasque);
  nouveau.alarmesMasque &= 0x0FFF;   // Seules les 12 anciennes fonctions existaient
  nouveau.seuilBasMasque &= 0x0FFF;
  normaliserParams(nouveau);
}

void convertirParamsV26(const LegacyParamsV26 &ancien, Params &nouveau) {
  memset(&nouveau, 0, sizeof(nouveau));
  nouveau.modePompe = ancien.modePompe;
  nouveau.eclairage = ancien.eclairage;
  nouveau.alarmesActives = ancien.alarmesActives;
  nouveau.ledOn = ancien.ledOn;
  nouveau.ledForce = ancien.ledForce;
  nouveau.volumeClic = ancien.volumeClic;
  nouveau.volumeAlarme = ancien.volumeAlarme;
  nouveau.sonClic = ancien.sonClic;
  nouveau.lumiere = ancien.lumiere;
  nouveau.veille = ancien.veille;
  memcpy(nouveau.etatRelais, ancien.etatRelais, NB_RELAIS);
  etendreParams12vers32(nouveau, ancien.seuilAlarme, ancien.alarmesMasque, ancien.seuilBasMasque);
  nouveau.alarmesMasque &= 0x0FFF;
  nouveau.seuilBasMasque &= 0x0FFF;
  nouveau.delaiSilence = 1;
  nouveau.masqueFonctions = 0x00000FFF;   // Les 12 fonctions historiques
  nouveau.clicMs = 8;  nouveau.tresLong = 15;   // v62 : clic long 1,5 s
  normaliserParams(nouveau);
}

void convertirParamsV29(const LegacyParamsV29 &ancien, Params &nouveau) {
  memset(&nouveau, 0, sizeof(nouveau));
  nouveau.modePompe = ancien.modePompe;
  nouveau.eclairage = ancien.eclairage;
  nouveau.alarmesActives = ancien.alarmesActives;
  nouveau.ledOn = ancien.ledOn;
  nouveau.ledForce = ancien.ledForce;
  nouveau.volumeClic = ancien.volumeClic;
  nouveau.volumeAlarme = ancien.volumeAlarme;
  nouveau.sonClic = ancien.sonClic;
  nouveau.lumiere = ancien.lumiere;
  nouveau.veille = ancien.veille;
  nouveau.delaiSilence = ancien.delaiSilence;
  nouveau.masqueFonctions = 0x00000FFF;   // Les 12 fonctions historiques
  nouveau.clicMs = 8;  nouveau.tresLong = 15;   // v62 : clic long 1,5 s
  memcpy(nouveau.etatRelais, ancien.etatRelais, NB_RELAIS);
  etendreParams12vers32(nouveau, ancien.seuilAlarme, ancien.alarmesMasque, ancien.seuilBasMasque);
  nouveau.alarmesMasque &= 0x0FFF;
  nouveau.seuilBasMasque &= 0x0FFF;
  normaliserParams(nouveau);
}

// v30 -> v31 : les memes octets (nouveaux champs apposes en fin de grille).
// masqueFonctions est repris de l'ancienne zone GLOBAUX (voir migrer...V30).
void convertirParamsV31(const LegacyParamsV31 &ancien, Params &nouveau) {
  memset(&nouveau, 0, sizeof(nouveau));
  nouveau.modePompe = ancien.modePompe;   nouveau.feux = ancien.feux;
  nouveau.eclairage = ancien.eclairage;   nouveau.alarmesActives = ancien.alarmesActives;
  nouveau.ledOn = ancien.ledOn;           nouveau.ledForce = ancien.ledForce;
  nouveau.volumeClic = ancien.volumeClic; nouveau.volumeAlarme = ancien.volumeAlarme;
  nouveau.sonClic = ancien.sonClic;       nouveau.lumiere = ancien.lumiere;
  nouveau.veille = ancien.veille;
  memcpy(nouveau.etatRelais, ancien.etatRelais, NB_RELAIS);
  for (byte a = 0; a < 32; a++) nouveau.seuilAlarme[a] = ancien.seuilAlarme[a];
  completerSeuilsEtendus(nouveau);
  nouveau.alarmesMasque   = ancien.alarmesMasque;
  nouveau.seuilBasMasque  = ancien.seuilBasMasque;
  nouveau.delaiSilence    = ancien.delaiSilence;
  nouveau.masqueFonctions = ancien.masqueFonctions;
  nouveau.clicMs = ancien.clicMs;  nouveau.miLong = ancien.miLong;
  nouveau.tresLong = ancien.tresLong;
  // v63 : la grille v31 se terminait au champ tresLong ; les champs sonores
  // v32 n'existaient pas -> valeurs d'usine.
  nouveau.dblFenetre = 30;
  nouveau.clicFreq = 20;
  nouveau.dblDuree = 25;   nouveau.dblFreq = 15;
  nouveau.longDuree = 60; nouveau.longFreq = 9;
  nouveau.alrmDuree = 80; nouveau.alrmFreq = 18;
  nouveau.dblVolume = 4;   nouveau.longVolume = 6;
  normaliserParams(nouveau);
}

// v65 : migration v32 -> v33. La grille v32 se terminait au champ alrmFreq ;
// les deux volumes par geste n'existaient pas -> valeurs d'usine. Les durées
// existantes sont conservees puis re-hierarchisees par normaliserParams.
void convertirParamsV32(const LegacyParamsV32 &ancien, Params &nouveau) {
  memset(&nouveau, 0, sizeof(nouveau));
  nouveau.modePompe = ancien.modePompe;   nouveau.feux = ancien.feux;
  nouveau.eclairage = ancien.eclairage;   nouveau.alarmesActives = ancien.alarmesActives;
  nouveau.ledOn = ancien.ledOn;           nouveau.ledForce = ancien.ledForce;
  nouveau.volumeClic = ancien.volumeClic; nouveau.volumeAlarme = ancien.volumeAlarme;
  nouveau.sonClic = ancien.sonClic;       nouveau.lumiere = ancien.lumiere;
  nouveau.veille = ancien.veille;
  memcpy(nouveau.etatRelais, ancien.etatRelais, NB_RELAIS);
  for (byte a = 0; a < 32; a++) nouveau.seuilAlarme[a] = ancien.seuilAlarme[a];
  completerSeuilsEtendus(nouveau);
  nouveau.alarmesMasque   = ancien.alarmesMasque;
  nouveau.seuilBasMasque  = ancien.seuilBasMasque;
  nouveau.delaiSilence    = ancien.delaiSilence;
  nouveau.masqueFonctions = ancien.masqueFonctions;
  nouveau.clicMs = ancien.clicMs;  nouveau.miLong = ancien.miLong;
  nouveau.tresLong = ancien.tresLong;
  nouveau.dblFenetre = ancien.dblFenetre;  nouveau.clicFreq = ancien.clicFreq;
  nouveau.dblDuree = ancien.dblDuree;      nouveau.dblFreq = ancien.dblFreq;
  nouveau.longDuree = ancien.longDuree;    nouveau.longFreq = ancien.longFreq;
  nouveau.alrmDuree = ancien.alrmDuree;    nouveau.alrmFreq = ancien.alrmFreq;
  nouveau.dblVolume = 4;
  nouveau.longVolume = 6;
  normaliserParams(nouveau);
}

// v71 : migration v33 -> v34. Le champ veille1 (delai de l'ecran de veille
// anime) est appose en fin de grille -> copie directe, valeur d'usine pour
// le nouveau champ. v72d : remappage vers les NOUVELLES tables (l'ancienne
// 'veille' etait un delai TOTAL, la nouvelle est un temps EN PLUS).
void convertirParamsV33(const LegacyParamsV33 &ancien, Params &nouveau) {
  memset(&nouveau, 0, sizeof(nouveau));
  nouveau.modePompe = ancien.modePompe;   nouveau.feux = ancien.feux;
  nouveau.eclairage = ancien.eclairage;   nouveau.alarmesActives = ancien.alarmesActives;
  nouveau.ledOn = ancien.ledOn;           nouveau.ledForce = ancien.ledForce;
  nouveau.volumeClic = ancien.volumeClic; nouveau.volumeAlarme = ancien.volumeAlarme;
  nouveau.sonClic = ancien.sonClic;       nouveau.lumiere = ancien.lumiere;
  nouveau.veille = ancien.veille;
  memcpy(nouveau.etatRelais, ancien.etatRelais, NB_RELAIS);
  for (byte a = 0; a < 32; a++) nouveau.seuilAlarme[a] = ancien.seuilAlarme[a];
  completerSeuilsEtendus(nouveau);
  nouveau.alarmesMasque   = ancien.alarmesMasque;
  nouveau.seuilBasMasque  = ancien.seuilBasMasque;
  nouveau.delaiSilence    = ancien.delaiSilence;
  nouveau.masqueFonctions = ancien.masqueFonctions;
  nouveau.clicMs = ancien.clicMs;  nouveau.miLong = ancien.miLong;
  nouveau.tresLong = ancien.tresLong;
  nouveau.dblFenetre = ancien.dblFenetre;  nouveau.clicFreq = ancien.clicFreq;
  nouveau.dblDuree = ancien.dblDuree;      nouveau.dblFreq = ancien.dblFreq;
  nouveau.longDuree = ancien.longDuree;    nouveau.longFreq = ancien.longFreq;
  nouveau.alrmDuree = ancien.alrmDuree;    nouveau.alrmFreq = ancien.alrmFreq;
  nouveau.dblVolume = ancien.dblVolume;    nouveau.longVolume = ancien.longVolume;
  nouveau.veille1 = 0;                  // 30 s (index 0 de la table v35)
  // Ancienne table {5,10,30,60,120,300 s} -> {+10s,+30s,+1min,+2min}
  static const int8_t REMAP_V33[6] = {0, 0, 1, 2, 3, 3};
  nouveau.veille = (ancien.veille >= 0 && ancien.veille <= 5) ? REMAP_V33[ancien.veille] : 1;
  normaliserParams(nouveau);
}

// v72d : migration v34 -> v35. AUCUN changement de grille (Params sert de
// structure "legacy" telle quelle) : seules les TABLES de durees du .ino
// changent, donc on REMAPPE les index des 2 veilles vers les nouvelles tables.
void convertirParamsV34(const Params &ancien, Params &nouveau) {
  nouveau = ancien;
  // Anciennes tables v34 : veille1 {10,30,60,120,300 s} (5 choix),
  // veille {5,10,30,60,120,300 s} (6 choix).
  // Nouvelles tables v35  : veille1 {30 s,1,2,5 min}   (4 choix),
  //                         veille  {+10s,+30s,+1min,+2min} (4 choix).
  static const int8_t REMAP1[5] = {0, 0, 1, 2, 3};
  static const int8_t REMAP2[6] = {0, 0, 1, 2, 3, 3};
  int8_t v1 = ancien.veille1, v2 = ancien.veille;
  nouveau.veille1 = (v1 >= 0 && v1 <= 4) ? REMAP1[v1] : 0;
  nouveau.veille  = (v2 >= 0 && v2 <= 5) ? REMAP2[v2] : 1;
  normaliserParams(nouveau);
}

// v72h : migration v35 -> v36. Champ seuilPosMasque appendu en fin de grille
// (surveillance POSITIVE, sens oppose du seuil d'alarme) : desactivee partout
// apres migration. La zone AUX (masques d'accueil + ordres) change d'adresse
// car les grilles grandissent de 4 octets : elle est recopiee integralement.
void convertirParamsV35(const LegacyParamsV35 &ancien, Params &nouveau) {
  // v75a : le memcpy d'origine n'est plus possible (le layout v37 diverge
  // desormais des grilles legacy) -> copie champ par champ.
  memset(&nouveau, 0, sizeof(nouveau));
  nouveau.modePompe = ancien.modePompe;   nouveau.feux = ancien.feux;
  nouveau.eclairage = ancien.eclairage;   nouveau.alarmesActives = ancien.alarmesActives;
  nouveau.ledOn = ancien.ledOn;           nouveau.ledForce = ancien.ledForce;
  nouveau.volumeClic = ancien.volumeClic; nouveau.volumeAlarme = ancien.volumeAlarme;
  nouveau.sonClic = ancien.sonClic;       nouveau.lumiere = ancien.lumiere;
  nouveau.veille = ancien.veille;
  memcpy(nouveau.etatRelais, ancien.etatRelais, NB_RELAIS);
  for (byte a = 0; a < 32; a++) nouveau.seuilAlarme[a] = ancien.seuilAlarme[a];
  completerSeuilsEtendus(nouveau);
  nouveau.alarmesMasque   = ancien.alarmesMasque;
  nouveau.seuilBasMasque  = ancien.seuilBasMasque;
  nouveau.delaiSilence    = ancien.delaiSilence;
  nouveau.masqueFonctions = ancien.masqueFonctions;
  nouveau.clicMs = ancien.clicMs;  nouveau.miLong = ancien.miLong;
  nouveau.tresLong = ancien.tresLong;
  nouveau.dblFenetre = ancien.dblFenetre;  nouveau.clicFreq = ancien.clicFreq;
  nouveau.dblDuree = ancien.dblDuree;      nouveau.dblFreq = ancien.dblFreq;
  nouveau.longDuree = ancien.longDuree;    nouveau.longFreq = ancien.longFreq;
  nouveau.alrmDuree = ancien.alrmDuree;    nouveau.alrmFreq = ancien.alrmFreq;
  nouveau.dblVolume = ancien.dblVolume;    nouveau.longVolume = ancien.longVolume;
  nouveau.veille1 = ancien.veille1;
  nouveau.seuilPosMasque = 0;
  normaliserParams(nouveau);
}

void convertirParamsV30(const LegacyParamsV30 &ancien, Params &nouveau) {
  memset(&nouveau, 0, sizeof(nouveau));
  nouveau.modePompe = ancien.modePompe;   nouveau.feux = ancien.feux;
  nouveau.eclairage = ancien.eclairage;   nouveau.alarmesActives = ancien.alarmesActives;
  nouveau.ledOn = ancien.ledOn;           nouveau.ledForce = ancien.ledForce;
  nouveau.volumeClic = ancien.volumeClic; nouveau.volumeAlarme = ancien.volumeAlarme;
  nouveau.sonClic = ancien.sonClic;       nouveau.lumiere = ancien.lumiere;
  nouveau.veille = ancien.veille;
  memcpy(nouveau.etatRelais, ancien.etatRelais, NB_RELAIS);
  for (byte a = 0; a < 32; a++) nouveau.seuilAlarme[a] = ancien.seuilAlarme[a];
  nouveau.alarmesMasque   = ancien.alarmesMasque;
  nouveau.seuilBasMasque  = ancien.seuilBasMasque;
  nouveau.delaiSilence    = ancien.delaiSilence;
  completerSeuilsEtendus(nouveau);
  nouveau.masqueFonctions = 0x00000FFF;
  nouveau.clicMs = 8;  nouveau.tresLong = 15;   // v62 : clic long 1,5 s
  normaliserParams(nouveau);
}

// Active une memoire : Basic reecrite A L'IDENTIQUE de l'usine, MEM 1/2
// rechargent leurs reglages. L'EEPROM reste soudee au profil actif.
void chargerMode(int m) {
  modeActuel = constrain(m, 0, 2);
  if (modeActuel == 0) basic = parametresUsine();
  courant = (modeActuel == 0) ? &basic : &custom[modeActuel - 1];
  for (int i = 0; i < NB_RELAIS; i++) relaisInternes[i] = courant->etatRelais[i];
  marquerDirty();
  sauverGlobaux();
}

void resetCustom(int n) {
  if (n < 0 || n > 1) return;
  custom[n] = parametresUsine();
  if (modeActuel == n + 1) {
    courant = &custom[n];
    for (int i = 0; i < NB_RELAIS; i++) relaisInternes[i] = courant->etatRelais[i];
  }
  sauverForce();
}

void copierRelaisDansProfilCourant() {
  for (int i = 0; i < NB_RELAIS; i++) courant->etatRelais[i] = relaisInternes[i] ? 1 : 0;
}

// ---------------------------------------------------------------------------
//  ZONE GLOBAUX (4e memoire) : survit a tous les changements de profil
//  v31 : la Liste de fonctions vit DANS les profils -> GLOBAUX retombe a
//  11 octets (fusibles + feux + mode + horloge).
//  Layout : 0=sig 1..3=fusibles 4=feux 5=mode 6..10=horloge
// ---------------------------------------------------------------------------
void sauverGlobaux() {
  if (EEPROM_ADDR_GLOB + 11 > EEPROM.length()) return;
  EEPROM.update(EEPROM_ADDR_GLOB, GLOB_MAGIC);
  EEPROM.update(EEPROM_ADDR_GLOB + 1, masterVeille  ? 1 : 0);
  EEPROM.update(EEPROM_ADDR_GLOB + 2, masterNav     ? 1 : 0);
  EEPROM.update(EEPROM_ADDR_GLOB + 3, masterConfort ? 1 : 0);
  EEPROM.update(EEPROM_ADDR_GLOB + 4, feuxActif);
  EEPROM.update(EEPROM_ADDR_GLOB + 5, modeActuel);
  EEPROM.update(EEPROM_ADDR_GLOB + 6, d.heure);
  EEPROM.update(EEPROM_ADDR_GLOB + 7, d.minute);
  EEPROM.update(EEPROM_ADDR_GLOB + 8, d.jour);
  EEPROM.update(EEPROM_ADDR_GLOB + 9, d.mois);
  EEPROM.update(EEPROM_ADDR_GLOB + 10, d.annee - 2000);
}

void chargerGlobaux() {
  if (EEPROM_ADDR_GLOB + 11 > EEPROM.length()) return;
  if (EEPROM.read(EEPROM_ADDR_GLOB) != GLOB_MAGIC) { sauverGlobaux(); return; }
  masterVeille  = EEPROM.read(EEPROM_ADDR_GLOB + 1) ? 1 : 0;
  masterNav     = EEPROM.read(EEPROM_ADDR_GLOB + 2) ? 1 : 0;
  masterConfort = EEPROM.read(EEPROM_ADDR_GLOB + 3) ? 1 : 0;
  feuxActif     = constrain(EEPROM.read(EEPROM_ADDR_GLOB + 4), 0, 3);
  modeActuel    = constrain(EEPROM.read(EEPROM_ADDR_GLOB + 5), 0, 2);

  byte h = EEPROM.read(EEPROM_ADDR_GLOB + 6), mi = EEPROM.read(EEPROM_ADDR_GLOB + 7);
  byte jo = EEPROM.read(EEPROM_ADDR_GLOB + 8), mo = EEPROM.read(EEPROM_ADDR_GLOB + 9);
  byte an = EEPROM.read(EEPROM_ADDR_GLOB + 10);
  if (h <= 23 && mi <= 59 && jo >= 1 && jo <= 31 && mo >= 1 && mo <= 12 && an <= 99) {
    heureBase = h;  minuteBase = mi;
    d.heure = h;    d.minute = mi;
    d.jour = jo;    d.mois = mo;
    d.annee = 2000 + an;
    regHeure = h;   regMinute = mi; regJour = jo; regMois = mo; regAnnee = an;
    startMillis = millis();
  }
}

void appliquerHorloge() {
  heureBase  = constrain(regHeure, 0, 23);
  minuteBase = constrain(regMinute, 0, 59);
  d.heure  = heureBase;
  d.minute = minuteBase;
  d.jour   = constrain(regJour, 1, 31);
  d.mois   = constrain(regMois, 1, 12);
  d.annee  = 2000 + constrain(regAnnee, 0, 99);
  startMillis = millis();
  sauverGlobaux();     // Seule ecriture d'horloge : quand l'utilisateur regle
  rtcEcrireReglage(regHeure, regMinute, regJour, regMois, regAnnee); // v74b
}

// ---------------------------------------------------------------------------
//  ZONE AUX : masques d'accueil (32 bits) + entete du journal
//  Layout : 0=sig, 1..12 = 3 masques de 4 o, 13..15 = entete journal,
//  16.. = 64 records de 40 o (fin : AUX+2576 = 2954).
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
//  ZONE AUX : masques d'accueil (32 bits) + v72 : ORDRES des cases.
//  v72e : le groupe orange passe a 8 rangs -> zone 49 octets. COMPATIBLE avec
//  l'ancienne zone de 37 o : les 4 premiers rangs orange sont lus AUX MEMES
//  adresses (+25..+36) ; les 4 nouveaux (+37..+48) partent a 255 (jamais
//  ecrits auparavant -> 0xFF, aseptise ci-dessous). Pas de changement de magic.
// ---------------------------------------------------------------------------
void initialiserStockageAux() {
  if (EEPROM_ADDR_AUX + 61 > EEPROM.length()) return;   // v75a : 61 octets

  if (EEPROM.read(EEPROM_ADDR_AUX) != AUX_MAGIC) {
    EEPROM.update(EEPROM_ADDR_AUX, AUX_MAGIC);
    for (byte i = 0; i < 3; i++) EEPROM.put(EEPROM_ADDR_AUX + 1 + i*8, masqueAccueil[i]);
    for (byte i = 0; i < 3; i++) EEPROM.put(EEPROM_ADDR_AUX + 25 + i*4, ordreAccueil[i]);
    for (byte i = 0; i < 3; i++) EEPROM.put(EEPROM_ADDR_AUX + 37 + i*8, ordreAccueil2[i]);
  } else {
    for (byte i = 0; i < 3; i++) {
      EEPROM.get(EEPROM_ADDR_AUX + 1 + i*8, masqueAccueil[i]);
      if (!masqueAccueil[i]) masqueAccueil[i] = MASQUE_ACCUEIL_DEFAUT;
    }
    for (byte i = 0; i < 3; i++) {
      EEPROM.get(EEPROM_ADDR_AUX + 25 + i*4, ordreAccueil[i]);
      EEPROM.get(EEPROM_ADDR_AUX + 37 + i*8, ordreAccueil2[i]);
      // Octets vierges (0xFF) ou invalides -> ordre automatique (255)
      for (byte k = 0; k < 4; k++) {
        if (ordreAccueil[i][k]  >= NB_FONCTIONS) ordreAccueil[i][k]  = 255;
      }
      for (byte k = 0; k < 8; k++) {
        if (ordreAccueil2[i][k] >= NB_FONCTIONS) ordreAccueil2[i][k] = 255;
      }
    }
  }
}

// ---------------------------------------------------------------------------
//  ZONE ROT : masques secondaires + defilement + periode
// ---------------------------------------------------------------------------
void chargerRotation() {
  if (EEPROM_ADDR_ROT + 27 > EEPROM.length()) return;   // v75a : 27 octets
  if (EEPROM.read(EEPROM_ADDR_ROT) != ROT_MAGIC) {
    // v75a : recupere l'ancienne zone (masques 32 bits, adresse 2980)
    if (EEPROM.read(2980) == ROT_MAGIC) {
      for (byte i = 0; i < 3; i++) {
        uint32_t m32; EEPROM.get(2980 + 1 + i*4, m32);
        masqueAccueil2[i] = m32;
      }
      defileActif = EEPROM.read(2980 + 13) != 0;
      periodeGrappe = constrain(EEPROM.read(2980 + 14), 0, 2);
    }
    EEPROM.update(EEPROM_ADDR_ROT, ROT_MAGIC);
    for (byte i = 0; i < 3; i++) EEPROM.put(EEPROM_ADDR_ROT + 1 + i*8, masqueAccueil2[i]);
    EEPROM.update(EEPROM_ADDR_ROT + 25, defileActif ? 1 : 0);
    EEPROM.update(EEPROM_ADDR_ROT + 26, periodeGrappe);
  } else {
    for (byte i = 0; i < 3; i++) {
      EEPROM.get(EEPROM_ADDR_ROT + 1 + i*8, masqueAccueil2[i]);
      if (!masqueAccueil2[i]) masqueAccueil2[i] = MASQUE_ACCUEIL2_DEFAUT;
    }
    defileActif = EEPROM.read(EEPROM_ADDR_ROT + 25) != 0;
    periodeGrappe = constrain(EEPROM.read(EEPROM_ADDR_ROT + 26), 0, 2);
  }
}

void sauverRotation() {
  if (EEPROM_ADDR_ROT + 27 > EEPROM.length()) return;
  for (byte i = 0; i < 3; i++) EEPROM.put(EEPROM_ADDR_ROT + 1 + i*8, masqueAccueil2[i]);
  EEPROM.update(EEPROM_ADDR_ROT + 25, defileActif ? 1 : 0);
  EEPROM.update(EEPROM_ADDR_ROT + 26, periodeGrappe);
}

void sauverMasqueAccueil() {
  EEPROM.put(EEPROM_ADDR_AUX + 1 + modeActuel*8, masqueAccueil[modeActuel]);
}

// v72 : sauve l'ordre du groupe (vert = principal, orange = secondaire)
// du profil actif, dans la zone AUX.
void sauverOrdreAccueil(bool vert) {
  if (vert) EEPROM.put(EEPROM_ADDR_AUX + 25 + modeActuel*4, ordreAccueil[modeActuel]);
  else      EEPROM.put(EEPROM_ADDR_AUX + 37 + modeActuel*8, ordreAccueil2[modeActuel]);
}

// v63 : le journal de bord (64 records EEPROM) est SUPPRIME. La page du
// meme nom devient vide ; le journal des ALARMES (RAM, journal.h) le remplace.

// ---------------------------------------------------------------------------
//  SAUVEGARDE DIFFEREE (regles anti-usure n.1 : update() partout, n.2 : differe)
// ---------------------------------------------------------------------------
void marquerDirty() {
  eepromDirty = true;
  lastEepromChange = millis();
}

void ecrireEeprom() {
  copierRelaisDansProfilCourant();

  int addr = EEPROM_ADDR_MODE;
  EEPROM.put(addr, modeActuel);  addr += sizeof(modeActuel);
  EEPROM.put(addr, masterVeille);  addr += sizeof(masterVeille);
  EEPROM.put(addr, masterNav);     addr += sizeof(masterNav);
  EEPROM.put(addr, masterConfort); addr += sizeof(masterConfort);

  addr = EEPROM_ADDR_PARAMS;
  EEPROM.put(addr, basic);      addr += sizeof(Params);
  EEPROM.put(addr, custom[0]);  addr += sizeof(Params);
  EEPROM.put(addr, custom[1]);

  // La version est ecrite EN DERNIER : ecriture interrompue = reinit propre
  EEPROM.update(EEPROM_ADDR_VERSION, EEPROM_VERSION);

  eepromDirty = false;
  lastEepromChange = millis();
}

void sauverSiNecessaire() {
  if (!eepromDirty) return;
  if (millis() - lastEepromChange < EEPROM_WRITE_DELAY) return;
  ecrireEeprom();
}

void sauverForce() {
  eepromDirty = true;
  ecrireEeprom();
}

// ---------------------------------------------------------------------------
//  INSTANTANES DES MOYENNES (tampon tournant, 4 emplacements)
// ---------------------------------------------------------------------------

// Retrouve l'index du slot le plus frais (seq le plus grand, avec repli
// correct quand le compteur boucle de 255 a 0).
byte slotMoyenneLePlusFrais() {
  byte meilleur = 255;
  byte seqMax = 0;
  for (byte i = 0; i < NB_SLOTS_MOY; i++) {
    InstantaneMoyennes l;
    EEPROM.get(EEPROM_ADDR_MOY + i * TAILLE_SLOT_MOY, l);
    if (l.magic != MOY_MAGIC) continue;
    if (meilleur == 255 || (byte)(l.seq - seqMax) < 128) {
      seqMax = l.seq;
      meilleur = i;
    }
  }
  return meilleur;
}

// Photocopie de secours : appelee toutes les MS_INSTANTANE_MOYENNES par loop()
void memoireInstantaneMoyennes() {
  byte frais = slotMoyenneLePlusFrais();
  InstantaneMoyennes s;
  capteursExporterMoyennes(s);
  s.magic = MOY_MAGIC;
  if (frais == 255) {
    s.seq = 0;                                                    // Premier instantane
    frais = 0;                                                    // On demarre au slot 0
  } else {
    InstantaneMoyennes ancien;
    EEPROM.get(EEPROM_ADDR_MOY + frais * TAILLE_SLOT_MOY, ancien);
    s.seq = (byte)(ancien.seq + 1);                               // Numero suivant
  }
  EEPROM.put(EEPROM_ADDR_MOY + frais * TAILLE_SLOT_MOY, s);       // Alterne A/B/C/D
}

// Au demarrage : restitue l'instantane le plus frais (rien si EEPROM vierge)
void memoireChargerMoyennes() {
  byte meilleur = slotMoyenneLePlusFrais();
  if (meilleur == 255) return;
  InstantaneMoyennes l;
  EEPROM.get(EEPROM_ADDR_MOY + meilleur * TAILLE_SLOT_MOY, l);
  capteursImporterMoyennes(l);
}

// ---------------------------------------------------------------------------
//  ZONE MAREE (v70) : 4 emplacements tournants de 10 octets a l'adresse 2800
//  (zone AUX libre depuis la suppression du journal de bord v63). Chaque
//  emplacement porte sa signature et un numero d'ordre (seq) : au demarrage
//  on retrouve la saisie la plus recente, et l'usure est repartie sur les 4.
// ---------------------------------------------------------------------------
const int  EEPROM_ADDR_MAREE = 2800;
const byte MAREE_MAGIC   = 0xE1;
const byte NB_SLOTS_MAREE = 4;
struct SlotMaree { byte sig, seq; Maree m; };   // 10 octets par emplacement

Maree maree;
static byte mareeSlotCourant = 0;
static byte mareeSeqCourant  = 0;

void chargerMaree() {
  memset(&maree, 0, sizeof(maree));
  if (EEPROM_ADDR_MAREE + NB_SLOTS_MAREE * (int)sizeof(SlotMaree) > (int)EEPROM.length()) return;
  int meilleur = -1;
  byte meilleureSeq = 0;
  for (byte s = 0; s < NB_SLOTS_MAREE; s++) {
    SlotMaree sl;
    EEPROM.get(EEPROM_ADDR_MAREE + s * (int)sizeof(SlotMaree), sl);
    if (sl.sig != MAREE_MAGIC || sl.seq == 0xFF) continue;
    // (byte)(sl.seq - meilleureSeq) < 0x80 : sl.seq est plus RECENT
    if (meilleur < 0 || (byte)(sl.seq - meilleureSeq) < 0x80) {
      meilleur = s;
      meilleureSeq = sl.seq;
    }
  }
  if (meilleur < 0) return;                    // EEPROM vierge : saisie a zero
  SlotMaree sl;
  EEPROM.get(EEPROM_ADDR_MAREE + meilleur * (int)sizeof(SlotMaree), sl);
  maree = sl.m;
  mareeSlotCourant = meilleur;
  mareeSeqCourant = sl.seq;
  // Assainissement : jamais une heure impossible ni une hauteur absurde
  maree.mRef = (maree.mRef / 5) * 5;
  maree.mOpp = (maree.mOpp / 5) * 5;
  maree.hRef10 = constrain(maree.hRef10, 0, 200);
  maree.hOpp10 = constrain(maree.hOpp10, 0, 200);
}

// Ecrite UNIQUEMENT a la validation d'une case (quelques fois par jour au
// plus) : 4 emplacements tournants -> duree de vie de plusieurs decennies.
void sauverMaree() {
  if (EEPROM_ADDR_MAREE + NB_SLOTS_MAREE * (int)sizeof(SlotMaree) > (int)EEPROM.length()) return;
  mareeSlotCourant = (mareeSlotCourant + 1) % NB_SLOTS_MAREE;
  mareeSeqCourant = (mareeSeqCourant >= 0xFE) ? 1 : (byte)(mareeSeqCourant + 1);
  SlotMaree sl = { MAREE_MAGIC, mareeSeqCourant, maree };
  EEPROM.put(EEPROM_ADDR_MAREE + mareeSlotCourant * (int)sizeof(SlotMaree), sl);
}

void effacerMaree() {
  memset(&maree, 0, sizeof(maree));
  sauverMaree();
}

// ---------------------------------------------------------------------------
//  MIGRATIONS v29 -> v30 : les zones GLOBAUX/ROT/MOY ont demenage (le journal
//  a grandi avec les 32 fonctions). On relit les ANCIENNES adresses, on
//  reecrit les nouvelles AVANT que chargerGlobaux/chargerRotation ne lisent.
// ---------------------------------------------------------------------------
struct LegacyInstantaneMoyennes12 {
  byte seq, magic;
  int16_t moy30[12], moy180[12], mins[12], maxs[12];
};

void migrerZonesDepuisV29() {
  // --- Anciens GLOBAUX (adresse 3400, 11 octets utiles) ---
  if (EEPROM.read(3400) == GLOB_MAGIC) {
    masterVeille  = EEPROM.read(3401) ? 1 : 0;
    masterNav     = EEPROM.read(3402) ? 1 : 0;
    masterConfort = EEPROM.read(3403) ? 1 : 0;
    feuxActif     = constrain(EEPROM.read(3404), 0, 3);
    modeActuel    = constrain(EEPROM.read(3405), 0, 2);
    byte h = EEPROM.read(3406), mi = EEPROM.read(3407);
    byte jo = EEPROM.read(3408), mo = EEPROM.read(3409), an = EEPROM.read(3410);
    if (h <= 23 && mi <= 59 && jo >= 1 && jo <= 31 && mo >= 1 && mo <= 12 && an <= 99) {
      heureBase = h;  minuteBase = mi;
      d.heure = h;    d.minute = mi;
      d.jour = jo;    d.mois = mo;
      d.annee = 2000 + an;
      regHeure = h;   regMinute = mi; regJour = jo; regMois = mo; regAnnee = an;
      startMillis = millis();
    }
  }
  // --- Ancien ROT (adresse 3440) : masques 16 bits -> elargis a 32 bits ---
  if (EEPROM.read(3440) == ROT_MAGIC) {
    for (byte i = 0; i < 3; i++) {
      uint16_t m16 = 0;
      EEPROM.get(3441 + i*2, m16);
      masqueAccueil2[i] = m16;
      if (masqueAccueil2[i] & 0xF000) masqueAccueil2[i] = MASQUE_ACCUEIL2_DEFAUT;
    }
    defileActif = EEPROM.read(3447) != 0;
    periodeGrappe = constrain(EEPROM.read(3448), 0, 2);
  }
  // --- Anciennes MOYENNES (adresse 3500, slots de 100 o, format 12 fonctions)
  byte frais = 255, seqMax = 0;
  for (byte i = 0; i < 4; i++) {
    LegacyInstantaneMoyennes12 l;
    EEPROM.get(3500 + i * 100, l);
    if (l.magic != MOY_MAGIC) continue;
    if (frais == 255 || (byte)(l.seq - seqMax) < 128) { seqMax = l.seq; frais = i; }
  }
  if (frais != 255) {
    LegacyInstantaneMoyennes12 ancien;
    EEPROM.get(3500 + frais * 100, ancien);
    InstantaneMoyennes s;                    // Format nouveau (32 fonctions)
    memset(&s, 0, sizeof(s));
    s.magic = MOY_MAGIC;
    s.seq = ancien.seq;
    for (byte i = 0; i < 12; i++) {          // Les 12 anciennes uniquement
      s.moy30[i] = ancien.moy30[i];
      s.moy180[i] = ancien.moy180[i];
      s.mins[i] = ancien.mins[i];
      s.maxs[i] = ancien.maxs[i];
    }
    for (byte i = 12; i < 32; i++) {         // Nouvelles fonctions : jamais mesurees
      s.mins[i] = 32000;
      s.maxs[i] = -32000;
    }
    EEPROM.put(EEPROM_ADDR_MOY, s);          // Un seul slot suffit au demarrage
  }
  // Reecrit GLOBAUX + ROT aux NOUVELLES adresses (avant leur lecture)
  sauverGlobaux();
  sauverRotation();
}

// ---------------------------------------------------------------------------
//  MIGRATION v30 -> v31 : la Liste de fonctions et les durees de bouton
//  passent dans les profils, les masques d'accueil passent a 32 bits, et
//  TOUTES les zones demenagent (le journal de v60 debordait sur GLOBAUX/
//  ROT/MOY : 336 + 10 + 64x40 = 2906 > 2660). Ordre impose : TOUT lire
//  d'abord, ENSUITE seulement ecrire (les zones se chevauchent).
// ---------------------------------------------------------------------------
void migrerZonesDepuisV30() {
  const int OLD_AUX = 6 + 3 * sizeof(LegacyParamsV30);   // 336 sur AVR

  // --- 1. Anciens GLOBAUX (adresse 2660, avec sig2 0xDC = masqueFonctions) --
  uint32_t ancienMasqueFonctions = 0x00000FFF;
  if (EEPROM.read(2660) == GLOB_MAGIC && EEPROM.read(2675) == 0xDC) {
    masterVeille  = EEPROM.read(2661) ? 1 : 0;
    masterNav     = EEPROM.read(2662) ? 1 : 0;
    masterConfort = EEPROM.read(2663) ? 1 : 0;
    feuxActif     = constrain(EEPROM.read(2664), 0, 3);
    modeActuel    = constrain(EEPROM.read(2665), 0, 2);
    byte h = EEPROM.read(2666), mi = EEPROM.read(2667);
    byte jo = EEPROM.read(2668), mo = EEPROM.read(2669), an = EEPROM.read(2670);
    for (byte k = 0; k < 4; k++)
      ancienMasqueFonctions |= ((uint32_t)EEPROM.read(2671 + k)) << (8 * k);
    if (h <= 23 && mi <= 59 && jo >= 1 && jo <= 31 && mo >= 1 && mo <= 12 && an <= 99) {
      heureBase = h;  minuteBase = mi;
      d.heure = h;    d.minute = mi;
      d.jour = jo;    d.mois = mo;
      d.annee = 2000 + an;
      regHeure = h;   regMinute = mi; regJour = jo; regMois = mo; regAnnee = an;
      startMillis = millis();
    }
  }
  // La selection de fonctions devient un reglage de profil : reportee sur
  // les 2 memoires personnelles (Basic garde l'usine verrouillee).
  custom[0].masqueFonctions = ancienMasqueFonctions;
  custom[1].masqueFonctions = ancienMasqueFonctions;

  // --- 2. Ancien ROT (adresse 2700) : masques 16 bits + defilement ----------
  if (EEPROM.read(2700) == ROT_MAGIC) {
    for (byte i = 0; i < 3; i++) {
      uint16_t m16 = 0;
      EEPROM.get(2701 + i*2, m16);
      masqueAccueil2[i] = m16;
    }
    defileActif = EEPROM.read(2707) != 0;
    periodeGrappe = constrain(EEPROM.read(2708), 0, 2);
  }

  // --- 3. Ancien AUX (adresse 336 sur AVR) : masques d'accueil --------------
  // v63 : le journal de bord n'existe plus, on ne recopie que les masques.
  uint32_t anciensMasques[3] = {MASQUE_ACCUEIL_DEFAUT, MASQUE_ACCUEIL_DEFAUT, MASQUE_ACCUEIL_DEFAUT};
  if (EEPROM.read(OLD_AUX) == AUX_MAGIC) {
    for (byte i = 0; i < 3; i++) {
      uint16_t m16 = 0;
      EEPROM.get(OLD_AUX + 1 + i*2, m16);
      anciensMasques[i] = m16;
    }
  }

  // --- 4. Anciennes MOYENNES (adresse 2740, format 32 fonctions identique) --
  byte frais = 255, seqMax = 0;
  for (byte i = 0; i < NB_SLOTS_MOY; i++) {
    InstantaneMoyennes l;
    EEPROM.get(2740 + i * TAILLE_SLOT_MOY, l);
    if (l.magic != MOY_MAGIC) continue;
    if (frais == 255 || (byte)(l.seq - seqMax) < 128) { seqMax = l.seq; frais = i; }
  }
  InstantaneMoyennes gardeMoy;
  bool moyenneValide = (frais != 255);
  if (moyenneValide) EEPROM.get(2740 + frais * TAILLE_SLOT_MOY, gardeMoy);

  // --- 5. Ecritures (les lectures sont terminees) ---------------------------
  for (byte i = 0; i < 3; i++) {
    masqueAccueil[i] = anciensMasques[i];
    EEPROM.put(EEPROM_ADDR_AUX + 1 + i*8, masqueAccueil[i]);
  }
  EEPROM.update(EEPROM_ADDR_AUX, AUX_MAGIC);
  sauverGlobaux();       // Nouvelle adresse, 11 octets (sans masqueFonctions)
  sauverRotation();      // Nouvelle adresse, masques 32 bits
  if (moyenneValide) EEPROM.put(EEPROM_ADDR_MOY, gardeMoy);
}

// ---------------------------------------------------------------------------
//  LECTURE AU DEMARRAGE : version, migrations, profils, globaux
//  Basic est TOUJOURS reecrite a l'usine ; seules MEM 1 et MEM 2 survivent.
// ---------------------------------------------------------------------------
void charger() {
  byte v = EEPROM.read(EEPROM_ADDR_VERSION);

  if (v == EEPROM_VERSION) {
    // Format actuel : Basic usine + lecture des 2 memoires personnelles.
    basic = parametresUsine();
    int addr = EEPROM_ADDR_PARAMS + sizeof(Params);
    EEPROM.get(addr, custom[0]);
    EEPROM.get(addr + sizeof(Params), custom[1]);
    normaliserParams(custom[0]);
    normaliserParams(custom[1]);
  } else if (v == 36) {
    // Migration v36 -> v37 (v75a) : seuilAlarme 32 -> 48, masques 32 -> 64
    // bits. La zone AUX change de layout ET d'adresse (grilles + 48 x 3 o).
    LegacyParamsV36 a[3];
    int addr = EEPROM_ADDR_PARAMS;
    for (byte i = 0; i < 3; i++) { EEPROM.get(addr, a[i]); addr += sizeof(LegacyParamsV36); }
    basic = parametresUsine();
    convertirParamsV36(a[1], custom[0]);
    convertirParamsV36(a[2], custom[1]);
    migrerAuxDepuis(EEPROM_ADDR_PARAMS + 3 * (int)sizeof(LegacyParamsV36));
    sauverForce();                 // Reecrit immediatement au format 37
  } else if (v == 35) {
    // Migration v35 -> v36 (v72h) : champ seuilPosMasque appendu en fin de
    // grille. La zone AUX bouge (grilles + 4 octets) : magic + masques
    // d'accueil + ordres recopies a l'identique (copie ARRIERE, les zones
    // se chevauchent partiellement).
    LegacyParamsV35 a[3];
    int addr = EEPROM_ADDR_PARAMS;
    for (byte i = 0; i < 3; i++) { EEPROM.get(addr, a[i]); addr += sizeof(LegacyParamsV35); }
    basic = parametresUsine();
    convertirParamsV35(a[1], custom[0]);
    convertirParamsV35(a[2], custom[1]);
    migrerAuxDepuis(EEPROM_ADDR_PARAMS + 3 * (int)sizeof(LegacyParamsV35));
    sauverForce();                 // Reecrit immediatement au format 37
  } else if (v == 34) {
    // Migration v34 -> v35 (v72d) : grille IDENTIQUE, on relit 3 Params
    // tels quels puis on remappe les index des 2 veilles vers les
    // nouvelles tables de durees (AUX/masques/ordres d'accueil intacts :
    // sizeof(Params) n'a pas bouge, l'adresse AUX reste la bonne).
    LegacyParamsV35 a[3];          // v75a : la grille v34 = layout v35 (128 o)
    int addr = EEPROM_ADDR_PARAMS;
    for (byte i = 0; i < 3; i++) { EEPROM.get(addr, a[i]); addr += sizeof(LegacyParamsV35); }
    basic = parametresUsine();
    convertirParamsV35(a[1], custom[0]);
    convertirParamsV35(a[2], custom[1]);
    convertirParamsV34(custom[0], custom[0]);   // remap des tables de veilles
    convertirParamsV34(custom[1], custom[1]);
    migrerAuxDepuis(EEPROM_ADDR_PARAMS + 3 * (int)sizeof(LegacyParamsV35));
    sauverForce();                 // Reecrit immediatement au format 37
  } else if (v == 33) {
    // Migration v33 -> v34 (v71) : champ veille1 appendu en fin de grille.
    LegacyParamsV33 a[3];
    int addr = EEPROM_ADDR_PARAMS;
    for (byte i = 0; i < 3; i++) { EEPROM.get(addr, a[i]); addr += sizeof(LegacyParamsV33); }
    basic = parametresUsine();
    convertirParamsV33(a[1], custom[0]);
    convertirParamsV33(a[2], custom[1]);
    // Masques d'accueil relus a l'ANCIENNE adresse AUX (6 + 3 x 127 = 387).
    const int OLD_AUX = EEPROM_ADDR_PARAMS + 3 * sizeof(LegacyParamsV33);
    if (EEPROM.read(OLD_AUX) == AUX_MAGIC)
      for (byte i = 0; i < 3; i++) {
        uint32_t m32; EEPROM.get(OLD_AUX + 1 + i*4, m32);
        masqueAccueil[i] = m32;    // v75a : elargi a 64 bits
      }
    sauverForce();                 // Reecrit immediatement au format 34
  } else if (v == 32) {
    // Migration v32 -> v33 (v65) : volumes par geste appendus en fin de grille.
    LegacyParamsV32 a[3];
    int addr = EEPROM_ADDR_PARAMS;
    for (byte i = 0; i < 3; i++) { EEPROM.get(addr, a[i]); addr += sizeof(LegacyParamsV32); }
    basic = parametresUsine();
    convertirParamsV32(a[1], custom[0]);
    convertirParamsV32(a[2], custom[1]);
    // Masques d'accueil relus a l'ANCIENNE adresse AUX (6 + 3 x 125 = 381).
    const int OLD_AUX = EEPROM_ADDR_PARAMS + 3 * sizeof(LegacyParamsV32);
    if (EEPROM.read(OLD_AUX) == AUX_MAGIC)
      for (byte i = 0; i < 3; i++) {
        uint32_t m32; EEPROM.get(OLD_AUX + 1 + i*4, m32);
        masqueAccueil[i] = m32;    // v75a : elargi a 64 bits
      }
    sauverForce();                 // Reecrit immediatement au format 33
  } else if (v == 31) {
    // Migration v31 -> v32 (v63) : nouveaux reglages sonores appendus en fin
    // de grille + journal de bord supprime (l'AUX change d'adresse).
    LegacyParamsV31 a[3];
    int addr = EEPROM_ADDR_PARAMS;
    for (byte i = 0; i < 3; i++) { EEPROM.get(addr, a[i]); addr += sizeof(LegacyParamsV31); }
    basic = parametresUsine();
    convertirParamsV31(a[1], custom[0]);
    convertirParamsV31(a[2], custom[1]);
    // Masques d'accueil : relus a l'ANCIENNE adresse AUX (357 sur AVR), ils
    // seront reecrits a la nouvelle par initialiserStockageAux() du setup.
    const int OLD_AUX = EEPROM_ADDR_PARAMS + 3 * sizeof(LegacyParamsV31);
    if (EEPROM.read(OLD_AUX) == AUX_MAGIC)
      for (byte i = 0; i < 3; i++) {
        uint32_t m32; EEPROM.get(OLD_AUX + 1 + i*4, m32);
        masqueAccueil[i] = m32;    // v75a : elargi a 64 bits
      }
    sauverForce();                 // Reecrit immediatement au format 32
  } else if (v == 30) {
    // Migration v30 -> v31 : reglages par profil, masques 32 bits, zones
    // recalees (le journal debordait sur GLOBAUX/ROT/MOY en v60).
    LegacyParamsV30 a[3];
    int addr = EEPROM_ADDR_PARAMS;
    for (byte i = 0; i < 3; i++) { EEPROM.get(addr, a[i]); addr += sizeof(LegacyParamsV30); }
    basic = parametresUsine();
    convertirParamsV30(a[1], custom[0]);
    convertirParamsV30(a[2], custom[1]);
    migrerZonesDepuisV30();        // Lit les anciennes zones puis reecrit tout
    sauverForce();                 // Reecrit immediatement au format 31
  } else if (v == 29) {
    // Migration v29 -> v30 : 32 fonctions, masques 32 bits, zones deplacees.
    LegacyParamsV29 a[3];
    int addr = EEPROM_ADDR_PARAMS;
    for (byte i = 0; i < 3; i++) { EEPROM.get(addr, a[i]); addr += sizeof(LegacyParamsV29); }
    basic = parametresUsine();
    convertirParamsV29(a[1], custom[0]);
    convertirParamsV29(a[2], custom[1]);
    migrerZonesDepuisV29();
    sauverForce();                 // Reecrit immediatement au format 30
  } else if (v == 28) {
    // Migration v28 -> v30 : ajout de delaiSilence + extension 32 fonctions.
    LegacyParamsV28 a[3];
    int addr = EEPROM_ADDR_PARAMS;
    for (byte i = 0; i < 3; i++) { EEPROM.get(addr, a[i]); addr += sizeof(LegacyParamsV28); }
    basic = parametresUsine();
    convertirParamsV28(a[1], custom[0]);
    convertirParamsV28(a[2], custom[1]);
    migrerZonesDepuisV29();
    sauverForce();
  } else if (v == 26 || v == 27) {
    // Migrations v26/v27 -> v30 (champs supprimes, memes adresses de base).
    LegacyParamsV26 a[3];
    int addr = EEPROM_ADDR_PARAMS;
    for (byte i = 0; i < 3; i++) { EEPROM.get(addr, a[i]); addr += sizeof(LegacyParamsV26); }
    basic = parametresUsine();
    convertirParamsV26(a[1], custom[0]);
    convertirParamsV26(a[2], custom[1]);
    migrerZonesDepuisV29();
    sauverForce();
  } else {
    // EEPROM vierge ou version inconnue : configuration usine complete.
    basic = parametresUsine();
    custom[0] = parametresUsine();
    custom[1] = parametresUsine();
    modeActuel = 0;
    courant = &basic;
    for (int i = 0; i < NB_RELAIS; i++) relaisInternes[i] = courant->etatRelais[i];
    sauverForce();
  }

  chargerGlobaux();                // Fusibles + feux + mode actif + horloge + fonctions

  if (modeActuel != 0) {           // La memoire active est celle des GLOBAUX
    modeActuel = constrain(modeActuel, 0, 2);
    courant = &custom[modeActuel - 1];
    for (int i = 0; i < NB_RELAIS; i++) relaisInternes[i] = courant->etatRelais[i];
  }
}
