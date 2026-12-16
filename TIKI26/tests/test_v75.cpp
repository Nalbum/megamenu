// v75a : 47 fonctions NMEA 2000, masques 64 bits, migration EEPROM v36 -> v37
#include <Arduino.h>
#include <EEPROM.h>
#include <memoire.h>
#include <capteurs.h>
#include <cstdio>
#include <cstring>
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
void passerelleTic();
const int EEPROM_ADDR_PARAMS = 6;

int main(){
  CHK(NB_FONCTIONS == 47, "NB_FONCTIONS = 47");
  CHK(EEPROM_VERSION == 37, "EEPROM_VERSION = 37");
  CHK(EEPROM_ADDR_AUX == 6 + 3 * (int)sizeof(Params), "adresse AUX coherente avec la grille v37");

  // ================= 1) MIGRATION v36 -> v37 =================
  EEPROM.mem[0] = 36;                    // version legacy
  LegacyParamsV36 leg;
  memset(&leg, 0, sizeof(leg));
  leg.volumeClic      = 6;
  leg.masqueFonctions = 0x0000000FUL;
  leg.alarmesMasque   = 0x00000007UL;    // fonctions 0,1,2 surveillees
  leg.seuilBasMasque  = 0x00000002UL;    // fonction 1 : alarme SOUS le seuil
  leg.seuilPosMasque  = 0x00000004UL;    // fonction 2 : seuil positif
  leg.seuilAlarme[0]  = 210;
  leg.seuilAlarme[31] = 55;
  int addr = EEPROM_ADDR_PARAMS;
  for (byte i = 0; i < 3; i++) { EEPROM.put(addr, leg); addr += (int)sizeof(LegacyParamsV36); }
  const int OLD_AUX = EEPROM_ADDR_PARAMS + 3 * (int)sizeof(LegacyParamsV36);
  EEPROM.mem[OLD_AUX] = 0xD7;            // AUX_MAGIC (ancien layout 49 o)
  for (byte i = 0; i < 3; i++) {
    uint32_t m  = 0x00BB0000UL + i;      EEPROM.put(OLD_AUX + 1 + i*4, m);
    uint8_t  o[4]  = {2,3,1,4};          EEPROM.put(OLD_AUX + 13 + i*4, o);
    uint8_t  o2[8] = {9,8,7,6,5,4,3,2};  EEPROM.put(OLD_AUX + 25 + i*8, o2);
  }
  masqueAccueil[1] = 0; ordreAccueil[1][0] = 0;   // force la relecture
  charger();
  CHK(EEPROM.read(0) == 37, "migration v36 : version finale 37");
  CHK(custom[0].volumeClic == 6, "migration v36 : reglages conserves");
  CHK(custom[0].masqueFonctions == 0x0000000FULL, "migration v36 : masque fonctions conserve (elargi)");
  CHK(custom[0].alarmesMasque  == 0x00000007ULL, "migration v36 : alarmesMasque elargi a 64 bits");
  CHK(custom[0].seuilBasMasque == 0x00000002ULL, "migration v36 : seuilBasMasque elargi");
  CHK(custom[0].seuilPosMasque == 0x00000004ULL, "migration v36 : seuilPosMasque elargi");
  CHK(custom[0].seuilAlarme[0] == 210 && custom[0].seuilAlarme[31] == 55,
      "migration v36 : seuils 0..31 conserves");
  bool defautsOK = true;
  for (byte a = 32; a < NB_FONCTIONS; a++)
    if (custom[0].seuilAlarme[a] != seuilDefautInstrument(a)) defautsOK = false;
  CHK(defautsOK, "migration v36 : seuils 32..46 = defauts d'usine");
  CHK(masqueAccueil[1] == 0x00BB0001ULL, "migration v36 : masque accueil MEM1 recopie (64 bits)");
  CHK(masqueAccueil[2] == 0x00BB0002ULL, "migration v36 : masque accueil MEM2 recopie");
  CHK(ordreAccueil[1][0] == 2 && ordreAccueil[1][3] == 4, "migration v36 : ordre vert recopie");
  CHK(ordreAccueil2[1][0] == 9 && ordreAccueil2[1][7] == 2, "migration v36 : ordre orange recopie");
  CHK(EEPROM.read(EEPROM_ADDR_AUX) == 0xD7, "migration v36 : AUX MAGIC a la nouvelle adresse");

  // ============ 2) MASQUES 64 BITS : fonction 36 (DECLINAISON) ============
  setup();
  CHK(EEPROM.read(0) == 37, "usine : version 37 apres setup");
  courant->masqueFonctions = 0xFFFFFFFFFFFFFFFFULL;
  courant->alarmesActives  = 1;
  courant->alarmesMasque   = 1ULL << 36;
  courant->seuilAlarme[36] = 230;        // 23.0 deg (dixiemes)
  courant->seuilBasMasque  = 0;          // alarme AU-DESSUS du seuil
  courant->seuilPosMasque  = 0;
  d.declMag = 25.0f;                     // 25 deg > 23 : depassement
  CHK(enAlerte(36), "masque 64 bits : enAlerte(36) avec bit 40+ actif");
  CHK((causeAlarme() & (1ULL << 36)) != 0, "masque 64 bits : causeAlarme bit 36");
  d.declMag = 20.0f;
  CHK(!enAlerte(36), "masque 64 bits : retour sous le seuil");
  courant->alarmesMasque = 0;

  // ================= 3) NOMENCLATURE DES 47 FONCTIONS =================
  char nom[12];
  lireNomInstrument(32, nom, sizeof(nom)); CHK(strcmp(nom, "XTE") == 0, "fonction 32 = XTE");
  lireNomInstrument(36, nom, sizeof(nom)); CHK(strcmp(nom, "DECLINA") == 0, "fonction 36 = DECLINA");
  lireNomInstrument(44, nom, sizeof(nom)); CHK(strcmp(nom, "AIS") == 0, "fonction 44 = AIS");
  lireNomInstrument(46, nom, sizeof(nom)); CHK(strcmp(nom, "TCPA") == 0, "fonction 46 = TCPA");
  CHK(valeurInstrument(38) == d.carbT, "TOTCARB lit le total carburant");

  // ================= 4) DYNAMIQUES DE LA PASSERELLE =================
  g_ms = 1000000;
  bool okXte = true, okBarre = true, okTaux = true, okDecl = true, okCarbT = true;
  bool okConso = true, okUac = true, okPond = true, okAis = true, okCpa = true, okTcpa = true;
  for (int i = 0; i < 600; i++) {
    g_ms += 250;
    passerelleTic();
    if (d.xte < -20.0f || d.xte > 20.0f) okXte = false;
    if (d.barre < -45.0f || d.barre > 45.0f) okBarre = false;
    if (d.tauxRot < -40.0f || d.tauxRot > 40.0f) okTaux = false;
    if (d.declMag < -3.5f || d.declMag > -1.5f) okDecl = false;
    if (d.carbT < 0.0f || d.carbT > 500.0f) okCarbT = false;
    if (d.conso < 0.0f || d.conso > 30.0f) okConso = false;
    if (d.uAC != 0.0f && (d.uAC < 220.0f || d.uAC > 240.0f)) okUac = false;
    if (d.pOnd < 0.0f || d.pOnd > 900.0f) okPond = false;
    if (d.nbAis < 0.0f || d.nbAis > 6.5f) okAis = false;
    if (d.cpa < 0.0f || d.cpa > 10.0f) okCpa = false;
    if (d.tcpa < 0.0f || d.tcpa > 60.0f) okTcpa = false;
  }
  CHK(okXte,   "passerelle : XTE dans [-20, +20] m");
  CHK(okBarre, "passerelle : angle de barre dans [-45, +45] deg");
  CHK(okTaux,  "passerelle : taux de rotation dans [-40, +40] deg/s");
  CHK(okDecl,  "passerelle : declinaison autour de -2,3 deg");
  CHK(okCarbT, "passerelle : total carburant dans [0, 500] L");
  CHK(okConso, "passerelle : conso instantanee plausible");
  CHK(okUac,   "passerelle : 230 V = 0 ou ~230 V");
  CHK(okPond,  "passerelle : puissance onduleur dans [0, 900] W");
  CHK(okAis,   "passerelle : nb cibles AIS dans [0, 6]");
  CHK(okCpa,   "passerelle : CPA dans [0, 10] m");
  CHK(okTcpa,  "passerelle : TCPA dans [0, 60] min");
  bool uacVu = (d.uAC > 0.0f), pondVu = (d.pOnd > 0.0f), aisVu = (d.nbAis >= 1.0f);
  CHK(uacVu || pondVu || aisVu, "passerelle : quelques etats 230 V / AIS observes");

  printf("%s\n", erreurs ? "TEST v75 : ECHECS" : "TEST v75 : TOUT OK");
  return erreurs;
}
