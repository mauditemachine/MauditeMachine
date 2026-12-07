// MM-HELL, le processeur : le HELL du MM-ARP (dsp/Hell.cpp, au bit pres) en effet audio stereo seul. 22 parametres pour
// l'hote (automation, MIDI Map d'Ableton), les 24 presets d'usine en programmes, le tempo de l'hote (SYNC), la derniere
// note MIDI recue (RANGE MIDI : route une piste MIDI vers le plugin). MIX 0 : le signal passe au bit pres.
#pragma once

#include "HellPatch.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <vector>
#include <cstdint>
#include <limits>

namespace pid {
inline constexpr const char* mix = "mix";
inline constexpr const char* sync = "sync";
inline constexpr const char* note = "note";
inline constexpr const char* time = "time";
inline constexpr const char* feedback = "feedback";
inline constexpr const char* cross = "cross";
inline constexpr const char* range = "range";
inline constexpr const char* shift = "shift";
inline constexpr const char* sideband = "sideband";
inline constexpr const char* spread = "spread";
inline constexpr const char* phase = "phase";
inline constexpr const char* antiRefl = "antiRefl";
inline constexpr const char* smear = "smear";
inline constexpr const char* hp = "hp";
inline constexpr const char* lp = "lp";
inline constexpr const char* lfoShape = "lfoShape";
inline constexpr const char* lfoSync = "lfoSync";
inline constexpr const char* lfoRate = "lfoRate";
inline constexpr const char* lfoNote = "lfoNote";
inline constexpr const char* lfoAmt = "lfoAmt";
inline constexpr const char* lfoStereo = "lfoStereo";
inline constexpr const char* lfoTarget = "lfoTarget";
// v2.0 (2026-12-07)
inline constexpr const char* in = "in";
inline constexpr const char* out = "out";
inline constexpr const char* drive = "drive";
inline constexpr const char* freeze = "freeze";
inline constexpr const char* duck = "duck";
inline constexpr const char* duckRel = "duckRel";
inline constexpr const char* width = "width";
inline constexpr const char* env = "env";
} // namespace pid

// Ce que la face lit (ecrit par le fil audio)
struct HellMeters {
    std::atomic<float> cpu{0}, inPeak{0}, outPeak{0}, duck{0}, env{0}, freeze{0};
    // le dernier coup de l'entree : son numero, le compteur d'echantillons ou il est arrive (l'ECHO MAP s'allume)
    std::atomic<int> onsetCount{0};
    std::atomic<int64_t> onsetAt{0};
    std::atomic<int64_t> now{0};
    std::atomic<double> sampleRate{48000};
    // le mouille (mono) en anneau, pour le spectre de la face ; wetWritten = nombre d'echantillons ecrits
    static constexpr int kWetSize = 16384;
    std::array<std::atomic<float>, kWetSize> wet{};
    std::atomic<int64_t> wetWritten{0};
};

class MMHellProcessor final : public juce::AudioProcessor {
public:
    // La fenetre (v2.0) : un plan de 1280 x 820 mis a l'echelle, 1320 points de large a l'ouverture (la taille de
    // MM-DISTO), 50 % a 160 % ; la taille est gardee avec le projet (faceW ; l'editorW de la v1 est ignore)
    static constexpr int kCanvasW = 1280;
    static constexpr int kCanvasH = 820;
    static constexpr int kEditorDefaultW = 1320;
    static constexpr int kEditorMinW = 640;
    static constexpr int kEditorMaxW = 2048;
    static constexpr float kDefaultMix = 0.35f;

    MMHellProcessor();
    ~MMHellProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MM-HELL"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    // Les programmes : la banque d'usine (un programme regle tout sauf MIX)
    int getNumPrograms() override;
    int getCurrentProgram() override { return program_.load(); }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    /** Les reglages du moment (lus dans les parametres, n'importe quel thread). */
    mmhell::HellPatch patch() const;
    float mix() const { return raw_.mix->load(); }
    /** Charge un preset d'usine (thread du message) : tout sauf MIX ; MIX a 35 % s'il etait a 0. */
    void loadPreset(int index);
    /** Le LFO (-1..1) pour le VU, NaN quand HELL est coupe. */
    float lfo() const { return lfo_.load(std::memory_order_relaxed); }
    double bpm() const { return bpm_.load(std::memory_order_relaxed); }
    double noteHz() const { return noteHz_.load(std::memory_order_relaxed); }
    int editorWidth() const { return editorW_.load(); }
    float value(const char* id) const { return apvts.getRawParameterValue(id)->load(); }
    HellMeters meters;
    /** L'index du dernier preset charge (la face). */
    int lastProgram() const { return program_.load(); }
    void setEditorWidth(int w) { editorW_.store(juce::jlimit(kEditorMinW, kEditorMaxW, w)); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout(MMHellProcessor* self);

    struct Raw {
        std::atomic<float>*mix = nullptr, *sync = nullptr, *note = nullptr, *time = nullptr, *feedback = nullptr, *cross = nullptr, *range = nullptr,
        *shift = nullptr, *sideband = nullptr, *spread = nullptr, *phase = nullptr, *antiRefl = nullptr, *smear = nullptr, *hp = nullptr, *lp = nullptr,
        *lfoShape = nullptr, *lfoSync = nullptr, *lfoRate = nullptr, *lfoNote = nullptr, *lfoAmt = nullptr, *lfoStereo = nullptr, *lfoTarget = nullptr,
        *in = nullptr, *out = nullptr, *drive = nullptr, *freeze = nullptr, *duck = nullptr, *duckRel = nullptr, *width = nullptr, *env = nullptr;
    } raw_;

    mmarp::Hell hell_;
    std::atomic<float> lfo_{std::numeric_limits<float>::quiet_NaN()};
    std::atomic<double> bpm_{120.0};
    std::atomic<double> noteHz_{0.0};
    std::atomic<int> editorW_{kEditorDefaultW};
    std::atomic<int> program_{0};
    int64_t counter_ = 0;
    float inEnvFast_ = 0, inEnvSlow_ = 0, outGain_ = 1;
    int sinceOnset_ = 1 << 30;
    std::vector<float> wetTmp_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MMHellProcessor)
};
