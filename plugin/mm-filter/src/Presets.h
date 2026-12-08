#pragma once
// MM-FILTER : la banque d'usine (2026-12-07). Dark disco, indie dance, minimal hypnotique : des reglages de depart. Un
// preset = le nom et les reglages qui different du defaut (valeurs reelles, choix par leur index). Le DRY/WET et le
// sidechain restent ceux de la piste.
#include <utility>
#include <vector>

#include <juce_core/juce_core.h>

namespace mmfilter
{
struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<Preset>& factoryPresets()
{
    // types : 0 LP, 1 HP, 2 BP, 3 NOTCH, 4 MORPH, 5 DJ, 6 COMB, 7 RESAMPLE, 8 NOTCH+LP, 9 VOWEL
    // circuits : 0 CLEAN, 1 WARM, 2 SCREAM, 3 LADDER ; pentes : 0 6, 1 12, 2 24, 3 48
    // LFO : modes 0 HZ, 1 TIME, 2 SYNC, 3 16TH ; formes 0 SINE, 1 TRI, 2 SAW, 3 SQUARE, 4 UP, 5 DOWN, 6 WANDER, 7 S&H
    // divisions : 3 1 BAR, 4 1/2, 7 1/4, 10 1/8, 11 1/8 T, 13 1/16, 15 1/32
    static const std::vector<Preset> p {
        { "INIT", {} },
        { "DARK DISCO SWEEP", { { "type", 0 }, { "circuit", 3 }, { "freq", 900 }, { "res", 45 }, { "drive", 4 }, { "lfoamt", 40 }, { "lfomode", 2 }, { "lfosync", 2 }, { "lfowave", 1 } } },
        { "ACID LADDER", { { "type", 0 }, { "circuit", 3 }, { "freq", 420 }, { "res", 78 }, { "drive", 8 }, { "envamt", 55 }, { "envatk", 2 }, { "envrel", 160 } } },
        { "WOBBLE 1/8", { { "type", 0 }, { "circuit", 1 }, { "freq", 600 }, { "res", 50 }, { "lfoamt", 55 }, { "lfomode", 2 }, { "lfosync", 10 }, { "lfowave", 0 } } },
        { "HP BUILD-UP", { { "type", 1 }, { "slope", 2 }, { "freq", 80 }, { "res", 30 }, { "lfoamt", 70 }, { "lfomode", 2 }, { "lfosync", 0 }, { "lfowave", 4 } } },
        { "TELEPHONE BAND", { { "type", 2 }, { "slope", 2 }, { "freq", 1400 }, { "res", 35 }, { "drive", 6 } } },
        { "NOTCH PHASER", { { "type", 3 }, { "slope", 2 }, { "freq", 1200 }, { "res", 40 }, { "lfoamt", 45 }, { "lforate", 0.25f }, { "lfostereo", 0 }, { "lfophase", 90 } } },
        { "MORPH TRAVEL", { { "type", 4 }, { "slope", 2 }, { "freq", 1500 }, { "res", 35 }, { "morph", 50 }, { "lfoamt", 25 }, { "lfomode", 2 }, { "lfosync", 3 }, { "lfowave", 6 } } },
        { "DJ ISOLATOR", { { "type", 5 }, { "dj", 0 }, { "res", 40 } } },
        { "COMB FLANGE", { { "type", 6 }, { "freq", 300 }, { "res", 70 }, { "lfoamt", 35 }, { "lforate", 0.15f }, { "lfostereo", 1 }, { "lfospin", 12 } } },
        { "METAL COMB", { { "type", 6 }, { "freq", 180 }, { "res", 92 }, { "morph", 100 }, { "envamt", 30 } } },
        { "LO-FI RESAMPLE", { { "type", 7 }, { "freq", 3500 }, { "drive", 5 } } },
        { "NOTCH + LP DRIFT", { { "type", 8 }, { "freq", 3000 }, { "res", 25 }, { "morph", 60 }, { "lfoamt", 20 }, { "lfowave", 6 }, { "lforate", 0.3f } } },
        { "VOWEL TALK", { { "type", 9 }, { "freq", 1000 }, { "res", 60 }, { "morph", 0 }, { "lfoamt", 0 }, { "envamt", 0 } } },
        { "HYPNOTIC S&H", { { "type", 0 }, { "circuit", 2 }, { "freq", 1100 }, { "res", 55 }, { "lfoamt", 45 }, { "lfomode", 2 }, { "lfosync", 13 }, { "lfowave", 7 }, { "lfomorph", 20 } } },
        { "STEPPED 16", { { "type", 0 }, { "circuit", 3 }, { "freq", 700 }, { "res", 60 }, { "lfoamt", 50 }, { "lfomode", 2 }, { "lfosync", 3 }, { "lfowave", 2 }, { "lfoquant", 1 }, { "lfosteps", 16 } } },
        { "STEREO SPIN", { { "type", 0 }, { "circuit", 1 }, { "freq", 1500 }, { "res", 40 }, { "lfoamt", 40 }, { "lforate", 0.4f }, { "lfostereo", 1 }, { "lfospin", 25 } } },
        { "ENVELOPE FUNK", { { "type", 2 }, { "circuit", 1 }, { "freq", 350 }, { "res", 55 }, { "envamt", 70 }, { "envatk", 1 }, { "envrel", 120 } } },
        { "DUCKED LP", { { "type", 0 }, { "slope", 2 }, { "freq", 6000 }, { "res", 20 }, { "envamt", -70 }, { "envatk", 3 }, { "envrel", 280 } } },
        { "SCREAM DRIVE", { { "type", 0 }, { "circuit", 2 }, { "freq", 1800 }, { "res", 70 }, { "drive", 14 }, { "clip", 1 }, { "out", -6 } } },
        { "SUB CLEAN HP", { { "type", 1 }, { "slope", 3 }, { "freq", 35 } } },
        { "SLOW 8 BARS", { { "type", 0 }, { "circuit", 3 }, { "freq", 500 }, { "res", 35 }, { "lfoamt", 60 }, { "lfomode", 2 }, { "lfosync", 0 }, { "lfowave", 0 } } },
        // 2026-12-08 : AUTO PAN et AUTO SHIFT
        { "PAN 1/8 SYNC", { { "filon", 0 }, { "panon", 1 }, { "panamt", 70 }, { "panratemode", 2 }, { "pansync", 10 } } },
        { "VINTAGE TREMOLO", { { "filon", 0 }, { "panon", 1 }, { "panmode", 1 }, { "panamt", 60 }, { "panrate", 5.5f }, { "panvint", 1 } } },
        { "HARMONIC TREMOLO", { { "filon", 0 }, { "panon", 1 }, { "panmode", 1 }, { "panamt", 80 }, { "panratemode", 2 }, { "pansync", 11 }, { "panharm", 1 } } },
        { "SHARK PAN + ATTACK", { { "filon", 0 }, { "panon", 1 }, { "panamt", 90 }, { "panwave", 2 }, { "panratemode", 2 }, { "pansync", 7 }, { "panatk", 180 } } },
        { "WANDER SPACE", { { "filon", 0 }, { "panon", 1 }, { "panamt", 55 }, { "panwave", 7 }, { "panrate", 0.4f }, { "pandyn", 40 } } },
        { "SWEEP + PAN", { { "type", 0 }, { "freq", 1200 }, { "res", 40 }, { "lfoamt", 45 }, { "lfomode", 2 }, { "lfosync", 3 }, { "panon", 1 }, { "panamt", 60 }, { "panratemode", 2 }, { "pansync", 7 } } },
        { "TUNE F# MINOR", { { "filon", 0 }, { "shon", 1 }, { "shscale", 2 }, { "shroot", 6 }, { "shsmtime", 60 } } },
        { "HARD TUNE", { { "filon", 0 }, { "shon", 1 }, { "shscale", 2 }, { "shroot", 6 }, { "shsmooth", 0 } } },
        { "OCTAVE DOWN VOX", { { "filon", 0 }, { "shon", 1 }, { "shstr", 0 }, { "shsemi", -12 }, { "shform", 15 } } },
        { "CHIPMUNK", { { "filon", 0 }, { "shon", 1 }, { "shstr", 0 }, { "shsemi", 12 }, { "shfol", 0 } } },
        { "DARK FORMANT", { { "filon", 0 }, { "shon", 1 }, { "shstr", 0 }, { "shform", -60 } } },
        { "MIDI VOCODER POLY", { { "filon", 0 }, { "shon", 1 }, { "shmidi", 1 }, { "shpoly", 1 }, { "shmatk", 10 }, { "shmrel", 250 } } },
        { "WOBBLE PITCH", { { "filon", 0 }, { "shon", 1 }, { "shstr", 0 }, { "shlpitch", 1.5f }, { "shlsync", 1 }, { "shldiv", 10 } } },
    };
    return p;
}
} // namespace mmfilter
