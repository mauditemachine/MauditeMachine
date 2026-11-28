#include "PluginEditor.h"

#include "Analysis.h"
#include "Art.h"
#include "FontData.h"

namespace mmdecks
{
using namespace juce;

namespace
{
// Les cotes de la face (v3, 1828 x 945) ; le haut de la face est a y = 85 de l'image d'origine
constexpr float OY = 85.0f;
constexpr float kDeckW = 580.0f, kMixW = 620.0f;
constexpr float kMixX = 604.0f;
constexpr float kDeckX[2] = { 16.0f, kMixX + kMixW + 8.0f };
constexpr float kPanelTop = 92.0f, kPanelBottom = 1022.0f;
constexpr float kChX[2] = { kMixX + 110.0f, kMixX + 270.0f }; // les voies A et B
constexpr float kRowLabelY[5] = { 355.0f, 424.0f, 512.0f, 602.0f, 694.0f };
inline float MX (float x) { return kMixX + x; }

namespace col
{
// les couleurs de l'ecran du site (dj.css : --bone, --orange, le jaune de lecture)
const Colour bg (0xff070707), bone (0xfff6f1e7), dim (0x8cf6f1e7), faint (0x24f6f1e7);
const Colour cream (0xffece6da), label (0xffc9c3b7), grey (0xff8f8a82);
const Colour orange (0xffff6a13), yellow (0xffffd75e), red (0xffe2412a);
const Colour screen (0xff000000), pill (0xff0c0c0c);
} // namespace col

// Les polices de la face : gardees tant qu'une fenetre est ouverte, liberees quand la derniere se ferme. Un
// Typeface::Ptr statique serait detruit a la sortie de l'hote apres le registre de polices de JUCE (macOS) : plantage
// en quittant Ableton (2026-11-28, Mika : "quand je quitte ableton live j'ai un message d'erreur").
std::array<Typeface::Ptr, 3>& typefaceSlots()
{
    static std::array<Typeface::Ptr, 3> tf;
    return tf;
}

Typeface::Ptr typeface (int weight)
{
    auto& tf = typefaceSlots();
    const auto i = (size_t) (weight >= 700 ? 2 : weight >= 600 ? 1 : 0);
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

// Les chiffres a chasse fixe, en SF Pro, comme l'ecran du site (screens.ts tab) : chaque chiffre au milieu d'une case
// de la largeur de "0" ; la valeur qui change ne fait plus danser ses voisines. Rend la largeur.
float tabWidth (const String& s, float size, int weight)
{
    const float cell = textWidth ("0", size, weight);
    float w = 0;
    for (auto ch : s)
        w += CharacterFunctions::isDigit (ch) ? cell : textWidth (String::charToString (ch), size, weight);
    return w;
}

float textTab (Graphics& g, const String& s, float x, float cy, float size, int weight, Colour c, Justification just = Justification::centredLeft)
{
    const float cell = textWidth ("0", size, weight);
    const float w = tabWidth (s, size, weight);
    float cx = x;
    if (just.testFlags (Justification::horizontallyCentred)) cx = x - w / 2;
    if (just.testFlags (Justification::right)) cx = x - w;
    for (auto ch : s)
    {
        const String one = String::charToString (ch);
        const float k = CharacterFunctions::isDigit (ch) ? cell : textWidth (one, size, weight);
        if (ch != ' ')
            text (g, one, cx + k / 2, cy, size, weight, c, Justification::horizontallyCentred);
        cx += k;
    }
    return w;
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

String clock (double s, bool tenths = false)
{
    s = std::max (0.0, s);
    const int t = (int) s;
    String out = String (t / 60) + ":" + String (t % 60).paddedLeft ('0', 2);
    if (tenths)
        out << "." << String ((int) ((s - t) * 10));
    return out;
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
void bracket (Graphics& g, float x0, float x1, float y, const String& label, float size = 11.0f)
{
    const float w = textWidth (label, size, 700, 0.22f) + 22;
    const float mid = (x0 + x1) / 2;
    g.setColour (Colour (0xff6f6a62));
    g.fillRect (x0, y, mid - w / 2 - x0, 1.2f);
    g.fillRect (mid + w / 2, y, x1 - mid - w / 2, 1.2f);
    g.fillRect (x0, y - 6, 1.2f, 7.2f);
    g.fillRect (x1 - 1.2f, y - 6, 1.2f, 7.2f);
    text (g, label, mid, y + 0.5f, size, 700, Colour (0xffd8d2c6), Justification::horizontallyCentred, 0.22f);
}

// Un pad en caoutchouc (render.py, a la taille de chaque usage : padhot 116 x 58, padmd 70 x 40, padsq 56 x 40,
// padsm 40 x 28, 8 de marge pour l'ombre) ; lit 0..1 l'allume en orange, ou en rouge ; son nom dedans
enum class PadLight { Orange, Red };
void pad (Graphics& g, Rectangle<float> r, float lit, PadLight light = PadLight::Orange, const String& label = {}, float labelSize = 13.0f,
          Colour labelOff = Colour (0xffd8d2c6))
{
    String kind = "padsq";
    float bw = 56, bh = 40;
    if (r.getWidth() >= 100) { kind = "padhot"; bw = 116; bh = 58; }
    else if (r.getWidth() >= 64) { kind = "padmd"; bw = 70; bh = 40; }
    else if (r.getHeight() <= 30) { kind = "padsm"; bw = 40; bh = 28; }
    const auto box = r.expanded (8.0f * r.getWidth() / bw, 8.0f * r.getHeight() / bh);
    art::draw (g, kind + "-off.png", box, gS);
    lit = jlimit (0.0f, 1.0f, lit);
    if (lit > 0.01f)
        art::draw (g, kind + (light == PadLight::Red ? "-red.png" : "-on.png"), box, gS, lit);
    if (label.isNotEmpty())
        text (g, label, r.getCentreX(), r.getCentreY() - 0.5f, labelSize, 700, labelOff.interpolatedWith (Colour (0xff1a0f08), lit),
              Justification::horizontallyCentred, 0.12f);
}

// L'ombre douce sous un bouton (fixe : la lumiere vient d'en haut a gauche)
void knobShadow (Graphics& g, float cx, float cy, float r)
{
    const float rr = r * 1.22f;
    const float sx = cx + r * 0.06f, sy = cy + r * 0.14f;
    ColourGradient grad (Colour (0xb0000000), sx, sy, Colour (0x00000000), sx + rr, sy, true);
    grad.addColour (0.72, Colour (0x66000000));
    g.setGradientFill (grad);
    g.fillEllipse (sx - rr, sy - rr, 2 * rr, 2 * rr);
}

// Un knob Moog (le k1 de MM-ARP, le PNG de Mika qui tourne en entier) : v 0..1 sur 270 degres ; r = rayon du disque
void knob (Graphics& g, float cx, float cy, float r, float v, bool orange = false)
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
        g.setColour (major ? Colour (0xffb9b3a8) : Colour (0xff6d6860));
        g.drawLine (cx + r0 * std::sin (a), cy - r0 * std::cos (a), cx + r1 * std::sin (a), cy - r1 * std::cos (a), major ? 1.5f : 1.1f);
    }
}

// Une fente de fader ou de pitch creusee dans la plaque
void slot (Graphics& g, float cx, float top, float bottom)
{
    const Rectangle<float> r (cx - 6.5f, top, 13.0f, bottom - top);
    g.setColour (Colour (0x30ffffff)); // l'arete basse prend la lumiere
    g.fillRoundedRectangle (r.translated (0, 1.2f), 4);
    g.setColour (Colour (0xff020202));
    g.fillRoundedRectangle (r, 4);
    g.setGradientFill (ColourGradient (Colour (0xff000000), r.getX(), r.getY(), Colour (0xff151413), r.getX(), r.getY() + 14, false));
    g.fillRoundedRectangle (r.reduced (1.2f), 3);
    g.setColour (Colour (0xff070707));
    g.fillRect (r.getCentreX() - 1.5f, r.getY() + 8, 3.0f, r.getHeight() - 16);
}

// Un creux dans la plaque (ecrans, fenetres des crete-metres) : l'arete basse eclairee, le fond noir
void recess (Graphics& g, Rectangle<float> r, float rad)
{
    g.setColour (Colour (0x2affffff));
    g.drawRoundedRectangle (r.translated (0, 1.0f).expanded (0.6f), rad, 1.1f);
    g.setColour (Colour (0xff050505));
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
        g.setGradientFill (ColourGradient (Colour (0xff1e2024), r.getX(), r.getY(), Colour (0xff111215), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 1.5f);
        g.setColour (Colour (0x12ffffff));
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

// Une pilule de l'ecran (onglets, KEYS, DONE, + ADD), comme dj.css .dj-scr-tab
void pill (Graphics& g, Rectangle<float> r, const String& s, bool on, Colour accent = col::bone, float size = 13.0f)
{
    g.setColour (on ? accent.withAlpha (0.12f) : Colours::transparentBlack);
    g.fillRoundedRectangle (r, r.getHeight() / 2);
    g.setColour (on ? accent : (accent == col::bone ? col::faint : accent.withAlpha (0.8f)));
    g.drawRoundedRectangle (r.reduced (0.6f), r.getHeight() / 2, on ? 1.6f : 1.2f);
    text (g, s, r.getCentreX(), r.getCentreY(), size, 700, accent == col::bone ? col::bone : accent, Justification::horizontallyCentred, 0.12f);
}

// --- la forme d'onde (les couleurs WARM du site : waveform.ts) ---
const Colour kLowW (0xffff540a), kMidW (0xffffa600), kHighW (0xffffed9e), kPlayedW (0xff4d301a);
constexpr float kBandH[3] = { 0.92f, 0.72f, 0.48f };

// Les barres de la forme d'onde entre t0 et t1 (secondes), 'bars' barres calees sur le temps (elles defilent avec la
// musique sans scintiller) ; ce qui est avant 'played' est plus sombre
void drawBars (Graphics& g, Rectangle<float> r, const TrackData& t, double t0, double t1, int bars, double played)
{
    const int nb = t.waveBins();
    if (nb <= 0)
        return;
    const double barDur = (t1 - t0) / bars;
    const double pxPerSec = r.getWidth() / (t1 - t0);
    const float cy = r.getCentreY(), hh = r.getHeight() * 0.5f - 1.0f;
    const double len = t.lengthSec();
    Path band[3][2];
    const long k0 = (long) std::floor (t0 / barDur), k1 = (long) std::ceil (t1 / barDur);
    const float bw = jmax (1.0f, (float) (barDur * pxPerSec * 0.62));
    for (long k = k0; k <= k1; ++k)
    {
        const double ts = k * barDur;
        if (ts < 0 || ts >= len)
            continue;
        const int b0 = jlimit (0, nb - 1, (int) (ts * TrackData::kWaveRate));
        const int b1 = jlimit (b0 + 1, nb, (int) ((ts + barDur) * TrackData::kWaveRate));
        uint8_t m[3] = { 0, 0, 0 };
        for (int b = b0; b < b1; ++b)
            for (int j = 0; j < 3; ++j)
                m[j] = std::max (m[j], t.wave[(size_t) (b * 4 + 1 + j)]);
        const float x = r.getX() + (float) ((ts - t0) * pxPerSec);
        if (x + bw < r.getX() || x > r.getRight())
            continue;
        const int pl = ts + barDur * 0.5 < played ? 1 : 0;
        for (int j = 0; j < 3; ++j)
        {
            const float h = jmax (0.6f, m[j] / 255.0f * kBandH[j] * hh);
            band[j][pl].addRectangle (x, cy - h, bw, 2 * h);
        }
    }
    const Colour c[3] = { kLowW, kMidW, kHighW };
    for (int j = 0; j < 3; ++j)
        for (int pl = 0; pl < 2; ++pl)
        {
            g.setColour (pl ? c[j].interpolatedWith (kPlayedW, j == 2 ? 0.5f : 0.62f) : c[j]);
            g.fillPath (band[j][pl]);
        }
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
            s.setTextToShowWhenEmpty ("Search", Colour (0xff77736c));
            s.setFont (font (15.0f, 500));
            s.setColour (TextEditor::backgroundColourId, Colours::transparentBlack);
            s.setColour (TextEditor::outlineColourId, Colours::transparentBlack);
            s.setColour (TextEditor::focusedOutlineColourId, Colours::transparentBlack);
            s.setColour (TextEditor::textColourId, col::bone);
            s.setColour (TextEditor::highlightColourId, col::orange.withAlpha (0.4f));
            s.setColour (CaretComponent::caretColourId, col::orange);
            s.setIndents (12, 5);
            s.setBounds (searchBox (d).reduced (2).toNearestInt());
            s.addListener (this);
            s.onTextChange = [this, d] { scroll[(size_t) d] = 0; repaint(); };
            addChildComponent (s);
        }
        setWantsKeyboardFocus (true);
        updateSearch();
    }

    // --- geometrie (coordonnees de la face : y avec OY) ---
    static Rectangle<float> R (float x, float y, float w, float h) { return { x, y - OY, w, h }; }
    static float X (int d, float dx) { return kDeckX[d] + dx; }
    static Rectangle<float> screenBox (int d) { return R (X (d, 24), 132, 532, 318); }
    // l'ecran en liste
    static Rectangle<float> tabPill (int d, int tab)
    {
        switch (tab)
        {
            case 0: return R (X (d, 58), 142, 88, 28); // TRACKS
            case 1: return R (X (d, 152), 142, 102, 28); // MIXTAPES
            case 2: return R (X (d, 260), 142, 96, 28); // FILES
            case 3: return R (X (d, 362), 142, 104, 28); // PLAYLISTS
            case 4: return R (X (d, 340), 178, 70, 28); // KEYS
            case 5: return R (X (d, 474), 142, 74, 28); // DONE
            default: return R (X (d, 416), 178, 132, 28); // + ADD TRACKS
        }
    }
    static Rectangle<float> searchBox (int d) { return R (X (d, 34), 178, 298, 28); }
    static Rectangle<float> listBox (int d) { return R (X (d, 26), 214, 528, 232); }
    static constexpr float kRowH = 46.0f;
    // l'ecran du morceau
    static Rectangle<float> backBtn (int d) { return R (X (d, 34), 140, 76, 56); }
    static Rectangle<float> waveBox (int d) { return R (X (d, 26), 206, 528, 150); }
    static Rectangle<float> overBox (int d) { return R (X (d, 26), 366, 528, 54); }
    static Rectangle<float> zoomBtn (int d, int i) { return R (X (d, i == 0 ? 444 : 522), 426, 30, 20); }
    // les pads
    static Rectangle<float> hotPad (int d, int i) { return R (X (d, 37 + i * 130.0f), 466, 116, 58); }
    static Rectangle<float> loopPad (int d, int i) { return R (X (d, 37 + i * 64.0f), 554, 56, 40); }
    static Rectangle<float> smplPad (int d, int i) { return R (X (d, 305 + i * 78.0f), 554, 70, 40); }
    static Rectangle<float> recPad (int d) { return R (X (d, 473), 554, 70, 40); }
    static Rectangle<float> bendPad (int d, int i) { return R (X (d, 34 + i * 62.0f), 630, 56, 40); }
    static Point<float> cueC (int d) { return { X (d, 82), 762 - OY }; }
    static Point<float> playC (int d) { return { X (d, 82), 910 - OY }; }
    static constexpr float kCueR = 46.0f;
    static Point<float> jogC (int d) { return { X (d, 290), 820 - OY }; }
    static float pitchX (int d) { return X (d, 500); }
    static constexpr float kPitchTop = 690 - OY, kPitchBot = 890 - OY;
    static Rectangle<float> pitchPad (int d, int i) { return R (X (d, 428 + i * 62.0f), 940, 56, 40); }
    // la table
    static Rectangle<float> fxScreen() { return R (MX (30), 134, 300, 84); }
    static Rectangle<float> timeBtn (int i) { return R (MX (344 + i * 44.0f), 162, 40, 28); }
    static constexpr float kFxR = 29.0f; // le rayon des knobs d'effets
    static Point<float> fxKnobC (int i) { return { MX (52 + i * 66.0f), 278 - OY }; } // v4 : plus gros (Mika)
    static Point<float> fxToC() { return { MX (556), 272 - OY }; }
    static constexpr float kFaderTop = 800 - OY, kFaderBot = 975 - OY;
    static float faderX (int c) { return kChX[c] - 12; }
    static Point<float> masterC() { return { MX (430), 400 - OY }; }
    static Rectangle<float> recMixPad() { return R (MX (384), 476, 92, 40); }
    static Rectangle<float> looperScreen() { return R (MX (380), 596, 164, 52); }
    static Point<float> looperLevelC() { return { MX (578), 622 - OY }; }
    static Rectangle<float> barsPad (int i) { return R (MX (380 + i * 56.0f), 676, 48, 34); }
    static Rectangle<float> looperPad (int i) { return R (MX (380 + i * 74.0f), 736, 66, 40); }
    static Point<float> machinesC() { return { MX (430), 931 - OY }; }
    static Point<float> syncC() { return { MX (540), 931 - OY }; }
    static float knobY (int row) { const float y[5] = { 389, 466, 554, 645, 732 }; return y[row] - OY; }
    static float knobR (int row) { const float r[5] = { 26, 32, 32, 32, 28 }; return r[row]; }
    static const char* knobParam (int row) { const char* n[5] = { "gain", "hi", "mid", "low", "filter" }; return n[row]; }
    static String chParam (int c, const char* what) { return "ch" + String (c + 3) + what; } // voies A, B = ch3, ch4

    float pv (const String& id) const
    {
        if (auto* prm = proc.apvts.getParameter (id))
            return prm->getValue();
        return 0;
    }

    // la liste dans l'ecran : a la demande (< TRACKS), ou tant que la platine est vide
    bool showList (int d) const
    {
        auto& deck = proc.decks[(size_t) d];
        return browsing[(size_t) d] || (deck.getTrack() == nullptr && ! deck.isLoading());
    }

    // l'ecran de la platine revient au morceau (glisser-deposer sur la platine)
    void showDeck (int d)
    {
        browsing[(size_t) d] = false;
        updateSearch();
    }

    void updateSearch()
    {
        for (int d = 0; d < 2; ++d)
        {
            const bool on = showList (d);
            if (search[(size_t) d].isVisible() != on)
                search[(size_t) d].setVisible (on);
        }
    }

    // --- dessin ---
    void paint (Graphics& g) override
    {
        if (background.isNull() || bgScale != currentScale())
            renderBackground();
        gS = bgScale;
        g.drawImage (background, getLocalBounds().toFloat());
        for (int d = 0; d < 2; ++d)
        {
            paintScreen (g, d);
            paintDeckControls (g, d);
        }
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
        gS = bgScale;
        g.setGradientFill (ColourGradient (Colour (0xff121110), (float) getWidth() / 2, (float) getHeight() * 0.4f, Colour (0xff040404), 0, (float) getHeight(), true));
        g.fillAll();
        // une plaque d'aluminium brosse noir (render.py), son ombre portee, ses aretes
        auto panelFill = [&] (Rectangle<float> r, const char* img) {
            for (int i = 6; i >= 1; --i)
            {
                g.setColour (Colour (0x18000000));
                g.fillRoundedRectangle (r.translated (0, 3.0f + i * 1.6f).expanded ((float) i * 1.8f), 8.0f + i * 1.8f);
            }
            {
                Graphics::ScopedSaveState ss (g);
                Path clip;
                clip.addRoundedRectangle (r, 7);
                g.reduceClipRegion (clip);
                art::draw (g, img, r, gS);
            }
            g.setColour (Colour (0xff000000));
            g.drawRoundedRectangle (r.expanded (0.7f), 7.5f, 1.4f);
        };
        const Colour labelC (0xffd8d2c6);
        for (int d = 0; d < 2; ++d)
        {
            const auto pr = R (kDeckX[d], kPanelTop, kDeckW, kPanelBottom - kPanelTop);
            panelFill (pr, "panel-deck.jpg");
            screw (g, X (d, 14), 105 - OY);
            screw (g, X (d, kDeckW - 14), 105 - OY);
            screw (g, X (d, 14), 1008 - OY);
            screw (g, X (d, kDeckW - 14), 1008 - OY);
            text (g, d == 0 ? "DECK A" : "DECK B", X (d, 46), 112 - OY, 26, 700, Colour (0xffe3ddd1), Justification::centredLeft, 0.26f);
            logo (g, X (d, 520), 99 - OY, 26, Colour (0xffd6d0c4));
            // l'ecran
            const auto sb = screenBox (d);
            recess (g, sb.expanded (7), 7);
            g.setColour (Colour (0xff0b0b0b));
            g.fillRoundedRectangle (sb.expanded (6), 6);
            g.setColour (col::screen);
            g.fillRoundedRectangle (sb, 3);
            // les crochets des pads
            bracket (g, X (d, 37), X (d, 543), 538 - OY, "HOT CUE   (SHIFT + CLICK : CLEAR)");
            bracket (g, X (d, 37), X (d, 285), 608 - OY, "LOOP");
            bracket (g, X (d, 305), X (d, 453), 608 - OY, "SAMPLER");
            bracket (g, X (d, 473), X (d, 543), 608 - OY, "DECK");
            text (g, "BEND", X (d, 93), 686 - OY, 11, 700, labelC, Justification::horizontallyCentred, 0.22f);
            text (g, "TOUCH CENTER TO SYNC", X (d, 290), 966 - OY, 10, 600, col::grey, Justification::horizontallyCentred, 0.2f);
            text (g, "PITCH", X (d, 484), 922 - OY, 13, 700, col::orange, Justification::horizontallyCentred, 0.2f);
            // la fente du pitch et ses graduations
            const float px = pitchX (d);
            slot (g, px, kPitchTop - 12, kPitchBot + 12);
            for (int i = 0; i <= 16; ++i)
            {
                const float y = kPitchTop + (kPitchBot - kPitchTop) * i / 16.0f;
                const bool longT = i % 4 == 0;
                g.setColour (i == 8 ? Colour (0xffb9b3a8) : Colour (0xff6d6860));
                g.fillRect (px + 22, y, longT ? 30.0f : 16.0f, 1.3f);
            }
            // le CUE, PLAY (caoutchouc dans leur bague chromee) et le plateau (sans ce qui tourne)
            roundButton (g, cueC (d), kCueR);
            roundButton (g, playC (d), kCueR);
            text (g, "CUE", cueC (d).x, cueC (d).y, 17, 700, col::orange, Justification::horizontallyCentred, 0.12f);
            {
                const auto c = playC (d);
                Path tri;
                tri.addTriangle (c.x - 13, c.y - 10, c.x - 13, c.y + 10, c.x + 1, c.y);
                g.setColour (col::cream);
                g.fillPath (tri);
                g.fillRect (c.x + 4.0f, c.y - 10, 3.2f, 20.0f);
                g.fillRect (c.x + 10.0f, c.y - 10, 3.2f, 20.0f);
            }
            const auto j = jogC (d);
            art::draw (g, "jog.png", { j.x - 132, j.y - 132, 264, 264 }, gS); // le plateau chrome, fixe
        }
        // la table
        {
            const auto pr = R (kMixX, kPanelTop, kMixW, kPanelBottom - kPanelTop);
            panelFill (pr, "panel-mixer.jpg");
            screw (g, kMixX + 14, 105 - OY);
            screw (g, kMixX + kMixW - 14, 105 - OY);
            screw (g, kMixX + 14, 1008 - OY);
            screw (g, kMixX + kMixW - 14, 1008 - OY);
            text (g, "MIXER", MX (40), 112 - OY, 26, 700, Colour (0xffe3ddd1), Justification::centredLeft, 0.26f);
            text (g, "2 CHANNEL DJ MIXER", MX (172), 114 - OY, 10, 600, col::grey, Justification::centredLeft, 0.22f);
            logo (g, MX (556), 98 - OY, 28, Colour (0xffd6d0c4));
            // l'ecran des effets
            recess (g, fxScreen().expanded (2), 6);
            g.setColour (col::screen);
            g.fillRoundedRectangle (fxScreen().reduced (6), 2);
            text (g, "TIME", MX (474), 148 - OY, 11, 700, labelC, Justification::horizontallyCentred, 0.22f);
            for (int i = 0; i < 6; ++i)
                text (g, MMDecksProcessor::kFxTimeNames[i], timeBtn (i).getCentreX(), 204 - OY, 10.5f, 700, labelC, Justification::horizontallyCentred, 0.1f);
            const char* fxn[7] = { "OVERDRIVE", "CRUSH", "CHORUS", "FLANGER", "TRANS", "DUB ECHO", "REVERB" };
            for (int i = 0; i < 7; ++i)
            {
                text (g, fxn[i], fxKnobC (i).x, 231 - OY, 9.5f, 700, labelC, Justification::horizontallyCentred, 0.12f);
                knobScale (g, fxKnobC (i).x, fxKnobC (i).y, kFxR);
            }
            bracket (g, MX (20), MX (484), 318 - OY, "EFFECTS");
            // FX TO : A, ALL, B
            const auto ft = fxToC();
            const char* tl[3] = { "A", "ALL", "B" };
            const float ta[3] = { -45.0f, 0.0f, 45.0f };
            for (int i = 0; i < 3; ++i)
            {
                const float a = degreesToRadians (ta[i]);
                text (g, tl[i], ft.x + 45 * std::sin (a), ft.y - 45 * std::cos (a), 12, 700, i == 1 ? col::orange : labelC, Justification::horizontallyCentred, 0.1f);
            }
            text (g, "FX TO", ft.x, 318 - OY, 11, 700, labelC, Justification::horizontallyCentred, 0.2f);
            // les voies A et B
            const char* rowNames[5] = { "GAIN", "HI", "MID", "LOW", "FILTER" };
            for (int c = 0; c < 2; ++c)
            {
                const float cx = kChX[c];
                text (g, c == 0 ? "A" : "B", cx - 14, 336 - OY, 26, 700, Colour (0xffe3ddd1), Justification::horizontallyCentred);
                text (g, "DECK", cx + 4, 338 - OY, 12, 700, col::orange, Justification::centredLeft, 0.2f);
                for (int r = 0; r < 5; ++r)
                {
                    text (g, rowNames[r], cx, kRowLabelY[r] - OY, 10, 700, labelC, Justification::horizontallyCentred, 0.18f);
                    knobScale (g, cx, knobY (r), knobR (r), r >= 1);
                }
                const float fx = faderX (c);
                slot (g, fx, kFaderTop - 12, kFaderBot + 12);
                for (int i = 0; i <= 10; ++i)
                {
                    const float y = kFaderTop + (kFaderBot - kFaderTop) * i / 10.0f;
                    g.setColour (i % 5 == 0 ? Colour (0xffb9b3a8) : Colour (0xff6d6860));
                    g.fillRect (fx - 52, y, (i % 5 == 0) ? 26.0f : 15.0f, 1.3f);
                }
                recess (g, Rectangle<float> (cx + 62 - 9, (728 - OY) - 16 * 20.5f + 3, 18, 16 * 20.5f + 3), 3);
            }
            // MASTER
            text (g, "MASTER", masterC().x, 354 - OY, 11, 700, labelC, Justification::horizontallyCentred, 0.2f);
            knobScale (g, masterC().x, masterC().y, 28);
            recess (g, Rectangle<float> (MX (511), 362 - OY, 46, 10 * 20.0f + 2), 3);
            text (g, "L", MX (521), 576 - OY, 10, 700, col::grey, Justification::horizontallyCentred);
            text (g, "R", MX (547), 576 - OY, 10, 700, col::grey, Justification::horizontallyCentred);
            // le LOOPER
            text (g, "LOOPER", MX (380), 580 - OY, 16, 700, col::orange, Justification::centredLeft, 0.24f);
            recess (g, looperScreen().expanded (2), 5);
            g.setColour (col::screen);
            g.fillRoundedRectangle (looperScreen().reduced (4), 2);
            knobScale (g, looperLevelC().x, looperLevelC().y, 22);
            text (g, "LEVEL", looperLevelC().x, 664 - OY, 10, 700, labelC, Justification::horizontallyCentred, 0.18f);
            bracket (g, MX (380), MX (596), 722 - OY, "BARS");
            // MACHINES et SYNC
            roundButton (g, machinesC(), 36);
            roundButton (g, syncC(), 32);
            text (g, "BOTH DECKS", machinesC().x, 878 - OY, 11, 700, col::orange, Justification::horizontallyCentred, 0.2f);
            text (g, "SYNC", syncC().x, 878 - OY, 11, 700, col::orange, Justification::horizontallyCentred, 0.2f);
            text (g, "ABLETON", syncC().x, 892 - OY, 8.5f, 700, col::grey, Justification::horizontallyCentred, 0.2f);
        }
    }

    static float fxToAngle (int idx) // 2 = A, 3 = B, le reste = ALL
    {
        const float deg = idx == 2 ? -45.0f : idx == 3 ? 45.0f : 0.0f;
        return degreesToRadians (deg);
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
            out.push_back (it);
        }
        return out;
    }

    // L'en-tete de la platine : le morceau et son temps restant, ou ce qui se passe
    void paintHeader (Graphics& g, int d)
    {
        auto& deck = proc.decks[(size_t) d];
        auto t = deck.getTrack();
        const float x = X (d, 46) + textWidth (d == 0 ? "DECK A" : "DECK B", 26, 700, 0.26f) + 34;
        String s = "DIGITAL DECK";
        Colour c = col::grey;
        if (proc.isRecDeck (d))
        {
            s = "REC  " + clock (proc.recDeckSec (d));
            c = col::red;
        }
        else if (deck.isLoading())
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
            s = "MAUDITE MACHINE DECK";
        else if (showList (d) && ! itemsFor (d).empty())
        {
            s = "CLICK A TRACK TO LOAD IT"; // la platine est vide : dire quoi faire
            c = col::orange;
        }
        text (g, s, x, 115 - OY, 10, 600, c, Justification::centredLeft, 0.22f);
    }

    void paintScreen (Graphics& g, int d)
    {
        paintHeader (g, d);
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (screenBox (d).toNearestInt());
        if (showList (d))
            paintList (g, d);
        else
            paintTrack (g, d);
    }

    // L'ecran du morceau (comme le site, screens.ts + waveform.ts) : < TRACKS, le titre, le BPM au centieme, le pitch,
    // la tonalite, le temps restant ; la forme d'onde qui defile (la tete au centre) et la piste entiere
    void paintTrack (Graphics& g, int d)
    {
        auto& deck = proc.decks[(size_t) d];
        auto t = deck.getTrack();
        // < TRACKS
        {
            const auto b = backBtn (d);
            g.setColour (Colour (0x12f6f1e7));
            g.fillRoundedRectangle (b, 8);
            g.setColour (Colour (0x4df6f1e7));
            g.drawRoundedRectangle (b.reduced (0.6f), 8, 1.2f);
            Path chev;
            const float cx = b.getCentreX(), cy = b.getY() + b.getHeight() * 0.36f, k = 7.5f;
            chev.startNewSubPath (cx + k * 0.6f, cy - k);
            chev.lineTo (cx - k * 0.6f, cy);
            chev.lineTo (cx + k * 0.6f, cy + k);
            g.setColour (col::orange);
            g.strokePath (chev, PathStrokeType (3.2f, PathStrokeType::curved, PathStrokeType::rounded));
            text (g, "TRACKS", cx, b.getY() + b.getHeight() * 0.78f, 11, 700, col::bone, Justification::horizontallyCentred, 0.08f);
        }
        const float tx = X (d, 122), x1 = X (d, 546);
        const float l1 = 158 - OY, l2 = 184 - OY;
        if (t == nullptr)
        {
            text (g, deck.isLoading() ? "LOADING..." : "NO TRACK", tx, l1, 26, 700, col::bone);
            text (g, "CLICK < TRACKS TO BROWSE", tx, l2, 13, 600, col::orange, Justification::centredLeft, 0.1f);
            return;
        }
        const double pf = proc.pitchFactor (d);
        const double pos = deck.getPositionSec();
        // a droite : le BPM, le pitch et la tonalite ; a sa gauche le temps restant
        const String bpm = t->bpm > 0 ? String (t->bpm * pf, 2) : "--.--";
        const float wb = textTab (g, bpm, x1, l1, 30, 600, col::bone, Justification::right);
        const double pct = (pf - 1.0) * 100.0;
        const String pitch = std::abs (pct) < 0.005 ? "0.00%" : (pct > 0 ? "+" : "-") + String (std::abs (pct), 2) + "%";
        textTab (g, pitch + "   " + (t->key.isNotEmpty() ? t->key : "--"), x1, l2, 14, 500, col::dim, Justification::right);
        const float tr = x1 - jmax (wb, 120.0f) - 18;
        const float wt = textTab (g, "-" + clock (t->lengthSec() - pos), tr, l1 + 2, 21, 600, deck.isPlaying() ? col::yellow : col::bone, Justification::right);
        const float room = tr - wt - 16 - tx;
        float ts = 24;
        for (float sz : { 24.0f, 21.0f, 18.5f })
        {
            ts = sz;
            if (textWidth (t->title, sz, 700) <= room)
                break;
        }
        text (g, fitText (t->title, room, ts, 700), tx, l1, ts, 700, col::bone);
        text (g, fitText (subFor (t->path), x1 - 150 - tx, 14, 500), tx, l2, 14, 500, col::dim);

        // la forme d'onde qui defile
        const auto wb2 = waveBox (d);
        const double win = zoom[(size_t) d];
        const double t0 = pos - win / 2, t1 = pos + win / 2;
        const double pxs = wb2.getWidth() / win;
        auto xAt = [&] (double sec) { return wb2.getX() + (float) ((sec - t0) * pxs); };
        // la boucle en cours
        const double ls = deck.getLoopStartSec(), le = deck.getLoopEndSec();
        if (ls >= 0 && le > ls)
        {
            g.setColour (col::orange.withAlpha (0.16f));
            g.fillRect (Rectangle<float>::leftTopRightBottom (jmax (wb2.getX(), xAt (ls)), wb2.getY(), jmin (wb2.getRight(), xAt (le)), wb2.getBottom()));
        }
        // la grille : les temps fins, les mesures plus claires
        if (t->bpm > 0)
        {
            const double beat = 60.0 / t->bpm;
            const long b0 = (long) std::floor ((t0 - t->firstBeat) / beat), b1 = (long) std::ceil ((t1 - t->firstBeat) / beat);
            for (long b = b0; b <= b1; ++b)
            {
                const double sec = t->firstBeat + b * beat;
                if (sec < 0)
                    continue;
                const bool bar = (b % 4 + 4) % 4 == 0;
                g.setColour (bar ? Colour (0x55f6f1e7) : Colour (0x1ff6f1e7));
                g.fillRect (xAt (sec) - 0.5f, wb2.getY(), bar ? 1.4f : 1.0f, wb2.getHeight());
            }
        }
        drawBars (g, wb2, *t, t0, t1, 110, pos);
        // le CUE (jaune) et les HOT CUES (orange, numerotes)
        auto marker = [&] (Rectangle<float> box, float x, Colour c, const String& num) {
            if (x < box.getX() - 1 || x > box.getRight() + 1)
                return;
            g.setColour (Colours::black.withAlpha (0.8f));
            g.fillRect (x - 2.0f, box.getY(), 4.0f, box.getHeight());
            g.setColour (c);
            g.fillRect (x - 1.0f, box.getY(), 2.0f, box.getHeight());
            if (num.isNotEmpty())
            {
                g.fillRoundedRectangle (x, box.getY(), 15, 15, 2);
                text (g, num, x + 7.5f, box.getY() + 7.5f, 11, 700, Colours::black, Justification::horizontallyCentred);
            }
            else
            {
                Path tri;
                tri.addTriangle (x - 6, box.getY(), x + 6, box.getY(), x, box.getY() + 8);
                g.fillPath (tri);
            }
        };
        marker (wb2, xAt (deck.getCueSec()), col::yellow, {});
        for (int i = 0; i < Deck::kHotCues; ++i)
            if (deck.hotCueSec (i) >= 0)
                marker (wb2, xAt (deck.hotCueSec (i)), col::orange, String (i + 1));
        // la tete de lecture
        g.setColour (Colours::black.withAlpha (0.85f));
        g.fillRect (wb2.getCentreX() - 2.5f, wb2.getY(), 5.0f, wb2.getHeight());
        g.setColour (Colours::white);
        g.fillRect (wb2.getCentreX() - 1.0f, wb2.getY(), 2.0f, wb2.getHeight());

        // la piste entiere (en cache : elle ne change qu'avec le morceau)
        const auto ob = overBox (d);
        const double len = jmax (1.0, t->lengthSec());
        auto& oc = overview[(size_t) d];
        const int ow = roundToInt (ob.getWidth() * gS), oh = roundToInt (ob.getHeight() * gS);
        if (oc.track != t.get() || oc.image.getWidth() != ow || oc.image.getHeight() != oh || oc.bins != t->waveBins())
        {
            oc.track = t.get();
            oc.bins = t->waveBins();
            oc.image = Image (Image::ARGB, ow, oh, true);
            Graphics og (oc.image);
            og.addTransform (AffineTransform::scale (gS));
            drawBars (og, { 0, 0, ob.getWidth(), ob.getHeight() }, *t, 0, len, 220, -1);
        }
        g.drawImage (oc.image, ob);
        const float px = ob.getX() + (float) (pos / len) * ob.getWidth();
        g.setColour (Colour (0x99000000));
        g.fillRect (Rectangle<float>::leftTopRightBottom (ob.getX(), ob.getY(), px, ob.getBottom()));
        if (ls >= 0 && le > ls)
        {
            g.setColour (col::orange.withAlpha (0.3f));
            g.fillRect (Rectangle<float>::leftTopRightBottom (ob.getX() + (float) (ls / len) * ob.getWidth(), ob.getY(),
                                                               ob.getX() + (float) (le / len) * ob.getWidth() + 1, ob.getBottom()));
        }
        auto oX = [&] (double sec) { return ob.getX() + (float) (sec / len) * ob.getWidth(); };
        marker (ob, oX (deck.getCueSec()), col::yellow, {});
        for (int i = 0; i < Deck::kHotCues; ++i)
            if (deck.hotCueSec (i) >= 0)
            {
                g.setColour (col::orange);
                g.fillRect (oX (deck.hotCueSec (i)) - 1.0f, ob.getY(), 2.0f, ob.getHeight());
            }
        g.setColour (Colours::white);
        g.fillRect (px - 1.0f, ob.getY(), 2.0f, ob.getHeight());
        g.setColour (col::faint);
        g.drawRect (ob, 1.0f);
        // en bas : le temps ecoule et le zoom
        textTab (g, clock (pos, true), X (d, 30), 437 - OY, 12, 600, col::dim);
        textTab (g, "/ " + clock (t->lengthSec()), X (d, 30) + tabWidth (clock (pos, true), 12, 600) + 6, 437 - OY, 12, 600, col::dim);
        for (int i = 0; i < 2; ++i)
        {
            const auto zb = zoomBtn (d, i);
            g.setColour (col::faint);
            g.drawRoundedRectangle (zb.reduced (0.5f), 4, 1.0f);
            g.setColour (col::bone);
            g.fillRect (zb.getCentreX() - 5, zb.getCentreY() - 0.8f, 10.0f, 1.6f);
            if (i == 1)
                g.fillRect (zb.getCentreX() - 0.8f, zb.getCentreY() - 5, 1.6f, 10.0f);
        }
        textTab (g, String (roundToInt (win)) + "s", X (d, 498), 437 - OY, 12, 600, col::dim, Justification::horizontallyCentred);
    }

    static String subFor (const String& path)
    {
        const File f (path);
        return f.getParentDirectory().getFileName() + ", " + f.getFileExtension().substring (1).toUpperCase();
    }

    // La liste (comme dj.css : les onglets en pilules, le titre en gras, l'artiste pale, les chiffres a chasse fixe)
    void paintList (Graphics& g, int d)
    {
        auto& deck = proc.decks[(size_t) d];
        auto t = deck.getTrack();
        text (g, d == 0 ? "A" : "B", X (d, 40), 156 - OY, 21, 800, col::orange);
        const String names[7] = { "TRACKS", "MIXTAPES", "FILES " + String (proc.filesCount()), "PLAYLISTS", "KEYS", "DONE", "+  ADD TRACKS" };
        for (int i = 0; i < 7; ++i)
        {
            if (i == 5 && t == nullptr)
                continue; // DONE ramene au morceau : rien a montrer tant que la platine est vide
            const bool on = (i < 4 && tabs[(size_t) d] == i) || (i == 4 && keysOn[(size_t) d]);
            pill (g, tabPill (d, i), names[i], on, i >= 5 ? col::orange : col::bone);
        }
        const auto se = searchBox (d);
        g.setColour (Colour (0x0ff6f1e7));
        g.fillRoundedRectangle (se, 7);
        g.setColour (col::faint);
        g.drawRoundedRectangle (se.reduced (0.6f), 7, 1.0f);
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
                  lb.getCentreX(), lb.getCentreY(), 12, 700, Colour (0xff6d6963), Justification::horizontallyCentred, 0.16f);
        }
        for (int i = 0; i < visible; ++i)
        {
            const int idx = scroll[(size_t) d] + i;
            if (idx >= (int) items.size())
                break;
            const auto& it = items[(size_t) idx];
            const float y = lb.getY() + i * kRowH;
            const Rectangle<float> row (lb.getX(), y, lb.getWidth(), kRowH);
            const bool loaded = t != nullptr && t->path == it.path;
            const bool sel = selected[(size_t) d] == it.path;
            if (loaded)
            {
                g.setColour (col::orange.withAlpha (0.16f));
                g.fillRect (row);
                g.setColour (col::orange);
                g.fillRect (row.getX(), row.getY(), 3.0f, row.getHeight());
            }
            else if (sel)
            {
                g.setColour (Colour (0x10f6f1e7));
                g.fillRect (row);
            }
            g.setColour (col::faint);
            g.fillRect (row.getX(), row.getY(), row.getWidth(), 1.0f);
            const float alpha = it.played && ! loaded ? 0.55f : 1.0f;
            text (g, fitText (it.title, 330, 17, 700), row.getX() + 14, y + 16, 17, 700, col::bone.withAlpha (alpha));
            if (sure[(size_t) d] == it.path && Time::getMillisecondCounterHiRes() - sureAt[(size_t) d] < 2500.0)
                text (g, String ("DECK ") + (d == 0 ? "A" : "B") + " IS PLAYING: CLICK AGAIN TO LOAD", row.getX() + 14, y + 33, 11, 700, col::orange,
                      Justification::centredLeft, 0.1f);
            else
                text (g, fitText (it.sub, 330, 13, 500), row.getX() + 14, y + 33, 13, 500, col::dim.withMultipliedAlpha (alpha));
            if (it.bpm > 0)
                textTab (g, String (roundToInt (it.bpm)), row.getX() + 412, y + 22, 17, 700, col::bone.withAlpha (alpha), Justification::right);
            else if (! it.analysed && tabs[(size_t) d] < 2)
                text (g, "...", row.getX() + 412, y + 22, 15, 700, Colour (0xff6d6963), Justification::right);
            if (it.key.isNotEmpty())
                textTab (g, it.key, row.getX() + 422, y + 23, 13, 500, col::dim.withMultipliedAlpha (alpha));
            // + (charger) et sc (montrer le fichier)
            const float px = row.getX() + 474, py = y + 22;
            g.setColour (col::bone);
            g.fillRect (px - 7.5f, py - 0.8f, 15.0f, 1.6f);
            g.fillRect (px - 0.8f, py - 7.5f, 1.6f, 15.0f);
            text (g, "sc", row.getX() + 498, py, 15, 700, col::dim);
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
        // HOT CUES : posees = orange, avec le temps
        for (int i = 0; i < Deck::kHotCues; ++i)
        {
            const auto r = hotPad (d, i);
            const double h = deck.hotCueSec (i);
            pad (g, r, h >= 0 ? (hotHeld == d * 4 + i ? 1.0f : 0.82f) : 0.0f, PadLight::Orange, {}, 13);
            const Colour c = h >= 0 ? Colour (0xff1a0f08) : Colour (0xffd8d2c6);
            text (g, String (i + 1), r.getX() + 16, r.getY() + 17, 20, 700, c, Justification::horizontallyCentred);
            text (g, h >= 0 ? clock (h, true) : "SET", r.getCentreX() + 8, r.getBottom() - 17, 13, 700, h >= 0 ? c : Colour (0xff8f8a82),
                  Justification::horizontallyCentred, 0.1f);
        }
        const int loops[4] = { 1, 2, 4, 8 };
        for (int i = 0; i < 4; ++i)
            pad (g, loopPad (d, i), deck.activeLoopBeats() == loops[i] ? 1.0f : 0.0f, PadLight::Orange, String (loops[i]), 17);
        pad (g, smplPad (d, 0), deck.hasSample() ? 0.6f : 0.0f, PadLight::Orange, "SMPL", 13);
        pad (g, smplPad (d, 1), deck.isSamplePlaying() ? 1.0f : 0.0f, PadLight::Orange, "PLAY", 13);
        pad (g, recPad (d), proc.isRecDeck (d) ? blink : 0.0f, PadLight::Red, "REC", 13, Colour (0xffff6a50));
        pad (g, bendPad (d, 0), deck.getBend() < 0 ? 1.0f : 0.0f, PadLight::Orange, "-", 22);
        pad (g, bendPad (d, 1), deck.getBend() > 0 ? 1.0f : 0.0f, PadLight::Orange, "+", 22);
        pad (g, pitchPad (d, 0), pitchHeld == d * 2 ? 1.0f : 0.0f, PadLight::Orange, "-", 22);
        pad (g, pitchPad (d, 1), pitchHeld == d * 2 + 1 ? 1.0f : 0.0f, PadLight::Orange, "+", 22);
        // les anneaux de LED du CUE et de PLAY
        ledRing (g, playC (d), kCueR, col::orange, deck.isPlaying() ? 1.0f : 0.0f);
        ledRing (g, cueC (d), kCueR, col::orange, t != nullptr && ! deck.isPlaying() ? blink : 0.0f);
        // le jog en vinyle (option B) : le disque et son etiquette tournent avec la lecture (33 tours : 1,8 s par tour),
        // le reflet de la lumiere reste fixe par-dessus, le verre du centre aussi
        const auto j = jogC (d);
        const float rot = (float) std::fmod (deck.getPositionSec() / 1.8, 1.0) * MathConstants<float>::twoPi;
        {
            const auto rec = art::raw ("jog-record.png");
            const float w = (float) rec.getWidth() / 2.0f; // rendu a 2x : largeur logique
            art::drawRotated (g, "jog-record.png", j.x, j.y, w, rec.getWidth() / 2.0f, rec.getHeight() / 2.0f, rot, gS);
        }
        // le repere : un trait blanc sur le bord du disque, comme une gommette de DJ
        {
            Path m;
            m.addRoundedRectangle (-2.0f, -104.0f, 4.0f, 15.0f, 1.5f);
            g.setColour (Colour (0xfff2eee6).withAlpha (0.9f));
            g.fillPath (m, AffineTransform::rotation (rot).translated (j.x, j.y));
        }
        art::draw (g, "jog-sheen.png", { j.x - 109, j.y - 109, 218, 218 }, gS);
        // l'avancement : une lueur orange dans la fente entre le disque et le plateau
        if (t != nullptr && t->lengthSec() > 0)
        {
            const float frac = (float) jlimit (0.0, 1.0, deck.getPositionSec() / t->lengthSec());
            Path arc;
            arc.addCentredArc (j.x, j.y, 107.6f, 107.6f, 0, 0, MathConstants<float>::twoPi * frac, true);
            g.setColour (col::orange.withAlpha (0.3f));
            g.strokePath (arc, PathStrokeType (3.4f));
            g.setColour (col::orange);
            g.strokePath (arc, PathStrokeType (1.4f));
        }
        // le centre (verre noir) : SYNC ; toute l'etiquette est la touche SYNC
        art::draw (g, "jog-center.png", { j.x - 31, j.y - 31, 62, 62 }, gS);
        const bool sync = deck.isSyncOn();
        if (sync)
        {
            g.setGradientFill (ColourGradient (col::orange.withAlpha (0.35f), j.x, j.y, col::orange.withAlpha (0.0f), j.x + 22, j.y, true));
            g.fillEllipse (j.x - 22, j.y - 22, 44, 44);
        }
        text (g, "SYNC", j.x, j.y - 4, 10, 700, sync ? col::orange : Colour (0xff8c8882), Justification::horizontallyCentred, 0.06f);
        if (t != nullptr && t->bpm > 0)
            textTab (g, String (t->bpm * proc.pitchFactor (d), 1), j.x, j.y + 8, 7.5f, 700, col::grey, Justification::horizontallyCentred);
        // le pitch
        const float pitch = deck.isSyncOn() ? jlimit (-1.0f, 1.0f, proc.syncedPitch (d)) : proc.apvts.getRawParameterValue (d == 0 ? "pitchA" : "pitchB")->load();
        const float py = jmap (pitch, -1.0f, 1.0f, kPitchTop, kPitchBot);
        const float px = pitchX (d);
        g.setColour (std::abs (pitch) < 0.004f ? col::yellow : Colour (0xff4a4227));
        g.fillRoundedRectangle (px - 43, (kPitchTop + kPitchBot) / 2 - 3.5f, 8, 7, 1.0f);
        faderCap (g, px, py, 58, 26);
        if (std::abs (pitch) > 0.004f)
        {
            const String s = (pitch > 0 ? "+" : "") + String (pitch * MMDecksProcessor::kPitchRange * 100.0, 2) + "%";
            textTab (g, s, px - 36, py, 10, 700, col::orange, Justification::right);
        }
    }

