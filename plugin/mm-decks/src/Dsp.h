#pragma once
// MM-DECKS : la voie de la table (gain, EQ 3 bandes a coupure totale, filtre bipolaire, crete-metre) et les 7 effets
// de la table (OVERDRIVE, CRUSH, CHORUS, FLANGER, TRANS, DUB ECHO, REVERB). Sans JUCE sauf la reverbe (juce::Reverb).
#include <algorithm>
#include <cmath>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

namespace mmdecks
{
constexpr float kPiF = 3.14159265358979f;

inline float dbToGain (float db) { return db <= -79.0f ? 0.0f : std::pow (10.0f, db / 20.0f); }

// Biquad (RBJ), forme transposee II, stereo
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1[2] = {}, z2[2] = {};

    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
    void setLowShelf (double sr, double f, double db) { shelf (sr, f, db, true); }
    void setHighShelf (double sr, double f, double db) { shelf (sr, f, db, false); }
    void setPeak (double sr, double f, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = 2 * 3.141592653589793 * f / sr, al = std::sin (w) / (2 * q);
        const double a0 = 1 + al / A;
        set ((1 + al * A) / a0, (-2 * std::cos (w)) / a0, (1 - al * A) / a0, (-2 * std::cos (w)) / a0, (1 - al / A) / a0);
    }
    void setLowPass (double sr, double f, double q)
    {
        const double w = 2 * 3.141592653589793 * f / sr, al = std::sin (w) / (2 * q), c = std::cos (w), a0 = 1 + al;
        set ((1 - c) / 2 / a0, (1 - c) / a0, (1 - c) / 2 / a0, -2 * c / a0, (1 - al) / a0);
    }
    void setHighPass (double sr, double f, double q)
    {
        const double w = 2 * 3.141592653589793 * f / sr, al = std::sin (w) / (2 * q), c = std::cos (w), a0 = 1 + al;
        set ((1 + c) / 2 / a0, -(1 + c) / a0, (1 + c) / 2 / a0, -2 * c / a0, (1 - al) / a0);
    }
    inline float process (float x, int ch)
    {
        const float y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return y;
    }

private:
    void set (double nb0, double nb1, double nb2, double na1, double na2)
    {
        b0 = (float) nb0; b1 = (float) nb1; b2 = (float) nb2; a1 = (float) na1; a2 = (float) na2;
    }
    void shelf (double sr, double f, double db, bool low)
    {
        const double A = std::pow (10.0, db / 40.0), w = 2 * 3.141592653589793 * f / sr, c = std::cos (w);
        const double al = std::sin (w) / 2 * std::sqrt (2.0), sA = 2 * std::sqrt (A) * al;
        if (low)
        {
            const double a0 = (A + 1) + (A - 1) * c + sA;
            set (A * ((A + 1) - (A - 1) * c + sA) / a0, 2 * A * ((A - 1) - (A + 1) * c) / a0, A * ((A + 1) - (A - 1) * c - sA) / a0,
                 -2 * ((A - 1) + (A + 1) * c) / a0, ((A + 1) + (A - 1) * c - sA) / a0);
        }
        else
        {
            const double a0 = (A + 1) - (A - 1) * c + sA;
            set (A * ((A + 1) + (A - 1) * c + sA) / a0, -2 * A * ((A - 1) + (A + 1) * c) / a0, A * ((A + 1) + (A - 1) * c - sA) / a0,
                 2 * ((A - 1) - (A + 1) * c) / a0, ((A + 1) - (A - 1) * c - sA) / a0);
        }
    }
};

// Un bouton d'EQ facon table DJ : 0 = coupe (-inf), 0.5 = 0 dB, 1 = +6 dB
inline float eqKnobToDb (float v)
{
    if (v >= 0.5f)
        return (v - 0.5f) * 12.0f;
    if (v <= 0.02f)
        return -80.0f;
    return -40.0f * std::pow ((0.5f - v) / 0.48f, 1.6f);
}

