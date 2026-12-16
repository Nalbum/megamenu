#include "i2c_capteurs.h"
#include "capteurs.h"
#include <Wire.h>

// ---------------------------------------------------------------------------
//  DS3231 (adresse 0x68) : 0x00..0x06 = sec/min/h(jour de semaine/jour/mois/an
//  en BCD. Bit 7 du statut (0x0F) = OSF : oscillateur arrete (pile morte ou
//  jamais reglee) -> heure non fiable. On exige aussi an >= 2025 : un module
//  neuf encore a 2000 est ignore jusqu'au premier reglage de l'horloge.
//  SQW (pin 18) et 32K (pin 19) ne sont PAS utilises par le logiciel.
// ---------------------------------------------------------------------------
#define ADR_RTC   0x68
#define ADR_BMP   0x77

static bool rtcOK = false;
static bool bmpOK = false;
static bool relireRTC = false;
static unsigned long msDerniereRTC = 0;

static byte bcd(byte v)     { return (byte)((v >> 4) * 10 + (v & 0x0F)); }
static byte bin2bcd(byte v) { return (byte)(((v / 10) << 4) | (v % 10)); }

static bool i2cLire(byte adr, byte reg, byte* buf, byte n) {
  Wire.beginTransmission(adr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(adr, n) != n) return false;
  for (byte k = 0; k < n; k++) buf[k] = Wire.read();
  return true;
}

bool decoderDateDS3231(const byte* b, byte statut,
                       byte* h, byte* mi, byte* s, byte* jo, byte* mo, byte* an) {
  if (statut & 0x80) return false;                    // OSF : oscillateur arrete
  byte hh;
  if (b[2] & 0x40) {                                  // mode 12 h
    hh = bcd(b[2] & 0x1F);
    if (b[2] & 0x20) hh = (byte)((hh % 12) + 12);
  } else {
    hh = bcd(b[2] & 0x3F);                            // mode 24 h
  }
  byte ss = bcd(b[0] & 0x7F), mn = bcd(b[1] & 0x7F);
  byte jr = bcd(b[4] & 0x3F), ms = bcd(b[5] & 0x1F), aa = bcd(b[6]);
  if (ss > 59 || mn > 59 || hh > 23) return false;
  if (jr < 1 || jr > 31 || ms < 1 || ms > 12) return false;
  if (aa < 25) return false;                          // module jamais regle
  *s = ss; *mi = mn; *h = hh; *jo = jr; *mo = ms; *an = aa;
  return true;
}

static bool rtcLire(byte* h, byte* mi, byte* s, byte* jo, byte* mo, byte* an) {
  byte b[7], st;
  if (!i2cLire(ADR_RTC, 0x00, b, 7)) return false;
  if (!i2cLire(ADR_RTC, 0x0F, &st, 1)) return false;
  return decoderDateDS3231(b, st, h, mi, s, jo, mo, an);
}

static void rtcAppliquer(byte h, byte mi, byte s, byte jo, byte mo, byte an) {
  heureBase = h;  minuteBase = mi;
  d.heure = h;    d.minute = mi;   d.seconde = s;
  d.jour = jo;    d.mois = mo;     d.annee = 2000 + an;
  startMillis = millis() - (unsigned long)s * 1000UL;  // les secondes s'alignent
}

void rtcEcrireReglage(int8_t h, int8_t mi, int8_t jo, int8_t mo, int8_t an) {
  if (!rtcOK) return;
  Wire.beginTransmission(ADR_RTC);
  Wire.write((byte)0x00);                             // secondes = 00
  Wire.write(bin2bcd(0));
  Wire.write(bin2bcd((byte)constrain((int)mi, 0, 59)));
  Wire.write(bin2bcd((byte)constrain((int)h, 0, 23)));  // bit6 = 0 : mode 24 h
  Wire.write((byte)0x01);                             // jour de semaine (inutilise)
  Wire.write(bin2bcd((byte)constrain((int)jo, 1, 31)));
  Wire.write(bin2bcd((byte)constrain((int)mo, 1, 12)));
  Wire.write(bin2bcd((byte)constrain((int)an, 0, 99)));
  Wire.endTransmission();
  Wire.beginTransmission(ADR_RTC);
  Wire.write((byte)0x0F); Wire.write((byte)0x00);     // efface OSF
  Wire.endTransmission();
  rtcForcerRelecture();
}

void rtcForcerRelecture() { relireRTC = true; }

// ---------------------------------------------------------------------------
//  BMP180 (adresse 0x77, id 0xD0 = 0x55). Mesure NON BLOQUANTE : on lance la
//  conversion puis on reviendra la lire (une boucle = jamais plus de 4 ms
//  d'attente). Resolution max (OSS = 3) : ~0,01 hPa, 26 ms de conversion.
//  Surcharge raisonnable : une mesure complete toutes les 10 s.
// ---------------------------------------------------------------------------
static int16_t AC1, AC2, AC3, bmB1, bmB2, MB, MC, MD;
static uint16_t AC4, AC5, AC6;
static float tAirCache = 0.0f, pAtmoCache = 0.0f;
static byte  bmpEtat = 0;              // 0=pret 1=attend T 2=attend P
static long  UT = 0;
static unsigned long bmpT0 = 0, bmpDerniere = 0;

