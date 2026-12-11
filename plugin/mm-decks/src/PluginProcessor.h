#pragma once
// MM-DECKS en VST3 (2026-11-28, Mika : "fais [MM-DECKS] en vst plat avec exactement le meme design que je peux importer
// directement dans ableton et y glisser deposer des tracks pour que je puisse les mixer").
// Un effet audio stereo. Depuis la v3 (2026-11-28, Mika : "MIX doit avoir deux faders") la table n'a plus que les
// voies A et B (les reglages "ch3*" et "ch4*") ; l'entree de la piste passe telle quelle dans le master, le sidechain
// n'est plus mixe (les reglages ch1* / ch2* restent pour les anciens projets, sans effet). La sortie = MASTER.
#include <array>
#include <atomic>
#include <map>
#include <memory>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "Deck.h"
#include "Dsp.h"
#include "Looper.h"

namespace mmdecks
{
struct LibItem
{
    juce::String path, title, sub;
    double bpm = 0, lengthSec = 0, firstBeat = 0;
    juce::String key;
    bool analysed = false, played = false;
};

class Recorder
{
public:
    explicit Recorder (juce::TimeSliceThread& t) : thread (t) {}
    ~Recorder() { stop(); }
    bool start (const juce::File& f, double sr);
    juce::File stop(); // rend le fichier ecrit
    bool isRecording() const { return active.load() != nullptr; }
    double elapsedSec() const { return isRecording() ? (juce::Time::currentTimeMillis() - started.load()) / 1000.0 : 0.0; }
    juce::File currentFile() const { return file; }
    void write (const float* L, const float* R, int n);

private:
    juce::TimeSliceThread& thread;
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> writer;
    juce::CriticalSection lock;
    std::atomic<juce::AudioFormatWriter::ThreadedWriter*> active { nullptr };
    juce::File file;
    std::atomic<juce::int64> started { 0 };
};

class MMDecksProcessor : public juce::AudioProcessor
{
public:
    MMDecksProcessor();
    ~MMDecksProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "MM-DECKS"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    std::array<Deck, 2> decks;

    // --- la face (fil des messages) ---
    static juce::StringArray audioExtensions();
    void addToLibrary (const juce::StringArray& paths);
    void loadIntoDeck (int deck, const juce::String& path);
    // v5 : + ADD TRACKS ou un depot (Mika : "Toujours pas de waveforme quand on load une track !") : les morceaux vont
    // dans TRACKS et la platine prend le premier (un dossier : son premier morceau), sauf si elle joue (evenIfPlaying :
    // un depot sur la platine elle-meme la remplace toujours). Rend vrai si un chargement part.
    bool addAndLoad (const juce::StringArray& paths, int deck, bool evenIfPlaying = false);
    static juce::String firstAudioIn (const juce::StringArray& paths);
    // le journal des chargements (~/Library/Logs/MM-DECKS/MM-DECKS.log sur Mac) : de quoi comprendre un "ca ne charge pas"
    void log (const juce::String& line);
    std::vector<LibItem> librarySnapshot() const;
    std::vector<LibItem> filesSnapshot() const;
    std::vector<LibItem> playlistsSnapshot() const;
    int filesCount() const;
    juce::File getFilesRoot() const { return filesRoot; }
    void setFilesRoot (const juce::File& f);
    void openPlaylist (const juce::File& m3u); // ses morceaux dans la bibliotheque
    juce::String deckError (int d) const
    {
        const juce::ScopedLock sl (libLock);
        return d >= 0 && d < 2 ? loadError[(size_t) d] : juce::String();
    }

    void toggleRecDeck (int d);
    void toggleRecMix();
    bool isRecDeck (int d) const { return recDeck[(size_t) d]->isRecording(); }
    bool isRecMix() const { return recMix->isRecording(); }
    double recDeckSec (int d) const { return recDeck[(size_t) d]->elapsedSec(); }
    double recMixSec() const { return recMix->elapsedSec(); }
    juce::File lastRecording; // le dernier fichier ecrit (REC DECK / REC MIX)
    std::atomic<int> editorWidth { 0 }; // la taille de la fenetre, gardee avec le projet
    static juce::File recordingsFolder();

    void machinesPlayPause(); // MACHINES : les deux platines ensemble
    Looper looper;
    static const int kLooperBars[4];
    // les HOT CUES de chaque morceau, gardes par chemin (et dans l'etat du projet)
    void rememberCues (int d);
    std::atomic<bool> hostSync { false }; // SYNC de la table : les platines en SYNC suivent le tempo d'Ableton

    float pitchFactor (int d) const; // 1 + pitch, SYNC compris
    double displayBpm() const { return shownBpm.load(); }
    double hostBpmValue() const { return hostBpm.load(); }
    float meter (int ch, int side) const { return meters[(size_t) ch][(size_t) side].load(); }
    float masterMeter (int side) const { return masterMeters[(size_t) side].load(); }
    float syncedPitch (int d) const { return syncPitch[(size_t) d].load(); } // le pitch impose par SYNC, en -1..1

    static constexpr double kPitchRange = 0.08; // +/- 8 %
    static const double kFxTimes[6];
    static const char* kFxTimeNames[6];

private:
    void queueAnalysis (const juce::String& path);
    void startScan();
    void applyAnalysis (const juce::String& path, double bpm, double first, const juce::String& key, double len);
    friend class LoadJob;
    friend class AnalyseJob;

    juce::AudioFormatManager formats;
    std::unique_ptr<juce::FileLogger> logger;
    juce::ThreadPool loadPool { 2 }, analysisPool { 1 };
    juce::TimeSliceThread writerThread { "MM-DECKS rec" };
    std::array<std::unique_ptr<Recorder>, 2> recDeck;
    std::unique_ptr<Recorder> recMix;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);

    mutable juce::CriticalSection libLock;
    std::vector<LibItem> library, files, playlists;
    juce::File filesRoot;
    std::array<juce::String, 2> loadError;
    std::array<juce::String, 2> deckPaths;
    std::array<double, 2> restorePos { { 0, 0 } };
    std::map<juce::String, std::array<double, Deck::kHotCues>> cueMemory; // sous libLock
    std::array<juce::CriticalSection, 2> deckLoadLock;
    std::atomic<int> scanGeneration { 0 };

    double sr = 44100;
    int maxBlock = 512;
    juce::AudioBuffer<float> work; // 4 voies x 2 canaux
    std::array<ChannelStrip, 4> strips;
    FxRack fx;
    std::array<std::array<std::atomic<float>, 2>, 4> meters {};
    std::array<std::atomic<float>, 2> masterMeters {};
    std::array<std::atomic<float>, 2> syncPitch {};
    std::atomic<double> hostBpm { 120 }, shownBpm { 120 };
    double hostPpq = 0;
    bool hostPlaying = false;

    struct P
    {
        std::array<std::atomic<float>*, 4> gain {}, hi {}, mid {}, low {}, filter {}, fader {};
        std::array<std::atomic<float>*, 7> fx {};
        std::atomic<float>* master = nullptr;
        std::atomic<float>* fxTime = nullptr;
        std::atomic<float>* fxTo = nullptr;
        std::array<std::atomic<float>*, 2> pitch {};
        std::atomic<float>* looperBars = nullptr;
        std::atomic<float>* looperLevel = nullptr;
    } p;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MMDecksProcessor)
};
} // namespace mmdecks
