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
- **Les pages** (onglets sous l'ecran) : FILTER, AUTO PAN, AUTO SHIFT. La LED d'un onglet allume ou coupe le module (ON en haut de chaque page fait pareil). Ordre du son : AUTO SHIFT > FILTER > AUTO PAN > OUTPUT.
- **AUTO PAN** : PANNING (le son va de gauche a droite) ou TREMOLO (le volume bouge des deux cotes). 9 formes sur l'ecran (SINE, TRI, SHARK, SAW UP, SAW DN, SQUARE, RANDOM, WANDER, S&H), AMOUNT, SHAPE (+ plus carre, - plus pointu), OFFSET, INVERT, RATE en HZ / TIME / SYNC / 16TH, DYN RATE (la vitesse suit le niveau), PHASE ou SPIN pour la droite, ATTACK (la profondeur repart de zero a chaque coup : les kicks gardent leur punch), HARMONIC (graves et aigus en opposition, coupure a 600 Hz), VINTAGE (courbe et grain de tremolo a lampes). L'ecran montre le gain gauche / droite et une balle qui va ou tu entends le son.
- **AUTO SHIFT** : correcteur et decaleur de voix. QUANTIZER : tonique + gamme (14, dont CUSTOM : clique les touches du clavier pour ta gamme), STRENGTH, SMOOTH + RETUNE (vitesse de correction ; SMOOTH coupe = correction dure), DEGREES (monte ou descend d'un nombre de notes de la gamme), INPUT (niveau envoye a la detection). PITCH / FORMANT : SEMI, FINE, FORMANT (timbre plus grave / plus aigu), FOLLOW (100 % = voix naturelle, 0 % = les formants suivent la hauteur, effet chipmunk), MIX. RANGE : HIGH, MID ou BASS selon la voix ; LIVE = moins de latence (son un peu plus rugueux). VIBRATO : AMOUNT, RATE, FADE IN, NATURAL. MIDI : envoie une piste MIDI dans MM-FILTER (dans Live, la piste MIDI : MIDI To > la piste audio > MM-FILTER) et la voix chante les notes jouees, en MONO (GLIDE) ou en POLY 2 / 4 / 8 voix, avec ATTACK, RELEASE, LATCH et BEND ; sans note, silence. SHIFT LFO : forme, SYNC, RETRIG, RATE, DELAY, ATTACK vers PITCH, FORMANT, VOLUME et PAN. L'ecran montre la hauteur d'entree (fine), la sortie (orange) et les notes de la gamme. Latence annoncee a Live (compensee) : environ 30 ms en HIGH, 50 ms en MID, 100 ms en BASS, la moitie en LIVE, seulement quand AUTO SHIFT est allume.
- **OUTPUT** : CLIP (ecreteur doux en sortie, le voyant rouge s'allume quand il travaille), OUTPUT, DRY/WET.
- **Presets** : les fleches < > autour du nom, ou un clic sur le nom pour la liste. Le DRY/WET et le sidechain restent ceux de ta piste. Tous les reglages sont automatisables dans Live.
- **Taille** : MM-FILTER s'ouvre a 1200 points de large. Tire le coin en bas a droite pour l'agrandir ou le reduire : il garde cette taille, aussi a la reouverture du projet.
