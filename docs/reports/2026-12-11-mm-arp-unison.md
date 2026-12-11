# 2026-12-11 - MM-ARP (plugin) : UNISON sans effet

## 1. Ce qui a ete fait
- `plugin/mm-arp/src/PluginProcessor.cpp` / `.h` : UNISON engage (5 ou 7) avec STACK a 0 : l'ecart des exemplaires passe a 15 cents (`UNI_CENTS`) dans les reglages envoyes au moteur (`engineKv`).
- `plugin/mm-arp/web-engine/ArpEngine.cpp` / `.h` : la meme chose, recopiee (regle : le moteur web suit le processeur).

## 2. Decisions prises et pourquoi
- Cause : le moteur (`dsp/Voyager.cpp`) desaccorde les 5 ou 7 exemplaires de l'ecart STACK. STACK vaut 0 par defaut (et dans la banque d'usine) : les exemplaires restaient a l'unisson, rien ne s'entendait. C'etait documente dans `Voyager.h`, pas sur la face.
- Correctif dans le processeur, pas dans le DSP : le moteur du site reste au bit pres ; UNISON OFF ne change rien.
- STACK > 0 garde son propre ecart ; 15 cents = un ecart moyen de supersaw (STACK va de 3 a 30).
- Verifie sans son (rendu en memoire, banc temporaire sur ArpEngine) : UNISON 7 + STACK 0 = l'ancien code avec STACK a 15 cents (ecart residuel -30 dB, arrondi float du potard) ; avant, l'ecart etait de +1.5 dB (son different). UNISON OFF identique au bit pres avant / apres.

## 3. Ce qui reste a faire / points en suspens
- Construire le VST3 (workflow `plugin-arp.yml`, workflow_dispatch) puis installer (`update.sh` de `mm-arp-latest`).
- Mika : essayer UNISON 5 / 7 dans Ableton ; si 15 cents est trop ou pas assez, changer `UNI_CENTS`.
- Le banc officiel (`mmarp_host_test`, JUCE) tourne en CI, pas ici.

## 4. Commandes utiles ajoutees
- Aucune.
