#pragma once
// MM-COMP : le processeur (2026-12-07). Reglages hote dans Params.h (tous automatisables), moteur dans Engine.*,
// presets d'usine dans Presets.h. Entree MIDI : MIDI LEARN (un CC par reglage, n'importe quel canal), garde avec le
// projet. Bus de sidechain stereo (ou mono) pour l'entree externe.
#include <juce_audio_processors/juce_audio_processors.h>

#include "Engine.h"
#include "Params.h"

namespace mmcomp
{
class MMCompProcessor : public juce::AudioProcessor
{
public:
    MMCompProcessor();
    ~MMCompProcessor() override = default;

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

    const juce::String getName() const override { return "MM-COMP"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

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
    std::atomic<int> uiPage { 0 }, editorWidth { 0 }, vuMode { 1 }; // vuMode : 0 = entree, 1 = sortie
    juce::String presetName { "INIT" };

    float get (const juce::String& pid) const;
    // Les reglages dans l'ordre de l'hote (MIDI LEARN les designe par leur rang)
    const std::vector<juce::RangedAudioParameter*>& params() const { return plist; }
    int indexOf (const juce::String& pid) const;

    // --- MIDI LEARN (fil de la face) ---
    void learn (int paramIndex);          // -1 : annule
    int learning() const { return learn_.load(); }
    void unmap (int paramIndex);          // retire le CC de ce reglage
    void unmapAll();
    int ccFor (int paramIndex) const;     // canal * 128 + CC, -1 si aucun
    std::atomic<int> lastCc { -1 }, lastCcValue { 0 }; // le dernier CC recu (canal * 128 + CC), pour la page MIDI
    std::atomic<int> mapVersion { 0 };

    Snapshot snapshot() const;

private:
    void fillSnapshot (Snapshot& s) const;
    void onCC (int ch, int cc, int value);
    std::vector<juce::RangedAudioParameter*> plist;
    std::unordered_map<juce::String, int> index;
    std::vector<std::atomic<float>*> raw;
    using P = std::atomic<float>*;
    struct RawP
    {
        P in, thresh, ratio, attack, release, autorel, knee, range, hold, makeup, autogain, mix, out, chr, color, clip;
        P detect, link, chmode, schpf, sclpf, focusf, focusg, extsc, listen, look;
        P drumon, trans, crunch, damp, boom, boomf, boomd;
    } rp {};
    std::array<std::atomic<int>, 16 * 128> ccMap;
    std::atomic<int> learn_ { -1 };
    int program = 0;
    int lastLatency = -1;
    std::array<std::array<float, 4096>, 2> bypassRing {};
    int bypassPos = 0;
};
} // namespace mmcomp
