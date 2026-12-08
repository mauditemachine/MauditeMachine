#include "Modules.h"

#include "Engine.h"

namespace mmfilter
{
using namespace juce;

namespace
{
inline float fracf (double x) { return (float) (x - std::floor (x)); }
inline float satV (float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
inline float mtof (float m) { return 440.0f * std::pow (2.0f, (m - 69.0f) / 12.0f); }
inline float ftom (float f) { return 69.0f + 12.0f * std::log2 (jmax (1.0f, f) / 440.0f); }
} // namespace

// =================================================================================================================
// AUTO PAN
void AutoPan::prepare (double sampleRate)
{
    fs = sampleRate;
    reset();
}

void AutoPan::reset()
{
    ph[0] = ph[1] = 0;
    for (int c = 0; c < 2; ++c)
    {
        rPrev[c] = rnd.nextFloat() * 2 - 1;
        rNext[c] = rnd.nextFloat() * 2 - 1;
        rSub[c] = 0;
        rSubIdx[c] = -1;
        gPrev[c] = gPrevB[c] = 1;
        lo[c] = 0;
    }
    depthS = 0;
    envF = envS = 0;
    atkRamp = 1;
    armed = true;
}

double AutoPan::rateHz (const Snapshot& s)
{
    const double bps = jlimit (20.0, 400.0, s.bpm) / 60.0;
    switch ((int) s.panratemode)
    {
        case ModeTime: return 1.0 / jmax (0.001f, s.pantime);
        case ModeSync: return bps / divBeats ((int) s.pansync);
        case Mode16th: return bps / (jmax (1.0f, s.pan16) * 0.25);
        default: return s.panrate;
    }
}

// La forme (-1..1) a la phase ph ; prev / next : les valeurs aleatoires (RANDOM : le pas en cours ; WANDER, S&H : le cycle)
float AutoPan::shape (int wave, float ph, float prev, float next, float sub)
{
    ph = ph - std::floor (ph);
    switch (wave)
    {
        case 0: return std::sin (MathConstants<float>::twoPi * ph);
        case 1: return 1.0f - 4.0f * std::abs (fracf (ph + 0.25f) - 0.5f);
        case 2:
        {
            // dent de requin : charge puis decharge d'un condensateur
            const float k = 1.0f / (1.0f - std::exp (-4.0f));
            if (ph < 0.5f) return -1.0f + 2.0f * k * (1.0f - std::exp (-8.0f * ph));
            return 1.0f - 2.0f * k * (1.0f - std::exp (-8.0f * (ph - 0.5f)));
        }
        case 3: return 2.0f * ph - 1.0f;
        case 4: return 1.0f - 2.0f * ph;
        case 5: return ph < 0.5f ? 1.0f : -1.0f;
        case 6: return prev + (next - prev) * sub; // RANDOM : 8 pas par cycle, relies
        case 7:
        {
            const float t = ph;
            return prev + (next - prev) * t * t * (3.0f - 2.0f * t);
        }
        default: return next; // S&H
    }
}

void AutoPan::process (float* L, float* R, int n, const Snapshot& s)
{
    const bool on = s.panon > 0.5f;
    const float tDepth = on ? s.panamt * 0.01f : 0.0f;
    const float sr = (float) fs;
    if (! on && depthS < 1.0e-4f)
    {
        depthS = 0;
        mGL = 1.0f;
        mGR = 1.0f;
        mDepth = 0.0f;
        gPrev[0] = gPrev[1] = gPrevB[0] = gPrevB[1] = 1.0f;
        // l'historique continue (plat)
        histCount += n;
        int64_t w = histW.load (std::memory_order_relaxed);
        while (histCount >= 64)
        {
            histCount -= 64;
            histL[(size_t) (w & (kHist - 1))].store (1.0f, std::memory_order_relaxed);
            histR[(size_t) (w & (kHist - 1))].store (1.0f, std::memory_order_relaxed);
            ++w;
        }
        histW.store (w, std::memory_order_release);
        return;
    }
    const int wave = jlimit (0, 8, (int) s.panwave);
    const bool randomWave = wave >= 6;
    const bool tremolo = (int) s.panmode == 1 || R == nullptr;
    const bool spinMode = (int) s.panstereo == 1;
    const double hz = rateHz (s);
    const bool synced = ((int) s.panratemode == ModeSync || (int) s.panratemode == Mode16th) && s.playing;
    const double period = (int) s.panratemode == ModeSync ? divBeats ((int) s.pansync) : jmax (1.0f, s.pan16) * 0.25;
    const double bps = jlimit (20.0, 400.0, s.bpm) / 60.0;
    const float off = s.panoffset / 360.0f;
    const float phaseOff = s.panphase / 360.0f;
    const float width = jmin (1.0f, s.panphase / 180.0f);
    const float shp = s.panshape * 0.01f;
    const bool inv = s.paninv > 0.5f, harm = s.panharm > 0.5f, vint = s.panvint > 0.5f;
    const float atkSamples = s.panatk * 0.001f * sr;
    const float aS = std::exp (-16.0f / (sr * 0.02f));
    const float fA = 1.0f - std::exp (-1.0f / (sr * 0.0005f)), fR = 1.0f - std::exp (-1.0f / (sr * 0.03f));
    const float sA = 1.0f - std::exp (-1.0f / (sr * 0.02f)), sR = 1.0f - std::exp (-1.0f / (sr * 0.25f));
    const float kLo = 1.0f - std::exp (-MathConstants<float>::twoPi * 600.0f / sr);
    int64_t hw = histW.load (std::memory_order_relaxed);

    for (int i0 = 0; i0 < n; i0 += 16)
    {
        const int i1 = jmin (n, i0 + 16), len = i1 - i0;
        // le detecteur (attaques, niveau)
        for (int i = i0; i < i1; ++i)
        {
            const float a = R != nullptr ? 0.5f * (std::abs (L[i]) + std::abs (R[i])) : std::abs (L[i]);
            envF += (a > envF ? fA : fR) * (a - envF);
            envS += (a > envS ? sA : sR) * (a - envS);
        }
        if (armed && envF > 2.0f * envS + 0.003f)
        {
            armed = false;
            if (atkSamples > 1.0f) atkRamp = 0.0f;
        }
        else if (envF < 1.3f * envS)
            armed = true;
        atkRamp = atkSamples > 1.0f ? jmin (1.0f, atkRamp + (float) len / atkSamples) : 1.0f;
        depthS = tDepth + (depthS - tDepth) * aS;
        const float depth = depthS * atkRamp;
        const float lev = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (envS, -100.0f) + 48.0f) / 48.0f);
        const double mult = std::pow (2.0, (double) s.pandyn * 0.01 * 2.0 * lev);

