#pragma once
// MM-DISTO : les reglages hote (2026-12-07). Un seul endroit pour les identifiants, les plages et les listes, lu par le
// processeur, la face et le banc. Nouveaux reglages TOUJOURS en fin de liste (les projets Ableton gardent les anciens).
#include <array>

#include <juce_audio_processors/juce_audio_processors.h>

namespace mmdisto
{
constexpr int kBands = 3;
constexpr int kSlots = 4;

// Les 12 styles de saturation (noms et circuits a nous : chaque style est un circuit decrit dans Shapers.h)
inline const juce::StringArray& styleNames()
{
    static const juce::StringArray s { "WARM", "HOT", "TAPE", "CONSOLE", "IRON", "AMP", "FUZZ", "CLIP", "FOLD", "RECTIFY", "CRUSH", "SUB" };
    return s;
}
inline const juce::StringArray& styleHints()
{
    static const juce::StringArray s { "TRIODE TUBE, EVEN HARMONICS, ROUND",
                                       "PENTODE TUBE, ODD HARMONICS, BITE",
                                       "TAPE, SOFT TOP, HEAD BUMP, HF ROLL-OFF",
                                       "GERMANIUM CONSOLE, ASYMMETRIC GRIT",
                                       "TRANSFORMER, LOW END SATURATES FIRST",
                                       "TWO-STAGE PREAMP + CABINET",
                                       "FUZZ, GATED, SPUTTERING",
                                       "SOFT-KNEE CLIPPER, TRANSPARENT",
                                       "WAVEFOLDER, METALLIC",
                                       "RECTIFIER, OCTAVE UP",
                                       "BIT + SAMPLE RATE CRUSHER",
                                       "OCTAVE DOWN FUZZ" };
    return s;
}
inline const juce::StringArray& qualityNames()
{
    static const juce::StringArray s { "ECO", "STD", "HQ", "ULTRA" }; // 1x, 2x, 4x, 8x
    return s;
}
inline const juce::StringArray& lfoShapeNames()
{
    static const juce::StringArray s { "SINE", "TRI", "SAW UP", "SAW DN", "SQUARE", "S&H", "DRIFT" };
    return s;
}
// Les divisions synchronisees : en noires (beats)
inline const juce::StringArray& lfoDivNames()
{
    static const juce::StringArray s { "4 BARS", "2 BARS", "1 BAR", "1/2", "1/4", "1/8", "1/16", "1/2 T", "1/4 T", "1/8 T", "1/4 D", "1/8 D" };
    return s;
}
inline double lfoDivBeats (int i)
{
    static const double b[] = { 16, 8, 4, 2, 1, 0.5, 0.25, 4.0 / 3.0, 2.0 / 3.0, 1.0 / 3.0, 1.5, 0.75 };
    return b[juce::jlimit (0, 11, i)];
}
inline const juce::StringArray& modSourceNames()
{
    static const juce::StringArray s { "OFF", "LFO 1", "LFO 2", "ENV" };
    return s;
}
enum ModTarget
{
    TNone,
    TDrive,
    TDrive1,
    TDrive2,
    TDrive3,
    TMix,
    TTone,
    TLowCut,
    THighCut,
    TXo1,
    TXo2,
    TFeedback,
    TFbFreq,
    TDynamics,
    TBandTone,
    TOutput,
    TNumTargets
};
inline const juce::StringArray& modTargetNames()
{
    static const juce::StringArray s { "---",     "DRIVE",   "DRIVE 1",  "DRIVE 2",  "DRIVE 3",   "MIX",      "TONE",      "LOW CUT",
                                       "HI CUT",  "XOVER 1", "XOVER 2",  "FEEDBACK", "FB FREQ",   "DYNAMICS", "BAND TONE", "OUTPUT" };
    return s;
}

namespace id
{
inline juce::String band (int b, const char* p) { return "b" + juce::String (b + 1) + p; }
inline juce::String lfo (int l, const char* p) { return "l" + juce::String (l + 1) + p; }
inline juce::String slot (int s, const char* p) { return "m" + juce::String (s + 1) + p; }
} // namespace id

inline juce::NormalisableRange<float> freqRange (float lo, float hi)
{
    juce::NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (std::sqrt (lo * hi));
    return r;
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout L;
    int v = 1;
    // l'affichage dans l'hote (Ableton) : 2.5 kHz, -3.0 dB, 80 %, 4.2
    auto fmt = [] (const String& unit)
    {
        return [unit] (float x, int) -> String
        {
            if (unit == "Hz") return x >= 1000.0f ? String (x / 1000.0f, x >= 10000.0f ? 1 : 2) + " kHz" : String (roundToInt (x)) + " Hz";
            if (unit == "dB") return (x > 0.05f ? "+" : "") + String (x, 1) + " dB";
            if (unit == "%") return String (roundToInt (x)) + " %";
            if (unit == "ms") return String (x, x < 10.0f ? 1 : 0) + " ms";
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

    // --- la chaine (facon tranche : entree, coupe-bas + THUMP, TONE, PUNISH, coupe-haut + STEEP, AUTO, MIX, sortie) ---
    pf ("in", "Input", { -24.0f, 24.0f, 0.01f }, 0.0f, "dB");
    pf ("lowcut", "Low Cut", freqRange (20.0f, 1500.0f), 20.0f, "Hz");
    pb ("thump", "Low Bump", false);
    pf ("tone", "Tone", { -1.0f, 1.0f, 0.001f }, 0.0f);
    pb ("punish", "Punish", false);
    pf ("highcut", "High Cut", freqRange (800.0f, 22000.0f), 22000.0f, "Hz");
    pb ("steep", "Steep", false);
    pb ("auto", "Auto Gain", true);
    pf ("mix", "Mix", { 0.0f, 100.0f, 0.01f }, 100.0f, "%");
    pf ("out", "Output", { -24.0f, 24.0f, 0.01f }, 0.0f, "dB");
    pc ("quality", "Quality", qualityNames(), 1);
    pc ("bands", "Bands", StringArray { "1", "2", "3" }, 0);
    pf ("xo1", "Crossover 1", freqRange (40.0f, 2000.0f), 180.0f, "Hz");
    pf ("xo2", "Crossover 2", freqRange (400.0f, 12000.0f), 2500.0f, "Hz");
    pc ("chmode", "Channels", StringArray { "STEREO", "MID/SIDE" }, 0);
    pf ("bal", "Drive Balance", { -1.0f, 1.0f, 0.001f }, 0.0f);

    // --- les bandes ---
    for (int b = 0; b < kBands; ++b)
    {
        const String n = "Band " + String (b + 1) + " ";
        pc (id::band (b, "style"), n + "Style", styleNames(), b == 0 ? 0 : b == 1 ? 2 : 1);
        pf (id::band (b, "drive"), n + "Drive", { 0.0f, 10.0f, 0.001f }, 3.0f);
        pf (id::band (b, "dyn"), n + "Dynamics", { -1.0f, 1.0f, 0.001f }, 0.0f);
        pf (id::band (b, "fb"), n + "Feedback", { 0.0f, 100.0f, 0.01f }, 0.0f, "%");
        pf (id::band (b, "fbf"), n + "Feedback Freq", freqRange (40.0f, 8000.0f), 440.0f, "Hz");
        pf (id::band (b, "tone"), n + "Tone", { -1.0f, 1.0f, 0.001f }, 0.0f);
        pf (id::band (b, "level"), n + "Level", { -24.0f, 12.0f, 0.01f }, 0.0f, "dB");
        pf (id::band (b, "mix"), n + "Mix", { 0.0f, 100.0f, 0.01f }, 100.0f, "%");
        pb (id::band (b, "on"), n + "On", true);
        pb (id::band (b, "solo"), n + "Solo", false);
        pb (id::band (b, "mute"), n + "Mute", false);
    }

    // --- la modulation : deux LFO, un suiveur d'enveloppe, quatre routes ---
    for (int l = 0; l < 2; ++l)
    {
        const String n = "LFO " + String (l + 1) + " ";
        NormalisableRange<float> rr (0.02f, 20.0f);
        rr.setSkewForCentre (1.0f);
        pf (id::lfo (l, "rate"), n + "Rate", rr, l == 0 ? 0.5f : 3.0f, "Hz");
        pb (id::lfo (l, "sync"), n + "Sync", true);
        pc (id::lfo (l, "div"), n + "Division", lfoDivNames(), l == 0 ? 2 : 4);
        pc (id::lfo (l, "shape"), n + "Shape", lfoShapeNames(), 0);
    }
    {
        NormalisableRange<float> ra (0.1f, 200.0f);
        ra.setSkewForCentre (10.0f);
        NormalisableRange<float> rl (10.0f, 2000.0f);
        rl.setSkewForCentre (200.0f);
        pf ("eatk", "Env Attack", ra, 5.0f, "ms");
        pf ("erel", "Env Release", rl, 150.0f, "ms");
        pf ("esens", "Env Sensitivity", { -24.0f, 24.0f, 0.01f }, 0.0f, "dB");
    }
    for (int s = 0; s < kSlots; ++s)
    {
        const String n = "Mod " + String (s + 1) + " ";
        pc (id::slot (s, "src"), n + "Source", modSourceNames(), 0);
        pc (id::slot (s, "dst"), n + "Target", modTargetNames(), 0);
        pf (id::slot (s, "amt"), n + "Amount", { -1.0f, 1.0f, 0.001f }, 0.5f);
    }
    return L;
}
} // namespace mmdisto
