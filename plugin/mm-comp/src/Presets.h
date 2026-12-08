#pragma once
// MM-COMP : la banque d'usine (2026-12-07). Dark disco, indie dance, minimal : des points de depart pour les pistes et
// les bus, pas des effets de demo. Un preset = le nom et les reglages qui different du defaut (valeurs reelles, choix
// par leur index).
#include <utility>
#include <vector>

#include <juce_core/juce_core.h>

namespace mmcomp
{
struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<Preset>& factoryPresets()
{
    // caracteres : 0 CLEAN, 1 OPTO, 2 TUBE, 3 FET, 4 BUS, 5 PUNCH, 6 MASTER, 7 NUKE ; chmode : 0 STEREO, 1 M/S, 2 MID, 3 SIDE
    static const std::vector<Preset> p {
        { "INIT", {} },
        { "VOCAL SMOOTH OPTO", { { "char", 1 }, { "thresh", -24 }, { "ratio", 3 }, { "attack", 10 }, { "release", 300 }, { "color", 30 }, { "schpf", 90 } } },
        { "VOCAL UPFRONT FET", { { "char", 3 }, { "thresh", -22 }, { "ratio", 5 }, { "attack", 0.8f }, { "release", 90 }, { "color", 35 }, { "schpf", 120 } } },
        { "DRUM BUS GLUE", { { "char", 4 }, { "thresh", -16 }, { "ratio", 2 }, { "attack", 30 }, { "release", 200 }, { "autorel", 1 }, { "knee", 4 }, { "schpf", 60 } } },
        { "DRUM SMASH PARALLEL", { { "char", 7 }, { "thresh", -30 }, { "attack", 0.1f }, { "release", 80 }, { "color", 60 }, { "mix", 35 } } },
        { "KICK PUNCH", { { "char", 5 }, { "thresh", -14 }, { "ratio", 4 }, { "attack", 12 }, { "release", 70 }, { "color", 30 } } },
        { "SNARE CRACK", { { "char", 3 }, { "thresh", -20 }, { "ratio", 6 }, { "attack", 4 }, { "release", 60 }, { "color", 40 } } },
        { "BASS LEVELER", { { "char", 1 }, { "thresh", -20 }, { "ratio", 4 }, { "release", 400 }, { "color", 20 } } },
        { "BASS TIGHT", { { "char", 3 }, { "thresh", -18 }, { "ratio", 6 }, { "attack", 2 }, { "release", 50 }, { "color", 25 }, { "schpf", 30 } } },
        { "SYNTH SQUASH", { { "char", 5 }, { "thresh", -26 }, { "ratio", 8 }, { "attack", 1.5f }, { "release", 120 }, { "color", 45 } } },
        { "PAD VARI-MU", { { "char", 2 }, { "thresh", -22 }, { "ratio", 3 }, { "attack", 25 }, { "release", 500 }, { "color", 40 } } },
        { "HATS TAMER", { { "char", 0 }, { "thresh", -26 }, { "ratio", 3 }, { "attack", 0.5f }, { "release", 40 }, { "knee", 8 } } },
        { "DE-ESSER", { { "char", 0 }, { "thresh", -30 }, { "ratio", 6 }, { "attack", 0.3f }, { "release", 60 }, { "knee", 4 }, { "schpf", 700 },
                         { "focusf", 6500 }, { "focusg", 12 }, { "autogain", 0 } } },
        { "KICK DUCK (SIDECHAIN)", { { "char", 0 }, { "thresh", -30 }, { "ratio", 10 }, { "attack", 0.5f }, { "release", 160 }, { "knee", 2 }, { "extsc", 1 },
                                     { "autogain", 0 }, { "sclpf", 2000 } } },
        { "PUMP 4 THE FLOOR", { { "char", 4 }, { "thresh", -28 }, { "ratio", 8 }, { "attack", 3 }, { "release", 220 }, { "autogain", 0 }, { "makeup", 3 } } },
        { "MIX BUS 2:1", { { "char", 4 }, { "thresh", -14 }, { "ratio", 2 }, { "attack", 10 }, { "release", 300 }, { "autorel", 1 }, { "knee", 6 }, { "schpf", 80 } } },
        { "MIX BUS TUBE", { { "char", 2 }, { "thresh", -16 }, { "ratio", 2 }, { "attack", 20 }, { "release", 400 }, { "color", 30 }, { "schpf", 70 } } },
        { "MASTER TRANSPARENT", { { "char", 6 }, { "thresh", -10 }, { "ratio", 1.5f }, { "attack", 15 }, { "release", 250 }, { "knee", 8 }, { "detect", 40 },
                                  { "schpf", 50 }, { "color", 0 } } },
        { "MASTER LOUD", { { "char", 6 }, { "thresh", -14 }, { "ratio", 3 }, { "attack", 3 }, { "release", 120 }, { "knee", 4 }, { "look", 2 }, { "clip", 1 },
                           { "schpf", 60 } } },
        { "LIMITER (LOOKAHEAD)", { { "char", 0 }, { "thresh", -6 }, { "ratio", 30 }, { "attack", 0.02f }, { "release", 60 }, { "knee", 0 }, { "look", 1.5f },
                                   { "autogain", 0 }, { "makeup", 5 }, { "clip", 1 } } },
        { "SIDE CONTROL", { { "char", 0 }, { "chmode", 3 }, { "thresh", -26 }, { "ratio", 3 }, { "attack", 15 }, { "release", 200 }, { "autogain", 0 } } },
        { "ROOM NUKE", { { "char", 7 }, { "thresh", -36 }, { "attack", 0.05f }, { "release", 300 }, { "color", 70 }, { "mix", 45 } } },
        // la page DRUM (2026-12-08)
        { "DRUM BUS PUNCH + BOOM", { { "char", 4 }, { "thresh", -18 }, { "ratio", 3 }, { "attack", 10 }, { "release", 100 }, { "autorel", 1 }, { "trans", 35 },
                                     { "crunch", 15 }, { "boom", 30 }, { "boomf", 52 }, { "boomd", 45 }, { "damp", 14000 } } },
        { "KICK BOOM", { { "char", 5 }, { "thresh", -14 }, { "ratio", 4 }, { "attack", 15 }, { "release", 80 }, { "trans", 25 }, { "boom", 55 }, { "boomf", 45 },
                         { "boomd", 70 } } },
        { "BREAKS CRUNCH", { { "char", 3 }, { "thresh", -20 }, { "ratio", 4 }, { "attack", 3 }, { "release", 60 }, { "color", 30 }, { "trans", 30 }, { "crunch", 55 },
                             { "damp", 9000 } } },
        { "SOFT HITS (SUSTAIN)", { { "char", 1 }, { "thresh", -20 }, { "ratio", 2 }, { "release", 200 }, { "trans", -50 }, { "damp", 8000 } } },
    };
    return p;
}
} // namespace mmcomp
