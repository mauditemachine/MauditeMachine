#pragma once
// MM-DISTO : la face du VST3 (2026-12-07). Cuir et bois de MM-ARP, knobs Moog (PNG de MM-ARP), deux VU a aiguille
// (DRIVE : ce qui attaque les circuits ; OUTPUT : la sortie), trois lampes qui chauffent avec chaque bande, l'ecran des
// bandes et du spectre. Cotes en unites logiques (1280 x 820), fenetre a l'echelle.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "PluginProcessor.h"

namespace mmdisto
{
class Face;

class MMDistoEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MMDistoEditor (MMDistoProcessor&);
    ~MMDistoEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kW = 1280, kH = 820;
    Face& getFace() { return *face; }

private:
    void timerCallback() override;
    static inline int liveEditors = 0;
    std::unique_ptr<Face> face;
    MMDistoProcessor& proc;
};
} // namespace mmdisto
