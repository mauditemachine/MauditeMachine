#include "Engine.h"

namespace mmfilter
{
using namespace juce;
using cf = std::complex<float>;

namespace
{
inline float sat (float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
inline float satT (float x, float t) { return t * sat (x / t); }
inline float lerp (float a, float b, float t) { return a + (b - a) * t; }
inline float frac (double x) { return (float) (x - std::floor (x)); }

// Les Q des etages en cascade (Butterworth) ; la resonance agit sur le dernier
const float kQ12[] = { 0.7071f };
const float kQ24[] = { 0.5412f, 1.3066f };
const float kQ48[] = { 0.5098f, 0.6013f, 0.9000f, 2.5629f };
inline int stagesOf (int slope) { return slope <= 1 ? 1 : slope == 2 ? 2 : 4; }
inline float butterQ (int slope, int i) { return slope <= 1 ? kQ12[0] : slope == 2 ? kQ24[i] : kQ48[i]; }
inline float qMax (int circuit) { return circuit == Warm ? 30.0f : circuit == Scream ? 80.0f : 25.0f; }
inline float lastQ (float qb, int circuit, float r) { return qb * std::pow (jmax (1.0f, qMax (circuit) / qb), std::pow (jlimit (0.0f, 1.0f, r), 1.3f)); }

// Les formants des voyelles (A E I O U) : frequences et niveaux
const float kVowF[5][3] = { { 650, 1080, 2650 }, { 400, 1700, 2600 }, { 290, 1870, 2800 }, { 400, 800, 2600 }, { 350, 600, 2700 } };
const float kVowG[5][3] = { { 1.0f, 0.50f, 0.45f }, { 1.0f, 0.20f, 0.25f }, { 1.0f, 0.18f, 0.12f }, { 1.0f, 0.32f, 0.25f }, { 1.0f, 0.10f, 0.14f } };

// La reponse d'un etage SVF (prototype analogique)
cf svfH (cf s, float q, int mode, float m)
{
    const cf den = s * s + s / q + 1.0f;
    const cf lp = 1.0f / den, bp = (s / q) / den, hp = s * s / den;
    switch (mode)
    {
        case LowPass: return lp;
        case HighPass: return hp;
        case BandPass: return bp;
        case Notch: return 1.0f - bp;
        default: return m < 0.5f ? lp + (bp - lp) * (2 * m) : bp + (hp - bp) * (2 * m - 1);
    }
}
float djRes (float res01, float pos) { return jlimit (0.0f, 1.0f, res01 * std::sqrt (std::abs (pos)) + 0.3f * pos * pos); }
} // namespace

// ---------------------------------------------------------------------------------------------------------------
float Engine::stageQ (int circuit, float res01) { return lastQ (0.7071f, circuit, res01); }

float Engine::djFreq (float pos, bool& highPass)
{
    highPass = pos > 0;
    return highPass ? 20.0f * std::pow (2.0f, pos * 8.6f) : 20000.0f * std::pow (2.0f, pos * 8.0f);
}

void Engine::vowelFormants (float m, float shift, float f[3], float g[3])
{
    const float p = jlimit (0.0f, 3.999f, m * 4.0f);
    const int i = (int) p;
    const float t = p - (float) i;
    for (int k = 0; k < 3; ++k)
    {
        f[k] = jlimit (60.0f, 18000.0f, lerp (kVowF[i][k], kVowF[i + 1][k], t) * shift);
        g[k] = lerp (kVowG[i][k], kVowG[i + 1][k], t);
    }
}

double Engine::lfoHz (const Snapshot& s)
{
    const double bps = jlimit (20.0, 400.0, s.bpm) / 60.0;
    switch ((int) s.lfomode)
    {
        case ModeTime: return 1.0 / jmax (0.001f, s.lfotime);
        case ModeSync: return bps / divBeats ((int) s.lfosync);
        case Mode16th: return bps / (jmax (1.0f, s.lfo16) * 0.25);
        default: return s.lforate;
    }
}

float Engine::lfoShape (int wave, float m, float ph, float prev, float next)
{
    ph = ph - std::floor (ph);
    switch (wave)
    {
        case Sine:
        {
            const float v = std::sin (MathConstants<float>::twoPi * ph);
            return m < 0.001f ? v : (v < 0 ? -1.0f : 1.0f) * std::pow (std::abs (v), 1.0f / (1.0f + 5.0f * m));
        }
        case Triangle:
        {
            const float p = 0.5f + 0.49f * m;
            const float t = ph + p * 0.5f - std::floor (ph + p * 0.5f);
            return t < p ? -1.0f + 2.0f * t / p : 1.0f - 2.0f * (t - p) / (1.0f - p);
        }
        case Saw: return 1.0f - 2.0f * std::pow (ph, 1.0f / (1.0f + 4.0f * m));
        case Square: return ph < 0.5f - 0.45f * m ? 1.0f : -1.0f;
        case RampUp: return std::pow (ph, 1.0f + 4.0f * m);
        case RampDown: return 1.0f - std::pow (ph, 1.0f + 4.0f * m);
        case Wander:
        {
            const float t = jlimit (0.0f, 1.0f, ph / (1.0f - 0.9f * m));
            return prev + (next - prev) * t * t * (3.0f - 2.0f * t);
        }
        default:
        {
            const float t = m < 0.001f ? 1.0f : jlimit (0.0f, 1.0f, ph / m);
            return prev + (next - prev) * t;
        }
    }
}

std::complex<float> Engine::response (const Snapshot& s, float fc, float djPos, float f)
{
    const int type = s.itype(), circuit = s.icircuit(), slope = s.islope();
    const float r = s.res * 0.01f, m = s.morph * 0.01f;
    const cf S (0.0f, f / jmax (1.0f, fc));
    switch (type)
    {
        case DJ:
        {
            bool hp;
            const float fr = djFreq (djPos, hp);
            const float rr = djRes (r, djPos);
            const float flp = hp ? 20000.0f : fr, fhp = hp ? fr : 20.0f;
            const cf sl (0.0f, f / flp), sh (0.0f, f / fhp);
            return svfH (sl, kQ24[0], LowPass, 0) * svfH (sl, hp ? kQ24[1] : lastQ (kQ24[1], Clean, rr), LowPass, 0) * svfH (sh, kQ24[0], HighPass, 0)
                   * svfH (sh, hp ? lastQ (kQ24[1], Clean, rr) : kQ24[1], HighPass, 0);
        }
        case Comb:
        {
            const float fb = (0.3f + 0.68f * r) * std::cos (MathConstants<float>::pi * m);
            const cf z = std::polar (1.0f, -MathConstants<float>::twoPi * f / jmax (1.0f, fc));
            return (1.0f - std::abs (fb)) / (1.0f - fb * 0.97f * z);
        }
        case Resample:
        {
            const float x = MathConstants<float>::pi * f / (2.0f * fc);
            return x < 1.0e-4f ? 1.0f : std::abs (std::sin (x) / x);
        }
        case NotchLP:
        {
            const float fn = fc * std::pow (2.0f, -3.0f + 3.0f * m);
            cf h = svfH (cf (0.0f, f / fn), 2.0f, Notch, 0);
            const int sl = jmax (1, slope), n = stagesOf (sl);
            for (int i = 0; i < n; ++i)
                h *= svfH (S, i == n - 1 ? lastQ (butterQ (sl, i), Clean, r) : butterQ (sl, i), LowPass, 0);
            return h;
        }
        case Vowel:
        {
            float ff[3], gg[3];
            vowelFormants (m, shiftOf (fc), ff, gg);
            cf h = 0.0f;
            const float q = 5.0f + 15.0f * r;
            for (int k = 0; k < 3; ++k)
                h += gg[k] * 1.6f * svfH (cf (0.0f, f / ff[k]), q, BandPass, 0);
            return h;
        }
        default: break;
    }
    // LOW PASS, HIGH PASS, BAND PASS, NOTCH, MORPH
    const int mode = type;
    if (circuit == Ladder)
    {
        const float k = ladderK (r);
        const cf H1 = 1.0f / (1.0f + S);
        const cf U = 1.0f / (1.0f + k * H1 * H1 * H1 * H1);
        const cf y1 = U * H1, y2 = y1 * H1, y3 = y2 * H1, y4 = y3 * H1;
        const bool four = slope >= 2;
        const cf lp = (slope == 0 ? y1 : four ? y4 : y2) * (1.0f + 0.5f * k);
        const cf hp = slope == 0 ? U - y1 : four ? U - 4.0f * y1 + 6.0f * y2 - 4.0f * y3 + y4 : U - 2.0f * y1 + y2;
        const cf bp = four ? 4.0f * (y2 - 2.0f * y3 + y4) : 2.0f * (y1 - y2);
        cf h;
        switch (mode)
        {
            case LowPass: h = lp; break;
            case HighPass: h = hp; break;
            case BandPass: h = bp; break;
            case Notch: h = U - bp; break;
            default: h = m < 0.5f ? lp + (bp - lp) * (2 * m) : bp + (hp - bp) * (2 * m - 1); break;
        }
        if (slope == 3)
            for (int i = 0; i < 2; ++i) h *= svfH (S, kQ24[i], mode, m);
        return h;
    }
    if (slope == 0 && (mode == LowPass || mode == HighPass || mode == Morph))
    {
        const cf lp = 1.0f / (1.0f + S), hp = S / (1.0f + S);
        return mode == LowPass ? lp : mode == HighPass ? hp : lp + (hp - lp) * m;
    }
    const int sl = jmax (1, slope), n = stagesOf (sl);
    cf h = 1.0f;
    for (int i = 0; i < n; ++i)
        h *= svfH (S, i == n - 1 ? lastQ (butterQ (sl, i), circuit, r) : butterQ (sl, i), mode, m);
    return h;
}

// ---------------------------------------------------------------------------------------------------------------
void Engine::Chan::clear()
{
    for (auto& x : st) x.clear();
    for (auto& a : dj) for (auto& x : a) x.clear();
    for (auto& x : vw) x.clear();
    nt.clear();
    one = 0;
    lad.clear();
    std::fill (comb.begin(), comb.end(), 0.0f);
    combLp = 0;
    holdV = holdPh = 0;
}

void Engine::prepare (double sampleRate, int block)
{
    fs = sampleRate;
    maxBlock = jmax (16, block);
    int ds = 1;
    while (ds < (int) (fs * 0.6)) ds <<= 1;
    dryMask = ds - 1;
    dryL.assign ((size_t) ds, 0.0f);
    dryR.assign ((size_t) ds, 0.0f);
    pan.prepare (fs);
    shift.prepare (fs);
    meters.sampleRate = fs;
    combSize = 1;
    while (combSize < (int) (fs / 18.0) + 8) combSize <<= 1;
    combMask = combSize - 1;
    for (auto& c : ch)
        c.comb.assign ((size_t) combSize, 0.0f);
    reset();
}

void Engine::reset()
{
    for (auto& c : ch)
    {
        c.clear();
        c.ph = 0;
        c.rPrev = c.rNext = c.shOut = 0;
    }
    ch[0].rNext = nextRandom();
    ch[1].rNext = nextRandom();
    envF = envTarget = envOut = 0;
    attacking = false;
    sz1 = sz2 = 0;
    primed = false;
    fade = 1;
    fadeDir = 0;
    curType = curCircuit = curSlope = -1;
    std::fill (dryL.begin(), dryL.end(), 0.0f);
    std::fill (dryR.begin(), dryR.end(), 0.0f);
    pan.reset();
    shift.reset();
    shWasOn = false;
}

void Engine::configureChan (Chan& c, const Snapshot& s, float fc, float djPos)
{
    const float sr = (float) fs;
    const int type = s.itype(), circuit = s.icircuit(), slope = s.islope();
    const float r = sRes, m = sMorph;
    fc = jlimit (10.0f, sr * 0.47f, fc);
    c.cut = fc;
    c.djPos = djPos;
    switch (type)
    {
        case DJ:
        {
            bool hp;
            const float fr = djFreq (djPos, hp);
            const float rr = djRes (r, djPos);
            const float flp = hp ? 20000.0f : fr, fhp = hp ? fr : 20.0f;
            c.cdj[0][0].set (flp, sr, kQ24[0]);
            c.cdj[0][1].set (flp, sr, hp ? kQ24[1] : lastQ (kQ24[1], Clean, rr));
            c.cdj[1][0].set (fhp, sr, kQ24[0]);
            c.cdj[1][1].set (fhp, sr, hp ? lastQ (kQ24[1], Clean, rr) : kQ24[1]);
            break;
        }
        case Comb:
            c.combD = jlimit (2.0f, (float) (combSize - 4), sr / jmax (18.0f, fc));
            c.combFb = (0.3f + 0.68f * r) * std::cos (MathConstants<float>::pi * m);
            break;
        case Resample: c.rsInc = jmin (1.0f, 2.0f * fc / sr); break;
        case NotchLP:
        {
            c.cnt.set (fc * std::pow (2.0f, -3.0f + 3.0f * m), sr, 2.0f);
            const int sl = jmax (1, slope), n = stagesOf (sl);
            for (int i = 0; i < n; ++i)
                c.c[i].set (fc, sr, i == n - 1 ? lastQ (butterQ (sl, i), Clean, r) : butterQ (sl, i));
            break;
        }
        case Vowel:
        {
            float ff[3];
            vowelFormants (m, shiftOf (fc), ff, c.vwGain);
            for (int k = 0; k < 3; ++k) c.cvw[k].set (ff[k], sr, 5.0f + 15.0f * r);
            break;
        }
        default:
            if (circuit == Ladder)
            {
                const float g = std::tan (MathConstants<float>::pi * fc / sr);
                c.ladG = g / (1.0f + g);
                c.ladK = ladderK (r);
                if (slope == 3)
                    for (int i = 0; i < 2; ++i) c.c[i].set (fc, sr, kQ24[i]);
            }
            else if (slope == 0 && (type == LowPass || type == HighPass || type == Morph))
            {
                const float g = std::tan (MathConstants<float>::pi * fc / sr);
                c.ladG = g / (1.0f + g);
            }
            else
            {
                const int sl = jmax (1, slope), n = stagesOf (sl);
                for (int i = 0; i < n; ++i)
                    c.c[i].set (fc, sr, i == n - 1 ? lastQ (butterQ (sl, i), circuit, r) : butterQ (sl, i));
            }
            break;
    }
}

inline float Engine::tickStageSvf (Svf& st, const SvfC& co, float x, int mode, float m, int circuit)
{
    const float v3 = x - st.ic2;
    float v1 = co.a1 * st.ic1 + co.a2 * v3;
    if (circuit == Scream) v1 = satT (v1, 0.9f);
    const float v2 = st.ic2 + co.g * v1;
    st.ic1 = 2.0f * v1 - st.ic1;
    st.ic2 = 2.0f * v2 - st.ic2;
    if (circuit == Warm) st.ic1 = satT (st.ic1, 1.4f);
    const float bp = co.k * v1;
    switch (mode)
    {
        case LowPass: return v2;
        case HighPass: return x - co.k * v1 - v2;
        case BandPass: return bp;
        case Notch: return x - bp;
        default:
        {
            const float hp = x - co.k * v1 - v2;
            return m < 0.5f ? lerp (v2, bp, 2 * m) : lerp (bp, hp, 2 * m - 1);
        }
    }
}

inline float Engine::tickLadder (Chan& c, float x, int mode, float m, int slope)
{
    auto& s = c.lad.s;
    const float G = c.ladG, k = c.ladK, oG = 1.0f - G;
    const float G2 = G * G, G3 = G2 * G, G4 = G3 * G;
    const float Sg = G3 * oG * s[0] + G2 * oG * s[1] + G * oG * s[2] + oG * s[3];
    float u = (x - k * Sg) / (1.0f + k * G4);
    u = satT (u, 1.3f);
    float y[4], in = u;
    for (int i = 0; i < 4; ++i)
    {
        const float v = (in - s[i]) * G;
        y[i] = v + s[i];
        s[i] = y[i] + v;
        in = y[i];
    }
    const bool four = slope >= 2;
    const float comp = 1.0f + 0.5f * k;
    const float lp = (slope == 0 ? y[0] : four ? y[3] : y[1]) * comp;
    const float hp = slope == 0 ? u - y[0] : four ? u - 4.0f * y[0] + 6.0f * y[1] - 4.0f * y[2] + y[3] : u - 2.0f * y[0] + y[1];
    const float bp = four ? 4.0f * (y[1] - 2.0f * y[2] + y[3]) : 2.0f * (y[0] - y[1]);
    float o;
    switch (mode)
    {
        case LowPass: o = lp; break;
        case HighPass: o = hp; break;
        case BandPass: o = bp; break;
        case Notch: o = u - bp; break;
        default: o = m < 0.5f ? lerp (lp, bp, 2 * m) : lerp (bp, hp, 2 * m - 1); break;
    }
    if (slope == 3)
        for (int i = 0; i < 2; ++i) o = tickStageSvf (c.st[i], c.c[i], o, mode, m, Clean);
    return o;
}

inline float Engine::tickChain (Chan& c, float x, int type, int circuit, int slope, float m)
{
    switch (type)
    {
        case DJ:
        {
            float y = tickStageSvf (c.dj[0][0], c.cdj[0][0], x, LowPass, 0, Clean);
            y = tickStageSvf (c.dj[0][1], c.cdj[0][1], y, LowPass, 0, Clean);
            y = tickStageSvf (c.dj[1][0], c.cdj[1][0], y, HighPass, 0, Clean);
            return tickStageSvf (c.dj[1][1], c.cdj[1][1], y, HighPass, 0, Clean);
        }
        case Comb:
        {
            const float rp = (float) c.cw - c.combD;
            const float rf = std::floor (rp);
            const int i0 = (int) rf & combMask;
            const float t = rp - rf;
            const float d = c.comb[(size_t) i0] + t * (c.comb[(size_t) ((i0 + 1) & combMask)] - c.comb[(size_t) i0]);
            c.combLp += 0.5f * (d - c.combLp); // l'amorti dans la boucle
            const float w = x + c.combFb * 0.97f * c.combLp;
            c.comb[(size_t) c.cw] = satT (w, 4.0f);
            c.cw = (c.cw + 1) & combMask;
            return w * (1.0f - std::abs (c.combFb));
        }
        case Resample:
            c.holdPh += c.rsInc;
            if (c.holdPh >= 1.0f)
            {
                c.holdPh -= 1.0f;
                c.holdV = x;
            }
            return c.holdV;
        case NotchLP:
        {
            float y = tickStageSvf (c.nt, c.cnt, x, Notch, 0, Clean);
            const int n = stagesOf (jmax (1, slope));
            for (int i = 0; i < n; ++i) y = tickStageSvf (c.st[i], c.c[i], y, LowPass, 0, Clean);
            return y;
        }
        case Vowel:
        {
            float y = 0;
            for (int k = 0; k < 3; ++k) y += c.vwGain[k] * tickStageSvf (c.vw[k], c.cvw[k], x, BandPass, 0, Clean);
            return y * 1.6f;
        }
        default: break;
    }
    if (circuit == Ladder) return tickLadder (c, x, type, m, slope);
    if (slope == 0 && (type == LowPass || type == HighPass || type == Morph))
    {
        const float v = (x - c.one) * c.ladG;
        const float lp = v + c.one;
        c.one = lp + v;
        const float hp = x - lp;
        return type == LowPass ? lp : type == HighPass ? hp : lerp (lp, hp, m);
    }
    const int n = stagesOf (jmax (1, slope));
    float y = x;
    for (int i = 0; i < n; ++i) y = tickStageSvf (c.st[i], c.c[i], y, type, m, circuit);
    return y;
}

// ---------------------------------------------------------------------------------------------------------------
void Engine::process (AudioBuffer<float>& buffer, const AudioBuffer<float>* sidechain, const Snapshot& s, const MidiEv* ev, int nev)
{
    const int n = buffer.getNumSamples();
    const int nc = jmin (2, buffer.getNumChannels());
    if (nc == 0 || ch[0].comb.empty()) return;
    float* L = buffer.getWritePointer (0);
    float* R = nc > 1 ? buffer.getWritePointer (1) : nullptr;
    const float* scL = nullptr;
    const float* scR = nullptr;
    if (sidechain != nullptr && sidechain->getNumChannels() > 0 && sidechain->getNumSamples() >= n)
    {
        scL = sidechain->getReadPointer (0);
        scR = sidechain->getNumChannels() > 1 ? sidechain->getReadPointer (1) : scL;
    }
    meters.scPresent = scL != nullptr;
    // un bloc plus grand que prevu : en morceaux (les tampons sont faits pour maxBlock)
    int e0 = 0;
    for (int o = 0; o < n; o += maxBlock)
    {
        const int len = jmin (maxBlock, n - o);
        int e1 = e0;
        while (e1 < nev && ev[e1].pos < o + len) ++e1;
        MidiEv local[256];
        int nl = 0;
        for (int k = e0; k < e1 && nl < 256; ++k)
        {
            local[nl] = ev[k];
            local[nl].pos -= o;
            ++nl;
        }
        e0 = e1;
        processChunk (L + o, R != nullptr ? R + o : nullptr, len, nc, scL != nullptr ? scL + o : nullptr, scR != nullptr ? scR + o : nullptr, s, local, nl);
    }
}

void Engine::processChunk (float* L, float* R, int n, int nc, const float* scL, const float* scR, const Snapshot& s, const MidiEv* ev, int nev)
{
    const auto t0 = Time::getHighResolutionTicks();
    const float sr = (float) fs;

    // le signal d'origine (DRY/WET), retarde de la latence d'AUTO SHIFT
    for (int i = 0; i < n; ++i)
    {
        const size_t k = (size_t) ((dryW + i) & dryMask);
        dryL[k] = L[i];
        dryR[k] = R != nullptr ? R[i] : L[i];
    }
    // AUTO SHIFT (en premier : le filtre et le pan travaillent sur la voix corrigee)
    const bool shOn = s.shon > 0.5f;
    if (shOn && ! shWasOn) shift.reset();
    shWasOn = shOn;
    if (shOn) shift.process (L, R, n, s, ev, nev);
    else
    {
        shift.mIn = -1.0f;
        shift.mOut = -1.0f;
    }
    const int lat = shOn ? shift.latencyFor (s) : 0;

    const bool useExt = s.scext > 0.5f && scL != nullptr;
    const float scMix = useExt ? s.scmix * 0.01f : 0.0f;
    const float scG = Decibels::decibelsToGain (s.scgain);
    const bool listen = s.sclisten > 0.5f;
    const bool scFilt = s.scfilt > 0.5f;

    // le filtre du sidechain (RBJ), refait quand il bouge
    if (scFilt && (scSig[0] != s.sctype || scSig[1] != s.scfreq || scSig[2] != s.scq || scSig[3] != s.scfgain))
    {
        scSig[0] = s.sctype; scSig[1] = s.scfreq; scSig[2] = s.scq; scSig[3] = s.scfgain;
        const double w0 = MathConstants<double>::twoPi * jlimit (20.0, fs * 0.45, (double) s.scfreq) / fs;
        const double cw = std::cos (w0), sw = std::sin (w0), q = jmax (0.1f, s.scq), al = sw / (2 * q);
        const double A = std::pow (10.0, s.scfgain / 40.0);
        double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
        switch ((int) s.sctype)
        {
            case 0: { const double sa = 2 * std::sqrt (A) * al;
                b0 = A * ((A + 1) - (A - 1) * cw + sa); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - sa);
                a0 = (A + 1) + (A - 1) * cw + sa; a1 = -2 * ((A - 1) + (A + 1) * cw); a2 = (A + 1) + (A - 1) * cw - sa; break; }
            case 1: b0 = 1 + al * A; b1 = -2 * cw; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cw; a2 = 1 - al / A; break;
            case 2: { const double sa = 2 * std::sqrt (A) * al;
                b0 = A * ((A + 1) + (A - 1) * cw + sa); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - sa);
                a0 = (A + 1) - (A - 1) * cw + sa; a1 = 2 * ((A - 1) - (A + 1) * cw); a2 = (A + 1) - (A - 1) * cw - sa; break; }
            case 3: b0 = (1 - cw) / 2; b1 = 1 - cw; b2 = (1 - cw) / 2; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break;
            case 4: b0 = al; b1 = 0; b2 = -al; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break;
            default: b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = (1 + cw) / 2; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break;
        }
        sb0 = (float) (b0 / a0); sb1 = (float) (b1 / a0); sb2 = (float) (b2 / a0); sa1 = (float) (a1 / a0); sa2 = (float) (a2 / a0);
    }

