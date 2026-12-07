#pragma once
// MM-DISTO : le processeur (2026-12-07). Reglages hote dans Params.h, moteur dans Engine.*, presets d'usine dans
// Presets.h. La face lit les mesures du moteur (Engine::meters) et le spectre (Engine::fifo).
#include <juce_audio_processors/juce_audio_processors.h>

#include "Engine.h"
#include "Params.h"

namespace mmdisto
{
class MMDistoProcessor : public juce::AudioProcessor
{
public:
    MMDistoProcessor();
    ~MMDistoProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    // Contourne (hote) : le signal passe tel quel mais retarde de la latence annoncee, pour rester cale
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MM-DISTO"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.2; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    Engine engine;

    // L'etat de la face, garde avec le projet
    std::atomic<int> uiBand { 0 }, editorWidth { 0 };
    juce::String presetName { "INIT" };

    // Lecture rapide d'un reglage (valeur reelle)
    float get (const juce::String& pid) const;

private:
    void fillSnapshot (Snapshot& s);
    std::vector<std::atomic<float>*> raw;
    std::unordered_map<juce::String, int> rawIndex;
    // Les reglages lus a chaque bloc, par pointeur (ni chaine ni recherche dans le fil audio)
    using P = std::atomic<float>*;
    struct BandP { P style, drive, dyn, fb, fbf, tone, level, mix, on, solo, mute; };
    struct LfoP { P rate, sync, div, shape; };
    struct SlotP { P src, dst, amt; };
    struct RawP
    {
        P in, lowcut, thump, tone, punish, highcut, steep, autoGain, mix, out, quality, bands, xo1, xo2, chmode, bal, eatk, erel, esens;
        BandP band[kBands];
        LfoP lfo[2];
        SlotP slot[kSlots];
    } rp {};
    int program = 0;
    int lastLatency = -1;
    // la ligne de retard du contournement
    std::array<std::array<float, 128>, 2> bypassRing {};
    int bypassPos = 0;
};
} // namespace mmdisto
