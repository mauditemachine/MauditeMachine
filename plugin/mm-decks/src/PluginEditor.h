#pragma once
// MM-DECKS : la face du VST3 (DECK A, MIXER, DECK B), en alu brosse noir. Toutes les cotes sont en unites logiques
// (1828 x 945) ; la fenetre se met a l'echelle et s'ouvre a la taille de l'ecran (v3, 2026-11-28).
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "PluginProcessor.h"

namespace mmdecks
{
class Face;

class MMDecksEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit MMDecksEditor (MMDecksProcessor&);
    ~MMDecksEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragMove (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

    static constexpr int kW = 1828, kH = 945;

private:
    void timerCallback() override;
    static inline int liveEditors = 0; // les fenetres ouvertes (fil des messages)
    std::unique_ptr<Face> face;
    MMDecksProcessor& proc;
};
} // namespace mmdecks
