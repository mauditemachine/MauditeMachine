// MM-HELL v2.0, la face (2026-12-07, Mika : "je veux qu'il soit ameliore, vraiment realiste et fonctionnalites").
// Refaite sur le modele de MM-DISTO et MM-DELAY : cuir de MM-ARP en relief, joues de bois coupees net, creux des
// sections, vis, knobs Moog et selecteurs en rendu (PNG de MM-DECKS), inverseurs chrome de MM-ARP, ecrans noirs
// enfonces. JUCE natif (pas de WebView). Cotes en unites logiques (1280 x 820), fenetre a l'echelle, 1320 points de
// large a l'ouverture (la taille de MM-DISTO).
//   en-tete : MAUDITE MACHINE, MM-HELL, la banque (< nom >, menu par categories), le tempo et la note MIDI, CPU ;
//   SPIRAL MAP (toute la largeur) : chaque repetition, sa hauteur (Hz) et son niveau, calcules depuis les reglages ET
//   le LFO / l'enveloppe du moment ; chaque colonne s'allume quand le vrai signal y revient ; glisser = SHIFT ;
//   DELAY (TIME, FEEDBACK, SYNC, CROSS) ; FREQUENCY SHIFTER (RANGE, le gros SHIFT et son echelle, SIDEBAND, PHASE,
//   SPREAD, ANTI REFL) ; OUTPUT (MIX, INPUT, OUTPUT, FREEZE) ;
//   IN THE LOOP (HIGH-PASS, LOW-PASS, SMEAR, DRIVE) ; LFO (l'ecran du LFO, SHAPE, RATE, AMOUNT, SYNC, STEREO, TARGET) ;
//   DYNAMICS (DUCK, RELEASE, ENV -> SHIFT, WIDTH).
#pragma once

#include "PluginProcessor.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

namespace mmhell {
class Face;
}

class MMHellEditor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit MMHellEditor(MMHellProcessor&);
    ~MMHellEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    static constexpr int kW = MMHellProcessor::kCanvasW, kH = MMHellProcessor::kCanvasH;
    static constexpr int kOpenW = MMHellProcessor::kEditorDefaultW;
    mmhell::Face& getFace() { return *face; }

private:
    void timerCallback() override;
    void hideCorner();
    static inline int liveEditors = 0;
    bool sizeReady = false;
    std::unique_ptr<mmhell::Face> face;
    MMHellProcessor& proc;
};

// Le banc : faire tourner la face sans fenetre, regler l'echelle de capture, survoler un point
namespace mmhell {
void faceTick(MMHellEditor&, int n);
void faceSetCaptureScale(MMHellEditor&, float s);
void faceHover(MMHellEditor&, float x, float y);
void faceSetMapStyle(MMHellEditor&, int style); // 0 points, 1 A spectre, 2 B cometes, 3 C tire-bouchon
juce::Image faceMapSnapshot(MMHellEditor&, float scale);
} // namespace mmhell