        // les phases
        double before[2] = { ph[0], ph[1] };
        if (synced)
        {
            const double q = s.ppq + (double) i0 / fs * bps;
            ph[0] = q / period;
            ph[1] = spinMode ? ph[1] + hz * (1.0 + s.panspin * 0.01) * (double) len / fs : ph[0];
        }
        else
        {
            ph[0] += hz * mult * (double) len / fs;
            ph[1] = spinMode ? ph[1] + hz * mult * (1.0 + s.panspin * 0.01) * (double) len / fs : ph[0];
        }
        for (int c = 0; c < 2; ++c)
        {
            if (ph[c] > 1.0e6) ph[c] -= std::floor (ph[c]);
            if (std::floor (ph[c]) != std::floor (before[c]))
            {
                rPrev[c] = rNext[c];
                rNext[c] = rnd.nextFloat() * 2 - 1;
            }
        }
        float v[2];
        for (int c = 0; c < 2; ++c)
        {
            const bool own = c == 1 && spinMode;
            float p = (float) (own ? ph[1] : ph[0]) + off;
            if (c == 1 && ! spinMode && ! randomWave) p += phaseOff;
            const int src = own || (c == 1 && randomWave) ? c : 0;
            float sub = 0;
            if (wave == 6)
            {
                const float pp = fracf (p) * 8.0f;
                const int k = (int) pp;
                if (k != rSubIdx[src])
                {
                    rSubIdx[src] = k;
                    rPrev[src] = rNext[src];
                    rNext[src] = rnd.nextFloat() * 2 - 1;
                }
                sub = pp - (float) k;
            }
            v[c] = shape (wave, p, rPrev[src], rNext[src], sub);
        }
        if (randomWave && ! spinMode) v[1] = v[0] + (v[1] - v[0]) * width;
        float gN[2], gB[2];
        for (int c = 0; c < 2; ++c)
        {
            float x = inv ? -v[c] : v[c];
            if (shp > 0.001f) x = (x < 0 ? -1.0f : 1.0f) * std::pow (std::abs (x), 1.0f / (1.0f + 4.0f * shp));
            else if (shp < -0.001f) x = (x < 0 ? -1.0f : 1.0f) * std::pow (std::abs (x), 1.0f + 3.0f * -shp);
            v[c] = x;
        }
        if (tremolo) v[1] = v[0];
        for (int c = 0; c < 2; ++c)
        {
            auto gain = [&] (float u) {
                if (vint) u = u * u * (3.0f - 2.0f * u);
                return tremolo ? 1.0f - depth * u : 1.0f - depth + depth * std::cos (u * MathConstants<float>::halfPi);
            };
            // PANNING : la gauche s'efface quand le LFO monte, la droite (phase 180) l'inverse
            const float u = 0.5f * (v[c] + 1.0f);
            gN[c] = gain (u);
            gB[c] = gain (1.0f - u);
        }
        const float step = 1.0f / (float) len;
        for (int c = 0; c < (R != nullptr ? 2 : 1); ++c)
        {
            float* d = c == 0 ? L : R;
            float g = gPrev[c], gb = gPrevB[c];
            const float dg = (gN[c] - g) * step, dgb = (gB[c] - gb) * step;
            for (int i = i0; i < i1; ++i)
            {
                g += dg;
                gb += dgb;
                float x = d[i];
                if (vint) x = satV (x * 1.12f) * 0.893f;
                if (harm)
                {
                    lo[c] += kLo * (x - lo[c]);
                    d[i] = lo[c] * g + (x - lo[c]) * gb;
                }
                else
                    d[i] = x * g;
            }
            gPrev[c] = gN[c];
            gPrevB[c] = gB[c];
        }
        if (R == nullptr) gPrev[1] = gN[0];
        histCount += len;
        while (histCount >= 64)
        {
            histCount -= 64;
            histL[(size_t) (hw & (kHist - 1))].store (gPrev[0], std::memory_order_relaxed);
            histR[(size_t) (hw & (kHist - 1))].store (gPrev[1], std::memory_order_relaxed);
            ++hw;
        }
        mLfoL.store (v[0], std::memory_order_relaxed);
        mLfoR.store (v[1], std::memory_order_relaxed);
        mPhL.store (fracf (ph[0] + off), std::memory_order_relaxed);
        mPhR.store (fracf ((spinMode ? ph[1] : ph[0] + phaseOff) + off), std::memory_order_relaxed);
        mHz.store ((float) (synced ? hz : hz * mult), std::memory_order_relaxed);
    }
    histW.store (hw, std::memory_order_release);
    mGL = gPrev[0];
    mGR = gPrev[1];
    mDepth = depthS * atkRamp;
}

