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
    // La taille a l'ouverture d'une instance neuve (Mika, 2026-12-07, capture dans Ableton : "a l'ouverture je veux
    // que ca soit cette taille" : 1319 x 845 points, soit 103 %)
    static constexpr int kOpenW = 1320;
    Face& getFace() { return *face; }

private:
    void timerCallback() override;
    bool sizeReady = false; // la taille de la fenetre n'est gardee qu'une fois la fenetre construite
    static inline int liveEditors = 0;
    std::unique_ptr<Face> face;
    MMDistoProcessor& proc;
};
} // namespace mmdisto