    void paintMixer (Graphics& g)
    {
        // l'ecran des effets
        const int ti = jlimit (0, 5, roundToInt (pv ("fxTime") * 5.0f));
        {
            const auto eb = fxScreen();
            text (g, "EFFECTS", eb.getX() + 18, eb.getCentreY(), 19, 700, col::bone);
            const float bx = eb.getRight() - 16;
            const String bpm = String (proc.displayBpm(), 1);
            const float wb = textWidth ("BPM", 10, 700, 0.05f);
            text (g, "BPM", bx, eb.getCentreY() + 1, 10, 700, col::dim, Justification::right, 0.05f);
            const float wv = textTab (g, bpm, bx - wb - 6, eb.getCentreY(), 19, 700, col::bone, Justification::right);
            const float xt = bx - wb - 6 - wv - 16;
            const float wt = textWidth (MMDecksProcessor::kFxTimeNames[ti], 19, 700);
            text (g, MMDecksProcessor::kFxTimeNames[ti], xt, eb.getCentreY(), 19, 700, col::orange, Justification::right);
            text (g, "TIME", xt - wt - 6, eb.getCentreY() + 1, 10, 700, col::dim, Justification::right, 0.05f);
        }
        for (int i = 0; i < 6; ++i)
            pad (g, timeBtn (i), i == ti ? 1.0f : 0.0f);
        for (int i = 0; i < 7; ++i)
            knobSmall (g, fxKnobC (i).x, fxKnobC (i).y, kFxR, pv ("fx" + String (i)));
        selector (g, fxToC().x, fxToC().y, 30, fxToAngle (jlimit (0, 4, roundToInt (pv ("fxTo") * 4.0f))));
        for (int c = 0; c < 2; ++c)
        {
            for (int r = 0; r < 5; ++r)
                knob (g, kChX[c], knobY (r), knobR (r), pv (chParam (c, knobParam (r))), r == 4);
            // le crete-metre
            const float lvl = meterLevel[(size_t) c];
            const float mx = kChX[c] + 62;
            for (int s = 0; s < 16; ++s)
            {
                const float y = (728 - OY) - (s + 1) * 20.5f + 6;
                const Colour onC = s >= 14 ? col::red : (s >= 11 ? col::orange : Colour (0xffe9e2cf));
                led (g, { mx - 6, y, 12, 14 }, onC, lvl > (float) s / 16.0f + 0.001f);
            }
            faderCap (g, faderX (c), jmap (pv (chParam (c, "fader")), 1.0f, 0.0f, kFaderTop, kFaderBot));
        }
        knob (g, masterC().x, masterC().y, 28, pv ("master"));
        for (int s = 0; s < 2; ++s)
        {
            const float lvl = masterLevel[(size_t) s];
            const float mx = MX (521) + s * 26.0f;
            for (int i = 0; i < 10; ++i)
            {
                const float y = (564 - OY) - (i + 1) * 20.0f + 4;
                const Colour onC = i >= 9 ? col::red : (i >= 7 ? col::orange : Colour (0xffe9e2cf));
                led (g, { mx - 6.5f, y, 13, 14 }, onC, lvl > (float) i / 10.0f + 0.001f);
            }
        }
        // REC MIX
        {
            const double now = Time::getMillisecondCounterHiRes() * 0.001;
            const float blink = (float) (0.55 + 0.45 * std::sin (now * 6.0));
            pad (g, recMixPad(), proc.isRecMix() ? blink : 0.0f, PadLight::Red, "REC MIX", 13, Colour (0xffff6a50));
            const String s = proc.isRecMix() ? clock (proc.recMixSec()) : (proc.lastRecording.existsAsFile() ? "SAVED" : "~/MUSIC/MM-DECKS");
            text (g, s, recMixPad().getCentreX(), recMixPad().getBottom() + 14, proc.isRecMix() ? 15.0f : 9.0f, 700,
                  proc.isRecMix() ? col::red : col::grey, Justification::centred, 0.12f);
        }
        paintLooper (g);
        // MACHINES et SYNC : les anneaux de LED et leurs signes
        {
            const auto m = machinesC();
            const bool any = proc.decks[0].isPlaying() || proc.decks[1].isPlaying();
            ledRing (g, m, 36, Colour (0xffd9bd34), any ? 1.0f : 0.0f);
            Path tri;
            tri.addTriangle (m.x - 10, m.y - 7.5f, m.x - 10, m.y + 7.5f, m.x + 1, m.y);
            g.setColour (col::cream);
            g.fillPath (tri);
            g.fillRect (m.x + 3.5f, m.y - 7.5f, 2.6f, 15.0f);
            g.fillRect (m.x + 8.0f, m.y - 7.5f, 2.6f, 15.0f);
            const auto s = syncC();
            ledRing (g, s, 32, col::orange, proc.hostSync ? 1.0f : 0.0f);
            text (g, "SYNC", s.x, s.y, 10, 700, proc.hostSync ? col::orange : col::cream, Justification::horizontallyCentred, 0.12f);
        }
    }

