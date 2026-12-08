// MM-FILTER : le banc (2026-12-07). Sans hote : 1) chaque type x circuit x pente, avec DRIVE, LFO et enveloppe a fond :
// pas de NaN, pas d'explosion, pas de silence ; 2) la reponse mesuree (sinus) suit la courbe de l'ecran ; 3) le LFO tourne
// a la bonne vitesse (Hz et cale sur le tempo) ; 4) l'enveloppe suit l'entree, et le sidechain externe ; 5) presets ;
// 6) la charge ; 7) la taille de la fenetre ; 8) les captures de la face (PNG).
#include <cmath>
#include <cstdio>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "../src/PluginEditor.h"
#include "../src/PluginProcessor.h"
#include "../src/Presets.h"

namespace mmfilter
{
void faceTick (MMFilterEditor&, int);
void faceSetCaptureScale (MMFilterEditor&, float);
void faceHover (MMFilterEditor&, float, float);
} // namespace mmfilter

using namespace juce;
using namespace mmfilter;

static int failures = 0;
#define CHECK(cond, ...)                                                                                                                                                     \
    do                                                                                                                                                                       \
    {                                                                                                                                                                        \
        if (! (cond))                                                                                                                                                        \
        {                                                                                                                                                                    \
            ++failures;                                                                                                                                                      \
            std::printf ("ECHEC %s:%d : ", __FILE__, __LINE__);                                                                                                              \
            std::printf (__VA_ARGS__);                                                                                                                                       \
            std::printf ("\n");                                                                                                                                              \
        }                                                                                                                                                                    \
    } while (0)

static void set (MMFilterProcessor& p, const String& pid, float v)
{
    auto* prm = p.apvts.getParameter (pid);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}
static void resetAll (MMFilterProcessor& p)
{
    for (auto* prm : p.getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (prm))
            rp->setValueNotifyingHost (rp->getDefaultValue());
}

// Un signal de musique : grosse caisse, basse en dents de scie, caisse claire, charleston, accords
static void fillShow (AudioBuffer<float>& b, double fs, int64 start, float gain = 1.0f)
{
    Random r (777 + (int) start);
    const double pi2 = 2 * MathConstants<double>::pi;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = (double) (start + i) / fs;
        const double beat = std::fmod (t, 0.5);
        const double kick = std::sin (pi2 * (48 + 110 * std::exp (-beat * 32)) * beat) * std::exp (-beat * 8) * 0.55;
        double bass = 0;
        for (int h = 1; h <= 12; ++h)
            bass += std::sin (pi2 * 55.0 * h * t) / h;
        bass *= 0.08 * (0.35 + 0.65 * std::exp (-std::fmod (t, 0.25) * 6));
        const double sn = std::fmod (t + 0.5, 1.0);
        const double snare = ((r.nextFloat() * 2 - 1) * 0.22 + std::sin (pi2 * 190 * sn) * 0.16) * std::exp (-sn * 16);
        const double hat = (r.nextFloat() * 2 - 1) * 0.10 * std::exp (-std::fmod (t + 0.125, 0.25) * 50);
        double pad = 0;
        for (double f : { 220.0, 261.6, 329.6, 440.0 })
            for (int h = 1; h <= 6; ++h)
                pad += std::sin (pi2 * f * h * t + h) / (h * 1.5);
        pad *= 0.025;
        const float l = (float) ((kick + bass + snare + hat + pad) * gain), rr = (float) ((kick + bass + snare - hat + pad * 0.9) * gain);
        b.setSample (0, i, l);
        b.setSample (1, i, rr);
    }
}

// Joue 'secs' secondes de musique : rend le RMS de sortie, et si tout est fini, la crete
static double run (MMFilterProcessor& p, double secs, bool& finite, float& peak, double fs = 48000)
{
    const int bs = 256;
    AudioBuffer<float> b (2, bs);
    MidiBuffer m;
    double acc = 0;
    int64 cnt = 0;
    finite = true;
    peak = 0;
    for (int64 pos = 0; pos < (int64) (secs * fs); pos += bs)
    {
        fillShow (b, fs, pos);
        p.processBlock (b, m);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < bs; ++i)
            {
                const float v = b.getSample (c, i);
                if (! std::isfinite (v)) finite = false;
                peak = jmax (peak, std::abs (v));
                acc += (double) v * v;
                ++cnt;
            }
    }
    return std::sqrt (acc / (double) jmax ((int64) 1, cnt));
}

