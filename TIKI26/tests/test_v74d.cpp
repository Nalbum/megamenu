// v74d : passerelle NMEA simulee — plausibilite et coherence sur 1 heure
#include <Arduino.h>
#include <EEPROM.h>
#include <memoire.h>
#include <capteurs.h>
#include <cstdio>
#include <cmath>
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

void setup(); void loop();

static bool fini(float v) { return isfinite(v); }

int main(){
  setup();
  float lat0 = d.latitude, lon0 = d.longitude;
  bool vuMoteur = false, vuVoile = false, vuSolaire = false;
  bool ok = true;

  // 1 heure simulee, pas de 250 ms (4 calculs/s comme sur le Mega)
  for (int t = 0; t < 14400; t++) {
    g_ms += 250UL;
    loop();
    ok &= fini(d.vent) && fini(d.pAtmo) && fini(d.v200) && fini(d.soc) &&
          fini(d.rpm) && fini(d.latitude) && fini(d.logm);
    if (d.moteur) vuMoteur = true; else vuVoile = true;
    if (d.pPV > 30.0f) vuSolaire = true;
  }
  CHK(ok, "toutes les valeurs restent finies pendant 1 h");
  CHK(vuMoteur && vuVoile, "alternance voile / moteur observee");
  CHK(vuSolaire, "le solaire produit (jour)");
  CHK(d.vent >= 0.0f && d.vent <= 32.0f, "vent dans la plage");
  CHK(d.pAtmo > 1000.0f && d.pAtmo < 1023.0f, "pression dans la plage");
  CHK(d.soc > 30.0f && d.soc < 100.0f, "SOC dans la plage");
  CHK(d.v200 > 11.5f && d.v200 < 14.5f, "tension batterie dans la plage");
  CHK(fabsf(d.latitude - lat0) < 0.001f && fabsf(d.longitude - lon0) < 0.001f,
      "GPS : derive bornee (~100 m max)");
  CHK(d.logm > 1.0f, "le log avance avec la vitesse");
  CHK(d.fond > 5.0f && d.fond < 14.5f, "profondeur dans la plage maree");
  CHK(d.humi >= 50.0f && d.humi <= 98.0f, "humidite dans la plage");
  CHK(d.carburant > 4.0f && d.carburant <= 100.0f, "carburant dans la plage");
  if (d.moteur) CHK(d.rpm > 500.0f && d.pHuil > 1.0f, "moteur : RPM + pression huile");
  else          CHK(d.rpm == 0.0f, "voile : RPM nul");

  printf("----\n%s (%d erreur(s))\n", erreurs ? "ECHEC" : "PASS", erreurs);
  return erreurs ? 1 : 0;
}
