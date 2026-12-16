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
byte mareeChamp = 0;                      // 0=h.ref 1=haut.ref 2=h.opp 3=haut.opp
bool mareeEdition = false;                // Edition de la case selectionnee
byte homePickerFenetre = 0;                // Fenetre du picker accueil (63 lignes)
// v75b : 5 options + 8 TITRES de familles + 47 fonctions + 2 actions + retour
extern const byte PICKER_NB_LIGNES = NB_FONCTIONS + 16;
extern const byte PICKER_VISIBLES  = 15;
bool groupeVert = true;
bool pickerActiverMode = true;   // v72 : ligne "Activation" (ACTIVEE/DESACTIVEE)
byte ordreSel = 0;               // v72 : mode ORDRE en cours (0=non, 1=vert, 2=orange)
byte ordreCpt = 0;               // v72 : cases deja placees dans l'ordre
bool confirmRaz = false;         // v75b : confirmation "TOUT DESACTIVER"
unsigned long confirmRazMs = 0;

// ---- v75b : FAMILLES du picker — les 47 fonctions regroupees par theme ----
// La liste altere titres de familles (cliquables : active/desactive TOUTE la
// famille) et fonctions. Les indices de fonctions ne changent PAS (EEPROM,
// masques, ordres d'accueil et journal restent compatibles).
static const uint8_t FP_NAV[]     = {1,2,3,4,22,25,30,32,33,26};
static const uint8_t FP_COMPAS[]  = {23,24,34,35,36};
static const uint8_t FP_VENT[]    = {0,31,16,17,18};
static const uint8_t FP_MOTEUR[]  = {12,13,14,37,38,21};
static const uint8_t FP_ENERGIE[] = {6,7,9,15,27,10,11,28,29,8,39,40};
static const uint8_t FP_AC[]      = {41,42,43};
static const uint8_t FP_CONFORT[] = {5,19,20};
static const uint8_t FP_AIS[]     = {44,45,46};
struct FamillePicker { const char* nom; const uint8_t* fns; byte nb; };
static const FamillePicker FAMILLES_PICKER[] = {
  { "NAVIGATION",  FP_NAV,     10 },
  { "COMPAS",      FP_COMPAS,   5 },
  { "VENT/METEO",  FP_VENT,     5 },
  { "MOTEUR",      FP_MOTEUR,   6 },
  { "ENERGIE",     FP_ENERGIE, 12 },
  { "RESEAU 230V", FP_AC,       3 },
  { "CONFORT",     FP_CONFORT,  3 },
  { "AIS",         FP_AIS,      3 },
};
#define NB_FAMILLES_PICKER 8
byte lignesFonction[64];        // ligne picker -> fonction (255 = titre famille)
byte familleDeLigneTab[64];     // ligne picker -> famille (255 = aucune)
byte ligneDeFonctionTab[47];    // fonction -> ligne picker

void construireListePicker() {
  byte r = 5;
  for (byte f = 0; f < NB_FAMILLES_PICKER; f++) {
    lignesFonction[r] = 255; familleDeLigneTab[r] = f; r++;
    for (byte k = 0; k < FAMILLES_PICKER[f].nb; k++) {
      byte fn = FAMILLES_PICKER[f].fns[k];
      lignesFonction[r] = fn; familleDeLigneTab[r] = 255; ligneDeFonctionTab[fn] = r; r++;
    }
  }
}
byte fonctionDeLigne(byte r) {
  return (r >= 5 && r < PICKER_NB_LIGNES - 3) ? lignesFonction[r] : 255;
}
int8_t familleDeLigne(byte r) {
  return (r >= 5 && r < PICKER_NB_LIGNES - 3) ? (int8_t)familleDeLigneTab[r] : -1;
}
const char* nomFamille(int8_t f) {
  return (f >= 0 && f < NB_FAMILLES_PICKER) ? FAMILLES_PICKER[f].nom : "";
}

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
    if (courant->masqueFonctions & (1ULL << i)) {
      if (v == k) return i;
      v++;
    }
  }
  return 0;
}

