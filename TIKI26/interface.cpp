#include "interface.h"
#include <EEPROM.h>
#include "capteurs.h"
#include "journal.h"

// Prototypes internes (definitions plus bas dans ce fichier)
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
void dessinerSyntheseAlarmes();
void dessinerFicheAlarme();
void dessinerMenuFond();
void dessinerCorpsMenu();
void dessinerBoutonPopupMemoire(byte k);
void assurerLigneVisibleAlarmes();
void dessinerLigneAlerte(byte code, int y);
void dessinerLigneFoncPicker(byte i);   // v72s : redessin incremental du selecteur
extern byte journalJourAffiche;         // v72t : jour affiche sur le journal de bord
uint16_t hashLigneAlerte(byte code);
byte alertesListe(byte* liste);
void majCompteurPageAlertes();
// v70 : ecran CALCUL DE MAREE (page INFOS A BORD)
void dessinerChampMaree(byte c);
void dessinerTableMaree();
void ajusterValeurMaree(byte c, int crans);
void effacerMareeDepuisMenu();
// v72 : mode ORDRE du picker accueil + rafraichissement des lignes fonctions
void rafraichirPickerFonctions();
void demarrerOrdre();
void clicOrdre();
// v72g : page ALERTES cliquable + ouverture directe d'une fiche d'alarme
void ouvrirFicheAlarme(byte fon);
extern byte alertesSelection;        // ligne choisie sur la page ALERTES
extern bool alertesChoix;            // v72m : mode choix actif (apres un clic)
extern byte journalDebutAlertes;     // 1re entree visible du journal
// v72f : navigateur de fonctions plein ecran
void construirePagesFonctions();
void ouvrirNavigateurFonctions();
void ouvrirFoncPicker();
void dessinerFoncPicker();
void ajusterFenetreFoncPicker();
void dessinerPageFonction(bool complet);

// ===========================================================================
//  SECTION THEMES
// ===========================================================================
struct Theme {
  uint16_t fond, panneau, ligne, texte, turq, menthe, orange, rose, bleu, select, selTxt;
};
const Theme THEMES[5] PROGMEM = {
  {0xFFFF, 0xE71C, 0xA534, 0x0000, 0x0260, 0x03C0, 0xC260, 0xA125, 0x435C, 0xFFE0, 0x0000},
  {0x0000, 0x1082, 0x3A6F, 0xFFFF, 0x8FE0, 0xBEDF, 0xFD60, 0xEA7B, 0x1DFF, 0x05FF, 0x0000},
  {0x0000, 0x2104, 0x8410, 0xFFFF, 0xFFFF, 0xBDF7, 0xFFFF, 0xBDF7, 0x630C, 0xFFFF, 0x0000},
  {0x0210, 0x2145, 0x5AEB, 0xFFFF, 0x07FF, 0x07E0, 0xFD20, 0xF81F, 0x2DFF, 0xFFE0, 0x0000},
  {0x380C, 0x6B4D, 0x9CF3, 0xFFFF, 0xFDCF, 0x8FE0, 0xFB60, 0xF9C4, 0xC9FF, 0x07E0, 0x0000}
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
// v72i : couleurs de lisibilite ADAPTEES au theme (voir appliquerTheme)
uint16_t C_GRIS, C_VERT_FIXE, C_BLEU_BARRE;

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
  // v72i : LISIBILITE — le gris des textes secondaires, le vert d'etat et le
  // bleu de barre suivent la LUMINANCE du fond : clairs sur fond sombre,
  // foncees sur fond clair (regle demandee pour tous les themes).
  int r = (C_NUIT >> 11) & 0x1F, g = (C_NUIT >> 5) & 0x3F, b = C_NUIT & 0x1F;
  bool fondClair = (r * 77 + g * 150 + b * 29) > 6000;
  if (fondClair) {
    C_GRIS       = 0x5286;   // Gris fonce : lisible sur fond clair
    C_VERT_FIXE  = 0x03E0;   // Vert fonce
    C_BLEU_BARRE = 0x435C;   // Bleu fonce
  } else {
    C_GRIS       = 0xBDF7;   // Gris clair : lisible sur fond sombre
    C_VERT_FIXE  = 0x07E0;   // Vert vif
    C_BLEU_BARRE = 0x1DFF;   // Bleu clair
  }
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
bool veilleEcran = false;        // v71 : veille 1 (ecran d'attente anime)
bool pageSpecialActive = false;
bool popupMemoire = false;
byte popupMemoireSelection = 0;
// v73b : UN SEUL ecran superpose actif a la fois (EM_PAGE = pages normales).
byte modeEcran = EM_PAGE;
bool foncSousNavigateur = false;   // EM_FONCPICKER ouvert par-dessus le navigateur
byte pagePickerSelection = 0, pickerSelection = 0;
byte journalReglagesSel = 0;
#define JOURNAL_REGLAGES_LIGNES 4
void dessinerLigneJournalReglages(byte k);   // utilises plus bas (prototypes)
static void validerJournalReglages();
byte mareeChamp = 0;                      // 0=h.ref 1=haut.ref 2=h.opp 3=haut.opp
bool mareeEdition = false;                // Edition de la case selectionnee
byte homePickerFenetre = 0;                // Fenetre du picker accueil (36 lignes)
// Picker "Affich. accueil" : 3 options + 32 fonctions + RETOUR, 15 visibles
const byte PICKER_NB_LIGNES = NB_FONCTIONS + 8;  // v72 : 5 options + 32 fonctions + 2 actions + retour
const byte PICKER_VISIBLES  = 15;
bool groupeVert = true;
bool pickerActiverMode = true;   // v72 : ligne "Activation" (ACTIVEE/DESACTIVEE)
byte ordreSel = 0;               // v72 : mode ORDRE en cours (0=non, 1=vert, 2=orange)
byte ordreCpt = 0;               // v72 : cases deja placees dans l'ordre

// v72f : NAVIGATEUR FONCTIONS PLEIN ECRAN (ligne PLEIN ECRAN du selecteur de
// pages). Une page par fonction des groupes principal + secondaire, toutes
// les donnees affichees en grand ; l'encodeur passe d'une page a l'autre.
// v73b : la page fonction plein ecran est le mode EM_FONCBROWSE, le
// selecteur dedie le mode EM_FONCPICKER (ouvert par-dessus : voir
// foncSousNavigateur). Son double-clic ramene au selecteur principal.
byte foncBrowseSel = 0;          // page fonction affichee
byte foncPickerSel = 0;          // selection dans le selecteur dedie
byte foncPickerFenetre = 0;      // fenetre de defilement du selecteur
byte foncPage[40];               // liste des fonctions (principal puis secondaire)
byte foncNbPages = 0;            // nombre de pages = fonctions des 2 groupes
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
const char TT_PAGEECRAN[] PROGMEM = "PAGE ECRAN";   // v72s : selecteur plein ecran
// v70 : sous-menu CALCUL DE MAREE de la page INFOS A BORD
const char TT_MAREE[]   PROGMEM = "MAREE";
const char P_MAREE[]    PROGMEM = "Calcul de maree";
const char P_MAREE_EFF[] PROGMEM = "Effacer la maree";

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
const char P_VEILLE1[] PROGMEM = "Ecran de veille";
const char P_VEILLEE[] PROGMEM = "Extinction ecran";   // v72d : cumul veille + ajout
const char P_LEDON[]   PROGMEM = "LED allumee";
const char P_LEDF[]    PROGMEM = "LED force";
const char P_COUPER[]  PROGMEM = "Couper ecran";
// v63 : libelles du sous-menu SON, ranges par geste puis par nature.
// Tonalite = centaines de Hz (affichee en kHz grace au diviseur NOMBRED).
// v67 : plus aucun reglage de duree (fixes dans interface.h). Deux reglages
// par geste : la TONALITE puis la FORCE (volume).
// v71 : labels du menu SON — un groupe par geste, dans l'ordre : duree (ms),
// tonalite (x100 Hz, affichee 0,5 a 4,0), volume (1-10). Tout tient sur une
// ligne sans defilement (20 caracteres maximum).
const char P_S_CD[]  PROGMEM = "Clic court duree ms";
const char P_S_CF[]  PROGMEM = "Clic court tonalite";
const char P_S_CV[]  PROGMEM = "Clic court volume";
const char P_S_AD[]  PROGMEM = "Alarme duree ms";
const char P_S_AQ[]  PROGMEM = "Alarme tonalite";
const char P_S_AV[]  PROGMEM = "Alarme volume";
const char P_SONC[]  PROGMEM = "Clic sonore sur action";
const char P_REGL_E[]  PROGMEM = "Ecran";
const char P_REGL_S[]  PROGMEM = "Son";
const char P_REGL_H[]  PROGMEM = "Horloge";
const char P_REGL_B[]  PROGMEM = "Bouton";
const char P_REGL_R[]  PROGMEM = "Reset";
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
const char P_FONCT[]   PROGMEM = "Liste fonction";  // v72 : fusionne affichage accueil + activation

const char* const NOM_MODE[]            PROGMEM = {T_BASIC, T_MEM1, T_MEM2};
const char* const NOM_POMPE[]           PROGMEM = {T_AUTO, T_OFF, T_ON};
const char* const NOM_FEUX[]            PROGMEM = {T_OFF, T_VOILE, T_MOTEUR, T_MOUILL};
const char* const NOM_ECL[]             PROGMEM = {T_OFF, T_ROUGE, T_VERT};
// v71 : timer 1 — ecran de veille (30 s..5 min) AVANT l'extinction totale
const char* const NOM_VEILLE1[]         PROGMEM = {T_30S, T_1MIN, T_2MIN, T_5MIN};
// v72d : timer 2 — extinction TOTALE, EN PLUS du timer 1 (n'affiche que
// le TEMPS RAJOUTE : "+10s" signifie ecran coupe 10 s apres l'ecran de veille)
const char T_P10S[]     PROGMEM = "+10s";
const char T_P30S[]     PROGMEM = "+30s";
const char T_P1MIN[]    PROGMEM = "+1min";
const char T_P2MIN[]    PROGMEM = "+2min";
const char* const NOM_VEILLE[]          PROGMEM = {T_P10S, T_P30S, T_P1MIN, T_P2MIN};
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
  CHOIX(P_VEILLE1,  basic.veille1, NOM_VEILLE1),
  CHOIX(P_VEILLEE,  basic.veille,  NOM_VEILLE),
  BASCULE(P_LEDON, basic.ledOn),
  NOMBRE(P_LEDF,   basic.ledForce, 1, 10, 1),
  ACTION(P_COUPER, couperEcran)
);
// v63 : SON = tout ce qui s'entend, range par geste (clic court, double-clic,
// alarme). v72u : le double-clic et le clic long jouent le MEME petit clic
// (x2 et x4) : ils se reglent avec le clic simple. Volumes mini 1.
// Tous ces reglages vivent dans le profil : compatibles MEM 1/2, sauvegarde
// differee automatique (marquerDirty est appele par le moteur de menus).
MENU(mSon, TT_SON,
  NOMBRE (P_S_CD, basic.clicMs,      1, 60, 5),
  NOMBRED(P_S_CF, basic.clicFreq,    5, 40, 1, 10),
  NOMBRE (P_S_CV, basic.volumeClic,  1, 10, 1),
  NOMBRE (P_S_AD, basic.alrmDuree,  50, 120, 5),
  NOMBRED(P_S_AQ, basic.alrmFreq,    5, 40, 1, 10),
  NOMBRE (P_S_AV, basic.volumeAlarme, 1, 10, 1),
  BASCULE(P_SONC, basic.sonClic)
);
// NOUVEAU v61 : durees reglables du bouton et du clic sonore. Les valeurs
// vivent dans le profil : on vise basic (adresse statique, obligatoire en
// PROGMEM) et valeurItem() rebascule tout seul vers MEM 1/2 a l'affichage.
// v62/v63 : BOUTON = les durees de comportement des gestes (le SON a son
// propre sous-menu). Valeurs x0,1 s stockees, AFFICHEES en secondes (divi).
const char TT_BOUTON[] PROGMEM = "BOUTON";
const char P_B_DC[]    PROGMEM = "Fenetre double-clic (sec)";
const char P_TLONG[]   PROGMEM = "Clic long : retour accueil (sec)";
MENU(mBouton, TT_BOUTON,
  NOMBRED(P_B_DC, basic.dblFenetre, 10, 60, 1, 30),
  NOMBRED(P_TLONG, basic.tresLong, 10, 30, 1, 10)
);
// v63 : sous-menu RESET de la page Reglages (3 remises a zero).
const char TT_RESET[]  PROGMEM = "RESET";
const char P_RST1[]    PROGMEM = "Reset memoire 1";
const char P_RST2[]    PROGMEM = "Reset memoire 2";
const char P_RSTJ[]    PROGMEM = "Vider journal alarmes";
MENU(mReset, TT_RESET,
  ACTION(P_RST1, demanderReset1),
  ACTION(P_RST2, demanderReset2),
  ACTION(P_RSTJ, demanderResetJournal)
);
MENU(mReglages, TT_REGL,
  SOUS(P_REGL_E, mEcran), SOUS(P_REGL_S, mSon), SOUS(P_REGL_H, mHorloge),
  SOUS(P_REGL_B, mBouton), SOUS(P_REGL_R, mReset),
  ACTION(P_FONCT, ouvrirConfigurationAccueil),
  ACTION(P_THEME, changerTheme)
);

// v70 : la page INFOS A BORD devient un vrai menu (APPLICATIONS). Chaque
// entree ouvre un ecran dedie. Le calcul de maree (douziemes) est le premier.
MENU(mInfos, TT_INFOS,
  ACTION(P_MAREE, ouvrirMaree),
  ACTION(P_MAREE_EFF, effacerMareeDepuisMenu)
);

// v62 : CORRECTION MAJEURE — le tableau etait encore dans l'ANCIEN ordre des
// pages (decale d'un cran depuis v61) : PAGE_REGLAGES tombait sur 0 (menu
// NULL -> texte "chinois", sous-menus morts) et PAGE_MODE affichait le menu
// INSTRUMENTS. L'ordre suit desormais exactement l'enum PAGE_xxx.
// v70 : PAGE_INFOS pointe vers mInfos (menu APPLICATIONS).
const Menu* const PAGES[] PROGMEM = { 0, 0, 0, &mMode, &mInstr, &mInfos, 0, &mReglages };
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
  veilleEcran = false;            // v71 : ferme aussi l'ecran d'attente
  edition = false;
  confirmation = CONF_NONE;
  popupMemoire = false;
  pendingAction = PENDING_AUCUN;
  profondeur = 0;
  for (byte k = 0; k < 5; k++) debutFenetre[k] = 0;   // Fenetres remises en haut
  modeEcran = EM_PAGE;            // v73b : ferme TOUS les ecrans superposes
  foncSousNavigateur = false;
  homePickerFenetre = 0;
  journalReglagesSel = 0;
  foncPickerSel = 0;
  foncPickerFenetre = 0;
  alertesChoix = false;           // v72m : quitte le mode choix de la page ALERTES
  pageSpecialActive = false;
  mareeEdition = false;
  alarmeMenuOuvert = false;
  editionAlarme = false;
  seuilAlarmeEnEdition = false;
  delaiEnEdition = false;
  alarmeInstrumentSelection = 0;
  alarmeChampSelection = 0;
  premiereLigneAlarmes = 0;
}

// v62 : preparerVeille() SUPPRIME. La mise en veille ne fait plus qu'une
// chose : eteindre le retroeclairage (ecranNoir = true, dans le .ino).
// Aucune navigation, aucun dessin, rien ne se fige en arriere-plan.

void couperEcran() { veilleDemandee = true; }
void demanderReset1() { confirmation = CONF_RESET1; confirmSelection = 0; }
void demanderReset2() { confirmation = CONF_RESET2; confirmSelection = 0; }
void demanderResetJournal() { confirmation = CONF_RESET_J; confirmSelection = 0; }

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
  modeEcran = EM_HOMEPICKER;
  pickerSelection = 0;
  homePickerFenetre = 0;
  groupeVert = true;
  pickerActiverMode = true;      // v72 : on entre en mode activation
  ordreSel = 0;                  // v72 : pas d'ordre en cours
  ordreCpt = 0;
}

// ---------------------------------------------------------------------------
//  v72 : MODE ORDRE du picker accueil. Depuis la ligne "Ordre" (apres avoir
//  choisi Principale ou Secondaire), un clic enferme la selection dans les
//  cases ACTIVES du groupe vise : l'encodeur ne circule qu'entre elles et
//  chaque clic attribue le numero suivant (1, 2, 3, 4). Au dernier clic,
//  l'ordre est sauvegarde et on revient un cran en arriere automatiquement.
// ---------------------------------------------------------------------------
static void assurerFenetrePicker() {
  if (pickerSelection < homePickerFenetre) homePickerFenetre = pickerSelection;
  else if (pickerSelection > homePickerFenetre + PICKER_VISIBLES - 1)
    homePickerFenetre = pickerSelection - (PICKER_VISIBLES - 1);
}

void rafraichirPickerFonctions() {
  for (byte k = 5; k <= PICKER_NB_LIGNES - 3; k++) dessinerLignePickerAccueil(k);
}

void demarrerOrdre() {
  uint32_t masque = (groupeVert ? masqueAccueil[modeActuel] : masqueAccueil2[modeActuel])
                    & courant->masqueFonctions;
  // v72e : il faut au moins 2 fonctions selectionnees dans LE GROUPE VISE
  // (vert ou orange) pour lancer le reglage de l'ordre.
  if (compterBits32(masque) < 2) return;
  ordreSel = groupeVert ? 1 : 2;
  ordreCpt = 0;
  for (byte i = 0; i < NB_FONCTIONS; i++)        // selection = 1re case du groupe
    if (masque & (1UL << i)) { pickerSelection = i + 5; break; }
  assurerFenetrePicker();
  dessinerPickerAccueil();
}