    // le type, le circuit, la pente : un fondu de 4 ms autour du changement
    const int type = s.itype(), circuit = s.icircuit(), slope = s.islope();
    if (curType < 0)
    {
        curType = type; curCircuit = circuit; curSlope = slope;
    }
    else if ((type != curType || circuit != curCircuit || slope != curSlope) && fadeDir >= 0)
        fadeDir = -1;
    const float fadeStep = 1.0f / (0.004f * sr);

    // les cibles des reglages
    const float tFreq = std::log (jlimit (20.0f, 20000.0f, s.freq));
    const float tRes = s.res * 0.01f, tMorph = s.morph * 0.01f, tDj = s.dj * 0.01f;
    const float tDriveDb = s.drive + (curCircuit == Scream ? 4.0f : 0.0f);
    const float tOut = Decibels::decibelsToGain (s.out), tMix = s.mix * 0.01f;
    const float tFil = s.filon > 0.5f ? 1.0f : 0.0f;
    if (! primed)
    {
        sFreq = tFreq; sRes = tRes; sMorph = tMorph; sDj = tDj; sDriveDb = tDriveDb; sOut = tOut; sMix = tMix; sFil = tFil;
        primed = true;
    }
    const float aS = std::exp (-(float) kSub / (sr * 0.012f));

