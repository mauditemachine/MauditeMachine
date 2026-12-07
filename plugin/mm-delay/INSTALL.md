# MM-DELAY, installation sur Mac (VST3)

## Installer ou mettre a jour

1. Dans le Terminal, rien a telecharger avant :

```bash
curl -fsSL https://github.com/mauditemachine/MauditeMachine/releases/download/mm-delay-latest/update.sh | bash
```

   Le script telecharge le dernier build vert (la release **mm-delay-latest**, que le CI remplace a chaque build) et l'installe dans `/Library/Audio/Plug-Ins/VST3/MM-DELAY.vst3`. Il retire la quarantaine et re-signe le plugin sur ton Mac. Le mot de passe demande est celui de ta session Mac.
2. Quitte Ableton s'il etait ouvert (Cmd + Q) et rouvre-le. Reglages > Plug-ins, "Use VST3 Plug-in System Folders" active, puis **Option + clic sur Rescan** la premiere fois.
3. Dans le navigateur : **Plug-Ins > Maudite Machine > MM-DELAY**. Glisse-le sur une piste ou un retour, comme n'importe quel effet audio.

## Utilisation

- **ECHO MAP** (l'ecran du haut) : chaque repetition est une impulsion, la gauche au-dessus de la ligne, la droite en dessous ; elles s'assombrissent a chaque passage dans la boucle (HIGH CUT, LOW CUT). La barre grise a gauche est ton coup (DRY) ; a chaque coup que tu joues, les echos s'allument l'un apres l'autre au moment ou tu les entends. Glisse la poignee orange d'un echo de cote pour changer le temps (cale sur les notes en SYNC), glisse ailleurs vers le haut ou le bas pour le FEEDBACK, double-clic pour FREEZE.
- **TIME** : TIME L et TIME R, en notes (SYNC, pointees et triolets, de 1/64 a 2 mesures) ou en ms (1 ms a 4 s). LINK L-R lie la droite a la gauche ; R OFFSET decale la droite de -50 a +50 ms (elargit sans changer le tempo).
- **ROUTING** : STEREO (chaque cote a sa ligne), PING-PONG (l'entree part a gauche puis rebondit d'un cote a l'autre), CROSS (chaque cote repart de l'autre, la stereo d'origine est gardee), HEADS (trois tetes de lecture a 1/3, 2/3 et 1 du temps, comme un echo a bande : allume 1, 2, 3 dans PLAYBACK HEADS et combine-les).
- **ENGINE** : DIGITAL (propre, un changement de temps fait un fondu), TAPE (saturation douce, perte d'aigus, le temps glisse et fait monter ou descendre la hauteur comme une bande), OLD TAPE (bande usee : pleurage, pertes de niveau, souffle), BBD (puces a seaux : sombre, granuleux, un rien de chorus), LO-FI (echantillonneur 12 bits).
- **REPEATS** : FEEDBACK jusqu'a 110 % (au-dela de 100, la zone rouge, le delay part en auto-oscillation, tenu par la saturation de la boucle), MIX, et **FREEZE** qui referme la boucle : ce qui est dedans tourne sans fin, l'entree n'entre plus.
- **MOVEMENT** : WOW et FLUTTER font varier la vitesse de la bande, CHORUS et RATE ajoutent un chorus sur les repetitions.
- **COLOR** : DRIVE pousse la saturation de la boucle, DIFFUSE etale les echos jusqu'a une reverb, PITCH transpose chaque repetition (+12 = shimmer, -12 = dub qui descend), REVERSE joue les echos a l'envers.
- **FILTER & DUCK** : LOW CUT et HIGH CUT dans la boucle (chaque echo s'assombrit un peu plus), DUCK baisse les echos tant que tu joues et les laisse remonter apres (RELEASE) ; l'anneau orange autour de DUCK montre ce qu'il retire en ce moment.
- **OUTPUT** : INPUT, OUTPUT, WIDTH (0 = mono, 200 % = tres large). **WET ONLY** pour un retour (Return A / B dans Live) : seulement les echos.
- **Presets** : les fleches < > autour du nom, ou un clic sur le nom pour la liste. Le MIX reste celui de ta piste quand tu changes de preset. Tous les reglages sont automatisables dans Live.
