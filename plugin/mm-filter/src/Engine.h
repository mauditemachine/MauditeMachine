#pragma once
// MM-FILTER : le moteur (2026-12-07). Un autofiltre : dix types de filtre, quatre circuits, un LFO stereo, un suiveur
// d'enveloppe (interne ou sidechain externe), CLIP, OUTPUT, DRY/WET.
//
// CPU : la modulation (LFO, enveloppe, lissage des reglages, coefficients) est calculee tous les kSub echantillons ; par
// echantillon il ne reste que les etages du filtre (SVF a zero retard ou echelle a 4 poles) et le suiveur. Rien n'est
// calcule pour ce qui est coupe (sidechain, filtre du sidechain, CLIP, DRIVE a 0).
#include <array>
#include <atomic>
#include <complex>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

#include "Modules.h"
#include "Params.h"

namespace mmfilter
{
// La liste des reglages (le meme ordre partout : Snapshot, processeur)
#define MMF_PARAMS(X)                                                                                                                                                        \
    X (type) X (circuit) X (slope) X (freq) X (res) X (morph) X (dj) X (drive) X (lfoamt) X (lfomode) X (lforate) X (lfotime) X (lfosync) X (lfo16) X (lfowave)            \
        X (lfomorph) X (lfostereo) X (lfophase) X (lfospin) X (lfooffset) X (lfoquant) X (lfosteps) X (lfoshdiv) X (envamt) X (envatk) X (envrel) X (envhold) X (envsh)     \
            X (envshdiv) X (scext) X (scmix) X (scgain) X (sclisten) X (scfilt) X (sctype) X (scfreq) X (scq) X (scfgain) X (clip) X (out) X (mix)            \
                X (filon) X (panon) X (panmode) X (panamt) X (panratemode) X (panrate) X (pantime) X (pansync) X (pan16) X (panwave) X (panstereo) X (panphase)   \
                    X (panspin) X (panoffset) X (paninv) X (panshape) X (panatk) X (pandyn) X (panharm) X (panvint) X (shon) X (shrange) X (shlive) X (shin)    \
                        X (shstr) X (shsmooth) X (shsmtime) X (shroot) X (shscale) X (shk0) X (shk1) X (shk2) X (shk3) X (shk4) X (shk5) X (shk6) X (shk7)    \
                            X (shk8) X (shk9) X (shk10) X (shk11) X (shdeg) X (shsemi) X (shfine) X (shform) X (shfol) X (vibamt) X (vibrate) X (vibfade)     \
                                X (vibnat) X (shlwave) X (shlsync) X (shlrate) X (shldiv) X (shldelay) X (shlatk) X (shlreset) X (shlpitch) X (shlform)       \
                                    X (shlvol) X (shlpan) X (shmidi) X (shpoly) X (shvoices) X (shglide) X (shmatk) X (shmrel) X (shlatch) X (shbend) X (shmix)

struct Snapshot
{
#define MMF_FIELD(n) float n = 0;
    MMF_PARAMS (MMF_FIELD)
#undef MMF_FIELD
    double bpm = 120, ppq = 0;
    bool playing = false;

    int itype() const { return juce::jlimit (0, kNumTypes - 1, (int) type); }
    int icircuit() const { return juce::jlimit (0, 3, (int) circuit); }
    int islope() const { return juce::jlimit (0, 3, (int) slope); }
};

// Ce que la face lit (ecrit par le fil audio)
struct Meters
{
    std::atomic<float> cpu { 0 };
    std::atomic<float> cutL { 1000 }, cutR { 1000 }; // la frequence modulee (Hz) ; en DJ : la position modulee (-1..1)
    std::atomic<float> lfoL { 0 }, lfoR { 0 };       // -1..1
    std::atomic<float> phL { 0 }, phR { 0 };         // 0..1
    std::atomic<float> env { 0 };                    // 0..1
    std::atomic<float> det { 0 };                    // le niveau du detecteur (0..1, en dB sur 48 dB)
    std::atomic<float> clip { 0 };                   // 1 au moment ou CLIP travaille, puis decroit
    std::atomic<bool> scPresent { false };           // l'hote donne un sidechain
    // la sortie (mono), pour le spectre
    static constexpr int kRing = 8192;
    std::array<std::atomic<float>, kRing> ring {};
    std::atomic<int64_t> written { 0 };
    std::atomic<double> sampleRate { 48000 };
};

class Engine
{
public:
    static constexpr int kSub = 16;

