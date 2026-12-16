// v74b : DS3231 (decodage BCD + validite) et BMP180 (maths de compensation)
#include <Arduino.h>
#include <EEPROM.h>
#include <memoire.h>
#include <capteurs.h>
#include <i2c_capteurs.h>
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

// Calibration du BMP180 : constantes d'exemple du datasheet Bosch.
static const int16_t CAL[11] = { 408, -72, -14383, 32741, 32757, 23153,
                                 6190, 4, -32768, -8711, 2868 };

static bool decoder(const byte* b, byte st, byte* out) {
  return decoderDateDS3231(b, st, &out[0], &out[1], &out[2], &out[3], &out[4], &out[5]);
}

int main(){
  setup();

  // ---------- 1) DECODAGE DS3231 ----------
  byte b[7] = {0x26, 0x47, 0x11, 0x04, 0x22, 0x12, 0x26}; // 11h47:26, 22/12/26
  byte o[6];
  CHK(decoder(b, 0x00, o), "date valide acceptee");
  CHK(o[0] == 11 && o[1] == 47 && o[2] == 26, "BCD heure : 11:47:26");
  CHK(o[3] == 22 && o[4] == 12 && o[5] == 26, "BCD date : 22/12/2026");

  byte b12[7] = {0x00, 0x30, 0x62, 0x04, 0x22, 0x12, 0x26}; // 12 h mode PM 2
  CHK(decoder(b12, 0x00, o) && o[0] == 14, "mode 12 h PM : 2 h -> 14 h");
  byte b12b[7] = {0x00, 0x30, 0x42, 0x04, 0x22, 0x12, 0x26}; // 12 h AM 2
  CHK(decoder(b12b, 0x00, o) && o[0] == 2, "mode 12 h AM : 2 h -> 2 h");

  byte bosf[7] = {0x26, 0x47, 0x11, 0x04, 0x16, 0x12, 0x26};
  CHK(!decoder(bosf, 0x80, o), "OSF (oscillateur arrete) -> refuse");

  byte binv[7] = {0x26, 0x47, 0x11, 0x04, 0x16, 0x00, 0x26}; // mois 0
  CHK(!decoder(binv, 0x00, o), "mois 0 -> refuse");
  byte bvieux[7] = {0x26, 0x47, 0x11, 0x04, 0x01, 0x01, 0x00}; // an 2000
  CHK(!decoder(bvieux, 0x00, o), "module jamais regle (an 2000) -> refuse");

  // ---------- 2) MATHS BMP180 ----------
  bmp180ChargerCalibration(CAL);
  float t = bmp180Temperature(27398);
  CHK(t > 5.0f && t < 20.0f, "temperature plausible pour UT=27398");
  float t2 = bmp180Temperature(28000);
  CHK(t2 > t, "temperature croissante avec UT");

  long p0 = bmp180Pression(27398, 23843UL, 0);
  CHK(p0 > 64000 && p0 < 76000, "pression plausible pour UP=23843 (oss=0)");
  long p1 = bmp180Pression(27398, 24500UL, 0);
  CHK(p1 > p0, "pression croissante avec UP");
  long p3 = bmp180Pression(27398, 23843UL << 3, 3);   // meme brut, oss=3
  CHK(fabsf((float)p3 - (float)p0) < 300.0f, "oss 0 et 3 coherents (meme pression)");

  // ---------- 3) BUS ABSENT : aucun effet ----------
  CHK(!rtcPresente() && !bmpPresente(), "PC sans bus I2C : capteurs absents");
  float avantT = d.tAir, avantP = d.pAtmo;
  byte avH = d.heure, avMi = d.minute;
  rtcEcrireReglage(10, 20, 3, 1, 26);
  capteursI2C_tic();
  CHK(d.tAir == avantT && d.pAtmo == avantP, "tic sans capteurs : d.* intactes");
  CHK(d.heure == avH && d.minute == avMi, "tic sans RTC : horloge intacte");

  printf("----\n%s (%d erreur(s))\n", erreurs ? "ECHEC" : "PASS", erreurs);
  return erreurs ? 1 : 0;
}
