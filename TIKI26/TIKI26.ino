// ============================================================================
//  TIKI 26 - TABLEAU DE BORD - VERSION 63 (5 blocs)
//
//  BLOCS : TIKI26.ino  = materiel physique + orchestration (CE fichier)
//          interface.* = menus + navigation + tout l'affichage
//          capteurs.*  = donnees vivantes : mesures, moyennes, alarmes
//          memoire.*   = donnees gravees : EEPROM, profils, instantanes
//          journal.*   = journal des alarmes horodate (RAM, 10 entrees)
//
//  REGLES D'OR :
//   - seul memoire touche a l'EEPROM ;
//   - la mise en veille ne concerne QUE l'energie (retroeclairage) :
//     moyennes, alarmes, journal et relais continuent en arriere-plan.
// ============================================================================
#include <SPI.h>
#include <EEPROM.h>

#include "capteurs.h"
#include "memoire.h"
#include "interface.h"
#include "journal.h"
#include "i2c_capteurs.h"

// ============================================================================
//  MATERIEL PHYSIQUE : encodeur, bouton, buzzer, LED, relais, cales
//  (le chef d'orchestre est le seul a "toucher des fils")
// ============================================================================
const byte ENC_A = 3, ENC_B = 2, ENC_SW = 4;
const byte LED_R = 44, LED_V = 45, LED_B = 46;
const byte BUZZER = 5;
const byte CALE_BAB = 30, CALE_TRI = 31;

// v69 : PLUS AUCUN I2C. Les expandeurs MCP23017 et l'ecriture des relais
// sont supprimes : aucun relais n'est branche sur ce Mega, et le pilotage
// physique sera un jour confié a un AUTRE Arduino (le relais[] calcule ci-
// dessous reste pret a lui etre transmis par le lien serie/I2C a definir).

const bool LED_ANODE_COMMUNE = false;  // Cablage de la LED RVB
const int  PAS_PAR_CRAN      = 4;      // 4 impulsions encodeur = 1 cran

// v74b : I2C 20 (SDA) / 21 (SCL) = DS3231 (0x68) + BMP180 (0x77).
// Serial1 (18/19) est RESERVEE au futur lien inter-Arduino (relais) : ne
// rien y brancher. RTC SQW/32K non utilisees par le logiciel (cablees
// 24/25 par prudence, elles peuvent aussi rester librement deconnectees).

// v71 : DOUBLE VEILLE REGLABLE (reglages > ECRAN) :
//  - veille1 : ecran de veille ANIME, apres 10 s..5 min d'inactivite ;
//  - veille  : extinction TOTALE (retroeclairage), EN PLUS de la veille 1.
//    v72d : table en 4 choix (10 s / 30 s / 1 min / 2 min AJOUTES) ; l'ecran
//    de veille reste affiche au moins 30 s avant (table MS_VEILLE1).
// L'octet EEPROM de 'veille' est reutilise : migration v34 -> v35 par
// remappage d'index (voir convertirParamsV34 dans memoire.cpp).
const unsigned long MS_VEILLE1[]        = {30000UL, 60000UL, 120000UL, 300000UL};
const unsigned long MS_VEILLE2[]        = {10000UL, 30000UL, 60000UL, 120000UL};
const unsigned long MS_PERIODE_GRAPPE[] = {5000UL, 12000UL, 20000UL};

// ============================================================================
//  RELAIS : etat FINAL calcule (LOGICIEL uniquement, v69)
//  (la nomenclature R_xxx et le choix utilisateur relaisInternes sont
//   dans memoire ; ici on calcule les securites. L'envoi physique vers un
//   futur Arduino esclave se branchera ICI, une seule fonction a ecrire.)
// ============================================================================
int8_t relais[NB_RELAIS];          // Etat FINAL (apres masters et securites)

const byte FEUX_BITS[] = {0, 0b0111, 0b1011, 0b1000};