// Le bouton GAIN : 0.5 = 0 dB, +/- 12 dB
inline float gainKnobToDb (float v) { return (v - 0.5f) * 24.0f; }

// Le fader de voie : courbe de table DJ (douce en haut, chute en bas)
inline float faderToGain (float v) { return v <= 0.0f ? 0.0f : std::pow (v, 2.2f); }

// MASTER : 0.8 = 0 dB, 1 = +4 dB
inline float masterKnobToGain (float v) { return v <= 0.0f ? 0.0f : dbToGain (v >= 0.8f ? (v - 0.8f) * 20.0f : -60.0f * std::pow ((0.8f - v) / 0.8f, 1.5f)); }

struct ChannelStrip
{
    double sr = 44100;
    Biquad low, mid, high, filt;
    float lastLow = 99, lastMid = 99, lastHigh = 99, lastFilt = 99;
    float gainSm = 1, faderSm = 1;
    float peakL = 0, peakR = 0; // crete du bloc (apres fader), lue par la face

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        low.reset(); mid.reset(); high.reset(); filt.reset();
        lastLow = lastMid = lastHigh = lastFilt = 99;
    }

    // filtre : 0.5 = neutre ; en dessous passe-bas (20 kHz -> 80 Hz), au dessus passe-haut (20 Hz -> 8 kHz)
    void process (float* L, float* R, int n, float gainK, float hiK, float midK, float lowK, float filterK, float faderK)
    {
        if (lowK != lastLow) { low.setLowShelf (sr, 220, eqKnobToDb (lowK)); lastLow = lowK; }
        if (midK != lastMid) { mid.setPeak (sr, 1000, 0.7, eqKnobToDb (midK)); lastMid = midK; }
        if (hiK != lastHigh) { high.setHighShelf (sr, 3200, eqKnobToDb (hiK)); lastHigh = hiK; }
        const bool filterOn = std::abs (filterK - 0.5f) > 0.02f;
        if (filterOn && filterK != lastFilt)
        {
            if (filterK < 0.5f)
                filt.setLowPass (sr, 80.0 * std::pow (250.0, (filterK) / 0.48), 1.1);
            else
                filt.setHighPass (sr, 20.0 * std::pow (400.0, (filterK - 0.52) / 0.48), 1.1);
            lastFilt = filterK;
        }
        if (! filterOn)
        {
            lastFilt = 99;
            filt.reset();
        }
        const float gT = dbToGain (gainKnobToDb (gainK)), fT = faderToGain (faderK);
        float pL = 0, pR = 0;
        for (int i = 0; i < n; ++i)
        {
            gainSm += 0.002f * (gT - gainSm);
            faderSm += 0.002f * (fT - faderSm);
            float io[2] = { L[i], R[i] };
            for (int c = 0; c < 2; ++c)
            {
                float x = io[c] * gainSm;
                x = low.process (x, c);
                x = mid.process (x, c);
                x = high.process (x, c);
                if (filterOn)
                    x = filt.process (x, c);
                io[c] = x * faderSm;
            }
            L[i] = io[0];
            R[i] = io[1];
            pL = std::max (pL, std::abs (io[0]));
            pR = std::max (pR, std::abs (io[1]));
        }
        peakL = pL;
        peakR = pR;
    }
};

