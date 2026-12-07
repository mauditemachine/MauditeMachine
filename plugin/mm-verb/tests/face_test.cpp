// MM-VERB : le banc (2026-12-07). Sans hote : 1) chaque espace x epoque x option (SHIMMER, BLOOM, GATE, DUCK, FREEZE,
// modulation a fond) : pas de NaN, pas d'explosion, pas de silence ; 2) le pre-delay est juste a l'echantillon pres
// (libre et SYNC) ; 3) le DECAY mesure (RT60 par integration de Schroeder) suit le reglage ; BASS MULT allonge le grave ;
// 4) FREEZE tient la queue et n'enregistre plus ; 5) GATE coupe la queue ; 6) presets ; 7) la charge ; 8) la taille de
// la fenetre ; 9) les captures de la face (PNG).
#include <cmath>
#include <cstdio>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "../src/PluginEditor.h"
#include "../src/PluginProcessor.h"
#include "../src/Presets.h"

namespace mmverb
{
void faceTick (MMVerbEditor&, int);
void faceSetCaptureScale (MMVerbEditor&, float);
void faceHover (MMVerbEditor&, float, float);
} // namespace mmverb

using namespace juce;
using namespace mmverb;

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

static void set (MMVerbProcessor& p, const String& pid, float v)
{
    auto* prm = p.apvts.getParameter (pid);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

// Un signal de musique : grosse caisse, basse, accords, charleston (bruit), autour de -14 dBFS RMS
static void fill (AudioBuffer<float>& b, double fs, int64 start)
{
    Random r (1234 + (int) start);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = (double) (start + i) / fs;
        const double beat = std::fmod (t, 0.5);
        const double kick = std::sin (2 * MathConstants<double>::pi * (50 + 120 * std::exp (-beat * 30)) * beat) * std::exp (-beat * 9) * 0.6;
        const double bass = std::sin (2 * MathConstants<double>::pi * 55 * t) * 0.18 * (0.5 + 0.5 * std::sin (t * 7));
        const double pad = (std::sin (2 * MathConstants<double>::pi * 220 * t) + std::sin (2 * MathConstants<double>::pi * 277.2 * t) + std::sin (2 * MathConstants<double>::pi * 329.6 * t)) * 0.05;
        const double hat = (r.nextFloat() * 2 - 1) * 0.08 * std::exp (-std::fmod (t, 0.125) * 60);
        const float l = (float) (kick + bass + pad + hat), rr = (float) (kick + bass + pad * 0.8 - hat);
        b.setSample (0, i, l);
        b.setSample (1, i, rr);
    }
}

// Pour les captures : un morceau plus complet (grosse caisse, basse en dents de scie, caisse claire, charleston,
// accords, petite melodie), pour que le spectre ressemble a celui d'une vraie piste
static void fillShow (AudioBuffer<float>& b, double fs, int64 start)
{
    Random r (777 + (int) start);
    const double pi2 = 2 * MathConstants<double>::pi;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = (double) (start + i) / fs;
        const double beat = std::fmod (t, 0.5);
        const double kick = std::sin (pi2 * (48 + 110 * std::exp (-beat * 32)) * beat) * std::exp (-beat * 8) * 0.55;
        double bass = 0;
        for (int h = 1; h <= 10; ++h)
            bass += std::sin (pi2 * 55.0 * h * t) / h;
        bass *= 0.07 * (0.35 + 0.65 * std::exp (-std::fmod (t, 0.25) * 6));
        const double sn = std::fmod (t + 0.5, 1.0);
        const double snare = ((r.nextFloat() * 2 - 1) * 0.22 + std::sin (pi2 * 190 * sn) * 0.16) * std::exp (-sn * 16);
        const double ht = std::fmod (t, 0.125);
        const double nz = r.nextFloat() * 2 - 1;
        const double hat = nz * 0.07 * std::exp (-ht * 55);
        const double pad = (std::sin (pi2 * 220 * t) + std::sin (pi2 * 261.6 * t) + std::sin (pi2 * 329.6 * t)) * 0.035;
        double lead = 0;
        for (int h = 1; h <= 14; ++h)
            lead += std::sin (pi2 * 392.0 * h * t + 0.3 * std::sin (pi2 * 5 * t)) / h;
        lead *= 0.03 * std::exp (-std::fmod (t, 0.25) * 5);
        const float l = (float) (kick + bass + snare + hat + pad + lead);
        const float rr = (float) (kick + bass + snare * 0.9 + hat * 0.8 + pad * 0.9 + lead * 0.7);
        b.setSample (0, i, l);
        b.setSample (1, i, rr);
    }
}

