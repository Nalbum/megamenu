// v72q : regression liste d'alarmes TRIEE (negatives, positives, non suivies)
// + pastille d'etat + reclassement au basculement suivi/positif
#include <Arduino.h>
#include <EEPROM.h>
#include <memoire.h>
#include <capteurs.h>
#include <interface.h>
#include <journal.h>
#include <cstdio>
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
  courant->masqueFonctions = 0x3F;   // 6 fonctions actives (0..5)

  // Etat initial :
  //  fon 0 : suivie NEGATIVE ; fon 3 : suivie NEGATIVE
  //  fon 1 : suivie POSITIVE ; fon 4 : suivie POSITIVE
  //  fon 2 : non suivie      ; fon 5 : non suivie
  courant->alarmesMasque  = (1UL << 0) | (1UL << 1) | (1UL << 3) | (1UL << 4);
  courant->seuilPosMasque = (1UL << 1) | (1UL << 4);

  // Ordre trie attendu : 0,3 (negatives) puis 1,4 (positives) puis 2,5
  CHK(fonctionDeLigneAlarme(1) == 0, "ligne 1 -> fon 0 (negative)");
  CHK(fonctionDeLigneAlarme(2) == 3, "ligne 2 -> fon 3 (negative)");
  CHK(fonctionDeLigneAlarme(3) == 1, "ligne 3 -> fon 1 (positive)");
  CHK(fonctionDeLigneAlarme(4) == 4, "ligne 4 -> fon 4 (positive)");
  CHK(fonctionDeLigneAlarme(5) == 2, "ligne 5 -> fon 2 (non suivie)");
  CHK(fonctionDeLigneAlarme(6) == 5, "ligne 6 -> fon 5 (non suivie)");
  CHK(ligneDeFonctionAlarme(0) == 1, "fon 0 -> ligne 1");
  CHK(ligneDeFonctionAlarme(1) == 3, "fon 1 -> ligne 3");
  CHK(ligneDeFonctionAlarme(2) == 5, "fon 2 -> ligne 5");
  CHK(fonctionDeLigneAlarme(0) == 255, "ligne 0 (SON) -> 255");
  CHK(fonctionDeLigneAlarme(nbLignesAlarmes() - 1) == 255, "ligne RETOUR -> 255");

  // --- Ajout d'un suivi : fon 2 devient suivie NEGATIVE -> tete de liste ---
  // Tri stable : groupe negatif = {0,2,3} (index croissant)
  courant->alarmesMasque |= (1UL << 2);
  CHK(ligneDeFonctionAlarme(2) == 2, "fon 2 suivie -> reclassee ligne 2 (negatives)");
  CHK(fonctionDeLigneAlarme(2) == 2 && fonctionDeLigneAlarme(3) == 3,
      "groupe negatif = 0,2,3");
  CHK(fonctionDeLigneAlarme(4) == 1 && fonctionDeLigneAlarme(5) == 4,
      "positives poussees apres");

  // --- Activation POSITIF sur fon 2 -> 2e groupe (positives = 1,2,4) ---
  courant->seuilPosMasque |= (1UL << 2);
  CHK(ligneDeFonctionAlarme(2) == 4, "fon 2 positive -> reclassee ligne 4 (positives)");
  CHK(fonctionDeLigneAlarme(3) == 1 && fonctionDeLigneAlarme(4) == 2
      && fonctionDeLigneAlarme(5) == 4, "ordre negatives,positives,non-suivies");

  // --- Retrait du suivi de fon 1 (positif encore coche) -> groupe gris ---
  courant->alarmesMasque &= ~(1UL << 1);
  CHK(ligneDeFonctionAlarme(1) == 5, "fon 1 non suivie -> groupe gris (l.5)");
  CHK(fonctionDeLigneAlarme(3) == 2 && fonctionDeLigneAlarme(4) == 4,
      "ligne 3 -> fon 2, ligne 4 -> fon 4 (positives restantes)");

  // --- Dessins : fumee (liste puis fiche), pas de crash ---
  g_ms += 1100;
  alarmeMenuOuvert = true; editionAlarme = false; page = PAGE_ALARMES;
  dessinerPageAlarmes();
  CHK(true, "dessinerPageAlarmes (liste triee) : ok");
  editionAlarme = true;
  alarmeInstrumentSelection = ligneDeFonctionAlarme(4);
  alarmeChampSelection = 3;
  dessinerPageAlarmes();
  CHK(true, "dessinerPageAlarmes (fiche, champ POSITIF) : ok");

  // --- Rappel semantique POSITIF (independante du suivi) ---
  courant->alarmesMasque = 0;
  courant->seuilPosMasque = (1UL << 0);
  courant->seuilBasMasque = 1;      // alarme "sous le seuil"
  courant->seuilAlarme[0] = 200;
  d.vent = 25.0f;
  CHK(seuilPosAtteint(0), "positif atteint sans suivi (25 > 20, alarme 'sous')");
  CHK(!enAlerte(0), "pas d'alerte negative sans suivi");
  CHK(causePositif() == 1, "causePositif : bit 0");

  // --- v72r : POSITIF coche = l'alarme change de SENS ---
  courant->alarmesMasque = (1UL << 0);
  courant->seuilBasMasque = 1;
  courant->seuilAlarme[0] = 200;
  d.vent = 15.0f;
  CHK(!enAlerte(0), "v72r : POSITIF coche -> pas d'alerte negative (15 < 20)");
  courant->seuilPosMasque = 0;
  CHK(enAlerte(0), "v72r : POSITIF decoche -> alerte negative retablie");
  courant->seuilPosMasque = (1UL << 0);

  // --- v72r : bandeau POSITIF de la page ALERTES (fumee, pas de crash) ---
  page = PAGE_ALERTES; alarmeMenuOuvert = false; editionAlarme = false;
  d.vent = 25.0f;
  g_ms += 1100;
  majPageAlertes();
  CHK(true, "majPageAlertes + bandeau POSITIF : ok");
  CHK(causePositif() == 1 && !enAlerte(0),
      "v72r : depassement positif present SANS etre une alarme");

  // --- v72s : journal positif horodate (10 max, ecrase) ---
  d.heure = 10; d.minute = 11; d.seconde = 12;
  journalPositifAjouter(3, 12.3f);
  journalPositifAjouter(5, 45.6f);
  CHK(journalPositifNombre() == 2, "journal positif : 2 entrees");
  CHK(journalPositifEntree(0).fon == 5 && journalPositifEntree(0).val10 == 456,
      "journal positif : entree 0 = la plus recente");
  CHK(journalPositifEntree(1).fon == 3 && journalPositifEntree(1).heure == 10,
      "journal positif : horodatage conserve");
  for (byte i = 0; i < 8; i++) journalPositifAjouter(1, 1.0f);
  CHK(journalPositifNombre() == 10, "journal positif : plafonne a 10");
  CHK(journalPositifEntree(9).fon == 3, "journal positif : la plus ancienne (fon 3) encore la");
  journalPositifAjouter(7, 7.7f);
  CHK(journalPositifNombre() == 10 && journalPositifEntree(9).fon == 5,
      "journal positif : ecrase la plus ancienne (fon 5)");

  // --- v72t : HORODATAGE SANS DOUBLON (tranches de 3 h, extremes) ---
  journalAlarmesVider(); journalPositifVider();
  d.jour = 14; d.heure = 5; d.minute = 0; d.seconde = 0;
  CHK(journalAlarmesEnregistrer(0, false, 25.0f), "v72t : 1re alerte vent -> entree");
  CHK(!journalAlarmesEnregistrer(0, false, 24.0f),
      "v72t : encore en alerte, moins severe -> rien");
  CHK(journalAlarmesNombre() == 1, "v72t : pas de doublon");
  CHK(journalAlarmesEnregistrer(0, false, 27.5f), "v72t : extreme plus severe -> remplace");
  CHK(journalAlarmesNombre() == 1 && journalAlarmesEntree(0).val10 == 275,
      "v72t : valeur remplacee (27.5)");
  d.heure = 8;
  CHK(journalAlarmesEnregistrer(0, false, 22.0f), "v72t : tranche 3h suivante -> nouvelle entree");
  CHK(journalAlarmesNombre() == 2, "v72t : 2 tranches = 2 lignes");
  d.heure = 5;
  CHK(!journalAlarmesEnregistrer(0, false, 26.0f),
      "v72t : retour tranche 1 : 26 < 27.5 -> pas de reecriture");
  CHK(journalAlarmesEntree(1).val10 == 275, "v72t : l'extreme 27.5 est conserve");
  journalPositifVider();
  d.heure = 5;
  CHK(journalPositifEnregistrer(2, 12.0f, true), "v72t : 1er positif -> entree");
  CHK(!journalPositifEnregistrer(2, 11.0f, true), "v72t : positif moins severe -> rien");
  CHK(journalPositifNombre() == 1, "v72t : positif pas de doublon");
  CHK(journalPositifEnregistrer(2, 13.4f, true), "v72t : positif plus severe -> remplace");
  CHK(journalPositifNombre() == 1 && journalPositifEntree(0).val10 == 134,
      "v72t : positif 13.4 remplace");

  printf(erreurs ? "\n%d ECHEC(S)\n" : "\nTOUS OK\n", erreurs);
  return erreurs ? 1 : 0;
}
