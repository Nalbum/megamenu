// ============================================================================
//  BLOC INTERFACE - declarations
//  Tout ce qui dialogue avec l'utilisateur : menus + navigation + affichage.
//  L'etat de navigation (page courante, selections) vit ici aussi.
//  INTERDITS : toucher a l'EEPROM directement (passer par memoire),
//  calculer une alarme (passer par capteurs).
// ============================================================================
#ifndef TIKI_INTERFACE_H
#define TIKI_INTERFACE_H

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "memoire.h"

// ---- Broches et vitesse de l'ecran (le seul materiel vu par l'interface) --
const byte TFT_DC  = 9;
const byte TFT_RST = 8;
const byte TFT_BLK = 10;    // Retroeclairage : pilote par le .ino (energie)
#define VITESSE_SPI 4000000

// ---- Couleurs FIXES (identiques dans tous les themes, format RVB565) ------
#define C_JAUNE       0xFFE0
#define C_VERT        0x07E0
#define C_ROUGE       0xF800
#define C_ORANGE_FIXE 0xFD20
// v72i : couleurs ADAPTEES au theme (lisibilite) — posees par appliquerTheme :
// claires sur fond sombre, foncees sur fond clair.
extern uint16_t C_GRIS;        // Textes secondaires
extern uint16_t C_VERT_FIXE;   // Vert d'etat (alarme activee, pastilles)
extern uint16_t C_BLEU_BARRE;  // Barre sans surveillance

extern Adafruit_ST7789 tft;

// ---- THEMES ----------------------------------------------------------------
extern uint16_t C_NUIT, C_PANNEAU, C_LIGNE, C_BLANC, C_TURQ, C_MENTHE,
                C_ORANGE, C_ROSE, C_BLEU, C_SELECT, C_SEL_TXT;
extern int8_t themeActuel;
extern const char* const NOM_THEMES[] PROGMEM;
void appliquerTheme(byte t);
void appliquerPaletteActive();
void chargerTheme();
void sauverTheme();
void changerTheme();

// ---- MOTEUR DE MENUS -------------------------------------------------------
enum Type { T_SOUS, T_BASCULE, T_NOMBRE, T_INFO, T_ACTION, T_CHOIX };

struct Menu;                 // Declaration anticipee : Item pointe vers Menu

struct Item {
  Type type;                  // 1er champ : ordre impose aux macros
  const char* nom;
  int8_t* val;
  int mini, maxi, pas;
  const float* info;
  const char* unite;
  const Menu* sous;
  void (*action)();
  const char* const* noms;
  byte divi;                  // v62 : diviseur d'affichage (10 -> "1,5") ; 0 = brut
};
struct Menu {
  const char* titre;
  const Item* items;
  byte nb;                    // Calcule par la macro : l'affichage suit tout seul
};