// =================================================================================================================
// AUTO SHIFT
void Shifter::prepare (double sampleRate)
{
    fs = sampleRate;
    int size = 1;
    while (size < (int) (fs * 0.6)) size <<= 1;
    mask = size - 1;
    inL.assign ((size_t) size, 0.0f);
    inR.assign ((size_t) size, 0.0f);
    accL.assign ((size_t) size, 0.0f);
    accR.assign ((size_t) size, 0.0f);
    dec = jmax (1, (int) std::lround (fs / 12000.0));
    fd = fs / dec;
    dring.assign (4096, 0.0f);
    dmask = 4095;
    diff.assign (1024, 0.0f);
    curRange = curLive = -1;
    reset();
}

void Shifter::reset()
{
    std::fill (inL.begin(), inL.end(), 0.0f);
    std::fill (inR.begin(), inR.end(), 0.0f);
    std::fill (accL.begin(), accL.end(), 0.0f);
    std::fill (accR.begin(), accR.end(), 0.0f);
    std::fill (dring.begin(), dring.end(), 0.0f);
    now = 0;
    dnow = 0;
    lp1 = lp2 = 0;
    decCount = hopCount = 0;
    nDets = 0;
    med[0] = med[1] = med[2] = -1;
    nMarks = 0;
    lastMark = 0;
    corr = 0;
    wasVoiced = false;
    onsetAt = 0;
    for (auto& v : voices) v = Voice();
    nHeld = 0;
    physHeld = 0;
    latched = false;
    bend = 0;
    lfoPh = 0;
    lfoStep = -1;
}

int Shifter::latencyFor (const Snapshot& s) const
{
    static const float lo[] = { 100.0f, 60.0f, 30.0f };
    const int r = jlimit (0, 2, (int) s.shrange);
    const int g = (int) (fs / lo[r] * (s.shlive > 0.5f ? 0.75 : 1.5));
    return 2 * g;
}

