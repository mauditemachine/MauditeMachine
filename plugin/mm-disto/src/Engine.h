#pragma once
// MM-DISTO : le moteur (2026-12-07). Chaine, au rythme sur-echantillonne (le sec aussi, donc sec et mouille restent
// alignes au mix) : entree -> coupe-bas (+ THUMP) -> TONE -> 1, 2 ou 3 bandes (Linkwitz-Riley 24 dB/oct) -> par bande :
// dynamique, retour, DRIVE (+ PUNISH), circuit, anti-continu, ton, gain auto, niveau, mix -> somme -> coupe-haut
// (6 ou 30 dB/oct) -> MIX global -> sortie.
//
// Economie de calcul : la modulation et tous les coefficients au rythme de controle (32 echantillons), les bandes
// absentes ne coutent rien, le sur-echantillonnage se regle (1x a 8x), et apres une seconde de silence complet a
// l'entree le moteur ne calcule plus rien.
#include <array>
#include <atomic>
#include <memory>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include "Params.h"
#include "Shapers.h"

namespace mmdisto
{
// Un biquad (forme directe transposee II), un etat par canal
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1[2] {}, z2[2] {};
    inline float process (float x, int ch)
    {
        const float y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
    void setLP (double f, double q, double fs);
    void setHP (double f, double q, double fs);
    void setBP (double f, double q, double fs);
    void setAP (double f, double q, double fs);
    void setPeak (double f, double q, double gainDb, double fs);
};

// Tout ce que le moteur lit des reglages pour un bloc
struct Snapshot
{
    float in = 0, lowcut = 20, tone = 0, highcut = 22000, mix = 100, out = 0, xo1 = 180, xo2 = 2500, bal = 0;
    bool thump = false, punish = false, steep = false, autoGain = true, midSide = false;
    int quality = 1, bands = 1;
    struct Band
    {
        int style = 0;
        float drive = 3, dyn = 0, fb = 0, fbf = 440, tone = 0, level = 0, mix = 100;
        bool on = true, solo = false, mute = false;
    } band[kBands];
    struct Lfo
    {
        float rate = 1;
        bool sync = true;
        int div = 2, shape = 0;
    } lfo[2];
    float eatk = 5, erel = 150, esens = 0;
    struct Slot
    {
        int src = 0, dst = 0;
        float amt = 0;
    } slot[kSlots];
    // l'hote
    bool playing = false;
    double ppq = 0, bpm = 120;
    bool hasPpq = false;
};

// Les mesures pour la face (ecrites par le fil audio, lues par la face)
struct Meters
{
    std::atomic<float> inRms { 0 }, driveRms { 0 }, outRms { 0 }, outPeak { 0 };
    std::array<std::atomic<float>, kBands> bandHeat {}; // ce qui entre dans chaque circuit (RMS, apres DRIVE)
    std::array<std::atomic<float>, kBands> bandGr {};   // la dynamique (dB, < 0 = reduit)
    std::array<std::atomic<float>, TNumTargets> mod {}; // la modulation de chaque cible (en part de la course, -1..1)
    std::array<std::atomic<float>, 3> src {};           // LFO 1, LFO 2, ENV
    std::atomic<float> cpu { 0 };                       // part du temps du bloc (0..1)
};

class Engine
{
public:
    Engine();
    ~Engine();
    void prepare (double sampleRate, int maxBlock);
    void reset();
    // Le bloc, en place (1 ou 2 canaux)
    void process (juce::AudioBuffer<float>& buffer, const Snapshot& s);
    int latency() const { return latencySamples; }
    int factor() const { return osFactor; }

    Meters meters;
    // Le spectre de la sortie (mono), pour la face : FIFO sans verrou
    static constexpr int kFifo = 8192;
    juce::AbstractFifo fifo { kFifo };
    std::array<float, kFifo> fifoData {};
    // et celui de l'entree (le sec), pour comparer
    juce::AbstractFifo fifoIn { kFifo };
    std::array<float, kFifo> fifoInData {};

    // Le gain auto d'un style (table calibree une fois : sortie / entree, en lineaire) a driveDb
    static float styleGain (int style, float driveDb);

private:
    void setQuality (int q);
    void processChunk (float* L, float* R, int n, const Snapshot& s);
    void controlTick (const Snapshot& s, int baseSamples);
    void updateFilters (const Snapshot& s);

    double fs = 48000, fsOs = 96000;
    int maxBlock = 512;
    int quality = -1, osFactor = 1, latencySamples = 0;
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 4> oversamplers;
    juce::AudioBuffer<float> work;

    // Le rythme de controle
    static constexpr int kCtl = 32;

    // Les filtres de la chaine
    Biquad lowcutF, thumpF, highA, highB, highC;
    bool thumpOn = false, highOn = false, highSteep = false;
    float highPole = 1, toneA = 0, toneLo = 1, toneHi = 1;
    OnePole toneLp[2], highLp[2];
    Biquad xLP1a, xLP1b, xHP1a, xHP1b, xLP2a, xLP2b, xHP2a, xHP2b, xAP2;
    float lastXo1 = -1, lastXo2 = -1, lastLow = -1, lastHigh = -1, lastFbf[kBands] { -1, -1, -1 };
    bool lastThump = false, lastSteep = false;

    struct BandState
    {
        Shaper sh[2];
        ShaperCoefs coefs;
        Biquad fbBp;
        float fbMem[2] {};
        float dc1[2] {}, dcY[2] {};
        OnePole toneLp[2];
        float env = 0, fbGate = 0;
        float gr = 1, grTarget = 1;
        float drive[2] { 1, 1 }, driveTarget[2] { 1, 1 }, comp[2] { 1, 1 }, compTarget[2] { 1, 1 };
        float toneLo = 1, toneHi = 1, toneA = 0, fbAmt = 0, level = 1, mix = 1, levelTarget = 1, mixTarget = 1;
        float sumIn = 0;
        float heat = 0;
        int style = 0;
        bool active = false, on = true;
    } band[kBands];

    float dcR = 0.999f;
    float envAtk = 0.1f, envRel = 0.01f;
    float outGain = 1, outGainTarget = 1, mixAmt = 1, mixTarget = 1, inGain = 1;

    // Modulation
    double lfoPhase[2] { 0, 0 };
    float lfoVal[2] { 0, 0 }, lfoRnd[2][2] { { 0, 0 }, { 0, 0 } }, envFollow = 0, envVal = 0;
    juce::Random rnd { 1982 };
    std::array<float, TNumTargets> mod {};

    // Mesures
    float msIn = 0, msDrive = 0, msOut = 0;
    float peakOut = 0;
    int silent = 0;
    bool asleep = false;
};
} // namespace mmdisto
