#pragma once
// MM-DELAY : la banque d'usine (2026-12-07). Dark disco, indie dance, minimal hypnotique, dub : des reglages de depart.
// Un preset = le nom et les reglages qui different du defaut (valeurs reelles, choix par leur index). Le MIX et WET ONLY
// restent ceux de la piste (insert ou retour).
#include <utility>
#include <vector>

#include <juce_core/juce_core.h>

namespace mmdelay
{
struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<Preset>& factoryPresets()
{
    // divisions : 3 1/16, 5 1/8 T, 6 1/8, 7 1/8 D, 8 1/4 T, 9 1/4, 10 1/4 D, 12 1/2, 14 1 BAR
    // moteurs : 0 DIGITAL, 1 TAPE, 2 OLD TAPE, 3 BBD, 4 LO-FI ; modes : 0 STEREO, 1 PING-PONG, 2 CROSS, 3 HEADS
    static const std::vector<Preset> p {
        { "INIT", {} },
        { "DOTTED EIGHTH", { { "divl", 7 }, { "fb", 40 } } },
        { "PING-PONG 1/8", { { "mode", 1 }, { "divl", 6 }, { "fb", 50 }, { "engine", 0 }, { "highcut", 7000 } } },
        { "DARK DISCO TAPE", { { "engine", 1 }, { "link", 0 }, { "divl", 7 }, { "divr", 9 }, { "fb", 55 }, { "drive", 3.5f }, { "highcut", 5200 }, { "lowcut", 150 } } },
        { "DUB SIREN", { { "engine", 1 }, { "divl", 10 }, { "fb", 92 }, { "drive", 5.5f }, { "lowcut", 260 }, { "highcut", 3800 }, { "wow", 30 } } },
        { "SPACE HEADS", { { "mode", 3 }, { "engine", 2 }, { "divl", 12 }, { "head1", 1 }, { "head2", 1 }, { "head3", 1 }, { "fb", 62 }, { "wow", 35 }, { "flutter", 25 }, { "highcut", 4500 } } },
        { "SLAP BACK", { { "sync", 0 }, { "timel", 110 }, { "timer", 110 }, { "fb", 12 }, { "engine", 1 }, { "highcut", 6500 } } },
        { "HAAS WIDENER", { { "sync", 0 }, { "link", 0 }, { "timel", 11 }, { "timer", 23 }, { "fb", 0 }, { "engine", 0 }, { "lowcut", 300 }, { "highcut", 16000 } } },
        { "BBD CHORUS ECHO", { { "engine", 3 }, { "divl", 9 }, { "fb", 48 }, { "moddepth", 45 }, { "modrate", 0.8f } } },
        { "LO-FI 1/16", { { "engine", 4 }, { "divl", 3 }, { "fb", 58 }, { "highcut", 5500 } } },
        { "DUCKED VOCAL", { { "engine", 0 }, { "divl", 9 }, { "fb", 45 }, { "duck", 85 }, { "duckrel", 300 } } },
        { "TRIPLET CROSS", { { "mode", 2 }, { "link", 0 }, { "divl", 8 }, { "divr", 5 }, { "fb", 55 }, { "engine", 1 } } },
        { "REVERSE DREAM", { { "reverse", 1 }, { "divl", 12 }, { "fb", 45 }, { "diffuse", 40 }, { "engine", 0 } } },
        { "SHIMMER UP", { { "pitch", 12 }, { "divl", 12 }, { "fb", 55 }, { "diffuse", 65 }, { "engine", 0 }, { "lowcut", 350 } } },
        { "OCTAVE DOWN DUB", { { "pitch", -12 }, { "divl", 10 }, { "fb", 50 }, { "engine", 1 }, { "highcut", 3000 } } },
        { "DIFFUSE CLOUD", { { "divl", 9 }, { "fb", 70 }, { "diffuse", 85 }, { "moddepth", 25 }, { "engine", 0 }, { "lowcut", 200 } } },
        { "WORN CASSETTE", { { "engine", 2 }, { "divl", 9 }, { "fb", 50 }, { "wow", 70 }, { "flutter", 55 }, { "highcut", 4000 } } },
        { "MINIMAL 3/16", { { "engine", 0 }, { "divl", 4 }, { "fb", 35 }, { "lowcut", 400 }, { "highcut", 8000 }, { "width", 140 } } },
        { "SELF OSCILLATE", { { "engine", 1 }, { "divl", 9 }, { "fb", 104 }, { "drive", 6 }, { "lowcut", 180 }, { "highcut", 4200 } } },
        { "ACID THROW", { { "engine", 3 }, { "mode", 1 }, { "divl", 7 }, { "fb", 75 }, { "drive", 5 }, { "highcut", 3200 } } },
        { "INFINITE LOOP", { { "divl", 14 }, { "fb", 80 }, { "engine", 0 }, { "highcut", 12000 } } },
    };
    return p;
}
} // namespace mmdelay
