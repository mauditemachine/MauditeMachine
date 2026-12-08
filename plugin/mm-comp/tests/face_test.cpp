// MM-COMP : le banc (2026-12-07). Sans hote : 1) chaque caractere, detecteur et mode de canaux : pas de NaN, pas
// d'explosion ; 2) la courbe statique (seuil, ratio, NUKE) ; 3) la latence reelle (0 sans LOOKAHEAD) et l'alignement du
// mix parallele ; 4) le MIDI LEARN (CC -> reglage, garde avec le projet) ; 5) la sidechain externe ; 6) les presets ;
// 6b) la page DRUM ; 7) la charge du processeur ; 8) la taille de la fenetre ; 9) les captures de la face (PNG).
#include <cmath>
#include <cstdio>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "../src/PluginEditor.h"
#include "../src/PluginProcessor.h"
#include "../src/Presets.h"

namespace mmcomp
{
void faceTick (MMCompEditor&, int);
void faceSetCaptureScale (MMCompEditor&, float);
void faceHover (MMCompEditor&, float, float);
void faceLearnMode (MMCompEditor&, bool);
} // namespace mmcomp

using namespace juce;
using namespace mmcomp;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("ECHEC %s:%d : ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static void set (MMCompProcessor& p, const String& pid, float v)
{
    auto* prm = p.apvts.getParameter (pid);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}
static void resetAll (MMCompProcessor& p)
{
    for (auto* rp : p.params())
        rp->setValueNotifyingHost (rp->getDefaultValue());
}
static int nch (MMCompProcessor& p) { return jmax (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()); }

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


// Fait tourner 'seconds' de musique ; rend (crete de sortie, RMS sortie, RMS entree) sur la seconde moitie
struct RunOut { float peak; double out, in; bool finite; };
static RunOut run (MMCompProcessor& p, double seconds, std::function<void (AudioBuffer<float>&, int64)> gen = {})
{
    const double fs = 48000;
    const int bs = 256;
    const int blocks = (int) (seconds * fs / bs);
    AudioBuffer<float> b (nch (p), bs), two (2, bs);
    MidiBuffer m;
    RunOut r { 0, 0, 0, true };
    double so = 0, si = 0;
    int64 pos = 0;
    for (int k = 0; k < blocks; ++k)
    {
        b.clear();
        if (gen) gen (b, pos);
        else { fill (two, fs, pos); for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, two, c, 0, bs); }
        double ei = 0;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < bs; ++i) ei += (double) b.getSample (c, i) * b.getSample (c, i);
        p.processBlock (b, m);
        pos += bs;
        double eo = 0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < bs; ++i)
            {
                const float v = b.getSample (c, i);
                if (! std::isfinite (v)) r.finite = false;
                eo += (double) v * v;
                if (k >= blocks / 2) r.peak = jmax (r.peak, std::abs (v));
            }
        if (k >= blocks / 2) { so += eo; si += ei; }
    }
    const double nn = (double) (blocks - blocks / 2) * bs * 2;
    r.out = std::sqrt (so / nn);
    r.in = std::sqrt (si / nn);
    return r;
}
static float db (double x) { return (float) (20.0 * std::log10 (jmax (1.0e-9, x))); }

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const String outDir = argc > 1 ? argv[1] : "out";
    File (File::getCurrentWorkingDirectory().getChildFile (outDir)).createDirectory();
    const double fs = 48000;

    // --- 1) caracteres x detecteur x canaux x lookahead ---
    {
        MMCompProcessor p;
        p.prepareToPlay (fs, 256);
        for (int c = 0; c < CNum; ++c)
            for (int mode = 0; mode < 4; ++mode)
                for (float det : { 0.0f, 100.0f })
                {
                    resetAll (p);
                    set (p, "char", (float) c);
                    set (p, "chmode", (float) mode);
                    set (p, "detect", det);
                    set (p, "thresh", -30);
                    set (p, "ratio", 8);
                    set (p, "attack", 0.05f);
                    set (p, "release", 40);
                    set (p, "color", 100);
                    set (p, "makeup", 12);
                    set (p, "look", mode == 1 ? 3.0f : 0.0f);
                    set (p, "autorel", (float) (mode & 1));
                    set (p, "hold", mode == 3 ? 80.0f : 0.0f);
                    const auto r = run (p, 0.5);
                    CHECK (r.finite, "NaN/inf caractere %d canaux %d", c, mode);
                    CHECK (r.peak < 8.0f, "crete %.2f caractere %d canaux %d", r.peak, c, mode);
                    CHECK (r.out > 0.002, "silence caractere %d canaux %d", c, mode);
                }
        std::printf ("caracteres x canaux x detecteur : ok\n");
    }

    // --- 2) la courbe statique : un sinus a -6 dBFS, seuil -20, ratio 4, knee 0 -> -16,5 dBFS ; NUKE -> le seuil ---
    {
        MMCompProcessor p;
        p.prepareToPlay (fs, 256);
        auto sine = [&] (float amp) { return [amp, fs] (AudioBuffer<float>& b, int64 pos) {
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const float v = amp * (float) std::sin (2 * MathConstants<double>::pi * 1000.0 * (double) (pos + i) / fs);
                b.setSample (0, i, v);
                b.setSample (1, i, v);
            }
        }; };
        for (int c : { (int) CClean, (int) CFet, (int) CNuke })
        {
            resetAll (p);
            set (p, "char", (float) c);
            set (p, "thresh", -20);
            set (p, "ratio", 4);
            set (p, "knee", 0);
            set (p, "attack", 0.5f);
            set (p, "release", 400);
            set (p, "color", 0);
            set (p, "autogain", 0);
            const auto r = run (p, 1.0, sine (0.5f));
            const float want = c == CNuke ? -20.0f : -16.5f;
            std::printf ("courbe %-6s : crete %.2f dBFS (attendu %.1f), reduction %.1f dB\n", charNames()[c].toRawUTF8(), db (r.peak), want, p.engine.meters.gr.load());
            CHECK (std::abs (db (r.peak) - want) < 0.8f, "courbe %s : %.2f dBFS au lieu de %.1f", charNames()[c].toRawUTF8(), db (r.peak), want);
        }
        // sous le seuil : rien ne bouge (gain unite a 0,05 dB pres)
        resetAll (p);
        p.prepareToPlay (fs, 256);
        set (p, "thresh", -10);
        set (p, "color", 0);
        set (p, "autogain", 0);
        const auto r = run (p, 0.5, sine (0.1f));
        CHECK (std::abs (db (r.peak) - db (0.1)) < 0.05f, "sous le seuil : %.3f dB", db (r.peak) - db (0.1));
        // RANGE : la reduction ne depasse pas 6 dB
        resetAll (p);
        set (p, "thresh", -40); set (p, "ratio", 30); set (p, "range", 6); set (p, "color", 0); set (p, "autogain", 0); set (p, "knee", 0);
        run (p, 0.5, sine (0.5f));
        CHECK (p.engine.meters.gr.load() < 6.2f, "RANGE 6 dB : reduction %.2f", p.engine.meters.gr.load());
        std::printf ("seuil, RANGE : ok\n");
    }

    // --- 3) la latence reelle : 0 sans LOOKAHEAD ; = le LOOKAHEAD sinon ; le mix parallele reste aligne ---
    {
        for (float lookMs : { 0.0f, 5.0f })
        {
            MMCompProcessor p;
            resetAll (p);
            set (p, "look", lookMs);
            set (p, "mix", 50);
            set (p, "thresh", 0);
            set (p, "color", 0);
            set (p, "autogain", 0);
            p.prepareToPlay (fs, 512);
            AudioBuffer<float> b (nch (p), 512);
            MidiBuffer m;
            b.clear();
            b.setSample (0, 10, 0.25f);
            b.setSample (1, 10, 0.25f);
            p.processBlock (b, m);
            const int lat = p.getLatencySamples();
            const int want = Engine::lookSamples (lookMs, fs);
            int at = -1, count = 0;
            for (int i = 0; i < 512; ++i)
                if (std::abs (b.getSample (0, i)) > 1.0e-4f) { at = i; ++count; }
            std::printf ("latence LOOKAHEAD %.1f ms : %d echantillons (%.2f ms), impulsion a %d (%d pic)\n", lookMs, lat, 1000.0 * lat / fs, at - 10, count);
            CHECK (lat == want, "latence annoncee %d au lieu de %d", lat, want);
            CHECK (at - 10 == want && count == 1 && std::abs (b.getSample (0, at) - 0.25f) < 1.0e-4f, "impulsion a %d (%d pics, %.4f)", at - 10, count, at >= 0 ? b.getSample (0, at) : 0.0f);
        }
    }

    // --- 4) MIDI LEARN ---
    {
        MMCompProcessor p;
        p.prepareToPlay (fs, 256);
        const int ti = p.indexOf ("thresh");
        p.learn (ti);
        AudioBuffer<float> b (nch (p), 256);
        b.clear();
        MidiBuffer m;
        m.addEvent (MidiMessage::controllerEvent (3, 21, 0), 0);
        p.processBlock (b, m);
        CHECK (p.ccFor (ti) == 2 * 128 + 21, "CC appris : %d", p.ccFor (ti));
        CHECK (std::abs (p.get ("thresh") + 60.0f) < 0.01f, "CC 21 = 0 : seuil %.2f", p.get ("thresh"));
        m.clear();
        m.addEvent (MidiMessage::controllerEvent (3, 21, 127), 0);
        p.processBlock (b, m);
        CHECK (std::abs (p.get ("thresh")) < 0.01f, "CC 21 = 127 : seuil %.2f", p.get ("thresh"));
        // un autre reglage, et l'ancien CC qui ne doit pas bouger le seuil
        p.learn (p.indexOf ("mix"));
        m.clear();
        m.addEvent (MidiMessage::controllerEvent (1, 7, 64), 0);
        p.processBlock (b, m);
        CHECK (std::abs (p.get ("mix") - 50.4f) < 0.5f, "CC 7 = 64 : mix %.2f", p.get ("mix"));
        MemoryBlock st;
        p.getStateInformation (st);
        MMCompProcessor q;
        q.setStateInformation (st.getData(), (int) st.getSize());
        CHECK (q.ccFor (q.indexOf ("thresh")) == 2 * 128 + 21 && q.ccFor (q.indexOf ("mix")) == 7, "carte MIDI perdue avec le projet");
        q.unmap (q.indexOf ("mix"));
        CHECK (q.ccFor (q.indexOf ("mix")) < 0, "FORGET");
        std::printf ("MIDI LEARN : fin\n");
    }

    // --- 5) la sidechain externe : une grosse caisse sur la sidechain fait baisser une nappe calme ---
    {
        MMCompProcessor p;
        p.prepareToPlay (fs, 256);
        CHECK (p.getTotalNumInputChannels() == 4, "bus de sidechain absent (%d entrees)", p.getTotalNumInputChannels());
        auto gen = [fs] (AudioBuffer<float>& b, int64 pos) {
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const double t = (double) (pos + i) / fs, beat = std::fmod (t, 0.5);
                const float pad = 0.05f * (float) std::sin (2 * MathConstants<double>::pi * 220 * t);
                const float kick = (float) (std::sin (2 * MathConstants<double>::pi * 55 * beat) * std::exp (-beat * 10) * 0.8);
                b.setSample (0, i, pad); b.setSample (1, i, pad);
                if (b.getNumChannels() >= 4) { b.setSample (2, i, kick); b.setSample (3, i, kick); }
            }
        };
        resetAll (p);
        set (p, "extsc", 1); set (p, "thresh", -24); set (p, "ratio", 10); set (p, "attack", 1); set (p, "release", 120); set (p, "autogain", 0); set (p, "color", 0);
        float grMax = 0;
        {
            const int bs = 256;
            AudioBuffer<float> b (nch (p), bs);
            MidiBuffer m;
            for (int k = 0; k < 200; ++k) { b.clear(); gen (b, (int64) k * bs); p.processBlock (b, m); grMax = jmax (grMax, p.engine.meters.gr.load()); }
        }
        std::printf ("sidechain externe : reduction max %.1f dB sur la nappe\n", grMax);
        CHECK (grMax > 6.0f, "la sidechain ne pousse pas le compresseur (%.1f dB)", grMax);
        set (p, "extsc", 0);
        p.prepareToPlay (fs, 256);
        run (p, 0.5, gen);
        CHECK (p.engine.meters.gr.load() < 0.5f, "interne : la nappe calme ne devrait pas etre compressee (%.1f dB)", p.engine.meters.gr.load());
    }

    // --- 6) les presets ---
    {
        MMCompProcessor p;
        p.prepareToPlay (fs, 256);
        for (int pr = 0; pr < p.getNumPrograms(); ++pr)
        {
            p.setCurrentProgram (pr);
            const auto r = run (p, 0.8);
            CHECK (r.finite && r.peak < 4.0f, "preset %s : fini %d crete %.2f", p.getProgramName (pr).toRawUTF8(), (int) r.finite, r.peak);
            std::printf ("  preset %-22s %+5.1f dB  crete %.2f  reduction %.1f dB\n", p.getProgramName (pr).toRawUTF8(), db (r.out) - db (r.in), r.peak, p.engine.meters.gr.load());
        }
    }

    // --- 6b) la page DRUM : neutre par defaut, BOOM accorde qui sonne, TRANSIENTS, CRUNCH au-dessus de 600 Hz,
    // DAMPING, toujours 0 de latence ---
    {
        // un signal mono (les deux canaux) traite par blocs de 256 ; rend le canal gauche
        auto proc1 = [&] (MMCompProcessor& p, const std::vector<float>& x) {
            p.prepareToPlay (fs, 256);
            std::vector<float> y (x.size());
            AudioBuffer<float> b (nch (p), 256);
            MidiBuffer m;
            for (size_t o = 0; o < x.size(); o += 256)
            {
                const int n = (int) jmin ((size_t) 256, x.size() - o);
                b.clear();
                for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, x[o + (size_t) i]);
                AudioBuffer<float> v (b.getArrayOfWritePointers(), b.getNumChannels(), n);
                p.processBlock (v, m);
                for (int i = 0; i < n; ++i) y[o + (size_t) i] = b.getSample (0, i);
            }
            return y;
        };
        auto neutral = [&] (MMCompProcessor& p) { resetAll (p); set (p, "thresh", 0); set (p, "ratio", 1); set (p, "color", 0); };
        auto rms = [] (const std::vector<float>& v, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; ++i) e += (double) v[i] * v[i]; return std::sqrt (e / (double) (b - a)); };
        auto goertzel = [&] (const std::vector<float>& v, size_t a, size_t b, double f) {
            const double w = 2 * MathConstants<double>::pi * f / fs, k = 2 * std::cos (w);
            double s1 = 0, s2 = 0;
            for (size_t i = a; i < b; ++i) { const double s0 = v[i] + k * s1 - s2; s2 = s1; s1 = s0; }
            return std::sqrt (s1 * s1 + s2 * s2 - k * s1 * s2) / (double) (b - a) * 2;
        };
        auto sine = [&] (double f, float a, int n) { std::vector<float> v ((size_t) n); for (int i = 0; i < n; ++i) v[(size_t) i] = a * (float) std::sin (2 * MathConstants<double>::pi * f * i / fs); return v; };
        MMCompProcessor p;

        // neutre : les reglages DRUM par defaut ne changent rien (au bit pres) face a DRUM OFF
        {
            resetAll (p);
            const auto x = sine (440, 0.3f, 24000);
            proc1 (p, x); // les gains lisses partent de leur valeur
            const auto a1 = proc1 (p, x);
            set (p, "drumon", 0);
            const auto a2 = proc1 (p, x);
            CHECK (a1 == a2, "DRUM par defaut : le son a change");
        }
        // BOOM : un coup de grosse caisse (100 ms puis silence) fait sonner le passe-bande a sa frequence, avec une
        // queue selon DECAY
        {
            std::vector<float> kick (48000, 0.0f);
            for (int i = 0; i < 4800; ++i)
            {
                const double t = i / fs;
                kick[(size_t) i] = (float) (std::sin (2 * MathConstants<double>::pi * (50 + 120 * std::exp (-t * 30)) * t) * std::exp (-t * 30) * 0.6);
            }
            for (float bf : { 40.0f, 60.0f, 90.0f })
            {
                neutral (p);
                set (p, "boom", 100); set (p, "boomf", bf); set (p, "boomd", 80);
                const auto y = proc1 (p, kick);
                // la frequence par les passages a zero entre 150 et 350 ms
                int zc = 0;
                for (size_t i = 7200; i < 16800; ++i) if ((y[i - 1] < 0) != (y[i] < 0)) ++zc;
                const float f = (float) zc / 2.0f / 0.2f;
                const float tail = db (rms (y, 7200, 16800));
                CHECK (std::abs (f - bf) < bf * 0.08f, "BOOM %.0f Hz : sonne a %.1f Hz", bf, f);
                CHECK (tail > -40.0f, "BOOM %.0f Hz : queue trop faible %.1f dB", bf, tail);
                set (p, "boomd", 0);
                const float tail0 = db (rms (proc1 (p, kick), 7200, 16800));
                CHECK (tail0 < tail - 20.0f, "BOOM : DECAY 0 (%.1f dB) devrait etre bien plus court que DECAY 80 (%.1f dB)", tail0, tail);
                std::printf ("  BOOM %.0f Hz : sonne a %.1f Hz, queue 150-350 ms %.1f dB (DECAY 0 : %.1f dB)\n", bf, f, tail, tail0);
            }
            // un kick sinus a la frequence : BOOM 100 % ne sort jamais au-dela des bornes
            neutral (p);
            set (p, "boom", 100); set (p, "boomf", 50); set (p, "boomd", 100);
            const auto y = proc1 (p, sine (50, 0.9f, 48000));
            float pk = 0;
            for (auto v : y) pk = jmax (pk, std::abs (v));
            CHECK (pk < 2.0f, "BOOM sur une basse a sa frequence : crete %.2f", pk);
        }
        // TRANSIENTS : + monte le facteur de crete, - le baisse
        {
            // des coups de caisse claire (bruit qui retombe), 4 par seconde : la ou TRANSIENTS travaille (> 120 Hz)
            std::vector<float> x (96000);
            Random rnd (42);
            for (int i = 0; i < 96000; ++i)
                x[(size_t) i] = (rnd.nextFloat() * 2 - 1) * 0.4f * (float) std::exp (-std::fmod (i / fs, 0.25) * 14);
            auto crest = [&] (float t) {
                neutral (p);
                set (p, "trans", t);
                const auto y = proc1 (p, x);
                float pk = 0;
                for (size_t i = 48000; i < y.size(); ++i) pk = jmax (pk, std::abs (y[i]));
                return db (pk) - db (rms (y, 48000, y.size()));
            };
            const float c0 = crest (0), cp = crest (100), cm = crest (-100);
            CHECK (cp > c0 + 1.0f, "TRANSIENTS +100 : crete/RMS %.1f dB contre %.1f", cp, c0);
            CHECK (cm < c0 - 1.0f, "TRANSIENTS -100 : crete/RMS %.1f dB contre %.1f", cm, c0);
            std::printf ("  TRANSIENTS : crete/RMS %.1f dB a 0, %.1f dB a +100, %.1f dB a -100\n", c0, cp, cm);
        }
        // CRUNCH : un 2 kHz prend des harmoniques, un 60 Hz reste propre
        {
            neutral (p);
            set (p, "crunch", 100);
            const auto hi = proc1 (p, sine (2000, 0.5f, 48000));
            const double h1 = goertzel (hi, 24000, 48000, 2000), h3 = goertzel (hi, 24000, 48000, 6000);
            CHECK (h3 / h1 > 0.03, "CRUNCH : 3e harmonique du 2 kHz a %.1f dB seulement", db (h3 / h1));
            const auto lo = proc1 (p, sine (60, 0.5f, 48000));
            const double l1 = goertzel (lo, 24000, 48000, 60), l3 = goertzel (lo, 24000, 48000, 180);
            CHECK (l3 / l1 < 0.01 && std::abs (db (l1 / 0.5)) < 1.0f, "CRUNCH : le 60 Hz est touche (H3 %.1f dB, niveau %.1f dB)", db (l3 / l1), db (l1 / 0.5));
            std::printf ("  CRUNCH 100 : H3 du 2 kHz %.1f dB, H3 du 60 Hz %.1f dB\n", db (h3 / h1), db (l3 / l1));
        }
        // DAMPING 2 kHz : un 8 kHz baisse d'au moins 20 dB, un 200 Hz ne bouge pas
        {
            neutral (p);
            set (p, "damp", 2000);
            const float a8 = db (goertzel (proc1 (p, sine (8000, 0.5f, 48000)), 24000, 48000, 8000) / 0.5);
            const float a2 = db (goertzel (proc1 (p, sine (200, 0.5f, 48000)), 24000, 48000, 200) / 0.5);
            CHECK (a8 < -20.0f && std::abs (a2) < 0.5f, "DAMPING : 8 kHz %.1f dB, 200 Hz %.1f dB", a8, a2);
        }
        // la latence : 0 echantillon, l'impulsion ressort a sa place avec TRANSIENTS et CRUNCH
        {
            neutral (p);
            set (p, "trans", 60); set (p, "crunch", 60); set (p, "boom", 50);
            std::vector<float> imp (4800, 0.0f);
            imp[1000] = 0.5f;
            const auto y = proc1 (p, imp);
            size_t at = 0;
            for (size_t i = 0; i < y.size(); ++i) if (std::abs (y[i]) > std::abs (y[at])) at = i;
            CHECK (p.getLatencySamples() == 0 && at == 1000, "DRUM : latence %d, impulsion a %d", p.getLatencySamples(), (int) at);
        }
        std::printf ("DRUM : ok\n");
    }

    // --- 7) la charge du processeur ---
    {
        MMCompProcessor p;
        p.prepareToPlay (fs, 256);
        for (int c = 0; c < CNum; ++c)
        {
            resetAll (p);
            set (p, "char", (float) c);
            set (p, "schpf", 120); set (p, "focusg", 4); set (p, "color", 40); set (p, "detect", 50);
            const auto t0 = Time::getMillisecondCounterHiRes();
            run (p, 4.0);
            const double ms = Time::getMillisecondCounterHiRes() - t0;
            if (c == CBus)
            {
                set (p, "trans", 50); set (p, "crunch", 40); set (p, "damp", 9000); set (p, "boom", 50);
                const auto t1 = Time::getMillisecondCounterHiRes();
                run (p, 4.0);
                const double ms2 = Time::getMillisecondCounterHiRes() - t1;
                std::printf ("charge BUS + DRUM complet : %.2f %% d'un coeur\n", ms2 / 40.0);
            }
            std::printf ("charge %-6s : %.2f %% d'un coeur (%.0f ms pour 4 s de stereo)\n", charNames()[c].toRawUTF8(), ms / 40.0, ms);
        }
    }

    // --- 8) la taille de la fenetre (Mika, 7 dec : "a l'ouverture je veux que ca soit cette taille") : une instance
    // neuve s'ouvre a kOpenW (ou ce que l'ecran permet), une fenetre rouverte garde la taille choisie, le projet aussi,
    // et une taille sauvee par un build fautif (editorW, toujours 640) est ignoree ---
    {
        auto fit = [] (int want) {
            int w = want;
            if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay())
                w = jmin (w, (int) (d->userArea.getWidth() * 0.97), (int) ((d->userArea.getHeight() - 40) * MMCompEditor::kW / MMCompEditor::kH));
            return jlimit (MMCompEditor::kW * 50 / 100, MMCompEditor::kW * 160 / 100, w);
        };
        MMCompProcessor p;
        p.prepareToPlay (fs, 256);
        const int open = fit (MMCompEditor::kOpenW), mine = fit (MMCompEditor::kOpenW - 120);
        CHECK (open > MMCompEditor::kW * 50 / 100, "ecran du banc trop petit pour verifier l'ouverture (%d)", open);
        {
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            CHECK (ed->getWidth() == open, "instance neuve : %d de large, attendu %d", ed->getWidth(), open);
            CHECK (std::abs (ed->getHeight() - open * MMCompEditor::kH / MMCompEditor::kW) <= 1, "instance neuve : hauteur %d", ed->getHeight());
            ed->setSize (mine, mine * MMCompEditor::kH / MMCompEditor::kW); // Mika la redimensionne
        }
        {
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            CHECK (ed->getWidth() == mine, "fenetre rouverte : %d de large, attendu %d", ed->getWidth(), mine);
        }
        MemoryBlock st;
        p.getStateInformation (st);
        MMCompProcessor q;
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
            MMCompProcessor r;
            r.setStateInformation (old.getData(), (int) old.getSize());
            std::unique_ptr<AudioProcessorEditor> ed (r.createEditor());
            CHECK (ed->getWidth() == open, "ancien projet (editorW 640) : %d de large, attendu %d", ed->getWidth(), open);
        }
        std::printf ("taille de la fenetre : neuve %d, rouverte %d (ecran : %s) : %s\n", open, mine,
                     Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr
                         ? Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea.toString().toRawUTF8() : "?",
                     failures == 0 ? "ok" : "ECHEC");
    }

    // --- 9) la face ---
    {
        auto shoot = [&] (const String& name, std::function<void (MMCompProcessor&)> setup, std::function<void (MMCompEditor&)> after = {}) {
            MMCompProcessor p;
            p.prepareToPlay (fs, 256);
            setup (p);
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            auto* e = dynamic_cast<MMCompEditor*> (ed.get());
            ed->setSize (MMCompEditor::kW, MMCompEditor::kH);
            faceSetCaptureScale (*e, 2.0f);
            AudioBuffer<float> b (nch (p), 800), two (2, 800);
            MidiBuffer m;
            int64 pos = 0;
            for (int k = 0; k < 220; ++k)
            {
                fillShow (two, fs, pos);
                b.clear();
                for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, two, c, 0, 800);
                if (b.getNumChannels() >= 4) { b.copyFrom (2, 0, two, 0, 0, 800); b.copyFrom (3, 0, two, 1, 0, 800); }
                p.processBlock (b, m);
                pos += 800;
                faceTick (*e, 1);
            }
            if (after) after (*e);
            faceTick (*e, 1);
            const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
            auto f = File::getCurrentWorkingDirectory().getChildFile (outDir).getChildFile (name);
            f.deleteFile();
            FileOutputStream os (f);
            PNGImageFormat().writeImageToStream (img, os);
            std::printf ("capture %s (%d x %d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
        };
        shoot ("1-comp-init.png", [] (MMCompProcessor& p) { p.setCurrentProgram (0); });
        shoot ("2-comp-drum-bus.png", [] (MMCompProcessor& p) { p.setCurrentProgram (3); }, [] (MMCompEditor& e) { faceHover (e, 555, 432); });
        shoot ("3-comp-nuke.png", [] (MMCompProcessor& p) { p.setCurrentProgram (4); p.vuMode = 0; });
        shoot ("4-sidechain-deesser.png", [] (MMCompProcessor& p) { p.setCurrentProgram (12); p.uiPage = 1; });
        shoot ("5-sidechain-kick-duck.png", [] (MMCompProcessor& p) { p.setCurrentProgram (13); p.uiPage = 1; });
        shoot ("6-midi-map.png", [] (MMCompProcessor& p) {
            p.setCurrentProgram (1);
            p.uiPage = 3;
            MidiBuffer m;
            AudioBuffer<float> b (nch (p), 64);
            b.clear();
            int cc = 21;
            for (const char* id : { "thresh", "ratio", "attack", "release", "makeup", "mix" })
            {
                p.learn (p.indexOf (id));
                m.clear();
                m.addEvent (MidiMessage::controllerEvent (1, cc++, 64), 0);
                p.processBlock (b, m);
            }
            p.setCurrentProgram (1);
            p.learn (p.indexOf ("out"));
        }, [] (MMCompEditor& e) { faceLearnMode (e, true); });
        shoot ("7-comp-learn-mode.png", [] (MMCompProcessor& p) {
            p.setCurrentProgram (2);
            MidiBuffer m;
            AudioBuffer<float> b (nch (p), 64);
            b.clear();
            p.learn (p.indexOf ("thresh"));
            m.addEvent (MidiMessage::controllerEvent (1, 21, 40), 0);
            p.processBlock (b, m);
            p.setCurrentProgram (2);
            p.learn (p.indexOf ("ratio"));
        }, [] (MMCompEditor& e) { faceLearnMode (e, true); });
        shoot ("8-comp-master.png", [] (MMCompProcessor& p) { p.setCurrentProgram (18); });
        shoot ("9-drum-bus-boom.png", [] (MMCompProcessor& p) { p.setCurrentProgram (22); p.uiPage = 2; });
        shoot ("10-drum-kick-boom.png", [] (MMCompProcessor& p) { p.setCurrentProgram (23); p.uiPage = 2; });
        shoot ("11-drum-breaks-crunch.png", [] (MMCompProcessor& p) { p.setCurrentProgram (24); p.uiPage = 2; });
    }

    std::printf (failures == 0 ? "BANC OK\n" : "BANC : %d echec(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
