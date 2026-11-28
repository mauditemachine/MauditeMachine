#pragma once
// MM-DECKS : la face du VST3, plate, dessinee au trait d'apres l'image de MM-DECKS du site (DECK A, MIXER, DECK B).
// Toutes les cotes sont celles de l'image de reference (2000 de large) ; la fenetre se met a l'echelle.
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

    static constexpr int kW = 2000, kH = 945;

private:
    void timerCallback() override;
    std::unique_ptr<Face> face;
    MMDecksProcessor& proc;
};
} // namespace mmdecks
