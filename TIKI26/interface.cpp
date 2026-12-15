#include "interface.h"
#include <EEPROM.h>
#include "capteurs.h"

// Prototypes internes (definitions plus bas dans ce fichier)
extern const byte NB_JOURNAL_CATEGORIES;   // definis dans la section JOURNAL
extern const byte JOURNAL_NB_OPTIONS;
byte journalNbChamps(byte cat);
void lireCategorieJournal(byte i, char* buf, byte n);
void lireChampJournal(byte cat, byte ch, char* buf, byte n);
void lireOptionJournal(byte i, char* buf, byte n);
void dessinerBarreSeuil(int x, int y, byte ins);
void dessinerEnteteCarte(int x, int y, byte ins);
void dessinerCarteFond(int x, int y, byte ins);
void majValeurCarte(byte slot, bool force = false);
void dessinerIndicateurs();
int8_t insCellule(byte i);
void dessinerCelluleSecondaire(byte i);
void dessinerCellulesRotation();
void majValeursCellulesSecondaires();
void dessinerIconePage(int x, int y, uint16_t c);
void dessinerLigneJournal(byte i);
void dessinerSyntheseAlarmes();
void dessinerFicheAlarme();
void dessinerMenuFond();
void dessinerCorpsMenu();
void dessinerBoutonPopupMemoire(byte k);
void assurerLigneVisibleAlarmes();
void dessinerLigneAlerte(byte code, int y);
uint16_t hashLigneAlerte(byte code);
byte alertesListe(byte* liste);
void dessinerLigneFonction(byte i);
void majCompteurPageAlertes();

// ===========================================================================
//  SECTION THEMES
// ===========================================================================
struct Theme {
  uint16_t fond, panneau, ligne, texte, turq, menthe, orange, rose, bleu, select, selTxt;
};
const Theme THEMES[5] PROGMEM = {
  {0xFFFF, 0xE71C, 0xA534, 0x0000, 0x0260, 0x46C0, 0xC260, 0x8410, 0x435C, 0xFFE0, 0x0000},
  {0x0000, 0x1082, 0x3A6F, 0xFFFF, 0x8FE0, 0xBEDF, 0xFD60, 0xEA7B, 0x1DFF, 0x05FF, 0x0000},
  {0x0000, 0x2104, 0x8410, 0xFFFF, 0xFFFF, 0xBDF7, 0xFFFF, 0x8410, 0x630C, 0xFFFF, 0x0000},
  {0x0210, 0x2145, 0x5AEB, 0xFFFF, 0x07FF, 0x07E0, 0xFD20, 0xF81F, 0x2DFF, 0xFFE0, 0x0000},
  {0x380C, 0x6B4D, 0x9CF3, 0xFFFF, 0xFDCF, 0x8FE0, 0xFB60, 0xF9C4, 0xB07F, 0x07E0, 0x0000}
};
const char T_JOUR[]    PROGMEM = "Jour";
const char T_NUIT[]    PROGMEM = "Nuit";
const char T_SIMPLE[]  PROGMEM = "Simple";
const char T_COULEUR[] PROGMEM = "Couleur";
const char T_FANTAIS[] PROGMEM = "Fantaisie";
const char* const NOM_THEMES[] PROGMEM = {T_JOUR, T_NUIT, T_SIMPLE, T_COULEUR, T_FANTAIS};

int8_t themeActuel = 1;
uint16_t C_NUIT, C_PANNEAU, C_LIGNE, C_BLANC, C_TURQ, C_MENTHE,
         C_ORANGE, C_ROSE, C_BLEU, C_SELECT, C_SEL_TXT;

void appliquerTheme(byte t) {
  byte k = constrain(t, 0, 4);
  C_NUIT    = pgm_read_word(&THEMES[k].fond);
  C_PANNEAU = pgm_read_word(&THEMES[k].panneau);
  C_LIGNE   = pgm_read_word(&THEMES[k].ligne);
  C_BLANC   = pgm_read_word(&THEMES[k].texte);
  C_TURQ    = pgm_read_word(&THEMES[k].turq);
  C_MENTHE  = pgm_read_word(&THEMES[k].menthe);
  C_ORANGE  = pgm_read_word(&THEMES[k].orange);
  C_ROSE    = pgm_read_word(&THEMES[k].rose);
  C_BLEU    = pgm_read_word(&THEMES[k].bleu);
  C_SELECT  = pgm_read_word(&THEMES[k].select);
  C_SEL_TXT = pgm_read_word(&THEMES[k].selTxt);
}
void appliquerPaletteActive() { appliquerTheme(themeActuel); }

void chargerTheme() {           // Theme : 2 octets tout en fin d'EEPROM
  const int a = EEPROM.length() - 2;
  if (EEPROM.read(a) != 0x72) {
    themeActuel = 1;
    EEPROM.update(a, 0x72); EEPROM.update(a + 1, themeActuel);
  } else {
    themeActuel = constrain(EEPROM.read(a + 1), 0, 4);
  }
}
void sauverTheme() {
  const int a = EEPROM.length() - 2;
  EEPROM.update(a, 0x72); EEPROM.update(a + 1, themeActuel);
}
void changerTheme() {
  themeActuel = (themeActuel + 1) % 5;
  appliquerTheme(themeActuel);
  sauverTheme();
}

// ===========================================================================
//  SECTION ECRAN
// ===========================================================================
Adafruit_ST7789 tft = Adafruit_ST7789(-1, TFT_DC, TFT_RST);

// ===========================================================================
//  SECTION ETAT DE NAVIGATION (variables de l'interface elle-meme)
// ===========================================================================
ConfirmType confirmation = CONF_NONE;
int confirmSelection = 0;
PendingKind pendingAction = PENDING_AUCUN;
int pendingLigne = 0;
int page = PAGE_ACCUEIL;
int profondeur = 0;
const Menu* pile[5];
byte idx[5];
byte debutFenetre[5] = {0, 0, 0, 0, 0};   // Debut de la fenetre visible, par niveau
bool edition = false;
bool ecranNoir = false;
bool veilleDemandee = false;
bool pageSpecialActive = false;
bool fonPickerActive = false;              // Ecran LISTE DE FONCTIONS
byte fonPickerSelection = 0, fonPickerFenetre = 0;
bool popupMemoire = false;
byte popupMemoireSelection = 0;
bool pagePicker = false, homePicker = false;
byte pagePickerSelection = 0, pickerSelection = 0;
byte homePickerFenetre = 0;                // Fenetre du picker accueil (36 lignes)
// Picker "Affich. accueil" : 3 options + 32 fonctions + RETOUR, 15 visibles
const byte PICKER_NB_LIGNES = NB_FONCTIONS + 4;
const byte PICKER_VISIBLES  = 15;
bool groupeVert = true;
byte indexGrappe = 0;
unsigned long tGrappe = 0;
int8_t instrumentsAccueil[4]  = {0, 2, 3, 6};
int8_t instrumentsAccueil2[4] = {4, 5, 8, 10};
bool forceAccueil = true;
bool alarmeMenuOuvert = false;
bool editionAlarme = false, seuilAlarmeEnEdition = false, delaiEnEdition = false;
byte alarmeInstrumentSelection = 0, alarmeChampSelection = 0, premiereLigneAlarmes = 0;
const byte HAUT_LIGNE0 = 36;
const byte HAUT_LIGNE = 26;
byte journalNiveau = 0, journalSelection = 0, journalCategorie = 0;
byte journalChamp = 0, journalOption = 0;
char journalMessage[32] = "Aucune saisie pour le moment.";

// ===========================================================================
//  SECTION MENUS : definitions (textes en FLASH, chaines NOMMEES)
//  Modifier un sous-menu ici = l'affichage suit automatiquement (m->nb).
// ===========================================================================
const char TT_VEILLE[]  PROGMEM = "VEILLE";
const char TT_NAV[]     PROGMEM = "NAVIGATION";
const char TT_CONF[]    PROGMEM = "CONFORT";
const char TT_MODE[]    PROGMEM = "MODE";
const char TT_INSTR[]   PROGMEM = "INSTRUMENTS";
const char TT_HORLOGE[] PROGMEM = "HORLOGE";
const char TT_ECRAN[]   PROGMEM = "ECRAN";
const char TT_SON[]     PROGMEM = "SON";
const char TT_REGL[]    PROGMEM = "REGLAGES";
const char TT_ALARMES[] PROGMEM = "ALARMES";
const char TT_ALERTES[] PROGMEM = "ALERTES";
const char TT_INFOS[]   PROGMEM = "INFOS A BORD";
const char TT_JOURNAL[] PROGMEM = "JOURNAL DE BORD";
const char TT_CHOIXP[]  PROGMEM = "CHOIX DES PAGES";

const char P_POMPE[]   PROGMEM = "Pompe";
const char P_VBAB[]    PROGMEM = "Ventil BAB";
const char P_VTRI[]    PROGMEM = "Ventil TRI";
const char P_PILOTE[]  PROGMEM = "Pilote";
const char P_COMPAS[]  PROGMEM = "Compas";
const char P_GPS[]     PROGMEM = "GPS";
const char P_VHF[]     PROGMEM = "VHF/AIS";
const char P_ANEMO[]   PROGMEM = "Anemo";
const char P_SPEED[]   PROGMEM = "Speed";
const char P_SONDES[]  PROGMEM = "Sondes";
const char P_TAC[]     PROGMEM = "12V TAC";
const char P_ECL[]     PROGMEM = "Eclairage";
const char P_FROID[]   PROGMEM = "Froid";
const char P_EAU[]     PROGMEM = "Eau";
const char P_SONR[]    PROGMEM = "Son";
const char P_LUM1[]    PROGMEM = "Lumiere 1";
const char P_LUM2[]    PROGMEM = "Lumiere 2";
const char P_USB1[]    PROGMEM = "USB 1";
const char P_USB2[]    PROGMEM = "USB 2";
const char P_V1[]      PROGMEM = "12V 1";
const char P_V2[]      PROGMEM = "12V 2";
const char P_VEILLM[]  PROGMEM = "Veille";
const char P_NAVIG[]   PROGMEM = "Navigation";
const char P_CONFO[]   PROGMEM = "Confort";
const char P_FEUX[]    PROGMEM = "Feux route";
const char P_DVEILLE[] PROGMEM = "Detail Veille";
const char P_DNAV[]    PROGMEM = "Detail Nav";
const char P_DCONF[]   PROGMEM = "Detail Confort";
const char P_MODER[]   PROGMEM = "Mode";
const char P_HEURES[]  PROGMEM = "Heures";
const char P_MINUTES[] PROGMEM = "Minutes";
const char P_JOURR[]   PROGMEM = "Jour";
const char P_MOIS[]    PROGMEM = "Mois";
const char P_ANNEE[]   PROGMEM = "Annee (20xx)";
const char P_LUMIERE[] PROGMEM = "Lumiere";
const char P_VEILLEE[] PROGMEM = "Veille";
const char P_LEDON[]   PROGMEM = "LED allumee";
const char P_LEDF[]    PROGMEM = "LED force";
const char P_COUPER[]  PROGMEM = "Couper ecran";
const char P_VC[]      PROGMEM = "Volume clic (1-10)";
const char P_VA[]      PROGMEM = "Volume alarme (1-10)";
const char P_SONC[]    PROGMEM = "Clic sur action";
const char P_BCLIC[]   PROGMEM = "Duree du bip (ms)";
const char P_REGL_E[]  PROGMEM = "Ecran";
const char P_REGL_S[]  PROGMEM = "Son";
const char P_REGL_H[]  PROGMEM = "Horloge";
const char P_REGL_B[]  PROGMEM = "Bouton";
const char P_AFFICH[]  PROGMEM = "Affich. accueil";
const char P_THEME[]   PROGMEM = "Theme";
const char P_RESET1[]  PROGMEM = "Reset memoire 1";
const char P_RESET2[]  PROGMEM = "Reset memoire 2";
const char P_VENTI[]   PROGMEM = "Vent";
const char P_ANGLEI[]  PROGMEM = "Angle";
const char P_VITESI[]  PROGMEM = "Vitesse";
const char P_CAPI[]    PROGMEM = "Cap";
const char P_FONDI[]   PROGMEM = "Fond";
const char P_EAUI[]    PROGMEM = "Eau";
const char P_B200I[]   PROGMEM = "Batt200";
const char P_COURI[]   PROGMEM = "Courant";
const char P_CHARGI[]  PROGMEM = "Charge";
const char P_BMOTI[]   PROGMEM = "BattMot";
const char P_SOLI[]    PROGMEM = "Solaire";
const char P_EOLI[]    PROGMEM = "Eolien";

const char T_BASIC[]   PROGMEM = "Basic";
const char T_MEM1[]    PROGMEM = "MEM 1";
const char T_MEM2[]    PROGMEM = "MEM 2";
const char T_AUTO[]    PROGMEM = "AUTO";
const char T_OFF[]     PROGMEM = "OFF";
const char T_ON[]      PROGMEM = "ON";
const char T_VOILE[]   PROGMEM = "Voile";
const char T_MOTEUR[]  PROGMEM = "Moteur";
const char T_MOUILL[]  PROGMEM = "Mouillage";
const char T_ROUGE[]   PROGMEM = "Rouge";
const char T_VERT[]    PROGMEM = "Vert";
const char T_10S[]     PROGMEM = "10s";
const char T_30S[]     PROGMEM = "30s";
const char T_1MIN[]    PROGMEM = "1min";
const char T_2MIN[]    PROGMEM = "2min";
const char T_4MIN[]    PROGMEM = "4min";
const char T_5MIN[]    PROGMEM = "5min";
const char T_5S[]      PROGMEM = "5s";
const char T_12S[]     PROGMEM = "12s";
const char T_20S[]     PROGMEM = "20s";
const char T_PALARM[]  PROGMEM = "ALARMES";
const char T_PACCUEIL[] PROGMEM = "ACCUEIL";
const char T_PMODE[]   PROGMEM = "MODE";
const char T_PINSTR[]  PROGMEM = "INSTRUMENTS";
const char T_PINFOS[]  PROGMEM = "INFOS A BORD";
const char T_PJOURNAL[] PROGMEM = "JOURNAL";
const char T_PREGL[]   PROGMEM = "REGLAGES";
const char T_PALERTES[] PROGMEM = "ALERTES";
const char TT_FONCT[]  PROGMEM = "FONCTIONS";
const char P_FONCT[]   PROGMEM = "Liste fonctions";

const char* const NOM_MODE[]            PROGMEM = {T_BASIC, T_MEM1, T_MEM2};
const char* const NOM_POMPE[]           PROGMEM = {T_AUTO, T_OFF, T_ON};
const char* const NOM_FEUX[]            PROGMEM = {T_OFF, T_VOILE, T_MOTEUR, T_MOUILL};
const char* const NOM_ECL[]             PROGMEM = {T_OFF, T_ROUGE, T_VERT};
const char* const NOM_VEILLE[]          PROGMEM = {T_10S, T_30S, T_1MIN, T_4MIN};
const char* const NOM_SILENCE[]         PROGMEM = {T_1MIN, T_2MIN, T_5MIN};
const char* const NOM_PERIODES_GRAPPE[] PROGMEM = {T_5S, T_12S, T_20S};
const char* const NOMS_PAGES[]          PROGMEM = {T_PALARM, T_PALERTES, T_PACCUEIL, T_PMODE, T_PINSTR, T_PINFOS, T_PJOURNAL, T_PREGL};

