#pragma once
// MM-DISTO : la banque d'usine (2026-12-07). Dark disco, indie dance, minimal : des reglages de depart, pas des effets
// de demo. Un preset = le nom et les reglages qui different du defaut (valeurs reelles, choix par leur index).
#include <utility>
#include <vector>

#include <juce_core/juce_core.h>

namespace mmdisto
{
struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<Preset>& factoryPresets()
{
    // styles : 0 WARM, 1 HOT, 2 TAPE, 3 CONSOLE, 4 IRON, 5 AMP, 6 FUZZ, 7 CLIP, 8 FOLD, 9 RECTIFY, 10 CRUSH, 11 SUB
    // cibles : 1 DRIVE, 2-4 DRIVE 1-3, 5 MIX, 6 TONE, 7 LOW CUT, 8 HI CUT, 9-10 XOVER, 11 FEEDBACK, 12 FB FREQ,
    //          13 DYNAMICS, 14 BAND TONE, 15 OUTPUT ; sources : 1 LFO 1, 2 LFO 2, 3 ENV
    static const std::vector<Preset> p {
        { "INIT", {} },
        { "WARM GLUE", { { "b1style", 0 }, { "b1drive", 2.2f }, { "highcut", 19000 } } },
        { "TAPE KISS", { { "b1style", 2 }, { "b1drive", 3.6f }, { "thump", 1 }, { "lowcut", 32 }, { "highcut", 16000 } } },
        { "KICK THUMP", { { "b1style", 3 }, { "b1drive", 5.0f }, { "thump", 1 }, { "lowcut", 48 }, { "tone", -0.2f } } },
        { "BASS GRIT 3B", { { "bands", 2 }, { "xo1", 140 }, { "xo2", 1800 }, { "b1style", 0 }, { "b1drive", 2.0f }, { "b2style", 5 }, { "b2drive", 5.5f },
                             { "b3style", 1 }, { "b3drive", 3.0f }, { "b3level", -3 } } },
        { "ACID SCREAM", { { "b1style", 5 }, { "b1drive", 7.0f }, { "b1fb", 22 }, { "b1fbf", 1300 }, { "highcut", 9000 }, { "steep", 1 } } },
        { "DARK DISCO DRIVE", { { "b1style", 2 }, { "b1drive", 4.4f }, { "tone", -0.35f }, { "mix", 80 } } },
        { "PARALLEL SMASH", { { "b1style", 1 }, { "b1drive", 7.5f }, { "punish", 1 }, { "b1dyn", 0.6f }, { "mix", 35 } } },
        { "FUZZ GATE", { { "b1style", 6 }, { "b1drive", 6.0f }, { "b1dyn", -0.4f }, { "highcut", 8000 } } },
        { "FOLD LEAD", { { "b1style", 8 }, { "b1drive", 4.5f }, { "l1div", 4 }, { "m1src", 1 }, { "m1dst", 1 }, { "m1amt", 0.25f } } },
        { "RECTIFIED HATS", { { "bands", 1 }, { "xo1", 4000 }, { "b1on", 0 }, { "b2style", 9 }, { "b2drive", 4.0f }, { "b2mix", 60 } } },
        { "LOFI CRUSH", { { "b1style", 10 }, { "b1drive", 5.0f }, { "highcut", 7000 }, { "mix", 85 } } },
        { "SUB GROWL", { { "b1style", 11 }, { "b1drive", 5.0f }, { "lowcut", 38 }, { "highcut", 5000 }, { "steep", 1 }, { "out", 2.0f } } },
        { "PUMPING DRUMS", { { "b1style", 3 }, { "b1drive", 5.0f }, { "b1dyn", 0.8f }, { "out", 3.0f } } },
        { "IRON BUS", { { "b1style", 4 }, { "b1drive", 3.2f }, { "highcut", 18000 } } },
        { "TELEPHONE", { { "b1style", 7 }, { "b1drive", 6.0f }, { "lowcut", 480 }, { "highcut", 3200 }, { "steep", 1 }, { "out", 8.0f } } },
        { "WOBBLE DRIVE", { { "b1style", 0 }, { "b1drive", 5.0f }, { "l1div", 4 }, { "m1src", 1 }, { "m1dst", 1 }, { "m1amt", 0.35f } } },
        { "ENV TONE", { { "b1style", 2 }, { "b1drive", 4.0f }, { "m1src", 3 }, { "m1dst", 6 }, { "m1amt", 0.6f }, { "out", 3.0f } } },
        { "MASTER SHEEN", { { "bands", 2 }, { "b1style", 7 }, { "b1drive", 1.2f }, { "b2style", 2 }, { "b2drive", 1.5f }, { "b3style", 0 }, { "b3drive", 1.6f },
                             { "quality", 2 } } },
        { "HELL PUNISH", { { "b1style", 1 }, { "b1drive", 10.0f }, { "punish", 1 }, { "b1fb", 40 }, { "b1fbf", 660 }, { "highcut", 11000 } } },
        { "MOVING XOVER", { { "bands", 1 }, { "b1style", 0 }, { "b1drive", 1.5f }, { "b2style", 1 }, { "b2drive", 6.5f }, { "l2div", 2 }, { "l2shape", 1 },
                             { "m1src", 2 }, { "m1dst", 9 }, { "m1amt", 0.5f } } },
    };
    return p;
}
} // namespace mmdisto