void Shifter::configure (const Snapshot& s)
{
    const int r = jlimit (0, 2, (int) s.shrange), live = s.shlive > 0.5f ? 1 : 0;
    if (r == curRange && live == curLive) return;
    curRange = r;
    curLive = live;
    static const float lo[] = { 100.0f, 60.0f, 30.0f }, hi[] = { 1200.0f, 800.0f, 400.0f };
    fmin = lo[r];
    fmax = hi[r];
    gcap = (int) (fs / fmin * (live ? 0.75 : 1.5));
    ecap = gcap;
    lat = gcap + ecap;
    hop = (int) std::lround (fs * (r == 2 ? 0.008 : 0.005));
    diff.assign ((size_t) (fd / fmin) + 4, 0.0f);
    mLatency = lat;
    reset();
}

float Shifter::quantize (float m, const Snapshot& s) const
{
    const int scale = jlimit (0, 13, (int) s.shscale);
    int allowed = 0;
    if (scale == kCustomScale)
    {
        const float* k = &s.shk0;
        for (int i = 0; i < 12; ++i)
            if (k[i] > 0.5f) allowed |= 1 << i;
    }
    else
    {
        const int root = jlimit (0, 11, (int) s.shroot), sm = scaleMask (scale);
        for (int i = 0; i < 12; ++i)
            if (sm & (1 << i)) allowed |= 1 << ((i + root) % 12);
    }
    if (allowed == 0) return m;
    auto ok = [allowed] (int note) { return (allowed >> (((note % 12) + 12) % 12)) & 1; };
    const int n0 = (int) std::lround (m);
    int best = n0;
    float bd = 1.0e9f;
    for (int d = -7; d <= 7; ++d)
        if (ok (n0 + d) && std::abs ((float) (n0 + d) - m) < bd)
        {
            bd = std::abs ((float) (n0 + d) - m);
            best = n0 + d;
        }
    int deg = (int) std::lround (s.shdeg);
    while (deg > 0) { ++best; while (! ok (best)) ++best; --deg; }
    while (deg < 0) { --best; while (! ok (best)) --best; ++deg; }
    return (float) best;
}

void Shifter::detect (int64_t at, const Snapshot&)
{
    const int taumax = jmin ((int) diff.size() - 2, (int) std::ceil (fd / fmin));
    const int taumin = jmax (2, (int) std::floor (fd / fmax));
    const int W = taumax;
    if (dnow < W + taumax + 2) return;
    const int64_t base = dnow - (W + taumax);
    float x[2200];
    const int total = jmin (2200, W + taumax);
    double e = 0;
    for (int j = 0; j < total; ++j)
    {
        x[j] = dring[(size_t) ((base + j) & dmask)];
        if (j >= taumax) e += (double) x[j] * x[j];
    }
    const float level = (float) std::sqrt (e / jmax (1, W));
    const float levDb = Decibels::gainToDecibels (level, -120.0f);
    float* d = diff.data();
    d[0] = 1.0f;
    double run = 0;
    int found = -1;
    float bestV = 1.0e9f;
    int bestT = taumin;
    for (int tau = 1; tau <= taumax; ++tau)
    {
        double acc = 0;
        for (int j = 0; j < W; ++j)
        {
            const float df = x[j] - x[j + tau];
            acc += df * df;
        }
        run += acc;
        d[tau] = run > 0 ? (float) (acc * tau / run) : 1.0f;
    }
    for (int tau = taumin; tau < taumax; ++tau)
    {
        if (d[tau] < bestV) { bestV = d[tau]; bestT = tau; }
        if (found < 0 && d[tau] < 0.15f)
        {
            while (tau + 1 < taumax && d[tau + 1] < d[tau]) ++tau;
            found = tau;
            break;
        }
    }
    const int t = found >= 0 ? found : bestT;
    const float dv = d[t];
    float tf = (float) t;
    if (t > 1 && t < taumax)
    {
        const float a = d[t - 1], b = d[t], c = d[t + 1], den = a - 2 * b + c;
        if (std::abs (den) > 1.0e-9f) tf += jlimit (-0.5f, 0.5f, 0.5f * (a - c) / den);
    }
    const bool voiced = dv < 0.25f && levDb > -50.0f;
    Det det;
    det.t = (double) at - (double) (W + taumax) * dec * 0.5;
    det.voiced = voiced;
    if (voiced)
    {
        const float m = ftom ((float) fd / tf);
        med[0] = med[1];
        med[1] = med[2];
        med[2] = m;
        float mm = m;
        if (med[0] > 0 && med[1] > 0)
            mm = jmax (jmin (med[0], med[1]), jmin (jmax (med[0], med[1]), med[2]));
        // une valeur isolee a une octave pres : on garde la mediane
        det.midi = mm;
        det.period = (float) fs / mtof (mm);
    }
    else
    {
        med[0] = med[1] = med[2] = -1;
        det.midi = -1;
        det.period = (float) fs / 200.0f;
    }
    dets[(size_t) (nDets & 63)] = det;
    ++nDets;
    mIn.store (voiced ? det.midi : -1.0f, std::memory_order_relaxed);
    mVoiced.store (voiced, std::memory_order_relaxed);
    mLevel.store (jlimit (0.0f, 1.0f, (levDb + 60.0f) / 60.0f), std::memory_order_relaxed);
}

