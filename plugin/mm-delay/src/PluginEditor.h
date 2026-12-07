#pragma once
// MM-DELAY : la face du VST3 (2026-12-07). Cuir et bois de MM-ARP, knobs Moog (PNG de MM-ARP), l'ECHO MAP (les
// repetitions calculees et le vrai signal qui revient, cale sur le dernier coup), la platine a bobines en rendu 3D
// (assets/deck.py) qui tourne a la vitesse de la bande. Cotes en unites logiques (1280 x 820), fenetre a l'echelle.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "PluginProcessor.h"

namespace mmdelay
{
class Face;

class MMDelayEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MMDelayEditor (MMDelayProcessor&);
    ~MMDelayEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kW = 1280, kH = 820;
    Face& getFace() { return *face; }

private:
    void timerCallback() override;
    static inline int liveEditors = 0;
    std::unique_ptr<Face> face;
    MMDelayProcessor& proc;
};
} // namespace mmdelay
