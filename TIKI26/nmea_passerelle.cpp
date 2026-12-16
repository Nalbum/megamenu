#include "nmea_passerelle.h"
#include "capteurs.h"

// ---------------------------------------------------------------------------
//  OUTILS : un seul generateur (LCG, graine fixe -> tests reproductibles),
//  des erreurs en marche aleatoire BORNEE et un premier ordre qui APPROCHE
//  les cibles. Toute la "vie" du bateau sort de ces trois briques.
// ---------------------------------------------------------------------------
static uint32_t graine = 0x1234ABCDUL;
static float alea() {                       // [-1, +1]
  graine = graine * 1664525UL + 1013904223UL;
  return (float)((int32_t)graine) / 2147483648.0f;
}

static float borne(float v, float mini, float maxi) {
  if (v < mini) return mini;
  if (v > maxi) return maxi;
  return v;
}

static float errande(float v, float pas, float mini, float maxi) {  // marche
  return borne(v + alea() * pas, mini, maxi);
}

static float approche(float v, float cible, float gain) {           // 1er ordre
  return v + (cible - v) * gain;
}

// Etat interne (tous les "vrais" capteurs ont une memoire)
static bool  navigueVoile = true;        // alternance voile / moteur
static float cibleVent = 12, cibleDirVent = 245, cibleCap = 210, cibleFond = 9;
static float cibleTair = 17, ciblePatmo = 1015, cibleSoc = 62, cibleRpm = 0;
static unsigned long msEtat = 0, msDernier = 0;
static bool shorePower = false;          // 230 V a quai (bascule tres rare)
static float ciblePond = 0, cibleXte = 0, cibleWpt = 6, cibleCpa = 0;

static void basculerEtat(unsigned long ms) {   // toutes les 3 a 8 minutes
  if (ms - msEtat < 180000UL) return;
  if (ms - msEtat < 180000UL + (unsigned long)((alea() + 1.0f) * 150000UL)) return;
  msEtat = ms;
  navigueVoile = !navigueVoile;
  cibleRpm = navigueVoile ? 0.0f : errande(1400, 500, 800, 2300);
}

// Ensoleillement 0..1 d'apres l'heure du bateau (le solaire suit le soleil)
static float ensoleillement() {
  float hf = (float)d.heure + (float)d.minute / 60.0f;
  float s = (hf - 6.5f) / 11.0f;              // lever 6h30, coucher 17h30
  if (s <= 0.0f || s >= 1.0f) return 0.0f;
  return (float)sin(s * 3.14159f);
}

static bool initFait = false;