    // le LFO
    const double hz = lfoHz (s);
    const int wave = jlimit (0, 7, (int) s.lfowave);
    const float lm = s.lfomorph * 0.01f;
    const bool spinMode = (int) s.lfostereo == 1 && wave != Wander && wave != SampleHold;
    const double hzR = spinMode ? hz * (1.0 + s.lfospin * 0.01) : hz;
    const bool synced = ((int) s.lfomode == ModeSync || (int) s.lfomode == Mode16th) && s.playing;
    if (synced)
    {
        const double period = (int) s.lfomode == ModeSync ? divBeats ((int) s.lfosync) : jmax (1.0f, s.lfo16) * 0.25;
        const float was = frac (ch[0].ph);
        ch[0].ph = frac (s.ppq / period + s.lfooffset / 360.0);
        if (was - (float) ch[0].ph > 0.5f)
            for (auto& C : ch) { C.rPrev = C.rNext; C.rNext = nextRandom(); }
        if (! spinMode) ch[1].ph = ch[0].ph;
    }
    const int quant = (int) s.lfoquant;
    const float steps = jmax (2.0f, s.lfosteps);
    const double beatSamples = 60.0 / jlimit (20.0, 400.0, s.bpm) * fs;
    const double lfoShPeriod = divBeats ((int) s.lfoshdiv) * beatSamples;
    const double envShPeriod = divBeats ((int) s.envshdiv) * beatSamples;
    const float lfoAmt = s.lfoamt * 0.01f, envAmt = s.envamt * 0.01f;
    const bool needEnv = true; // le detecteur tourne toujours (l'afficheur ENV de la face)