void calculerRelaisFinaux() {      // Recalcule a chaque tour de loop
  for (int i = 0; i < NB_RELAIS; i++) relais[i] = relaisInternes[i];
  relais[R_POMPE] = (courant->modePompe == 2) || (courant->modePompe == 0 && (caleBab || caleTri));
  for (int i = 0; i < 4; i++) relais[R_POUPE + i] = (FEUX_BITS[feuxActif] >> i) & 1;
  relais[R_ROUGE] = (courant->eclairage == 1);
  relais[R_VERT]  = (courant->eclairage == 2);
  if (!masterVeille)  { relais[R_VBAB] = 0; relais[R_VTRI] = 0; }
  if (!masterNav)     { for (int i = R_PILOTE; i <= R_TAC; i++) relais[i] = 0; }
  if (!masterConfort) { for (int i = R_FROID; i <= R_V2; i++) relais[i] = 0; }
}

// ============================================================================
//  LED D'ETAT RVB
// ============================================================================
void setLed(int r, int v, int b) {
  int val[3] = {r, v, b};
  byte pin[3] = {LED_R, LED_V, LED_B};
  for (int i = 0; i < 3; i++) {
    int pwm = courant->ledOn ? (long)val[i] * courant->ledForce / 10 : 0;
    analogWrite(pin[i], LED_ANODE_COMMUNE ? 255 - pwm : pwm);
  }
}

void animerLed() {
  unsigned long t = millis();
  // v72k : clignotement UNIFIE, bref (40 ms) pour economiser.
  // v72u : cycles RALENTIS — vert/bleu (seuil positif) et vert normal 6 fois
  // plus lents (cycle 1,5 s) ; rouge d'alarme 2 fois plus lent (1 s).
  if (alerteQuelconque()) {
    setLed((t / 500) % 2 ? 255 : 0, (t / 500) % 2 ? 100 : 0, 0);
  } else if (causePositif()) {
    // Seuil positif atteint : meme clignotement bref, VERT et BLEU alternes.
    bool flash = (t % 1500) < 40;
    bool bleu = (t / 1500) % 2;
    setLed(0, (flash && !bleu) ? 200 : 0, (flash && bleu) ? 200 : 0);
  } else if (ecranNoir || veilleEcran) {
    setLed(0, 0, 0);                       // Veille : LED eteinte (economie)
  } else {
    // Temps normal, tout est OK : clignotement VERT bref, cycle lent.
    setLed(0, (t % 1500) < 40 ? 200 : 0, 0);
  }
}

// ============================================================================
//  ENCODEUR ROTATIF + BOUTON (avec anti-rebond)
// ============================================================================
volatile int trans = 0;

void isrEncodeur() {               // Interruption : compte les impulsions
  static const int8_t t[16] = {0,-1,1,0, 1,0,0,-1, -1,0,0,1, 0,1,-1,0};
  static byte e = 3;
  e = ((e << 2) | (digitalRead(ENC_A) << 1) | digitalRead(ENC_B)) & 15;
  trans += t[e];
}

int lireCrans() {
  noInterrupts();
  int c = trans / PAS_PAR_CRAN;
  trans -= c * PAS_PAR_CRAN;
  interrupts();
  return c;
}

#define FENETRE_DOUBLE_CLIC_MIN 100UL  // v63 : garde-fous de la fenetre reglable
#define FENETRE_DOUBLE_CLIC_MAX 600UL

bool boutonPresse = false;   // v63 : expose l'etat du bouton (feedback badge)
bool veilleAlarme = false;   // v68 : popup d'alarme PLEIN CENTRE pendant la veille