void clicOrdre() {
  byte ins = pickerSelection - 5;
  uint32_t masque = (ordreSel == 1 ? masqueAccueil[modeActuel] : masqueAccueil2[modeActuel])
                    & courant->masqueFonctions;
  if (!(masque & (1UL << ins))) return;
  uint8_t* ordre = (ordreSel == 1) ? ordreAccueil[modeActuel] : ordreAccueil2[modeActuel];
  byte maxSlot = (ordreSel == 1) ? 4 : 8;        // v72e : orange = 8 rangs
  for (byte k = 0; k < ordreCpt; k++)            // deja placee ? on ignore
    if (ordre[k] == ins) return;
  ordre[ordreCpt++] = ins;                       // le clic attribue le numero suivant
  byte nb = min(compterBits32(masque), maxSlot);
  sauverOrdreAccueil(ordreSel == 1);
  chargerInstrumentsAccueil();
  forceAccueil = true;

  // v72e : AVANCE AUTO du curseur vers la prochaine case libre (le curseur
  // "fait un pas" tout seul : on peut donc enchainer les clics 1,2,3...).
  // Et quand il ne reste qu'UNE case libre : l'avant-dernier clic la place
  // aussi (le dernier rang est connu) et la boucle se termine.
  byte restants = 0;                             // cases du groupe pas encore numérotées
  for (byte i = 0; i < NB_FONCTIONS; i++)
    if (masque & (1UL << i)) {
      bool placee = false;
      for (byte k = 0; k < ordreCpt; k++) if (ordre[k] == i) placee = true;
      if (!placee && restants < 255) restants++;
    }
  if (ordreCpt >= nb) restants = 0;              // boucle complete
  if (restants == 1 && ordreCpt < nb) {          // avant-derniere -> derniere auto
    for (byte i = 0; i < NB_FONCTIONS; i++)
      if (masque & (1UL << i)) {
        bool placee = false;
        for (byte k = 0; k < ordreCpt; k++) if (ordre[k] == i) placee = true;
        if (!placee) { ordre[ordreCpt++] = i; break; }
      }
    sauverOrdreAccueil(ordreSel == 1);
    chargerInstrumentsAccueil();
    forceAccueil = true;
  }

  if (ordreCpt >= nb) {                          // derniere case : ordre termine
    for (byte k = nb; k < maxSlot; k++) ordre[k] = 255;  // purge des anciens rangs
    sauverOrdreAccueil(ordreSel == 1);           // ENREGISTRE l'ordre
    chargerInstrumentsAccueil();
    forceAccueil = true;
    ordreSel = 0;                                // fin de la fonction ORDRE...
    ordreCpt = 0;
    pickerSelection = 2;                         // ...retour sur la ligne Ordre
    assurerFenetrePicker();
    dessinerPickerAccueil();                     // ...mais on RESTE dans la liste
  } else {
    byte suivant = pickerSelection;              // prochaine case libre (pas auto)
    for (byte step = 1; step <= NB_FONCTIONS; step++) {
      byte cand = 5 + ((ins + step) % NB_FONCTIONS);
      if (!(masque & (1UL << (cand - 5)))) continue;
      bool placee = false;
      for (byte k = 0; k < ordreCpt; k++) if (ordre[k] == (byte)(cand - 5)) placee = true;
      if (!placee) { suivant = cand; break; }
    }
    byte ancienne = pickerSelection;
    pickerSelection = suivant;
    assurerFenetrePicker();
    dessinerLignePickerAccueil(ancienne);        // le numero reste affiche
    dessinerLignePickerAccueil(pickerSelection); // le curseur a avance
  }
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

// v72 : remplit un groupe de 4 cellules en respectant l'ORDRE memorise.
// Les entrees d'ordre invalides (fonction retiree du groupe ou desactivee)
// sont ignorees ; les cases restantes suivent l'ordre des indices.
// v72e : nbRangs = 4 (ordreAccueil, vert) ou 8 (ordreAccueil2, orange).
static void remplirGroupeOrdonne(int8_t* dest, uint32_t masque, const uint8_t* ordre, byte nbRangs) {
  masque &= courant->masqueFonctions;
  uint32_t deja = 0;
  byte n = 0;
  for (byte i = 0; i < 4; i++) dest[i] = -1;
  for (byte i = 0; i < nbRangs && n < 4; i++) {    // 1) l'ordre memorise
    byte ins = ordre[i];
    if (ins >= NB_FONCTIONS) continue;
    if (!(masque & (1UL << ins)) || (deja & (1UL << ins))) continue;
    dest[n++] = (int8_t)ins; deja |= (1UL << ins);
  }
  for (byte i = 0; i < NB_FONCTIONS && n < 4; i++) // 2) le reste, par indice
    if ((masque & (1UL << i)) && !(deja & (1UL << i))) { dest[n++] = (int8_t)i; deja |= (1UL << i); }
}

// v61 : l'accueil respecte la liste de fonctions — seules les fonctions
// actives (masqueFonctions du profil) peuvent s'afficher sur la page
// principale, y compris les 20 capteurs NMEA 2000.
void chargerInstrumentsAccueil() {
  remplirGroupeOrdonne(instrumentsAccueil,  masqueAccueil[modeActuel],  ordreAccueil[modeActuel], 4);
  remplirGroupeOrdonne(instrumentsAccueil2, masqueAccueil2[modeActuel], ordreAccueil2[modeActuel], 8);
}

// ---- Le grand routeur des clics ----

// v63 : APERCU SONORE. Pendant qu'on regle un parametre du son (duree,
// tonalite, volume), on rejoue immediatement le GESTE correspondant avec les
// valeurs en cours : on entend le resultat sans attendre le vrai declencheur.
// v67 : les durees etant fixes, l'apercu ne joue que tonalite + force du
// reglage modifie. v72u : le clic (aussi rejoue x2/x4 pour le double et le
// long) et l'alarme suivent la memoire (clicMs, alrmDuree).
void apercuSon(int8_t* val) {
  if (val == &courant->clicMs || val == &courant->clicFreq || val == &courant->volumeClic)
    bipMultiple(1);        // v72u : apercu du petit clic unique
  else if (val == &courant->alrmFreq || val == &courant->volumeAlarme)
    bip(courant->alrmDuree, courant->volumeAlarme, courant->alrmFreq * 100);
}

void actionClic() {
  if (confirmation != CONF_NONE) {
    if (confirmSelection == 1) {
      if (confirmation == CONF_RESET1) resetCustom(0);
      if (confirmation == CONF_RESET2) resetCustom(1);
      if (confirmation == CONF_RESET_J) { journalAlarmesVider(); journalPositifVider(); }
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

  // v72m : SELECTEUR DEDIE. Clic -> la page fonction choisie.
  if (modeEcran == EM_FONCPICKER) {
    // v73b : retour a la couche dessous — la page fonction si le selecteur
    // avait ete ouvert sur le navigateur, sinon la page d'ou il vient.
    modeEcran = foncSousNavigateur ? EM_FONCBROWSE : EM_PAGE;
    foncSousNavigateur = false;
    foncBrowseSel = (foncPickerSel < foncNbPages) ? foncPickerSel : 0;
    dessinerMenu();
    return;
  }

  // v72f : NAVIGATEUR. Clic sur une page fonction -> retour a l'ACCUEIL
  // (le double-clic, lui, ouvre le selecteur dedie).
  if (modeEcran == EM_FONCBROWSE) {
    modeEcran = EM_PAGE;
    page = PAGE_ACCUEIL;                    // 1re page du menu principal
    dessinerMenu();
    return;
  }

  if (modeEcran == EM_MAREE) {                          // v70 : ecran CALCUL DE MAREE
    if (mareeEdition) {
      mareeEdition = false;                   // Valide la case -> EEPROM (tournant)
      sauverMaree();
      dessinerChampMaree(mareeChamp);
    } else {
      mareeEdition = true;                    // Passe en edition de la case
      dessinerChampMaree(mareeChamp);
    }
    return;
  }

  // v72u : SOUS-MENU DU JOURNAL DE BORD (provisoire).
  if (modeEcran == EM_JOURNAL_REGLAGES) {
    validerJournalReglages();
    return;
  }

  if (modeEcran == EM_PAGEPICKER) {
    if (pagePickerSelection >= NB_PAGES) {    // v72m : ligne PLEIN ECRAN
      ouvrirNavigateurFonctions();            // construit la liste des pages
      ouvrirFoncPicker();                     // -> selecteur dedie (SUR lui)
      dessinerMenu();
      return;
    }
    page = pagePickerSelection;
    modeEcran = EM_PAGE;
    pageSpecialActive = false;
    alarmeMenuOuvert = false;
    editionAlarme = false;
    seuilAlarmeEnEdition = false;
    delaiEnEdition = false;
    alarmeInstrumentSelection = 0;
    alarmeChampSelection = 0;
    premiereLigneAlarmes = 0;
    // v70 : depuis le SELECTEUR DE PAGES uniquement, MODE / INSTRUMENTS /
    // REGLAGES ouvrent leur sous-menu DIRECTEMENT (un clic de moins). Sur la
    // page principale, la rotation ne declenche toujours aucune entree.
    const Menu* cible = (const Menu*)pgm_read_word(&PAGES[page]);
    if (cible && (page == PAGE_MODE || page == PAGE_INSTR || page == PAGE_REGLAGES)) {
      pile[0] = cible;
      idx[0] = 0;
      profondeur = 1;
      debutFenetre[0] = 0;
    } else {
      // v65 : on arrive TOUJOURS au HAUT de la page (titre surligne, rotation =
      // changer de page). Le menu ne s'ouvre qu'au clic simple.
      profondeur = 0;
      debutFenetre[0] = 0;
    }
    edition = false;
    dessinerMenu();
    return;
  }

  if (modeEcran == EM_HOMEPICKER) {
    // v72 : lignes 0-4 = options, 5..36 = 32 fonctions, 37 = TOUT ACTIVER,
    // 38 = TOUT DESACTIVER, 39 = RETOUR.
    if (ordreSel) { clicOrdre(); return; }         // v72 : mode ORDRE en cours
    if (pickerSelection == 0) { defileActif = !defileActif; sauverRotation(); dessinerLignePickerAccueil(0); return; }
    if (pickerSelection == 1) { periodeGrappe = (periodeGrappe + 1) % 3; sauverRotation(); dessinerLignePickerAccueil(1); return; }
    if (pickerSelection == 2) { demarrerOrdre(); return; }      // v72e : Ordre en 3e ligne
    if (pickerSelection == 3) { groupeVert = !groupeVert; dessinerLignePickerAccueil(3); return; }
    if (pickerSelection == 4) { pickerActiverMode = !pickerActiverMode; dessinerLignePickerAccueil(4); return; }
    if (pickerSelection == PICKER_NB_LIGNES - 1) { modeEcran = EM_PAGE; ordreSel = 0; dessinerMenu(); return; }
    if (pickerSelection == PICKER_NB_LIGNES - 3) { // TOUT ACTIVER
      courant->masqueFonctions = 0xFFFFFFFFUL;
      marquerDirty();
      rafraichirPickerFonctions();
      return;
    }
    if (pickerSelection == PICKER_NB_LIGNES - 2) { // TOUT DESACTIVER
      courant->masqueFonctions = 0;
      masqueAccueil[modeActuel] = 0;
      masqueAccueil2[modeActuel] = 0;
      sauverMasqueAccueil();
      marquerDirty();
      rafraichirPickerFonctions();
      return;
    }
    byte ins = pickerSelection - 5;
    if (pickerActiverMode) {
      // Mode ACTIVEE : la fonction est activee puis bascule dans/hors du
      // groupe vise (vert si "Principale", orange si "Secondaire", 4 max).
      if (!(courant->masqueFonctions & (1UL << ins))) {
        courant->masqueFonctions |= (1UL << ins);
        marquerDirty();
      }
      uint32_t &mVise  = groupeVert ? masqueAccueil[modeActuel]  : masqueAccueil2[modeActuel];
      uint32_t &mAutre = groupeVert ? masqueAccueil2[modeActuel] : masqueAccueil[modeActuel];
      byte capacite = groupeVert ? 4 : 8;         // v72e : 8 selections en orange
      if (mVise & (1UL << ins)) {
        mVise &= ~(1UL << ins);
      } else {
        mAutre &= ~(1UL << ins);
        if (compterBits32(mVise) < capacite) mVise |= (1UL << ins);
      }
      sauverMasqueAccueil();
      sauverRotation();
    } else {
      // Mode DESACTIVEE : la fonction est desactivee et retiree des 2 groupes
      courant->masqueFonctions &= ~(1UL << ins);
      masqueAccueil[modeActuel]  &= ~(1UL << ins);
      masqueAccueil2[modeActuel] &= ~(1UL << ins);
      sauverMasqueAccueil();
      sauverRotation();
      marquerDirty();
    }
    chargerInstrumentsAccueil();
    forceAccueil = true;
    for (byte k = 5; k <= PICKER_NB_LIGNES - 3; k++) dessinerLignePickerAccueil(k);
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
      if (modeActuel == 0 && alarmeChampSelection <= 2) {   // v72p : POSITIF (champ 3) desormais accessible en Basic
        pendingAction = PENDING_RECLIC;
        ouvrirPopupMemoire(0);
        dessinerMenu();
        return;
      }
      if (alarmeChampSelection == 0) {
        courant->alarmesMasque ^= (1UL << iFiche);
        marquerDirty();
        alarmeInstrumentSelection = ligneDeFonctionAlarme(iFiche);   // v72q : ligne reclassee
        dessinerChampAlarme(0);
      } else if (alarmeChampSelection == 1) {
        courant->seuilBasMasque ^= (1UL << iFiche);
        marquerDirty();
        dessinerChampAlarme(1);
      } else if (alarmeChampSelection == 2) {
        seuilAlarmeEnEdition = !seuilAlarmeEnEdition;
        dessinerAideFicheAlarme();
      } else if (alarmeChampSelection == 3) {               // v72h : bascule POSITIF
        courant->seuilPosMasque ^= (1UL << iFiche);
        marquerDirty();
        alarmeInstrumentSelection = ligneDeFonctionAlarme(iFiche);   // v72q : ligne reclassee
        dessinerChampAlarme(3);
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
      modeEcran = EM_PAGEPICKER;
      pagePickerSelection = 0;
      dessinerSelectionPagePrincipale();
      return;
    }
    if (page == PAGE_JOURNAL) {
      // v72u : le clic ouvre le SOUS-MENU (provisoire) du journal de bord ;
      // la navigation dans les jours s'y trouve (JOUR PRECEDENT/SUIVANT).
      modeEcran = EM_JOURNAL_REGLAGES;
      journalReglagesSel = 0;
      dessinerJournalReglages();
      return;
    }
    if (page == PAGE_ALERTES) {
      // v72m : le 1er clic active le mode CHOIX (l'encodeur passe alors du
      // defilement des pages au choix des lignes) ; le clic suivant ouvre
      // les REGLAGES de la fonction choisie. Les cales n'ont aucun reglage.
      if (!alertesChoix) {
        byte l[33];
        if (alertesListe(l) + min(journalAlarmesNombre(), (byte)4)) {
          alertesChoix = true;
          alertesSelection = 0;
          majPageAlertes();
        }
        return;
      }
      byte liste[33];
      byte nbA = alertesListe(liste);
      byte nbj = journalAlarmesNombre();
      byte jvis = min(nbj, (byte)4);
      if (alertesSelection < nbA) {
        byte sel = liste[alertesSelection];
        if (sel != 255) ouvrirFicheAlarme(sel);
        return;
      }
      if (alertesSelection < nbA + jvis) {
        byte k = alertesSelection - nbA;
        byte idx = (journalDebutAlertes + k) % nbj;
        const EntreeJournal& e = journalAlarmesEntree(idx);
        if (e.fon >= 0 && e.fon < (int)NB_FONCTIONS) ouvrirFicheAlarme((byte)e.fon);
      }
      return;
    }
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
    else if (it.type == T_NOMBRE || it.type == T_CHOIX) {
      edition = true;
      apercuSon(valeurItem(it));   // v63 : ecoute du geste des l'entree en edition
      dessinerLigne(l);
    }
    else if (it.type == T_ACTION) {
      if (it.action == changerTheme) { edition = true; dessinerLigne(l); }
      else {
        it.action();
        if (modeEcran == EM_HOMEPICKER) dessinerPickerAccueil();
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

  // v72u : sous-menu du journal — l'encodeur y deplace la selection.
  if (modeEcran == EM_JOURNAL_REGLAGES) {
    byte ancienne = journalReglagesSel;
    journalReglagesSel =
        (byte)((journalReglagesSel + crans % JOURNAL_REGLAGES_LIGNES + JOURNAL_REGLAGES_LIGNES)
               % JOURNAL_REGLAGES_LIGNES);
    if (ancienne != journalReglagesSel) {
      dessinerLigneJournalReglages(ancienne);
      dessinerLigneJournalReglages(journalReglagesSel);
    }
    return;
  }

  if (modeEcran == EM_PAGEPICKER) {
    byte ancienne = pagePickerSelection;
    pagePickerSelection = ((pagePickerSelection + crans) % (NB_PAGES + 1) + NB_PAGES + 1) % (NB_PAGES + 1);
    if (ancienne != pagePickerSelection) {
      dessinerLigneSelectionPage(ancienne);
      dessinerLigneSelectionPage(pagePickerSelection);
    }
    return;
  }

  // v72m : selecteur dedie — l'encodeur y fait defiler les pages fonction
  if (modeEcran == EM_FONCPICKER) {
    if (foncNbPages) {
      byte ancienne = foncPickerSel;
      foncPickerSel = ((foncPickerSel + crans) % foncNbPages + foncNbPages) % foncNbPages;
      if (ancienne != foncPickerSel) {
        byte ancienneFenetre = foncPickerFenetre;
        ajusterFenetreFoncPicker();
        if (foncPickerFenetre != ancienneFenetre) {
          dessinerFoncPicker();              // fenetre deplacee : pleine page
        } else {
          // v72s : seulement les 2 lignes changees — plus de scintillement
          dessinerLigneFoncPicker(ancienne);
          dessinerLigneFoncPicker(foncPickerSel);
        }
      }
    }
    return;
  }

  // v72f : navigateur de fonctions
  if (modeEcran == EM_FONCBROWSE) {
    if (foncNbPages) {
      byte ancienne = foncBrowseSel;
      foncBrowseSel = ((foncBrowseSel + crans) % foncNbPages + foncNbPages) % foncNbPages;
      if (ancienne != foncBrowseSel) dessinerPageFonction(true);
    }
    return;
  }

  if (modeEcran == EM_MAREE) {                          // v70 : ecran CALCUL DE MAREE
    if (mareeEdition) {
      ajusterValeurMaree(mareeChamp, crans);  // Regle la valeur case par case
      dessinerChampMaree(mareeChamp);
      dessinerTableMaree();                   // Le tableau suit en direct
    } else {
      byte ancienne = mareeChamp;
      mareeChamp = (byte)((mareeChamp + crans + 4) % 4);
      if (ancienne != mareeChamp) {
        dessinerChampMaree(ancienne);
        dessinerChampMaree(mareeChamp);
      }
    }
    return;
  }

  if (modeEcran == EM_HOMEPICKER) {
    // v72 : MODE ORDRE — l'encodeur ne circule qu'entre les cases ACTIVES
    // du groupe vise (vert ou orange).
    if (ordreSel) {
      uint32_t masque = (ordreSel == 1 ? masqueAccueil[modeActuel] : masqueAccueil2[modeActuel])
                        & courant->masqueFonctions;
      const uint8_t* ordre = (ordreSel == 1) ? ordreAccueil[modeActuel] : ordreAccueil2[modeActuel];
      byte ancienne = pickerSelection;
      // v72d : la boucle SAUTE les cases deja numerotees (1, 2, 3...) —
      // elle ne s'arrete que sur une case encore libre (ou apres un tour
      // complet, cas impossible : il reste toujours au moins une case).
      while (true) {
        pickerSelection += (crans > 0) ? 1 : -1;
        if (pickerSelection < 5) pickerSelection = PICKER_NB_LIGNES - 4;
        if (pickerSelection > PICKER_NB_LIGNES - 4) pickerSelection = 5;
        bool libre = (masque & (1UL << (pickerSelection - 5))) != 0;
        for (byte k = 0; k < ordreCpt && libre; k++)
          if (ordre[k] == (byte)(pickerSelection - 5)) libre = false;
        if (libre || pickerSelection == ancienne) break;
      }
      if (ancienne == pickerSelection) return;
      assurerFenetrePicker();
      for (byte i = homePickerFenetre; i < homePickerFenetre + PICKER_VISIBLES && i < PICKER_NB_LIGNES; i++)
        dessinerLignePickerAccueil(i);
      return;
    }
    // 40 lignes : la fenetre de 15 suit la selection (comme les autres listes)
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
        alarmeChampSelection = (alarmeChampSelection + crans + 5) % 5;   // v72h : 5 champs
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

  // v72m : page ALERTES — la rotation ne fait defiler les lignes qu'APRES
  // un clic (mode choix). Sinon elle retombe sur le defilement des pages
  // (bloc plus bas) et ne bloque plus le 1er etage des menus.
  if (!profondeur && page == PAGE_ALERTES && alertesChoix) {
    byte liste[33];
    byte nbA = alertesListe(liste);
    byte total = nbA + min(journalAlarmesNombre(), (byte)4);
    if (total) {
      byte ancienne = alertesSelection;
      alertesSelection = (byte)(((int)alertesSelection + crans) % (int)total + (int)total) % (int)total;
      if (ancienne != alertesSelection) majPageAlertes();
      return;
    }
  }

  if (!profondeur) {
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
    alertesSelection = 0;               // v72g : selection remise a zero
    alertesChoix = false;               // v72m : mode choix quitte aussi
    profondeur = 0;
    edition = false;
    pageSpecialActive = false;
    // v65 : PLUS d'auto-entree dans le menu d'une page. Depuis le HAUT d'une
    // page, la rotation fait TOUJOURS defiler les 8 pages (le titre surligne
    // l'indique). Un clic simple entre dans le menu, ligne 0 selectionnee.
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
    apercuSon(val);              // v63 : chaque tour d'encodeur rejoue le son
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

// v62 : feedback de reception encodeur/clic sur le badge de page. Le badge
// passe en VIOLET (fond inverse du vert habituel) pendant 400 ms.
unsigned long tFlashBadge = 0;
void flashBadge() { tFlashBadge = millis(); }
static bool badgeEnFlash() { return (millis() - tFlashBadge) < 400; }

void dessinerBadgeMemoire() {
  tft.setFont(NULL);
  const uint16_t vertPages = 0x3666;
  const uint16_t violet  = 0x781F;
  // v64 : les 3 carrés d'indication font TOUS 26x26, alignés sur la barre
  // (0..32) avec 3 px de marge : badge page a gauche, carré alarme puis
  // badge mémoire a droite.
  // v67 : dans le SELECTEUR DE PAGES, le badge page devient un PETIT BATEAU.
  uint16_t fondPage;
  if (boutonPresse)  fondPage = ((millis() / 150) % 2) ? violet : 0x0000;
  else               fondPage = badgeEnFlash() ? violet : vertPages;
  tft.fillRect(3, 3, 26, 26, fondPage);
  tft.drawRect(3, 3, 26, 26, 0xD6BF);
  if (modeEcran == EM_PAGEPICKER) {
    tft.fillTriangle(6, 21, 26, 21, 16, 27, 0xFFFF);     // coque
    tft.fillRect(15, 6, 2, 12, 0xFFFF);                  // mat
    tft.fillTriangle(17, 7, 17, 16, 25, 16, C_JAUNE);    // voile
  } else {
    tft.setTextSize(2);
    tft.setTextColor(0xFFFF, fondPage);
    tft.setCursor(10, 8);
    tft.print(page + 1);
  }
  dessinerCarresDroite();              // v72m : les 2 carres de droite partages
}

// v72p : le carre ALARME affiche TOUS les etats en couches superposees,
// chacun a SA place (jamais deux au meme endroit) :
//  - Activee, aucune alerte        : A noir sur fond VERT.
//  - Desactivee                    : CROIX rouge, fond panneau, bordure rouge.
//  - Alerte en cours, activee      : triangle rouge en bas a DROITE ;
//    barre diagonale noire par-dessus si le son est coupe (mute).
//  - Alerte en cours, DESACTIVEE   : le triangle passe en HAUT a GAUCHE
//    (il ne remplace plus la croix : croix ET triangle restent visibles).
//  - Seuil positif atteint         : mini-carre BLEU (1/4) en bas a droite,
//    dans TOUS les cas, meme pendant une alerte ou alarme desactivee.
void dessinerTriangleAlerte() {
  bool actives = courant->alarmesActives;
  bool alerte = alerteQuelconque();
  bool mute  = actives && alerte && silenceAlarmeJusquaNouvelle;
  if (actives && alerte) {
    // Alerte en cours (activee) : fond sombre, triangle rouge a droite
    tft.fillRect(184, 5, 22, 22, C_PANNEAU);
    tft.drawRect(184, 5, 22, 22, C_ROUGE);
    tft.fillTriangle(203, 13, 194, 24, 203, 24, C_ROUGE);
    if (mute) {                    // barre diagonale = son coupe
      tft.drawLine(193, 23, 204, 12, 0x0000);
      tft.drawLine(194, 24, 204, 13, 0x0000);
    }
  } else if (actives) {
    tft.fillRect(184, 5, 22, 22, C_VERT);
    tft.drawRect(184, 5, 22, 22, 0xD6BF);
    tft.setTextSize(2);
    tft.setTextColor(0x0000, C_VERT);
    tft.setCursor(191, 10);
    tft.print('A');
  } else {
    // Desactivee : croix rouge, ET si un seuil est depasse le triangle
    // passe en haut a gauche (les 2 etats se superposent, v72p).
    tft.fillRect(184, 5, 22, 22, C_PANNEAU);
    tft.drawRect(184, 5, 22, 22, C_ROUGE);
    for (int i = 0; i < 13; i++) {
      tft.drawPixel(189 + i, 9 + i, C_ROUGE);
      tft.drawPixel(201 - i, 9 + i, C_ROUGE);
    }
    if (alerte) tft.fillTriangle(185, 15, 193, 15, 185, 7, C_ROUGE);
  }
  if (causePositif()) {            // mini-carre BLEU (1/4 du carre), toujours
    tft.fillRect(195, 16, 11, 11, C_BLEU);
    tft.drawRect(195, 16, 11, 11, 0xFFFF);
  }
}

// v72m : les 2 carres d'indication de DROITE (alarme + memoire), reduits a
// 22x22 pour laisser la place a la popup d'alarme. Partages par le bandeau,
// la popup d'alarme et la page PLEIN ECRAN.
void dessinerCarresDroite() {
  const uint16_t violet = 0x781F;
  dessinerTriangleAlerte();
  tft.fillRect(214, 5, 22, 22, violet);
  tft.drawRect(214, 5, 22, 22, 0xD6BF);
  tft.setTextSize(2);
  tft.setTextColor(0xFFFF, violet);
  tft.setCursor(220, 10);
  tft.print(modeActuel == 0 ? 'B' : (modeActuel == 1 ? '1' : '2'));
}

void dessinerBandeau(const char* titre, void (*icone)(int, int, uint16_t), uint16_t coulIcone) {
  // v64 : barre unifiee, identique sur TOUTES les pages (accueil compris).
  // Reduite a 32 px + ligne d'accent : les 3 carres de 26x26 viennent
  // s'y encarter avec 3 px de marge en haut, a gauche et a droite.
  tft.fillRect(0, 0, 240, 32, C_PANNEAU);
  tft.fillRect(0, 32, 240, 2, C_TURQ);
  if (icone) icone(33, 3, coulIcone);
  dessinerBadgeMemoire();
  dessinerTitreBandeau(titre);
}

// Titre du bandeau en taille 1 (PLUS de scrolling : les noms tiennent tous).
// Au-dessus, l'heure en tout petit. Quand on est "tout en haut" de la page
// (profondeur 0), le titre est SURLIGNE : la rotation fait alors defiler les
// pages. Des qu'on entre dans un sous-menu, le titre redevient normal.
void dessinerTitreBandeau(const char* titre) {
  char tb[18];
  strncpy_P(tb, titre, sizeof(tb) - 1);
  tb[sizeof(tb) - 1] = 0;
  bool selTitre = (profondeur == 0 && !alarmeMenuOuvert);
  tft.fillRect(62, 3, 44, 12, C_PANNEAU);          // zone heure uniquement
  tft.fillRect(62, 15, 116, 15, C_PANNEAU);        // zone titre
  tft.setTextSize(1);
  tft.setTextColor(C_MENTHE, C_PANNEAU);
  tft.setCursor(64, 5);
  char hb[8];
  snprintf(hb, sizeof(hb), "%02d:%02d", d.heure, d.minute);
  tft.print(hb);
  int w = (int)strlen(tb) * 6;
  if (selTitre) {
    tft.fillRect(62, 16, w + 6, 13, C_SELECT);
    tft.drawRect(62, 16, w + 6, 13, C_JAUNE);
    tft.setTextColor(C_SEL_TXT, C_SELECT);
    tft.setCursor(65, 19);
  } else {
    tft.setTextColor(C_BLANC, C_PANNEAU);
    tft.setCursor(64, 19);
  }
  tft.print(tb);
}

// v64 : titre a afficher dans le bandeau selon la page / la profondeur.
const char* titreBandeauCourant() {
  if (profondeur) return (const char*)pgm_read_word(&menuActuel()->titre);
  if (page == PAGE_ALARMES)  return TT_ALARMES;
  if (page == PAGE_ALERTES)  return TT_ALERTES;
  if (page == PAGE_INFOS)    return TT_INFOS;
  if (page == PAGE_JOURNAL)  return TT_JOURNAL;
  const Menu* mp = (const Menu*)pgm_read_word(&PAGES[page]);
  if (mp) return (const char*)pgm_read_word(&mp->titre);
  return T_PACCUEIL;
}

// ===========================================================================
//  v72c : VEILLE 1 — ECRAN D'ATTENTE STATIQUE.
//  Grand titre TIKI 26 + le VRAI bateau : le catamaran Wharram (deux coques
//  fines a proue en V, trampoline, mat aile, grand-voile a lattes, foc).
//  AUCUNE animation : la scene est dessinee UNE SEULE fois a l'entree en
//  veille, puis l'ecran ne bouge plus.
// ===========================================================================
void dessinerVeilleEcran() {
  tft.fillScreen(0x0000);                 // fond noir invariable
  // --- Grand titre ---
  tft.setTextSize(3);
  tft.setTextColor(0xFFFF, 0x0000);
  tft.setCursor(57, 22);
  tft.print("TIKI 26");
  tft.setTextSize(1);
  tft.setTextColor(0x7BEF, 0x0000);
  tft.setCursor(64, 50);
  tft.print("JAMES WHARRAM DESIGN");
  // --- Le catamaran : VUE DE DESSUS (v72e, dessin simple et fidele) ---
  // Deux coques fines et longues, proues pointus a droite, trampoline
  // hachure entre les poutres, mât-aile en travers au milieu.
  const uint16_t BLANC = 0xFFFF, GRIS = 0x8410;
  // Coque HAUTE (y = 100..114) et coque BASSE (y = 168..182), pointe a droite
  for (byte h = 0; h < 2; h++) {
    int y1 = h ? 168 : 100;                       // bord interieur... exterieur
    int y2 = y1 + 14;
    int yc = y1 + 7;
    tft.drawLine(34, y1, 152, y1, BLANC);         // flanc haut
    tft.drawLine(34, y2, 152, y2, BLANC);         // flanc bas
    tft.drawLine(152, y1, 182, yc, BLANC);        // proue pointue (vue de haut)
    tft.drawLine(152, y2, 182, yc, BLANC);
    tft.drawFastVLine(34, y1, 15, BLANC);         // tableau arriere
    tft.drawFastVLine(40, y1 + 2, 11, GRIS);      // puits dederiveur
    tft.drawLine(24, yc, 34, yc, GRIS);           // safran
  }
  // Poutres transversales (arriere + mât) reliant les deux coques
  tft.drawFastVLine(52, 114, 54, BLANC);          // poutre arriere
  // Trampoline : hachures diagonales entre les deux poutres
  for (int d = 52 - 54; d < 126; d += 7) {
    int x1 = max(52, d), x2 = min(124, d + 54);
    if (x2 > x1) tft.drawLine(x1, 114 + (x1 - d), x2, 114 + (x2 - d), GRIS);
  }
  // Mât-aile : profil epais en travers, a mi-chemin
  tft.drawFastVLine(126, 112, 58, BLANC);
  tft.drawFastVLine(127, 112, 58, BLANC);
  tft.drawFastVLine(128, 112, 58, BLANC);
  tft.drawCircle(127, 141, 3, BLANC);             // pied de mât
  // Cote : "8,5 m" (longueur reelle du Tiki 26)
  tft.setTextSize(1);
  tft.setTextColor(GRIS, 0x0000);
  tft.setCursor(188, 138);
  tft.print("8.5m");
  // v72f : plus aucun texte en pied de page (demande utilisateur)
}

// ===========================================================================
//  v71 : ICONES du menu REGLAGES (mReglages) — petits glyphes 12x12 dessines
//  devant chaque ligne, inspirés du nom du parametre. `fond` sert a ouvrir
//  l'arc de la fleche "reset" (meme couleur que la ligne).
// ===========================================================================
void dessinerIconeReglages(byte i, int x, int y, uint16_t c, uint16_t fond) {
  switch (i) {
    case 0:                                        // Soleil : ECRAN
      tft.fillCircle(x + 6, y + 6, 3, c);
      for (byte k = 0; k < 8; k++) {
        float a = k * 0.7854;
        tft.drawPixel(x + 6 + (int)(6.5 * cos(a)), y + 6 + (int)(6.5 * sin(a)), c);
      }
      break;
    case 1:                                        // Note : SON
      tft.fillCircle(x + 4, y + 9, 2, c);
      tft.drawLine(x + 6, y + 9, x + 6, y + 2, c);
      tft.drawLine(x + 6, y + 2, x + 10, y + 4, c);
      break;
    case 2:                                        // Horloge
      tft.drawCircle(x + 6, y + 6, 5, c);
      tft.drawLine(x + 6, y + 6, x + 6, y + 2, c);
      tft.drawLine(x + 6, y + 6, x + 9, y + 7, c);
      break;
    case 3:                                        // Poussoir : BOUTON
      tft.drawRect(x + 1, y + 3, 10, 8, c);
      tft.fillCircle(x + 6, y + 7, 2, c);
      break;
    case 4:                                        // Fleche circulaire : RESET
      tft.drawCircle(x + 6, y + 6, 5, c);
      tft.fillRect(x + 6, y + 6, 6, 6, fond);      // ouvre le quart bas-droit
      tft.fillTriangle(x + 8, y + 1, x + 12, y + 4, x + 8, y + 7, c);
      break;
    case 5:                                        // Liste : LISTE FONCTION (v72 fusion)
      for (byte k = 0; k < 3; k++) {
        tft.fillRect(x + 1, y + 2 + k * 4, 2, 2, c);
        tft.drawLine(x + 5, y + 3 + k * 4, x + 11, y + 3 + k * 4, c);
      }
      break;
    case 6:                                        // Palette : THEME
      tft.fillCircle(x + 6, y + 6, 5, c);
      tft.fillCircle(x + 4, y + 4, 1, fond);
      tft.fillCircle(x + 8, y + 5, 1, fond);
      tft.fillCircle(x + 5, y + 8, 1, fond);
      break;
  }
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
  // v65 : la popup est une BARRE ROUGE PLEINE LARGEUR qui REMPLACE la barre
  // d'en-tete, sur TOUTES les pages (accueil, menus, sous-menus, lecture),
  // au-dessus de tout. Pur repere visuel : aucun clic ne la concerne.
  const uint16_t fondRouge = 0x6000;
  tft.fillRect(0, 0, 181, 34, fondRouge);      // v72m : les 2 carres restent visibles
  tft.drawRect(0, 0, 181, 34, C_JAUNE);
  tft.fillTriangle(14, 5, 3, 24, 25, 24, C_JAUNE);
  tft.fillRect(13, 11, 2, 6, 0x0000);
  tft.fillRect(13, 19, 2, 2, 0x0000);
  tft.setTextSize(2);
  tft.setTextColor(0xFFFF, fondRouge);
  tft.setCursor(32, 4);
  tft.print(F("ALARME !"));
  // v70 : l'heure de l'alerte, en haut a droite de la barre
  tft.setTextSize(1);
  tft.setTextColor(C_JAUNE, fondRouge);
  char hs[9];
  snprintf(hs, sizeof(hs), "%02u:%02u:%02u", (unsigned)d.heure, (unsigned)d.minute, (unsigned)d.seconde);
  tft.setCursor(124, 6);                       // v72m : heure repliee dans la barre
  tft.print(hs);
  // v70 : les pastilles passent sur la ligne du BAS (le haut porte le titre
  // et l'heure). Toutes en taille 1, hauteur 12 : la derniere alerte
  // declenchee est mise en evidence par un fond jaune (texte noir).
  int x = 32, y = 20, hLigne = 0;
  for (byte p = 0; p <= NB_FONCTIONS; p++) {
    bool estCale = (p == 0);
    if (estCale && !(caleBab || caleTri)) continue;
    if (!estCale && !enAlerte(p - 1)) continue;
    bool recente = (estCale && alerteRecente == 0) || (!estCale && alerteRecente == p);
    char texte[22];
    if (estCale) strcpy(texte, "CALE");
    else lireNomInstrument(p - 1, texte, sizeof(texte));
    // v72m : la pastille de la derniere alerte porte aussi la VALEUR
    if (recente && !estCale) {
      char nb2[10];
      dtostrf(valeurInstrument(p - 1), 1, decimalesInstrument(p - 1), nb2);
      strncat(texte, " ", sizeof(texte) - strlen(texte) - 1);
      strncat(texte, nb2, sizeof(texte) - strlen(texte) - 1);
    }
    int largChip = strlen(texte) * 6 + 8;
    int h = 12;
    if (x + largChip > 178) { x = 6; y += hLigne + 2; hLigne = 0; }
    if (y + h > 34) break;                       // Une seule zone : la barre
    if (recente) {
      tft.fillRect(x, y, largChip, h, C_JAUNE);
      tft.drawRect(x, y, largChip, h, C_JAUNE);
      tft.setTextSize(1);
      tft.setTextColor(0x0000, C_JAUNE);
      tft.setCursor(x + 4, y + 2);
    } else {
      tft.drawRect(x, y, largChip, h, C_JAUNE);
      tft.setTextSize(1);
      tft.setTextColor(0xFFFF, fondRouge);
      tft.setCursor(x + 4, y + 2);
    }
    tft.print(texte);
    x += largChip + 4;
    if (h > hLigne) hLigne = h;
  }
  dessinerCarresDroite();                      // v72m : redessines a cote de la popup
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

// v68 : POPUP D'ALARME PENDANT LA VEILLE — fenetre plein centre (3/4 de
// l'ecran) qui reveille l'affichage. Pour chaque alerte : nom, valeur
// instantanee et seuil declenche. Heure en haut a droite. Jusqu'a 4 alertes,
// puis "+N AUTRE(S)". Sortie : clic/double-clic/rotation -> page ALERTES ;
// clic long -> silence x min + retour en veille classique.
void dessinerPopUpVeille() {
  const uint16_t fondRouge = 0x6000;
  tft.fillScreen(0x0000);
  tft.fillRect(30, 30, 180, 180, fondRouge);
  tft.drawRect(30, 30, 180, 180, C_JAUNE);
  tft.drawRect(32, 32, 176, 176, C_JAUNE);
  tft.setTextSize(2);
  tft.setTextColor(C_JAUNE, fondRouge);
  tft.setCursor(44, 38);
  tft.print(F("ALARME !"));
  tft.setTextSize(1);
  tft.setTextColor(0xFFFF, fondRouge);
  char hb[8];
  snprintf(hb, sizeof(hb), "%02d:%02d", d.heure, d.minute);
  tft.setCursor(162, 40);
  tft.print(hb);
  int y = 62;
  byte nb = 0;
  for (byte p = 0; p <= NB_FONCTIONS; p++) {
    bool estCale = (p == 0);
    if (estCale && !(caleBab || caleTri)) continue;
    if (!estCale && !enAlerte(p - 1)) continue;
    if (++nb > 4) break;
    char nom[12];
    if (estCale) strcpy(nom, "CALE");
    else lireNomInstrument(p - 1, nom, sizeof(nom));
    bool recente = (estCale && alerteRecente == 0) || (!estCale && alerteRecente == p);
    tft.setTextSize(2);
    tft.setTextColor(recente ? C_JAUNE : 0xFFFF, fondRouge);
    tft.setCursor(44, y);
    tft.print(nom);
    if (!estCale) {
      char nb2[12], un[6], st[10];
      dtostrf(valeurInstrument(p - 1), 1, decimalesInstrument(p - 1), nb2);
      lireUniteInstrument(p - 1, un, sizeof(un));
      dtostrf(courant->seuilAlarme[p - 1] / 10.0f, 1, 1, st);
      bool seuilHaut = !(courant->seuilBasMasque & (1UL << (p - 1)));
      tft.setTextSize(1);
      tft.setTextColor(0xFFFF, fondRouge);
      tft.setCursor(44, y + 17);
      tft.print(nb2); tft.print(un);
      tft.setTextColor(C_JAUNE, fondRouge);
      tft.print(seuilHaut ? F(" > seuil ") : F(" < seuil "));
      tft.print(st);
    }
    y += 30;
  }
  if (nb > 4) {
    tft.setTextSize(1);
    tft.setTextColor(C_JAUNE, fondRouge);
    tft.setCursor(44, 182);
    tft.print(F("+")); tft.print(nb - 4); tft.print(F(" AUTRE(S)"));
  }
  tft.setTextSize(1);
  tft.setTextColor(C_JAUNE, fondRouge);
  tft.setCursor(40, 196);
  tft.print(F("CLIC: ALERTES | LONG: SILENCE"));
}

// ===========================================================================
//  SECTION PAGE ACCUEIL
// ===========================================================================
void dessinerBateau() {
  // v65 : plus d'heure, plus de date, plus de ligne graphique sous la barre :
  // la barre standard seule en tete, les 4 cartes agrandies occupent l'ecran.
  dessinerBandeau(T_PACCUEIL, dessinerIconeGauge, C_MENTHE);
}

void dessinerBarreSeuil(int x, int y, byte ins) {
  const int xb = x + 3, yb = y + 53, wb = 113, hb = 3;   // Ligne 3 (v67)
  float seuil = courant->seuilAlarme[ins] / 10.0f;
  float v = valeurInstrument(ins);
  bool seuilHaut = !(courant->seuilBasMasque & (1UL << ins));
  bool surveille = (courant->alarmesMasque & (1UL << ins)) != 0;
  bool posActif = (courant->seuilPosMasque & (1UL << ins)) != 0;
  // v72h : rouge si alerte, BLEU si seuil positif atteint, orange si
  // surveillance sans depassement, bleu fonce sinon.
  uint16_t coul = enAlerte(ins) ? C_ROUGE
                : (seuilPosAtteint(ins) ? C_BLEU
                : (surveille ? C_ORANGE_FIXE : C_BLEU_BARRE));
  float ratio = 0.0f;
  if (seuil > 0.0f && v > 0.0f) {
    ratio = seuilHaut ? (v / seuil) : (seuil / v);
    ratio = constrain(ratio, 0.0f, 1.0f);
  }
  int remplie = (int)(ratio * wb + 0.5f);
  if (remplie < 1) remplie = 1;
  tft.fillRect(xb, yb, wb, hb, C_LIGNE);
  tft.fillRect(xb, yb, remplie, hb, coul);
  // v72h : marqueur BLEU du seuil positif (meme position que le seuil :
  // c'est le meme chiffre, pris dans le sens oppose).
  if (posActif) tft.fillRect(xb + wb - 2, yb - 1, 2, hb + 2, C_BLEU);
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
  int wTitre = 113 - (wSeuil ? wSeuil + 4 : 0);   // v65 : carte 119 de large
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
    tft.setCursor(x + 116 - wSeuil, y + 2);
    tft.print(seuilTxt);
  }
}

void dessinerCarteFond(int x, int y, byte ins) {
  // v67 : carte 119 x 68 : les 2 x 2 cartes + cellules + indicateurs
  // remplissent TOUT l'ecran, bord a bord, sans bande perdue.
  tft.fillRoundRect(x, y, 119, 68, 7, C_PANNEAU);
  tft.drawRoundRect(x, y, 119, 68, 7, C_LIGNE);
  tft.fillRect(x + 3, y + 1, 113, 10, C_PANNEAU);   // L1 : nom + seuil
  dessinerEnteteCarte(x, y, ins);
  tft.fillRect(x + 3, y + 11, 113, 40, C_PANNEAU);  // L2 : grande valeur
  tft.fillRect(x + 3, y + 57, 113, 9, C_PANNEAU);   // L4 : moyennes
  dessinerBarreSeuil(x, y, ins);                    // L3 : barre de seuil
}

void majValeurCarte(byte slot, bool force) {
  static int anciennes[4] = {-32768, -32768, -32768, -32768};
  static uint16_t empreinteMoy[4] = {0, 0, 0, 0};
  int8_t ins = instrumentsAccueil[slot];
  if (ins < 0) return;
  float v = valeurInstrument((byte)ins);
  int scaled = (int)lround(v * (decimalesInstrument((byte)ins) ? 10.0f : 1.0f));
  // v72q : l'empreinte suit l'etat du seuil positif (couleur bleue)
  scaled = scaled * 4 + (enAlerte((byte)ins) ? 1 : 0) + (seuilPosAtteint((byte)ins) ? 2 : 0);
  char moy[20];
  construireMoyennesTxt((byte)ins, moy, sizeof(moy));
  uint16_t h = 0;
  for (const char* p = moy; *p; p++) h = h * 31 + (uint8_t)*p;
  if (force || scaled != anciennes[slot] || h != empreinteMoy[slot]) {
    // v67 : cartes 119 x 68, collees aux bords (2 x 2)
    int x = (slot % 2 == 0) ? 0 : 121, y = (slot < 2) ? 38 : 110;
    tft.fillRect(x + 3, y + 11, 113, 40, C_PANNEAU);
    char nb[14], ul[8];
    dtostrf(v, 1, decimalesInstrument((byte)ins), nb);
    lireUniteLongInstrument((byte)ins, ul, sizeof(ul));
    tft.setTextSize(3);
    // v72q : rouge si seuil depasse, bleu si seuil positif depasse, sinon blanc
    tft.setTextColor(enAlerte((byte)ins) ? C_ROUGE
                     : (seuilPosAtteint((byte)ins) ? C_BLEU : C_BLANC), C_PANNEAU);
    tft.setCursor(x + 8, y + 19);
    tft.print(nb);
    tft.setTextSize(1);
    tft.setTextColor(C_GRIS, C_PANNEAU);
    tft.setCursor(tft.getCursorX() + 3, y + 35);
    tft.print(ul);
    // Ligne 4 : MOYENNES en bas a droite, SOUS la barre de seuil
    tft.setTextSize(1);
    tft.setTextColor(C_BLEU, C_PANNEAU);
    int xm = x + 116 - (int)strlen(moy) * 6;
    if (xm < x + 4) xm = x + 4;
    tft.fillRect(x + 3, y + 57, 113, 9, C_PANNEAU);
    tft.setCursor(xm, y + 58);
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
  // v67 : 4 cases de 56 px sur toute la largeur (4..234), en bas d'ecran
  const int x0 = 4, y0 = 220, w = 56, h = 16;
  const uint16_t couleurs[3] = {(uint16_t)(masterVeille ? C_VERT : C_ROUGE),
                                (uint16_t)(masterNav ? C_VERT : C_ROUGE),
                                (uint16_t)(masterConfort ? C_VERT : C_ROUGE)};
  const char* labels[3] = {"VEILLE", "NAV", "CONF"};
  int slots[3] = {0, 1, 3};
  for (int j = 0; j < 3; j++) {
    int x = x0 + slots[j] * 58;
    bool actif = couleurs[j] == C_VERT;
    tft.fillRoundRect(x, y0, w, h, 4, couleurs[j]);
    tft.setTextSize(1);
    tft.setTextColor(actif ? 0x0000 : 0xFFFF, couleurs[j]);
    tft.setCursor(x + 8, y0 + 5);
    tft.print(labels[j]);
  }
  int x = x0 + 2 * 58;
  byte modeFeux = constrain(feuxActif, 0, 3);
  tft.fillRoundRect(x, y0, w, h, 3, C_PANNEAU);
  for (byte s = 0; s < 3; s++) {
    uint16_t coul = pgm_read_word(&COULEURS_FEUX[modeFeux][s]);
    tft.fillRect(x + 3 + s * 18, y0 + 3, 14, 10, coul);
  }
  tft.drawRoundRect(x, y0, w, h, 3, C_LIGNE);
}

// v67 : ecran d'accueil quand AUCUNE fonction n'est activee : une boite aux
// lettres + le rappel d'ou reactiver les fonctions.
void dessinerEcranSansFonctions() {
  tft.fillRect(0, 34, 240, 206, C_NUIT);
  tft.fillRoundRect(75, 92, 90, 56, 6, C_PANNEAU);
  tft.drawRoundRect(75, 92, 90, 56, 6, C_ORANGE);
  tft.fillRect(75, 112, 90, 6, C_LIGNE);                 // fente
  tft.fillRect(150, 66, 4, 40, C_LIGNE);                 // mat du drapeau
  tft.fillTriangle(154, 66, 154, 80, 176, 73, C_ROUGE);  // drapeau
  tft.setTextSize(2);
  tft.setTextColor(C_ORANGE, C_NUIT);
  tft.setCursor(42, 158);
  tft.print(F("AUCUNE FONCTION"));
  tft.setTextSize(1);
  tft.setTextColor(C_GRIS, C_NUIT);
  tft.setCursor(57, 182);
  tft.print(F("AJOUTEZ DES FONCTIONS"));
  tft.setCursor(24, 196);
  tft.print(F("REGLAGES -> LISTE FONCTIONS"));
}

int8_t celluleInsAffichee[4] = {-1, -1, -1, -1};
int celluleValAffichee[4] = {0, 0, 0, 0};

// v70 : une fonction deja affichee dans les 4 grandes cartes ne doit PAS
// reapparaitre dans les cellules secondaires (fini les infos en double).
bool insDansCartes(int8_t ins) {
  for (byte c = 0; c < 4; c++)
    if (instrumentsAccueil[c] == ins) return true;
  return false;
}

int8_t insCellule(byte i) {
  // v61 : la rotation AUTO balaire TOUTES les fonctions actives du profil
  // (par paquets de 4) au lieu des 12 instruments historiques.
  // v70 : les instruments des 4 grandes cartes sont SAUTES dans les deux modes.
  if (!defileActif) {
    byte rang = 0;
    for (byte k = 0; k < 4; k++) {
      int8_t ins = instrumentsAccueil2[k];
      if (ins < 0 || insDansCartes(ins)) continue;
      if (rang == i) return ins;
      rang++;
    }
    return -1;
  }
  byte nbActives = compterBits32(courant->masqueFonctions);
  byte cible = indexGrappe * 4 + i;
  byte rang = 0;
  for (byte k = 0; k < nbActives; k++) {
    int8_t ins = (int8_t)fonctionVisible(k);
    if (insDansCartes(ins)) continue;
    if (rang == cible) return ins;
    rang++;
  }
  return -1;
}

void dessinerCelluleSecondaire(byte i) {
  // v67 : cellules de 60 px, colles bord a bord sur toute la largeur
  int x = i * 60;
  tft.fillRoundRect(x, 182, 60, 34, 3, C_PANNEAU);
  tft.drawRoundRect(x, 182, 60, 34, 3, C_LIGNE);
  int8_t ins = insCellule(i);
  celluleInsAffichee[i] = ins;
  tft.setTextSize(1);
  if (ins < 0 || ins >= NB_FONCTIONS) {
    celluleValAffichee[i] = 0;
    tft.setTextColor(C_GRIS, C_PANNEAU);
    tft.setCursor(x + 4, 186); tft.print(F("--"));
    tft.setCursor(x + 4, 200); tft.print(F("--"));
    return;
  }
  char nom[12], un[6], nb[12];
  lireNomInstrument((byte)ins, nom, sizeof(nom));
  lireUniteInstrument((byte)ins, un, sizeof(un));
  dessinerTexteDefilant(x + 4, 186, 52, nom, C_GRIS, C_PANNEAU);
  float v = valeurInstrument((byte)ins);
  // v72q : empreinte identique a majValeursCellulesSecondaires (valeur + etats)
  celluleValAffichee[i] = (int)lround(v * (decimalesInstrument((byte)ins) ? 10.0f : 1.0f)) * 4
                        + (enAlerte((byte)ins) ? 1 : 0) + (seuilPosAtteint((byte)ins) ? 2 : 0);
  dtostrf(v, 1, decimalesInstrument((byte)ins), nb);
  tft.setTextColor(enAlerte((byte)ins) ? C_ROUGE
                   : (seuilPosAtteint((byte)ins) ? C_BLEU : C_BLANC), C_PANNEAU);
  tft.setCursor(x + 4, 200);
  tft.print(nb); tft.print(un);
}

void dessinerCellulesRotation() {
  for (byte i = 0; i < 4; i++) dessinerCelluleSecondaire(i);
}

void majValeursCellulesSecondaires() {
  for (byte i = 0; i < 4; i++) {
    int8_t ins = insCellule(i);
    // v70b : une cellule VIDE (ins = -1) ne doit JAMAIS atteindre les tables
    // de mesures : (byte)(-1) = 255 lisait hors tableau et appelait un
    // pointeur sauvage -> figeage du Mega. C'etait le plantage du scenario
    // "TOUT DESACTIVER puis re-activer".
    if (ins < 0 || ins >= (int)NB_FONCTIONS) {
      celluleInsAffichee[i] = -1;
      continue;
    }
    if (ins != celluleInsAffichee[i]) continue;
    float v = valeurInstrument((byte)ins);
    int scaled = (int)lround(v * (decimalesInstrument((byte)ins) ? 10.0f : 1.0f));
    // v72q : l'empreinte suit l'etat du seuil positif (couleur bleue)
    int empreinte = scaled * 4 + (enAlerte((byte)ins) ? 1 : 0) + (seuilPosAtteint((byte)ins) ? 2 : 0);
    if (empreinte == celluleValAffichee[i]) continue;
    int x = i * 60;
    tft.fillRect(x + 3, 198, 54, 11, C_PANNEAU);
    char nb[12], un[6];
    dtostrf(v, 1, decimalesInstrument((byte)ins), nb);
    lireUniteInstrument((byte)ins, un, sizeof(un));
    tft.setTextSize(1);
    tft.setTextColor(enAlerte((byte)ins) ? C_ROUGE
                     : (seuilPosAtteint((byte)ins) ? C_BLEU : C_BLANC), C_PANNEAU);
    tft.setCursor(x + 4, 200);
    tft.print(nb); tft.print(un);
    celluleValAffichee[i] = empreinte;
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

  // v67 : AUCUNE fonction active -> ecran "boite aux lettres" : ajoutez des
  // fonctions a surveiller. Ni cartes, ni cellules, ni indicateurs.
  static bool etaitVide = false;
  if (compterBits32(courant->masqueFonctions) == 0) {
    if (!etaitVide || force) dessinerEcranSansFonctions();
    etaitVide = true;
    forceAccueil = false;
    return;
  }
  etaitVide = false;

  for (byte i = 0; i < 4; i++) {
    if (instrumentsAccueil[i] < 0) continue;
    // v67 : cartes 119 x 68 sur 2 x 2, de la barre jusqu'aux cellules
    int x = (i % 2 == 0) ? 0 : 121, y = (i < 2) ? 38 : 110;
    if (force) dessinerCarteFond(x, y, (byte)instrumentsAccueil[i]);
    majValeurCarte(i, force);
  }

  bool bandeAlarme = alerteNonAffichee();
  if (force || bandeAlarme != oldBande || (!bandeAlarme && oldGrappe != indexGrappe)) {
    tft.fillRect(0, 182, 240, 34, C_NUIT);
    if (bandeAlarme) {
      tft.fillRoundRect(2, 184, 236, 30, 5, 0x5000);
      tft.setTextSize(1);
      tft.setTextColor(0xFFFF, 0x5000);
      tft.setCursor(8, 196);
      tft.print(F("ALARME"));
      int x = 54;
      char nomA[12];
      for (byte a = 0; a < NB_FONCTIONS && x < 214; a++) {
        if (!enAlerte(a)) continue;
        bool affiche = false;
        for (byte i = 0; i < 4; i++) {
          if (instrumentsAccueil[i] == (int8_t)a) affiche = true;
          if (insCellule(i) == (int8_t)a) affiche = true;
        }
        if (affiche) continue;
        tft.setCursor(x, 196); tft.print(F("*"));
        x += 9;
        lireNomInstrument(a, nomA, sizeof(nomA));
        tft.setCursor(x, 196); tft.print(nomA);
        x += (strlen(nomA) * 6) + 7;
      }
      if (causeAlarme() & 1) { tft.setCursor(216, 196); tft.print(F("CALE")); }
    } else {
      dessinerCellulesRotation();
    }
    oldBande = bandeAlarme;
    oldGrappe = indexGrappe;
  }
  if (!bandeAlarme) majValeursCellulesSecondaires();

  int masters = masterVeille | (masterNav << 1) | (masterConfort << 2) | (feuxActif << 3);
  if (force || masters != oldMasters) { dessinerIndicateurs(); oldMasters = masters; }

  // v65 : plus d'heure ni de date sur l'accueil (retires de la barre).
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

// v63 : la page ALERTES est splittee en 2 parties.
//  PARTIE HAUTE : l'etat ACTUEL (tout va bien, ou les alarmes en cours, 3 lignes).
//  PARTIE BASSE : le JOURNAL des 10 dernieres alarmes horodatees (journal.h),
//  4 lignes visibles qui defilent TOUTES SEULES de 4 en 4 (comme le menu
//  principal defile d'une page) quand il y a plus de 4 entrees.
byte journalDebutAlertes = 0;          // 1re entree visible du journal
unsigned long tScrollJournal = 0;      // Timer du defilement automatique
uint16_t empreinteJournalAlertes = 0;  // Hash (nb entrees + debut) -> redessin
byte alertesSelection = 0;             // v72g : ligne choisie (alertes puis journal)
bool alertesChoix = false;             // v72m : mode choix actif (apres un clic)

// Une ligne du journal : "14:32:05  VENT  25,3 nd" (+ '<' si sous le seuil)
void dessinerLigneJournalAlerte(byte i, int y) {
  const EntreeJournal& e = journalAlarmesEntree(i);
  tft.fillRect(6, y, 228, 15, C_PANNEAU);
  tft.setTextSize(1);
  char vs[10];
  dtostrf(e.val10 / 10.0f, 1, 1, vs);
  // Heure de declenchement
  tft.setTextColor(C_JAUNE, C_PANNEAU);
  tft.setCursor(10, y + 4);
  char hs[10];
  snprintf(hs, sizeof(hs), "%02d:%02d:%02d", e.heure, e.minute, e.seconde);
  tft.print(hs);
  // Nom de la fonction
  char nom[12];
  if (e.fon >= 0 && e.fon < (int)NB_FONCTIONS) lireNomInstrument((byte)e.fon, nom, sizeof(nom));
  else snprintf(nom, sizeof(nom), "CALE");
  tft.setTextColor(C_BLANC, C_PANNEAU);
  tft.setCursor(72, y + 4);
  tft.print(nom);
  // Valeur au declenchement + sens (par rapport au seuil programme)
  char un[6];
  if (e.fon >= 0 && e.fon < (int)NB_FONCTIONS) lireUniteInstrument((byte)e.fon, un, sizeof(un));
  else un[0] = 0;
  tft.setTextColor(e.sousSeuil ? C_BLEU : C_ROUGE, C_PANNEAU);
  tft.setCursor(150, y + 4);
  tft.print(vs); tft.print(un);
  tft.print(e.sousSeuil ? '<' : '>');
}

// Titre + les 4 lignes de journal visibles (v72r : compactees a 12 px pour
// laisser la place au bandeau fin POSITIF au-dessus)
void dessinerZoneJournalAlertes() {
  byte nb = journalAlarmesNombre();
  tft.fillRect(0, 150, 240, 72, C_NUIT);
  tft.setTextSize(1);
  tft.setTextColor(C_MENTHE, C_NUIT);
  tft.setCursor(10, 162);
  tft.print(F("JOURNAL : "));
  tft.print(nb);
  tft.print(F(" ALARME(S) HORODATEE(S)"));
  tft.drawFastHLine(6, 170, 228, C_LIGNE);
  if (nb == 0) {
    tft.setTextColor(C_GRIS, C_NUIT);
    tft.setCursor(10, 176);
    tft.print(F("(vide)"));
    return;
  }
  byte visibles = min(nb, (byte)4);
  for (byte k = 0; k < visibles; k++) {
    byte idx = (journalDebutAlertes + k) % nb;
    dessinerLigneJournalAlerte(idx, 172 + k * 12);
  }
}

// v72s : bandeau TRES FIN des depassements POSITIFS HORODATES (page ALERTES,
// entre les alertes en cours et le journal). Ce ne sont PAS des alarmes :
// texte BLEU qui defile horizontalement. Historique dedie de 10 entrees
// (journal.h) : au-dela, la plus ancienne est ecrasee, comme le journal des
// alarmes rouges.
// v72u : UNE entree a la fois, rotation toutes les 3 s (le defilement etait
// trop lent et saccade). Fond PLUS CLAIR (C_PANNEAU) que les 2 zones
// au-dessus et en-dessous. Redessin seulement si l'entree affichee change.
static bool bandeauPosVisible = false;
static uint16_t bandeauPosEmpreinte = 0xFFFF;
static byte bandeauPosIndex = 0;
static unsigned long bandeauPosDebut = 0;

void majBandeauPositifAlertes() {
  byte nb = journalPositifNombre();
  if (!nb) {
    if (bandeauPosVisible) {
      tft.fillRect(0, 150, 240, 10, C_NUIT);
      bandeauPosVisible = false;
      bandeauPosEmpreinte = 0xFFFF;
      bandeauPosIndex = 0;
    }
    return;
  }
  if (!bandeauPosVisible) { bandeauPosDebut = millis(); bandeauPosIndex = 0; }
  else if (millis() - bandeauPosDebut >= 3000UL) {
    bandeauPosDebut = millis();
    bandeauPosIndex = (bandeauPosIndex + 1) % nb;
  }
  bandeauPosVisible = true;
  byte i = bandeauPosIndex % nb;
  const EntreeJournal& e = journalPositifEntree(i);
  char nom[12], un[6], v[10];
  bool ok = (e.fon >= 0 && e.fon < (int)NB_FONCTIONS);
  if (ok) {
    lireNomInstrument((byte)e.fon, nom, sizeof(nom));
    lireUniteInstrument((byte)e.fon, un, sizeof(un));
    dtostrf(e.val10 / 10.0f, 1, decimalesInstrument((byte)e.fon), v);
  } else {
    snprintf(nom, sizeof(nom), "?"); un[0] = 0;
    dtostrf(e.val10 / 10.0f, 1, 1, v);
  }
  uint16_t h = (uint16_t)((uint8_t)e.fon * 31 + e.val10 + e.heure * 7 + e.minute * 13 + i * 3);
  if (h == bandeauPosEmpreinte) return;          // rien de change : pas de dessin
  bandeauPosEmpreinte = h;
  char txt[48];
  snprintf(txt, sizeof(txt), "%u:%02u %s %s%s", (unsigned)e.heure, (unsigned)e.minute, nom, v, un);
  tft.fillRect(0, 150, 240, 10, C_PANNEAU);
  tft.setTextSize(1);
  tft.setTextColor(C_BLEU, C_PANNEAU);
  tft.setCursor(6, 151);
  tft.print(txt);
}

void dessinerPageAlertes() {
  appliquerTheme(themeActuel);
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  bandeauPosVisible = false;           // v72u : le bandeau se redessinera entier
  bandeauPosEmpreinte = 0xFFFF;
  alertesChoix = false;                // v72m : chaque affichage complet repart neutre
  dessinerBandeau(TT_ALERTES, dessinerIconeAlarme, C_ROSE);
  byte liste[33];
  byte nb = alertesListe(liste);
  dessinerCompteurPageAlertes(nb);
  empreinteCompteurAlertes = (uint16_t)(nb * 31 + 11);
  if (nb == 0) {
    for (byte r = 0; r < 4; r++) tft.drawCircle(42, 96, 22 + r, C_VERT);
    tft.drawLine(32, 96, 38, 104, C_VERT);
    tft.drawLine(33, 95, 39, 103, C_VERT);
    tft.drawLine(38, 104, 54, 82, C_VERT);
    tft.setTextSize(2);
    tft.setTextColor(C_VERT, C_NUIT);
    tft.setCursor(76, 88);
    tft.print(F("TOUT VA BIEN"));
    // v64 : on precise sous "TOUT VA BIEN" si l'alarme generale est
    // activee (son pret a sonner) ou desactivee (surveillance seule).
    tft.setTextSize(1);
    tft.setTextColor(courant->alarmesActives ? C_MENTHE : C_ROUGE, C_NUIT);
    tft.setCursor(76, 108);
    tft.print(courant->alarmesActives ? F("ALARME ACTIVEE") : F("ALARME DESACTIVEE"));
    memset(empreintesAlertes, 0, sizeof(empreintesAlertes));
  } else {
    byte affichees = min(nb, (byte)3);
    for (byte k = 0; k < affichees; k++) {
      dessinerLigneAlerte(liste[k], 54 + k * 32);
      empreintesAlertes[k] = hashLigneAlerte(liste[k]);
    }
    if (nb > 3) {
      tft.setTextSize(1);
      tft.setTextColor(C_ROUGE, C_NUIT);
      tft.setCursor(12, 142);
      tft.print(F("+")); tft.print(nb - 3); tft.print(F(" AUTRE(S) EN COURS"));
    }
  }
  journalDebutAlertes = 0;
  tScrollJournal = millis();
  empreinteJournalAlertes = 0xFFFF;      // Force le dessin de la zone journal
  majPageAlertes();
  dessinerAide(F("Clic: choisir | Tourner: pages | LONG: accueil"));
}

void majPageAlertes() {
  byte liste[33];
  byte nb = alertesListe(liste);
  majCompteurPageAlertes();
  // v64 : la ligne "ALARME ACTIVEE / DESACTIVEE" suit le reglage en direct.
  if (nb == 0) {
    static int8_t dernierEtatAlarme = -2;
    if ((int8_t)courant->alarmesActives != dernierEtatAlarme) {
      dernierEtatAlarme = courant->alarmesActives;
      tft.fillRect(76, 106, 110, 10, C_NUIT);
      tft.setTextSize(1);
      tft.setTextColor(courant->alarmesActives ? C_MENTHE : C_ROUGE, C_NUIT);
      tft.setCursor(76, 108);
      tft.print(courant->alarmesActives ? F("ALARME ACTIVEE") : F("ALARME DESACTIVEE"));
    }
  }
  byte affichees = min(nb, (byte)3);
  for (byte k = 0; k < 3; k++) {
    if (k >= affichees) { empreintesAlertes[k] = 0; continue; }
    uint16_t h = hashLigneAlerte(liste[k]);
    if (h != empreintesAlertes[k]) {
      empreintesAlertes[k] = h;
      dessinerLigneAlerte(liste[k], 54 + k * 32);
    }
  }
  // --- Journal : defilement auto 4 par 4 + redessin si changement ---------
  byte nbj = journalAlarmesNombre();
  if (nbj > 4 && millis() - tScrollJournal > 4000) {
    tScrollJournal = millis();
    journalDebutAlertes = (journalDebutAlertes + 4) % nbj;
  }
  uint16_t h = (uint16_t)(nbj * 31 + journalDebutAlertes * 7 + 3);
  if (h != empreinteJournalAlertes) {
    empreinteJournalAlertes = h;
    dessinerZoneJournalAlertes();
  }
  // v72g : cadre de SELECTION autour de la ligne choisie (alertes en cours
  // d'abord, puis les 4 lignes de journal visibles). Quand la selection
  // bouge, les 2 lignes concernees sont redessinees pour effacer l'ancien
  // cadre, puis le nouveau cadre est trace.
  byte jvis = min(nbj, (byte)4);
  byte total = nb + jvis;
  if (total && alertesSelection >= total) alertesSelection = 0;
  static byte selPrecedente = 255;
  static bool etaitChoix = false;      // v72m : retrace les lignes au changement de mode
  if (etaitChoix != alertesChoix) { etaitChoix = alertesChoix; selPrecedente = 255; }
  if (selPrecedente != alertesSelection) {
    if (selPrecedente < nb) {
      dessinerLigneAlerte(liste[selPrecedente], 54 + selPrecedente * 32);
    } else if (selPrecedente < nb + jvis && nbj) {
      byte kp = selPrecedente - nb;
      dessinerLigneJournalAlerte((journalDebutAlertes + kp) % nbj, 172 + kp * 12);
    }
    if (alertesSelection < nb) {
      dessinerLigneAlerte(liste[alertesSelection], 54 + alertesSelection * 32);
    } else if (nbj) {
      byte k = alertesSelection - nb;
      dessinerLigneJournalAlerte((journalDebutAlertes + k) % nbj, 172 + k * 12);
    }
    selPrecedente = alertesSelection;
  }
  if (total && alertesChoix) {         // v72m : cadre seulement en mode choix
    int y, hb;
    if (alertesSelection < nb) { y = 54 + alertesSelection * 32 - 2; hb = 30; }
    else { byte k = alertesSelection - nb; y = 172 + k * 12 - 1; hb = 14; }
    tft.drawRoundRect(5, y, 230, hb, 3, C_JAUNE);
  }
  majBandeauPositifAlertes();          // v72r : bandeau POSITIF (bleu, defilant)
}
// ===========================================================================
//  SECTION PAGE ALARMES
// ===========================================================================
void dessinerCompteurAlarmes() {
  uint16_t masque = (uint16_t)causeAlarme();
  byte nb = compterBits(masque);
  // v64 : la barre fait 32 px ; ce compteur se dessine dans la zone libre
  // du bandeau, a droite du titre (le titre "ALARMES" s'arrete a x=106).
  tft.fillRect(108, 3, 70, 12, C_PANNEAU);
  tft.setTextSize(1);
  tft.setTextColor(nb ? C_ROUGE : (courant->alarmesActives ? C_MENTHE : C_ROSE), C_PANNEAU);
  tft.setCursor(110, 6);
  if (!courant->alarmesActives)      tft.print(F("DESACTIVEE"));
  else if (nb) { tft.print(nb); tft.print(F(" ALERTE(S)")); }
  else                               tft.print(F("VEILLE"));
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

// v72q : tri de la liste — 1) fonctions SUIVIES negatives (les vraies
// alarmes, pastille rouge), 2) suivies POSITIVES (pastille bleue),
// 3) non suivies (pastille grise) ; ordre stable dans chaque groupe.
byte groupeAlarmeFonction(byte i) {
  if (!(courant->alarmesMasque & (1UL << i))) return 2;   // Non suivie
  return (courant->seuilPosMasque & (1UL << i)) ? 1 : 0;  // Positive / negative
}

byte fonctionAlarmeTri(byte k) {
  byte total = compterBits32(courant->masqueFonctions);
  for (byte g = 0; g < 3; g++) {
    for (byte j = 0; j < total; j++) {
      byte i = fonctionVisible(j);
      if (groupeAlarmeFonction(i) != g) continue;
      if (k == 0) return i;
      k--;
    }
  }
  return 255;
}

byte fonctionDeLigneAlarme(byte ligne) {
  if (ligne == 0 || ligne >= nbLignesAlarmes() - 2) return 255;
  return fonctionAlarmeTri(ligne - 1);
}

byte ligneDeFonctionAlarme(byte fon) {
  for (byte k = 0; k < compterBits32(courant->masqueFonctions); k++)
    if (fonctionAlarmeTri(k) == fon) return k + 1;
  return 255;
}

// v72g : ouvre DIRECTEMENT la fiche de reglages d'une fonction (depuis la
// page ALERTES : clic sur une alerte en cours ou sur une ligne du journal).
void ouvrirFicheAlarme(byte fon) {
  page = PAGE_ALARMES;
  alarmeMenuOuvert = true;
  editionAlarme = false;
  seuilAlarmeEnEdition = false;
  delaiEnEdition = false;
  alarmeChampSelection = 0;
  alertesSelection = 0;
  byte l = ligneDeFonctionAlarme(fon);
  if (l == 255) {                       // fonction inactive : simple liste
    alarmeInstrumentSelection = 0;
    premiereLigneAlarmes = 0;
    dessinerPageAlarmes();
    return;
  }
  alarmeInstrumentSelection = l;
  premiereLigneAlarmes = 0;
  while (yLigneAlarme(l) < 0 && premiereLigneAlarmes < l) premiereLigneAlarmes++;
  editionAlarme = true;                 // la fiche s'ouvre toute seule
  dessinerPageAlarmes();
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
    bool posAt = seuilPosAtteint(i);
    uint16_t bg = sel ? C_SELECT : C_PANNEAU;
    tft.fillRoundRect(4, y, 232, HAUT_LIGNE - 2, 4, bg);
    // v72q : pastille d'etat — ROUGE = suivie (negatif), BLEU = suivie
    // positive, GRIS = non suivie (positive ou non).
    tft.fillRect(10, y + 8, 8, 8, en ? ((courant->seuilPosMasque & (1UL << i)) ? C_BLEU : C_ROUGE) : C_GRIS);
    tft.drawRect(10, y + 8, 8, 8, C_LIGNE);
    char nom[12], un[6];
    lireNomInstrument(i, nom, sizeof(nom));
    lireUniteInstrument(i, un, sizeof(un));
    tft.setTextSize(2);
    // v72q : nom rouge si seuil depasse, bleu si seuil positif depasse,
    // sinon blanc — sur toutes les pages.
    tft.setTextColor(sel ? C_SEL_TXT : (decl ? C_ROUGE : (posAt ? C_BLEU : C_BLANC)), bg);
    tft.setCursor(26, y + 5);
    int maxC = (140 - 26) / 12;
    int lon = (int)strlen(nom);
    for (int c = 0; c < lon && c < maxC; c++) tft.print(nom[c]);
    char v[10];
    dtostrf(valeurInstrument(i), 1, decimalesInstrument(i), v);
    tft.setTextSize(1);
    tft.setCursor(148, y + 9);
    tft.setTextColor(sel ? C_SEL_TXT : (!en ? C_GRIS : (decl ? C_ROUGE : (posAt ? C_BLEU : C_BLANC))), bg);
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
    // v72r : saut de page SYMETRIQUE en remontee — la selection finit EN BAS
    // de la fenetre (la descente, elle, la met EN HAUT). Avant, la remontee
    // ne defilait qu'une ligne par crang, beaucoup plus lente.
    byte deb = alarmeInstrumentSelection;
    int h = (deb == 0) ? HAUT_LIGNE0 : HAUT_LIGNE;
    while (deb > 0) {
      byte prec = deb - 1;
      int hp = (prec == 0) ? HAUT_LIGNE0 : HAUT_LIGNE;
      if (h + hp > 182) break;
      h += hp;
      deb = prec;
    }
    premiereLigneAlarmes = deb;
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
    byte i = fonctionAlarmeTri(k);        // Index reel (liste triee, v72q)
    int v10 = (int)lround(valeurInstrument(i) * 10.0f);
    // v72q : l'empreinte suit aussi le seuil positif (nom/valeur en bleu)
    uint8_t etat = ((courant->alarmesMasque >> i) & 1) | (enAlerte(i) ? 2 : 0)
                 | (seuilPosAtteint(i) ? 4 : 0);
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
  // v72q : rouge si seuil depasse, bleu si seuil positif depasse, sinon blanc
  tft.setTextColor(enAlerte(i) ? C_ROUGE
                   : (seuilPosAtteint(i) ? C_BLEU : C_BLANC), C_PANNEAU);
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
  // v72h : 5 champs (POSITIF ajoute), lignes de 19 px pour rester dans la carte
  const char* labels[5] = {"Surveillance", "Declenchement", "Seuil", "Positif", "Retour"};
  for (byte k = 0; k < 5; k++) {
    int y = 122 + k * 19;
    bool pointe = (k == alarmeChampSelection);
    uint16_t bg = pointe ? C_SELECT : C_PANNEAU;
    tft.fillRoundRect(12, y, 216, 17, 3, bg);
    tft.setTextSize(1);
    tft.setTextColor(pointe ? C_SEL_TXT : C_BLANC, bg);
    tft.setCursor(18, y + 5);
    tft.print(labels[k]);
    tft.setTextColor(pointe ? C_SEL_TXT : C_JAUNE, bg);
    tft.setCursor(143, y + 5);
    if (k == 0)      tft.print((courant->alarmesMasque & (1UL << i)) ? F("ON") : F("OFF"));
    else if (k == 1) tft.print((courant->seuilBasMasque & (1UL << i)) ? F("SOUS LE SEUIL") : F("AU-DESSUS"));
    else if (k == 2) { dtostrf(courant->seuilAlarme[i] / 10.0f, 1, 1, v); tft.print(v); tft.print(' '); tft.print(un); }
    else if (k == 3) tft.print((courant->seuilPosMasque & (1UL << i)) ? F("OUI") : F("NON"));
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
  if (champ > 4 || !editionAlarme) return;
  byte i = fonctionDeLigneAlarme(alarmeInstrumentSelection);
  int y = 122 + champ * 19;
  bool pointe = (champ == alarmeChampSelection);
  uint16_t bg = pointe ? C_SELECT : C_PANNEAU;
  const char* labels[5] = {"Surveillance", "Declenchement", "Seuil", "Positif", "Retour"};
  tft.fillRoundRect(12, y, 216, 17, 3, bg);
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
  } else if (champ == 3) tft.print((courant->seuilPosMasque & (1UL << i)) ? F("OUI") : F("NON"));
  else                   tft.print(F("RETOUR LISTE"));
}

void dessinerValeurFicheAlarme() {
  if (!editionAlarme) return;
  byte i = fonctionDeLigneAlarme(alarmeInstrumentSelection);
  char v[18], un[6];
  dtostrf(valeurInstrument(i), 1, decimalesInstrument(i), v);
  lireUniteInstrument(i, un, sizeof(un));
  tft.fillRect(12, 82, 210, 22, C_PANNEAU);
  tft.setTextSize(2);
  // v72q : rouge si seuil depasse, bleu si seuil positif depasse, sinon blanc
  tft.setTextColor(enAlerte(i) ? C_ROUGE
                   : (seuilPosAtteint(i) ? C_BLEU : C_BLANC), C_PANNEAU);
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
  else if (confirmation == CONF_RESET_J)    { tft.setCursor(29, 88); tft.print(F("Vider journal ?")); }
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
      sousMenu = true;               // v71 : fleche seule (pas de texte "OUVRIR")
    } else if (it.type == T_ACTION) {
      if (it.action == changerTheme) {
        char* src = (char*)pgm_read_word(&NOM_THEMES[themeActuel]);
        strncpy_P(valeur, src, sizeof(valeur) - 1);
        valeur[sizeof(valeur) - 1] = 0;
      }
      else if (it.action == demanderReset1 || it.action == demanderReset2)
        strcpy(valeur, "RESET");
      sousMenu = true;               // v71 : TOUTES les actions -> meme fleche '>'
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
  // v71 : icone devant chaque ligne du menu REGLAGES, texte decale a droite
  bool icone = (m == &mReglages && i < nbM);
  if (icone)
    dessinerIconeReglages((byte)i, 12, y + 10, selection ? C_SEL_TXT : C_TURQ, fond);
  if (!estInfo)
    dessinerTexteDefilant(icone ? 30 : 15, y + 13, icone ? 105 : 120, nom,
                          selection ? C_SEL_TXT : C_BLANC, fond);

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

// v70 : logo d'une page quelconque (le selecteur de pages l'affiche devant
// chaque nom). dessinerIconePage() reste le raccourci pour la page courante.
// v71 : logos manquants du selecteur de pages.
// Maison = ACCUEIL ; cloche = ALERTES EN COURS (le triangle reste le logo
// de la page ALARMES/reglages, pour bien les distinguer).
void dessinerIconeAccueil(int x, int y, uint16_t c) {
  tft.fillTriangle(x + 12, y, x, y + 10, x + 24, y + 10, c);   // toit
  tft.fillRect(x + 3, y + 10, 18, 10, c);                      // corps
  tft.fillRect(x + 17, y + 1, 3, 6, c);                        // cheminee
}

void dessinerIconeCloche(int x, int y, uint16_t c) {
  tft.fillRect(x + 10, y, 4, 3, c);                            // anse
  tft.fillCircle(x + 12, y + 9, 7, c);                         // corps
  tft.fillRect(x + 5, y + 9, 15, 6, c);
  tft.fillRect(x + 3, y + 15, 19, 3, c);                       // bord
  tft.fillCircle(x + 12, y + 20, 2, c);                        // battant
}

void dessinerIconePageIdx(byte p, int x, int y, uint16_t c) {
  switch (p) {
    case PAGE_ALARMES: dessinerIconeAlarme(x, y, C_ROSE);    break;
    case PAGE_ALERTES: dessinerIconeCloche(x, y, C_ROSE);    break;
    case PAGE_ACCUEIL: dessinerIconeAccueil(x, y, C_MENTHE); break;
    case PAGE_MODE:    dessinerIconeMode(x, y, C_MENTHE);    break;
    case PAGE_INSTR:   dessinerIconeGauge(x, y, C_TURQ);     break;
    case PAGE_INFOS:   dessinerIconeInfo(x, y, C_MENTHE);    break;
    case PAGE_JOURNAL: dessinerIconeJournal(x, y, C_MENTHE); break;
    default:           dessinerIconeEngrenage(x, y, C_JAUNE); break;
  }
}

void dessinerIconePage(int x, int y, uint16_t c) {
  dessinerIconePageIdx((byte)page, x, y, c);
}

// v72d : icônes FINES 12x12 sur mesure, uniquement pour le sélecteur de
// pages (les grandes icônes du bandeau restent inchangées). Le paramètre
// "fond" sert a masquer proprement (jauge, trou de l'engrenage).
void dessinerIconePageMini(byte p, int x, int y, uint16_t c, uint16_t fond) {
  switch (p) {
    case PAGE_ACCUEIL:                        // maison fine
      tft.drawTriangle(x + 6, y, x + 1, y + 5, x + 11, y + 5, c);
      tft.drawLine(x + 2, y + 5, x + 2, y + 11, c);
      tft.drawLine(x + 10, y + 5, x + 10, y + 11, c);
      tft.drawFastHLine(x + 2, y + 11, 9, c);
      tft.fillRect(x + 5, y + 7, 3, 5, c);    // porte
      break;
    case PAGE_ALARMES:                        // triangle d'alerte fin
      tft.drawTriangle(x + 6, y + 1, x, y + 11, x + 12, y + 11, c);
      tft.drawLine(x + 6, y + 4, x + 6, y + 8, c);
      tft.drawPixel(x + 6, y + 10, c);
      break;
    case PAGE_ALERTES:                        // cloche fine
      tft.fillRect(x + 5, y, 2, 2, c);        // anse
      tft.drawCircle(x + 6, y + 6, 4, c);
      tft.drawFastHLine(x + 2, y + 9, 9, c);  // bord
      tft.drawPixel(x + 6, y + 11, c);        // battant
      break;
    case PAGE_MODE:                           // boussole fine
      tft.drawCircle(x + 6, y + 6, 5, c);
      tft.drawLine(x + 3, y + 9, x + 9, y + 3, c);
      tft.drawPixel(x + 6, y + 6, c);
      break;
    case PAGE_INSTR:                          // jauge fine (demi-cercle)
      tft.drawCircle(x + 6, y + 6, 5, c);
      tft.fillRect(x, y + 6, 13, 6, fond);    // moitie basse masquee
      tft.drawLine(x + 6, y + 6, x + 9, y + 2, c);
      break;
    case PAGE_INFOS:                          // "i"
      tft.fillRect(x + 5, y + 1, 2, 2, c);
      tft.fillRect(x + 5, y + 5, 2, 6, c);
      break;
    case PAGE_JOURNAL:                        // livre fin
      tft.drawRect(x + 1, y + 1, 10, 10, c);
      tft.drawFastVLine(x + 6, y + 1, 11, c); // dos du livre
      break;
    case NB_PAGES:                            // v72m : PLEIN ECRAN (4 fleches)
      tft.drawRect(x + 4, y + 4, 5, 4, c);    // petit cadre central
      tft.drawLine(x + 1, y + 1, x + 4, y + 4, c);
      tft.drawLine(x + 11, y + 1, x + 8, y + 4, c);
      tft.drawLine(x + 1, y + 10, x + 4, y + 7, c);
      tft.drawLine(x + 11, y + 10, x + 8, y + 7, c);
      break;
    default:                                  // REGLAGES : engrenage fin
      tft.drawCircle(x + 6, y + 6, 4, c);
      tft.drawFastVLine(x + 6, y, 2, c);
      tft.drawFastVLine(x + 6, y + 10, 2, c);
      tft.drawFastHLine(x, y + 6, 2, c);
      tft.drawFastHLine(x + 10, y + 6, 2, c);
      tft.drawPixel(x + 2, y + 2, c);
      tft.drawPixel(x + 10, y + 2, c);
      tft.drawPixel(x + 2, y + 10, c);
      tft.drawPixel(x + 10, y + 10, c);
      tft.fillCircle(x + 6, y + 6, 2, fond);  // trou central
      break;
  }
}

// ===========================================================================
//  v72f : NAVIGATEUR DE FONCTIONS PLEIN ECRAN.
//  Ouverture : clic long depuis l'ACCUEIL (sans alarme), ou nouvelle ligne
//  tout en bas du selecteur de pages (alarme ou pas). Une PAGE PAR FONCTION
//  des groupes principal + secondaire : valeur en grand, seuil, etat de
//  l'alarme, moyennes, min/max. L'encodeur passe d'une page a l'autre.
//  Clic simple -> retour a l'ACCUEIL ; double-clic -> selecteur dedie.
// ===========================================================================

// Construit la liste des pages : fonctions du groupe principal (dans l'ordre
// memorise), puis du groupe secondaire (dans l'ordre), sans doublon.
static void ajouterPagesGroupe(uint32_t masque, const uint8_t* ordre, byte nbRangs) {
  masque &= courant->masqueFonctions;
  for (byte i = 0; i < nbRangs && foncNbPages < 40; i++) {
    byte ins = ordre[i];
    if (ins >= NB_FONCTIONS || !(masque & (1UL << ins))) continue;
    bool deja = false;
    for (byte k = 0; k < foncNbPages; k++) if (foncPage[k] == ins) deja = true;
    if (!deja) foncPage[foncNbPages++] = ins;
  }
  for (byte i = 0; i < NB_FONCTIONS && foncNbPages < 40; i++)
    if (masque & (1UL << i)) {
      bool deja = false;
      for (byte k = 0; k < foncNbPages; k++) if (foncPage[k] == i) deja = true;
      if (!deja) foncPage[foncNbPages++] = i;
    }
}

void construirePagesFonctions() {
  foncNbPages = 0;
  ajouterPagesGroupe(masqueAccueil[modeActuel],  ordreAccueil[modeActuel],  4);
  ajouterPagesGroupe(masqueAccueil2[modeActuel], ordreAccueil2[modeActuel], 8);
  if (foncBrowseSel >= foncNbPages) foncBrowseSel = 0;
}

void ouvrirNavigateurFonctions() {
  fermerEcrans();                       // ferme pickers/menus/popups
  construirePagesFonctions();
  modeEcran = EM_FONCBROWSE;
  foncBrowseSel = 0;
  foncPickerSel = 0;
  foncPickerFenetre = 0;
}

// v72m : SELECTEUR DE PAGES DEDIE au navigateur (restaure). La ligne PLEIN
// ECRAN du selecteur principal y mene, le double-clic de la page fonction y
// revient, et son propre double-clic ramene au selecteur principal.
void ouvrirFoncPicker() {
  if (!foncNbPages) construirePagesFonctions();
  // v73b : la couche dessous est figee a l'ouverture : ouvert depuis le
  // navigateur, le clic y reviendra ; sinon on rentre a EM_PAGE.
  foncSousNavigateur = (modeEcran == EM_FONCBROWSE);
  modeEcran = EM_FONCPICKER;
  foncPickerSel = (foncBrowseSel < foncNbPages) ? foncBrowseSel : 0;
  foncPickerFenetre = 0;
  ajusterFenetreFoncPicker();
}

// v72h : BARRE DE PROGRESSION grande taille de la page fonction. Meme
// logique que la barre des cartes de l'accueil (remplie vers le seuil) avec
// le marqueur BLEU du seuil positif a l'extremite.
void dessinerBarreFonction(byte ins, int x, int y, int w, int h) {
  float seuil = courant->seuilAlarme[ins] / 10.0f;
  float v = valeurInstrument(ins);
  bool seuilHaut = !(courant->seuilBasMasque & (1UL << ins));
  bool surveille = (courant->alarmesMasque & (1UL << ins)) != 0;
  bool posActif = (courant->seuilPosMasque & (1UL << ins)) != 0;
  uint16_t coul = enAlerte(ins) ? C_ROUGE
                : (seuilPosAtteint(ins) ? C_BLEU
                : (surveille ? C_ORANGE_FIXE : C_BLEU_BARRE));
  float ratio = 0.0f;
  if (seuil > 0.0f && v > 0.0f) {
    ratio = seuilHaut ? (v / seuil) : (seuil / v);
    ratio = constrain(ratio, 0.0f, 1.0f);
  }
  int remplie = (int)(ratio * w + 0.5f);
  if (remplie < 1) remplie = 1;
  tft.fillRect(x, y, w, h, C_LIGNE);
  tft.fillRect(x, y, remplie, h, coul);
  if (posActif) tft.fillRect(x + w - 2, y - 1, 2, h + 2, C_BLEU);
}

// v72m : heure en GRAND au-dessus de la carte de la page fonction (plus de
// bandeau). Rafraichie a chaque passe, complete ou non (1 fois par seconde).
void majHeurePageFonction() {
  char hs[9];
  snprintf(hs, sizeof(hs), "%02u:%02u:%02u", (unsigned)d.heure, (unsigned)d.minute, (unsigned)d.seconde);
  tft.fillRect(0, 0, 152, 34, C_NUIT);
  tft.setTextSize(3);
  tft.setTextColor(C_BLANC, C_NUIT);
  tft.setCursor(10, 6);
  tft.print(hs);
}

// Page PLEIN ECRAN d'une fonction — v72h : refonte graphique dans le style
// des CARTES de l'accueil principal (panneau arrondi, bord d'alerte, barre
// de progression, MIN/MAX, moyennes), avec plus d'espacement.
// complet=false : ne redessine que la valeur + la barre (1 fois par seconde).
void dessinerPageFonction(bool complet) {
  if (foncNbPages == 0) {               // aucune fonction -> boite aux lettres
    dessinerEcranSansFonctions();
    return;
  }
  byte ins = foncPage[foncBrowseSel];
  appliquerTheme(themeActuel);
  tft.setFont(NULL);
  bool alerte = enAlerte(ins);
  bool pos = seuilPosAtteint(ins);
  bool surveille = (courant->alarmesMasque & (1UL << ins)) != 0;
  bool posActif = (courant->seuilPosMasque & (1UL << ins)) != 0;
  if (complet) {
    tft.fillScreen(C_NUIT);
    dessinerCarresDroite();           // v72m : plus de bandeau, juste les carres
    // --- Carte principale, style accueil, bords 8..232 / 40..218 ---
    tft.fillRoundRect(8, 40, 224, 178, 7, C_PANNEAU);
  }
  majHeurePageFonction();             // v72m : heure en grand, a chaque passe
  // Le cadre suit l'etat d'alerte meme entre deux rafraichissements complets
  tft.drawRoundRect(8, 40, 224, 178, 7, alerte ? C_ROUGE : C_LIGNE);
  char us[8];
  lireUniteInstrument(ins, us, sizeof(us));
  float v = valeurInstrument(ins);
  // --- L1 : NOM de la fonction (grand) + seuil a droite -------------
  // v72s : le nom manquait ; il est quasiment aussi grand que la valeur et
  // suit la couleur de la fonction (rouge alerte, bleu positif, blanc).
  if (complet) {
    char nom[12];
    lireNomInstrument(ins, nom, sizeof(nom));
    tft.setTextSize(2);
    tft.setTextColor(alerte ? C_ROUGE : (pos ? C_BLEU : C_BLANC), C_PANNEAU);
    tft.setCursor(14, 44);
    int lon = (int)strlen(nom);
    for (int c = 0; c < lon && c < 10; c++) tft.print(nom[c]);
    char ss[10];
    dtostrf(courant->seuilAlarme[ins] / 10.0f, 1, decimalesInstrument(ins), ss);
    bool sous = (courant->seuilBasMasque & (1UL << ins)) != 0;
    tft.setTextSize(1);
    tft.setTextColor(C_ORANGE, C_PANNEAU);
    tft.setCursor(146, 49);
    tft.print(F("SEUIL "));
    tft.print(sous ? F("<") : F(">"));
    tft.print(ss); tft.print(us);
  }
  // --- L2 : grande valeur + unite, sur FOND NOIR (v72s : contraste maximal,
  // comme les petits ecriteaux des moyennes) ---
  tft.fillRect(14, 64, 212, 44, C_NUIT);
  char vs[12];
  dtostrf(v, 1, decimalesInstrument(ins), vs);
  tft.setTextSize(4);
  // v72q : rouge si seuil depasse, bleu si seuil positif depasse, sinon blanc
  tft.setTextColor(alerte ? C_ROUGE : (pos ? C_BLEU : C_BLANC), C_NUIT);
  tft.setCursor(16, 66);
  tft.print(vs);
  tft.setTextSize(2);
  tft.setTextColor(C_GRIS, C_NUIT);
  tft.setCursor(tft.getCursorX() + 4, 82);
  tft.print(us);
  // --- L3 : barre de progression + MIN / MAX, sur FOND NOIR (v72s) ---
  tft.fillRect(14, 112, 212, 12, C_NUIT);
  dessinerBarreFonction(ins, 16, 114, 208, 8);
  char mm[40];
  construireMinMaxTxt(ins, mm, sizeof(mm));
  tft.fillRect(14, 126, 212, 10, C_NUIT);
  tft.setTextSize(1);
  tft.setTextColor(C_GRIS, C_NUIT);
  tft.setCursor(16, 128);
  tft.print(mm);
  if (!complet) return;
  // --- L4 : moyennes 1min / 30min / 3h (3 boites espacees) ---
  static const char* LB[3] = {"1MIN", "30MIN", "3H"};
  for (byte f = 0; f < 3; f++) {
    int x = 14 + f * 72;
    tft.fillRoundRect(x, 140, 68, 32, 4, C_NUIT);
    tft.drawRoundRect(x, 140, 68, 32, 4, C_LIGNE);
    tft.setTextSize(1);
    tft.setTextColor(C_MENTHE, C_NUIT);
    tft.setCursor(x + 6, 144);
    tft.print(LB[f]);
    tft.setTextSize(2);
    tft.setTextColor(C_BLANC, C_NUIT);
    tft.setCursor(x + 6, 156);
    if (moyenneDispo(ins, f)) {
      char ms[10];
      dtostrf(lireMoyenne(ins, f), 1, decimalesInstrument(ins), ms);
      tft.print(ms);
    } else {
      tft.print(F("---"));
    }
  }
  // --- L5 : etat de l'alarme et du seuil positif, sur FOND NOIR (v72s) ---
  tft.fillRect(14, 176, 212, 24, C_NUIT);
  tft.setTextSize(1);
  tft.setTextColor(surveille ? C_VERT_FIXE : C_ROSE, C_NUIT);
  tft.setCursor(16, 178);
  tft.print(F("ALARME "));
  tft.print(surveille ? F("ACTIVEE") : F("DESACTIVEE"));
  tft.setTextColor(posActif ? C_BLEU : C_GRIS, C_NUIT);
  tft.setCursor(16, 190);
  tft.print(F("POSITIF "));
  if (posActif) {
    tft.print(F("OUI ("));
    tft.print((courant->seuilBasMasque & (1UL << ins)) ? F("AU-DESSUS") : F("SOUS"));
    tft.print(F(" LE SEUIL)"));
  } else {
    tft.print(F("NON"));
  }
  // --- Pied : indicateur de page uniquement (v72s : indications de clic
  // supprimees, inutiles) ---
  tft.setTextSize(2);
  tft.setTextColor(C_BLANC, C_PANNEAU);
  tft.setCursor(182, 202);
  tft.print(foncBrowseSel + 1); tft.print('/'); tft.print(foncNbPages);
}

// --- Selecteur de pages DEDIE au navigateur (restaure v72m) ------------
void ajusterFenetreFoncPicker() {
  while (foncPickerSel < foncPickerFenetre) foncPickerFenetre--;
  while (foncPickerSel > foncPickerFenetre + 7) foncPickerFenetre++;
}

void dessinerLigneFoncPicker(byte i) {
  if (i >= foncNbPages) return;
  int y = 34 + i * 24 - foncPickerFenetre * 24;
  bool sel = (i == foncPickerSel);
  uint16_t bg = sel ? C_SELECT : C_PANNEAU;
  tft.fillRoundRect(7, y, 226, 20, 4, bg);
  if (sel) tft.drawRoundRect(7, y, 226, 20, 4, C_JAUNE);
  byte ins = foncPage[i];
  // pastille du groupe : vert = principal, orange = secondaire
  bool vert = (masqueAccueil[modeActuel] & (1UL << ins)) != 0;
  tft.fillRoundRect(12, y + 3, 20, 14, 3, vert ? C_VERT_FIXE : C_ORANGE_FIXE);
  tft.setTextSize(1);
  tft.setTextColor(0x0000, vert ? C_VERT_FIXE : C_ORANGE_FIXE);
  tft.setCursor(19, y + 7);
  tft.print(i + 1);
  char nom[14];
  lireNomInstrument(ins, nom, sizeof(nom));
  tft.setTextColor(sel ? C_SEL_TXT : C_BLANC, bg);
  tft.setCursor(42, y + 7);
  tft.print(nom);
  float v = valeurInstrument(ins);
  char vs[10];
  dtostrf(v, 0, decimalesInstrument(ins), vs);
  // v72q : rouge si seuil depasse, bleu si seuil positif depasse, sinon blanc
  tft.setTextColor(enAlerte(ins) ? C_ROUGE
                   : (seuilPosAtteint(ins) ? C_BLEU : C_BLANC), bg);
  tft.setCursor(168, y + 7);
  tft.print(vs);
}

void dessinerFoncPicker() {
  appliquerTheme(themeActuel);
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  // v72s : bandeau standard des autres menus (logo + heure + titre PETIT),
  // plus de gros texte ni de numero a gauche.
  dessinerBandeau(TT_PAGEECRAN, dessinerIconePage, C_BLANC);
  byte premier = foncPickerFenetre;
  for (byte i = premier; i < foncNbPages && i < premier + 8; i++)
    dessinerLigneFoncPicker(i);
}

void dessinerMenuFond() {
  appliquerTheme(themeActuel);
  tft.setFont(NULL);
  if (veilleEcran) { dessinerVeilleEcran(); return; }   // v71 : ecran d'attente
  if (confirmation != CONF_NONE) { dessinerConfirmation(); return; }
  if (popupMemoire) { dessinerPopupMemoire(); return; }   // correctif v59
  if (modeEcran == EM_PAGEPICKER) { dessinerSelectionPagePrincipale(); return; }
  if (modeEcran == EM_HOMEPICKER) { dessinerPickerAccueil(); return; }
  if (modeEcran == EM_JOURNAL_REGLAGES) { dessinerJournalReglages(); return; }   // v72u
  if (modeEcran == EM_FONCPICKER) { dessinerFoncPicker(); return; }         // v72m : selecteur dedie
  if (modeEcran == EM_FONCBROWSE) { dessinerPageFonction(true); return; }   // v72f
  if (modeEcran == EM_MAREE) { dessinerMaree(); return; }           // v70 : CALCUL DE MAREE
  if (!profondeur && page == PAGE_ALERTES) { dessinerPageAlertes(); return; }
  if (!profondeur && page == PAGE_ALARMES) { dessinerPageAlarmes(); return; }
  if (!profondeur && page == PAGE_ACCUEIL) { dessinerAccueil(); return; }
  if (!profondeur && page == PAGE_JOURNAL) { dessinerJournal(); return; }
  dessinerBandeau((const char*)pgm_read_word(&menuActuel()->titre), dessinerIconePage, C_BLANC);
  dessinerCorpsMenu();
}

void dessinerMenu() {
  dessinerMenuFond();
  // v65 : la popup d'alarme s'affiche sur TOUTES les pages, y compris ALERTES.
  if (!ecranNoir && confirmation == CONF_NONE && popupAlarmeVisible())
    dessinerPopUpAlarme();
}

// ===========================================================================
//  SECTION CALCUL DE MAREE (v70) — page INFOS A BORD.
//  Methode des DOUZIEMES : l'utilisateur saisit 4 cases (heure + hauteur de
//  la PM/BM de reference, heure + hauteur de la maree opposee). Le tableau
//  des 12 intervalles se remplit tout seul : heure, hauteur, douzieme courant
//  et vitesse estimee du courant (regle des sixiemes : courant max ~ marnage/3).
//  La saisie vit dans le bloc memoire (EEPROM globale, tampon tournant) :
//  elle survit au redemarrage sans user la memoire.
// ===========================================================================
void ouvrirMaree() {
  modeEcran = EM_MAREE;
  mareeChamp = 0;
  mareeEdition = false;
}

void effacerMareeDepuisMenu() {
  effacerMaree();                    // bloc memoire : EEPROM remise a zero
  if (modeEcran == EM_MAREE) { mareeEdition = false; dessinerMaree(); }
}

// Les 4 cases de saisie, en grille 2 x 2 sous la barre d'entete.
void dessinerChampMaree(byte c) {
  if (c > 3) return;
  const int XM[2] = {4, 123};
  int x = XM[c & 1], y = (c < 2) ? 38 : 64;
  bool sel = (c == mareeChamp), edit = sel && mareeEdition;
  uint16_t bg = edit ? C_ORANGE_FIXE : (sel ? C_SELECT : C_PANNEAU);
  tft.fillRoundRect(x, y, 113, 22, 4, bg);
  tft.drawRoundRect(x, y, 113, 22, 4, edit ? C_ROUGE : (sel ? C_JAUNE : C_LIGNE));
  tft.setTextSize(1);
  char vs[8];
  if (c == 0) {                        // Heure PM/BM de reference
    tft.setTextColor(edit ? 0x0000 : (sel ? C_SEL_TXT : C_BLANC), bg);
    tft.setCursor(x + 7, y + 7);
    tft.print(F("REF"));
    snprintf(vs, sizeof(vs), "%02u:%02u", (unsigned)maree.hRef, (unsigned)maree.mRef);
    tft.setCursor(x + 63, y + 7);
    tft.print(vs);
  } else if (c == 1) {                 // Hauteur de reference
    tft.setTextColor(edit ? 0x0000 : (sel ? C_SEL_TXT : C_BLANC), bg);
    tft.setCursor(x + 7, y + 7);
    tft.print(F("HAUT"));
    dtostrf(maree.hRef10 / 10.0f, 1, 1, vs);
    tft.setCursor(x + 55, y + 7);
    tft.print(vs); tft.print(F(" m"));
  } else if (c == 2) {                 // Heure de la maree opposee
    tft.setTextColor(edit ? 0x0000 : (sel ? C_SEL_TXT : C_BLANC), bg);
    tft.setCursor(x + 7, y + 7);
    tft.print(F("OPP"));
    snprintf(vs, sizeof(vs), "%02u:%02u", (unsigned)maree.hOpp, (unsigned)maree.mOpp);
    tft.setCursor(x + 63, y + 7);
    tft.print(vs);
  } else {                             // Hauteur opposee
    tft.setTextColor(edit ? 0x0000 : (sel ? C_SEL_TXT : C_BLANC), bg);
    tft.setCursor(x + 7, y + 7);
    tft.print(F("HAUT"));
    dtostrf(maree.hOpp10 / 10.0f, 1, 1, vs);
    tft.setCursor(x + 55, y + 7);
    tft.print(vs); tft.print(F(" m"));
  }
}

// Le tableau des 12 intervalles : hauteur, douzieme du moment, courant.
void dessinerTableMaree() {
  tft.fillRect(0, 90, 240, 146, C_NUIT);
  tft.setTextSize(1);
  tft.setTextColor(C_MENTHE, C_NUIT);
  tft.setCursor(8, 91);
  tft.print(F("TABLEAU (DOUZIEMES + COURANT)"));
  tft.drawFastHLine(6, 100, 228, C_LIGNE);

  bool saisieOK = (maree.hRef10 > 0 || maree.hOpp10 > 0);
  if (!saisieOK) {
    tft.setTextColor(C_GRIS, C_NUIT);
    tft.setCursor(26, 118);
    tft.print(F("REMPLISSEZ LES 4 CASES :"));
    tft.setCursor(26, 132);
    tft.print(F("heure + hauteur des 2 marees"));
    return;
  }

  int tRef = (int)maree.hRef * 60 + maree.mRef;
  int tOpp = (int)maree.hOpp * 60 + maree.mOpp;
  int T = tOpp - tRef;
  if (T <= 0) T += 1440;               // Maree opposee le lendemain
  if (T < 60) T = 360;                 // Garde-fou (saisie incoherente)
  bool montante = maree.hOpp10 > maree.hRef10;
  float marn = (maree.hOpp10 > maree.hRef10)
             ? (maree.hOpp10 - maree.hRef10) / 10.0f
             : (maree.hRef10 - maree.hOpp10) / 10.0f;
  float vmax = marn / 3.0f;            // Regle des sixiemes : courant max ~ m/3
  // Cumul des douziemes a la fin de chaque intervalle (demi-heures etalees),
  // stocke en DIXIEMES de douzieme (FLASH) ; idem pour le rythme.
  static const int8_t CUM10[12] PROGMEM = {5,15,30,45,55,60,65,75,90,105,115,120};
  static const int8_t TAUX10[12] PROGMEM = {5,10,15,15,10,5,5,10,15,15,10,5};
  char l[30], hs[8], vs[8], ds[8], ks[8];
  for (byte i = 0; i < 12; i++) {
    int y = 102 + i * 11;
    // Heure de fin de l'intervalle i (repartie sur la vraie duree T)
    int t = (tRef + (int)((long)T * (i + 1) / 12)) % 1440;
    snprintf(hs, sizeof(hs), "%02d:%02d", t / 60, t % 60);
    // Hauteur : ref +/- marnage * cumul
    float cum = pgm_read_byte(&CUM10[i]) / 120.0f;
    float h = maree.hRef10 / 10.0f + (montante ? marn * cum : -marn * cum);
    if (h < 0) h = 0;
    dtostrf(h, 1, 2, vs);
    // Douzieme courant (rythme de l'intervalle)
    float tx = pgm_read_byte(&TAUX10[i]) / 10.0f;
    if (tx == (float)(int)tx) snprintf(ds, sizeof(ds), "%d/12", (int)tx);
    else { dtostrf(tx, 1, 1, ds); strcat(ds, "/12"); }
    // Vitesse du courant a cet instant (etales aux PM/BM)
    float v = vmax * tx / 3.0f;
    dtostrf(v, 1, 1, ks);
    snprintf(l, sizeof(l), "%s  %sm %s %snd", hs, vs, ds, ks);
    bool enCours = (i == 0);           // 1er intervalle = depart de la maree
    tft.setTextColor(enCours ? C_JAUNE : C_BLANC, C_NUIT);
    tft.setCursor(8, y + 1);
    tft.print(l);
  }
}

void dessinerMaree() {
  appliquerTheme(themeActuel);
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_MAREE, dessinerIconeInfo, C_MENTHE);
  for (byte c = 0; c < 4; c++) dessinerChampMaree(c);
  dessinerTableMaree();
  dessinerAide(F("Clic: modifier | Tourner: case/valeur"));
}

// Reglage d'une case : heures par pas de 5 min, hauteurs par pas de 0,1 m.
void ajusterValeurMaree(byte c, int crans) {
  if (c == 0 || c == 2) {
    int total = (c == 0 ? (int)maree.hRef * 60 + maree.mRef
                        : (int)maree.hOpp * 60 + maree.mOpp);
    total = (total + crans * 5) % 1440;
    if (total < 0) total += 1440;
    if (c == 0) { maree.hRef = total / 60; maree.mRef = (total % 60) / 5 * 5; }
    else        { maree.hOpp = total / 60; maree.mOpp = (total % 60) / 5 * 5; }
  } else {
    int16_t &h10 = (c == 1) ? maree.hRef10 : maree.hOpp10;
    h10 = constrain((int)(h10 + crans), 0, 200);   // 0,0 a 20,0 m
  }
}

// ===========================================================================
//  SECTION PAGE JOURNAL DE BORD (v63) : VIDE pour le moment.
//  L'ancien journal de bord (categories, champs, saisies, 64 records EEPROM)
//  est entierement supprime. La page recevra plus tard une nouvelle
//  interface dediee (journal.h accueille deja le journal des alarmes).
// ===========================================================================
// ===========================================================================
//  v72t : JOURNAL DE BORD — tableau des 8 tranches de 3 h de la journee
//  affichee (0-3, 3-6, ... 21-24), avec les alarmes NEGATIVES (rouge) et les
//  depassements POSITIFS (bleu) horodates dans chaque tranche. Page de
//  lecture : la rotation fait toujours defiler les pages ; un CLIC revient
//  aux jours precedemment enregistres (jusqu'au plus ancien), puis revient
//  a aujourd'hui.
// ===========================================================================
byte journalJourAffiche = 0;           // 0 = journee en cours

static void dessinerTrancheJournal(byte t, int y) {
  char lbl[8];
  snprintf(lbl, sizeof(lbl), "%02u-%02u", (unsigned)(t * 3), (unsigned)(t * 3 + 3));
  tft.setTextSize(1);
  tft.setTextColor(C_GRIS, C_NUIT);
  tft.setCursor(6, y);
  tft.print(lbl);
  int x = 40;
  // Plus ancienne d'abord (ordre chronologique dans la tranche)
  for (byte p = 0; p < 2; p++) {
    byte nb = p ? journalPositifNombre() : journalAlarmesNombre();
    for (byte k = nb; k > 0; k--) {
      const EntreeJournal& e = p ? journalPositifEntree(k - 1) : journalAlarmesEntree(k - 1);
      byte j = e.jour ? e.jour : d.jour;
      if ((e.heure / 3) != t) continue;
      if (journalJourAffiche == 0 ? (j != d.jour) : (j != journalJourAffiche)) continue;
      char nom[12], v[8];
      bool ok = (e.fon >= 0 && e.fon < (int)NB_FONCTIONS);
      if (ok) {
        lireNomInstrument((byte)e.fon, nom, sizeof(nom));
        dtostrf(e.val10 / 10.0f, 1, decimalesInstrument((byte)e.fon), v);
      } else {
        snprintf(nom, sizeof(nom), "CALE");
        dtostrf(e.val10 / 10.0f, 1, 1, v);
      }
      int lon = (int)(strlen(nom) + strlen(v) + 2);
      if (x + lon * 6 > 236) return;             // tranche pleine
      tft.setTextColor(p ? C_BLEU : C_ROUGE, C_NUIT);
      tft.setCursor(x, y);
      tft.print(nom); tft.print(' '); tft.print(v);
      x += lon * 6 + 6;
    }
  }
  if (t < 7) tft.drawFastHLine(4, y + 15, 232, C_LIGNE);
}

void dessinerJournal() {
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_JOURNAL, dessinerIconeJournal, C_MENTHE);
  tft.setTextSize(1);
  tft.setTextColor(C_MENTHE, C_NUIT);
  tft.setCursor(10, 38);
  if (journalJourAffiche == 0) {
    tft.print(F("AUJOURD'HUI "));
    tft.print((unsigned)d.jour); tft.print('/');
    tft.print((unsigned)d.mois);
  } else {
    tft.print(F("LE "));
    tft.print((unsigned)journalJourAffiche); tft.print('/');
    tft.print((unsigned)d.mois);
  }
  for (byte t = 0; t < 8; t++) dessinerTrancheJournal(t, 52 + t * 21);
  dessinerAide(journalJourAffiche ? F("Clic: reglages | Tourner: pages")
                                  : F("Clic: reglages | Tourner: pages"));
}

// ---------------------------------------------------------------------------
//  v72u : SOUS-MENU (PROVISOIRE) DU JOURNAL DE BORD — le clic simple ouvre un
//  petit menu : navigation dans les jours + emplacement pour les futurs
//  reglages de la page. Double-clic ou RETOUR pour le fermer.
// ---------------------------------------------------------------------------
static byte journalJourLePlusAncien() {
  byte plusAncien = d.jour;
  for (byte i = 0; i < journalAlarmesNombre(); i++) {
    byte j = journalAlarmesEntree(i).jour;
    if (j && j < plusAncien) plusAncien = j;
  }
  for (byte i = 0; i < journalPositifNombre(); i++) {
    byte j = journalPositifEntree(i).jour;
    if (j && j < plusAncien) plusAncien = j;
  }
  return plusAncien;
}

void dessinerLigneJournalReglages(byte k) {
  static const char* LIGNES[JOURNAL_REGLAGES_LIGNES] = {
      "JOUR PRECEDENT", "JOUR SUIVANT", "REGLAGES : A VENIR", "RETOUR"};
  int y = 60 + k * 28;
  bool sel = (k == journalReglagesSel);
  tft.fillRect(8, y - 6, 224, 22, sel ? C_BLANC : C_NUIT);
  tft.setTextSize(1);
  tft.setTextColor(sel ? C_NUIT : (k == 2 ? C_GRIS : C_BLANC),
                   sel ? C_BLANC : C_NUIT);
  tft.setCursor(16, y + 4);
  tft.print(LIGNES[k]);
}

void dessinerJournalReglages() {
  appliquerTheme(themeActuel);
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_JOURNAL, dessinerIconeJournal, C_MENTHE);
  for (byte k = 0; k < JOURNAL_REGLAGES_LIGNES; k++) dessinerLigneJournalReglages(k);
}

static void validerJournalReglages() {
  switch (journalReglagesSel) {
    case 0: {                                    // JOUR PRECEDENT
      byte plusAncien = journalJourLePlusAncien();
      if (journalJourAffiche == 0) {
        if (plusAncien < d.jour) journalJourAffiche = plusAncien;
      } else if (journalJourAffiche <= plusAncien) {
        journalJourAffiche = 0;                  // retour a aujourd'hui
      } else {
        journalJourAffiche--;                    // jour plus recent
      }
      modeEcran = EM_PAGE;
      dessinerJournal();
      break;
    }
    case 1: {                                    // JOUR SUIVANT
      if (journalJourAffiche) {
        journalJourAffiche =
            (byte)(journalJourAffiche + 1 >= d.jour ? 0 : journalJourAffiche + 1);
        modeEcran = EM_PAGE;
        dessinerJournal();
      }
      break;
    }
    case 2:                                      // provisoire : rien a regler
      break;
    default:                                     // RETOUR
      modeEcran = EM_PAGE;
      dessinerJournal();
      break;
  }
}

// v72u : EMPREINTE PAR TRANCHE — le tableau complet ne clignote plus. Une
// tranche n'est effacee/redessinee que si SON contenu a change.
static uint16_t empreinteTrancheJournal(byte t) {
  uint16_t h = (uint16_t)(journalJourAffiche * 31 + d.jour * 17 + t * 7 + 5);
  for (byte i = 0; i < journalAlarmesNombre(); i++) {
    const EntreeJournal& e = journalAlarmesEntree(i);
    if ((e.heure / 3) != t) continue;
    h = (uint16_t)(h * 31 + e.heure + e.minute + e.val10 + (uint16_t)(uint8_t)e.fon * 7 + e.jour * 11);
  }
  for (byte i = 0; i < journalPositifNombre(); i++) {
    const EntreeJournal& e = journalPositifEntree(i);
    if ((e.heure / 3) != t) continue;
    h = (uint16_t)(h * 31 + e.heure + e.minute + e.val10 + (uint16_t)(uint8_t)e.fon * 13 + e.jour * 17 + 1);
  }
  return h;
}

// Rafraichissement 1 Hz : redessin SEULEMENT des tranches modifiees.
void majJournalBord() {
  static uint16_t empreintes[8] = {0, 0, 0, 0, 0, 0, 0, 0};
  static bool pretes = false;
  if (!pretes) {
    for (byte t = 0; t < 8; t++) empreintes[t] = empreinteTrancheJournal(t);
    pretes = true;
    return;
  }
  for (byte t = 0; t < 8; t++) {
    uint16_t h = empreinteTrancheJournal(t);
    if (h == empreintes[t]) continue;
    empreintes[t] = h;
    int y = 52 + t * 21;
    tft.fillRect(0, y - 2, 240, 19, C_NUIT);   // tranche seule + son separateur
    dessinerTrancheJournal(t, y);
  }
}

// ===========================================================================
//  SECTION LISTE DE FONCTIONS (Reglages) : toutes les fonctions du systeme,
//  chacune ON ou OFF. Une fonction OFF disparaît du menu INSTRUMENTS et de
//  la liste d'ALARMES (et cesse d'etre surveillee).
// ===========================================================================
// v61 : la liste de fonctions utilise EXACTEMENT la geometric des sous-menus
// (5 lignes de 38 px) et la meme regle de saut de selection.
// ===========================================================================
//  SECTION RAFRAICHISSEMENTS LENTS
// ===========================================================================
void rafraichirInfosModifiees() {
  if (modeEcran == EM_MAREE) return;               // v70 : l'ecran maree est statique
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
  // v65 : la popup d'alarme remplace la barre d'en-tete : AUCUN rafraichissement
  // du bandeau ni des badges tant qu'elle est visible (elle est au-dessus de tout).
  // v73b : tout ecran autre que les pages normales (y compris maree et
  // sous-menu du journal, oublies avant) bloque les textes defilants.
  if (ecranNoir || confirmation != CONF_NONE || popupMemoire || modeEcran != EM_PAGE
      || popupAlarmeVisible() || veilleEcran) return;

  // v62/v63 : badge page — flash violet apres un clic / changement de page,
  // et CLIGNOTEMENT tant que le bouton est maintenu (retour visuel de la
  // pression longue). Ce bloc passe AVANT les retours precoces : le badge
  // doit aussi clignoter sous la popup d'alarme et sur la page ALERTES.
  static bool badgeEtaitFlash = false;
  bool badgeFlash = badgeEnFlash() || boutonPresse;
  if (badgeFlash || badgeEtaitFlash) { appliquerPaletteActive(); dessinerBadgeMemoire(); }
  badgeEtaitFlash = badgeFlash;

  // v64 : PLUS de scrolling de titre. Le bandeau est statique : on ne le
  // rafraichit que si la minute a change (heure) ou si l'etat de selection
  // du titre a change (entree/sortie de sous-menu).
  static byte derniereMinute = 0xFF;
  static bool dernierSelTitre = false;
  bool selTitre = (profondeur == 0 && !alarmeMenuOuvert);
  if (d.minute != derniereMinute || selTitre != dernierSelTitre) {
    derniereMinute = d.minute;
    dernierSelTitre = selTitre;
    appliquerPaletteActive();
    dessinerTitreBandeau(titreBandeauCourant());
  }

  if (page == PAGE_ALERTES && !profondeur) return;
  appliquerPaletteActive();

  if (!profondeur && page == PAGE_ACCUEIL) {
    if (alerteNonAffichee()) return;
    for (byte i = 0; i < 4; i++) {
      int8_t ins = insCellule(i);
      if (ins < 0 || ins >= NB_FONCTIONS) continue;
      char nom[12];
      lireNomInstrument((byte)ins, nom, sizeof(nom));
      // v72c : geometrie des cellules 60 px (x = i*60 + 4, y = 186) — les
      // anciennes coordonnees dessinaient le nom EN DOUBLE, superpose.
      dessinerTexteDefilant(i * 60 + 4, 186, 52, nom, C_GRIS, C_PANNEAU);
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
      // v71 : respecter le decalage des icones du menu REGLAGES (sinon le
      // texte revient sur l'icone a chaque rafraichissement).
      int xn = 15, wn = 120;
      if (m == &mReglages && i < nbM) {
        xn = 30; wn = 105;
        dessinerIconeReglages((byte)i, 12, y + 10, selection ? C_SEL_TXT : C_TURQ, fondL);
      }
      dessinerTexteDefilant(xn, y + 13, wn, nomBuf, selection ? C_SEL_TXT : C_BLANC, fondL);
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
    // v72e : ligne ORDRE remontee en 3e position (entre Periode et Selection)
    tft.setCursor(10, y + 3); tft.print(F("Ordre"));
    tft.setTextColor(sel ? C_SEL_TXT : (ordreSel ? C_JAUNE : C_GRIS), bg);
    tft.setCursor(150, y + 3);
    if (ordreSel)
      tft.print(F("ENCOURS"));
    else
      tft.print(F("CLIC"));
  } else if (i == 3) {
    tft.setCursor(10, y + 3); tft.print(F("Selection :"));
    tft.setTextColor(sel ? C_SEL_TXT : (groupeVert ? C_VERT_FIXE : C_ORANGE_FIXE), bg);
    tft.setCursor(150, y + 3);
    tft.print(groupeVert ? F("Principale") : F("Secondaire"));
  } else if (i == 4) {
    // v72 : activation de la fonction survolee (ligne sous Principale/Secondaire)
    tft.setCursor(10, y + 3); tft.print(F("Activation :"));
    tft.setTextColor(sel ? C_SEL_TXT : (pickerActiverMode ? C_VERT_FIXE : C_ROSE), bg);
    tft.setCursor(150, y + 3);
    tft.print(pickerActiverMode ? F("ACTIVEE") : F("DESACTIVEE"));
  } else if (i == PICKER_NB_LIGNES - 3) {
    tft.setTextColor(sel ? C_SEL_TXT : C_VERT_FIXE, bg);
    tft.setCursor(10, y + 3);
    tft.print(F(">>> TOUT ACTIVER <<<"));
  } else if (i == PICKER_NB_LIGNES - 2) {
    tft.setTextColor(sel ? C_SEL_TXT : C_ROSE, bg);
    tft.setCursor(10, y + 3);
    tft.print(F(">>> TOUT DESACTIVER <<<"));
  } else if (i == PICKER_NB_LIGNES - 1) {
    tft.setTextColor(sel ? C_SEL_TXT : C_ORANGE, bg);
    tft.setCursor(10, y + 3);
    tft.print(F("< RETOUR"));
  } else {
    byte ins = i - 5;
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
    } else {
      // v72c : numeros d'ordre affiches EN PERMANENCE (vert = principal,
      // orange = secondaire). Pendant un reglage d'ordre, seules les cases
      // deja placees par CE reglage montrent leur numero (jaune).
      const uint8_t* ordre;
      if (ordreSel) {
        if ((ordreSel == 1 && dansVert) || (ordreSel == 2 && dansOrange)) {
          ordre = (ordreSel == 1) ? ordreAccueil[modeActuel] : ordreAccueil2[modeActuel];
          for (byte k = 0; k < ordreCpt; k++) {
            if (ordre[k] == ins) {
              tft.setTextColor(sel ? C_SEL_TXT : C_JAUNE, bg);
              tft.setCursor(203, y + 3);
              tft.print(char('1' + k));
              break;
            }
          }
        }
      } else {
        for (byte k = 0; k < 8; k++) {           // v72e : orange = 8 rangs (vert : 4)
          if (k < 4 && dansVert && ordreAccueil[modeActuel][k] == ins) {
            tft.setTextColor(sel ? C_SEL_TXT : C_VERT_FIXE, bg);
            tft.setCursor(203, y + 3);
            tft.print(char('1' + k));
            break;
          }
          if (k < 8 && dansOrange && ordreAccueil2[modeActuel][k] == ins) {
            tft.setTextColor(sel ? C_SEL_TXT : C_ORANGE_FIXE, bg);
            tft.setCursor(203, y + 3);
            tft.print(char('1' + k));
            break;
          }
        }
      }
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
  tft.print(F("LISTE FONCTION"));
  dessinerBadgeMemoire();
  for (byte i = homePickerFenetre; i < homePickerFenetre + PICKER_VISIBLES && i < PICKER_NB_LIGNES; i++)
    dessinerLignePickerAccueil(i);
}

// v70 : chaque ligne du selecteur affiche le LOGO de la page devant son nom.
// v72f : 9 lignes — les 8 pages + une ligne FONCTIONS tout en bas qui ouvre
// le navigateur de fonctions plein ecran (alarme retentissante ou pas).
void dessinerLigneSelectionPage(byte i) {
  int y = 42 + i * 20;
  bool sel = (i == pagePickerSelection);
  uint16_t bg = sel ? C_SELECT : C_PANNEAU;
  tft.fillRoundRect(7, y, 226, 18, 4, bg);
  if (sel) tft.drawRoundRect(7, y, 226, 18, 4, C_JAUNE);
  dessinerIconePageMini(i, 12, y + 3, sel ? C_SEL_TXT : C_MENTHE, bg);   // v72d : icônes fines
  tft.setTextSize(1);
  if (i >= NB_PAGES) {                    // v72f : la ligne du bas
    tft.setTextColor(sel ? C_SEL_TXT : C_ORANGE_FIXE, bg);
    tft.setCursor(32, y + 5);
    tft.print(F("PLEIN ECRAN"));
    tft.setTextColor(sel ? C_SEL_TXT : C_GRIS, bg);
    tft.setCursor(212, y + 5);
    tft.print(F(">"));
    return;
  }
  char np[14];
  lireTextePGM(NOMS_PAGES, i, np, sizeof(np));
  tft.setTextColor(sel ? C_SEL_TXT : C_BLANC, bg);
  tft.setCursor(32, y + 5);
  tft.print(np);
  tft.setTextColor(sel ? C_SEL_TXT : C_GRIS, bg);
  tft.setCursor(212, y + 5);
  tft.print(i + 1);
}

void dessinerSelectionPagePrincipale() {
  appliquerTheme(themeActuel);
  tft.setFont(NULL);
  tft.fillScreen(C_NUIT);
  dessinerBandeau(TT_CHOIXP, 0, 0);
  for (byte i = 0; i <= NB_PAGES; i++) dessinerLigneSelectionPage(i);   // v72f : + FONCTIONS
  tft.setTextColor(C_GRIS, C_NUIT);
  tft.setCursor(8, 228);
  tft.print(F("Tourner : choisir | Clic : valider"));
}
