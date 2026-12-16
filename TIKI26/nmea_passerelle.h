// ============================================================================
//  BLOC PASSELLE NMEA SIMULEE (v74d)
//  Remplace les vieilles sinusoides : un seul moteur d'etat qui fait VIVIR
//  toutes les donnees de maniere COHERENTE et un peu ALEATOIRE (marche
//  aleatoire bornee + couplages physiques). Tres leger : un generateur
//  pseudo-aleatoire, quelques additions/flottants par passage.
//  Le jour ou une vraie passerelle serie parlera au Mega (Serial1), ce bloc
//  sera remplace par le parseur des memes valeurs.
// ============================================================================
#ifndef TIKI_NMEA_PASSELLE_H
#define TIKI_NMEA_PASSELLE_H

void passerelleTic();     // Nourrit d.* — appeler a chaque lireDonnees()

#endif