int lireBouton() {   // 0=rien  1=clic simple (confirme apres la fenetre)
                     // 2=double-clic  3=appui tres long SANS relachement
  // v62 : le mi-long est SUPPRIME. Un double-clic (2 clics rapides rapproches)
  // declenche l'ancienne action du mi-long. v63 : la fenetre est REGLABLE
  // (Reglages -> Bouton -> "Fenetre double-clic (sec)"), en x10 ms.
  unsigned long seuilTresLong = (unsigned long)constrain(courant->tresLong, 10, 30) * 100UL;
  // v65 : les vieilles valeurs hors bornes (ex 100 posee par v63) tombaient
  // sur le garde-fou haut (600 ms) : CHAQUE clic simple etait confirme avec
  // 600 ms de retard. Valeur hors 10..60 -> 300 ms, le reglage reste possible.
  int fen = courant->dblFenetre;
  if (fen < 10 || fen > 60) fen = 30;
  unsigned long fenetre = (unsigned long)fen * 10UL;
  if (fenetre < FENETRE_DOUBLE_CLIC_MIN) fenetre = FENETRE_DOUBLE_CLIC_MIN;
  if (fenetre > FENETRE_DOUBLE_CLIC_MAX) fenetre = FENETRE_DOUBLE_CLIC_MAX;
  static bool brut = HIGH, stable = HIGH, tresFait = false;
  static unsigned long tCh = 0, tApp = 0;
  static byte clics = 0;                 // Clics courts en attente de confirmation
  static unsigned long tRelache = 0;     // Heure du dernier relachement
  bool lu = digitalRead(ENC_SW);
  if (lu != brut) { brut = lu; tCh = millis(); }
  if (millis() - tCh > 25 && brut != stable) {
    stable = brut;
    boutonPresse = (stable == LOW);      // v63 : feedback visuel du badge
    if (stable == LOW) { tApp = millis(); tresFait = false; }  // Debut d'appui
    else if (!tresFait) {
      clics++;                           // Relachement : un clic de plus
      tRelache = millis();
      if (clics >= 2) { clics = 0; return 2; }  // Double-clic : immediat
    }
  }
  if (stable == LOW && !tresFait && millis() - tApp > seuilTresLong) {
    tresFait = true;
    clics = 0;
    return 3;                       // Tres long : declenche SANS relachement
  }
  if (clics == 1 && stable == HIGH && millis() - tRelache > fenetre) {
    clics = 0;                      // Fenetre ecoulee sans 2e clic : clic simple
    return 1;
  }
  return 0;
}

// ============================================================================
//  BUZZER (Timer3 : signal carre materiel)
// ============================================================================
unsigned long finBip = 0;

#ifdef __AVR__
#include <avr/wdt.h>            // v74a : watchdog (le Mega redemarre seul)
#endif

void bip(int ms, int vol, int freq) {
  if (vol <= 0) return;
  unsigned top = 2000000UL / freq - 1;
  TCCR3A = _BV(COM3A1) | _BV(WGM31);
  TCCR3B = _BV(WGM33) | _BV(WGM32) | _BV(CS31);
  ICR3 = top;
  OCR3A = (top / 2) * vol * vol / 100;
  finBip = millis() + ms;
}

// v72u : le clic simple = 1 TRES court bip, le double = le meme x2, le long =
// le meme x4. Multiples TRES rapides (total < 0,5 s). Les durees/frequences/
// volumes separes du double et du long ne servent plus : tout derive du clic.
void bipMultiple(byte n) {
  int d = courant->clicMs;
  if (d > 60) d = 60;
  for (byte i = 0; i < n; i++) {
    if (i) delay(60);
    bip(d, courant->volumeClic, courant->clicFreq * 100);
    delay(d);
  }
}

void gererBip() {
  if (finBip && millis() >= finBip) {
    TCCR3A = 0;
    TCCR3B = 0;
    digitalWrite(BUZZER, LOW);
    finBip = 0;
  }
}