    void paintLooper (Graphics& g)
    {
        auto& lp = proc.looper;
        const int st = lp.getState();
        const int barsIdx = jlimit (0, 3, roundToInt (pv ("looperBars") * 3.0f));
        // l'ecran : l'etat, la longueur, l'avancement
        const auto sc = looperScreen().reduced (10, 8);
        const char* names[6] = { "EMPTY", "WAITING BEAT", "RECORDING", "PLAYING", "STOPPED", "OVERDUB" };
        const Colour cs[6] = { col::dim, col::yellow, col::red, col::orange, col::bone, col::red };
        text (g, names[st], sc.getX(), sc.getY() + 8, 13, 700, cs[st], Justification::centredLeft, 0.12f);
        const String len = lp.getLengthSec() > 0 && st != Looper::Armed && st != Looper::Recording
                               ? String (lp.getLengthSec(), 1) + "s"
                               : String (MMDecksProcessor::kLooperBars[barsIdx]) + (barsIdx == 0 ? " BAR" : " BARS");
        textTab (g, len, sc.getRight(), sc.getY() + 8, 12, 600, col::dim, Justification::right);
        const auto bar = Rectangle<float> (sc.getX(), sc.getBottom() - 9, sc.getWidth(), 6);
        g.setColour (col::faint);
        g.fillRoundedRectangle (bar, 3);
        if (st == Looper::Recording || st == Looper::Playing || st == Looper::Overdub)
        {
            g.setColour (cs[st]);
            g.fillRoundedRectangle (bar.withWidth (jmax (6.0f, bar.getWidth() * jlimit (0.0f, 1.0f, lp.getProgress()))), 3);
        }
        knobSmall (g, looperLevelC().x, looperLevelC().y, 22, pv ("looperLevel"));
        const char* bars[4] = { "1", "2", "4", "8" };
        for (int i = 0; i < 4; ++i)
            pad (g, barsPad (i), i == barsIdx ? 1.0f : 0.0f, PadLight::Orange, bars[i], 16);
        const double now = Time::getMillisecondCounterHiRes() * 0.001;
        const float blink = (float) (0.55 + 0.45 * std::sin (now * 6.0));
        pad (g, looperPad (0), st == Looper::Recording || st == Looper::Overdub ? 1.0f : (st == Looper::Armed ? blink : 0.0f), PadLight::Red,
             st == Looper::Playing || st == Looper::Overdub ? "DUB" : "REC", 14, Colour (0xffff6a50));
        pad (g, looperPad (1), st == Looper::Playing || st == Looper::Overdub ? 1.0f : 0.0f, PadLight::Orange,
             st == Looper::Playing || st == Looper::Overdub ? "STOP" : "PLAY", 14);
        pad (g, looperPad (2), 0.0f, PadLight::Orange, "CLEAR", 13);
    }

