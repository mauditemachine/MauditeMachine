#pragma once
// MM-FILTER : les reglages hote (2026-12-07). Un seul endroit pour les identifiants, les plages et les listes, lu par le
// processeur, la face et le banc. Nouveaux reglages TOUJOURS en fin de liste (les projets Ableton gardent les anciens).
//
// Ce que reunit le filtre (les fonctions d'un autofiltre complet de station audio, jamais son nom ni son visuel) :
// dix types (LOW PASS, HIGH PASS, BAND PASS, NOTCH, MORPH, DJ, COMB, RESAMPLE, NOTCH + LP, VOWEL) ; quatre circuits
// (CLEAN, WARM, SCREAM, LADDER) ; pentes 12 / 24 (6 / 12 / 24 / 48 en MORPH) ; FREQ, RES, MORPH, DRIVE ; un LFO
// (8 formes, MORPH / SMOOTH, en Hz, en temps, en notes ou en doubles-croches, stereo PHASE ou SPIN, OFFSET, quantifie en
// STEPS ou en S&H) ; un suiveur d'enveloppe (ATTACK, HOLD, RELEASE, S&H) ; un sidechain externe (MIX, GAIN, LISTEN, filtre
// a 6 formes) ; CLIP, OUTPUT, DRY/WET.
#include <juce_audio_processors/juce_audio_processors.h>

