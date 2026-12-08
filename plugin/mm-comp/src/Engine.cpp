#include "Engine.h"

#include <complex>

namespace mmcomp
{
using namespace juce;

// ---------------------------------------------------------------------------------------------------------------
// Les filtres (RBJ)
void Biquad::setLP (double f, double q, double fs)
{
    const double w = MathConstants<double>::twoPi * jlimit (10.0, fs * 0.45, f) / fs, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
    b0 = (float) ((1 - c) / 2 / a0); b1 = (float) ((1 - c) / a0); b2 = b0;
    a1 = (float) (-2 * c / a0); a2 = (float) ((1 - al) / a0);
}
void Biquad::setHP (double f, double q, double fs)
{
    const double w = MathConstants<double>::twoPi * jlimit (10.0, fs * 0.45, f) / fs, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
    b0 = (float) ((1 + c) / 2 / a0); b1 = (float) (-(1 + c) / a0); b2 = b0;
    a1 = (float) (-2 * c / a0); a2 = (float) ((1 - al) / a0);
}
void Biquad::setPeak (double f, double q, double gainDb, double fs)
{
    const double A = std::pow (10.0, gainDb / 40.0), w = MathConstants<double>::twoPi * jlimit (10.0, fs * 0.45, f) / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
    const double a0 = 1 + al / A;
    b0 = (float) ((1 + al * A) / a0); b1 = (float) (-2 * c / a0); b2 = (float) ((1 - al * A) / a0);
    a1 = (float) (-2 * c / a0); a2 = (float) ((1 - al / A) / a0);
}
void Biquad::setBP (double f, double q, double fs)
{
    const double w = MathConstants<double>::twoPi * jlimit (10.0, fs * 0.45, f) / fs, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
    b0 = (float) (al / a0); b1 = 0; b2 = (float) (-al / a0);
    a1 = (float) (-2 * c / a0); a2 = (float) ((1 - al) / a0);
}
float Biquad::magDb (double f, double fs) const
{
    const std::complex<double> z = std::polar (1.0, -MathConstants<double>::twoPi * f / fs);
    const auto num = (double) b0 + (double) b1 * z + (double) b2 * z * z;
    const auto den = 1.0 + (double) a1 * z + (double) a2 * z * z;
    return (float) (20.0 * std::log10 (jmax (1.0e-9, std::abs (num / den))));
}

namespace
{
// Le caractere : comment chaque circuit detecte, retombe et colore
struct CharSpec
{
    float kneeMin;   // knee minimale (dB)
    float atkMin;    // attaque minimale (ms) : une cellule optique ne descend pas sous 2 ms
    int relMode;     // 0 simple, 1 cellule optique (deux temps), 2 double detecteur (rapide + lent)
    bool feedback;   // detecteur a contre-reaction (il ecoute la sortie)
    bool variMu;     // le ratio grandit avec le depassement
    float h2, h3;    // le profil harmonique de COLOR (pair, impair)
    float grColor;   // la couleur monte avec la reduction
    bool nuke;       // ratio infini, knee nulle
};
const CharSpec& spec (int c)
{
    static const CharSpec s[CNum] = {
        { 0.0f, 0.0f, 0, false, false, 0.0f, 0.0f, 0.0f, false },  // CLEAN
        { 9.0f, 2.0f, 1, true, false, 0.5f, 0.15f, 0.3f, false },  // OPTO
        { 10.0f, 0.3f, 0, false, true, 1.0f, 0.35f, 0.5f, false }, // TUBE
        { 0.0f, 0.0f, 0, false, false, 0.2f, 1.0f, 1.0f, false },  // FET
        { 3.0f, 0.1f, 0, true, false, 0.15f, 0.45f, 0.3f, false }, // BUS
        { 2.0f, 1.0f, 0, false, false, 0.8f, 0.7f, 0.8f, false },  // PUNCH
        { 0.0f, 0.0f, 2, false, false, 0.05f, 0.1f, 0.0f, false }, // MASTER
        { 0.0f, 0.0f, 0, false, false, 0.4f, 1.4f, 1.2f, true },   // NUKE
    };
    return s[jlimit (0, (int) CNum - 1, c)];
}

inline float coef (float ms, double fs) { return ms <= 0.0f ? 0.0f : (float) std::exp (-1.0 / (jmax (0.001, (double) ms) * 0.001 * fs)); }
inline float toDb (float lin) { return 6.0205999f * std::log2 (jmax (1.0e-9f, lin)); }
inline float toLin (float db) { return std::exp2 (db * 0.16609640f); }
// tanh rationnel, borne (|x| <= 3 -> |y| <= 1), harmoniques qui decroissent vite
inline float softTanh (float x)
{
    x = jlimit (-3.0f, 3.0f, x);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// La reduction (dB, >= 0) pour un niveau 'over' dB au-dessus du seuil
inline float reduction (float over, float ratio, float knee, bool variMu)
{
    if (over <= -0.5f * knee)
        return 0.0f;
    float r = ratio;
    if (variMu) r = 1.0f + (ratio - 1.0f) * jlimit (0.25f, 1.0f, 0.25f + over / 12.0f);
    const float slope = 1.0f - 1.0f / r;
    if (knee > 0.0f && over < 0.5f * knee)
    {
        const float t = over + 0.5f * knee;
        return slope * t * t / (2.0f * knee);
    }
    return slope * over;
}

struct Derived
{
    float ratio, knee;
};
Derived derive (const Snapshot& s)
{
    const auto& c = spec (s.character);
    return { c.nuke ? 1.0e4f : effectiveRatio (s.ratio), c.nuke ? 0.0f : jmax (s.knee, c.kneeMin) };
}
} // namespace

float Engine::staticGainDb (float inDb, const Snapshot& s)
{
    const auto d = derive (s);
    return inDb - jmin (s.range, reduction (inDb - s.thresh, d.ratio, d.knee, spec (s.character).variMu));
}

float Engine::autoMakeupDb (const Snapshot& s)
{
    const auto d = derive (s);
    return jlimit (0.0f, 24.0f, 0.5f * jmin (s.range, -s.thresh * (1.0f - 1.0f / d.ratio)));
}

// ---------------------------------------------------------------------------------------------------------------
void Engine::prepare (double sampleRate, int mb)
{
    fs = sampleRate > 0 ? sampleRate : 48000.0;
    maxBlock = jmax (1, mb);
    lastHpf = lastLpf = lastFf = -1;
    lastFg = -99;
    dcR = (float) std::exp (-MathConstants<double>::twoPi * 5.0 / fs);
    rmsCoef = coef (12.0f, fs);
    // DRUM : les separations a un pole et les suiveurs de TRANSIENTS
    cSpLo = (float) (1.0 - std::exp (-MathConstants<double>::twoPi * 120.0 / fs));
    cSpMid = (float) (1.0 - std::exp (-MathConstants<double>::twoPi * 600.0 / fs));
    cTrAF = coef (0.3f, fs);
    cTrAS = coef (20.0f, fs);
    cTrR = coef (60.0f, fs);
    cTrRF = coef (15.0f, fs);
    lastDamp = lastBf = lastBd = -1;
    reset();
}

void Engine::reset()
{
    hpf.reset();
    lpf.reset();
    focus.reset();
    for (auto& e : env) e = Env {};
    for (auto& l : look) l.fill (0.0f);
    lookPos = 0;
    rmsState[0] = rmsState[1] = 0;
    dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0;
    spLo[0] = spLo[1] = spMid[0] = spMid[1] = 0;
    trF = trS = 0;
    damp.reset();
    boomBp.reset();
}

void Engine::drumSetup (const Snapshot& s)
{
    if (std::abs (s.damp - lastDamp) > 0.01f)
    {
        lastDamp = s.damp;
        dampOn = s.damp < 19900.0f;
        damp.setLP (s.damp, 0.7071, fs);
    }
    if (std::abs (s.boomf - lastBf) > 0.001f || std::abs (s.boomd - lastBd) > 0.001f)
    {
        lastBf = s.boomf;
        lastBd = s.boomd;
        boomBp.setBP (s.boomf, boomQ (s.boomd), fs);
    }
}

void Engine::control (const Snapshot& s)
{
    const auto& c = spec (s.character);
    const float atk = jmax (s.attack, c.atkMin);
    cAtk = coef (atk, fs);
    cRel = coef (s.release, fs);
    cRelFast = coef (jmax (5.0f, s.release * 0.25f), fs);
    cAtkSlow = coef (jmax (atk * 8.0f, 30.0f), fs);
    cRelSlow = coef (s.release * 2.5f, fs);
    // la cellule optique : la 2e moitie retombe en 6 a 18 fois RELEASE selon la duree de la compression (memoire)
    cOptoRel = coef (s.release * 6.0f, fs);
    cMem = coef (2000.0f, fs);
    holdSamples = (int) (s.hold * 0.001f * (float) fs);

    if (std::abs (s.schpf - lastHpf) > 0.01f)
    {
        lastHpf = s.schpf;
        hpfOn = s.schpf > 20.5f;
        hpf.setHP (s.schpf, 0.7071, fs);
    }
    if (std::abs (s.sclpf - lastLpf) > 0.01f)
    {
        lastLpf = s.sclpf;
        lpfOn = s.sclpf < 19900.0f;
        lpf.setLP (s.sclpf, 0.7071, fs);
    }
    if (std::abs (s.focusf - lastFf) > 0.01f || std::abs (s.focusg - lastFg) > 0.001f)
    {
        lastFf = s.focusf;
        lastFg = s.focusg;
        focusOn = std::abs (s.focusg) > 0.05f;
        focus.setPeak (s.focusf, 1.2, s.focusg, fs);
    }
}

void Engine::process (AudioBuffer<float>& buffer, const AudioBuffer<float>* sc, const Snapshot& s)
{
    const auto t0 = Time::getHighResolutionTicks();
    const int n = buffer.getNumSamples();
    const int nc = jmin (2, buffer.getNumChannels());
    if (nc == 0 || n == 0)
        return;
    control (s);
    const auto& cs = spec (s.character);
    const auto d = derive (s);
    const bool ms = nc == 2 && s.chmode != 0;
    const int only = nc == 2 ? (s.chmode == 2 ? 0 : s.chmode == 3 ? 1 : -1) : -1; // MID ou SIDE seulement
    const bool ext = s.extSc && sc != nullptr && sc->getNumChannels() > 0;
    meters.scPresent.store (sc != nullptr && sc->getNumChannels() > 0, std::memory_order_relaxed);
    const int scN = ext ? jmin (2, sc->getNumChannels()) : 0;
    const bool feedback = cs.feedback && ! ext;
    const bool dual = cs.relMode == 2 || (s.autoRel && cs.relMode == 0);
    const bool opto = cs.relMode == 1;
    const float detMix = s.detect * 0.01f, link = s.link * 0.01f;
    const float range = s.range >= 59.95f ? 1000.0f : s.range;
    const int L = lookSamples (s.look, fs);
    latencySamples = L;
    const float colorAmt = s.color * 0.01f;
    const bool colorOn = colorAmt > 0.0005f && (cs.h2 > 0 || cs.h3 > 0);
    const float satK = 1.0f + 4.0f * cs.h3, satB = 0.25f * cs.h2;
    const float satB0 = softTanh (satK * satB), satNorm = 1.0f / (satK * jmax (0.05f, 1.0f - satB0 * satB0));

    // les gains (rampes sur le bloc)
    const float tIn = toLin (s.in), tOut = toLin (s.out), tMix = s.mix * 0.01f;
    const float tMk = toLin (s.makeup + (s.autoGain ? autoMakeupDb (s) : 0.0f));
    const float kIn = (tIn - gIn) / (float) n, kOut = (tOut - gOut) / (float) n, kMk = (tMk - gMakeup) / (float) n, kMix = (tMix - gMix) / (float) n;

    // DRUM
    drumSetup (s);
    const bool drum = s.drumOn && ! s.listen
                      && (std::abs (s.trans) > 0.5f || s.crunch > 0.5f || s.damp < 19900.0f || s.boom > 0.5f);
    const float transAmt = std::abs (s.trans) > 0.5f ? s.trans * 0.01f : 0.0f;
    const bool crunchOn = s.crunch > 0.5f;
    const float crAmt = s.crunch * 0.01f, crDrive = 1.0f + 12.0f * crAmt, crNorm = 1.0f / (0.35f * crDrive + 0.65f);
    const bool boomOn = s.boom > 0.5f || gBoom > 1.0e-4f;
    const float tBoom = 4.0f * s.boom * 0.01f, kBoom = (tBoom - gBoom) / (float) n;
    float trMax = 0, boomPk = 0;

    float* ch[2] = { buffer.getWritePointer (0), nc > 1 ? buffer.getWritePointer (1) : nullptr };
    const float* scp[2] = { ext ? sc->getReadPointer (0) : nullptr, ext ? sc->getReadPointer (scN > 1 ? 1 : 0) : nullptr };

    double sIn = 0, sOut = 0;
    float pkOut = 0, pkIn = 0, grMax = 0, detMax = -100;
    float hIn = 0, hOut = 0, hGr = 0;
    int hCount = 0;

    for (int i = 0; i < n; ++i)
    {
        gIn += kIn; gOut += kOut; gMakeup += kMk; gMix += kMix;
        // l'entree (et M/S)
        float x[2], dsig[2];
        x[0] = ch[0][i] * gIn;
        x[1] = nc > 1 ? ch[1][i] * gIn : x[0];
        if (ms)
        {
            const float m = 0.5f * (x[0] + x[1]), sd = 0.5f * (x[0] - x[1]);
            x[0] = m; x[1] = sd;
        }
        // le signal du detecteur
        if (ext)
        {
            dsig[0] = scp[0][i];
            dsig[1] = scp[1][i];
            if (ms)
            {
                const float m = 0.5f * (dsig[0] + dsig[1]), sd = 0.5f * (dsig[0] - dsig[1]);
                dsig[0] = m; dsig[1] = sd;
            }
        }
        else
        {
            dsig[0] = x[0];
            dsig[1] = x[1];
        }
        float lv[2], lvRms[2];
        for (int c = 0; c < nc; ++c)
        {
            float v = dsig[c];
            if (hpfOn) v = hpf.process (v, c);
            if (lpfOn) v = lpf.process (v, c);
            if (focusOn) v = focus.process (v, c);
            dsig[c] = v;
            if (feedback) v *= env[c].prevGain;
            const float a = std::abs (v);
            rmsState[c] = v * v + rmsCoef * (rmsState[c] - v * v);
            const float r = std::sqrt (2.0f * rmsState[c]);
            lvRms[c] = toDb (r);
            lv[c] = toDb (a + detMix * (r - a));
        }
        if (nc == 1) { lv[1] = lv[0]; lvRms[1] = lvRms[0]; }
        // le lien stereo (en M/S : le centre et les cotes se tiennent de la meme facon)
        if (nc == 2 && only < 0 && link > 0.0f)
        {
            const float mx = jmax (lv[0], lv[1]), mr = jmax (lvRms[0], lvRms[1]);
            lv[0] += link * (mx - lv[0]); lv[1] += link * (mx - lv[1]);
            lvRms[0] += link * (mr - lvRms[0]); lvRms[1] += link * (mr - lvRms[1]);
        }
        // le lookahead : on lit le signal retarde
        float y[2];
        for (int c = 0; c < nc; ++c)
        {
            auto& ring = look[(size_t) c];
            ring[(size_t) lookPos] = x[c];
            y[c] = ring[(size_t) ((lookPos - L) & (kMaxLook - 1))];
        }
        lookPos = (lookPos + 1) & (kMaxLook - 1);
        if (nc == 1) y[1] = y[0];
        detMax = jmax (detMax, jmax (lv[0], nc > 1 ? lv[1] : lv[0]));

        float grNow = 0;
        for (int c = 0; c < nc; ++c)
        {
            auto& e = env[c];
            const bool active = only < 0 || only == c;
            float gr = 0;
            if (active)
            {
                const float t = jmin (range, reduction (lv[c] - s.thresh, d.ratio, d.knee, cs.variMu));
                // la balistique
                if (t > e.fast) { e.fast = t + cAtk * (e.fast - t); e.holdLeft = holdSamples; }
                else if (e.holdLeft > 0) --e.holdLeft;
                else e.fast = t + (dual ? cRelFast : opto ? cRelFast : cRel) * (e.fast - t);
                if (dual)
                {
                    // le detecteur lent : en MASTER il ecoute le RMS, sinon la meme cible, plus lentement
                    const float ts = cs.relMode == 2 ? jmin (range, reduction (lvRms[c] - s.thresh, d.ratio, d.knee, false)) : t;
                    e.slow = ts + (ts > e.slow ? cAtkSlow : cRelSlow) * (e.slow - ts);
                    gr = jmax (e.fast, e.slow);
                }
                else if (opto)
                {
                    // la cellule : la moitie part vite, l'autre lentement, d'autant plus que la compression a dure
                    e.mem = (t > 0.5f ? 1.0f : 0.0f) + cMem * (e.mem - (t > 0.5f ? 1.0f : 0.0f));
                    const float relC = cOptoRel + (1.0f - cOptoRel) * 0.66f * e.mem;
                    e.opto = t > e.opto ? t + cAtk * (e.opto - t) : t + relC * (e.opto - t);
                    gr = 0.5f * (e.fast + e.opto);
                }
                else
                    gr = e.fast;
            }
            const float g = toLin (-gr);
            e.prevGain = g;
            grNow = jmax (grNow, gr);
            float v = y[c] * g;
            if (colorOn && active)
            {
                const float amt = jmin (1.5f, colorAmt * (1.0f + cs.grColor * jmin (1.0f, gr / 12.0f)));
                float sat = (softTanh (satK * (v + satB)) - satB0) * satNorm;
                if (satB > 0.0f)
                {
                    // le pair decale le continu : un passe-haut a 5 Hz sur la part saturee
                    const float hp = sat - dcX[c] + dcR * dcY[c];
                    dcX[c] = sat;
                    dcY[c] = hp;
                    sat = hp;
                }
                v += amt * (sat - v);
            }
            y[c] = active ? v * gMakeup : v;
        }
        if (nc == 1) env[1] = env[0];
        // retour en L/R
        float o[2], dry[2];
        for (int c = 0; c < nc; ++c)
            dry[c] = look[(size_t) c][(size_t) ((lookPos - 1 - L) & (kMaxLook - 1))];
        if (s.listen)
        {
            o[0] = dsig[0];
            o[1] = dsig[1];
        }
        else
            for (int c = 0; c < nc; ++c)
                o[c] = dry[c] + gMix * (y[c] - dry[c]);
        if (ms)
        {
            const float l = o[0] + o[1], r = o[0] - o[1];
            o[0] = l; o[1] = r;
        }
        gBoom += kBoom;
        if (drum)
        {
            // TRANSIENTS : au-dessus de 120 Hz, l'ecart entre un suiveur rapide et un lent (lies en stereo)
            float lo[2], hi[2], a = 0;
            for (int c = 0; c < nc; ++c)
            {
                spLo[c] += cSpLo * (o[c] - spLo[c]);
                lo[c] = spLo[c];
                hi[c] = o[c] - lo[c];
                a = jmax (a, std::abs (hi[c]));
            }
            float gT = 1.0f;
            if (transAmt != 0.0f)
            {
                trF = a > trF ? a + cTrAF * (trF - a) : a + cTrRF * (trF - a);
                trS = a > trS ? a + cTrAS * (trS - a) : a + cTrR * (trS - a);
                const float lvl = toDb (trS + 1.0e-7f);
                const float w = jlimit (0.0f, 1.0f, (lvl + 60.0f) * (1.0f / 12.0f));
                const float diff = jlimit (-12.0f, 24.0f, toDb (trF + 1.0e-7f) - lvl);
                const float gDb = jlimit (-18.0f, 15.0f, transAmt * w * (diff > 0.0f ? (transAmt > 0.0f ? 0.9f : 1.4f) * diff : 0.7f * diff));
                trMax = std::abs (gDb) > std::abs (trMax) ? gDb : trMax;
                gT = toLin (gDb);
            }
            for (int c = 0; c < nc; ++c)
            {
                float v = lo[c] + hi[c] * gT;
                // CRUNCH : la saturation seulement au-dessus de 600 Hz
                if (crunchOn)
                {
                    spMid[c] += cSpMid * (v - spMid[c]);
                    const float top = v - spMid[c];
                    const float sat = softTanh (crDrive * top) * crNorm;
                    v = spMid[c] + top + crAmt * (sat - top);
                }
                if (dampOn) v = damp.process (v, c);
                o[c] = v;
            }
            // BOOM : un passe-bande resonant accorde, en mono, ajoute au centre
            if (boomOn)
            {
                const float m = nc > 1 ? 0.5f * (o[0] + o[1]) : o[0];
                const float b = boomBp.process (m, 0) * gBoom;
                const float bs = 0.9f * softTanh (b * (1.0f / 0.9f));
                boomPk = jmax (boomPk, std::abs (bs));
                for (int c = 0; c < nc; ++c) o[c] += bs;
            }
        }
        for (int c = 0; c < nc; ++c)
        {
            float v = o[c] * gOut;
            if (s.clip)
            {
                const float a = std::abs (v);
                if (a > 0.9f) v = std::copysign (0.9f + 0.1f * softTanh ((a - 0.9f) * 10.0f), v);
            }
            ch[c][i] = v;
            const float ain = std::abs (x[c]);
            sIn += (double) (x[c] * x[c]);
            sOut += (double) (v * v);
            pkIn = jmax (pkIn, ain);
            pkOut = jmax (pkOut, std::abs (v));
            hIn = jmax (hIn, ain);
            hOut = jmax (hOut, std::abs (v));
        }
        grMax = jmax (grMax, grNow);
        hGr = jmax (hGr, grNow);
        if (++hCount == kCtl)
        {
            int s1, n1, s2, n2;
            hist.prepareToWrite (1, s1, n1, s2, n2);
            if (n1 > 0) histData[(size_t) s1] = { toDb (hIn), toDb (hOut), hGr };
            hist.finishedWrite (n1);
            hIn = hOut = hGr = 0;
            hCount = 0;
        }
    }
    // pas de denormaux dans les etats
    for (auto& e : env)
    {
        if (e.fast < 1.0e-6f) e.fast = 0;
        if (e.slow < 1.0e-6f) e.slow = 0;
        if (e.opto < 1.0e-6f) e.opto = 0;
    }
    gIn = tIn; gOut = tOut; gMakeup = tMk; gMix = tMix; gBoom = tBoom;
    if (trF < 1.0e-9f) trF = 0;
    if (trS < 1.0e-9f) trS = 0;
    meters.transDb.store (trMax, std::memory_order_relaxed);
    meters.boomLvl.store (boomPk, std::memory_order_relaxed);

    const float k = (float) (n * nc);
    meters.inRms.store ((float) std::sqrt (sIn / k), std::memory_order_relaxed);
    meters.outRms.store ((float) std::sqrt (sOut / k), std::memory_order_relaxed);
    meters.outPeak.store (pkOut, std::memory_order_relaxed);
    meters.inPeak.store (pkIn, std::memory_order_relaxed);
    meters.gr.store (grMax, std::memory_order_relaxed);
    meters.detDb.store (detMax, std::memory_order_relaxed);
    const double secs = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - t0);
    const float load = (float) (secs / ((double) n / fs));
    meters.cpu.store (0.9f * meters.cpu.load (std::memory_order_relaxed) + 0.1f * load, std::memory_order_relaxed);
}
} // namespace mmcomp