static double rms (const AudioBuffer<float>& b, int skip = 0)
{
    double s = 0;
    int n = 0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = skip; i < b.getNumSamples(); ++i)
        {
            s += (double) b.getSample (c, i) * b.getSample (c, i);
            ++n;
        }
    return std::sqrt (s / jmax (1, n));
}

// Fait tourner 'seconds' de musique dans le plugin ; rend le RMS de sortie (et de l'entree) sur la seconde moitie
static std::pair<double, double> run (MMVerbProcessor& p, double seconds, bool& finite, float& peak)
{
    const double fs = 48000;
    const int bs = 256;
    const int blocks = (int) (seconds * fs / bs);
    AudioBuffer<float> b (2, bs);
    MidiBuffer m;
    double so = 0, si = 0;
    int64 pos = 0;
    finite = true;
    peak = 0;
    for (int k = 0; k < blocks; ++k)
    {
        fill (b, fs, pos);
        const double ri = rms (b);
        p.processBlock (b, m);
        pos += bs;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < bs; ++i)
            {
                const float v = b.getSample (c, i);
                if (! std::isfinite (v)) finite = false;
                peak = jmax (peak, std::abs (v));
            }
        if (k >= blocks / 2)
        {
            so += rms (b) * rms (b);
            si += ri * ri;
        }
    }
    return { std::sqrt (so / (blocks - blocks / 2)), std::sqrt (si / (blocks - blocks / 2)) };
}

static void resetAll (MMVerbProcessor& p)
{
    for (auto* prm : p.getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (prm))
            rp->setValueNotifyingHost (rp->getDefaultValue());
}



