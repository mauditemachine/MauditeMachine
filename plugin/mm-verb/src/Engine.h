#pragma once
// MM-VERB : le moteur (2026-12-07). Une reverbe a reseau de retards (8 lignes, matrice de Hadamard, chaque ligne avec
// son passe-tout et sa lecture modulee), precedee d'un pre-delay, de reflexions precoces (16 echos lus dans le pre-delay)
// et d'une diffusion d'entree (4 passe-tout par cote). La decroissance est reglee par bande dans chaque ligne : sous
// CROSSOVER (DECAY x BASS MULT), au milieu (DECAY), au-dessus de HIGH DAMP (plus vite). FREEZE ferme la boucle.
//
// CPU : pas de FFT, pas de convolution, pas de sinus par echantillon (oscillateurs en rotation), lectures lineaires,
// rien de calcule pour ce qui est a l'arret (SHIMMER, filtres du wet, gate, ducking) ; les coefficients ne sont refaits
// que quand un reglage bouge.
#include <array>
#include <atomic>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include "Params.h"

namespace mmverb
{
struct Snapshot
{
    int space = 3, era = 0;
    float decay = 2.8f, size = 60;
    bool presync = false;
    float predelay = 20;
    int prediv = 3;
    float early = 50, diffusion = 80, bloom = 0;
    float bassmult = 1.2f, xover = 300, damp = 7000;
    float lowcut = 40, highcut = 16000, moddepth = 25, modrate = 0.7f, shimmer = 0;
    int shimpitch = 0;
    bool freeze = false;
    float duck = 0, duckrel = 300, gate = 0;
    float in = 0, mix = 30, width = 100, out = 0;
    bool wetonly = false;
    float drive = 0;
    int drivetype = 0;
    bool decaysync = false;
    int decaydiv = 2;
    float eqfreq = 1000, eqgain = 0, eqtilt = 0, blackhole = 0;
    bool duckext = false;
    double bpm = 120;
};

// Ce que la face lit (ecrit par le fil audio)
struct Meters
{
    std::atomic<float> cpu { 0 };
    std::atomic<float> preMs { 20 };   // le pre-delay reel
    std::atomic<float> freeze { 0 };   // 0..1 (fondu)
    std::atomic<float> duckGr { 0 };   // 0..1 : la part du wet retiree par le ducking
    std::atomic<float> gateG { 1 };    // 0..1 : le gate (1 = ouvert)
    std::atomic<float> inPeak { 0 }, wetPeak { 0 };
    std::atomic<int> onsetCount { 0 };
    std::atomic<float> onsetLevel { 0 };
    std::atomic<int64_t> onsetAt { 0 };
    // l'enveloppe du wet (L, R) et de l'entree, une valeur par kEnvStep echantillons, en anneau
    static constexpr int kEnvStep = 128, kEnvSize = 16384;
    std::array<std::atomic<float>, kEnvSize> envL {}, envR {}, envIn {};
    std::atomic<int64_t> envWritten { 0 };
    std::atomic<double> sampleRate { 48000 };
};

// Un echo precoce : son temps (ms, a SIZE 100 %), son gain, son cote
struct EarlyTap
{
    float ms, gain;
    int side;
};

class Engine
{
public:
    static constexpr int N = 8;
    static constexpr int kSpInAp = 18, kSpLoopAp = 10, kRevTaps = 64;

    void prepare (double sampleRate, int maxBlock);
    void reset();
    // la reponse impulsionnelle (IR) : chargee hors du fil audio, prise sans coupure par le fil audio
    void loadIr (juce::AudioBuffer<float>&& ir, double irRate);
    std::atomic<bool> irLoaded { false };
    // sc : l'entree sidechain (peut etre nulle) ; DUCK l'ecoute quand duckext est allume
    void process (juce::AudioBuffer<float>& buffer, const Snapshot& s, const juce::AudioBuffer<float>* sc = nullptr);

    Meters meters;

    // --- ce que la face calcule avec les memes formules que le moteur ---
    static float preDelayMs (const Snapshot& s);
    // les longueurs des lignes (ms) pour un espace et une taille
    static std::array<float, N> lineMs (int space, float size01);
    // le temps de decroissance (RT60, s) a la frequence f (Hz)
    static float decayAt (const Snapshot& s, float f, double fs = 48000.0);
    // DECAY cale sur le tempo (s) : la valeur a donner a Snapshot::decay
    static float syncedDecay (int div, double bpm);
    // le ressort : la longueur de sa boucle (ms) pour une taille
    static float springMs (float size01);
    // les reflexions precoces d'un espace (temps reels en ms pour cette taille, gains avant EARLY)
    static void earlyTaps (int space, float size01, std::vector<EarlyTap>& out);

private:
    struct Svf
    {
        float g = 0, k = 1.414f, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
        void set (float fc, float fs, float q = 0.7071f)
        {
            g = std::tan (juce::MathConstants<float>::pi * juce::jlimit (5.0f, fs * 0.49f, fc) / fs);
            k = 1.0f / q;
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }
        inline void tick (float x, float& lp, float& hp)
        {
            const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2 * v1 - ic1;
            ic2 = 2 * v2 - ic2;
            lp = v2;
            hp = x - k * v1 - v2;
        }
        void clear() { ic1 = ic2 = 0; }
    };
    struct Allpass
    {
        std::vector<float> b;
        int len = 1, pos = 0;
        inline float tick (float x, float g)
        {
            const float d = b[(size_t) pos];
            const float v = x + g * d;
            b[(size_t) pos] = v;
            if (++pos >= len) pos = 0;
            return d - g * v;
        }
        void clear() { std::fill (b.begin(), b.end(), 0.0f); pos = 0; }
    };
    struct Line
    {
        std::vector<float> buf;
        float len = 1000, lenT = 1000; // la longueur (echantillons), glisse vers lenT
        Allpass ap;
        float lpX = 0, lpD = 0;        // les filtres de la boucle (crossover, damping)
        float gLow = 0.9f, gMid = 0.9f, hiKeep = 0.5f;
        float c = 1, s = 0, cr = 1, sr = 0; // l'oscillateur (rotation)
    };