void bmp180ChargerCalibration(const int16_t v[11]) {
  AC1 = v[0]; AC2 = v[1]; AC3 = v[2];
  AC4 = (uint16_t)v[3]; AC5 = (uint16_t)v[4]; AC6 = (uint16_t)v[5];
  bmB1 = v[6]; bmB2 = v[7];
  MB  = v[8]; MC  = v[9]; MD  = v[10];
}

float bmp180Temperature(long ut) {
  long X1 = ((ut - (long)AC6) * (long)AC5) >> 15;
  long X2 = ((long)MC * 2048) / (X1 + MD);
  long bmB5 = X1 + X2;
  return (float)((bmB5 + 8) >> 4) / 10.0f;
}

long bmp180Pression(long ut, unsigned long up, byte oss) {
  long bmB5 = ((((ut - (long)AC6) * (long)AC5) >> 15) + ((long)MC * 2048) /
             ((((ut - (long)AC6) * (long)AC5) >> 15) + MD));
  long bmB6 = bmB5 - 4000;
  long X1 = ((long)bmB2 * ((bmB6 * bmB6) >> 12)) >> 11;
  long X2 = ((long)AC2 * bmB6) >> 11;
  long X3 = X1 + X2;
  long bmB3 = ((((long)AC1 * 4 + X3) << oss) + 2) >> 2;
  X1 = ((long)AC3 * bmB6) >> 13;
  X2 = ((long)bmB1 * ((bmB6 * bmB6) >> 12)) >> 16;
  X3 = ((X1 + X2) + 2) >> 2;
  unsigned long bmB4 = ((unsigned long)AC4 * (unsigned long)(X3 + 32768)) >> 15;
  unsigned long bmB7 = (up - (unsigned long)bmB3) * (unsigned long)(50000UL >> oss);
  long p = (bmB7 < 0x80000000UL) ? (long)((bmB7 << 1) / bmB4) : (long)((bmB7 / bmB4) * 2);
  X1 = (p >> 8) * (p >> 8);
  X1 = (X1 * 3038) >> 16;
  X2 = (-7357L * p) >> 16;
  return p + ((X1 + X2 + 3791) >> 4);
}

static void bmp180Demarrer(bool temperature) {
  Wire.beginTransmission(ADR_BMP);
  Wire.write((byte)0xF4);
  Wire.write(temperature ? (byte)0x2E : (byte)(0x34 | (3 << 6)));
  Wire.endTransmission();
  bmpT0 = millis();
}

static void bmp180Tic() {
  if (!bmpOK) return;
  if (bmpEtat == 0) {
    if (millis() - bmpDerniere < 10000UL) return;
    bmp180Demarrer(true);
    bmpEtat = 1;
    return;
  }
  if (bmpEtat == 1 && millis() - bmpT0 >= 5UL) {      // 4,5 ms de conversion T
    byte b[2];
    if (i2cLire(ADR_BMP, 0xF6, b, 2)) UT = (long)(((unsigned)b[0] << 8) | b[1]);
    bmp180Demarrer(false);
    bmpEtat = 2;
    return;
  }
  if (bmpEtat == 2 && millis() - bmpT0 >= 27UL) {     // 25,5 ms de conversion P
    byte b[3];
    if (i2cLire(ADR_BMP, 0xF6, b, 3)) {
      unsigned long up = ((((unsigned long)b[0] << 16) |
                           ((unsigned long)b[1] << 8) | b[2]) >> 5);
      tAirCache  = bmp180Temperature(UT);
      pAtmoCache = (float)bmp180Pression(UT, up, 3) / 100.0f;   // Pa -> hPa
    }
    bmpEtat = 0;
    bmpDerniere = millis();
  }
}

// ---------------------------------------------------------------------------
//  BRANCHEMENT
// ---------------------------------------------------------------------------
void capteursI2C_init() {
  Wire.begin();
  byte h, mi, s, jo, mo, an;
  rtcOK = rtcLire(&h, &mi, &s, &jo, &mo, &an);
  if (rtcOK) {                                        // la RTC ecrase l'EEPROM
    rtcAppliquer(h, mi, s, jo, mo, an);
    regHeure = h; regMinute = mi; regJour = jo; regMois = mo; regAnnee = an;
  }
  byte id;
  bmpOK = i2cLire(ADR_BMP, 0xD0, &id, 1) && id == 0x55;
  if (bmpOK) {
    byte c[22];
    int16_t v[11];
    if (i2cLire(ADR_BMP, 0xAA, c, 22)) {
      for (byte k = 0; k < 11; k++) v[k] = (int16_t)(((int16_t)c[2*k] << 8) | c[2*k+1]);
      bmp180ChargerCalibration(v);
    } else {
      bmpOK = false;
    }
  }
  tAirCache = d.tAir; pAtmoCache = d.pAtmo;
  msDerniereRTC = millis();
}

void capteursI2C_tic() {
  if (rtcOK && (relireRTC || millis() - msDerniereRTC >= 30000UL)) {
    byte h, mi, s, jo, mo, an;
    if (rtcLire(&h, &mi, &s, &jo, &mo, &an)) rtcAppliquer(h, mi, s, jo, mo, an);
    msDerniereRTC = millis();
    relireRTC = false;
  }
  bmp180Tic();
  if (bmpOK) { d.tAir = tAirCache; d.pAtmo = pAtmoCache; }  // ecrase la simulation
}

bool rtcPresente()  { return rtcOK; }
bool bmpPresente()  { return bmpOK; }