// ============================================================================
//  SETUP
// ============================================================================
void setup() {
  // v69 : plus aucun I2C ici (pas de MCP23017 branche). Le jour ou un
  // lien inter-Arduino sera defini, il s'ajoutera a CET endroit.
  pinMode(13, OUTPUT);            // LED integree de la carte : eteinte
  digitalWrite(13, LOW);          // (demande utilisateur : aucune utilite ici)
  pinMode(CALE_BAB, INPUT_PULLUP);
  pinMode(CALE_TRI, INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT);
  pinMode(TFT_BLK, OUTPUT);
  pinMode(LED_R, OUTPUT);
  pinMode(LED_V, OUTPUT);
  pinMode(LED_B, OUTPUT);
  pinMode(ENC_A, INPUT_PULLUP);
  pinMode(ENC_B, INPUT_PULLUP);
  pinMode(ENC_SW, INPUT_PULLUP);

  attachInterrupt(digitalPinToInterrupt(ENC_A), isrEncodeur, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENC_B), isrEncodeur, CHANGE);

  d.heure = 14; d.minute = 32; d.jour = 14; d.mois = 12; d.annee = 2026;

  startMillis = millis();
  charger();                    // Memoire : lit l'EEPROM (ou migre)
  capteursI2C_init();           // v74b : DS3231 + BMP180 (SDA 20 / SCL 21) ;
                                // si la RTC est reglee, elle ECRASE l'horloge
                                // sauvegardee dans l'EEPROM.
  initMoyennes();               // Capteurs : remet les fenetres a zero
  memoireChargerMoyennes();     // NOUVEAU : restitue le dernier instantane
  chargerRotation();
  chargerMaree();               // v70 : restitue la saisie du calcul de maree
  chargerTheme();
  appliquerTheme(themeActuel);
  lireDonnees();
  calculerRelaisFinaux();

  tft.init(240, 240, SPI_MODE3);
  tft.setSPISpeed(VITESSE_SPI);
  tft.setRotation(2);
  dessinerMenu();
  rafraichirCRC();              // v74a : l'etat ecrit au boot devient la reference
#ifdef __AVR__
  wdt_enable(WDTO_4S);          // v74a : si le Mega bloque, il redemarre seul
#endif
}

