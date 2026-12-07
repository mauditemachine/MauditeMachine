#pragma once
// MM-VERB : les reglages hote (2026-12-07). Un seul endroit pour les identifiants, les plages et les listes, lu par le
// processeur, la face et le banc. Nouveaux reglages TOUJOURS en fin de liste (les projets Ableton gardent les anciens).
//
// Ce que reunit la reverbe (fonctions des grandes reverbes algorithmiques, a plaque et "vintage", jamais leurs noms) :
// six espaces (ROOM, CHAMBER, PLATE, HALL, CATHEDRAL, CLOUD) ; trois epoques de couleur (NOW propre, 80S brillante et
// modulee, 70S sombre et granuleuse) ; DECAY de 0,1 a 30 s et FREEZE (infini) ; SIZE ; PRE-DELAY libre ou cale sur le
// tempo ; reflexions precoces (EARLY) ; DIFFUSION ; BLOOM (la queue qui se construit) ; decroissance par bandes (BASS
// MULT, CROSSOVER, HIGH DAMP) ; modulation de la queue ; SHIMMER (une hauteur dans la boucle) ; ducking ; gate
// (la reverbe coupee des 80s) ; filtres du wet ; largeur ; mix et WET ONLY.
#include <juce_audio_processors/juce_audio_processors.h>