void Shifter::makeMarks (int64_t upTo, const Snapshot& s)
{
    const float pu = (float) fs / 200.0f;
    // la detection qui couvre la position a
    auto lookup = [&] (double a) -> const Det* {
        const Det* dt = nullptr;
        for (int64_t k = nDets - 1; k >= jmax ((int64_t) 0, nDets - 64); --k)
        {
            dt = &dets[(size_t) (k & 63)];
            if (dt->t <= a) break;
        }
        return dt;
    };
    auto periodOf = [&] (const Det* dt) { return dt != nullptr && dt->voiced ? jlimit ((float) fs / fmax, (float) fs / fmin, dt->period) : pu; };
    for (;;)
    {
        // chaque marque garde sa propre periode : la suivante est a pos + period (les voix avancent du meme pas)
        if (nMarks == 0) lastStep = periodOf (lookup (lastMark));
        if (lastMark + lastStep > (double) upTo) return;
        lastMark += lastStep;
        const Det* dt = lookup (lastMark);
        const bool voiced = dt != nullptr && dt->voiced;
        const float P = periodOf (dt);
        lastStep = P;
        Mark mk;
        mk.pos = lastMark;
        mk.period = P;
        mk.voiced = voiced;
        if (voiced)
        {
            const float m = dt->midi;
            if (! wasVoiced) onsetAt = (int64_t) lastMark;
            const float tgt = quantize (m, s);
            const float ct = (tgt - m) * s.shstr * 0.01f;
            if (s.shsmooth > 0.5f && wasVoiced)
                corr += (ct - corr) * (1.0f - std::exp (-P / ((float) fs * jmax (0.001f, s.shsmtime * 0.001f))));
            else
                corr = ct;
            lastVoicedMidi = m;
            mk.midi = m;
        }
        else
        {
            corr *= 0.9f;
            mk.midi = lastVoicedMidi;
        }
        wasVoiced = voiced;
        mk.corr = voiced ? corr : 0.0f;
        marks[(size_t) (nMarks & 1023)] = mk;
        ++nMarks;
        mCorr.store (corr * 100.0f, std::memory_order_relaxed);
    }
}

float Shifter::lfoValue (int wave, double p) const
{
    const float ph = fracf (p);
    auto tri = [] (float x) { return 1.0f - 4.0f * std::abs (fracf (x + 0.25f) - 0.5f); };
    switch (wave)
    {
        case 0: return std::sin (MathConstants<float>::twoPi * ph);
        case 1: return tri (ph);
        case 2: return tri (std::floor (ph * 8.0f) / 8.0f);
        case 3: return tri (std::floor (ph * 16.0f) / 16.0f);
        case 4: return 2.0f * ph - 1.0f;
        case 5: return 1.0f - 2.0f * ph;
        case 6: return ph < 0.5f ? 1.0f : -1.0f;
        case 7: return lfoPrev + (lfoNext - lfoPrev) * ph;
        default: return lfoHold;
    }
}