MENU(mVeille, TT_VEILLE,
  CHOIX(P_POMPE, basic.modePompe, NOM_POMPE),
  REL(P_VBAB, R_VBAB),
  REL(P_VTRI, R_VTRI)
);
MENU(mNav, TT_NAV,
  REL(P_PILOTE, R_PILOTE), REL(P_COMPAS, R_COMPAS), REL(P_GPS, R_GPS),
  REL(P_VHF, R_VHF), REL(P_ANEMO, R_ANEMO), REL(P_SPEED, R_SPEED),
  REL(P_SONDES, R_SONDES), REL(P_TAC, R_TAC)
);
MENU(mConfort, TT_CONF,
  CHOIX(P_ECL, basic.eclairage, NOM_ECL),
  REL(P_FROID, R_FROID), REL(P_EAU, R_EAU), REL(P_SONR, R_SON),
  REL(P_LUM1, R_LUM1), REL(P_LUM2, R_LUM2), REL(P_USB1, R_USB1),
  REL(P_USB2, R_USB2), REL(P_V1, R_V1), REL(P_V2, R_V2)
);
MENU(mMode, TT_MODE,
  BASCULE(P_VEILLM, masterVeille),
  BASCULE(P_NAVIG,  masterNav),
  BASCULE(P_CONFO,  masterConfort),
  CHOIX(P_FEUX,     feuxActif, NOM_FEUX),
  SOUS(P_DVEILLE,  mVeille),
  SOUS(P_DNAV,     mNav),
  SOUS(P_DCONF,    mConfort),
  CHOIX(P_MODER, modeActuel, NOM_MODE)
);
MENU(mInstr, TT_INSTR,
  INFO(P_VENTI,  d.vent,    "nd", 1),  INFO(P_ANGLEI, d.angle,   "dg", 0),
  INFO(P_VITESI, d.vitesse, "nd", 1),  INFO(P_CAPI,   d.cap,     "dg", 0),
  INFO(P_FONDI,  d.fond,    "m",  1),  INFO(P_EAUI,   d.tEau,    "C",  1),
  INFO(P_B200I,  d.v200,    "V",  1),  INFO(P_COURI,  d.i200,    "A",  1),
  INFO(P_CHARGI, d.soc,     "%",  0),  INFO(P_BMOTI,  d.vMot,    "V",  1),
  INFO(P_SOLI,   d.pPV,     "W",  0),  INFO(P_EOLI,   d.pEol,    "W",  0)
);
MENU(mHorloge, TT_HORLOGE,
  NOMBRE(P_HEURES,  regHeure,  0, 23, 1),  NOMBRE(P_MINUTES, regMinute, 0, 59, 1),
  NOMBRE(P_JOURR,   regJour,   1, 31, 1),  NOMBRE(P_MOIS,    regMois,   1, 12, 1),
  NOMBRE(P_ANNEE,   regAnnee,  0, 99, 1)
);
MENU(mEcran, TT_ECRAN,
  NOMBRE(P_LUMIERE, basic.lumiere, 1, 10, 1),
  CHOIX(P_VEILLEE,  basic.veille,  NOM_VEILLE),
  BASCULE(P_LEDON, basic.ledOn),
  NOMBRE(P_LEDF,   basic.ledForce, 1, 10, 1),
  ACTION(P_COUPER, couperEcran)
);
MENU(mSon, TT_SON,
  NOMBRE(P_VC,   basic.volumeClic,   1, 10, 1),
  NOMBRE(P_VA,   basic.volumeAlarme, 1, 10, 1),
  NOMBRE(P_BCLIC, basic.clicMs,      1, 60, 1),
  BASCULE(P_SONC, basic.sonClic)
);
// NOUVEAU v61 : durees reglables du bouton et du clic sonore. Les valeurs
// vivent dans le profil : on vise basic (adresse statique, obligatoire en
// PROGMEM) et valeurItem() rebascule tout seul vers MEM 1/2 a l'affichage.
// v62 : sous-menus SON et BOUTON reorganises. SON = tout ce qui s'entend
// (volumes mini 1 : pour couper un son il y a une option dediee). BOUTON =
// les durees de comportement. La valeur du delai accueil est stockee en
// x0,1 s (10..30) mais AFFICHEE en secondes grace au diviseur (NOMBRED).
const char TT_BOUTON[] PROGMEM = "BOUTON";
const char P_TLONG[]   PROGMEM = "Retour accueil (sec)";
MENU(mBouton, TT_BOUTON,
  NOMBRED(P_TLONG, basic.tresLong, 10, 30, 1, 10)
);
MENU(mReglages, TT_REGL,
  SOUS(P_REGL_E, mEcran), SOUS(P_REGL_S, mSon), SOUS(P_REGL_H, mHorloge),
  SOUS(P_REGL_B, mBouton),
  ACTION(P_AFFICH, ouvrirConfigurationAccueil),
  ACTION(P_FONCT, ouvrirListeFonctions),
  ACTION(P_THEME, changerTheme),
  ACTION(P_RESET1, demanderReset1),
  ACTION(P_RESET2, demanderReset2)
);

// v62 : CORRECTION MAJEURE — le tableau etait encore dans l'ANCIEN ordre des
// pages (decale d'un cran depuis v61) : PAGE_REGLAGES tombait sur 0 (menu
// NULL -> texte "chinois", sous-menus morts) et PAGE_MODE affichait le menu
// INSTRUMENTS. L'ordre suit desormais exactement l'enum PAGE_xxx.
const Menu* const PAGES[] PROGMEM = { 0, 0, 0, &mMode, &mInstr, 0, 0, &mReglages };
const int NB_PAGES = 8;

const Menu* menuActuel() {
  return profondeur ? pile[profondeur - 1] : (const Menu*)pgm_read_word(&PAGES[page]);
}

// ===========================================================================
//  MOTEUR DYNAMIQUE : le menu INSTRUMENTS ne montre que les fonctions
//  actives (masqueFonctions). Une "ligne" du menu est donc un filtre :
//  nbItemsMenu donne le nombre de lignes, itemMenu renvoie l'item reel.
// ===========================================================================
// Descripteurs des 32 fonctions pour le menu INSTRUMENTS :
// nom en FLASH (symbole PROGMEM), unite = litteral RAM (affiche avec %s),
// adresse de la donnee vivante (float) pour l'affichage INFO.
struct DescInstr {
  const char* nom;
  const char* unite;
  byte dec;
  const float* adr;
};
const DescInstr DESC_INSTR[NB_FONCTIONS] PROGMEM = {
  {IN_VENT,  "nd",  1, &d.vent},   {IN_ANGLE, "dg", 0, &d.angle},
  {IN_VITESSE,"nd", 1, &d.vitesse},{IN_PROF,  "m",  1, &d.fond},
  {IN_CAP,   "dg",  0, &d.cap},    {IN_EAU,   "C",  1, &d.tEau},
  {IN_B200,  "V",   1, &d.v200},   {IN_COUR,  "A",  1, &d.i200},
  {IN_CHARGE,"%",   0, &d.soc},    {IN_BMOT,  "V",  1, &d.vMot},
  {IN_SOL,   "W",   0, &d.pPV},    {IN_EOL,   "W",  0, &d.pEol},
  {IN_RPM,   "rpm", 0, &d.rpm},    {IN_TMOT,  "C",  0, &d.tMot},
  {IN_HUILE, "bar", 1, &d.pHuil},  {IN_VALT,  "V",  1, &d.vAlt},
  {IN_TAIR,  "C",   0, &d.tAir},   {IN_BARO,  "hPa",0, &d.pAtmo},
  {IN_HUMI,  "%",   0, &d.humi},   {IN_TFRI,  "C",  1, &d.tFri},
  {IN_EAUP,  "%",   0, &d.eauPot}, {IN_CARB,  "%",  0, &d.carburant},
  {IN_SAF,   "dg",  0, &d.saf},    {IN_GITE,  "dg", 0, &d.gite},
  {IN_TANG,  "dg",  0, &d.tang},   {IN_LOG,   "nm", 1, &d.logm},
  {IN_DERI,  "nd",  1, &d.derive}, {IN_TBATT, "C",  0, &d.tBat},
  {IN_ISOL,  "A",   1, &d.iPV},    {IN_IEOL,  "A",  1, &d.iEol},
  {IN_ROUTE, "dg",  0, &d.route},  {IN_VVRAI, "nd", 1, &d.ventVrai}
};

byte fonctionVisible(byte k) {   // Index reel du k-ieme instrument actif
  byte v = 0;
  for (byte i = 0; i < NB_FONCTIONS; i++) {
    if (courant->masqueFonctions & (1UL << i)) {
      if (v == k) return i;
      v++;
    }
  }
  return 0;
}

byte nbItemsMenu(const Menu* m) {
  if (m == &mInstr) return compterBits32(courant->masqueFonctions);
  return pgm_read_byte(&m->nb);
}

// Item scratch : rempli a la volee depuis la FLASH (v61b, tous les menus) —
// les appels doivent rester sequentiels (une seule reference a la fois).
Item itemScratch;
const Item* itemMenu(const Menu* m, byte i) {
  if (m != &mInstr) {
    const Item* items = (const Item*)pgm_read_word(&m->items);
    memcpy_P(&itemScratch, items + i, sizeof(Item));
    return &itemScratch;
  }
  byte f = (i < compterBits32(courant->masqueFonctions)) ? fonctionVisible(i) : 0;
  itemScratch.type = T_INFO;
  itemScratch.nom   = (const char*)pgm_read_word(&DESC_INSTR[f].nom);
  itemScratch.unite = (const char*)pgm_read_word(&DESC_INSTR[f].unite);
  itemScratch.pas   = pgm_read_byte(&DESC_INSTR[f].dec);   // pas = decimales
  itemScratch.info  = (const float*)pgm_read_word(&DESC_INSTR[f].adr);
  itemScratch.val = 0; itemScratch.mini = 0; itemScratch.maxi = 0;
  itemScratch.sous = 0; itemScratch.action = 0; itemScratch.noms = 0;
  return &itemScratch;
}

// Un pointeur de reglage vise TOUJOURS basic a la compilation ; s'il vise
// un champ de profil, on le rebascule vers la grille active (MEM 1/2).
int8_t* valeurItem(const Item& it) {
  uintptr_t p = (uintptr_t)it.val;
  uintptr_t b = (uintptr_t)&basic;
  if (p >= b && p < b + sizeof(Params)) p = p - b + (uintptr_t)courant;
  return (int8_t*)p;
}

// ===========================================================================
//  SECTION NAVIGATION
// ===========================================================================
void fermerEcrans() {
  ecranNoir = false;
  edition = false;
  confirmation = CONF_NONE;
  popupMemoire = false;
  pendingAction = PENDING_AUCUN;
  profondeur = 0;
  for (byte k = 0; k < 5; k++) debutFenetre[k] = 0;   // Fenetres remises en haut
  pagePicker = false;
  homePicker = false;
  homePickerFenetre = 0;
  fonPickerActive = false;
  fonPickerSelection = 0;
  fonPickerFenetre = 0;
  pageSpecialActive = false;
  journalNiveau = 0; journalSelection = 0; journalCategorie = 0;
  journalChamp = 0; journalOption = 0;
  alarmeMenuOuvert = false;
  editionAlarme = false;
  seuilAlarmeEnEdition = false;
  delaiEnEdition = false;
  alarmeInstrumentSelection = 0;
  alarmeChampSelection = 0;
  premiereLigneAlarmes = 0;
}

void retourAccueil() {
  fermerEcrans();
  page = PAGE_ACCUEIL;
  dessinerMenu();
}

// v62 : preparerVeille() SUPPRIME. La mise en veille ne fait plus qu'une
// chose : eteindre le retroeclairage (ecranNoir = true, dans le .ino).
// Aucune navigation, aucun dessin, rien ne se fige en arriere-plan.

void couperEcran() { veilleDemandee = true; }
void demanderReset1() { confirmation = CONF_RESET1; confirmSelection = 0; }
void demanderReset2() { confirmation = CONF_RESET2; confirmSelection = 0; }

void ouvrirPopupMemoire(int ligne) {
  popupMemoire = true;
  popupMemoireSelection = 0;
  pendingLigne = ligne;
  if (pendingAction == PENDING_AUCUN) pendingAction = PENDING_RECLIC;
}

void switcherVersMemoire(byte n) {
  if (n < 1 || n > 2) return;
  copierRelaisDansProfilCourant();
  chargerMode(n);
}

void appliquerActionDifferee() {
  if (pendingAction == PENDING_SON_ALARME) {
    courant->alarmesActives = !courant->alarmesActives;
    alarmeAcquitee = !courant->alarmesActives;
    marquerDirty();
    dessinerPageAlarmes();
  } else if (pendingAction == PENDING_RECLIC) {
    pendingAction = PENDING_AUCUN;
    actionClic();
    return;
  }
  pendingAction = PENDING_AUCUN;
}

void ouvrirConfigurationAccueil() {
  homePicker = true;
  pickerSelection = 0;
  homePickerFenetre = 0;
  groupeVert = true;
}

bool modificationVerrouillee(const Item& it, int8_t* val) {
  if (modeActuel != 0) return false;
  if (it.type == T_NOMBRE || it.type == T_CHOIX)
    return val != &modeActuel && val != &feuxActif
        && val != &regHeure && val != &regMinute
        && val != &regJour && val != &regMois && val != &regAnnee;
  if (it.type == T_BASCULE) return val != &masterVeille && val != &masterNav
                                     && val != &masterConfort;
  if (it.type == T_ACTION) return it.action == ouvrirConfigurationAccueil;
  return false;
}

// v61 : l'accueil respecte la "Liste de fonctions" — seules les fonctions
// actives (masqueFonctions du profil) peuvent s'afficher sur la page
// principale, y compris les 20 capteurs NMEA 2000.
void chargerInstrumentsAccueil() {
  uint32_t masque = masqueAccueil[modeActuel] & courant->masqueFonctions;
  byte n = 0;
  for (byte i = 0; i < 4; i++) instrumentsAccueil[i] = -1;
  for (byte i = 0; i < NB_FONCTIONS && n < 4; i++) if (masque & (1UL << i)) instrumentsAccueil[n++] = i;
  masque = masqueAccueil2[modeActuel] & courant->masqueFonctions;
  n = 0;
  for (byte i = 0; i < 4; i++) instrumentsAccueil2[i] = -1;
  for (byte i = 0; i < NB_FONCTIONS && n < 4; i++) if (masque & (1UL << i)) instrumentsAccueil2[n++] = i;
}

