#pragma once
// MM-FILTER : le processeur (2026-12-07). Reglages hote dans Params.h, moteur dans Engine.*, presets d'usine dans
// Presets.h. Entree principale stereo (ou mono) et un bus SIDECHAIN optionnel (l'hote y branche une autre piste).
#include <juce_audio_processors/juce_audio_processors.h>

#include "Engine.h"
#include "Params.h"

namespace mmfilter
{
class MMFilterProcessor : public juce::AudioProcessor
{
public:
    MMFilterProcessor();
    ~MMFilterProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MM-FILTER"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    Engine engine;

    std::atomic<int> editorWidth { 0 };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<bool> hostPlaying { false };
    juce::String presetName { "INIT" };

    float get (const juce::String& pid) const;
    void fillSnapshot (Snapshot& s) const;

private:
    std::unordered_map<juce::String, std::atomic<float>*> raw;
    struct RawP
    {
#define MMF_PTR(n) std::atomic<float>* n = nullptr;
        MMF_PARAMS (MMF_PTR)
#undef MMF_PTR
    } rp;
    double lastPpq = 0;
    int program = 0;
};
} // namespace mmfilter
