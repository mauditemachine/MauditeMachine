// MM-DISTO : le banc (2026-12-07). Sans hote : 1) chaque style, chaque qualite, 1 a 3 bandes, retour, dynamique,
// modulation : pas de NaN, pas d'explosion ; 2) le gain auto garde le niveau ; 3) les bandes se recomposent a plat
// (DRIVE a 0, styles CLIP) ; 4) la charge du processeur par qualite ; 5) la taille de la fenetre a l'ouverture ;
// 6) les captures de la face (PNG).
#include <cmath>
#include <cstdio>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "../src/PluginEditor.h"
#include "../src/PluginProcessor.h"
#include "../src/Presets.h"

namespace mmdisto
{
void faceTick (MMDistoEditor&, int);
void faceSetCaptureScale (MMDistoEditor&, float);
void faceHover (MMDistoEditor&, float, float);
} // namespace mmdisto

using namespace juce;
using namespace mmdisto;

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

static void set (MMDistoProcessor& p, const String& pid, float v)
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
static std::pair<double, double> run (MMDistoProcessor& p, double seconds, bool& finite, float& peak)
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

static void resetAll (MMDistoProcessor& p)
{
    for (auto* prm : p.getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (prm))
            rp->setValueNotifyingHost (rp->getDefaultValue());
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const String outDir = argc > 1 ? argv[1] : "out";
    File (File::getCurrentWorkingDirectory().getChildFile (outDir)).createDirectory();
    const double fs = 48000;

    // --- 1) styles x qualites x bandes ---
    {
        MMDistoProcessor p;
        p.prepareToPlay (fs, 256);
        for (int q = 0; q < 4; ++q)
            for (int bands = 0; bands < 3; ++bands)
                for (int st = 0; st < SNumStyles; ++st)
                {
                    resetAll (p);
                    set (p, "quality", (float) q);
                    set (p, "bands", (float) bands);
                    for (int b = 0; b < 3; ++b)
                    {
                        set (p, id::band (b, "style"), (float) ((st + b * 5) % SNumStyles));
                        set (p, id::band (b, "drive"), 4.0f + (float) b * 2.0f);
                    }
                    bool fin;
                    float pk;
                    auto [o, i] = run (p, 0.4, fin, pk);
                    CHECK (fin, "NaN/inf style %d qualite %d bandes %d", st, q, bands + 1);
                    CHECK (pk < 8.0f, "crete %.2f style %d qualite %d bandes %d", pk, st, q, bands + 1);
                    CHECK (o > 0.005, "silence style %d qualite %d bandes %d (rms %.4f)", st, q, bands + 1, o);
                }
        std::printf ("styles x qualites x bandes : ok\n");
    }

    // --- 2) gain auto : niveau stable a +/- 6 dB de l'entree, du DRIVE 1 au DRIVE 10 + PUNISH ---
    {
        MMDistoProcessor p;
        p.prepareToPlay (fs, 256);
        for (int st = 0; st < SNumStyles; ++st)
            for (float d : { 1.0f, 5.0f, 10.0f })
                for (bool pun : { false, true })
                {
                    resetAll (p);
                    set (p, "b1style", (float) st);
                    set (p, "b1drive", d);
                    set (p, "punish", pun ? 1.0f : 0.0f);
                    bool fin;
                    float pk;
                    auto [o, i] = run (p, 0.6, fin, pk);
                    const double db = 20 * std::log10 (o / i);
                    std::printf ("  %-8s drive %4.1f %s : %+5.1f dB\n", styleNames()[st].toRawUTF8(), d, pun ? "PUNISH" : "      ", db);
                    CHECK (std::abs (db) < 7.5, "gain auto %s drive %.1f punish %d : %+.1f dB", styleNames()[st].toRawUTF8(), d, (int) pun, db);
                }
    }

    // --- 3) recomposition a plat : DRIVE 0, CLIP, mix 0 par bande -> la sortie = l'entree (retard compris) ---
    {
        MMDistoProcessor p;
        p.prepareToPlay (fs, 256);
        for (int bands = 0; bands < 3; ++bands)
        {
            resetAll (p);
            set (p, "quality", 0);
            set (p, "bands", (float) bands);
            for (int b = 0; b < 3; ++b)
                set (p, id::band (b, "mix"), 0.0f);
            bool fin;
            float pk;
            auto [o, i] = run (p, 0.5, fin, pk);
            const double db = 20 * std::log10 (o / i);
            std::printf ("recomposition %d bande(s) : %+.2f dB\n", bands + 1, db);
            CHECK (std::abs (db) < 0.6, "recomposition %d bandes : %+.2f dB", bands + 1, db);
        }
    }

    // --- 4) retour, dynamique, modulation, M/S, presets : rien ne s'emballe ---
    {
        MMDistoProcessor p;
        p.prepareToPlay (fs, 256);
        for (int pr = 0; pr < p.getNumPrograms(); ++pr)
        {
            p.setCurrentProgram (pr);
            bool fin;
            float pk;
            auto [o, i] = run (p, 0.8, fin, pk);
            CHECK (fin && pk < 8.0f, "preset %s : fini %d crete %.2f", p.getProgramName (pr).toRawUTF8(), (int) fin, pk);
            std::printf ("  preset %-18s %+5.1f dB  crete %.2f\n", p.getProgramName (pr).toRawUTF8(), 20 * std::log10 (o / i), pk);
        }
        resetAll (p);
        set (p, "b1fb", 100);
        set (p, "b1drive", 10);
        set (p, "punish", 1);
        set (p, "chmode", 1);
        set (p, "m1src", 1); set (p, "m1dst", 12); set (p, "m1amt", 1);
        set (p, "m2src", 3); set (p, "m2dst", 13); set (p, "m2amt", -1);
        bool fin;
        float pk;
        run (p, 1.0, fin, pk);
        CHECK (fin && pk < 10.0f, "retour au maximum : fini %d crete %.2f", (int) fin, pk);
        // le retour s'eteint avec le silence (pas d'auto-oscillation sans fin)
        AudioBuffer<float> b (2, 256);
        MidiBuffer m;
        float tail = 0;
        for (int k = 0; k < 400; ++k)
        {
            b.clear();
            p.processBlock (b, m);
            if (k > 300) tail = jmax (tail, b.getMagnitude (0, 256));
        }
        CHECK (tail < 1.0e-3f, "le retour ne s'eteint pas : %.5f", tail);
    }

    // --- 5) la charge du processeur, par qualite (3 bandes, retour, modulation) ---
    {
        MMDistoProcessor p;
        p.prepareToPlay (fs, 256);
        for (int bands : { 0, 2 })
            for (int q = 0; q < 4; ++q)
            {
                resetAll (p);
                set (p, "quality", (float) q);
                set (p, "bands", (float) bands);
                set (p, "b1fb", 20);
                set (p, "m1src", 1); set (p, "m1dst", 1); set (p, "m1amt", 0.3f);
                bool fin;
                float pk;
                const auto t0 = Time::getMillisecondCounterHiRes();
                run (p, 4.0, fin, pk);
                const double ms = Time::getMillisecondCounterHiRes() - t0;
                std::printf ("charge %d bande(s) %-5s : %.2f %% d'un coeur (%.0f ms pour 4 s), latence %d\n", bands + 1, qualityNames()[q].toRawUTF8(), ms / 40.0, ms,
                             p.getLatencySamples());
            }
    }

    // --- 6) la taille de la fenetre (Mika, 7 dec : "a l'ouverture je veux que ca soit cette taille") : une instance
    // neuve s'ouvre a kOpenW (ou ce que l'ecran permet), une fenetre rouverte garde la taille choisie, le projet aussi,
    // et une taille sauvee par un build fautif (editorW, toujours 640) est ignoree ---
    {
        auto fit = [] (int want) {
            int w = want;
            if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay())
                w = jmin (w, (int) (d->userArea.getWidth() * 0.97), (int) ((d->userArea.getHeight() - 40) * MMDistoEditor::kW / MMDistoEditor::kH));
            return jlimit (MMDistoEditor::kW * 50 / 100, MMDistoEditor::kW * 160 / 100, w);
        };
        MMDistoProcessor p;
        p.prepareToPlay (fs, 256);
        const int open = fit (MMDistoEditor::kOpenW), mine = fit (MMDistoEditor::kOpenW - 120);
        CHECK (open > MMDistoEditor::kW * 50 / 100, "ecran du banc trop petit pour verifier l'ouverture (%d)", open);
        {
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            CHECK (ed->getWidth() == open, "instance neuve : %d de large, attendu %d", ed->getWidth(), open);
            CHECK (std::abs (ed->getHeight() - open * MMDistoEditor::kH / MMDistoEditor::kW) <= 1, "instance neuve : hauteur %d", ed->getHeight());
            ed->setSize (mine, mine * MMDistoEditor::kH / MMDistoEditor::kW); // Mika la redimensionne
        }
        {
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            CHECK (ed->getWidth() == mine, "fenetre rouverte : %d de large, attendu %d", ed->getWidth(), mine);
        }
        MemoryBlock st;
        p.getStateInformation (st);
        MMDistoProcessor q;
        q.setStateInformation (st.getData(), (int) st.getSize());
        {
            std::unique_ptr<AudioProcessorEditor> ed (q.createEditor());
            CHECK (ed->getWidth() == mine, "projet rouvert : %d de large, attendu %d", ed->getWidth(), mine);
        }
        // un projet sauve par un build fautif : editorW = 640
        std::unique_ptr<XmlElement> xml (AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize()));
        CHECK (xml != nullptr, "etat illisible");
        if (xml != nullptr)
        {
            xml->removeAttribute ("winW");
            xml->setAttribute ("editorW", 640);
            MemoryBlock old;
            AudioProcessor::copyXmlToBinary (*xml, old);
            MMDistoProcessor r;
            r.setStateInformation (old.getData(), (int) old.getSize());
            std::unique_ptr<AudioProcessorEditor> ed (r.createEditor());
            CHECK (ed->getWidth() == open, "ancien projet (editorW 640) : %d de large, attendu %d", ed->getWidth(), open);
        }
        std::printf ("taille de la fenetre : neuve %d, rouverte %d (ecran : %s) : %s\n", open, mine,
                     Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr
                         ? Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea.toString().toRawUTF8() : "?",
                     failures == 0 ? "ok" : "ECHEC");
    }

    // --- 7) la face ---
    {
        auto shoot = [&] (const String& name, std::function<void (MMDistoProcessor&)> setup, float hx = -1, float hy = -1) {
            MMDistoProcessor p;
            p.prepareToPlay (fs, 256);
            setup (p);
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            auto* e = dynamic_cast<MMDistoEditor*> (ed.get());
            ed->setSize (MMDistoEditor::kW, MMDistoEditor::kH);
            faceSetCaptureScale (*e, 2.0f);
            // de la musique pendant que la face tourne : aiguilles, lampes, spectre
            AudioBuffer<float> b (2, 800);
            MidiBuffer m;
            int64 pos = 0;
            for (int k = 0; k < 90; ++k)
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
        shoot ("face-init.png", [] (MMDistoProcessor& p) { p.setCurrentProgram (0); });
        shoot ("face-3bandes.png", [] (MMDistoProcessor& p) {
            p.setCurrentProgram (4);
            p.uiBand = 1;
            set (p, "m1src", 1); set (p, "m1dst", 1); set (p, "m1amt", 0.3f);
        }, 950, 430);
        shoot ("face-punish.png", [] (MMDistoProcessor& p) { p.setCurrentProgram (19); });
    }

    std::printf (failures == 0 ? "BANC OK\n" : "BANC : %d echec(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