// ---- Le grand routeur des clics ----
void actionClic() {
  if (confirmation != CONF_NONE) {
    if (confirmSelection == 1) {
      if (confirmation == CONF_RESET1) resetCustom(0);
      if (confirmation == CONF_RESET2) resetCustom(1);
      if (confirmation == CONF_VEILLE_OFF) { masterVeille = 0; sauverGlobaux(); }
      if (confirmation == CONF_ALARME_OFF) {
        if (modeActuel == 0) {
          pendingAction = PENDING_SON_ALARME;
          ouvrirPopupMemoire(0);
        } else {
          courant->alarmesActives = 0;
          alarmeAcquitee = true;
          marquerDirty();
        }
      }
      if (confirmation == CONF_ALARME_ON)  { courant->alarmesActives = 1; alarmeAcquitee = false; marquerDirty(); }
    }
    confirmation = CONF_NONE;
    dessinerMenu();
    return;
  }

  // v62 : la popup d'alarme est un pur REPERE VISUEL par-dessus tout : aucun
  // clic ne la concerne. Le seul moyen de couper le son est le CLIC LONG,
  // gere dans le .ino. Le clic traverse et agit sur la page du dessous.

  if (popupMemoire) {
    byte memoire = 1 + popupMemoireSelection;
    popupMemoire = false;
    switcherVersMemoire(memoire);
    dessinerMenu();
    appliquerActionDifferee();
    return;
  }

  if (pagePicker) {
    page = pagePickerSelection;
    pagePicker = false;
    pageSpecialActive = false;
    journalNiveau = 0;
    alarmeMenuOuvert = false;
    editionAlarme = false;
    seuilAlarmeEnEdition = false;
    delaiEnEdition = false;
    alarmeInstrumentSelection = 0;
    alarmeChampSelection = 0;
    premiereLigneAlarmes = 0;
    if (page == PAGE_MODE || page == PAGE_INSTR || page == PAGE_REGLAGES) {
      pile[0] = (const Menu*)pgm_read_word(&PAGES[page]); idx[0] = 0; profondeur = 1;
    } else {
      profondeur = 0;
    }
    debutFenetre[0] = 0;
    edition = false;
    dessinerMenu();
    return;
  }

  if (homePicker) {
    // Lignes : 0-2 = options, 3..34 = les 32 fonctions, 35 = RETOUR.
    if (pickerSelection == 0) { defileActif = !defileActif; sauverRotation(); dessinerLignePickerAccueil(0); return; }
    if (pickerSelection == 1) { periodeGrappe = (periodeGrappe + 1) % 3; sauverRotation(); dessinerLignePickerAccueil(1); return; }
    if (pickerSelection == 2) { groupeVert = !groupeVert; dessinerLignePickerAccueil(2); return; }
    if (pickerSelection == PICKER_NB_LIGNES - 1) { homePicker = false; dessinerMenu(); return; }
    byte ins = pickerSelection - 3;
    // v61 : une fonction desactivee dans la "Liste de fonctions" n'est pas
    // selectionnable ici (elle ne pourrait de toute facon pas s'afficher).
    if (!(courant->masqueFonctions & (1UL << ins))) return;
    uint32_t &mVise  = groupeVert ? masqueAccueil[modeActuel]  : masqueAccueil2[modeActuel];
    uint32_t &mAutre = groupeVert ? masqueAccueil2[modeActuel] : masqueAccueil[modeActuel];
    if (mVise & (1UL << ins)) {
      mVise &= ~(1UL << ins);
    } else {
      mAutre &= ~(1UL << ins);
      if (compterBits32(mVise) < 4) mVise |= (1UL << ins);
    }
    sauverMasqueAccueil();
    sauverRotation();
    chargerInstrumentsAccueil();
    forceAccueil = true;
    for (byte k = 3; k < PICKER_NB_LIGNES - 1; k++) dessinerLignePickerAccueil(k);
    return;
  }

  if (fonPickerActive) {                      // Ecran LISTE DE FONCTIONS
    if (fonPickerSelection >= NB_FONCTIONS) { // Derniere ligne : RETOUR
      fonPickerActive = false;
      dessinerMenu();
      return;
    }
    courant->masqueFonctions ^= (1UL << fonPickerSelection);   // ON <-> OFF
    marquerDirty();   // v61 : reglage de profil
    dessinerLigneFonction(fonPickerSelection);
    return;
  }

  if (!profondeur && page == PAGE_ALARMES) {
    if (!alarmeMenuOuvert) {
      alarmeMenuOuvert = true;
      editionAlarme = false;
      seuilAlarmeEnEdition = false;
      delaiEnEdition = false;
      alarmeInstrumentSelection = 0;
      alarmeChampSelection = 0;
      premiereLigneAlarmes = 0;
      dessinerPageAlarmes();
      return;
    }
    if (editionAlarme) {
      byte iFiche = fonctionDeLigneAlarme(alarmeInstrumentSelection);
      if (modeActuel == 0 && alarmeChampSelection <= 2) {
        pendingAction = PENDING_RECLIC;
        ouvrirPopupMemoire(0);
        dessinerMenu();
        return;
      }
      if (alarmeChampSelection == 0) {
        courant->alarmesMasque ^= (1UL << iFiche);
        marquerDirty();
        dessinerChampAlarme(0);
      } else if (alarmeChampSelection == 1) {
        courant->seuilBasMasque ^= (1UL << iFiche);
        marquerDirty();
        dessinerChampAlarme(1);
      } else if (alarmeChampSelection == 2) {
        seuilAlarmeEnEdition = !seuilAlarmeEnEdition;
        dessinerAideFicheAlarme();
      } else {
        editionAlarme = false;
        seuilAlarmeEnEdition = false;
        alarmeInstrumentSelection++;
        marquerDirty();
        premiereLigneAlarmes = 0;
        dessinerPageAlarmes();
      }
      return;
    }
    byte nbL = nbLignesAlarmes();
    if (alarmeInstrumentSelection == 0) {
      if (modeActuel == 0) {
        pendingAction = PENDING_SON_ALARME;
        ouvrirPopupMemoire(0);
        dessinerMenu();
        return;
      }
      confirmation = courant->alarmesActives ? CONF_ALARME_OFF : CONF_ALARME_ON;
      confirmSelection = 0;
      dessinerConfirmation();
      return;
    }
    if (alarmeInstrumentSelection == nbL - 2) {   // DUREE COUPURE
      if (modeActuel == 0) {
        pendingAction = PENDING_RECLIC;
        ouvrirPopupMemoire(0);
        dessinerMenu();
        return;
      }
      delaiEnEdition = !delaiEnEdition;
      if (!delaiEnEdition) marquerDirty();
      int y = yLigneAlarme(alarmeInstrumentSelection);
      if (y >= 0) dessinerLigneListeAlarme(alarmeInstrumentSelection, y);
      return;
    }
    if (alarmeInstrumentSelection == nbL - 1) {   // < RETOUR
      alarmeMenuOuvert = false;
      alarmeInstrumentSelection = 0;
      premiereLigneAlarmes = 0;
      dessinerPageAlarmes();
      return;
    }
    // Ligne instrument : ouvre la fiche de reglage (la selection RESTE la
    // ligne ; la fiche retrouve l'instant reel via fonctionDeLigneAlarme)
    editionAlarme = true;
    alarmeChampSelection = 0;
    seuilAlarmeEnEdition = false;
    dessinerPageAlarmes();
    return;
  }

  if (!profondeur) {
    if (page == PAGE_ACCUEIL) {
      pagePicker = true;
      pagePickerSelection = 0;
      dessinerSelectionPagePrincipale();
      return;
    }
    if (page == PAGE_INFOS) { pageSpecialActive = true; dessinerInfos(); return; }
    if (page == PAGE_JOURNAL) { actionJournal(); return; }
    if (page == PAGE_ALERTES) return;          // Page de lecture : statique
    pile[0] = (const Menu*)pgm_read_word(&PAGES[page]); idx[0] = 0; profondeur = 1;
    debutFenetre[0] = 0;
    dessinerMenu();
    return;
  }

  const Menu* m = menuActuel();
  int l = idx[profondeur - 1];

  if (edition) {
    const Item& itE = *itemMenu(m, l);
    int8_t* valE = valeurItem(itE);
    edition = false;
    if (itE.type == T_ACTION && itE.action == changerTheme) { sauverTheme(); dessinerLigne(l); return; }
    if (valE == &regHeure || valE == &regMinute || valE == &regJour
        || valE == &regMois || valE == &regAnnee) {
      appliquerHorloge();
      dessinerLigne(l);
      return;
    }
    if (valE == &feuxActif) { sauverGlobaux(); dessinerLigne(l); return; }
    if (valE == &modeActuel) {
      copierRelaisDansProfilCourant();
      chargerMode(modeActuel);
      dessinerMenu();
      return;
    }
    marquerDirty();
    dessinerLigne(l);
  }
  else if (l == (int)nbItemsMenu(m)) {
    profondeur--;
    dessinerMenu();
  }
  else {
    const Item& it = *itemMenu(m, l);
    int8_t* val = valeurItem(it);
    if (modeActuel == 0 && modificationVerrouillee(it, val)) {
      ouvrirPopupMemoire(l);
      dessinerMenu();
      return;
    }
    if (it.type == T_SOUS) {
      if (it.sous == &mHorloge) {
        regHeure = d.heure;  regMinute = d.minute;
        regJour = d.jour;    regMois = d.mois;
        regAnnee = d.annee - 2000;
      }
      pile[profondeur] = it.sous;
      idx[profondeur] = 0;
      profondeur++;
      debutFenetre[profondeur - 1] = 0;   // Nouveau niveau : fenetre en haut
      dessinerMenu();
    }
    else if (it.type == T_BASCULE) {
      if (val == &masterVeille && *val == 1) {
        confirmation = CONF_VEILLE_OFF; confirmSelection = 0; dessinerMenu(); return;
      }
      *val = !*val;
      if (val == &masterVeille || val == &masterNav || val == &masterConfort)
        sauverGlobaux();
      else
        marquerDirty();
      dessinerLigne(l);
    }
    else if (it.type == T_NOMBRE || it.type == T_CHOIX) { edition = true; dessinerLigne(l); }
    else if (it.type == T_ACTION) {
      if (it.action == changerTheme) { edition = true; dessinerLigne(l); }
      else {
        it.action();
        if (homePicker) dessinerPickerAccueil();
        else if (!veilleDemandee) dessinerMenu();
      }
    }
  }
}

void actionTourner(int crans) {
  if (confirmation != CONF_NONE) {
    byte ancienne = confirmSelection;
    confirmSelection = constrain(confirmSelection + crans, 0, 1);
    if (ancienne != confirmSelection) {
      for (byte choix = 0; choix < 2; choix++) {
        uint16_t fond = choix == 0 ? (confirmSelection == 0 ? C_TURQ : C_LIGNE)
                                   : (confirmSelection == 1 ? C_ROSE : C_LIGNE);
        int x = choix == 0 ? 27 : 129;
        tft.fillRoundRect(x, 164, 84, 34, 7, fond);
        tft.setTextSize(2);
        if (choix == 0) { tft.setTextColor(0x0000, fond); tft.setCursor(52, 174); tft.print(F("NON")); }
        else { tft.setTextColor(confirmSelection == 1 ? 0x0000 : C_GRIS, fond); tft.setCursor(157, 174); tft.print(F("OUI")); }
      }
    }
    return;
  }


  if (popupMemoire) {
    byte ancienne = popupMemoireSelection;
    popupMemoireSelection = constrain(popupMemoireSelection + crans, 0, 1);
    if (ancienne != popupMemoireSelection) {   // 2 boutons seulement
      appliquerPaletteActive();
      dessinerBoutonPopupMemoire(ancienne);
      dessinerBoutonPopupMemoire(popupMemoireSelection);
    }
    return;
  }

  if (pagePicker) {
    byte ancienne = pagePickerSelection;
    pagePickerSelection = ((pagePickerSelection + crans) % NB_PAGES + NB_PAGES) % NB_PAGES;
    if (ancienne != pagePickerSelection) {
      dessinerLigneSelectionPage(ancienne);
      dessinerLigneSelectionPage(pagePickerSelection);
    }
    return;
  }

  if (fonPickerActive) {                      // Ecran LISTE DE FONCTIONS
    // Meme regle que les menus : fenetre de 5 lignes, saut de page,
    // selection arrivee EN HAUT quand on depasse par le bas.
    byte ancienne = fonPickerSelection;
    int maxL = NB_FONCTIONS;                  // Derniere ligne = RETOUR
    int l = fonPickerSelection + crans;
    if (l < 0) l = maxL;
    if (l > maxL) l = 0;
    if (l == ancienne) return;
    fonPickerSelection = l;
    byte fen = fonPickerFenetre;
    int nouveauDebut = fen;
    if (l > fen + 4) {
      nouveauDebut = (crans > 0 && ancienne == fen + 4) ? l : l - 4;
    } else if (l < fen) {
      nouveauDebut = (l > 4) ? l - 4 : 0;
    }
    fonPickerFenetre = nouveauDebut;
    if (nouveauDebut != fen) {
      int fin = min(maxL, nouveauDebut + 4);
      for (int i = nouveauDebut; i <= fin; i++) dessinerLigneFonction(i);
      if (fin - nouveauDebut < 4) {
        tft.fillRect(0, 43 + (fin - nouveauDebut + 1) * 38, 240,
                     (4 - (fin - nouveauDebut)) * 38, C_NUIT);
      }
    } else {
      dessinerLigneFonction(ancienne);
      dessinerLigneFonction(l);
    }
    return;
  }

  if (homePicker) {
    // 36 lignes : la fenetre de 15 suit la selection (comme les autres listes)
    byte ancienne = pickerSelection;
    pickerSelection = ((pickerSelection + crans) % PICKER_NB_LIGNES + PICKER_NB_LIGNES) % PICKER_NB_LIGNES;
    if (ancienne == pickerSelection) return;
    if (pickerSelection < homePickerFenetre) homePickerFenetre = pickerSelection;
    else if (pickerSelection > homePickerFenetre + PICKER_VISIBLES - 1)
      homePickerFenetre = pickerSelection - (PICKER_VISIBLES - 1);
    for (byte i = homePickerFenetre; i < homePickerFenetre + PICKER_VISIBLES && i < PICKER_NB_LIGNES; i++)
      dessinerLignePickerAccueil(i);
    return;
  }

  if (!profondeur && page == PAGE_ALARMES && alarmeMenuOuvert) {
    if (editionAlarme) {
      byte iFiche = fonctionDeLigneAlarme(alarmeInstrumentSelection);
      if (alarmeChampSelection == 2 && seuilAlarmeEnEdition) {
        courant->seuilAlarme[iFiche] = constrain(courant->seuilAlarme[iFiche] + crans, seuilMiniInstrument(iFiche), seuilMaxiInstrument(iFiche));
        marquerDirty();
        dessinerChampAlarme(2);
      } else {
        byte ancienne = alarmeChampSelection;
        seuilAlarmeEnEdition = false;
        alarmeChampSelection = (alarmeChampSelection + crans + 4) % 4;
        if (ancienne != alarmeChampSelection) {
          dessinerChampAlarme(ancienne);
          dessinerChampAlarme(alarmeChampSelection);
          dessinerAideFicheAlarme();
        }
      }
    } else if (alarmeInstrumentSelection == nbLignesAlarmes() - 2 && delaiEnEdition) {
      courant->delaiSilence = constrain(courant->delaiSilence + crans, 0, 2);
      int y = yLigneAlarme(alarmeInstrumentSelection);
      if (y >= 0) dessinerLigneListeAlarme(alarmeInstrumentSelection, y);
    } else {
      byte ancienne = alarmeInstrumentSelection;
      if (delaiEnEdition) { delaiEnEdition = false; }
      byte nbL = nbLignesAlarmes();
      alarmeInstrumentSelection = (alarmeInstrumentSelection + crans + nbL) % nbL;
      if (ancienne == alarmeInstrumentSelection) return;
      // Unification avec les menus : 2 lignes seulement ; redessin complet
      // UNIQUEMENT si la fenetre defile (la selection sort de l'ecran).
      byte ancienneFenetre = premiereLigneAlarmes;
      assurerLigneVisibleAlarmes();
      if (premiereLigneAlarmes != ancienneFenetre) {
        dessinerListeAlarmes();
      } else {
        int yA = yLigneAlarme(ancienne);
        if (yA >= 0) dessinerLigneListeAlarme(ancienne, yA);
        int yN = yLigneAlarme(alarmeInstrumentSelection);
        if (yN >= 0) dessinerLigneListeAlarme(alarmeInstrumentSelection, yN);
      }
    }
    return;
  }

  if (!profondeur) {
    if (page == PAGE_INFOS && pageSpecialActive) return;
    if (page == PAGE_JOURNAL && pageSpecialActive) {
      byte ancienne = 0, actuelle = 0;
      if (journalNiveau == 1) {
        ancienne = journalSelection;
        journalSelection = (journalSelection + crans + NB_JOURNAL_CATEGORIES) % NB_JOURNAL_CATEGORIES;
        actuelle = journalSelection;
      } else if (journalNiveau == 2) {
        byte nb = journalNbChamps(journalCategorie);
        ancienne = journalChamp;
        journalChamp = (journalChamp + crans + nb) % nb;
        actuelle = journalChamp;
      } else if (journalNiveau == 3) {
        ancienne = journalOption;
        journalOption = (journalOption + crans + JOURNAL_NB_OPTIONS) % JOURNAL_NB_OPTIONS;
        actuelle = journalOption;
      }
      if (ancienne != actuelle) {
        dessinerLigneJournal(ancienne);
        dessinerLigneJournal(actuelle);
      }
      return;
    }
    int anciennePage = page;
    page = ((page + crans) % NB_PAGES + NB_PAGES) % NB_PAGES;
    if (page != anciennePage) flashBadge();   // v62 : feedback sur le badge
    if (anciennePage == PAGE_ALARMES || page == PAGE_ALARMES) {
      alarmeMenuOuvert = false;
      editionAlarme = false;
      seuilAlarmeEnEdition = false;
      delaiEnEdition = false;
      alarmeInstrumentSelection = 0;
      alarmeChampSelection = 0;
      premiereLigneAlarmes = 0;
    }
    profondeur = 0;
    edition = false;
    pageSpecialActive = false;
    dessinerMenu();
    return;
  }

  const Menu* m = menuActuel();
  int l = idx[profondeur - 1];
  int maxL = nbItemsMenu(m);

  if (edition) {
    const Item& it = *itemMenu(m, l);
    if (it.type == T_ACTION && it.action == changerTheme) {
      themeActuel = ((themeActuel + crans) % 5 + 5) % 5;
      appliquerTheme(themeActuel);
      dessinerMenu();
      return;
    }
    int8_t* val = valeurItem(it);
    *val = constrain(*val + crans * it.pas, it.mini, it.maxi);
    dessinerLigne(l);
  } else {
    int ancienneSelection = l;
    byte fenetre = debutFenetre[profondeur - 1];   // Debut de fenetre actuel
    l += crans;
    if (l < 0) l = maxL;
    if (l > maxL) l = 0;
    idx[profondeur - 1] = l;

    // Nouvelle regle de fenetre (identique pour toutes les listes) :
    //  - stable tant que la selection reste dedans ;
    //  - depassement par le bas : SAUT de page, selection arrive EN HAUT
    //    (si on etait sur la derniere ligne), sinon la fenetre suit ;
    //  - depassement par le haut : la fenetre remonte de 5, selection EN BAS.
    int nouveauDebut = fenetre;
    if (l != ancienneSelection) {
      if (l > fenetre + 4) {
        nouveauDebut = (crans > 0 && ancienneSelection == fenetre + 4) ? l : l - 4;
      } else if (l < fenetre) {
        nouveauDebut = (l > 4) ? l - 4 : 0;
      }
    }
    debutFenetre[profondeur - 1] = nouveauDebut;

    if (nouveauDebut != fenetre) {
      int fin = min(maxL, nouveauDebut + 4);
      for (int i = nouveauDebut; i <= fin; i++) dessinerLigne(i);
      if (fin - nouveauDebut < 4) {               // Fin de liste : fenetre raccourcie
        tft.fillRect(0, 43 + (fin - nouveauDebut + 1) * 38, 240,
                     (4 - (fin - nouveauDebut)) * 38, C_NUIT);
      }
    } else {
      dessinerLigne(ancienneSelection);
      dessinerLigne(l);
    }
  }
}

// ===========================================================================
//  SECTION PRIMITIVES DE DESSIN
// ===========================================================================
void dessinerAide(const __FlashStringHelper* texte) {
  tft.fillRect(0, 222, 240, 18, C_NUIT);
  tft.setTextSize(1);
  tft.setTextColor(C_GRIS, C_NUIT);
  tft.setCursor(10, 228);
  tft.print(texte);
}

void ligneStandard(int x, int y, int w, int h, const char* texte, bool sel, bool fleche) {
  uint16_t bg = sel ? C_SELECT : C_PANNEAU;
  tft.fillRoundRect(x, y, w, h, 4, bg);
  tft.setTextSize(1);
  tft.setTextColor(sel ? C_SEL_TXT : C_BLANC, bg);
  tft.setCursor(x + 7, y + (h - 8) / 2);
  tft.print(texte);
  if (fleche) {
    tft.setTextColor(sel ? C_SEL_TXT : C_MENTHE, bg);
    tft.setCursor(x + w - 12, y + (h - 8) / 2);
    tft.print('>');
  }
}

// v62 : feedback de reception encodeur/clic sur le badge de page. Le badge
// passe en VIOLET (fond inverse du vert habituel) pendant 400 ms.
unsigned long tFlashBadge = 0;
void flashBadge() { tFlashBadge = millis(); }
static bool badgeEnFlash() { return (millis() - tFlashBadge) < 400; }

void dessinerBadgeMemoire() {
  tft.setFont(NULL);
  const uint16_t vertPages = 0x3666;
  const uint16_t violet  = 0x781F;
  // v61 : le numero de page est TOUT A GAUCHE, avant le logo et le titre,
  // et un peu plus grand (texte taille 2).
  uint16_t fondPage = badgeEnFlash() ? violet : vertPages;   // v62 : flash
  tft.fillRect(3, 5, 24, 22, fondPage);
  tft.drawRect(3, 5, 24, 22, 0xD6BF);
  tft.setTextSize(2);
  tft.setTextColor(0xFFFF, fondPage);
  tft.setCursor(9, 9);
  tft.print(page + 1);
  tft.fillRect(223, 7, 16, 18, violet);
  tft.drawRect(223, 7, 16, 18, 0xD6BF);
  tft.setTextSize(1);
  tft.setTextColor(0xFFFF, violet);
  tft.setCursor(228, 13);
  tft.print(modeActuel == 0 ? 'B' : (modeActuel == 1 ? '1' : '2'));
  dessinerTriangleAlerte();
}

