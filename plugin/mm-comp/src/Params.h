#pragma once
// MM-COMP : les reglages hote (2026-12-07). Un seul endroit pour les identifiants, les plages et les listes, lu par le
// processeur, la face et le banc. Nouveaux reglages TOUJOURS en fin de liste (les projets Ableton gardent les anciens).
#include <cmath>

#include <juce_audio_processors/juce_audio_processors.h>

namespace mmcomp
{
// Les 8 caracteres (noms et circuits a nous : chaque caractere est decrit dans Engine.cpp, charSpec)
enum Character
{
    CClean,
    COpto,
    CTube,
    CFet,
    CBus,
    CPunch,
    CMaster,
    CNuke,
    CNum
};
inline const juce::StringArray& charNames()
{
    static const juce::StringArray s { "CLEAN", "OPTO", "TUBE", "FET", "BUS", "PUNCH", "MASTER", "NUKE" };
    return s;
}
inline const juce::StringArray& charHints()
{
    static const juce::StringArray s { "DIGITAL VCA, TRANSPARENT, NO COLOR",
                                       "OPTICAL CELL, SLOW TWO-STAGE RELEASE, SMOOTH",
                                       "VARIABLE-MU TUBE, RATIO GROWS WITH LEVEL, EVEN HARMONICS",
                                       "FIELD-EFFECT, FAST AND AGGRESSIVE, ODD HARMONICS",
                                       "VCA BUS GLUE, FEEDBACK DETECTOR, AUTO RELEASE",
                                       "LETS THE TRANSIENT THROUGH, THEN GRABS, WITH GRIT",
                                       "MASTERING, PEAK + RMS DETECTORS, TWO RELEASES",
                                       "INFINITE RATIO, ZERO KNEE, CRUSHED AND DIRTY" };
    return s;
}
inline const juce::StringArray& chModeNames()
{
    static const juce::StringArray s { "STEREO", "M/S", "MID", "SIDE" };
    return s;
}

inline juce::NormalisableRange<float> skewRange (float lo, float hi, float centre)
{
    juce::NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (centre);
    return r;
}
// Le RATIO au maximum (30) vaut l'infini (limiteur)
constexpr float kRatioInf = 30.0f;
inline float effectiveRatio (float r) { return r >= kRatioInf - 0.05f ? 1.0e4f : r; }

namespace fmt
{
inline juce::String freq (float f) { return f >= 1000.0f ? juce::String (f / 1000.0f, f >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz"; }
inline juce::String db (float d) { return (d > 0.05f ? "+" : "") + juce::String (d, 1) + " dB"; }
inline juce::String ms (float m) { return m < 1.0f ? juce::String (juce::roundToInt (m * 1000.0f)) + " us" : m < 10.0f ? juce::String (m, 2) + " ms" : m < 1000.0f ? juce::String (m, m < 100.0f ? 1 : 0) + " ms" : juce::String (m / 1000.0f, 2) + " s"; }
inline juce::String ratio (float r) { return r >= kRatioInf - 0.05f ? juce::String ("INF : 1") : juce::String (r, r < 10.0f ? 1 : 0) + " : 1"; }
inline juce::String pct (float p) { return juce::String (juce::roundToInt (p)) + " %"; }
// la note la plus proche (C3 = 60, comme Ableton)
inline juce::String note (float f)
{
    static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int m = juce::roundToInt (69.0f + 12.0f * std::log2 (juce::jmax (1.0f, f) / 440.0f));
    return juce::String (n[((m % 12) + 12) % 12]) + juce::String (m / 12 - 2);
}
} // namespace fmt

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout L;
    const int v = 1;
    using F = std::function<String (float, int)>;
    auto pf = [&] (const String& pid, const String& name, NormalisableRange<float> r, float def, F f)
    { L.add (std::make_unique<AudioParameterFloat> (ParameterID { pid, v }, name, r, def, AudioParameterFloatAttributes().withStringFromValueFunction (std::move (f)))); };
    auto pb = [&] (const String& pid, const String& name, bool def) { L.add (std::make_unique<AudioParameterBool> (ParameterID { pid, v }, name, def)); };
    auto pc = [&] (const String& pid, const String& name, const StringArray& c, int def)
    { L.add (std::make_unique<AudioParameterChoice> (ParameterID { pid, v }, name, c, def)); };
    const F fDb = [] (float x, int) { return fmt::db (x); };
    const F fMs = [] (float x, int) { return fmt::ms (x); };
    const F fPct = [] (float x, int) { return fmt::pct (x); };
    const F fHz = [] (float x, int) { return fmt::freq (x); };

    // --- la page COMP ---
    pf ("in", "Input", { -24.0f, 24.0f, 0.01f }, 0.0f, fDb);
    pf ("thresh", "Threshold", { -60.0f, 0.0f, 0.01f }, -18.0f, fDb);
    pf ("ratio", "Ratio", skewRange (1.0f, kRatioInf, 4.0f), 4.0f, [] (float x, int) { return fmt::ratio (x); });
    pf ("attack", "Attack", skewRange (0.02f, 300.0f, 10.0f), 10.0f, fMs);
    pf ("release", "Release", skewRange (5.0f, 3000.0f, 150.0f), 150.0f, fMs);
    pb ("autorel", "Auto Release", false);
    pf ("knee", "Knee", { 0.0f, 24.0f, 0.01f }, 6.0f, fDb);
    pf ("range", "Range", { 0.0f, 60.0f, 0.01f }, 60.0f, [] (float x, int) { return x >= 59.95f ? String ("FULL") : String (x, 1) + " dB"; });
    pf ("hold", "Hold", skewRange (0.0f, 500.0f, 50.0f), 0.0f, [] (float x, int) { return x < 0.05f ? juce::String ("OFF") : fmt::ms (x); });
    pf ("makeup", "Makeup", { -12.0f, 36.0f, 0.01f }, 0.0f, fDb);
    pb ("autogain", "Auto Gain", true);
    pf ("mix", "Mix", { 0.0f, 100.0f, 0.01f }, 100.0f, fPct);
    pf ("out", "Output", { -24.0f, 24.0f, 0.01f }, 0.0f, fDb);
    pc ("char", "Character", charNames(), 0);
    pf ("color", "Color", { 0.0f, 100.0f, 0.01f }, 25.0f, fPct);
    pb ("clip", "Output Clip", false);

    // --- la page SIDECHAIN (le detecteur) ---
    pf ("detect", "Detector Peak/RMS", { 0.0f, 100.0f, 0.01f }, 0.0f, [] (float x, int) { return x < 0.5f ? String ("PEAK") : x > 99.5f ? String ("RMS") : "RMS " + fmt::pct (x); });
    pf ("link", "Stereo Link", { 0.0f, 100.0f, 0.01f }, 100.0f, fPct);
    pc ("chmode", "Channels", chModeNames(), 0);
    pf ("schpf", "SC High Pass", skewRange (20.0f, 800.0f, 120.0f), 20.0f, [] (float x, int) { return x <= 20.5f ? String ("OFF") : fmt::freq (x); });
    pf ("sclpf", "SC Low Pass", skewRange (1000.0f, 20000.0f, 6000.0f), 20000.0f, [] (float x, int) { return x >= 19900.0f ? String ("OFF") : fmt::freq (x); });
    pf ("focusf", "SC Focus Freq", skewRange (60.0f, 12000.0f, 1500.0f), 3000.0f, fHz);
    pf ("focusg", "SC Focus Gain", { -12.0f, 12.0f, 0.01f }, 0.0f, fDb);
    pb ("extsc", "External Sidechain", false);
    pb ("listen", "Sidechain Listen", false);
    pf ("look", "Lookahead", { 0.0f, 10.0f, 0.01f }, 0.0f, [] (float x, int) { return x < 0.005f ? String ("OFF") : String (x, 2) + " ms"; });

    // --- la page DRUM (2026-12-08, Mika : "vasy oui") : apres le MIX, avant OUTPUT ; tout neutre par defaut ---
    pb ("drumon", "Drum On", true);
    pf ("trans", "Transients", { -100.0f, 100.0f, 0.01f }, 0.0f, [] (float x, int) { return std::abs (x) < 0.5f ? String ("0") : (x > 0 ? "+" : "") + fmt::pct (x); });
    pf ("crunch", "Crunch", { 0.0f, 100.0f, 0.01f }, 0.0f, [] (float x, int) { return x < 0.5f ? String ("OFF") : fmt::pct (x); });
    pf ("damp", "Damping", skewRange (1000.0f, 20000.0f, 6000.0f), 20000.0f, [] (float x, int) { return x >= 19900.0f ? String ("OFF") : fmt::freq (x); });
    pf ("boom", "Boom Amount", { 0.0f, 100.0f, 0.01f }, 0.0f, [] (float x, int) { return x < 0.5f ? String ("OFF") : fmt::pct (x); });
    pf ("boomf", "Boom Freq", skewRange (30.0f, 120.0f, 55.0f), 50.0f, [] (float x, int) { return juce::String (juce::roundToInt (x)) + " Hz  " + fmt::note (x); });
    pf ("boomd", "Boom Decay", { 0.0f, 100.0f, 0.01f }, 50.0f, fPct);
    return L;
}
} // namespace mmcomp
