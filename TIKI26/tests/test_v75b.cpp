// v75b : picker accueil — familles cliquables, table lignes/fonctions,
// confirmation "TOUT DESACTIVER", mode ORDRE compatible titres de familles.
#include <Arduino.h>
#include <EEPROM.h>
#include <memoire.h>
#include <capteurs.h>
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
#define CHK(c, m) do { printf("%s %s\n", (c)?"OK  ":"ECHEC", m); if(!(c)) erreurs++; } while (0)

#include <interface.h>
extern byte modeEcran;
void setup(); void loop();
void actionClic(); void actionTourner(int);

int main(){
  setup();

  // ============ 1) TABLE LIGNES / FONCTIONS ============
  ouvrirConfigurationAccueil();
  CHK(modeEcran == EM_HOMEPICKER, "picker accueil ouvert");
  CHK(PICKER_NB_LIGNES == 63, "PICKER_NB_LIGNES = 63 (5 + 8 titres + 47 + 2 + 1)");
  bool tousPresents = true, uniques = true;
  bool vu[47] = {false};
  byte nbTitres = 0;
  for (byte r = 5; r < PICKER_NB_LIGNES - 3; r++) {
    byte fn = fonctionDeLigne(r);
    if (fn == 255) { nbTitres++; continue; }
    if (fn >= 47) { tousPresents = false; continue; }
    if (vu[fn]) uniques = false;
    vu[fn] = true;
  }
  CHK(nbTitres == 8, "8 titres de familles dans la liste");
  CHK(uniques, "chaque fonction apparait une seule fois");
  bool allThere = true;
  for (byte f = 0; f < 47; f++) if (!vu[f]) allThere = false;
  CHK(allThere && tousPresents, "les 47 fonctions sont mappees (aller-retour coherent)");
  CHK(fonctionDeLigne(0) == 255 && fonctionDeLigne(4) == 255, "lignes d'options -> 255");
  CHK(familleDeLigne(5) == 0 && nomFamille(0) != 0, "ligne 5 = 1re famille (NAVIGATION)");
  CHK(familleDeLigne(6) == -1 && fonctionDeLigne(6) != 255, "ligne 6 = fonction");

  // ============ 2) ROTATION SANS SAUT DE TITRE ============
  pickerSelection = 6;
  actionTourner(1);
  CHK(pickerSelection == 7, "rotation : ligne suivante simple");
  pickerSelection = PICKER_NB_LIGNES - 4;        // derniere fonction (TCPA, ligne 59)
  actionTourner(1);
  CHK(pickerSelection == PICKER_NB_LIGNES - 3, "rotation : passe aux actions apres TCPA");
  pickerSelection = PICKER_NB_LIGNES - 1;        // RETOUR
  actionTourner(1);
  CHK(pickerSelection == 0, "rotation : boucle complete par le haut");

  // ============ 3) CLIC TITRE DE FAMILLE : ENERGIE (12 fonctions) ============
  courant->masqueFonctions = 0xFFFFFFFFFFFFFFFFULL;
  masqueAccueil[0] = 0; masqueAccueil2[0] = 0;
  byte energie[12] = {6,7,9,15,27,10,11,28,29,8,39,40};
  // titre ENERGIE = ligne 35 (5 + 10 NAV + 1 + 5 COMPAS + 1 + 5 VENT + 1 + 6 MOTEUR + 1)
  CHK(familleDeLigne(35) >= 0 && fonctionDeLigne(36) == 6, "ligne 35 = titre ENERGIE (36 = B200)");
  pickerSelection = 35;
  actionClic();                                   // tout actif -> TOUT desactiver
  bool aucune = true;
  for (byte k = 0; k < 12; k++)
    if (courant->masqueFonctions & (1ULL << energie[k])) aucune = false;
  CHK(aucune, "clic titre : famille ENERGIE desactivee");
  actionClic();                                   // rien d'actif -> TOUT activer
  bool tous = true;
  for (byte k = 0; k < 12; k++)
    if (!(courant->masqueFonctions & (1ULL << energie[k]))) tous = false;
  CHK(tous, "re-clic titre : famille ENERGIE reactivee");
  // une fonction hors famille non touchee
  CHK((courant->masqueFonctions & (1ULL << 1)) != 0, "hors famille : VITESSE intacte");

  // ============ 4) TOUT DESACTIVER AVEC CONFIRMATION ============
  courant->masqueFonctions = 0xFFFFFFFFFFFFFFFFULL;
  pickerSelection = PICKER_NB_LIGNES - 2;         // ligne TOUT DESACTIVER
  actionClic();
  CHK(courant->masqueFonctions == 0xFFFFFFFFFFFFFFFFULL, "1er clic : RIEN n'est desactive");
  CHK(confirmRaz, "1er clic : confirmation en attente");
  g_ms += 5000;                                   // confirmation expiree
  actionClic();
  CHK(courant->masqueFonctions == 0xFFFFFFFFFFFFFFFFULL, "confirmation expiree : rien n'est desactive");
  CHK(confirmRaz, "confirmation expiree : le clic RE-ARME la confirmation");
  g_ms += 1000;
  actionClic();                                   // 2e clic DANS le delai
  CHK(courant->masqueFonctions == 0 && confirmRaz == false,
      "2e clic confirme : tout desactive");
  courant->masqueFonctions = 0xFFFFFFFFFFFFFFFFULL;

  // ============ 5) MODE ORDRE : titres ignores ============
  masqueAccueil[0] = (1ULL << 2) | (1ULL << 5) | (1ULL << 7);
  masqueAccueil2[0] = 0;
  ordreSel = 0;
  pickerSelection = 2;                            // ligne "Ordre"
  actionClic();                                   // demarre le mode ORDRE (groupe vert)
  CHK(ordreSel == 1, "mode ORDRE demarre");
  CHK(fonctionDeLigne(pickerSelection) == 2, "curseur sur la 1re case du groupe (VITESSE)");
  actionClic();                                   // place la 1re case
  CHK(ordreCpt == 1, "case 1 placee");
  actionTourner(1);                               // doit SAUTER les titres
  CHK(fonctionDeLigne(pickerSelection) == 5, "rotation ORDRE : prochaine case libre (EAU)");
  CHK(familleDeLigne(pickerSelection) == -1, "rotation ORDRE : jamais sur un titre");

  printf("%s\n", erreurs ? "TEST v75b : ECHECS" : "TEST v75b : TOUT OK");
  return erreurs;
}
