#pragma once
// MM-DELAY : les reglages hote (2026-12-07). Un seul endroit pour les identifiants, les plages et les listes, lu par le
// processeur, la face et le banc. Nouveaux reglages TOUJOURS en fin de liste (les projets Ableton gardent les anciens).
//
// Ce que reunit le delay (fonctions des grands delays a bandes, a seaux (BBD), numeriques et multi-tetes, jamais leurs
// noms) : temps L / R libres ou cales sur le tempo (pointes, triolets), lien L-R, decalage R ; quatre routages
// (STEREO, PING-PONG, CROSS, HEADS : trois tetes de lecture a 1/3, 2/3 et 1 du temps, combinables) ; cinq moteurs
// (DIGITAL, TAPE, OLD TAPE, BBD, LO-FI) ; retour jusqu'a 110 % (auto-oscillation tenue par la saturation de la boucle) ;
// DRIVE, WOW, FLUTTER, DIFFUSE, PITCH (+/- 12 demi-tons dans la boucle), REVERSE, FREEZE ; filtres de la boucle ; ducking ;
// chorus sur les repetitions ; largeur ; mix et WET ONLY.
#include <array>

#include <juce_audio_processors/juce_audio_processors.h>

namespace mmdelay
{
inline const juce::StringArray& engineNames()
{
    static const juce::StringArray s { "DIGITAL", "TAPE", "OLD TAPE", "BBD", "LO-FI" };
    return s;
}
inline const juce::StringArray& engineHints()
{
    static const juce::StringArray s { "PRISTINE, CROSSFADED TIME CHANGES",
                                       "TAPE LOOP, SOFT SATURATION, HF LOSS, VARISPEED",
                                       "WORN TAPE, WOW, DROPOUTS, HISS",
                                       "BUCKET BRIGADE, DARK, COMPANDED, CLOCK CHORUS",
                                       "12-BIT SAMPLER, ALIASED, GRAINY" };
    return s;
}
inline const juce::StringArray& modeNames()
{
    static const juce::StringArray s { "STEREO", "PING-PONG", "CROSS", "HEADS" };
    return s;
}
// Les divisions synchronisees : en noires (beats)
inline const juce::StringArray& divNames()
{
    static const juce::StringArray s { "1/64", "1/32", "1/16 T", "1/16", "1/16 D", "1/8 T", "1/8", "1/8 D",
                                       "1/4 T", "1/4", "1/4 D", "1/2 T", "1/2", "1/2 D", "1 BAR", "2 BARS" };
    return s;
}
inline double divBeats (int i)
{
    static const double b[] = { 1.0 / 16, 1.0 / 8, 1.0 / 6, 0.25, 0.375, 1.0 / 3, 0.5, 0.75, 2.0 / 3, 1, 1.5, 4.0 / 3, 2, 3, 4, 8 };
    return b[juce::jlimit (0, 15, i)];
}
constexpr float kMaxDelayMs = 4000.0f;

inline juce::NormalisableRange<float> skewRange (float lo, float hi, float centre)
{
    juce::NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (centre);
    return r;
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
            if (unit == "st") return (x > 0.05f ? "+" : "") + String (x, 1) + " st";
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

    // --- le temps ---
    pb ("sync", "Sync", true);
    pb ("link", "Link L-R", true);
    pf ("timel", "Time L", skewRange (1.0f, kMaxDelayMs, 400.0f), 375.0f, "ms");
    pf ("timer", "Time R", skewRange (1.0f, kMaxDelayMs, 400.0f), 375.0f, "ms");
    pc ("divl", "Division L", divNames(), 7);
    pc ("divr", "Division R", divNames(), 7);
    pf ("offset", "R Offset", { -50.0f, 50.0f, 0.01f }, 0.0f, "ms");
    pc ("mode", "Mode", modeNames(), 0);
    pb ("head1", "Head 1", true);
    pb ("head2", "Head 2", false);
    pb ("head3", "Head 3", true);

    // --- le caractere ---
    pc ("engine", "Engine", engineNames(), 1);
    pf ("fb", "Feedback", { 0.0f, 110.0f, 0.01f }, 45.0f, "%");
    pf ("drive", "Drive", { 0.0f, 10.0f, 0.001f }, 2.0f);
    pf ("wow", "Wow", { 0.0f, 100.0f, 0.01f }, 15.0f, "%");
    pf ("flutter", "Flutter", { 0.0f, 100.0f, 0.01f }, 10.0f, "%");
    pf ("diffuse", "Diffuse", { 0.0f, 100.0f, 0.01f }, 0.0f, "%");
    pf ("pitch", "Pitch", { -12.0f, 12.0f, 0.01f }, 0.0f, "st");
    pb ("reverse", "Reverse", false);
    pb ("freeze", "Freeze", false);

    // --- la boucle : filtres, ducking, chorus ---
    pf ("lowcut", "Low Cut", skewRange (20.0f, 2000.0f, 200.0f), 80.0f, "Hz");
    pf ("highcut", "High Cut", skewRange (500.0f, 20000.0f, 4000.0f), 9000.0f, "Hz");
    pf ("duck", "Duck", { 0.0f, 100.0f, 0.01f }, 0.0f, "%");
    pf ("duckrel", "Duck Release", skewRange (20.0f, 2000.0f, 250.0f), 250.0f, "ms");
    NormalisableRange<float> mr (0.05f, 10.0f);
    mr.setSkewForCentre (1.0f);
    pf ("modrate", "Mod Rate", mr, 0.6f, "Hz");
    pf ("moddepth", "Mod Depth", { 0.0f, 100.0f, 0.01f }, 0.0f, "%");

    // --- le master ---
    pf ("in", "Input", { -24.0f, 12.0f, 0.01f }, 0.0f, "dB");
    pf ("mix", "Mix", { 0.0f, 100.0f, 0.01f }, 35.0f, "%");
    pf ("width", "Width", { 0.0f, 200.0f, 0.01f }, 100.0f, "%");
    pf ("out", "Output", { -24.0f, 12.0f, 0.01f }, 0.0f, "dB");
    pb ("wetonly", "Wet Only", false);
    return L;
}
} // namespace mmdelay
