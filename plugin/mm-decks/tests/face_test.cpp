// MM-DECKS : le banc sans hote. Fabrique des morceaux de test (kick a un tempo connu, accord connu), les charge comme
// Ableton le ferait (glisser-deposer = addToLibrary + loadIntoDeck), verifie le tempo et la tonalite trouves, le son
// des platines et de chaque effet (pas de NaN, pas d'emballement), puis capture la face en PNG.
//   mmdecks_face_test <dossier de sortie>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "../src/PluginEditor.h"
#include "../src/PluginProcessor.h"

using namespace juce;

namespace
{
int failures = 0;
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
    }

    // --- la face ---
    setP (*proc, "pitchB", 0.5f);
    setP (*proc, "fxTime", 1 / 5.0f);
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

        ed->setSize (mmdecks::MMDecksEditor::kW * 64 / 100, mmdecks::MMDecksEditor::kH * 64 / 100);
        pump (100);
        const auto small = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        const File png2 = out.getChildFile ("face-ableton.png");
        png2.deleteFile();
        FileOutputStream os2 (png2);
        PNGImageFormat().writeImageToStream (small, os2);
    }
    proc.reset();
    std::cout << (failures == 0 ? "TOUT EST BON" : String (failures) + " ECHEC(S)") << std::endl;
    return failures == 0 ? 0 : 1;
}
