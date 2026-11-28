#include "PluginEditor.h"

#include "Analysis.h"
#include "Art.h"
#include "FontData.h"

namespace mmdecks
{
using namespace juce;

namespace
{
// Les cotes sont celles de l'image de reference ; le haut de la face est a y = 85 de l'image
constexpr float OY = 85.0f;
constexpr float kDeckX[2] = { 16.0f, 1402.0f };
constexpr float kDeckW = 580.0f;
constexpr float kMixX = 604.0f, kMixW = 790.0f;
constexpr float kPanelTop = 92.0f, kPanelBottom = 1022.0f;
constexpr float kChX[4] = { 720.0f, 848.0f, 976.0f, 1104.0f };
constexpr float kRowLabelY[5] = { 355.0f, 424.0f, 512.0f, 602.0f, 694.0f };

namespace col
{
const Colour bg (0xff0b0b0b), panel (0xff252321), panelDark (0xff1b1a18), edge (0xff353330);
const Colour cream (0xffece6da), creamDim (0xffbdb7ab), grey (0xff8f8a82), greyDark (0xff5d5954);
const Colour orange (0xffe8772a), orangeHot (0xffe2541b), yellow (0xffe2c43a);
const Colour screen (0xff050505), row (0xff070707), pill (0xff131313), pillEdge (0xff3b3b3b);
const Colour pad (0xff2a221d), padTop (0xff3a2f28);
} // namespace col

Typeface::Ptr typeface (int weight)
{
    static Typeface::Ptr tf[3];
    const int i = weight >= 700 ? 2 : weight >= 600 ? 1 : 0;
    if (tf[i] == nullptr)
    {
        if (i == 2) tf[i] = Typeface::createSystemTypefaceFor (FontData::SFProDisplayBold_otf, FontData::SFProDisplayBold_otfSize);
        if (i == 1) tf[i] = Typeface::createSystemTypefaceFor (FontData::SFProDisplaySemibold_otf, FontData::SFProDisplaySemibold_otfSize);
        if (i == 0) tf[i] = Typeface::createSystemTypefaceFor (FontData::SFProDisplayMedium_otf, FontData::SFProDisplayMedium_otfSize);
    }
    return tf[i];
}

Font font (float size, int weight = 700, float tracking = 0.0f)
{
    return Font (FontOptions (typeface (weight)).withHeight (size)).withExtraKerningFactor (tracking);
}

// Un texte centre verticalement sur cy ; just : gauche, centre ou droite sur x
void text (Graphics& g, const String& s, float x, float cy, float size, int weight, Colour c, Justification just = Justification::centredLeft,
           float tracking = 0.0f, bool italic = false)
{
    const Font f = font (size, weight, tracking);
    GlyphArrangement ga;
    ga.addLineOfText (f, s, 0, 0);
    const float w = ga.getBoundingBox (0, -1, true).getWidth();
    float x0 = x;
    if (just.testFlags (Justification::horizontallyCentred)) x0 = x - w / 2;
    if (just.testFlags (Justification::right)) x0 = x - w;
    const float base = cy + f.getAscent() * 0.36f; // la hauteur de capitale ~0.72 de l'ascendante
    Graphics::ScopedSaveState ss (g);
    g.setColour (c);
    AffineTransform tr = AffineTransform::translation (x0, base);
    if (italic)
        tr = AffineTransform::shear (-0.2f, 0.0f).followedBy (tr);
    Path p;
    ga.createPath (p);
    g.fillPath (p, tr);
}

float textWidth (const String& s, float size, int weight, float tracking = 0.0f)
{
    GlyphArrangement ga;
    ga.addLineOfText (font (size, weight, tracking), s, 0, 0);
    return ga.getBoundingBox (0, -1, true).getWidth();
}

String fitText (const String& s, float maxW, float size, int weight, float tracking = 0)
{
    if (textWidth (s, size, weight, tracking) <= maxW)
        return s;
    String t = s;
    while (t.length() > 1 && textWidth (t + "...", size, weight, tracking) > maxW)
        t = t.dropLastCharacters (1);
    return t.trimEnd() + "...";
}

// Pixels par unite logique pour les images des matieres (fixe par Face avant chaque dessin)
float gS = 2.0f;

void screw (Graphics& g, float cx, float cy) { art::draw (g, "screw.png", { cx - 8, cy - 8, 16, 16 }, gS); }

// Le logotype (public/logo/mauditemachine-logotype.svg) dans la boite (x, y, h)
void logo (Graphics& g, float x, float y, float h, Colour c)
{
    Path p;
    p.startNewSubPath (0, 599.955f);
    p.lineTo (0, 0.016f);
    p.lineTo (416.43f, 0.016f);
    p.closeSubPath();
    p.startNewSubPath (1891, 0.016f);
    p.lineTo (1891, 1612);
    p.lineTo (1153.71f, 1612);
    p.lineTo (1153.71f, 1208.3f);
    p.lineTo (903.402f, 1612);
    p.lineTo (0, 1612);
    p.lineTo (0, 1516.68f);
    p.lineTo (987.598f, 0);
    p.closeSubPath();
    const float s = h / 1612.0f;
    g.setColour (c);
    g.fillPath (p, AffineTransform::scale (s).translated (x, y));
}

// Le crochet sous une rangee de pads : un trait, ses deux bouts releves, le nom au centre dans une coupure
void bracket (Graphics& g, float x0, float x1, float y, const String& label, float size = 10.5f)
{
    const float w = textWidth (label, size, 700, 0.22f) + 22;
    const float mid = (x0 + x1) / 2;
    g.setColour (Colour (0xff8a857c));
    g.fillRect (x0, y, mid - w / 2 - x0, 1.2f);
    g.fillRect (mid + w / 2, y, x1 - mid - w / 2, 1.2f);
    g.fillRect (x0, y - 6, 1.2f, 7.2f);
    g.fillRect (x1 - 1.2f, y - 6, 1.2f, 7.2f);
    text (g, label, mid, y + 0.5f, size, 700, Colour (0xffd8d2c6), Justification::horizontallyCentred, 0.22f);
}

// Un pad en caoutchouc (rendu par render.py a la taille de chaque usage) ; lit 0..1 l'allume, orange ou rouge
void pad (Graphics& g, Rectangle<float> r, float lit, Colour litColour = col::orange)
{
    String kind = "pad";
    float bw = 100, bh = 30;
    if (r.getWidth() < 90)
    {
        if (r.getHeight() <= 24) { kind = "padwide"; bw = 60; bh = 22; }
        else if (r.getHeight() <= 29) { kind = "padsm"; bw = 44; bh = 28; }
        else { kind = "padsq"; bw = 48; bh = 36; }
    }
    const auto box = r.expanded (8.0f * r.getWidth() / bw, 8.0f * r.getHeight() / bh);
    art::draw (g, kind + "-off.png", box, gS);
    if (lit > 0.01f)
        art::draw (g, kind + (litColour.getRed() > 200 && litColour.getGreen() < 90 ? "-red.png" : "-on.png"), box, gS, jlimit (0.0f, 1.0f, lit));
}

void pill (Graphics& g, Rectangle<float> r, const String& s, Colour edge, float edgeW = 1.3f, Colour txt = col::cream)
{
    g.setColour (col::pill);
    g.fillRoundedRectangle (r, r.getHeight() / 2);
    g.setColour (edge);
    g.drawRoundedRectangle (r.reduced (edgeW / 2), r.getHeight() / 2, edgeW);
    text (g, s, r.getCentreX(), r.getCentreY(), 15.5f, 500, txt, Justification::horizontallyCentred, 0.06f);
}

// L'ombre douce sous un bouton (fixe : la lumiere vient d'en haut a gauche)
void knobShadow (Graphics& g, float cx, float cy, float r)
{
    const float rr = r * 1.22f;
    const float sx = cx + r * 0.06f, sy = cy + r * 0.14f;
    ColourGradient grad (Colour (0x9a000000), sx, sy, Colour (0x00000000), sx + rr, sy, true);
    grad.addColour (0.72, Colour (0x55000000));
    g.setGradientFill (grad);
    g.fillEllipse (sx - rr, sy - rr, 2 * rr, 2 * rr);
}

// Un knob Moog (le k1 de MM-ARP, le PNG de Mika qui tourne en entier) : v 0..1 sur 270 degres ; r = rayon du disque
void knob (Graphics& g, float cx, float cy, float r, float v, bool orange = false, bool = true)
{
    const float a = MathConstants<float>::pi * (-0.75f + 1.5f * v);
    knobShadow (g, cx, cy, r);
    // k1.png : 288 px, disque de rayon 120 autour de (142.1, 143.5), son repere d'origine a 30,3 degres
    art::drawRotated (g, orange ? "k1-orange.png" : "k1.png", cx, cy, 288.0f * r / 120.0f, 142.1f, 143.5f, a - degreesToRadians (30.3f), gS);
}

// Le petit knob Moog (k3) : le corps tourne, le capuchon de metal reste fixe
void knobSmall (Graphics& g, float cx, float cy, float r, float v)
{
    const float a = MathConstants<float>::pi * (-0.75f + 1.5f * v);
    knobShadow (g, cx, cy, r);
    const float w = 256.0f * r / 110.0f;
    art::drawRotated (g, "k3.png", cx, cy, w, 129.83f, 128.52f, a, gS);
    art::drawRotated (g, "k3-cap.png", cx, cy, w, 129.83f, 128.52f, 0.0f, gS);
}

// Le selecteur Moog (sel) : la poignee tourne vers 'angle', le capuchon reste fixe
void selector (Graphics& g, float cx, float cy, float r, float angle)
{
    knobShadow (g, cx, cy, r * 0.9f);
    const float w = 384.0f * r / 172.83f;
    art::drawRotated (g, "sel.png", cx, cy, w, 190.36f, 190.16f, angle - degreesToRadians (59.65f), gS);
    art::drawRotated (g, "sel-cap.png", cx, cy, w, 190.36f, 190.16f, 0.0f, gS);
}

// Les graduations autour d'un knob (sur la plaque, dessinees une fois)
void knobScale (Graphics& g, float cx, float cy, float r, bool centre = false)
{
    for (int i = 0; i <= 10; ++i)
    {
        const float a = MathConstants<float>::pi * (-0.75f + 0.15f * (float) i);
        const bool ends = i == 0 || i == 10, major = ends || (centre && i == 5);
        const float r0 = r + 3.5f, r1 = r + (ends ? 10.0f : 7.0f); // le haut reste court : l'etiquette est juste au-dessus
        g.setColour (major ? Colour (0xffb9b3a8) : Colour (0xff77726a));
        g.drawLine (cx + r0 * std::sin (a), cy - r0 * std::cos (a), cx + r1 * std::sin (a), cy - r1 * std::cos (a), major ? 1.5f : 1.1f);
    }
}

// Une fente de fader ou de pitch creusee dans la plaque
void slot (Graphics& g, float cx, float top, float bottom)
{
    const Rectangle<float> r (cx - 6.5f, top, 13.0f, bottom - top);
    g.setColour (Colour (0x40ffffff)); // l'arete basse prend la lumiere
    g.fillRoundedRectangle (r.translated (0, 1.2f), 4);
    g.setColour (Colour (0xff050505));
    g.fillRoundedRectangle (r, 4);
    g.setGradientFill (ColourGradient (Colour (0xff000000), r.getX(), r.getY(), Colour (0xff1c1b1a), r.getX(), r.getY() + 14, false));
    g.fillRoundedRectangle (r.reduced (1.2f), 3);
    g.setColour (Colour (0xff0b0b0b));
    g.fillRect (r.getCentreX() - 1.5f, r.getY() + 8, 3.0f, r.getHeight() - 16);
}

// Un creux dans la plaque (ecran, fenetre des crete-metres) : l'arete basse eclairee, le fond noir
void recess (Graphics& g, Rectangle<float> r, float rad)
{
    g.setColour (Colour (0x30ffffff));
    g.drawRoundedRectangle (r.translated (0, 1.0f).expanded (0.6f), rad, 1.1f);
    g.setColour (Colour (0xff080808));
    g.fillRoundedRectangle (r, rad);
    g.setGradientFill (ColourGradient (Colour (0xcc000000), r.getX(), r.getY(), Colour (0x00000000), r.getX(), r.getY() + 7, false));
    g.fillRoundedRectangle (r, rad);
}

// Un bouton rond en caoutchouc dans sa bague chromee (round.png : rayon 44, 10 de marge)
void roundButton (Graphics& g, Point<float> c, float r)
{
    const float s = 108.0f * r / 44.0f;
    art::draw (g, "round.png", { c.x - s / 2, c.y - s / 2, s, s }, gS);
}

// L'anneau de LED dans le caoutchouc d'un bouton rond (level 0..1), avec sa lueur
void ledRing (Graphics& g, Point<float> c, float r, Colour colour, float level)
{
    const float rr = r * 0.86f - 4.5f;
    if (level <= 0.01f)
    {
        g.setColour (colour.withAlpha (0.22f).interpolatedWith (Colour (0xff201c18), 0.5f));
        g.drawEllipse (c.x - rr, c.y - rr, 2 * rr, 2 * rr, 2.6f);
        return;
    }
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (colour.withAlpha (0.09f * level));
        g.drawEllipse (c.x - rr, c.y - rr, 2 * rr, 2 * rr, 2.6f + i * 3.5f);
    }
    g.setColour (colour.withAlpha (0.35f + 0.65f * level));
    g.drawEllipse (c.x - rr, c.y - rr, 2 * rr, 2 * rr, 2.6f);
    g.setColour (Colours::white.withAlpha (0.35f * level));
    g.drawEllipse (c.x - rr, c.y - rr, 2 * rr, 2 * rr, 0.8f);
}

// Un segment de crete-metre : une petite lentille, eteinte ou allumee avec sa lueur
void led (Graphics& g, Rectangle<float> r, Colour c, bool on)
{
    if (! on)
    {
        g.setGradientFill (ColourGradient (Colour (0xff24262b), r.getX(), r.getY(), Colour (0xff15161a), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 1.5f);
        g.setColour (Colour (0x14ffffff));
        g.fillRect (r.getX() + 1.5f, r.getY() + 1, r.getWidth() - 3, 1.2f);
        return;
    }
    g.setColour (c.withAlpha (0.16f));
    g.fillRoundedRectangle (r.expanded (3.5f), 4);
    g.setGradientFill (ColourGradient (c.brighter (0.35f), r.getCentreX(), r.getY(), c.darker (0.15f), r.getCentreX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 1.5f);
    g.setColour (Colours::white.withAlpha (0.45f));
    g.fillRect (r.getX() + 1.5f, r.getY() + 1, r.getWidth() - 3, 1.2f);
}

// Le bouchon de fader (fader.png : 58 x 26 et 8 de marge pour l'ombre)
void faderCap (Graphics& g, float cx, float cy, float w = 58, float h = 26)
{
    const Rectangle<float> r (cx - w / 2, cy - h / 2, w, h);
    art::draw (g, "fader.png", r.expanded (8.0f * w / 58.0f, 8.0f * h / 26.0f), gS);
}

String lengthText (double s)
{
    const int t = (int) std::lround (std::max (0.0, s));
    return String (t / 60) + ":" + String (t % 60).paddedLeft ('0', 2);
}
} // namespace

// ==================================================================================================================

class Face : public Component, private TextEditor::Listener
{
public:
    explicit Face (MMDecksProcessor& p) : proc (p)
    {
        setSize (MMDecksEditor::kW, MMDecksEditor::kH);
        for (int d = 0; d < 2; ++d)
        {
            auto& s = search[(size_t) d];
            s.setMultiLine (false);
            s.setTextToShowWhenEmpty ("Search Maudite Machine tracks", Colour (0xff77736c));
            s.setFont (font (15.0f, 500));
            s.setColour (TextEditor::backgroundColourId, Colours::transparentBlack);
            s.setColour (TextEditor::outlineColourId, Colours::transparentBlack);
            s.setColour (TextEditor::focusedOutlineColourId, Colours::transparentBlack);
            s.setColour (TextEditor::textColourId, col::cream);
            s.setColour (TextEditor::highlightColourId, col::orange.withAlpha (0.4f));
            s.setColour (CaretComponent::caretColourId, col::orange);
            s.setIndents (12, 6);
            s.setBounds (searchBox (d).reduced (2).toNearestInt());
            s.addListener (this);
            s.onTextChange = [this, d] { scroll[(size_t) d] = 0; repaint(); };
            addAndMakeVisible (s);
        }
        setWantsKeyboardFocus (true);
    }

    // --- geometrie (coordonnees de l'image : y avec OY) ---
    static Rectangle<float> R (float x, float y, float w, float h) { return { x, y - OY, w, h }; }
    static float X (int d, float dx) { return kDeckX[d] + dx; }
    Rectangle<float> screenBox (int d) const { return R (X (d, 24), 132, 532, 370); }
    Rectangle<float> searchBox (int d) const { return R (X (d, 40), 219, 500, 28); }
    Rectangle<float> listBox (int d) const { return R (X (d, 26), 254, 528, 244); }
    static constexpr float kRowH = 48.8f;
    Rectangle<float> tabPill (int d, int tab) const
    {
        switch (tab)
        {
            case 0: return R (X (d, 56), 146, 86, 27);
            case 1: return R (X (d, 148), 146, 100, 27);
            case 2: return R (X (d, 52), 182, 108, 27);
            case 3: return R (X (d, 166), 182, 104, 27);
            case 4: return R (X (d, 398), 146, 74, 27); // KEYS
            case 5: return R (X (d, 478), 146, 76, 27); // DONE
            default: return R (X (d, 398), 182, 156, 27); // + ADD : des morceaux ou des dossiers
        }
    }
    static Point<float> padCentre (int d, int row, int i) { return { X (d, 140 + i * 115.0f), (row == 0 ? 542.0f : 620.0f) - OY }; }
    static Rectangle<float> padRect (int d, int row, int i)
    {
        const auto c = padCentre (d, row, i);
        return { c.x - 50, c.y - 15, 100, 30 };
    }
    static Rectangle<float> bendPad (int d, int i) { return R (X (d, 46 + i * 54.0f), 676, 48, 36); }
    static Point<float> cueC (int d) { return { X (d, 82), 797 - OY }; }
    static Point<float> playC (int d) { return { X (d, 70), 928 - OY }; }
    static Point<float> jogC (int d) { return { X (d, 272), 826 - OY }; }
    static float pitchX (int d) { return X (d, 501); }
    static constexpr float kPitchTop = 690 - OY, kPitchBot = 896 - OY;
    static Rectangle<float> pitchPad (int d, int i) { return R (X (d, 428 + i * 56.0f), 940, 50, 32); }

    static Rectangle<float> timeBtn (int i) { return R (1028 + i * 50.5f, 175, 44, 28); }
    static Point<float> fxKnobC (int i) { return { 712 + i * 80.2f, 274 - OY }; }
    static Point<float> fxToC() { return { 1275, 268 - OY }; }
    static constexpr float kFaderTop = 800 - OY, kFaderBot = 975 - OY;
    static float faderX (int c) { return kChX[c] - 14; }
    static Point<float> masterC() { return { 1250, 394 - OY }; }
    static Point<float> machinesC() { return { 1230, 931 - OY }; }
    static Point<float> syncC() { return { 1313, 931 - OY }; }
    static Rectangle<float> addDeckBtn() { return R (1180, 96, 60, 22); }
    static float knobY (int row) { const float y[5] = { 389, 466, 554, 645, 732 }; return y[row] - OY; }
    static float knobR (int row) { const float r[5] = { 24, 31, 31, 31, 26 }; return r[row]; }
    static const char* knobParam (int row) { const char* n[5] = { "gain", "hi", "mid", "low", "filter" }; return n[row]; }

    float pv (const String& id) const
    {
        if (auto* prm = proc.apvts.getParameter (id))
            return prm->getValue();
        return 0;
    }

    // --- dessin ---
    void paint (Graphics& g) override
    {
        if (background.isNull() || bgScale != currentScale())
            renderBackground();
        gS = bgScale;
        g.drawImage (background, getLocalBounds().toFloat());
        for (int d = 0; d < 2; ++d)
            paintDeck (g, d);
        paintMixer (g);
        if (dropHighlight >= 0)
        {
            const auto r = dropHighlight == 2 ? R (kMixX, kPanelTop, kMixW, kPanelBottom - kPanelTop) : R (kDeckX[dropHighlight], kPanelTop, kDeckW, kPanelBottom - kPanelTop);
            g.setColour (col::orange.withAlpha (0.10f));
            g.fillRoundedRectangle (r, 8);
            g.setColour (col::orange);
            g.drawRoundedRectangle (r.reduced (2), 8, 3);
            text (g, dropHighlight == 2 ? "ADD TO TRACKS" : (dropHighlight == 0 ? "LOAD DECK A" : "LOAD DECK B"), r.getCentreX(), r.getCentreY(), 30, 700,
                  col::orange, Justification::horizontallyCentred, 0.2f);
        }
    }

    float currentScale() const
    {
        const float t = std::sqrt (std::abs (getTransform().getDeterminant()));
        float disp = 1.0f;
        if (auto* top = getTopLevelComponent())
            if (auto* peer = top->getPeer())
                disp = (float) peer->getPlatformScaleFactor();
        if (auto* dsp = Desktop::getInstance().getDisplays().getPrimaryDisplay())
            disp = jmax (disp, (float) dsp->scale);
        return jmax (0.25f, t * disp);
    }

    // Tout ce qui ne bouge pas, une fois par taille de fenetre
    void renderBackground()
    {
        bgScale = currentScale();
        background = Image (Image::ARGB, roundToInt (getWidth() * bgScale), roundToInt (getHeight() * bgScale), true);
        Graphics g (background);
        g.addTransform (AffineTransform::scale (bgScale));
        g.fillAll (col::bg);
        gS = bgScale;
        // la table sous les plaques : un noir mat, un peu plus clair au centre
        g.setGradientFill (ColourGradient (Colour (0xff171615), (float) getWidth() / 2, (float) getHeight() * 0.4f, Colour (0xff060606), 0, (float) getHeight(), true));
        g.fillAll();
        // une plaque d'aluminium brosse (render.py), son ombre portee, ses aretes
        auto panelFill = [&] (Rectangle<float> r, const char* img) {
            for (int i = 6; i >= 1; --i)
            {
                g.setColour (Colour (0x16000000));
                g.fillRoundedRectangle (r.translated (0, 3.0f + i * 1.6f).expanded ((float) i * 1.8f), 8.0f + i * 1.8f);
            }
            {
                Graphics::ScopedSaveState ss (g);
                Path clip;
                clip.addRoundedRectangle (r, 7);
                g.reduceClipRegion (clip);
                art::draw (g, img, r, gS);
            }
            g.setColour (Colour (0xff070707));
            g.drawRoundedRectangle (r.expanded (0.7f), 7.5f, 1.4f);
        };
        for (int d = 0; d < 2; ++d)
        {
            const auto pr = R (kDeckX[d], kPanelTop, kDeckW, kPanelBottom - kPanelTop);
            panelFill (pr, "panel-deck.jpg");
            screw (g, X (d, 14), 105 - OY);
            screw (g, X (d, kDeckW - 14), 105 - OY);
            screw (g, X (d, 14), 1008 - OY);
            screw (g, X (d, kDeckW - 14), 1008 - OY);
            text (g, d == 0 ? "DECK A" : "DECK B", X (d, 46), 110 - OY, 26, 700, Colour (0xffe3ddd1), Justification::centredLeft, 0.26f);
            logo (g, X (d, 520), 97 - OY, 27, Colour (0xffd6d0c4));
            // l'ecran
            const auto sb = screenBox (d);
            recess (g, sb.expanded (7), 7);
            g.setColour (Colour (0xff0d0d0c));
            g.fillRoundedRectangle (sb.expanded (6), 6);
            g.setColour (col::screen);
            g.fillRoundedRectangle (sb, 3);
            text (g, d == 0 ? "A" : "B", X (d, 38), 159 - OY, 21, 700, col::orange, Justification::centredLeft, 0, true);
            // la recherche
            const auto se = searchBox (d);
            g.setColour (Colour (0xff141414));
            g.fillRoundedRectangle (se, 6);
            g.setColour (Colour (0xff3a3a3a));
            g.drawRoundedRectangle (se.reduced (0.6f), 6, 1.2f);
            // les etiquettes des pads
            const char* top[4] = { "SMPL", "REC DECK", "REC MIX", "PLAY" };
            for (int i = 0; i < 4; ++i)
            {
                const auto c = padCentre (d, 0, i);
                text (g, top[i], c.x, 514 - OY, 10, 700, (i == 1 || i == 2) ? col::orange : Colour (0xffcfc9bd), Justification::horizontallyCentred, 0.22f);
            }
            bracket (g, X (d, 88), X (d, 538), 578 - OY, "SAMPLER");
            const char* nums[4] = { "1", "2", "4", "8" };
            for (int i = 0; i < 4; ++i)
                text (g, nums[i], padCentre (d, 1, i).x, 592 - OY, 10.5f, 700, Colour (0xffd8d2c6), Justification::horizontallyCentred);
            bracket (g, X (d, 80), X (d, 530), 656 - OY, "LOOP");
            text (g, "-", X (d, 66), 733 - OY, 16, 700, Colour (0xffd8d2c6), Justification::horizontallyCentred);
            text (g, "BEND", X (d, 98), 732 - OY, 9.5f, 700, Colour (0xffbdb7ab), Justification::horizontallyCentred, 0.2f, true);
            text (g, "+", X (d, 130), 733 - OY, 16, 700, Colour (0xffd8d2c6), Justification::horizontallyCentred);
            text (g, "TOUCH CENTER TO SYNC", X (d, 262), 970 - OY, 9.5f, 600, Colour (0xff8f8a82), Justification::horizontallyCentred, 0.2f);
            text (g, "PITCH", X (d, 484), 922 - OY, 12, 700, col::orange, Justification::horizontallyCentred, 0.2f);
            text (g, "-", X (d, 453), 999 - OY, 22, 700, col::cream, Justification::horizontallyCentred);
            text (g, "+", X (d, 509), 999 - OY, 22, 700, col::cream, Justification::horizontallyCentred);
            // la fente du pitch et ses graduations
            const float px = pitchX (d);
            slot (g, px, kPitchTop - 12, kPitchBot + 12);
            for (int i = 0; i <= 16; ++i)
            {
                const float y = kPitchTop + (kPitchBot - kPitchTop) * i / 16.0f;
                const bool longT = i % 4 == 0;
                g.setColour (Colour (0xff8a857c));
                g.fillRect (px + 22, y, longT ? 30.0f : 16.0f, 1.3f);
            }
            // le CUE, PLAY (caoutchouc dans leur bague chromee) et le plateau (sans ce qui tourne)
            roundButton (g, cueC (d), 43);
            roundButton (g, playC (d), 41);
            text (g, "CUE", cueC (d).x, cueC (d).y, 14, 700, col::orange, Justification::horizontallyCentred, 0.12f);
            {
                const auto c = playC (d);
                Path tri;
                tri.addTriangle (c.x - 11, c.y - 8, c.x - 11, c.y + 8, c.x + 1, c.y);
                g.setColour (col::cream);
                g.fillPath (tri);
                g.fillRect (c.x + 3.5f, c.y - 8, 2.6f, 16.0f);
                g.fillRect (c.x + 8.5f, c.y - 8, 2.6f, 16.0f);
            }
            const auto j = jogC (d);
            art::draw (g, "jog.png", { j.x - 126, j.y - 126, 252, 252 }, gS);
            art::draw (g, "jog-center.png", { j.x - 60, j.y - 60, 120, 120 }, gS);
        }
        // la table
        {
            const auto pr = R (kMixX, kPanelTop, kMixW, kPanelBottom - kPanelTop);
            panelFill (pr, "panel-mixer.jpg");
            screw (g, kMixX + 14, 105 - OY);
            screw (g, kMixX + kMixW - 14, 105 - OY);
            screw (g, kMixX + 14, 1008 - OY);
            screw (g, kMixX + kMixW - 14, 1008 - OY);
            text (g, "MIXER", 680, 110 - OY, 26, 700, Colour (0xffe3ddd1), Justification::centredLeft, 0.26f);
            text (g, "4 CHANNEL DJ MIXER", 812, 113 - OY, 9, 600, Colour (0xff8f8a82), Justification::centredLeft, 0.22f);
            text (g, "ADD DECK", 1084, 110 - OY, 13.5f, 700, col::orange, Justification::centredLeft, 0.24f);
            logo (g, 1266, 96 - OY, 29, Colour (0xffd6d0c4));
            // l'ecran des effets
            const auto eb = R (668, 134, 354, 92);
            g.setColour (Colour (0xff0e0e0d));
            g.fillRoundedRectangle (eb, 4);
            g.setColour (col::screen);
            g.fillRoundedRectangle (eb.reduced (8), 2);
            text (g, "EFFECTS", 692, 180 - OY, 19, 700, Colour (0xfff4f0e8));
            text (g, "TIME", 1171, 166 - OY, 10, 700, Colour (0xffbdb7ab), Justification::horizontallyCentred, 0.22f);
            for (int i = 0; i < 6; ++i)
                text (g, MMDecksProcessor::kFxTimeNames[i], timeBtn (i).getCentreX(), 217 - OY, 9.5f, 700, Colour (0xffbdb7ab), Justification::horizontallyCentred, 0.1f);
            const char* fxn[7] = { "OVERDRIVE", "CRUSH", "CHORUS", "FLANGER", "TRANS", "DUB ECHO", "REVERB" };
            for (int i = 0; i < 7; ++i)
                text (g, fxn[i], fxKnobC (i).x, 246 - OY, 8.5f, 700, Colour (0xffbdb7ab), Justification::horizontallyCentred, 0.18f);
            bracket (g, 690, 1222, 313 - OY, "EFFECTS", 10);
            // FX TO
            const auto ft = fxToC();
            const char* tl[5] = { "1", "2", "3", "4", "ALL" };
            // les reperes du selecteur, places comme sur l'image
            const Point<float> tp[5] = { { 1231, 258 }, { 1273, 233 }, { 1318, 258 }, { 1311, 306 }, { 1238, 307 } };
            for (int i = 0; i < 5; ++i)
                text (g, tl[i], tp[i].x, tp[i].y - OY, i == 4 ? 10.0f : 10.5f, 700, i == 4 ? col::orange : Colour (0xffd8d2c6),
                      Justification::horizontallyCentred, 0.1f);
            text (g, "FX TO", ft.x + 4, 316 - OY, 9.5f, 700, Colour (0xffbdb7ab), Justification::horizontallyCentred, 0.18f);
            // les voies
            const char* names[4] = { "RYTM", "ARP", "A", "B" };
            const char* rowNames[5] = { "GAIN", "HI", "MID", "LOW", "FILTER" };
            for (int c = 0; c < 4; ++c)
            {
                const float cx = kChX[c];
                const float wNum = textWidth (String (c + 1), 22, 700);
                const float wName = textWidth (names[c], 11.5f, 700, 0.2f);
                const float x0 = cx - (wNum + 9 + wName) / 2;
                text (g, String (c + 1), x0, 334 - OY, 22, 700, Colour (0xffe3ddd1));
                text (g, names[c], x0 + wNum + 9, 335 - OY, 11.5f, 700, col::orange, Justification::centredLeft, 0.2f);
                for (int r = 0; r < 5; ++r)
                    text (g, rowNames[r], cx, kRowLabelY[r] - OY, 8.5f, 700, Colour (0xffc9c3b7), Justification::horizontallyCentred, 0.18f);
                // le fader : fente et graduations
                const float fx = faderX (c);
                slot (g, fx, kFaderTop - 12, kFaderBot + 12);
                for (int r = 0; r < 5; ++r)
                    knobScale (g, cx, knobY (r), knobR (r), r >= 1);
                // les fenetres des crete-metres
                recess (g, Rectangle<float> (cx + 56 - 9, (728 - OY) - 16 * 20.5f + 3, 18, 16 * 20.5f + 3), 3);
                for (int i = 0; i <= 10; ++i)
                {
                    const float y = kFaderTop + (kFaderBot - kFaderTop) * i / 10.0f;
                    g.setColour (Colour (0xff8a857c));
                    g.fillRect (fx - 50, y, (i % 5 == 0) ? 26.0f : 15.0f, 1.3f);
                }
            }
            text (g, "M", 1250, 334 - OY, 22, 700, Colour (0xffe3ddd1), Justification::horizontallyCentred);
            knobScale (g, masterC().x, masterC().y, 27);
            recess (g, Rectangle<float> (1240 - 10, (826 - OY) - 18 * 19.5f + 2, 48, 18 * 19.5f + 3), 3);
            for (int i = 0; i < 7; ++i)
                knobScale (g, fxKnobC (i).x, fxKnobC (i).y, 21);
            recess (g, R (668, 134, 354, 92).expanded (2), 6);
            roundButton (g, machinesC(), 34);
            roundButton (g, syncC(), 30);
            text (g, "MASTER", 1250, 357 - OY, 8.5f, 700, Colour (0xffc9c3b7), Justification::horizontallyCentred, 0.18f);
            text (g, "MACHINES", machinesC().x, 872 - OY, 11.5f, 700, col::orange, Justification::horizontallyCentred, 0.2f);
            text (g, "SYNC", syncC().x, 872 - OY, 11.5f, 700, col::orange, Justification::horizontallyCentred, 0.2f);
        }
    }

    static float fxToAngle (int idx) // 0..3 = voies 1..4, 4 = ALL
    {
        const float deg[5] = { -67.5f, 0.0f, 67.5f, 135.0f, -135.0f };
        return deg[idx] * MathConstants<float>::pi / 180.0f;
    }

    std::vector<LibItem> itemsFor (int d) const
    {
        std::vector<LibItem> src;
        const int tab = tabs[(size_t) d];
        if (tab == 2)
            src = proc.filesSnapshot();
        else if (tab == 3)
            src = proc.playlistsSnapshot();
        else
        {
            for (auto& it : proc.librarySnapshot())
                if ((tab == 1) == (it.lengthSec >= 20 * 60))
                    src.push_back (it);
        }
        const String q = search[(size_t) d].getText().trim();
        String otherKey;
        if (auto ot = proc.decks[(size_t) (1 - d)].getTrack())
            otherKey = ot->key;
        std::vector<LibItem> out;
        for (auto& it : src)
        {
            if (q.isNotEmpty() && ! it.title.containsIgnoreCase (q) && ! it.sub.containsIgnoreCase (q))
                continue;
            if (keysOn[(size_t) d] && otherKey.isNotEmpty() && tab < 2 && ! camelotCompatible (it.key.toStdString(), otherKey.toStdString()))
                continue;
            if (doneOn[(size_t) d] && it.played && tab < 2)
                continue;
            out.push_back (it);
        }
        return out;
    }

    void paintDeck (Graphics& g, int d)
    {
        auto& deck = proc.decks[(size_t) d];
        auto t = deck.getTrack();
        // en-tete : DIGITAL DECK, ou le morceau charge et son temps restant
        {
            const float x = X (d, 46) + textWidth (d == 0 ? "DECK A" : "DECK B", 26, 700, 0.26f) + 40;
            String s = "DIGITAL DECK";
            Colour c (0xff8f8a82);
            if (deck.isLoading())
            {
                s = "LOADING...";
                c = col::orange;
            }
            else if (proc.deckError (d).isNotEmpty())
            {
                s = proc.deckError (d);
                c = col::orange;
            }
            else if (t != nullptr)
            {
                s = fitText (t->title.toUpperCase(), 210, 9, 600, 0.22f) + "   -" + lengthText (t->lengthSec() - deck.getPositionSec());
                c = Colour (0xffbdb7ab);
            }
            text (g, s, x, 113 - OY, 9, 600, c, Justification::centredLeft, 0.22f);
        }
        // onglets
        const String names[7] = { "TRACKS", "MIXTAPES", "FILES " + String (proc.filesCount()), "PLAYLISTS", "KEYS", "DONE", "+  ADD TRACKS" };
        for (int i = 0; i < 7; ++i)
        {
            Colour edge = col::pillEdge;
            float w = 1.3f;
            if (i < 4 && tabs[(size_t) d] == i) { edge = Colour (0xffd2cdc3); w = 1.6f; }
            if (i == 4 && keysOn[(size_t) d]) { edge = col::orange; w = 1.6f; }
            if (i == 5) { edge = col::orange; w = doneOn[(size_t) d] ? 2.4f : 1.4f; }
            if (i == 6) { edge = col::orange.withAlpha (0.8f); w = 1.4f; }
            pill (g, tabPill (d, i), names[i], edge, w);
        }
        // la liste
        const auto lb = listBox (d);
        auto items = itemsFor (d);
        const int visible = (int) (lb.getHeight() / kRowH) + 1;
        const int maxScroll = jmax (0, (int) items.size() - (visible - 1));
        scroll[(size_t) d] = jlimit (0, maxScroll, scroll[(size_t) d]);
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (lb.toNearestInt());
        if (items.empty())
        {
            const int tab = tabs[(size_t) d];
            text (g, tab == 2 ? "NO AUDIO FILES IN " + proc.getFilesRoot().getFileName().toUpperCase() + "  -  CLICK FILES TO PICK A FOLDER"
                              : (tab == 3 ? "NO PLAYLISTS (.M3U) IN THE FILES FOLDER" : "CLICK HERE OR DROP FILES TO ADD TRACKS OR FOLDERS"),
                  lb.getCentreX(), lb.getCentreY(), 11, 700, Colour (0xff6d6963), Justification::horizontallyCentred, 0.2f);
        }
        for (int i = 0; i < visible; ++i)
        {
            const int idx = scroll[(size_t) d] + i;
            if (idx >= (int) items.size())
                break;
            const auto& it = items[(size_t) idx];
            const float y = lb.getY() + i * kRowH;
            const Rectangle<float> row (lb.getX(), y, lb.getWidth(), kRowH - 1.5f);
            const bool loaded = t != nullptr && t->path == it.path;
            const bool sel = selected[(size_t) d] == it.path;
            g.setColour (sel ? Colour (0xff17140f) : col::row);
            g.fillRect (row);
            g.setColour (Colour (0xff1e1e1d));
            g.fillRect (row.getX(), row.getBottom(), row.getWidth(), 1.5f);
            if (loaded)
            {
                g.setColour (col::orange);
                g.fillRect (row.getX(), row.getY() + 6, 3.0f, row.getHeight() - 12);
            }
            const float alpha = it.played && ! loaded ? 0.55f : 1.0f;
            text (g, fitText (it.title, 320, 16.5f, 700), row.getX() + 22, y + 16, 16.5f, 700, (loaded ? col::orange : Colour (0xfff2eee6)).withAlpha (alpha),
                  Justification::centredLeft, 0, true);
            text (g, fitText (it.sub, 320, 13, 500), row.getX() + 20, y + 34, 13, 500, Colour (0xffa29d94).withAlpha (alpha));
            if (it.bpm > 0)
                text (g, String (roundToInt (it.bpm)), row.getX() + 418, y + 22, 17.5f, 700, Colour (0xfff2eee6).withAlpha (alpha), Justification::right);
            else if (! it.analysed && tabs[(size_t) d] < 2)
                text (g, "...", row.getX() + 418, y + 22, 15, 700, Colour (0xff6d6963), Justification::right);
            if (it.key.isNotEmpty())
                text (g, it.key, row.getX() + 430, y + 23, 13, 500, Colour (0xff8f8a82).withAlpha (alpha));
            // + et sc
            const float px = row.getX() + 474, py = y + 22;
            g.setColour (Colour (0xfff2eee6));
            g.fillRect (px - 7.5f, py - 0.8f, 15.0f, 1.6f);
            g.fillRect (px - 0.8f, py - 7.5f, 1.6f, 15.0f);
            text (g, "sc", row.getX() + 498, py, 15, 700, Colour (0xfff2eee6));
        }
        if ((int) items.size() > visible - 1)
        {
            const float frac = (float) (visible - 1) / (float) items.size();
            const float h = jmax (20.0f, lb.getHeight() * frac);
            const float y = lb.getY() + (lb.getHeight() - h) * (maxScroll > 0 ? scroll[(size_t) d] / (float) maxScroll : 0.0f);
            g.setColour (Colour (0x55ffffff));
            g.fillRoundedRectangle (lb.getRight() - 4, y, 3, h, 1.5f);
        }
    }

    void paintDeckControls (Graphics& g, int d)
    {
        auto& deck = proc.decks[(size_t) d];
        auto t = deck.getTrack();
        const double now = Time::getMillisecondCounterHiRes() * 0.001;
        const float blink = (float) (0.55 + 0.45 * std::sin (now * 6.0));
        pad (g, padRect (d, 0, 0), deck.hasSample() ? 0.55f : 0.0f);
        pad (g, padRect (d, 0, 1), proc.isRecDeck (d) ? blink : 0.0f, Colour (0xffd8331f));
        pad (g, padRect (d, 0, 2), proc.isRecMix() ? blink : 0.0f, Colour (0xffd8331f));
        pad (g, padRect (d, 0, 3), deck.isSamplePlaying() ? 1.0f : 0.0f);
        const int loops[4] = { 1, 2, 4, 8 };
        for (int i = 0; i < 4; ++i)
            pad (g, padRect (d, 1, i), deck.activeLoopBeats() == loops[i] ? 1.0f : 0.0f);
        pad (g, bendPad (d, 0), deck.getBend() < 0 ? 1.0f : 0.0f);
        pad (g, bendPad (d, 1), deck.getBend() > 0 ? 1.0f : 0.0f);
        pad (g, pitchPad (d, 0), pitchHeld == d * 2 ? 1.0f : 0.0f);
        pad (g, pitchPad (d, 1), pitchHeld == d * 2 + 1 ? 1.0f : 0.0f);
        // les anneaux de LED du CUE et de PLAY
        ledRing (g, playC (d), 41, col::orange, deck.isPlaying() ? 1.0f : 0.0f);
        ledRing (g, cueC (d), 43, col::orange, t != nullptr && ! deck.isPlaying() ? blink : 0.0f);
        // le plateau qui tourne : les billes dans leur gorge, le repere
        const auto j = jogC (d);
        const float rot = (float) (deck.getPositionSec() / 1.8 * MathConstants<double>::twoPi);
        for (int i = 0; i < 16; ++i)
        {
            const float a = rot + MathConstants<float>::twoPi * i / 16.0f;
            const float cx = j.x + 73 * std::sin (a), cy = j.y - 73 * std::cos (a);
            art::draw (g, "ball.png", { cx - 16, cy - 16, 32, 32 }, gS);
        }
        {
            const float a = rot + MathConstants<float>::pi / 16.0f;
            Path m;
            m.addRoundedRectangle (-2.2f, -97.0f, 4.4f, 12.0f, 1.5f);
            g.setColour (Colour (0xfff2eee6).withAlpha (0.85f));
            g.fillPath (m, AffineTransform::rotation (a).translated (j.x, j.y));
        }
        // l'avancement : une lueur orange dans la fente entre la bague et le plateau
        if (t != nullptr && t->lengthSec() > 0)
        {
            const float frac = (float) jlimit (0.0, 1.0, deck.getPositionSec() / t->lengthSec());
            Path arc;
            arc.addCentredArc (j.x, j.y, 101.0f, 101.0f, 0, 0, MathConstants<float>::twoPi * frac, true);
            g.setColour (col::orange.withAlpha (0.25f));
            g.strokePath (arc, PathStrokeType (5.0f));
            g.setColour (col::orange);
            g.strokePath (arc, PathStrokeType (2.2f));
        }
        // le centre (verre noir) : SYNC
        const bool sync = deck.isSyncOn();
        if (sync)
        {
            g.setGradientFill (ColourGradient (col::orange.withAlpha (0.22f), j.x, j.y, col::orange.withAlpha (0.0f), j.x + 42, j.y, true));
            g.fillEllipse (j.x - 42, j.y - 42, 84, 84);
        }
        text (g, "SYNC", j.x, j.y, 15, 700, sync ? col::orange : Colour (0xff6f6b65), Justification::horizontallyCentred, 0.02f, true);
        if (t != nullptr && t->bpm > 0)
        {
            const double bpm = t->bpm * proc.pitchFactor (d);
            text (g, String (bpm, 1), j.x, j.y + 22, 9.5f, 700, Colour (0xff8f8a82), Justification::horizontallyCentred, 0.1f);
        }
        // le pitch
        const float pitch = deck.isSyncOn() ? jlimit (-1.0f, 1.0f, proc.syncedPitch (d)) : proc.apvts.getRawParameterValue (d == 0 ? "pitchA" : "pitchB")->load();
        const float py = jmap (pitch, -1.0f, 1.0f, kPitchTop, kPitchBot);
        const float px = pitchX (d);
        g.setColour (std::abs (pitch) < 0.004f ? col::yellow : Colour (0xff4a4227));
        g.fillRoundedRectangle (px - 43, (792 - OY) - 3.5f, 8, 7, 1.0f);
        faderCap (g, px, py, 56, 25);
        if (std::abs (pitch) > 0.004f)
        {
            const String s = (pitch > 0 ? "+" : "") + String (pitch * MMDecksProcessor::kPitchRange * 100.0, 2) + "%";
            text (g, s, px - 34, py, 9, 700, col::orange, Justification::right, 0.05f);
        }
    }

    void paintMixer (Graphics& g)
    {
        for (int d = 0; d < 2; ++d)
            paintDeckControls (g, d);
        // ADD DECK (pour la ressemblance : une platine de plus n'existe pas dans le plugin)
        pad (g, addDeckBtn(), 0.0f);
        // l'ecran des effets
        const int ti = jlimit (0, 5, roundToInt (pv ("fxTime") * 5.0f));
        {
            const float bx = 1000;
            const String bpm = String (proc.displayBpm(), 1);
            const float wb = textWidth ("BPM", 9.5f, 700, 0.05f);
            const float wv = textWidth (bpm, 18.5f, 700);
            text (g, "BPM", bx, 181 - OY, 9.5f, 700, Colour (0xff8f8a82), Justification::right, 0.05f);
            text (g, bpm, bx - wb - 6, 180 - OY, 18.5f, 700, Colour (0xfff4f0e8), Justification::right);
            const float xt = bx - wb - 6 - wv - 16;
            const float wt = textWidth (MMDecksProcessor::kFxTimeNames[ti], 18.5f, 700);
            text (g, MMDecksProcessor::kFxTimeNames[ti], xt, 180 - OY, 18.5f, 700, col::orange, Justification::right);
            text (g, "TIME", xt - wt - 6, 181 - OY, 9.5f, 700, Colour (0xff8f8a82), Justification::right, 0.05f);
        }
        for (int i = 0; i < 6; ++i)
            pad (g, timeBtn (i), i == ti ? 1.0f : 0.0f);
        for (int i = 0; i < 7; ++i)
            knobSmall (g, fxKnobC (i).x, fxKnobC (i).y, 21, pv ("fx" + String (i)));
        {
            const int to = jlimit (0, 4, roundToInt (pv ("fxTo") * 4.0f));
            const auto c = fxToC();
            selector (g, c.x, c.y, 30, fxToAngle (to));
        }
        for (int c = 0; c < 4; ++c)
        {
            for (int r = 0; r < 5; ++r)
                knob (g, kChX[c], knobY (r), knobR (r), pv ("ch" + String (c + 1) + knobParam (r)), r == 4);
            // le crete-metre
            const float lvl = meterLevel[(size_t) c];
            const float mx = kChX[c] + 56;
            for (int s = 0; s < 16; ++s)
            {
                const float y = (728 - OY) - (s + 1) * 20.5f + 6;
                const float thr = (float) s / 16.0f;
                const bool on = lvl > thr + 0.001f;
                const Colour onC = s >= 14 ? Colour (0xffe2412a) : (s >= 11 ? col::orange : Colour (0xffe9e2cf));
                led (g, { mx - 6, y, 12, 14 }, onC, on);
            }
            faderCap (g, faderX (c), jmap (pv ("ch" + String (c + 1) + "fader"), 1.0f, 0.0f, kFaderTop, kFaderBot));
        }
        knob (g, masterC().x, masterC().y, 27, pv ("master"));
        for (int s = 0; s < 2; ++s)
        {
            const float lvl = masterLevel[(size_t) s];
            const float mx = 1240.0f + s * 28.0f;
            for (int i = 0; i < 18; ++i)
            {
                const float y = (826 - OY) - (i + 1) * 19.5f + 5;
                const bool on = lvl > (float) i / 18.0f + 0.001f;
                const Colour onC = i >= 16 ? Colour (0xffe2412a) : (i >= 12 ? col::orange : Colour (0xffe9e2cf));
                led (g, { mx - 6.5f, y, 13, 14 }, onC, on);
            }
        }
        // MACHINES et SYNC : les boutons ronds (sur la plaque), leurs anneaux de LED et leurs signes
        {
            const auto m = machinesC();
            const bool any = proc.decks[0].isPlaying() || proc.decks[1].isPlaying();
            ledRing (g, m, 34, Colour (0xffd9bd34), any ? 1.0f : 0.0f);
            Path tri;
            tri.addTriangle (m.x - 9, m.y - 6.5f, m.x - 9, m.y + 6.5f, m.x + 1, m.y);
            g.setColour (col::cream);
            g.fillPath (tri);
            g.fillRect (m.x + 3, m.y - 6.5f, 2.2f, 13.0f);
            g.fillRect (m.x + 7, m.y - 6.5f, 2.2f, 13.0f);
            const auto s = syncC();
            ledRing (g, s, 30, col::orange, proc.hostSync ? 1.0f : 0.0f);
            text (g, "SYNC", s.x, s.y, 8.5f, 700, proc.hostSync ? col::orange : col::cream, Justification::horizontallyCentred, 0.12f);
        }
    }

    // --- crete-metres, chute douce ---
    void tick()
    {
        for (int c = 0; c < 4; ++c)
        {
            const float pk = jmax (proc.meter (c, 0), proc.meter (c, 1));
            const float v = pk <= 0.0f ? 0.0f : jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (pk) + 48.0f) / 51.0f);
            meterLevel[(size_t) c] = jmax (v, meterLevel[(size_t) c] - 0.035f);
        }
        for (int s = 0; s < 2; ++s)
        {
            const float pk = proc.masterMeter (s);
            const float v = pk <= 0.0f ? 0.0f : jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (pk) + 48.0f) / 51.0f);
            masterLevel[(size_t) s] = jmax (v, masterLevel[(size_t) s] - 0.035f);
        }
        repaint();
    }

    // --- souris ---
    enum class Hit { None, Knob, Fader, Pitch, Jog, JogCentre, Cue, Bend, PitchPad, List, Tab, Pad, Time, FxTo, Machines, Sync, Play, Scrollbar };
    struct Target
    {
        Hit type = Hit::None;
        String param;
        int deck = -1, index = -1;
        float startValue = 0, startY = 0, startAngle = 0, grabOffset = 0;
    };

    static bool inCircle (Point<float> p, Point<float> c, float r) { return p.getDistanceFrom (c) <= r; }

    Target findTarget (Point<float> p) const
    {
        Target t;
        for (int d = 0; d < 2; ++d)
        {
            for (int i = 0; i < 7; ++i)
                if (tabPill (d, i).contains (p)) { t.type = Hit::Tab; t.deck = d; t.index = i; return t; }
            if (listBox (d).contains (p)) { t.type = Hit::List; t.deck = d; return t; }
            for (int row = 0; row < 2; ++row)
                for (int i = 0; i < 4; ++i)
                    if (padRect (d, row, i).expanded (3).contains (p)) { t.type = Hit::Pad; t.deck = d; t.index = row * 4 + i; return t; }
            for (int i = 0; i < 2; ++i)
                if (bendPad (d, i).expanded (3).contains (p)) { t.type = Hit::Bend; t.deck = d; t.index = i; return t; }
            for (int i = 0; i < 2; ++i)
                if (pitchPad (d, i).expanded (3).contains (p)) { t.type = Hit::PitchPad; t.deck = d; t.index = i; return t; }
            if (inCircle (p, cueC (d), 44)) { t.type = Hit::Cue; t.deck = d; return t; }
            if (inCircle (p, playC (d), 42)) { t.type = Hit::Play; t.deck = d; return t; }
            if (inCircle (p, jogC (d), 46)) { t.type = Hit::JogCentre; t.deck = d; return t; }
            if (inCircle (p, jogC (d), 112)) { t.type = Hit::Jog; t.deck = d; return t; }
            if (Rectangle<float> (pitchX (d) - 32, kPitchTop - 16, 64, kPitchBot - kPitchTop + 32).contains (p))
            {
                t.type = Hit::Pitch; t.deck = d; t.param = d == 0 ? "pitchA" : "pitchB"; return t;
            }
        }
        for (int i = 0; i < 6; ++i)
            if (timeBtn (i).expanded (3).contains (p)) { t.type = Hit::Time; t.index = i; return t; }
        for (int i = 0; i < 7; ++i)
            if (inCircle (p, fxKnobC (i), 26)) { t.type = Hit::Knob; t.param = "fx" + String (i); return t; }
        if (inCircle (p, fxToC(), 36)) { t.type = Hit::FxTo; t.param = "fxTo"; return t; }
        if (inCircle (p, masterC(), 32)) { t.type = Hit::Knob; t.param = "master"; return t; }
        if (inCircle (p, machinesC(), 34)) { t.type = Hit::Machines; return t; }
        if (inCircle (p, syncC(), 30)) { t.type = Hit::Sync; return t; }
        for (int c = 0; c < 4; ++c)
        {
            for (int r = 0; r < 5; ++r)
                if (inCircle (p, { kChX[c], knobY (r) }, knobR (r) + 5)) { t.type = Hit::Knob; t.param = "ch" + String (c + 1) + knobParam (r); return t; }
            if (Rectangle<float> (faderX (c) - 32, kFaderTop - 16, 64, kFaderBot - kFaderTop + 32).contains (p))
            {
                t.type = Hit::Fader; t.param = "ch" + String (c + 1) + "fader"; t.index = c; return t;
            }
        }
        return t;
    }

    void setParam (const String& id, float v)
    {
        if (auto* prm = proc.apvts.getParameter (id))
            prm->setValueNotifyingHost (jlimit (0.0f, 1.0f, v));
    }
    void beginGesture (const String& id) { if (auto* prm = proc.apvts.getParameter (id)) prm->beginChangeGesture(); }
    void endGesture (const String& id) { if (auto* prm = proc.apvts.getParameter (id)) prm->endChangeGesture(); }

    float angleOf (Point<float> p, Point<float> c) const { return std::atan2 (p.x - c.x, -(p.y - c.y)); }

    void mouseDown (const MouseEvent& e) override
    {
        grabKeyboardFocus();
        const auto p = e.position;
        drag = findTarget (p);
        auto& t = drag;
        if (t.param.isNotEmpty() && (t.type == Hit::Knob || t.type == Hit::Fader || t.type == Hit::Pitch || t.type == Hit::FxTo))
        {
            if (e.mods.isPopupMenu() || e.getNumberOfClicks() > 1)
            {
                if (auto* prm = proc.apvts.getParameter (t.param))
                {
                    prm->beginChangeGesture();
                    prm->setValueNotifyingHost (prm->getDefaultValue());
                    prm->endChangeGesture();
                }
                drag = {};
                return;
            }
            beginGesture (t.param);
            t.startValue = pv (t.param);
            t.startY = p.y;
            if (t.type == Hit::Fader)
                t.grabOffset = p.y - jmap (t.startValue, 1.0f, 0.0f, kFaderTop, kFaderBot);
            if (t.type == Hit::Pitch)
            {
                auto& deck = proc.decks[(size_t) t.deck];
                if (deck.isSyncOn())
                {
                    deck.setSync (false); // toucher le pitch sort du SYNC (comme une platine)
                    setParam (t.param, (jlimit (-1.0f, 1.0f, proc.syncedPitch (t.deck)) + 1.0f) / 2.0f);
                    t.startValue = pv (t.param);
                }
                t.grabOffset = p.y - jmap (t.startValue, 0.0f, 1.0f, kPitchTop, kPitchBot);
            }
            return;
        }
        if (t.deck >= 0)
            lastDeck = t.deck;
        auto& deck = proc.decks[(size_t) jmax (0, t.deck)];
        switch (t.type)
        {
            case Hit::Play: deck.togglePlay(); break;
            case Hit::Cue: deck.cueDown(); break;
            case Hit::Bend: deck.setBend (t.index == 0 ? -1 : 1); break;
            case Hit::PitchPad:
            {
                pitchHeld = t.deck * 2 + t.index;
                if (deck.isSyncOn())
                    break;
                const String id = t.deck == 0 ? "pitchA" : "pitchB";
                beginGesture (id);
                // un pas : 0,05 % de tempo
                setParam (id, pv (id) + (t.index == 0 ? -1.0f : 1.0f) * (0.0005f / (float) MMDecksProcessor::kPitchRange) / 2.0f);
                endGesture (id);
                break;
            }
            case Hit::JogCentre: break; // au relachement, sans glisser
            case Hit::Jog:
                deck.jogTouch (true);
                t.startAngle = angleOf (p, jogC (t.deck));
                break;
            case Hit::Pad:
            {
                const int row = t.index / 4, i = t.index % 4;
                if (row == 0)
                {
                    if (i == 0) deck.captureSample();
                    if (i == 1) proc.toggleRecDeck (t.deck);
                    if (i == 2) proc.toggleRecMix();
                    if (i == 3) deck.playSample();
                }
                else
                {
                    const int beats[4] = { 1, 2, 4, 8 };
                    deck.loopBeats (beats[i]);
                }
                break;
            }
            case Hit::Time:
                beginGesture ("fxTime");
                setParam ("fxTime", t.index / 5.0f);
                endGesture ("fxTime");
                break;
            case Hit::Machines: proc.machinesPlayPause(); break;
            case Hit::Sync: proc.hostSync = ! proc.hostSync.load(); break;
            case Hit::Tab: clickTab (t.deck, t.index); break;
            case Hit::List: clickList (t.deck, p, e.getNumberOfClicks()); break;
            default: break;
        }
        repaint();
    }

    void mouseDrag (const MouseEvent& e) override
    {
        auto& t = drag;
        const auto p = e.position;
        const bool fine = e.mods.isShiftDown();
        switch (t.type)
        {
            case Hit::Knob:
                setParam (t.param, t.startValue + (t.startY - p.y) / (fine ? 800.0f : 180.0f));
                break;
            case Hit::FxTo:
            {
                // le selecteur suit l'angle de la souris
                const float a = angleOf (p, fxToC());
                int best = 0;
                float bd = 99;
                for (int i = 0; i < 5; ++i)
                {
                    float dd = std::abs (a - fxToAngle (i));
                    if (dd > MathConstants<float>::pi) dd = MathConstants<float>::twoPi - dd;
                    if (dd < bd) { bd = dd; best = i; }
                }
                setParam ("fxTo", best / 4.0f);
                break;
            }
            case Hit::Fader:
                setParam (t.param, jmap (p.y - t.grabOffset, kFaderTop, kFaderBot, 1.0f, 0.0f));
                break;
            case Hit::Pitch:
                if (fine)
                    setParam (t.param, t.startValue + (p.y - t.startY) / 4000.0f);
                else
                    setParam (t.param, jmap (p.y - t.grabOffset, kPitchTop, kPitchBot, 0.0f, 1.0f));
                break;
            case Hit::Jog:
            {
                const float a = angleOf (p, jogC (t.deck));
                float da = a - t.startAngle;
                if (da > MathConstants<float>::pi) da -= MathConstants<float>::twoPi;
                if (da < -MathConstants<float>::pi) da += MathConstants<float>::twoPi;
                t.startAngle = a;
                proc.decks[(size_t) t.deck].jogMove (da / MathConstants<float>::twoPi);
                break;
            }
            default: break;
        }
        repaint();
    }

    void mouseUp (const MouseEvent& e) override
    {
        auto& t = drag;
        if (t.param.isNotEmpty() && (t.type == Hit::Knob || t.type == Hit::Fader || t.type == Hit::Pitch || t.type == Hit::FxTo))
            endGesture (t.param);
        if (t.deck >= 0)
        {
            auto& deck = proc.decks[(size_t) t.deck];
            if (t.type == Hit::Cue) deck.cueUp();
            if (t.type == Hit::Bend) deck.setBend (0);
            if (t.type == Hit::Jog) deck.jogTouch (false);
            if (t.type == Hit::JogCentre && ! e.mouseWasDraggedSinceMouseDown())
                deck.setSync (! deck.isSyncOn());
        }
        pitchHeld = -1;
        drag = {};
        repaint();
    }

    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        const auto t = findTarget (e.position);
        if (t.type == Hit::List)
        {
            wheelAcc[(size_t) t.deck] -= w.deltaY * 12.0f;
            const int steps = (int) wheelAcc[(size_t) t.deck];
            wheelAcc[(size_t) t.deck] -= (float) steps;
            scroll[(size_t) t.deck] += steps;
            repaint();
            return;
        }
        if (t.param.isNotEmpty() && t.type != Hit::FxTo)
        {
            const float step = (w.deltaY >= 0 ? 1.0f : -1.0f) * (e.mods.isShiftDown() ? 0.005f : 0.03f) * (t.type == Hit::Pitch ? -0.2f : 1.0f);
            beginGesture (t.param);
            setParam (t.param, pv (t.param) + step);
            endGesture (t.param);
            repaint();
        }
        if (t.type == Hit::Jog)
            proc.decks[(size_t) t.deck].jogMove (w.deltaY * 0.05);
    }

    void clickTab (int d, int i)
    {
        if (i < 4)
        {
            if (i == 2 && tabs[(size_t) d] == 2)
            {
                // FILES une 2e fois : choisir le dossier
                chooser = std::make_unique<FileChooser> ("MM-DECKS : dossier de morceaux", proc.getFilesRoot());
                chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [this] (const FileChooser& fc) {
                    if (fc.getResult().isDirectory())
                        proc.setFilesRoot (fc.getResult());
                });
            }
            tabs[(size_t) d] = i;
            scroll[(size_t) d] = 0;
        }
        else if (i == 4)
            keysOn[(size_t) d] = ! keysOn[(size_t) d];
        else if (i == 5)
            doneOn[(size_t) d] = ! doneOn[(size_t) d];
        else
            chooseToAdd (d);
    }

    // Clic sur l'ecran (+ ADD TRACKS ou le vide sous la liste) : des morceaux ou des dossiers a ajouter
    void chooseToAdd (int d)
    {
        auto add = [this, d] (const Array<File>& files) {
            StringArray paths;
            for (auto& f : files)
                if (f.exists())
                    paths.add (f.getFullPathName());
            if (paths.isEmpty())
                return;
            proc.addToLibrary (paths);
            if (tabs[(size_t) d] >= 2)
                tabs[(size_t) d] = 0;
            scroll[(size_t) d] = 0;
            repaint();
        };
        const String patterns = "*" + MMDecksProcessor::audioExtensions().joinIntoString (";*") + ";*.m3u;*.m3u8";
       #if JUCE_MAC
        // le Finder choisit des fichiers et des dossiers dans la meme fenetre
        chooser = std::make_unique<FileChooser> ("MM-DECKS : add tracks or folders", proc.getFilesRoot(), patterns);
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectDirectories
                                  | FileBrowserComponent::canSelectMultipleItems,
                              [add] (const FileChooser& fc) { add (fc.getResults()); });
       #else
        PopupMenu m;
        m.addItem (1, "Add tracks...");
        m.addItem (2, "Add a folder...");
        m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (tabPill (d, 6).toNearestInt())), [this, add, patterns] (int r) {
            if (r == 0)
                return;
            chooser = std::make_unique<FileChooser> (r == 1 ? "MM-DECKS : add tracks" : "MM-DECKS : add a folder", proc.getFilesRoot(), r == 1 ? patterns : String());
            const int flags = FileBrowserComponent::openMode
                              | (r == 1 ? FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems : FileBrowserComponent::canSelectDirectories);
            chooser->launchAsync (flags, [add] (const FileChooser& fc) { add (fc.getResults()); });
        });
       #endif
    }

    void clickList (int d, Point<float> p, int clicks)
    {
        const auto lb = listBox (d);
        const int row = (int) ((p.y - lb.getY()) / kRowH);
        const auto items = itemsFor (d);
        const int idx = scroll[(size_t) d] + row;
        if (idx >= (int) items.size() && clicks == 1 && tabs[(size_t) d] < 2)
        {
            chooseToAdd (d); // le vide sous la liste : ajouter
            return;
        }
        if (idx < 0 || idx >= (int) items.size())
            return;
        const auto& it = items[(size_t) idx];
        const float x = p.x - lb.getX();
        if (tabs[(size_t) d] == 3)
        {
            // une playlist : ses morceaux dans TRACKS
            if (clicks > 1 || x > 456)
            {
                proc.openPlaylist (File (it.path));
                tabs[(size_t) d] = 0;
            }
            selected[(size_t) d] = it.path;
            return;
        }
        if (x > 488)
        {
            File (it.path).revealToUser(); // sc : montrer le fichier
            return;
        }
        if (x > 456 || clicks > 1)
            proc.loadIntoDeck (d, it.path);
        selected[(size_t) d] = it.path;
    }

    // clavier : Espace = PLAY de la derniere platine touchee
    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::spaceKey)
        {
            proc.decks[(size_t) jmax (0, lastDeck)].togglePlay();
            return true;
        }
        return false;
    }

    int dropHighlight = -1; // 0 A, 1 B, 2 la table
    int lastDeck = 0;