    // le suiveur
    const float atk = std::exp (-1.0f / (sr * jmax (0.0001f, s.envatk * 0.001f)));
    const float rel = std::exp (-1.0f / (sr * jmax (0.001f, s.envrel * 0.001f)));
    const bool hold = s.envhold > 0.5f, envSh = s.envsh > 0.5f;

    const bool clipOn = s.clip > 0.5f;
    float clipHit = 0;
    int64_t wr = meters.written.load (std::memory_order_relaxed);

    for (int i0 = 0; i0 < n; i0 += kSub)
    {
        const int i1 = jmin (n, i0 + kSub);
        const int len = i1 - i0;
        // --- les reglages lisses ---
        sFreq = tFreq + (sFreq - tFreq) * aS;
        sRes = tRes + (sRes - tRes) * aS;
        sMorph = tMorph + (sMorph - tMorph) * aS;
        sDj = tDj + (sDj - tDj) * aS;
        sDriveDb = tDriveDb + (sDriveDb - tDriveDb) * aS;
        sFil = tFil + (sFil - tFil) * aS;
        if (sFil < 1.0e-4f && tFil == 0.0f) sFil = 0.0f;

        // --- le LFO (une valeur par paquet) ---
        {
            const double off = (int) s.lfostereo == 0 ? s.lfophase / 360.0 : 0.0;
            auto phaseOf = [&] (int c) { return c == 0 || spinMode ? ch[(size_t) c].ph : ch[0].ph + off; };
            double before[2];
            float val[2];
            for (int c = 0; c < 2; ++c)
            {
                auto& C = ch[(size_t) c];
                before[c] = phaseOf (c);
                float p = frac (before[c]);
                if (quant == 1) p = std::floor (p * steps) / steps;
                val[c] = lfoShape (wave, lm, p, C.rPrev, C.rNext);
            }
            if (quant == 2)
            {
                lfoShCount += len;
                if (lfoShCount >= lfoShPeriod)
                {
                    lfoShCount = std::fmod (lfoShCount, jmax (1.0, lfoShPeriod));
                    ch[0].shOut = val[0];
                    ch[1].shOut = val[1];
                }
                val[0] = ch[0].shOut;
                val[1] = ch[1].shOut;
            }
            ch[0].ph += hz * (double) len / fs;
            if (spinMode) ch[1].ph += hzR * (double) len / fs;
            for (int c = 0; c < 2; ++c)
            {
                auto& C = ch[(size_t) c];
                if (C.ph > 1.0e6) C.ph -= std::floor (C.ph);
                C.lfo = val[c];
                if (frac (before[c]) - frac (phaseOf (c)) > 0.5f)
                {
                    C.rPrev = C.rNext;
                    C.rNext = nextRandom();
                }
            }
        }

        // --- le detecteur (par echantillon) ---
        float detPk = 0;
        if (needEnv)
        {
            for (int i = i0; i < i1; ++i)
            {
                const float inM = R != nullptr ? 0.5f * (L[i] + R[i]) : L[i];
                float d = inM;
                if (scMix > 0.0f) d = lerp (inM, 0.5f * (scL[i] + scR[i]), scMix);
                d *= scG;
                if (scFilt)
                {
                    const float y = sb0 * d + sz1;
                    sz1 = sb1 * d - sa1 * y + sz2;
                    sz2 = sb2 * d - sa2 * y;
                    d = y;
                }
                const float a = std::abs (d);
                detPk = jmax (detPk, a);
                if (hold)
                {
                    if (! attacking && a > envF) { attacking = true; envTarget = a; }
                    if (attacking)
                    {
                        envTarget = jmax (envTarget, a);
                        envF = atk * envF + (1.0f - atk) * envTarget;
                        if (envF >= envTarget * 0.95f) attacking = false;
                    }
                    else
                        envF = rel * envF + (1.0f - rel) * a;
                }
                else
                    envF = a > envF ? atk * envF + (1.0f - atk) * a : rel * envF + (1.0f - rel) * a;
                if (listen)
                {
                    L[i] = d;
                    if (R != nullptr) R[i] = d;
                }
            }
            envF = envF < 1.0e-9f ? 0.0f : envF;
        }
        const float en = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (envF, -100.0f) + 48.0f) / 48.0f);
        if (envSh)
        {
            envShCount += len;
            if (envShCount >= envShPeriod) { envShCount = std::fmod (envShCount, jmax (1.0, envShPeriod)); envOut = en; }
        }
        else
            envOut = en;
        meters.det = jmax (meters.det.load (std::memory_order_relaxed) * 0.995f, jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (detPk, -100.0f) + 48.0f) / 48.0f));

        if (listen)
        {
            for (int i = i0; i < i1; ++i)
            {
                const float m = R != nullptr ? 0.5f * (L[i] + R[i]) : L[i];
                meters.ring[(size_t) (wr & (Meters::kRing - 1))].store (m, std::memory_order_relaxed);
                ++wr;
            }
            continue;
        }

        if (sFil <= 0.0f && fadeDir == 0)
            continue; // le filtre est coupe
        // --- la modulation, les coefficients ---
        const float uE = needEnv ? envAmt * envOut : 0.0f;
        for (int c = 0; c < 2; ++c)
        {
            auto& C = ch[(size_t) c];
            const float uL = lfoAmt * C.lfo;
            const float fc = std::exp (sFreq) * std::pow (2.0f, kLfoOct * uL + kEnvOct * uE);
            configureChan (C, s, fc, jlimit (-1.0f, 1.0f, sDj + uL + uE));
        }

        // --- le son ---
        const float dGain = Decibels::decibelsToGain (sDriveDb);
        const bool driven = sDriveDb > 0.05f || curCircuit == Warm;
        const float dComp = 1.0f / std::sqrt (dGain);
        for (int i = i0; i < i1; ++i)
        {
            if (fadeDir != 0)
            {
                fade += fadeDir * fadeStep;
                if (fade <= 0.0f)
                {
                    fade = 0.0f;
                    curType = type; curCircuit = circuit; curSlope = slope;
                    for (auto& C : ch) C.clear();
                    for (int c = 0; c < 2; ++c) configureChan (ch[(size_t) c], s, ch[(size_t) c].cut, ch[(size_t) c].djPos);
                    fadeDir = 1;
                }
                else if (fade >= 1.0f)
                {
                    fade = 1.0f;
                    fadeDir = 0;
                }
            }
            for (int c = 0; c < nc; ++c)
            {
                float* d = c == 0 ? L : R;
                const float dry = d[i];
                float x = dry;
                if (driven) x = satT (x * dGain, curCircuit == Clean ? 1.0f : curCircuit == Warm ? 1.6f : 1.1f) * dComp;
                float y = tickChain (ch[(size_t) c], x, curType, curCircuit, curSlope, sMorph);
                y = (std::abs (y) < 1.0e-20f ? 0.0f : y) * fade;
                d[i] = dry + (y - dry) * sFil;
            }
        }
    }

    if (! listen)
    {
        // AUTO PAN
        pan.process (L, R, n, s);
        // la sortie : OUTPUT, CLIP, DRY/WET (contre le signal d'origine, retarde de la latence)
        const float aO = 1.0f - std::exp (-1.0f / (sr * 0.012f));
        for (int i = 0; i < n; ++i)
        {
            sOut += (tOut - sOut) * aO;
            sMix += (tMix - sMix) * aO;
            const size_t k = (size_t) ((dryW + i - lat) & dryMask);
            for (int c = 0; c < nc; ++c)
            {
                float* d = c == 0 ? L : R;
                float y = d[i] * sOut;
                if (clipOn)
                {
                    if (std::abs (y) > 0.7f) clipHit = 1.0f;
                    y = satT (y, 1.0f);
                }
                const float dry = c == 0 ? dryL[k] : dryR[k];
                d[i] = dry + (y - dry) * sMix;
            }
            const float m = R != nullptr ? 0.5f * (L[i] + R[i]) : L[i];
            meters.ring[(size_t) (wr & (Meters::kRing - 1))].store (m, std::memory_order_relaxed);
            ++wr;
        }
    }
    dryW += n;
    meters.written.store (wr, std::memory_order_release);
    sampleCounter += n;

    clipLed = jmax (clipHit, clipLed * 0.8f);
    meters.clip = clipLed;
    meters.cutL = s.itype() == DJ ? ch[0].djPos : ch[0].cut;
    meters.cutR = s.itype() == DJ ? ch[1].djPos : ch[1].cut;
    meters.lfoL = ch[0].lfo;
    meters.lfoR = ch[1].lfo;
    meters.phL = frac (ch[0].ph);
    meters.phR = frac (spinMode ? ch[1].ph : ch[0].ph + ((int) s.lfostereo == 0 ? s.lfophase / 360.0 : 0.0));
    meters.env = envOut;
    const double secs = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - t0);
    const float load = (float) (secs / ((double) n / fs));
    meters.cpu = meters.cpu.load() * 0.95f + load * 0.05f;
}
} // namespace mmfilter
