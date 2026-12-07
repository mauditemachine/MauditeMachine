#include "Engine.h"

#include <mutex>

namespace mmdisto
{
using namespace juce;

namespace
{
constexpr double kPi = 3.14159265358979323846;
inline float dbToLin (float db) { return std::pow (10.0f, db * 0.05f); }
inline float linToDb (float x) { return 20.0f * std::log10 (std::fmax (x, 1.0e-9f)); }

// Le gain de chaque style en fonction du drive (sortie / entree en RMS), calibre une fois sur un melange de sinus a
// -18 dBFS RMS : le gain auto (AUTO) divise par ce gain, d'ou un niveau stable quel que soit le style ou le DRIVE.
constexpr int kCalSteps = 33; // 0 a 64 dB par 2 dB
std::array<std::array<float, kCalSteps>, SNumStyles> calTable;
std::once_flag calOnce;

void calibrate()
{
    const double cfs = 96000.0;
    const int N = 24000, skip = 2400;
    // un signal de musique (grosse caisse, basse, accord, charleston), le facteur de crete d'un vrai mix
    std::vector<float> sig ((size_t) N);
    Random r (1982);
    double ms = 0;
    for (int i = 0; i < N; ++i)
    {
        const double t = i / cfs, beat = std::fmod (t, 0.125);
        const double kick = std::sin (2 * kPi * (48 + 110 * std::exp (-beat * 32)) * beat) * std::exp (-beat * 14) * 0.75;
        const double bass = std::sin (2 * kPi * 55 * t) * 0.2;
        const double pad = (std::sin (2 * kPi * 220 * t) + std::sin (2 * kPi * 277.2 * t + 1) + std::sin (2 * kPi * 329.6 * t + 2)) * 0.05;
        const double hat = (r.nextDouble() * 2 - 1) * 0.1 * std::exp (-std::fmod (t, 0.03125) * 120);
        sig[(size_t) i] = (float) (kick + bass + pad + hat);
        if (i >= skip)
            ms += sig[(size_t) i] * (double) sig[(size_t) i];
    }
    const float norm = (float) (0.125893 / std::sqrt (ms / (N - skip))); // -18 dBFS RMS
    for (auto& v : sig)
        v *= norm;
    for (int st = 0; st < SNumStyles; ++st)
        for (int d = 0; d < kCalSteps; ++d)
        {
            const float g = dbToLin ((float) d * 2.0f);
            Shaper sh;
            ShaperCoefs c;
            c.prepare (cfs);
            c.setCrush (jlimit (0.0f, 1.0f, (float) d * 2.0f / 36.0f), 2);
            double so = 0, si = 0;
            float x1 = 0, y1 = 0;
            for (int i = 0; i < N; ++i)
            {
                const float y = sh.process (st, sig[(size_t) i] * g, c);
                const float yb = y - x1 + 0.9995f * y1; // le meme anti-continu que la chaine
                x1 = y;
                y1 = yb;
                if (i >= skip)
                {
                    so += (double) yb * yb;
                    si += (double) sig[(size_t) i] * sig[(size_t) i];
                }
            }
            calTable[(size_t) st][(size_t) d] = (float) jmax (1.0e-4, std::sqrt (so / jmax (1.0e-12, si)));
        }
}
} // namespace

float Engine::styleGain (int style, float driveDb)
{
    std::call_once (calOnce, calibrate);
    const float x = jlimit (0.0f, (float) (kCalSteps - 1), driveDb * 0.5f);
    const int i = jmin ((int) x, kCalSteps - 2);
    const float f = x - (float) i;
    const auto& t = calTable[(size_t) jlimit (0, SNumStyles - 1, style)];
    return t[(size_t) i] + f * (t[(size_t) i + 1] - t[(size_t) i]);
}

// ------------------------------------------------------------------------------------------------------------------
void Biquad::setLP (double f, double q, double fs)
{
    const double w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
    b0 = (float) ((1 - c) / 2 / a0); b1 = (float) ((1 - c) / a0); b2 = b0;
    a1 = (float) (-2 * c / a0); a2 = (float) ((1 - al) / a0);
}
void Biquad::setHP (double f, double q, double fs)
{
    const double w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
    b0 = (float) ((1 + c) / 2 / a0); b1 = (float) (-(1 + c) / a0); b2 = b0;
    a1 = (float) (-2 * c / a0); a2 = (float) ((1 - al) / a0);
}
void Biquad::setBP (double f, double q, double fs)
{
    const double w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
    b0 = (float) (al / a0); b1 = 0; b2 = (float) (-al / a0);
    a1 = (float) (-2 * c / a0); a2 = (float) ((1 - al) / a0);
}
void Biquad::setAP (double f, double q, double fs)
{
    const double w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
    b0 = (float) ((1 - al) / a0); b1 = (float) (-2 * c / a0); b2 = (float) ((1 + al) / a0);
    a1 = b1; a2 = b0;
}
void Biquad::setPeak (double f, double q, double gainDb, double fs)
{
    const double A = std::pow (10.0, gainDb / 40.0), w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
    const double a0 = 1 + al / A;
    b0 = (float) ((1 + al * A) / a0); b1 = (float) (-2 * c / a0); b2 = (float) ((1 - al * A) / a0);
    a1 = b1; a2 = (float) ((1 - al / A) / a0);
}

// ------------------------------------------------------------------------------------------------------------------
Engine::Engine()
{
    for (auto& m : meters.bandHeat) m = 0;
    for (auto& m : meters.bandGr) m = 0;
    for (auto& m : meters.mod) m = 0;
    for (auto& m : meters.src) m = 0;
}
Engine::~Engine() = default;

void Engine::prepare (double sampleRate, int maxBlockSize)
{
    fs = sampleRate > 0 ? sampleRate : 48000.0;
    maxBlock = jmax (32, maxBlockSize);
    work.setSize (2, maxBlock, false, true, true);
    for (int k = 1; k < 4; ++k)
    {
        oversamplers[(size_t) k] = std::make_unique<dsp::Oversampling<float>> (2, (size_t) k, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversamplers[(size_t) k]->initProcessing ((size_t) maxBlock);
    }
    styleGain (0, 0); // la table, hors du fil audio
    quality = -1;
    setQuality (1);
    reset();
}

void Engine::setQuality (int q)
{
    q = jlimit (0, 3, q);
    if (q == quality)
        return;
    quality = q;
    osFactor = 1 << q;
    fsOs = fs * osFactor;
    latencySamples = q == 0 ? 0 : (int) std::lround (oversamplers[(size_t) q]->getLatencyInSamples());
    if (q > 0)
        oversamplers[(size_t) q]->reset();
    for (auto& b : band)
    {
        b.coefs.prepare (fsOs);
        for (auto& s : b.sh) s.reset();
        b.fbBp.reset();
    }
    dcR = (float) std::exp (-2.0 * kPi * 8.0 / fsOs);
    envAtk = onePoleCoef (1000.0 / 4.0, fsOs);  // 4 ms
    envRel = onePoleCoef (1000.0 / 140.0, fsOs); // 140 ms
    lastXo1 = lastXo2 = lastLow = lastHigh = -1;
    for (auto& f : lastFbf) f = -1;
}

void Engine::reset()
{
    for (int k = 1; k < 4; ++k)
        if (oversamplers[(size_t) k]) oversamplers[(size_t) k]->reset();
    for (auto* b : { &lowcutF, &thumpF, &highA, &highB, &xLP1a, &xLP1b, &xHP1a, &xHP1b, &xLP2a, &xLP2b, &xHP2a, &xHP2b, &xAP2 })
        b->reset();
    for (auto& o : toneLp) o.y = 0;
    for (auto& o : highLp) o.y = 0;
    for (auto& b : band)
    {
        for (auto& s : b.sh) s.reset();
        b.fbBp.reset();
        b.fbMem[0] = b.fbMem[1] = b.dc1[0] = b.dc1[1] = b.dcY[0] = b.dcY[1] = 0;
        b.toneLp[0].y = b.toneLp[1].y = 0;
        b.env = b.fbGate = 0;
        b.gr = b.grTarget = 1;
    }
    msIn = msDrive = msOut = peakOut = 0;
    silent = 0;
    asleep = false;
    lastXo1 = lastXo2 = lastLow = lastHigh = -1;
    for (auto& f : lastFbf) f = -1;
}

// ------------------------------------------------------------------------------------------------------------------
// Le rythme de controle : sources de modulation, valeurs modulees, coefficients, cibles des rampes
namespace
{
float lfoShape (int shape, double p, float rndA, float rndB)
{
    switch (shape)
    {
        case 0: return (float) std::sin (2 * kPi * p);
        case 1: return (float) (1.0 - 4.0 * std::fabs (p - 0.5)) * -1.0f;
        case 2: return (float) (2 * p - 1);
        case 3: return (float) (1 - 2 * p);
        case 4: return p < 0.5 ? 1.0f : -1.0f;
        case 5: return rndA;
        default:
        {
            const float t = (float) (0.5 - 0.5 * std::cos (kPi * p));
            return rndA + (rndB - rndA) * t;
        }
    }
}
// Une valeur modulee : la valeur de base, deplacee de 'm' (part de la course) dans l'espace du reglage
float modulate (const NormalisableRange<float>& r, float base, float m)
{
    if (m == 0.0f)
        return base;
    return r.convertFrom0to1 (jlimit (0.0f, 1.0f, r.convertTo0to1 (base) + m));
}
const NormalisableRange<float>& rangeFor (int target)
{
    static const auto drive = NormalisableRange<float> (0.0f, 10.0f);
    static const auto pct = NormalisableRange<float> (0.0f, 100.0f);
    static const auto bip = NormalisableRange<float> (-1.0f, 1.0f);
    static const auto low = freqRange (20.0f, 1500.0f);
    static const auto high = freqRange (800.0f, 22000.0f);
    static const auto x1 = freqRange (40.0f, 2000.0f);
    static const auto x2 = freqRange (400.0f, 12000.0f);
    static const auto fbf = freqRange (40.0f, 8000.0f);
    static const auto out = NormalisableRange<float> (-24.0f, 24.0f);
    switch (target)
    {
        case TDrive: case TDrive1: case TDrive2: case TDrive3: return drive;
        case TMix: case TFeedback: return pct;
        case TTone: case TDynamics: case TBandTone: return bip;
        case TLowCut: return low;
        case THighCut: return high;
        case TXo1: return x1;
        case TXo2: return x2;
        case TFbFreq: return fbf;
        default: return out;
    }
}
} // namespace

void Engine::controlTick (const Snapshot& s, int baseSamples)
{
    const double dt = baseSamples / fs;

    // --- les sources ---
    for (int l = 0; l < 2; ++l)
    {
        const auto& L = s.lfo[l];
        const double old = lfoPhase[l];
        if (L.sync && s.hasPpq && s.playing)
        {
            const double beats = lfoDivBeats (L.div);
            const double p = s.ppq / beats;
            lfoPhase[l] = p - std::floor (p);
        }
        else
        {
            const double hz = L.sync ? (s.bpm / 60.0) / lfoDivBeats (L.div) : (double) L.rate;
            lfoPhase[l] += hz * dt;
            lfoPhase[l] -= std::floor (lfoPhase[l]);
        }
        if (lfoPhase[l] < old) // un tour : nouvelles valeurs au hasard
        {
            lfoRnd[l][0] = lfoRnd[l][1];
            lfoRnd[l][1] = rnd.nextFloat() * 2.0f - 1.0f;
            if (L.shape == 5) lfoRnd[l][0] = lfoRnd[l][1];
        }
        lfoVal[l] = lfoShape (L.shape, lfoPhase[l], lfoRnd[l][0], lfoRnd[l][1]);
    }
    {
        const float a = 1.0f - std::exp ((float) (-dt * 1000.0 / jmax (0.05f, s.eatk)));
        const float r = 1.0f - std::exp ((float) (-dt * 1000.0 / jmax (1.0f, s.erel)));
        envFollow += (envVal > envFollow ? a : r) * (envVal - envFollow);
        const float db = linToDb (envFollow) + s.esens;
        envVal = 0; // repris par le prochain sous-bloc
        meters.src[2] = jlimit (0.0f, 1.0f, (db + 42.0f) / 42.0f);
    }
    meters.src[0] = lfoVal[0];
    meters.src[1] = lfoVal[1];

    mod.fill (0.0f);
    for (const auto& sl : s.slot)
        if (sl.src > 0 && sl.dst > 0 && sl.dst < TNumTargets)
            mod[(size_t) sl.dst] += sl.amt * meters.src[(size_t) sl.src - 1].load (std::memory_order_relaxed);
    for (int t = 0; t < TNumTargets; ++t)
        meters.mod[(size_t) t].store (mod[(size_t) t], std::memory_order_relaxed);

    // --- les valeurs modulees ---
    const float lowcut = modulate (rangeFor (TLowCut), s.lowcut, mod[TLowCut]);
    const float highcut = modulate (rangeFor (THighCut), s.highcut, mod[THighCut]);
    const float tone = modulate (rangeFor (TTone), s.tone, mod[TTone]);
    float xo1 = modulate (rangeFor (TXo1), s.xo1, mod[TXo1]);
    float xo2 = modulate (rangeFor (TXo2), s.xo2, mod[TXo2]);
    xo1 = jmin (xo1, (float) (fsOs * 0.2));
    xo2 = jlimit (xo1 * 1.4f, (float) (fsOs * 0.3), xo2);
    const float outDb = modulate (rangeFor (TOutput), s.out, mod[TOutput]);
    const float mix = modulate (rangeFor (TMix), s.mix, mod[TMix]);

    // --- les filtres de la chaine ---
    if (lowcut != lastLow || s.thump != lastThump)
    {
        lowcutF.setHP (lowcut, 0.7071, fsOs);
        thumpF.setPeak (lowcut * 1.15, 1.1, 5.0, fsOs);
        lastLow = lowcut;
        lastThump = s.thump;
    }
    thumpOn = s.thump;
    highOn = highcut < 20500.0f;
    if (highOn && (highcut != lastHigh || s.steep != lastSteep))
    {
        const double f = jmin ((double) highcut, fsOs * 0.45);
        // 30 dB/oct : Butterworth d'ordre 5 (deux biquads + un pole) ; 6 dB/oct : le pole seul
        highA.setLP (f, 0.618034, fsOs);
        highB.setLP (f, 1.618034, fsOs);
        highPole = onePoleCoef (f, fsOs);
        lastHigh = highcut;
        lastSteep = s.steep;
    }
    highSteep = s.steep;
    toneA = onePoleCoef (800.0, fsOs);
    toneLo = dbToLin (-7.0f * tone);
    toneHi = dbToLin (7.0f * tone);
    if (s.bands >= 2 && xo1 != lastXo1)
    {
        for (auto* b : { &xLP1a, &xLP1b }) b->setLP (xo1, 0.7071, fsOs);
        for (auto* b : { &xHP1a, &xHP1b }) b->setHP (xo1, 0.7071, fsOs);
        lastXo1 = xo1;
    }
    if (s.bands >= 3 && xo2 != lastXo2)
    {
        for (auto* b : { &xLP2a, &xLP2b }) b->setLP (xo2, 0.7071, fsOs);
        for (auto* b : { &xHP2a, &xHP2b }) b->setHP (xo2, 0.7071, fsOs);
        xAP2.setAP (xo2, 0.7071, fsOs);
        lastXo2 = xo2;
    }

    // --- les bandes ---
    bool anySolo = false;
    for (int k = 0; k < s.bands; ++k)
        anySolo |= s.band[k].solo;
    for (int k = 0; k < kBands; ++k)
    {
        auto& B = band[k];
        const auto& P = s.band[k];
        B.active = k < s.bands;
        if (!B.active)
            continue;
        B.on = P.on;
        B.style = P.style;
        const float tdrive = mod[TDrive] + mod[(size_t) (TDrive1 + k)];
        const float drive = modulate (rangeFor (TDrive), P.drive, tdrive);
        const float fb = modulate (rangeFor (TFeedback), P.fb, mod[TFeedback]);
        const float fbf = modulate (rangeFor (TFbFreq), P.fbf, mod[TFbFreq]);
        const float dyn = modulate (rangeFor (TDynamics), P.dyn, mod[TDynamics]);
        const float btone = modulate (rangeFor (TBandTone), P.tone, mod[TBandTone]);
        for (int c = 0; c < 2; ++c)
        {
            const float side = c == 0 ? -1.0f : 1.0f;
            const float db = drive * 3.6f + (s.punish ? 20.0f : 0.0f) + side * s.bal * 9.0f;
            B.driveTarget[c] = dbToLin (db);
            B.compTarget[c] = s.autoGain ? 1.0f / styleGain (P.style, db) : 1.0f;
        }
        if (P.style == SCrush)
            B.coefs.setCrush (jlimit (0.0f, 1.0f, drive / 10.0f + (s.punish ? 0.3f : 0.0f)), osFactor);
        B.fbAmt = std::pow (fb / 100.0f, 1.3f) * 1.35f;
        if (fbf != lastFbf[k])
        {
            B.fbBp.setBP (jmin ((double) fbf, fsOs * 0.4), 2.5, fsOs);
            lastFbf[k] = fbf;
        }
        // le retour s'eteint avec l'entree (pas d'auto-oscillation sans fin) ; le suivi au rythme de controle
        B.fbGate += 0.25f * (jlimit (0.0f, 1.0f, B.env * 40.0f) - B.fbGate);
        B.toneA = onePoleCoef (1200.0, fsOs);
        B.toneLo = dbToLin (-6.0f * btone);
        B.toneHi = dbToLin (6.0f * btone);
        // dynamique : a droite une compression qui pompe, a gauche une porte (expandeur)
        const float envDb = linToDb (B.env);
        float grDb = 0;
        if (dyn > 0.001f)
        {
            const float ratio = 1.0f + dyn * 12.0f, th = -24.0f - dyn * 8.0f;
            if (envDb > th) grDb = -(envDb - th) * (1.0f - 1.0f / ratio);
            grDb += dyn * 14.0f;
        }
        else if (dyn < -0.001f)
        {
            const float th = -50.0f + 32.0f * -dyn;
            if (envDb < th) grDb = -jmin (70.0f, (th - envDb) * (1.0f + 5.0f * -dyn));
        }
        B.grTarget = dbToLin (grDb);
        meters.bandGr[(size_t) k].store (grDb - (dyn > 0 ? dyn * 14.0f : 0.0f), std::memory_order_relaxed);
        const bool muted = P.mute || (anySolo && !P.solo);
        B.levelTarget = muted ? 0.0f : dbToLin (P.level);
        B.mixTarget = P.mix / 100.0f;
    }
    outGainTarget = dbToLin (outDb);
    mixTarget = mix / 100.0f;
}

// ------------------------------------------------------------------------------------------------------------------
void Engine::processChunk (float* L, float* R, int n, const Snapshot& s)
{
    float* io[2] = { L, R };
    const int sub = kCtl * osFactor;
    for (int start = 0; start < n; start += sub)
    {
        const int len = jmin (sub, n - start);
        controlTick (s, jmax (1, len / osFactor));
        const float inv = 1.0f / (float) len;
        float dInc[kBands][2], cInc[kBands][2], gInc[kBands], lInc[kBands], xInc[kBands];
        for (int k = 0; k < kBands; ++k)
        {
            for (int c = 0; c < 2; ++c)
            {
                dInc[k][c] = (band[k].driveTarget[c] - band[k].drive[c]) * inv;
                cInc[k][c] = (band[k].compTarget[c] - band[k].comp[c]) * inv;
            }
            gInc[k] = (band[k].grTarget - band[k].gr) * inv;
            lInc[k] = (band[k].levelTarget - band[k].level) * inv;
            xInc[k] = (band[k].mixTarget - band[k].mix) * inv;
            band[k].sumIn = 0;
        }
        const float oInc = (outGainTarget - outGain) * inv, mInc = (mixTarget - mixAmt) * inv;
        const int nb = s.bands;
        float subPeak = 0, sIn = 0, sOut = 0;

        for (int i = start; i < start + len; ++i)
        {
            for (int k = 0; k < nb; ++k)
            {
                for (int c = 0; c < 2; ++c)
                {
                    band[k].drive[c] += dInc[k][c];
                    band[k].comp[c] += cInc[k][c];
                }
                band[k].gr += gInc[k];
                band[k].level += lInc[k];
                band[k].mix += xInc[k];
            }
            outGain += oInc;
            mixAmt += mInc;

            for (int c = 0; c < 2; ++c)
            {
                const float dry = io[c][i];
                float x = lowcutF.process (dry, c);
                if (thumpOn) x = thumpF.process (x, c);
                const float tl = toneLp[c].lp (x, toneA);
                x = tl * toneLo + (x - tl) * toneHi;
                const float ax = std::fabs (x);
                subPeak = ax > subPeak ? ax : subPeak;
                sIn += x * x;

                float bandIn[kBands];
                if (nb == 1) bandIn[0] = x;
                else if (nb == 2)
                {
                    bandIn[0] = xLP1b.process (xLP1a.process (x, c), c);
                    bandIn[1] = xHP1b.process (xHP1a.process (x, c), c);
                }
                else
                {
                    bandIn[0] = xAP2.process (xLP1b.process (xLP1a.process (x, c), c), c);
                    const float rest = xHP1b.process (xHP1a.process (x, c), c);
                    bandIn[1] = xLP2b.process (xLP2a.process (rest, c), c);
                    bandIn[2] = xHP2b.process (xHP2a.process (rest, c), c);
                }

                float wet = 0;
                for (int k = 0; k < nb; ++k)
                {
                    auto& B = band[k];
                    const float u = bandIn[k];
                    const float au = std::fabs (u);
                    B.env += (au > B.env ? envAtk : envRel) * (au - B.env);
                    float y = u;
                    if (B.on)
                    {
                        const float v = u + B.fbAmt * B.fbGate * B.fbMem[c];
                        const float d = v * B.drive[c];
                        B.sumIn += d * d;
                        const float z = B.sh[c].process (B.style, d, B.coefs);
                        const float zb = z - B.dc1[c] + dcR * B.dcY[c];
                        B.dc1[c] = z;
                        B.dcY[c] = zb;
                        if (B.fbAmt > 0.0f) B.fbMem[c] = ftanh (B.fbBp.process (zb, c));
                        const float lo = B.toneLp[c].lp (zb, B.toneA);
                        const float t = (lo * B.toneLo + (zb - lo) * B.toneHi) * B.comp[c] * B.gr;
                        y = u + (t - u) * B.mix;
                    }
                    wet += y * B.level;
                }

                if (highOn)
                {
                    if (highSteep) wet = highB.process (highA.process (wet, c), c);
                    wet = highLp[c].lp (wet, highPole);
                }
                const float o = (dry + (wet - dry) * mixAmt) * outGain;
                sOut += o * o;
                io[c][i] = o;
            }
        }
        envVal = jmax (envVal, subPeak);
        // les mesures, lissees (~60 ms)
        const float a = 1.0f - std::exp (-(float) len / (float) (fsOs * 0.06));
        const float norm = 1.0f / (float) (2 * len);
        msIn += a * (sIn * norm - msIn);
        msOut += a * (sOut * norm - msOut);
        float drv = 0;
        for (int k = 0; k < nb; ++k)
        {
            auto& B = band[k];
            const float m = B.on ? B.sumIn * norm : 0.0f;
            B.heat += a * (m - B.heat);
            drv = jmax (drv, B.heat);
        }
        for (int k = nb; k < kBands; ++k)
            band[k].heat *= 1.0f - a;
        msDrive = drv;
    }
}

void Engine::process (AudioBuffer<float>& buffer, const Snapshot& s)
{
    ScopedNoDenormals nd;
    const auto t0 = Time::getHighResolutionTicks();
    setQuality (s.quality);
    const int n = buffer.getNumSamples();
    const int nch = jmin (2, buffer.getNumChannels());
    if (n <= 0 || nch <= 0)
        return;

    // le sommeil : une seconde de silence complet a l'entree, plus rien a calculer (les queues sont finies)
    float inPeak = 0;
    for (int c = 0; c < nch; ++c)
        inPeak = jmax (inPeak, buffer.getMagnitude (c, 0, n));
    if (inPeak > 1.0e-6f) { silent = 0; asleep = false; }
    else silent += n;
    if (!asleep && silent > (int) fs)
    {
        asleep = true;
        reset();
        silent = (int) fs + 1;
    }
    if (asleep)
    {
        buffer.clear();
        const double ph = n / fs;
        for (int l = 0; l < 2; ++l)
        {
            const double hz = s.lfo[l].sync ? (s.bpm / 60.0) / lfoDivBeats (s.lfo[l].div) : (double) s.lfo[l].rate;
            lfoPhase[l] = std::fmod (lfoPhase[l] + hz * ph, 1.0);
        }
        msIn *= 0.5f; msOut *= 0.5f; msDrive *= 0.5f;
        for (auto& b : band) b.heat *= 0.5f;
    }
    else
    {
        const float ig = dbToLin (s.in);
        Snapshot local = s;
        for (int pos = 0; pos < n; pos += maxBlock)
        {
            const int len = jmin (maxBlock, n - pos);
            float* wl = work.getWritePointer (0);
            float* wr = work.getWritePointer (1);
            const float* sl = buffer.getReadPointer (0, pos);
            const float* sr = buffer.getReadPointer (nch > 1 ? 1 : 0, pos);
            for (int i = 0; i < len; ++i)
            {
                float l = sl[i] * ig, r = sr[i] * ig;
                if (s.midSide) { const float m = (l + r) * 0.5f, d = (l - r) * 0.5f; l = m; r = d; }
                wl[i] = l;
                wr[i] = r;
            }
            local.ppq = s.ppq + (pos / fs) * (s.bpm / 60.0);
            {
                int s1, n1, s2, n2;
                fifoIn.prepareToWrite (len, s1, n1, s2, n2);
                for (int i = 0; i < n1; ++i) fifoInData[(size_t) (s1 + i)] = s.midSide ? wl[i] : 0.5f * (wl[i] + wr[i]);
                for (int i = 0; i < n2; ++i) fifoInData[(size_t) (s2 + i)] = s.midSide ? wl[n1 + i] : 0.5f * (wl[n1 + i] + wr[n1 + i]);
                fifoIn.finishedWrite (n1 + n2);
            }
            if (osFactor > 1)
            {
                dsp::AudioBlock<float> blk (work.getArrayOfWritePointers(), 2, (size_t) len);
                auto up = oversamplers[(size_t) quality]->processSamplesUp (blk);
                processChunk (up.getChannelPointer (0), up.getChannelPointer (1), (int) up.getNumSamples(), local);
                oversamplers[(size_t) quality]->processSamplesDown (blk);
            }
            else
                processChunk (wl, wr, len, local);

            float* dl = buffer.getWritePointer (0, pos);
            float* dr = nch > 1 ? buffer.getWritePointer (1, pos) : nullptr;
            float pk = 0;
            for (int i = 0; i < len; ++i)
            {
                float l = wl[i], r = wr[i];
                if (s.midSide) { const float m = l, d = r; l = m + d; r = m - d; }
                dl[i] = l;
                if (dr != nullptr) dr[i] = r;
                pk = jmax (pk, std::fabs (l), std::fabs (r));
            }
            peakOut = jmax (peakOut * 0.9f, pk);
            // le spectre de la sortie, en mono
            int s1, n1, s2, n2;
            fifo.prepareToWrite (len, s1, n1, s2, n2);
            for (int i = 0; i < n1; ++i) fifoData[(size_t) (s1 + i)] = 0.5f * (dl[i] + (dr ? dr[i] : dl[i]));
            for (int i = 0; i < n2; ++i) fifoData[(size_t) (s2 + i)] = 0.5f * (dl[n1 + i] + (dr ? dr[n1 + i] : dl[n1 + i]));
            fifo.finishedWrite (n1 + n2);
        }
    }

    meters.inRms.store (std::sqrt (msIn), std::memory_order_relaxed);
    meters.outRms.store (std::sqrt (msOut), std::memory_order_relaxed);
    meters.driveRms.store (std::sqrt (msDrive), std::memory_order_relaxed);
    meters.outPeak.store (peakOut, std::memory_order_relaxed);
    for (int k = 0; k < kBands; ++k)
        meters.bandHeat[(size_t) k].store (band[k].active ? std::sqrt (band[k].heat) : 0.0f, std::memory_order_relaxed);

    const double used = (double) (Time::getHighResolutionTicks() - t0) / (double) Time::getHighResolutionTicksPerSecond();
    const float load = (float) (used / (n / fs));
    meters.cpu.store (meters.cpu.load (std::memory_order_relaxed) * 0.9f + 0.1f * load, std::memory_order_relaxed);
}
} // namespace mmdisto
