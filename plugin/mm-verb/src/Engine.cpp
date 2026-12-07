#include "Engine.h"

#include <complex>

namespace mmverb
{
using namespace juce;

namespace
{
inline float flush (float x) { return std::abs (x) < 1.0e-15f ? 0.0f : x; }
inline float softClip (float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// Les espaces : la plage des longueurs de ligne (ms, SIZE 0 a 100 %), les reflexions precoces (duree, niveau), la
// diffusion d'entree, la part du passe-tout dans chaque ligne, la modulation
struct SpaceDef
{
    float lo, hi, erSpan, erAmt, inDiff, apPart, mod, hiRatio;
};
const SpaceDef kSpaces[] = {
    { 4.0f, 13.0f, 38.0f, 1.00f, 0.90f, 0.15f, 0.5f, 0.22f },   // ROOM
    { 7.0f, 20.0f, 55.0f, 0.80f, 1.00f, 0.18f, 0.7f, 0.26f },   // CHAMBER
    { 5.0f, 14.0f, 0.0f, 0.00f, 1.15f, 0.24f, 0.6f, 0.34f },    // PLATE
    { 16.0f, 40.0f, 85.0f, 0.60f, 1.00f, 0.16f, 1.0f, 0.24f },  // HALL
    { 28.0f, 68.0f, 130.0f, 0.50f, 1.00f, 0.14f, 1.0f, 0.20f }, // CATHEDRAL
    { 38.0f, 90.0f, 110.0f, 0.30f, 1.10f, 0.20f, 2.6f, 0.30f }, // CLOUD
};
const SpaceDef& def (int space) { return kSpaces[jlimit (0, 5, space)]; }
const float kRatio[Engine::N] = { 1.000f, 1.151f, 1.297f, 1.459f, 1.613f, 1.789f, 1.953f, 2.137f };
const float kInjSign[Engine::N] = { 1, 1, -1, 1, 1, -1, -1, -1 };
const float kOutL[Engine::N] = { 1, -1, 1, -1, 1, -1, 1, -1 };
const float kOutR[Engine::N] = { 1, 1, -1, -1, 1, 1, -1, -1 };

// la longueur du passe-tout d'une ligne : fixe pour un espace (elle ne suit pas SIZE, sans clic)
float apMs (int space, int i)
{
    const auto& d = def (space);
    return d.apPart * (d.lo + (d.hi - d.lo) * 0.5f) * kRatio[i] * 0.93f;
}

// Les gains de la boucle d'une ligne de longueur totale Ltot (echantillons)
struct LoopG
{
    float gLow, gMid, hiKeep;
};
LoopG loopGains (float Ltot, double fs, float rt, float bassMult, float hiRatio)
{
    rt = jmax (0.05f, rt);
    const float k = -3.0f * Ltot / (float) fs;
    const float gMid = std::pow (10.0f, k / rt);
    const float gLow = std::pow (10.0f, k / (rt * bassMult));
    const float rtHi = rt * hiRatio;
    const float hiKeep = std::pow (10.0f, k * (1.0f / rtHi - 1.0f / rt));
    return { jmin (gLow, 0.99995f), jmin (gMid, 0.99995f), hiKeep };
}
float onePoleA (float fc, double fs) { return std::exp (-MathConstants<float>::twoPi * jlimit (5.0f, (float) fs * 0.45f, fc) / (float) fs); }

// Hadamard 8 (Walsh rapide, normalise)
inline void hadamard8 (float* v)
{
    for (int h = 1; h < 8; h <<= 1)
        for (int i = 0; i < 8; i += h << 1)
            for (int j = i; j < i + h; ++j)
            {
                const float a = v[j], b = v[j + h];
                v[j] = a + b;
                v[j + h] = a - b;
            }
    for (int i = 0; i < 8; ++i) v[i] *= 0.35355339f;
}
} // namespace

// ---------------------------------------------------------------------------------------------------------------
float Engine::preDelayMs (const Snapshot& s)
{
    if (! s.presync) return jlimit (0.0f, kMaxPreMs, s.predelay);
    return jlimit (0.0f, kMaxPreMs, (float) (preDivBeats (s.prediv) * 60000.0 / jlimit (20.0, 400.0, s.bpm)));
}

std::array<float, Engine::N> Engine::lineMs (int space, float size01)
{
    const auto& d = def (space);
    const float base = d.lo + (d.hi - d.lo) * jlimit (0.0f, 1.0f, size01);
    std::array<float, N> r {};
    for (int i = 0; i < N; ++i) r[(size_t) i] = base * kRatio[i];
    return r;
}

void Engine::earlyTaps (int space, float size01, std::vector<EarlyTap>& out)
{
    out.clear();
    const auto& d = def (space);
    if (d.erAmt <= 0.0f) return;
    Random r (space * 31 + 7);
    const float span = d.erSpan * (0.4f + 0.6f * jlimit (0.0f, 1.0f, size01));
    float sumSq = 0;
    for (int side = 0; side < 2; ++side)
        for (int k = 0; k < 8; ++k)
        {
            const float u = ((float) k + 0.5f + (r.nextFloat() - 0.5f) * 0.7f) / 8.0f;
            const float t = span * (0.06f + 0.94f * std::pow (jlimit (0.0f, 1.0f, u), 1.25f));
            const float g = (1.0f - 0.72f * (float) k / 8.0f) * (0.75f + 0.25f * r.nextFloat()) * ((k + side) % 3 == 1 ? -1.0f : 1.0f);
            out.push_back ({ t, g, side });
            sumSq += g * g;
        }
    const float norm = d.erAmt * 1.1f / std::sqrt (jmax (1.0e-6f, sumSq * 0.5f));
    for (auto& e : out) e.gain *= norm;
}

float Engine::decayAt (const Snapshot& s, float f, double fs)
{
    const auto& d = def (s.space);
    const auto ms = lineMs (s.space, s.size * 0.01f);
    const float Lmean = 0.5f * (ms[3] + ms[4]) + 0.5f * (apMs (s.space, 3) + apMs (s.space, 4));
    const float Ltot = Lmean * 0.001f * (float) fs;
    const auto g = loopGains (Ltot, fs, s.decay, s.bassmult, d.hiRatio);
    const float aX = onePoleA (s.xover, fs), aD = onePoleA (s.damp, fs);
    const std::complex<float> z = std::polar (1.0f, MathConstants<float>::twoPi * jlimit (5.0f, (float) fs * 0.49f, f) / (float) fs);
    const auto lpX = (1.0f - aX) / (1.0f - aX / z);
    const auto lpD = (1.0f - aD) / (1.0f - aD / z);
    const auto y = g.gLow * lpX + g.gMid * (1.0f - lpX);
    const auto h = y * (lpD + g.hiKeep * (1.0f - lpD));
    const float mag = jlimit (1.0e-6f, 0.99999f, std::abs (h));
    return jmin (60.0f, -3.0f * Ltot / ((float) fs * std::log10 (mag)));
}

// ---------------------------------------------------------------------------------------------------------------
void Engine::prepare (double sampleRate, int)
{
    fs = sampleRate > 0 ? sampleRate : 48000.0;
    meters.sampleRate = fs;
    // la plus longue ligne : CLOUD a 100 % x 2,137 + modulation
    lSize = nextPowerOfTwo ((int) std::ceil (fs * 0.24));
    lMask = lSize - 1;
    const int apMax = (int) std::ceil (fs * 0.045);
    for (auto& l : line)
    {
        l.buf.assign ((size_t) lSize, 0.0f);
        l.ap.b.assign ((size_t) apMax, 0.0f);
    }
    pSize = nextPowerOfTwo ((int) std::ceil (fs * (kMaxPreMs + 200.0f) * 0.001f));
    pMask = pSize - 1;
    const int inMax = (int) std::ceil (fs * 0.012);
    const int blMax = (int) std::ceil (fs * 0.12);
    for (int c = 0; c < 2; ++c)
    {
        pre[c].assign ((size_t) pSize, 0.0f);
        for (auto& a : inAp[c]) a.b.assign ((size_t) inMax, 0.0f);
        for (auto& a : bloomAp[c]) a.b.assign ((size_t) blMax, 0.0f);
    }
    shWin = (int) (fs * 0.08);
    shMask = nextPowerOfTwo ((int) (fs * 0.2)) - 1;
    shBuf.assign ((size_t) shMask + 1, 0.0f);
    curSpace = -1;
    reset();
}

void Engine::reset()
{
    for (auto& l : line)
    {
        std::fill (l.buf.begin(), l.buf.end(), 0.0f);
        l.ap.clear();
        l.lpX = l.lpD = 0;
    }
    for (int c = 0; c < 2; ++c)
    {
        std::fill (pre[c].begin(), pre[c].end(), 0.0f);
        for (auto& a : inAp[c]) a.clear();
        for (auto& a : bloomAp[c]) a.clear();
        wetLo[c].clear();
        wetHi[c].clear();
        eraIn[c].clear();
        eraOut[c].clear();
    }
    std::fill (shBuf.begin(), shBuf.end(), 0.0f);
    shHp.clear();
    shPos = 0;
    shPh = 0;
    w = pw = 0;
    sampleCounter = 0;
    envCnt = 0;
    envAcc[0] = envAcc[1] = envAcc[2] = 0;
    meters.envWritten = 0;
    for (auto& e : meters.envL) e = 0;
    for (auto& e : meters.envR) e = 0;
    for (auto& e : meters.envIn) e = 0;
    duckEnv = fastEnv = slowEnv = 0;
    gateG = 1;
    sinceLoud = 1 << 30;
    fz = 0;
    snapGains = true;
    primed = false;
    spaceFade = 1;
    pendingSpace = -1;
}

// Refait ce qui depend des reglages, seulement quand ils bougent
void Engine::configure (const Snapshot& s)
{
    const float sr = (float) fs;
    const float size01 = jlimit (0.0f, 1.0f, s.size * 0.01f);
    bool gains = false;

    // l'espace : fondu du wet, puis les passe-tout et les reflexions changent (sous le fondu)
    if (curSpace < 0 || (pendingSpace >= 0 && spaceFade <= 0.0f))
    {
        curSpace = curSpace < 0 ? s.space : pendingSpace;
        pendingSpace = -1;
        const auto& d = def (curSpace);
        for (int i = 0; i < N; ++i)
        {
            auto& a = line[(size_t) i].ap;
            a.len = jlimit (1, (int) a.b.size(), (int) (apMs (curSpace, i) * 0.001f * sr));
            a.pos = 0;
        }
        static const float inMs[2][4] = { { 1.31f, 2.17f, 3.73f, 5.29f }, { 1.43f, 2.39f, 3.97f, 5.61f } };
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < 4; ++k)
            {
                auto& a = inAp[c][(size_t) k];
                a.len = jlimit (1, (int) a.b.size(), (int) (inMs[c][k] * d.inDiff * 0.001f * sr * (curSpace == 2 ? 1.35f : 1.0f)));
                a.pos = 0;
            }
        curSize = -1;
        curDiff = -1;
        curDepth = -1;
        gains = true;
    }
    else if (s.space != curSpace && pendingSpace != s.space)
        pendingSpace = s.space;