void passerelleTic() {
  unsigned long ms = millis();
  if (!initFait) {                 // premier appel : etat de depart plausible
    initFait = true;
    msDernier = ms; msEtat = ms;
    d.latitude = 47.5f; d.longitude = -3.0f;
    d.vent = 12.0f; d.directionVent = 245.0f; d.cap = 210.0f; d.angle = 45.0f;
    d.vitesse = 4.0f; d.fond = 9.0f; d.pAtmo = 1015.0f; d.tAir = 17.0f;
    d.humi = 75.0f; d.v200 = 12.6f; d.i200 = -1.0f; d.soc = 62.0f;
    d.tBat = 21.0f; d.tMot = 20.0f; d.tEau = 15.0f; d.tFri = 4.0f;
    d.logm = 0.0f; d.eauPot = 95.0f;
    d.xte = 0.0f; d.wpt = 6.0f; d.barre = 0.0f; d.tauxRot = 0.0f; d.declMag = -2.3f;
    d.conso = 0.0f; d.carbT = 120.0f; d.iCharg = 0.0f; d.pOnd = 0.0f;
    d.uAC = 0.0f; d.uOnd = 0.0f; d.pAC = 0.0f;
    d.nbAis = 0.0f; d.cpa = 0.0f; d.tcpa = 0.0f;
    return;
  }
  if (ms - msDernier < 250UL) return;         // 4 calculs/seconde suffisent
  float dt = (float)(ms - msDernier) / 1000.0f;
  if (dt > 2.0f) dt = 2.0f;
  msDernier = ms;
  basculerEtat(ms);

  // ---- METEO : vent qui errre avec rafales, direction lente ----
  cibleVent = errande(cibleVent, 0.8f, 2.0f, 27.0f);
  d.vent = borne(approche(d.vent, cibleVent, 0.06f) + 0.8f * alea(), 0.0f, 32.0f);
  d.ventVrai = d.vent * 1.08f + 0.3f * alea();
  cibleDirVent = errande(cibleDirVent, 4.0f, 0.0f, 360.0f);
  d.directionVent = borne(d.directionVent + (cibleDirVent - d.directionVent) * 0.03f, 0.0f, 360.0f);
  ciblePatmo = errande(ciblePatmo, 0.4f, 1002.0f, 1021.0f);
  d.pAtmo = approche(d.pAtmo, ciblePatmo, 0.02f);
  cibleTair = 16.0f + 5.0f * ensoleillement();
  d.tAir = approche(d.tAir, cibleTair, 0.01f) + 0.2f * alea();
  d.humi = borne(approche(d.humi, 92.0f - (d.tAir - 10.0f) * 2.0f, 0.02f), 50.0f, 98.0f);

  // ---- NAVIGATION : cap errant, angle de voile lie au vent, fond/maree ----
  cibleCap = errande(cibleCap, 6.0f, 0.0f, 360.0f);
  d.cap = borne(d.cap + (cibleCap - d.cap) * 0.02f + alea(), 0.0f, 360.0f);
  float angle = d.directionVent - d.cap;                // -360..360
  while (angle > 180.0f) angle -= 360.0f;
  while (angle < -180.0f) angle += 360.0f;
  float auPres = 25.0f + 0.9f * fabsf(angle);           // proche du vent = serré
  d.angle = approche(d.angle, borne(fabsf(angle), auPres, 170.0f), 0.05f);
  cibleFond = errande(cibleFond, 0.15f, 5.5f, 14.0f);   // maree tres lente
  d.fond = approche(d.fond, cibleFond, 0.01f);
  float cv = navigueVoile ? borne(1.5f + d.vent * 0.22f + alea(), 0.5f, 8.5f)
                          : borne(5.5f + 0.4f * alea(), 4.0f, 7.0f);
  d.vitesse = approche(d.vitesse, cv, 0.03f);
  d.logm += d.vitesse * dt / 3600.0f;                   // nd*h = milles
  d.derive = borne(approche(d.derive, d.vent > 15.0f ? 0.8f : 0.2f, 0.02f) + 0.1f * alea(), -2.0f, 2.0f);
  d.route = borne(d.cap + d.derive, 0.0f, 360.0f);
  d.gite = navigueVoile ? borne(approche(d.gite, borne((d.vent - 8.0f) * 1.1f, 0.0f, 28.0f), 0.04f) + alea(), 0.0f, 35.0f)
                        : approche(d.gite, 0.0f, 0.05f);
  d.tang = approche(d.tang, 2.0f * alea(), 0.05f);
  d.saf = borne(errande(d.saf, 1.5f, 0.0f, 25.0f), 0.0f, 30.0f);

  // ---- GPS : au mouillage, le point derive de quelques metres ----
  d.latitude  = errande(d.latitude,  0.000004f * dt, 47.4997f, 47.5003f);
  d.longitude = errande(d.longitude, 0.000004f * dt, -3.0003f, -2.9997f);

  // ---- ENERGIE : moteur -> alternateur, voile -> quietude ; solaire = soleil
  if (navigueVoile) {
    d.moteur = false;
    cibleRpm = errande(cibleRpm, 30.0f, 0.0f, 0.0f);
    d.v200 = approche(d.v200, errande(12.55f, 0.15f, 12.1f, 13.0f), 0.02f);
    d.i200 = approche(d.i200, errande(-1.5f, 1.5f, -4.0f, 0.5f), 0.05f);
  } else {
    d.moteur = true;
    cibleRpm = errande(cibleRpm, 250.0f, 800.0f, 2300.0f);
    d.rpm = approche(d.rpm, cibleRpm, 0.10f);
    d.v200 = approche(d.v200, 13.9f + 0.15f * alea(), 0.05f);
    d.i200 = approche(d.i200, errande(-9.0f, 2.0f, -13.0f, -5.0f), 0.05f);
    d.pHuil = d.rpm > 100.0f ? approche(d.pHuil, 3.2f + 0.2f * alea(), 0.08f) : approche(d.pHuil, 0.0f, 0.1f);
    d.tMot = approche(d.tMot, d.rpm > 100.0f ? 78.0f + 4.0f * alea() : 30.0f, 0.01f);
    d.carburant = borne(d.carburant - 0.02f * dt, 5.0f, 100.0f);
  }
  d.rpm = navigueVoile ? 0.0f : d.rpm;
  float soleil = ensoleillement();
  d.pPV = borne(approche(d.pPV, soleil * 130.0f * (0.9f + 0.2f * alea()), 0.05f), 0.0f, 145.0f);
  d.pEol = borne(approche(d.pEol, d.vent > 4.0f ? d.vent * d.vent * 0.09f : 0.0f, 0.05f), 0.0f, 90.0f);
  d.iPV  = d.pPV  / (d.v200 > 1.0f ? d.v200 : 12.0f);
  d.iEol = d.pEol / (d.v200 > 1.0f ? d.v200 : 12.0f);
  d.vMot = 12.8f + 0.05f * alea();
  d.vAlt = d.v200 + 0.1f * alea();
  cibleSoc = borne(cibleSoc + (d.i200 < -5.0f ? 0.5f : -0.3f) * dt / 60.0f, 35.0f, 97.0f);
  d.soc = approche(d.soc, cibleSoc, 0.02f);
  d.tBat = approche(d.tBat, 21.0f + (d.i200 < -5.0f ? 4.0f : 0.0f), 0.01f);

  // ---- NAVIGATION ETENDUE (v75a) : XTE, waypoint, compas ----
  if (alea() > 0.99f) cibleXte = 20.0f * alea();
  d.xte = borne(approche(d.xte, cibleXte, 0.01f) + 0.4f * alea(), -20.0f, 20.0f);
  d.wpt = errande(d.wpt, 0.05f * dt, 0.2f, 12.0f);
  d.barre = navigueVoile
    ? borne(approche(d.barre, borne(-angle * 0.5f, -45.0f, 45.0f), 0.05f) + alea(), -45.0f, 45.0f)
    : approche(d.barre, 0.0f, 0.08f);
  static float capPrec = 210.0f;
  float dCap = d.cap - capPrec;
  if (dCap > 180.0f) dCap -= 360.0f; else if (dCap < -180.0f) dCap += 360.0f;
  capPrec = d.cap;
  d.tauxRot = borne(dCap / (dt > 0.0f ? dt : 1.0f) + 4.0f * alea(), -40.0f, 40.0f);
  d.declMag = -2.3f + 0.05f * alea();

  // ---- ENERGIE ETENDUE (v75a) : conso, total carburant, chargeur, onduleur, 230 V ----
  d.conso = d.moteur ? 1.5f + d.rpm / 1000.0f * 1.2f + 0.1f * alea() : 0.0f;
  d.carbT = borne(d.carbT + d.conso * dt / 3600.0f, 0.0f, 500.0f);
  d.iCharg = d.iPV;
  if (alea() > 0.995f) ciblePond = ciblePond > 0.0f ? 0.0f : 300.0f + 600.0f * alea();
  d.pOnd = approche(d.pOnd, ciblePond, 0.1f);
  if (alea() > 0.998f) shorePower = !shorePower;
  d.uAC = shorePower ? 230.0f + 3.0f * alea() : 0.0f;
  d.uOnd = d.pOnd > 1.0f ? 228.0f + 2.0f * alea() : 0.0f;
  d.pAC = d.uOnd > 0.0f ? d.pOnd : 0.0f;

  // ---- AIS (v75a) : quelques cibles autour du mouillage ----
  if (alea() > 0.99f) cibleCpa = cibleCpa > 0.0f ? 0.0f : 1.0f + 8.0f * alea();
  d.nbAis = errande(d.nbAis, 0.4f * dt, 0.0f, 6.0f);
  if (cibleCpa > 0.0f && d.nbAis >= 1.0f) {
    d.cpa = errande(d.cpa, 0.3f * dt, 0.05f, 10.0f);
    d.tcpa = errande(d.tcpa, 0.8f * dt, 1.0f, 60.0f);
  } else { d.cpa = 0.0f; d.tcpa = 0.0f; }

  // ---- CONFORT / RESERVES : evolutions tres lentes ----
  d.tEau = approche(d.tEau, 15.0f + 1.5f * ensoleillement(), 0.005f);
  d.tFri = approche(d.tFri, 4.0f, 0.01f) + 0.3f * alea();
  d.eauPot = borne(errande(d.eauPot, 0.15f, 40.0f, 100.0f), 40.0f, 100.0f);
}
