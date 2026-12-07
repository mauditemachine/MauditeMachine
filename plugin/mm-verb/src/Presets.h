#pragma once
// MM-VERB : la banque d'usine (2026-12-07). Dark disco, indie dance, minimal hypnotique, ambient : des reglages de
// depart. Un preset = le nom et les reglages qui different du defaut (valeurs reelles, choix par leur index). Le MIX et
// WET ONLY restent ceux de la piste (insert ou retour).
#include <utility>
#include <vector>

#include <juce_core/juce_core.h>

namespace mmverb
{
struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<Preset>& factoryPresets()
{
    // espaces : 0 ROOM, 1 CHAMBER, 2 PLATE, 3 HALL, 4 CATHEDRAL, 5 CLOUD, 6 SPRING, 7 REVERSE ;
    // drive : 0 TAPE, 1 TUBE ; decay en mesures : 0 1/4, 1 1/2, 2 1 BAR, 3 2 BARS, 4 4 BARS, 5 8 BARS ; epoques : 0 NOW, 1 80S, 2 70S
    // shimmer : 0 +12, 1 +7, 2 +19, 3 +24, 4 -12 ; pre-delay cale : 3 1/32, 5 1/16, 8 1/8
    static const std::vector<Preset> p {
        { "INIT", {} },
        { "DARK DISCO HALL", { { "space", 3 }, { "decay", 3.4f }, { "size", 70 }, { "predelay", 28 }, { "damp", 5200 }, { "lowcut", 180 }, { "moddepth", 30 } } },
        { "VOCAL PLATE", { { "space", 2 }, { "decay", 1.9f }, { "size", 55 }, { "predelay", 40 }, { "damp", 9000 }, { "lowcut", 200 }, { "bassmult", 0.8f } } },
        { "SNARE PLATE 80S", { { "space", 2 }, { "era", 1 }, { "decay", 1.4f }, { "size", 45 }, { "predelay", 8 }, { "damp", 11000 }, { "lowcut", 220 } } },
        { "GATED 80S", { { "space", 1 }, { "era", 1 }, { "decay", 2.5f }, { "size", 70 }, { "early", 90 }, { "gate", 320 }, { "lowcut", 120 } } },
        { "TIGHT ROOM", { { "space", 0 }, { "decay", 0.5f }, { "size", 40 }, { "early", 80 }, { "predelay", 2 }, { "damp", 8000 } } },
        { "DRUM ROOM", { { "space", 0 }, { "decay", 0.9f }, { "size", 75 }, { "early", 100 }, { "predelay", 5 }, { "damp", 6500 }, { "lowcut", 90 } } },
        { "WOOD CHAMBER", { { "space", 1 }, { "decay", 1.6f }, { "size", 55 }, { "early", 65 }, { "damp", 6000 }, { "bassmult", 1.4f } } },
        { "70S CHAMBER", { { "space", 1 }, { "era", 2 }, { "decay", 2.2f }, { "size", 60 }, { "early", 60 }, { "damp", 4500 } } },
        { "BIG HALL", { { "space", 3 }, { "decay", 4.8f }, { "size", 90 }, { "predelay", 45 }, { "damp", 6000 }, { "bassmult", 1.3f } } },
        { "CATHEDRAL", { { "space", 4 }, { "decay", 8.0f }, { "size", 85 }, { "predelay", 60 }, { "damp", 4800 }, { "bloom", 35 }, { "lowcut", 120 } } },
        { "SYNC 1/16 HALL", { { "space", 3 }, { "decay", 2.6f }, { "presync", 1 }, { "prediv", 5 }, { "lowcut", 200 }, { "highcut", 9000 } } },
        { "MINIMAL DUCKED", { { "space", 3 }, { "decay", 3.0f }, { "size", 65 }, { "duck", 80 }, { "duckrel", 400 }, { "lowcut", 300 }, { "highcut", 8000 } } },
        { "HYPNOTIC CLOUD", { { "space", 5 }, { "decay", 12.0f }, { "size", 90 }, { "bloom", 60 }, { "moddepth", 60 }, { "modrate", 0.35f }, { "lowcut", 250 }, { "damp", 5500 } } },
        { "SHIMMER UP", { { "space", 5 }, { "decay", 9.0f }, { "size", 85 }, { "shimmer", 45 }, { "shimpitch", 0 }, { "bloom", 40 }, { "lowcut", 300 }, { "damp", 7500 } } },
        { "SHIMMER FIFTH", { { "space", 4 }, { "decay", 7.0f }, { "size", 80 }, { "shimmer", 35 }, { "shimpitch", 1 }, { "lowcut", 280 } } },
        { "DUB SPACE", { { "space", 3 }, { "era", 2 }, { "decay", 5.0f }, { "size", 75 }, { "predelay", 120 }, { "damp", 3500 }, { "lowcut", 250 }, { "moddepth", 40 } } },
        { "BLOOM PAD", { { "space", 4 }, { "decay", 6.0f }, { "bloom", 85 }, { "size", 80 }, { "diffusion", 95 }, { "lowcut", 200 } } },
        { "AMBIENT WASH", { { "space", 5 }, { "decay", 20.0f }, { "size", 100 }, { "bloom", 70 }, { "moddepth", 55 }, { "damp", 4000 }, { "lowcut", 220 } } },
        { "SUB SAFE HALL", { { "space", 3 }, { "decay", 2.4f }, { "lowcut", 380 }, { "bassmult", 0.6f }, { "xover", 600 } } },
        { "ENDLESS PAD", { { "space", 5 }, { "decay", 30.0f }, { "size", 95 }, { "bloom", 50 }, { "lowcut", 200 }, { "damp", 5000 } } },
        // v2 : ressort, inversion, saturation, queue en mesures
        { "DUB SPRING", { { "space", 6 }, { "decay", 2.8f }, { "size", 60 }, { "lowcut", 160 }, { "highcut", 6000 }, { "damp", 5000 }, { "drive", 25 }, { "drivetype", 1 } } },
        { "SURF SPRING", { { "space", 6 }, { "decay", 1.8f }, { "size", 40 }, { "lowcut", 220 }, { "damp", 7000 }, { "diffusion", 60 } } },
        { "REVERSE 1 BAR", { { "space", 7 }, { "decaysync", 1 }, { "decaydiv", 2 }, { "lowcut", 200 }, { "highcut", 9000 } } },
        { "REVERSE SNARE", { { "space", 7 }, { "decay", 0.6f }, { "era", 1 }, { "lowcut", 250 } } },
        { "TAPE HALL", { { "space", 3 }, { "decay", 3.6f }, { "size", 75 }, { "era", 2 }, { "drive", 55 }, { "drivetype", 0 }, { "lowcut", 150 }, { "damp", 5000 } } },
        { "TUBE PLATE", { { "space", 2 }, { "decay", 2.2f }, { "drive", 45 }, { "drivetype", 1 }, { "lowcut", 200 } } },
        { "BLACK HOLE", { { "space", 5 }, { "decay", 8.0f }, { "size", 90 }, { "blackhole", 40 }, { "lowcut", 250 }, { "eqtilt", -2.0f }, { "moddepth", 45 } } },
        { "DARK TILT HALL", { { "space", 3 }, { "decay", 3.2f }, { "eqtilt", -4.0f }, { "eqgain", 3.0f }, { "eqfreq", 400 }, { "lowcut", 150 } } },
        { "SIDECHAIN DUCK HALL", { { "space", 3 }, { "decay", 3.5f }, { "duck", 90 }, { "duckext", 1 }, { "duckrel", 350 }, { "lowcut", 200 } } },
        { "2 BARS HALL", { { "space", 3 }, { "decaysync", 1 }, { "decaydiv", 3 }, { "size", 80 }, { "lowcut", 200 }, { "duck", 50 } } },
    };
    return p;
}
} // namespace mmverb
