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
void actionClic(); void actionTourner(int);
byte alertesListe(byte* liste);
void ouvrirFicheAlarme(byte fon);
extern byte alertesSelection, alarmeInstrumentSelection;
extern bool alarmeMenuOuvert, editionAlarme;
extern bool alertesChoix;
extern int page;
extern byte journalDebutAlertes;

void presser() { __sw = LOW; g_ms += 40; loop(); g_ms += 40; loop(); }
void relacher() { __sw = HIGH; g_ms += 40; loop(); g_ms += 40; loop(); }

int main(){
  setup();
  courant->masqueFonctions = 0xFFFFFFFFUL;
  courant->alarmesMasque = (1UL<<0)|(1UL<<5);      // VENT (index 0) + fonction 5 surveillees
  courant->seuilAlarme[0] = 120; courant->seuilBasMasque = 0;  // alerte si VENT > 12 nd
  d.vent = 15.0f;                              // v74d : la passerelle est aleatoire -> on force
  page = PAGE_ALERTES;
  alertesSelection = 0;
  journalAlarmesAjouter(5, false, 25.3f);          // 1 ligne de journal
  // --- 1) v72m : la rotation sans clic fait defiler les PAGES ---
  actionTourner(1);
  CHK(page != PAGE_ALERTES, "rotation sans clic : defilement des pages (pas de selection)");
  page = PAGE_ALERTES;
  actionClic();
  CHK(alertesChoix, "1er clic : mode choix active");
  // --- selection par encodeur (1 alerte + 1 journal = 2 lignes) ---
  actionTourner(1);
  CHK(alertesSelection == 1 && page == PAGE_ALERTES, "rotation : ligne suivante");
  actionTourner(1);
  CHK(alertesSelection == 0, "rotation : boucle sur la 1re ligne");
  // --- 2) clic sur une alerte en cours -> fiche de la fonction ---
  alertesSelection = 0;
  byte liste[33]; byte nbA = alertesListe(liste);
  // force une alerte : vent = 25 nd > seuil 20 (simu oscille, on force la valeur)
  actionClic();
  CHK(page == PAGE_ALARMES && alarmeMenuOuvert && editionAlarme,
      "clic alerte -> fiche d'alarme ouverte");
  // --- 3) ouvrirFicheAlarme direct : positionne la bonne ligne ---
  ouvrirFicheAlarme(5);
  CHK(alarmeInstrumentSelection == 2, "fiche fonction 5 -> ligne 2 (liste triee v72q : suivies en tete)");
  CHK(fonctionDeLigneAlarme(1) == 0, "ligne 1 -> VENT (suivie negative, tri v72q)");
  // --- 4) journal : une entree -> clic ouvre sa fiche ---
  alarmeMenuOuvert = false; editionAlarme = false; page = PAGE_ALERTES;
  alertesChoix = true;                 // v72m : le mode choix reste actif
  nbA = alertesListe(liste);           // peut etre 0 si pas d'alerte en cours
  alertesSelection = nbA;              // 1re ligne du journal
  actionClic();
  CHK(page == PAGE_ALARMES && alarmeMenuOuvert && editionAlarme,
      "clic journal -> fiche de la fonction journalisee");
  printf("%s\n", erreurs ? "TEST ALERTES : ECHECS" : "TEST ALERTES : TOUT OK");
  return erreurs;
}