namespace mmfilter
{
enum FilterType { LowPass = 0, HighPass, BandPass, Notch, Morph, DJ, Comb, Resample, NotchLP, Vowel, kNumTypes };
enum Circuit { Clean = 0, Warm, Scream, Ladder };
enum LfoWave { Sine = 0, Triangle, Saw, Square, RampUp, RampDown, Wander, SampleHold };
enum LfoMode { ModeHz = 0, ModeTime, ModeSync, Mode16th };

inline const juce::StringArray& typeNames()
{
    static const juce::StringArray s { "LOW PASS", "HIGH PASS", "BAND PASS", "NOTCH", "MORPH", "DJ", "COMB", "RESAMPLE", "NOTCH + LP", "VOWEL" };
    return s;
}
inline const juce::StringArray& typeShort()
{
    static const juce::StringArray s { "LP", "HP", "BP", "NOTCH", "MORPH", "DJ", "COMB", "RESAMPLE", "NOTCH+LP", "VOWEL" };
    return s;
}
inline const juce::StringArray& typeHints()
{
    static const juce::StringArray s { "CUTS ABOVE FREQ", "CUTS BELOW FREQ", "KEEPS A BAND AROUND FREQ", "CUTS A NARROW BAND AT FREQ",
                                       "MORPH: LOW PASS > BAND PASS > HIGH PASS", "ONE KNOB: LEFT = LOW PASS, RIGHT = HIGH PASS",
                                       "PEAKS / NOTCHES AT EVERY MULTIPLE OF FREQ", "RESAMPLES AT FREQ: ALIASING, NO RES",
                                       "A NOTCH (MORPH MOVES IT) INTO A LOW PASS", "FORMANTS: MORPH = VOWEL A E I O U, FREQ = SHIFT" };
    return s;
}
inline const juce::StringArray& circuitNames()
{
    static const juce::StringArray s { "CLEAN", "WARM", "SCREAM", "LADDER" };
    return s;
}
inline const juce::StringArray& circuitHints()
{
    static const juce::StringArray s { "STATE VARIABLE, CLEAN UNTIL DRIVEN", "SATURATED FEEDBACK, WARM DRIVE",
                                       "SOFT-CLIPPED RESONANCE, AGGRESSIVE", "4-POLE LADDER, UNLIMITED RESONANCE" };
    return s;
}
inline bool usesCircuit (int t) { return t <= Morph; }
inline bool usesSlope (int t) { return t <= Morph || t == NotchLP; }
inline bool usesRes (int t) { return t != Resample; }
inline bool usesMorph (int t) { return t == Morph || t == Comb || t == NotchLP || t == Vowel; }

inline const juce::StringArray& slopeNames()
{
    static const juce::StringArray s { "6", "12", "24", "48" };
    return s;
}
inline const juce::StringArray& waveNames()
{
    static const juce::StringArray s { "SINE", "TRIANGLE", "SAW", "SQUARE", "RAMP UP", "RAMP DOWN", "WANDER", "S&H" };
    return s;
}
inline const juce::StringArray& lfoModeNames()
{
    static const juce::StringArray s { "HZ", "TIME", "SYNC", "16TH" };
    return s;
}
// Les divisions (LFO en SYNC, S&H de l'enveloppe et du LFO) : en noires (beats)
inline const juce::StringArray& divNames()
{
    static const juce::StringArray s { "8 BARS", "4 BARS", "2 BARS", "1 BAR", "1/2", "1/2 T", "1/4 D", "1/4", "1/4 T", "1/8 D", "1/8",
                                       "1/8 T", "1/16 D", "1/16", "1/16 T", "1/32", "1/64" };
    return s;
}
inline double divBeats (int i)
{
    static const double b[] = { 32, 16, 8, 4, 2, 4.0 / 3, 1.5, 1, 2.0 / 3, 0.75, 0.5, 1.0 / 3, 0.375, 0.25, 1.0 / 6, 0.125, 0.0625 };
    return b[juce::jlimit (0, 16, i)];
}
inline const juce::StringArray& stereoNames()
{
    static const juce::StringArray s { "PHASE", "SPIN" };
    return s;
}
inline const juce::StringArray& quantNames()
{
    static const juce::StringArray s { "OFF", "STEPS", "S&H" };
    return s;
}
inline const juce::StringArray& scTypeNames()
{
    static const juce::StringArray s { "LOW SHELF", "PEAK", "HIGH SHELF", "LOW PASS", "BAND PASS", "HIGH PASS" };
    return s;
}
inline const juce::StringArray& scTypeShort()
{
    static const juce::StringArray s { "LS", "PK", "HS", "LP", "BP", "HP" };
    return s;
}

// --- AUTO PAN (2026-12-08) ---
inline const juce::StringArray& panModeNames()
{
    static const juce::StringArray s { "PANNING", "TREMOLO" };
    return s;
}
inline const juce::StringArray& panWaveNames()
{
    static const juce::StringArray s { "SINE", "TRIANGLE", "SHARK TOOTH", "SAW UP", "SAW DOWN", "SQUARE", "RANDOM", "WANDER", "S&H" };
    return s;
}
inline const juce::StringArray& panWaveShort()
{
    static const juce::StringArray s { "SINE", "TRI", "SHARK", "SAW UP", "SAW DN", "SQUARE", "RANDOM", "WANDER", "S&H" };
    return s;
}
// --- AUTO SHIFT (2026-12-08) ---
inline const juce::StringArray& noteNames()
{
    static const juce::StringArray s { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return s;
}
inline const juce::StringArray& scaleNames()
{
    static const juce::StringArray s { "CHROMATIC", "MAJOR", "MINOR", "DORIAN", "PHRYGIAN", "LYDIAN", "MIXOLYDIAN", "LOCRIAN",
                                       "HARMONIC MINOR", "MELODIC MINOR", "MAJOR PENTA", "MINOR PENTA", "BLUES", "CUSTOM" };
    return s;
}
constexpr int kCustomScale = 13;
// Les notes permises (bit k = k demi-tons au-dessus de la tonique)
inline int scaleMask (int scale)
{
    static const int m[] = { 0xFFF, 0xAB5, 0x5AD, 0x6AD, 0x5AB, 0xAD5, 0x6B5, 0x56B, 0x9AD, 0xAAD, 0x295, 0x4A9, 0x4E9, 0xFFF };
    return m[juce::jlimit (0, 13, scale)];
}
inline const juce::StringArray& rangeNames()
{
    static const juce::StringArray s { "HIGH", "MID", "BASS" };
    return s;
}
inline const juce::StringArray& shLfoWaveNames()
{
    static const juce::StringArray s { "SINE", "TRIANGLE", "TRI 8 STEPS", "TRI 16 STEPS", "SAW UP", "SAW DOWN", "RECTANGLE", "RANDOM", "RANDOM S&H" };
    return s;
}
inline const juce::StringArray& polyNames()
{
    static const juce::StringArray s { "MONO", "POLY" };
    return s;
}
inline const juce::StringArray& voiceNames()
{
    static const juce::StringArray s { "2", "4", "8" };
    return s;
}
inline juce::String midiName (float m)
{
    const int n = juce::roundToInt (m);
    return noteNames()[((n % 12) + 12) % 12] + juce::String (n / 12 - 1);
}

// La modulation, en octaves a 100 %
constexpr float kLfoOct = 4.0f, kEnvOct = 5.0f;

inline juce::NormalisableRange<float> skewRange (float lo, float hi, float centre)
{
    juce::NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (centre);
    return r;
}
inline juce::NormalisableRange<float> freqRange (float lo = 20.0f, float hi = 20000.0f)
{
    // log exact : la moitie de la course = la moyenne geometrique
    return { lo, hi, [] (float a, float b, float v) { return a * std::pow (b / a, v); },
             [] (float a, float b, float x) { return std::log (juce::jlimit (a, b, x) / a) / std::log (b / a); }, nullptr };
}

inline juce::String fmtFreq (float f) { return f >= 1000.0f ? juce::String (f / 1000.0f, f >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz"; }
inline juce::String fmtDb (float d) { return (d > 0.05f ? "+" : "") + juce::String (d, 1) + " dB"; }
inline juce::String fmtMs (float x) { return x >= 1000.0f ? juce::String (x / 1000.0f, 2) + " s" : juce::String (x, x < 10.0f ? 1 : 0) + " ms"; }
inline juce::String fmtPct (float x) { return juce::String (juce::roundToInt (x)) + " %"; }
inline juce::String fmtSigned (float x) { return (x > 0.5f ? "+" : "") + juce::String (juce::roundToInt (x)) + " %"; }

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout L;
    int v = 1;
    auto pf = [&] (const String& pid, const String& name, NormalisableRange<float> r, float def, std::function<String (float)> f)
    {
        L.add (std::make_unique<AudioParameterFloat> (ParameterID { pid, v }, name, r, def,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction ([f] (float x, int) { return f (x); })));
    };
    auto pb = [&] (const String& pid, const String& name, bool def) { L.add (std::make_unique<AudioParameterBool> (ParameterID { pid, v }, name, def)); };
    auto pc = [&] (const String& pid, const String& name, const StringArray& c, int def)
    { L.add (std::make_unique<AudioParameterChoice> (ParameterID { pid, v }, name, c, def)); };
    auto lin = [] (float a, float b) { return NormalisableRange<float> (a, b, 0.0f); };

    // --- le filtre ---
    pc ("type", "Filter Type", typeNames(), LowPass);
    pc ("circuit", "Circuit", circuitNames(), Clean);
    pc ("slope", "Slope", slopeNames(), 2);
    pf ("freq", "Frequency", freqRange(), 10000.0f, fmtFreq);
    pf ("res", "Resonance", lin (0, 100), 0.0f, fmtPct);
    pf ("morph", "Morph", lin (0, 100), 0.0f, fmtPct);
    pf ("dj", "DJ", lin (-100, 100), 0.0f, fmtSigned);
    pf ("drive", "Drive", lin (0, 24), 0.0f, [] (float x) { return String (x, 1) + " dB"; });

    // --- le LFO ---
    pf ("lfoamt", "LFO Amount", lin (-100, 100), 0.0f, fmtSigned);
    pc ("lfomode", "LFO Mode", lfoModeNames(), ModeHz);
    pf ("lforate", "LFO Rate", skewRange (0.01f, 40.0f, 1.0f), 1.0f, [] (float x) { return String (x, x < 1 ? 2 : x < 10 ? 2 : 1) + " Hz"; });
    pf ("lfotime", "LFO Time", skewRange (0.025f, 60.0f, 1.0f), 1.0f, [] (float x) { return fmtMs (x * 1000.0f); });
    pc ("lfosync", "LFO Sync", divNames(), 7);
    pf ("lfo16", "LFO Sixteenths", NormalisableRange<float> (1, 64, 1), 4.0f, [] (float x) { return String (roundToInt (x)) + " / 16"; });
    pc ("lfowave", "LFO Wave", waveNames(), Sine);
    pf ("lfomorph", "LFO Morph", lin (0, 100), 0.0f, fmtPct);
    pc ("lfostereo", "LFO Stereo", stereoNames(), 0);
    pf ("lfophase", "LFO Phase", lin (0, 360), 0.0f, [] (float x) { return String (roundToInt (x)) + " deg"; });
    pf ("lfospin", "LFO Spin", lin (0, 100), 0.0f, fmtPct);
    pf ("lfooffset", "LFO Offset", lin (0, 360), 0.0f, [] (float x) { return String (roundToInt (x)) + " deg"; });
    pc ("lfoquant", "LFO Quantize", quantNames(), 0);
    pf ("lfosteps", "LFO Steps", NormalisableRange<float> (2, 32, 1), 8.0f, [] (float x) { return String (roundToInt (x)); });
    pc ("lfoshdiv", "LFO S&H Rate", divNames(), 13);

    // --- l'enveloppe ---
    pf ("envamt", "Envelope", lin (-100, 100), 0.0f, fmtSigned);
    pf ("envatk", "Env Attack", skewRange (0.1f, 300.0f, 10.0f), 6.0f, fmtMs);
    pf ("envrel", "Env Release", skewRange (1.0f, 3000.0f, 200.0f), 200.0f, fmtMs);
    pb ("envhold", "Env Hold", false);
    pb ("envsh", "Env S&H", false);
    pc ("envshdiv", "Env S&H Rate", divNames(), 13);

    // --- le sidechain ---
    pb ("scext", "Sidechain External", false);
    pf ("scmix", "Sidechain Mix", lin (0, 100), 100.0f, fmtPct);
    pf ("scgain", "Sidechain Gain", lin (-24, 24), 0.0f, fmtDb);
    pb ("sclisten", "Sidechain Listen", false);
    pb ("scfilt", "Sidechain Filter", false);
    pc ("sctype", "Sidechain Filter Type", scTypeNames(), 3);
    pf ("scfreq", "Sidechain Freq", freqRange(), 1000.0f, fmtFreq);
    pf ("scq", "Sidechain Q", skewRange (0.3f, 12.0f, 1.0f), 0.71f, [] (float x) { return String (x, 2); });
    pf ("scfgain", "Sidechain Filter Gain", lin (-15, 15), 0.0f, fmtDb);

    // --- la sortie ---
    pb ("clip", "Clip", false);
    pf ("out", "Output", lin (-24, 12), 0.0f, fmtDb);
    pf ("mix", "Dry/Wet", lin (0, 100), 100.0f, fmtPct);

    // --- 2026-12-08 : les modules (FILTER, AUTO PAN, AUTO SHIFT), toujours en fin de liste ---
    auto ms = [] (float x) { return fmtMs (x); };
    auto deg = [] (float x) { return String (roundToInt (x)) + " deg"; };
    pb ("filon", "Filter On", true);

    pb ("panon", "Auto Pan On", false);
    pc ("panmode", "Auto Pan Mode", panModeNames(), 0);
    pf ("panamt", "Auto Pan Amount", lin (0, 100), 50.0f, fmtPct);
    pc ("panratemode", "Auto Pan Rate Mode", lfoModeNames(), ModeHz);
    pf ("panrate", "Auto Pan Rate", skewRange (0.01f, 40.0f, 1.0f), 2.0f, [] (float x) { return String (x, 2) + " Hz"; });
    pf ("pantime", "Auto Pan Time", skewRange (0.025f, 60.0f, 1.0f), 1.0f, [] (float x) { return fmtMs (x * 1000.0f); });
    pc ("pansync", "Auto Pan Sync", divNames(), 7);
    pf ("pan16", "Auto Pan Sixteenths", NormalisableRange<float> (1, 64, 1), 4.0f, [] (float x) { return String (roundToInt (x)) + " / 16"; });
    pc ("panwave", "Auto Pan Wave", panWaveNames(), 0);
    pc ("panstereo", "Auto Pan Stereo", stereoNames(), 0);
    pf ("panphase", "Auto Pan Phase", lin (0, 360), 180.0f, deg);
    pf ("panspin", "Auto Pan Spin", lin (0, 100), 0.0f, fmtPct);
    pf ("panoffset", "Auto Pan Offset", lin (0, 360), 0.0f, deg);
    pb ("paninv", "Auto Pan Invert", false);
    pf ("panshape", "Auto Pan Shape", lin (-100, 100), 0.0f, fmtSigned);
    pf ("panatk", "Auto Pan Attack", skewRange (0.0f, 1000.0f, 100.0f), 0.0f, ms);
    pf ("pandyn", "Auto Pan Dynamic Rate", lin (-100, 100), 0.0f, fmtSigned);
    pb ("panharm", "Auto Pan Harmonic", false);
    pb ("panvint", "Auto Pan Vintage", false);

    pb ("shon", "Auto Shift On", false);
    pc ("shrange", "Shift Range", rangeNames(), 1);
    pb ("shlive", "Shift Live", false);
    pf ("shin", "Shift Input", lin (-24, 24), 0.0f, fmtDb);
    pf ("shstr", "Shift Strength", lin (0, 100), 100.0f, fmtPct);
    pb ("shsmooth", "Shift Smooth", true);
    pf ("shsmtime", "Shift Retune Time", skewRange (1.0f, 500.0f, 60.0f), 40.0f, ms);
    pc ("shroot", "Shift Root", noteNames(), 0);
    pc ("shscale", "Shift Scale", scaleNames(), 0);
    {
        static const bool cmaj[] = { true, false, true, false, true, true, false, true, false, true, false, true };
        for (int k = 0; k < 12; ++k) pb ("shk" + String (k), "Shift Key " + noteNames()[k], cmaj[k]);
    }
    pf ("shdeg", "Shift Degrees", NormalisableRange<float> (-7, 7, 1), 0.0f, [] (float x) { return (x > 0.5f ? "+" : "") + String (roundToInt (x)); });
    pf ("shsemi", "Shift Semitones", NormalisableRange<float> (-24, 24, 1), 0.0f, [] (float x) { return (x > 0.5f ? "+" : "") + String (roundToInt (x)) + " st"; });
    pf ("shfine", "Shift Fine", lin (-100, 100), 0.0f, [] (float x) { return (x > 0.5f ? "+" : "") + String (roundToInt (x)) + " ct"; });
    pf ("shform", "Shift Formant", lin (-100, 100), 0.0f, fmtSigned);
    pf ("shfol", "Shift Formant Follow", lin (0, 100), 100.0f, fmtPct);
    pf ("vibamt", "Vibrato Amount", lin (0, 200), 0.0f, [] (float x) { return String (roundToInt (x)) + " ct"; });
    pf ("vibrate", "Vibrato Rate", skewRange (1.0f, 12.0f, 5.0f), 5.5f, [] (float x) { return String (x, 1) + " Hz"; });
    pf ("vibfade", "Vibrato Fade In", skewRange (0.0f, 2000.0f, 300.0f), 300.0f, ms);
    pb ("vibnat", "Vibrato Natural", false);
    pc ("shlwave", "Shift LFO Wave", shLfoWaveNames(), 0);
    pb ("shlsync", "Shift LFO Sync", false);
    pf ("shlrate", "Shift LFO Rate", skewRange (0.05f, 20.0f, 2.0f), 2.0f, [] (float x) { return String (x, 2) + " Hz"; });
    pc ("shldiv", "Shift LFO Sync Rate", divNames(), 7);
    pf ("shldelay", "Shift LFO Delay", skewRange (0.0f, 1500.0f, 200.0f), 0.0f, ms);
    pf ("shlatk", "Shift LFO Attack", skewRange (0.0f, 2000.0f, 300.0f), 0.0f, ms);
    pb ("shlreset", "Shift LFO Retrigger", false);
    pf ("shlpitch", "Shift LFO Pitch", lin (-12, 12), 0.0f, [] (float x) { return String (x, 1) + " st"; });
    pf ("shlform", "Shift LFO Formant", lin (-100, 100), 0.0f, fmtSigned);
    pf ("shlvol", "Shift LFO Volume", lin (0, 100), 0.0f, fmtPct);
    pf ("shlpan", "Shift LFO Pan", lin (0, 100), 0.0f, fmtPct);
    pb ("shmidi", "Shift MIDI", false);
    pc ("shpoly", "Shift MIDI Mode", polyNames(), 0);
    pc ("shvoices", "Shift Voices", voiceNames(), 1);
    pf ("shglide", "Shift Glide", skewRange (0.0f, 1000.0f, 100.0f), 0.0f, ms);
    pf ("shmatk", "Shift MIDI Attack", skewRange (0.0f, 1000.0f, 50.0f), 5.0f, ms);
    pf ("shmrel", "Shift MIDI Release", skewRange (1.0f, 2000.0f, 150.0f), 60.0f, ms);
    pb ("shlatch", "Shift MIDI Latch", false);
    pf ("shbend", "Shift Pitch Bend Range", NormalisableRange<float> (0, 48, 1), 2.0f, [] (float x) { return String (roundToInt (x)) + " st"; });
    pf ("shmix", "Shift Dry/Wet", lin (0, 100), 100.0f, fmtPct);
    return L;
}
} // namespace mmfilter
