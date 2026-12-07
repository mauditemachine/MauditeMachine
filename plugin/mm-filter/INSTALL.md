# MM-FILTER, installation sur Mac (VST3)

## Installer ou mettre a jour

1. Dans le Terminal, rien a telecharger avant :

```bash
curl -fsSL https://github.com/mauditemachine/MauditeMachine/releases/download/mm-filter-latest/update.sh | bash
```

   Le script telecharge le dernier build vert (la release **mm-filter-latest**, que le CI remplace a chaque build) et l'installe dans `/Library/Audio/Plug-Ins/VST3/MM-FILTER.vst3`. Il retire la quarantaine et re-signe le plugin sur ton Mac. Le mot de passe demande est celui de ta session Mac.
2. Quitte Ableton s'il etait ouvert (Cmd + Q) et rouvre-le. Reglages > Plug-ins, "Use VST3 Plug-in System Folders" active, puis **Option + clic sur Rescan** la premiere fois.
3. Dans le navigateur : **Plug-Ins > Maudite Machine > MM-FILTER**. Glisse-le sur une piste, comme n'importe quel effet audio.

## Utilisation

- **L'ecran** : la courbe orange = le filtre regle ; les traits blanc (L) et bleu (R) = le filtre module en ce moment par le LFO et l'enveloppe ; le fond gris = le spectre de la sortie. Glisse le rond : de cote = FREQ, en haut / en bas = RES (en VOWEL : la voyelle ; en DJ : la position). Un clic ailleurs dans l'ecran amene le rond au clic. La molette sur l'ecran = RES. Shift = reglage fin.
- **Les types** (en haut de l'ecran) : LOW PASS, HIGH PASS, BAND PASS, NOTCH, MORPH (de passe-bas a passe-haut avec MORPH), DJ (un seul knob : a gauche passe-bas, a droite passe-haut, la resonance monte vers les bords), COMB (des pics ou des creux a chaque multiple de FREQ, effet flanger), RESAMPLE (reechantillonne a FREQ : repli, son lo-fi), NOTCH + LP (MORPH deplace le creux), VOWEL (formants : MORPH = A E I O U, FREQ = SHIFT en demi-tons).
- **FILTER** : FREQ, RES, MORPH, DRIVE (avant le filtre). **CIRCUIT** (LP, HP, BP, NOTCH, MORPH) : CLEAN (propre tant que DRIVE est a 0), WARM (sature dans la boucle, chaud), SCREAM (resonance ecretee, agressive), LADDER (echelle 4 poles, resonance sans limite, auto-oscille). **SLOPE** : 6, 12, 24 ou 48 dB par octave.
- **LFO** : 8 formes (SINE, TRI, SAW, SQR, UP, DOWN, WANDER, S&H), MORPH (deforme la forme ; SMOOTH en S&H), AMOUNT (+/-, jusqu'a 4 octaves), et la vitesse en HZ, en TIME (secondes), en SYNC (notes, de 1/64 a 8 mesures) ou en 16TH (doubles-croches). En SYNC et 16TH, le LFO suit la position de Live quand il joue, et OFFSET decale son depart. L'ecran du LFO montre la forme et ou en sont L et R.
- **LFO STEREO / QUANTIZE** : PHASE decale R de L (0 a 360 degres) ; SPIN fait tourner R plus vite que L (0 a 100 %). QUANTIZE : STEPS (la forme en escalier, 2 a 32 marches) ou S&H (la valeur tenue, rafraichie a la division choisie).
- **ENVELOPE** : AMOUNT (+ ouvre, - ferme le filtre quand le son monte), ATTACK, RELEASE, HOLD (l'attaque va jusqu'au bout avant de redescendre), S&H (l'enveloppe rafraichie a la division choisie). La barre ENV montre le detecteur (gris) et l'enveloppe (orange).
- **SIDECHAIN** : EXT = l'enveloppe suit une autre piste (dans Live : le menu Sidechain de MM-FILTER, en haut a droite du plugin). MIX (0 = cette piste, 100 = le sidechain), GAIN, LISTEN (entendre le detecteur), FILTER (LS, PK, HS, LP, BP, HP avec FREQ, Q, GAIN) pour ne suivre que la caisse, que les charleys, etc.
- **OUTPUT** : CLIP (ecreteur doux en sortie, le voyant rouge s'allume quand il travaille), OUTPUT, DRY/WET.
- **Presets** : les fleches < > autour du nom, ou un clic sur le nom pour la liste. Le DRY/WET et le sidechain restent ceux de ta piste. Tous les reglages sont automatisables dans Live.
- **Taille** : MM-FILTER s'ouvre a 1200 points de large. Tire le coin en bas a droite pour l'agrandir ou le reduire : il garde cette taille, aussi a la reouverture du projet.