// Le gain mesure (dB) d'un sinus de frequence f a travers le plugin
static float gainAt (MMFilterProcessor& p, float f, double fs = 48000)
{
    p.engine.reset();
    const int bs = 256, total = (int) (fs * 0.6);
    AudioBuffer<float> b (2, bs);
    MidiBuffer m;
    double accIn = 0, accOut = 0;
    for (int pos = 0; pos < total; pos += bs)
    {
        for (int i = 0; i < bs; ++i)
        {
            const float v = 0.1f * (float) std::sin (2 * MathConstants<double>::pi * f * (pos + i) / fs);
            b.setSample (0, i, v);
            b.setSample (1, i, v);
        }
        const bool measure = pos > total / 2;
        if (measure)
            for (int i = 0; i < bs; ++i) accIn += (double) b.getSample (0, i) * b.getSample (0, i);
        p.processBlock (b, m);
        if (measure)
            for (int i = 0; i < bs; ++i) accOut += (double) b.getSample (0, i) * b.getSample (0, i);
    }
    return (float) (10.0 * std::log10 (jmax (1e-20, accOut) / jmax (1e-20, accIn)));
}

// AUTO SHIFT : la hauteur d'un signal (autocorrelation, premier pic a 90 % du plus haut)
static float pitchOf (const float* x, int n, double fs)
{
    const int lo = (int) (fs / 1500), hi = (int) (fs / 35);
    std::vector<double> r ((size_t) hi + 2, 0.0);
    double r0 = 0;
    const int W = n - hi - 2;
    for (int j = 0; j < W; ++j) r0 += (double) x[j] * x[j];
    double best = 0;
    for (int t = lo; t <= hi; ++t)
    {
        double a = 0, e = 0;
        for (int j = 0; j < W; ++j) { a += (double) x[j] * x[j + t]; e += (double) x[j + t] * x[j + t]; }
        r[(size_t) t] = a / std::sqrt (jmax (1e-12, r0 * e));
        best = jmax (best, r[(size_t) t]);
    }
    if (best < 0.3) return 0.0f;
    for (int t = lo + 1; t < hi; ++t)
        if (r[(size_t) t] > 0.9 * best && r[(size_t) t] >= r[(size_t) t - 1] && r[(size_t) t] >= r[(size_t) t + 1])
        {
            const double a = r[(size_t) t - 1], b = r[(size_t) t], c = r[(size_t) t + 1], den = a - 2 * b + c;
            const double tf = t + (std::abs (den) > 1e-12 ? 0.5 * (a - c) / den : 0.0);
            return (float) (fs / tf);
        }
    return 0.0f;
}
// Une voix synthetique (5 harmoniques) a f Hz : rend la hauteur de la sortie sur les 0,25 dernieres secondes
static float shiftRun (MMFilterProcessor& p, float f, double secs, double fs, std::function<void (MidiBuffer&, int64)> midi = {}, float* rmsOut = nullptr)
{
    p.engine.reset();
    const int bs = 256;
    AudioBuffer<float> b (2, bs);
    std::vector<float> tail;
    double acc = 0;
    int64 cnt = 0;
    const int64 total = (int64) (secs * fs);
    double ph = 0;
    for (int64 pos = 0; pos < total; pos += bs)
    {
        MidiBuffer m;
        if (midi) midi (m, pos);
        for (int i = 0; i < bs; ++i)
        {
            ph += f / fs;
            float v = 0;
            for (int h = 1; h <= 5; ++h) v += (float) std::sin (2 * MathConstants<double>::pi * ph * h) * 0.2f / (float) h;
            b.setSample (0, i, v);
            b.setSample (1, i, v);
        }
        p.processBlock (b, m);
        if (pos > total - (int64) (fs * 0.25))
            for (int i = 0; i < bs; ++i)
            {
                tail.push_back (b.getSample (0, i));
                acc += (double) b.getSample (0, i) * b.getSample (0, i);
                ++cnt;
            }
    }
    if (rmsOut != nullptr) *rmsOut = (float) std::sqrt (acc / jmax ((int64) 1, cnt));
    return pitchOf (tail.data(), (int) tail.size(), fs);
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const String outDir = argc > 1 ? argv[1] : "out";
    File (File::getCurrentWorkingDirectory().getChildFile (outDir)).createDirectory();
    const double fs = 48000;

    // --- 1) types x circuits x pentes x options ---
    {
        MMFilterProcessor p;
        p.prepareToPlay (fs, 256);
        int combos = 0;
        for (int t = 0; t < kNumTypes; ++t)
            for (int c = 0; c < 4; ++c)
                for (int sl = 0; sl < 4; ++sl)
                    for (int opt = 0; opt < 3; ++opt)
                    {
                        if (! usesCircuit (t) && c > 0) continue;
                        if (! usesSlope (t) && sl > 0) continue;
                        resetAll (p);
                        set (p, "type", (float) t);
                        set (p, "circuit", (float) c);
                        set (p, "slope", (float) sl);
                        set (p, "freq", 900);
                        set (p, "dj", -60);
                        if (opt == 1) { set (p, "res", 100); set (p, "drive", 24); set (p, "morph", 50); set (p, "dj", 90); }
                        if (opt == 2)
                        {
                            set (p, "res", 85); set (p, "lfoamt", 100); set (p, "lforate", 40); set (p, "lfowave", 7); set (p, "envamt", -100); set (p, "envatk", 0.1f);
                            set (p, "morph", 100); set (p, "lfostereo", 1); set (p, "lfospin", 100); set (p, "freq", 20000);
                        }
                        bool fin;
                        float pk;
                        const double o = run (p, 0.8, fin, pk);
                        CHECK (fin, "NaN/inf type %s circuit %d pente %d option %d", typeNames()[t].toRawUTF8(), c, sl, opt);
                        CHECK (pk < 16.0f, "crete %.2f type %s circuit %d pente %d option %d", pk, typeNames()[t].toRawUTF8(), c, sl, opt);
                        CHECK (o > 0.001, "silence type %s circuit %d pente %d option %d (rms %.4f)", typeNames()[t].toRawUTF8(), c, sl, opt, o);
                        ++combos;
                    }
        // changer de type pendant que ca joue : pas de saut
        resetAll (p);
        bool fin;
        float pk;
        for (int k = 0; k < 20; ++k)
        {
            set (p, "type", (float) (k % kNumTypes));
            set (p, "circuit", (float) (k % 4));
            run (p, 0.1, fin, pk);
            CHECK (fin && pk < 4.0f, "changement de type %d : crete %.2f", k, pk);
        }
        std::printf ("types x circuits x pentes x options : %d combinaisons ok\n", combos);
    }

    // --- 2) la reponse mesuree suit la courbe de l'ecran (circuits lineaires, niveau faible) ---
    {
        MMFilterProcessor p;
        p.prepareToPlay (fs, 256);
        struct Case { int type, circuit, slope; float freq, res, morph; };
        const Case cases[] = { { LowPass, Clean, 2, 1000, 0, 0 }, { LowPass, Clean, 1, 2000, 60, 0 }, { HighPass, Clean, 2, 1000, 30, 0 },
                               { BandPass, Clean, 1, 1000, 50, 0 }, { Notch, Clean, 1, 1000, 0, 0 },  { Morph, Clean, 2, 800, 20, 50 },
                               { LowPass, Ladder, 2, 1000, 40, 0 }, { HighPass, Ladder, 1, 500, 0, 0 }, { LowPass, Clean, 3, 1000, 0, 0 },
                               { LowPass, Clean, 0, 1000, 0, 0 }, { NotchLP, Clean, 2, 4000, 0, 70 }, { Vowel, Clean, 0, 1000, 40, 25 } };
        float worst = 0;
        for (auto& k : cases)
        {
            resetAll (p);
            set (p, "type", (float) k.type);
            set (p, "circuit", (float) k.circuit);
            set (p, "slope", (float) k.slope);
            set (p, "freq", k.freq);
            set (p, "res", k.res);
            set (p, "morph", k.morph);
            Snapshot s;
            p.fillSnapshot (s);
            for (float f : { 100.0f, 400.0f, 1000.0f, 2500.0f, 8000.0f })
            {
                const float meas = gainAt (p, f);
                const float calc = Decibels::gainToDecibels (std::abs (Engine::response (s, k.freq, 0, f)), -120.0f);
                if (calc > -40.0f)
                {
                    const float d = std::abs (meas - calc);
                    worst = jmax (worst, d);
                    CHECK (d < (calc < -18.0f ? 3.5f : 2.0f), "%s %s %s dB, %.0f Hz : mesure %.1f dB, ecran %.1f dB", typeNames()[k.type].toRawUTF8(), circuitNames()[k.circuit].toRawUTF8(),
                           slopeNames()[k.slope].toRawUTF8(), f, meas, calc);
                }
                else
                    CHECK (meas < -25.0f, "%s %.0f Hz : ecran %.1f dB, mesure %.1f dB", typeNames()[k.type].toRawUTF8(), f, calc, meas);
            }
        }
        // LOW PASS 24 a 1 kHz : 8 kHz est coupe d'au moins 40 dB
        resetAll (p);
        set (p, "freq", 1000);
        const float lo = gainAt (p, 100), hi = gainAt (p, 8000);
        std::printf ("reponse : ecart max %.2f dB ; LP 24 1 kHz : %.1f dB a 100 Hz, %.1f dB a 8 kHz\n", worst, lo, hi);
        CHECK (std::abs (lo) < 0.5f && hi < -40.0f, "LP 24 : %.1f / %.1f dB", lo, hi);
    }

    // --- 3) le LFO : la vitesse en Hz, et cale sur le tempo ---
    {
        MMFilterProcessor p;
        p.prepareToPlay (fs, 256);
        resetAll (p);
        set (p, "lfoamt", 50);
        set (p, "lforate", 2.0f);
        AudioBuffer<float> b (2, 256);
        MidiBuffer m;
        float last = p.engine.meters.phL.load();
        int wraps = 0;
        for (int k = 0; k < (int) (fs * 5 / 256); ++k)
        {
            fillShow (b, fs, k * 256);
            p.processBlock (b, m);
            const float ph = p.engine.meters.phL.load();
            if (ph < last - 0.5f) ++wraps;
            last = ph;
        }
        std::printf ("LFO 2 Hz : %d cycles en 5 s\n", wraps);
        CHECK (wraps >= 9 && wraps <= 10, "LFO 2 Hz : %d cycles en 5 s", wraps);
        // PHASE 180 : R a l'oppose de L
        set (p, "lfophase", 180);
        p.processBlock (b, m);
        const float dph = std::abs (p.engine.meters.phR.load() - p.engine.meters.phL.load());
        CHECK (std::abs (dph - 0.5f) < 0.02f, "PHASE 180 : ecart %.3f", dph);
        // SYNC 1/4 a 120 BPM, en lecture : la phase suit la position de l'hote
        Snapshot s;
        p.fillSnapshot (s);
        s.lfomode = ModeSync;
        s.lfosync = 7; // 1/4
        s.playing = true;
        s.bpm = 120;
        s.ppq = 10.25;
        s.lfooffset = 0;
        s.lfoamt = 50;
        AudioBuffer<float> one (2, 16);
        one.clear();
        p.engine.process (one, nullptr, s);
        CHECK (std::abs (p.engine.meters.phL.load() - 0.25f - 16.0f / 24000.0f) < 0.01f, "SYNC 1/4 : phase %.3f au lieu de 0,25", p.engine.meters.phL.load());
        std::printf ("LFO : ok\n");
    }

    // --- 4) l'enveloppe : suit l'entree ; le sidechain externe pilote seul ---
    {
        MMFilterProcessor p;
        p.prepareToPlay (fs, 256);
        resetAll (p);
        Snapshot s;
        set (p, "envamt", 80);
        p.fillSnapshot (s);
        AudioBuffer<float> main (2, 256), sc (2, 256);
        float quiet = 0, loud = 0;
        for (int k = 0; k < 200; ++k)
        {
            main.clear();
            if (k >= 100) fillShow (main, fs, k * 256);
            p.engine.process (main, nullptr, s);
            if (k == 99) quiet = p.engine.meters.env.load();
            if (k == 199) loud = jmax (loud, p.engine.meters.env.load());
        }
        std::printf ("enveloppe : %.2f au silence, %.2f avec la musique\n", quiet, loud);
        CHECK (quiet < 0.05f && loud > 0.5f, "enveloppe : %.2f / %.2f", quiet, loud);
        // le sidechain : l'entree principale muette, la musique sur le sidechain
        s.scext = 1;
        s.scmix = 100;
        p.engine.reset();
        float ext = 0;
        for (int k = 0; k < 100; ++k)
        {
            main.clear();
            fillShow (sc, fs, k * 256);
            p.engine.process (main, &sc, s);
            ext = p.engine.meters.env.load();
        }
        std::printf ("sidechain : enveloppe %.2f (entree principale muette)\n", ext);
        CHECK (ext > 0.5f, "sidechain : enveloppe %.2f", ext);
        // LISTEN : on entend le sidechain
        s.sclisten = 1;
        fillShow (sc, fs, 0);
        main.clear();
        p.engine.process (main, &sc, s);
        CHECK (main.getRMSLevel (0, 0, 256) > 0.01f, "LISTEN : silence");
    }

    // --- 5) presets ---
    {
        MMFilterProcessor p;
        p.prepareToPlay (fs, 256);
        for (int pr = 0; pr < p.getNumPrograms(); ++pr)
        {
            p.setCurrentProgram (pr);
            bool fin;
            float pk;
            const double o = run (p, 2.0, fin, pk);
            CHECK (fin && pk < 8.0f && o > 0.002, "preset %s : fini %d crete %.2f rms %.4f", p.getProgramName (pr).toRawUTF8(), (int) fin, pk, o);
            std::printf ("  preset %-18s rms %.3f  crete %.2f\n", p.getProgramName (pr).toRawUTF8(), o, pk);
        }
    }

    // --- 6) la charge (pire cas par type : 48 dB, resonance, LFO, enveloppe, sidechain filtre, CLIP) ---
    {
        MMFilterProcessor p;
        p.prepareToPlay (fs, 256);
        for (int t = 0; t < kNumTypes; ++t)
            for (int c : { 0, 3 })
            {
                if (! usesCircuit (t) && c > 0) continue;
                resetAll (p);
                set (p, "type", (float) t);
                set (p, "circuit", (float) c);
                set (p, "slope", 3);
                set (p, "res", 60);
                set (p, "drive", 6);
                set (p, "lfoamt", 50);
                set (p, "envamt", 40);
                set (p, "scfilt", 1);
                set (p, "clip", 1);
                // la musique est calculee avant : on ne mesure que le plugin
                static AudioBuffer<float> song;
                if (song.getNumSamples() == 0) { song.setSize (2, (int) (fs * 4)); fillShow (song, fs, 0); }
                AudioBuffer<float> b (2, 256);
                MidiBuffer mb;
                const auto t0 = Time::getMillisecondCounterHiRes();
                for (int pos = 0; pos + 256 <= song.getNumSamples(); pos += 256)
                {
                    for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, song, c, pos, 256);
                    p.processBlock (b, mb);
                }
                const double ms = Time::getMillisecondCounterHiRes() - t0;
                std::printf ("charge %-10s %-6s : %.2f %% d'un coeur\n", typeNames()[t].toRawUTF8(), usesCircuit (t) ? circuitNames()[c].toRawUTF8() : "", ms / 40.0);
            }
    }

    // --- 9) AUTO PAN : la gauche et la droite en opposition (PANNING), ensemble (TREMOLO), a la bonne vitesse ---
    {
        MMFilterProcessor p;
        p.prepareToPlay (fs, 256);
        for (int mode = 0; mode < 2; ++mode)
        {
            resetAll (p);
            set (p, "filon", 0);
            set (p, "panon", 1);
            set (p, "panamt", 100);
            set (p, "panmode", (float) mode);
            set (p, "panrate", 2.0f);
            p.engine.reset();
            AudioBuffer<float> b (2, 480);
            MidiBuffer m;
            std::vector<float> eL, eR;
            for (int blk = 0; blk < 200; ++blk) // 2 s, un point toutes les 10 ms
            {
                for (int i = 0; i < 480; ++i)
                {
                    const float v = 0.1f * (float) std::sin (2 * MathConstants<double>::pi * 1000.0 * (blk * 480 + i) / fs);
                    b.setSample (0, i, v);
                    b.setSample (1, i, v);
                }
                p.processBlock (b, m);
                eL.push_back (b.getRMSLevel (0, 0, 480));
                eR.push_back (b.getRMSLevel (1, 0, 480));
            }
            float mnL = 1, mxL = 0, corr = 0, mL = 0, mR = 0;
            for (size_t k = 20; k < eL.size(); ++k) { mnL = jmin (mnL, eL[k]); mxL = jmax (mxL, eL[k]); mL += eL[k]; mR += eR[k]; }
            mL /= (float) (eL.size() - 20);
            mR /= (float) (eR.size() - 20);
            int cross = 0;
            for (size_t k = 21; k < eL.size(); ++k)
            {
                corr += (eL[k] - mL) * (eR[k] - mR);
                if ((eL[k] - mL) * (eL[k - 1] - mL) < 0) ++cross;
            }
            CHECK (mnL < 0.15f * mxL, "AUTO PAN %s : la gauche ne s'efface pas (%.3f .. %.3f)", panModeNames()[mode].toRawUTF8(), mnL, mxL);
            CHECK (mode == 0 ? corr < 0 : corr > 0, "AUTO PAN %s : gauche / droite %s", panModeNames()[mode].toRawUTF8(), mode == 0 ? "pas en opposition" : "pas ensemble");
            CHECK (cross >= 6 && cross <= 8, "AUTO PAN %s : %d passages en 1,8 s a 2 Hz (attendu 7)", panModeNames()[mode].toRawUTF8(), cross);
            std::printf ("AUTO PAN %-8s : %.3f .. %.3f, %d passages, correlation %s\n", panModeNames()[mode].toRawUTF8(), mnL, mxL, cross, corr < 0 ? "-" : "+");
        }
        // chaque forme, avec SHAPE, ATTACK, DYN RATE, HARMONIC, VINTAGE : fini, pas de silence
        for (int w = 0; w < 9; ++w)
        {
            resetAll (p);
            set (p, "panon", 1);
            set (p, "panwave", (float) w);
            set (p, "panamt", 100);
            set (p, "panshape", w % 2 ? 60.0f : -60.0f);
            set (p, "panatk", 120);
            set (p, "pandyn", 50);
            set (p, "panharm", (float) (w % 2));
            set (p, "panvint", (float) ((w / 2) % 2));
            set (p, "panratemode", 2);
            bool fin;
            float pk;
            const double rms = run (p, 1.0, fin, pk, fs);
            CHECK (fin && pk < 4 && rms > 1e-3, "AUTO PAN %s : fini %d crete %.2f rms %.4f", panWaveNames()[w].toRawUTF8(), (int) fin, pk, rms);
        }
        CHECK (p.getLatencySamples() == 0, "AUTO PAN : latence %d", p.getLatencySamples());
    }

    // --- 10) AUTO SHIFT : decalage, correction (gamme), MIDI, latence annoncee et alignement du DRY/WET ---
    {
        MMFilterProcessor p;
        p.prepareToPlay (fs, 256);
        auto base = [&] {
            resetAll (p);
            set (p, "filon", 0);
            set (p, "shon", 1);
            p.processBlock (*std::make_unique<AudioBuffer<float>> (2, 16), *std::make_unique<MidiBuffer>());
        };
        auto near = [] (float got, float want, float cents) { return got > 0 && std::abs (1200.0f * std::log2 (got / want)) < cents; };
        base();
        CHECK (p.getLatencySamples() == 2400, "AUTO SHIFT MID : latence %d, attendu 2400", p.getLatencySamples());
        std::printf ("AUTO SHIFT : latence MID %d ech. (%.0f ms)\n", p.getLatencySamples(), p.getLatencySamples() / fs * 1000);
        struct Case { const char* name; float in, want; std::function<void()> setup; };
        std::vector<Case> cases = {
            { "SEMI +12", 220, 440, [&] { set (p, "shstr", 0); set (p, "shsemi", 12); } },
            { "SEMI -12", 220, 110, [&] { set (p, "shstr", 0); set (p, "shsemi", -12); } },
            { "SEMI +7 FORMANT FOLLOW 0", 220, 329.63f, [&] { set (p, "shstr", 0); set (p, "shsemi", 7); set (p, "shfol", 0); } },
            { "SEMI -5 FORMANT +40", 220, 164.81f, [&] { set (p, "shstr", 0); set (p, "shsemi", -5); set (p, "shform", 40); } },
            { "CORRECTION CHROMATIC (226 Hz)", 226, 220, [&] {} },
            { "CORRECTION SANS LISSAGE (215 Hz)", 215, 220, [&] { set (p, "shsmooth", 0); } },
            { "C MAJOR (238 Hz > B3)", 238, 246.94f, [&] { set (p, "shscale", 1); } },
            { "F# MINOR (199 Hz > G#3)", 199, 207.65f, [&] { set (p, "shscale", 2); set (p, "shroot", 6); } },
            { "DEGREES +2 C MAJOR (220 > C4)", 220, 261.63f, [&] { set (p, "shscale", 1); set (p, "shdeg", 2); } },
            { "BASS RANGE -12 (82 Hz)", 82.41f, 41.2f, [&] { set (p, "shrange", 2); set (p, "shstr", 0); set (p, "shsemi", -12); } },
            { "HIGH RANGE LIVE +5 (440 Hz)", 440, 587.33f, [&] { set (p, "shrange", 0); set (p, "shlive", 1); set (p, "shstr", 0); set (p, "shsemi", 5); } },
        };
        for (auto& c : cases)
        {
            base();
            c.setup();
            const float got = shiftRun (p, c.in, 1.5, fs);
            CHECK (near (got, c.want, 25), "AUTO SHIFT %s : %.1f Hz, attendu %.1f", c.name, got, c.want);
            std::printf ("AUTO SHIFT %-34s : %.2f Hz (attendu %.2f)\n", c.name, got, c.want);
        }
        // MIDI : la note jouee donne la hauteur (mono, puis un accord en poly)
        {
            base();
            set (p, "shmidi", 1);
            const float got = shiftRun (p, 220, 1.5, fs, [] (MidiBuffer& m, int64 pos) { if (pos == 0) m.addEvent (MidiMessage::noteOn (1, 64, (uint8) 100), 0); });
            CHECK (near (got, 329.63f, 25), "AUTO SHIFT MIDI MONO : %.1f Hz, attendu 329.6", got);
            std::printf ("AUTO SHIFT MIDI MONO E4                    : %.2f Hz\n", got);
            float rms = 0;
            shiftRun (p, 220, 1.0, fs, [] (MidiBuffer& m, int64 pos) {
                if (pos == 0) m.addEvent (MidiMessage::noteOn (1, 64, (uint8) 100), 0);
                if (pos == 256 * 40) m.addEvent (MidiMessage::noteOff (1, 64), 0);
            }, &rms);
            CHECK (rms < 1e-4f, "AUTO SHIFT MIDI : pas de silence apres la note (rms %.5f)", rms);
            set (p, "shpoly", 1);
            float rmsPoly = 0;
            shiftRun (p, 220, 1.5, fs, [] (MidiBuffer& m, int64 pos) {
                if (pos == 0) for (int n : { 57, 60, 64 }) m.addEvent (MidiMessage::noteOn (1, n, (uint8) 100), 0);
            }, &rmsPoly);
            CHECK (rmsPoly > 0.05f, "AUTO SHIFT MIDI POLY : trop faible (%.4f)", rmsPoly);
            std::printf ("AUTO SHIFT MIDI POLY (A3 C4 E4) rms %.3f, silence apres la note rms %.6f\n", rmsPoly, rms);
        }
        // DRY/WET a 50 % sans decalage : le mouille est aligne sur le sec (sinon le sinus s'annulerait en partie)
        {
            base();
            set (p, "shstr", 0);
            set (p, "mix", 50);
            float rms = 0;
            shiftRun (p, 220, 1.5, fs, {}, &rms);
            float ref = 0;
            set (p, "shon", 0);
            shiftRun (p, 220, 1.0, fs, {}, &ref);
            CHECK (std::abs (Decibels::gainToDecibels (rms / ref)) < 1.5f, "AUTO SHIFT : DRY/WET 50 %% desaligne (%.2f dB)", Decibels::gainToDecibels (rms / ref));
            std::printf ("AUTO SHIFT : DRY/WET 50 %% sans decalage %.2f dB face au sec\n", Decibels::gainToDecibels (rms / ref));
        }
        // tout a fond (vibrato, LFO, formants) sur la musique : fini ; la charge
        {
            base();
            set (p, "shrange", 2);
            set (p, "vibamt", 120);
            set (p, "vibnat", 1);
            set (p, "shlpitch", 3);
            set (p, "shlform", 50);
            set (p, "shlvol", 60);
            set (p, "shlpan", 60);
            set (p, "shlwave", 7);
            set (p, "shform", -40);
            set (p, "panon", 1);
            set (p, "filon", 1);
            p.processBlock (*std::make_unique<AudioBuffer<float>> (2, 16), *std::make_unique<MidiBuffer>());
            bool fin;
            float pk;
            const auto t0 = Time::getMillisecondCounterHiRes();
            const double rms = run (p, 4.0, fin, pk, fs);
            const double ms = Time::getMillisecondCounterHiRes() - t0;
            CHECK (fin && pk < 4 && rms > 1e-3, "AUTO SHIFT a fond : fini %d crete %.2f rms %.4f", (int) fin, pk, rms);
            std::printf ("charge FILTER + AUTO PAN + AUTO SHIFT BASS : %.2f %% d'un coeur (avec la musique)\n", ms / 40.0);
        }
        set (p, "shon", 0);
        p.processBlock (*std::make_unique<AudioBuffer<float>> (2, 16), *std::make_unique<MidiBuffer>());
        CHECK (p.getLatencySamples() == 0, "AUTO SHIFT coupe : latence %d", p.getLatencySamples());
    }

    // --- 7) la taille de la fenetre : une instance neuve s'ouvre a kOpenW (ou ce que l'ecran permet), une fenetre
    // rouverte garde la taille choisie, et le projet la garde aussi (le bogue de MM-DISTO / MM-DELAY du 7 dec) ---
    {
        auto fit = [] (int want) {
            int w = want;
            if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay())
                w = jmin (w, (int) (d->userArea.getWidth() * 0.97), (int) ((d->userArea.getHeight() - 40) * MMFilterEditor::kW / MMFilterEditor::kH));
            return jlimit (MMFilterEditor::kW * 60 / 100, MMFilterEditor::kW * 160 / 100, w);
        };
        MMFilterProcessor p;
        p.prepareToPlay (fs, 256);
        const int open = fit (MMFilterEditor::kOpenW), mine = fit (MMFilterEditor::kOpenW - 140);
        {
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            CHECK (ed->getWidth() == open, "instance neuve : %d de large, attendu %d", ed->getWidth(), open);
            CHECK (std::abs (ed->getHeight() - open * MMFilterEditor::kH / MMFilterEditor::kW) <= 1, "instance neuve : hauteur %d", ed->getHeight());
            ed->setSize (mine, mine * MMFilterEditor::kH / MMFilterEditor::kW);
        }
        {
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            CHECK (ed->getWidth() == mine, "fenetre rouverte : %d de large, attendu %d", ed->getWidth(), mine);
        }
        MemoryBlock st;
        p.getStateInformation (st);
        MMFilterProcessor q;
        q.setStateInformation (st.getData(), (int) st.getSize());
        {
            std::unique_ptr<AudioProcessorEditor> ed (q.createEditor());
            CHECK (ed->getWidth() == mine, "projet rouvert : %d de large, attendu %d", ed->getWidth(), mine);
        }
        std::printf ("taille de la fenetre : neuve %d, rouverte %d (ecran : %s)\n", open, mine,
                     Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr
                         ? Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea.toString().toRawUTF8() : "?");
    }

    // --- 8) la face ---
    {
        // une voix chantee un peu fausse (pour AUTO SHIFT) : A3, C4, D4, E4, a +-35 cents, avec un vibrato
        auto voice = [] (AudioBuffer<float>& b, double fs, int64 start) {
            static double ph = 0;
            static const float notes[] = { 57.3f, 60.35f, 61.7f, 64.25f, 62.3f, 59.65f };
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const double t = (double) (start + i) / fs;
                const int k = (int) (t / 0.45) % 6;
                const double in = std::fmod (t, 0.45);
                const float m = notes[k] + 0.15f * (float) std::sin (2 * MathConstants<double>::pi * 5.5 * t);
                ph += 440.0 * std::pow (2.0, (m - 69.0) / 12.0) / fs;
                float v = 0;
                for (int h = 1; h <= 8; ++h) v += (float) std::sin (2 * MathConstants<double>::pi * ph * h) * 0.22f / (float) h;
                v *= in < 0.38 ? (float) jmin (1.0, in / 0.02) : 0.0f;
                b.setSample (0, i, v);
                b.setSample (1, i, v);
            }
        };
        auto shoot = [&] (const String& name, std::function<void (MMFilterProcessor&)> setup, float hx = -1, float hy = -1, int frames = 90, int pageNo = 0,
                          bool sing = false, std::function<void (MidiBuffer&, int)> midi = {}) {
            MMFilterProcessor p;
            p.prepareToPlay (fs, 256);
            setup (p);
            p.page = pageNo;
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            auto* e = dynamic_cast<MMFilterEditor*> (ed.get());
            ed->setSize (MMFilterEditor::kW, MMFilterEditor::kH);
            faceSetCaptureScale (*e, 2.0f);
            AudioBuffer<float> b (2, 800);
            MidiBuffer m;
            int64 pos = 0;
            for (int k = 0; k < frames; ++k)
            {
                if (sing) voice (b, fs, pos);
                else fillShow (b, fs, pos);
                m.clear();
                if (midi) midi (m, k);
                p.processBlock (b, m);
                pos += 800;
                faceTick (*e, 1);
            }
            if (hx >= 0) faceHover (*e, hx, hy);
            const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
            auto f = File::getCurrentWorkingDirectory().getChildFile (outDir).getChildFile (name);
            f.deleteFile();
            FileOutputStream os (f);
            PNGImageFormat().writeImageToStream (img, os);
            std::printf ("capture %s (%d x %d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
        };
        shoot ("face-init.png", [] (MMFilterProcessor& p) { p.setCurrentProgram (0); set (p, "freq", 2500); set (p, "res", 35); });
        shoot ("face-dark-disco-sweep.png", [] (MMFilterProcessor& p) { p.setCurrentProgram (1); }, 724, 400);
        shoot ("face-acid-ladder.png", [] (MMFilterProcessor& p) { p.setCurrentProgram (2); }, 400, 180);
        shoot ("face-dj.png", [] (MMFilterProcessor& p) { p.setCurrentProgram (8); set (p, "dj", -45); });
        shoot ("face-comb.png", [] (MMFilterProcessor& p) { p.setCurrentProgram (9); });
        shoot ("face-vowel.png", [] (MMFilterProcessor& p) { p.setCurrentProgram (13); set (p, "morph", 40); });
        shoot ("face-hypnotic-sh.png", [] (MMFilterProcessor& p) { p.setCurrentProgram (14); set (p, "scext", 1); set (p, "scfilt", 1); }, -1, -1, 140);
        shoot ("face-pan.png", [] (MMFilterProcessor& p) { p.setCurrentProgram (0); set (p, "panon", 1); set (p, "panamt", 85); set (p, "panrate", 1.6f); set (p, "panshape", 30); },
               740, 410, 160, 1);
        shoot ("face-pan-tremolo.png", [] (MMFilterProcessor& p) {
            p.setCurrentProgram (0); set (p, "panon", 1); set (p, "panmode", 1); set (p, "panwave", 2); set (p, "panamt", 70); set (p, "panrate", 3.0f);
            set (p, "panatk", 140); set (p, "panvint", 1); set (p, "panharm", 1); }, -1, -1, 160, 1);
        shoot ("face-shift.png", [] (MMFilterProcessor& p) {
            p.setCurrentProgram (0); set (p, "shon", 1); set (p, "shscale", 2); set (p, "shroot", 9); set (p, "shsmtime", 25); }, -1, -1, 200, 2, true);
        shoot ("face-shift-midi.png", [] (MMFilterProcessor& p) {
            p.setCurrentProgram (0); set (p, "shon", 1); set (p, "shmidi", 1); set (p, "shpoly", 1); set (p, "vibamt", 40); set (p, "shform", -20); },
               -1, -1, 200, 2, true, [] (MidiBuffer& m, int k) {
                   if (k == 0) for (int n : { 57, 61, 64 }) m.addEvent (MidiMessage::noteOn (1, n, (uint8) 100), 0);
               });
    }
    std::printf (failures == 0 ? "BANC OK\n" : "BANC : %d echec(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