    void prepare (double sampleRate, int maxBlock);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const juce::AudioBuffer<float>* sidechain, const Snapshot& s, const MidiEv* ev = nullptr, int nev = 0);
    // la latence a annoncer a l'hote (AUTO SHIFT)
    int latencySamples (const Snapshot& s) const { return s.shon > 0.5f ? shift.latencyFor (s) : 0; }

    Meters meters;
    AutoPan pan;
    Shifter shift;

    // --- ce que la face calcule avec les memes formules que le moteur ---
    // la reponse du filtre (gain complexe) a la frequence f, pour une frequence de coupure fc (ou une position DJ)
    static std::complex<float> response (const Snapshot& s, float fc, float djPos, float f);
    // la forme du LFO a la phase ph (0..1) ; prev / next : les valeurs aleatoires (WANDER, S&H)
    static float lfoShape (int wave, float morph01, float ph, float prev, float next);
    // la frequence du LFO (Hz)
    static double lfoHz (const Snapshot& s);
    // la resonance : le Q d'un etage SVF (ou le k de l'echelle) selon le circuit
    static float stageQ (int circuit, float res01);
    static float ladderK (float res01) { return 4.1f * std::pow (juce::jlimit (0.0f, 1.0f, res01), 0.8f); }
    static void vowelFormants (float morph01, float shift, float f[3], float g[3]);
    static float djFreq (float pos, bool& highPass);
    static float shiftOf (float freq) { return std::pow (2.0f, std::log2 (juce::jlimit (20.0f, 20000.0f, freq) / 1000.0f) * 0.5f); }

private:
    struct SvfC
    {
        float g = 0, k = 1.414f, a1 = 0, a2 = 0, a3 = 0;
        void set (float fc, float fs, float q)
        {
            g = std::tan (juce::MathConstants<float>::pi * juce::jlimit (5.0f, fs * 0.47f, fc) / fs);
            k = 1.0f / q;
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }
    };
    struct Svf
    {
        float ic1 = 0, ic2 = 0;
        void clear() { ic1 = ic2 = 0; }
    };
    struct LadderState
    {
        float s[4] {};
        void clear() { s[0] = s[1] = s[2] = s[3] = 0; }
    };
    struct Chan
    {
        Svf st[4], dj[2][2], vw[3], nt;
        float one = 0;   // un pole (6 dB)
        LadderState lad;
        std::vector<float> comb;
        int cw = 0;
        float combLp = 0;
        float holdV = 0, holdPh = 0; // RESAMPLE
        // LFO
        double ph = 0;
        float rPrev = 0, rNext = 0, shOut = 0;
        float lfo = 0;
        float cut = 1000, djPos = 0; // modules
        SvfC c[4], cdj[2][2], cvw[3], cnt;
        float ladG = 0, ladK = 0, combD = 100, combFb = 0, rsInc = 0.5f;
        float vwGain[3] {};
        void clear();
    };

    inline float tickChain (Chan& c, float x, int type, int circuit, int slope, float morph);
    inline float tickStageSvf (Svf& st, const SvfC& co, float x, int mode, float morph, int circuit);
    inline float tickLadder (Chan& c, float x, int mode, float morph, int slope);
    void configureChan (Chan& c, const Snapshot& s, float fc, float djPos);
    float nextRandom() { return rnd.nextFloat() * 2.0f - 1.0f; }

    void processChunk (float* L, float* R, int n, int nc, const float* scL, const float* scR, const Snapshot& s, const MidiEv* ev, int nev);

    std::array<Chan, 2> ch;
    int maxBlock = 512;
    std::vector<float> dryL, dryR;
    int dryMask = 0;
    int64_t dryW = 0;
    bool shWasOn = false;
    float sFil = 1;
    double fs = 48000;
    int combSize = 1, combMask = 0;
    int curType = -1, curCircuit = -1, curSlope = -1;
    float fade = 1, fadeDir = 0;
    // reglages lisses (tous les kSub echantillons)
    float sFreq = 1000, sRes = 0, sMorph = 0, sDj = 0, sDrive = 1, sOut = 1, sMix = 1, sDriveDb = 0;
    bool primed = false;
    // suiveur
    float envF = 0, envTarget = 0, envOut = 0, envShown = 0;
    bool attacking = false;
    double envShCount = 0, lfoShCount = 0;
    // filtre du sidechain (biquad)
    float sb0 = 1, sb1 = 0, sb2 = 0, sa1 = 0, sa2 = 0, sz1 = 0, sz2 = 0;
    float scSig[4] { -1, -1, -1, -1 };
    float clipLed = 0;
    int64_t sampleCounter = 0;
    juce::Random rnd { 1982 };
};
} // namespace mmfilter
