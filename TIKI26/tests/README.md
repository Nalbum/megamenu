# Tests PC du firmware TIKI26

Tests de NON-REGRESSION executes sur PC (g++), sans materiel : les entetes
Arduino/TFT sont remplacees par des stubs no-op (`stubs/`). On ne peut pas
verifier les pixels — on verifie donc des ETATS : flags de navigation,
tris, migrations EEPROM, contenus de journaux, semantique des alarmes.

Lancer tous les tests :

    tests/run.sh

Chaque fichier `test_*.cpp` est compile avec TOUTES les sources du
firmware (TIKI26.ino + les *.cpp du dossier : interface, ui_accueil,
ui_alarmes, ui_maree, ui_journal, memoire, capteurs, journal).

Ajouter un test : creer `tests/test_<sujet>.cpp` sur le modele des
existants (harnais : stubs millis/delay/EEPROM + `CHK(cond, message)`),
il sera pris en charge automatiquement par `run.sh`.

Le workflow GitHub Actions `.github/workflows/build.yml` relance ces
tests ET compile le croquis pour Arduino Mega a chaque push sur main.
