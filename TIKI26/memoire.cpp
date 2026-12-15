#include "memoire.h"
#include <EEPROM.h>
#include "capteurs.h"

Params basic;
Params custom[2];
Params* courant = &basic;
int8_t modeActuel = 0;
int8_t masterVeille  = 1;
int8_t masterNav     = 1;
int8_t masterConfort = 1;
int8_t feuxActif     = 0;
int8_t relaisInternes[NB_RELAIS];
uint32_t masqueFonctions = 0x00000FFF;   // Usine : les 12 fonctions historiques

const int EEPROM_ADDR_VERSION = 0;
const int EEPROM_ADDR_MODE    = 1;
const int EEPROM_ADDR_PARAMS  = 6;
const int EEPROM_ADDR_AUX = EEPROM_ADDR_PARAMS + 3 * sizeof(Params);  // 336
const byte AUX_MAGIC = 0xD7;

const int EEPROM_ADDR_GLOB = 2660;   // v60 : recompactee (le journal a grandi)
const byte GLOB_MAGIC = 0xDB;
const byte GLOB_MAGIC2 = 0xDC;       // Presente seulement si masqueFonctions valide

const int EEPROM_ADDR_ROT = 2700;
const byte ROT_MAGIC = 0xD8;

// ---- Instantanes des moyennes : 4 emplacements tournants ----
// L'usure est repartie sur 4 copies ; on retrouve la plus fraiche grace au
// numero d'ordre (seq). Duree de vie calculee : ~45 ans.
const int  EEPROM_ADDR_MOY = 2740;
const byte MOY_MAGIC  = 0xD9;
const byte NB_SLOTS_MOY   = 4;
const int  TAILLE_SLOT_MOY = 264;    // sizeof(InstantaneMoyennes) = 258 < 264

const uint16_t MASQUE_ACCUEIL_DEFAUT  = (1U<<0) | (1U<<2) | (1U<<3) | (1U<<6);
const uint16_t MASQUE_ACCUEIL2_DEFAUT = (1U<<4) | (1U<<5) | (1U<<8) | (1U<<10);
uint16_t masqueAccueil[3]  = {MASQUE_ACCUEIL_DEFAUT,  MASQUE_ACCUEIL_DEFAUT,  MASQUE_ACCUEIL_DEFAUT};
uint16_t masqueAccueil2[3] = {MASQUE_ACCUEIL2_DEFAUT, MASQUE_ACCUEIL2_DEFAUT, MASQUE_ACCUEIL2_DEFAUT};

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
  p.alarmesMasque   = (1UL<<0) | (1UL<<3) | (1UL<<6);
  p.seuilBasMasque  = (1UL<<3) | (1UL<<6);
  for (byte a = 0; a < 32; a++) p.seuilAlarme[a] = seuilDefautInstrument(a);
  p.ledOn = 1;  p.ledForce = 5;
  p.volumeClic = 4;  p.volumeAlarme = 7;  p.sonClic = 1;
  p.lumiere = 8;  p.veille = 2;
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
  p.volumeClic = constrain(p.volumeClic, 0, 10);
  p.volumeAlarme = constrain(p.volumeAlarme, 0, 10);
  p.sonClic = p.sonClic ? 1 : 0;
  p.lumiere = constrain(p.lumiere, 1, 10);
  p.veille = constrain(p.veille, 0, 3);
  p.delaiSilence = constrain(p.delaiSilence, 0, 2);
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
    if (masque12 & (1U << a))  p.alarmesMasque  |= (1UL << a);
    if (bas12 & (1U << a))     p.seuilBasMasque |= (1UL << a);
  }
  for (byte a = 12; a < 32; a++) p.seuilAlarme[a] = seuilDefautInstrument(a);
}