void dessinerTriangleAlerte() {
  tft.fillRect(187, 7, 16, 18, C_PANNEAU);
  tft.drawRect(187, 7, 16, 18, 0xD6BF);
  if (alerteQuelconque())
    tft.fillTriangle(195, 10, 189, 21, 201, 21, C_ROUGE);
  tft.fillRect(187, 26, 16, 3, courant->alarmesActives ? C_VERT : C_ROUGE);
  if (silenceAlarmeJusquaNouvelle) {
    tft.drawLine(186, 26, 204, 6, 0x0000);
    tft.drawLine(186, 27, 204, 7, 0x0000);
  }
}

void dessinerBandeau(const char* titre, void (*icone)(int, int, uint16_t), uint16_t coulIcone) {
  char tb[18];                       // Copie du titre depuis la FLASH
  strncpy_P(tb, titre, sizeof(tb) - 1);
  tb[sizeof(tb) - 1] = 0;
  tft.fillRect(0, 0, 240, 36, C_PANNEAU);
  tft.fillRect(0, 35, 240, 2, C_TURQ);
  if (icone) icone(30, 4, coulIcone);   // v61 : decalé, le badge page est a gauche
  // v61b : le titre DEFILE entre le logo et le signal d'alarme (plus de
  // superposition avec le triangle et le badge memoire a droite).
  dessinerTitreDefilant(62, 10, 120, tb, C_BLANC, C_PANNEAU);
  dessinerBadgeMemoire();
}

// Titre de bandeau en taille 2 : meme logique que dessinerTexteDefilant mais
// avec des caracteres de 12 px. Zone : de x jusqu'a x+largeurMax.
void dessinerTitreDefilant(int x, int y, byte largeurMax, const char* texte,
                           uint16_t coul, uint16_t fond) {
  // v61c : on memorise le titre en cours. Un NOUVEAU titre remet le chronometre
  // a zero : il s'affiche donc TOUJOURS complet d'abord (2 s de pause a gauche),
  // puis il defile, puis une nouvelle pause reprend a texte complet. Avant,
  // l'offset dependait de millis() seul : chaque apparition reprenait a une
  // phase aleatoire, souvent une zone vide.
  static char dernier[22] = "";
  static unsigned long t0 = 0;
  tft.setTextSize(2);
  tft.setTextColor(coul, fond);
  int longueur = (int)strlen(texte);
  int largeurTexte = longueur * 12;
  if (largeurTexte <= (int)largeurMax) {
    tft.setCursor(x, y);
    tft.print(texte);
    return;
  }
  if (strcmp(texte, dernier) != 0) {
    strncpy(dernier, texte, sizeof(dernier) - 1);
    dernier[sizeof(dernier) - 1] = 0;
    t0 = millis();
  }
  const unsigned long PAUSE = 2000UL;              // Texte complet visible 2 s
  int cycle = largeurTexte + (int)largeurMax;      // Course complete du defilement
  unsigned long periode = (unsigned long)cycle + PAUSE;
  unsigned long e = (millis() - t0) % periode;
  int offset = (e < PAUSE) ? 0 : (int)(e - PAUSE);
  tft.fillRect(x, y - 2, largeurMax, 18, fond);
  int fin = x + (int)largeurMax;
  for (int passage = 0; passage < 2; passage++) {
    int base = (passage == 0) ? x - offset : x - offset + cycle;
    for (int c = 0; c < longueur; c++) {
      int cx = base + c * 12;
      if (cx + 12 <= x || cx >= fin) continue;
      tft.setCursor(cx, y);
      tft.print(texte[c]);
    }
  }
}

void dessinerVague(int y, uint16_t couleur) {
  for (int x = 0; x < 240; x += 20) {
    tft.drawLine(x, y, x + 10, y - 2, couleur);
    tft.drawLine(x + 10, y - 2, x + 20, y, couleur);
  }
}

void dessinerLogoTiki(int x, int y) {
  tft.fillRoundRect(x, y + 25, 13, 4, 2, C_ORANGE);
  tft.fillRoundRect(x + 21, y + 25, 13, 4, 2, C_ORANGE);
  tft.drawLine(x + 7, y + 24, x + 27, y + 24, C_BLANC);
  tft.drawLine(x + 8, y + 20, x + 26, y + 20, C_BLANC);
  tft.drawLine(x + 12, y + 4, x + 12, y + 24, C_BLANC);
  tft.drawLine(x + 23, y + 8, x + 23, y + 24, C_BLANC);
  tft.fillTriangle(x + 11, y + 5, x + 11, y + 19, x + 3, y + 19, C_BLANC);
  tft.fillTriangle(x + 13, y + 8, x + 20, y + 19, x + 13, y + 19, C_MENTHE);
  tft.fillTriangle(x + 22, y + 9, x + 22, y + 20, x + 16, y + 20, C_MENTHE);
  tft.fillTriangle(x + 24, y + 11, x + 32, y + 20, x + 24, y + 20, C_BLANC);
}

void dessinerTexteDefilant(int x, int y, byte largeurMax, const char* texte,
                           uint16_t coul, uint16_t fond) {
  tft.setTextSize(1);
  tft.setTextColor(coul, fond);
  int longueur = (int)strlen(texte);
  int largeurTexte = longueur * 6;
  if (largeurTexte <= (int)largeurMax) {
    tft.setCursor(x, y);
    tft.print(texte);
    return;
  }
  tft.fillRect(x, y - 1, largeurMax, 9, fond);
  int total = largeurTexte + largeurMax;
  int offset = (int)((millis() / 90) % (unsigned long)total);
  int fin = x + (int)largeurMax;
  for (int passage = 0; passage < 2; passage++) {
    int base = (passage == 0) ? x - offset : x - offset + total;
    for (int c = 0; c < longueur; c++) {
      int cx = base + c * 6;
      if (cx + 6 <= x || cx >= fin) continue;
      tft.setCursor(cx, y);
      tft.print(texte[c]);
    }
  }
}

void dessinerIconeAlarme(int x, int y, uint16_t c) {
  tft.fillRect(x + 13, y, 3, 3, c);
  tft.fillTriangle(x + 14, y + 3, x + 5, y + 18, x + 23, y + 18, c);
  tft.fillRect(x + 4, y + 18, 21, 3, c);
  tft.fillCircle(x + 14, y + 23, 2, c);
}
void dessinerIconeMode(int x, int y, uint16_t c) {
  tft.fillRect(x + 3, y + 7, 24, 3, c);
  tft.fillCircle(x + 10, y + 8, 4, c);
  tft.fillCircle(x + 10, y + 8, 2, C_PANNEAU);
  tft.fillRect(x + 3, y + 17, 24, 3, c);
  tft.fillCircle(x + 21, y + 18, 4, c);
  tft.fillCircle(x + 21, y + 18, 2, C_PANNEAU);
}
void dessinerIconeGauge(int x, int y, uint16_t c) {
  tft.drawCircle(x + 14, y + 12, 10, c);
  tft.drawCircle(x + 14, y + 12, 9, c);
  tft.drawLine(x + 14, y + 12, x + 20, y + 6, c);
  tft.fillCircle(x + 14, y + 12, 2, c);
  tft.drawLine(x + 14, y + 2, x + 14, y + 5, c);
  tft.drawLine(x + 4, y + 12, x + 7, y + 12, c);
  tft.drawLine(x + 21, y + 12, x + 24, y + 12, c);
  tft.fillRect(x + 6, y + 23, 17, 2, c);
}
void dessinerIconeInfo(int x, int y, uint16_t c) {
  tft.drawCircle(x + 14, y + 12, 11, c);
  tft.drawCircle(x + 14, y + 12, 10, c);
  tft.fillRect(x + 13, y + 10, 3, 9, c);
  tft.fillCircle(x + 14, y + 6, 2, c);
}
void dessinerIconeJournal(int x, int y, uint16_t c) {
  tft.fillRect(x + 5, y + 2, 20, 23, c);
  tft.fillRect(x + 7, y + 4, 16, 19, C_PANNEAU);
  for (byte k = 0; k < 4; k++) tft.drawFastHLine(x + 9, y + 7 + k * 4, 11, c);
  tft.drawFastVLine(x + 12, y + 4, 19, c);
}
void dessinerIconeEngrenage(int x, int y, uint16_t c) {
  for (byte k = 0; k < 8; k++) {
    float a = k * 0.785398f;
    int dx = (int)(cos(a) * 10.0f + 0.5f);
    int dy = (int)(sin(a) * 10.0f + 0.5f);
    tft.fillRect(x + 14 + dx - 2, y + 12 + dy - 2, 5, 5, c);
  }
  tft.fillCircle(x + 14, y + 12, 9, c);
  tft.fillCircle(x + 14, y + 12, 4, C_PANNEAU);
}

// ---- POPUP D'ALARME : 2/3 de largeur, cote GAUCHE, sur TOUTES les pages ----
void dessinerPopUpAlarme() {
  const uint16_t fondRouge = 0x6000;
  const int x0 = 0, larg = 160;
  tft.fillRect(x0, 0, larg, 66, fondRouge);
  tft.drawRect(x0, 0, larg, 66, C_JAUNE);
  tft.setTextSize(1);
  tft.setTextColor(C_JAUNE, fondRouge);
  tft.setCursor(x0 + 6, 6);
  char hb[8];
  snprintf(hb, sizeof(hb), "%02d:%02d", d.heure, d.minute);
  tft.print(hb);
  tft.setTextSize(2);
  tft.setTextColor(0xFFFF, fondRouge);
  tft.setCursor(x0 + 40, 4);
  tft.print(F("ALARME !"));
  int x = x0 + 6, y = 24, hLigne = 0;
  for (byte p = 0; p <= NB_FONCTIONS; p++) {
    bool estCale = (p == 0);
    if (estCale && !(caleBab || caleTri)) continue;
    if (!estCale && !enAlerte(p - 1)) continue;
    bool recente = (estCale && alerteRecente == 0) || (!estCale && alerteRecente == p);
    char texte[12];
    if (estCale) strcpy(texte, "CALE");
    else lireNomInstrument(p - 1, texte, sizeof(texte));
    byte taille = recente ? 2 : 1;
    int largChip = strlen(texte) * 6 * taille + 8;
    int h = recente ? 19 : 13;
    if (x + largChip > x0 + larg - 6) { x = x0 + 6; y += hLigne + 3; hLigne = 0; }
    if (y + h > 52) break;
    tft.drawRect(x, y, largChip, h, C_JAUNE);
    tft.setTextSize(taille);
    tft.setTextColor(recente ? C_JAUNE : 0xFFFF, fondRouge);
    tft.setCursor(x + 4, y + (recente ? 3 : 2));
    tft.print(texte);
    x += largChip + 4;
    if (h > hLigne) hLigne = h;
  }
  tft.setTextSize(1);
  tft.setTextColor(C_JAUNE, fondRouge);
  tft.setCursor(x0 + 6, 56);
  tft.print(F("CLIC: ALERTES | LONG: SON"));
}

void dessinerBoutonPopupMemoire(byte k) {   // Un seul bouton MEM (rotation)
  if (k > 1) return;
  bool sel = (k == popupMemoireSelection);
  int x = 34 + k * 96;
  uint16_t bg = sel ? C_SELECT : C_LIGNE;
  tft.fillRoundRect(x, 116, 86, 32, 6, bg);
  tft.setTextSize(2);
  tft.setTextColor(sel ? C_SEL_TXT : C_BLANC, bg);
  tft.setCursor(x + (k == 0 ? 16 : 13), 125);
  tft.print(k == 0 ? F("MEM 1") : F("MEM 2"));
}

void dessinerPopupMemoire() {
  const uint16_t fond = C_PANNEAU;
  tft.fillRoundRect(20, 72, 200, 96, 8, fond);
  tft.drawRoundRect(20, 72, 200, 96, 8, C_JAUNE);
  tft.setTextSize(1);
  tft.setTextColor(C_MENTHE, fond);
  tft.setCursor(38, 84);
  tft.print(F("MEMORISER DANS :"));
  tft.setTextColor(C_ROSE, fond);
  tft.setCursor(38, 97);
  tft.print(F("BASIC EST VERROUILLE"));
  dessinerBoutonPopupMemoire(0);
  dessinerBoutonPopupMemoire(1);
  tft.setTextSize(1);
  tft.setTextColor(C_GRIS, fond);
  tft.setCursor(38, 157);
  tft.print(F("Tourner: choisir | Clic: valider"));
}

void dessinerPopupSiVisible() {
  if (ecranNoir || confirmation != CONF_NONE || (page == PAGE_ALERTES && !profondeur)) return;
  if (popupAlarmeVisible()) dessinerPopUpAlarme();
}

// ===========================================================================
//  SECTION PAGE ACCUEIL
// ===========================================================================
void dessinerBateau() {
  tft.fillRect(0, 0, 240, 52, C_NUIT);
  tft.fillRect(0, 51, 240, 1, C_TURQ);
  // v61 : numero de page a gauche (badge), puis le titre, puis le logo
  // A DROITE du texte TIKI 26.
  tft.setTextSize(2);
  tft.setTextColor(C_BLANC, C_NUIT);
  tft.setCursor(32, 12);
  tft.print(F("TIKI 26"));
  dessinerLogoTiki(122, 8);
  tft.setTextSize(1);
  tft.setTextColor(C_MENTHE, C_NUIT);
  tft.setCursor(33, 37);
  char b[16];
  snprintf(b, sizeof(b), "%02d:%02d  %02d/%02d", d.heure, d.minute, d.jour, d.mois);
  tft.print(b);
  dessinerBadgeMemoire();
  dessinerVague(56, C_TURQ);
}

void dessinerBarreSeuil(int x, int y, byte ins) {
  const int xb = x + 3, yb = y + 35, wb = 105, hb = 3;   // Ligne 3 de la carte
  float seuil = courant->seuilAlarme[ins] / 10.0f;
  float v = valeurInstrument(ins);
  bool seuilHaut = !(courant->seuilBasMasque & (1UL << ins));
  bool surveille = (courant->alarmesMasque & (1UL << ins)) != 0;
  uint16_t coul = enAlerte(ins) ? C_ROUGE : (surveille ? C_ORANGE_FIXE : C_BLEU_BARRE);
  float ratio = 0.0f;
  if (seuil > 0.0f && v > 0.0f) {
    ratio = seuilHaut ? (v / seuil) : (seuil / v);
    ratio = constrain(ratio, 0.0f, 1.0f);
  }
  int remplie = (int)(ratio * wb + 0.5f);
  if (remplie < 1) remplie = 1;
  tft.fillRect(xb, yb, wb, hb, C_LIGNE);
  tft.fillRect(xb, yb, remplie, hb, coul);
}

void dessinerEnteteCarte(int x, int y, byte ins) {
  bool surveille = (courant->alarmesMasque & (1UL << ins)) != 0;
  char seuilTxt[14] = "";
  if (surveille) {
    char s[10], un[6];
    dtostrf(courant->seuilAlarme[ins] / 10.0f, 1, 1, s);
    lireUniteInstrument(ins, un, sizeof(un));
    snprintf(seuilTxt, sizeof(seuilTxt), "%s%s", s, un);
  }
  int wSeuil = strlen(seuilTxt) * 6;
  int wTitre = 105 - (wSeuil ? wSeuil + 4 : 0);
  char nom[12];
  lireNomInstrument(ins, nom, sizeof(nom));
  tft.setTextSize(1);
  tft.fillRect(x + 3, y + 1, wTitre, 9, C_PANNEAU);
  tft.setTextColor(C_MENTHE, C_PANNEAU);
  tft.setCursor(x + 3, y + 2);
  int maxC = wTitre / 6;
  int lon = (int)strlen(nom);
  for (int c = 0; c < lon && c < maxC; c++) tft.print(nom[c]);
  if (wSeuil) {
    tft.setTextColor(C_ORANGE, C_PANNEAU);
    tft.setCursor(x + 108 - wSeuil, y + 2);
    tft.print(seuilTxt);
  }
}

void dessinerCarteFond(int x, int y, byte ins) {
  tft.fillRoundRect(x, y, 111, 49, 7, C_PANNEAU);   // Carte 49 px : 4 lignes
  tft.drawRoundRect(x, y, 111, 49, 7, C_LIGNE);
  tft.fillRect(x + 3, y + 1, 105, 10, C_PANNEAU);   // L1 : nom + seuil
  dessinerEnteteCarte(x, y, ins);
  tft.fillRect(x + 3, y + 11, 105, 24, C_PANNEAU);  // L2 : grande valeur
  tft.fillRect(x + 3, y + 38, 105, 9, C_PANNEAU);   // L4 : moyennes
  dessinerBarreSeuil(x, y, ins);                    // L3 : barre de seuil
}

