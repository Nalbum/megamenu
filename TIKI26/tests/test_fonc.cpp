#include <Arduino.h>
#include <EEPROM.h>
#include <memoire.h>
#include <cstdio>
unsigned long g_ms = 0;
unsigned long millis() { return g_ms; }
unsigned long micros() { return g_ms * 1000; }
void delay(unsigned long) {}
int __sw = HIGH;                       // force l'etat du bouton encodeur (pin 4)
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
extern byte foncBrowseSel, foncPickerSel, foncNbPages;
extern byte foncPage[40];
extern bool alarmeMenuOuvert, editionAlarme;
extern byte pagePickerSelection;
void actionClic(); void actionTourner(int);

// Simule un appui/relachement du bouton (debounce 25 ms)
void presser() { __sw = LOW; g_ms += 40; loop(); g_ms += 40; loop(); }
void relacher() { __sw = HIGH; g_ms += 40; loop(); g_ms += 40; loop(); }
void dblclic() { presser(); relacher(); presser(); relacher(); g_ms += 100; loop(); g_ms += 700; loop(); }  // +700 : sort de la fenetre (600 ms)

int main(){
  setup();
  courant->masqueFonctions = 0xFFFFFFFFUL;
  masqueAccueil[0]  = (1UL<<2)|(1UL<<5)|(1UL<<7)|(1UL<<9);
  masqueAccueil2[0] = (1UL<<0)|(1UL<<3)|(1UL<<8);
  // --- 1) ouvrirNavigateurFonctions direct ---
  ouvrirNavigateurFonctions();
  CHK(modeEcran == EM_FONCBROWSE, "navigateur ouvert");
  CHK(foncNbPages == 7, "7 pages (4 principal + 3 secondaire, sans doublon)");
  CHK(foncPage[0] == 2 && foncPage[4] == 0 && foncPage[6] == 8, "principal d'abord, secondaire ensuite");
  // --- 2) Encodeur : tourne dans les pages ---
  actionTourner(1);
  CHK(foncBrowseSel == 1, "encodeur : page suivante");
  actionTourner(-2);
  CHK(foncBrowseSel == 6, "encodeur : boucle par la fin");
  // --- 3) Clic simple -> retour ACCUEIL ---
  actionClic();
  CHK(modeEcran != EM_FONCBROWSE && page == PAGE_ACCUEIL, "clic simple -> ACCUEIL");
  // --- 4) v72m : double-clic page fonction -> selecteur dedie ---
  ouvrirNavigateurFonctions();
  actionTourner(3);
  dblclic();
  CHK(modeEcran == EM_FONCPICKER && foncPickerSel == 3, "double-clic navigateur -> selecteur dedie");
  // --- 5) Clic dans le selecteur dedie -> page fonction ---
  actionClic();
  CHK(modeEcran == EM_FONCBROWSE && foncBrowseSel == 3, "clic selecteur dedie -> page fonction");
  // --- 6) v72m : double-clic page fonction -> selecteur dedie, puis -> principal ---
  dblclic();
  CHK(modeEcran == EM_FONCPICKER && foncBrowseSel == 3, "double-clic page fonction -> selecteur dedie");
  dblclic();
  CHK(modeEcran == EM_PAGEPICKER && pagePickerSelection == NB_PAGES, "double-clic selecteur dedie -> selecteur principal");
  // --- 7) Ligne PLEIN ECRAN -> selecteur dedie -> page fonction ---
  actionClic();
  CHK(modeEcran == EM_FONCPICKER && foncSousNavigateur, "ligne PLEIN ECRAN -> selecteur dedie");
  actionClic();
  CHK(modeEcran == EM_FONCBROWSE && foncBrowseSel == 0, "clic -> page fonction");
  // --- 8) Selecteur principal, ligne ACCUEIL ---
  dblclic();                                   // page fonction -> selecteur dedie
  CHK(modeEcran == EM_FONCPICKER, "retour selecteur dedie");
  dblclic();                                   // selecteur dedie -> selecteur principal
  CHK((modeEcran == EM_PAGEPICKER) && pagePickerSelection == NB_PAGES, "retour selecteur principal");
  pagePickerSelection = PAGE_ACCUEIL;
  actionClic();
  CHK(page == PAGE_ACCUEIL && modeEcran != EM_PAGEPICKER && modeEcran != EM_FONCBROWSE && modeEcran != EM_FONCPICKER,
      "clic selecteur ligne ACCUEIL -> ACCUEIL");
  // --- 9) Double-clic dans les alarmes : fiche d'abord, puis liste ---
  page = PAGE_ALARMES;
  alarmeMenuOuvert = true; editionAlarme = true;
  presser(); relacher(); presser(); relacher();
  CHK(!editionAlarme && alarmeMenuOuvert, "double-clic alarmes : fiche fermee, liste ouverte");
  presser(); relacher(); presser(); relacher();
  CHK(!alarmeMenuOuvert, "double-clic alarmes : liste fermee");
  printf("%s\n", erreurs ? "TEST FONC : ECHECS" : "TEST FONC : TOUT OK");
  return erreurs;
}
