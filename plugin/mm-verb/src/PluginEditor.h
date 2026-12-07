#pragma once
// MM-VERB : la face du VST3 (2026-12-07). Cuir et bois de MM-ARP, knobs Moog (PNG de MM-ARP), l'ecran SPACE sur toute la
// largeur (la queue calculee et le vrai signal qui decroit dessus ; la decroissance par bande). Cotes en unites logiques
// (1280 x 820), fenetre a l'echelle, ouverte a 1320 de large comme MM-DISTO.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "PluginProcessor.h"

namespace mmverb
{
class Face;

class MMVerbEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MMVerbEditor (MMVerbProcessor&);
    ~MMVerbEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kW = 1280, kH = 820;
    // La taille a l'ouverture d'une instance neuve : celle de MM-DISTO, 1320 x 846 points
    static constexpr int kOpenW = 1320;
    Face& getFace() { return *face; }

private:
    void timerCallback() override;
    void hideCorner();
    bool sizeReady = false; // la taille de la fenetre n'est gardee qu'une fois la fenetre construite
    static inline int liveEditors = 0;
    std::unique_ptr<Face> face;
    MMVerbProcessor& proc;
};
} // namespace mmverb