    // Un passe-tout etire (z^-M) : la dispersion du ressort (les "chirps")
    struct StretchAp
    {
        std::array<float, 64> b {};
        int m = 6, pos = 0;
        inline float tick (float x, float a)
        {
            const float d = b[(size_t) pos];
            const float v = x - a * d;
            b[(size_t) pos] = v;
            if (++pos >= m) pos = 0;
            return a * v + d;
        }
        void clear() { b.fill (0.0f); pos = 0; }
    };
    struct Spring
    {
        std::vector<float> buf;
        float len = 1000, lenT = 1000;
        std::array<StretchAp, kSpInAp> inAp;
        std::array<StretchAp, kSpLoopAp> loopAp;
        float lpX = 0, lpD = 0, lpS = 0, dc = 0, dcX = 0;
        float gLow = 0.9f, gMid = 0.9f, hiKeep = 0.5f;
        float c = 1, s = 0, cr = 1, sr = 0;
    };
    inline float saturate (float x) const;

    void configure (const Snapshot& s);
    void clearModes();
    inline float shiftPitch (float x, float ratio);

    std::array<Line, N> line;
    std::array<float, N> lineDc {};
    Spring spring[2];
    int spSize = 1, spMask = 0, spW = 0;
    float springA = 0.6f, springLpA = 0;
    std::vector<float> rev[2];
    int rSize = 1, rMask = 0, rW = 0;
    std::array<int, kRevTaps> revIdx[2];
    std::array<float, kRevTaps> revGain[2];
    std::array<Allpass, 3> revAp[2];
    float curRevLen = -1;
    float drvPre = 1, drvPost = 1, drvBias = 0, drvBias0 = 0, dcA = 0;
    bool useDrive = false;
    int curDriveType = -1;
    float curDrive = -1;
    // l'EQ de la queue : une cloche (biquad) et un tilt (un pole a 800 Hz)
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        inline float tick (float x)
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };
    Biquad bell[2];
    float tiltLp[2] { 0, 0 }, tiltA = 0, tiltLo = 1, tiltHi = 1;
    float curEqF = -1, curEqG = -99, curTilt = -99;
    float bhGain = 1, bhK = 1;
    juce::dsp::Convolution conv;
    juce::AudioBuffer<float> irBlock;
    int maxBlockSize = 512;
    int lSize = 1, lMask = 0, w = 0;
    std::vector<float> pre[2];
    int pSize = 1, pMask = 0, pw = 0;
    std::array<Allpass, 4> inAp[2];
    std::array<Allpass, 2> bloomAp[2];
    std::vector<int> erIdx[2];
    std::vector<float> erGain[2];
    std::vector<float> shBuf;
    int shPos = 0, shWin = 1, shMask = 0;
    float shPh = 0;
    Svf shHp, wetLo[2], wetHi[2], eraIn[2], eraOut[2];
    double fs = 48000;
    int64_t sampleCounter = 0;

    // l'etat des reglages appliques (refaits quand ils bougent)
    int curSpace = -1, curEra = -1;
    float curSize = -1, curDecay = -1, curBass = -1, curXover = -1, curDamp = -1, curDiff = -1, curRate = -1, curDepth = -1;
    float curLowcut = -1, curHighcut = -1;
    int pendingSpace = -1;
    float spaceFade = 1;                 // fondu du wet pendant un changement d'espace
    float xoverA = 0, dampA = 0;         // coefficients des filtres a un pole de la boucle
    float apG = 0.5f, inApG = 0.6f, modDepth = 0;
    float preCur = 0;
    float duckEnv = 0, fastEnv = 0, slowEnv = 0, gateG = 1;
    int sinceOnset = 1 << 30, sinceLoud = 1 << 30;
    float envAcc[3] { 0, 0, 0 };
    int envCnt = 0;
    float fz = 0, wetG = 0, dryG = 1, inG = 1, outG = 1, shimG = 0;
    juce::Random rnd { 1982 };
    bool snapGains = true, primed = false;
};
} // namespace mmverb