void majValeurCarte(byte slot, bool force) {
  static int anciennes[4] = {-32768, -32768, -32768, -32768};
  static uint16_t empreinteMoy[4] = {0, 0, 0, 0};
  int8_t ins = instrumentsAccueil[slot];
  if (ins < 0) return;
  float v = valeurInstrument((byte)ins);
  int scaled = (int)lround(v * (decimalesInstrument((byte)ins) ? 10.0f : 1.0f));
  scaled = scaled * 2 + (enAlerte((byte)ins) ? 1 : 0);
  char moy[20];
  construireMoyennesTxt((byte)ins, moy, sizeof(moy));
  uint16_t h = 0;
  for (const char* p = moy; *p; p++) h = h * 31 + (uint8_t)*p;
  if (force || scaled != anciennes[slot] || h != empreinteMoy[slot]) {
    int x = (slot % 2 == 0) ? 7 : 122, y = (slot < 2) ? 72 : 124;
    tft.fillRect(x + 3, y + 11, 105, 24, C_PANNEAU);
    char nb[14], ul[8];
    dtostrf(v, 1, decimalesInstrument((byte)ins), nb);
    lireUniteLongInstrument((byte)ins, ul, sizeof(ul));
    tft.setTextSize(2);
    tft.setTextColor(enAlerte((byte)ins) ? C_ROUGE : C_BLANC, C_PANNEAU);
    tft.setCursor(x + 10, y + 13);
    tft.print(nb);
    tft.setTextSize(1);
    tft.setTextColor(C_GRIS, C_PANNEAU);
    tft.setCursor(tft.getCursorX() + 3, y + 20);
    tft.print(ul);
    // Ligne 4 : MOYENNES en bas a droite, SOUS la barre de seuil
    tft.setTextSize(1);
    tft.setTextColor(C_BLEU, C_PANNEAU);
    int xm = x + 108 - (int)strlen(moy) * 6;
    if (xm < x + 4) xm = x + 4;
    tft.fillRect(x + 3, y + 38, 105, 9, C_PANNEAU);
    tft.setCursor(xm, y + 39);
    tft.print(moy);
    empreinteMoy[slot] = h;
    dessinerBarreSeuil(x, y, (byte)ins);
    anciennes[slot] = scaled;
  }
}

const uint16_t COULEURS_FEUX[4][3] PROGMEM = {
  {0xF800, 0xF800, 0xF800},
  {0xF800, 0xFFFF, 0x07E0},
  {0xFFFF, 0xFD20, 0xFFFF},
  {0xFFFF, 0x05FF, 0xFFFF}
};

void dessinerIndicateurs() {
  const int x0 = 8, y0 = 218, w = 53, h = 16;
  const uint16_t couleurs[3] = {masterVeille ? C_VERT : C_ROUGE,
                                masterNav ? C_VERT : C_ROUGE,
                                masterConfort ? C_VERT : C_ROUGE};
  const char* labels[3] = {"VEILLE", "NAV", "CONF"};
  int slots[3] = {0, 1, 3};
  for (int j = 0; j < 3; j++) {
    int x = x0 + slots[j] * 58;
    bool actif = couleurs[j] == C_VERT;
    tft.fillRoundRect(x, y0, w, h, 4, couleurs[j]);
    tft.setTextSize(1);
    tft.setTextColor(actif ? 0x0000 : 0xFFFF, couleurs[j]);
    tft.setCursor(x + 5, y0 + 5);
    tft.print(labels[j]);
  }
  int x = x0 + 2 * 58;
  byte modeFeux = constrain(feuxActif, 0, 3);
  tft.fillRoundRect(x, y0, 53, 16, 3, C_PANNEAU);
  for (byte s = 0; s < 3; s++) {
    uint16_t coul = pgm_read_word(&COULEURS_FEUX[modeFeux][s]);
    tft.fillRect(x + 2 + s * 17, y0 + 3, 12, 10, coul);
  }
  tft.drawRoundRect(x, y0, 53, 16, 3, C_LIGNE);
}

int8_t celluleInsAffichee[4] = {-1, -1, -1, -1};
int celluleValAffichee[4] = {0, 0, 0, 0};

int8_t insCellule(byte i) {
  // v61 : la rotation AUTO balaire TOUTES les fonctions actives du profil
  // (par paquets de 4) au lieu des 12 instruments historiques.
  if (!defileActif) return instrumentsAccueil2[i];
  byte nbActives = compterBits32(courant->masqueFonctions);
  byte k = indexGrappe * 4 + i;
  if (k >= nbActives) return -1;
  return (int8_t)fonctionVisible(k);
}

void dessinerCelluleSecondaire(byte i) {
  int x = 7 + i * 57;
  tft.fillRoundRect(x, 178, 55, 34, 4, C_PANNEAU);
  tft.drawRoundRect(x, 178, 55, 34, 4, C_LIGNE);
  int8_t ins = insCellule(i);
  celluleInsAffichee[i] = ins;
  tft.setTextSize(1);
  if (ins < 0 || ins >= NB_FONCTIONS) {
    celluleValAffichee[i] = 0;
    tft.setTextColor(C_GRIS, C_PANNEAU);
    tft.setCursor(x + 4, 181); tft.print(F("--"));
    tft.setCursor(x + 4, 195); tft.print(F("--"));
    return;
  }
  char nom[12], un[6], nb[12];
  lireNomInstrument((byte)ins, nom, sizeof(nom));
  lireUniteInstrument((byte)ins, un, sizeof(un));
  dessinerTexteDefilant(x + 4, 181, 47, nom, C_GRIS, C_PANNEAU);
  float v = valeurInstrument((byte)ins);
  celluleValAffichee[i] = (int)lround(v * (decimalesInstrument((byte)ins) ? 10.0f : 1.0f));
  dtostrf(v, 1, decimalesInstrument((byte)ins), nb);
  tft.setTextColor(enAlerte((byte)ins) ? C_ROUGE : C_TURQ, C_PANNEAU);
  tft.setCursor(x + 4, 195);
  tft.print(nb); tft.print(un);
}

void dessinerCellulesRotation() {
  for (byte i = 0; i < 4; i++) dessinerCelluleSecondaire(i);
}

void majValeursCellulesSecondaires() {
  for (byte i = 0; i < 4; i++) {
    int8_t ins = insCellule(i);
    if (ins != celluleInsAffichee[i]) continue;
    float v = valeurInstrument((byte)ins);
    int scaled = (int)lround(v * (decimalesInstrument((byte)ins) ? 10.0f : 1.0f));
    if (scaled == celluleValAffichee[i]) continue;
    int x = 7 + i * 57;
    tft.fillRect(x + 3, 194, 49, 11, C_PANNEAU);
    char nb[12], un[6];
    dtostrf(v, 1, decimalesInstrument((byte)ins), nb);
    lireUniteInstrument((byte)ins, un, sizeof(un));
    tft.setTextSize(1);
    tft.setTextColor(enAlerte((byte)ins) ? C_ROUGE : C_TURQ, C_PANNEAU);
    tft.setCursor(x + 4, 195);
    tft.print(nb); tft.print(un);
    celluleValAffichee[i] = scaled;
  }
}

bool alerteNonAffichee() {
  if (alerteCales()) return true;          // Une cale n'est jamais affichee en carte
  uint32_t mask = causeAlarme();
  if (!mask) return false;
  for (byte a = 0; a < NB_FONCTIONS; a++) {
    if (!(mask & (1UL << a))) continue;
    bool affiche = false;
    for (byte i = 0; i < 4; i++) {
      if (instrumentsAccueil[i] == (int8_t)a) affiche = true;
      if (insCellule(i) == (int8_t)a) affiche = true;
    }
    if (!affiche) return true;
  }
  return false;
}

void majAccueil() {
  static bool oldBande = true;
  static int oldMasters = -1;
  static byte oldGrappe = 255;
  bool force = forceAccueil;
  bool popupVisible = popupAlarmeVisible();

  for (byte i = 0; i < 4; i++) {
    if (instrumentsAccueil[i] < 0) continue;
    int x = (i % 2 == 0) ? 7 : 122, y = (i < 2) ? 72 : 124;
    if (force) dessinerCarteFond(x, y, (byte)instrumentsAccueil[i]);
    majValeurCarte(i, force);
  }

  bool bandeAlarme = alerteNonAffichee();
  if (force || bandeAlarme != oldBande || (!bandeAlarme && oldGrappe != indexGrappe)) {
    tft.fillRect(7, 178, 226, 34, C_NUIT);
    if (bandeAlarme) {
      tft.fillRoundRect(7, 180, 226, 32, 5, 0x5000);
      tft.setTextSize(1);
      tft.setTextColor(0xFFFF, 0x5000);
      tft.setCursor(13, 192);
      tft.print(F("ALARME"));
      int x = 57;
      char nomA[12];
      for (byte a = 0; a < NB_FONCTIONS && x < 210; a++) {
        if (!enAlerte(a)) continue;
        bool affiche = false;
        for (byte i = 0; i < 4; i++) {
          if (instrumentsAccueil[i] == (int8_t)a) affiche = true;
          if (insCellule(i) == (int8_t)a) affiche = true;
        }
        if (affiche) continue;
        tft.setCursor(x, 192); tft.print(F("*"));
        x += 9;
        lireNomInstrument(a, nomA, sizeof(nomA));
        tft.setCursor(x, 192); tft.print(nomA);
        x += (strlen(nomA) * 6) + 7;
      }
      if (causeAlarme() & 1) { tft.setCursor(190, 192); tft.print(F("CALE")); }
    } else {
      dessinerCellulesRotation();
    }
    oldBande = bandeAlarme;
    oldGrappe = indexGrappe;
  }
  if (!bandeAlarme) majValeursCellulesSecondaires();

  int masters = masterVeille | (masterNav << 1) | (masterConfort << 2) | (feuxActif << 3);
  if (force || masters != oldMasters) { dessinerIndicateurs(); oldMasters = masters; }

  static int minuteAffichee = -1;
  if ((force || minuteAffichee != d.minute) && !popupVisible) {
    tft.fillRect(31, 35, 150, 10, C_NUIT);
    tft.setTextSize(1);
    tft.setTextColor(C_MENTHE, C_NUIT);
    tft.setCursor(33, 37);
    char b[16];
    snprintf(b, sizeof(b), "%02d:%02d  %02d/%02d", d.heure, d.minute, d.jour, d.mois);
    tft.print(b);
    minuteAffichee = d.minute;
  }
  forceAccueil = false;
}

void dessinerAccueil() {
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  dessinerBateau();
  chargerInstrumentsAccueil();
  forceAccueil = true;
  majAccueil();
}

// ===========================================================================
//  SECTION PAGE ALERTES EN COURS
// ===========================================================================
uint16_t empreintesAlertes[5] = {0, 0, 0, 0, 0};
uint16_t empreinteCompteurAlertes = 0;

byte alertesListe(byte* liste) {
  byte n = 0;
  if (alerteCales()) liste[n++] = 255;
  for (byte i = 0; i < NB_FONCTIONS; i++) if (enAlerte(i) && n < 33) liste[n++] = i;
  return n;
}

// Compteur "X sur Y" : alertes en cours sur fonctions surveillees
void dessinerCompteurPageAlertes(byte nbAlertes) {
  byte surveillees = 0;
  for (byte i = 0; i < NB_FONCTIONS; i++)
    if (((courant->masqueFonctions) & (1UL << i)) && (courant->alarmesMasque & (1UL << i))) surveillees++;
  tft.fillRect(0, 38, 240, 14, C_NUIT);
  tft.setTextSize(1);
  tft.setTextColor(nbAlertes ? C_ROUGE : C_MENTHE, C_NUIT);
  tft.setCursor(10, 41);
  tft.print(nbAlertes);
  tft.setTextColor(C_GRIS, C_NUIT);
  tft.print(F(" ALERTE(S) SUR "));
  tft.print(surveillees);
  tft.print(F(" SURVEILLANCE(S)"));
}

void majCompteurPageAlertes() {
  byte liste[33];
  byte nb = alertesListe(liste);
  uint16_t h = (uint16_t)(nb * 31 + 11);
  if (h != empreinteCompteurAlertes) {
    empreinteCompteurAlertes = h;
    dessinerCompteurPageAlertes(nb);
  }
}

uint16_t hashLigneAlerte(byte code) {
  uint16_t h = (uint16_t)(code * 31 + 7);
  if (code != 255) {
    int v10 = (int)lround(valeurInstrument(code) * 10.0f);
    h = h * 31 + (uint16_t)(v10 + 30000);
    h = h * 31 + (uint16_t)courant->seuilAlarme[code];
  }
  return h;
}

void dessinerLigneAlerte(byte code, int y) {
  tft.fillRoundRect(6, y, 228, 30, 5, C_PANNEAU);
  tft.drawRoundRect(6, y, 228, 30, 5, C_LIGNE);
  if (code == 255) {                          // Cale mouillee : pas de mesure
    tft.setTextSize(2);
    tft.setTextColor(C_ROUGE, C_PANNEAU);
    tft.setCursor(12, y + 2);
    tft.print(F("CALE"));
    tft.setTextSize(1);
    tft.setTextColor(C_JAUNE, C_PANNEAU);
    tft.setCursor(118, y + 8);
    tft.print(F("EAU DETECTEE"));
    tft.fillRect(12, y + 22, 216, 5, C_LIGNE);
    tft.fillRect(12, y + 22, 216, 5, C_ROUGE);
    return;
  }
  char nom[12], un[6], vs[10], ss[10];
  lireNomInstrument(code, nom, sizeof(nom));
  lireUniteInstrument(code, un, sizeof(un));
  float v = valeurInstrument(code);
  float s = courant->seuilAlarme[code] / 10.0f;
  bool seuilHaut = !(courant->seuilBasMasque & (1UL << code));
  tft.setTextSize(2);
  tft.setTextColor(C_ROUGE, C_PANNEAU);
  tft.setCursor(12, y + 2);
  int maxC = 100 / 12;
  int lon = (int)strlen(nom);
  for (int c = 0; c < lon && c < maxC; c++) tft.print(nom[c]);
  dtostrf(v, 1, decimalesInstrument(code), vs);
  dtostrf(s, 1, 1, ss);
  tft.setTextSize(1);
  tft.setTextColor(C_JAUNE, C_PANNEAU);
  tft.setCursor(118, y + 8);
  tft.print(vs); tft.print(un); tft.print(F(" / ")); tft.print(ss); tft.print(un);
  float ratio = 0.0f;
  if (s > 0.0f && v > 0.0f) ratio = constrain(seuilHaut ? (v / s) : (s / v), 0.0f, 1.0f);
  int remplie = (int)(ratio * 216.0f);
  if (remplie < 4) remplie = 4;
  tft.fillRect(12, y + 22, 216, 5, C_LIGNE);
  tft.fillRect(12, y + 22, remplie, 5, C_ROUGE);
}

void dessinerPageAlertes() {
  appliquerTheme(themeActuel);
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_ALERTES, dessinerIconeAlarme, C_ROSE);
  byte liste[33];
  byte nb = alertesListe(liste);
  dessinerCompteurPageAlertes(nb);
  empreinteCompteurAlertes = (uint16_t)(nb * 31 + 11);
  if (nb == 0) {
    for (byte r = 0; r < 5; r++) tft.drawCircle(120, 118, 30 + r, C_VERT);
    tft.drawLine(104, 118, 114, 132, C_VERT);
    tft.drawLine(105, 117, 115, 131, C_VERT);
    tft.drawLine(114, 132, 138, 100, C_VERT);
    tft.drawLine(115, 131, 139, 99, C_VERT);
    tft.setTextSize(2);
    tft.setTextColor(C_VERT, C_NUIT);
    tft.setCursor(63, 168);
    tft.print(F("TOUT VA BIEN"));
    tft.setTextSize(1);
    tft.setTextColor(C_MENTHE, C_NUIT);
    tft.setCursor(58, 190);
    tft.print(F("AUCUNE ALARME EN COURS"));
    memset(empreintesAlertes, 0, sizeof(empreintesAlertes));
  } else {
    byte affichees = min(nb, (byte)5);
    for (byte k = 0; k < affichees; k++) {
      dessinerLigneAlerte(liste[k], 54 + k * 32);
      empreintesAlertes[k] = hashLigneAlerte(liste[k]);
    }
    if (nb > 5) {
      tft.setTextSize(1);
      tft.setTextColor(C_ROUGE, C_NUIT);
      tft.setCursor(12, 216);
      tft.print(F("+")); tft.print(nb - 5); tft.print(F(" AUTRE(S)"));
    }
  }
  dessinerAide(F("Tourner: pages | 2xCLIC: alertes | CLIC LONG: accueil"));
}

void majPageAlertes() {
  byte liste[33];
  byte nb = alertesListe(liste);
  majCompteurPageAlertes();
  byte affichees = min(nb, (byte)5);
  for (byte k = 0; k < 5; k++) {
    if (k >= affichees) { empreintesAlertes[k] = 0; continue; }
    uint16_t h = hashLigneAlerte(liste[k]);
    if (h != empreintesAlertes[k]) {
      empreintesAlertes[k] = h;
      dessinerLigneAlerte(liste[k], 54 + k * 32);
    }
  }
}
// ===========================================================================
//  SECTION PAGE ALARMES
// ===========================================================================
void dessinerCompteurAlarmes() {
  uint16_t masque = (uint16_t)causeAlarme();
  byte nb = compterBits(masque);
  tft.fillRect(36, 24, 150, 10, C_PANNEAU);
  tft.setTextSize(1);
  tft.setTextColor(nb ? C_ROUGE : (courant->alarmesActives ? C_MENTHE : C_ROSE), C_PANNEAU);
  tft.setCursor(36, 25);
  if (!courant->alarmesActives)      tft.print(F("ALARME DESACTIVEE"));
  else if (nb) { tft.print(nb); tft.print(F(" ALERTE(S) EN COURS")); }
  else                               tft.print(F("SURVEILLANCE ACTIVE"));
}

