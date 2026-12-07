// MM-HELL v2.0 : le banc de la face et des nouveaux reglages (2026-12-07). Sans hote, sans son joue :
// 1) les reglages v2.0 neutres = le son d'avant au bit pres ; 2) FREEZE tient la boucle et n'enregistre plus ;
// 3) DRIVE reste borne ; 4) DUCK retire le mouille pendant qu'on joue ; 5) WIDTH 0 = mouille mono ; 6) ENV pousse le
// decalage ; 7) OUTPUT ; 8) les 80 presets finis ; 9) la charge ; 10) les captures de la face (PNG).
#include <cmath>
#include <cstdio>
#include <functional>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "PluginEditor.h"
#include "PluginProcessor.h"

using namespace juce;

static int failures = 0;
#define CHECK(cond, ...)                                                                                                                                         \
    do {                                                                                                                                                         \
        if (!(cond)) {                                                                                                                                           \
            ++failures;                                                                                                                                          \
            std::printf("ECHEC %s:%d : ", __FILE__, __LINE__);                                                                                                   \
            std::printf(__VA_ARGS__);                                                                                                                            \
            std::printf("\n");                                                                                                                                   \
        } else {                                                                                                                                                 \
            std::printf("ok    ");                                                                                                                               \
            std::printf(__VA_ARGS__);                                                                                                                            \
            std::printf("\n");                                                                                                                                   \
        }                                                                                                                                                        \
    } while (0)

static void set(MMHellProcessor& p, const char* id, float v) {
    auto* prm = p.apvts.getParameter(id);
    prm->setValueNotifyingHost(prm->convertTo0to1(v));
}

// Un morceau : grosse caisse, basse en dents de scie, caisse claire, charleston, accords
static void fillShow(AudioBuffer<float>& b, double fs, int64 start) {
    Random r(777 + static_cast<int>(start));
    const double pi2 = 2 * MathConstants<double>::pi;
    for (int i = 0; i < b.getNumSamples(); ++i) {
        const double t = static_cast<double>(start + i) / fs;
        const double beat = std::fmod(t, 0.5);
        const double kick = std::sin(pi2 * (48 + 110 * std::exp(-beat * 32)) * beat) * std::exp(-beat * 8) * 0.55;
        double bass = 0;
        for (int h = 1; h <= 10; ++h) bass += std::sin(pi2 * 55.0 * h * t) / h;
        bass *= 0.07 * (0.35 + 0.65 * std::exp(-std::fmod(t, 0.25) * 6));
        const double sn = std::fmod(t + 0.5, 1.0);
        const double snare = ((r.nextFloat() * 2 - 1) * 0.22 + std::sin(pi2 * 190 * sn) * 0.16) * std::exp(-sn * 16);
        const double hat = (r.nextFloat() * 2 - 1) * 0.07 * std::exp(-std::fmod(t, 0.125) * 60);
        const double pad = (std::sin(pi2 * 220 * t) + std::sin(pi2 * 261.6 * t) + std::sin(pi2 * 329.6 * t)) * 0.04;
        b.setSample(0, i, static_cast<float>(kick + bass + snare + hat + pad));
        b.setSample(1, i, static_cast<float>(kick + bass + snare - hat + pad * 0.9));
    }
}

// n blocs de 512 ; in(k) remplit le bloc k ; rend la sortie concatenee (L, R)
static void run(MMHellProcessor& p, int blocks, std::function<void(AudioBuffer<float>&, int)> in, std::vector<float>& L, std::vector<float>& R) {
    AudioBuffer<float> b(2, 512);
    MidiBuffer m;
    L.clear();
    R.clear();
    for (int k = 0; k < blocks; ++k) {
        b.clear();
        in(b, k);
        p.processBlock(b, m);
        for (int i = 0; i < 512; ++i) {
            L.push_back(b.getSample(0, i));
            R.push_back(b.getSample(1, i));
        }
    }
}
static double rms(const std::vector<float>& v, size_t a, size_t z) {
    double s = 0;
    for (size_t i = a; i < z && i < v.size(); ++i) s += static_cast<double>(v[i]) * v[i];
    return std::sqrt(s / static_cast<double>(std::max<size_t>(1, z - a)));
}
static bool finite(const std::vector<float>& v, float lim, float& pk) {
    pk = 0;
    for (float x : v) {
        if (!std::isfinite(x)) return false;
        pk = std::max(pk, std::fabs(x));
    }
    return pk < lim;
}

