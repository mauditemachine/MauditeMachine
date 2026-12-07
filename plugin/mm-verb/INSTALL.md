# MM-VERB, installation sur Mac (VST3)

## Installer ou mettre a jour

1. Dans le Terminal, rien a telecharger avant :

```bash
curl -fsSL https://github.com/mauditemachine/MauditeMachine/releases/download/mm-verb-latest/update.sh | bash
```

   Le script telecharge le dernier build vert (la release **mm-verb-latest**, que le CI remplace a chaque build) et l'installe dans `/Library/Audio/Plug-Ins/VST3/MM-VERB.vst3`. Il retire la quarantaine et re-signe le plugin sur ton Mac. Le mot de passe demande est celui de ta session Mac.
2. Quitte Ableton s'il etait ouvert (Cmd + Q) et rouvre-le. Reglages > Plug-ins, "Use VST3 Plug-in System Folders" active, puis **Option + clic sur Rescan** la premiere fois.
3. Dans le navigateur : **Plug-Ins > Maudite Machine > MM-VERB**. Glisse-le sur une piste ou un retour, comme n'importe quel effet audio.

## Utilisation

- **L'ecran du haut** : a gauche, **REVERB TAIL**, la queue calculee (le trait orange, du coup jusqu'a -60 dB) avec les reflexions precoces au debut ; a chaque coup que tu joues, **YOUR SIGNAL** (le trait blanc) montre la vraie reverbe qui decroit dessus. Glisse la poignee **PRE** de cote pour le pre-delay, la poignee **DECAY** pour la duree. A droite, **DECAY BANDS** : la duree de la queue selon la frequence ; glisse le point **LOW** (le grave : de cote = CROSSOVER, en haut / en bas = BASS MULT), **MID** (en haut / en bas = DECAY), **HIGH** (de cote = HIGH DAMP). Double-clic sur l'ecran : FREEZE.
- **SPACE** : ROOM (petite piece, reflexions fortes), CHAMBER (chambre en bois, ronde), PLATE (plaque d'acier, dense tout de suite, sans reflexions), HALL (salle de concert), CATHEDRAL (pierre, la queue se construit lentement), CLOUD (nuage sans fin, tres module), SPRING (ressort d'ampli, le boing dub), REVERSE (queue inversee : elle monte puis coupe net, DECAY = sa longueur, jusqu'a 4 s).
- **REVERB** : DECAY de 0,1 a 30 s, SIZE (la taille de l'espace), PRE-DELAY en ms ou en notes (SYNC, de 1/128 a 1/4 sur le tempo de Live).
- **CHARACTER** : l'epoque (NOW propre, 80S brillante et chorusee, 70S sombre et granuleuse), EARLY (le niveau des reflexions precoces), DIFFUSION (la densite), BLOOM (la queue qui gonfle au lieu de partir d'un coup).
- **DECAY BANDS** : BASS MULT (le grave dure x fois DECAY), CROSSOVER (ou commence le grave), HIGH DAMP (au-dessus, les aigus meurent plus vite).
- **WET EQ** : LOW CUT et HIGH CUT sur la reverbe seulement, WIDTH (0 = mono, 200 % = tres large).
- **MOVEMENT + DRIVE** : DEPTH et RATE, un chorus lent dans la queue ; DRIVE sature la queue elle-meme (TAPE : bande, douce ; TUBE : lampe, harmoniques paires). A 0, rien ne change.
- **SYNC sous DECAY** : la queue en mesures (1/4 a 8 mesures) calee sur le tempo d'Ableton ; le knob DECAY choisit alors la division.
- **SHIMMER** : une transposition dans la boucle (+12, +7, +19, +24, -12) qui fait monter la queue ; **FREEZE** tient la queue sans fin, l'entree n'entre plus.
- **DYNAMICS** : DUCK baisse la reverbe tant que tu joues (RELEASE : la remontee), l'anneau orange autour de DUCK montre ce qu'il retire ; GATE coupe la queue net apres ce temps quand le son s'arrete (la caisse claire des annees 80).
- **OUTPUT** : MIX, INPUT, OUTPUT ; **WET ONLY** pour un retour (Return A / B dans Live) : seulement la reverbe.
- **Presets** : les fleches < > autour du nom, ou un clic sur le nom pour la liste. Le MIX reste celui de ta piste quand tu changes de preset. Tous les reglages sont automatisables dans Live.

## Nouveau en v2.1

- **WET EQ** : TILT (plus sombre ou plus brillant), BELL et BELL FREQ (une cloche de -15 a +15 dB sur la queue), en plus de LOW CUT, HIGH CUT et WIDTH.
- **BLACK HOLE** (section SHIMMER) : la boucle depasse l'infini, la queue grossit au lieu de mourir, tenue par une saturation douce. Baisser le knob a OFF pour la laisser s'eteindre.
- **SIDECHAIN** (section DYNAMICS) : DUCK ecoute l'entree sidechain au lieu du son de la piste. Dans Ableton : ouvrir la fleche Sidechain de MM-VERB et choisir la piste (ex. la grosse caisse).
- **IR** (9e position de SPACE) : ta propre reponse impulsionnelle. LOAD IR, ou glisser un WAV / AIFF n'importe ou sur la face (15 s max). Le projet Ableton garde le chemin du fichier : ne pas le deplacer. PRE-DELAY, l'EQ, WIDTH, DUCK, GATE et DRIVE s'appliquent ; DECAY montre le RT60 lu dans le fichier.