void Shifter::noteOn (int note, const Snapshot& s)
{
    note = jlimit (0, 127, note);
    if (s.shlatch > 0.5f && physHeld == 0 && latched)
    {
        nHeld = 0;
        for (auto& v : voices) v.gate = false;
        latched = false;
    }
    ++physHeld;
    for (int i = 0; i < nHeld; ++i)
        if (held[i] == note)
        {
            for (int k = i; k < nHeld - 1; ++k) held[k] = held[k + 1];
            --nHeld;
            break;
        }
    if (nHeld < 16) held[nHeld++] = note;
    onsetAt = now;
    if (s.shlreset > 0.5f) lfoPh = 0;
    auto start = [&] (Voice& v) {
        if (! v.active)
        {
            v.active = true;
            v.align = true;
            v.env = 0;
            v.noteCur = (float) note;
        }
        v.gate = true;
        v.note = (float) note;
        v.age = ++ageCounter;
        v.onset = now;
        v.vibPh = 0;
    };
    if ((int) s.shpoly == 0)
    {
        auto& v = voices[0];
        if (v.env <= 0.0f) v.noteCur = (float) note;
        start (v);
        if (s.shglide < 0.5f) v.noteCur = (float) note;
        return;
    }
    static const int nv[] = { 2, 4, 8 };
    const int count = nv[jlimit (0, 2, (int) s.shvoices)];
    int pick = -1;
    for (int i = 0; i < count && pick < 0; ++i)
        if (voices[(size_t) i].gate && (int) voices[(size_t) i].note == note) pick = i;
    for (int i = 0; i < count && pick < 0; ++i)
        if (! voices[(size_t) i].active) pick = i;
    if (pick < 0)
    {
        float lowEnv = 2.0f;
        for (int i = 0; i < count; ++i)
            if (! voices[(size_t) i].gate && voices[(size_t) i].env < lowEnv) { lowEnv = voices[(size_t) i].env; pick = i; }
    }
    if (pick < 0)
    {
        int64_t oldest = std::numeric_limits<int64_t>::max();
        for (int i = 0; i < count; ++i)
            if (voices[(size_t) i].age < oldest) { oldest = voices[(size_t) i].age; pick = i; }
    }
    auto& v = voices[(size_t) pick];
    start (v);
    v.noteCur = (float) note;
}

void Shifter::noteOff (int note, const Snapshot& s)
{
    physHeld = jmax (0, physHeld - 1);
    if (s.shlatch > 0.5f)
    {
        latched = true;
        return;
    }
    for (int i = 0; i < nHeld; ++i)
        if (held[i] == note)
        {
            for (int k = i; k < nHeld - 1; ++k) held[k] = held[k + 1];
            --nHeld;
            break;
        }
    if ((int) s.shpoly == 0)
    {
        auto& v = voices[0];
        if (nHeld == 0) v.gate = false;
        else v.note = (float) held[nHeld - 1];
        return;
    }
    for (auto& v : voices)
        if (v.gate && (int) v.note == note) v.gate = false;
}

