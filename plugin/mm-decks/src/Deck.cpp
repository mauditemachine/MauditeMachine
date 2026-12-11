#include "Deck.h"

#include <cmath>

namespace mmdecks
{
namespace
{
constexpr double kSecPerRev = 1.8; // un tour de plateau : 1,8 s (33 1/3 tours/min)

template <typename T>
inline float sampleAt (const T* d, int k);
template <>
inline float sampleAt<float> (const float* d, int k) { return d[k]; }
template <>
inline float sampleAt<int16_t> (const int16_t* d, int k) { return d[k] * (1.0f / 32768.0f); }

template <typename T>
inline float hermite (const T* d, int len, double p)
{
    const int i = (int) p;
    const float f = (float) (p - i);
    auto at = [&] (int k) { return (k >= 0 && k < len) ? sampleAt<T> (d, k) : 0.0f; };
    const float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
    const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + y1;
}
} // namespace

void Deck::setTrack (TrackPtr t)
{
    playing = false;
    cuePreview = false;
    loopStart = -1;
    loopEnd = -1;
    loopBeatsActive = 0;
    retired = std::atomic_exchange (&track, t);
    for (auto& h : hotCues)
        h = -1.0;
    cuePos = 0.0;
    pendingSeek = 0.0;
    loading = false;
}

void Deck::togglePlay() { setPlaying (! playing); }

void Deck::setPlaying (bool b)
{
    if (getTrack() == nullptr)
        return;
    cuePreview = false;
    playing = b;
}

void Deck::cueDown()
{
    auto t = getTrack();
    if (t == nullptr)
        return;
    if (playing && ! cuePreview)
    {
        playing = false;
        pendingSeek = cuePos.load();
        return;
    }
    const double p = pos.load();
    if (std::abs (p - cuePos.load()) < t->sampleRate * 0.02)
    {
        cuePreview = true; // a la position du CUE : joue tant qu'on tient
        playing = true;
    }
    else
    {
        // pose le CUE au temps le plus proche (grille), sinon a la position
        const double c = snapToGrid (*t, p);
        cuePos = c;
        pendingSeek = c;
    }
}

void Deck::cueUp()
{
    if (cuePreview)
    {
        cuePreview = false;
        playing = false;
        pendingSeek = cuePos.load();
    }
}

double Deck::snapToGrid (const TrackData& t, double p) const
{
    if (t.bpm <= 0)
        return p;
    const double beat = t.beatSec() * t.sampleRate, first = t.firstBeat * t.sampleRate;
    const double k = std::round ((p - first) / beat);
    const double snapped = first + k * beat;
    return std::abs (snapped - p) < beat * 0.25 && snapped >= 0 ? snapped : p;
}

void Deck::hotCuePress (int i)
{
    auto t = getTrack();
    if (t == nullptr || i < 0 || i >= kHotCues)
        return;
    const double h = hotCues[(size_t) i].load();
    if (h < 0)
    {
        hotCues[(size_t) i] = snapToGrid (*t, pos.load());
        return;
    }
    // hors de la boucle en cours : on en sort
    const double ls = loopStart.load(), le = loopEnd.load();
    if (ls >= 0 && (h < ls || h >= le))
    {
        loopStart = -1;
        loopEnd = -1;
        loopBeatsActive = 0;
    }
    pendingSeek = h;
    cuePreview = false;
    playing = true;
}

double Deck::hotCueSec (int i) const
{
    auto t = getTrack();
    if (t == nullptr || i < 0 || i >= kHotCues || hotCues[(size_t) i].load() < 0)
        return -1;
    return hotCues[(size_t) i].load() / t->sampleRate;
}

std::array<double, Deck::kHotCues> Deck::getHotCues() const
{
    std::array<double, kHotCues> out {};
    for (int i = 0; i < kHotCues; ++i)
        out[(size_t) i] = hotCueSec (i);
    return out;
}

void Deck::setHotCues (const std::array<double, kHotCues>& secs)
{
    auto t = getTrack();
    if (t == nullptr)
        return;
    for (int i = 0; i < kHotCues; ++i)
        hotCues[(size_t) i] = secs[(size_t) i] >= 0 ? juce::jlimit (0.0, (double) t->numSamples - 1, secs[(size_t) i] * t->sampleRate) : -1.0;
}

double Deck::getCueSec() const
{
    auto t = getTrack();
    return t != nullptr ? cuePos.load() / t->sampleRate : 0.0;
}

double Deck::getLoopStartSec() const
{
    auto t = getTrack();
    return t != nullptr && loopStart.load() >= 0 ? loopStart.load() / t->sampleRate : -1.0;
}

double Deck::getLoopEndSec() const
{
    auto t = getTrack();
    return t != nullptr && loopEnd.load() >= 0 ? loopEnd.load() / t->sampleRate : -1.0;
}

void Deck::loopBeats (int beats)
{
    auto t = getTrack();
    if (t == nullptr)
        return;
    if (loopBeatsActive.load() == beats)
    {
        loopStart = -1;
        loopEnd = -1;
        loopBeatsActive = 0;
        return;
    }
    const double beat = t->beatSec() * t->sampleRate, first = t->firstBeat * t->sampleRate;
    const double p = pos.load();
    double start = p;
    if (t->bpm > 0)
        start = first + std::floor ((p - first) / beat) * beat;
    if (loopBeatsActive.load() > 0 && loopStart.load() >= 0)
        start = loopStart.load(); // change la longueur de la boucle en cours depuis son debut
    loopStart = std::max (0.0, start);
    loopEnd = std::max (0.0, start) + beats * beat;
    loopBeatsActive = beats;
}

void Deck::jogMove (double revolutions) { jogPending = jogPending.load() + revolutions; }

void Deck::seekSeconds (double s)
{
    if (auto t = getTrack())
        pendingSeek = juce::jlimit (0.0, (double) t->numSamples - 1, s * t->sampleRate);
}

void Deck::captureSample()
{
    auto t = getTrack();
    if (t == nullptr)
        return;
    const int len = (int) juce::jmin ((double) t->numSamples, 4 * t->beatSec() * t->sampleRate);
    if (len < 16)
        return;
    const int start = juce::jlimit (0, juce::jmax (0, t->numSamples - len), (int) pos.load());
    auto buf = std::make_shared<juce::AudioBuffer<float>> (2, len);
    for (int i = 0; i < len; ++i)
    {
        buf->setSample (0, i, t->left[(size_t) (start + i)] / 32768.0f);
        buf->setSample (1, i, t->right[(size_t) (start + i)] / 32768.0f);
    }
    // petits fondus aux bords
    const int fade = juce::jmin (len / 4, 256);
    buf->applyGainRamp (0, fade, 0.0f, 1.0f);
    buf->applyGainRamp (len - fade, fade, 1.0f, 0.0f);
    sampleSr = t->sampleRate;
    retiredSample = std::atomic_exchange (&sample, std::shared_ptr<const juce::AudioBuffer<float>> (buf));
}

void Deck::playSample()
{
    if (hasSample())
        samplePos = 0.0;
}

double Deck::getPositionSec() const
{
    auto t = getTrack();
    return t != nullptr ? pos.load() / t->sampleRate : 0.0;
}

double Deck::effectiveBpm (double pitchFactor) const
{
    auto t = getTrack();
    return t != nullptr && t->bpm > 0 ? t->bpm * pitchFactor : 0.0;
}

double Deck::beatPhase() const
{
    auto t = getTrack();
    if (t == nullptr || t->bpm <= 0)
        return -1;
    const double beat = t->beatSec() * t->sampleRate;
    double ph = std::fmod ((pos.load() - t->firstBeat * t->sampleRate) / beat, 1.0);
    return ph < 0 ? ph + 1 : ph;
}

void Deck::alignTo (double phase)
{
    auto t = getTrack();
    if (t == nullptr || t->bpm <= 0 || phase < 0)
        return;
    const double beat = t->beatSec() * t->sampleRate;
    double d = phase - beatPhase();
    if (d > 0.5) d -= 1;
    if (d < -0.5) d += 1;
    pendingSeek = juce::jmax (0.0, pos.load() + d * beat);
}

void Deck::prepare (double sr)
{
    hostSr = sr;
    bendSm = 0;
    jogSpeed = 0;
}

void Deck::render (float* L, float* R, int n, double pitchFactor)
{
    std::fill (L, L + n, 0.0f);
    std::fill (R, R + n, 0.0f);
    auto t = std::atomic_load (&track);
    if (t == nullptr || t->numSamples < 4)
    {
        jogPending = 0;
        return;
    }
    const int len = t->numSamples;
    const int16_t* dL = t->left.data();
    const int16_t* dR = t->right.data();

    const double seek = pendingSeek.exchange (-1);
    double p = seek >= 0 ? seek : pos.load();

    const double base = t->sampleRate / hostSr;
    const double jogFrames = jogPending.exchange (0) * kSecPerRev * t->sampleRate;
    const bool isPlaying = playing;
    // a l'arret : le plateau sous la main fait le scratch (lisse) ; en lecture : nudge
    const double jogInc = jogFrames / n;
    if (! isPlaying)
        jogSpeed += 0.5 * (jogInc - jogSpeed);
    else
        jogSpeed = 0;
    const double bendTarget = 0.04 * bend.load();
    const double ls = loopStart.load(), le = loopEnd.load();
    const bool looping = ls >= 0 && le > ls;

    double rate = 0;
    for (int i = 0; i < n; ++i)
    {
        bendSm += 0.0008 * (bendTarget - bendSm);
        double inc;
        if (isPlaying)
            inc = base * pitchFactor * (1.0 + bendSm) + jogInc;
        else
            inc = jogSpeed;
        if (std::abs (inc) < 1e-9 && ! isPlaying)
            break;
        if (p >= 0 && p < len)
        {
            L[i] = hermite (dL, len, p);
            R[i] = hermite (dR, len, p);
        }
        p += inc;
        rate = inc / base;
        if (looping && p >= le)
            p -= (le - ls);
        if (p < 0)
            p = 0;
        if (p >= len - 1)
        {
            p = len - 1;
            playing = false;
            break;
        }
    }
    pos = p;
    lastRate = rate;

    // le sampler par-dessus
    double sp = samplePos.load();
    if (sp >= 0)
    {
        auto s = std::atomic_load (&sample);
        if (s == nullptr)
            samplePos = -1;
        else
        {
            const int sl = s->getNumSamples();
            const double inc = (sampleSr / hostSr) * pitchFactor;
            for (int i = 0; i < n && sp >= 0; ++i)
            {
                L[i] += hermite (s->getReadPointer (0), sl, sp);
                R[i] += hermite (s->getReadPointer (1), sl, sp);
                sp += inc;
                if (sp >= sl - 1)
                    sp = -1;
            }
            samplePos = sp;
        }
    }
}
} // namespace mmdecks
