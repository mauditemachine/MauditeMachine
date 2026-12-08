#pragma once
// MM-DELAY : le processeur (2026-12-07). Reglages hote dans Params.h, moteur dans Engine.*, presets d'usine dans
// Presets.h. La face lit les mesures du moteur (Engine::meters) : les temps reels, les transitoires et l'enveloppe du wet.
#include <juce_audio_processors/juce_audio_processors.h>

#include "Engine.h"
#include "Params.h"

namespace mmdelay
{
class MMDelayProcessor : public juce::AudioProcessor
{
public:
    MMDelayProcessor();
    ~MMDelayProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MM-DELAY"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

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
    std::atomic<double> hostPpq { 0.0 }; // la position de l'hote en temps, a la fin du dernier bloc
    juce::String presetName { "INIT" };

    float get (const juce::String& pid) const;
    void fillSnapshot (Snapshot& s) const;

private:
    std::vector<std::atomic<float>*> raw;
    std::unordered_map<juce::String, int> rawIndex;
    using P = std::atomic<float>*;
    struct RawP
    {
        P sync, link, timel, timer, divl, divr, offset, mode, head1, head2, head3, engine, fb, drive, wow, flutter, diffuse, pitch, reverse,
            freeze, lowcut, highcut, duck, duckrel, modrate, moddepth, in, mix, width, out, wetonly;
    } rp {};
    int program = 0;
};
} // namespace mmdelay
