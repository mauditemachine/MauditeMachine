#include "PluginEditor.h"

#include "Art.h"
#include "FontData.h"
#include "Presets.h"

namespace mmdelay
{
using namespace juce;

namespace
{
// ---------------------------------------------------------------------------------------------------------------
// Les cotes (les memes que assets/render.py). Face v2 (Mika, 7 dec : "boutons tres petits", la platine "ne sert a
// rien", l'ecran du haut "pas complete") : l'ecran des echos sur toute la largeur, deux rangees de sections, tous les
// knobs en grand (k1).
const Rectangle<float> kMap { 60, 68, 1160, 190 };
const Rectangle<float> kPlot { 84, 100, 1112, 146 }; // le trace dans l'ecran des echos
constexpr float kT0 = 20.0f;                         // la place du coup (DRY) au debut du trace
const Rectangle<float> kTime { 60, 282, 400, 240 };
const Rectangle<float> kFeed { 472, 282, 296, 240 };
const Rectangle<float> kEngine { 780, 282, 220, 240 };
const Rectangle<float> kOut { 1012, 282, 208, 240 };
const Rectangle<float> kRoute { 60, 536, 260, 270 };
const Rectangle<float> kMove { 332, 536, 290, 270 };
const Rectangle<float> kColor { 634, 536, 290, 270 };
const Rectangle<float> kTone { 936, 536, 284, 270 };
const Rectangle<float> kSections[] = { kTime, kFeed, kEngine, kOut, kRoute, kMove, kColor, kTone };
const Point<float> kSel { 890, 398 };                // le selecteur de moteur
constexpr float kSelR = 40.0f;
const Rectangle<float> kPreset { 476, 17, 300, 24 };
const Rectangle<float> kHeaderLive { 796, 12, 440, 34 };

namespace col
{
const Colour silk (0xffd9d3c7), dim (0xff8e887e), faint (0xff4a4640), ink (0xff0b0a09);
const Colour amber (0xffff7a1a), amberHi (0xffffb25a), red (0xffe2412a), screen (0xff030303);
} // namespace col

// ---------------------------------------------------------------------------------------------------------------
// Polices (SF Pro Display, celles du site) : gardees tant qu'une fenetre est ouverte (voir MM-DECKS : un Typeface
// statique detruit apres le registre de JUCE plante l'hote a la sortie)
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
float textWidth (const String& s, float size, int weight, float tracking = 0.0f)
{
    GlyphArrangement ga;
    ga.addLineOfText (font (size, weight, tracking), s, 0, 0);
    return ga.getBoundingBox (0, -1, true).getWidth();
}
// Un texte centre verticalement sur cy
void text (Graphics& g, const String& s, float x, float cy, float size, int weight, Colour c, Justification just = Justification::centredLeft,
           float tracking = 0.0f)
{
    const Font f = font (size, weight, tracking);
    GlyphArrangement ga;
    ga.addLineOfText (f, s, 0, 0);
    const float w = ga.getBoundingBox (0, -1, true).getWidth();
    float x0 = x;
    if (just.testFlags (Justification::horizontallyCentred)) x0 = x - w / 2;
    if (just.testFlags (Justification::right)) x0 = x - w;
    const float base = cy + f.getAscent() * 0.36f;
    Path p;
    ga.createPath (p);
    g.setColour (c);
    g.fillPath (p, AffineTransform::translation (x0, base));
}
void label (Graphics& g, const String& s, float cx, float cy, Colour c = col::silk, float size = 9.5f)
{
    text (g, s, cx, cy, size, 700, c, Justification::horizontallyCentred, 0.16f);
}

float gS = 2.0f; // pixels par unite logique pour les images (fixe avant chaque dessin)

// ---------------------------------------------------------------------------------------------------------------
// Les knobs Moog de MM-ARP (k1 : grand, k3 : petit a capuchon fixe ; sel : le selecteur)
void knobShadow (Graphics& g, float cx, float cy, float r)
{
    const float rr = r * 1.24f, sx = cx + r * 0.06f, sy = cy + r * 0.16f;
    ColourGradient grad (Colour (0xb0000000), sx, sy, Colour (0x00000000), sx + rr, sy, true);
    grad.addColour (0.7, Colour (0x60000000));
    g.setGradientFill (grad);
    g.fillEllipse (sx - rr, sy - rr, 2 * rr, 2 * rr);
}
inline float knobAngle (float v) { return MathConstants<float>::pi * (-0.75f + 1.5f * v); }
void knobBig (Graphics& g, float cx, float cy, float r, float v)
{
    knobShadow (g, cx, cy, r);
    art::drawRotated (g, "k1.png", cx, cy, 288.0f * r / 120.0f, 142.1f, 143.5f, knobAngle (v) - degreesToRadians (30.3f), gS);
}
void selectorKnob (Graphics& g, float cx, float cy, float r, float angle)
{
    knobShadow (g, cx, cy, r * 0.9f);
    const float w = 384.0f * r / 172.83f;
    art::drawRotated (g, "sel.png", cx, cy, w, 190.36f, 190.16f, angle - degreesToRadians (59.65f), gS);
    art::drawRotated (g, "sel-cap.png", cx, cy, w, 190.36f, 190.16f, 0.0f, gS);
}
// Les graduations serigraphiees autour d'un knob
void knobScale (Graphics& g, float cx, float cy, float r, bool centre, int n = 10)
{
    for (int i = 0; i <= n; ++i)
    {
        const float a = MathConstants<float>::pi * (-0.75f + 1.5f * (float) i / (float) n);
        const bool ends = i == 0 || i == n, major = ends || (centre && i * 2 == n);
        const float r0 = r + 4.0f, r1 = r + (major ? 10.0f : 7.0f);
        g.setColour (major ? Colour (0xffb9b3a8) : Colour (0xff6d6860));
        g.drawLine (cx + r0 * std::sin (a), cy - r0 * std::cos (a), cx + r1 * std::sin (a), cy - r1 * std::cos (a), major ? 1.5f : 1.1f);
    }
}
// L'anneau de modulation autour d'un knob : de la valeur de base a la valeur modulee
void modRing (Graphics& g, float cx, float cy, float r, float v0, float v1)
{
    if (std::abs (v1 - v0) < 0.002f)
        return;
    const float rr = r + 5.5f;
    Path p;
    p.addCentredArc (cx, cy, rr, rr, 0, knobAngle (jmin (v0, v1)), knobAngle (jmax (v0, v1)), true);
    g.setColour (col::amber.withAlpha (0.25f));
    g.strokePath (p, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (col::amber);
    g.strokePath (p, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
    const float a = knobAngle (v1);
    g.fillEllipse (cx + rr * std::sin (a) - 3, cy - rr * std::cos (a) - 3, 6, 6);
}

// Une touche pilule a LED (comme MM-ARP) : on = la LED et le texte s'allument
void pillKey (Graphics& g, Rectangle<float> r, const String& s, bool on, Colour accent = col::amber, float size = 9.0f, bool hover = false)
{
    const float rad = r.getHeight() * 0.5f;
    g.setColour (Colour (0x55000000));
    g.fillRoundedRectangle (r.translated (0, 1.5f).expanded (0.5f), rad);
    g.setGradientFill (ColourGradient (Colour (hover ? 0xff34312d : 0xff2a2724), r.getX(), r.getY(), Colour (0xff141311), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, rad);
    g.setColour (Colour (0x1effffff));
    g.drawRoundedRectangle (r.reduced (0.5f), rad, 0.8f);
    const float lx = r.getX() + rad * 0.9f, ly = r.getCentreY();
    if (on)
    {
        g.setColour (accent.withAlpha (0.25f));
        g.fillEllipse (lx - 5, ly - 5, 10, 10);
        g.setColour (accent);
        g.fillEllipse (lx - 2.4f, ly - 2.4f, 4.8f, 4.8f);
        g.setColour (Colours::white.withAlpha (0.6f));
        g.fillEllipse (lx - 1.0f, ly - 1.6f, 1.8f, 1.4f);
    }
    else
    {
        g.setColour (Colour (0xff0d0c0b));
        g.fillEllipse (lx - 2.4f, ly - 2.4f, 4.8f, 4.8f);
    }
    text (g, s, r.getCentreX() + rad * 0.35f, r.getCentreY(), size, 700, on ? col::silk : col::dim, Justification::horizontallyCentred, 0.12f);
}
// Une case de l'ecran (texte ambre sur noir)
void lcdPill (Graphics& g, Rectangle<float> r, const String& s, bool on, float size = 8.5f, bool hover = false)
{
    g.setColour (on ? col::amber.withAlpha (0.18f) : (hover ? Colour (0x16ffffff) : Colour (0x0affffff)));
    g.fillRoundedRectangle (r, 3);
    g.setColour (on ? col::amber : Colour (0x30ffffff));
    g.drawRoundedRectangle (r.reduced (0.5f), 3, on ? 1.2f : 0.8f);
    text (g, s, r.getCentreX(), r.getCentreY(), size, 700, on ? col::amberHi : col::dim, Justification::horizontallyCentred, 0.1f);
}
// L'inverseur a levier de MM-ARP (toggle-body / toggle-lever, 240 x 110) ; sa LED a droite quand il est leve
void toggleSwitch (Graphics& g, Rectangle<float> r, bool on)
{
    art::draw (g, "toggle-body.png", r, gS);
    art::draw (g, on ? "toggle-lever-on.png" : "toggle-lever-off.png", r, gS);
    const float lx = r.getRight() + 6, ly = r.getCentreY();
    if (on)
    {
        g.setColour (col::amber.withAlpha (0.25f));
        g.fillEllipse (lx - 5, ly - 5, 10, 10);
        g.setColour (col::amber);
        g.fillEllipse (lx - 2.3f, ly - 2.3f, 4.6f, 4.6f);
    }
    else
    {
        g.setColour (Colour (0xff0d0c0b));
        g.fillEllipse (lx - 2.3f, ly - 2.3f, 4.6f, 4.6f);
    }
}

// Les menus deroulants aux couleurs de la face
struct MenuLook : public LookAndFeel_V4
{
    MenuLook()
    {
        setColour (PopupMenu::backgroundColourId, Colour (0xff121110));
        setColour (PopupMenu::textColourId, col::silk);
        setColour (PopupMenu::headerTextColourId, col::dim);
        setColour (PopupMenu::highlightedBackgroundColourId, col::amber.withAlpha (0.22f));
        setColour (PopupMenu::highlightedTextColourId, col::amberHi);
    }
    Font getPopupMenuFont() override { return font (14.0f, 700, 0.06f); }
    void drawPopupMenuBackground (Graphics& g, int w, int h) override
    {
        g.fillAll (findColour (PopupMenu::backgroundColourId));
        g.setColour (Colour (0x30ffffff));
        g.drawRect (0, 0, w, h, 1);
    }
};


String fmtFreq (float f) { return f >= 1000.0f ? String (f / 1000.0f, f >= 10000.0f ? 1 : 2) + " kHz" : String (roundToInt (f)) + " Hz"; }
String fmtDb (float d) { return (d > 0.05f ? "+" : "") + String (d, 1) + " dB"; }
String fmtSigned (float v) { return (v > 0.005f ? "+" : "") + String (roundToInt (v * 100.0f)); }

// Un texte coupe en lignes (au mot) pour tenir dans maxW, centre sur cx, la premiere ligne sur y
void wrapped (Graphics& g, const String& s, float cx, float y, float size, Colour c, float maxW, float lineH)
{
    StringArray words;
    words.addTokens (s, " ", "");
    String line;
    for (int i = 0; i < words.size(); ++i)
    {
        const String next = line.isEmpty() ? words[i] : line + " " + words[i];
        if (line.isNotEmpty() && textWidth (next, size, 700, 0.12f) > maxW)
        {
            text (g, line, cx, y, size, 700, c, Justification::horizontallyCentred, 0.12f);
            y += lineH;
            line = words[i];
        }
        else
            line = next;
    }
    if (line.isNotEmpty())
        text (g, line, cx, y, size, 700, c, Justification::horizontallyCentred, 0.12f);
}

// Ce que fait chaque routage, en une phrase (sous les touches)
const char* modeHint (int m)
{
    static const char* h[] = { "LEFT AND RIGHT REPEAT ON THEIR OWN TIME", "THE INPUT BOUNCES LEFT, RIGHT, LEFT, RIGHT",
                               "EACH SIDE FEEDS THE OTHER, THE STEREO STAYS WIDE", "THREE PLAYBACK HEADS AT 1/3, 2/3 AND 1 OF TIME L" };
    return h[jlimit (0, 3, m)];
}
} // namespace


// =================================================================================================================
class Face : public Component
{
public:
    explicit Face (MMDelayProcessor& p) : proc (p)
    {
        setOpaque (true);
        setLookAndFeel (&look);
        buildControls();
        resolve();
        loadLogo();
    }
    ~Face() override { setLookAndFeel (nullptr); }

    // ---------------------------------------------------------------------------------------------------------
    // Les commandes
    enum class Kind { Knob, Selector, Toggle, Key, ChoiceValue, BoolPill };
    struct Ctl
    {
        Kind kind;
        std::function<String()> pid;
        Point<float> c;
        float r = 0;
        Rectangle<float> hit;
        String name;
        int value = 0;            // ChoiceValue : la valeur posee au clic
        std::function<String (float)> fmt;
        bool centre = false;
        RangedAudioParameter* prm = nullptr;
        float last = -1.0f;
        std::function<bool()> dim; // grisee quand elle ne sert pas
        Rectangle<float> area;     // ce qui est redessine quand elle change (sa section)
    };
    std::vector<Ctl> ctls;
    MenuLook look;

    bool synced() const { return value ("sync") > 0.5f; }
    bool linked() const { return value ("link") > 0.5f || (int) value ("mode") == 3; }

    static Rectangle<float> sectionOf (Point<float> p)
    {
        for (auto& s : kSections)
            if (s.contains (p)) return s;
        return {};
    }
    void addKnob (std::function<String()> pid, float cx, float cy, float r, const String& name, std::function<String (float)> fmt,
                  bool centre = false, std::function<bool()> dim = {})
    {
        Ctl c { Kind::Knob, std::move (pid), { cx, cy }, r, Rectangle<float> (cx - r - 6, cy - r - 6, 2 * r + 12, 2 * r + 12), name, 0, std::move (fmt), centre };
        c.dim = std::move (dim);
        c.area = sectionOf (c.c);
        ctls.push_back (std::move (c));
    }
    void addPill (Kind k, const String& pid, Rectangle<float> r, const String& name, int v = 0, std::function<bool()> dim = {})
    {
        Ctl c { k, [p = pid] { return p; }, r.getCentre(), 0, r, name, v };
        c.dim = std::move (dim);
        c.area = sectionOf (c.c);
        ctls.push_back (std::move (c));
    }
    void addToggle (const String& pid, Point<float> centre, const String& name)
    {
        Ctl c { Kind::Toggle, [p = pid] { return p; }, centre, 0, Rectangle<float> (66, 30).withCentre (centre), name };
        c.area = sectionOf (c.c);
        ctls.push_back (std::move (c));
    }

    String timeText (int side) const
    {
        const bool r = side == 1 && ! linked();
        if (synced()) return divNames()[(int) value (r ? "divr" : "divl")];
        const float ms = value (r ? "timer" : "timel");
        return ms >= 1000.0f ? String (ms / 1000.0f, 2) + " s" : String (ms, ms < 10 ? 1 : 0) + " ms";
    }

    void buildControls()
    {
        auto fixed = [] (const char* s) { return [p = String (s)] { return p; }; };
        auto fPct = [] (float v) { return String (roundToInt (v)) + " %"; };

        // --- le temps ---
        addKnob ([this] { return synced() ? String ("divl") : String ("timel"); }, 140, 386, 46, "TIME L", [this] (float) { return timeText (0); });
        addKnob ([this] { return synced() ? String ("divr") : String ("timer"); }, 276, 386, 46, "TIME R", [this] (float) { return timeText (1); }, false,
                 [this] { return linked(); });
        addKnob (fixed ("offset"), 404, 384, 30, "R OFFSET", [] (float v) { return (v > 0.05f ? "+" : "") + String (v, 1) + " ms"; }, true);
        addPill (Kind::BoolPill, "sync", { 262, 289, 90, 24 }, "SYNC");
        addPill (Kind::BoolPill, "link", { 358, 289, 90, 24 }, "LINK L-R", 0, [this] { return (int) value ("mode") == 3; });

        // --- les repetitions : le retour, le melange, FREEZE ---
        addKnob (fixed ("fb"), 560, 396, 50, "FEEDBACK", fPct);
        addKnob (fixed ("mix"), 702, 362, 38, "MIX", fPct, false, [this] { return value ("wetonly") > 0.5f; });
        {
            Ctl c { Kind::Key, fixed ("freeze"), { 702, 457 }, 0, Rectangle<float> (652, 436, 100, 42), "FREEZE" };
            c.area = kFeed;
            ctls.push_back (c);
        }

        // --- le moteur ---
        {
            Ctl sel { Kind::Selector, fixed ("engine"), kSel, kSelR, Rectangle<float> (kSelR * 2 + 16, kSelR * 2 + 16).withCentre (kSel), "ENGINE" };
            sel.area = kEngine;
            ctls.push_back (sel);
        }

        // --- la sortie ---
        addKnob (fixed ("in"), 1066, 358, 30, "INPUT", fmtDb, true);
        addKnob (fixed ("out"), 1166, 358, 30, "OUTPUT", fmtDb, true);
        addKnob (fixed ("width"), 1066, 458, 30, "WIDTH", fPct);
        addToggle ("wetonly", { 1166, 458 }, "WET ONLY");

        // --- le routage ---
        for (int i = 0; i < 4; ++i)
            addPill (Kind::ChoiceValue, "mode", { 76 + 120.0f * (float) (i % 2), 574 + 42.0f * (float) (i / 2), 112, 34 }, modeNames()[i], i);
        for (int i = 0; i < 3; ++i)
            addPill (Kind::BoolPill, "head" + String (i + 1), { 76 + 80.0f * (float) i, 736, 72, 30 }, "HEAD " + String (i + 1), 0,
                     [this] { return (int) value ("mode") != 3; });

        // --- le mouvement ---
        addKnob (fixed ("wow"), 404, 614, 34, "WOW", fPct);
        addKnob (fixed ("flutter"), 550, 614, 34, "FLUTTER", fPct);
        addKnob (fixed ("moddepth"), 404, 728, 34, "CHORUS", fPct);
        addKnob (fixed ("modrate"), 550, 728, 34, "RATE", [] (float v) { return String (v, v < 1 ? 2 : 1) + " Hz"; }, false,
                 [this] { return value ("moddepth") < 0.5f; });

        // --- la couleur ---
        addKnob (fixed ("drive"), 706, 614, 34, "DRIVE", [] (float v) { return String (v, 1); });
        addKnob (fixed ("diffuse"), 852, 614, 34, "DIFFUSE", fPct);
        addKnob (fixed ("pitch"), 706, 728, 34, "PITCH",
                 [] (float v) { return std::abs (v) < 0.05f ? String ("OFF") : (v > 0 ? "+" : "") + String (v, std::abs (v - std::round (v)) < 0.05f ? 0 : 1) + " ST"; }, true);
        addToggle ("reverse", { 852, 728 }, "REVERSE");

        // --- filtres et ducking ---
        addKnob (fixed ("lowcut"), 1006, 614, 34, "LOW CUT", [] (float v) { return v <= 20.5f ? String ("OFF") : fmtFreq (v); });
        addKnob (fixed ("highcut"), 1150, 614, 34, "HIGH CUT", [] (float v) { return v >= 19900 ? String ("OFF") : fmtFreq (v); });
        addKnob (fixed ("duck"), 1006, 728, 34, "DUCK", [] (float v) { return v < 0.5f ? String ("OFF") : String (roundToInt (v)) + " %"; });
        addKnob (fixed ("duckrel"), 1150, 728, 34, "RELEASE", [] (float v) { return String (roundToInt (v)) + " ms"; }, false,
                 [this] { return value ("duck") < 0.5f; });
    }

    void resolve()
    {
        for (auto& c : ctls)
        {
            c.prm = proc.apvts.getParameter (c.pid());
            c.last = -1.0f;
        }
    }

    RangedAudioParameter* param (const String& pid) const { return proc.apvts.getParameter (pid); }
    float value (const String& pid) const { return proc.get (pid); }

    void loadLogo()
    {
        for (int i = 0; i < ArtData::namedResourceListSize; ++i)
            if (String (ArtData::originalFilenames[i]) == "wordmark.svg")
            {
                int size = 0;
                if (auto* data = ArtData::getNamedResource (ArtData::namedResourceList[i], size))
                    wordmark = Drawable::createFromImageData (data, (size_t) size);
            }
    }

    // ---------------------------------------------------------------------------------------------------------
    float currentScale() const
    {
        const float t = std::sqrt (std::abs (getTransform().getDeterminant()));
        float disp = 1.0f;
        if (auto* top = getTopLevelComponent())
            if (auto* peer = top->getPeer())
                disp = (float) peer->getPlatformScaleFactor();
        if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay())
            disp = jmax (disp, (float) d->scale);
        return jmax (0.25f, t * disp * forcedScale);
    }
    float forcedScale = 1.0f;

    static void sectionTitle (Graphics& g, Rectangle<float> r, const String& s)
    {
        text (g, s, r.getX() + 16, r.getY() + 18, 11, 700, col::amberHi, Justification::centredLeft, 0.16f);
    }

    void renderBackground()
    {
        bgScale = currentScale();
        background = Image (Image::RGB, roundToInt (getWidth() * bgScale), roundToInt (getHeight() * bgScale), false);
        Graphics g (background);
        g.addTransform (AffineTransform::scale (bgScale));
        gS = bgScale;
        art::draw (g, "panel.jpg", { 0, 0, (float) getWidth(), (float) getHeight() }, gS);

        if (wordmark != nullptr)
        {
            const float h = 14.0f, w = h * 972.0f / 57.0f;
            Image m (Image::ARGB, roundToInt (w * bgScale), roundToInt (h * bgScale), true);
            {
                Graphics mg (m);
                wordmark->drawWithin (mg, Rectangle<float> (0, 0, w * bgScale, h * bgScale), RectanglePlacement::stretchToFit, 1.0f);
            }
            g.setColour (col::silk);
            g.drawImage (m, Rectangle<float> (66, 23, w, h), RectanglePlacement::stretchToFit, true);
        }
        text (g, "MM-DELAY", 322, 30, 19, 600, col::silk, Justification::centredLeft, 0.14f);
        text (g, "FIRMWARE V.1.1 / 2026", 1226, 37, 7.0f, 700, col::faint, Justification::right, 0.18f);

        // titres des sections
        sectionTitle (g, kTime, "TIME");
        sectionTitle (g, kFeed, "REPEATS");
        sectionTitle (g, kEngine, "ENGINE");
        sectionTitle (g, kOut, "OUTPUT");
        sectionTitle (g, kRoute, "ROUTING");
        sectionTitle (g, kMove, "MOVEMENT");
        sectionTitle (g, kColor, "COLOR");
        sectionTitle (g, kTone, "FILTER & DUCK");
        text (g, "PLAYBACK HEADS", kRoute.getX() + 16, 722, 8.0f, 700, col::dim, Justification::centredLeft, 0.18f);

        // graduations autour des knobs
        for (auto& c : ctls)
            if (c.kind == Kind::Knob)
                knobScale (g, c.c.x, c.c.y, c.r, c.centre, c.r >= 38 ? 10 : 8);
        // les chiffres du FEEDBACK (0 a 110 %) et la zone d'auto-oscillation au-dela de 100
        for (auto& fb : ctls)
        {
            if (fb.name != "FEEDBACK") continue;
            for (int i = 0; i <= 100; i += 20)
            {
                const float a = knobAngle ((float) i / 110.0f);
                text (g, String (i), fb.c.x + 70 * std::sin (a), fb.c.y - 70 * std::cos (a), 8.5f, 700, col::dim, Justification::horizontallyCentred);
            }
            Path p;
            p.addCentredArc (fb.c.x, fb.c.y, 61, 61, 0, knobAngle (100.0f / 110.0f), knobAngle (1.0f), true);
            g.setColour (col::red.withAlpha (0.85f));
            g.strokePath (p, PathStrokeType (2.6f));
        }
        // les traits du selecteur de moteur
        for (int i = 0; i < engineNames().size(); ++i)
        {
            const auto tk0 = enginePos (i, kSelR + 5), tk1 = enginePos (i, kSelR + 11);
            g.setColour (Colour (0xff8e887e));
            g.drawLine (tk0.x, tk0.y, tk1.x, tk1.y, 1.4f);
        }
        // l'ecran des echos : le titre ; l'aide sous l'ecran
        text (g, "ECHO MAP", kMap.getX() + 18, 85, 9.0f, 700, col::dim, Justification::centredLeft, 0.22f);
        {
            float x = 66;
            auto part = [&] (const String& s, Colour c) {
                text (g, s, x, 270, 8.0f, 700, c, Justification::centredLeft, 0.14f);
                x += textWidth (s, 8.0f, 700, 0.14f) + 4;
            };
            part ("DRAG AN ECHO SIDEWAYS:", col::dim);
            part ("TIME", col::silk);
            part ("   UP / DOWN:", col::dim);
            part ("FEEDBACK", col::silk);
            part ("   DOUBLE-CLICK:", col::dim);
            part ("FREEZE", col::silk);
            part ("   DOUBLE-CLICK A KNOB:", col::dim);
            part ("RESET", col::silk);
        }
    }

    Point<float> enginePos (int i, float rad) const
    {
        const int n = engineNames().size();
        const float a = degreesToRadians (-120.0f + 240.0f * (float) i / (float) (n - 1));
        return { kSel.x + rad * std::sin (a), kSel.y - rad * std::cos (a) };
    }

    // ---------------------------------------------------------------------------------------------------------
    void paint (Graphics& g) override
    {
        if (background.isNull() || std::abs (bgScale - currentScale()) > 0.001f)
            renderBackground();
        gS = bgScale;
        const auto clip = g.getClipBounds().toFloat();
        g.drawImage (background, getLocalBounds().toFloat());

        if (clip.intersects (kHeaderLive.getUnion (kPreset.expanded (4)))) paintHeader (g);
        if (clip.intersects (kMap)) paintMap (g);
        if (clip.intersects (kTime)) paintTimeExtras (g);
        if (clip.intersects (kEngine)) paintEngine (g);
        if (clip.intersects (kRoute)) paintRouteHint (g);
        for (int i = 0; i < (int) ctls.size(); ++i)
            if (clip.intersects (ctls[(size_t) i].hit.expanded (14, 26))) paintCtl (g, i);
    }

    String drawnPreset;
    void paintHeader (Graphics& g)
    {
        const auto pr = kPreset;
        g.setColour (Colour (0x2affffff));
        g.drawRoundedRectangle (pr.translated (0, 1).expanded (0.6f), 5, 1);
        g.setColour (col::screen);
        g.fillRoundedRectangle (pr, 5);
        text (g, "<", pr.getX() + 14, pr.getCentreY(), 12, 700, hoverZone == 1 ? col::amberHi : col::dim, Justification::horizontallyCentred);
        text (g, ">", pr.getRight() - 14, pr.getCentreY(), 12, 700, hoverZone == 2 ? col::amberHi : col::dim, Justification::horizontallyCentred);
        drawnPreset = proc.presetName;
        text (g, drawnPreset, pr.getCentreX(), pr.getCentreY(), 11, 700, hoverZone == 3 ? col::amberHi : col::amber, Justification::horizontallyCentred, 0.12f);
        // le tempo de l'hote
        const Rectangle<float> tb (800, 17, 120, 24);
        g.setColour (Colour (0x2affffff));
        g.drawRoundedRectangle (tb.translated (0, 1).expanded (0.6f), 5, 1);
        g.setColour (col::screen);
        g.fillRoundedRectangle (tb, 5);
        drawnBpm = (float) proc.hostBpm.load();
        text (g, String (drawnBpm, 1), tb.getX() + 50, tb.getCentreY(), 11, 700, col::amber, Justification::right, 0.1f);
        text (g, "BPM", tb.getX() + 56, tb.getCentreY(), 7.5f, 700, col::dim, Justification::centredLeft, 0.2f);
        const bool playing = proc.hostPlaying.load();
        g.setColour (playing ? col::amber : Colour (0xff2a2622));
        g.fillEllipse (tb.getRight() - 16, tb.getCentreY() - 3, 6, 6);
        drawnPlaying = playing;
        const float cpu = proc.engine.meters.cpu.load();
        text (g, "CPU " + String (cpu * 100.0f, 1) + " %", 1226, 23, 7.5f, 700, col::dim, Justification::right, 0.14f);
    }

    // --- l'ecran des echos ---------------------------------------------------------------------------------
    struct Tap
    {
        float t;     // secondes apres le coup
        float amp;   // gain lineaire (avant filtres)
        int side;    // 0 L, 1 R
        int gen;     // la generation (nombre de passages dans la boucle)
    };
    std::vector<Tap> taps;
    float span = 2.0f, spanTarget = 2.0f;

    // Les repetitions d'un coup unique ; l'ecran va jusqu'a la derniere qui s'entend encore (-48 dB), sans vide a droite
    void computeTaps()
    {
        computeTapsRaw();
        float lastT = 0;
        for (const auto& tp : taps)
            if (tp.amp > 0.0045f) lastT = jmax (lastT, tp.t);
        if (lastT > 0)
            spanTarget = jmin (spanTarget, jlimit (0.12f, 16.0f, lastT * 1.05f + 0.02f));
    }

    // Les repetitions d'un coup unique, d'apres les reglages (le routage, les tetes, le retour, le temps reel)
    void computeTapsRaw()
    {
        taps.clear();
        const auto& m = proc.engine.meters;
        const float tL = jmax (0.001f, m.delayMs[0].load() * 0.001f), tR = jmax (0.001f, m.delayMs[1].load() * 0.001f);
        const bool frozen = m.freeze.load() > 0.5f;
        const float fb = frozen ? 1.0f : value ("fb") * 0.01f;
        const int mode = (int) value ("mode");
        // la place visible : jusqu'a -48 dB, 2 a 16 repetitions
        const float nVis = fb > 0.02f && fb < 0.999f ? jlimit (2.0f, 16.0f, std::log (0.004f) / std::log (fb) + 1.0f) : (fb >= 0.999f ? 10.0f : 2.0f);
        const float maxT = jmax (tL, tR);
        spanTarget = jlimit (0.12f, 16.0f, maxT * (mode == 1 || mode == 2 ? nVis + 1.0f : nVis) * 1.04f + 0.02f);
        const float limit = jmax (span, spanTarget) * 1.02f;
        auto add = [&] (float t, float a, int side, int gen) { if (t <= limit && a > 0.0005f && taps.size() < 400) taps.push_back ({ t, a, side, gen }); };
        if (mode == 3)
        {
            // les tetes : la reponse sur une grille de D / 3
            const float D = tL / 3.0f;
            bool hd[3] = { value ("head1") > 0.5f, value ("head2") > 0.5f, value ("head3") > 0.5f };
            int nh = (int) hd[0] + (int) hd[1] + (int) hd[2];
            if (nh == 0) { hd[2] = true; nh = 1; }
            const int M = jmin (600, (int) (limit / D) + 2);
            std::vector<float> wv ((size_t) M + 1, 0.0f);
            wv[0] = 1.0f;
            for (int k = 1; k <= M; ++k)
            {
                float s = 0;
                for (int h = 0; h < 3; ++h)
                    if (hd[h] && k - (h + 1) >= 0) s += wv[(size_t) (k - (h + 1))];
                wv[(size_t) k] = s * fb / (float) nh;
                const float y = s / std::sqrt ((float) nh);
                if (y > 0.0005f)
                {
                    add (D * (float) k, y, 0, k / 3 + 1);
                    add (D * (float) k + (tR - tL), y, 1, k / 3 + 1);
                }
            }
            return;
        }
        for (int k = 1; k <= 64; ++k)
        {
            const float a = std::pow (fb, (float) (k - 1));
            if (a < 0.0005f) break;
            if (mode == 0)
            {
                add (tL * (float) k, a, 0, k);
                add (tR * (float) k, a, 1, k);
            }
            else
            {
                // PING-PONG : l'entree (mono) part a gauche puis alterne ; CROSS : chaque cote part de lui-meme et alterne
                const int nL = (k + 1) / 2, nR = k / 2;
                const float tA = tL * (float) nL + tR * (float) nR;     // depart a gauche
                add (tA, a, (k - 1) % 2, k);
                if (mode == 2)
                {
                    const float tB = tR * (float) nL + tL * (float) nR; // depart a droite
                    add (tB, a, k % 2, k);
                }
            }
        }
    }

    float xOfT (float t) const { return kPlot.getX() + kT0 + (kPlot.getWidth() - kT0 - 6) * t / span; }
    float tOfX (float x) const { return (x - kPlot.getX() - kT0) / (kPlot.getWidth() - kT0 - 6) * span; }
    float ampH (float a) const
    {
        if (a <= 1.0e-5f) return 0;
        const float db = 20.0f * std::log10 (a);
        return jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f) * (kPlot.getHeight() * 0.5f - 8.0f);
    }

    // Les coups de l'entree encore visibles : chacun lance une balle qui touche chaque echo quand il sonne
    // (Mika, 8 dec : "ya plus d'animation.. peut etre en remettre un peu quand meme pour que ce soit le fun")
    struct Shot
    {
        int64_t at;      // l'echantillon du coup
        float level;     // son niveau
        float age = 0;   // le temps passe a l'ecran (si l'hote ne fait plus tourner l'audio)
    };
    std::vector<Shot> shots;
    int seenOnset = -1;
    float elapsed (const Shot& sh) const
    {
        const auto& m = proc.engine.meters;
        const double fs = jmax (1000.0, m.sampleRate.load());
        const double now = (double) m.envWritten.load (std::memory_order_acquire) * Meters::kEnvStep;
        return (float) ((now - (double) sh.at) / fs);
    }

    // le bout d'une repetition (la ou la balle la touche)
    float tipY (const Tap& tp) const { return kPlot.getCentreY() + (tp.side == 0 ? -1.0f : 1.0f) * ampH (tp.amp); }

    // La balle d'un coup sur une chaine d'echos, au temps e apres le coup : elle part du coup (DRY) et touche chaque
    // echo au moment ou il sonne ; entre deux, un saut vers l'exterieur (ou d'un cote a l'autre en PING-PONG)
    bool ballAt (const std::vector<const Tap*>& ch, float e, Point<float>& p, float& amp) const
    {
        if (ch.empty() || e < 0) return false;
        const float cy = kPlot.getCentreY();
        float t0 = 0, y0 = cy, a0 = 1.0f;
        auto sideOf = [cy] (float y) { return y < cy - 0.5f ? -1 : (y > cy + 0.5f ? 1 : 0); };
        for (auto* tp : ch)
        {
            const float t1 = tp->t, y1 = tipY (*tp);
            if (t1 <= t0 + 1.0e-4f) continue;
            if (e <= t1)
            {
                const float s = (e - t0) / (t1 - t0), ease = s * s * (3 - 2 * s);
                const int s0 = sideOf (y0), s1 = sideOf (y1);
                const float dir = s1 != 0 && (s0 == 0 || s0 == s1) ? (float) s1 : 0.0f;
                const float hop = jmin (26.0f, (xOfT (t1) - xOfT (t0)) * 0.3f);
                p = { xOfT (e), jlimit (kPlot.getY() + 4, kPlot.getBottom() - 4, y0 + (y1 - y0) * ease + dir * hop * 4 * s * (1 - s)) };
                amp = a0 + (tp->amp - a0) * s;
                return true;
            }
            t0 = t1;
            y0 = y1;
            a0 = tp->amp;
        }
        // apres la derniere repetition, la balle s'eteint sur place
        if (e < t0 + 0.2f)
        {
            p = { xOfT (t0), y0 };
            amp = a0 * (1.0f - (e - t0) / 0.2f);
            return true;
        }
        return false;
    }

    // la couleur d'une repetition : la boucle assombrit (HIGH CUT) et amincit (LOW CUT) un peu plus a chaque passage
    Colour tapColour (int gen) const
    {
        const float hc = value ("highcut"), lc = value ("lowcut");
        const float dark = jlimit (0.0f, 1.0f, std::log (20000.0f / hc) / std::log (40.0f));
        const float thin = jlimit (0.0f, 1.0f, std::log (lc / 20.0f) / std::log (100.0f));
        const float k = jlimit (0.0f, 1.0f, (float) (gen - 1) * (0.06f + 0.16f * dark + 0.05f * thin));
        return col::amberHi.interpolatedWith (Colour (0xffb23a12), k);
    }

    void paintMap (Graphics& g)
    {
        const auto& m = proc.engine.meters;
        const bool sync = synced();
        const int mode = (int) value ("mode");
        const bool rev = value ("reverse") > 0.5f;
        const float frz = m.freeze.load();
        const float cy = kPlot.getCentreY();
        // l'en-tete de l'ecran : les temps, le routage, le moteur
        {
            float x = kMap.getX() + 116;
            auto chip = [&] (const String& k, const String& v, Colour c) {
                if (k.isNotEmpty())
                {
                    text (g, k, x, 85, 8.0f, 700, col::faint.brighter (0.4f), Justification::centredLeft, 0.16f);
                    x += textWidth (k, 8.0f, 700, 0.16f) + 6;
                }
                text (g, v, x, 85, 10.0f, 700, c, Justification::centredLeft, 0.1f);
                x += textWidth (v, 10.0f, 700, 0.1f) + 22;
            };
            const float msL = m.delayMs[0].load(), msR = m.delayMs[1].load();
            chip ("L", timeText (0) + (sync ? "  " + String (roundToInt (msL)) + " MS" : ""), col::amberHi);
            if (mode != 3) chip ("R", timeText (1) + (sync ? "  " + String (roundToInt (msR)) + " MS" : ""), col::amberHi);
            chip ("FEEDBACK", String (roundToInt (value ("fb"))) + " %", col::silk);
            chip ("MODE", modeNames()[mode], col::silk);
            chip ("ENGINE", engineNames()[(int) value ("engine")], col::silk);
            if (rev) chip ("", "REVERSE", col::amber);
            if (std::abs (value ("pitch")) > 0.05f) chip ("PITCH", (value ("pitch") > 0 ? "+" : "") + String (value ("pitch"), 1), col::amber);
        }
        text (g, "L", kPlot.getX() - 10, kPlot.getY() + 12, 8.0f, 700, col::dim, Justification::horizontallyCentred);
        text (g, "R", kPlot.getX() - 10, kPlot.getBottom() - 12, 8.0f, 700, col::dim, Justification::horizontallyCentred);

        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (kPlot.expanded (2, 0).toNearestInt());
        // la grille : en temps (temps et mesures si SYNC, en secondes sinon)
        {
            const double beat = 60.0 / jlimit (20.0, 400.0, proc.hostBpm.load());
            if (sync)
            {
                float stepB = 0.25f;
                while (beat * stepB * kPlot.getWidth() / span < 14.0f) stepB *= 2.0f;
                for (int i = 1; i * stepB * beat <= span; ++i)
                {
                    const float b = (float) i * stepB;
                    const float x = xOfT ((float) (b * beat));
                    const bool bar = std::fmod (b, 4.0f) < 0.001f, isBeat = std::fmod (b, 1.0f) < 0.001f;
                    g.setColour (Colour (bar ? 0x24ffffff : isBeat ? 0x12ffffff : 0x08ffffff));
                    g.fillRect (x, kPlot.getY(), 1.0f, kPlot.getHeight());
                    if (bar || (isBeat && beat * kPlot.getWidth() / span > 34.0f))
                        text (g, bar ? "BAR " + String ((int) (b / 4.0f) + 1) : String ((int) b % 4 + 1), x + 3, kPlot.getY() + 7, 7.5f, 700,
                              bar ? col::dim : col::faint.brighter (0.3f));
                }
            }
            else
            {
                const float steps[] = { 0.01f, 0.025f, 0.05f, 0.1f, 0.25f, 0.5f, 1.0f, 2.0f };
                float st = 2.0f;
                for (float s : steps)
                    if (s * kPlot.getWidth() / span >= 48.0f) { st = s; break; }
                for (int i = 1; i * st <= span; ++i)
                {
                    const float x = xOfT ((float) i * st);
                    g.setColour (Colour (0x12ffffff));
                    g.fillRect (x, kPlot.getY(), 1.0f, kPlot.getHeight());
                    const float t = (float) i * st;
                    text (g, t < 1.0f ? String (roundToInt (t * 1000)) + " MS" : String (t, t < 10 ? 1 : 0) + " S", x + 3, kPlot.getY() + 7, 7.5f, 700,
                          col::faint.brighter (0.3f));
                }
            }
            g.setColour (Colour (0x1cffffff));
            g.fillRect (kPlot.getX(), cy - 0.5f, kPlot.getWidth(), 1.0f);
            for (int d : { 12, 24, 36 })
            {
                const float h = ampH (std::pow (10.0f, (float) -d / 20.0f));
                g.setColour (Colour (0x07ffffff));
                g.fillRect (kPlot.getX(), cy - h, kPlot.getWidth(), 1.0f);
                g.fillRect (kPlot.getX(), cy + h, kPlot.getWidth(), 1.0f);
            }
        }

        // le coup (DRY) au debut, puis les repetitions : chacune s'allume quand le vrai signal arrive a ce moment
        std::vector<float> el;
        for (const auto& sh : shots)
            el.push_back (elapsed (sh));
        auto flashAt = [&] (float t) {
            float f = 0;
            for (float e : el)
                if (e >= t) f = jmax (f, 1.0f - (e - t) / 0.4f);
            return jlimit (0.0f, 1.0f, f);
        };
        // l'onde d'un echo touche : un cercle qui s'ouvre et s'efface
        auto ripple = [&] (float x, float y, float t, Colour c) {
            for (float e : el)
            {
                const float d = e - t;
                if (d < 0 || d > 0.38f) continue;
                const float k = d / 0.38f;
                const float rr = 4.0f + 20.0f * k;
                g.setColour (c.withAlpha (0.55f * (1.0f - k)));
                g.drawEllipse (x - rr, y - rr, 2 * rr, 2 * rr, 1.6f * (1.0f - k) + 0.4f);
            }
        };
        {
            const float x = xOfT (0), h = ampH (1.0f);
            const float fl = flashAt (0);
            ripple (x, cy, 0, col::silk);
            g.setColour (col::silk.withAlpha (0.10f + 0.25f * fl));
            g.fillRoundedRectangle (x - 6, cy - h - 2, 12, 2 * h + 4, 5);
            g.setColour (col::silk.withAlpha (0.55f + 0.45f * fl));
            g.fillRoundedRectangle (x - 1.5f, cy - h, 3, 2 * h, 1.5f);
        }
        const float diff = value ("diffuse") * 0.01f;
        for (size_t i = 0; i < taps.size(); ++i)
        {
            const auto& tp = taps[i];
            const float x = xOfT (tp.t);
            if (x > kPlot.getRight() + 4) continue;
            const float h = ampH (tp.amp);
            if (h < 1.0f) continue;
            const float dir = tp.side == 0 ? -1.0f : 1.0f;
            Colour c = tapColour (tp.gen);
            const float flash = flashAt (tp.t);
            const float wdt = 3.0f + diff * 9.0f;
            // la queue : une decroissance (ou une montee si REVERSE), plus longue avec DIFFUSE
            {
                Path p;
                const float tailW = jmin (xOfT (tp.t + jmin (tp.t, 0.25f) * (0.25f + diff)) - x, 60.0f);
                if (rev)
                {
                    const float x0 = jmax (xOfT (0) + 4, x - jmin (xOfT (jmin (tp.t, m.delayMs[tp.side].load() * 0.001f)) - xOfT (0), 120.0f));
                    p.startNewSubPath (x0, cy);
                    p.quadraticTo (x - (x - x0) * 0.25f, cy, x, cy + dir * h);
                    p.lineTo (x, cy);
                }
                else
                {
                    p.startNewSubPath (x, cy);
                    p.lineTo (x, cy + dir * h);
                    p.quadraticTo (x + tailW * 0.25f, cy + dir * h * 0.15f, x + tailW, cy);
                }
                p.closeSubPath();
                g.setColour (c.withAlpha (0.16f + 0.24f * flash));
                g.fillPath (p);
            }
            // le halo
            g.setColour (c.withAlpha (0.10f + 0.3f * flash));
            g.fillRoundedRectangle (x - wdt * 1.8f, jmin (cy, cy + dir * h) - 2, wdt * 3.6f, h + 4, wdt);
            // l'impulsion
            g.setColour (c.withAlpha (jlimit (0.0f, 1.0f, 0.78f + 0.22f * flash)));
            g.fillRoundedRectangle (x - wdt * 0.5f, jmin (cy, cy + dir * h), wdt, h, wdt * 0.5f);
            // le chapeau
            g.setColour (flash > 0.05f ? Colours::white.withAlpha (0.95f) : c.brighter (0.3f));
            g.fillEllipse (x - 2.6f, cy + dir * h - 2.6f, 5.2f, 5.2f);
            ripple (x, cy + dir * h, tp.t, c.brighter (0.4f));
        }
        // les balles : une par coup (la plus recente la plus vive), une par cote, ou une seule qui rebondit d'un
        // cote a l'autre en PING-PONG ; une petite trainee derriere
        if (! shots.empty())
        {
            std::vector<const Tap*> all, side[2];
            for (const auto& tp : taps)
                if (ampH (tp.amp) >= 1.0f && xOfT (tp.t) <= kPlot.getRight() + 4)
                {
                    all.push_back (&tp);
                    side[tp.side].push_back (&tp);
                }
            auto byTime = [] (const Tap* a, const Tap* b) { return a->t < b->t; };
            std::sort (all.begin(), all.end(), byTime);
            std::sort (side[0].begin(), side[0].end(), byTime);
            std::sort (side[1].begin(), side[1].end(), byTime);
            std::vector<const std::vector<const Tap*>*> chains;
            if (mode == 1) chains.push_back (&all);
            else { chains.push_back (&side[0]); chains.push_back (&side[1]); }
            for (size_t i = 0; i < shots.size(); ++i)
            {
                const float alpha = jlimit (0.35f, 1.0f, shots[i].level * 4.0f) * std::pow (0.78f, (float) (shots.size() - 1 - i));
                for (auto* ch : chains)
                {
                    for (int k = 6; k >= 0; --k)
                    {
                        Point<float> bp;
                        float amp = 0;
                        if (! ballAt (*ch, el[i] - 0.018f * (float) k, bp, amp)) continue;
                        const float lv = jlimit (0.0f, 1.0f, std::sqrt (jmax (0.0f, amp)));
                        const float a = alpha * (k == 0 ? 1.0f : 0.45f * (1.0f - (float) k / 7.0f)) * (0.35f + 0.65f * lv);
                        const float br = (2.6f + 2.8f * lv) * (k == 0 ? 1.0f : 0.8f);
                        if (k == 0)
                        {
                            g.setColour (col::amberHi.withAlpha (0.28f * a));
                            g.fillEllipse (bp.x - br * 2.6f, bp.y - br * 2.6f, br * 5.2f, br * 5.2f);
                            g.setColour (Colours::white.withAlpha (0.95f * a));
                        }
                        else
                            g.setColour (col::amberHi.withAlpha (a));
                        g.fillEllipse (bp.x - br, bp.y - br, 2 * br, 2 * br);
                    }
                }
            }
        }
        // la poignee du premier echo (glisser = le temps)
        for (int sd = 0; sd < 2; ++sd)
        {
            if (sd == 1 && linked()) continue;
            const float x = tapHandleX (sd);
            const bool hot = dragTap == sd || hoverTap == sd;
            const float y = sd == 0 ? kPlot.getY() + 2 : kPlot.getBottom() - 18;
            g.setColour (hot ? col::amberHi : col::amber.withAlpha (0.85f));
            g.fillRoundedRectangle (x - 6, y, 12, 16, 3);
            g.setColour (col::screen);
            for (int j = 0; j < 3; ++j)
                g.fillRect (x - 3.0f, y + 4.5f + 3.0f * (float) j, 6.0f, 1.0f);
            if (hot)
                text (g, timeText (sd), x + 11, y + 8, 10.0f, 700, col::amberHi, Justification::centredLeft, 0.08f);
        }
        // FREEZE : la boucle tourne
        if (frz > 0.01f)
        {
            g.setColour (Colour (0xff5fb4ff).withAlpha (0.08f * frz));
            g.fillRect (kPlot);
            const float loopT = jmax (0.02f, m.delayMs[0].load() * 0.001f);
            const float sx = xOfT (std::fmod (clock, loopT));
            g.setGradientFill (ColourGradient (Colour (0x007cc4ff), sx - 40, 0, Colour (0xff7cc4ff).withAlpha (0.22f * frz), sx, 0, false));
            g.fillRect (Rectangle<float> (sx - 40, kPlot.getY(), 40, kPlot.getHeight()));
            g.setColour (Colour (0xffbfe3ff).withAlpha (0.6f * frz));
            g.fillRect (sx - 0.5f, kPlot.getY(), 1.0f, kPlot.getHeight());
            text (g, "FREEZE", kPlot.getRight() - 8, kPlot.getY() + 12, 10.0f, 700, Colour (0xff8cc8ff).withAlpha (frz), Justification::right, 0.3f);
        }
        // le retour au-dela de 100 %
        if (value ("fb") > 100.0f && frz < 0.5f)
            text (g, "SELF-OSCILLATION", kPlot.getRight() - 8, kPlot.getBottom() - 11, 8.5f, 700, col::red, Justification::right, 0.2f);
    }

    // --- le temps : les afficheurs sous les knobs ---------------------------------------------------------
    float drawnMs[2] { -1, -1 };
    void paintTimeExtras (Graphics& g)
    {
        for (int sd = 0; sd < 2; ++sd)
        {
            const float cx = ctls[(size_t) sd].c.x;
            const Rectangle<float> r (cx - 50, 466, 100, 26);
            const bool dimR = sd == 1 && linked();
            g.setColour (Colour (0x2affffff));
            g.drawRoundedRectangle (r.translated (0, 1).expanded (0.6f), 4, 1);
            g.setColour (col::screen);
            g.fillRoundedRectangle (r, 4);
            text (g, dimR ? "= L" : timeText (sd), r.getCentreX(), r.getCentreY(), 12.0f, 700, dimR ? col::faint : col::amberHi, Justification::horizontallyCentred, 0.1f);
            // la LED de tempo : elle clignote a chaque repetition (calee sur les temps de l'hote en SYNC)
            if (! dimR)
            {
                const bool on = tapLed (sd);
                drawnLed[sd] = on;
                const float lx = r.getX() + 12, ly = r.getCentreY();
                if (on)
                {
                    g.setColour (col::amber.withAlpha (0.3f));
                    g.fillEllipse (lx - 6, ly - 6, 12, 12);
                    g.setColour (col::amberHi);
                }
                else
                    g.setColour (Colour (0xff2a1a10));
                g.fillEllipse (lx - 3, ly - 3, 6, 6);
            }
            const float ms = proc.engine.meters.delayMs[sd].load();
            drawnMs[sd] = ms;
            if (synced() && ! dimR)
                text (g, String (roundToInt (ms)) + " MS", r.getCentreX(), r.getBottom() + 11, 8.0f, 700, col::dim, Justification::horizontallyCentred, 0.14f);
        }
        text (g, synced() ? "NOTE VALUES" : "FREE TIME", 404, 480, 8.0f, 700, col::dim, Justification::horizontallyCentred, 0.16f);
        text (g, synced() ? "ON THE HOST TEMPO" : "IN MILLISECONDS", 404, 494, 7.5f, 700, col::faint.brighter (0.3f), Justification::horizontallyCentred, 0.14f);
    }

    bool drawnLed[2] { false, false };
    // la LED de tempo d'un cote : allumee un court instant a chaque repetition
    bool tapLed (int sd) const
    {
        const auto& m = proc.engine.meters;
        const float f = sd == 0 ? headFactor() : 1.0f;
        const float period = jmax (0.005f, m.delayMs[sd].load() * 0.001f * f);
        const float onTime = jmin (0.07f, period * 0.4f);
        if (synced() && proc.hostPlaying.load())
        {
            const double bpm = jlimit (20.0, 400.0, proc.hostBpm.load());
            const double beats = divBeats ((int) value (sd == 1 && ! linked() ? "divr" : "divl")) * f;
            if (beats > 1.0e-3)
            {
                double ph = std::fmod (proc.hostPpq.load(), beats);
                if (ph < 0) ph += beats;
                return ph * 60.0 / bpm < onTime;
            }
        }
        return std::fmod (clock, period) < onTime;
    }

    // --- le moteur : les noms autour du selecteur et ce qu'il fait -----------------------------------------
    void paintEngine (Graphics& g)
    {
        const int e = (int) value ("engine");
        for (int i = 0; i < engineNames().size(); ++i)
        {
            const auto p = enginePos (i, kSelR + 24);
            const float a = degreesToRadians (-120.0f + 240.0f * (float) i / (float) (engineNames().size() - 1));
            Justification j = std::sin (a) > 0.3f ? Justification::centredLeft : std::sin (a) < -0.3f ? Justification::right : Justification::horizontallyCentred;
            const float px = p.x + (j == Justification::centredLeft ? -6.0f : j == Justification::right ? 6.0f : 0.0f);
            text (g, engineNames()[i], px, p.y, 9.0f, 700, i == e ? col::amberHi : (hoverEngine == i ? col::silk : col::dim), j, 0.1f);
        }
        wrapped (g, engineHints()[e], kEngine.getCentreX(), 474, 8.0f, col::dim, kEngine.getWidth() - 28, 13);
    }

    void paintRouteHint (Graphics& g)
    {
        wrapped (g, modeHint ((int) value ("mode")), kRoute.getCentreX(), 674, 8.0f, col::dim, kRoute.getWidth() - 36, 13);
    }

    // --- une commande ---
    float duckShown = 0;
    void paintCtl (Graphics& g, int i)
    {
        auto& c = ctls[(size_t) i];
        auto* p = c.prm;
        if (p == nullptr)
            return;
        const bool hot = i == hover || i == dragging;
        const float nv = p->getValue();
        const float v = p->convertFrom0to1 (nv);
        c.last = nv;
        const bool dimmed = c.dim && c.dim();
        switch (c.kind)
        {
            case Kind::Knob:
            {
                const auto& m = proc.engine.meters;
                // FEEDBACK : un halo qui respire avec les echos dans la boucle (rouge au-dela de 100 %)
                if (c.name == "FEEDBACK")
                {
                    fbShown = jlimit (0.0f, 1.0f, std::sqrt (m.wetPeak.load()) * 1.5f);
                    if (fbShown > 0.02f)
                    {
                        const Colour hc = v > 100.0f ? col::red : col::amber;
                        const float R = c.r + 15.0f;
                        ColourGradient grad (hc.withAlpha (0.0f), c.c.x, c.c.y, hc.withAlpha (0.0f), c.c.x + R, c.c.y, true);
                        grad.addColour ((c.r - 2.0f) / R, hc.withAlpha (0.0f));
                        grad.addColour ((c.r + 4.0f) / R, hc.withAlpha (0.5f * fbShown));
                        g.setGradientFill (grad);
                        g.fillEllipse (c.c.x - R, c.c.y - R, 2 * R, 2 * R);
                    }
                }
                knobBig (g, c.c.x, c.c.y, c.r, nv);
                // WOW, FLUTTER, CHORUS : l'anneau suit la modulation du moment
                if (! dimmed && nv > 0.004f && (c.name == "WOW" || c.name == "FLUTTER" || c.name == "CHORUS"))
                {
                    const float sig = c.name == "WOW" ? m.wowNow.load() : c.name == "FLUTTER" ? m.flutNow.load() : m.chorNow.load();
                    modRing (g, c.c.x, c.c.y, c.r, nv, jlimit (0.0f, 1.0f, nv + (0.05f + 0.12f * nv) * sig));
                }
                if (dimmed)
                {
                    g.setColour (Colour (0xa8121110));
                    g.fillEllipse (c.c.x - c.r * 1.25f, c.c.y - c.r * 1.25f, c.r * 2.5f, c.r * 2.5f);
                }
                // DUCK : l'anneau montre ce que le ducking retire du wet en ce moment
                if (c.name == "DUCK" && duckShown > 0.01f && ! dimmed)
                {
                    const float rr = c.r + 6.0f;
                    Path arc;
                    arc.addCentredArc (c.c.x, c.c.y, rr, rr, 0, knobAngle (0), knobAngle (jlimit (0.0f, 1.0f, duckShown)), true);
                    g.setColour (col::amber.withAlpha (0.25f));
                    g.strokePath (arc, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));
                    g.setColour (col::amber);
                    g.strokePath (arc, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
                }
                const float ly = c.c.y + c.r + 18.0f;
                const String s = hot && c.fmt ? c.fmt (v) : c.name;
                label (g, s, c.c.x, ly, hot ? col::amberHi : (dimmed ? col::faint : col::silk), c.r >= 38 ? 10.5f : 9.5f);
                break;
            }
            case Kind::Selector:
            {
                const int n = engineNames().size();
                const float idx = (float) roundToInt (v);
                const float a = degreesToRadians (-120.0f + 240.0f * idx / (float) (n - 1));
                selectorKnob (g, c.c.x, c.c.y, c.r, a);
                break;
            }
            case Kind::Toggle:
            {
                const auto r = c.hit;
                toggleSwitch (g, r, v > 0.5f);
                label (g, c.name, c.c.x, r.getBottom() + 16, hot ? col::amberHi : col::silk, 9.5f);
                break;
            }
            case Kind::Key:
            {
                // FREEZE : une grosse touche qui s'allume en bleu glace (la boucle se referme)
                const auto r = c.hit;
                const bool on = v > 0.5f;
                const Colour ice (0xff7cc4ff);
                g.setColour (Colour (0x80000000));
                g.fillRoundedRectangle (r.translated (0, 3), 7);
                if (on)
                {
                    const float breath = 0.5f + 0.5f * std::sin (MathConstants<float>::twoPi * 0.7f * clock);
                    g.setColour (ice.withAlpha (0.14f + 0.2f * breath));
                    g.fillRoundedRectangle (r.expanded (4 + 4 * breath), 10 + 3 * breath);
                    g.setGradientFill (ColourGradient (Colour (0xffbfe3ff), r.getX(), r.getY(), Colour (0xff3d86c8), r.getX(), r.getBottom(), false));
                }
                else
                    g.setGradientFill (ColourGradient (Colour (hot ? 0xff3a3632 : 0xff2e2b28), r.getX(), r.getY(), Colour (0xff151412), r.getX(), r.getBottom(), false));
                g.fillRoundedRectangle (r, 7);
                g.setColour (on ? Colour (0x66ffffff) : Colour (0x22ffffff));
                g.fillRoundedRectangle (r.getX() + 10, r.getY() + 5, r.getWidth() - 20, 2.5f, 1.2f);
                g.setColour (on ? Colour (0x40000000) : Colour (0x18ffffff));
                g.drawRoundedRectangle (r.reduced (0.5f), 7, 1.0f);
                text (g, "FREEZE", r.getCentreX(), r.getCentreY() + 2, 11.5f, 700, on ? Colour (0xff06223a) : col::silk, Justification::horizontallyCentred, 0.14f);
                label (g, "INFINITE LOOP", r.getCentreX(), r.getBottom() + 16, on ? ice : col::dim, 8.5f);
                break;
            }
            case Kind::BoolPill:
            {
                pillKey (g, c.hit, c.name, v > 0.5f, col::amber, 9.5f, hot);
                if (dimmed)
                {
                    g.setColour (Colour (0x90141312));
                    g.fillRoundedRectangle (c.hit, c.hit.getHeight() * 0.5f);
                }
                break;
            }
            case Kind::ChoiceValue:
            {
                const bool on = roundToInt (v) == c.value;
                lcdPill (g, c.hit, c.name, on, 10.5f, hot);
                break;
            }
        }
    }

    // ---------------------------------------------------------------------------------------------------------
    // Les gestes
    int hover = -1, dragging = -1, hoverZone = 0, hoverEngine = -1, hoverTap = -1, dragTap = -1;
    float dragStart = 0, dragStartY = 0;
    bool dragFb = false;

    int hitTest (Point<float> p) const
    {
        for (int i = (int) ctls.size() - 1; i >= 0; --i)
        {
            const auto& c = ctls[(size_t) i];
            if (c.kind == Kind::Knob)
            {
                if (p.getDistanceFrom (c.c) <= c.r + 6) return i;
            }
            else if (c.kind == Kind::Selector)
            {
                if (p.getDistanceFrom (c.c) <= c.r + 8) return i;
            }
            else if (c.hit.expanded (c.kind == Kind::Toggle ? 4.0f : 0.0f).contains (p))
                return i;
        }
        return -1;
    }
    int engineLabelAt (Point<float> p) const
    {
        for (int i = 0; i < engineNames().size(); ++i)
        {
            const auto q = enginePos (i, kSelR + 24);
            const float a = degreesToRadians (-120.0f + 240.0f * (float) i / (float) (engineNames().size() - 1));
            const float w = textWidth (engineNames()[i], 9.0f, 700, 0.1f);
            float x0 = q.x - w / 2;
            if (std::sin (a) > 0.3f) x0 = q.x - 6;
            else if (std::sin (a) < -0.3f) x0 = q.x + 6 - w;
            if (Rectangle<float> (x0 - 4, q.y - 8, w + 8, 16).contains (p)) return i;
        }
        return -1;
    }
    float headFactor() const
    {
        return (int) value ("mode") == 3 ? (value ("head1") > 0.5f ? 1.0f / 3.0f : value ("head2") > 0.5f ? 2.0f / 3.0f : 1.0f) : 1.0f;
    }
    float tapHandleX (int sd) const
    {
        const auto& m = proc.engine.meters;
        if ((int) value ("mode") == 1 && sd == 1) return xOfT ((m.delayMs[0].load() + m.delayMs[1].load()) * 0.001f);
        return xOfT (m.delayMs[sd].load() * 0.001f * headFactor());
    }
    int tapAt (Point<float> p) const
    {
        if (! kPlot.contains (p)) return -1;
        for (int sd = 0; sd < 2; ++sd)
        {
            if (sd == 1 && linked()) continue;
            if (std::abs (p.x - tapHandleX (sd)) < 9 && (sd == 0 ? p.y < kPlot.getCentreY() : p.y > kPlot.getCentreY())) return sd;
        }
        return -1;
    }

    void setParam (const String& pid, float realValue)
    {
        if (auto* p = param (pid))
            p->setValueNotifyingHost (p->convertTo0to1 (realValue));
    }
    void setNorm (const String& pid, float nv)
    {
        if (auto* p = param (pid))
            p->setValueNotifyingHost (jlimit (0.0f, 1.0f, nv));
    }
    void begin (const String& pid) { if (auto* p = param (pid)) p->beginChangeGesture(); }
    void end (const String& pid) { if (auto* p = param (pid)) p->endChangeGesture(); }

    void mouseMove (const MouseEvent& e) override
    {
        const auto p = e.position;
        const int h = hitTest (p);
        int z = 0;
        if (kPreset.withWidth (30).contains (p)) z = 1;
        else if (kPreset.withTrimmedLeft (kPreset.getWidth() - 30).contains (p)) z = 2;
        else if (kPreset.contains (p)) z = 3;
        const int he = kEngine.contains (p) ? engineLabelAt (p) : -1;
        const int ht = tapAt (p);
        if (h != hover || z != hoverZone || he != hoverEngine || ht != hoverTap)
        {
            for (int k : { hover, h })
                if (k >= 0) repaint (ctls[(size_t) k].hit.expanded (14, 26).toNearestInt());
            if (z != hoverZone) repaint (kPreset.expanded (4).toNearestInt());
            if (he != hoverEngine) repaint (kEngine.toNearestInt());
            if (ht != hoverTap) repaint (kMap.toNearestInt());
            hover = h;
            hoverZone = z;
            hoverEngine = he;
            hoverTap = ht;
        }
        setMouseCursor (h >= 0 || z > 0 || he >= 0 || ht >= 0 ? MouseCursor::PointingHandCursor
                        : kPlot.contains (p) ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor);
    }
    void mouseExit (const MouseEvent&) override
    {
        hoverZone = 0;
        hover = hoverEngine = hoverTap = -1;
        repaint();
    }

    PopupMenu::Options menuAt (Rectangle<float> r)
    {
        return PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (r.toNearestInt())).withStandardItemHeight (22);
    }
    void showPresetMenu()
    {
        PopupMenu m;
        m.setLookAndFeel (&look);
        const auto& bank = factoryPresets();
        for (int i = 0; i < (int) bank.size(); ++i)
            m.addItem (i + 1, bank[(size_t) i].name, true, proc.presetName == bank[(size_t) i].name);
        m.showMenuAsync (menuAt (kPreset), [this] (int r) { if (r > 0) { proc.setCurrentProgram (r - 1); repaint(); } });
    }
    void stepPreset (int d)
    {
        const int n = proc.getNumPrograms();
        proc.setCurrentProgram ((proc.getCurrentProgram() + d + n) % n);
        repaint();
    }

