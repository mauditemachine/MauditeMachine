#include "PluginEditor.h"

#include "Art.h"
#include "FontData.h"
#include "Presets.h"

namespace mmdisto
{
using namespace juce;

namespace
{
// ---------------------------------------------------------------------------------------------------------------
// Les cotes (les memes que assets/render.py)
constexpr float kWood = 36;
const Rectangle<float> kVu[2] = { { 60, 80, 270, 200 }, { 950, 80, 270, 200 } };
const Rectangle<float> kVuWin { 16, 16, 238, 144 };
const Point<float> kVuPivot { 135, 196 };
const Rectangle<float> kTubes { 346, 74, 588, 214 };
constexpr float kTubeX[3] = { 480, 640, 800 };
constexpr float kTubeTop = 88, kTubeW = 92, kTubeH = 176;
const Rectangle<float> kScreen { 60, 304, 580, 220 };
const Rectangle<float> kBand { 656, 304, 564, 244 };
const Rectangle<float> kMaster { 60, 562, 744, 242 };
const Rectangle<float> kMod { 816, 562, 404, 242 };
// le spectre dans l'ecran
const Rectangle<float> kSpec { 74, 342, 552, 150 };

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

// La position d'un VU (meme loi que render.py) : 0 VU = 100 %, +3 = 141 %
float vuPos (float db) { return jlimit (0.0f, 1.08f, std::pow (10.0f, db / 20.0f) / 1.4125f); }

String fmtFreq (float f) { return f >= 1000.0f ? String (f / 1000.0f, f >= 10000.0f ? 1 : 2) + " kHz" : String (roundToInt (f)) + " Hz"; }
String fmtDb (float d) { return (d > 0.05f ? "+" : "") + String (d, 1) + " dB"; }
String fmtSigned (float v) { return (v > 0.005f ? "+" : "") + String (roundToInt (v * 100.0f)); }
} // namespace


// =================================================================================================================
class Face : public Component
{
public:
    explicit Face (MMDistoProcessor& p) : proc (p)
    {
        setOpaque (true);
        setLookAndFeel (&look);
        resetSpectrum();
        buildControls();
        resolve();
        loadLogo();
    }
    ~Face() override { setLookAndFeel (nullptr); }

    // ---------------------------------------------------------------------------------------------------------
    // Les commandes
    enum class Kind { Big, Small, Selector, Toggle, Key, Choice, ChoiceValue, Slider, BoolPill };
    struct Ctl
    {
        Kind kind;
        std::function<String()> pid;
        Point<float> c;
        float r = 0;
        Rectangle<float> hit;
        String name;
        int target = -1;          // la cible de modulation dont l'anneau s'affiche
        int value = 0;            // ChoiceValue : la valeur posee au clic
        std::function<String (float)> fmt;
        bool centre = false;
        RangedAudioParameter* prm = nullptr; // le reglage (resolu pour la bande choisie)
        float last = -1.0f;                  // la valeur au dernier dessin
        int slot = -1;                       // une ligne de la modulation : grisee si la route est vide
    };
    std::vector<Ctl> ctls;
    MenuLook look;

    String bandId (const char* p) const { return id::band (proc.uiBand.load(), p); }

    void addKnob (Kind k, std::function<String()> pid, float cx, float cy, float r, const String& name, int target, std::function<String (float)> fmt,
                  bool centre = false)
    {
        Ctl c { k, std::move (pid), { cx, cy }, r, Rectangle<float> (cx - r - 6, cy - r - 6, 2 * r + 12, 2 * r + 12), name, target, 0, std::move (fmt), centre };
        ctls.push_back (std::move (c));
    }
    void addToggle (std::function<String()> pid, Rectangle<float> r, const String& name)
    {
        Ctl c { Kind::Toggle, std::move (pid), r.getCentre(), 0, r.expanded (4), name };
        ctls.push_back (std::move (c));
    }

    void buildControls()
    {
        auto fixed = [] (const char* s) { return [p = String (s)] { return p; }; };
        auto band = [this] (const char* s) { return [this, p = String (s)] { return bandId (p.toRawUTF8()); }; };
        auto fDrive = [] (float v) { return String (v, 1); };
        auto fPct = [] (float v) { return String (roundToInt (v)) + " %"; };

        // --- la bande choisie ---
        Ctl sel { Kind::Selector, band ("style"), { 772, 438 }, 34, Rectangle<float> (730, 396, 84, 84), "STYLE" };
        ctls.push_back (sel);
        addKnob (Kind::Big, band ("drive"), 946, 430, 50, "DRIVE", TDrive, fDrive);
        addKnob (Kind::Small, band ("dyn"), 1058, 398, 19, "DYNAMICS", TDynamics,
                 [] (float v) { return std::abs (v) < 0.005f ? String ("OFF") : v > 0 ? "COMP " + String (roundToInt (v * 100)) : "GATE " + String (roundToInt (-v * 100)); }, true);
        addKnob (Kind::Small, band ("fb"), 1123, 398, 19, "FEEDBACK", TFeedback, fPct);
        addKnob (Kind::Small, band ("fbf"), 1188, 398, 19, "FB FREQ", TFbFreq, fmtFreq);
        addKnob (Kind::Small, band ("tone"), 1058, 482, 19, "TONE", TBandTone, [] (float v) { return std::abs (v) < 0.005f ? String ("FLAT") : (v < 0 ? "DARK " : "BRIGHT ") + String (roundToInt (std::abs (v) * 100)); }, true);
        addKnob (Kind::Small, band ("level"), 1123, 482, 19, "LEVEL", -1, fmtDb);
        addKnob (Kind::Small, band ("mix"), 1188, 482, 19, "MIX", -1, fPct);
        for (int i = 0; i < 3; ++i)
        {
            static const char* ids[] = { "on", "solo", "mute" };
            static const char* names[] = { "ON", "SOLO", "MUTE" };
            Ctl c { Kind::BoolPill, band (ids[i]), {}, 0, Rectangle<float> (1034 + 62.0f * (float) i, 314, 56, 18), names[i] };
            ctls.push_back (c);
        }

        // --- la chaine ---
        const float ky = 648;
        addKnob (Kind::Big, fixed ("in"), 118, ky, 30, "INPUT", -1, fmtDb, true);
        addKnob (Kind::Big, fixed ("lowcut"), 222, ky, 30, "LOW CUT", TLowCut, [] (float v) { return v <= 20.5f ? String ("OFF") : fmtFreq (v); });
        addKnob (Kind::Big, fixed ("tone"), 326, ky, 30, "TONE", TTone, [] (float v) { return std::abs (v) < 0.005f ? String ("FLAT") : (v < 0 ? "DARK " : "BRIGHT ") + String (roundToInt (std::abs (v) * 100)); }, true);
        {
            Ctl c { Kind::Key, fixed ("punish"), { 433, ky }, 0, Rectangle<float> (395, ky - 30, 76, 60), "PUNISH" };
            ctls.push_back (c);
        }
        addKnob (Kind::Big, fixed ("highcut"), 538, ky, 30, "HIGH CUT", THighCut, [] (float v) { return v >= 20500 ? String ("OFF") : fmtFreq (v); });
        addKnob (Kind::Big, fixed ("mix"), 642, ky, 30, "MIX", TMix, fPct);
        addKnob (Kind::Big, fixed ("out"), 746, ky, 30, "OUTPUT", TOutput, fmtDb, true);
        addToggle (fixed ("thump"), { 198, 738, 44, 20 }, "BUMP");
        addToggle (fixed ("steep"), { 514, 738, 44, 20 }, "STEEP");
        addToggle (fixed ("auto"), { 722, 738, 44, 20 }, "AUTO");
        addKnob (Kind::Small, fixed ("bal"), 118, 748, 13, "DRIVE BAL", -1, fmtSigned, true);

        // --- en-tete : qualite ---
        for (int i = 0; i < 4; ++i)
        {
            Ctl c { Kind::ChoiceValue, fixed ("quality"), {}, 0, Rectangle<float> (872 + 58.0f * (float) i, 19, 54, 20), qualityNames()[i] };
            c.value = i;
            ctls.push_back (c);
        }
        // --- l'ecran : bandes, stereo / M/S ---
        for (int i = 0; i < 3; ++i)
        {
            Ctl c { Kind::ChoiceValue, fixed ("bands"), {}, 0, Rectangle<float> (122 + 28.0f * (float) i, 314, 24, 18), String (i + 1) };
            c.value = i;
            ctls.push_back (c);
        }
        for (int i = 0; i < 2; ++i)
        {
            Ctl c { Kind::ChoiceValue, fixed ("chmode"), {}, 0, Rectangle<float> (514 + 58.0f * (float) i, 314, 54, 18), i == 0 ? "STEREO" : "M/S" };
            c.value = i;
            ctls.push_back (c);
        }

        // --- modulation ---
        for (int l = 0; l < 2; ++l)
        {
            const float x0 = 830 + 128.0f * (float) l;
            addKnob (Kind::Small, [l] { return id::lfo (l, "rate"); }, x0 + 24, 666, 14, "RATE", -1, [] (float v) { return String (v, v < 1 ? 2 : 1) + " Hz"; });
            Ctl sh { Kind::Choice, [l] { return id::lfo (l, "shape"); }, {}, 0, Rectangle<float> (x0 + 48, 648, 64, 16), "SHAPE" };
            ctls.push_back (sh);
            Ctl dv { Kind::Choice, [l] { return id::lfo (l, "div"); }, {}, 0, Rectangle<float> (x0 + 48, 670, 64, 16), "DIV" };
            ctls.push_back (dv);
            addToggle ([l] { return id::lfo (l, "sync"); }, { x0 + 48, 690, 30, 14 }, "SYNC");
        }
        addKnob (Kind::Small, fixed ("eatk"), 1100, 666, 13, "ATK", -1, [] (float v) { return String (v, v < 10 ? 1 : 0) + " ms"; });
        addKnob (Kind::Small, fixed ("erel"), 1146, 666, 13, "REL", -1, [] (float v) { return String (roundToInt (v)) + " ms"; });
        addKnob (Kind::Small, fixed ("esens"), 1192, 666, 13, "SENS", -1, fmtDb, true);
        for (int s = 0; s < kSlots; ++s)
        {
            const float y = 718 + 21.0f * (float) s;
            Ctl src { Kind::Choice, [s] { return id::slot (s, "src"); }, {}, 0, Rectangle<float> (858, y, 62, 17), "SRC" };
            Ctl dst { Kind::Choice, [s] { return id::slot (s, "dst"); }, {}, 0, Rectangle<float> (938, y, 96, 17), "DST" };
            Ctl amt { Kind::Slider, [s] { return id::slot (s, "amt"); }, {}, 0, Rectangle<float> (1046, y + 2, 160, 13), "AMT" };
            src.slot = dst.slot = amt.slot = s;
            ctls.push_back (src);
            ctls.push_back (dst);
            ctls.push_back (amt);
        }
    }