// Une impulsion dans le plugin (WET ONLY) : rend la reponse (L, R)
static AudioBuffer<float> impulse (MMVerbProcessor& p, int samples)
{
    const int bs = 256;
    AudioBuffer<float> all (2, samples), b (2, bs);
    MidiBuffer m;
    for (int pos = 0; pos < samples; pos += bs)
    {
        b.clear();
        if (pos == 0) { b.setSample (0, 0, 0.5f); b.setSample (1, 0, 0.5f); }
        p.processBlock (b, m);
        for (int c = 0; c < 2; ++c)
            all.copyFrom (c, pos, b, c, 0, jmin (bs, samples - pos));
    }
    return all;
}
static void clean (MMVerbProcessor& p)
{
    resetAll (p);
    set (p, "moddepth", 0);
    set (p, "lowcut", 20);
    set (p, "highcut", 20000);
    set (p, "wetonly", 1);
}
static int firstAbove (const AudioBuffer<float>& b, float th)
{
    for (int i = 0; i < b.getNumSamples(); ++i)
        if (std::abs (b.getSample (0, i)) > th || std::abs (b.getSample (1, i)) > th) return i;
    return -1;
}
// Le RT60 d'une reponse : integration de Schroeder, pente entre -5 et -35 dB, ramenee a 60 dB
static double rt60 (const AudioBuffer<float>& b, double fs, int from = 0)
{
    const int n = b.getNumSamples();
    std::vector<double> e ((size_t) n + 1, 0.0);
    for (int i = n - 1; i >= from; --i)
        e[(size_t) i] = e[(size_t) i + 1] + (double) b.getSample (0, i) * b.getSample (0, i) + (double) b.getSample (1, i) * b.getSample (1, i);
    const double e0 = e[(size_t) from];
    int i5 = -1, i35 = -1;
    for (int i = from; i < n; ++i)
    {
        const double db = 10 * std::log10 (jmax (1e-30, e[(size_t) i] / e0));
        if (i5 < 0 && db <= -5) i5 = i;
        if (i35 < 0 && db <= -35) { i35 = i; break; }
    }
    if (i5 < 0 || i35 < 0) return -1;
    return (double) (i35 - i5) / fs * 2.0;
}
// Un filtre passe-bande simple (pour mesurer le RT60 d'une bande)
static AudioBuffer<float> band (const AudioBuffer<float>& in, double fs, float f)
{
    AudioBuffer<float> out (in);
    for (int c = 0; c < 2; ++c)
    {
        dsp::IIR::Filter<float> a, b;
        a.coefficients = dsp::IIR::Coefficients<float>::makeBandPass (fs, f, 1.4f);
        b.coefficients = dsp::IIR::Coefficients<float>::makeBandPass (fs, f, 1.4f);
        auto* d = out.getWritePointer (c);
        for (int i = 0; i < out.getNumSamples(); ++i) d[i] = b.processSample (a.processSample (d[i]));
    }
    return out;
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const String outDir = argc > 1 ? argv[1] : "out";
    File (File::getCurrentWorkingDirectory().getChildFile (outDir)).createDirectory();
    const double fs = 48000;

    // --- 1) espaces x epoques x options ---
    {
        MMVerbProcessor p;
        p.prepareToPlay (fs, 256);
        for (int sp = 0; sp < spaceNames().size(); ++sp)
            for (int era = 0; era < eraNames().size(); ++era)
                for (int opt = 0; opt < 5; ++opt)
                {
                    resetAll (p);
                    set (p, "space", (float) sp);
                    set (p, "era", (float) era);
                    set (p, "decay", 6);
                    if (opt == 1) { set (p, "shimmer", 100); set (p, "decay", 30); set (p, "shimpitch", (float) (sp % 5)); }
                    if (opt == 2) { set (p, "drive", 100); set (p, "drivetype", 1); set (p, "bloom", 100); set (p, "size", 100); set (p, "moddepth", 100); set (p, "modrate", 5); }
                    if (opt == 3) { set (p, "gate", 200); set (p, "duck", 100); set (p, "size", 0); set (p, "diffusion", 0); }
                    if (opt == 4) { set (p, "drive", 100); set (p, "decay", 30); set (p, "bassmult", 4); set (p, "damp", 20000); set (p, "presync", 1); set (p, "prediv", 10); }
                    bool fin;
                    float pk;
                    auto [o, i] = run (p, opt == 1 ? 6.0 : 1.2, fin, pk);
                    CHECK (fin, "NaN/inf espace %d epoque %d option %d", sp, era, opt);
                    CHECK (pk < 4.0f, "crete %.2f espace %d epoque %d option %d", pk, sp, era, opt);
                    CHECK (o > 0.003, "silence espace %d epoque %d option %d (rms %.4f)", sp, era, opt, o);
                }
        // changer d'espace pendant que ca joue : pas de saut
        resetAll (p);
        bool fin;
        float pk;
        for (int k = 0; k < 12; ++k)
        {
            set (p, "space", (float) ((k * 3) % 8));
            run (p, 0.2, fin, pk);
            CHECK (fin && pk < 4.0f, "changement d'espace %d : crete %.2f", k, pk);
        }
        std::printf ("espaces x epoques x options : ok\n");
    }

    // --- 2) le pre-delay, a l'echantillon pres ---
    {
        MMVerbProcessor p;
        p.prepareToPlay (fs, 256);
        for (float ms : { 0.0f, 10.0f, 37.5f, 120.0f, 500.0f })
        {
            clean (p);
            set (p, "space", 0); // ROOM : la premiere reflexion arrive tot
            set (p, "predelay", ms);
            p.engine.reset();
            auto r = impulse (p, 48000);
            const int pre = (int) std::round (ms * 0.001 * fs);
            const int first = firstAbove (r, 1.0e-4f);
            std::printf ("  pre-delay %6.1f ms : premier son a %d (le pre-delay finit a %d)\n", ms, first, pre);
            CHECK (first >= pre && first < pre + (int) (0.006 * fs), "pre-delay %.1f ms : premier son a %d", ms, first);
        }
        // SYNC a 120 BPM : 1/16 = 125 ms
        clean (p);
        set (p, "space", 0);
        set (p, "presync", 1);
        set (p, "prediv", 5);
        p.engine.reset();
        auto r = impulse (p, 48000);
        const int first = firstAbove (r, 1.0e-4f);
        CHECK (first >= 6000 && first < 6000 + 300, "pre-delay 1/16 : premier son a %d au lieu de 6000", first);
        std::printf ("pre-delay : ok\n");
    }

    // --- 3) le DECAY mesure ; BASS MULT ---
    {
        MMVerbProcessor p;
        p.prepareToPlay (fs, 256);
        for (int sp : { 0, 2, 3, 5 })
            for (float d : { 0.8f, 2.0f, 5.0f })
            {
                clean (p);
                set (p, "space", (float) sp);
                set (p, "decay", d);
                set (p, "bassmult", 1);
                set (p, "damp", 20000);
                set (p, "early", 0);
                p.engine.reset();
                auto r = impulse (p, (int) (fs * (d * 1.6 + 0.5)));
                auto mid = band (r, fs, 1000);
                const double rt = rt60 (mid, fs);
                const double expect = Engine::decayAt ([&] { Snapshot s; p.fillSnapshot (s); return s; }(), 1000.0f, fs);
                std::printf ("  %-9s DECAY %.1f s : RT60 a 1 kHz mesure %.2f s (calcule %.2f s)\n", spaceNames()[sp].toRawUTF8(), d, rt, expect);
                CHECK (rt > 0 && std::abs (rt / expect - 1.0) < 0.25, "%s DECAY %.1f : RT60 %.2f au lieu de %.2f", spaceNames()[sp].toRawUTF8(), d, rt, expect);
            }
        clean (p);
        set (p, "decay", 2);
        set (p, "bassmult", 3);
        set (p, "xover", 400);
        set (p, "early", 0);
        p.engine.reset();
        auto r = impulse (p, (int) (fs * 8));
        const double lo = rt60 (band (r, fs, 100), fs), mi = rt60 (band (r, fs, 2000), fs);
        std::printf ("  BASS MULT 3 : RT60 100 Hz %.2f s, 2 kHz %.2f s\n", lo, mi);
        CHECK (lo > mi * 2.0, "BASS MULT 3 : grave %.2f, medium %.2f", lo, mi);
        std::printf ("decay : ok\n");
    }

    // --- 3 bis) v2 : le ressort (RT60), l'inversion (la queue monte puis coupe), DRIVE, DECAY en mesures ---
    {
        MMVerbProcessor p;
        p.prepareToPlay (fs, 256);
        for (float d : { 1.5f, 3.0f })
        {
            clean (p);
            set (p, "space", (float) kSpring);
            set (p, "decay", d);
            set (p, "bassmult", 1);
            set (p, "damp", 20000);
            p.engine.reset();
            auto r = impulse (p, (int) (fs * (d * 1.6 + 0.5)));
            const double rt = rt60 (band (r, fs, 1000), fs);
            const double expect = Engine::decayAt ([&] { Snapshot s; p.fillSnapshot (s); return s; }(), 1000.0f, fs);
            std::printf ("  SPRING DECAY %.1f s : RT60 a 1 kHz mesure %.2f s (calcule %.2f s)\n", d, rt, expect);
            CHECK (rt > 0 && std::abs (rt / expect - 1.0) < 0.35, "SPRING DECAY %.1f : RT60 %.2f au lieu de %.2f", d, rt, expect);
        }
        // l'inversion : DECAY 1 s, la queue monte puis coupe
        {
            clean (p);
            set (p, "space", (float) kReverse);
            set (p, "decay", 1.0f);
            set (p, "predelay", 0);
            p.engine.reset();
            auto r = impulse (p, (int) (fs * 2));
            auto e = [&] (double a, double b) {
                double x = 0;
                for (int i = (int) (a * fs); i < (int) (b * fs); ++i) x += r.getSample (0, i) * r.getSample (0, i) + r.getSample (1, i) * r.getSample (1, i);
                return x / ((b - a) * fs);
            };
            const double early = e (0.05, 0.3), late = e (0.7, 0.98), after = e (1.25, 1.8);
            std::printf ("  REVERSE 1 s : energie %.2e (debut) %.2e (fin) %.2e (apres)\n", early, late, after);
            CHECK (late > early * 4.0 && after < late * 0.01, "REVERSE : %.2e %.2e %.2e", early, late, after);
        }
        // DRIVE a fond : fini, le niveau reste raisonnable
        for (int ty = 0; ty < 2; ++ty)
            for (int sp : { 3, kSpring, kReverse })
            {
                resetAll (p);
                set (p, "space", (float) sp);
                set (p, "wetonly", 1);
                bool fin;
                float pk;
                auto [o0, i0] = run (p, 2.0, fin, pk);
                set (p, "drive", 100);
                set (p, "drivetype", (float) ty);
                auto [o1, i1] = run (p, 2.0, fin, pk);
                const double dd = 20 * std::log10 (o1 / o0);
                std::printf ("  DRIVE %s %-9s : %+5.1f dB, crete %.2f\n", driveNames()[ty].toRawUTF8(), spaceNames()[sp].toRawUTF8(), dd, pk);
                CHECK (fin && pk < 4.0f && std::abs (dd) < 9.0, "DRIVE %d espace %d : %+.1f dB crete %.2f", ty, sp, dd, pk);
            }
        // DECAY en mesures : 1 mesure a 120 BPM = 2 s
        {
            clean (p);
            p.hostBpm = 120.0;
            set (p, "space", 3);
            set (p, "decaysync", 1);
            set (p, "decaydiv", 2);
            set (p, "bassmult", 1);
            set (p, "damp", 20000);
            set (p, "early", 0);
            Snapshot s;
            p.fillSnapshot (s);
            CHECK (std::abs (s.decay - 2.0f) < 1.0e-3f, "1 BAR a 120 BPM : %.3f s", s.decay);
            p.engine.reset();
            auto r = impulse (p, (int) (fs * 4));
            const double rt = rt60 (band (r, fs, 1000), fs), expect = Engine::decayAt (s, 1000.0f, fs);
            std::printf ("  DECAY 1 BAR a 120 BPM : %.2f s, RT60 mesure %.2f s (calcule %.2f s)\n", s.decay, rt, expect);
            CHECK (rt > 0 && std::abs (rt / expect - 1.0) < 0.25, "1 BAR : RT60 %.2f au lieu de %.2f", rt, expect);
            p.hostBpm = 96.0;
            p.fillSnapshot (s);
            CHECK (std::abs (s.decay - 2.5f) < 1.0e-3f, "1 BAR a 96 BPM : %.3f s", s.decay);
        }
        // le trou noir : la queue grossit au lieu de mourir, et reste bornee
        for (int sp : { 3, kSpring })
        {
            clean (p);
            set (p, "space", (float) sp);
            set (p, "decay", 0.5f);
            set (p, "blackhole", 100);
            p.engine.reset();
            auto r = impulse (p, (int) (fs * 6));
            auto e = [&] (double a, double b) {
                double x = 0;
                for (int i = (int) (a * fs); i < (int) (b * fs); ++i) x += r.getSample (0, i) * r.getSample (0, i);
                return x / ((b - a) * fs);
            };
            float pk = 0;
            bool fin = true;
            for (int i = 0; i < r.getNumSamples(); ++i) { pk = jmax (pk, std::abs (r.getSample (0, i))); fin = fin && std::isfinite (r.getSample (0, i)); }
            std::printf ("  BLACK HOLE %-6s : %.2e (0,3 s) -> %.2e (5 s), crete %.2f\n", spaceNames()[sp].toRawUTF8(), e (0.2, 0.5), e (5, 6), pk);
            CHECK (fin && pk < 2.0f && e (5, 6) > e (0.2, 0.5) * 2.0, "BLACK HOLE %d : %.2e -> %.2e crete %.2f", sp, e (0.2, 0.5), e (5, 6), pk);
        }
        // l'EQ de la queue : la cloche +12 dB a 1 kHz
        {
            auto bandE = [&] (float gain) {
                clean (p);
                set (p, "decay", 1.5f);
                set (p, "eqgain", gain);
                set (p, "eqfreq", 1000);
                p.engine.reset();
                auto r = band (impulse (p, (int) (fs * 2)), fs, 1000);
                return rms (r);
            };
            const double up = 20 * std::log10 (bandE (12) / bandE (0));
            std::printf ("  BELL +12 dB a 1 kHz : %+.1f dB mesures\n", up);
            CHECK (up > 8 && up < 13, "BELL : %+.1f dB", up);
        }
        // DUCK par le sidechain : la musique n'abaisse plus le wet, le sidechain oui
        {
            auto wet = [&] (bool ext, float scLevel) {
                Engine en;
                en.prepare (fs, 256);
                Snapshot s;
                s.duck = 100;
                s.duckext = ext;
                s.wetonly = true;
                AudioBuffer<float> b (2, 256), sc (2, 256);
                double acc = 0;
                for (int k = 0; k < 400; ++k)
                {
                    fill (b, fs, k * 256);
                    for (int c = 0; c < 2; ++c)
                        for (int i = 0; i < 256; ++i) sc.setSample (c, i, scLevel * std::sin ((float) (k * 256 + i) * 0.01f));
                    en.process (b, s, &sc);
                    if (k >= 200) acc += rms (b);
                }
                return acc / 200;
            };
            const double selfD = wet (false, 0), extQuiet = wet (true, 0), extLoud = wet (true, 0.8f);
            std::printf ("  DUCK : entree %.4f, sidechain muet %.4f, sidechain fort %.4f\n", selfD, extQuiet, extLoud);
            CHECK (extQuiet > selfD * 1.5 && extLoud < extQuiet * 0.3, "DUCK sidechain : %.4f %.4f %.4f", selfD, extQuiet, extLoud);
        }
        // l'IR de l'utilisateur : un WAV de bruit qui decroit en 1,2 s, charge, convolue, mesure
        {
            auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("mmverb-test-ir.wav");
            f.deleteFile();
            {
                AudioBuffer<float> ir (2, (int) (fs * 2.5));
                Random rr (5);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < ir.getNumSamples(); ++i)
                        ir.setSample (c, i, (rr.nextFloat() * 2 - 1) * std::pow (10.0f, -3.0f * (float) i / (float) (fs * 1.2)));
                WavAudioFormat wav;
                std::unique_ptr<AudioFormatWriter> wr (wav.createWriterFor (new FileOutputStream (f), fs, 2, 24, {}, 0));
                wr->writeFromAudioSampleBuffer (ir, 0, ir.getNumSamples());
            }
            clean (p);
            set (p, "space", (float) kIr);
            set (p, "predelay", 0);
            CHECK (p.loadIrFile (f), "IR : chargement");
            std::printf ("  IR %s : %.2f s, RT60 lu %.2f s\n", p.irName.toRawUTF8(), p.irSeconds.load(), p.irRt.load());
            CHECK (std::abs (p.irRt.load() - 1.2f) < 0.15f, "IR : RT60 lu %.2f", p.irRt.load());
            // la convolution se charge sur un autre fil : on la laisse arriver
            AudioBuffer<float> b (2, 256);
            MidiBuffer mm;
            for (int k = 0; k < 40; ++k) { b.clear(); p.processBlock (b, mm); Thread::sleep (5); }
            p.engine.reset();
            auto r = impulse (p, (int) (fs * 2.5));
            const double rt = rt60 (r, fs);
            float pk = 0;
            for (int i = 0; i < r.getNumSamples(); ++i) pk = jmax (pk, std::abs (r.getSample (0, i)));
            std::printf ("  IR convoluee : RT60 mesure %.2f s, crete %.3f\n", rt, pk);
            CHECK (rt > 1.0 && rt < 1.4 && pk > 1.0e-3f && pk < 2.0f, "IR : RT60 %.2f crete %.3f", rt, pk);
            // le projet garde l'IR
            MemoryBlock st;
            p.getStateInformation (st);
            MMVerbProcessor q;
            q.prepareToPlay (fs, 256);
            q.setStateInformation (st.getData(), (int) st.getSize());
            CHECK (q.irPath == f.getFullPathName() && q.irRt.load() > 1.0f, "IR : le projet ne la garde pas (%s)", q.irPath.toRawUTF8());
            bool fin;
            float pk2;
            set (p, "wetonly", 1);
            auto [o, i] = run (p, 2.0, fin, pk2);
            std::printf ("  IR sur la musique : wet %+5.1f dB\n", 20 * std::log10 (o / i));
        }
        std::printf ("v2 (ressort, inversion, drive, mesures, trou noir, EQ, sidechain) : ok\n");
    }

    // --- 4) FREEZE : la queue tient, l'entree n'entre plus ---
    {
        MMVerbProcessor p;
        p.prepareToPlay (fs, 256);
        clean (p);
        set (p, "decay", 3);
        bool fin;
        float pk;
        run (p, 1.0, fin, pk);
        set (p, "freeze", 1);
        AudioBuffer<float> b (2, 256);
        MidiBuffer m;
        double e1 = 0, e2 = 0;
        for (int k = 0; k < 1700; ++k)
        {
            b.clear();
            if (k > 300) { for (int i = 0; i < 256; ++i) b.setSample (0, i, 0.5f * std::sin ((float) (k * 256 + i) * 0.05f)); }
            p.processBlock (b, m);
            const double e = rms (b);
            if (k >= 100 && k < 300) e1 += e;
            if (k >= 1500) e2 += e;
        }
        e1 /= 200;
        e2 /= 200;
        std::printf ("FREEZE : %.4f puis %.4f (8 s plus tard, avec une entree forte ignoree)\n", e1, e2);
        CHECK (e1 > 0.003 && std::abs (20 * std::log10 (e2 / e1)) < 4.0, "FREEZE ne tient pas : %.4f -> %.4f", e1, e2);
    }

    // --- 5) GATE : la queue est coupee apres le temps du gate ---
    {
        MMVerbProcessor p;
        p.prepareToPlay (fs, 256);
        clean (p);
        set (p, "decay", 5);
        set (p, "gate", 250);
        set (p, "predelay", 0);
        p.engine.reset();
        auto r = impulse (p, (int) fs);
        float before = 0, after = 0;
        for (int i = (int) (0.10 * fs); i < (int) (0.20 * fs); ++i) before = jmax (before, std::abs (r.getSample (0, i)));
        for (int i = (int) (0.50 * fs); i < (int) (0.70 * fs); ++i) after = jmax (after, std::abs (r.getSample (0, i)));
        std::printf ("GATE 250 ms : %.4f avant, %.6f apres\n", before, after);
        CHECK (before > 0.002f && after < before * 0.02f, "GATE : %.4f avant, %.6f apres", before, after);
    }

    // --- 6) presets ---
    {
        MMVerbProcessor p;
        p.prepareToPlay (fs, 256);
        for (int pr = 0; pr < p.getNumPrograms(); ++pr)
        {
            p.setCurrentProgram (pr);
            set (p, "wetonly", 1);
            bool fin;
            float pk;
            auto [o, i] = run (p, 3.0, fin, pk);
            CHECK (fin && pk < 4.0f, "preset %s : fini %d crete %.2f", p.getProgramName (pr).toRawUTF8(), (int) fin, pk);
            std::printf ("  preset %-18s wet %+5.1f dB  crete %.2f\n", p.getProgramName (pr).toRawUTF8(), 20 * std::log10 (o / i), pk);
            set (p, "wetonly", 0);
        }
    }

    // --- 7) la charge, par espace (pire cas : SHIMMER + BLOOM + modulation + filtres + gate + duck) ---
    {
        MMVerbProcessor p;
        p.prepareToPlay (fs, 256);
        for (int heavy = 0; heavy < 2; ++heavy)
            for (int sp = 0; sp < spaceNames().size(); ++sp)
            {
                resetAll (p);
                set (p, "space", (float) sp);
                if (heavy) { set (p, "shimmer", 50); set (p, "bloom", 60); set (p, "era", 2); set (p, "lowcut", 200); set (p, "highcut", 8000); set (p, "duck", 50); set (p, "gate", 400); }
                bool fin;
                float pk;
                const auto t0 = Time::getMillisecondCounterHiRes();
                run (p, 4.0, fin, pk);
                const double ms = Time::getMillisecondCounterHiRes() - t0;
                std::printf ("charge %-9s %s : %.2f %% d'un coeur\n", spaceNames()[sp].toRawUTF8(), heavy ? "(tout)" : "      ", ms / 40.0);
            }
    }

    // --- 8) la taille de la fenetre : une instance neuve s'ouvre a kOpenW (ou ce que l'ecran permet), une fenetre
    // rouverte garde la taille choisie, et le projet la garde aussi (le bogue de MM-DISTO / MM-DELAY du 7 dec) ---
    {
        auto fit = [] (int want) {
            int w = want;
            if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay())
                w = jmin (w, (int) (d->userArea.getWidth() * 0.97), (int) ((d->userArea.getHeight() - 40) * MMVerbEditor::kW / MMVerbEditor::kH));
            return jlimit (MMVerbEditor::kW * 50 / 100, MMVerbEditor::kW * 160 / 100, w);
        };
        MMVerbProcessor p;
        p.prepareToPlay (fs, 256);
        const int open = fit (MMVerbEditor::kOpenW), mine = fit (MMVerbEditor::kOpenW - 120);
        {
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            CHECK (ed->getWidth() == open, "instance neuve : %d de large, attendu %d", ed->getWidth(), open);
            CHECK (std::abs (ed->getHeight() - open * MMVerbEditor::kH / MMVerbEditor::kW) <= 1, "instance neuve : hauteur %d", ed->getHeight());
            ed->setSize (mine, mine * MMVerbEditor::kH / MMVerbEditor::kW);
        }
        {
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            CHECK (ed->getWidth() == mine, "fenetre rouverte : %d de large, attendu %d", ed->getWidth(), mine);
        }
        MemoryBlock st;
        p.getStateInformation (st);
        MMVerbProcessor q;
        q.setStateInformation (st.getData(), (int) st.getSize());
        {
            std::unique_ptr<AudioProcessorEditor> ed (q.createEditor());
            CHECK (ed->getWidth() == mine, "projet rouvert : %d de large, attendu %d", ed->getWidth(), mine);
        }
        std::printf ("taille de la fenetre : neuve %d, rouverte %d (ecran : %s)\n", open, mine,
                     Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr
                         ? Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea.toString().toRawUTF8() : "?");
    }

    // --- 9) la face ---
    {
        auto shoot = [&] (const String& name, std::function<void (MMVerbProcessor&)> setup, float hx = -1, float hy = -1, int frames = 90) {
            MMVerbProcessor p;
            p.prepareToPlay (fs, 256);
            setup (p);
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            auto* e = dynamic_cast<MMVerbEditor*> (ed.get());
            ed->setSize (MMVerbEditor::kW, MMVerbEditor::kH);
            faceSetCaptureScale (*e, 2.0f);
            AudioBuffer<float> b (2, 800);
            MidiBuffer m;
            int64 pos = 0;
            for (int k = 0; k < frames; ++k)
            {
                // un coup net au debut, puis le silence : on voit le vrai signal decroitre sur la queue calculee
                b.clear();
                if (k < 4) fillShow (b, fs, pos);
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
        shoot ("face-init.png", [] (MMVerbProcessor& p) { p.setCurrentProgram (0); set (p, "mix", 40); });
        shoot ("face-dark-disco-hall.png", [] (MMVerbProcessor& p) { p.setCurrentProgram (1); set (p, "mix", 40); }, 432, 404);
        shoot ("face-vocal-plate.png", [] (MMVerbProcessor& p) { p.setCurrentProgram (2); set (p, "mix", 40); }, 876, 200, 60);
        shoot ("face-gated-80s.png", [] (MMVerbProcessor& p) { p.setCurrentProgram (4); set (p, "mix", 40); set (p, "duck", 40); }, -1, -1, 40);
        shoot ("face-shimmer.png", [] (MMVerbProcessor& p) { p.setCurrentProgram (14); set (p, "mix", 40); }, -1, -1, 240);
        shoot ("face-spring.png", [] (MMVerbProcessor& p) { p.setCurrentProgram (21); set (p, "mix", 40); }, 588, 734, 60);
        shoot ("face-reverse.png", [] (MMVerbProcessor& p) { p.setCurrentProgram (23); set (p, "mix", 40); }, -1, -1, 70);
        shoot ("face-blackhole.png", [] (MMVerbProcessor& p) { p.setCurrentProgram (27); set (p, "mix", 40); }, 932, 750, 120);
        shoot ("face-ir.png", [] (MMVerbProcessor& p) {
            set (p, "space", (float) kIr); set (p, "mix", 40);
            p.loadIrFile (File::getSpecialLocation (File::tempDirectory).getChildFile ("mmverb-test-ir.wav"));
            AudioBuffer<float> b (2, 256); MidiBuffer mm;
            for (int k = 0; k < 40; ++k) { b.clear(); p.processBlock (b, mm); Thread::sleep (5); } }, 195, 516, 90);
        shoot ("face-tape-hall.png", [] (MMVerbProcessor& p) { p.setCurrentProgram (25); set (p, "mix", 40); }, -1, -1, 90);
    }

    std::printf (failures == 0 ? "BANC OK\n" : "BANC : %d echec(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
