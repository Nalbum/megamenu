// v74a : hysteresis d'alarme, tendance 10 min, integrite EEPROM (CRC8 + usine)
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

// Ring des moyennes-minute (non static dans capteurs.cpp)
extern int16_t moyMinute[][MOY_MIN_DEPTH];
extern byte moyMinPos, moyMinCount;

int main(){
  setup();

  // ============ 1) HYSTERESIS : plus de clignotement au ras du seuil ============
  courant->masqueFonctions = 0xFFFFFFFFUL;
  courant->alarmesMasque   = 1;      // fonction 0 (VENT) surveillee
  courant->seuilPosMasque  = 0;
  courant->alarmesActives  = 1;
  courant->seuilBasMasque  = 0;      // alarme quand la valeur DEPASSE le seuil
  courant->seuilAlarme[0]  = 200;    // seuil 20,0 -> marge d'hysteresis 10 % = 2,0
  reinitialiserHysteresis();

  d.vent = 25.0f;
  CHK(enAlerte(0), "25 nd > 20 -> ALERTE");
  d.vent = 19.5f;
  CHK(enAlerte(0), "19,5 nd (dans la marge de 2,0) -> ENCORE alerte (hysteresis)");
  d.vent = 17.0f;
  CHK(!enAlerte(0), "17 nd < 18 (seuil - marge) -> alarme relachee");
  d.vent = 19.5f;
  CHK(!enAlerte(0), "19,5 nd apres relachement -> PAS de nouvelle alerte");

  // Une fonction desactivee pendant l'alerte efface l'accroche
  reinitialiserHysteresis();
  d.vent = 25.0f; enAlerte(0);              // accrochee
  d.vent = 19.5f;
  CHK(enAlerte(0), "accrochee : 19,5 nd -> encore alerte");
  courant->alarmesMasque = 0; enAlerte(0);  // desactivee -> accroche effacee
  courant->alarmesMasque = 1;
  d.vent = 19.5f;
  CHK(!enAlerte(0), "desactivation/reactivation : l'accroche a ete effacee");

  reinitialiserHysteresis();
  d.vent = 20.5f;
  CHK(enAlerte(0), "apres reset : 20,5 nd redeclenche (depassement franc)");

  // ============ 2) TENDANCE sur les moyennes-minute ============
  byte f = 1;
  if (f >= NB_FONCTIONS) f = 0;
  moyMinPos = 0; moyMinCount = MOY_MIN_DEPTH;
  for (byte k = 0; k < MOY_MIN_DEPTH; k++) moyMinute[f][k] = (int16_t)(100 + 2 * k);
  CHK(tendanceInstrument(f) == 1,  "+2/min pendant 10 min -> tendance MONTANTE");
  for (byte k = 0; k < MOY_MIN_DEPTH; k++) moyMinute[f][k] = (int16_t)(300 - 2 * k);
  CHK(tendanceInstrument(f) == -1, "-2/min pendant 10 min -> tendance DESCENDANTE");
  for (byte k = 0; k < MOY_MIN_DEPTH; k++) moyMinute[f][k] = 150;
  CHK(tendanceInstrument(f) == 0,  "stable -> tendance NULLE");
  moyMinCount = 10;
  CHK(tendanceInstrument(f) == 0,  "historique insuffisant (< 11 min) -> 0");
  moyMinCount = MOY_MIN_DEPTH;

  // ============ 3) INTEGRITE EEPROM : CRC8 -> remise a l'usine ============
  rafraichirCRC();
  verifierIntegrite();
  CHK(EEPROM.read(0) == EEPROM_VERSION, "CRC coherent : pas de fausse alerte");

  courant->alarmesMasque = 0xDEADBEEFUL;
  sauverForce();
  rafraichirCRC();
  CHK(EEPROM.read(0) == EEPROM_VERSION, "sauvegarde + CRC a jour");

  EEPROM.update(30, (byte)(EEPROM.read(30) ^ 0xFF));   // corruption d'un octet
  verifierIntegrite();
  CHK(EEPROM.read(0) == 255, "CRC fausse apres corruption -> version 255");
  charger();
  CHK(EEPROM.read(0) == EEPROM_VERSION, "charger() : remise a l'usine, version reecrite");
  CHK(courant->alarmesMasque != 0xDEADBEEFUL, "reglages corrompus remplaces par l'usine");
  rafraichirCRC();
  verifierIntegrite();
  CHK(EEPROM.read(0) == EEPROM_VERSION, "apres re-usinage : CRC re-coherent");

  printf("----\n%s (%d erreur(s))\n", erreurs ? "ECHEC" : "PASS", erreurs);
  return erreurs ? 1 : 0;
}
