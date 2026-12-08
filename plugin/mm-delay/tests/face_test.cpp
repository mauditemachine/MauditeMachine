// MM-DELAY : le banc (2026-12-07). Sans hote : 1) chaque moteur x routage x REVERSE / PITCH / DIFFUSE : pas de NaN,
// pas d'explosion ; 2) le temps est juste a l'echantillon pres (libre et SYNC) ; 3) le retour : 2e echo = retour x 1er ;
// 4) FREEZE tient la boucle et n'enregistre plus ; 5) 110 % reste borne, 60 % s'eteint ; 6) presets ; 7) la charge ;
// 8) les captures de la face (PNG).
#include <cmath>
#include <cstdio>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "../src/PluginEditor.h"
#include "../src/PluginProcessor.h"
#include "../src/Presets.h"

namespace mmdelay
{
void faceTick (MMDelayEditor&, int);
void faceSetCaptureScale (MMDelayEditor&, float);
void faceHover (MMDelayEditor&, float, float);
} // namespace mmdelay

using namespace juce;
using namespace mmdelay;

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

static void set (MMDelayProcessor& p, const String& pid, float v)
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
static std::pair<double, double> run (MMDelayProcessor& p, double seconds, bool& finite, float& peak)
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

static void resetAll (MMDelayProcessor& p)
{
    for (auto* prm : p.getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (prm))
            rp->setValueNotifyingHost (rp->getDefaultValue());
}