int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI gui;
    const String outDir = argc > 1 ? argv[1] : "captures";
    File::getCurrentWorkingDirectory().getChildFile(outDir).createDirectory();
    const double fs = 48000;
    auto show = [&](AudioBuffer<float>& b, int k) { fillShow(b, fs, static_cast<int64>(k) * 512); };

    // 1) neutres : la v2.0 sonne comme la v1.2 (le DSP du MM-ARP) au bit pres
    {
        MMHellProcessor p;
        p.prepareToPlay(fs, 512);
        p.loadPreset(3); // HALO
        set(p, pid::mix, 0.5f);
        std::vector<float> L, R;
        run(p, 200, show, L, R);
        mmarp::Hell h;
        h.prepare(fs);
        AudioBuffer<float> b(2, 512);
        double worst = 0;
        for (int k = 0; k < 200; ++k) {
            b.clear();
            show(b, k);
            auto st = mmhell::settingsOf(p.patch(), 0.5, 120, 0);
            st.inGain = 1; st.drive = 0; st.duck = 0; st.width = 1; st.envDepthHz = 0; st.freeze = false;
            h.set(st, 120);
            h.process(b.getWritePointer(0), b.getWritePointer(1), 512);
            for (int i = 0; i < 512; ++i) worst = std::max(worst, std::fabs(static_cast<double>(b.getSample(0, i)) - L[static_cast<size_t>(k * 512 + i)]));
        }
        CHECK(worst == 0.0, "reglages v2.0 neutres : HALO sonne comme avant au bit pres (ecart %.1e)", worst);
    }
    // 2) FREEZE : la boucle tient (le mouille ne s'eteint pas) et ce qui entre apres n'y va plus
    {
        MMHellProcessor p;
        p.prepareToPlay(fs, 512);
        p.loadPreset(mmhell::initIndex());
        set(p, pid::mix, 1.0f);
        set(p, pid::feedback, 0.5f);
        std::vector<float> L, R;
        // 0.5 s de musique, FREEZE, 4 s de silence
        AudioBuffer<float> b(2, 512);
        MidiBuffer m;
        std::vector<float> tail;
        for (int k = 0; k < 47 + 375; ++k) {
            b.clear();
            if (k < 47) show(b, k);
            if (k == 47) set(p, pid::freeze, 1);
            p.processBlock(b, m);
            if (k >= 47 + 300) for (int i = 0; i < 512; ++i) tail.push_back(b.getSample(0, i));
        }
        const double lvFrozen = rms(tail, 0, tail.size());
        set(p, pid::freeze, 0);
        tail.clear();
        for (int k = 0; k < 375; ++k) {
            b.clear();
            p.processBlock(b, m);
            if (k >= 300) for (int i = 0; i < 512; ++i) tail.push_back(b.getSample(0, i));
        }
        const double lvAfter = rms(tail, 0, tail.size());
        CHECK(lvFrozen > 0.01 && lvAfter < lvFrozen * 0.01, "FREEZE : la boucle tient 4 s (%.3f RMS), puis s'eteint une fois relachee (%.5f)", lvFrozen, lvAfter);
    }
    // 3) DRIVE a fond, FEEDBACK a fond : borne, fini
    {
        MMHellProcessor p;
        p.prepareToPlay(fs, 512);
        p.loadPreset(mmhell::initIndex());
        set(p, pid::mix, 1.0f);
        set(p, pid::feedback, 1.0f);
        set(p, pid::drive, 1.0f);
        set(p, pid::in, 12.0f);
        std::vector<float> L, R;
        run(p, 600, show, L, R);
        float pk = 0;
        CHECK(finite(L, 6.0f, pk) && finite(R, 6.0f, pk), "DRIVE 100 %%, FEEDBACK 100 %%, INPUT +12 dB : fini, crete %.2f (borne 6)", pk);
    }
    // 4) DUCK : le mouille s'efface pendant qu'on joue
    {
        auto level = [&](float duck) {
            MMHellProcessor p;
            p.prepareToPlay(fs, 512);
            p.loadPreset(mmhell::initIndex());
            set(p, pid::mix, 1.0f);
            set(p, pid::duck, duck);
            std::vector<float> L, R;
            run(p, 400, show, L, R);
            return rms(L, 100000, L.size());
        };
        const double a = level(0), b = level(1);
        CHECK(b < a * 0.5, "DUCK 100 %% : le mouille baisse pendant la musique (%.3f -> %.3f RMS)", a, b);
    }
    // 5) WIDTH 0 : mouille mono (L = R) quand l'entree est stereo et SPREAD ecarte les canaux
    {
        MMHellProcessor p;
        p.prepareToPlay(fs, 512);
        p.loadPreset(mmhell::initIndex());
        set(p, pid::mix, 1.0f);
        set(p, pid::spread, 1.0f);
        set(p, pid::width, 0.0f);
        std::vector<float> L, R;
        run(p, 200, show, L, R);
        double d = 0;
        for (size_t i = 4096; i < L.size(); ++i) d = std::max(d, static_cast<double>(std::fabs(L[i] - R[i]))); // apres le fondu de MIX (20 ms)
        CHECK(d < 1e-5, "WIDTH 0 : le mouille est mono (ecart L-R %.1e)", d);
    }
    // 6) ENV : jouer fort pousse le decalage (la face le lit : meters.env)
    {
        MMHellProcessor p;
        p.prepareToPlay(fs, 512);
        p.loadPreset(mmhell::initIndex());
        set(p, pid::mix, 0.5f);
        set(p, pid::env, 1.0f);
        std::vector<float> L, R;
        run(p, 60, show, L, R);
        const float e = p.meters.env.load();
        CHECK(e > 0.3f, "ENV : l'enveloppe de la musique est lue (%.2f), +%.0f Hz au decalage a fond", e, mmhell::envDepthHz(0) * e);
    }
    // 7) OUTPUT -12 dB : le niveau suit
    {
        auto level = [&](float db) {
            MMHellProcessor p;
            p.prepareToPlay(fs, 512);
            p.loadPreset(mmhell::initIndex());
            set(p, pid::mix, 0.5f);
            set(p, pid::out, db);
            std::vector<float> L, R;
            run(p, 200, show, L, R);
            return rms(L, 50000, L.size());
        };
        const double r = 20 * std::log10(level(-12) / level(0));
        CHECK(std::fabs(r + 12) < 0.1, "OUTPUT -12 dB : %.2f dB", r);
    }
    // 8) les 80 presets, MIX 50 % : finis, bornes ; 9) la charge
    {
        MMHellProcessor p;
        p.prepareToPlay(fs, 512);
        float worst = 0;
        bool ok = true;
        const auto t0 = Time::getMillisecondCounterHiRes();
        for (int i = 0; i < p.getNumPrograms(); ++i) {
            p.reset();
            p.loadPreset(i);
            set(p, pid::mix, 0.5f);
            std::vector<float> L, R;
            run(p, 94, show, L, R);
            float pk = 0;
            ok = ok && finite(L, 6.0f, pk) && finite(R, 6.0f, pk);
            worst = std::max(worst, pk);
        }
        const double ms = Time::getMillisecondCounterHiRes() - t0;
        CHECK(ok && p.getNumPrograms() == 80, "les %d presets a MIX 50 %% : finis, crete max %.2f", p.getNumPrograms(), worst);
        std::printf("charge : %.2f %% d'un coeur en moyenne sur les 80 presets\n", ms / (80.0 * 94 * 512 / fs * 1000.0) * 100.0);
    }

    // 10) les captures de la face
    {
        auto shoot = [&](const String& name, std::function<void(MMHellProcessor&)> setup, float hx = -1, float hy = -1, int frames = 160) {
            MMHellProcessor p;
            p.prepareToPlay(fs, 512);
            setup(p);
            std::unique_ptr<AudioProcessorEditor> ed(p.createEditor());
            auto* e = dynamic_cast<MMHellEditor*>(ed.get());
            ed->setSize(MMHellEditor::kW, MMHellEditor::kH);
            mmhell::faceSetCaptureScale(*e, 2.0f);
            AudioBuffer<float> b(2, 800);
            MidiBuffer m;
            int64 pos = 0;
            for (int k = 0; k < frames; ++k) {
                b.clear();
                if (k < 10) fillShow(b, fs, pos);
                p.processBlock(b, m);
                pos += 800;
                mmhell::faceTick(*e, 1);
            }
            if (hx >= 0) mmhell::faceHover(*e, hx, hy);
            const auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 2.0f);
            auto f = File::getCurrentWorkingDirectory().getChildFile(outDir).getChildFile(name);
            f.deleteFile();
            FileOutputStream os(f);
            PNGImageFormat().writeImageToStream(img, os);
            std::printf("capture %s (%d x %d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
        };
        auto byName = [](const char* n) {
            const auto& b = mmhell::factory();
            for (size_t i = 0; i < b.size(); ++i)
                if (b[i].name == n) return static_cast<int>(i);
            return 0;
        };
        shoot("1-shepard-rise.png", [&](MMHellProcessor& p) { p.loadPreset(byName("SHEPARD RISE")); set(p, pid::mix, 0.5f); });
        shoot("2-tube-spiral.png", [&](MMHellProcessor& p) { p.loadPreset(byName("TUBE SPIRAL")); set(p, pid::mix, 0.5f); }, 640, 404);
        shoot("3-crooked-pong.png", [&](MMHellProcessor& p) { p.loadPreset(byName("CROOKED PONG")); set(p, pid::mix, 0.5f); }, -1, -1, 120);
        shoot("4-ducked-descent.png", [&](MMHellProcessor& p) { p.loadPreset(byName("DUCKED DESCENT")); set(p, pid::mix, 0.6f); set(p, pid::lfoAmt, 0.4f); });
        shoot("5-freeze.png", [&](MMHellProcessor& p) { p.loadPreset(byName("ABYSS")); set(p, pid::mix, 0.5f); set(p, pid::freeze, 1); });
    }

    // 11) les animations de la SPIRAL MAP (sur demande : mmhell_face_test <dossier> anim) : une image de l'ecran tous les
    // 2 tics, pour A (spectre reel), B (cometes), C (tire-bouchon)
    if (argc > 2 && String(argv[2]) == "anim") {
        auto byName = [](const char* n) {
            const auto& b = mmhell::factory();
            for (size_t i = 0; i < b.size(); ++i)
                if (b[i].name == n) return static_cast<int>(i);
            return 0;
        };
        const char* preset = argc > 3 ? argv[3] : "TUBE SPIRAL";
        const int frames = argc > 4 ? String(argv[4]).getIntValue() : 420;
        for (int style = 1; style <= 3; ++style) {
            MMHellProcessor p;
            p.prepareToPlay(fs, 800);
            p.loadPreset(byName(preset));
            set(p, pid::mix, 0.5f);
            std::unique_ptr<AudioProcessorEditor> ed(p.createEditor());
            auto* e = dynamic_cast<MMHellEditor*>(ed.get());
            ed->setSize(MMHellEditor::kW, MMHellEditor::kH);
            mmhell::faceSetCaptureScale(*e, 1.0f);
            mmhell::faceSetMapStyle(*e, style);
            AudioBuffer<float> b(2, 800);
            MidiBuffer m;
            int64 pos = 0;
            const auto dir = File::getCurrentWorkingDirectory().getChildFile(outDir).getChildFile("anim-" + String(style));
            dir.createDirectory();
            for (int k = 0; k < frames; ++k) {
                b.clear();
                if (k >= 20 && k < 30) fillShow(b, fs, pos);
                p.processBlock(b, m);
                pos += 800;
                mmhell::faceTick(*e, 1);
                if (k % 2 == 0) {
                    const auto img = mmhell::faceMapSnapshot(*e, 1.0f);
                    auto f = dir.getChildFile(String(k / 2).paddedLeft('0', 4) + ".png");
                    f.deleteFile();
                    FileOutputStream os(f);
                    PNGImageFormat().writeImageToStream(img, os);
                }
            }
            std::printf("animation %d : %d images dans %s\n", style, frames / 2, dir.getFullPathName().toRawUTF8());
        }
    }

    std::printf(failures == 0 ? "BANC OK\n" : "BANC : %d echec(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
