# MM-COMP, installation sur Mac (VST3)

## Installer ou mettre a jour

1. Dans le Terminal, rien a telecharger avant :

```bash
curl -fsSL https://github.com/mauditemachine/MauditeMachine/releases/download/mm-comp-latest/update.sh | bash
```

   Le script telecharge le dernier build vert (la release **mm-comp-latest**, que le CI remplace a chaque build) et l'installe dans `/Library/Audio/Plug-Ins/VST3/MM-COMP.vst3`. Il retire la quarantaine et re-signe le plugin sur ton Mac. Le mot de passe demande est celui de ta session Mac.
2. Quitte Ableton s'il etait ouvert (Cmd + Q) et rouvre-le. Reglages > Plug-ins, "Use VST3 Plug-in System Folders" active, puis **Option + clic sur Rescan** la premiere fois.
3. Dans le navigateur : **Plug-Ins > Maudite Machine > MM-COMP**. Glisse-le sur une piste, un bus ou le master.

## En bref

- **Latence** : 0 echantillon tant que LOOKAHEAD est a OFF. La latence reelle est ecrite en haut a droite.
- **COMP** : CHARACTER (CLEAN, OPTO, TUBE, FET, BUS, PUNCH, MASTER, NUKE), THRESHOLD, RATIO, ATTACK, RELEASE, KNEE, RANGE, HOLD, AUTO REL, INPUT, COLOR, MAKEUP, AUTO GAIN, MIX, OUTPUT, CLIP.
- **SIDECHAIN** : HIGH PASS, LOW PASS, FOCUS (ce que le detecteur entend), PEAK / RMS, STEREO LINK, LOOKAHEAD, STEREO / M/S / MID / SIDE, EXTERNAL (entree sidechain d'Ableton), LISTEN.
- **MIDI** : LEARN, puis un knob, puis un knob de ton controleur. Clic droit sur un knob : MIDI LEARN / FORGET. Dans Ableton, la piste MIDI du controleur : "MIDI To" = la piste de MM-COMP.
- Le manuel complet (PDF) : MM-COMP-Manuel.pdf.
