# MM-DISTO, installation sur Mac (VST3)

## Installer ou mettre a jour

1. Dans le Terminal, rien a telecharger avant :

```bash
curl -fsSL https://github.com/mauditemachine/MauditeMachine/releases/download/mm-disto-latest/update.sh | bash
```

   Le script telecharge le dernier build vert (la release **mm-disto-latest**, que le CI remplace a chaque build) et l'installe dans `/Library/Audio/Plug-Ins/VST3/MM-DISTO.vst3`. Il retire la quarantaine et re-signe le plugin sur ton Mac. Le mot de passe demande est celui de ta session Mac.
2. Quitte Ableton s'il etait ouvert (Cmd + Q) et rouvre-le. Reglages > Plug-ins, "Use VST3 Plug-in System Folders" active, puis **Option + clic sur Rescan** la premiere fois.
3. Dans le navigateur : **Plug-Ins > Maudite Machine > MM-DISTO**. Glisse-le sur une piste ou un retour, comme n'importe quel effet audio.

## Utilisation

- **Le circuit** : STYLE choisit un des 12 circuits (WARM, HOT, TAPE, CONSOLE, IRON, AMP, FUZZ, CLIP, FOLD, RECTIFY, CRUSH, SUB), DRIVE le pousse de 0 a 10. Le rappel sous BAND dit ce que fait le circuit. **AUTO** (allume par defaut) garde le meme volume quand tu montes le DRIVE : tu entends la couleur, pas le volume.
- **PUNISH** : +20 dB dans les circuits, pour aller trop loin.
- **La chaine** : INPUT, LOW CUT (+ BUMP, une bosse juste au-dessus de la coupure), TONE (sombre a gauche, brillant a droite), puis les circuits, HIGH CUT (STEEP = 30 dB/oct au lieu de 6), MIX (parallele) et OUTPUT.
- **Multibande** : BANDS 1, 2 ou 3. Sur l'ecran, glisse une separation pour deplacer la frequence de coupure, clique une bande (ou une lampe) pour la choisir, glisse une bande vers le haut ou le bas pour changer son DRIVE. Chaque bande a son circuit, son DRIVE, DYNAMICS (a droite un compresseur, a gauche une porte), FEEDBACK + FB FREQ (le circuit se repique sur lui-meme, attention au larsen), TONE, LEVEL, MIX, ON / SOLO / MUTE. Les bandes recombinees a plat donnent le son d'origine.
- **STEREO / M/S** : M/S traite le centre et les cotes a part. DRIVE BAL penche le DRIVE d'un cote : en STEREO vers la gauche ou la droite, en M/S vers le centre (a gauche) ou les cotes (a droite).
- **MODULATION** : LFO 1 et LFO 2 (7 formes, en Hz ou cales sur le tempo avec SYNC), ENV FOLLOW (suit le volume d'entree : ATK, REL, SENS). Les 4 routes #1 a #4 relient une source a une cible (DRIVE, DRIVE d'une bande, MIX, TONE, LOW CUT, HI CUT, XOVER, FEEDBACK, FB FREQ, DYNAMICS, BAND TONE, OUTPUT) avec une quantite de -100 a +100 %. L'anneau orange autour d'un knob montre la modulation en direct.
- **QUALITY** : le sur-echantillonnage. ECO (1x) pour beaucoup d'instances, STD (2x) par defaut, HQ (4x) et ULTRA (8x) pour les reglages extremes et le mix final. La charge est affichee en haut a droite.
- **Les VU** : DRIVE montre a quel point le circuit est pousse (la diode HEAT s'allume dans le rouge), OUTPUT le niveau de sortie (0 VU = -18 dBFS).
- **Presets** : les fleches < > autour du nom, ou un clic sur le nom pour la liste. Tous les reglages sont automatisables dans Live.
