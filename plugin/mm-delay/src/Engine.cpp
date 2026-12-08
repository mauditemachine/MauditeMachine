#include "Engine.h"

namespace mmdelay
{
using namespace juce;

namespace
{
// tanh rationnelle (assez juste jusqu'a |x| = 3, bornee a +/- 1 au-dela)
inline float softClip (float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
inline float hermite (float xm1, float x0, float x1, float x2, float t)
{
    const float c = (x1 - xm1) * 0.5f;
    const float v = x0 - x1;
    const float w = c + v;
    const float a = w + v + (x2 - x0) * 0.5f;
    const float b = w + a;
    return ((a * t - b) * t + c) * t + x0;
}
inline float flush (float x) { return std::abs (x) < 1.0e-15f ? 0.0f : x; }
} // namespace

void Engine::targetTimes (const Snapshot& s, float& msL, float& msR)
{
    const double beatMs = 60000.0 / jlimit (20.0, 400.0, s.bpm);
    msL = s.sync ? (float) (divBeats (s.divl) * beatMs) : s.timel;
    if (s.link || s.mode == 3) msR = msL;
    else msR = s.sync ? (float) (divBeats (s.divr) * beatMs) : s.timer;
    msR += s.offset;
    msL = jlimit (1.0f, kMaxDelayMs, msL);
    msR = jlimit (1.0f, kMaxDelayMs, msR);
}

void Engine::prepare (double sampleRate, int)
{
    fs = sampleRate > 0 ? sampleRate : 48000.0;
    meters.sampleRate = fs;
    size = nextPowerOfTwo ((int) std::ceil (fs * 9.0));
    mask = size - 1;
    pSize = nextPowerOfTwo ((int) std::ceil (fs * 0.2));
    pMask = pSize - 1;
    pWin = (int) (fs * 0.06);
    static const float apMs[2][4] = { { 4.77f, 6.93f, 9.71f, 13.37f }, { 5.11f, 7.41f, 10.27f, 14.03f } };
    for (int c = 0; c < 2; ++c)
    {
        auto& C = ch[(size_t) c];
        C.buf.assign ((size_t) size, 0.0f);
        C.pbuf.assign ((size_t) pSize, 0.0f);
        for (int k = 0; k < 4; ++k)
        {
            auto& a = C.ap[(size_t) k];
            a.len = jmax (1, (int) (apMs[c][k] * 0.001 * fs));
            a.b.assign ((size_t) a.len, 0.0f);
            a.pos = 0;
        }
    }
    reset();
}

void Engine::reset()
{
    for (auto& C : ch)
    {
        std::fill (C.buf.begin(), C.buf.end(), 0.0f);
        std::fill (C.pbuf.begin(), C.pbuf.end(), 0.0f);
        for (auto& a : C.ap) std::fill (a.b.begin(), a.b.end(), 0.0f);
        C.lo.clear();
        C.hi.clear();
        C.bbdIn.clear();
        C.bbdOut.clear();
        C.tapeLp.z = 0;
        C.held = 0;
        C.holdCnt = 0;
        C.revPh = 0;
        C.pph = 0;
        C.ppos = 0;
        C.y = 0;
        C.dropout = C.dropTarget = 1;
    }
    w = 0;
    sampleCounter = 0;
    envCnt = 0;
    envAcc[0] = envAcc[1] = envAcc[2] = 0;
    meters.envWritten = 0;
    for (auto& e : meters.envL) e = 0;
    for (auto& e : meters.envR) e = 0;
    for (auto& e : meters.envIn) e = 0;
    duckEnv = fastEnv = slowEnv = 0;
    fz = 0;
    primed = false;
    snapGains = true;
}

inline float Engine::readAt (const Chan& c, float d) const
{
    d = jlimit (3.0f, (float) (size - 4), d);
    const float pos = (float) w - d;
    const float fl = std::floor (pos);
    const int i = (int) fl;
    const float t = pos - fl;
    const float* b = c.buf.data();
    return hermite (b[(i - 1) & mask], b[i & mask], b[(i + 1) & mask], b[(i + 2) & mask], t);
}

inline float Engine::shiftPitch (Chan& c, float x, float ratio)
{
    c.pbuf[(size_t) c.ppos] = x;
    c.pph += (1.0f - ratio) / (float) pWin;
    c.pph -= std::floor (c.pph);
    float y = 0;
    for (int k = 0; k < 2; ++k)
    {
        float ph = c.pph + 0.5f * (float) k;
        ph -= std::floor (ph);
        const float d = 2.0f + ph * (float) pWin;
        const float pos = (float) c.ppos - d;
        const float fl = std::floor (pos);
        const int i = (int) fl;
        const float t = pos - fl;
        const float a = c.pbuf[(size_t) (i & pMask)], b = c.pbuf[(size_t) ((i + 1) & pMask)];
        const float s = std::sin (MathConstants<float>::pi * ph);
        y += (a + t * (b - a)) * s * s;
    }
    c.ppos = (c.ppos + 1) & pMask;
    return y;
}

void Engine::process (AudioBuffer<float>& buffer, const Snapshot& s)
{
    const auto t0 = Time::getHighResolutionTicks();
    const int n = buffer.getNumSamples();
    const int nc = jmin (2, buffer.getNumChannels());
    if (nc == 0 || ch[0].buf.empty()) return;
    float* L = buffer.getWritePointer (0);
    float* R = nc > 1 ? buffer.getWritePointer (1) : nullptr;
    const float sr = (float) fs;

    // --- les cibles du bloc ---
    float msT[2];
    targetTimes (s, msT[0], msT[1]);
    float dT[2] = { msT[0] * 0.001f * sr, msT[1] * 0.001f * sr };
    if (! primed)
    {
        for (int c = 0; c < 2; ++c)
        {
            ch[(size_t) c].dCur = ch[(size_t) c].dA = ch[(size_t) c].dB = dT[c];
            ch[(size_t) c].xf = 1;
        }
        primed = true;
    }
    const int engine = jlimit (0, 4, s.engine);
    const int mode = jlimit (0, 3, s.mode);
    const bool glide = engine == 1 || engine == 2 || engine == 3;
    const float glideK = 1.0f - std::exp (-1.0f / (0.16f * sr));
    const float xfStep = 1.0f / (0.045f * sr);

    for (auto& C : ch)
    {
        C.lo.set (s.lowcut, sr);
        C.hi.set (s.highcut, sr);
        C.tapeLp.set (engine == 2 ? 6500.0f : 11500.0f, sr);
        C.bbdIn.set (3600.0f, sr, 0.6f);
        C.bbdOut.set (3200.0f, sr, 0.6f);
    }
    // LOW CUT au minimum, HIGH CUT au maximum : les filtres sortent de la boucle
    const bool useLo = s.lowcut > 20.5f, useHi = s.highcut < 19900.0f;
    const float g = 1.0f + s.drive * (engine == 0 ? 0.35f : 0.6f);
    const float bias = engine == 1 || engine == 2 ? 0.18f : 0.0f;
    const float biasOut = softClip (bias);
    const float satNorm = 1.0f / g;
    const float wowScale = engine == 2 ? 1.8f : engine == 3 ? 0.7f : 1.0f;
    const float wowDepth = s.wow * 0.01f * 0.004f * sr * wowScale;
    const float flutDepth = s.flutter * 0.01f * 0.00035f * sr * (engine == 2 ? 1.6f : 1.0f);
    const float chorDepth = s.moddepth * 0.01f * 0.003f * sr + (engine == 3 ? 0.0002f * sr : 0.0f);
    const double wowInc = (engine == 2 ? 0.37 : 0.52) / fs, flutInc = 7.3 / fs, flut2Inc = 12.1 / fs, chorInc = s.modrate / fs;
    const bool diffuse = s.diffuse > 0.05f;
    const float apG = 0.72f * s.diffuse * 0.01f;
    const bool pitch = std::abs (s.pitch) > 0.01f;
    const float ratio = std::pow (2.0f, s.pitch / 12.0f);
    const int holdN = jmax (1, (int) std::round (fs / 12000.0));
    const float noiseAmt = engine == 2 ? 0.0005f : engine == 3 ? 0.00025f : 0.0f;
    bool heads[3] = { s.head[0], s.head[1], s.head[2] };
    int nHeads = (int) heads[0] + (int) heads[1] + (int) heads[2];
    if (nHeads == 0) { heads[2] = true; nHeads = 1; }
    const float headOut = 1.0f / std::sqrt ((float) nHeads), headFb = 1.0f / (float) nHeads;

    const float fbTarget = s.fb * 0.01f;
    const float inTarget = Decibels::decibelsToGain (s.in);
    const float outTarget = Decibels::decibelsToGain (s.out);
    const float m = s.mix * 0.01f;
    const float dryTarget = s.wetonly ? 0.0f : jmin (1.0f, 2.0f * (1.0f - m));
    const float wetTarget = s.wetonly ? 1.0f : jmin (1.0f, 2.0f * m);
    const float widthK = s.width * 0.01f;
    const float fzTarget = s.freeze ? 1.0f : 0.0f;
    const float fzK = 1.0f - std::exp (-1.0f / (0.03f * sr));
    const float duckAtk = 1.0f - std::exp (-1.0f / (0.002f * sr));
    const float duckRel = 1.0f - std::exp (-1.0f / (s.duckrel * 0.001f * sr));
    const float duckAmt = s.duck * 0.01f;
    const float fastRel = std::exp (-1.0f / (0.03f * sr)), slowK = 1.0f - std::exp (-1.0f / (0.35f * sr));
    const int onsetGap = (int) (0.09 * fs);
    const float inv = 1.0f / (float) jmax (1, n);
    if (snapGains)
    {
        fbG = fbTarget;
        inG = inTarget;
        outG = outTarget;
        dryG = dryTarget;
        wetG = wetTarget;
        fz = fzTarget;
        snapGains = false;
    }
    const float fbStep = (fbTarget - fbG) * inv, inStep = (inTarget - inG) * inv, outStep = (outTarget - outG) * inv;
    const float dryStep = (dryTarget - dryG) * inv, wetStep = (wetTarget - wetG) * inv;

    float inPk = 0, wetPk = 0, grMax = 0;
    float y[2] = { 0, 0 }, yfb[2] = { 0, 0 };
    for (int i = 0; i < n; ++i)
    {
        fbG += fbStep;
        inG += inStep;
        outG += outStep;
        dryG += dryStep;
        wetG += wetStep;
        const float dl = L[i], dr = R != nullptr ? R[i] : L[i];
        const float in[2] = { dl * inG, dr * inG };

        // --- l'entree : transitoires (pour la face) et ducking ---
        const float a = jmax (std::abs (in[0]), std::abs (in[1]));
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
        duckEnv += (a > duckEnv ? duckAtk : duckRel) * (a - duckEnv);
        const float gr = duckAmt * jlimit (0.0f, 1.0f, duckEnv * 4.0f);
        grMax = jmax (grMax, gr);

        // --- la modulation : wow (lent + derive), flutter, chorus ---
        wowPh += wowInc;
        if (wowPh >= 1) wowPh -= 1;
        flutPh += flutInc;
        if (flutPh >= 1) flutPh -= 1;
        flut2Ph += flut2Inc;
        if (flut2Ph >= 1) flut2Ph -= 1;
        chorPh += chorInc;
        if (chorPh >= 1) chorPh -= 1;
        if (++driftCnt >= 2048)
        {
            driftCnt = 0;
            driftT[0] = rnd.nextFloat() * 2 - 1;
            driftT[1] = rnd.nextFloat() * 2 - 1;
        }
        driftV[0] += 0.0004f * (driftT[0] - driftV[0]);
        const float wow = 0.75f * std::sin (MathConstants<float>::twoPi * (float) wowPh) + 0.25f * driftV[0] * (engine == 2 ? 2.0f : 1.0f);
        const float flut = 0.7f * std::sin (MathConstants<float>::twoPi * (float) flutPh) + 0.3f * std::sin (MathConstants<float>::twoPi * (float) flut2Ph);
        const float common = wowDepth * (1.0f + wow) + flutDepth * (1.0f + flut);
        const float chor = std::sin (MathConstants<float>::twoPi * (float) chorPh);
        const float chorR = std::cos (MathConstants<float>::twoPi * (float) chorPh);
        fz += fzK * (fzTarget - fz);

        // --- la lecture ---
        for (int c = 0; c < 2; ++c)
        {
            auto& C = ch[(size_t) c];
            C.dCur += glideK * (dT[c] - C.dCur);
            if (C.xf >= 1.0f && std::abs (dT[c] - C.dB) > 1.0f) { C.dA = C.dB; C.dB = dT[c]; C.xf = 0; }
            if (C.xf < 1.0f) { C.xf += xfStep; if (C.xf >= 1.0f) { C.xf = 1.0f; C.dA = C.dB; } }
            const float mod = common + chorDepth * (1.0f + (c == 0 ? chor : chorR));
            float out, outFb;
            if (s.reverse)
            {
                const float Lr = jmax (64.0f, glide ? C.dCur : C.dB);
                C.revPh += 1.0f;
                if (C.revPh >= Lr) C.revPh = std::fmod (C.revPh, Lr);
                out = 0;
                for (int k = 0; k < 2; ++k)
                {
                    float p = C.revPh + 0.5f * Lr * (float) k;
                    if (p >= Lr) p -= Lr;
                    const float sn = std::sin (MathConstants<float>::pi * p / Lr);
                    out += readAt (C, 2.0f * p + 3.0f + mod) * sn * sn;
                }
                outFb = out;
            }
            else if (mode == 3)
            {
                const float D = glide ? C.dCur : C.dB;
                float sum = 0;
                for (int k = 0; k < 3; ++k)
                    if (heads[k]) sum += readAt (C, D * (float) (k + 1) / 3.0f + mod);
                out = sum * headOut;
                outFb = sum * headFb;
            }
            else if (glide)
                out = outFb = readAt (C, C.dCur + mod);
            else if (C.xf < 1.0f)
            {
                const float xa = std::cos (C.xf * MathConstants<float>::halfPi), xb = std::sin (C.xf * MathConstants<float>::halfPi);
                out = outFb = readAt (C, C.dA + mod) * xa + readAt (C, C.dB + mod) * xb;
            }
            else
                out = outFb = readAt (C, C.dB + mod);
            if (engine == 2)
            {
                // OLD TAPE : des pertes de niveau de temps en temps (bande usee)
                if (rnd.nextInt (24000) == 0) C.dropTarget = 0.35f + 0.4f * rnd.nextFloat();
                C.dropTarget += 0.00008f * (1.0f - C.dropTarget);
                C.dropout += 0.002f * (C.dropTarget - C.dropout);
                out *= C.dropout;
                outFb *= C.dropout;
            }
            y[c] = out;
            yfb[c] = outFb;
        }

        // --- l'ecriture : entree + retour, diffusion, filtres, couleur, saturation, pitch ---
        for (int c = 0; c < 2; ++c)
        {
            auto& C = ch[(size_t) c];
            const float fbSrc = mode == 1 || mode == 2 ? yfb[1 - c] : yfb[c];
            const float inp = mode == 1 ? (c == 0 ? 0.5f * (in[0] + in[1]) : 0.0f) : in[c];
            float x = inp + fbSrc * fbG;
            if (diffuse)
                for (auto& ap : C.ap) x = ap.tick (x, apG);
            float lp, hp;
            if (useLo)
            {
                C.lo.tick (x, lp, hp);
                x = hp;
            }
            if (useHi)
            {
                C.hi.tick (x, lp, hp);
                x = lp;
            }
            switch (engine)
            {
                case 1:
                case 2:
                    x = C.tapeLp.lp (x);
                    x = (softClip (x * g + bias) - biasOut) * satNorm;
                    if (noiseAmt > 0) x += (rnd.nextFloat() * 2 - 1) * noiseAmt;
                    break;
                case 3:
                {
                    float l2, h2;
                    C.bbdIn.tick (x, l2, h2);
                    x = softClip (l2 * g * 0.8f) * satNorm * 1.25f + (rnd.nextFloat() * 2 - 1) * noiseAmt;
                    C.bbdOut.tick (x, l2, h2);
                    x = l2;
                    break;
                }
                case 4:
                    if (--C.holdCnt <= 0)
                    {
                        C.holdCnt = holdN;
                        C.held = std::round (softClip (x * g) * satNorm * 2048.0f) / 2048.0f;
                    }
                    x = C.held;
                    break;
                default:
                    x = softClip (x * g) * satNorm;
                    break;
            }
            if (pitch) x = shiftPitch (C, x, ratio);
            // FREEZE : la boucle tourne sur elle-meme, sans entree ni traitement
            const float wv = x * (1.0f - fz) + y[c] * fz;
            C.buf[(size_t) w] = flush (wv);
        }
        w = (w + 1) & mask;

        // --- la sortie ---
        const float dg = 1.0f - gr;
        float wl = y[0] * dg, wr = y[1] * dg;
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
        if (i == n - 1)
        {
            meters.wowNow = wow;
            meters.flutNow = flut;
            meters.chorNow = chor;
        }
    }
    sampleCounter += n;

    for (int c = 0; c < 2; ++c)
        meters.delayMs[c] = (glide ? ch[(size_t) c].dCur : ch[(size_t) c].dB) / sr * 1000.0f;
    meters.freeze = fz;
    meters.duckGr = grMax;
    meters.inPeak = jmax (inPk, meters.inPeak.load() * 0.9f);
    meters.wetPeak = jmax (wetPk, meters.wetPeak.load() * 0.9f);
    const double secs = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - t0);
    const float load = (float) (secs / ((double) n / fs));
    meters.cpu = meters.cpu.load() * 0.95f + load * 0.05f;
}
} // namespace mmdelay