private:
    void textEditorReturnKeyPressed (TextEditor&) override {}

    MMDecksProcessor& proc;
    std::array<TextEditor, 2> search;
    std::array<int, 2> tabs { { 0, 0 } }, scroll { { 0, 0 } };
    std::array<bool, 2> keysOn { { false, false } }, doneOn { { false, false } };
    std::array<String, 2> selected;
    std::array<float, 2> wheelAcc { { 0, 0 } };
    std::array<float, 4> meterLevel {};
    std::array<float, 2> masterLevel {};
    int pitchHeld = -1;
    Target drag;
    std::unique_ptr<FileChooser> chooser;
    Image background;
    float bgScale = 0;
};

// ==================================================================================================================

MMDecksEditor::MMDecksEditor (MMDecksProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    face = std::make_unique<Face> (p);
    addAndMakeVisible (*face);
    setResizable (true, true);
    setResizeLimits (kW * 4 / 10, kH * 4 / 10, kW, kH);
    getConstrainer()->setFixedAspectRatio ((double) kW / kH);
    setSize (kW * 64 / 100, kH * 64 / 100);
    startTimerHz (30);
}

MMDecksEditor::~MMDecksEditor() { stopTimer(); }

void MMDecksEditor::paint (Graphics& g) { g.fillAll (Colour (0xff0b0b0b)); }

void MMDecksEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    face->setTransform (AffineTransform::scale (s));
    face->setBounds (0, 0, kW, kH);
}

void MMDecksEditor::timerCallback() { face->tick(); }

bool MMDecksEditor::isInterestedInFileDrag (const StringArray& files)
{
    for (auto& f : files)
        if (File (f).isDirectory() || MMDecksProcessor::audioExtensions().contains (File (f).getFileExtension(), true) || File (f).hasFileExtension ("m3u;m3u8"))
            return true;
    return false;
}

static int zoneAt (int x, int width)
{
    const float lx = (float) x * MMDecksEditor::kW / (float) width;
    if (lx < kMixX) return 0;
    if (lx > kMixX + kMixW) return 1;
    return 2;
}

void MMDecksEditor::fileDragEnter (const StringArray&, int x, int) { face->dropHighlight = zoneAt (x, getWidth()); face->repaint(); }
void MMDecksEditor::fileDragMove (const StringArray&, int x, int) { face->dropHighlight = zoneAt (x, getWidth()); face->repaint(); }
void MMDecksEditor::fileDragExit (const StringArray&) { face->dropHighlight = -1; face->repaint(); }

void MMDecksEditor::filesDropped (const StringArray& files, int x, int)
{
    face->dropHighlight = -1;
    const int zone = zoneAt (x, getWidth());
    proc.addToLibrary (files);
    if (zone < 2)
    {
        // la platine charge le premier morceau
        for (auto& f : files)
            if (MMDecksProcessor::audioExtensions().contains (File (f).getFileExtension(), true))
            {
                proc.loadIntoDeck (zone, f);
                break;
            }
    }
    face->repaint();
}
} // namespace mmdecks