#define SOUS(n,m)         {T_SOUS, n, 0, 0, 0, 0, 0, 0, &m, 0, 0}
#define BASCULE(n,v)      {T_BASCULE, n, &v, 0, 1, 1, 0, 0, 0, 0, 0}
#define REL(n,r)          BASCULE(n, relaisInternes[r])
#define NOMBRE(n,v,a,b,p) {T_NOMBRE, n, &v, a, b, p, 0, 0, 0, 0, 0}
// v62 : NOMBRE avec diviseur d'affichage (d). Ex : valeur 15, d=10 -> "1,5".
// Les autres macros laissent ce champ a 0 (initialisation partielle C).
#define NOMBRED(n,v,a,b,p,d) {T_NOMBRE, n, &v, a, b, p, 0, 0, 0, 0, 0, d}
#define INFO(n,v,un,dec)  {T_INFO, n, 0, 0, 0, dec, &v, un, 0, 0, 0}
#define CHOIX(n,v,l)      {T_CHOIX, n, &v, 0, (int)(sizeof(l)/sizeof(*l))-1, 1, 0, 0, 0, 0, l}
#define ACTION(n,f)       {T_ACTION, n, 0, 0, 0, 0, 0, 0, 0, f, 0}
// v61b : les tables de menus vivent en FLASH (PROGMEM) pour economiser la
// RAM du Mega (l'avertissement "memoire disponible faible"). Ne JAMAIS lire
// un champ d'un Menu directement : passer par itemMenu() / nbItemsMenu(),
// qui copient dans un scratch, ou par pgm_read_xxx.
#define MENU(id, titre, ...) \
  const Item id##_i[] PROGMEM = { __VA_ARGS__ }; \
  const Menu id PROGMEM = { titre, id##_i, (byte)(sizeof(id##_i)/sizeof(Item)) };

extern const char* const NOM_MODE[] PROGMEM;
extern const char* const NOM_POMPE[] PROGMEM;
extern const char* const NOM_FEUX[] PROGMEM;
extern const char* const NOM_ECL[] PROGMEM;
extern const char* const NOM_VEILLE[] PROGMEM;
extern const char* const NOM_SILENCE[] PROGMEM;
extern const char* const NOM_PERIODES_GRAPPE[] PROGMEM;
extern const char* const NOMS_PAGES[] PROGMEM;
extern const byte PICKER_NB_LIGNES, PICKER_VISIBLES;   // picker affich. accueil
#define JOURNAL_REGLAGES_LIGNES 4               // sous-menu du journal de bord
extern const char TT_VEILLE[], TT_NAV[], TT_CONF[], TT_MODE[], TT_INSTR[],
                 TT_HORLOGE[], TT_ECRAN[], TT_SON[], TT_REGL[], TT_ALARMES[],
                 TT_ALERTES[], TT_INFOS[], TT_JOURNAL[], TT_CHOIXP[],
                 TT_BOUTON[], TT_MAREE[], T_PACCUEIL[];
extern const Menu* const PAGES[] PROGMEM;
extern const int NB_PAGES;

const Menu* menuActuel();
int8_t* valeurItem(const Item& it);   // Rebascule un pointeur vers le profil actif

// Moteur "dynamique" : le menu INSTRUMENTS n'affiche que les fonctions
// actives de la Liste de fonctions (masqueFonctions, bloc memoire).
byte nbItemsMenu(const Menu* m);      // Nombre de lignes reel du menu
const Item* itemMenu(const Menu* m, byte i); // Ligne i (copie en RAM, scratch)
byte fonctionVisible(byte k);         // Index reel du k-ieme instrument actif

// ---- ETAT DE NAVIGATION ------------------------------------------------------
// Ordre des pages (v61) : ALERTES juste derriere ALARMES -> depuis l'ACCUEIL,
// une rotation a gauche tombe directement sur la page ALERTES.
enum { PAGE_ALARMES = 0, PAGE_ALERTES, PAGE_ACCUEIL, PAGE_MODE, PAGE_INSTR,
       PAGE_INFOS, PAGE_JOURNAL, PAGE_REGLAGES };

enum ConfirmType { CONF_NONE, CONF_RESET1, CONF_RESET2, CONF_RESET_J, CONF_VEILLE_OFF, CONF_ALARME_OFF, CONF_ALARME_ON };
extern ConfirmType confirmation;
extern int confirmSelection;
enum PendingKind { PENDING_AUCUN, PENDING_RECLIC, PENDING_SON_ALARME };
extern PendingKind pendingAction;
extern int pendingLigne;

extern int  page;
extern int  profondeur;
extern const Menu* pile[5];
extern byte idx[5];
extern bool edition;
extern bool ecranNoir;             // Veille : QUE le retroeclairage s'eteint
extern bool veilleDemandee;
extern bool veilleEcran;           // v71 : veille 1 = ecran d'attente anime
// v71 : les delais de veille sont REGLABLES (voir mEcran) :
//  - veille1 : ecran de veille anime, table MS_VEILLE1 (TIKI26.ino) ;
//  - veille  : extinction totale, EN PLUS, table MS_VEILLE2 (5 s..5 min).
extern bool pageSpecialActive;
extern bool popupMemoire;
extern byte popupMemoireSelection;
extern byte pagePickerSelection, pickerSelection;
extern byte homePickerFenetre;            // Fenetre du picker accueil (36 lignes)
extern bool groupeVert;
extern bool pickerActiverMode;      // v72 : ligne Activation (ACTIVEE/DESACTIVEE)
extern byte ordreSel, ordreCpt;     // v72 : mode ORDRE en cours + cases placees
extern bool confirmRaz;             // v75b : confirmation TOUT DESACTIVER en attente
extern unsigned long confirmRazMs;  // v75b : echeance de la confirmation
void construireListePicker();       // v75b : familles -> lignes du picker
byte fonctionDeLigne(byte r);       // v75b : ligne -> fonction (255 = titre)
int8_t familleDeLigne(byte r);      // v75b : ligne -> famille (-1 = aucune)
const char* nomFamille(int8_t f);   // v75b : nom du titre de famille
extern byte indexGrappe;
extern unsigned long tGrappe;
extern int8_t instrumentsAccueil[4];
extern int8_t instrumentsAccueil2[4];
extern bool forceAccueil;
extern bool alarmeMenuOuvert, editionAlarme, seuilAlarmeEnEdition, delaiEnEdition;
extern byte alarmeInstrumentSelection, alarmeChampSelection, premiereLigneAlarmes;
extern const byte HAUT_LIGNE0, HAUT_LIGNE;
byte nbLignesAlarmes();                   // Liste d'alarmes : lignes dynamiques
byte fonctionDeLigneAlarme(byte ligne);   // Ligne -> index reel de fonction
byte ligneDeFonctionAlarme(byte fon);     // Index reel -> ligne (255 si absente)

// ---- NAVIGATION --------------------------------------------------------------
void fermerEcrans();
void bip(int ms, int vol, int freq);      // Buzzer (implementation dans le .ino)
void bipMultiple(byte n);                 // v72u : n petits bips rapides (clic x1, double x2, long x4)
void apercuSon(int8_t* val);              // v63 : ecoute immediate d'un reglage son
void flashBadge();                        // v62 : feedback visuel sur le badge page
extern unsigned long tFlashBadge;
extern bool boutonPresse;                 // v63 : bouton physique maintenu (blink badge)
void couperEcran();
void ouvrirPopupMemoire(int ligne);
void switcherVersMemoire(byte n);
void appliquerActionDifferee();
void ouvrirConfigurationAccueil();
void demanderReset1();
void demanderReset2();
void demanderResetJournal();   // v63 : vide le journal des alarmes (confirmation)
bool modificationVerrouillee(const Item& it, int8_t* val);
void chargerInstrumentsAccueil();
void actionClic();
void actionTourner(int crans);

// ---- SONS : durees FIXES (v67, plus reglables dans le menu) -----------------
// Hierarchie garantie par construction : clic < double-clic < clic long.
// Pour changer les durees : une seule ligne a modifier ici.
// v72u : le double-clic et le clic long jouent le MEME petit clic que le
// clic simple (x2 et x4) — seul clicMs reste reglable dans REGLAGES > SON,
// avec l'alarme (champs clicMs/alrmDuree de la memoire EEPROM).

// ---- DESSIN : primitives + popups -------------------------------------------
void dessinerAide(const __FlashStringHelper* texte);
void dessinerBandeau(const char* titre, void (*icone)(int, int, uint16_t), uint16_t coulIcone);
void dessinerBadgeMemoire();
void dessinerTriangleAlerte();
// v72c : veille 1 — ecran d'attente STATIQUE (grand logo TIKI 26 Wharram)
void dessinerVeilleEcran();
void dessinerTexteDefilant(int x, int y, byte largeurMax, const char* texte,
                           uint16_t coul, uint16_t fond);
// v64 : l'heure et le titre du bandeau (statique, PLUS de scrolling).
void dessinerTitreBandeau(const char* titre);
void dessinerIconeAlarme(int x, int y, uint16_t c);
void dessinerIconeMode(int x, int y, uint16_t c);
void dessinerIconeGauge(int x, int y, uint16_t c);
void dessinerIconeInfo(int x, int y, uint16_t c);
void dessinerIconeJournal(int x, int y, uint16_t c);
void dessinerIconeEngrenage(int x, int y, uint16_t c);
void dessinerPopUpAlarme();
void dessinerPopUpVeille();               // v68 : alarme pendant la veille (centre)
extern bool veilleAlarme;                 // v68 : popup de veille active
void dessinerPopupMemoire();

// ---- DESSIN : pages completes ------------------------------------------------
void dessinerMenu();
void dessinerBateau();
void dessinerAccueil();
void majAccueil();
bool alerteNonAffichee();
void dessinerPageAlertes();
void majPageAlertes();
void majBandeauPositifAlertes();     // v72r : bandeau fin des depassements positifs
void dessinerPageAlarmes();
void dessinerListeAlarmes();
void dessinerLigneListeAlarme(byte ligne, int y);
int  yLigneAlarme(byte l);
void majListeAlarmes();
void majSyntheseAlarmes();
void dessinerCompteurAlarmes();
void dessinerChampAlarme(byte champ);
void dessinerValeurFicheAlarme();
void dessinerAideFicheAlarme();
void dessinerConfirmation();
void dessinerLigne(int i);
// v73b : les ecrans superposes sont UN SEUL mode (plus 6 booleens a combiner
// dans dessinerMenuFond, actionClic, actionTourner, fermerEcrans et le .ino).
// Un seul ecran actif a la fois ; EM_PAGE = les pages du menu principal.
enum : byte {
  EM_PAGE = 0,          // pages du menu principal (page / profondeur)
  EM_PAGEPICKER,        // selecteur de pages
  EM_HOMEPICKER,        // liste des fonctions de l'accueil
  EM_MAREE,             // ecran CALCUL DE MAREE
  EM_JOURNAL_REGLAGES,  // sous-menu provisoire du journal de bord
  EM_FONCBROWSE,        // page fonction plein ecran
  EM_FONCPICKER         // selecteur dedie des pages plein ecran
};
extern byte modeEcran;
extern bool foncSousNavigateur;       // selecteur dedie ouvert sur le navigateur

// v70 : la page INFOS A BORD est un vrai menu ; le calcul de maree est un
// ecran dedie (saisie 4 cases + tableau des douziemes + courant).
void ouvrirMaree();                       // ACTION du menu INFOS
void dessinerMaree();

// v72f : NAVIGATEUR DE FONCTIONS PLEIN ECRAN (ligne PLEIN ECRAN du
// selecteur de pages ; le double-clic ouvre le selecteur dedie).
extern byte foncBrowseSel, foncPickerSel;
void ouvrirNavigateurFonctions();
void ouvrirFoncPicker();                  // v72m : selecteur dedie
void dessinerCarresDroite();              // v72m : 2 carres d'indication de droite
void dessinerPageFonction(bool complet);  // complet=false : valeur seule
void dessinerIconePageIdx(byte p, int x, int y, uint16_t c); // Logo d'une page
void dessinerIconePageMini(byte p, int x, int y, uint16_t c, uint16_t fond);
void dessinerEcranSansFonctions();        // page ACCUEIL sans fonction active
extern byte mareeChamp;                   // 0=h.ref 1=haut.ref 2=h.opp 3=haut.opp
extern bool mareeEdition;                 // Edition de la case marée selectionnee
void dessinerJournal();
void majJournalBord();               // v72t : rafraichi si le contenu change
extern byte journalReglagesSel;      // v72u : ligne choisie dans ce sous-menu
void dessinerJournalReglages();      // v72u
void dessinerLigneJournalReglages(byte k);  // v73c : une ligne du sous-menu
void validerJournalReglages();       // v73c : valide la ligne (defini en ui_journal.cpp)
void dessinerSelectionPagePrincipale();
void dessinerLigneSelectionPage(byte i);
void dessinerPickerAccueil();
void dessinerLignePickerAccueil(byte i);
void rafraichirInfosModifiees();
void majTextesDefilants();

// ---- Petits outils partagees -------------------------------------------------
inline byte compterBits(uint16_t v) { byte n = 0; while (v) { n += v & 1U; v >>= 1; } return n; }
inline byte compterBits32(uint32_t v) { byte n = 0; while (v) { n += v & 1UL; v >>= 1; } return n; }
inline byte compterBits64(uint64_t v) { byte n = 0; while (v) { n += v & 1ULL; v >>= 1; } return n; }
inline void lireTextePGM(const char* const* table, byte i, char* buf, byte n) {
  strncpy_P(buf, (const char*)pgm_read_word(&table[i]), n - 1);
  buf[n - 1] = 0;
}

#endif