void Shifter::placeGrain (Voice& v, const Snapshot& s, int64_t q)
{
    if (v.align)
    {
        // une voix qui demarre se cale sur les marques d'analyse : sans decalage, le mouille tombe pile sur le sec
        if (nMarks == 0)
        {
            v.nextOut = (double) (q + gcap + 1);
            return;
        }
        const Mark& lm = marks[(size_t) ((nMarks - 1) & 1023)];
        v.nextOut = lm.pos + lm.period;
        v.mark = nMarks - 1;
        v.align = false;
        if (v.nextOut > (double) (q + gcap)) return;
    }
    if (v.mark < nMarks - 1000) v.mark = jmax ((int64_t) 0, nMarks - 1000);
    while (v.mark + 1 < nMarks && marks[(size_t) ((v.mark + 1) & 1023)].pos <= v.nextOut) ++v.mark;
    const Mark& mk = marks[(size_t) (v.mark & 1023)];
    const bool midiMode = s.shmidi > 0.5f;
    float semis, inM = mk.midi;
    if (midiMode)
        semis = v.noteCur + bend * s.shbend - inM;
    else
        semis = mk.corr;
    // le vibrato : il s'installe apres l'attaque (FADE IN) ; NATURAL : vitesse et profondeur qui bougent un peu
    const double ref = midiMode ? (double) v.onset : (double) onsetAt;
    const float since = (float) jmax (0.0, (mk.pos - ref) / fs);
    float vib = 0;
    if (s.vibamt > 0.5f)
    {
        const float fade = s.vibfade < 1.0f ? 1.0f : jmin (1.0f, since / (s.vibfade * 0.001f));
        const bool nat = s.vibnat > 0.5f;
        const float P = mk.period / jmax (0.25f, (float) std::pow (2.0, semis / 12.0));
        if (nat)
        {
            v.vibJitT += P / (float) fs;
            if (v.vibJitT > 0.35f)
            {
                v.vibJitT = 0;
                v.vibJit = rnd.nextFloat() * 2 - 1;
            }
        }
        const float rate = s.vibrate * (nat ? 1.0f + 0.12f * v.vibJit : 1.0f);
        v.vibPh += P / fs * rate;
        vib = std::sin ((float) (MathConstants<double>::twoPi * v.vibPh)) * s.vibamt * 0.01f * fade * (nat ? 1.0f + 0.25f * v.vibJit : 1.0f);
    }
    semis += s.shsemi + s.shfine * 0.01f + vib + lfoPitch;
    const float ratio = jlimit (0.25f, 4.0f, std::pow (2.0f, semis / 12.0f));
    const float follow = s.shfol * 0.01f;
    const float kf = jlimit (0.25f, 4.0f, std::pow (2.0f, s.shform * 0.01f + lfoForm) * std::pow (ratio, 1.0f - follow));
    const float Pin = mk.period;
    const float Hout = Pin / ratio;
    // la fenetre : deux periodes de l'entree (lues a la vitesse kf) ; vers le bas, des trous entre les grains (la vraie
    // periode de sortie), vers le haut, des grains qui se chevauchent (normalises)
    float G = jmin (Pin / kf, (float) gcap);
    if (G * kf > (float) ecap) G = (float) ecap / kf;
    G = jmax (G, 8.0f);
    const float norm = (Hout < G ? Hout / G : 1.0f) * v.env;
    if (norm > 1.0e-5f)
    {
        const double o = v.nextOut;
        const int64_t oi = (int64_t) std::floor (o);
        const int Gi = (int) std::ceil (G);
        const float invG = MathConstants<float>::pi / G;
        const bool stereo = true;
        for (int j = -Gi; j <= Gi + 1; ++j)
        {
            const float t = (float) ((double) (oi + j) - o);
            if (std::abs (t) >= G) continue;
            const float w = (0.5f + 0.5f * std::cos (t * invG)) * norm;
            const double xp = mk.pos + (double) (t * kf);
            const double fl = std::floor (xp);
            const int64_t ip = (int64_t) fl;
            const float fr = (float) (xp - fl);
            const size_t i0 = (size_t) (ip & mask), i1 = (size_t) ((ip + 1) & mask);
            const size_t oo = (size_t) ((oi + j) & mask);
            accL[oo] += w * (inL[i0] + fr * (inL[i1] - inL[i0]));
            if (stereo) accR[oo] += w * (inR[i0] + fr * (inR[i1] - inR[i0]));
        }
    }
    v.outMidi = mk.voiced || midiMode ? inM + semis : -1.0f;
    v.nextOut += Hout;
}

