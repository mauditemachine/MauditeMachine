#pragma once
// MM-DELAY : le moteur (2026-12-07). Deux lignes de retard (jusqu'a 4 s, 8 s de memoire pour le REVERSE), lecture
// Hermite a 4 points, temps qui glisse comme une bande (TAPE, OLD TAPE, BBD) ou fondu entre deux tetes (DIGITAL, LO-FI).
// Sur le chemin d'ecriture : diffusion (4 passe-tout), filtres de la boucle, couleur du moteur, saturation, pitch
// (granulaire a deux grains). FREEZE : la boucle se referme sur elle-meme (retour 100 %, plus d'entree, plus de
// traitement). Aucun calcul lourd si un bloc n'en a pas besoin (diffusion, pitch, reverse, tetes a l'arret).
#include <array>
#include <atomic>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

#include "Params.h"

namespace mmdelay
{
struct Snapshot
{
    bool sync = true, link = true;
    float timel = 375, timer = 375, offset = 0;
    int divl = 7, divr = 7, mode = 0;
    bool head[3] { true, false, true };
    int engine = 1;
    float fb = 45, drive = 2, wow = 15, flutter = 10, diffuse = 0, pitch = 0;
    bool reverse = false, freeze = false;
    float lowcut = 80, highcut = 9000, duck = 0, duckrel = 250, modrate = 0.6f, moddepth = 0;
    float in = 0, mix = 35, width = 100, out = 0;
    bool wetonly = false;
    double bpm = 120;
};

// Ce que la face lit (ecrit par le fil audio)
struct Meters
{
    std::atomic<float> cpu { 0 };
    std::atomic<float> delayMs[2] { { 375 }, { 375 } }; // le temps reel de chaque cote (glisse avec la bande)
    std::atomic<float> freeze { 0 };                    // 0..1 (fondu)
    std::atomic<float> duckGr { 0 };                    // 0..1 : la part du wet retiree par le ducking
    std::atomic<float> inPeak { 0 }, wetPeak { 0 };
    std::atomic<float> wowNow { 0 }, flutNow { 0 }, chorNow { 0 }; // les modulations du moment (-1..1), pour la face
    // le dernier transitoire de l'entree : son numero, son niveau, le compteur d'echantillons ou il est arrive
    std::atomic<int> onsetCount { 0 };
    std::atomic<float> onsetLevel { 0 };
    std::atomic<int64_t> onsetAt { 0 };
    // l'enveloppe du wet (L, R), une valeur par kEnvStep echantillons, en anneau ; envWritten = nombre de valeurs ecrites
    static constexpr int kEnvStep = 128, kEnvSize = 8192;
    std::array<std::atomic<float>, kEnvSize> envL {}, envR {}, envIn {};
    std::atomic<int64_t> envWritten { 0 };
    std::atomic<double> sampleRate { 48000 };
};

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const Snapshot& s);

    Meters meters;
    // les temps cibles calcules depuis le snapshot (aussi utiles a la face)
    static void targetTimes (const Snapshot& s, float& msL, float& msR);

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
        // rend (lp, hp)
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
    struct OnePole
    {
        float a = 0, z = 0;
        void set (float fc, float fs) { a = std::exp (-juce::MathConstants<float>::twoPi * fc / fs); }
        inline float lp (float x) { z = x + a * (z - x); return z; }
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
    };
    struct Chan
    {
        std::vector<float> buf;
        float dCur = 0, dA = 0, dB = 0, xf = 1; // glisse (dCur) ; fondu numerique de dA vers dB (xf 0..1)
        Svf lo, hi, bbdIn, bbdOut;
        OnePole tapeLp;
        std::array<Allpass, 4> ap;
        std::vector<float> pbuf; // le pitch
        int ppos = 0;
        float pph = 0;
        float held = 0;
        int holdCnt = 0;
        float revPh = 0;
        float y = 0; // la derniere sortie de la ligne (pour le croisement)
        float dropout = 1, dropTarget = 1;
    };

    inline float readAt (const Chan& c, float delaySamples) const;
    inline float shiftPitch (Chan& c, float x, float ratio);
    float drift (int k);

    std::array<Chan, 2> ch;
    double fs = 48000;
    int size = 1, mask = 0, w = 0;
    int pSize = 1, pMask = 0, pWin = 1;
    int64_t sampleCounter = 0;
    double wowPh = 0, flutPh = 0, flut2Ph = 0, chorPh = 0;
    float driftV[2] { 0, 0 }, driftT[2] { 0, 0 };
    int driftCnt = 0;
    float duckEnv = 0, fastEnv = 0, slowEnv = 0;
    int sinceOnset = 1 << 30;
    float envAcc[3] { 0, 0, 0 };
    int envCnt = 0;
    float fz = 0;            // le FREEZE, fondu
    float wetG = 0, dryG = 1, inG = 1, outG = 1, fbG = 0.45f;
    juce::Random rnd { 1982 };
    bool primed = false, snapGains = true;
};
} // namespace mmdelay