    const auto& d = def (curSpace);
    if (std::abs (size01 - curSize) > 1.0e-4f)
    {
        const bool first = curSize < 0 && ! primed;
        curSize = size01;
        const auto ms = lineMs (curSpace, size01);
        for (int i = 0; i < N; ++i)
        {
            auto& l = line[(size_t) i];
            l.lenT = ms[(size_t) i] * 0.001f * sr;
            if (first) l.len = l.lenT;
        }
        std::vector<EarlyTap> taps;
        earlyTaps (curSpace, size01, taps);
        for (int c = 0; c < 2; ++c)
        {
            erIdx[c].clear();
            erGain[c].clear();
        }
        for (auto& t : taps)
        {
            erIdx[t.side].push_back (jmax (1, (int) (t.ms * 0.001f * sr)));
            erGain[t.side].push_back (t.gain);
        }
        // le bloom : deux longs passe-tout qui etalent l'attaque
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < 2; ++k)
            {
                auto& a = bloomAp[c][(size_t) k];
                a.len = jlimit (1, (int) a.b.size(), (int) ((k == 0 ? 41.0f : 67.0f) * (c == 0 ? 1.0f : 1.09f) * (0.45f + 0.55f * size01) * 0.001f * sr));
                if (a.pos >= a.len) a.pos = 0;
            }
        gains = true;
    }
    if (gains || s.decay != curDecay || s.bassmult != curBass || s.xover != curXover || s.damp != curDamp)
    {
        curDecay = s.decay;
        curBass = s.bassmult;
        curXover = s.xover;
        curDamp = s.damp;
        xoverA = onePoleA (s.xover, fs);
        dampA = onePoleA (s.damp, fs);
        for (int i = 0; i < N; ++i)
        {
            auto& l = line[(size_t) i];
            const float Ltot = l.lenT + (float) l.ap.len;
            const auto g = loopGains (Ltot, fs, s.decay, s.bassmult, d.hiRatio);
            l.gLow = g.gLow;
            l.gMid = g.gMid;
            l.hiKeep = g.hiKeep;
        }
    }
    if (s.diffusion != curDiff)
    {
        curDiff = s.diffusion;
        const float k = s.diffusion * 0.01f;
        apG = 0.18f + 0.5f * k;
        inApG = 0.12f + 0.63f * k * (curSpace == 2 ? 1.1f : 1.0f);
    }
    if (s.modrate != curRate || s.moddepth != curDepth || s.era != curEra)
    {
        curRate = s.modrate;
        curDepth = s.moddepth;
        const float eraMod = s.era == 1 ? 1.6f : s.era == 2 ? 0.7f : 1.0f;
        modDepth = s.moddepth * 0.01f * d.mod * eraMod * 0.0011f * sr;
        for (int i = 0; i < N; ++i)
        {
            auto& l = line[(size_t) i];
            const float f = s.modrate * (0.71f + 0.083f * (float) i) * (i % 2 == 0 ? 1.0f : 0.93f);
            const float a = MathConstants<float>::twoPi * f / sr;
            l.cr = std::cos (a);
            l.sr = std::sin (a);
            if (! primed)
            {
                l.c = std::cos ((float) i * 0.785f);
                l.s = std::sin ((float) i * 0.785f);
            }
        }
    }
    if (s.era != curEra)
    {
        curEra = s.era;
        const float fc = s.era == 1 ? 13000.0f : 9500.0f;
        for (int c = 0; c < 2; ++c)
        {
            eraIn[c].set (fc, sr, 0.6f);
            eraOut[c].set (fc, sr, 0.6f);
        }
    }
    if (s.lowcut != curLowcut || s.highcut != curHighcut)
    {
        curLowcut = s.lowcut;
        curHighcut = s.highcut;
        for (int c = 0; c < 2; ++c)
        {
            wetLo[c].set (s.lowcut, sr);
            wetHi[c].set (s.highcut, sr);
        }
    }
    shHp.set (180.0f, sr);
}