    // Les reglages de chaque commande (a refaire quand la bande choisie change)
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
    float norm (const String& pid) const
    {
        if (auto* p = param (pid))
            return p->getValue();
        return 0;
    }
    bool slotActive (int s) const { return value (id::slot (s, "src")) > 0.5f && value (id::slot (s, "dst")) > 0.5f; }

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
    float forcedScale = 1.0f; // le banc : capture a 2x

    // Tout ce qui ne bouge pas, une fois par taille de fenetre
    void renderBackground()
    {
        bgScale = currentScale();
        background = Image (Image::RGB, roundToInt (getWidth() * bgScale), roundToInt (getHeight() * bgScale), false);
        Graphics g (background);
        g.addTransform (AffineTransform::scale (bgScale));
        gS = bgScale;
        art::draw (g, "panel.jpg", { 0, 0, (float) getWidth(), (float) getHeight() }, gS);

        // l'en-tete : le wordmark (la meme serigraphie que MM-ARP), MM-DISTO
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
        text (g, "MM-DISTO", 322, 30, 19, 600, col::silk, Justification::centredLeft, 0.14f);
        text (g, "QUALITY", 864, 29, 8.5f, 700, col::dim, Justification::right, 0.2f);
        text (g, "FIRMWARE V.1.0 / 2026", 1226, 36, 7.0f, 700, col::faint, Justification::right, 0.18f);

        // titres de sections (serigraphie)
        label (g, "TUBE STAGE", kTubes.getCentreX(), 66, col::dim, 8.0f);
        label (g, "MASTER", kMaster.getCentreX(), 578, col::silk, 9.5f);
        label (g, "MODULATION", kMod.getCentreX(), 578, col::silk, 9.5f);
        // la chaine : PRE | DRIVE | POST
        g.setColour (Colour (0x30000000));
        for (float x : { 380.0f, 486.0f })
            g.fillRect (x, 596.0f, 1.0f, 190.0f);
        g.setColour (Colour (0x14ffffff));
        for (float x : { 381.0f, 487.0f })
            g.fillRect (x, 596.0f, 1.0f, 190.0f);
        label (g, "PRE", 222, 594, col::dim, 7.5f);
        label (g, "POST", 642, 594, col::dim, 7.5f);
        // l'aide sous l'ecran (comme la ligne du bas de MM-RYTM)
        {
            float x = 64;
            auto part = [&] (const String& s, Colour c) {
                text (g, s, x, 539, 7.2f, 700, c, Justification::centredLeft, 0.14f);
                x += textWidth (s, 7.2f, 700, 0.14f) + 3;
            };
            part ("CLICK A BAND OR A TUBE :", col::faint);
            part ("SELECT", col::dim);
            part ("  DRAG UP / DOWN :", col::faint);
            part ("DRIVE", col::dim);
            part ("  DRAG A SPLIT :", col::faint);
            part ("CROSSOVER", col::dim);
        }

        // graduations autour des knobs
        for (auto& c : ctls)
            if (c.kind == Kind::Big || c.kind == Kind::Small)
                knobScale (g, c.c.x, c.c.y, c.r, c.centre, c.kind == Kind::Big ? 10 : 8);
        // les chiffres du DRIVE (0 a 10), comme une face d'ampli
        for (int i = 0; i <= 10; i += 2)
        {
            const float a = MathConstants<float>::pi * (-0.75f + 1.5f * (float) i / 10.0f);
            text (g, String (i), 946 + 70 * std::sin (a), 430 - 70 * std::cos (a), 8.0f, 700, col::dim, Justification::horizontallyCentred);
        }
        // les traits du selecteur de style
        for (int i = 0; i < styleNames().size(); ++i)
        {
            const auto tk0 = stylePos (i, 40.0f), tk1 = stylePos (i, 45.0f);
            g.setColour (Colour (0xff8e887e));
            g.drawLine (tk0.x, tk0.y, tk1.x, tk1.y, 1.3f);
        }
        // les cases de la modulation
        for (int l = 0; l < 3; ++l)
        {
            const auto r = modScreen (l);
            g.setColour (Colour (0x2affffff));
            g.drawRoundedRectangle (r.translated (0, 1).expanded (0.6f), 5, 1.0f);
            g.setColour (col::screen);
            g.fillRoundedRectangle (r, 5);
        }
        for (int s = 0; s < kSlots; ++s)
        {
            const float y = 718 + 21.0f * (float) s;
            g.setColour (col::dim);
            Path a;
            a.startNewSubPath (924, y + 8.5f);
            a.lineTo (932, y + 8.5f);
            a.startNewSubPath (929, y + 5.5f);
            a.lineTo (932, y + 8.5f);
            a.lineTo (929, y + 11.5f);
            g.strokePath (a, PathStrokeType (1.1f));
        }
        // les levres des VU : le nom de la mesure
        text (g, "HEAT", kVu[0].getCentreX(), kVu[0].getY() + 186, 7.5f, 700, Colour (0xff6b665e), Justification::horizontallyCentred, 0.3f);
        text (g, "LEVEL", kVu[1].getCentreX(), kVu[1].getY() + 186, 7.5f, 700, Colour (0xff6b665e), Justification::horizontallyCentred, 0.3f);
    }

