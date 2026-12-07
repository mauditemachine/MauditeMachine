#pragma once
// MM-DELAY : la face du VST3 (2026-12-07). Cuir et bois de MM-ARP, knobs Moog (PNG de MM-ARP), l'ECHO MAP sur toute
// la largeur (les repetitions calculees, qui s'allument quand le vrai signal arrive). Face v2 : plus de platine, tous
// les knobs en grand. Cotes en unites logiques (1280 x 820), fenetre a l'echelle.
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
    // La taille a l'ouverture d'une instance neuve : celle de MM-DISTO (Mika, 2026-12-07 : "je veux que ca s'ouvre
    // quand meme dans une bonne taille comme disto"), 1320 x 846 points, soit 103 %
    static constexpr int kOpenW = 1320;
    Face& getFace() { return *face; }

private:
    void timerCallback() override;
    void hideCorner();
    bool sizeReady = false; // la taille de la fenetre n'est gardee qu'une fois la fenetre construite
    static inline int liveEditors = 0;
    std::unique_ptr<Face> face;
    MMDelayProcessor& proc;
};
} // namespace mmdelay
