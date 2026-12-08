#pragma once
// MM-COMP : la face du VST3 (2026-12-07). Cuir et bois de MM-ARP, knobs Moog (PNG de MM-ARP), deux VU a aiguille
// (GAIN REDUCTION ; LEVEL en entree ou en sortie), l'ecran du haut (historique + courbe de transfert) et quatre pages :
// COMP, SIDECHAIN, DRUM (2026-12-08), MIDI. Cotes en unites logiques (1280 x 820), fenetre a l'echelle.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "PluginProcessor.h"

namespace mmcomp
{
class Face;

class MMCompEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MMCompEditor (MMCompProcessor&);
    ~MMCompEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kW = 1280, kH = 820;
    // La taille a l'ouverture d'une instance neuve : la meme que MM-DISTO (Mika, 2026-12-07 : 1320 points, 103 %)
    static constexpr int kOpenW = 1320;
    Face& getFace() { return *face; }

private:
    void timerCallback() override;
    bool sizeReady = false; // la taille de la fenetre n'est gardee qu'une fois la fenetre construite
    static inline int liveEditors = 0;
    std::unique_ptr<Face> face;
    MMCompProcessor& proc;
};
} // namespace mmcomp
