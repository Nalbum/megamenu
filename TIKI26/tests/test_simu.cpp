// v72m : test de FUMEE — parcourt les pages/menus/navigateur/alertes avec la
// simu activee ; echec si plantage (segfault) ou etat incoherent final.
#include <Arduino.h>
#include <EEPROM.h>
#include <memoire.h>
#include <capteurs.h>
#include <journal.h>
#include <cstdio>
unsigned long g_ms = 0;
unsigned long millis() { return g_ms; }
unsigned long micros() { return g_ms * 1000; }
void delay(unsigned long) {}
int __sw = HIGH;
void pinMode(int,int){} int digitalRead(int p){ return (p == 4) ? __sw : HIGH; }
void digitalWrite(int,int){} void analogWrite(int,int){}
void attachInterrupt(int,void(*)(void),int){}
EEPROMClass EEPROM;
volatile uint8_t TCCR3A,TCCR3B; volatile uint16_t ICR3,OCR3A;
int digitalPinToInterrupt(int p){return p;}
void setup(); void loop();
int erreurs = 0;
#define CHK(c, m) do { printf("%s %s\n", (c)?"OK  ":"ECHEC", m); if(!(c)) erreurs++; } while (0)

#include <interface.h>
extern byte modeEcran;
extern bool foncSousNavigateur;
void actionClic(); void actionTourner(int);
extern int page, profondeur;
extern bool alertesChoix, alarmeMenuOuvert, editionAlarme;
extern byte pagePickerSelection, foncBrowseSel;
void etape(const char* m) { printf("[etape] %s (page=%d prof=%d picker=%d browse=%d fpick=%d)\n", m, page, profondeur, (modeEcran == EM_PAGEPICKER), (modeEcran == EM_FONCBROWSE), (modeEcran == EM_FONCPICKER)); }
void presser() { __sw = LOW; g_ms += 40; loop(); g_ms += 40; loop(); }
void relacher() { __sw = HIGH; g_ms += 40; loop(); g_ms += 40; loop(); }
void clic() { presser(); relacher(); g_ms += 700; loop(); }
void dblclic() { presser(); relacher(); presser(); relacher(); g_ms += 100; loop(); g_ms += 700; loop(); }
void cliclong() { __sw = LOW; for (int i = 0; i < 12; i++) { g_ms += 150; loop(); } __sw = HIGH; g_ms += 40; loop(); g_ms += 40; loop(); }

int main(){
  setup();
  courant->masqueFonctions = 0xFFFFFFFFUL;
  courant->alarmesActives = 0;                 // pas d'alarme pendant la fumee
  etape("boot");
  // 1) rotation sur les 8 pages
  for (int i = 0; i < NB_PAGES; i++) { actionTourner(1); g_ms += 1200; loop(); }
  CHK(!profondeur && page == PAGE_ACCUEIL, "8 pages : tour complet sans plantage");
  etape("8 pages");
  // 2) page ALERTES : clic -> mode choix -> sortie
  d.vent = 27.0f;                              // v74d : passerelle aleatoire -> alerte garantie
  courant->alarmesMasque |= 1UL;
  courant->seuilAlarme[0] = 200; courant->seuilBasMasque = 0;   // alerte si vent > 20
  page = PAGE_ALERTES;
  clic();                                      // active le mode choix
  CHK(alertesChoix, "ALERTES : 1er clic -> mode choix");
  actionTourner(2);
  clic();                                      // (rien a choisir : retour fiche si alerte)
  etape("alertes");
  cliclong();
  CHK(page == PAGE_ACCUEIL && !alertesChoix, "ALERTES : clic long -> ACCUEIL neutre");
  // 3) menu d'une page (INSTRUMENTS : profondeur 1)
  page = PAGE_INFOS;
  clic();
  CHK(profondeur == 1, "menu INFOS : entre profondeur 1");
  actionTourner(1); clic();
  etape("sous-menu");
  dblclic();
  CHK(profondeur == 0, "double-clic : remonte d'un cran");
  cliclong();
  // 4) navigateur complet
  dblclic();
  CHK((modeEcran == EM_PAGEPICKER), "selecteur de pages ouvert");
  pagePickerSelection = NB_PAGES;
  clic();                                      // PLEIN ECRAN -> selecteur dedie
  CHK(modeEcran == EM_FONCPICKER, "PLEIN ECRAN -> selecteur dedie");
  for (int i = 0; i < 3; i++) { actionTourner(1); g_ms += 1100; loop(); }
  clic();                                      // -> page fonction
  CHK(modeEcran == EM_FONCBROWSE, "page fonction affichee");
  g_ms += 2000; loop();                        // rafraichissement 1 Hz
  actionTourner(1); g_ms += 1100; loop();      // rotation sur la page fonction
  dblclic();                                   // -> selecteur dedie
  dblclic();                                   // -> selecteur principal
  CHK((modeEcran == EM_PAGEPICKER) && pagePickerSelection == NB_PAGES, "retour selecteur principal");
  pagePickerSelection = PAGE_ACCUEIL;
  clic();
  CHK(page == PAGE_ACCUEIL && modeEcran != EM_FONCBROWSE && modeEcran != EM_FONCPICKER, "retour ACCUEIL propre");
  // 5) 60 s de loop (moyennes, veille non declenchee < 30 s par tranches)
  for (int i = 0; i < 60; i++) { g_ms += 1000; loop(); }
  etape("60 s");
  CHK(erreurs == 0, "fumee : aucun plantage");
  printf("%s\n", erreurs ? "SIMU : ECHECS" : "SIMU OK — aucun plantage detecte");
  return erreurs;
}