inline float Engine::shiftPitch (float x, float ratio)
{
    shBuf[(size_t) shPos] = x;
    shPh += (1.0f - ratio) / (float) shWin;
    shPh -= std::floor (shPh);
    float y = 0;
    for (int k = 0; k < 2; ++k)
    {
        float ph = shPh + 0.5f * (float) k;
        ph -= std::floor (ph);
        const float d = 2.0f + ph * (float) shWin;
        const float pos = (float) shPos - d;
        const float fl = std::floor (pos);
        const int i = (int) fl;
        const float t = pos - fl;
        const float a = shBuf[(size_t) (i & shMask)], b = shBuf[(size_t) ((i + 1) & shMask)];
        const float sn = std::sin (MathConstants<float>::pi * ph);
        y += (a + t * (b - a)) * sn * sn;
    }
    shPos = (shPos + 1) & shMask;
    return y;
}

// ---------------------------------------------------------------------------------------------------------------
void Engine::process (AudioBuffer<float>& buffer, const Snapshot& s)
{
    const auto t0 = Time::getHighResolutionTicks();
    const int n = buffer.getNumSamples();
    const int nc = jmin (2, buffer.getNumChannels());
    if (nc == 0 || line[0].buf.empty()) return;
    float* L = buffer.getWritePointer (0);
    float* R = nc > 1 ? buffer.getWritePointer (1) : nullptr;
    const float sr = (float) fs;

    configure (s);
    if (! primed)
    {
        preCur = preDelayMs (s) * 0.001f * sr;
        primed = true;
    }
    const float preT = jlimit (0.0f, (float) (pSize - 4) - 0.2f * sr, preDelayMs (s) * 0.001f * sr);
    const float preK = 1.0f - std::exp (-1.0f / (0.04f * sr));
    const float lenK = 1.0f - std::exp (-1.0f / (0.08f * sr));
    const float erLevel = s.early * 0.01f;
    const bool useEr = erLevel > 0.001f && ! erIdx[0].empty();
    const float bloom = s.bloom * 0.01f;
    const bool useBloom = bloom > 0.001f;
    const int era = jlimit (0, 2, s.era);
    const bool useLo = s.lowcut > 20.5f, useHi = s.highcut < 19900.0f;
    const float q = era == 1 ? 8192.0f : 2048.0f, qi = 1.0f / q;
    const float shimTarget = s.shimmer * 0.01f * 0.42f;
    const float ratio = std::pow (2.0f, shimSemis (s.shimpitch) / 12.0f);
    const bool gateOn = s.gate > 0.5f;
    const int gateN = (int) (s.gate * 0.001f * sr);
    const float gateAtk = 1.0f - std::exp (-1.0f / (0.002f * sr)), gateRel = 1.0f - std::exp (-1.0f / (0.03f * sr));
    const float fzTarget = s.freeze ? 1.0f : 0.0f;
    const float fzK = 1.0f - std::exp (-1.0f / (0.05f * sr));
    const float duckAtk = 1.0f - std::exp (-1.0f / (0.003f * sr));
    const float duckRel = 1.0f - std::exp (-1.0f / (s.duckrel * 0.001f * sr));
    const float duckAmt = s.duck * 0.01f;
    const float fastRel = std::exp (-1.0f / (0.03f * sr)), slowK = 1.0f - std::exp (-1.0f / (0.35f * sr));
    const int onsetGap = (int) (0.09 * fs);
    const float inv = 1.0f / (float) jmax (1, n);
    const float inTarget = Decibels::decibelsToGain (s.in), outTarget = Decibels::decibelsToGain (s.out);
    const float m = s.mix * 0.01f;
    const float dryTarget = s.wetonly ? 0.0f : jmin (1.0f, 2.0f * (1.0f - m));
    const float wetTarget = s.wetonly ? 1.0f : jmin (1.0f, 2.0f * m);
    const float widthK = s.width * 0.01f;
    const float fadeStep = 1.0f / (0.015f * sr);
    const float lateG = 0.62f, injG = 0.55f;
    if (snapGains)
    {
        inG = inTarget;
        outG = outTarget;
        dryG = dryTarget;
        wetG = wetTarget;
        fz = fzTarget;
        shimG = shimTarget;
        snapGains = false;
    }
    const float inStep = (inTarget - inG) * inv, outStep = (outTarget - outG) * inv;
    const float dryStep = (dryTarget - dryG) * inv, wetStep = (wetTarget - wetG) * inv, shimStep = (shimTarget - shimG) * inv;
    const bool useShim = shimG > 1.0e-4f || shimTarget > 1.0e-4f;

    float inPk = 0, wetPk = 0, grMax = 0;
    float o[N], v[N];
    float lastMono = 0;
    for (int i = 0; i < n; ++i)
    {
        inG += inStep;
        outG += outStep;
        dryG += dryStep;
        wetG += wetStep;
        shimG += shimStep;
        fz += fzK * (fzTarget - fz);
        if (pendingSpace >= 0) spaceFade = jmax (0.0f, spaceFade - fadeStep);
        else if (spaceFade < 1.0f) spaceFade = jmin (1.0f, spaceFade + fadeStep);

        const float dl = L[i], dr = R != nullptr ? R[i] : L[i];
        const float in0 = dl * inG, in1 = dr * inG;

        // --- l'entree : transitoires (pour la face), ducking, gate ---
        const float a = jmax (std::abs (in0), std::abs (in1));
        inPk = jmax (inPk, a);
        fastEnv = a > fastEnv ? a : fastEnv * fastRel;
        slowEnv += slowK * (fastEnv - slowEnv);
        if (++sinceOnset > onsetGap && fastEnv > 0.02f && fastEnv > slowEnv * 1.9f + 0.006f)
        {
            sinceOnset = 0;
            meters.onsetLevel = fastEnv;
            meters.onsetAt = sampleCounter + i;
            meters.onsetCount.fetch_add (1);
        }
        float gr = 0;
        if (duckAmt > 0.0f)
        {
            duckEnv += (a > duckEnv ? duckAtk : duckRel) * (a - duckEnv);
            gr = duckAmt * jlimit (0.0f, 1.0f, duckEnv * 4.0f);
            grMax = jmax (grMax, gr);
        }
        if (gateOn)
        {
            sinceLoud = fastEnv > 0.012f ? 0 : jmin (sinceLoud + 1, 1 << 30);
            const float gt = sinceLoud < gateN ? 1.0f : 0.0f;
            gateG += (gt > gateG ? gateAtk : gateRel) * (gt - gateG);
        }
        else
            gateG += gateAtk * (1.0f - gateG);

        // --- le pre-delay et les reflexions precoces ---
        const float keepIn = 1.0f - fz;
        pre[0][(size_t) pw] = in0 * keepIn;
        pre[1][(size_t) pw] = in1 * keepIn;
        preCur += preK * (preT - preCur);
        const float pp = (float) pw - preCur;
        const float pfl = std::floor (pp);
        const int pi = (int) pfl;
        const float pt = pp - pfl;
        float p[2], er[2] = { 0, 0 };
        for (int c = 0; c < 2; ++c)
        {
            const float* b = pre[c].data();
            const float x0 = b[pi & pMask], x1 = b[(pi + 1) & pMask];
            p[c] = x0 + pt * (x1 - x0);
            if (useEr)
            {
                float e = 0;
                const auto& idx = erIdx[c];
                const auto& gg = erGain[c];
                for (size_t k = 0; k < idx.size(); ++k) e += gg[k] * b[(pi - idx[k]) & pMask];
                er[c] = e * erLevel;
            }
        }
        pw = (pw + 1) & pMask;
        if (era > 0)
            for (int c = 0; c < 2; ++c)
            {
                float lp, hp;
                eraIn[c].tick (p[c], lp, hp);
                p[c] = lp;
            }

        // --- la diffusion d'entree, le bloom, le shimmer ---
        for (int c = 0; c < 2; ++c)
        {
            float x = p[c];
            for (auto& ap : inAp[c]) x = ap.tick (x, inApG);
            if (useBloom)
            {
                const float b2 = bloomAp[c][1].tick (bloomAp[c][0].tick (x, 0.72f), 0.68f);
                x = x * (1.0f - 0.85f * bloom) + b2 * bloom * 1.1f;
            }
            p[c] = x;
        }
        if (useShim)
        {
            float lp, hp;
            shHp.tick (shiftPitch (lastMono, ratio), lp, hp);
            const float sh = softClip (hp * 1.6f) * shimG;
            p[0] += sh;
            p[1] += sh;
        }

        // --- le reseau : lecture modulee, passe-tout, decroissance par bandes, Hadamard ---
        for (int k = 0; k < N; ++k)
        {
            auto& l = line[(size_t) k];
            l.len += lenK * (l.lenT - l.len);
            const float c0 = l.c * l.cr - l.s * l.sr, s0 = l.s * l.cr + l.c * l.sr;
            l.c = c0;
            l.s = s0;
            const float d = jlimit (2.0f, (float) (lSize - 4), l.len + modDepth * (1.0f + s0));
            const float pos = (float) w - d;
            const float fl = std::floor (pos);
            const int ii = (int) fl;
            const float t = pos - fl;
            const float x0 = l.buf[(size_t) (ii & lMask)], x1 = l.buf[(size_t) ((ii + 1) & lMask)];
            float x = l.ap.tick (x0 + t * (x1 - x0), apG);
            o[k] = x;
            // la decroissance : sous CROSSOVER, au milieu, au-dessus de HIGH DAMP ; FREEZE ramene tout a 1
            l.lpX = x + xoverA * (l.lpX - x);
            const float gLo = l.gLow + fz * (1.0f - l.gLow), gMi = l.gMid + fz * (1.0f - l.gMid), hk = l.hiKeep + fz * (1.0f - l.hiKeep);
            x = gLo * l.lpX + gMi * (x - l.lpX);
            l.lpD = x + dampA * (l.lpD - x);
            v[k] = l.lpD + hk * (x - l.lpD);
        }
        hadamard8 (v);
        for (int k = 0; k < N; ++k)
        {
            auto& l = line[(size_t) k];
            l.buf[(size_t) w] = flush (v[k] + kInjSign[k] * p[k & 1] * injG);
        }
        w = (w + 1) & lMask;

        // --- la sortie ---
        float wl = 0, wr = 0;
        for (int k = 0; k < N; ++k)
        {
            wl += kOutL[k] * o[k];
            wr += kOutR[k] * o[k];
        }
        wl *= lateG * 0.35355339f;
        wr *= lateG * 0.35355339f;
        lastMono = 0.5f * (wl + wr);
        wl += er[0];
        wr += er[1];
        if (era > 0)
        {
            float lp, hp;
            eraOut[0].tick (wl, lp, hp);
            wl = std::round (lp * q) * qi;
            eraOut[1].tick (wr, lp, hp);
            wr = std::round (lp * q) * qi;
        }
        if (useLo)
        {
            float lp, hp;
            wetLo[0].tick (wl, lp, hp);
            wl = hp;
            wetLo[1].tick (wr, lp, hp);
            wr = hp;
        }
        if (useHi)
        {
            float lp, hp;
            wetHi[0].tick (wl, lp, hp);
            wl = lp;
            wetHi[1].tick (wr, lp, hp);
            wr = lp;
        }
        const float g = (1.0f - gr) * gateG * spaceFade;
        wl *= g;
        wr *= g;
        const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * widthK;
        wl = mid + side;
        wr = mid - side;
        wetPk = jmax (wetPk, jmax (std::abs (wl), std::abs (wr)));
        envAcc[0] = jmax (envAcc[0], std::abs (wl));
        envAcc[1] = jmax (envAcc[1], std::abs (wr));
        envAcc[2] = jmax (envAcc[2], a);
        if (++envCnt >= Meters::kEnvStep)
        {
            const int64_t k = meters.envWritten.load (std::memory_order_relaxed);
            const auto idx = (size_t) (k & (Meters::kEnvSize - 1));
            meters.envL[idx].store (envAcc[0], std::memory_order_relaxed);
            meters.envR[idx].store (envAcc[1], std::memory_order_relaxed);
            meters.envIn[idx].store (envAcc[2], std::memory_order_relaxed);
            meters.envWritten.store (k + 1, std::memory_order_release);
            envAcc[0] = envAcc[1] = envAcc[2] = 0;
            envCnt = 0;
        }
        if (R != nullptr)
        {
            L[i] = (dl * dryG + wl * wetG) * outG;
            R[i] = (dr * dryG + wr * wetG) * outG;
        }
        else
            L[i] = (dl * dryG + 0.5f * (wl + wr) * wetG) * outG;
    }
    sampleCounter += n;
    // les oscillateurs : remis sur le cercle (l'arrondi les ferait deriver)
    for (auto& l : line)
    {
        const float k = 1.0f / std::sqrt (jmax (1.0e-12f, l.c * l.c + l.s * l.s));
        l.c *= k;
        l.s *= k;
    }

    meters.preMs = preCur / sr * 1000.0f;
    meters.freeze = fz;
    meters.duckGr = grMax;
    meters.gateG = gateG;
    meters.inPeak = jmax (inPk, meters.inPeak.load() * 0.9f);
    meters.wetPeak = jmax (wetPk, meters.wetPeak.load() * 0.9f);
    const double secs = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - t0);
    const float load = (float) (secs / ((double) n / fs));
    meters.cpu = meters.cpu.load() * 0.95f + load * 0.05f;
}
} // namespace mmverb