    // --- crete-metres, chute douce ; l'ecran revient au morceau qui arrive ---
    void tick()
    {
        for (int c = 0; c < 2; ++c)
        {
            const float pk = jmax (proc.meter (c + 2, 0), proc.meter (c + 2, 1));
            const float v = pk <= 0.0f ? 0.0f : jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (pk) + 48.0f) / 51.0f);
            meterLevel[(size_t) c] = jmax (v, meterLevel[(size_t) c] - 0.035f);
        }
        for (int s = 0; s < 2; ++s)
        {
            const float pk = proc.masterMeter (s);
            const float v = pk <= 0.0f ? 0.0f : jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (pk) + 48.0f) / 51.0f);
            masterLevel[(size_t) s] = jmax (v, masterLevel[(size_t) s] - 0.035f);
        }
        for (int d = 0; d < 2; ++d)
        {
            auto t = proc.decks[(size_t) d].getTrack();
            if (t.get() != lastTrack[(size_t) d])
            {
                // un morceau vient d'arriver sur la platine : l'ecran montre sa forme d'onde
                lastTrack[(size_t) d] = t.get();
                if (t != nullptr)
                    browsing[(size_t) d] = false;
            }
        }
        updateSearch();
        repaint();
    }

    // --- souris ---
    enum class Hit { None, Knob, Fader, Pitch, Jog, JogCentre, Cue, Bend, PitchPad, List, Tab, HotCue, Loop, Sampler, RecDeck, RecMix, Time, FxTo,
                     Machines, Sync, Play, Back, Overview, Wave, Zoom, LooperBars, LooperPad };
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
            t.deck = d;
            if (screenBox (d).contains (p))
            {
                if (showList (d))
                {
                    for (int i = 0; i < 7; ++i)
                        if (tabPill (d, i).contains (p) && ! (i == 5 && proc.decks[(size_t) d].getTrack() == nullptr)) { t.type = Hit::Tab; t.index = i; return t; }
                    if (listBox (d).contains (p)) { t.type = Hit::List; return t; }
                }
                else
                {
                    if (backBtn (d).contains (p)) { t.type = Hit::Back; return t; }
                    if (overBox (d).contains (p)) { t.type = Hit::Overview; return t; }
                    for (int i = 0; i < 2; ++i)
                        if (zoomBtn (d, i).expanded (4).contains (p)) { t.type = Hit::Zoom; t.index = i; return t; }
                    if (waveBox (d).contains (p)) { t.type = Hit::Wave; return t; }
                }
                t.type = Hit::None;
                return t;
            }
            for (int i = 0; i < Deck::kHotCues; ++i)
                if (hotPad (d, i).expanded (3).contains (p)) { t.type = Hit::HotCue; t.index = i; return t; }
            for (int i = 0; i < 4; ++i)
                if (loopPad (d, i).expanded (3).contains (p)) { t.type = Hit::Loop; t.index = i; return t; }
            for (int i = 0; i < 2; ++i)
                if (smplPad (d, i).expanded (3).contains (p)) { t.type = Hit::Sampler; t.index = i; return t; }
            if (recPad (d).expanded (3).contains (p)) { t.type = Hit::RecDeck; return t; }
            for (int i = 0; i < 2; ++i)
                if (bendPad (d, i).expanded (3).contains (p)) { t.type = Hit::Bend; t.index = i; return t; }
            for (int i = 0; i < 2; ++i)
                if (pitchPad (d, i).expanded (3).contains (p)) { t.type = Hit::PitchPad; t.index = i; return t; }
            if (inCircle (p, cueC (d), kCueR)) { t.type = Hit::Cue; return t; }
            if (inCircle (p, playC (d), kCueR)) { t.type = Hit::Play; return t; }
            if (inCircle (p, jogC (d), 46)) { t.type = Hit::JogCentre; return t; }
            if (inCircle (p, jogC (d), 112)) { t.type = Hit::Jog; return t; }
            if (Rectangle<float> (pitchX (d) - 32, kPitchTop - 16, 64, kPitchBot - kPitchTop + 32).contains (p))
            {
                t.type = Hit::Pitch; t.param = d == 0 ? "pitchA" : "pitchB"; return t;
            }
        }
        t.deck = -1;
        for (int i = 0; i < 6; ++i)
            if (timeBtn (i).expanded (3).contains (p)) { t.type = Hit::Time; t.index = i; return t; }
        for (int i = 0; i < 7; ++i)
            if (inCircle (p, fxKnobC (i), kFxR + 4)) { t.type = Hit::Knob; t.param = "fx" + String (i); return t; }
        if (inCircle (p, fxToC(), 36)) { t.type = Hit::FxTo; t.param = "fxTo"; return t; }
        if (inCircle (p, masterC(), 33)) { t.type = Hit::Knob; t.param = "master"; return t; }
        if (inCircle (p, looperLevelC(), 27)) { t.type = Hit::Knob; t.param = "looperLevel"; return t; }
        if (recMixPad().expanded (3).contains (p)) { t.type = Hit::RecMix; return t; }
        for (int i = 0; i < 4; ++i)
            if (barsPad (i).expanded (3).contains (p)) { t.type = Hit::LooperBars; t.index = i; return t; }
        for (int i = 0; i < 3; ++i)
            if (looperPad (i).expanded (3).contains (p)) { t.type = Hit::LooperPad; t.index = i; return t; }
        if (inCircle (p, machinesC(), 36)) { t.type = Hit::Machines; return t; }
        if (inCircle (p, syncC(), 32)) { t.type = Hit::Sync; return t; }
        for (int c = 0; c < 2; ++c)
        {
            for (int r = 0; r < 5; ++r)
                if (inCircle (p, { kChX[c], knobY (r) }, knobR (r) + 5)) { t.type = Hit::Knob; t.param = chParam (c, knobParam (r)); return t; }
            if (Rectangle<float> (faderX (c) - 32, kFaderTop - 16, 64, kFaderBot - kFaderTop + 32).contains (p))
            {
                t.type = Hit::Fader; t.param = chParam (c, "fader"); t.index = c; return t;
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
    void setChoice (const String& id, float v)
    {
        beginGesture (id);
        setParam (id, v);
        endGesture (id);
    }

    float angleOf (Point<float> p, Point<float> c) const { return std::atan2 (p.x - c.x, -(p.y - c.y)); }

    void seekOverview (int d, Point<float> p)
    {
        auto t = proc.decks[(size_t) d].getTrack();
        if (t == nullptr)
            return;
        const auto ob = overBox (d);
        proc.decks[(size_t) d].seekSeconds (jlimit (0.0f, 1.0f, (p.x - ob.getX()) / ob.getWidth()) * t->lengthSec());
    }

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
            if (t.type == Hit::FxTo)
                selectFxTo (p);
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
                // un pas : 0,05 % de tempo
                setChoice (id, pv (id) + (t.index == 0 ? -1.0f : 1.0f) * (0.0005f / (float) MMDecksProcessor::kPitchRange) / 2.0f);
                break;
            }
            case Hit::JogCentre: break; // au relachement, sans glisser
            case Hit::Jog:
                deck.jogTouch (true);
                t.startAngle = angleOf (p, jogC (t.deck));
                break;
            case Hit::HotCue:
                if (e.mods.isShiftDown() || e.mods.isPopupMenu())
                    deck.hotCueClear (t.index);
                else
                {
                    deck.hotCuePress (t.index);
                    hotHeld = t.deck * 4 + t.index;
                }
                proc.rememberCues (t.deck);
                break;
            case Hit::Loop:
            {
                const int beats[4] = { 1, 2, 4, 8 };
                deck.loopBeats (beats[t.index]);
                break;
            }
            case Hit::Sampler:
                if (t.index == 0) deck.captureSample();
                else deck.playSample();
                break;
            case Hit::RecDeck: proc.toggleRecDeck (t.deck); break;
            case Hit::RecMix: proc.toggleRecMix(); break;
            case Hit::Time: setChoice ("fxTime", t.index / 5.0f); break;
            case Hit::LooperBars: setChoice ("looperBars", t.index / 3.0f); break;
            case Hit::LooperPad:
                proc.looper.press (t.index == 0 ? Looper::Rec : t.index == 1 ? Looper::PlayStop : Looper::Clear);
                break;
            case Hit::Machines: proc.machinesPlayPause(); break;
            case Hit::Sync: proc.hostSync = ! proc.hostSync.load(); break;
            case Hit::Tab: clickTab (t.deck, t.index); break;
            case Hit::List: clickList (t.deck, p, e.getNumberOfClicks()); break;
            case Hit::Back: browsing[(size_t) t.deck] = true; scroll[(size_t) t.deck] = 0; updateSearch(); break;
            case Hit::Overview: seekOverview (t.deck, p); break;
            case Hit::Zoom: zoomBy (t.deck, t.index == 0 ? 2.0 : 0.5); break;
            case Hit::Wave: t.startValue = p.x; break;
            default: break;
        }
        repaint();
    }

    void zoomBy (int d, double k)
    {
        zoom[(size_t) d] = jlimit (2.0, 32.0, zoom[(size_t) d] * k);
    }

    void selectFxTo (Point<float> p)
    {
        // le selecteur suit l'angle de la souris : A, ALL, B
        const float a = angleOf (p, fxToC());
        const int idx[3] = { 2, 4, 3 };
        int best = 4;
        float bd = 99;
        for (int i : idx)
        {
            const float dd = std::abs (a - fxToAngle (i));
            if (dd < bd) { bd = dd; best = i; }
        }
        setParam ("fxTo", best / 4.0f);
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
            case Hit::FxTo: selectFxTo (p); break;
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
            case Hit::Overview: seekOverview (t.deck, p); break;
            case Hit::Wave:
            {
                // glisser la forme d'onde la deplace sous la tete (comme la main sur le plateau)
                const double secPerPx = zoom[(size_t) t.deck] / waveBox (t.deck).getWidth();
                const double dt = -(p.x - t.startValue) * secPerPx;
                t.startValue = p.x;
                proc.decks[(size_t) t.deck].jogMove (dt / 1.8);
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
        hotHeld = -1;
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
        if (t.type == Hit::Wave || t.type == Hit::Overview)
        {
            zoomBy (t.deck, w.deltaY > 0 ? 0.8 : 1.25);
            repaint();
            return;
        }
        if (t.param.isNotEmpty() && t.type != Hit::FxTo)
        {
            const float step = (w.deltaY >= 0 ? 1.0f : -1.0f) * (e.mods.isShiftDown() ? 0.005f : 0.03f) * (t.type == Hit::Pitch ? -0.2f : 1.0f);
            setChoice (t.param, pv (t.param) + step);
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
        {
            // DONE : la liste se ferme, l'ecran revient a la forme d'onde (comme le site)
            browsing[(size_t) d] = false;
            updateSearch();
        }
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
            // v5 : la platine prend le premier morceau (un dossier : son premier), sauf si elle joue
            // (Mika : "Toujours pas de waveforme quand on load une track !")
            if (proc.addAndLoad (paths, d))
                browsing[(size_t) d] = false;
            if (tabs[(size_t) d] >= 2)
                tabs[(size_t) d] = 0;
            scroll[(size_t) d] = 0;
            updateSearch();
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
        proc.log ("CLICK list deck " + String (d) + " row " + String (row) + " idx " + String (idx) + "/" + String ((int) items.size())
                  + " x " + String (roundToInt (p.x - lb.getX())) + " clicks " + String (clicks) + (proc.decks[(size_t) d].isPlaying() ? " (playing)" : ""));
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
        selected[(size_t) d] = it.path;
        // un clic charge le morceau, comme sur le site (Mika : "la waveforme ne charge pas") ; si la platine joue,
        // un second clic le confirme (DECK A IS PLAYING: CLICK AGAIN TO LOAD)
        auto& deck = proc.decks[(size_t) d];
        if (clicks > 1 && ! deck.isPlaying())
            return; // le premier clic l'a deja charge
        auto t = deck.getTrack();
        if (t != nullptr && t->path == it.path)
        {
            browsing[(size_t) d] = false; // deja sur la platine : on revient a sa forme d'onde
            updateSearch();
            return;
        }
        const double now = Time::getMillisecondCounterHiRes();
        if (deck.isPlaying() && ! (sure[(size_t) d] == it.path && now - sureAt[(size_t) d] < 2500.0))
        {
            sure[(size_t) d] = it.path;
            sureAt[(size_t) d] = now;
            return;
        }
        sure[(size_t) d] = {};
        proc.loadIntoDeck (d, it.path);
        browsing[(size_t) d] = false; // l'ecran passe au morceau qui se charge
        updateSearch();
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

    struct OverviewCache
    {
        const TrackData* track = nullptr;
        int bins = 0;
        Image image;
    };

    MMDecksProcessor& proc;
    std::array<TextEditor, 2> search;
    std::array<int, 2> tabs { { 0, 0 } }, scroll { { 0, 0 } };
    std::array<bool, 2> keysOn { { false, false } }, browsing { { false, false } };
    std::array<double, 2> zoom { { 8.0, 8.0 } };
    std::array<const TrackData*, 2> lastTrack { { nullptr, nullptr } };
    std::array<OverviewCache, 2> overview;
    std::array<String, 2> selected, sure; // sure : le morceau a recliquer pour remplacer celui qui joue
    std::array<double, 2> sureAt { { 0, 0 } };
    std::array<float, 2> wheelAcc { { 0, 0 } };
    std::array<float, 2> meterLevel {};
    std::array<float, 2> masterLevel {};
    int pitchHeld = -1, hotHeld = -1;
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
    ++liveEditors;
    setResizable (true, true);
    setResizeLimits (kW * 35 / 100, kH * 35 / 100, kW * 125 / 100, kH * 125 / 100);
    getConstrainer()->setFixedAspectRatio ((double) kW / kH);
    // la taille gardee avec le projet, sinon la plus grande qui tient dans l'ecran, jusqu'a 100 % (Mika : "le plugin
    // devrait s'ouvrir plus grand par defaut") ; jamais plus grande que l'ecran (Mika : "j'arrive pas a tout voir")
    int w = proc.editorWidth.load() > 0 ? proc.editorWidth.load() : kW;
    if (auto* dsp = Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = dsp->userArea;
        w = jmin (w, (int) (area.getWidth() * 0.97), (int) ((area.getHeight() - 40) * kW / kH));
    }
    w = jlimit (kW * 35 / 100, kW * 125 / 100, w);
    setSize (w, w * kH / kW);
    startTimerHz (30);
}

MMDecksEditor::~MMDecksEditor()
{
    stopTimer();
    face.reset();
    // la derniere fenetre fermee : les polices et les images partent maintenant, pas a la sortie de l'hote
    if (--liveEditors == 0)
    {
        for (auto& tf : typefaceSlots())
            tf = nullptr;
        art::release();
    }
}

void MMDecksEditor::paint (Graphics& g) { g.fillAll (Colour (0xff070707)); }

void MMDecksEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    face->setTransform (AffineTransform::scale (s));
    face->setBounds (0, 0, kW, kH);
    proc.editorWidth = getWidth();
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

void MMDecksEditor::fileDragEnter (const StringArray& files, int x, int)
{
    proc.log ("DRAG enter " + String (files.size()) + " : " + files.joinIntoString (" | "));
    face->dropHighlight = zoneAt (x, getWidth());
    face->repaint();
}
void MMDecksEditor::fileDragMove (const StringArray&, int x, int) { face->dropHighlight = zoneAt (x, getWidth()); face->repaint(); }
void MMDecksEditor::fileDragExit (const StringArray&) { face->dropHighlight = -1; face->repaint(); }

void MMDecksEditor::filesDropped (const StringArray& files, int x, int)
{
    face->dropHighlight = -1;
    int zone = zoneAt (x, getWidth());
    if (zone == 2)
    {
        // sur la table : la premiere platine vide prend le premier morceau (v5)
        zone = -1;
        for (int d = 0; d < 2 && zone < 0; ++d)
            if (proc.decks[(size_t) d].getTrack() == nullptr && ! proc.decks[(size_t) d].isLoading())
                zone = d;
        if (zone < 0)
            proc.addToLibrary (files);
        else if (proc.addAndLoad (files, zone))
            face->showDeck (zone);
    }
    else if (proc.addAndLoad (files, zone, true)) // sur la platine : elle le prend, meme si elle joue
        face->showDeck (zone);
    face->repaint();
}
} // namespace mmdecks
