#pragma once
// MM-VERB : le processeur (2026-12-07). Reglages hote dans Params.h, moteur dans Engine.*, presets d'usine dans
// Presets.h. La face lit les mesures du moteur (Engine::meters) : pre-delay reel, transitoires, enveloppe du wet.
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "Engine.h"
#include "Params.h"

namespace mmverb
{
class MMVerbProcessor : public juce::AudioProcessor
{
public:
    MMVerbProcessor();
    ~MMVerbProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MM-VERB"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 40.0; }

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

    // l'IR de l'utilisateur : lue sur le fil de la face (ou au chargement du projet), puis donnee au moteur
    bool loadIrFile (const juce::File& f, juce::String* error = nullptr);
    juce::String irPath, irName;
    std::atomic<float> irSeconds { 0 }, irRt { 0 };
    std::atomic<int> irCount { 0 }; // change a chaque IR chargee (la face redessine)

    float get (const juce::String& pid) const;
    void fillSnapshot (Snapshot& s) const;

private:
    std::unordered_map<juce::String, std::atomic<float>*> raw;
    using P = std::atomic<float>*;
    struct RawP
    {
        P space, era, decay, size, presync, predelay, prediv, early, diffusion, bloom, bassmult, xover, damp, lowcut, highcut, moddepth,
            modrate, shimmer, shimpitch, freeze, duck, duckrel, gate, in, mix, width, out, wetonly, drive, drivetype, decaysync, decaydiv, eqfreq, eqgain, eqtilt, blackhole, duckext;
    } rp {};
    int program = 0;
};
} // namespace mmverb