    // le temps a la place x de l'ecran (glisser un echo) : en SYNC, la division la plus proche
    void setTimeFromX (int sd, float x)
    {
        float t = jmax (0.001f, tOfX (x)) / headFactor();
        if ((int) value ("mode") == 1 && sd == 1) t = jmax (0.001f, tOfX (x) - proc.engine.meters.delayMs[0].load() * 0.001f);
        if (synced())
        {
            const double beat = 60.0 / jlimit (20.0, 400.0, proc.hostBpm.load());
            int best = 0;
            double bd = 1e9;
            for (int i = 0; i < divNames().size(); ++i)
            {
                const double d = std::abs (std::log (divBeats (i) * beat / t));
                if (d < bd) { bd = d; best = i; }
            }
            setParam (sd == 0 ? "divl" : "divr", (float) best);
        }
        else
            setParam (sd == 0 ? "timel" : "timer", jlimit (1.0f, kMaxDelayMs, t * 1000.0f));
    }
    String tapPid (int sd) const { return synced() ? (sd == 0 ? "divl" : "divr") : (sd == 0 ? "timel" : "timer"); }

    void mouseDown (const MouseEvent& e) override
    {
        const auto p = e.position;
        if (hoverZone == 1) { stepPreset (-1); return; }
        if (hoverZone == 2) { stepPreset (1); return; }
        if (hoverZone == 3) { showPresetMenu(); return; }
        if (kPlot.contains (p))
        {
            dragTap = tapAt (p);
            if (dragTap >= 0) { begin (tapPid (dragTap)); return; }
            dragFb = true;
            dragStart = param ("fb")->getValue();
            dragStartY = p.y;
            begin ("fb");
            return;
        }
        if (kEngine.contains (p))
            if (const int s = engineLabelAt (p); s >= 0) { begin ("engine"); setParam ("engine", (float) s); end ("engine"); return; }
        const int h = hitTest (p);
        if (h < 0)
            return;
        auto& c = ctls[(size_t) h];
        const String pid = c.pid();
        auto* prm = c.prm;
        if (prm == nullptr)
            return;
        if (e.mods.isCommandDown() && c.kind == Kind::Knob)
        {
            begin (pid);
            prm->setValueNotifyingHost (prm->getDefaultValue());
            end (pid);
            return;
        }
        switch (c.kind)
        {
            case Kind::Toggle:
            case Kind::Key:
            case Kind::BoolPill:
                begin (pid);
                prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f);
                end (pid);
                break;
            case Kind::ChoiceValue:
                begin (pid);
                setParam (pid, (float) c.value);
                end (pid);
                break;
            default:
                dragging = h;
                dragStart = prm->getValue();
                dragStartY = p.y;
                begin (pid);
                break;
        }
    }