void majSyntheseAlarmes() {
  if (profondeur || page != PAGE_ALARMES || alarmeMenuOuvert || editionAlarme) return;
  byte nb = compterBits32(causeAlarme());
  byte surveillances = 0;
  for (byte i = 0; i < NB_FONCTIONS; i++)
    if (((courant->masqueFonctions) & (1UL << i)) && (courant->alarmesMasque & (1UL << i))) surveillances++;

  tft.fillRect(18, 60, 200, 17, C_PANNEAU);
  tft.setTextSize(2);
  tft.setTextColor(courant->alarmesActives ? C_MENTHE : C_ROSE, C_PANNEAU);
  tft.setCursor(20, 62);
  tft.print(courant->alarmesActives ? F("ACTIVE") : F("DESACTIVEE"));

  tft.fillRect(18, 108, 204, 17, C_PANNEAU);
  tft.setTextSize(2);
  tft.setTextColor(nb ? C_ROUGE : C_BLANC, C_PANNEAU);
  tft.setCursor(20, 110);
  tft.print(nb);
  tft.setTextSize(1);
  tft.setTextColor(nb ? C_ROUGE : C_GRIS, C_PANNEAU);
  tft.setCursor(56, 116);
  tft.print(nb ? F("ALERTE(S) DETECTEE(S)") : F("AUCUNE ALERTE"));

  tft.fillRect(18, 156, 204, 17, C_PANNEAU);
  tft.setTextSize(2);
  tft.setTextColor(C_BLANC, C_PANNEAU);
  tft.setCursor(20, 158);
  tft.print(surveillances);
  tft.setTextColor(C_GRIS, C_PANNEAU);
  tft.print(F(" / "));
  tft.print(compterBits32(courant->masqueFonctions));

  tft.fillRect(18, 202, 200, 17, C_PANNEAU);
  tft.setTextSize(2);
  if (!courant->alarmesActives) {
    tft.setTextColor(C_ROSE, C_PANNEAU);
    tft.setCursor(20, 204);
    tft.print(F("DESACTIVEE"));
  } else {
    tft.setTextColor(silenceAlarmeJusquaNouvelle ? C_ORANGE : C_VERT, C_PANNEAU);
    tft.setCursor(20, 204);
    if (silenceAlarmeJusquaNouvelle) {
      char ns[6];
      lireTextePGM(NOM_SILENCE, courant->delaiSilence, ns, sizeof(ns));
      char txt[14];
      snprintf(txt, sizeof(txt), "COUPE %s", ns);
      tft.print(txt);
    } else {
      tft.print(F("PRET"));
    }
  }
}

void carteSynthese(int y, const char* titre) {
  tft.fillRoundRect(9, y, 222, 42, 7, C_PANNEAU);
  tft.setTextSize(1);
  tft.setTextColor(C_MENTHE, C_PANNEAU);
  tft.setCursor(20, y + 6);
  tft.print(titre);
}

void dessinerSyntheseAlarmes() {
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_ALARMES, dessinerIconeAlarme, C_ROSE);
  carteSynthese(42,  "ALARME GENERALE");
  carteSynthese(90,  "ALERTES EN COURS");
  carteSynthese(138, "SURVEILLANCES EN COURS");
  carteSynthese(186, "SON ALARME (STANDBY)");
  majSyntheseAlarmes();
  dessinerAide(F("Clic: reglages | Tourner: pages"));
}

// La liste d'alarmes affiche SEULEMENT les fonctions actives de la
// "Liste de fonctions" : nbLignes = 1 (SON) + N fonctions + 3 (SON D'ALARME,
// DUREE COUPURE, RETOUR). Une ligne -> son instrument reel via ces helpers.
byte nbLignesAlarmes() { return 4 + compterBits32(courant->masqueFonctions); }

byte fonctionDeLigneAlarme(byte ligne) {
  if (ligne == 0 || ligne >= nbLignesAlarmes() - 2) return 255;
  return fonctionVisible(ligne - 1);
}

byte ligneDeFonctionAlarme(byte fon) {
  for (byte k = 0; k < compterBits32(courant->masqueFonctions); k++)
    if (fonctionVisible(k) == fon) return k + 1;
  return 255;
}

int yLigneAlarme(byte l) {
  int y = 40;
  for (byte k = premiereLigneAlarmes; k < nbLignesAlarmes(); k++) {
    int h = (k == 0) ? HAUT_LIGNE0 : HAUT_LIGNE;
    if (y + h > 222) return -1;
    if (k == l) return y;
    y += h;
  }
  return -1;
}

void dessinerLigneListeAlarme(byte ligne, int y) {
  bool sel = (ligne == alarmeInstrumentSelection);
  byte nbL = nbLignesAlarmes();
  if (ligne == 0) {
    bool on = courant->alarmesActives;
    uint16_t bg = sel ? C_SELECT : C_PANNEAU;
    tft.fillRoundRect(4, y, 232, HAUT_LIGNE0 - 2, 5, bg);
    if (sel) tft.drawRoundRect(4, y, 232, HAUT_LIGNE0 - 2, 5, C_JAUNE);
    tft.setTextSize(2);
    tft.setTextColor(sel ? C_SEL_TXT : (on ? C_MENTHE : C_ROSE), bg);
    tft.setCursor(10, y + 10);
    tft.print(F("ALARME GENERALE"));
    uint16_t badge = on ? C_VERT : C_ROUGE;
    tft.fillRoundRect(184, y + 7, 46, 20, 4, badge);
    tft.setTextSize(1);
    tft.setTextColor(0x0000, badge);
    tft.setCursor(189, y + 13);
    tft.print(on ? F("SON ON") : F("SON OFF"));
  } else if (ligne == nbL - 3) {
    uint16_t bg = sel ? C_SELECT : C_PANNEAU;
    tft.fillRoundRect(4, y, 232, HAUT_LIGNE - 2, 4, bg);
    tft.setTextSize(2);
    tft.setTextColor(sel ? C_SEL_TXT : C_BLANC, bg);
    tft.setCursor(10, y + 5);
    tft.print(F("SON D'ALARME"));
    tft.setTextSize(1);
    tft.setCursor(150, y + 9);
    if (!courant->alarmesActives) {
      tft.setTextColor(sel ? C_SEL_TXT : C_ROSE, bg);
      tft.print(F("DESACTIVEE"));
    } else if (silenceAlarmeJusquaNouvelle) {
      char ns[6];
      lireTextePGM(NOM_SILENCE, courant->delaiSilence, ns, sizeof(ns));
      char txt[14];
      snprintf(txt, sizeof(txt), "VEILLE %s", ns);
      tft.setTextColor(sel ? C_SEL_TXT : C_ORANGE, bg);
      tft.print(txt);
    } else {
      tft.setTextColor(sel ? C_SEL_TXT : C_VERT, bg);
      tft.print(F("ACTIF"));
    }
  } else if (ligne == nbL - 2) {
    uint16_t bg = sel ? C_SELECT : C_PANNEAU;
    tft.fillRoundRect(4, y, 232, HAUT_LIGNE - 2, 4, bg);
    tft.setTextSize(2);
    tft.setTextColor(sel ? C_SEL_TXT : (delaiEnEdition ? C_ORANGE : C_BLANC), bg);
    tft.setCursor(10, y + 5);
    tft.print(F("DUREE COUPURE"));
    tft.setTextSize(1);
    tft.setTextColor(sel ? C_SEL_TXT : C_JAUNE, bg);
    tft.setCursor(204, y + 9);
    char ns[6];
    lireTextePGM(NOM_SILENCE, courant->delaiSilence, ns, sizeof(ns));
    tft.print(ns);
  } else if (ligne == nbL - 1) {
    uint16_t bg = sel ? C_SELECT : C_PANNEAU;
    tft.fillRoundRect(4, y, 232, HAUT_LIGNE - 2, 4, bg);
    tft.setTextSize(2);
    tft.setTextColor(sel ? C_SEL_TXT : C_ORANGE, bg);
    tft.setCursor(10, y + 5);
    tft.print(F("< RETOUR"));
  } else {
    byte i = fonctionDeLigneAlarme(ligne);
    bool en = (courant->alarmesMasque & (1UL << i)) != 0;
    bool decl = enAlerte(i);
    uint16_t bg = sel ? C_SELECT : C_PANNEAU;
    tft.fillRoundRect(4, y, 232, HAUT_LIGNE - 2, 4, bg);
    tft.fillRect(10, y + 8, 8, 8, en ? C_VERT_FIXE : C_GRIS);
    tft.drawRect(10, y + 8, 8, 8, C_LIGNE);
    char nom[12], un[6];
    lireNomInstrument(i, nom, sizeof(nom));
    lireUniteInstrument(i, un, sizeof(un));
    tft.setTextSize(2);
    tft.setTextColor(sel ? C_SEL_TXT : (decl ? C_ROUGE : C_BLANC), bg);
    tft.setCursor(26, y + 5);
    int maxC = (140 - 26) / 12;
    int lon = (int)strlen(nom);
    for (int c = 0; c < lon && c < maxC; c++) tft.print(nom[c]);
    char v[10];
    dtostrf(valeurInstrument(i), 1, decimalesInstrument(i), v);
    tft.setTextSize(1);
    tft.setCursor(148, y + 9);
    tft.setTextColor(sel ? C_SEL_TXT : (!en ? C_GRIS : (decl ? C_ROUGE : C_JAUNE)), bg);
    tft.print(v);
    tft.setTextColor(sel ? C_SEL_TXT : C_GRIS, bg);
    tft.print(un);
    if (decl) {
      tft.setTextColor(sel ? C_SEL_TXT : C_ROUGE, bg);
      tft.setCursor(206, y + 9);
      tft.print(F("ALERTE"));
    }
  }
}

void assurerLigneVisibleAlarmes() {
  // Saut de page, comme les menus : si la selection sort de la fenetre,
  // la nouvelle fenetre commence SUR la selection (selection en haut).
  if (alarmeInstrumentSelection < premiereLigneAlarmes) {
    premiereLigneAlarmes = alarmeInstrumentSelection;     // Saut vers le haut
    return;
  }
  int h = 0;
  for (byte l = premiereLigneAlarmes; l <= alarmeInstrumentSelection && l < nbLignesAlarmes(); l++)
    h += (l == 0) ? HAUT_LIGNE0 : HAUT_LIGNE;
  if (h > 182) premiereLigneAlarmes = alarmeInstrumentSelection;  // Saut vers le bas
}

void dessinerListeAlarmes() {
  appliquerPaletteActive();
  tft.fillRect(0, 38, 240, 184, C_NUIT);
  assurerLigneVisibleAlarmes();
  int y = 40;
  for (byte l = premiereLigneAlarmes; l < nbLignesAlarmes(); l++) {
    int h = (l == 0) ? HAUT_LIGNE0 : HAUT_LIGNE;
    if (y + h > 222) break;
    dessinerLigneListeAlarme(l, y);
    y += h;
  }
  dessinerAide(F("Clic: regler | Tourner: liste"));
}

void majListeAlarmes() {
  static int anciennesValeurs[NB_FONCTIONS];
  static uint8_t anciensEtats[NB_FONCTIONS];
  for (byte k = 0; k < compterBits32(courant->masqueFonctions); k++) {
    byte i = fonctionVisible(k);          // Index reel de la fonction
    int v10 = (int)lround(valeurInstrument(i) * 10.0f);
    uint8_t etat = ((courant->alarmesMasque >> i) & 1) | (enAlerte(i) ? 2 : 0);
    if (v10 == anciennesValeurs[i] && etat == anciensEtats[i]) continue;
    anciennesValeurs[i] = v10;
    anciensEtats[i] = etat;
    int y = yLigneAlarme(k + 1);          // Ligne 1..N de la liste
    if (y >= 0) dessinerLigneListeAlarme(k + 1, y);
  }
}

void dessinerFicheAlarme() {
  byte i = fonctionDeLigneAlarme(alarmeInstrumentSelection);
  char v[18], nom[12], un[6];
  dtostrf(valeurInstrument(i), 1, decimalesInstrument(i), v);
  lireNomInstrument(i, nom, sizeof(nom));
  lireUniteInstrument(i, un, sizeof(un));
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_ALARMES, dessinerIconeAlarme, C_ROSE);
  tft.fillRoundRect(7, 42, 226, 177, 6, C_PANNEAU);
  tft.setTextSize(2);
  tft.setTextColor(C_MENTHE, C_PANNEAU);
  tft.setCursor(14, 50);
  tft.print(nom);
  tft.setTextSize(1);
  tft.setTextColor(C_GRIS, C_PANNEAU);
  tft.setCursor(14, 72);
  tft.print(F("DONNEE SURVEILLEE"));
  tft.setTextSize(2);
  tft.setTextColor(enAlerte(i) ? C_ROUGE : C_BLANC, C_PANNEAU);
  tft.setCursor(14, 84);
  tft.print(v); tft.print(' '); tft.print(un);
  tft.setTextSize(1);
  tft.setTextColor(C_GRIS, C_PANNEAU);
  tft.setCursor(14, 108);
#if SIMULATION_ACTIVEE
  tft.print(F("SOURCE : SIMULATION / FICTIF"));
#else
  tft.print(F("SOURCE : CAPTEUR / BUS"));
#endif
  const char* labels[4] = {"Surveillance", "Declenchement", "Seuil", "Retour"};
  for (byte k = 0; k < 4; k++) {
    int y = 126 + k * 21;
    bool pointe = (k == alarmeChampSelection);
    uint16_t bg = pointe ? C_SELECT : C_PANNEAU;
    tft.fillRoundRect(12, y, 216, 18, 3, bg);
    tft.setTextColor(pointe ? C_SEL_TXT : C_BLANC, bg);
    tft.setCursor(18, y + 5);
    tft.print(labels[k]);
    tft.setTextColor(pointe ? C_SEL_TXT : C_JAUNE, bg);
    tft.setCursor(143, y + 5);
    if (k == 0)      tft.print((courant->alarmesMasque & (1UL << i)) ? F("ON") : F("OFF"));
    else if (k == 1) tft.print((courant->seuilBasMasque & (1UL << i)) ? F("SOUS LE SEUIL") : F("AU-DESSUS"));
    else if (k == 2) { dtostrf(courant->seuilAlarme[i] / 10.0f, 1, 1, v); tft.print(v); tft.print(' '); tft.print(un); }
    else             tft.print(F("RETOUR LISTE"));
  }
  dessinerAideFicheAlarme();
}

void dessinerPageAlarmes() {
  appliquerTheme(themeActuel);
  tft.setFont(NULL);
  if (editionAlarme) { dessinerFicheAlarme(); return; }
  if (!alarmeMenuOuvert) {
    dessinerSyntheseAlarmes();
    return;
  }
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_ALARMES, dessinerIconeAlarme, C_ROSE);
  dessinerListeAlarmes();
}

void dessinerChampAlarme(byte champ) {
  if (champ > 3 || !editionAlarme) return;
  byte i = fonctionDeLigneAlarme(alarmeInstrumentSelection);
  int y = 126 + champ * 21;
  bool pointe = (champ == alarmeChampSelection);
  uint16_t bg = pointe ? C_SELECT : C_PANNEAU;
  const char* labels[4] = {"Surveillance", "Declenchement", "Seuil", "Retour"};
  tft.fillRoundRect(12, y, 216, 18, 3, bg);
  tft.setTextSize(1);
  tft.setTextColor(pointe ? C_SEL_TXT : C_BLANC, bg);
  tft.setCursor(18, y + 5);
  tft.print(labels[champ]);
  tft.setTextColor(pointe ? C_SEL_TXT : C_JAUNE, bg);
  tft.setCursor(143, y + 5);
  if (champ == 0)      tft.print((courant->alarmesMasque & (1UL << i)) ? F("ON") : F("OFF"));
  else if (champ == 1) tft.print((courant->seuilBasMasque & (1UL << i)) ? F("SOUS LE SEUIL") : F("AU-DESSUS"));
  else if (champ == 2) {
    char v[12], un[6];
    dtostrf(courant->seuilAlarme[i] / 10.0f, 1, 1, v);
    lireUniteInstrument(i, un, sizeof(un));
    tft.print(v); tft.print(' '); tft.print(un);
  } else               tft.print(F("RETOUR LISTE"));
}

void dessinerValeurFicheAlarme() {
  if (!editionAlarme) return;
  byte i = fonctionDeLigneAlarme(alarmeInstrumentSelection);
  char v[18], un[6];
  dtostrf(valeurInstrument(i), 1, decimalesInstrument(i), v);
  lireUniteInstrument(i, un, sizeof(un));
  tft.fillRect(12, 82, 210, 22, C_PANNEAU);
  tft.setTextSize(2);
  tft.setTextColor(enAlerte(i) ? C_ROUGE : C_BLANC, C_PANNEAU);
  tft.setCursor(14, 84);
  tft.print(v); tft.print(' '); tft.print(un);
}

void dessinerAideFicheAlarme() {
  dessinerAide(seuilAlarmeEnEdition ? F("Tourner: seuil +/- 0.1")
                                    : F("Tourner: choisir / clic: modifier"));
}