// Une impulsion dans le plugin (WET ONLY, DIGITAL, sans modulation ni filtres) : rend la reponse (canal L, R)
static AudioBuffer<float> impulse (MMDelayProcessor& p, int samples)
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
static int peakAt (const AudioBuffer<float>& b, int ch, int from, int to, float& v)
{
    int best = from;
    v = 0;
    for (int i = from; i < jmin (to, b.getNumSamples()); ++i)
        if (std::abs (b.getSample (ch, i)) > v) { v = std::abs (b.getSample (ch, i)); best = i; }
    return best;
}
static void clean (MMDelayProcessor& p)
{
    resetAll (p);
    set (p, "engine", 0);
    set (p, "wow", 0);
    set (p, "flutter", 0);
    set (p, "lowcut", 20);
    set (p, "highcut", 20000);
    set (p, "drive", 0);
    set (p, "wetonly", 1);
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const String outDir = argc > 1 ? argv[1] : "out";
    File (File::getCurrentWorkingDirectory().getChildFile (outDir)).createDirectory();
    const double fs = 48000;

    // --- 1) moteurs x routages x options ---
    {
        MMDelayProcessor p;
        p.prepareToPlay (fs, 256);
        for (int e = 0; e < engineNames().size(); ++e)
            for (int md = 0; md < modeNames().size(); ++md)
                for (int opt = 0; opt < 4; ++opt)
                {
                    resetAll (p);
                    set (p, "engine", (float) e);
                    set (p, "mode", (float) md);
                    set (p, "fb", 85);
                    set (p, "head2", 1);
                    set (p, "divl", 3);
                    if (opt == 1) set (p, "reverse", 1);
                    if (opt == 2) { set (p, "pitch", 12); set (p, "diffuse", 80); }
                    if (opt == 3) { set (p, "pitch", -7); set (p, "moddepth", 100); set (p, "wow", 100); set (p, "flutter", 100); set (p, "duck", 100); set (p, "link", 0); set (p, "divr", 8); }
                    bool fin;
                    float pk;
                    auto [o, i] = run (p, 0.6, fin, pk);
                    CHECK (fin, "NaN/inf moteur %d mode %d option %d", e, md, opt);
                    CHECK (pk < 4.0f, "crete %.2f moteur %d mode %d option %d", pk, e, md, opt);
                    CHECK (o > 0.003, "silence moteur %d mode %d option %d (rms %.4f)", e, md, opt, o);
                }
        std::printf ("moteurs x routages x options : ok\n");
    }

    // --- 2) le temps, a l'echantillon pres ---
    {
        MMDelayProcessor p;
        p.prepareToPlay (fs, 256);
        for (float ms : { 1.5f, 10.0f, 123.4f, 375.0f, 1000.0f, 2500.0f, 4000.0f })
        {
            clean (p);
            set (p, "sync", 0);
            set (p, "fb", 0);
            set (p, "timel", ms);
            p.engine.reset();
            const int expect = (int) std::round (ms * 0.001 * fs);
            auto r = impulse (p, expect + 4000);
            float v;
            const int at = peakAt (r, 0, 0, expect + 4000, v);
            std::printf ("  temps %7.1f ms : echo a %d (attendu %d), %.3f\n", ms, at, expect, v);
            CHECK (std::abs (at - expect) <= 2, "temps %.1f ms : echo a %d au lieu de %d", ms, at, expect);
            CHECK (v > 0.4f && v < 0.6f, "temps %.1f ms : niveau %.3f", ms, v);
        }
        // SYNC a 120 BPM : 1/8 pointee = 375 ms, 1/4 T = 333 ms ; R lie
        clean (p);
        set (p, "fb", 0);
        set (p, "divl", 7);
        p.engine.reset();
        auto r = impulse (p, 30000);
        float v;
        const int at = peakAt (r, 1, 0, 30000, v);
        CHECK (std::abs (at - 18000) <= 2, "SYNC 1/8 D : echo R a %d au lieu de 18000", at);
        // R libre et decale
        clean (p);
        set (p, "sync", 0);
        set (p, "fb", 0);
        set (p, "link", 0);
        set (p, "timel", 100);
        set (p, "timer", 200);
        set (p, "offset", 10);
        p.engine.reset();
        r = impulse (p, 20000);
        const int aL = peakAt (r, 0, 0, 20000, v), aR = peakAt (r, 1, 0, 20000, v);
        CHECK (std::abs (aL - 4800) <= 2 && std::abs (aR - 10080) <= 2, "L / R libres : %d / %d au lieu de 4800 / 10080", aL, aR);
        std::printf ("temps : ok\n");
    }

    // --- 3) le retour ; PING-PONG alterne ; HEADS a 1/3, 2/3, 1 ---
    {
        MMDelayProcessor p;
        p.prepareToPlay (fs, 256);
        clean (p);
        set (p, "sync", 0);
        set (p, "timel", 100);
        set (p, "fb", 50);
        p.engine.reset();
        auto r = impulse (p, 20000);
        float v1, v2;
        peakAt (r, 0, 4000, 5600, v1);
        peakAt (r, 0, 9000, 10600, v2);
        std::printf ("retour 50 %% : %.3f puis %.3f (rapport %.3f)\n", v1, v2, v2 / v1);
        CHECK (std::abs (v2 / v1 - 0.5f) < 0.04f, "retour 50 %% : rapport %.3f", v2 / v1);
        // PING-PONG : le 1er echo a gauche, le 2e a droite
        clean (p);
        set (p, "sync", 0);
        set (p, "timel", 100);
        set (p, "mode", 1);
        set (p, "fb", 60);
        p.engine.reset();
        r = impulse (p, 20000);
        float l1, r1, l2, r2;
        peakAt (r, 0, 4000, 5600, l1);
        peakAt (r, 1, 4000, 5600, r1);
        peakAt (r, 0, 9000, 10600, l2);
        peakAt (r, 1, 9000, 10600, r2);
        CHECK (l1 > 0.3f && r1 < 0.02f && r2 > 0.15f && l2 < 0.02f, "PING-PONG : L1 %.3f R1 %.3f L2 %.3f R2 %.3f", l1, r1, l2, r2);
        // HEADS : 1 + 3 a 300 ms -> echos a 100 ms et 300 ms
        clean (p);
        set (p, "sync", 0);
        set (p, "timel", 300);
        set (p, "mode", 3);
        set (p, "fb", 0);
        p.engine.reset();
        r = impulse (p, 20000);
        float h1, h2, h3;
        peakAt (r, 0, 4000, 5600, h1);
        peakAt (r, 0, 9000, 10600, h2);
        peakAt (r, 0, 13600, 15200, h3);
        CHECK (h1 > 0.25f && h2 < 0.02f && h3 > 0.25f, "HEADS 1 + 3 : %.3f %.3f %.3f", h1, h2, h3);
        std::printf ("retour, ping-pong, tetes : ok\n");
    }

    // --- 4) FREEZE : la boucle tient, l'entree n'entre plus ---
    {
        MMDelayProcessor p;
        p.prepareToPlay (fs, 256);
        clean (p);
        set (p, "sync", 0);
        set (p, "timel", 250);
        set (p, "fb", 30);
        bool fin;
        float pk;
        run (p, 1.0, fin, pk);
        set (p, "freeze", 1);
        AudioBuffer<float> b (2, 256);
        MidiBuffer m;
        double e1 = 0, e2 = 0;
        for (int k = 0; k < 1500; ++k)
        {
            b.clear();
            if (k > 300) { for (int i = 0; i < 256; ++i) b.setSample (0, i, 0.5f * std::sin ((float) (k * 256 + i) * 0.05f)); }
            p.processBlock (b, m);
            const double e = rms (b);
            if (k >= 100 && k < 300) e1 += e;
            if (k >= 1300) e2 += e;
        }
        e1 /= 200;
        e2 /= 200;
        std::printf ("FREEZE : %.4f puis %.4f (8 s plus tard, avec une entree forte ignoree)\n", e1, e2);
        CHECK (e1 > 0.005 && std::abs (20 * std::log10 (e2 / e1)) < 3.0, "FREEZE ne tient pas : %.4f -> %.4f", e1, e2);
    }

    // --- 5) 110 % borne ; 60 % s'eteint ---
    {
        MMDelayProcessor p;
        p.prepareToPlay (fs, 256);
        for (int e = 0; e < engineNames().size(); ++e)
        {
            resetAll (p);
            set (p, "engine", (float) e);
            set (p, "fb", 110);
            set (p, "divl", 3);
            set (p, "drive", 10);
            bool fin;
            float pk;
            run (p, 3.0, fin, pk);
            CHECK (fin && pk < 3.5f, "110 %% moteur %d : fini %d crete %.2f", e, (int) fin, pk);
            set (p, "fb", 60);
            AudioBuffer<float> b (2, 256);
            MidiBuffer m;
            float tail = 0;
            for (int k = 0; k < 2500; ++k)
            {
                b.clear();
                p.processBlock (b, m);
                if (k > 2300) tail = jmax (tail, b.getMagnitude (0, 256));
            }
            CHECK (tail < 2.0e-3f, "moteur %d : la queue ne s'eteint pas (%.5f)", e, tail);
        }
        std::printf ("auto-oscillation et extinction : ok\n");
    }

    // --- 6) presets ---
    {
        MMDelayProcessor p;
        p.prepareToPlay (fs, 256);
        for (int pr = 0; pr < p.getNumPrograms(); ++pr)
        {
            p.setCurrentProgram (pr);
            bool fin;
            float pk;
            auto [o, i] = run (p, 1.5, fin, pk);
            CHECK (fin && pk < 4.0f, "preset %s : fini %d crete %.2f", p.getProgramName (pr).toRawUTF8(), (int) fin, pk);
            std::printf ("  preset %-18s %+5.1f dB  crete %.2f\n", p.getProgramName (pr).toRawUTF8(), 20 * std::log10 (o / i), pk);
        }
    }

    // --- 7) la charge, par moteur (pire cas : REVERSE + PITCH + DIFFUSE + chorus) ---
    {
        MMDelayProcessor p;
        p.prepareToPlay (fs, 256);
        for (int heavy = 0; heavy < 2; ++heavy)
            for (int e = 0; e < engineNames().size(); ++e)
            {
                resetAll (p);
                set (p, "engine", (float) e);
                if (heavy) { set (p, "pitch", 12); set (p, "diffuse", 60); set (p, "moddepth", 50); set (p, "mode", 3); set (p, "head2", 1); }
                bool fin;
                float pk;
                const auto t0 = Time::getMillisecondCounterHiRes();
                run (p, 4.0, fin, pk);
                const double ms = Time::getMillisecondCounterHiRes() - t0;
                std::printf ("charge %-9s %s : %.2f %% d'un coeur\n", engineNames()[e].toRawUTF8(), heavy ? "(tout)" : "      ", ms / 40.0);
            }
    }

    // --- 8) la taille de la fenetre (Mika, 7 dec : "Delay doit s'ouvrir correctement et pas tout petit et ca doit
    // demeurer a la meme taille") : une instance neuve s'ouvre a kOpenW (ou ce que l'ecran permet), une fenetre
    // rouverte garde la taille choisie, et le projet la garde aussi ---
    {
        auto fit = [] (int want) {
            int w = want;
            if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay())
                w = jmin (w, (int) (d->userArea.getWidth() * 0.97), (int) ((d->userArea.getHeight() - 40) * MMDelayEditor::kW / MMDelayEditor::kH));
            return jlimit (MMDelayEditor::kW * 50 / 100, MMDelayEditor::kW * 160 / 100, w);
        };
        MMDelayProcessor p;
        p.prepareToPlay (fs, 256);
        const int open = fit (MMDelayEditor::kOpenW), mine = fit (MMDelayEditor::kOpenW - 120);
        {
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            CHECK (ed->getWidth() == open, "instance neuve : %d de large, attendu %d", ed->getWidth(), open);
            CHECK (std::abs (ed->getHeight() - open * MMDelayEditor::kH / MMDelayEditor::kW) <= 1, "instance neuve : hauteur %d", ed->getHeight());
            ed->setSize (mine, mine * MMDelayEditor::kH / MMDelayEditor::kW); // Mika la redimensionne
        }
        {
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            CHECK (ed->getWidth() == mine, "fenetre rouverte : %d de large, attendu %d", ed->getWidth(), mine);
        }
        MemoryBlock st;
        p.getStateInformation (st);
        MMDelayProcessor q;
        q.setStateInformation (st.getData(), (int) st.getSize());
        {
            std::unique_ptr<AudioProcessorEditor> ed (q.createEditor());
            CHECK (ed->getWidth() == mine, "projet rouvert : %d de large, attendu %d", ed->getWidth(), mine);
        }
        std::printf ("taille de la fenetre : neuve %d, rouverte %d (ecran : %s) : %s\n", open, mine,
                     Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr
                         ? Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea.toString().toRawUTF8() : "?",
                     failures == 0 ? "ok" : "ECHEC");
    }

    // --- 9) la face ---
    {
        auto shoot = [&] (const String& name, std::function<void (MMDelayProcessor&)> setup, float hx = -1, float hy = -1, int frames = 150) {
            MMDelayProcessor p;
            p.prepareToPlay (fs, 256);
            setup (p);
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            auto* e = dynamic_cast<MMDelayEditor*> (ed.get());
            ed->setSize (MMDelayEditor::kW, MMDelayEditor::kH);
            faceSetCaptureScale (*e, 2.0f);
            AudioBuffer<float> b (2, 800);
            MidiBuffer m;
            int64 pos = 0;
            for (int k = 0; k < frames; ++k)
            {
                // un coup net au debut, puis le silence : on voit le vrai signal revenir sous les echos calcules
                b.clear();
                if (k < 8) fillShow (b, fs, pos);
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
        shoot ("face-init.png", [] (MMDelayProcessor& p) { p.setCurrentProgram (0); set (p, "mix", 50); });
        shoot ("face-dark-disco.png", [] (MMDelayProcessor& p) { p.setCurrentProgram (3); set (p, "mix", 50); }, 560, 396);
        shoot ("face-heads.png", [] (MMDelayProcessor& p) { p.setCurrentProgram (5); set (p, "mix", 50); }, -1, -1, 260);
        shoot ("face-pingpong.png", [] (MMDelayProcessor& p) { p.setCurrentProgram (2); set (p, "mix", 50); set (p, "duck", 60); });
        shoot ("face-reverse-shimmer.png", [] (MMDelayProcessor& p) { p.setCurrentProgram (13); set (p, "reverse", 1); set (p, "mix", 50); }, -1, -1, 220);
    }

    // --- 10) une animation de la face (images a 30 par seconde), seulement sur demande : face_test <dossier> anim ---
    // quelques temps de musique puis le silence : les balles rebondissent sur les echos, les LED de tempo
    // clignotent, les anneaux de WOW / FLUTTER / CHORUS bougent, le halo du FEEDBACK respire
    if (argc > 2 && String (argv[2]) == "anim")
    {
        MMDelayProcessor p;
        p.prepareToPlay (fs, 256);
        p.setCurrentProgram (2); // PING-PONG 1/8
        set (p, "mix", 50);
        set (p, "fb", 62);
        set (p, "wow", 30);
        set (p, "flutter", 25);
        set (p, "moddepth", 40);
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        auto* e = dynamic_cast<MMDelayEditor*> (ed.get());
        ed->setSize (MMDelayEditor::kW, MMDelayEditor::kH);
        faceSetCaptureScale (*e, 1.0f);
        auto dir = File::getCurrentWorkingDirectory().getChildFile (outDir).getChildFile ("anim");
        dir.deleteRecursively();
        dir.createDirectory();
        AudioBuffer<float> b (2, 800);
        MidiBuffer m;
        int64 pos = 0;
        for (int fr = 0; fr < 150; ++fr)
        {
            for (int k = 0; k < 2; ++k)
            {
                b.clear();
                if (pos < (int64) (fs * 1.05)) fillShow (b, fs, pos);
                p.processBlock (b, m);
                pos += 800;
                faceTick (*e, 1);
            }
            const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            FileOutputStream os (dir.getChildFile ("f" + String (fr).paddedLeft ('0', 4) + ".png"));
            PNGImageFormat().writeImageToStream (img, os);
        }
        std::printf ("animation : 150 images dans %s\n", dir.getFullPathName().toRawUTF8());
    }

    std::printf (failures == 0 ? "BANC OK\n" : "BANC : %d echec(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
