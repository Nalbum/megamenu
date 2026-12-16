// ============================================================================
//  BLOC JOURNAL DES ALARMES - interface dediee (v63)
//  Historique horodate des 10 dernieres alarmes declenchees, en RAM
//  (tampon circulaire : la plus ancienne est ecrasee). Chaque entree porte :
//  l'heure de declenchement (h:m:s), la fonction, le sens du seuil
//  (declenchee SOUS ou AU-DESSUS) et la valeur mesuree en dixiemes.
//  Aucun acces EEPROM : ce journal est volatil (s'efface au demarrage) et
//  peut etre vide a tout moment depuis Reglages -> Reset.
//  INTERDITS : dessiner ici (l'affichage vit dans l'interface), toucher a
//  l'EEPROM (passer par le bloc memoire).
// ============================================================================
#ifndef TIKI_JOURNAL_H
#define TIKI_JOURNAL_H

#include <Arduino.h>

struct EntreeJournal {
  uint8_t heure, minute, seconde;  // Heure de declenchement
  uint8_t jour;                    // v72t : jour du mois (tranches de 3 h / jour)
  int8_t  fon;                     // Index de fonction (255 = cale mouillee)
  uint8_t sousSeuil;               // 1 = declenchee en passant SOUS le seuil
  int16_t val10;                   // Valeur mesuree, en dixiemes d'unite
};

const byte JOURNAL_ALARMES_MAX = 10;   // 10 alarmes, puis on ecrase la plus ancienne

// v72t : HORODATAGE SANS DOUBLONS — une seule entree par fonction et par
// tranche de 3 h (0-3, 3-6, ... 21-24). Si l'entree existe deja :
//  - valeur PLUS severe (nouveau maximum/minimum selon le sens) -> on la
//    remplace avec la nouvelle valeur ET la nouvelle heure ;
//  - sinon -> rien (pas de nouvelle ligne).
// Nouvelle entree seulement si la fonction n'en a pas dans la tranche.
// Retourne true si le journal a ete modifie.
bool journalAlarmesEnregistrer(int8_t fon, bool sousSeuil, float valeur);
bool journalPositifEnregistrer(int8_t fon, float valeur, bool sensHaut);

void journalAlarmesAjouter(int8_t fon, bool sousSeuil, float valeur);
void journalAlarmesVider();                       // Remise a zero (menu Reset)
byte journalAlarmesNombre();                      // Entrees stockees (0..10)
const EntreeJournal& journalAlarmesEntree(byte i); // i = 0 -> la plus RECENTE

// v72s : second tampon, DEPASSEMENTS POSITIFS (10 max, on ecrase la plus
// ancienne). Les positifs ne vont JAMAIS dans le journal des alarmes
// rouges : ils s'affichent dans le bandeau fin de la page ALERTES.
void journalPositifAjouter(int8_t fon, float valeur);
void journalPositifVider();                       // Remise a zero (menu Reset)
byte journalPositifNombre();                      // Entrees stockees (0..10)
const EntreeJournal& journalPositifEntree(byte i); // i = 0 -> la plus RECENTE

#endif
