// ============================================================================
//  BLOC I2C (v74b) - DS3231 (horloge temps reel) + BMP180 (pression / temp.)
//  Cblage : DS3231 SDA->20 SCL->21, BMP180 sur le meme bus (0x77).
//  Pilotes registers directs (Wire seulement, aucune bibliotheque externe).
//  Absents au demarrage -> aucun effet : la simulation continue de nourrir d.
// ============================================================================
#ifndef TIKI_I2C_CAPTEURS_H
#define TIKI_I2C_CAPTEURS_H

#include <Arduino.h>

void capteursI2C_init();     // Wire.begin + detection + premiere lecture
void capteursI2C_tic();      // A appeler apres CHAQUE lireDonnees() (rapide)
bool rtcPresente();
bool bmpPresente();
void rtcEcrireReglage(int8_t h, int8_t mi, int8_t jo, int8_t mo, int8_t an);
void rtcForcerRelecture();

// Morceaux exposes pour les tests PC (purs, sans bus) :
bool decoderDateDS3231(const byte* b, byte statut,
                       byte* h, byte* mi, byte* s, byte* jo, byte* mo, byte* an);
void bmp180ChargerCalibration(const int16_t v[11]);
float bmp180Temperature(long ut);                       // degres C
long bmp180Pression(long ut, unsigned long up, byte oss); // Pa (up = brut >> (8-oss))

#endif