    Point<float> stylePos (int i, float rad) const
    {
        const float a = degreesToRadians (-135.0f + 270.0f * (float) i / 11.0f);
        return { 772 + rad * std::sin (a), 438 - rad * std::cos (a) };
    }
    Rectangle<float> modScreen (int l) const { return { 830 + 128.0f * (float) l, 596, 118, 44 }; }

    // ---------------------------------------------------------------------------------------------------------
    void paint (Graphics& g) override
    {
        if (background.isNull() || std::abs (bgScale - currentScale()) > 0.001f)
            renderBackground();
        gS = bgScale;
        const auto clip = g.getClipBounds().toFloat();
        g.drawImage (background, getLocalBounds().toFloat());

        if (clip.intersects (Rectangle<float> (470, 10, 770, 40))) paintHeader (g);
        for (int m = 0; m < 2; ++m)
            if (clip.intersects (kVu[m])) paintVu (g, m);
        if (clip.intersects (kTubes)) paintTubes (g);
        if (clip.intersects (kScreen)) paintScreen (g);
        if (clip.intersects (kBand)) paintBandTitle (g);
        for (int l = 0; l < 3; ++l)
            if (clip.intersects (modScreen (l))) paintModScreen (g, l);
        for (int i = 0; i < (int) ctls.size(); ++i)
            if (clip.intersects (ctls[(size_t) i].hit.expanded (14, 24))) paintCtl (g, i);
        for (int s = 0; s < kSlots; ++s)
        {
            const float y = 718 + 21.0f * (float) s;
            if (clip.intersects (Rectangle<float> (830, y, 26, 17)))
                text (g, "#" + String (s + 1), 836, y + 8.5f, 8.5f, 700, slotActive (s) ? col::amberHi : col::dim, Justification::centredLeft, 0.1f);
        }
    }

    String drawnPreset;
    void paintHeader (Graphics& g)
    {
        // le preset : < NOM >
        const Rectangle<float> pr (476, 17, 300, 24);
        g.setColour (Colour (0x2affffff));
        g.drawRoundedRectangle (pr.translated (0, 1).expanded (0.6f), 5, 1);
        g.setColour (col::screen);
        g.fillRoundedRectangle (pr, 5);
        text (g, "<", pr.getX() + 14, pr.getCentreY(), 12, 700, hoverZone == 1 ? col::amberHi : col::dim, Justification::horizontallyCentred);
        text (g, ">", pr.getRight() - 14, pr.getCentreY(), 12, 700, hoverZone == 2 ? col::amberHi : col::dim, Justification::horizontallyCentred);
        drawnPreset = proc.presetName;
        text (g, drawnPreset, pr.getCentreX(), pr.getCentreY(), 11, 700, hoverZone == 3 ? col::amberHi : col::amber, Justification::horizontallyCentred, 0.12f);
        // la charge du processeur et le sur-echantillonnage
        const float cpu = proc.engine.meters.cpu.load();
        text (g, "CPU " + String (cpu * 100.0f, 1) + " %   " + String (proc.engine.factor()) + "X", 1226, 23, 7.5f, 700, col::dim, Justification::right, 0.14f);
    }

    // --- les VU ---
    float vuNeedle[2] { 0, 0 }, vuVel[2] { 0, 0 }, vuDrawn[2] { -1, -1 };
    bool lampDrawn[2] { false, false };
    bool vuLamp (int m) const { return m == 0 ? vuNeedle[0] > 1.0f : proc.engine.meters.outPeak.load() > 0.98f; }
    void paintVu (Graphics& g, int m)
    {
        const auto box = kVu[m];
        const auto win = kVuWin + box.getPosition();
        art::draw (g, m == 0 ? "vu-drive.png" : "vu-out.png", win, gS);
        {
            Graphics::ScopedSaveState ss (g);
            Path clipP;
            clipP.addRoundedRectangle (win, 7);
            g.reduceClipRegion (clipP);
            // PUNISH : la lampe du VU DRIVE vire au rouge
            if (m == 0 && value ("punish") > 0.5f)
            {
                g.setGradientFill (ColourGradient (Colour (0x48ff3010), win.getCentreX(), win.getBottom(), Colour (0x00ff3010), win.getCentreX(), win.getY(), false));
                g.fillRect (win);
            }
            const auto pv = kVuPivot + box.getPosition();
            const float a = degreesToRadians (-48.0f + 96.0f * vuNeedle[m]);
            const float len = 158.0f, sx = std::sin (a), cy = std::cos (a);
            // l'ombre de l'aiguille sur le papier (lumiere en haut a gauche)
            g.setColour (Colour (0x2a000000));
            g.drawLine (pv.x + 2.5f + sx * 40, pv.y + 3 - cy * 40, pv.x + 2.5f + sx * len, pv.y + 3 - cy * len, 2.2f);
            g.setColour (Colour (0xff141210));
            g.drawLine (pv.x + sx * 30, pv.y - cy * 30, pv.x + sx * len, pv.y - cy * len, 1.5f);
            g.setColour (col::red);
            g.drawLine (pv.x + sx * (len - 16), pv.y - cy * (len - 16), pv.x + sx * len, pv.y - cy * len, 1.5f);
        }
        art::draw (g, "vu-glass.png", win, gS);
        // la lampe de crete : s'allume au-dela de +3 VU
        const bool peak = vuLamp (m);
        lampDrawn[m] = peak;
        vuDrawn[m] = vuNeedle[m];
        const Point<float> lp (box.getRight() - 24, box.getY() + 186);
        g.setColour (peak ? col::red : Colour (0xff2a1210));
        g.fillEllipse (lp.x - 3.5f, lp.y - 3.5f, 7, 7);
        if (peak)
        {
            g.setColour (col::red.withAlpha (0.3f));
            g.fillEllipse (lp.x - 7, lp.y - 7, 14, 14);
        }
        g.setColour (Colour (0x40ffffff));
        g.fillEllipse (lp.x - 1.5f, lp.y - 2.2f, 2.4f, 1.6f);
    }