    void mouseDrag (const MouseEvent& e) override
    {
        const auto p = e.position;
        const float fine = e.mods.isShiftDown() ? 0.15f : 1.0f;
        if (dragTap >= 0)
        {
            setTimeFromX (dragTap, jlimit (xOfT (0) + 1, kPlot.getRight(), p.x));
            return;
        }
        if (dragFb)
        {
            setNorm ("fb", dragStart + (dragStartY - p.y) / 200.0f * fine);
            return;
        }
        if (dragging < 0)
            return;
        auto& c = ctls[(size_t) dragging];
        const String pid = c.pid();
        if (c.kind == Kind::Selector)
        {
            const int n = engineNames().size();
            const float d = (dragStartY - p.y) / 22.0f;
            setParam (pid, (float) jlimit (0, n - 1, roundToInt (dragStart * (float) (n - 1) + d)));
            return;
        }
        setNorm (pid, dragStart + (dragStartY - p.y) / 220.0f * fine);
    }

    void mouseUp (const MouseEvent&) override
    {
        if (dragTap >= 0) end (tapPid (dragTap));
        if (dragFb) end ("fb");
        if (dragging >= 0)
        {
            end (ctls[(size_t) dragging].pid());
            repaint (ctls[(size_t) dragging].hit.expanded (14, 26).toNearestInt());
        }
        dragTap = -1;
        dragFb = false;
        dragging = -1;
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        if (kPlot.contains (e.position))
        {
            begin ("freeze");
            setParam ("freeze", value ("freeze") > 0.5f ? 0.0f : 1.0f);
            end ("freeze");
            return;
        }
        const int h = hitTest (e.position);
        if (h < 0) return;
        auto& c = ctls[(size_t) h];
        if (c.kind == Kind::Knob)
            if (auto* prm = c.prm)
            {
                begin (c.pid());
                prm->setValueNotifyingHost (prm->getDefaultValue());
                end (c.pid());
            }
    }

    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        const int h = hitTest (e.position);
        if (h < 0) return;
        auto& c = ctls[(size_t) h];
        auto* prm = c.prm;
        if (prm == nullptr) return;
        const float d = (w.deltaY != 0 ? w.deltaY : w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
        if (c.kind == Kind::Selector)
        {
            setParam (c.pid(), jlimit (0.0f, (float) (engineNames().size() - 1), prm->convertFrom0to1 (prm->getValue()) + (d > 0 ? 1.0f : -1.0f)));
            return;
        }
        if (c.kind == Kind::Knob)
            setNorm (c.pid(), prm->getValue() + d * (e.mods.isShiftDown() ? 0.02f : 0.08f));
    }