namespace mmverb
{
inline const juce::StringArray& spaceNames()
{
    static const juce::StringArray s { "ROOM", "CHAMBER", "PLATE", "HALL", "CATHEDRAL", "CLOUD", "SPRING", "REVERSE", "IR" };
    return s;
}
inline const juce::StringArray& spaceHints()
{
    static const juce::StringArray s { "SMALL ROOM, STRONG EARLY REFLECTIONS, TIGHT",
                                       "WOODEN CHAMBER, WARM AND ROUND",
                                       "STEEL PLATE, INSTANT DENSITY, BRIGHT, NO EARLY REFLECTIONS",
                                       "CONCERT HALL, WIDE AND SMOOTH",
                                       "STONE NAVE, SLOW BUILD, HUGE TAIL",
                                       "ENDLESS CLOUD, DEEP MODULATION, AMBIENT",
                                       "AMP SPRING TANK, DRIPPY BOING, DUB",
                                       "REVERSED TAIL: SWELLS UP, THEN CUTS. DECAY = LENGTH",
                                       "YOUR OWN IMPULSE RESPONSE (WAV / AIFF)" };
    return s;
}
inline const juce::StringArray& eraNames()
{
    static const juce::StringArray s { "NOW", "80S", "70S" };
    return s;
}
inline const juce::StringArray& eraHints()
{
    static const juce::StringArray s { "CLEAN, FULL BANDWIDTH", "BRIGHT, CHORUSED, 14-BIT", "DARK, GRAINY, 10 KHZ, 12-BIT" };
    return s;
}
inline const juce::StringArray& shimNames()
{
    static const juce::StringArray s { "+12", "+7", "+19", "+24", "-12" };
    return s;
}
inline float shimSemis (int i)
{
    static const float st[] = { 12, 7, 19, 24, -12 };
    return st[juce::jlimit (0, 4, i)];
}
// Le pre-delay cale sur le tempo : en noires (beats)
inline const juce::StringArray& preDivNames()
{
    static const juce::StringArray s { "1/128", "1/64", "1/32 T", "1/32", "1/16 T", "1/16", "1/16 D", "1/8 T", "1/8", "1/8 D", "1/4" };
    return s;
}
inline double preDivBeats (int i)
{
    static const double b[] = { 1.0 / 32, 1.0 / 16, 1.0 / 12, 1.0 / 8, 1.0 / 6, 0.25, 0.375, 1.0 / 3, 0.5, 0.75, 1.0 };
    return b[juce::jlimit (0, 10, i)];
}
// DECAY cale sur le tempo : en mesures de 4 temps
inline const juce::StringArray& decayDivNames()
{
    static const juce::StringArray s { "1/4 BAR", "1/2 BAR", "1 BAR", "2 BARS", "4 BARS", "8 BARS" };
    return s;
}
inline double decayDivBars (int i)
{
    static const double b[] = { 0.25, 0.5, 1, 2, 4, 8 };
    return b[juce::jlimit (0, 5, i)];
}
inline const juce::StringArray& driveNames()
{
    static const juce::StringArray s { "TAPE", "TUBE" };
    return s;
}
constexpr int kSpring = 6, kReverse = 7, kIr = 8, kLastSpace = 8;
constexpr float kMaxIr = 15.0f; // la plus longue reponse chargee (s)
constexpr float kMaxReverse = 4.0f; // la plus longue queue inversee (s)
constexpr float kMaxPreMs = 500.0f;
constexpr float kMaxDecay = 30.0f;

inline juce::NormalisableRange<float> skewRange (float lo, float hi, float centre)
{
    juce::NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (centre);
    return r;
}

inline juce::String fmtSeconds (float s)
{
    return s < 1.0f ? juce::String (juce::roundToInt (s * 1000.0f)) + " ms" : juce::String (s, s < 10.0f ? 2 : 1) + " s";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout L;
    int v = 1;
    auto fmt = [] (const String& unit)
    {
        return [unit] (float x, int) -> String
        {
            if (unit == "Hz") return x >= 1000.0f ? String (x / 1000.0f, x >= 10000.0f ? 1 : 2) + " kHz" : String (roundToInt (x)) + " Hz";
            if (unit == "dB") return (x > 0.05f ? "+" : "") + String (x, 1) + " dB";
            if (unit == "%") return String (roundToInt (x)) + " %";
            if (unit == "ms") return String (x, x < 10.0f ? 1 : 0) + " ms";
            if (unit == "s") return fmtSeconds (x);
            if (unit == "x") return String (x, 2) + " x";
            return String (x, 2);
        };
    };
    auto pf = [&] (const String& pid, const String& name, NormalisableRange<float> r, float def, const String& unit = {})
    {
        L.add (std::make_unique<AudioParameterFloat> (ParameterID { pid, v }, name, r, def,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (fmt (unit))));
    };
    auto pb = [&] (const String& pid, const String& name, bool def) { L.add (std::make_unique<AudioParameterBool> (ParameterID { pid, v }, name, def)); };
    auto pc = [&] (const String& pid, const String& name, const StringArray& c, int def)
    { L.add (std::make_unique<AudioParameterChoice> (ParameterID { pid, v }, name, c, def)); };

    // --- l'espace ---
    pc ("space", "Space", spaceNames(), 3);
    pc ("era", "Era", eraNames(), 0);
    pf ("decay", "Decay", skewRange (0.1f, kMaxDecay, 2.5f), 2.8f, "s");
    pf ("size", "Size", { 0.0f, 100.0f, 0.01f }, 60.0f, "%");
    pb ("presync", "Pre-Delay Sync", false);
    pf ("predelay", "Pre-Delay", skewRange (0.0f, kMaxPreMs, 60.0f), 20.0f, "ms");
    pc ("prediv", "Pre-Delay Division", preDivNames(), 3);
    pf ("early", "Early", { 0.0f, 100.0f, 0.01f }, 50.0f, "%");
    pf ("diffusion", "Diffusion", { 0.0f, 100.0f, 0.01f }, 80.0f, "%");
    pf ("bloom", "Bloom", { 0.0f, 100.0f, 0.01f }, 0.0f, "%");

    // --- la decroissance par bandes ---
    pf ("bassmult", "Bass Mult", skewRange (0.25f, 4.0f, 1.0f), 1.2f, "x");
    pf ("xover", "Crossover", skewRange (50.0f, 2000.0f, 300.0f), 300.0f, "Hz");
    pf ("damp", "High Damp", skewRange (1000.0f, 20000.0f, 6000.0f), 7000.0f, "Hz");

    // --- le wet : filtres, mouvement, shimmer ---
    pf ("lowcut", "Low Cut", skewRange (20.0f, 1000.0f, 150.0f), 40.0f, "Hz");
    pf ("highcut", "High Cut", skewRange (1000.0f, 20000.0f, 6000.0f), 16000.0f, "Hz");
    pf ("moddepth", "Mod Depth", { 0.0f, 100.0f, 0.01f }, 25.0f, "%");
    NormalisableRange<float> mr (0.05f, 5.0f);
    mr.setSkewForCentre (0.8f);
    pf ("modrate", "Mod Rate", mr, 0.7f, "Hz");
    pf ("shimmer", "Shimmer", { 0.0f, 100.0f, 0.01f }, 0.0f, "%");
    pc ("shimpitch", "Shimmer Pitch", shimNames(), 0);
    pb ("freeze", "Freeze", false);

    // --- la dynamique ---
    pf ("duck", "Duck", { 0.0f, 100.0f, 0.01f }, 0.0f, "%");
    pf ("duckrel", "Duck Release", skewRange (20.0f, 2000.0f, 250.0f), 300.0f, "ms");
    pf ("gate", "Gate", skewRange (0.0f, 1500.0f, 300.0f), 0.0f, "ms");

    // --- le master ---
    pf ("in", "Input", { -24.0f, 12.0f, 0.01f }, 0.0f, "dB");
    pf ("mix", "Mix", { 0.0f, 100.0f, 0.01f }, 30.0f, "%");
    pf ("width", "Width", { 0.0f, 200.0f, 0.01f }, 100.0f, "%");
    pf ("out", "Output", { -24.0f, 12.0f, 0.01f }, 0.0f, "dB");
    pb ("wetonly", "Wet Only", false);

    // --- v2 (2026-12-07) : toujours a la suite, neutres par defaut ---
    pf ("drive", "Drive", { 0.0f, 100.0f, 0.01f }, 0.0f, "%");
    pc ("drivetype", "Drive Type", driveNames(), 0);
    pb ("decaysync", "Decay Sync", false);
    pc ("decaydiv", "Decay Division", decayDivNames(), 2);
    // --- v2.1 : EQ de la queue (cloche + tilt), trou noir, ducking par le sidechain ---
    pf ("eqfreq", "Tail EQ Freq", skewRange (80.0f, 12000.0f, 1000.0f), 1000.0f, "Hz");
    pf ("eqgain", "Tail EQ Gain", { -15.0f, 15.0f, 0.01f }, 0.0f, "dB");
    pf ("eqtilt", "Tail Tilt", { -6.0f, 6.0f, 0.01f }, 0.0f, "dB");
    pf ("blackhole", "Black Hole", { 0.0f, 100.0f, 0.01f }, 0.0f, "%");
    pb ("duckext", "Duck Sidechain", false);
    return L;
}
} // namespace mmverb