    // --- les lampes ---
    float heat[3] { 0, 0, 0 };
    float flick[3] { 0, 0, 0 };
    float tubeDrawn[3] { -1, -1, -1 };
    int bandForTube (int t) const
    {
        const int n = 1 + (int) value ("bands");
        if (n == 1) return t == 1 ? 0 : -1;
        if (n == 2) return t == 0 ? 0 : t == 2 ? 1 : -1;
        return t;
    }
    float tubeGlow (int t) const
    {
        const int b = bandForTube (t);
        const float idle = b >= 0 && value (id::band (b, "on")) > 0.5f ? 0.2f : 0.0f;
        return jlimit (0.0f, 1.0f, idle + jlimit (0.0f, 1.2f, heat[t]) * 0.85f) * (1.0f + 0.05f * flick[t]);
    }
    // Une image teintee : son canal alpha rempli de la couleur
    void tinted (Graphics& g, const String& name, Rectangle<float> box, Colour c)
    {
        const auto img = art::sized (name, roundToInt (box.getWidth() * gS), roundToInt (box.getHeight() * gS));
        if (img.isNull()) return;
        g.setColour (c);
        g.drawImage (img, box, RectanglePlacement::stretchToFit, true);
    }
    void paintTubes (Graphics& g)
    {
        Graphics::ScopedSaveState ss (g);
        Path clipP;
        clipP.addRoundedRectangle (kTubes.reduced (2), 12);
        g.reduceClipRegion (clipP);
        for (int t = 0; t < 3; ++t)
        {
            const float cx = kTubeX[t];
            const int b = bandForTube (t);
            const float h = jlimit (0.0f, 1.2f, heat[t]);
            const float glow = tubeGlow (t);
            tubeDrawn[t] = glow;
            const float py = kTubeTop + 88; // le milieu de la plaque
            const Rectangle<float> tb (cx - kTubeW / 2, kTubeTop, kTubeW, kTubeH);
            if (glow > 0.01f)
            {
                // le halo derriere la lampe, sa lumiere sur le fond de la vitrine et sur le support
                const float rad = 80.0f + 90.0f * glow;
                ColourGradient halo (Colour (0xffff7a1a).withAlpha (0.5f * glow), cx, py, Colour (0x00ff5a00), cx, py + rad, true);
                halo.addColour (0.4, Colour (0xffff5a10).withAlpha (0.18f * glow));
                g.setGradientFill (halo);
                g.fillEllipse (cx - rad, py - rad, 2 * rad, 2 * rad);
                g.setGradientFill (ColourGradient (Colour (0xffff8a30).withAlpha (0.45f * glow), cx, kTubeTop + kTubeH - 6, Colour (0x00ff6000), cx + 46, kTubeTop + kTubeH - 6, true));
                g.fillEllipse (cx - 46, kTubeTop + kTubeH - 16, 92, 20);
            }
            art::draw (g, "tube.png", tb, gS);
            if (glow > 0.01f)
            {
                // toute l'ampoule s'eclaire de l'interieur
                tinted (g, "tube-glow.png", tb, Colour (0xffff6a14).withAlpha (jmin (1.0f, 0.95f * glow)));
                // le filament dans la fente de la plaque
                const float s0 = kTubeTop + 66, s1 = kTubeTop + 112;
                g.setGradientFill (ColourGradient (Colour (0xffff6a10).withAlpha (0.6f * glow), cx, (s0 + s1) / 2, Colour (0x00ff4000), cx + 16, (s0 + s1) / 2, true));
                g.fillRect (cx - 16, s0 - 4, 32.0f, s1 - s0 + 8);
                g.setGradientFill (ColourGradient (Colour (0xffffe6b0).withAlpha (jmin (1.0f, glow * 1.25f)), cx, s0, Colour (0xffff7a1a).withAlpha (glow), cx, s1, false));
                g.fillRoundedRectangle (cx - 1.7f, s0, 3.4f, s1 - s0, 1.5f);
                // la lueur du chauffage au-dessus et au-dessous de la plaque
                for (float yy : { kTubeTop + 58.0f, kTubeTop + 120.0f })
                {
                    g.setGradientFill (ColourGradient (Colour (0xffffa040).withAlpha (0.8f * glow), cx, yy, Colour (0x00ff6000), cx + 18, yy, true));
                    g.fillEllipse (cx - 18, yy - 5.5f, 36, 11);
                }
                // au-dela du rouge : la lueur bleue de l'ionisation
                const float ion = jlimit (0.0f, 1.0f, (h - 0.8f) * 2.5f) * (0.75f + 0.25f * flick[t]);
                if (ion > 0.01f)
                {
                    g.setGradientFill (ColourGradient (Colour (0xff6a5cff).withAlpha (0.5f * ion), cx, py, Colour (0x006a5cff), cx + 34, py, true));
                    g.fillEllipse (cx - 34, py - 52, 68, 104);
                }
            }
            art::draw (g, "tube-hl.png", tb, gS);
            if (glow > 0.05f)
                tinted (g, "tube-hl.png", tb, Colour (0xffffa050).withAlpha (0.45f * glow));
            // le nom sous la lampe
            const bool selBand = b >= 0 && b == proc.uiBand.load();
            String nm = b < 0 ? String ("---") : String (b + 1) + "  " + styleNames()[(int) value (id::band (b, "style"))];
            if (b >= 0 && value (id::band (b, "on")) < 0.5f) nm = String (b + 1) + "  BYPASS";
            text (g, nm, cx, 278, 8.5f, 700, selBand ? col::amberHi : (b < 0 ? col::faint : col::dim), Justification::horizontallyCentred, 0.18f);
            if (selBand)
            {
                g.setColour (col::amber);
                g.fillRoundedRectangle (cx - 16, 284, 32, 1.6f, 0.8f);
            }
        }
    }

    // --- l'ecran : bandes et spectre ---
    static constexpr int kPts = 300;
    float specOut[kPts], specIn[kPts];
    void resetSpectrum()
    {
        std::fill (std::begin (specOut), std::end (specOut), -100.0f);
        std::fill (std::begin (specIn), std::end (specIn), -100.0f);
    }
    float xOf (float f) const { return kSpec.getX() + kSpec.getWidth() * std::log (f / 20.0f) / std::log (1000.0f); }
    float fOf (float x) const { return 20.0f * std::pow (1000.0f, (x - kSpec.getX()) / kSpec.getWidth()); }
    float xoFreq (int k) const
    {
        const float xo1 = value ("xo1"), xo2 = jmax (value ("xo2"), xo1 * 1.4f);
        return k == 0 ? xo1 : xo2;
    }
    int bandAtX (float x) const
    {
        const int n = 1 + (int) value ("bands");
        if (n == 1) return 0;
        if (x < xOf (xoFreq (0))) return 0;
        if (n == 2 || x < xOf (xoFreq (1))) return 1;
        return 2;
    }
    Rectangle<float> bandRect (int b) const
    {
        const int n = 1 + (int) value ("bands");
        float x0 = kSpec.getX(), x1 = kSpec.getRight();
        if (n >= 2)
        {
            const float a = xOf (xoFreq (0)), c = n == 3 ? xOf (xoFreq (1)) : kSpec.getRight();
            if (b == 0) x1 = a;
            else if (b == 1) { x0 = a; x1 = c; }
            else x0 = c;
        }
        return { x0, kSpec.getY(), x1 - x0, kSpec.getHeight() };
    }
    float specY (float db) const { return kSpec.getBottom() - kSpec.getHeight() * jlimit (0.0f, 1.0f, (db + 80.0f) / 80.0f); }
    void paintScreen (Graphics& g)
    {
        text (g, "BANDS", 76, 323, 8.5f, 700, col::dim, Justification::centredLeft, 0.18f);
        const int n = 1 + (int) value ("bands");
        const int sb = proc.uiBand.load();
        for (int b = 0; b < n; ++b)
            if (b == sb && n > 1)
            {
                g.setColour (col::amber.withAlpha (0.07f));
                g.fillRect (bandRect (b));
            }
        // grille
        g.setColour (Colour (0x10ffffff));
        for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
            g.fillRect (xOf (f), kSpec.getY(), 1.0f, kSpec.getHeight());
        for (int d = 1; d < 4; ++d)
            g.fillRect (kSpec.getX(), kSpec.getY() + kSpec.getHeight() * (float) d / 4.0f, kSpec.getWidth(), 1.0f);
        for (auto [f, s] : { std::pair<float, const char*> { 50, "50" }, { 100, "100" }, { 200, "200" }, { 500, "500" }, { 1000, "1K" }, { 2000, "2K" }, { 5000, "5K" }, { 10000, "10K" } })
            text (g, s, xOf (f), 508, 7.0f, 700, col::faint, Justification::horizontallyCentred, 0.1f);
        // l'entree (gris) puis la sortie (ambre) : on voit les harmoniques que la disto ajoute
        {
            Path inL, outL, fill;
            for (int i = 0; i < kPts; ++i)
            {
                const float x = kSpec.getX() + kSpec.getWidth() * (float) i / (float) (kPts - 1);
                const float yi = specY (specIn[i]), yo = specY (specOut[i]);
                if (i == 0)
                {
                    inL.startNewSubPath (x, yi);
                    outL.startNewSubPath (x, yo);
                    fill.startNewSubPath (x, kSpec.getBottom());
                }
                else
                {
                    inL.lineTo (x, yi);
                    outL.lineTo (x, yo);
                }
                fill.lineTo (x, yo);
            }
            fill.lineTo (kSpec.getRight(), kSpec.getBottom());
            fill.closeSubPath();
            g.setGradientFill (ColourGradient (col::amber.withAlpha (0.42f), 0, kSpec.getY(), col::amber.withAlpha (0.03f), 0, kSpec.getBottom(), false));
            g.fillPath (fill);
            g.setColour (Colour (0x58d9d3c7));
            g.strokePath (inL, PathStrokeType (1.0f));
            g.setColour (col::amberHi.withAlpha (0.95f));
            g.strokePath (outL, PathStrokeType (1.4f));
        }
        // les separations et leurs poignees
        for (int k = 0; k < n - 1; ++k)
        {
            const float x = xOf (xoFreq (k));
            const bool hot = dragXo == k || hoverXo == k;
            g.setColour (hot ? col::amberHi : col::amber.withAlpha (0.7f));
            g.fillRect (x - 0.6f, kSpec.getY(), 1.2f, kSpec.getHeight());
            g.setColour (hot ? col::amberHi : col::amber);
            g.fillRoundedRectangle (x - 5, kSpec.getY() - 2, 10, 14, 3);
            g.setColour (col::screen);
            for (int j = 0; j < 3; ++j)
                g.fillRect (x - 2.5f, kSpec.getY() + 2.0f + 3.0f * (float) j, 5.0f, 1.0f);
            if (hot)
                text (g, fmtFreq (xoFreq (k)), x + 8, kSpec.getY() + 22, 8.5f, 700, col::amberHi, Justification::centredLeft, 0.08f);
        }
        // le nom de chaque bande et sa barre de DRIVE
        for (int b = 0; b < n; ++b)
        {
            const auto r = bandRect (b);
            const bool s = b == sb, on = value (id::band (b, "on")) > 0.5f;
            const float cx = r.getCentreX();
            const String st = styleNames()[(int) value (id::band (b, "style"))];
            const float sz = r.getWidth() < 90 ? 7.5f : 9.0f;
            text (g, String (b + 1) + (r.getWidth() < 70 ? "" : "  " + st), cx, kSpec.getY() + 26, sz, 700, s ? col::amberHi : col::dim, Justification::horizontallyCentred, 0.12f);
            // le DRIVE de la bande, en fine jauge sous son nom (glisser la bande vers le haut ou le bas le change)
            const float dv = value (id::band (b, "drive")) / 10.0f;
            const float bw = jmin (48.0f, r.getWidth() - 24);
            const Rectangle<float> bar (cx - bw / 2, kSpec.getY() + 34, bw, 2.5f);
            g.setColour (Colour (0x26ffffff));
            g.fillRoundedRectangle (bar, 1.2f);
            g.setColour (on ? (s ? col::amberHi : col::amber.withAlpha (0.75f)) : col::faint);
            g.fillRoundedRectangle (bar.withWidth (bw * dv), 1.2f);
            if (value (id::band (b, "mute")) > 0.5f) text (g, "MUTE", cx, kSpec.getY() + 46, 7.5f, 700, col::red, Justification::horizontallyCentred, 0.12f);
            else if (value (id::band (b, "solo")) > 0.5f) text (g, "SOLO", cx, kSpec.getY() + 46, 7.5f, 700, col::amberHi, Justification::horizontallyCentred, 0.12f);
        }
        // la legende des deux courbes
        g.setColour (Colour (0x58d9d3c7));
        g.fillRect (kSpec.getX() + 6, kSpec.getY() + 8, 10.0f, 1.2f);
        text (g, "IN", kSpec.getX() + 20, kSpec.getY() + 8.5f, 7.0f, 700, col::faint, Justification::centredLeft, 0.12f);
        g.setColour (col::amberHi);
        g.fillRect (kSpec.getX() + 38, kSpec.getY() + 8, 10.0f, 1.4f);
        text (g, "OUT", kSpec.getX() + 52, kSpec.getY() + 8.5f, 7.0f, 700, col::faint, Justification::centredLeft, 0.12f);
    }