    // ---------------------------------------------------------------------------------------------------------
    // Le tic de la face (60 Hz). Seul ce qui bouge est redessine.
    int tickCount = 0;
    String lastCpuText;
    bool lastSync = true;
    int lastOnset = -1;
    float drawnBpm = -1;
    bool drawnPlaying = false;
    float mapSig = -1;
    bool flashing = false;
    float clock = 0;     // l'horloge de la face (secondes)
    float fbShown = 0;

    void tick (float dt = 1.0f / 60.0f)
    {
        auto& m = proc.engine.meters;
        ++tickCount;
        // SYNC change ce que pilotent les knobs de temps
        const bool s = synced();
        if (s != lastSync)
        {
            lastSync = s;
            resolve();
            repaint (kTime.toNearestInt());
        }
        // l'ecran des echos : refait si les reglages ou le temps reel bougent, ou tant que des echos s'allument
        computeTaps();
        span += (spanTarget - span) * jmin (1.0f, dt * 6.0f);
        if (std::abs (spanTarget - span) < 0.001f) span = spanTarget;
        float sig = span * 7.0f + m.delayMs[0].load() * 0.013f + m.delayMs[1].load() * 0.017f + m.freeze.load() * 3.0f;
        for (const char* k : { "fb", "mode", "engine", "highcut", "lowcut", "diffuse", "pitch", "reverse", "head1", "head2", "head3", "sync", "link" })
            sig += value (k) * (float) (k[0] + 3 * k[1]);
        clock += dt;
        if (clock > 3600.0f) clock -= 3600.0f;
        // les coups : chacun lance une balle, gardee tant qu'elle a des echos a toucher (5 au plus)
        const int on = m.onsetCount.load();
        if (on != seenOnset)
        {
            if (on > 0) shots.push_back ({ m.onsetAt.load(), m.onsetLevel.load() });
            seenOnset = on;
            if (shots.size() > 5) shots.erase (shots.begin());
        }
        for (auto& sh : shots)
            sh.age += dt;
        shots.erase (std::remove_if (shots.begin(), shots.end(),
                                     [this] (const Shot& sh) { const float e = elapsed (sh); return e < -0.05f || e > span + 0.6f || sh.age > span + 1.5f; }),
                     shots.end());
        const bool lit = ! shots.empty() || m.freeze.load() > 0.01f;
        if (std::abs (sig - mapSig) > 1.0e-4f || on != lastOnset || lit || flashing)
        {
            mapSig = sig;
            lastOnset = on;
            repaint (kMap.toNearestInt());
        }
        flashing = lit;
        // les LED de tempo
        for (int sd = 0; sd < 2; ++sd)
            if (tapLed (sd) != drawnLed[sd])
                repaint (Rectangle<int> (roundToInt (ctls[(size_t) sd].c.x) - 50, 462, 30, 34));
        // les knobs vivants : modulations, halo du retour, FREEZE
        for (auto& c : ctls)
        {
            bool live = false;
            if (c.name == "WOW" || c.name == "FLUTTER" || c.name == "CHORUS") live = c.prm != nullptr && c.prm->getValue() > 0.004f;
            else if (c.name == "FEEDBACK") live = std::abs (jlimit (0.0f, 1.0f, std::sqrt (m.wetPeak.load()) * 1.5f) - fbShown) > 0.01f;
            else if (c.kind == Kind::Key) live = value ("freeze") > 0.5f;
            if (live) repaint (c.hit.expanded (16).toNearestInt());
        }
        // les temps reels (ils glissent) sous les knobs de temps
        if (std::abs (m.delayMs[0].load() - drawnMs[0]) > 0.5f || std::abs (m.delayMs[1].load() - drawnMs[1]) > 0.5f)
            repaint (Rectangle<int> (60, 456, 300, 56));
        // DUCK : ce que le ducking retire en ce moment
        {
            const float gr = value ("duck") > 0.5f ? m.duckGr.load() : 0.0f;
            const float before = duckShown;
            duckShown = gr > duckShown ? gr : duckShown + (gr - duckShown) * 0.15f;
            if (duckShown < 0.002f) duckShown = 0;
            if (std::abs (duckShown - before) > 0.002f && (tickCount & 1) == 0)
                for (auto& c : ctls)
                    if (c.name == "DUCK") repaint (c.hit.expanded (8).toNearestInt());
        }
        // l'en-tete : CPU, tempo
        if (tickCount % 15 == 0)
        {
            const String c = String (m.cpu.load() * 100.0f, 1);
            if (c != lastCpuText || std::abs (drawnBpm - (float) proc.hostBpm.load()) > 0.01f || drawnPlaying != proc.hostPlaying.load())
            {
                lastCpuText = c;
                repaint (kHeaderLive.toNearestInt());
            }
        }
        // une commande qui change : sa section (les afficheurs et les commandes grisees y sont), plus le temps et les
        // repetitions (LINK et TIME R suivent le routage, MIX suit WET ONLY)
        bool any = false;
        for (auto& c : ctls)
            if (c.prm != nullptr && std::abs (c.prm->getValue() - c.last) > 1.0e-5f)
            {
                repaint ((c.area.isEmpty() ? c.hit.expanded (14, 26) : c.area).toNearestInt());
                any = true;
            }
        if (any)
        {
            repaint (kTime.toNearestInt());
            repaint (kFeed.toNearestInt());
        }
        if (proc.presetName != drawnPreset) repaint (kPreset.expanded (4).toNearestInt());
    }

