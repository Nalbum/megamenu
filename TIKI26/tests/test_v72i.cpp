#include <Arduino.h>
#include <EEPROM.h>
#include <memoire.h>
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
void actionTourner(int);
extern int page;
extern bool pagePicker, foncBrowse, foncPicker;
extern byte pagePickerSelection, foncBrowseSel, foncPickerSel;
extern uint16_t C_GRIS, C_VERT_FIXE, C_BLEU_BARRE;

void presser()   { __sw = LOW;  g_ms += 40; loop(); g_ms += 40; loop(); }
void relacher()  { __sw = HIGH; g_ms += 40; loop(); g_ms += 40; loop(); }
void clic()      { presser(); relacher(); g_ms += 700; loop(); }  // +700 : sort de la fenetre (600 ms)
void dblclic()   { presser(); relacher(); presser(); relacher(); g_ms += 100; loop(); g_ms += 700; loop(); }  // +700 : sort de la fenetre (600 ms) pour le geste suivant
void cliclong()  { __sw = LOW; for (int i = 0; i < 12; i++) { g_ms += 150; loop(); } __sw = HIGH; g_ms += 40; loop(); g_ms += 40; loop(); }

int main(){
  setup();
  courant->masqueFonctions = 0xFFFFFFFFUL;

  // ---- 1) Entree par la ligne PLEIN ECRAN -> selecteur dedie ----
  dblclic();                                    // haut de l'ACCUEIL -> selecteur de pages
  CHK(pagePicker, "double-clic haut de page -> selecteur de pages");
  pagePickerSelection = NB_PAGES;               // ligne PLEIN ECRAN (derniere)
  clic();
  CHK(foncPicker && foncBrowse && !pagePicker, "ligne PLEIN ECRAN -> selecteur dedie");

  // ---- 2) Clic dans le selecteur dedie -> page fonction ----
  clic();
  CHK(!foncPicker && foncBrowse && foncBrowseSel == 0, "clic selecteur dedie -> page fonction");
  actionTourner(2);
  CHK(foncBrowseSel == 2, "rotation : page fonction suivante");

  // ---- 3) Double-clic page fonction -> selecteur dedie ----
  dblclic();
  CHK(foncPicker && foncBrowse && foncPickerSel == 2, "double-clic page fonction -> selecteur dedie");

  // ---- 4) Double-clic selecteur dedie -> selecteur principal ----
  dblclic();
  CHK(!foncPicker && pagePicker && pagePickerSelection == NB_PAGES,
      "double-clic selecteur dedie -> selecteur principal (PLEIN ECRAN)");

  // ---- 5) Clic simple dans la page fonction -> ACCUEIL ----
  clic();                                       // PLEIN ECRAN -> selecteur dedie
  CHK(foncPicker && foncBrowse && !pagePicker, "re-entree selecteur dedie");
  clic();                                       // -> page fonction
  CHK(foncBrowse && !foncPicker, "retour page fonction");
  clic();
  CHK(!foncBrowse && !foncPicker && page == PAGE_ACCUEIL, "clic simple page fonction -> ACCUEIL");

  // ---- 6) Clic long -> ACCUEIL sans re-ouverture ----
  dblclic();                                    // ACCUEIL -> selecteur de pages
  CHK(pagePicker && pagePickerSelection == PAGE_ACCUEIL, "retour selecteur principal");
  pagePickerSelection = NB_PAGES;
  clic();                                       // PLEIN ECRAN -> selecteur dedie
  clic();                                       // -> page fonction
  CHK(foncBrowse && !foncPicker, "re-entree page fonction");
  courant->alarmesActives = 0;                  // sans alerte : clic long = ACCUEIL
  cliclong();                                   // depuis la page fonction -> ACCUEIL
  CHK(!foncBrowse && !foncPicker && page == PAGE_ACCUEIL, "clic long page fonction -> ACCUEIL (pas de boucle)");
  cliclong();                                   // v72s : depuis l'ACCUEIL -> foncPicker
  CHK(foncPicker && !foncBrowse && page == PAGE_ACCUEIL,
      "v72s : clic long ACCUEIL -> selecteur pages plein ecran");
  dblclic();                                    // foncPicker -> selecteur principal
  CHK(pagePicker && pagePickerSelection == NB_PAGES, "v72s : dblclic foncPicker -> selecteur principal");
  dblclic();                                    // selecteur principal -> ferme
  CHK(!pagePicker && !foncPicker && page == PAGE_ACCUEIL, "v72s : dblclic selecteur -> ferme");

  // ---- 7) Themes : lisibilite adaptee au fond ----
  auto lum = [](uint16_t c) { return ((c >> 11) & 0x1F) * 77 + ((c >> 5) & 0x3F) * 150 + (c & 0x1F) * 29; };
  appliquerTheme(1);                            // Nuit (fond noir)
  CHK(lum(C_GRIS) > 8000 && lum(C_BLEU_BARRE) > 6000, "Nuit : gris et bleu de barre CLAIRS");
  appliquerTheme(0);                            // Jour (fond blanc)
  CHK(lum(C_GRIS) < 6000 && lum(C_BLEU_BARRE) < 8000, "Jour : gris et bleu de barre FONCES");
  appliquerTheme(1);

  CHK(erreurs == 0 ? true : (printf("TEST v72m : %d ERREUR(S)\n", erreurs), false),
      erreurs == 0 ? "TEST v72m : TOUT OK" : "TEST v72m : ECHEC");
  return erreurs ? 1 : 0;
}