    void paintBandTitle (Graphics& g)
    {
        const int b = proc.uiBand.load();
        const int st = (int) value (id::band (b, "style"));
        text (g, "BAND " + String (b + 1), 674, 323, 11, 700, col::amberHi, Justification::centredLeft, 0.16f);
        text (g, styleHints()[st], 742, 323.5f, 8.0f, 700, col::dim, Justification::centredLeft, 0.12f);
        // les etiquettes du selecteur (le style choisi en ambre)
        for (int i = 0; i < styleNames().size(); ++i)
        {
            const auto p = stylePos (i, 62.0f);
            const bool on = i == st;
            const float a = degreesToRadians (-135.0f + 270.0f * (float) i / 11.0f);
            Justification j = std::sin (a) > 0.3f ? Justification::centredLeft : std::sin (a) < -0.3f ? Justification::right : Justification::horizontallyCentred;
            const float px = p.x + (j == Justification::centredLeft ? -6.0f : j == Justification::right ? 6.0f : 0.0f);
            text (g, styleNames()[i], px, p.y, 7.8f, 700, on ? col::amberHi : (hoverStyle == i ? col::silk : col::dim), j, 0.1f);
        }
        // la reduction de la dynamique de la bande (si DYNAMICS tourne)
        const float dyn = value (id::band (b, "dyn"));
        if (std::abs (dyn) > 0.005f)
        {
            const float gr = jlimit (-24.0f, 0.0f, proc.engine.meters.bandGr[(size_t) b].load());
            const Rectangle<float> bar (1034, 430, 36, 3);
            g.setColour (Colour (0x22ffffff));
            g.fillRoundedRectangle (bar, 1.5f);
            g.setColour (col::amber);
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * -gr / 24.0f), 1.5f);
        }
    }

    // --- les sources de modulation ---
    float envHist[48] {};
    int envPos = 0;
    void paintModScreen (Graphics& g, int l)
    {
        const auto r = modScreen (l);
        const auto in = r.reduced (8, 7);
        const auto& m = proc.engine.meters;
        if (l < 2)
        {
            const int shape = (int) value (id::lfo (l, "shape"));
            const bool sync = value (id::lfo (l, "sync")) > 0.5f;
            text (g, "LFO " + String (l + 1), r.getX() + 6, r.getY() + 8, 7.5f, 700, col::dim, Justification::centredLeft, 0.12f);
            text (g, sync ? lfoDivNames()[(int) value (id::lfo (l, "div"))] : String (value (id::lfo (l, "rate")), 2) + " HZ", r.getRight() - 6, r.getY() + 8, 7.5f, 700,
                  col::amber, Justification::right, 0.1f);
            Path p;
            const auto w = in.withTrimmedTop (8);
            Random rr (7 + l);
            float held = rr.nextFloat() * 2 - 1;
            for (int i = 0; i <= 64; ++i)
            {
                const double ph = i / 64.0;
                float v = 0;
                switch (shape)
                {
                    case 0: v = (float) std::sin (2 * MathConstants<double>::pi * ph); break;
                    case 1: v = (float) (4.0 * std::abs (ph - 0.5) - 1.0); break;
                    case 2: v = (float) (2 * ph - 1); break;
                    case 3: v = (float) (1 - 2 * ph); break;
                    case 4: v = ph < 0.5 ? 1.0f : -1.0f; break;
                    case 5: if (i % 16 == 0) held = rr.nextFloat() * 2 - 1; v = held; break;
                    default: v = (float) std::sin (ph * 9.0 + l) * 0.6f + (float) std::sin (ph * 23.0) * 0.3f; break;
                }
                const float x = w.getX() + w.getWidth() * (float) ph, y = w.getCentreY() - v * w.getHeight() * 0.42f;
                if (i == 0) p.startNewSubPath (x, y);
                else p.lineTo (x, y);
            }
            g.setColour (col::amber.withAlpha (0.75f));
            g.strokePath (p, PathStrokeType (1.2f));
            const float v = m.src[(size_t) l].load();
            g.setColour (col::amberHi);
            g.fillEllipse (w.getRight() + 1 - 2.5f, w.getCentreY() - v * w.getHeight() * 0.42f - 2.5f, 5, 5);
        }
        else
        {
            text (g, "ENV FOLLOW", r.getX() + 6, r.getY() + 8, 7.5f, 700, col::dim, Justification::centredLeft, 0.12f);
            const auto w = in.withTrimmedTop (8);
            const float bw = w.getWidth() / (float) std::size (envHist);
            for (int i = 0; i < (int) std::size (envHist); ++i)
            {
                const float v = envHist[(size_t) ((envPos + i) % (int) std::size (envHist))];
                const float h = w.getHeight() * v;
                g.setColour (col::amber.withAlpha (0.25f + 0.6f * (float) i / (float) std::size (envHist)));
                g.fillRect (w.getX() + bw * (float) i, w.getBottom() - h, jmax (1.0f, bw - 0.6f), h);
            }
        }
    }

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
        bool dimmed = c.slot >= 0 && ! slotActive (c.slot);
        // LFO : en SYNC le RATE ne sert pas, sans SYNC la division ne sert pas
        if (c.name == "RATE" || c.name == "DIV")
        {
            const bool synced = value (c.pid().replace ("rate", "sync").replace ("div", "sync")) > 0.5f;
            dimmed = c.name == "RATE" ? synced : ! synced;
        }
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
                // l'anneau de modulation
                if (c.target >= 0)
                {
                    float m = proc.engine.meters.mod[(size_t) c.target].load();
                    if (c.target == TDrive) m += proc.engine.meters.mod[(size_t) (TDrive1 + proc.uiBand.load())].load();
                    if (m != 0.0f) modRing (g, c.c.x, c.c.y, c.r, nv, jlimit (0.0f, 1.0f, nv + m));
                }
                const float ly = c.c.y + c.r + (c.kind == Kind::Big ? 18.0f : 15.0f);
                const String s = hot && c.fmt ? c.fmt (v) : c.name;
                label (g, s, c.c.x, ly, hot ? col::amberHi : (dimmed ? col::faint : col::silk), c.kind == Kind::Big ? 9.5f : 8.0f);
                break;
            }
            case Kind::Selector:
            {
                const int n = styleNames().size();
                const float idx = (float) roundToInt (v);
                const float a = degreesToRadians (-135.0f + 270.0f * idx / (float) (n - 1));
                selectorKnob (g, c.c.x, c.c.y, c.r, a);
                label (g, "STYLE", c.c.x, c.c.y + 68, hot ? col::amberHi : col::silk, 9.5f);
                break;
            }
            case Kind::Toggle:
            {
                const auto r = c.hit.reduced (4);
                toggleSwitch (g, r, v > 0.5f);
                if (c.name == "SYNC")
                    text (g, "SYNC", r.getRight() + 13, r.getCentreY(), 7.5f, 700, hot ? col::amberHi : col::dim, Justification::centredLeft, 0.12f);
                else
                    label (g, c.name, c.c.x, r.getBottom() + 12, hot ? col::amberHi : col::silk, 8.5f);
                break;
            }
            case Kind::Key:
            {
                // PUNISH : une grosse touche qui s'allume en rouge (+20 dB dans les circuits)
                const auto r = c.hit;
                const bool on = v > 0.5f;
                g.setColour (Colour (0x80000000));
                g.fillRoundedRectangle (r.translated (0, 3), 7);
                if (on)
                {
                    g.setColour (col::red.withAlpha (0.25f));
                    g.fillRoundedRectangle (r.expanded (6), 11);
                    g.setGradientFill (ColourGradient (Colour (0xffff5a40), r.getX(), r.getY(), Colour (0xffb8200f), r.getX(), r.getBottom(), false));
                }
                else
                    g.setGradientFill (ColourGradient (Colour (hot ? 0xff3a3632 : 0xff2e2b28), r.getX(), r.getY(), Colour (0xff151412), r.getX(), r.getBottom(), false));
                g.fillRoundedRectangle (r, 7);
                g.setColour (on ? Colour (0x55ffffff) : Colour (0x22ffffff));
                g.fillRoundedRectangle (r.getX() + 10, r.getY() + 6, r.getWidth() - 20, 2.5f, 1.2f);
                g.setColour (on ? Colour (0x40000000) : Colour (0x18ffffff));
                g.drawRoundedRectangle (r.reduced (0.5f), 7, 1.0f);
                text (g, "PUNISH", r.getCentreX(), r.getCentreY() + 2, 10.5f, 700, on ? Colour (0xff2a0a05) : col::silk, Justification::horizontallyCentred, 0.14f);
                label (g, "+20 DB", r.getCentreX(), r.getBottom() + 18, on ? col::red : col::dim, 8.0f);
                break;
            }
            case Kind::BoolPill:
                pillKey (g, c.hit, c.name, v > 0.5f, c.name == "MUTE" ? col::red : col::amber, 8.0f, hot);
                break;
            case Kind::ChoiceValue:
            {
                const bool on = roundToInt (v) == c.value;
                if (c.hit.getY() < 50) pillKey (g, c.hit, c.name, on, col::amber, 8.0f, hot);
                else lcdPill (g, c.hit, c.name, on, 8.0f, hot);
                break;
            }
            case Kind::Choice:
            {
                const auto* ch = dynamic_cast<AudioParameterChoice*> (p);
                const String s = ch != nullptr ? ch->getCurrentChoiceName() : String();
                const bool off = s == "OFF" || s == "---" || dimmed;
                g.setColour (hot ? Colour (0xff24211e) : Colour (0xff121110));
                g.fillRoundedRectangle (c.hit, 3);
                g.setColour (Colour (hot ? 0x40ffffff : 0x1effffff));
                g.drawRoundedRectangle (c.hit.reduced (0.5f), 3, 0.8f);
                text (g, s, c.hit.getX() + 6, c.hit.getCentreY(), 7.8f, 700, off ? col::faint : col::amberHi, Justification::centredLeft, 0.08f);
                Path tri;
                const float tx = c.hit.getRight() - 8, ty = c.hit.getCentreY();
                tri.addTriangle (tx - 3, ty - 1.5f, tx + 3, ty - 1.5f, tx, ty + 2);
                g.setColour (col::dim);
                g.fillPath (tri);
                break;
            }
            case Kind::Slider:
            {
                // une glissiere bipolaire (la quantite de modulation), grisee tant que la route est vide
                const auto r = c.hit;
                g.setColour (Colour (0xff0b0a09));
                g.fillRoundedRectangle (r, r.getHeight() / 2);
                g.setColour (Colour (0x1effffff));
                g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() / 2, 0.8f);
                const float cx = r.getCentreX(), x = r.getX() + 4 + (r.getWidth() - 8) * nv;
                g.setColour (dimmed ? Colour (0xff3a3632) : col::amber.withAlpha (0.85f));
                g.fillRect (Rectangle<float> (jmin (cx, x), r.getY() + 4, std::abs (x - cx), r.getHeight() - 8));
                g.setColour (Colour (0x40ffffff));
                g.fillRect (cx - 0.5f, r.getY() + 2, 1.0f, r.getHeight() - 4);
                g.setColour (dimmed ? col::dim : col::silk);
                g.fillRoundedRectangle (x - 2, r.getY() + 1.5f, 4, r.getHeight() - 3, 1.5f);
                if (hot) text (g, fmtSigned (v), x < cx ? r.getRight() - 6 : r.getX() + 6, r.getCentreY(), 7.5f, 700, col::amberHi,
                               x < cx ? Justification::right : Justification::centredLeft, 0.1f);
                break;
            }
        }
    }

    // ---------------------------------------------------------------------------------------------------------
    // Les gestes
    int hover = -1, dragging = -1, hoverZone = 0, hoverStyle = -1, hoverXo = -1, dragXo = -1;
    float dragStart = 0, dragStartY = 0;
    bool dragBandDrive = false;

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
    int styleLabelAt (Point<float> p) const
    {
        for (int i = 0; i < styleNames().size(); ++i)
        {
            const auto q = stylePos (i, 62.0f);
            const float a = degreesToRadians (-135.0f + 270.0f * (float) i / 11.0f);
            const float w = textWidth (styleNames()[i], 7.8f, 700, 0.1f);
            float x0 = q.x - w / 2;
            if (std::sin (a) > 0.3f) x0 = q.x - 6;
            else if (std::sin (a) < -0.3f) x0 = q.x + 6 - w;
            if (Rectangle<float> (x0 - 3, q.y - 7, w + 6, 14).contains (p)) return i;
        }
        return -1;
    }
    int xoAt (Point<float> p) const
    {
        const int n = 1 + (int) value ("bands");
        for (int k = 0; k < n - 1; ++k)
            if (std::abs (p.x - xOf (xoFreq (k))) < 6 && p.y > kSpec.getY() - 4 && p.y < kSpec.getBottom()) return k;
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

    void selectBand (int b)
    {
        proc.uiBand = jlimit (0, kBands - 1, b);
        resolve();
        repaint();
    }

    void mouseMove (const MouseEvent& e) override
    {
        const auto p = e.position;
        const int h = hitTest (p);
        int z = 0;
        if (Rectangle<float> (476, 17, 30, 24).contains (p)) z = 1;
        else if (Rectangle<float> (746, 17, 30, 24).contains (p)) z = 2;
        else if (Rectangle<float> (506, 17, 240, 24).contains (p)) z = 3;
        const int hs = kBand.contains (p) ? styleLabelAt (p) : -1;
        const int hx = kScreen.contains (p) ? xoAt (p) : -1;
        if (h != hover || z != hoverZone || hs != hoverStyle || hx != hoverXo)
        {
            for (int k : { hover, h })
                if (k >= 0) repaint (ctls[(size_t) k].hit.expanded (14, 24).toNearestInt());
            if (z != hoverZone) repaint (476, 14, 302, 30);
            if (hs != hoverStyle) repaint (kBand.toNearestInt());
            if (hx != hoverXo) repaint (kScreen.toNearestInt());
            hover = h;
            hoverZone = z;
            hoverStyle = hs;
            hoverXo = hx;
        }
        setMouseCursor (h >= 0 || z > 0 || hs >= 0 || hx >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    }
    void mouseExit (const MouseEvent&) override
    {
        hover = -1;
        hoverZone = 0;
        hoverStyle = -1;
        hoverXo = -1;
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

    void mouseDown (const MouseEvent& e) override
    {
        const auto p = e.position;
        if (hoverZone == 1) { stepPreset (-1); return; }
        if (hoverZone == 2) { stepPreset (1); return; }
        if (hoverZone == 3) { showPresetMenu(); return; }
        // les lampes : un clic choisit la bande
        for (int t = 0; t < 3; ++t)
            if (Rectangle<float> (kTubeX[t] - 50, kTubeTop, 100, 200).contains (p) && bandForTube (t) >= 0) { selectBand (bandForTube (t)); return; }
        // l'ecran : separation (tirer), sinon choisir la bande et tirer pour son DRIVE
        if (kSpec.expanded (0, 6).contains (p))
        {
            dragXo = xoAt (p);
            if (dragXo >= 0) { begin (dragXo == 0 ? "xo1" : "xo2"); return; }
            if (bandAtX (p.x) != proc.uiBand.load()) selectBand (bandAtX (p.x));
            dragBandDrive = true;
            dragStart = norm (bandId ("drive"));
            dragStartY = p.y;
            begin (bandId ("drive"));
            return;
        }
        // les etiquettes du selecteur de style
        if (kBand.contains (p))
            if (const int s = styleLabelAt (p); s >= 0) { begin (bandId ("style")); setParam (bandId ("style"), (float) s); end (bandId ("style")); return; }
        const int h = hitTest (p);
        if (h < 0)
            return;
        auto& c = ctls[(size_t) h];
        const String pid = c.pid();
        auto* prm = c.prm;
        if (prm == nullptr)
            return;
        // Cmd + clic : valeur par defaut
        if (e.mods.isCommandDown() && (c.kind == Kind::Big || c.kind == Kind::Small || c.kind == Kind::Slider))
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
                if (pid == "bands" && proc.uiBand.load() > c.value) selectBand (c.value);
                break;
            case Kind::Choice:
            {
                auto* ch = dynamic_cast<AudioParameterChoice*> (prm);
                if (ch == nullptr) break;
                PopupMenu m;
                m.setLookAndFeel (&look);
                for (int k = 0; k < ch->choices.size(); ++k)
                    m.addItem (k + 1, ch->choices[k], true, k == ch->getIndex());
                m.showMenuAsync (menuAt (c.hit), [this, pid] (int r) {
                    if (r > 0) { begin (pid); setParam (pid, (float) (r - 1)); end (pid); }
                });
                break;
            }
            case Kind::Slider:
                dragging = h;
                begin (pid);
                setNorm (pid, (p.x - c.hit.getX() - 4) / (c.hit.getWidth() - 8));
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
        if (dragXo >= 0)
        {
            setParam (dragXo == 0 ? "xo1" : "xo2", jlimit (20.0f, 20000.0f, fOf (p.x)));
            return;
        }
        if (dragBandDrive)
        {
            setNorm (bandId ("drive"), dragStart + (dragStartY - p.y) / 160.0f * fine);
            return;
        }
        if (dragging < 0)
            return;
        auto& c = ctls[(size_t) dragging];
        const String pid = c.pid();
        if (c.kind == Kind::Slider)
        {
            setNorm (pid, (p.x - c.hit.getX() - 4) / (c.hit.getWidth() - 8));
            return;
        }
        if (c.kind == Kind::Selector)
        {
            const int n = styleNames().size();
            const float d = (dragStartY - p.y) / 18.0f;
            setParam (pid, (float) jlimit (0, n - 1, roundToInt (dragStart * (float) (n - 1) + d)));
            return;
        }
        const float range = c.kind == Kind::Big ? 220.0f : 180.0f;
        setNorm (pid, dragStart + (dragStartY - p.y) / range * fine);
    }

    void mouseUp (const MouseEvent&) override
    {
        if (dragXo >= 0) end (dragXo == 0 ? "xo1" : "xo2");
        if (dragBandDrive) end (bandId ("drive"));
        if (dragging >= 0)
        {
            end (ctls[(size_t) dragging].pid());
            repaint (ctls[(size_t) dragging].hit.expanded (14, 24).toNearestInt());
        }
        dragXo = -1;
        dragBandDrive = false;
        dragging = -1;
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        const int h = hitTest (e.position);
        if (h < 0) return;
        auto& c = ctls[(size_t) h];
        if (c.kind == Kind::Big || c.kind == Kind::Small || c.kind == Kind::Slider)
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
            setParam (c.pid(), jlimit (0.0f, 11.0f, prm->convertFrom0to1 (prm->getValue()) + (d > 0 ? 1.0f : -1.0f)));
            return;
        }
        if (c.kind == Kind::Big || c.kind == Kind::Small || c.kind == Kind::Slider)
            setNorm (c.pid(), prm->getValue() + d * (e.mods.isShiftDown() ? 0.02f : 0.08f));
    }

    // ---------------------------------------------------------------------------------------------------------
    // Le tic de la face (60 Hz). Seul ce qui a bouge est redessine : face au repos, plus rien a dessiner.
    static constexpr int kOrder = 12, kN = 1 << kOrder;
    juce::dsp::FFT fft { kOrder };
    std::array<float, 2 * kN> fftBuf {};
    std::array<float, kN> ringOut {}, ringIn {};
    int ringPos = 0, ringPosIn = 0, tickCount = 0;
    String lastCpuText;
    std::array<float, 3> modDrawn { -9, -9, -9 };
    std::array<float, TNumTargets> modLast {};
    float grDrawn = 0;

    void tick (float dt = 1.0f / 60.0f)
    {
        auto& m = proc.engine.meters;
        ++tickCount;
        // les VU : un ressort amorti (~300 ms, un rien de depassement), butees qui rebondissent
        const float drv = m.driveRms.load(), out = m.outRms.load();
        const float tgt[2] = { vuPos (20.0f * std::log10 (jmax (1.0e-6f, drv / 0.5f))), vuPos (20.0f * std::log10 (jmax (1.0e-6f, out / 0.125893f))) };
        for (int k = 0; k < 2; ++k)
        {
            const float w = MathConstants<float>::twoPi * 2.1f, z = 0.78f;
            const int steps = 4;
            const float h = dt / (float) steps;
            for (int s = 0; s < steps; ++s)
            {
                const float acc = w * w * (tgt[k] - vuNeedle[k]) - 2.0f * z * w * vuVel[k];
                vuVel[k] += acc * h;
                vuNeedle[k] += vuVel[k] * h;
                if (vuNeedle[k] < -0.015f) { vuNeedle[k] = -0.015f; vuVel[k] = -vuVel[k] * 0.25f; }
                if (vuNeedle[k] > 1.06f) { vuNeedle[k] = 1.06f; vuVel[k] = -vuVel[k] * 0.3f; }
            }
            if (std::abs (vuNeedle[k] - vuDrawn[k]) > 0.0008f || vuLamp (k) != lampDrawn[k])
                repaint (kVu[k].toNearestInt());
        }
        // les lampes (30 Hz) : la chaleur monte vite, redescend lentement (inertie thermique) ; un filament chaud
        // vacille un peu
        if ((tickCount & 1) == 0)
        {
            bool tubes = false;
            for (int t = 0; t < 3; ++t)
            {
                const int b = bandForTube (t);
                const float lvl = b >= 0 ? m.bandHeat[(size_t) b].load() : 0.0f;
                const float target = lvl > 1.0e-5f ? jlimit (0.0f, 1.25f, (20.0f * std::log10 (lvl) + 24.0f) / 30.0f) : 0.0f;
                heat[t] += (target > heat[t] ? 0.35f : 0.08f) * (target - heat[t]);
                if (heat[t] < 0.002f) heat[t] = 0;
                flick[t] = heat[t] > 0.05f ? flick[t] * 0.5f + 0.5f * (rnd.nextFloat() * 2 - 1) * jmin (1.0f, heat[t]) : 0.0f;
                tubes |= std::abs (tubeGlow (t) - tubeDrawn[t]) > 0.003f;
            }
            if (tubes) repaint (kTubes.toNearestInt());
        }
        // les sources de modulation (30 Hz)
        if ((tickCount & 1) == 1)
        {
            envHist[(size_t) envPos] = m.src[2].load();
            envPos = (envPos + 1) % (int) std::size (envHist);
            for (int l = 0; l < 3; ++l)
            {
                const float v = m.src[(size_t) l].load();
                if (std::abs (v - modDrawn[(size_t) l]) > 0.002f || l == 2)
                {
                    modDrawn[(size_t) l] = v;
                    repaint (modScreen (l).toNearestInt());
                }
            }
        }
        // le spectre (30 Hz)
        pull (proc.engine.fifo, proc.engine.fifoData.data(), ringOut, ringPos);
        pull (proc.engine.fifoIn, proc.engine.fifoInData.data(), ringIn, ringPosIn);
        if ((tickCount & 1) == 0)
        {
            const bool a = computeSpectrum (ringOut, ringPos, specOut);
            const bool b = computeSpectrum (ringIn, ringPosIn, specIn);
            if (a || b) repaint (kSpec.expanded (4).toNearestInt());
        }
        // la charge, quatre fois par seconde
        if (tickCount % 15 == 0)
        {
            const String s = String (m.cpu.load() * 100.0f, 1);
            if (s != lastCpuText) { lastCpuText = s; repaint (Rectangle<int> (1100, 14, 130, 16)); }
        }
        // les reglages qui ont change (automation, preset, souris)
        bool any = false;
        for (auto& c : ctls)
            if (c.prm != nullptr && std::abs (c.prm->getValue() - c.last) > 1.0e-5f)
            {
                repaint (c.hit.expanded (14, 24).toNearestInt());
                any = true;
            }
        if (any)
        {
            repaint (kBand.withHeight (40).toNearestInt()); // le style (nom, rappel)
            repaint (Rectangle<int> (680, 360, 200, 160)); // les etiquettes du selecteur
            repaint (kScreen.toNearestInt());
            repaint (kTubes.toNearestInt());
            repaint (kVu[0].toNearestInt());
            for (int l = 0; l < 3; ++l) repaint (modScreen (l).toNearestInt());
            repaint (Rectangle<int> (830, 716, 26, 86));
            repaint (Rectangle<int> (826, 640, 262, 72)); // RATE / DIV suivent SYNC
        }
        if (proc.presetName != drawnPreset) repaint (476, 14, 302, 30);
        // les anneaux de modulation
        bool modChanged = false;
        for (int t = 0; t < TNumTargets; ++t)
        {
            const float v = m.mod[(size_t) t].load();
            modChanged |= std::abs (v - modLast[(size_t) t]) > 0.001f;
            modLast[(size_t) t] = v;
        }
        if (modChanged)
            for (auto& c : ctls)
                if (c.target >= 0) repaint (c.hit.expanded (8).toNearestInt());
        // la reduction de la dynamique
        const float gr = m.bandGr[(size_t) proc.uiBand.load()].load();
        if (std::abs (gr - grDrawn) > 0.2f) { grDrawn = gr; repaint (1030, 426, 44, 10); }
    }
    Random rnd;

    void pull (AbstractFifo& f, const float* data, std::array<float, kN>& ring, int& pos)
    {
        int s1, n1, s2, n2;
        f.prepareToRead (f.getNumReady(), s1, n1, s2, n2);
        for (int i = 0; i < n1; ++i) { ring[(size_t) pos] = data[s1 + i]; pos = (pos + 1) & (kN - 1); }
        for (int i = 0; i < n2; ++i) { ring[(size_t) pos] = data[s2 + i]; pos = (pos + 1) & (kN - 1); }
        f.finishedRead (n1 + n2);
    }
    // FFT de 4096 points (Hann), lue en echelle log : sous un bin, interpolation entre bins voisins (le grave ne fait
    // plus d'escaliers), au-dessus le max des bins ; lissage leger, montee rapide, retombee douce. Rend vrai si la
    // courbe a bouge.
    bool computeSpectrum (const std::array<float, kN>& ring, int pos, float* spec)
    {
        for (int i = 0; i < kN; ++i)
        {
            const float w = 0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) (kN - 1));
            fftBuf[(size_t) i] = ring[(size_t) ((pos + i) & (kN - 1))] * w;
        }
        std::fill (fftBuf.begin() + kN, fftBuf.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform (fftBuf.data(), true);
        const double fs = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
        float raw[kPts];
        for (int i = 0; i < kPts; ++i)
        {
            const float f0 = 20.0f * std::pow (1000.0f, (float) i / (float) kPts), f1 = 20.0f * std::pow (1000.0f, (float) (i + 1) / (float) kPts);
            const float k0 = (float) (f0 / fs * kN), k1 = (float) (f1 / fs * kN);
            float mag;
            if (k1 - k0 < 1.0f)
            {
                const float k = 0.5f * (k0 + k1);
                const int a = jlimit (0, kN / 2 - 1, (int) k);
                const float fr = k - (float) a;
                mag = fftBuf[(size_t) a] + fr * (fftBuf[(size_t) a + 1] - fftBuf[(size_t) a]);
            }
            else
            {
                mag = 0;
                for (int b = jlimit (0, kN / 2, (int) k0); b <= jlimit (0, kN / 2, (int) k1); ++b)
                    mag = jmax (mag, fftBuf[(size_t) b]);
            }
            // pente de +4,5 dB/oct (le bruit rose a plat)
            raw[i] = 20.0f * std::log10 (jmax (1.0e-7f, mag * 4.0f / (float) kN)) + 4.5f * std::log2 (jmax (20.0f, f0) / 1000.0f);
        }
        bool moved = false;
        for (int i = 0; i < kPts; ++i)
        {
            const float sm = 0.25f * raw[jmax (0, i - 1)] + 0.5f * raw[i] + 0.25f * raw[jmin (kPts - 1, i + 1)];
            const float old = spec[i];
            spec[i] = sm > old ? old + 0.65f * (sm - old) : old - jmin (1.6f, old - sm);
            spec[i] = jmax (-100.0f, spec[i]);
            moved |= std::abs (spec[i] - old) > 0.05f && spec[i] > -82.0f;
        }
        return moved;
    }

    Image background;
    float bgScale = 0;
    std::unique_ptr<Drawable> wordmark;
    MMDistoProcessor& proc;
};

// =================================================================================================================
MMDistoEditor::MMDistoEditor (MMDistoProcessor& p) : AudioProcessorEditor (p), proc (p)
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

MMDistoEditor::~MMDistoEditor()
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

void MMDistoEditor::paint (Graphics& g) { g.fillAll (Colour (0xff070707)); }

void MMDistoEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    face->setTransform (AffineTransform::scale (s));
    face->setBounds (0, 0, kW, kH);
    proc.editorWidth = getWidth();
}

void MMDistoEditor::timerCallback() { face->tick(); }

// Le banc : faire tourner la face sans fenetre et regler l'echelle de capture
void faceTick (MMDistoEditor& e, int n)
{
    for (int i = 0; i < n; ++i)
        e.getFace().tick();
}
void faceSetCaptureScale (MMDistoEditor& e, float s) { e.getFace().forcedScale = s; }
void faceHover (MMDistoEditor& e, float x, float y)
{
    auto& f = e.getFace();
    f.hover = f.hitTest ({ x, y });
}
} // namespace mmdisto