// ===========================================================================
//  SECTION CONFIRMATION
// ===========================================================================
void dessinerConfirmation() {
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  tft.fillRoundRect(10, 25, 220, 190, 12, C_PANNEAU);
  tft.fillRoundRect(10, 25, 220, 36, 10, C_NUIT);
  tft.fillRect(10, 51, 220, 10, C_NUIT);
  tft.fillRect(10, 59, 220, 2, C_TURQ);
  tft.setTextSize(1);
  tft.setTextColor(C_MENTHE, C_NUIT);
  tft.setCursor(22, 39);
  tft.print(F("CONFIRMATION"));
  dessinerBadgeMemoire();
  tft.setTextSize(2);
  tft.setTextColor(C_BLANC, C_PANNEAU);
  if      (confirmation == CONF_RESET1)     { tft.setCursor(29, 88); tft.print(F("Reset memoire 1")); }
  else if (confirmation == CONF_RESET2)     { tft.setCursor(29, 88); tft.print(F("Reset memoire 2")); }
  else if (confirmation == CONF_VEILLE_OFF) { tft.setCursor(34, 88); tft.print(F("Couper veille")); }
  else if (confirmation == CONF_ALARME_OFF) { tft.setCursor(14, 88); tft.print(F("Desactiver l'alarme")); }
  else if (confirmation == CONF_ALARME_ON)  { tft.setCursor(18, 88); tft.print(F("Activer l'alarme")); }
  tft.setTextSize(1);
  tft.setTextColor(C_GRIS, C_PANNEAU);
  tft.setCursor(39, 119);
  if (confirmation == CONF_ALARME_OFF) {
    tft.print(F("Desactiver l'alarme generale ?"));
    tft.setCursor(28, 132);
    tft.print(F("Le son sera coupe, alertes affichees."));
  } else if (confirmation == CONF_ALARME_ON) {
    tft.print(F("Activer l'alarme generale ?"));
    tft.setCursor(40, 132);
    tft.print(F("Le son reprendra immediatement."));
  } else {
    tft.print(F("Cette action modifie"));
    tft.setCursor(48, 132);
    tft.print(F("la configuration."));
  }
  for (byte choix = 0; choix < 2; choix++) {
    uint16_t fond = choix == 0 ? (confirmSelection == 0 ? C_TURQ : C_LIGNE)
                               : (confirmSelection == 1 ? C_ROSE : C_LIGNE);
    int x = choix == 0 ? 27 : 129;
    tft.fillRoundRect(x, 164, 84, 34, 7, fond);
    tft.setTextSize(2);
    if (choix == 0) { tft.setTextColor(0x0000, fond); tft.setCursor(52, 174); tft.print(F("NON")); }
    else { tft.setTextColor(confirmSelection == 1 ? 0x0000 : C_GRIS, fond); tft.setCursor(157, 174); tft.print(F("OUI")); }
  }
}

// ===========================================================================
//  SECTION LIGNES DE MENU + ROUTEUR GRAPHIQUE
// ===========================================================================
void dessinerLigne(int i) {
  appliquerPaletteActive();
  const Menu* m = menuActuel();
  int nbM = (int)nbItemsMenu(m);
  int sel = profondeur ? idx[profondeur - 1] : -1;
  int deb = profondeur ? debutFenetre[profondeur - 1] : 0;   // Fenetre stockee
  if (i < deb || i > deb + 4 || i > nbM) return;

  const int y = 43 + (i - deb) * 38;
  const int h = 33;
  char valeur[16] = "";
  char nomBuf[14];
  if (i < nbM) {
    strncpy_P(nomBuf, itemMenu(m, i)->nom, sizeof(nomBuf) - 1);
    nomBuf[sizeof(nomBuf) - 1] = 0;
  } else {
    strcpy_P(nomBuf, PSTR("< Retour"));
  }
  const char* nom = nomBuf;
  bool sousMenu = false, bascule = false, active = false, estFeux = false;
  bool estInfo = (i < nbM && itemMenu(m, i)->type == T_INFO);
  byte insReel = estInfo ? fonctionVisible(i) : i;   // Index reel (mInstr filtre)

  if (i < nbM) {
    const Item& it = *itemMenu(m, i);
    int8_t* val = valeurItem(it);
    if (it.type == T_CHOIX && val == &feuxActif) estFeux = true;
    if (it.type == T_BASCULE) {
      bascule = true;
      active = (*val != 0);
      strcpy(valeur, active ? "ON" : "OFF");
    } else if (it.type == T_NOMBRE) {
      if (it.divi > 1) {   // v62 : affichage humain, ex 15/10 -> "1,5"
        snprintf(valeur, sizeof(valeur), "%d,%d", *val / it.divi, *val % it.divi);
      } else {
        snprintf(valeur, sizeof(valeur), "%d", *val);
      }
    } else if (it.type == T_CHOIX) {
      int index = *val - it.mini;
      if (index >= 0 && index <= it.maxi - it.mini) {
        // v61c : it.noms est deja une adresse FLASH (recopiee telle quelle dans
        // le scratch RAM) : on lit le pointeur du nom directement a
        // it.noms + index en FLASH. L'ancien &it.noms[index] calculait une
        // adresse RAM (le scratch) lue comme FLASH -> texte "chinois".
        char* src = (char*)pgm_read_word(it.noms + index);
        strncpy_P(valeur, src, sizeof(valeur) - 1);
        valeur[sizeof(valeur) - 1] = 0;
      } else strcpy(valeur, "--");
    } else if (it.type == T_SOUS) {
      sousMenu = true;
      strcpy(valeur, "OUVRIR");
    } else if (it.type == T_ACTION) {
      if (it.action == changerTheme) {
        char* src = (char*)pgm_read_word(&NOM_THEMES[themeActuel]);
        strncpy_P(valeur, src, sizeof(valeur) - 1);
        valeur[sizeof(valeur) - 1] = 0;
      }
      else if (it.action == demanderReset1 || it.action == demanderReset2)
        strcpy(valeur, "RESET");
      else if (it.action == ouvrirConfigurationAccueil) {
        strcpy(valeur, "OUVRIR"); sousMenu = true;
      }
      else strcpy(valeur, "EXEC");
    } else if (it.type == T_INFO) {
      char nb[10];
      dtostrf(*it.info, 1, it.pas, nb);
      snprintf(valeur, sizeof(valeur), "%s%s", nb, it.unite);
    }
  }

  bool selection = (i == sel);
  uint16_t fond = selection ? C_SELECT : (edition ? C_ORANGE : C_PANNEAU);
  tft.fillRoundRect(5, y, 230, h, 6, fond);
  tft.fillRoundRect(5, y, 4, h, 2,
                    selection ? C_ORANGE : (bascule && active ? C_MENTHE : C_LIGNE));
  if (selection) tft.drawRoundRect(5, y, 230, h, 6, C_JAUNE);

  tft.setFont(NULL);
  tft.setTextSize(1);
  if (!estInfo)
    dessinerTexteDefilant(15, y + 13, 120, nom, selection ? C_SEL_TXT : C_BLANC, fond);

  if (bascule) {
    uint16_t badge = active ? 0x25A5 : 0x6000;
    tft.fillRoundRect(181, y + 6, 45, 21, 5, badge);
    tft.setTextColor(0xFFFF, badge);
    tft.setCursor(active ? 193 : 190, y + 13);
    tft.print(valeur);
  } else if (estInfo) {
    bool valeurEnAlerte = enAlerte(insReel);
    dessinerTexteDefilant(15, y + 3, 78, nom, selection ? C_SEL_TXT : C_BLANC, fond);
    int xv = 226 - (int)strlen(valeur) * 6;
    if (xv < 168) xv = 168;
    tft.setTextColor(valeurEnAlerte ? C_ROUGE : (selection ? C_SEL_TXT : C_TURQ), fond);
    tft.setCursor(xv, y + 3);
    tft.print(valeur);
    char moy[26];
    construireMoyennesTxt(insReel, moy, sizeof(moy));
    int wm = (int)strlen(moy) * 6;
    tft.setTextColor(selection ? C_SEL_TXT : C_MENTHE, fond);
    tft.setCursor(120 - wm / 2, y + 14);
    tft.print(moy);
    char mm[24];
    construireMinMaxTxt(insReel, mm, sizeof(mm));
    int wmm = (int)strlen(mm) * 6;
    tft.setTextColor(selection ? C_SEL_TXT : C_GRIS, fond);
    tft.setCursor(120 - wmm / 2, y + 24);
    tft.print(mm);
  } else {
    uint16_t coul = (selection ? C_SEL_TXT : C_TURQ);
    tft.setTextSize(1);
    int xfin = estFeux ? 204 : (sousMenu ? 210 : 226);
    int xv = xfin - (int)strlen(valeur) * 6;
    if (xv < (sousMenu ? 150 : 140)) xv = sousMenu ? 150 : 140;
    tft.setTextColor(coul, fond);
    tft.setCursor(xv, y + 13);
    tft.print(valeur);
    if (estFeux) {
      tft.fillRect(210, y + 11, 12, 12, feuxActif ? C_VERT : C_ROUGE);
      tft.drawRect(210, y + 11, 12, 12, C_LIGNE);
    } else if (sousMenu) {
      tft.setTextColor(selection ? C_SEL_TXT : C_MENTHE, fond);
      tft.setCursor(218, y + 12);
      tft.print('>');
    }
  }
}

void dessinerCorpsMenu() {
  appliquerPaletteActive();
  const Menu* m = menuActuel();
  int sel = profondeur ? idx[profondeur - 1] : 0;
  int debut = profondeur ? debutFenetre[profondeur - 1] : 0;
  int nbM = (int)nbItemsMenu(m);
  int fin = min(nbM, debut + 4);
  tft.fillRect(0, 38, 240, 191, C_NUIT);
  for (int i = debut; i <= fin; i++) dessinerLigne(i);
  dessinerAide(F("COURT:VALIDER | 2xCLIC:RETOUR | LONG:ACCUEIL"));
}

void dessinerIconePage(int x, int y, uint16_t c) {
  (void)c;                                 // Chaque page choisit sa couleur
  switch (page) {
    case PAGE_ALARMES: dessinerIconeAlarme(x, y, C_ROSE);    break;
    case PAGE_MODE:    dessinerIconeMode(x, y, C_MENTHE);    break;
    case PAGE_INSTR:   dessinerIconeGauge(x, y, C_TURQ);     break;
    case PAGE_INFOS:   dessinerIconeInfo(x, y, C_MENTHE);    break;
    case PAGE_JOURNAL: dessinerIconeJournal(x, y, C_MENTHE); break;
    default:           dessinerIconeEngrenage(x, y, C_JAUNE); break;
  }
}

void dessinerMenuFond() {
  appliquerTheme(themeActuel);
  tft.setFont(NULL);
  if (confirmation != CONF_NONE) { dessinerConfirmation(); return; }
  if (popupMemoire) { dessinerPopupMemoire(); return; }   // correctif v59
  if (pagePicker) { dessinerSelectionPagePrincipale(); return; }
  if (homePicker) { dessinerPickerAccueil(); return; }
  if (fonPickerActive) { dessinerListeFonctions(); return; }
  if (!profondeur && page == PAGE_ALERTES) { dessinerPageAlertes(); return; }
  if (!profondeur && page == PAGE_ALARMES) { dessinerPageAlarmes(); return; }
  if (!profondeur && page == PAGE_ACCUEIL) { dessinerAccueil(); return; }
  if (!profondeur && page == PAGE_INFOS)   { dessinerInfos(); return; }
  if (!profondeur && page == PAGE_JOURNAL) { dessinerJournal(); return; }
  dessinerBandeau((const char*)pgm_read_word(&menuActuel()->titre), dessinerIconePage, C_BLANC);
  dessinerCorpsMenu();
}

void dessinerMenu() {
  dessinerMenuFond();
  bool surAlertes = (!profondeur && page == PAGE_ALERTES);
  if (!ecranNoir && confirmation == CONF_NONE && popupAlarmeVisible() && !surAlertes)
    dessinerPopUpAlarme();
}

// ===========================================================================
//  SECTION PAGE INFOS (future zone des APPLICATIONS)
// ===========================================================================
void dessinerInfos() {
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_INFOS, dessinerIconeInfo, C_MENTHE);
  tft.fillRoundRect(9, 61, 222, 112, 8, C_PANNEAU);
  tft.setTextSize(1);
  tft.setTextColor(C_MENTHE, C_PANNEAU);
  tft.setCursor(22, 82);
  tft.print(F("ESPACE DOCUMENTAIRE"));
  tft.setTextColor(C_BLANC, C_PANNEAU);
  tft.setCursor(22, 108); tft.print(F("Contenu en preparation."));
  tft.setCursor(22, 126); tft.print(F("Les informations seront"));
  tft.setCursor(22, 140); tft.print(F("ajoutees prochainement."));
  dessinerAide(F("Appui long : accueil"));
}

// ===========================================================================
//  SECTION PAGE JOURNAL : textes (famille 3 -> interface), points (memoire)
// ===========================================================================
const char JC_DEP[]   PROGMEM = "Depart";
const char JC_ARR[]   PROGMEM = "Arrivee";
const char JC_EQ[]    PROGMEM = "Equipage";
const char JC_AD[]    PROGMEM = "Au depart";
const char JC_BAT[]   PROGMEM = "Batteries";
const char JC_MET[]   PROGMEM = "Meteo";
const char JC_NAVR[]  PROGMEM = "Releves navigation";
const char JC_DATE[]  PROGMEM = "Date";
const char JC_HEURE[] PROGMEM = "Heure";
const char JC_POS[]   PROGMEM = "Position GPS";
const char JC_NOMS[]  PROGMEM = "Noms";
const char JC_INIT[]  PROGMEM = "Initiales";
const char JC_ROLE[]  PROGMEM = "Role";
const char JC_CARB[]  PROGMEM = "Carburant";
const char JC_HMOT[]  PROGMEM = "Heures moteur";
const char JC_EAUJ[]  PROGMEM = "Eau";
const char JC_LOCH[]  PROGMEM = "Loch";
const char JC_MATIN[] PROGMEM = "Matin";
const char JC_AM[]    PROGMEM = "Apres-midi";
const char JC_VENTJ[] PROGMEM = "Vent";
const char JC_CIEL[]  PROGMEM = "Ciel / Mer";
const char JC_ALLUR[] PROGMEM = "Allure";
const char JC_CAPG[]  PROGMEM = "Cap GPS";
const char JC_CAPC[]  PROGMEM = "Cap compas";
const char JC_VF[]    PROGMEM = "Vf";
const char JC_VS[]    PROGMEM = "Vs";
const char JC_MER[]   PROGMEM = "Mer";
const char JC_BARO[]  PROGMEM = "Barometre";
const char JC_COORD[] PROGMEM = "Coordonnees GPS";
const char JO_SAISIR[] PROGMEM = "Saisir manuellement";
const char JO_NOW[]    PROGMEM = "NOW / valeur actuelle";
const char JO_EFF[]    PROGMEM = "Effacer cette valeur";
const char JO_RET[]    PROGMEM = "< Retour";

const byte NB_JOURNAL_CATEGORIES = 7;
const char* const JOURNAL_CATEGORIES[NB_JOURNAL_CATEGORIES] PROGMEM = {
  JC_DEP, JC_ARR, JC_EQ, JC_AD, JC_BAT, JC_MET, JC_NAVR
};
const uint8_t JOURNAL_NB_CHAMPS[NB_JOURNAL_CATEGORIES] PROGMEM = {3, 3, 3, 2, 2, 4, 10};
const char* const JOURNAL_CHAMPS[NB_JOURNAL_CATEGORIES][10] PROGMEM = {
  {JC_DATE, JC_HEURE, JC_POS, 0, 0, 0, 0, 0, 0, 0},
  {JC_DATE, JC_HEURE, JC_POS, 0, 0, 0, 0, 0, 0, 0},
  {JC_NOMS, JC_INIT, JC_ROLE, 0, 0, 0, 0, 0, 0, 0},
  {JC_CARB, JC_HMOT, 0, 0, 0, 0, 0, 0, 0, 0},
  {JC_EAUJ, JC_LOCH, 0, 0, 0, 0, 0, 0, 0, 0},
  {JC_MATIN, JC_AM, JC_VENTJ, JC_CIEL, 0, 0, 0, 0, 0, 0},
  {JC_HEURE, JC_ALLUR, JC_CAPG, JC_CAPC, JC_VF, JC_VS, JC_MER, JC_VENTJ, JC_BARO, JC_COORD}
};
const byte JOURNAL_NB_OPTIONS = 4;
const char* const JOURNAL_OPTIONS[JOURNAL_NB_OPTIONS] PROGMEM = {
  JO_SAISIR, JO_NOW, JO_EFF, JO_RET
};

byte journalNbChamps(byte cat) { return pgm_read_byte(&JOURNAL_NB_CHAMPS[cat]); }

void lireCategorieJournal(byte i, char* buf, byte n) { lireTextePGM(JOURNAL_CATEGORIES, i, buf, n); }
void lireChampJournal(byte cat, byte ch, char* buf, byte n) {
  strncpy_P(buf, (const char*)pgm_read_word(&JOURNAL_CHAMPS[cat][ch]), n - 1);
  buf[n - 1] = 0;
}
void lireOptionJournal(byte i, char* buf, byte n) { lireTextePGM(JOURNAL_OPTIONS, i, buf, n); }

