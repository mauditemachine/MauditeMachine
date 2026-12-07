#pragma once
// MM-COMP : le moteur (2026-12-07). Un compresseur a l'echantillon, sans sur-echantillonnage ni bloc d'analyse : zero
// echantillon de latence tant que LOOKAHEAD est a OFF (la latence annoncee a l'hote = le LOOKAHEAD, rien d'autre).
//
// Chaine : INPUT -> (M/S) -> detecteur (interne ou sidechain externe, HP / LP / FOCUS, crete <-> RMS, lien stereo)
// -> calcul du gain en dB (seuil, ratio, knee, RANGE, loi du caractere) -> balistique (attaque, HOLD, relachement,
// relachement auto, cellule optique, double detecteur) -> gain applique au signal retarde du LOOKAHEAD -> COLOR (la
// saturation du caractere, a harmoniques bornees) -> MAKEUP (ou AUTO GAIN) -> MIX parallele -> OUTPUT -> CLIP.
//
// Economie : tous les coefficients au rythme de controle (64 echantillons), log2 / exp2 rapides, filtres du detecteur
// sautes quand ils sont a OFF. Charge mesuree au banc : ~1 % d un coeur en stereo a 48 kHz.
#include <array>
#include <atomic>

#include <juce_audio_basics/juce_audio_basics.h>

#include "Params.h"

namespace mmcomp
{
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
    void setPeak (double f, double q, double gainDb, double fs);
    // la reponse en dB a la frequence f (pour l'ecran du detecteur)
    float magDb (double f, double fs) const;
};

// Tout ce que le moteur lit des reglages pour un bloc
struct Snapshot
{
    float in = 0, thresh = -18, ratio = 4, attack = 10, release = 150, knee = 6, range = 60, hold = 0, makeup = 0, mix = 100, out = 0, color = 25;
    bool autoRel = false, autoGain = true, clip = false;
    int character = 0;
    float detect = 0, link = 100, schpf = 20, sclpf = 20000, focusf = 3000, focusg = 0, look = 0;
    int chmode = 0;
    bool extSc = false, listen = false;
};

// Un point de l'historique (l'ecran) : un toutes les 64 echantillons
struct HistPoint
{
    float inDb, outDb, grDb;
};

// Les mesures pour la face (ecrites par le fil audio, lues par la face)
struct Meters
{
    std::atomic<float> inRms { 0 }, outRms { 0 }, outPeak { 0 }, inPeak { 0 };
    std::atomic<float> gr { 0 };       // la reduction de gain (dB, >= 0), le max du dernier bloc
    std::atomic<float> detDb { -100 }; // le niveau vu par le detecteur (dB), pour le point de la courbe
    std::atomic<float> cpu { 0 };      // part du temps du bloc (0..1)
    std::atomic<bool> scPresent { false };
};

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    // Le bloc, en place (1 ou 2 canaux) ; sc = la sidechain externe (nullptr si absente)
    void process (juce::AudioBuffer<float>& buffer, const juce::AudioBuffer<float>* sc, const Snapshot& s);
    int latency() const { return latencySamples; }
    static int lookSamples (float ms, double fs) { return juce::jlimit (0, kMaxLook - 1, (int) std::lround (ms * 0.001 * fs)); }

    // La courbe statique (dB in -> dB out, sans makeup) : la meme loi que le moteur, pour la face
    static float staticGainDb (float inDb, const Snapshot& s);
    // Le gain du MAKEUP automatique (dB)
    static float autoMakeupDb (const Snapshot& s);

    Meters meters;
    static constexpr int kHist = 4096;
    juce::AbstractFifo hist { kHist };
    std::array<HistPoint, kHist> histData {};

    // le detecteur (pour l'ecran SIDECHAIN) : HP, LP, FOCUS reglees au dernier bloc
    double sampleRate() const { return fs; }

private:
    void control (const Snapshot& s);

    double fs = 48000;
    int maxBlock = 512;
    static constexpr int kCtl = 64;
    static constexpr int kMaxLook = 4096;
    int latencySamples = 0;

    // detecteur
    Biquad hpf, lpf, focus;
    bool hpfOn = false, lpfOn = false, focusOn = false;
    float lastHpf = -1, lastLpf = -1, lastFf = -1, lastFg = -99;
    float rmsState[2] {}, rmsCoef = 0.99f;

    // balistique (en dB de reduction, >= 0), par canal de detection
    struct Env
    {
        float fast = 0, slow = 0, opto = 0, optoMem = 0, mem = 0;
        int holdLeft = 0;
        float prevGain = 1; // le dernier gain applique (detecteur a contre-reaction)
    } env[2];
    float cAtk = 0, cRel = 0, cRelFast = 0, cAtkSlow = 0, cRelSlow = 0, cOptoRel = 0, cMem = 0;
    int holdSamples = 0;

    // le retard du LOOKAHEAD (le signal, le sec pour le mix)
    std::array<std::array<float, kMaxLook>, 2> look {};
    int lookPos = 0;

    // la couleur
    float dcX[2] {}, dcY[2] {}, dcR = 0.999f;

    // les gains lisses (rampes par bloc)
    float gIn = 1, gOut = 1, gMakeup = 1, gMix = 1;
};
} // namespace mmcomp
