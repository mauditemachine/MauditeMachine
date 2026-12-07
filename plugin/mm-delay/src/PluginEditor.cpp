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
// Les cotes (les memes que assets/render.py et assets/deck.py)
constexpr float kWood = 36;
const Rectangle<float> kMap { 60, 74, 790, 226 };
const Rectangle<float> kPlot { 78, 104, 754, 172 };   // le trace dans l'ecran des echos
const Rectangle<float> kDeck { 866, 74, 354, 226 };
const Rectangle<float> kTime { 60, 314, 560, 246 };
const Rectangle<float> kChar { 636, 314, 584, 246 };
const Rectangle<float> kLoop { 60, 574, 560, 232 };
const Rectangle<float> kMaster { 636, 574, 584, 232 };
// les bobines (deck.py : KREEL, unites de la fenetre de la platine), leurs moyeux (KHUB) et les tetes (KHEAD)
const Rectangle<float> kReel[2] = { { 4, 24, 160, 147 }, { 190, 24, 160, 147 } };
constexpr int kReelFrames = 48;
const Point<float> kHead[4] = { { 111.26f, 186.04f }, { 151.55f, 186.04f }, { 189.72f, 186.04f }, { 227.90f, 186.04f } };
// les petits ecrans de la boucle
const Rectangle<float> kFiltScr { 80, 724, 186, 58 };
const Rectangle<float> kDuckScr { 274, 724, 132, 58 };
const Rectangle<float> kModScr { 414, 724, 186, 58 };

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
void knobSmall (Graphics& g, float cx, float cy, float r, float v)
{
    knobShadow (g, cx, cy, r);
    const float w = 256.0f * r / 110.0f;
    art::drawRotated (g, "k3.png", cx, cy, w, 129.83f, 128.52f, knobAngle (v), gS);
    art::drawRotated (g, "k3-cap.png", cx, cy, w, 129.83f, 128.52f, 0.0f, gS);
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
    enum class Kind { Big, Small, Selector, Toggle, Key, ChoiceValue, BoolPill };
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
    };
    std::vector<Ctl> ctls;
    MenuLook look;

    bool synced() const { return value ("sync") > 0.5f; }
    bool linked() const { return value ("link") > 0.5f || (int) value ("mode") == 3; }

    void addKnob (Kind k, std::function<String()> pid, float cx, float cy, float r, const String& name, std::function<String (float)> fmt,
                  bool centre = false, std::function<bool()> dim = {})
    {
        Ctl c { k, std::move (pid), { cx, cy }, r, Rectangle<float> (cx - r - 6, cy - r - 6, 2 * r + 12, 2 * r + 12), name, 0, std::move (fmt), centre };
        c.dim = std::move (dim);
        ctls.push_back (std::move (c));
    }
    void addPill (Kind k, const String& pid, Rectangle<float> r, const String& name, int v = 0, std::function<bool()> dim = {})
    {
        Ctl c { k, [p = pid] { return p; }, r.getCentre(), 0, r, name, v };
        c.dim = std::move (dim);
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
        addKnob (Kind::Big, [this] { return synced() ? String ("divl") : String ("timel"); }, 150, 420, 46, "TIME L", [this] (float) { return timeText (0); });
        addKnob (Kind::Big, [this] { return synced() ? String ("divr") : String ("timer"); }, 300, 420, 46, "TIME R", [this] (float) { return timeText (1); }, false,
                 [this] { return linked(); });
        addKnob (Kind::Small, fixed ("offset"), 392, 404, 17, "R OFFSET", [] (float v) { return (v > 0.05f ? "+" : "") + String (v, 1) + " ms"; }, true);
        addPill (Kind::BoolPill, "sync", { 444, 323, 76, 18 }, "SYNC");
        addPill (Kind::BoolPill, "link", { 526, 323, 76, 18 }, "LINK L-R", 0, [this] { return (int) value ("mode") == 3; });
        for (int i = 0; i < 4; ++i)
            addPill (Kind::ChoiceValue, "mode", { 444, 358 + 25.0f * (float) i, 158, 20 }, modeNames()[i], i);
        for (int i = 0; i < 3; ++i)
            addPill (Kind::BoolPill, "head" + String (i + 1), { 444 + 54.0f * (float) i, 490, 50, 18 }, String (i + 1), 0, [this] { return (int) value ("mode") != 3; });

        // --- le caractere ---
        {
            Ctl sel { Kind::Selector, fixed ("engine"), { 744, 444 }, 34, Rectangle<float> (702, 402, 84, 84), "ENGINE" };
            ctls.push_back (sel);
        }
        addKnob (Kind::Big, fixed ("fb"), 912, 434, 50, "FEEDBACK", fPct);
        addKnob (Kind::Small, fixed ("drive"), 1058, 402, 19, "DRIVE", [] (float v) { return String (v, 1); });
        addKnob (Kind::Small, fixed ("wow"), 1123, 402, 19, "WOW", fPct);
        addKnob (Kind::Small, fixed ("flutter"), 1188, 402, 19, "FLUTTER", fPct);
        addKnob (Kind::Small, fixed ("diffuse"), 1058, 486, 19, "DIFFUSE", fPct);
        addKnob (Kind::Small, fixed ("pitch"), 1123, 486, 19, "PITCH",
                 [] (float v) { return std::abs (v) < 0.05f ? String ("OFF") : (v > 0 ? "+" : "") + String (v, std::abs (v - std::round (v)) < 0.05f ? 0 : 1) + " ST"; }, true);
        {
            Ctl c { Kind::Toggle, fixed ("reverse"), { 1188, 486 }, 0, Rectangle<float> (1166, 476, 44, 20).expanded (4), "REVERSE" };
            ctls.push_back (c);
        }

        // --- la boucle ---
        const float ly = 654;
        addKnob (Kind::Big, fixed ("lowcut"), 120, ly, 28, "LOW CUT", fmtFreq);
        addKnob (Kind::Big, fixed ("highcut"), 210, ly, 28, "HIGH CUT", [] (float v) { return v >= 19900 ? String ("OFF") : fmtFreq (v); });
        addKnob (Kind::Big, fixed ("duck"), 296, ly, 28, "DUCK", [] (float v) { return v < 0.5f ? String ("OFF") : String (roundToInt (v)) + " %"; });
        addKnob (Kind::Big, fixed ("duckrel"), 384, ly, 28, "RELEASE", [] (float v) { return String (roundToInt (v)) + " ms"; });
        addKnob (Kind::Big, fixed ("modrate"), 470, ly, 28, "RATE", [] (float v) { return String (v, v < 1 ? 2 : 1) + " Hz"; });
        addKnob (Kind::Big, fixed ("moddepth"), 558, ly, 28, "DEPTH", fPct);

        // --- le master ---
        const float my = 652;
        addKnob (Kind::Big, fixed ("in"), 704, my, 30, "INPUT", fmtDb, true);
        addKnob (Kind::Big, fixed ("mix"), 806, my, 30, "MIX", fPct, false, [this] { return value ("wetonly") > 0.5f; });
        {
            Ctl c { Kind::Key, fixed ("freeze"), { 928, my }, 0, Rectangle<float> (886, my - 32, 84, 64), "FREEZE" };
            ctls.push_back (c);
        }
        addKnob (Kind::Big, fixed ("width"), 1048, my, 30, "WIDTH", fPct);
        addKnob (Kind::Big, fixed ("out"), 1150, my, 30, "OUTPUT", fmtDb, true);
        {
            Ctl c { Kind::Toggle, fixed ("wetonly"), { 806, 748 }, 0, Rectangle<float> (784, 738, 44, 20).expanded (4), "WET ONLY" };
            ctls.push_back (c);
        }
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

    static Path roundedClip (Rectangle<float> r, float rad)
    {
        Path p;
        p.addRoundedRectangle (r.reduced (2), rad);
        return p;
    }

    void renderBackground()
    {
        bgScale = currentScale();
        background = Image (Image::RGB, roundToInt (getWidth() * bgScale), roundToInt (getHeight() * bgScale), false);
        Graphics g (background);
        g.addTransform (AffineTransform::scale (bgScale));
        gS = bgScale;
        art::draw (g, "panel.jpg", { 0, 0, (float) getWidth(), (float) getHeight() }, gS);
        {
            Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (roundedClip (kDeck, 12));
            art::draw (g, "deck-bg.jpg", kDeck, gS);
            // l'ombre interieure de la fenetre (le cuir fait un rebord)
            ColourGradient top (Colour (0x90000000), 0, kDeck.getY(), Colour (0x00000000), 0, kDeck.getY() + 26, false);
            g.setGradientFill (top);
            g.fillRect (kDeck.withHeight (26));
            ColourGradient bot (Colour (0x00000000), 0, kDeck.getBottom() - 18, Colour (0x70000000), 0, kDeck.getBottom(), false);
            g.setGradientFill (bot);
            g.fillRect (kDeck.withTrimmedTop (kDeck.getHeight() - 18));
            ColourGradient lft (Colour (0x70000000), kDeck.getX(), 0, Colour (0x00000000), kDeck.getX() + 16, 0, false);
            g.setGradientFill (lft);
            g.fillRect (kDeck.withWidth (16));
            ColourGradient rgt (Colour (0x00000000), kDeck.getRight() - 16, 0, Colour (0x70000000), kDeck.getRight(), 0, false);
            g.setGradientFill (rgt);
            g.fillRect (kDeck.withTrimmedLeft (kDeck.getWidth() - 16));
        }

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
        text (g, "FIRMWARE V.1.0 / 2026", 1226, 36, 7.0f, 700, col::faint, Justification::right, 0.18f);

        // titres de sections
        text (g, "TIME", kTime.getX() + 16, 332, 11, 700, col::amberHi, Justification::centredLeft, 0.16f);
        text (g, "ROUTING", 444, 349, 7.5f, 700, col::dim, Justification::centredLeft, 0.18f);
        text (g, "PLAYBACK HEADS", 444, 480, 7.5f, 700, col::dim, Justification::centredLeft, 0.18f);
        text (g, "CHARACTER", kChar.getX() + 18, 332, 11, 700, col::amberHi, Justification::centredLeft, 0.16f);
        label (g, "LOOP", kLoop.getCentreX(), 590, col::silk, 9.5f);
        label (g, "MASTER", kMaster.getCentreX(), 590, col::silk, 9.5f);
        label (g, "FILTER", 165, 607, col::dim, 7.5f);
        label (g, "DUCKING", 340, 607, col::dim, 7.5f);
        label (g, "MODULATION", 514, 607, col::dim, 7.5f);
        g.setColour (Colour (0x30000000));
        for (float x : { 252.0f, 428.0f })
            g.fillRect (x, 604.0f, 1.0f, 188.0f);
        g.setColour (Colour (0x14ffffff));
        for (float x : { 253.0f, 429.0f })
            g.fillRect (x, 604.0f, 1.0f, 188.0f);
        // les petits ecrans de la boucle
        for (auto r : { kFiltScr, kDuckScr, kModScr })
        {
            g.setColour (Colour (0x2affffff));
            g.drawRoundedRectangle (r.translated (0, 1).expanded (0.6f), 5, 1.0f);
            g.setColour (col::screen);
            g.fillRoundedRectangle (r, 5);
        }
        // graduations autour des knobs
        for (auto& c : ctls)
            if (c.kind == Kind::Big || c.kind == Kind::Small)
                knobScale (g, c.c.x, c.c.y, c.r, c.centre, c.kind == Kind::Big ? 10 : 8);
        // les chiffres du FEEDBACK (0 a 110 %) et la zone d'auto-oscillation au-dela de 100
        for (int i = 0; i <= 100; i += 20)
        {
            const float a = knobAngle ((float) i / 110.0f);
            text (g, String (i), 912 + 70 * std::sin (a), 434 - 70 * std::cos (a), 8.0f, 700, col::dim, Justification::horizontallyCentred);
        }
        {
            Path p;
            p.addCentredArc (912, 434, 62, 62, 0, knobAngle (100.0f / 110.0f), knobAngle (1.0f), true);
            g.setColour (col::red.withAlpha (0.85f));
            g.strokePath (p, PathStrokeType (2.6f));
        }
        // les traits du selecteur de moteur
        for (int i = 0; i < engineNames().size(); ++i)
        {
            const auto tk0 = enginePos (i, 40.0f), tk1 = enginePos (i, 45.0f);
            g.setColour (Colour (0xff8e887e));
            g.drawLine (tk0.x, tk0.y, tk1.x, tk1.y, 1.3f);
        }
        // l'ecran des echos : la grille fixe (cadre)
        text (g, "ECHO MAP", kMap.getX() + 18, 89, 8.5f, 700, col::dim, Justification::centredLeft, 0.22f);
        text (g, "TAPE TRANSPORT", kDeck.getCentreX(), 66, 7.5f, 700, col::faint, Justification::horizontallyCentred, 0.3f);
        // l'aide sous l'ecran
        {
            float x = 64;
            auto part = [&] (const String& s, Colour c) {
                text (g, s, x, 307, 7.0f, 700, c, Justification::centredLeft, 0.14f);
                x += textWidth (s, 7.0f, 700, 0.14f) + 3;
            };
            part ("DRAG AN ECHO SIDEWAYS :", col::faint);
            part ("TIME", col::dim);
            part ("  UP / DOWN :", col::faint);
            part ("FEEDBACK", col::dim);
            part ("  DOUBLE-CLICK :", col::faint);
            part ("FREEZE", col::dim);
        }
    }

    Point<float> enginePos (int i, float rad) const
    {
        const int n = engineNames().size();
        const float a = degreesToRadians (-120.0f + 240.0f * (float) i / (float) (n - 1));
        return { 744 + rad * std::sin (a), 444 - rad * std::cos (a) };
    }

    // ---------------------------------------------------------------------------------------------------------
    void paint (Graphics& g) override
    {
        if (background.isNull() || std::abs (bgScale - currentScale()) > 0.001f)
            renderBackground();
        gS = bgScale;
        const auto clip = g.getClipBounds().toFloat();
        g.drawImage (background, getLocalBounds().toFloat());

        if (clip.intersects (Rectangle<float> (470, 10, 770, 40))) paintHeader (g);
        if (clip.intersects (kMap)) paintMap (g);
        if (clip.intersects (kDeck)) paintDeck (g);
        if (clip.intersects (kTime)) paintTimeExtras (g);
        if (clip.intersects (kChar.withHeight (40))) paintCharTitle (g);
        if (clip.intersects (Rectangle<float> (680, 360, 140, 170))) paintEngineLabels (g);
        if (clip.intersects (kFiltScr)) paintFilter (g);
        if (clip.intersects (kDuckScr)) paintDuck (g);
        if (clip.intersects (kModScr)) paintMod (g);
        for (int i = 0; i < (int) ctls.size(); ++i)
            if (clip.intersects (ctls[(size_t) i].hit.expanded (14, 24))) paintCtl (g, i);
    }

    String drawnPreset;
    void paintHeader (Graphics& g)
    {
        const Rectangle<float> pr (476, 17, 300, 24);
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

    // Les repetitions d'un coup unique, d'apres les reglages (le routage, les tetes, le retour, le temps reel)
    void computeTaps()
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

    float xOfT (float t) const { return kPlot.getX() + kPlot.getWidth() * t / span; }
    float tOfX (float x) const { return (x - kPlot.getX()) / kPlot.getWidth() * span; }
    float ampH (float a) const
    {
        if (a <= 1.0e-5f) return 0;
        const float db = 20.0f * std::log10 (a);
        return jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f) * (kPlot.getHeight() * 0.5f - 6.0f);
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
            float x = kMap.getX() + 100;
            auto chip = [&] (const String& k, const String& v, Colour c) {
                text (g, k, x, 89, 7.5f, 700, col::faint, Justification::centredLeft, 0.16f);
                x += textWidth (k, 7.5f, 700, 0.16f) + 5;
                text (g, v, x, 89, 9.0f, 700, c, Justification::centredLeft, 0.1f);
                x += textWidth (v, 9.0f, 700, 0.1f) + 18;
            };
            const float msL = m.delayMs[0].load(), msR = m.delayMs[1].load();
            chip ("L", timeText (0) + (sync ? "  " + String (roundToInt (msL)) + " MS" : ""), col::amberHi);
            if (mode != 3) chip ("R", timeText (1) + (sync ? "  " + String (roundToInt (msR)) + " MS" : ""), col::amberHi);
            chip ("MODE", modeNames()[mode], col::silk);
            chip ("ENGINE", engineNames()[(int) value ("engine")], col::silk);
            if (rev) chip ("", "REVERSE", col::amber);
            if (std::abs (value ("pitch")) > 0.05f) chip ("PITCH", String (value ("pitch"), 1), col::amber);
        }
        text (g, "L", kPlot.getX() - 8, kPlot.getY() + 10, 7.5f, 700, col::faint, Justification::horizontallyCentred);
        text (g, "R", kPlot.getX() - 8, kPlot.getBottom() - 10, 7.5f, 700, col::faint, Justification::horizontallyCentred);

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
                        text (g, bar ? String ((int) (b / 4.0f) + 1) : String ((int) b % 4 + 1), x + 3, kPlot.getY() + 7, 7.0f, 700, bar ? col::dim : col::faint);
                }
            }
            else
            {
                const float steps[] = { 0.01f, 0.025f, 0.05f, 0.1f, 0.25f, 0.5f, 1.0f, 2.0f };
                float st = 2.0f;
                for (float s : steps)
                    if (s * kPlot.getWidth() / span >= 40.0f) { st = s; break; }
                for (int i = 1; i * st <= span; ++i)
                {
                    const float x = xOfT ((float) i * st);
                    g.setColour (Colour (0x12ffffff));
                    g.fillRect (x, kPlot.getY(), 1.0f, kPlot.getHeight());
                    const float t = (float) i * st;
                    text (g, t < 1.0f ? String (roundToInt (t * 1000)) + " MS" : String (t, t < 10 ? 1 : 0) + " S", x + 3, kPlot.getY() + 7, 7.0f, 700, col::faint);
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

        // le vrai signal : l'enveloppe du wet depuis le dernier coup (L en haut, R en bas), cale sur la meme echelle
        const double fs = m.sampleRate.load();
        const int64_t written = m.envWritten.load (std::memory_order_acquire);
        const int64_t onset = m.onsetAt.load();
        const int64_t k0 = onset / Meters::kEnvStep;
        const float stepT = (float) (Meters::kEnvStep / fs);
        float playT = -1;
        if (proc.engine.meters.onsetCount.load() > 0 && written > k0 && written - k0 < Meters::kEnvSize - 8)
        {
            const int64_t kEnd = jmin (written, k0 + (int64_t) (span / stepT) + 2);
            playT = (float) (written - k0) * stepT;
            Path up, dn, inP;
            up.startNewSubPath (kPlot.getX(), cy);
            dn.startNewSubPath (kPlot.getX(), cy);
            inP.startNewSubPath (kPlot.getX(), cy);
            float lastX = kPlot.getX();
            for (int64_t k = k0; k < kEnd; ++k)
            {
                const auto idx = (size_t) (k & (Meters::kEnvSize - 1));
                const float x = xOfT ((float) (k - k0) * stepT);
                up.lineTo (x, cy - ampH (m.envL[idx].load (std::memory_order_relaxed)));
                dn.lineTo (x, cy + ampH (m.envR[idx].load (std::memory_order_relaxed)));
                inP.lineTo (x, cy - ampH (m.envIn[idx].load (std::memory_order_relaxed)));
                lastX = x;
            }
            up.lineTo (lastX, cy);
            dn.lineTo (lastX, cy);
            inP.lineTo (lastX, cy);
            up.closeSubPath();
            dn.closeSubPath();
            g.setGradientFill (ColourGradient (col::amber.withAlpha (0.38f), 0, kPlot.getY(), col::amber.withAlpha (0.06f), 0, cy, false));
            g.fillPath (up);
            g.setGradientFill (ColourGradient (col::amber.withAlpha (0.06f), 0, cy, col::amber.withAlpha (0.38f), 0, kPlot.getBottom(), false));
            g.fillPath (dn);
            g.setColour (col::amber.withAlpha (0.55f));
            g.strokePath (up, PathStrokeType (1.0f));
            g.strokePath (dn, PathStrokeType (1.0f));
            g.setColour (Colour (0x30d9d3c7));
            g.strokePath (inP, PathStrokeType (1.0f));
        }

        // les repetitions calculees : des impulsions qui s'assombrissent a chaque passage dans la boucle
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
            // allume au passage du curseur (le vrai signal arrive a ce moment)
            float flash = 0;
            if (playT >= 0 && playT >= tp.t) flash = jlimit (0.0f, 1.0f, 1.0f - (playT - tp.t) / 0.35f);
            const float wdt = 2.2f + diff * 9.0f;
            // la queue : une decroissance (ou une montee si REVERSE), plus longue avec DIFFUSE
            {
                Path p;
                const float tailW = jmin (xOfT (tp.t + jmin (tp.t, 0.25f) * (0.25f + diff)) - x, 60.0f);
                if (rev)
                {
                    const float x0 = jmax (kPlot.getX(), x - jmin (xOfT (jmin (tp.t, m.delayMs[tp.side].load() * 0.001f)) - kPlot.getX(), 120.0f));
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
                g.setColour (c.withAlpha (0.16f + 0.2f * flash));
                g.fillPath (p);
            }
            // le halo
            g.setColour (c.withAlpha (0.10f + 0.25f * flash));
            g.fillRoundedRectangle (x - wdt * 1.8f, jmin (cy, cy + dir * h) - 2, wdt * 3.6f, h + 4, wdt);
            // l'impulsion
            g.setColour (c.withAlpha (jlimit (0.0f, 1.0f, 0.75f + 0.25f * flash)));
            g.fillRoundedRectangle (x - wdt * 0.5f, jmin (cy, cy + dir * h), wdt, h, wdt * 0.5f);
            // le chapeau
            g.setColour (flash > 0.05f ? Colours::white.withAlpha (0.9f) : c.brighter (0.3f));
            g.fillEllipse (x - 2.2f, cy + dir * h - 2.2f, 4.4f, 4.4f);
        }
        // la poignee du premier echo (glisser = le temps)
        for (int sd = 0; sd < 2; ++sd)
        {
            if (sd == 1 && linked()) continue;
            const float t = m.delayMs[sd].load() * 0.001f * (mode == 3 ? (value ("head1") > 0.5f ? 1.0f / 3.0f : value ("head2") > 0.5f ? 2.0f / 3.0f : 1.0f) : 1.0f);
            const float x = xOfT (mode == 1 && sd == 1 ? m.delayMs[0].load() * 0.001f + m.delayMs[1].load() * 0.001f : t);
            const bool hot = dragTap == sd || hoverTap == sd;
            const float y = sd == 0 ? kPlot.getY() + 2 : kPlot.getBottom() - 16;
            g.setColour (hot ? col::amberHi : col::amber.withAlpha (0.8f));
            g.fillRoundedRectangle (x - 5, y, 10, 14, 3);
            g.setColour (col::screen);
            for (int j = 0; j < 3; ++j)
                g.fillRect (x - 2.5f, y + 4.0f + 3.0f * (float) j, 5.0f, 1.0f);
            if (hot)
                text (g, timeText (sd), x + 9, y + 7, 8.5f, 700, col::amberHi, Justification::centredLeft, 0.08f);
        }
        // le curseur du temps reel (le coup avance)
        if (playT >= 0 && playT <= span)
        {
            const float x = xOfT (playT);
            g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.0f), x - 26, 0, Colours::white.withAlpha (0.10f), x, 0, false));
            g.fillRect (Rectangle<float> (x - 26, kPlot.getY(), 26, kPlot.getHeight()));
            g.setColour (Colours::white.withAlpha (0.55f));
            g.fillRect (x - 0.5f, kPlot.getY(), 1.0f, kPlot.getHeight());
        }
        // FREEZE : la boucle tourne
        if (frz > 0.01f)
        {
            g.setColour (Colour (0xff5fb4ff).withAlpha (0.08f * frz));
            g.fillRect (kPlot);
            text (g, "FREEZE", kPlot.getRight() - 8, kPlot.getY() + 10, 9.0f, 700, Colour (0xff8cc8ff).withAlpha (frz), Justification::right, 0.3f);
        }
        // le retour au-dela de 100 %
        if (value ("fb") > 100.0f && frz < 0.5f)
            text (g, "SELF-OSCILLATION", kPlot.getRight() - 8, kPlot.getBottom() - 9, 7.5f, 700, col::red, Justification::right, 0.2f);
    }

    // --- la platine ---------------------------------------------------------------------------------------
    double reelAng[2] { 0, 0 };
    float reelSpeed = 0;     // tours par seconde de la bobine de gauche (lisse : le moteur demarre et ralentit)
    void paintDeck (Graphics& g)
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (roundedClip (kDeck, 12));
        for (int k = 0; k < 2; ++k)
        {
            double a = std::fmod (reelAng[k], 120.0);
            if (a < 0) a += 120.0;
            const int f = (int) std::round (a / 120.0 * kReelFrames) % kReelFrames;
            const String name = String ("reel-") + (k == 0 ? "a" : "b") + "-" + String (f).paddedLeft ('0', 2) + ".png";
            art::draw (g, name, kReel[k] + kDeck.getPosition(), gS);
        }
        // les voyants des tetes : REC (rouge, l'entree), puis les tetes de lecture qui servent
        const auto& m = proc.engine.meters;
        const int mode = (int) value ("mode");
        for (int h = 0; h < 4; ++h)
        {
            bool on;
            Colour c = col::amber;
            float lvl = 1.0f;
            if (h == 0)
            {
                c = col::red;
                lvl = jlimit (0.0f, 1.0f, std::sqrt (m.inPeak.load()) * 1.6f) * (1.0f - m.freeze.load());
                on = lvl > 0.05f;
            }
            else if (mode == 3)
                on = value ("head" + String (h)) > 0.5f;
            else
                on = h == 3;
            const auto p = kHead[h] + kDeck.getPosition() + Point<float> (0, 15);
            g.setColour (Colour (0xff100e0c));
            g.fillEllipse (p.x - 3.2f, p.y - 3.2f, 6.4f, 6.4f);
            if (on)
            {
                g.setColour (c.withAlpha (0.28f * lvl));
                g.fillEllipse (p.x - 7, p.y - 7, 14, 14);
                g.setColour (c.withAlpha (0.4f + 0.6f * lvl));
                g.fillEllipse (p.x - 2.4f, p.y - 2.4f, 4.8f, 4.8f);
            }
        }
        // les noms des tetes (serigraphie sur le socle)
        static const char* hn[] = { "REC", "1", "2", "3" };
        for (int h = 0; h < 4; ++h)
        {
            const auto p = kHead[h] + kDeck.getPosition() + Point<float> (0, 25);
            text (g, hn[h], p.x, p.y, 6.5f, 700, Colour (0xff77726a), Justification::horizontallyCentred, 0.2f);
        }
        // la vitesse de la bande
        const float ips = 15.0f * jlimit (0.05f, 4.0f, 0.375f / jmax (0.01f, m.delayMs[0].load() * 0.001f));
        text (g, String (ips, ips < 10 ? 1 : 0) + " IPS", kDeck.getRight() - 14, kDeck.getY() + 14, 7.0f, 700, Colour (0xff8e887e), Justification::right, 0.2f);
    }

    // --- le temps : les afficheurs sous les knobs ---------------------------------------------------------
    void paintTimeExtras (Graphics& g)
    {
        for (int sd = 0; sd < 2; ++sd)
        {
            const float cx = sd == 0 ? 150.0f : 300.0f;
            const Rectangle<float> r (cx - 46, 500, 92, 22);
            const bool dimR = sd == 1 && linked();
            g.setColour (Colour (0x2affffff));
            g.drawRoundedRectangle (r.translated (0, 1).expanded (0.6f), 4, 1);
            g.setColour (col::screen);
            g.fillRoundedRectangle (r, 4);
            text (g, dimR ? "= L" : timeText (sd), r.getCentreX(), r.getCentreY(), 10.5f, 700, dimR ? col::faint : col::amberHi, Justification::horizontallyCentred, 0.1f);
            const float ms = proc.engine.meters.delayMs[sd].load();
            text (g, synced() && ! dimR ? String (roundToInt (ms)) + " MS" : String(), r.getCentreX(), r.getBottom() + 10, 7.0f, 700, col::faint, Justification::horizontallyCentred, 0.14f);
        }
        text (g, synced() ? "NOTE VALUES" : "FREE (MS)", 76, 548, 7.0f, 700, col::faint, Justification::centredLeft, 0.16f);
    }

    void paintCharTitle (Graphics& g)
    {
        const int e = (int) value ("engine");
        text (g, engineHints()[e], kChar.getX() + 118, 332.5f, 8.0f, 700, col::dim, Justification::centredLeft, 0.12f);
    }
    void paintEngineLabels (Graphics& g)
    {
        const int e = (int) value ("engine");
        for (int i = 0; i < engineNames().size(); ++i)
        {
            const auto p = enginePos (i, 60.0f);
            const float a = degreesToRadians (-120.0f + 240.0f * (float) i / (float) (engineNames().size() - 1));
            Justification j = std::sin (a) > 0.3f ? Justification::centredLeft : std::sin (a) < -0.3f ? Justification::right : Justification::horizontallyCentred;
            const float px = p.x + (j == Justification::centredLeft ? -6.0f : j == Justification::right ? 6.0f : 0.0f);
            text (g, engineNames()[i], px, p.y, 7.8f, 700, i == e ? col::amberHi : (hoverEngine == i ? col::silk : col::dim), j, 0.1f);
        }
    }

    // --- les petits ecrans de la boucle -------------------------------------------------------------------
    void paintFilter (Graphics& g)
    {
        const auto r = kFiltScr.reduced (8, 8);
        const float lc = value ("lowcut"), hc = value ("highcut");
        auto xf = [&] (float f) { return r.getX() + r.getWidth() * std::log (f / 20.0f) / std::log (1000.0f); };
        g.setColour (Colour (0x10ffffff));
        for (float f : { 100.0f, 1000.0f, 10000.0f })
            g.fillRect (xf (f), r.getY(), 1.0f, r.getHeight());
        Path p, fill;
        for (int i = 0; i <= 80; ++i)
        {
            const float f = 20.0f * std::pow (1000.0f, (float) i / 80.0f);
            const float hp = std::pow (f / lc, 2.0f), lp = std::pow (hc / f, 2.0f);
            const float mag = std::sqrt (hp / (1 + hp)) * std::sqrt (lp / (1 + lp));
            const float db = 20.0f * std::log10 (jmax (1.0e-4f, mag));
            const float y = r.getY() + 4 + (r.getHeight() - 4) * jlimit (0.0f, 1.0f, -db / 30.0f);
            const float x = xf (f);
            if (i == 0) { p.startNewSubPath (x, y); fill.startNewSubPath (x, r.getBottom()); }
            else p.lineTo (x, y);
            fill.lineTo (x, y);
        }
        fill.lineTo (r.getRight(), r.getBottom());
        fill.closeSubPath();
        g.setGradientFill (ColourGradient (col::amber.withAlpha (0.35f), 0, r.getY(), col::amber.withAlpha (0.02f), 0, r.getBottom(), false));
        g.fillPath (fill);
        g.setColour (col::amberHi);
        g.strokePath (p, PathStrokeType (1.3f));
        text (g, "IN THE LOOP", kFiltScr.getX() + 6, kFiltScr.getY() + 8, 6.5f, 700, col::faint, Justification::centredLeft, 0.16f);
    }
    float duckShown = 0;
    void paintDuck (Graphics& g)
    {
        const auto r = kDuckScr.reduced (10, 10);
        text (g, "WET GAIN", kDuckScr.getX() + 6, kDuckScr.getY() + 8, 6.5f, 700, col::faint, Justification::centredLeft, 0.16f);
        const Rectangle<float> bar (r.getX(), r.getCentreY() + 2, r.getWidth(), 8);
        g.setColour (Colour (0x16ffffff));
        g.fillRoundedRectangle (bar, 2);
        const float active = value ("duck") > 0.5f ? 1.0f : 0.0f;
        const float w = bar.getWidth() * (1.0f - duckShown);
        g.setColour (active > 0 ? col::amber : col::faint);
        g.fillRoundedRectangle (bar.withWidth (w), 2);
        text (g, active > 0 ? "-" + String (roundToInt (duckShown * 100)) + " %" : "OFF", r.getRight(), kDuckScr.getY() + 8, 7.5f, 700, active > 0 ? col::amberHi : col::faint,
              Justification::right, 0.1f);
    }
    void paintMod (Graphics& g)
    {
        const auto r = kModScr.reduced (8, 8).withTrimmedTop (6);
        text (g, "REPEATS CHORUS", kModScr.getX() + 6, kModScr.getY() + 8, 6.5f, 700, col::faint, Justification::centredLeft, 0.16f);
        const float depth = value ("moddepth") * 0.01f, rate = value ("modrate");
        Path p;
        for (int i = 0; i <= 64; ++i)
        {
            const float t = (float) i / 64.0f;
            const float v = std::sin (MathConstants<float>::twoPi * (t * jlimit (0.5f, 6.0f, rate * 1.5f) + modPhase));
            const float x = r.getX() + r.getWidth() * t, y = r.getCentreY() - v * r.getHeight() * 0.45f * jmax (0.04f, depth);
            if (i == 0) p.startNewSubPath (x, y);
            else p.lineTo (x, y);
        }
        g.setColour (depth > 0.001f ? col::amber.withAlpha (0.85f) : col::faint);
        g.strokePath (p, PathStrokeType (1.2f));
    }
    float modPhase = 0;

    // --- une commande ---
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
            case Kind::Big:
            case Kind::Small:
            {
                if (c.kind == Kind::Big) knobBig (g, c.c.x, c.c.y, c.r, nv);
                else knobSmall (g, c.c.x, c.c.y, c.r, nv);
                if (dimmed)
                {
                    g.setColour (Colour (0xa8121110));
                    g.fillEllipse (c.c.x - c.r * 1.25f, c.c.y - c.r * 1.25f, c.r * 2.5f, c.r * 2.5f);
                }
                const float ly = c.c.y + c.r + (c.kind == Kind::Big ? 18.0f : 15.0f);
                const String s = hot && c.fmt ? c.fmt (v) : c.name;
                label (g, s, c.c.x, ly, hot ? col::amberHi : (dimmed ? col::faint : col::silk), c.kind == Kind::Big ? 9.5f : 8.0f);
                break;
            }
            case Kind::Selector:
            {
                const int n = engineNames().size();
                const float idx = (float) roundToInt (v);
                const float a = degreesToRadians (-120.0f + 240.0f * idx / (float) (n - 1));
                selectorKnob (g, c.c.x, c.c.y, c.r, a);
                label (g, "ENGINE", c.c.x, c.c.y + 74, hot ? col::amberHi : col::silk, 9.5f);
                break;
            }
            case Kind::Toggle:
            {
                const auto r = c.hit.reduced (4);
                toggleSwitch (g, r, v > 0.5f);
                label (g, c.name, c.c.x, r.getBottom() + 12, hot ? col::amberHi : col::silk, 8.0f);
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
                    g.setColour (ice.withAlpha (0.25f));
                    g.fillRoundedRectangle (r.expanded (6), 11);
                    g.setGradientFill (ColourGradient (Colour (0xffbfe3ff), r.getX(), r.getY(), Colour (0xff3d86c8), r.getX(), r.getBottom(), false));
                }
                else
                    g.setGradientFill (ColourGradient (Colour (hot ? 0xff3a3632 : 0xff2e2b28), r.getX(), r.getY(), Colour (0xff151412), r.getX(), r.getBottom(), false));
                g.fillRoundedRectangle (r, 7);
                g.setColour (on ? Colour (0x66ffffff) : Colour (0x22ffffff));
                g.fillRoundedRectangle (r.getX() + 10, r.getY() + 6, r.getWidth() - 20, 2.5f, 1.2f);
                g.setColour (on ? Colour (0x40000000) : Colour (0x18ffffff));
                g.drawRoundedRectangle (r.reduced (0.5f), 7, 1.0f);
                text (g, "FREEZE", r.getCentreX(), r.getCentreY() + 2, 10.5f, 700, on ? Colour (0xff06223a) : col::silk, Justification::horizontallyCentred, 0.14f);
                label (g, "INFINITE LOOP", r.getCentreX(), r.getBottom() + 18, on ? ice : col::dim, 8.0f);
                break;
            }
            case Kind::BoolPill:
            {
                pillKey (g, c.hit, c.name, v > 0.5f, col::amber, 8.0f, hot);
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
                lcdPill (g, c.hit, c.name, on, 8.5f, hot);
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
            if (c.kind == Kind::Big || c.kind == Kind::Small)
            {
                if (p.getDistanceFrom (c.c) <= c.r + 6) return i;
            }
            else if (c.kind == Kind::Selector)
            {
                if (p.getDistanceFrom (c.c) <= c.r + 8) return i;
            }
            else if (c.hit.contains (p))
                return i;
        }
        return -1;
    }
    int engineLabelAt (Point<float> p) const
    {
        for (int i = 0; i < engineNames().size(); ++i)
        {
            const auto q = enginePos (i, 60.0f);
            const float a = degreesToRadians (-120.0f + 240.0f * (float) i / (float) (engineNames().size() - 1));
            const float w = textWidth (engineNames()[i], 7.8f, 700, 0.1f);
            float x0 = q.x - w / 2;
            if (std::sin (a) > 0.3f) x0 = q.x - 6;
            else if (std::sin (a) < -0.3f) x0 = q.x + 6 - w;
            if (Rectangle<float> (x0 - 3, q.y - 7, w + 6, 14).contains (p)) return i;
        }
        return -1;
    }
    float tapHandleX (int sd) const
    {
        const auto& m = proc.engine.meters;
        const int mode = (int) value ("mode");
        if (mode == 1 && sd == 1) return xOfT ((m.delayMs[0].load() + m.delayMs[1].load()) * 0.001f);
        const float f = mode == 3 ? (value ("head1") > 0.5f ? 1.0f / 3.0f : value ("head2") > 0.5f ? 2.0f / 3.0f : 1.0f) : 1.0f;
        return xOfT (m.delayMs[sd].load() * 0.001f * f);
    }
    int tapAt (Point<float> p) const
    {
        if (! kPlot.contains (p)) return -1;
        for (int sd = 0; sd < 2; ++sd)
        {
            if (sd == 1 && linked()) continue;
            if (std::abs (p.x - tapHandleX (sd)) < 8 && (sd == 0 ? p.y < kPlot.getCentreY() : p.y > kPlot.getCentreY())) return sd;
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
        if (Rectangle<float> (476, 17, 30, 24).contains (p)) z = 1;
        else if (Rectangle<float> (746, 17, 30, 24).contains (p)) z = 2;
        else if (Rectangle<float> (506, 17, 240, 24).contains (p)) z = 3;
        const int he = kChar.contains (p) ? engineLabelAt (p) : -1;
        const int ht = tapAt (p);
        if (h != hover || z != hoverZone || he != hoverEngine || ht != hoverTap)
        {
            for (int k : { hover, h })
                if (k >= 0) repaint (ctls[(size_t) k].hit.expanded (14, 24).toNearestInt());
            if (z != hoverZone) repaint (476, 14, 302, 30);
            if (he != hoverEngine) repaint (680, 360, 140, 170);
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
        hover = hoverZone = 0;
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
        m.showMenuAsync (menuAt ({ 506, 17, 240, 24 }), [this] (int r) { if (r > 0) { proc.setCurrentProgram (r - 1); repaint(); } });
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
        const int mode = (int) value ("mode");
        const float f = mode == 3 ? (value ("head1") > 0.5f ? 1.0f / 3.0f : value ("head2") > 0.5f ? 2.0f / 3.0f : 1.0f) : 1.0f;
        float t = jmax (0.001f, tOfX (x)) / f;
        if (mode == 1 && sd == 1) t = jmax (0.001f, tOfX (x) - proc.engine.meters.delayMs[0].load() * 0.001f);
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
        if (kChar.contains (p))
            if (const int s = engineLabelAt (p); s >= 0) { begin ("engine"); setParam ("engine", (float) s); end ("engine"); return; }
        const int h = hitTest (p);
        if (h < 0)
            return;
        auto& c = ctls[(size_t) h];
        const String pid = c.pid();
        auto* prm = c.prm;
        if (prm == nullptr)
            return;
        if (e.mods.isCommandDown() && (c.kind == Kind::Big || c.kind == Kind::Small))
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
            setTimeFromX (dragTap, jlimit (kPlot.getX() + 1, kPlot.getRight(), p.x));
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
        const float range = c.kind == Kind::Big ? 220.0f : 180.0f;
        setNorm (pid, dragStart + (dragStartY - p.y) / range * fine);
    }

    void mouseUp (const MouseEvent&) override
    {
        if (dragTap >= 0) end (tapPid (dragTap));
        if (dragFb) end ("fb");
        if (dragging >= 0)
        {
            end (ctls[(size_t) dragging].pid());
            repaint (ctls[(size_t) dragging].hit.expanded (14, 24).toNearestInt());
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
        if (c.kind == Kind::Big || c.kind == Kind::Small)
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
        if (c.kind == Kind::Big || c.kind == Kind::Small)
            setNorm (c.pid(), prm->getValue() + d * (e.mods.isShiftDown() ? 0.02f : 0.08f));
    }

    // ---------------------------------------------------------------------------------------------------------
    // Le tic de la face (60 Hz). Seul ce qui bouge est redessine.
    int tickCount = 0;
    String lastCpuText;
    bool lastSync = true;
    int lastOnset = -1;
    int64_t lastWritten = 0;
    float drawnBpm = -1;
    bool drawnPlaying = false;
    float mapSig = -1;
    double lastTickMs = 0;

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
        // l'ecran des echos : refait si les reglages ou le temps reel bougent, ou tant que le vrai signal avance
        computeTaps();
        span += (spanTarget - span) * jmin (1.0f, dt * 6.0f);
        if (std::abs (spanTarget - span) < 0.001f) span = spanTarget;
        float sig = span * 7.0f + m.delayMs[0].load() * 0.013f + m.delayMs[1].load() * 0.017f + m.freeze.load() * 3.0f;
        for (const char* k : { "fb", "mode", "engine", "highcut", "lowcut", "diffuse", "pitch", "reverse", "head1", "head2", "head3", "sync", "link" })
            sig += value (k) * (float) (k[0] + 3 * k[1]);
        const int on = m.onsetCount.load();
        const int64_t wr = m.envWritten.load();
        const float playT = (float) ((wr - m.onsetAt.load() / Meters::kEnvStep) * Meters::kEnvStep / m.sampleRate.load());
        const bool live = on > 0 && wr != lastWritten && playT < span * 1.05f + 0.3f;
        if (std::abs (sig - mapSig) > 1.0e-4f || on != lastOnset || live)
        {
            mapSig = sig;
            lastOnset = on;
            repaint (kMap.toNearestInt());
        }
        lastWritten = wr;
        // la platine : le moteur suit le jeu de l'hote ou le signal ; vitesse = 1 / temps (la bande ralentit avec un
        // temps long), un rien de pleurage ; REVERSE tourne a l'envers
        {
            const bool run = proc.hostPlaying.load() || m.wetPeak.load() > 0.0008f || m.inPeak.load() > 0.0008f || m.freeze.load() > 0.5f;
            const float tL = jmax (0.02f, m.delayMs[0].load() * 0.001f);
            const float target = run ? jlimit (0.06f, 1.6f, 0.55f * std::sqrt (0.375f / tL)) * (value ("reverse") > 0.5f ? -1.0f : 1.0f) : 0.0f;
            reelSpeed += (target - reelSpeed) * jmin (1.0f, dt * 2.2f);
            if (std::abs (reelSpeed) < 0.002f && target == 0.0f) reelSpeed = 0;
            if (reelSpeed != 0.0f)
            {
                const float wobble = 1.0f + 0.04f * m.wowNow.load() * value ("wow") * 0.01f;
                const double degL = (double) reelSpeed * 360.0 * dt * wobble;
                reelAng[0] += degL;
                reelAng[1] += degL * 60.0 / 44.0; // la galette mince tourne plus vite
                repaint (kDeck.toNearestInt());
            }
            else if ((tickCount % 6) == 0)
                repaint (kDeck.toNearestInt()); // les voyants
        }
        // les petits ecrans
        {
            const float gr = m.duckGr.load();
            duckShown = gr > duckShown ? gr : duckShown + (gr - duckShown) * 0.15f;
            if ((tickCount & 1) == 0) repaint (kDuckScr.toNearestInt());
            if (value ("moddepth") > 0.001f)
            {
                modPhase = std::fmod (modPhase - dt * value ("modrate") * 0.5f, 1.0f);
                repaint (kModScr.toNearestInt());
            }
        }
        // l'en-tete : CPU, tempo
        if (tickCount % 15 == 0)
        {
            const String c = String (m.cpu.load() * 100.0f, 1);
            if (c != lastCpuText || std::abs (drawnBpm - (float) proc.hostBpm.load()) > 0.01f || drawnPlaying != proc.hostPlaying.load())
            {
                lastCpuText = c;
                repaint (Rectangle<int> (796, 14, 440, 30));
            }
        }
        bool any = false;
        for (auto& c : ctls)
            if (c.prm != nullptr && std::abs (c.prm->getValue() - c.last) > 1.0e-5f)
            {
                repaint (c.hit.expanded (14, 24).toNearestInt());
                any = true;
            }
        if (any)
        {
            repaint (kTime.toNearestInt());
            repaint (kChar.withHeight (40).toNearestInt());
            repaint (Rectangle<int> (680, 360, 140, 170));
            repaint (kFiltScr.toNearestInt());
            repaint (kModScr.toNearestInt());
            repaint (kLoop.toNearestInt());
            repaint (kMaster.toNearestInt());
        }
        if (proc.presetName != drawnPreset) repaint (476, 14, 302, 30);
    }

    Image background;
    float bgScale = 0;
    std::unique_ptr<Drawable> wordmark;
    MMDelayProcessor& proc;
};

// =================================================================================================================
MMDelayEditor::MMDelayEditor (MMDelayProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    face = std::make_unique<Face> (p);
    addAndMakeVisible (*face);
    ++liveEditors;
    setResizable (true, true);
    setResizeLimits (kW * 50 / 100, kH * 50 / 100, kW * 160 / 100, kH * 160 / 100);
    getConstrainer()->setFixedAspectRatio ((double) kW / kH);
    int w = proc.editorWidth.load() > 0 ? proc.editorWidth.load() : kW;
    if (auto* dsp = Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = dsp->userArea;
        w = jmin (w, (int) (area.getWidth() * 0.97), (int) ((area.getHeight() - 40) * kW / kH));
    }
    w = jlimit (kW * 50 / 100, kW * 160 / 100, w);
    setSize (w, w * kH / kW);
    startTimerHz (60);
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
    proc.editorWidth = getWidth();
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