void dessinerLigneJournal(byte i) {
  if (!pageSpecialActive) return;
  char texte[24];
  int y = 0, sel = -1;
  if (journalNiveau == 1 && i < NB_JOURNAL_CATEGORIES) {
    lireCategorieJournal(i, texte, sizeof(texte));
    y = 61 + i * 22;  sel = journalSelection;
  } else if (journalNiveau == 2 && i < journalNbChamps(journalCategorie)) {
    lireChampJournal(journalCategorie, i, texte, sizeof(texte));
    y = 61 + i * 22;  sel = journalChamp;
  } else if (journalNiveau == 3 && i < JOURNAL_NB_OPTIONS) {
    lireOptionJournal(i, texte, sizeof(texte));
    y = 68 + i * 31;  sel = journalOption;
  } else return;
  bool pointee = (i == sel);
  ligneStandard(7, y, 226, journalNiveau == 3 ? 26 : 19, texte, pointee, pointee);
}

void dessinerJournal() {
  tft.setFont(NULL);
  if (!pageSpecialActive) {
    dessinerBandeau(TT_JOURNAL, dessinerIconeJournal, C_MENTHE);
    tft.setTextSize(1);
    tft.setTextColor(C_MENTHE, C_NUIT);
    tft.setCursor(9, 43);
    tft.print(F("Journal de navigation"));
    tft.fillRoundRect(9, 78, 222, 82, 8, C_PANNEAU);
    tft.setTextColor(C_BLANC, C_PANNEAU);
    tft.setCursor(24, 101);
    tft.print(F("Ouvrir le journal de bord"));
    tft.setTextColor(C_MENTHE, C_PANNEAU);
    tft.setCursor(24, 124);
    tft.print(F("Clic pour entrer dans le menu"));
    dessinerAide(F("Tourner : pages | Clic : ouvrir"));
    return;
  }
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_JOURNAL, dessinerIconeJournal, C_MENTHE);
  tft.setTextSize(1);
  tft.setTextColor(C_MENTHE, C_NUIT);
  tft.setCursor(9, 43);
  if (journalNiveau == 1) {
    tft.print(F("Selectionner une rubrique"));
  } else if (journalNiveau == 2) {
    char tb[24];
    lireCategorieJournal(journalCategorie, tb, sizeof(tb));
    tft.print(tb);
  } else {
    char tb[24];
    lireChampJournal(journalCategorie, journalChamp, tb, sizeof(tb));
    tft.print(tb);
  }
  if (journalNiveau == 1) {
    for (byte i = 0; i < NB_JOURNAL_CATEGORIES; i++) dessinerLigneJournal(i);
    dessinerAide(F("Tourner : rubrique | Clic : ouvrir"));
  } else if (journalNiveau == 2) {
    for (byte i = 0; i < journalNbChamps(journalCategorie); i++) dessinerLigneJournal(i);
    dessinerAide(F("Tourner : champ | Clic : options"));
  } else {
    for (byte i = 0; i < JOURNAL_NB_OPTIONS; i++) dessinerLigneJournal(i);
    tft.setTextColor(C_GRIS, C_NUIT);
    tft.setCursor(8, 218); tft.print(journalMessage);
    tft.setCursor(8, 232); tft.print(F("Clic : valider | Appui long : accueil"));
  }
}

void actionJournal() {
  if (!pageSpecialActive) {
    pageSpecialActive = true;
    journalNiveau = 1;
    journalSelection = 0;
    dessinerJournal();
    return;
  }
  if (journalNiveau == 1) {
    journalCategorie = journalSelection;
    journalChamp = 0;
    journalNiveau = 2;
    dessinerJournal();
    return;
  }
  if (journalNiveau == 2) {
    journalNiveau = 3;
    journalOption = 0;
    dessinerJournal();
    return;
  }
  if (journalOption == 0) {
    snprintf(journalMessage, sizeof(journalMessage), "Saisie manuelle a configurer");
  } else if (journalOption == 1) {
    if (journalCategorie == 0 || journalCategorie == 1) {
      if (journalChamp == 1)
        snprintf(journalMessage, sizeof(journalMessage), "Heure actuelle : %02d:%02d", d.heure, d.minute);
      else if (journalChamp == 0)
        snprintf(journalMessage, sizeof(journalMessage), "Date actuelle : %02d/%02d/%04d", d.jour, d.mois, d.annee);
      else
        snprintf(journalMessage, sizeof(journalMessage), "Position GPS actuelle");
    } else {
      snprintf(journalMessage, sizeof(journalMessage), "Lecture actuelle indisponible");
    }
  } else if (journalOption == 2) {
    snprintf(journalMessage, sizeof(journalMessage), "Valeur effacee");
  } else {
    journalNiveau = 2;
  }
  if (journalOption != 3) journalNiveau = 3;
  dessinerJournal();
}

// ===========================================================================
//  SECTION LISTE DE FONCTIONS (Reglages) : toutes les fonctions du systeme,
//  chacune ON ou OFF. Une fonction OFF disparaît du menu INSTRUMENTS et de
//  la liste d'ALARMES (et cesse d'etre surveillee).
// ===========================================================================
void ouvrirListeFonctions() {
  fonPickerActive = true;
  fonPickerSelection = 0;
  fonPickerFenetre = 0;
}

// v61 : la liste de fonctions utilise EXACTEMENT la geometric des sous-menus
// (5 lignes de 38 px) et la meme regle de saut de selection.
void dessinerLigneFonction(byte i) {
  if (i > NB_FONCTIONS) return;
  if (i < fonPickerFenetre || i > fonPickerFenetre + 4) return;
  int y = 43 + (i - fonPickerFenetre) * 38;
  bool sel = (i == fonPickerSelection);
  uint16_t bg = sel ? C_SELECT : C_PANNEAU;
  tft.fillRoundRect(5, y, 230, 33, 6, bg);
  if (sel) tft.drawRoundRect(5, y, 230, 33, 6, C_JAUNE);
  tft.setTextSize(1);
  if (i >= NB_FONCTIONS) {                    // Derniere ligne : RETOUR
    tft.setTextColor(sel ? C_SEL_TXT : C_ORANGE, bg);
    tft.setCursor(15, y + 13);
    tft.print(F("< Retour"));
    return;
  }
  bool active = (courant->masqueFonctions & (1UL << i)) != 0;
  tft.setCursor(15, y + 13);
  if (active) { tft.setTextColor(sel ? C_SEL_TXT : C_VERT_FIXE, bg); tft.print(F("[x]")); }
  else        { tft.setTextColor(sel ? C_SEL_TXT : C_GRIS, bg);        tft.print(F("[ ]")); }
  char nom[12];
  lireNomInstrument(i, nom, sizeof(nom));
  tft.setTextColor(sel ? C_SEL_TXT : C_BLANC, bg);
  tft.setCursor(45, y + 13);
  tft.print(nom);
  char un[6], nb[12];
  lireUniteInstrument(i, un, sizeof(un));
  dtostrf(valeurInstrument(i), 1, decimalesInstrument(i), nb);
  tft.setTextColor(sel ? C_SEL_TXT : (active ? C_TURQ : C_GRIS), bg);
  tft.setCursor(228 - (strlen(nb) + strlen(un)) * 6, y + 13);
  tft.print(nb); tft.print(un);
}

void dessinerListeFonctions() {
  appliquerTheme(themeActuel);
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_FONCT, dessinerIconeEngrenage, C_JAUNE);
  tft.fillRect(0, 38, 240, 184, C_NUIT);
  for (byte i = fonPickerFenetre; i <= fonPickerFenetre + 4 && i <= NB_FONCTIONS; i++)
    dessinerLigneFonction(i);
  char pied[26];
  snprintf(pied, sizeof(pied), "ACTIVES %d/%d | Clic: ON/OFF",
           compterBits32(courant->masqueFonctions), NB_FONCTIONS);
  tft.fillRect(0, 222, 240, 18, C_NUIT);
  tft.setTextSize(1);
  tft.setTextColor(C_GRIS, C_NUIT);
  tft.setCursor(10, 228);
  tft.print(pied);
}

// ===========================================================================
//  SECTION RAFRAICHISSEMENTS LENTS
// ===========================================================================
void rafraichirInfosModifiees() {
  static const Menu* dernierMenu = 0;
  static uint16_t empreintes[NB_FONCTIONS];
  const Menu* m = menuActuel();
  if (m != dernierMenu) {
    memset(empreintes, 0, sizeof(empreintes));
    dernierMenu = m;
  }
  byte limite = min((int)nbItemsMenu(m), (int)NB_FONCTIONS);
  for (byte i = 0; i < limite; i++) {
    const Item& it = *itemMenu(m, i);
    if (it.type != T_INFO) continue;
    byte insReel = fonctionVisible(i);
    char nb[10], valeur[16];
    dtostrf(*it.info, 1, it.pas, nb);
    snprintf(valeur, sizeof(valeur), "%s%s", nb, it.unite);
    strcat(valeur, enAlerte(insReel) ? "!" : " ");
    char moy[20], mm[24];
    construireMoyennesTxt(insReel, moy, sizeof(moy));
    construireMinMaxTxt(insReel, mm, sizeof(mm));
    uint16_t h = 0;
    for (const char* p = valeur; *p; p++) h = h * 31 + (uint8_t)*p;
    for (const char* p = moy; *p; p++) h = h * 31 + (uint8_t)*p;
    for (const char* p = mm; *p; p++) h = h * 31 + (uint8_t)*p;
    if (h != empreintes[i]) {
      empreintes[i] = h;
      dessinerLigne(i);
    }
  }
}

void majTextesDefilants() {
  if (ecranNoir || confirmation != CONF_NONE || popupMemoire || pagePicker || homePicker || fonPickerActive) return;
  if (page == PAGE_ALERTES && !profondeur) return;
  if (popupAlarmeVisible()) return;
  appliquerPaletteActive();

  // v62 : pendant le flash du badge page (400 ms), on le redessine ici toutes
  // les 200 ms, puis une derniere fois pour rendre son fond vert au badge.
  static bool badgeEtaitFlash = false;
  bool badgeFlash = badgeEnFlash();
  if (badgeFlash || badgeEtaitFlash) dessinerBadgeMemoire();
  badgeEtaitFlash = badgeFlash;

  // v61b : le titre du bandeau DEFILE (rafraichi toutes les 200 ms) sur les
  // pages a entete, pour ne plus jamais chevaucher triangle ni badge.
  bool pageBandeau = profondeur || page == PAGE_ALARMES || page == PAGE_INFOS
                     || page == PAGE_JOURNAL
                     || (page != PAGE_ACCUEIL && (const Menu*)pgm_read_word(&PAGES[page]) != 0);
  if (pageBandeau) {
    const char* tPtr;
    if (page == PAGE_ALARMES && !profondeur)      tPtr = TT_ALARMES;
    else if (page == PAGE_INFOS && !profondeur)   tPtr = TT_INFOS;
    else if (page == PAGE_JOURNAL && !profondeur) tPtr = TT_JOURNAL;
    else tPtr = (const char*)pgm_read_word(&menuActuel()->titre);
    char tb[18];
    strncpy_P(tb, tPtr, sizeof(tb) - 1);
    tb[sizeof(tb) - 1] = 0;
    dessinerTitreDefilant(62, 10, 120, tb, C_BLANC, C_PANNEAU);
  }

  if (!profondeur && page == PAGE_ACCUEIL) {
    if (alerteNonAffichee()) return;
    for (byte i = 0; i < 4; i++) {
      int8_t ins = insCellule(i);
      if (ins < 0 || ins >= NB_FONCTIONS) continue;
      char nom[12];
      lireNomInstrument((byte)ins, nom, sizeof(nom));
      dessinerTexteDefilant(7 + i * 57 + 4, 181, 47, nom, C_GRIS, C_PANNEAU);
    }
  } else if (profondeur) {
    const Menu* m = menuActuel();
    int sel = idx[profondeur - 1];
    int debut = debutFenetre[profondeur - 1];     // Fenetre stockee
    int nbM = (int)nbItemsMenu(m);
    int fin = min(nbM, debut + 4);
    for (int i = debut; i <= fin; i++) {
      char nomBuf[14];
      if (i == nbM) strcpy_P(nomBuf, PSTR("< Retour"));
      else {
        strncpy_P(nomBuf, itemMenu(m, i)->nom, sizeof(nomBuf) - 1);
        nomBuf[sizeof(nomBuf) - 1] = 0;
      }
      if (i < nbM && itemMenu(m, i)->type == T_INFO) continue;
      int y = 43 + (i - debut) * 38;
      bool selection = (i == sel);
      uint16_t fondL = (selection && edition) ? C_ORANGE : (selection ? C_SELECT : C_PANNEAU);
      dessinerTexteDefilant(15, y + 13, 120, nomBuf, selection ? C_SEL_TXT : C_BLANC, fondL);
    }
  }
}

// ===========================================================================
//  SECTION PICKER "AFFICH. ACCUEIL"
// ===========================================================================
// v61 : le picker accueil liste TOUTES les fonctions (32), pas seulement les
// 12 instruments historiques. Une fonction desactivee (Liste de fonctions)
// est affichee grisée et refuse la selection.

void dessinerLignePickerAccueil(byte i) {
  if (i >= PICKER_NB_LIGNES) return;
  if (i < homePickerFenetre || i >= homePickerFenetre + PICKER_VISIBLES) return;
  int y = 28 + (i - homePickerFenetre) * 13;
  bool sel = (i == pickerSelection);
  uint16_t bg = sel ? C_SELECT : C_PANNEAU;
  tft.fillRect(5, y, 230, 12, bg);
  tft.setTextSize(1);
  tft.setTextColor(sel ? C_SEL_TXT : C_BLANC, bg);
  if (i == 0) {
    tft.setCursor(10, y + 3); tft.print(F("Defilement"));
    tft.setTextColor(sel ? C_SEL_TXT : (defileActif ? C_VERT_FIXE : C_GRIS), bg);
    tft.setCursor(150, y + 3);
    tft.print(defileActif ? F("AUTO") : F("FIXE"));
  } else if (i == 1) {
    tft.setCursor(10, y + 3); tft.print(F("Periode"));
    tft.setTextColor(sel ? C_SEL_TXT : (defileActif ? C_VERT_FIXE : C_GRIS), bg);
    tft.setCursor(150, y + 3);
    char tp[6];
    lireTextePGM(NOM_PERIODES_GRAPPE, periodeGrappe, tp, sizeof(tp));
    tft.print(tp);
  } else if (i == 2) {
    tft.setCursor(10, y + 3); tft.print(F("Selection :"));
    tft.setTextColor(sel ? C_SEL_TXT : (groupeVert ? C_VERT_FIXE : C_ORANGE_FIXE), bg);
    tft.setCursor(150, y + 3);
    tft.print(groupeVert ? F("Principale") : F("Secondaire"));
  } else if (i == PICKER_NB_LIGNES - 1) {
    tft.setTextColor(sel ? C_SEL_TXT : C_ORANGE, bg);
    tft.setCursor(10, y + 3);
    tft.print(F("< RETOUR"));
  } else {
    byte ins = i - 3;
    bool fonctionOk = (courant->masqueFonctions & (1UL << ins)) != 0;
    bool dansVert = (masqueAccueil[modeActuel] & (1UL << ins)) != 0;
    bool dansOrange = (masqueAccueil2[modeActuel] & (1UL << ins)) != 0;
    tft.setCursor(10, y + 3);
    if (dansVert)       { tft.setTextColor(sel ? C_SEL_TXT : C_VERT_FIXE, bg);   tft.print(F("[x]")); }
    else if (dansOrange){ tft.setTextColor(sel ? C_SEL_TXT : C_ORANGE_FIXE, bg); tft.print(F("[x]")); }
    else                { tft.setTextColor(sel ? C_SEL_TXT : C_GRIS, bg);        tft.print(F("[ ]")); }
    char nom[12];
    lireNomInstrument(ins, nom, sizeof(nom));
    tft.setTextColor(sel ? C_SEL_TXT : (fonctionOk ? C_BLANC : C_GRIS), bg);
    tft.setCursor(45, y + 3);
    tft.print(nom);
    if (!fonctionOk) {                    // Marqueur "fonction desactivee"
      tft.setTextColor(sel ? C_SEL_TXT : C_ROSE, bg);
      tft.setCursor(200, y + 3);
      tft.print(F("INACTIVE"));
    }
  }
}

void dessinerPickerAccueil() {
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  tft.fillRect(0, 0, 240, 28, C_PANNEAU);
  tft.setTextSize(2);
  tft.setTextColor(C_BLANC, C_PANNEAU);
  tft.setCursor(30, 6);
  tft.print(F("ACCUEIL"));
  dessinerBadgeMemoire();
  for (byte i = homePickerFenetre; i < homePickerFenetre + PICKER_VISIBLES && i < PICKER_NB_LIGNES; i++)
    dessinerLignePickerAccueil(i);
}

void dessinerLigneSelectionPage(byte i) {
  int y = 42 + i * 21;
  bool sel = (i == pagePickerSelection);
  char np[14];
  lireTextePGM(NOMS_PAGES, i, np, sizeof(np));
  char ligne[24];
  snprintf(ligne, sizeof(ligne), "%d  %s", i + 1, np);
  ligneStandard(7, y, 226, 18, ligne, sel, sel);
}

void dessinerSelectionPagePrincipale() {
  appliquerTheme(themeActuel);
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_CHOIXP, 0, 0);
  for (byte i = 0; i < NB_PAGES; i++) dessinerLigneSelectionPage(i);
  tft.setTextColor(C_GRIS, C_NUIT);
  tft.setCursor(8, 222);
  tft.print(F("Tourner : choisir | Clic : valider"));
  tft.setCursor(8, 233);
  tft.print(F("Appui 3s : accueil"));
}