// ============================================================================
//  LOOP
// ============================================================================
void loop() {
  static unsigned long tMaj = 0, tAlarme = 0, tGeste = 0;
  static unsigned long tInstantane = 0;   // NOUVEAU : timer des instantanes
  static bool popupEtaitVisible = false;
  static unsigned long tCRC = 0;          // v74a : rafraichit le CRC toutes les 10 min
#ifdef __AVR__
  wdt_reset();                            // v74a
#endif
  if (millis() - tCRC > 600000UL) { tCRC = millis(); rafraichirCRC(); }

  lireDonnees();                // CORRECTIF v72e : simu/capteurs relus A CHAQUE
                                // tour (elles etaient restees figees au demarrage,
                                // d'ou moyennes immobiles + alertes bloquées).

  gererBip();

  // Moyennes : chaque seconde, VEILLE COMPRISE (rien ne se fige en fond)
  if (millis() - tMoyenne >= 1000) {
    tMoyenne = millis();
    cumulerMoyennes();
  }

  // NOUVEAU : instantane des moyennes toutes les 60 min (duree EEPROM ~45 ans)
  if (millis() - tInstantane >= MS_INSTANTANE_MOYENNES) {
    tInstantane = millis();
    memoireInstantaneMoyennes();
  }

  caleBab = digitalRead(CALE_BAB) == LOW;
  caleTri = digitalRead(CALE_TRI) == LOW;
  calculerRelaisFinaux();

  int btn = lireBouton();
  int cr  = lireCrans();

  if (btn || cr) {
    tGeste = millis();
    if (btn == 3) {                                 // CLIC LONG (seuil reglable 1-3 s)
      // v62 : comportement UNIQUE et identique partout. S'il y a une ou
      // plusieurs alertes : silence x min (reglage delaiSilence) + page
      // ALERTES. Sinon : retour a la page principale (ACCUEIL).
      ecranNoir = false;
      bipMultiple(4);             // v72u : le meme petit clic, quadruple
      if (veilleAlarme) {
        // v68 : depuis la popup de veille -> silence x min puis retour en
        // veille CLASSIQUE (ecran coupe, sans popup). La LED continue de
        // clignoter tant qu'une alerte est en cours.
        veilleAlarme = false;
        silenceAlarmeJusquaNouvelle = true;
        finSilenceAlarme = millis() + MS_SILENCE[courant->delaiSilence];
        alarmeAcquitee = true;
        ecranNoir = true;
        popupEtaitVisible = false;
      } else {
        // v72s : clic long DEPUIS L'ACCUEIL (et lui seul) -> selecteur des
        // pages plein ecran ; partout ailleurs (page fonction, menus,
        // selecteurs) : retour ACCUEIL. L'etat est lu AVANT fermerEcrans()
        // (page vaut PAGE_ACCUEIL en arriere-plan du navigateur).
        // v73b : un seul mode d'ecran — ACCUEIL nu = EM_PAGE sans menu ouvert.
        bool depuisAccueil = (modeEcran == EM_PAGE && page == PAGE_ACCUEIL && !profondeur);
        fermerEcrans();
        // v65 : on ne va sur ALERTES que si la popup est la (alertes en cours,
        // alarme activee, son NON encore coupe). Une fois en sourdine, le clic
        // long redevient un simple retour accueil.
        if (popupAlarmeVisible()) {
          silenceAlarmeJusquaNouvelle = true;         // Silence (pas un basculement)
          finSilenceAlarme = millis() + MS_SILENCE[courant->delaiSilence];
          alarmeAcquitee = true;
          page = PAGE_ALERTES;
        } else if (depuisAccueil) {
          ouvrirFoncPicker();
        } else {
          page = PAGE_ACCUEIL;
        }
        dessinerMenu();
      }
    } else if (veilleAlarme) {
      // v68 : depuis la popup de veille, TOUT autre geste (clic, double-clic,
      // rotation) ouvre la page ALERTES EN COURS.
      veilleAlarme = false;
      ecranNoir = false;
      fermerEcrans();
      page = PAGE_ALERTES;
      dessinerMenu();
    } else if (ecranNoir) {
      ecranNoir = false;                            // Reveil : juste l'ecran
      dessinerMenu();
    } else if (veilleEcran) {
      veilleEcran = false;                          // v71 : reveil veille 1
      dessinerMenu();
    } else if (btn == 2) {                          // DOUBLE-CLIC
      // v63 : LOGIQUE UNIQUE sur toutes les pages. Dans un menu : remonte
      // d'un cran. Depuis le HAUT d'une page (menu principal, liste
      // d'alarmes fermee, pages de lecture) : SELECTEUR DE PAGES.
      bipMultiple(2);             // v72u : le meme petit clic, double
      if (modeEcran == EM_PAGEPICKER) {                             // Deja dans le selecteur
        modeEcran = EM_PAGE;                         // -> on le ferme
        dessinerMenu();
      } else if (modeEcran == EM_MAREE) {                     // v70 : calcul de maree ->
        modeEcran = EM_PAGE;                        // retour au menu INFOS
        dessinerMenu();
      } else if (modeEcran == EM_HOMEPICKER) {                      // v72 : LISTE FONCTION
        if (ordreSel) {                             // ordre en cours -> on l'annule
          ordreSel = 0;
          ordreCpt = 0;
          dessinerPickerAccueil();
        } else {
          modeEcran = EM_PAGE;                       // -> retour au menu
          dessinerMenu();
        }
      } else if (modeEcran == EM_FONCPICKER) {                      // v72m : selecteur dedie ->
        foncSousNavigateur = false;                 // le navigateur entier se referme :
        modeEcran = EM_PAGEPICKER;                  // retour au selecteur principal
        pagePickerSelection = NB_PAGES;             // (ligne PLEIN ECRAN
        dessinerMenu();                             // preslectionnee)
      } else if (modeEcran == EM_FONCBROWSE) {                      // v72m : page fonction ->
        ouvrirFoncPicker();                         // selecteur de pages dedie
        dessinerMenu();
      } else if (modeEcran == EM_JOURNAL_REGLAGES) {                 // v72u : sous-menu journal
        modeEcran = EM_PAGE;                    // -> retour au journal
        dessinerMenu();
      } else if (page == PAGE_ALARMES && alarmeMenuOuvert) {
        // v72f : remonte CRAN PAR CRAN comme dans les menus : la fiche
        // d'edition d'abord, puis la liste, puis la synthese.
        if (editionAlarme) {
          editionAlarme = false;
          seuilAlarmeEnEdition = false;
          delaiEnEdition = false;
        } else {
          alarmeMenuOuvert = false;                 // Liste d'alarmes : on la ferme
        }
        dessinerMenu();
      } else if (profondeur > 0) {
        profondeur--;                               // Menus : remonte D'UN cran
        dessinerMenu();
      } else {                                      // Haut de page quelconque
        fermerEcrans();
        modeEcran = EM_PAGEPICKER;                          // -> SELECTEUR DE PAGES
        pagePickerSelection = constrain(page, 0, NB_PAGES - 1);
        dessinerMenu();
      }
    } else {
      // v63 : le bip de clic est joue AVANT l'action, pour qu'un eventuel
      // APERCU sonore (reglages du son) soit entendu par-dessus.
      if (courant->sonClic && !causeAlarme())
        bipMultiple(1);           // v72u : 1 tres court bip
      if (btn == 1) {
        if (!profondeur) flashBadge();              // v62 : feedback badge page
        actionClic();
      }
      else if (cr) actionTourner(cr);
    }
  }

  if (veilleDemandee) {
    veilleDemandee = false;
    veilleEcran = false;       // veille manuelle : extinction directe
    ecranNoir = true;          // Veille = retroeclairage coupe, RIEN d'autre
    popupEtaitVisible = false;
  }

  // ---- Suivi des alertes : dessins CIBLES ----
  uint64_t masqueAlarmeActuel = causeAlarme();
  uint64_t nouvellesAlarmes = masqueAlarmeActuel & ~masqueAlarmePrecedent;
  bool changementEtatAlarme = (masqueAlarmeActuel != masqueAlarmePrecedent);

  if (nouvellesAlarmes) {
    silenceAlarmeJusquaNouvelle = false;
    finSilenceAlarme = 0;
    alarmeAcquitee = false;
    alerteRecente = 0;
    for (byte i = 0; i < NB_FONCTIONS; i++) {
      if ((nouvellesAlarmes & (1ULL << i)) && !alerteRecente) alerteRecente = i + 1;
    }
  }
  // v72t : HORODATAGE SANS DOUBLONS — chaque alarme en cours est enregistree
  // a chaque passe : premiere fois dans la tranche de 3 h -> entree ; ensuite
  // l'entree n'est reecrite (nouvelle valeur + nouvelle heure) que si un
  // extreme PLUS severe est atteint. Jamais de ligne en chaine.
  for (byte i = 0; i < NB_FONCTIONS; i++) {
    if (masqueAlarmeActuel & (1ULL << i))
      journalAlarmesEnregistrer((int8_t)i,
                                (courant->seuilBasMasque & (1ULL << i)) != 0,
                                valeurInstrument(i));
  }
  if (silenceAlarmeJusquaNouvelle && !masqueAlarmeActuel) {
    silenceAlarmeJusquaNouvelle = false;
    finSilenceAlarme = 0;
  }
  if (silenceAlarmeJusquaNouvelle && (long)(millis() - finSilenceAlarme) >= 0) {
    silenceAlarmeJusquaNouvelle = false;
    finSilenceAlarme = 0;
    alarmeAcquitee = false;
    dessinerMenu();
  }
  if (!masqueAlarmeActuel) {
    alarmeAcquitee = false;
    alerteRecente = -1;
  }

  // v68 : ALARME PENDANT LA VEILLE -> popup PLEIN CENTRE (3/4 de l'ecran).
  // Entre si l'ecran est eteint et qu'une alerte non mutee est visible.
  if (ecranNoir && !veilleAlarme && popupAlarmeVisible()) {
    veilleAlarme = true;
    alarmeAcquitee = false;         // la sonnerie reprend
    veilleEcran = false;
    ecranNoir = false;
    popupEtaitVisible = false;
    tGeste = millis();
    dessinerPopUpVeille();
  }
  // Plus aucune alerte pendant la popup -> retour en veille classique.
  if (veilleAlarme && !alerteQuelconque()) {
    veilleAlarme = false;
    veilleEcran = false;
    ecranNoir = true;
    popupEtaitVisible = false;
  }
  // Pendant la popup de veille : pas de remise en veille auto (l'ecran
  // attend un geste), et tGeste reste frais.
  if (veilleAlarme) tGeste = millis();

  if (changementEtatAlarme) {
    // v65 : la popup remplace la barre d'en-tete sur TOUTES les pages.
    if (veilleEcran) {
      // v71 : en veille 1, pas de bandeau a rafraichir — juste la popup
      if (popupAlarmeVisible()) dessinerPopUpAlarme();
    } else if (veilleAlarme) {
      dessinerPopUpVeille();        // v68 : la popup de veille se rafraichit
    } else if (popupAlarmeVisible()) {
      dessinerPopUpAlarme();
    } else {
      dessinerTriangleAlerte();
    }
    if (!veilleAlarme && !veilleEcran && !ecranNoir) {
      // v72g : rien ne se redessine pendant les veilles (le bandeau de
      // l'accueil remontait au milieu de l'ecran de veille quand la derniere
      // alerte disparaissait). La LED continue de signaler, elle.
      if (!profondeur && page == PAGE_ALERTES) {
        dessinerPageAlertes();
      } else if (!profondeur && page == PAGE_ALARMES) {
        if (alarmeMenuOuvert && !editionAlarme) {
          dessinerCompteurAlarmes();
          majListeAlarmes();
        } else if (!alarmeMenuOuvert) {
          majSyntheseAlarmes();
        }
      } else if (!profondeur && page == PAGE_ACCUEIL && !causeAlarme()
                 && modeEcran == EM_PAGE) {
        // v72o : pas de bateau par-dessus un ecran plein (navigateur) ni un
        // selecteur ; dessinerMenu() routerait, mais ici on ne dessine QUE
        // le bateau sur les cibles deja affichees.
        dessinerBateau();
      }
    }
  }
  masqueAlarmePrecedent = masqueAlarmeActuel;

  bool surAlertes = (!profondeur && page == PAGE_ALERTES);
  if (!ecranNoir && !veilleAlarme && popupAlarmeVisible() && !popupEtaitVisible) {
    dessinerPopUpAlarme();
  }
  if (ecranNoir || (!popupAlarmeVisible() && popupEtaitVisible)) {
    if (!ecranNoir) dessinerMenu();   // La popup s'efface : on restaure la page
    popupEtaitVisible = false;
  } else {
    popupEtaitVisible = popupAlarmeVisible() && !veilleAlarme;
  }

  if (masqueAlarmeActuel && courant->alarmesActives && !silenceAlarmeJusquaNouvelle
      && !alarmeAcquitee && millis() - tAlarme > 900) {
    tAlarme = tGeste = millis();
    ecranNoir = false;
    veilleEcran = false;          // v71 : une alarme sort aussi de la veille 1
    bip(courant->alrmDuree, max(courant->volumeAlarme, 6), courant->alrmFreq * 100); // v71 : duree reglable
  }

  // v71 : DOUBLE VEILLE, les deux mesurees depuis le DERNIER geste.
  // Veille 1 : ecran d'attente statique, apres le delai REGLABLE veille1
  // (v72d : 30 s / 1 min / 2 min / 5 min).
  if (!ecranNoir && !veilleAlarme && !veilleEcran
      && millis() - tGeste > MS_VEILLE1[constrain(courant->veille1, 0, 3)]) {
    veilleEcran = true;
    popupEtaitVisible = false;
    dessinerMenu();
  }
  // Veille 2 : extinction TOTALE (retroeclairage seulement), reglee de
  // +10 s a +2 min, comptees EN PLUS du delai de la veille 1 (l'ecran de
  // veille reste donc affiche au moins 30 s, garanti par MS_VEILLE1).
  if (!ecranNoir && !veilleAlarme
      && millis() - tGeste > MS_VEILLE1[constrain(courant->veille1, 0, 3)]
                           + MS_VEILLE2[constrain(courant->veille, 0, 3)]) {
    veilleEcran = false;
    ecranNoir = true;
    popupEtaitVisible = false;
  }

  // ---- Rafraichissement lent (1 fois par seconde, ecran allume seulement) --
  if (millis() - tMaj > 1000 && !ecranNoir && !veilleEcran) {
    tMaj = millis();
    if (veilleAlarme) {
      dessinerPopUpVeille();          // v68 : valeurs instantanees rafraichies
    } else if (confirmation != CONF_NONE || popupMemoire
        || (popupAlarmeVisible() && !surAlertes)) {
      // Ecrans modaux : aucun rafraichissement (stabilite)
    } else if ((modeEcran == EM_PAGEPICKER) || (modeEcran == EM_FONCPICKER)) {
      // Statique
    } else if (modeEcran == EM_FONCBROWSE) {
      // v72o : AVANT les branches par page — 'page' garde la valeur d'avant
      // l'ouverture du navigateur ; sans ce test, majAccueil/majPageAlertes/
      // majSyntheseAlarmes redessinaient l'ancienne page PAR-DESSUS la page
      // plein ecran a chaque seconde.
      dessinerPageFonction(false);    // v72f : valeur seule, 1 fois par seconde
    } else if (!profondeur && page == PAGE_ALERTES) {
      majPageAlertes();
    } else if (!profondeur && page == PAGE_ALARMES) {
      if (editionAlarme) {
        dessinerValeurFicheAlarme();
      } else if (alarmeMenuOuvert) {
        dessinerCompteurAlarmes();
        majListeAlarmes();
      } else {
        majSyntheseAlarmes();
      }
    } else if (!profondeur && page == PAGE_ACCUEIL && modeEcran != EM_HOMEPICKER) {
      if (defileActif && !alerteNonAffichee()
          && millis() - tGrappe > MS_PERIODE_GRAPPE[periodeGrappe]) {
        tGrappe = millis();
        // v61 : le nombre de grappes suit le nombre de fonctions actives
        byte nbActives = compterBits32(courant->masqueFonctions);
        byte nbGrappe = (nbActives + 3) / 4;
        if (nbGrappe < 1) nbGrappe = 1;
        indexGrappe = (byte)((indexGrappe + 1) % nbGrappe);
      }
      majAccueil();
    } else if (!profondeur && page == PAGE_JOURNAL && modeEcran != EM_JOURNAL_REGLAGES) {
      majJournalBord();               // v72t : tableau des tranches de 3 h
    } else if (profondeur) {
      rafraichirInfosModifiees();
    }
  }

  static unsigned long tDefile = 0;
  if (millis() - tDefile > 200 && !ecranNoir && !veilleEcran && !veilleAlarme) {
    // v72f : plus de texte defilant pendant les veilles (la barre d'en-tete
    // remontait toute seule au milieu de l'ecran de veille).
    tDefile = millis();
    majTextesDefilants();
    // v72r : defilement fluide du bandeau POSITIF de la page ALERTES
    if (!profondeur && page == PAGE_ALERTES && !popupAlarmeVisible())
      majBandeauPositifAlertes();
  }

  // v72j : SEUIL POSITIF — ce n'est PAS une alerte : un bip-bip bref au
  // front montant (independant du regime d'alarme), et la LED clignote en
  // bleu tant que le seuil positif est atteint (voir animerLed).
  static uint64_t masquePosPrecedent = 0;
  static unsigned long tBipPos2 = 0;
  uint64_t mPos = causePositif();
  if (mPos & ~masquePosPrecedent) {
    bip(60, min(courant->volumeAlarme, 6), 1200);   // 1er bip du "bip-bip"
    tBipPos2 = millis() + 180;
  }
  // v72s/v72t : depassements positifs HORODATES dans le journal dedie
  // (10 max), SANS doublons : une entree par fonction et par tranche de 3 h,
  // reecrite seulement si l'extreme est plus severe. Jamais dans le journal
  // des alarmes rouges.
  for (byte i = 0; i < NB_FONCTIONS; i++) {
    if (mPos & (1ULL << i))
      journalPositifEnregistrer((int8_t)i, valeurInstrument(i),
                                (courant->seuilBasMasque & (1ULL << i)) != 0);
  }
  if (tBipPos2 && millis() >= tBipPos2) {
    tBipPos2 = 0;
    bip(60, min(courant->volumeAlarme, 6), 1200);   // 2e bip du "bip-bip"
  }
  masquePosPrecedent = mPos;

  // v72c : l'ecran de veille est STATIQUE — plus aucun tick d'animation.

  // SEUL effet de la veille : le retroeclairage
  analogWrite(TFT_BLK, ecranNoir ? 0 : courant->lumiere * 255 / 10);
  animerLed();

  sauverSiNecessaire();
}
