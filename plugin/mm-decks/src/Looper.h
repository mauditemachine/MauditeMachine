#pragma once
// MM-DECKS : le LOOPER de la table (2026-11-28, Mika : "je veux aussi un looper !"). Il enregistre le mix (les platines
// et l'entree de la piste, avant MASTER) sur 1, 2, 4 ou 8 mesures au tempo du moment, puis le rejoue en boucle par-dessus
// le mix pendant qu'on change de morceau. REC : arme, l'enregistrement part sur le prochain temps de la platine qui
// mene (tout de suite si rien ne joue) et la boucle joue des qu'elle est pleine ; REC pendant qu'elle joue = OVERDUB
// (on ajoute par-dessus, jusqu'au prochain REC). PLAY : arrete / relance. CLEAR : efface. La jointure de la boucle est
// fondue (les 10 ms enregistrees en plus se melangent a son debut) : pas de clic.
#include <atomic>
#include <cmath>
#include <vector>

#include <juce_core/juce_core.h>

namespace mmdecks
{
class Looper
{
public:
    enum State { Empty = 0, Armed, Recording, Playing, Stopped, Overdub };
    enum Cmd { None = 0, Rec, PlayStop, Clear };

    // --- fil des messages ---
    void press (Cmd c) { cmd = (int) c; }
    int getState() const { return state.load(); }
    float getProgress() const { return progress.load(); }
    double getLengthSec() const { return lengthSec.load(); }

    // --- fil audio ---
    void prepare (double sampleRate)
    {
        if (sampleRate != sr || L.empty())
        {
            sr = sampleRate;
            const size_t n = (size_t) (sr * 40.0); // 8 mesures a 48 BPM et plus
            L.assign (n, 0.0f);
            R.assign (n, 0.0f);
            state = Empty;
            len = 0;
        }
        xf = juce::jmax (16, (int) (sr * 0.010));
    }

    // bars : 1, 2, 4, 8 ; bpm : le tempo du mix ; toBeat : echantillons jusqu'au prochain temps (-1 : pas de grille qui
    // joue, on part tout de suite) ; srcL / srcR : le mix a enregistrer ; outL / outR : on y ajoute la boucle * level
    void process (const float* srcL, const float* srcR, float* outL, float* outR, int n, int bars, double bpm, double toBeat, float level)
    {
        if (L.empty())
            return;
        switch ((Cmd) cmd.exchange ((int) None))
        {
            case Rec:
                if (state == Empty || state == Stopped)
                {
                    state = Armed;
                    target = juce::jlimit (xf * 4, (int) L.size() - xf - 1, (int) std::lround (bars * 4 * 60.0 / juce::jmax (40.0, bpm) * sr));
                }
                else if (state == Armed) state = len > 0 ? Stopped : Empty;
                else if (state == Recording) finish (recPos - xf);
                else if (state == Playing) state = Overdub;
                else if (state == Overdub) state = Playing;
                break;
            case PlayStop:
                if (state == Playing || state == Overdub) state = Stopped;
                else if (state == Stopped && len > 0) { state = Playing; pos = 0; }
                else if (state == Recording) finish (recPos - xf);
                else if (state == Armed) state = len > 0 ? Stopped : Empty;
                break;
            case Clear:
                state = Empty;
                len = 0;
                lengthSec = 0;
                break;
            case None: break;
        }
        int i = 0;
        if (state == Armed)
        {
            const int start = toBeat < 0 ? 0 : (int) std::ceil (toBeat);
            if (start >= n)
                return;
            i = juce::jmax (0, start);
            state = Recording;
            recPos = 0;
        }
        const int s = state.load();
        if (s == Recording)
        {
            for (; i < n; ++i)
            {
                L[(size_t) recPos] = srcL[i];
                R[(size_t) recPos] = srcR[i];
                if (++recPos >= target + xf)
                {
                    finish (target);
                    ++i;
                    break;
                }
            }
            progress = len > 0 ? (float) pos / (float) len : (float) recPos / (float) juce::jmax (1, target);
            if (state.load() != Playing)
                return;
        }
        if (state.load() == Playing || state.load() == Overdub)
        {
            const bool dub = state.load() == Overdub;
            for (; i < n; ++i)
            {
                if (dub)
                {
                    L[(size_t) pos] += srcL[i];
                    R[(size_t) pos] += srcR[i];
                }
                outL[i] += L[(size_t) pos] * level;
                outR[i] += R[(size_t) pos] * level;
                if (++pos >= len)
                    pos = 0;
            }
            progress = (float) pos / (float) juce::jmax (1, len);
        }
    }

private:
    // la boucle fait 'length' echantillons ; ce qui a ete enregistre au-dela se fond dans son debut
    void finish (int length)
    {
        length = juce::jmax (xf * 2, length);
        const int extra = juce::jmin (xf, recPos - length);
        for (int k = 0; k < extra; ++k)
        {
            const float a = (float) k / (float) extra;
            L[(size_t) k] = L[(size_t) k] * a + L[(size_t) (length + k)] * (1.0f - a);
            R[(size_t) k] = R[(size_t) k] * a + R[(size_t) (length + k)] * (1.0f - a);
        }
        len = length;
        pos = juce::jmax (0, extra) % len;
        lengthSec = len / sr;
        state = Playing;
    }

    std::vector<float> L, R;
    double sr = 0;
    int xf = 480, len = 0, pos = 0, recPos = 0, target = 0;
    std::atomic<int> state { Empty }, cmd { None };
    std::atomic<float> progress { 0 };
    std::atomic<double> lengthSec { 0 };
};
} // namespace mmdecks
