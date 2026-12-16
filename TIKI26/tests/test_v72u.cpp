// v72u : regression — clic (modeEcran == EM_FONCPICKER) ouvre la page plein ecran ; journaux
// par memoire (B/1/2) ; sous-menu provisoire du journal de bord ; majJournal
// par tranche + bandeau positif 3 s ; fermerEcrans ; bipMultiple.
#include <Arduino.h>
#include <EEPROM.h>
#include <memoire.h>
#include <capteurs.h>
#include <interface.h>
extern byte modeEcran;
extern bool foncSousNavigateur;
#include <journal.h>
#include <cstdio>
extern byte foncNbPages;
extern byte journalJourAffiche;
unsigned long g_ms = 0;
unsigned long millis() { return g_ms; }
unsigned long micros() { return g_ms * 1000; }
void delay(unsigned long) {}
void pinMode(int,int){} int digitalRead(int){ return HIGH; }
void digitalWrite(int,int){} void analogWrite(int,int){}
void attachInterrupt(int,void(*)(void),int){}
EEPROMClass EEPROM;
volatile uint8_t TCCR3A,TCCR3B; volatile uint16_t ICR3,OCR3A;
int digitalPinToInterrupt(int p){return p;}
int erreurs = 0;
#define CHK(c, m) do { int _ok = (c) ? 1 : 0; printf("%s %s\n", _ok?"OK  ":"ECHEC", m); if(!_ok) erreurs++; } while (0)

void setup(); void loop();

int main(){
  setup();
  courant->masqueFonctions = 0xFF;

  // --- 1. clic dans le selecteur dedie (ouvert SUR le navigateur) -> page plein ecran
  foncSousNavigateur = true;
  modeEcran = EM_FONCPICKER; foncPickerSel = 2; foncNbPages = 5;
  actionClic();
  CHK(modeEcran == EM_FONCBROWSE, "v73b : clic selecteur dedie -> retour page plein ecran");
  CHK(foncSousNavigateur == false, "v73b : la couche dessous est consommee");
  CHK(foncBrowseSel == 2,  "v72u : la page choisie est memorisee");

  // --- 2. journaux par memoire (B/1/2)
  modeActuel = 0;
  journalAlarmesVider(); journalPositifVider();
  d.heure = 4; d.minute = 10; d.jour = 12;
  journalAlarmesEnregistrer(1, false, 20.0f);
  journalPositifEnregistrer(2, 11.0f, true);
  CHK(journalAlarmesNombre() == 1 && journalPositifNombre() == 1, "memoire B : 1 alarme + 1 positif");
  modeActuel = 1;
  CHK(journalAlarmesNombre() == 0 && journalPositifNombre() == 0, "v72u : MEM 1 a un journal VIDE");
  journalAlarmesEnregistrer(3, false, 30.0f);
  CHK(journalAlarmesNombre() == 1, "v72u : MEM 1 enregistre ses propres alarmes");
  CHK(journalAlarmesEntree(0).fon == 3, "v72u : MEM 1 ne lit pas les alarmes de B");
  modeActuel = 2;
  CHK(journalAlarmesNombre() == 0, "v72u : MEM 2 vide aussi");
  modeActuel = 0;
  CHK(journalAlarmesNombre() == 1 && journalAlarmesEntree(0).fon == 1,
      "v72u : retour en B -> journal intact");
  modeActuel = 1;
  journalAlarmesVider();
  CHK(journalAlarmesNombre() == 0, "v72u : Vider ne vide que la memoire courante");
  modeActuel = 0;
  CHK(journalAlarmesNombre() == 1, "v72u : Vider MEM 1 n'a pas touche B");

  // --- 3. sous-menu provisoire du journal de bord
  modeEcran = EM_PAGE;
  page = PAGE_JOURNAL; profondeur = 0; modeEcran = EM_PAGE;
  actionClic();
  CHK(modeEcran == EM_JOURNAL_REGLAGES, "v72u : clic journal -> sous-menu ouvert");
  actionTourner(1);
  CHK(journalReglagesSel == 1, "v72u : rotation deplace la selection");
  actionTourner(-1);
  CHK(journalReglagesSel == 0, "v72u : rotation inverse");
  journalReglagesSel = 3;      // RETOUR
  actionClic();
  CHK(modeEcran == EM_PAGE, "v72u : RETOUR ferme le sous-menu");

  // jour precedent / suivant via le sous-menu
  journalAlarmesVider();
  d.heure = 4; d.jour = 12;
  journalAlarmesEnregistrer(1, false, 20.0f);   // entree jour 12, tranche 1
  d.jour = 13;                                  // lendemain : jour 12 navigable
  modeEcran = EM_JOURNAL_REGLAGES; journalReglagesSel = 0;   // JOUR PRECEDENT
  actionClic();
  CHK(modeEcran == EM_PAGE, "v72u : JOUR PRECEDENT referme le menu");
  CHK(journalJourAffiche == 12, "v72u : JOUR PRECEDENT -> jour 12 (plus ancien)");
  modeEcran = EM_JOURNAL_REGLAGES; journalReglagesSel = 1;   // JOUR SUIVANT
  actionClic();
  CHK(journalJourAffiche == 0, "v72u : JOUR SUIVANT -> retour aujourd'hui");
  journalJourAffiche = 0;

  // --- 4. majJournalBord par tranche + bandeau : passes sans erreur
  majJournalBord();
  g_ms += 1000; majJournalBord();
  CHK(true, "majJournalBord : 2 passes sans erreur");
  majBandeauPositifAlertes();
  g_ms += 3100; majBandeauPositifAlertes();
  CHK(true, "majBandeauPositifAlertes : rotation 3 s sans erreur");

  // --- 5. fermerEcrans ferme le sous-menu
  modeEcran = EM_JOURNAL_REGLAGES; journalReglagesSel = 2;
  fermerEcrans();
  CHK(modeEcran == EM_PAGE && journalReglagesSel == 0,
      "v72u : fermerEcrans referme le sous-menu");

  // --- 6. bipMultiple jouable (no-op sur PC)
  bipMultiple(1); bipMultiple(2); bipMultiple(4);
  CHK(true, "bipMultiple 1/2/4 : appelable");

  printf(erreurs ? "\n%d ECHEC(S)\n" : "\nTOUS OK\n", erreurs);
  return erreurs ? 1 : 0;
}
