#pragma once
// MM-FILTER : les deux modules ajoutes le 2026-12-08 (Mika : "dans le FILter je veux un auto pan aussi et un auto Shift").
//
// AUTO PAN : panoramique / tremolo par LFO (9 formes, Hz / temps / notes / doubles-croches, PHASE ou SPIN, OFFSET,
// INVERT, SHAPE), ATTACK (la profondeur repart de zero a chaque attaque), DYN RATE (la vitesse suit le niveau),
// HARMONIC (graves et aigus en opposition), VINTAGE (courbe et grain d'un tremolo a lampes).
//
// AUTO SHIFT : correcteur et decaleur de hauteur. Detection (YIN sur le signal decime a ~12 kHz), resynthese par grains
// synchrones de la periode (TD-PSOLA) : les formants restent en place, ou suivent la hauteur (FOLLOW), ou se decalent
// (FORMANT). Gamme, tonique, touches perso, STRENGTH, RETUNE, DEGREES, SEMI, FINE, vibrato, LFO (hauteur, formants, volume,
// pan), et le mode MIDI (mono avec GLIDE ou poly 2 / 4 / 8 voix, ATTACK, RELEASE, LATCH, PITCH BEND). Latence fixe selon
// RANGE (et LIVE), annoncee a l'hote.
#include <array>
#include <cstdint>
#include <limits>
#include <atomic>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

namespace mmfilter
{
struct Snapshot;

// Un evenement MIDI pour AUTO SHIFT (position dans le bloc)
struct MidiEv
{
    int pos = 0;
    int type = 0; // 0 note off, 1 note on, 2 pitch bend (val -1..1), 3 tout couper
    int note = 0;
    float val = 0;
};

// ---------------------------------------------------------------------------------------------------------------
class AutoPan
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (float* L, float* R, int n, const Snapshot& s);
    bool idle() const { return depthS < 1.0e-4f; }

    static float shape (int wave, float ph, float prev, float next, float jitter);
    static double rateHz (const Snapshot& s);

    // ce que la face lit
    std::atomic<float> mGL { 1 }, mGR { 1 }, mLfoL { 0 }, mLfoR { 0 }, mPhL { 0 }, mPhR { 0 }, mDepth { 0 }, mHz { 1 };
    static constexpr int kHist = 2048; // un point tous les 64 echantillons
    std::array<std::atomic<float>, kHist> histL {}, histR {};
    std::atomic<int64_t> histW { 0 };

private:
    double fs = 48000;
    double ph[2] {};
    float rPrev[2] {}, rNext[2] {}, rSub[2] {};
    int rSubIdx[2] {};
    float gPrev[2] { 1, 1 }, gPrevB[2] { 1, 1 };
    float depthS = 0;
    float envF = 0, envS = 0, atkRamp = 1;
    bool armed = true;
    float lo[2] {};
    int histCount = 0;
    juce::Random rnd { 2012 };
};

// ---------------------------------------------------------------------------------------------------------------
class Shifter
{
public:
    void prepare (double sampleRate);
    void reset();
    int latencyFor (const Snapshot& s) const;
    void process (float* L, float* R, int n, const Snapshot& s, const MidiEv* ev, int nev);

    // ce que la face lit
    std::atomic<float> mIn { -1 }, mOut { -1 }, mCorr { 0 }, mLevel { 0 };
    std::atomic<bool> mVoiced { false };
    std::atomic<int> mLatency { 0 };
    std::atomic<uint64_t> mNotesLo { 0 }, mNotesHi { 0 };
    static constexpr int kHist = 1024; // un point tous les 256 echantillons
    std::array<std::atomic<float>, kHist> histIn {}, histOut {};
    std::atomic<int64_t> histW { 0 };

private:
    struct Mark
    {
        double pos = 0;
        float period = 240, midi = -1, corr = 0;
        bool voiced = false;
    };
    struct Voice
    {
        bool active = false, gate = false, align = true;
        double nextOut = 0;
        int64_t mark = 0;
        float note = 60, noteCur = 60, env = 0, gain = 1;
        int64_t age = 0, onset = 0;
        double vibPh = 0;
        float vibJit = 0, vibJitT = 0, outMidi = -1;
    };
    void detect (int64_t now, const Snapshot& s);
    void makeMarks (int64_t upTo, const Snapshot& s);
    void placeGrain (Voice& v, const Snapshot& s, int64_t q);
    float quantize (float midi, const Snapshot& s) const;
    float lfoValue (int wave, double ph) const;
    void noteOn (int note, const Snapshot& s);
    void noteOff (int note, const Snapshot& s);
    void configure (const Snapshot& s);

    double fs = 48000;
    int mask = 0;
    std::vector<float> inL, inR, accL, accR;
    int64_t now = 0;
    // la detection
    int dec = 4;
    double fd = 12000;
    std::vector<float> dring;
    int dmask = 0;
    int64_t dnow = 0;
    float lp1 = 0, lp2 = 0, decAcc = 0;
    int decCount = 0, hop = 240, hopCount = 0;
    std::vector<float> diff;
    struct Det
    {
        double t = 0;
        float period = 0, midi = -1;
        bool voiced = false;
    };
    std::array<Det, 64> dets {};
    int64_t nDets = 0;
    float med[3] { -1, -1, -1 };
    // les marques d'analyse
    std::array<Mark, 1024> marks {};
    int64_t nMarks = 0;
    double lastMark = 0;
    float lastStep = 240;
    float corr = 0;
    bool wasVoiced = false;
    float lastVoicedMidi = 57;
    int64_t onsetAt = 0;
    // les voix
    std::array<Voice, 8> voices {};
    int held[16] {};
    int nHeld = 0;
    bool latched = false;
    int physHeld = 0;
    float bend = 0;
    int64_t ageCounter = 0;
    // la reglage en cours
    int lat = 0, gcap = 0, ecap = 0, curRange = -1, curLive = -1;
    float fmin = 60, fmax = 800;
    // le LFO
    double lfoPh = 0;
    float lfoPrev = 0, lfoNext = 0, lfoHold = 0;
    int lfoStep = -1;
    float lfoPitch = 0, lfoForm = 0;
    bool midiWas = false;
    int histCount = 0;
    juce::Random rnd { 1982 };
};
} // namespace mmfilter