    Image background;
    float bgScale = 0;
    std::unique_ptr<Drawable> wordmark;
    MMDelayProcessor& proc;
};

// =================================================================================================================
MMDelayEditor::MMDelayEditor (MMDelayProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    // La taille gardee, lue AVANT setResizeLimits : JUCE y ramene la fenetre (encore 0 x 0) a la taille minimale et
    // resized() l'aurait ecrite comme taille choisie (le plugin s'ouvrait toujours a 50 %, Mika le 7 dec : "Delay doit
    // s'ouvrir correctement et pas tout petit et ca doit demeurer a la meme taille")
    const int saved = proc.editorWidth.load();
    face = std::make_unique<Face> (p);
    addAndMakeVisible (*face);
    ++liveEditors;
    setResizable (true, true);
    setResizeLimits (kW * 50 / 100, kH * 50 / 100, kW * 160 / 100, kH * 160 / 100);
    getConstrainer()->setFixedAspectRatio ((double) kW / kH);
    // une instance neuve s'ouvre a la taille de MM-DISTO (kOpenW) ; une instance redimensionnee garde sa taille
    int w = saved > 0 ? saved : kOpenW;
    if (auto* dsp = Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = dsp->userArea;
        w = jmin (w, (int) (area.getWidth() * 0.97), (int) ((area.getHeight() - 40) * kW / kH));
    }
    w = jlimit (kW * 50 / 100, kW * 160 / 100, w);
    setSize (w, w * kH / kW);
    sizeReady = true;
    hideCorner();
    startTimerHz (60);
}