// Les effets de la table. time : la duree de la division choisie (TIME), en secondes.
class FxRack
{
public:
    enum { Overdrive, Crush, Chorus, Flanger, Trans, DubEcho, Reverb, NumFx };

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        const int maxDelay = (int) (sr * 4.2) + 8; // division 4 temps a 60 BPM
        echo[0].assign ((size_t) maxDelay, 0.0f);
        echo[1].assign ((size_t) maxDelay, 0.0f);
        const int mod = (int) (sr * 0.05) + 8;
        modBuf[0].assign ((size_t) mod, 0.0f);
        modBuf[1].assign ((size_t) mod, 0.0f);
        echoPos = modPos = 0;
        reverb.setSampleRate (sr);
        juce::Reverb::Parameters p;
        p.roomSize = 0.86f;
        p.damping = 0.45f;
        p.width = 1.0f;
        p.wetLevel = 1.0f;
        p.dryLevel = 0.0f;
        reverb.setParameters (p);
        reverb.reset();
        wetL.assign ((size_t) maxBlock, 0.0f);
        wetR.assign ((size_t) maxBlock, 0.0f);
        echoLp.setLowPass (sr, 2600, 0.6);
        echoHp.setHighPass (sr, 180, 0.6);
        echoLp.reset();
        echoHp.reset();
        crushHold[0] = crushHold[1] = 0;
        crushCount = 0;
        phase = 0;
        transGain = 1;
    }

    bool active (const float* amt) const
    {
        for (int i = 0; i < NumFx; ++i)
            if (amt[i] > 0.001f)
                return true;
        return false;
    }

    // beatPhase : position en temps (pour TRANS cale sur la grille), avance de n echantillons a bpm
    void process (float* L, float* R, int n, const float* amt, double timeSec, double bpm)
    {
        if ((int) wetL.size() < n)
            return;
        // OVERDRIVE
        if (amt[Overdrive] > 0.001f)
        {
            const float a = amt[Overdrive], drive = 1.0f + a * 24.0f, comp = 1.0f / std::tanh (drive * 0.5f);
            for (int i = 0; i < n; ++i)
            {
                L[i] = L[i] * (1 - a) + a * std::tanh (L[i] * drive) * comp * 0.5f;
                R[i] = R[i] * (1 - a) + a * std::tanh (R[i] * drive) * comp * 0.5f;
            }
        }
        // CRUSH : bits 16 -> 4, decimation 1 -> 24
        if (amt[Crush] > 0.001f)
        {
            const float a = amt[Crush];
            const float levels = std::pow (2.0f, 16.0f - a * 12.0f);
            const int hold = 1 + (int) (a * a * 23.0f);
            for (int i = 0; i < n; ++i)
            {
                if (++crushCount >= hold)
                {
                    crushCount = 0;
                    crushHold[0] = std::round (L[i] * levels) / levels;
                    crushHold[1] = std::round (R[i] * levels) / levels;
                }
                L[i] = L[i] * (1 - a) + crushHold[0] * a;
                R[i] = R[i] * (1 - a) + crushHold[1] * a;
            }
        }
        // CHORUS et FLANGER : une ligne courte modulee chacun (meme tampon, lectures differentes)
        if (amt[Chorus] > 0.001f || amt[Flanger] > 0.001f)
        {
            const int size = (int) modBuf[0].size();
            const float ac = amt[Chorus], af = amt[Flanger];
            const double flangeHz = std::max (0.05, 1.0 / std::max (0.05, timeSec * 8.0));
            for (int i = 0; i < n; ++i)
            {
                // le flanger reinjecte
                const float inL = L[i] + flFb[0] * 0.65f * af, inR = R[i] + flFb[1] * 0.65f * af;
                modBuf[0][(size_t) modPos] = inL;
                modBuf[1][(size_t) modPos] = inR;
                chPh += 0.8 / sr;
                flPh += flangeHz / sr;
                if (chPh >= 1) chPh -= 1;
                if (flPh >= 1) flPh -= 1;
                const float sL = (float) std::sin (2 * 3.141592653589793 * chPh), sR = (float) std::sin (2 * 3.141592653589793 * (chPh + 0.25));
                const float dcL = (float) (sr * (0.014 + 0.004 * sL)), dcR = (float) (sr * (0.014 + 0.004 * sR));
                const float fl = (float) (0.5 - 0.5 * std::cos (2 * 3.141592653589793 * flPh));
                const float df = (float) (sr * (0.0008 + 0.0045 * fl));
                const float cL = read (modBuf[0], modPos, dcL, size), cR = read (modBuf[1], modPos, dcR, size);
                const float fL = read (modBuf[0], modPos, df, size), fR = read (modBuf[1], modPos, df, size);
                flFb[0] = fL;
                flFb[1] = fR;
                L[i] = L[i] + 0.7f * ac * cL + af * fL;
                R[i] = R[i] + 0.7f * ac * cR + af * fR;
                const float norm = 1.0f / (1.0f + 0.35f * ac + 0.5f * af);
                L[i] *= norm;
                R[i] *= norm;
                modPos = (modPos + 1) % size;
            }
        }
        // TRANS : hachage cale sur la division (moitie ouverte, moitie fermee)
        if (amt[Trans] > 0.001f)
        {
            const float a = amt[Trans];
            const double inc = 1.0 / std::max (0.01, timeSec * sr * 0.5); // deux hachures par division
            for (int i = 0; i < n; ++i)
            {
                phase += inc;
                if (phase >= 1)
                    phase -= 1;
                const float target = phase < 0.5 ? 1.0f : 1.0f - a;
                transGain += 0.01f * (target - transGain);
                L[i] *= transGain;
                R[i] *= transGain;
            }
        }
        else
            transGain = 1;
        // DUB ECHO : retard a la division, reinjection filtree
        {
            const float a = amt[DubEcho];
            const int size = (int) echo[0].size();
            const int d = std::clamp ((int) (timeSec * sr), 1, size - 1);
            if (a > 0.001f || echoTail > 0)
            {
                const float fb = 0.35f + 0.5f * a;
                for (int i = 0; i < n; ++i)
                {
                    const int rp = (echoPos - d + size) % size;
                    const float eL = echo[0][(size_t) rp], eR = echo[1][(size_t) rp];
                    float fL = echoHp.process (echoLp.process (eL, 0), 0), fR = echoHp.process (echoLp.process (eR, 1), 1);
                    // ping-pong leger
                    echo[0][(size_t) echoPos] = L[i] * a + fR * fb;
                    echo[1][(size_t) echoPos] = R[i] * a + fL * fb;
                    L[i] += eL * 0.8f;
                    R[i] += eR * 0.8f;
                    echoPos = (echoPos + 1) % size;
                }
                echoTail = a > 0.001f ? (int) (sr * 8) : std::max (0, echoTail - n);
            }
        }
        // REVERB
        {
            const float a = amt[Reverb];
            if (a > 0.001f || reverbTail > 0)
            {
                for (int i = 0; i < n; ++i)
                {
                    wetL[(size_t) i] = L[i] * a;
                    wetR[(size_t) i] = R[i] * a;
                }
                reverb.processStereo (wetL.data(), wetR.data(), n);
                for (int i = 0; i < n; ++i)
                {
                    L[i] += wetL[(size_t) i] * 0.6f;
                    R[i] += wetR[(size_t) i] * 0.6f;
                }
                reverbTail = a > 0.001f ? (int) (sr * 6) : std::max (0, reverbTail - n);
            }
        }
        juce::ignoreUnused (bpm);
    }

    bool hasTail() const { return echoTail > 0 || reverbTail > 0; }

private:
    static float read (const std::vector<float>& b, int pos, float delay, int size)
    {
        float rp = (float) pos - delay;
        while (rp < 0)
            rp += (float) size;
        const int i0 = (int) rp;
        const float fr = rp - (float) i0;
        return b[(size_t) i0] * (1 - fr) + b[(size_t) ((i0 + 1) % size)] * fr;
    }

    double sr = 44100;
    std::vector<float> echo[2], modBuf[2], wetL, wetR;
    int echoPos = 0, modPos = 0, echoTail = 0, reverbTail = 0, crushCount = 0;
    float crushHold[2] = {}, flFb[2] = {}, transGain = 1;
    double chPh = 0, flPh = 0, phase = 0;
    Biquad echoLp, echoHp;
    juce::Reverb reverb;
};
} // namespace mmdecks
