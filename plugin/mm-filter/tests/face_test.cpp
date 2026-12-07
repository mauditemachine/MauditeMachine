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
        auto shoot = [&] (const String& name, std::function<void (MMFilterProcessor&)> setup, float hx = -1, float hy = -1, int frames = 90) {
            MMFilterProcessor p;
            p.prepareToPlay (fs, 256);
            setup (p);
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            auto* e = dynamic_cast<MMFilterEditor*> (ed.get());
            ed->setSize (MMFilterEditor::kW, MMFilterEditor::kH);
            faceSetCaptureScale (*e, 2.0f);
            AudioBuffer<float> b (2, 800);
            MidiBuffer m;
            int64 pos = 0;
            for (int k = 0; k < frames; ++k)
            {
                fillShow (b, fs, pos);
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
    }
    std::printf (failures == 0 ? "BANC OK\n" : "BANC : %d echec(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
