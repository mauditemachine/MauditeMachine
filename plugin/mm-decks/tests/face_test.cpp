// MM-DECKS : le banc sans hote. Fabrique des morceaux de test (kick a un tempo connu, accord connu), les charge comme
// Ableton le ferait (glisser-deposer = addToLibrary + loadIntoDeck), verifie le tempo et la tonalite trouves, le son
// des platines et de chaque effet (pas de NaN, pas d'emballement), les HOT CUES, REC DECK / REC MIX, le LOOPER, puis
// capture la face en PNG.
//   mmdecks_face_test <dossier de sortie>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "../src/PluginEditor.h"
#include "../src/PluginProcessor.h"

#if JUCE_LINUX
 #include <dlfcn.h>
#endif

using namespace juce;

namespace
{
int failures = 0;

// Le banc n'est pas une application JUCE : Xlib quitterait a la moindre erreur X (xvfb sans gestionnaire de fenetres)
void tolerateXErrors()
{
#if JUCE_LINUX
    if (auto* x11 = dlopen ("libX11.so.6", RTLD_LAZY | RTLD_NOLOAD))
    {
        using Handler = int (*) (void*, void*);
        if (auto set = (Handler (*) (Handler)) dlsym (x11, "XSetErrorHandler"))
            set ([] (void*, void*) { return 0; });
    }
#endif
}
void check (bool ok, const String& what)
{
    std::cout << (ok ? "  ok   " : "  FAIL ") << what << std::endl;
    if (! ok)
        ++failures;
}

// Un morceau de test : kick a bpm, charleston entre les temps, accord tenu (tonique, tierce, quinte ; mineur ou majeur)
File makeTrack (const File& dir, const String& name, double bpm, double rootHz, bool minor, double seconds)
{
    const double sr = 44100;
    const int n = (int) (sr * seconds);
    AudioBuffer<float> b (2, n);
    b.clear();
    const double beat = 60.0 / bpm;
    const double first = 0.25;
    Random rnd (42);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        double s = 0;
        // kick
        if (t >= first)
        {
            const double tb = std::fmod (t - first, beat);
            const double f = 45 + 80 * std::exp (-tb * 30);
            s += 0.8 * std::sin (2 * MathConstants<double>::pi * f * tb) * std::exp (-tb * 7);
            // charleston a contretemps
            const double th = std::fmod (t - first + beat / 2, beat);
            s += 0.12 * (rnd.nextFloat() * 2 - 1) * std::exp (-th * 60);
        }
        // accord
        const double third = rootHz * (minor ? std::pow (2.0, 3 / 12.0) : std::pow (2.0, 4 / 12.0));
        const double fifth = rootHz * std::pow (2.0, 7 / 12.0);
        for (double f : { rootHz, third, fifth, rootHz * 2, rootHz / 2 })
            s += 0.06 * std::sin (2 * MathConstants<double>::pi * f * t);
        b.setSample (0, i, (float) s);
        b.setSample (1, i, (float) s);
    }
    const File f = dir.getChildFile (name + ".wav");
    f.deleteFile();
    WavAudioFormat wav;
    std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (f.createOutputStream().release(), sr, 2, 16, {}, 0));
    w->writeFromAudioSampleBuffer (b, 0, n);
    return f;
}

void pump (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }

float rms (const AudioBuffer<float>& b)
{
    return jmax (b.getRMSLevel (0, 0, b.getNumSamples()), b.getRMSLevel (1, 0, b.getNumSamples()));
}

bool finite (const AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i)))
                return false;
    return true;
}