void convertirParamsV28(const LegacyParamsV28 &ancien, Params &nouveau) {
  memset(&nouveau, 0, sizeof(nouveau));   // La grille 32 fonctions est plus grande
  memcpy(&nouveau, &ancien, sizeof(LegacyParamsV28));
  nouveau.delaiSilence = 1;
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
  memcpy(nouveau.etatRelais, ancien.etatRelais, NB_RELAIS);
  etendreParams12vers32(nouveau, ancien.seuilAlarme, ancien.alarmesMasque, ancien.seuilBasMasque);
  nouveau.alarmesMasque &= 0x0FFF;
  nouveau.seuilBasMasque &= 0x0FFF;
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
//  Layout : 0=sig 1..3=fusibles 4=feux 5=mode 6..10=horloge 11..14=masqueFonctions 15=sig2
// ---------------------------------------------------------------------------
void sauverGlobaux() {
  if (EEPROM_ADDR_GLOB + 16 > EEPROM.length()) return;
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
  uint32_t mf = masqueFonctions;
  for (byte k = 0; k < 4; k++) EEPROM.update(EEPROM_ADDR_GLOB + 11 + k, mf >> (8 * k));
  EEPROM.update(EEPROM_ADDR_GLOB + 15, GLOB_MAGIC2);
}

void chargerGlobaux() {
  if (EEPROM_ADDR_GLOB + 16 > EEPROM.length()) return;
  if (EEPROM.read(EEPROM_ADDR_GLOB) != GLOB_MAGIC) { sauverGlobaux(); return; }
  masterVeille  = EEPROM.read(EEPROM_ADDR_GLOB + 1) ? 1 : 0;
  masterNav     = EEPROM.read(EEPROM_ADDR_GLOB + 2) ? 1 : 0;
  masterConfort = EEPROM.read(EEPROM_ADDR_GLOB + 3) ? 1 : 0;
  feuxActif     = constrain(EEPROM.read(EEPROM_ADDR_GLOB + 4), 0, 3);
  modeActuel    = constrain(EEPROM.read(EEPROM_ADDR_GLOB + 5), 0, 2);

  if (EEPROM.read(EEPROM_ADDR_GLOB + 15) == GLOB_MAGIC2) {
    uint32_t mf = 0;
    for (byte k = 0; k < 4; k++)
      mf |= ((uint32_t)EEPROM.read(EEPROM_ADDR_GLOB + 11 + k)) << (8 * k);
    masqueFonctions = mf;
  }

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
}

// ---------------------------------------------------------------------------
//  ZONE AUX : masques d'accueil + entete du journal
// ---------------------------------------------------------------------------
void initialiserStockageAux() {
  if (EEPROM_ADDR_AUX + 1 + 9 + 64 * 40 > EEPROM.length()) return;

  if (EEPROM.read(EEPROM_ADDR_AUX) != AUX_MAGIC) {
    EEPROM.update(EEPROM_ADDR_AUX, AUX_MAGIC);
    for (byte i = 0; i < 3; i++) EEPROM.put(EEPROM_ADDR_AUX + 1 + i*2, masqueAccueil[i]);
  } else {
    for (byte i = 0; i < 3; i++) {
      EEPROM.get(EEPROM_ADDR_AUX + 1 + i*2, masqueAccueil[i]);
      if (!masqueAccueil[i] || (masqueAccueil[i] & 0xF000)) masqueAccueil[i] = MASQUE_ACCUEIL_DEFAUT;
    }
  }

  int ja = EEPROM_ADDR_AUX + 1 + 6;
  if (EEPROM.read(ja) != 0xA6) {
    EEPROM.update(ja, 0xA6);
    EEPROM.update(ja + 1, 0); EEPROM.update(ja + 2, 0);
  }
}

// ---------------------------------------------------------------------------
//  ZONE ROT : masques secondaires + defilement + periode
// ---------------------------------------------------------------------------
void chargerRotation() {
  if (EEPROM_ADDR_ROT + 9 > EEPROM.length()) return;
  if (EEPROM.read(EEPROM_ADDR_ROT) != ROT_MAGIC) {
    EEPROM.update(EEPROM_ADDR_ROT, ROT_MAGIC);
    for (byte i = 0; i < 3; i++) EEPROM.put(EEPROM_ADDR_ROT + 1 + i*2, masqueAccueil2[i]);
    EEPROM.update(EEPROM_ADDR_ROT + 7, 1);
    EEPROM.update(EEPROM_ADDR_ROT + 8, 0);
  } else {
    for (byte i = 0; i < 3; i++) {
      EEPROM.get(EEPROM_ADDR_ROT + 1 + i*2, masqueAccueil2[i]);
      if (masqueAccueil2[i] & 0xF000) masqueAccueil2[i] = MASQUE_ACCUEIL2_DEFAUT;
    }
    defileActif = EEPROM.read(EEPROM_ADDR_ROT + 7) != 0;
    periodeGrappe = constrain(EEPROM.read(EEPROM_ADDR_ROT + 8), 0, 2);
  }
}

void sauverRotation() {
  if (EEPROM_ADDR_ROT + 9 > EEPROM.length()) return;
  for (byte i = 0; i < 3; i++) EEPROM.put(EEPROM_ADDR_ROT + 1 + i*2, masqueAccueil2[i]);
  EEPROM.update(EEPROM_ADDR_ROT + 7, defileActif ? 1 : 0);
  EEPROM.update(EEPROM_ADDR_ROT + 8, periodeGrappe);
}

void sauverMasqueAccueil() {
  EEPROM.put(EEPROM_ADDR_AUX + 1 + modeActuel*2, masqueAccueil[modeActuel]);
}

// ---------------------------------------------------------------------------
//  JOURNAL DE BORD : point compact, tampon circulaire de 64
//  (usure repartie sur 64 cellules -> regle anti-usure n.3)
// ---------------------------------------------------------------------------
struct JournalRecord {
  uint16_t minuteJour;
  uint8_t jour, mois;
  uint16_t annee;
  int32_t latitudeE6, longitudeE6;
  uint16_t cap10, vitesse10, vent10, directionVent10;
  uint16_t fond10, temperatureEau10, batterie100, charge10;
  uint16_t tensionMoteur100, carburant10, solaireW, eolienW;
  uint8_t evenement;
  uint8_t flags;
};
const byte NB_JOURNAL_MAX = 64;
const unsigned long INTERVALLE_JOURNAL_AUTO = 900000UL;   // 15 min
byte journalHead = 0, journalCount = 0;

int adresseJournal(byte index) {
  return EEPROM_ADDR_AUX + 1 + 9 + sizeof(JournalRecord) * index;
}

void ajouterPointJournal(byte evenement) {
  JournalRecord r;
  r.minuteJour = (uint16_t)d.heure * 60U + d.minute;
  r.jour = d.jour; r.mois = d.mois; r.annee = d.annee;
  r.latitudeE6  = (int32_t)lround(d.latitude  * 1000000.0f);
  r.longitudeE6 = (int32_t)lround(d.longitude * 1000000.0f);
  r.cap10 = (uint16_t)constrain((int)lround(d.cap*10), 0, 3599);
  r.vitesse10 = (uint16_t)constrain((int)lround(d.vitesse*10), 0, 999);
  r.vent10 = (uint16_t)constrain((int)lround(d.vent*10), 0, 999);
  r.directionVent10 = (uint16_t)constrain((int)lround(d.directionVent*10), 0, 3599);
  r.fond10 = (uint16_t)constrain((int)lround(d.fond*10), 0, 999);
  r.temperatureEau10 = (uint16_t)constrain((int)lround(d.tEau*10), 0, 999);
  r.batterie100 = (uint16_t)constrain((int)lround(d.v200*100), 0, 3000);
  r.charge10 = (uint16_t)constrain((int)lround(d.soc*10), 0, 1000);
  r.tensionMoteur100 = (uint16_t)constrain((int)lround(d.vMot*100), 0, 3000);
  r.carburant10 = (uint16_t)constrain((int)lround(d.carburant*10), 0, 1000);
  r.solaireW = (uint16_t)constrain((int)lround(d.pPV), 0, 65535);
  r.eolienW = (uint16_t)constrain((int)lround(d.pEol), 0, 65535);
  r.evenement = evenement;
  r.flags = (SIMULATION_ACTIVEE ? 1 : 0) | (d.moteur ? 2 : 0);
  EEPROM.put(adresseJournal(journalHead), r);
  journalHead = (journalHead + 1) % NB_JOURNAL_MAX;
  if (journalCount < NB_JOURNAL_MAX) journalCount++;
  int ja = EEPROM_ADDR_AUX + 1 + 6;
  EEPROM.update(ja, 0xA6);
  EEPROM.update(ja + 1, journalHead);
  EEPROM.update(ja + 2, journalCount);
}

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
  // --- Ancien ROT (adresse 3440) ---
  if (EEPROM.read(3440) == ROT_MAGIC) {
    for (byte i = 0; i < 3; i++) {
      EEPROM.get(3441 + i*2, masqueAccueil2[i]);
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
    masqueFonctions = 0x00000FFF;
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
