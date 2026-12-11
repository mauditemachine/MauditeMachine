# 2026-12-11 : MM-DISTO, la mesure contre le Decapitator

Demande de Mika : « c'est poussé, recale la disto sur les mesures », puis le choix du plugin MM-DISTO (plutôt que la
DISTO du MM-ARP). Branche `claude/admiring-feynman-5zsgxp`, repartie de `claude/mm-disto`.

## 1. Ce qui a été fait

- Recherche des mesures : aucun dossier `results/` ni fichier `decapitator.json` sur aucune branche du dépôt. Le
  recalage n'a donc pas pu se faire.
- `plugin/mm-arp/tests/decap-measure/measure.py` : nouveaux profils `decapitator` et `mm-disto` (`--profile`, deviné
  sinon). Le profil MM-DISTO donne les noms de ses paramètres (Band 1 Style, Band 1 Drive, Low Bump, Auto Gain...), fait
  correspondre ses circuits aux styles du Decapitator (A = TAPE, E = CONSOLE, N = IRON, T = WARM, P = HOT) et met au
  neutre ce que le Decapitator n'a pas (une bande, STEREO, qualité ULTRA, INPUT 0 dB, DYNAMICS, FEEDBACK, modulations
  coupées).
- `plugin/mm-disto/tests/vs-decapitator.sh` : mesure les deux plugins installés sur le Mac, compare, puis propose de
  committer et pousser les mesures (`plugin/mm-disto/tests/decap-results/`) et vérifie qu'elles sont bien sur GitHub.
- Vérifié ici : MM-DISTO compilé en VST3 Linux et chargé par pedalboard. Les 11 réglages sont reconnus, la mesure
  rapide tourne (gain, THD, harmoniques, filtres, retard de 1 échantillon).

## 2. Décisions prises et pourquoi

- Mesure directe des deux VST3 avec le même script : MM-DISTO est un plugin, pas besoin d'outil intermédiaire.
- Correspondance des styles d'après les rappels de MM-DISTO (`Params.h`) : WARM = triode, HOT = pentode, TAPE, CONSOLE,
  IRON = transformateur.
- Comparaison en qualité ULTRA (x8) : on compare les circuits, pas le suréchantillonnage.
- Le lanceur pousse lui-même et vérifie la présence des mesures sur GitHub : la première fois, elles n'étaient pas
  arrivées.
- La branche a été repartie de `claude/mm-disto`. L'ancien historique (déjà intégré à `main`) a été gardé par une
  fusion, sans réécrire la branche.

## 3. Ce qui reste à faire / points en suspens

- Mika : sur le Mac, sur la branche `claude/admiring-feynman-5zsgxp`, MM-DISTO installé, lancer
  `bash plugin/mm-disto/tests/vs-decapitator.sh` et répondre `o` pour envoyer les mesures.
- Claude : recaler WARM, HOT, TAPE, CONSOLE et IRON (`plugin/mm-disto/src/Shapers.h`), la loi du DRIVE, LOW CUT / BUMP,
  TONE, HIGH CUT / STEEP et AUTO (`Engine.cpp`) sur les mesures, puis refaire la comparaison.
- La branche `claude/mm-disto` d'une autre session continue peut-être d'avancer : fusionner avec elle avant le
  recalage.

## 4. Commandes utiles ajoutées

```bash
bash plugin/mm-disto/tests/vs-decapitator.sh --quick
```

```bash
python3 plugin/mm-arp/tests/decap-measure/measure.py --plugin MM-DISTO.vst3 --profile mm-disto --list
```
