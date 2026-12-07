#pragma once
// MM-FILTER : la face du VST3 (2026-12-07). Cuir et bois de MM-ARP, knobs Moog (PNG de MM-ARP), l'ecran du filtre sur
// toute la largeur (la courbe, les courbes modulees L / R, le spectre de la sortie, la poignee FREQ / RES). Cotes en
// unites logiques (1200 x 720), fenetre a l'echelle, ouverte a 1200 points de large ; une instance redimensionnee garde
// sa taille (attribut d'etat winW).
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "PluginProcessor.h"

namespace mmfilter
{
class Face;

class MMFilterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MMFilterEditor (MMFilterProcessor&);
    ~MMFilterEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kW = 1200, kH = 720;
    // La taille a l'ouverture d'une instance neuve (points) : moderee, lisible
    static constexpr int kOpenW = 1200;
    Face& getFace() { return *face; }

private:
    void timerCallback() override;
    void hideCorner();
    bool sizeReady = false; // la taille de la fenetre n'est gardee qu'une fois la fenetre construite
    static inline int liveEditors = 0;
    std::unique_ptr<Face> face;
    MMFilterProcessor& proc;
};
} // namespace mmfilter