// Le coin de redimensionnement de JUCE dessine des traits sur le bois : on le garde (il sert) mais invisible, pour que la
// face reste coupee net jusqu'au bord
void MMDelayEditor::hideCorner()
{
    if (resizableCorner != nullptr)
        resizableCorner->setAlpha (0.0f);
}

MMDelayEditor::~MMDelayEditor()
{
    stopTimer();
    face.reset();
    if (--liveEditors == 0)
    {
        for (auto& tf : typefaceSlots())
            tf = nullptr;
        art::release();
    }
}

void MMDelayEditor::paint (Graphics& g) { g.fillAll (Colour (0xff070707)); }

void MMDelayEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    face->setTransform (AffineTransform::scale (s));
    face->setBounds (0, 0, kW, kH);
    if (sizeReady) // pas pendant la construction (voir plus haut)
        proc.editorWidth = getWidth();
    hideCorner();
}

void MMDelayEditor::timerCallback() { face->tick(); }

// Le banc : faire tourner la face sans fenetre et regler l'echelle de capture
void faceTick (MMDelayEditor& e, int n)
{
    for (int i = 0; i < n; ++i)
        e.getFace().tick();
}
void faceSetCaptureScale (MMDelayEditor& e, float s) { e.getFace().forcedScale = s; }
void faceHover (MMDelayEditor& e, float x, float y)
{
    auto& f = e.getFace();
    f.hover = f.hitTest ({ x, y });
    f.hoverTap = f.tapAt ({ x, y });
}
} // namespace mmdelay
