// v72m : regression seuil POSITIF (v72h) + migration EEPROM v35 -> v36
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
void setup(); void loop();
void charger();
bool enAlerte(byte i);
const int EEPROM_ADDR_PARAMS = 6;   // cf memoire.cpp (6 + 3 grilles)

int main(){
  if (EEPROM_ADDR_AUX != 6 + 3 * (int)sizeof(Params)) { printf("ECHEC adresse AUX inattendue\n"); return 1; }
  setup();
  courant->masqueFonctions = 0xFFFFFFFFUL;

  // ============ 1) SEMANTIQUE DU SEUIL POSITIF (fonction 0 = VENT) ============
  courant->alarmesMasque   = 1;          // fonction 0 surveillee
  courant->seuilPosMasque  = 0;          // v72r : POSITIF OFF pour l'alerte negative
  courant->seuilAlarme[0]  = 200;        // seuil 20.0 (dixiemes)
  courant->alarmesActives  = 1;

  // --- Alarme "sous le seuil" (seuilBasMasque bit0 = 1) ---
  courant->seuilBasMasque  = 1;
  d.vent = 15.0f;                        // 15 nd < 20
  CHK(enAlerte(0), "sous 20 : 15 nd -> ALERTE");
  CHK(!seuilPosAtteint(0), "sous 20 : 15 nd -> positif NON atteint");
  d.vent = 25.0f;                        // 25 nd > 20
  courant->seuilPosMasque  = 1;          // v72r : POSITIF coche
  CHK(seuilPosAtteint(0), "sous 20 : 25 nd -> seuil POSITIF atteint (sens oppose)");
  CHK(causePositif() == 1, "causePositif : bit 0 seul");
  CHK(!enAlerte(0), "v72r : POSITIF coche -> plus JAMAIS d'alerte negative");

  // --- Alarme "sur le seuil" (seuilBasMasque bit0 = 0) ---
  courant->seuilBasMasque  = 0;
  courant->seuilPosMasque  = 0;          // v72r : sans POSITIF, alerte negative
  d.vent = 15.0f;
  CHK(!enAlerte(0), "sur 20 : 15 nd -> pas d'alerte");
  d.vent = 25.0f;
  CHK(enAlerte(0), "sur 20 : 25 nd -> ALERTE");
  courant->seuilPosMasque  = 1;          // v72r : bascule de sens
  CHK(!enAlerte(0), "v72r : POSITIF coche -> le depassement n'est PAS une alarme");
  d.vent = 15.0f;
  CHK(seuilPosAtteint(0), "sur 20 : 15 nd -> positif atteint (sens oppose)");

  // --- Positif desactive : jamais atteint ---
  courant->seuilPosMasque  = 0;
  d.vent = 15.0f;
  CHK(!seuilPosAtteint(0), "positif DESACTIVE -> jamais atteint");
  CHK(causePositif() == 0, "causePositif : 0 si option desactivee");
  courant->seuilPosMasque  = 1;

  // --- Fonction desactivee : positif ignore ---
  courant->masqueFonctions = 0xFFFFFFFEUL;
  CHK(!seuilPosAtteint(0), "fonction desactivee -> positif ignore");
  courant->masqueFonctions = 0xFFFFFFFFUL;

  // --- Positif actif meme sans surveillance d'alarme ---
  courant->alarmesMasque   = 0;
  d.vent = 15.0f;
  courant->seuilBasMasque  = 0;
  CHK(seuilPosAtteint(0), "positif actif meme sans surveillance d'alarme");

  // --- Positif actif meme avec alarme generale OFF ---
  courant->alarmesActives  = 0;
  CHK(seuilPosAtteint(0), "positif actif meme avec alarme generale OFF");
  courant->alarmesActives  = 1;
  courant->alarmesMasque   = 1;
  courant->seuilBasMasque  = 0;

  // ============ 1bis) v72n : ALERTE MEME ALARME DESACTIVEE ============
  // (le carre d'en-tete montre le triangle rouge au lieu de la croix)
  courant->alarmesActives = 0;           // alarme generale OFF
  courant->alarmesMasque  = 1;           // fonction 0 (VENT) surveillee
  courant->seuilAlarme[0] = 200;         // seuil 20.0
  courant->seuilBasMasque = 0;           // alarme AU-DESSUS du seuil
  courant->seuilPosMasque = 0;           // v72r : POSITIF OFF (sinon bascule de sens)
  d.vent = 25.0f;                        // 25 nd > 20 : seuil depasse
  CHK(alerteQuelconque(), "v72n : seuil depasse meme alarme OFF -> triangle rouge");
  CHK(enAlerte(0), "v72n : enAlerte actif malgre alarme OFF");
  d.vent = 15.0f;                        // retour sous le seuil
  CHK(!alerteQuelconque(), "v72n : plus de depassement -> croix (alarme OFF)");
  courant->alarmesActives = 1;

  // ============ 2) MIGRATION EEPROM v35 -> v36 ============
  EEPROM.mem[0] = 35;                    // version legacy
  LegacyParamsV35 leg;
  memset(&leg, 0, sizeof(leg));
  leg.volumeClic      = 7;
  leg.masqueFonctions = 0x12345678UL;
  leg.veille1         = 2;
  int addr = EEPROM_ADDR_PARAMS;
  for (byte i = 0; i < 3; i++) { EEPROM.put(addr, leg); addr += (int)sizeof(LegacyParamsV35); }
  const int OLD_AUX = EEPROM_ADDR_PARAMS + 3 * (int)sizeof(LegacyParamsV35);
  EEPROM.mem[OLD_AUX] = 0xD7;            // AUX_MAGIC
  for (byte i = 0; i < 3; i++) {
    uint32_t m = 0xAAA0000UL + i;  EEPROM.put(OLD_AUX + 1 + i*4, m);
    uint8_t  o[4] = {1,2,3,4};     EEPROM.put(OLD_AUX + 13 + i*4, o);
    uint8_t  o2[8] = {5,6,7,8,9,10,11,12}; EEPROM.put(OLD_AUX + 25 + i*8, o2);
  }
  masqueAccueil[1] = 0; ordreAccueil[1][0] = 0;   // force la relecture
  charger();
  CHK(EEPROM.read(0) == 37, "migration v35 : version finale 37 (chaine complete)");
  CHK(custom[0].volumeClic == 7, "migration v35 : reglages conserves");
  CHK(custom[0].masqueFonctions == 0x12345678UL, "migration v35 : masque fonctions conserve");
  CHK(custom[0].veille1 == 2, "migration v35 : veille1 conservee");
  CHK(custom[0].seuilPosMasque == 0, "migration v35 : seuilPosMasque = 0 (desactive)");
  CHK(masqueAccueil[1] == 0xAAA0001UL, "migration v35 : masque accueil MEM1 recopie");
  CHK(masqueAccueil[2] == 0xAAA0002UL, "migration v35 : masque accueil MEM2 recopie");
  CHK(ordreAccueil[1][0] == 1 && ordreAccueil[1][3] == 4, "migration v35 : ordre vert recopie");
  CHK(EEPROM.read(EEPROM_ADDR_AUX) == 0xD7, "migration v35 : AUX MAGIC a la nouvelle adresse");

  printf("%s\n", erreurs ? "TEST v72h : ECHECS" : "TEST v72h : TOUT OK");
  return erreurs;
}
