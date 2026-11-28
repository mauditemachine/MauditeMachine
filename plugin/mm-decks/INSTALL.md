# MM-DECKS, installation sur Mac (VST3)

## Installer ou mettre a jour

1. Dans le Terminal, rien a telecharger avant :

```bash
curl -fsSL https://github.com/mauditemachine/MauditeMachine/releases/download/mm-decks-latest/update.sh | bash
```

   Le script telecharge le dernier build vert (la release **mm-decks-latest**, que le CI remplace a chaque build) et l'installe dans `/Library/Audio/Plug-Ins/VST3/MM-DECKS.vst3`. Il retire la quarantaine et re-signe le plugin sur ton Mac. Le mot de passe demande est celui de ta session Mac.
2. Quitte Ableton s'il etait ouvert (Cmd + Q) et rouvre-le. Reglages > Plug-ins, "Use VST3 Plug-in System Folders" active, puis **Option + clic sur Rescan** la premiere fois.
3. Dans le navigateur : **Plug-Ins > Maudite Machine > MM-DECKS**. Glisse-le sur une **piste audio** (vide, ou celle de ton RYTM).

## Utilisation

- **Charger un morceau** : glisse un ou plusieurs fichiers audio (Finder ou navigateur d'Ableton) sur **DECK A** ou **DECK B** : la platine charge le premier, tous vont dans TRACKS. Lache-les sur le **MIXER** : ils vont seulement dans la liste. Un dossier entier marche aussi. WAV, AIFF, FLAC, MP3, OGG, M4A.
- **La liste** : **+** (ou double-clic) charge le morceau dans la platine, **sc** le montre dans le Finder. TRACKS = moins de 20 min, MIXTAPES = 20 min et plus. **FILES** liste ton dossier Musique (clique FILES une 2e fois pour choisir un autre dossier). **PLAYLISTS** : les `.m3u` de ce dossier. **KEYS** : seulement les morceaux compatibles (Camelot) avec l'autre platine. **DONE** : cache ce qui a deja joue. Le BPM et la tonalite sont calcules au chargement et gardes dans le projet.
- **Platine** : PLAY, CUE (en lecture : retour au CUE ; a l'arret : pose le CUE sur le temps le plus proche, ou le fait jouer tant que tu tiens), le plateau (tourne-le : nudge en lecture, scratch a l'arret), **SYNC** au centre du plateau (tempo et temps calés sur l'autre platine), PITCH +/- 8 % (Maj = fin, double-clic = 0), les pads PITCH = +/- 0,05 %, BEND = ralentit / accelere tant que tu tiens.
- **LOOP 1 2 4 8** : boucle de 1, 2, 4 ou 8 temps calee sur la grille ; le meme pad la coupe.
- **SAMPLER** : SMPL capture 4 temps a partir de la position, PLAY les rejoue par-dessus. **REC DECK** enregistre la platine, **REC MIX** la sortie ; les WAV vont dans `Musique/MM-DECKS` et dans TRACKS.
- **MIXER** : voie 1 RYTM = l'entree de la piste, voie 2 ARP = l'entree **sidechain** du plugin (choisis la source dans le menu sidechain du plugin dans Live), voies 3 et 4 = DECK A et B. GAIN, HI / MID / LOW (a gauche toute = coupe), FILTER (a gauche passe-bas, a droite passe-haut), fader. **EFFECTS** : 7 effets, **TIME** la division (au tempo de la platine qui joue, sinon d'Ableton), **FX TO** la voie (ou ALL = la sortie). **MACHINES** : les deux platines ensemble. **SYNC** de la table : les platines en SYNC suivent le tempo d'Ableton.
- **Automation** : tous les potards, faders et pitchs sont des parametres du plugin (deplie-le dans Live, ou Cmd + M pour les mapper a un controleur).
- **Le projet** : la liste, les morceaux charges et leur position sont sauves dans le projet Ableton.