void Shifter::process (float* L, float* R, int n, const Snapshot& s, const MidiEv* ev, int nev)
{
    configure (s);
    const bool midiMode = s.shmidi > 0.5f;
    if (midiMode != midiWas)
    {
        midiWas = midiMode;
        for (auto& v : voices) v = Voice();
        nHeld = physHeld = 0;
        latched = false;
    }
    if (! midiMode)
    {
        auto& v = voices[0];
        if (! v.active)
        {
            v.active = true;
            v.align = true;
        }
        v.gate = true;
        v.env = 1.0f;
        for (size_t k = 1; k < voices.size(); ++k) voices[k] = Voice();
    }
    const float sr = (float) fs;
    const float inGain = Decibels::decibelsToGain (s.shin);
    const float aLp = 1.0f - std::exp (-MathConstants<float>::twoPi * (float) fd * 0.42f / sr);
    const float mix = s.shmix * 0.01f;
    const float atkStep = s.shmatk < 0.5f ? 1.0f : 1.0f / (s.shmatk * 0.001f * sr);
    const float relStep = 1.0f / (jmax (1.0f, s.shmrel) * 0.001f * sr);
    const float glideA = s.shglide < 0.5f ? 1.0f : 1.0f - std::exp (-1.0f / (s.shglide * 0.001f * sr));
    // le LFO
    const int lw = jlimit (0, 8, (int) s.shlwave);
    const bool lsync = s.shlsync > 0.5f;
    const double bps = jlimit (20.0, 400.0, s.bpm) / 60.0;
    const double lper = divBeats ((int) s.shldiv);
    const double lhz = lsync ? bps / lper : (double) s.shlrate;
    const bool lfoUsed = std::abs (s.shlpitch) > 0.01f || std::abs (s.shlform) > 0.5f || s.shlvol > 0.5f || s.shlpan > 0.5f;
    int e = 0;
    int64_t hw = histW.load (std::memory_order_relaxed);
    float lvol = 1.0f, lpanL = 1.0f, lpanR = 1.0f;

    for (int i = 0; i < n; ++i)
    {
        while (e < nev && ev[e].pos <= i)
        {
            const auto& m = ev[e++];
            if (! midiMode) continue;
            if (m.type == 1) noteOn (m.note, s);
            else if (m.type == 0) noteOff (m.note, s);
            else if (m.type == 2) bend = m.val;
            else
            {
                for (auto& v : voices) v.gate = false;
                nHeld = physHeld = 0;
                latched = false;
            }
        }
        const float xl = L[i], xr = R != nullptr ? R[i] : xl;
        const size_t wi = (size_t) (now & mask);
        inL[wi] = xl;
        inR[wi] = xr;
        // la detection : le signal decime
        lp1 += aLp * ((0.5f * (xl + xr)) * inGain - lp1);
        lp2 += aLp * (lp1 - lp2);
        if (++decCount >= dec)
        {
            decCount = 0;
            dring[(size_t) (dnow & dmask)] = lp2;
            ++dnow;
        }
        if (++hopCount >= hop)
        {
            hopCount = 0;
            detect (now, s);
        }
        makeMarks (now - ecap, s);
        const int64_t q = now - lat;

        // le LFO (tous les 16 echantillons)
        if ((i & 15) == 0)
        {
            if (lfoUsed)
            {
                const double before = lfoPh;
                if (lsync && s.playing)
                    lfoPh = (s.ppq + (double) i / fs * bps) / lper;
                else
                    lfoPh += lhz * 16.0 / fs;
                if (std::floor (lfoPh) != std::floor (before))
                {
                    lfoPrev = lfoNext;
                    lfoNext = rnd.nextFloat() * 2 - 1;
                    lfoHold = lfoNext;
                }
                const float since = (float) ((double) (q - onsetAt) / fs);
                const float dl = s.shldelay * 0.001f, at = s.shlatk * 0.001f;
                const float env = since < dl ? 0.0f : (at < 0.001f ? 1.0f : jmin (1.0f, (since - dl) / at));
                const float lv = lfoValue (lw, lfoPh) * env;
                lfoPitch = s.shlpitch * lv;
                lfoForm = s.shlform * 0.01f * lv;
                lvol = 1.0f - s.shlvol * 0.01f * 0.5f * (1.0f - lv);
                const float p = s.shlpan * 0.01f * lv;
                lpanL = jmin (1.0f, 1.0f - p);
                lpanR = jmin (1.0f, 1.0f + p);
            }
            else
            {
                lfoPitch = lfoForm = 0;
                lvol = lpanL = lpanR = 1.0f;
            }
        }

        uint64_t lo = 0, hi = 0;
        for (auto& v : voices)
        {
            if (! v.active) continue;
            if (midiMode)
            {
                v.env = v.gate ? jmin (1.0f, v.env + atkStep) : jmax (0.0f, v.env - relStep);
                v.noteCur += (v.note - v.noteCur) * glideA;
                if (! v.gate && v.env <= 0.0f)
                {
                    v.active = false;
                    continue;
                }
                if (v.gate)
                {
                    const int nn = (int) v.note;
                    if (nn < 64) lo |= (uint64_t) 1 << nn;
                    else hi |= (uint64_t) 1 << (nn - 64);
                }
            }
            while (v.nextOut <= (double) (q + gcap)) placeGrain (v, s, q);
        }
        const size_t qi = (size_t) (q & mask);
        const float wl = accL[qi] * lvol * lpanL, wr = accR[qi] * lvol * lpanR;
        accL[qi] = accR[qi] = 0.0f;
        const float dl = inL[qi], dr = inR[qi];
        L[i] = dl + (wl - dl) * mix;
        if (R != nullptr) R[i] = dr + (wr - dr) * mix;
        ++now;
        if (++histCount >= 256)
        {
            histCount = 0;
            const auto idx = (size_t) (hw & (kHist - 1));
            histIn[idx].store (mVoiced.load (std::memory_order_relaxed) ? mIn.load (std::memory_order_relaxed) : -1.0f, std::memory_order_relaxed);
            histOut[idx].store (voices[0].active && (voices[0].env > 0.01f) ? voices[0].outMidi : -1.0f, std::memory_order_relaxed);
            ++hw;
        }
        if (i == n - 1)
        {
            mNotesLo.store (lo, std::memory_order_relaxed);
            mNotesHi.store (hi, std::memory_order_relaxed);
        }
    }
    histW.store (hw, std::memory_order_release);
    mOut.store (voices[0].active && voices[0].env > 0.01f ? voices[0].outMidi : -1.0f, std::memory_order_relaxed);
}
} // namespace mmfilter