void setP (mmdecks::MMDecksProcessor& p, const String& id, float v)
{
    p.apvts.getParameter (id)->setValueNotifyingHost (v);
}
} // namespace

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const File out (argc > 1 ? File::getCurrentWorkingDirectory().getChildFile (argv[1]) : File::getCurrentWorkingDirectory());
    out.createDirectory();
    const File music = out.getChildFile ("music");
    music.createDirectory();

    std::cout << "MM-DECKS : banc" << std::endl;
    auto proc = std::make_unique<mmdecks::MMDecksProcessor>();
    proc->prepareToPlay (48000, 512);

    // --- tempo et tonalite ---
    const File a = makeTrack (music, "Nocturne", 124, 220.0, true, 40); // la mineur = 8A
    proc->addToLibrary ({ a.getFullPathName() });
    proc->loadIntoDeck (0, a.getFullPathName());
    for (int i = 0; i < 400 && proc->decks[0].getTrack() == nullptr; ++i)
        pump (50);
    auto t = proc->decks[0].getTrack();
    check (t != nullptr, "la platine A a charge le morceau");
    if (t == nullptr)
        return 1;
    std::cout << "       tempo " << t->bpm << " BPM, premier temps " << t->firstBeat << " s, tonalite " << t->key << std::endl;
    check (std::abs (t->bpm - 124.0) < 0.15, "tempo 124 BPM trouve");
    check (t->key == "8A", "tonalite la mineur = 8A");
    {
        const double fb = std::fmod (t->firstBeat - 0.25 + 60.0 / 124 * 10, 60.0 / 124);
        const double err = jmin (fb, 60.0 / 124 - fb);
        check (err < 0.03, "grille : premier temps a moins de 30 ms (" + String (err * 1000, 1) + " ms)");
    }

    // --- le son de la platine A dans la voie 3 ---
    AudioBuffer<float> buf (4, 512); // entree stereo + sidechain stereo
    MidiBuffer midi;
    auto block = [&] {
        buf.clear();
        proc->processBlock (buf, midi);
    };
    block();
    check (rms (buf) == 0.0f, "silence tant que rien ne joue");
    proc->decks[0].setPlaying (true);
    float level = 0;
    for (int i = 0; i < 200; ++i)
    {
        block();
        level = jmax (level, rms (buf));
    }
    check (level > 0.05f, "la platine A sort du son (" + String (level, 3) + ")");
    check (std::abs (proc->decks[0].getPositionSec() - 200 * 512 / 48000.0) < 0.05, "la lecture avance au bon rythme (48 kHz vs 44,1 kHz)");

    // pitch +8 % : le tempo et l'avancement
    setP (*proc, "pitchA", 1.0f);
    const double p0 = proc->decks[0].getPositionSec();
    for (int i = 0; i < 100; ++i)
        block();
    const double adv = proc->decks[0].getPositionSec() - p0;
    check (std::abs (adv - 100 * 512 / 48000.0 * 1.08) < 0.01, "pitch +8 % : la lecture va 8 % plus vite");
    setP (*proc, "pitchA", 0.5f);

    // fader de la voie 3 a zero : silence
    setP (*proc, "ch3fader", 0.0f);
    for (int i = 0; i < 40; ++i)
        block();
    check (rms (buf) < 0.001f, "fader 3 baisse : silence");
    setP (*proc, "ch3fader", 0.8f);

    // EQ : LOW coupe, le kick disparait presque
    for (int i = 0; i < 60; ++i)
        block();
    float full = 0;
    for (int i = 0; i < 60; ++i) { block(); full += rms (buf); }
    setP (*proc, "ch3low", 0.0f);
    for (int i = 0; i < 20; ++i)
        block();
    float cut = 0;
    for (int i = 0; i < 60; ++i) { block(); cut += rms (buf); }
    check (cut < full * 0.6f, "LOW a zero coupe les basses (" + String (cut / full, 2) + ")");
    setP (*proc, "ch3low", 0.5f);

    // chaque effet, a fond, sur la voie 3 puis sur le master
    const char* fxn[7] = { "OVERDRIVE", "CRUSH", "CHORUS", "FLANGER", "TRANS", "DUB ECHO", "REVERB" };
    for (int to : { 2, 4 })
    {
        setP (*proc, "fxTo", to / 4.0f);
        for (int f = 0; f < 7; ++f)
        {
            setP (*proc, "fx" + String (f), 1.0f);
            proc->decks[0].seekSeconds (2.0);
            bool ok = true;
            float peak = 0;
            for (int i = 0; i < 300; ++i)
            {
                block();
                ok = ok && finite (buf);
                peak = jmax (peak, buf.getMagnitude (0, 512));
            }
            check (ok && peak < 1.05f && peak > 0.01f, String (fxn[f]) + (to == 4 ? " sur ALL" : " sur la voie 3") + " (crete " + String (peak, 2) + ")");
            setP (*proc, "fx" + String (f), 0.0f);
        }
    }
    for (int i = 0; i < 2000; ++i)
        block(); // les queues s'eteignent

    // boucle de 4 temps : la position reste dedans
    proc->decks[0].seekSeconds (5.0);
    proc->decks[0].setPlaying (true);
    block();
    proc->decks[0].loopBeats (4);
    for (int i = 0; i < 600; ++i)
        block();
    check (proc->decks[0].activeLoopBeats() == 4, "boucle 4 temps active");
    {
        const double pos = proc->decks[0].getPositionSec();
        proc->decks[0].loopBeats (4);
        check (pos > 4.5 && pos < 5.0 + 4 * 60.0 / 124 + 0.05, "la lecture boucle (" + String (pos, 2) + " s)");
    }

    // la platine B, SYNC sur A
    const File b = makeTrack (music, "Abyss", 121, 196.0, false, 40); // sol majeur = 9B
    proc->loadIntoDeck (1, b.getFullPathName());
    for (int i = 0; i < 400 && proc->decks[1].getTrack() == nullptr; ++i)
        pump (50);
    check (proc->decks[1].getTrack() != nullptr && proc->decks[1].getTrack()->key == "9B", "platine B : sol majeur = 9B");
    proc->decks[0].seekSeconds (3.0);
    proc->decks[0].setPlaying (true);
    proc->decks[1].setPlaying (true);
    block();
    proc->decks[1].setSync (true);
    for (int i = 0; i < 50; ++i)
        block();
    const double bpmB = proc->decks[1].getTrack()->bpm * proc->pitchFactor (1);
    check (std::abs (bpmB - 124.0) < 0.2, "SYNC : B suit A a 124 BPM (" + String (bpmB, 2) + ")");
    {
        double d = std::abs (proc->decks[0].beatPhase() - proc->decks[1].beatPhase());
        d = jmin (d, 1 - d);
        check (d < 0.05, "SYNC : les temps de B tombent sur ceux de A (ecart " + String (d, 3) + " temps)");
    }

    // la forme d'onde est calculee au chargement (l'ecran l'affiche des qu'un morceau arrive)
    check (proc->decks[0].getTrack()->waveBins() > 1000 && proc->decks[1].getTrack()->waveBins() > 1000,
           "forme d'onde : " + String (proc->decks[0].getTrack()->waveBins()) + " colonnes sur A");

    // --- HOT CUES : on pose sur la grille, on y revient en jouant ---
    proc->decks[0].seekSeconds (6.0);
    block();
    proc->decks[0].hotCuePress (0);
    const double h0 = proc->decks[0].hotCueSec (0);
    check (h0 >= 5.5 && h0 <= 6.5, "HOT CUE 1 pose sur la grille (" + String (h0, 3) + " s)");
    for (int i = 0; i < 150; ++i)
        block();
    proc->decks[0].hotCuePress (0);
    block();
    {
        const double back = proc->decks[0].getPositionSec() - h0;
        check (back >= 0 && back < 0.02 && proc->decks[0].isPlaying(), "HOT CUE 1 : la lecture y revient (" + String (back * 1000, 1) + " ms)");
    }
    proc->rememberCues (0);

    // --- REC DECK A et REC MIX : un WAV dans ~/Music/MM-DECKS, avec du son ---
    proc->toggleRecMix();
    proc->toggleRecDeck (0);
    check (proc->isRecMix() && proc->isRecDeck (0), "REC MIX et REC DECK A enregistrent");
    for (int i = 0; i < 300; ++i)
    {
        block();
        pump (2);
    }
    proc->toggleRecDeck (0);
    const File recA = proc->lastRecording;
    proc->toggleRecMix();
    const File recM = proc->lastRecording;
    {
        AudioFormatManager fm;
        fm.registerBasicFormats();
        for (auto f : { recA, recM })
        {
            std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f));
            bool ok = r != nullptr;
            float lvl = 0;
            double sec = 0;
            if (ok)
            {
                sec = (double) r->lengthInSamples / r->sampleRate;
                AudioBuffer<float> rb (2, (int) r->lengthInSamples);
                r->read (&rb, 0, (int) r->lengthInSamples, 0, true, true);
                lvl = rms (rb);
            }
            check (ok && std::abs (sec - 300 * 512 / 48000.0) < 0.05 && lvl > 0.02f,
                   "enregistre : " + f.getFileName() + " (" + String (sec, 2) + " s, niveau " + String (lvl, 3) + ")");
        }
    }

    // --- LOOPER : 1 mesure au tempo de A, calee sur un temps, puis elle tourne seule ---
    setP (*proc, "looperBars", 0.0f);
    proc->looper.press (mmdecks::Looper::Rec);
    int blocks = 0;
    for (; blocks < 1000 && proc->looper.getState() != mmdecks::Looper::Playing; ++blocks)
        block();
    {
        const double want = 4 * 60.0 / 124.0;
        check (proc->looper.getState() == mmdecks::Looper::Playing && std::abs (proc->looper.getLengthSec() - want) < 0.01,
               "LOOPER : une mesure enregistree (" + String (proc->looper.getLengthSec(), 3) + " s pour " + String (want, 3) + ")");
    }
    proc->decks[0].setPlaying (false);
    proc->decks[1].setPlaying (false);
    for (int i = 0; i < 20; ++i)
        block();
    float alone = 0;
    for (int i = 0; i < 100; ++i)
    {
        block();
        alone = jmax (alone, rms (buf));
    }
    check (alone > 0.02f && finite (buf), "LOOPER : la boucle joue seule, platines arretees (" + String (alone, 3) + ")");
    proc->looper.press (mmdecks::Looper::PlayStop);
    for (int i = 0; i < 4; ++i)
        block();
    check (proc->looper.getState() == mmdecks::Looper::Stopped && rms (buf) < 0.001f, "LOOPER : PLAY l'arrete");
    proc->looper.press (mmdecks::Looper::PlayStop);
    block();
    proc->looper.press (mmdecks::Looper::Rec); // overdub
    block();
    check (proc->looper.getState() == mmdecks::Looper::Overdub, "LOOPER : REC pendant qu'elle joue = OVERDUB");
    proc->looper.press (mmdecks::Looper::Clear);
    block();
    check (proc->looper.getState() == mmdecks::Looper::Empty, "LOOPER : CLEAR l'efface");
    proc->decks[0].setPlaying (true);
    proc->decks[1].setPlaying (true);

    // la bibliotheque de la capture (titres de l'image de reference)
    struct T { const char* name; double bpm, root; bool minor; };
    const T more[] = { { "Cephal", 124, 174.6, true }, { "Tati Cardi Ep", 127, 155.6, false }, { "Nortkele", 128, 207.6, true } };
    StringArray paths;
    for (auto& m : more)
        paths.add (makeTrack (music, m.name, m.bpm, m.root, m.minor, 30).getFullPathName());
    proc->addToLibrary (paths);
    for (int i = 0; i < 600; ++i)
    {
        bool all = true;
        for (auto& it : proc->librarySnapshot())
            all = all && it.analysed;
        if (all)
            break;
        pump (50);
    }
    for (auto& it : proc->librarySnapshot())
        std::cout << "       " << it.title << " : " << it.bpm << " BPM, " << it.key << std::endl;

    // l'etat se sauve et revient
    {
        MemoryBlock mb;
        proc->getStateInformation (mb);
        auto p2 = std::make_unique<mmdecks::MMDecksProcessor>();
        p2->prepareToPlay (48000, 512);
        p2->setStateInformation (mb.getData(), (int) mb.getSize());
        for (int i = 0; i < 400 && (p2->decks[0].getTrack() == nullptr || p2->decks[1].getTrack() == nullptr); ++i)
            pump (50);
        check (p2->librarySnapshot().size() == proc->librarySnapshot().size(), "etat : la bibliotheque revient");
        check (p2->decks[0].getTrack() != nullptr && p2->decks[1].getTrack() != nullptr, "etat : les deux platines rechargent leur morceau");
        check (p2->decks[0].getTrack() != nullptr && std::abs (p2->decks[0].hotCueSec (0) - h0) < 0.001, "etat : le HOT CUE 1 de A revient");
    }

    // --- la liste de l'ecran : un clic sur un morceau le charge (comme sur le site), puis la face se ferme proprement ---
    {
        auto p3 = std::make_unique<mmdecks::MMDecksProcessor>();
        p3->prepareToPlay (48000, 512);
        p3->addToLibrary ({ paths[0] });
        for (int i = 0; i < 400 && ! (p3->librarySnapshot().size() == 1 && p3->librarySnapshot()[0].analysed); ++i)
            pump (50);
        std::unique_ptr<AudioProcessorEditor> ed (p3->createEditor());
        ed->setSize (mmdecks::MMDecksEditor::kW, mmdecks::MMDecksEditor::kH);
        pump (100);
        auto* faceC = ed->getChildComponent (0);
        auto click = [&] (Point<float> at) {
            auto src = Desktop::getInstance().getMainMouseSource();
            const auto now = Time::getCurrentTime();
            MouseEvent down (src, at, ModifierKeys (ModifierKeys::leftButtonModifier), 1.0f, 0, 0, 0, 0, faceC, faceC, now, at, now, 1, false);
            faceC->mouseDown (down);
            MouseEvent up (src, at, ModifierKeys(), 1.0f, 0, 0, 0, 0, faceC, faceC, now, at, now, 1, false);
            faceC->mouseUp (up);
        };
        click ({ 16 + 26 + 120, 214 - 85 + 23 }); // la 1re ligne de la liste de la platine A
        for (int i = 0; i < 400 && p3->decks[0].getTrack() == nullptr; ++i)
            pump (50);
        check (p3->decks[0].getTrack() != nullptr && p3->decks[0].getTrack()->waveBins() > 1000,
               "LISTE : un clic sur le morceau le charge sur la platine A, avec sa forme d'onde");
        ed.reset(); // la derniere fenetre : polices et images liberees ici, pas a la sortie de l'hote
        p3.reset();
        check (true, "fermeture : la face et le processeur se detruisent sans erreur");
    }

    // --- comme dans Ableton : une vraie fenetre a 70 %, les clics et le depot passent par le systeme (ComponentPeer),
    //     un AIFF 24 bits (Mika : "Toujours pas de waveforme quand on load une track !") ---
    {
        const File aiff = music.getChildFile ("Dialecte.aiff");
        {
            WavAudioFormat wav;
            std::unique_ptr<AudioFormatReader> r (wav.createReaderFor (File (paths[1]).createInputStream().release(), true));
            AudioBuffer<float> b (2, (int) r->lengthInSamples);
            r->read (&b, 0, b.getNumSamples(), 0, true, true);
            aiff.deleteFile();
            AiffAudioFormat af;
            std::unique_ptr<AudioFormatWriter> w (af.createWriterFor (aiff.createOutputStream().release(), r->sampleRate, 2, 24, {}, 0));
            w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        }
        auto p4 = std::make_unique<mmdecks::MMDecksProcessor>();
        p4->prepareToPlay (48000, 512);
        std::unique_ptr<AudioProcessorEditor> ed (p4->createEditor());
        const float s = 0.7f;
        ed->setSize ((int) (mmdecks::MMDecksEditor::kW * s), (int) (mmdecks::MMDecksEditor::kH * s));
        tolerateXErrors();
        ed->addToDesktop (0);
        ed->setVisible (true);
        pump (200);
        auto* peer = ed->getPeer();
        check (peer != nullptr, "FENETRE : la face est dans une vraie fenetre");
        int64 now = Time::currentTimeMillis();
        auto osClick = [&] (Point<float> logical) {
            const auto at = logical * s; // la face est mise a l'echelle dans la fenetre
            const auto mouse = MouseInputSource::InputSourceType::mouse;
            peer->handleMouseEvent (mouse, at, ModifierKeys(), MouseInputSource::defaultPressure, 0.0f, now += 400);
            peer->handleMouseEvent (mouse, at, ModifierKeys (ModifierKeys::leftButtonModifier), MouseInputSource::defaultPressure, 0.0f, now += 10);
            peer->handleMouseEvent (mouse, at, ModifierKeys(), MouseInputSource::defaultPressure, 0.0f, now += 60);
            pump (20);
        };
        // 1. + ADD TRACKS (ou glisser sur la table) : la platine vide prend le morceau
        p4->addToLibrary ({ aiff.getFullPathName() });
        for (int i = 0; i < 400 && ! (p4->librarySnapshot().size() == 1 && p4->librarySnapshot()[0].analysed); ++i)
            pump (50);
        check (p4->librarySnapshot().size() == 1 && p4->librarySnapshot()[0].analysed && p4->librarySnapshot()[0].bpm > 0,
               "AIFF 24 bits : lu et analyse (" + String (p4->librarySnapshot().empty() ? 0.0 : p4->librarySnapshot()[0].bpm, 1) + " BPM)");
        {
            pump (100);
            const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            const File png = out.getChildFile ("face-v5-empty.png");
            png.deleteFile();
            FileOutputStream os (png);
            PNGImageFormat().writeImageToStream (img, os);
        }
        // 2. un vrai clic sur la 1re ligne de la liste de A
        osClick ({ 16 + 26 + 120, 214 - 85 + 23 });
        for (int i = 0; i < 400 && p4->decks[0].getTrack() == nullptr; ++i)
            pump (50);
        check (p4->decks[0].getTrack() != nullptr && p4->decks[0].getTrack()->waveBins() > 1000,
               "FENETRE : un vrai clic sur le morceau le charge sur A, avec sa forme d'onde");
        // 3. deposer un morceau sur la platine B (par le systeme)
        ComponentPeer::DragInfo di;
        di.files.add (paths[2]);
        di.position = Point<int> ((int) ((604 + 620 + 8 + 300) * s), (int) (300 * s)); // le milieu de la platine B
        peer->handleDragMove (di);
        peer->handleDragDrop (di);
        for (int i = 0; i < 400 && p4->decks[1].getTrack() == nullptr; ++i)
            pump (50);
        check (p4->decks[1].getTrack() != nullptr && p4->decks[1].getTrack()->path == paths[2],
               "FENETRE : un morceau depose sur B s'y charge");
        ed->removeFromDesktop();
        ed.reset();
        p4.reset();
    }

    // --- v5 : + ADD TRACKS et le depot sur la table chargent une platine (avant : TRACKS seulement, la platine restait vide) ---
    {
        const File aiff = music.getChildFile ("Dialecte.aiff"); // ecrit par le bloc precedent
        const File folder = music.getChildFile ("Dossier");
        folder.deleteRecursively();
        folder.createDirectory();
        File (paths[1]).copyFileTo (folder.getChildFile ("b.wav"));
        File (paths[0]).copyFileTo (folder.getChildFile ("a.wav"));
        auto p5 = std::make_unique<mmdecks::MMDecksProcessor>();
        p5->prepareToPlay (48000, 512);
        std::unique_ptr<AudioProcessorEditor> ed (p5->createEditor());
        const float s = 0.7f;
        ed->setSize ((int) (mmdecks::MMDecksEditor::kW * s), (int) (mmdecks::MMDecksEditor::kH * s));
        ed->addToDesktop (0);
        ed->setVisible (true);
        pump (200);
        auto* peer = ed->getPeer();
        // un dossier depose sur la table : la 1re platine vide (A) prend son premier morceau
        ComponentPeer::DragInfo di;
        di.files.add (folder.getFullPathName());
        di.position = Point<int> ((int) ((604 + 300) * s), (int) (500 * s));
        peer->handleDragMove (di);
        peer->handleDragDrop (di);
        for (int i = 0; i < 400 && p5->decks[0].getTrack() == nullptr; ++i)
            pump (50);
        check (p5->decks[0].getTrack() != nullptr && p5->decks[0].getTrack()->path == folder.getChildFile ("a.wav").getFullPathName()
                   && p5->decks[0].getTrack()->waveBins() > 1000,
               "TABLE : un dossier depose charge son premier morceau sur la platine vide (A), avec sa forme d'onde");
        check (p5->librarySnapshot().size() == 2, "TABLE : tout le dossier arrive dans TRACKS");
        // + ADD TRACKS sur B : B prend le morceau choisi
        check (p5->addAndLoad ({ aiff.getFullPathName() }, 1), "+ ADD TRACKS sur B : le chargement part");
        for (int i = 0; i < 400 && p5->decks[1].getTrack() == nullptr; ++i)
            pump (50);
        check (p5->decks[1].getTrack() != nullptr && p5->decks[1].getTrack()->path == aiff.getFullPathName() && p5->decks[1].getTrack()->waveBins() > 1000,
               "+ ADD TRACKS sur B : l'AIFF est sur B, avec sa forme d'onde");
        // une platine qui joue ne se fait pas remplacer par + ADD TRACKS
        p5->decks[0].setPlaying (true);
        check (! p5->addAndLoad ({ paths[2] }, 0) && p5->decks[0].getTrack()->path == folder.getChildFile ("a.wav").getFullPathName(),
               "+ ADD TRACKS sur A qui joue : le morceau va dans TRACKS, A continue");
        p5->decks[0].setPlaying (false);
        {
            const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
            const File png = out.getChildFile ("face-v5-load.png");
            png.deleteFile();
            FileOutputStream os (png);
            PNGImageFormat().writeImageToStream (img, os);
        }
        // un fichier introuvable : l'en-tete le dit (plus de silence)
        p5->loadIntoDeck (1, music.getChildFile ("nulle-part.wav").getFullPathName());
        check (p5->deckError (1) == "FILE NOT FOUND", "fichier introuvable : FILE NOT FOUND dans l'en-tete");
        ed->removeFromDesktop();
        ed.reset();
        p5.reset();
        folder.deleteRecursively();
        aiff.deleteFile();
    }

    // --- la face ---
    setP (*proc, "pitchB", 0.5f);
    setP (*proc, "fxTime", 1 / 5.0f);
    // pour l'image : deux HOT CUES de plus sur A et une boucle de 2 mesures qui tourne
    proc->decks[0].seekSeconds (12.0);
    block();
    proc->decks[0].hotCuePress (1);
    proc->decks[0].seekSeconds (18.0);
    block();
    proc->decks[0].hotCuePress (2);
    setP (*proc, "looperBars", 1 / 3.0f);
    proc->looper.press (mmdecks::Looper::Rec);
    for (int i = 0; i < 1000 && proc->looper.getState() != mmdecks::Looper::Playing; ++i)
        block();
    for (int i = 0; i < 20; ++i)
        block();
    {
        std::unique_ptr<AudioProcessorEditor> ed (proc->createEditor());
        ed->setSize (mmdecks::MMDecksEditor::kW, mmdecks::MMDecksEditor::kH);
        for (int i = 0; i < 10; ++i)
        {
            block();
            pump (40);
        }
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        const File png = out.getChildFile ("face.png");
        png.deleteFile();
        FileOutputStream os (png);
        PNGImageFormat().writeImageToStream (img, os);
        check (png.getSize() > 10000, "face capturee : " + png.getFullPathName());
        {
            // la meme a 2x (ecran Retina), pour les images montrees a Mika
            const auto img2 = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
            const File p2 = out.getChildFile ("face@2x.png");
            p2.deleteFile();
            FileOutputStream o2 (p2);
            PNGImageFormat().writeImageToStream (img2, o2);
        }

        ed->setSize (mmdecks::MMDecksEditor::kW * 64 / 100, mmdecks::MMDecksEditor::kH * 64 / 100);
        pump (100);
        const auto small = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        const File png2 = out.getChildFile ("face-ableton.png");
        png2.deleteFile();
        FileOutputStream os2 (png2);
        PNGImageFormat().writeImageToStream (small, os2);
    }
    proc.reset();
    recA.deleteFile(); // les enregistrements arrivent aussi dans TRACKS : on les garde jusqu'ici
    recM.deleteFile();
    std::cout << (failures == 0 ? "TOUT EST BON" : String (failures) + " ECHEC(S)") << std::endl;
    return failures == 0 ? 0 : 1;
}