byte nbItemsMenu(const Menu* m) {
  if (m == &mInstr) return compterBits64(courant->masqueFonctions);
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
  byte f = (i < compterBits64(courant->masqueFonctions)) ? fonctionVisible(i) : 0;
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
  reinitialiserHysteresis();     // v74a : les seuils changent de memoire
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
  confirmRaz = false;            // v75b : confirmation annulee a la reouverture
  construireListePicker();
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
  uint64_t masque = (groupeVert ? masqueAccueil[modeActuel] : masqueAccueil2[modeActuel])
                    & courant->masqueFonctions;
  // v72e : il faut au moins 2 fonctions selectionnees dans LE GROUPE VISE
  // (vert ou orange) pour lancer le reglage de l'ordre.
  if (compterBits64(masque) < 2) return;
  ordreSel = groupeVert ? 1 : 2;
  ordreCpt = 0;
  for (byte i = 0; i < NB_FONCTIONS; i++)        // selection = 1re case du groupe
    if (masque & (1ULL << i)) { pickerSelection = ligneDeFonctionTab[i]; break; }
  assurerFenetrePicker();
  dessinerPickerAccueil();
}

void clicOrdre() {
  byte ins = fonctionDeLigne(pickerSelection);
  if (ins == 255) return;                      // v75b : titre de famille -> rien
  uint32_t masque = (ordreSel == 1 ? masqueAccueil[modeActuel] : masqueAccueil2[modeActuel])
                    & courant->masqueFonctions;
  if (!(masque & (1ULL << ins))) return;
  uint8_t* ordre = (ordreSel == 1) ? ordreAccueil[modeActuel] : ordreAccueil2[modeActuel];
  byte maxSlot = (ordreSel == 1) ? 4 : 8;        // v72e : orange = 8 rangs
  for (byte k = 0; k < ordreCpt; k++)            // deja placee ? on ignore
    if (ordre[k] == ins) return;
  ordre[ordreCpt++] = ins;                       // le clic attribue le numero suivant
  byte nb = min(compterBits64(masque), maxSlot);
  sauverOrdreAccueil(ordreSel == 1);
  chargerInstrumentsAccueil();
  forceAccueil = true;

  // v72e : AVANCE AUTO du curseur vers la prochaine case libre (le curseur
  // "fait un pas" tout seul : on peut donc enchainer les clics 1,2,3...).
  // Et quand il ne reste qu'UNE case libre : l'avant-dernier clic la place
  // aussi (le dernier rang est connu) et la boucle se termine.
  byte restants = 0;                             // cases du groupe pas encore numérotées
  for (byte i = 0; i < NB_FONCTIONS; i++)
    if (masque & (1ULL << i)) {
      bool placee = false;
      for (byte k = 0; k < ordreCpt; k++) if (ordre[k] == i) placee = true;
      if (!placee && restants < 255) restants++;
    }
  if (ordreCpt >= nb) restants = 0;              // boucle complete
  if (restants == 1 && ordreCpt < nb) {          // avant-derniere -> derniere auto
    for (byte i = 0; i < NB_FONCTIONS; i++)
      if (masque & (1ULL << i)) {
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
    const byte zone = PICKER_NB_LIGNES - 8;      // 55 lignes de fonctions/titres
    for (byte step = 1; step <= zone; step++) {
      byte cand = 5 + ((pickerSelection - 5 + step) % zone);
      byte insC = fonctionDeLigne(cand);
      if (insC == 255) continue;
      if (!(masque & (1ULL << insC))) continue;
      bool placee = false;
      for (byte k = 0; k < ordreCpt; k++) if (ordre[k] == insC) placee = true;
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
static void remplirGroupeOrdonne(int8_t* dest, uint64_t masque, const uint8_t* ordre, byte nbRangs) {
  masque &= courant->masqueFonctions;
  uint64_t deja = 0;
  byte n = 0;
  for (byte i = 0; i < 4; i++) dest[i] = -1;
  for (byte i = 0; i < nbRangs && n < 4; i++) {    // 1) l'ordre memorise
    byte ins = ordre[i];
    if (ins >= NB_FONCTIONS) continue;
    if (!(masque & (1ULL << ins)) || (deja & (1ULL << ins))) continue;
    dest[n++] = (int8_t)ins; deja |= (1ULL << ins);
  }
  for (byte i = 0; i < NB_FONCTIONS && n < 4; i++) // 2) le reste, par indice
    if ((masque & (1ULL << i)) && !(deja & (1ULL << i))) { dest[n++] = (int8_t)i; deja |= (1ULL << i); }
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
      courant->masqueFonctions = 0xFFFFFFFFFFFFFFFFULL;
      marquerDirty();
      rafraichirPickerFonctions();
      return;
    }
    if (pickerSelection == PICKER_NB_LIGNES - 2) { // TOUT DESACTIVER
      // v75b : action destructive -> double clic (confirmation 4 s).
      if (confirmRaz && (long)(millis() - confirmRazMs) >= 0) confirmRaz = false;
      if (!confirmRaz) {
        confirmRaz = true;
        confirmRazMs = millis() + 4000;
        dessinerLignePickerAccueil(pickerSelection);
        return;
      }
      confirmRaz = false;
      courant->masqueFonctions = 0;
      masqueAccueil[modeActuel] = 0;
      masqueAccueil2[modeActuel] = 0;
      sauverMasqueAccueil();
      marquerDirty();
      rafraichirPickerFonctions();
      return;
    }
    // v75b : titre de famille = active/desactive TOUTE la famille
    int8_t fam = familleDeLigne(pickerSelection);
    if (fam >= 0) {
      bool aucuneActive = true;
      for (byte k = 0; k < FAMILLES_PICKER[fam].nb; k++)
        if (courant->masqueFonctions & (1ULL << FAMILLES_PICKER[fam].fns[k])) aucuneActive = false;
      for (byte k = 0; k < FAMILLES_PICKER[fam].nb; k++) {
        byte fn = FAMILLES_PICKER[fam].fns[k];
        if (aucuneActive) courant->masqueFonctions |= (1ULL << fn);
        else {
          courant->masqueFonctions &= ~(1ULL << fn);
          masqueAccueil[modeActuel]  &= ~(1ULL << fn);
          masqueAccueil2[modeActuel] &= ~(1ULL << fn);
        }
      }
      sauverMasqueAccueil();
      marquerDirty();
      rafraichirPickerFonctions();
      chargerInstrumentsAccueil();
      forceAccueil = true;
      return;
    }
    byte ins = fonctionDeLigne(pickerSelection);
    if (ins == 255) return;
    if (pickerActiverMode) {
      // Mode ACTIVEE : la fonction est activee puis bascule dans/hors du
      // groupe vise (vert si "Principale", orange si "Secondaire", 4 max).
      if (!(courant->masqueFonctions & (1ULL << ins))) {
        courant->masqueFonctions |= (1ULL << ins);
        marquerDirty();
      }
      uint64_t &mVise  = groupeVert ? masqueAccueil[modeActuel]  : masqueAccueil2[modeActuel];
      uint64_t &mAutre = groupeVert ? masqueAccueil2[modeActuel] : masqueAccueil[modeActuel];
      byte capacite = groupeVert ? 4 : 8;         // v72e : 8 selections en orange
      if (mVise & (1ULL << ins)) {
        mVise &= ~(1ULL << ins);
      } else {
        mAutre &= ~(1ULL << ins);
        if (compterBits64(mVise) < capacite) mVise |= (1ULL << ins);
      }
      sauverMasqueAccueil();
      sauverRotation();
    } else {
      // Mode DESACTIVEE : la fonction est desactivee et retiree des 2 groupes
      courant->masqueFonctions &= ~(1ULL << ins);
      masqueAccueil[modeActuel]  &= ~(1ULL << ins);
      masqueAccueil2[modeActuel] &= ~(1ULL << ins);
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
        courant->alarmesMasque ^= (1ULL << iFiche);
        marquerDirty();
        alarmeInstrumentSelection = ligneDeFonctionAlarme(iFiche);   // v72q : ligne reclassee
        dessinerChampAlarme(0);
      } else if (alarmeChampSelection == 1) {
        courant->seuilBasMasque ^= (1ULL << iFiche);
        marquerDirty();
        dessinerChampAlarme(1);
      } else if (alarmeChampSelection == 2) {
        seuilAlarmeEnEdition = !seuilAlarmeEnEdition;
        dessinerAideFicheAlarme();
      } else if (alarmeChampSelection == 3) {               // v72h : bascule POSITIF
        courant->seuilPosMasque ^= (1ULL << iFiche);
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
        byte insL = fonctionDeLigne(pickerSelection);
        bool libre = (insL != 255) && (masque & (1ULL << insL)) != 0;
        for (byte k = 0; k < ordreCpt && libre; k++)
          if (ordre[k] == insL) libre = false;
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
  tft.fillRect(62, 3, 120, 12, C_PANNEAU);         // zone heure + date + baro + tair
  tft.fillRect(62, 15, 116, 15, C_PANNEAU);        // zone titre
  tft.setTextSize(1);
  // v74c : la ligne du haut affiche TOUTES les donnees temps reel, comme
  // l'heure : heure (menthe), date (blanc), BARO (bleu), TAIR (gris).
  tft.setTextColor(C_MENTHE, C_PANNEAU);
  tft.setCursor(64, 5);
  char hb[8];
  snprintf(hb, sizeof(hb), "%02d:%02d", d.heure, d.minute);
  tft.print(hb);
  tft.setTextColor(C_BLANC, C_PANNEAU);
  tft.setCursor(97, 5);
  char jb[8];
  snprintf(jb, sizeof(jb), "%02d/%02d", (int)d.jour, (int)d.mois);
  tft.print(jb);
  tft.setTextColor(C_BLEU, C_PANNEAU);
  tft.setCursor(128, 5);
  char bb[8];
  snprintf(bb, sizeof(bb), "%dh", (int)lroundf(d.pAtmo));   // pression hPa
  tft.print(bb);
  tft.setTextColor(C_GRIS, C_PANNEAU);
  tft.setCursor(160, 5);
  tft.print((int)lroundf(d.tAir));                          // temperature
  tft.print((char)247);                                     // degre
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
      bool seuilHaut = !(courant->seuilBasMasque & (1ULL << (p - 1)));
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
static void ajouterPagesGroupe(uint64_t masque, const uint8_t* ordre, byte nbRangs) {
  masque &= courant->masqueFonctions;
  for (byte i = 0; i < nbRangs && foncNbPages < 40; i++) {
    byte ins = ordre[i];
    if (ins >= NB_FONCTIONS || !(masque & (1ULL << ins))) continue;
    bool deja = false;
    for (byte k = 0; k < foncNbPages; k++) if (foncPage[k] == ins) deja = true;
    if (!deja) foncPage[foncNbPages++] = ins;
  }
  for (byte i = 0; i < NB_FONCTIONS && foncNbPages < 40; i++)
    if (masque & (1ULL << i)) {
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
  bool seuilHaut = !(courant->seuilBasMasque & (1ULL << ins));
  bool surveille = (courant->alarmesMasque & (1ULL << ins)) != 0;
  bool posActif = (courant->seuilPosMasque & (1ULL << ins)) != 0;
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
  bool surveille = (courant->alarmesMasque & (1ULL << ins)) != 0;
  bool posActif = (courant->seuilPosMasque & (1ULL << ins)) != 0;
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
    bool sous = (courant->seuilBasMasque & (1ULL << ins)) != 0;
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
  // --- L4 : moyennes 1min / 12min / 3h (3 boites espacees, v75c : 12min) ---
  static const char* LB[3] = {"1MIN", "12MIN", "3H"};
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
    tft.print((courant->seuilBasMasque & (1ULL << ins)) ? F("AU-DESSUS") : F("SOUS"));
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
  bool vert = (masqueAccueil[modeActuel] & (1ULL << ins)) != 0;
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
  // rafraichit que si une donnee de la ligne du haut a change (v74c : date,
  // baro, tair — pas seulement la minute) ou si l'etat de selection du titre
  // a change (entree/sortie de sous-menu).
  static byte derniereMinute = 0xFF, dernierJour = 0xFF;
  static int dernierBaro = -32768, dernierTair = -32768;
  static bool dernierSelTitre = false;
  bool selTitre = (profondeur == 0 && !alarmeMenuOuvert);
  int baro = (int)lroundf(d.pAtmo), tair = (int)lroundf(d.tAir);
  if (d.minute != derniereMinute || d.jour != dernierJour ||
      baro != dernierBaro || tair != dernierTair ||
      selTitre != dernierSelTitre) {
    derniereMinute = d.minute;
    dernierJour = d.jour;
    dernierBaro = baro;
    dernierTair = tair;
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
