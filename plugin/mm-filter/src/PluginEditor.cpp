#include "PluginEditor.h"

#include <juce_dsp/juce_dsp.h>

#include "Art.h"
#include "FontData.h"
#include "Presets.h"

namespace mmfilter
{
using namespace juce;

namespace
{
// ---------------------------------------------------------------------------------------------------------------
// Les cotes (les memes que assets/render.py). L'ecran du filtre sur toute la largeur, deux rangees de sections ; chaque
// knob avec son nom et sa valeur toujours lisibles.
const Rectangle<float> kMap { 52, 64, 1096, 240 };
const Rectangle<float> kGraph { 68, 104, 1064, 190 };
const Rectangle<float> kFilter { 52, 328, 404, 220 };
const Rectangle<float> kLfo { 468, 328, 432, 220 };
const Rectangle<float> kEnv { 912, 328, 236, 220 };
const Rectangle<float> kStereo { 52, 560, 404, 148 };
const Rectangle<float> kSc { 468, 560, 432, 148 };
const Rectangle<float> kOut { 912, 560, 236, 148 };
const Rectangle<float> kSections[] = { kFilter, kLfo, kEnv, kStereo, kSc, kOut };
const Rectangle<float> kScope { 484, 360, 176, 80 };
const Rectangle<float> kEnvMeter { 928, 520, 208, 10 };
const Rectangle<float> kPreset { 476, 17, 300, 24 };
const Rectangle<float> kHeaderLive { 796, 12, 360, 34 };

namespace col
{
const Colour silk (0xffd9d3c7), dim (0xff8e887e), faint (0xff4a4640), ink (0xff0b0a09);
const Colour amber (0xffff7a1a), amberHi (0xffffb25a), red (0xffe2412a), screen (0xff030303);
} // namespace col

// ---------------------------------------------------------------------------------------------------------------
// Polices (SF Pro Display, celles du site) : gardees tant qu'une fenetre est ouverte (un Typeface statique detruit apres
// le registre de JUCE plante l'hote a la sortie)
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
// Les textes de la face un peu plus gros (Mika, 7 dec : "ecriture un peu trop petite ! augmente de 1px voire 2 par
// endroits") : +2 pour les petits textes, +1 au-dessus de 10 ; le titre MM-FILTER ne bouge pas
inline float bump (float size) { return size >= 16.0f ? size : size < 10.0f ? size + 2.0f : size + 1.0f; }
Font font (float size, int weight = 700, float tracking = 0.0f)
{
    return Font (FontOptions (typeface (weight)).withHeight (bump (size))).withExtraKerningFactor (tracking);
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
// Les knobs Moog de MM-ARP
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
// Une case d'ecran (texte ambre sur noir)
void lcdPill (Graphics& g, Rectangle<float> r, const String& s, bool on, float size = 8.5f, bool hover = false)
{
    g.setColour (on ? col::amber.withAlpha (0.18f) : (hover ? Colour (0x16ffffff) : Colour (0x0affffff)));
    g.fillRoundedRectangle (r, 3);
    g.setColour (on ? col::amber : Colour (0x30ffffff));
    g.drawRoundedRectangle (r.reduced (0.5f), 3, on ? 1.2f : 0.8f);
    text (g, s, r.getCentreX(), r.getCentreY(), size, 700, on ? col::amberHi : (hover ? col::silk : col::dim), Justification::horizontallyCentred, 0.1f);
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

// Les axes de l'ecran : 20 Hz a 20 kHz (log), +24 a -48 dB
constexpr float kDbTop = 24.0f, kDbBot = -48.0f;
inline float xOfF (float f) { return kGraph.getX() + 8 + (kGraph.getWidth() - 16) * std::log (jlimit (20.0f, 20000.0f, f) / 20.0f) / std::log (1000.0f); }
inline float fOfX (float x) { return 20.0f * std::pow (1000.0f, jlimit (0.0f, 1.0f, (x - kGraph.getX() - 8) / (kGraph.getWidth() - 16))); }
inline float yOfDb (float db) { return kGraph.getY() + 6 + (kGraph.getHeight() - 22) * jlimit (0.0f, 1.0f, (kDbTop - db) / (kDbTop - kDbBot)); }

String fmtSemis (float freq)
{
    const float st = 12.0f * std::log2 (Engine::shiftOf (freq));
    return (st > 0.05f ? "+" : "") + String (st, 1) + " ST";
}
const char* kVowels[] = { "A", "E", "I", "O", "U" };
String vowelAt (float m01)
{
    const int i = jlimit (0, 4, roundToInt (m01 * 4.0f));
    return kVowels[i];
}
} // namespace


// =================================================================================================================
class Face : public Component
{
public:
    explicit Face (MMFilterProcessor& p) : proc (p), fft (12), window (4096, dsp::WindowingFunction<float>::hann)
    {
        setOpaque (true);
        setLookAndFeel (&look);
        spec.fill (-120.0f);
        buildControls();
        resolve();
        loadLogo();
    }
    ~Face() override { setLookAndFeel (nullptr); }

    // ---------------------------------------------------------------------------------------------------------
    // Les commandes
    enum class Kind { Knob, BoolPill, ChoiceValue, TypePill, MenuBox };
    struct Ctl
    {
        Kind kind;
        std::function<String()> pid;
        Point<float> c;
        float r = 0;
        Rectangle<float> hit;
        std::function<String()> name;
        int value = 0; // ChoiceValue : la valeur posee au clic
        std::function<String (float)> fmt;
        bool centre = false;
        RangedAudioParameter* prm = nullptr;
        float last = -1.0f;
        std::function<bool()> dim; // grisee quand elle ne sert pas
        Rectangle<float> area;     // ce qui est redessine quand elle change (sa section)
    };
    std::vector<Ctl> ctls;
    MenuLook look;

    int type() const { return jlimit (0, kNumTypes - 1, (int) value ("type")); }
    int lfoMode() const { return (int) value ("lfomode"); }
    int wave() const { return (int) value ("lfowave"); }
    int quant() const { return (int) value ("lfoquant"); }
    bool spin() const { return (int) value ("lfostereo") == 1; }

    static Rectangle<float> sectionOf (Point<float> p)
    {
        if (kMap.contains (p)) return kMap;
        for (auto& s : kSections)
            if (s.contains (p)) return s;
        return {};
    }
    static std::function<String()> fixed (const char* s) { return [p = String (s)] { return p; }; }
    void addKnob (std::function<String()> pid, float cx, float cy, float r, std::function<String()> name, std::function<String (float)> fmt,
                  bool centre = false, std::function<bool()> dim = {})
    {
        Ctl c { Kind::Knob, std::move (pid), { cx, cy }, r, Rectangle<float> (cx - r - 6, cy - r - 6, 2 * r + 12, 2 * r + 12), std::move (name), 0, std::move (fmt), centre };
        c.dim = std::move (dim);
        c.area = sectionOf (c.c);
        ctls.push_back (std::move (c));
    }
    void addKnob (const char* pid, float cx, float cy, float r, const char* name, std::function<String (float)> fmt, bool centre = false,
                  std::function<bool()> dim = {})
    {
        addKnob (fixed (pid), cx, cy, r, fixed (name), std::move (fmt), centre, std::move (dim));
    }
    void addPill (Kind k, const String& pid, Rectangle<float> r, const String& name, int v = 0, std::function<bool()> dim = {})
    {
        Ctl c { k, [p = pid] { return p; }, r.getCentre(), 0, r, [n = name] { return n; }, v };
        c.dim = std::move (dim);
        c.area = sectionOf (c.c);
        ctls.push_back (std::move (c));
    }

    void buildControls()
    {
        auto pct = [] (float v) { return fmtPct (v); };
        auto sgn = [] (float v) { return fmtSigned (v); };
        auto div = [] (float v) { return divNames()[jlimit (0, divNames().size() - 1, roundToInt (v))]; };

        // --- les types, dans l'ecran ---
        for (int i = 0; i < kNumTypes; ++i)
            addPill (Kind::TypePill, "type", { 71.0f + 106.4f * (float) i, 74, 100, 22 }, typeNames()[i], i);

        // --- le filtre ---
        addKnob ([this] { return type() == DJ ? String ("dj") : String ("freq"); }, 128, 430, 46,
                 [this] { return type() == DJ ? String ("DJ") : type() == Vowel ? String ("SHIFT") : String ("FREQ"); },
                 [this] (float v) { return type() == DJ ? fmtSigned (v) : type() == Vowel ? fmtSemis (v) : fmtFreq (v); }, false);
        addKnob ("res", 236, 392, 26, "RES", pct, false, [this] { return ! usesRes (type()); });
        addKnob (fixed ("morph"), 318, 392, 26, [this] { return type() == Vowel ? String ("VOWEL") : String ("MORPH"); },
                 [this] (float v) { return type() == Vowel ? vowelAt (v * 0.01f) + "  " + fmtPct (v) : fmtPct (v); }, false,
                 [this] { return ! usesMorph (type()); });
        addKnob ("drive", 400, 392, 26, "DRIVE", [] (float v) { return v < 0.05f ? String ("OFF") : String (v, 1) + " dB"; });
        for (int i = 0; i < 4; ++i)
            addPill (Kind::ChoiceValue, "circuit", { 198 + 63.3f * (float) i, 474, 60, 20 }, circuitNames()[i], i, [this] { return ! usesCircuit (type()); });
        for (int i = 0; i < 4; ++i)
            addPill (Kind::ChoiceValue, "slope", { 250 + 50.7f * (float) i, 512, 47, 20 }, slopeNames()[i], i,
                     [this, i] { const int t = type(); return ! usesSlope (t) || (i == 0 && (t == BandPass || t == Notch || t == NotchLP)); });

        // --- le LFO ---
        static const char* waveShort[] = { "SINE", "TRI", "SAW", "SQR", "UP", "DOWN", "WNDR", "S&H" };
        for (int i = 0; i < 8; ++i)
            addPill (Kind::ChoiceValue, "lfowave", { 484 + 44.67f * (float) (i % 4), 448.0f + 22.0f * (float) (i / 4), 42, 19 }, waveShort[i], i);
        for (int i = 0; i < 4; ++i)
            addPill (Kind::ChoiceValue, "lfomode", { 484 + 44.67f * (float) i, 503, 42, 19 }, lfoModeNames()[i], i);
        addKnob ("lfoamt", 724, 400, 30, "AMOUNT", sgn, true);
        addKnob ([this] { static const char* p[] = { "lforate", "lfotime", "lfosync", "lfo16" }; return String (p[jlimit (0, 3, lfoMode())]); }, 840, 400, 30,
                 [this] { static const char* n[] = { "RATE", "TIME", "SYNC", "16TH" }; return String (n[jlimit (0, 3, lfoMode())]); },
                 [this] (float v) {
                     switch (lfoMode())
                     {
                         case ModeTime: return fmtMs (v * 1000.0f);
                         case ModeSync: return divNames()[jlimit (0, divNames().size() - 1, roundToInt (v))];
                         case Mode16th: return String (roundToInt (v)) + " / 16";
                         default: return String (v, v < 10 ? 2 : 1) + " Hz";
                     }
                 });
        addKnob (fixed ("lfomorph"), 724, 496, 18, [this] { return wave() == SampleHold ? String ("SMOOTH") : String ("MORPH"); }, pct);
        addKnob ("lfooffset", 840, 496, 18, "OFFSET", [] (float v) { return String (roundToInt (v)) + " DEG"; }, false,
                 [this] { return lfoMode() != ModeSync && lfoMode() != Mode16th; });

        // --- l'enveloppe ---
        addKnob ("envamt", 972, 402, 32, "AMOUNT", sgn, true);
        addKnob ("envatk", 1048, 386, 20, "ATTACK", [] (float v) { return fmtMs (v); });
        addKnob ("envrel", 1112, 386, 20, "RELEASE", [] (float v) { return fmtMs (v); });
        addPill (Kind::BoolPill, "envhold", { 928, 484, 70, 20 }, "HOLD");
        addPill (Kind::BoolPill, "envsh", { 1004, 484, 62, 20 }, "S&H");
        addPill (Kind::MenuBox, "envshdiv", { 1072, 484, 64, 20 }, "", 0, [this] { return value ("envsh") < 0.5f; });

        // --- la stereo et la quantification du LFO ---
        addPill (Kind::ChoiceValue, "lfostereo", { 68, 590, 68, 20 }, "PHASE", 0);
        addPill (Kind::ChoiceValue, "lfostereo", { 140, 590, 68, 20 }, "SPIN", 1, [this] { return wave() == Wander || wave() == SampleHold; });
        addKnob ([this] { return spin() ? String ("lfospin") : String ("lfophase"); }, 138, 652, 20, [this] { return spin() ? String ("SPIN") : String ("PHASE"); },
                 [this] (float v) { return spin() ? fmtPct (v) : String (roundToInt (v)) + " DEG"; }, false,
                 [this] { return spin() && (wave() == Wander || wave() == SampleHold); });
        for (int i = 0; i < 3; ++i)
            addPill (Kind::ChoiceValue, "lfoquant", { 248 + 67.3f * (float) i, 590, 64, 20 }, quantNames()[i], i);
        addKnob ([this] { return quant() == 2 ? String ("lfoshdiv") : String ("lfosteps"); }, 348, 652, 20,
                 [this] { return quant() == 2 ? String ("S&H RATE") : String ("STEPS"); },
                 [this, div] (float v) { return quant() == 2 ? div (v) : String (roundToInt (v)); }, false, [this] { return quant() == 0; });

        // --- le sidechain ---
        addPill (Kind::BoolPill, "scext", { 484, 590, 76, 20 }, "EXT");
        addPill (Kind::BoolPill, "sclisten", { 566, 590, 86, 20 }, "LISTEN");
        addKnob ("scmix", 520, 656, 20, "MIX", pct, false, [this] { return value ("scext") < 0.5f; });
        addKnob ("scgain", 612, 656, 20, "GAIN", [] (float v) { return fmtDb (v); }, true);
        addPill (Kind::BoolPill, "scfilt", { 676, 572, 84, 19 }, "FILTER");
        for (int i = 0; i < 6; ++i)
            addPill (Kind::ChoiceValue, "sctype", { 676 + 36.0f * (float) i, 597, 33, 18 }, scTypeShort()[i], i, [this] { return value ("scfilt") < 0.5f; });
        addKnob ("scfreq", 712, 660, 18, "FREQ", [] (float v) { return fmtFreq (v); }, false, [this] { return value ("scfilt") < 0.5f; });
        addKnob ("scq", 782, 660, 18, "Q", [] (float v) { return String (v, 2); }, false, [this] { return value ("scfilt") < 0.5f; });
        addKnob ("scfgain", 852, 660, 18, "GAIN", [] (float v) { return fmtDb (v); }, true,
                 [this] { return value ("scfilt") < 0.5f || (int) value ("sctype") > 2; });

        // --- la sortie ---
        addPill (Kind::BoolPill, "clip", { 928, 590, 72, 20 }, "CLIP");
        addKnob ("out", 962, 656, 20, "OUTPUT", [] (float v) { return fmtDb (v); }, true);
        addKnob ("mix", 1080, 640, 30, "DRY/WET", pct);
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
        text (g, s, r.getX() + 16, r.getY() + 20, 11, 700, col::amberHi, Justification::centredLeft, 0.16f);
    }
    static void caption (Graphics& g, const String& s, float x, float y) { text (g, s, x, y, 7.5f, 700, col::dim, Justification::centredLeft, 0.18f); }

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
            g.drawImage (m, Rectangle<float> (62, 23, w, h), RectanglePlacement::stretchToFit, true);
        }
        text (g, "MM-FILTER", 318, 30, 19, 600, col::silk, Justification::centredLeft, 0.14f);
        text (g, "FIRMWARE V.1.0 / 2026", 1146, 37, 7.0f, 700, col::faint, Justification::right, 0.18f);

        sectionTitle (g, kFilter, "FILTER");
        sectionTitle (g, kLfo, "LFO");
        sectionTitle (g, kEnv, "ENVELOPE");
        sectionTitle (g, kStereo, "LFO STEREO / QUANTIZE");
        sectionTitle (g, kSc, "SIDECHAIN");
        sectionTitle (g, kOut, "OUTPUT");
        caption (g, "CIRCUIT", 200, 465);
        caption (g, "SLOPE", 200, 522);
        caption (g, "QUANTIZE", 248, 580);
        caption (g, "ENV", 928, 512);

        // graduations autour des knobs
        for (auto& c : ctls)
            if (c.kind == Kind::Knob)
                knobScale (g, c.c.x, c.c.y, c.r, c.centre, c.r >= 30 ? 10 : 8);

        // l'aide sous l'ecran
        float x = 62;
        auto part = [&] (const String& s, Colour c) {
            text (g, s, x, 316, 8.0f, 700, c, Justification::centredLeft, 0.14f);
            x += textWidth (s, 8.0f, 700, 0.14f) + 4;
        };
        part ("DRAG THE DOT:", col::dim);
        part ("FREQ (SIDEWAYS), RES (UP / DOWN)", col::silk);
        part ("   WHEEL ON THE SCREEN:", col::dim);
        part ("RES", col::silk);
        part ("   DOUBLE-CLICK A KNOB:", col::dim);
        part ("RESET", col::silk);
        part ("   SHIFT + DRAG:", col::dim);
        part ("FINE", col::silk);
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
        if (clip.intersects (kGraph)) paintGraph (g);
        if (clip.intersects (kScope)) paintScope (g);
        if (clip.intersects (kEnvMeter.expanded (4))) paintEnvMeter (g);
        if (clip.intersects (kSc)) paintScHint (g);
        if (clip.intersects (kOut)) paintClipLed (g);
        for (int i = 0; i < (int) ctls.size(); ++i)
            if (clip.intersects (ctls[(size_t) i].hit.expanded (14, 34))) paintCtl (g, i);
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
        text (g, "CPU " + String (cpu * 100.0f, 1) + " %", 1146, 23, 7.5f, 700, col::dim, Justification::right, 0.14f);
    }

    // --- l'ecran : la courbe, les courbes modulees, le spectre -------------------------------------------------
    Snapshot snap() const
    {
        Snapshot s;
        proc.fillSnapshot (s);
        return s;
    }
    static float curveDb (const Snapshot& s, float fc, float dj, float f)
    {
        const auto h = Engine::response (s, fc, dj, f);
        const float wet = s.mix * 0.01f, outG = Decibels::decibelsToGain (s.out);
        const auto t = (1.0f - wet) + wet * outG * h;
        return Decibels::gainToDecibels (std::abs (t), -120.0f);
    }
    Path curvePath (const Snapshot& s, float fc, float dj, bool closed) const
    {
        Path p;
        const int nPts = s.itype() == Comb ? 520 : 260;
        const float yb = kGraph.getBottom() - 16;
        for (int k = 0; k <= nPts; ++k)
        {
            const float x = kGraph.getX() + 8 + (kGraph.getWidth() - 16) * (float) k / (float) nPts;
            const float y = yOfDb (curveDb (s, fc, dj, fOfX (x)));
            if (k == 0)
            {
                if (closed) { p.startNewSubPath (x, yb); p.lineTo (x, y); }
                else p.startNewSubPath (x, y);
            }
            else
                p.lineTo (x, y);
        }
        if (closed)
        {
            p.lineTo (kGraph.getRight() - 8, yb);
            p.closeSubPath();
        }
        return p;
    }
    // la poignee : FREQ de cote ; RES (ou la voyelle) en hauteur
    Point<float> handlePos (const Snapshot& s) const
    {
        const int t = s.itype();
        if (t == DJ)
        {
            const float x = kGraph.getCentreX() + s.dj * 0.01f * (kGraph.getWidth() * 0.5f - 24);
            return { x, yOfDb (kDbTop - (kDbTop - kDbBot) * 0.25f) - s.res * 0.6f };
        }
        const float x = xOfF (s.freq);
        if (t == Vowel) return { x, kGraph.getBottom() - 26 - (kGraph.getHeight() - 52) * s.morph * 0.01f };
        if (t == Resample || t == Comb) return { x, yOfDb (6.0f) };
        float db = curveDb (s, s.freq, s.dj * 0.01f, s.freq);
        if (t == HighPass || t == Notch) db = curveDb (s, s.freq, 0, s.freq * 1.0f);
        return { x, jlimit (kGraph.getY() + 10, kGraph.getBottom() - 24, yOfDb (db)) };
    }

    void chipRow (Graphics& g, float x, float y, std::initializer_list<std::pair<String, String>> chips, Colour vc)
    {
        for (auto& [k, v] : chips)
        {
            if (v.isEmpty()) continue;
            if (k.isNotEmpty())
            {
                text (g, k, x, y, 8.0f, 700, col::faint.brighter (0.4f), Justification::centredLeft, 0.16f);
                x += textWidth (k, 8.0f, 700, 0.16f) + 6;
            }
            text (g, v, x, y, 10.0f, 700, vc, Justification::centredLeft, 0.1f);
            x += textWidth (v, 10.0f, 700, 0.1f) + 20;
        }
    }

    void paintGraph (Graphics& g)
    {
        const auto s = snap();
        const auto& m = proc.engine.meters;
        const int t = s.itype();
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (kGraph.toNearestInt());

        // la grille
        for (int d = 24; d >= -36; d -= 12)
        {
            const float y = yOfDb ((float) d);
            g.setColour (Colour (d == 0 ? 0x1cffffff : 0x0bffffff));
            g.fillRect (kGraph.getX() + 28, y, kGraph.getWidth() - 36, 1.0f);
            text (g, d == 0 ? String ("0") : (d > 0 ? "+" : "") + String (d), kGraph.getX() + 4, y, 7.0f, 700, col::faint.brighter (0.3f));
        }
        for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const float x = xOfF (f);
            g.setColour (Colour (0x0dffffff));
            g.fillRect (x, kGraph.getY(), 1.0f, kGraph.getHeight() - 16);
            text (g, f >= 1000 ? String (roundToInt (f / 1000)) + "K" : String (roundToInt (f)), x, kGraph.getBottom() - 7, 7.0f, 700, col::faint.brighter (0.3f),
                  Justification::horizontallyCentred);
        }

        // le spectre de la sortie
        {
            Path sp;
            const float yb = kGraph.getBottom() - 16;
            const double fsr = jmax (1000.0, m.sampleRate.load());
            constexpr int nP = 200;
            std::array<float, nP + 1> lv {};
            for (int k = 0; k <= nP; ++k)
            {
                // la puissance moyenne des bandes couvertes par ce point (1/30 d'octave au moins)
                const float fc = 20.0f * std::pow (1000.0f, (float) k / nP);
                const float b0f = (float) (fc * std::pow (2.0f, -1.0f / 30.0f) / fsr * 4096.0), b1f = (float) (fc * std::pow (2.0f, 1.0f / 30.0f) / fsr * 4096.0);
                const int b0 = jlimit (1, 2046, (int) b0f), b1 = jlimit (b0 + 1, 2047, (int) std::ceil (b1f));
                double pw = 0;
                for (int b = b0; b <= b1; ++b) pw += std::pow (10.0, spec[(size_t) b] / 10.0);
                lv[(size_t) k] = (float) (10.0 * std::log10 (jmax (1e-12, pw / (b1 - b0 + 1))));
            }
            bool st = false;
            for (int k = 0; k <= nP; ++k)
            {
                const float db = (lv[(size_t) jmax (0, k - 2)] + 2 * lv[(size_t) jmax (0, k - 1)] + 3 * lv[(size_t) k] + 2 * lv[(size_t) jmin (nP, k + 1)] + lv[(size_t) jmin (nP, k + 2)]) / 9.0f;
                const float x = kGraph.getX() + 8 + (kGraph.getWidth() - 16) * (float) k / nP;
                const float y = kGraph.getY() + 8 + (yb - kGraph.getY() - 8) * jlimit (0.0f, 1.0f, -(db + 6.0f) / 78.0f);
                if (! st) { sp.startNewSubPath (x, yb); st = true; }
                sp.lineTo (x, y);
            }
            sp.lineTo (kGraph.getRight() - 8, yb);
            sp.closeSubPath();
            g.setColour (Colours::white.withAlpha (0.07f));
            g.fillPath (sp);
            g.setColour (Colours::white.withAlpha (0.16f));
            g.strokePath (sp, PathStrokeType (0.8f));
        }

        // RESAMPLE : au-dessus de la frequence, le repli (aliasing)
        if (t == Resample)
        {
            const float x = xOfF (s.freq);
            for (float xx = x; xx < kGraph.getRight(); xx += 8)
            {
                g.setColour (col::red.withAlpha (0.12f));
                g.drawLine (xx, kGraph.getBottom() - 16, xx + 40, kGraph.getY(), 1.0f);
            }
            text (g, "ALIASING", jmin (x + 8, kGraph.getRight() - 70), kGraph.getY() + 26, 8.0f, 700, col::red.withAlpha (0.8f), Justification::centredLeft, 0.2f);
        }

        // la courbe reglee (remplie)
        const Path fill = curvePath (s, s.freq, s.dj * 0.01f, true);
        g.setGradientFill (ColourGradient (col::amber.withAlpha (0.26f), 0, kGraph.getY(), col::amber.withAlpha (0.03f), 0, kGraph.getBottom(), false));
        g.fillPath (fill);
        // les courbes modulees (L, R)
        const bool modOn = std::abs (s.lfoamt) > 0.5f || std::abs (s.envamt) > 0.5f;
        const float cl = m.cutL.load(), cr = m.cutR.load();
        if (modOn)
        {
            const bool dj = t == DJ;
            const Path pl = curvePath (s, dj ? s.freq : cl, dj ? cl : 0, false);
            const Path pr = curvePath (s, dj ? s.freq : cr, dj ? cr : 0, false);
            g.setColour (col::silk.withAlpha (0.55f));
            g.strokePath (pl, PathStrokeType (1.3f, PathStrokeType::curved, PathStrokeType::rounded));
            if (std::abs (cl - cr) > 1.0e-3f * jmax (1.0f, std::abs (cl)))
            {
                g.setColour (Colour (0xff7cc4ff).withAlpha (0.65f));
                g.strokePath (pr, PathStrokeType (1.3f, PathStrokeType::curved, PathStrokeType::rounded));
            }
        }
        g.setColour (col::amber);
        g.strokePath (curvePath (s, s.freq, s.dj * 0.01f, false), PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));

        // la poignee
        {
            const auto h = handlePos (s);
            const bool hot = hoverHandle || dragHandle;
            g.setColour (col::amber.withAlpha (hot ? 0.35f : 0.2f));
            g.fillEllipse (h.x - 12, h.y - 12, 24, 24);
            g.setColour (hot ? Colours::white : col::amberHi);
            g.drawEllipse (h.x - 7.5f, h.y - 7.5f, 15, 15, 2.2f);
            String tag;
            if (t == DJ) tag = "DJ " + fmtSigned (s.dj);
            else if (t == Vowel) tag = vowelAt (s.morph * 0.01f) + "  " + fmtSemis (s.freq);
            else tag = fmtFreq (s.freq).toUpperCase() + (usesRes (t) ? "  RES " + fmtPct (s.res) : String());
            const bool left = h.x > kGraph.getRight() - 160;
            text (g, tag, left ? h.x - 16 : h.x + 16, h.y - 14, hot ? 10.0f : 9.0f, 700, hot ? col::amberHi : col::silk, left ? Justification::right : Justification::centredLeft, 0.1f);
        }

        // les puces : le reglage en clair ; la legende
        {
            String sl = usesSlope (t) ? slopeNames()[jmax (t == BandPass || t == Notch || t == NotchLP ? 1 : 0, s.islope())] + " DB" : String();
            chipRow (g, kGraph.getX() + 34, kGraph.getY() + 12,
                     { { "", typeNames()[t] }, { "", sl }, { "", usesCircuit (t) ? circuitNames()[s.icircuit()] : String() },
                       { "", s.drive > 0.05f ? "DRIVE " + String (s.drive, 1) + " DB" : String() } },
                     col::amberHi);
            text (g, usesCircuit (t) ? circuitHints()[s.icircuit()] : typeHints()[t], kGraph.getX() + 34, kGraph.getY() + 28, 7.5f, 700, col::dim, Justification::centredLeft, 0.14f);
            float x = kGraph.getRight() - 12;
            auto key = [&] (const String& n, Colour c) {
                const float w = textWidth (n, 7.5f, 700, 0.18f);
                text (g, n, x, kGraph.getY() + 12, 7.5f, 700, col::dim, Justification::right, 0.18f);
                x -= w + 8;
                g.setColour (c);
                g.fillRect (x - 12, kGraph.getY() + 11.0f, 12.0f, 2.0f);
                x -= 24;
            };
            key ("OUTPUT SPECTRUM", Colours::white.withAlpha (0.35f));
            if (modOn)
            {
                key ("R", Colour (0xff7cc4ff));
                key ("L", col::silk);
            }
            key ("FILTER", col::amber);
        }
    }

    // --- le LFO : la forme sur un cycle, et ou en sont L et R ---
    void paintScope (Graphics& g)
    {
        const auto s = snap();
        const auto& m = proc.engine.meters;
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (kScope.toNearestInt());
        g.setColour (col::screen);
        g.fillRoundedRectangle (kScope, 6);
        const auto r = kScope.reduced (8, 14);
        g.setColour (Colour (0x10ffffff));
        g.fillRect (r.getX(), r.getCentreY(), r.getWidth(), 1.0f);
        const int w = jlimit (0, 7, (int) s.lfowave);
        const float lm = s.lfomorph * 0.01f;
        static const float rnd[] = { 0.2f, -0.7f, 0.55f, 0.9f, -0.3f, -0.85f, 0.4f };
        Path p;
        const int nPts = 160;
        const int q = (int) s.lfoquant;
        const float steps = jmax (2.0f, s.lfosteps);
        for (int k = 0; k <= nPts; ++k)
        {
            float ph = (float) k / (float) nPts;
            float v;
            if (w == Wander || w == SampleHold)
            {
                // quatre cycles aleatoires pour montrer la forme
                const float u = ph * 4.0f;
                const int i = jmin (3, (int) u);
                v = Engine::lfoShape (w, lm, u - (float) i, rnd[i], rnd[i + 1]);
            }
            else
            {
                if (q == 1) ph = std::floor (ph * steps) / steps;
                v = Engine::lfoShape (w, lm, ph, 0, 0);
            }
            const float x = r.getX() + r.getWidth() * (float) k / (float) nPts, y = r.getCentreY() - v * r.getHeight() * 0.5f;
            if (k == 0) p.startNewSubPath (x, y);
            else p.lineTo (x, y);
        }
        const bool active = std::abs (s.lfoamt) > 0.5f;
        g.setColour (col::amber.withAlpha (active ? 0.9f : 0.4f));
        g.strokePath (p, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
        if (w != Wander && w != SampleHold)
        {
            auto dot = [&] (float ph, float v, Colour c) {
                const float x = r.getX() + r.getWidth() * ph, y = r.getCentreY() - v * r.getHeight() * 0.5f;
                g.setColour (c.withAlpha (0.3f));
                g.fillEllipse (x - 6, y - 6, 12, 12);
                g.setColour (c);
                g.fillEllipse (x - 3, y - 3, 6, 6);
            };
            dot (m.phR.load(), m.lfoR.load(), Colour (0xff7cc4ff));
            dot (m.phL.load(), m.lfoL.load(), col::silk);
        }
        else
        {
            // le niveau des deux sorties sur le bord droit
            for (int c = 0; c < 2; ++c)
            {
                const float v = c == 0 ? m.lfoL.load() : m.lfoR.load();
                const float y = r.getCentreY() - v * r.getHeight() * 0.5f;
                g.setColour (c == 0 ? col::silk : Colour (0xff7cc4ff));
                g.fillEllipse (r.getRight() - 4 - 7.0f * (float) c, y - 3, 6, 6);
            }
        }
        text (g, waveNames()[w], kScope.getX() + 8, kScope.getY() + 8, 7.5f, 700, col::dim, Justification::centredLeft, 0.18f);
        const double hz = Engine::lfoHz (s);
        text (g, hz >= 1.0 ? String (hz, 2) + " HZ" : String (1.0 / jmax (1.0e-3, hz), 2) + " S", kScope.getRight() - 8, kScope.getY() + 8, 7.5f, 700,
              col::amberHi, Justification::right, 0.14f);
    }

    void paintEnvMeter (Graphics& g)
    {
        const auto& m = proc.engine.meters;
        const auto r = kEnvMeter;
        g.setColour (col::screen);
        g.fillRoundedRectangle (r.expanded (2), 3);
        const float d = m.det.load(), e = m.env.load();
        g.setColour (Colours::white.withAlpha (0.18f));
        g.fillRoundedRectangle (r.withWidth (r.getWidth() * d), 2);
        g.setColour (col::amber.withAlpha (std::abs (value ("envamt")) > 0.5f ? 0.95f : 0.4f));
        g.fillRoundedRectangle (r.withWidth (r.getWidth() * e).reduced (0, 2), 1.5f);
        shownEnv = e;
        shownDet = d;
    }
    void paintScHint (Graphics& g)
    {
        const bool ext = value ("scext") > 0.5f, has = proc.engine.meters.scPresent.load();
        drawnSc = has;
        if (ext && ! has)
            text (g, "NO SIDECHAIN: ROUTE A TRACK INTO MM-FILTER", 484, 618, 7.0f, 700, col::red.withAlpha (0.85f), Justification::centredLeft, 0.12f);
        else
            text (g, ext ? "THE ENVELOPE FOLLOWS THE SIDECHAIN" : "THE ENVELOPE FOLLOWS THIS TRACK", 484, 618, 7.0f, 700, col::dim, Justification::centredLeft, 0.12f);
    }
    void paintClipLed (Graphics& g)
    {
        const float c = proc.engine.meters.clip.load();
        shownClip = c;
        const float x = 1012, y = 600;
        g.setColour (col::screen);
        g.fillEllipse (x - 5, y - 5, 10, 10);
        if (c > 0.02f)
        {
            g.setColour (col::red.withAlpha (0.3f * c));
            g.fillEllipse (x - 8, y - 8, 16, 16);
            g.setColour (col::red.withAlpha (jlimit (0.2f, 1.0f, c)));
            g.fillEllipse (x - 3.5f, y - 3.5f, 7, 7);
        }
        text (g, "CLIP", x + 10, y, 7.0f, 700, col::dim, Justification::centredLeft, 0.18f);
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
        const bool dimmed = c.dim && c.dim();
        switch (c.kind)
        {
            case Kind::Knob:
            {
                knobBig (g, c.c.x, c.c.y, c.r, nv);
                if (dimmed)
                {
                    g.setColour (Colour (0xa8121110));
                    g.fillEllipse (c.c.x - c.r * 1.25f, c.c.y - c.r * 1.25f, c.r * 2.5f, c.r * 2.5f);
                }
                const float ly = c.c.y + c.r + (c.r >= 40 ? 20.0f : 14.0f);
                const bool big = c.r >= 30;
                label (g, c.name(), c.c.x, ly, hot ? col::amberHi : (dimmed ? col::faint : col::silk), big ? 10.5f : 9.0f);
                if (c.fmt)
                    text (g, c.fmt (v).toUpperCase(), c.c.x, ly + (big ? 14.0f : 12.0f), big ? 10.0f : 8.5f, 700,
                          dimmed ? col::faint : (hot ? col::amberHi : col::amber.withAlpha (0.85f)), Justification::horizontallyCentred, 0.1f);
                break;
            }
            case Kind::BoolPill:
                pillKey (g, c.hit, c.name(), v > 0.5f, col::amber, 9.0f, hot);
                if (dimmed)
                {
                    g.setColour (Colour (0x90141312));
                    g.fillRoundedRectangle (c.hit, c.hit.getHeight() * 0.5f);
                }
                break;
            case Kind::ChoiceValue:
            {
                const bool on = roundToInt (v) == c.value;
                lcdPill (g, c.hit, c.name(), on && ! dimmed, c.hit.getWidth() < 46 ? 8.0f : 9.0f, hot && ! dimmed);
                if (dimmed)
                {
                    g.setColour (Colour (0x70141312));
                    g.fillRoundedRectangle (c.hit, 3);
                }
                break;
            }
            case Kind::TypePill:
            {
                const bool on = roundToInt (v) == c.value;
                lcdPill (g, c.hit, c.name(), on, 9.0f, hot);
                break;
            }
            case Kind::MenuBox:
            {
                g.setColour (col::screen);
                g.fillRoundedRectangle (c.hit, 4);
                g.setColour (hot ? col::amber : Colour (0x30ffffff));
                g.drawRoundedRectangle (c.hit.reduced (0.5f), 4, 0.8f);
                const String s = divNames()[jlimit (0, divNames().size() - 1, roundToInt (v))];
                text (g, s, c.hit.getCentreX() - 4, c.hit.getCentreY(), 8.5f, 700, dimmed ? col::faint : col::amberHi, Justification::horizontallyCentred, 0.1f);
                text (g, "v", c.hit.getRight() - 8, c.hit.getCentreY() - 1, 7.0f, 700, col::dim, Justification::horizontallyCentred);
                break;
            }
        }
    }

    // ---------------------------------------------------------------------------------------------------------
    // Les gestes
    int hover = -1, dragging = -1, hoverZone = 0;
    bool hoverHandle = false, dragHandle = false;
    float dragStart = 0, dragStartY = 0, dragStart2 = 0;

    int hitTest (Point<float> p) const
    {
        for (int i = (int) ctls.size() - 1; i >= 0; --i)
        {
            const auto& c = ctls[(size_t) i];
            if (c.kind == Kind::Knob)
            {
                if (p.getDistanceFrom (c.c) <= c.r + 6) return i;
            }
            else if (c.hit.contains (p))
                return i;
        }
        return -1;
    }
    bool handleAt (Point<float> p) const
    {
        if (! kGraph.contains (p)) return false;
        return p.getDistanceFrom (handlePos (snap())) < 16;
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
        const bool hh = handleAt (p);
        if (h != hover || z != hoverZone || hh != hoverHandle)
        {
            for (int k : { hover, h })
                if (k >= 0) repaint (ctls[(size_t) k].hit.expanded (14, 34).toNearestInt());
            if (z != hoverZone) repaint (kPreset.expanded (4).toNearestInt());
            if (hh != hoverHandle) repaint (kGraph.toNearestInt());
            hover = h;
            hoverZone = z;
            hoverHandle = hh;
        }
        setMouseCursor (h >= 0 || z > 0 || hh ? MouseCursor::PointingHandCursor : (kGraph.contains (p) ? MouseCursor::CrosshairCursor : MouseCursor::NormalCursor));
    }
    void mouseExit (const MouseEvent&) override
    {
        hoverZone = 0;
        hoverHandle = false;
        hover = -1;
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
    void showDivMenu (const String& pid, Rectangle<float> r)
    {
        PopupMenu m;
        m.setLookAndFeel (&look);
        const int cur = (int) value (pid);
        for (int i = 0; i < divNames().size(); ++i)
            m.addItem (i + 1, divNames()[i], true, i == cur);
        m.showMenuAsync (menuAt (r), [this, pid] (int res) { if (res > 0) { begin (pid); setParam (pid, (float) (res - 1)); end (pid); } });
    }
    void stepPreset (int d)
    {
        const int n = proc.getNumPrograms();
        proc.setCurrentProgram ((proc.getCurrentProgram() + d + n) % n);
        repaint();
    }

    // Les reglages que pilote la poignee de l'ecran
    StringArray handlePids() const
    {
        const int t = type();
        if (t == DJ) return { "dj", "res" };
        if (t == Vowel) return { "freq", "morph" };
        if (t == Resample) return { "freq" };
        return { "freq", "res" };
    }
    void dragHandleTo (Point<float> p)
    {
        const int t = type();
        if (t == DJ)
            setParam ("dj", jlimit (-100.0f, 100.0f, (p.x - kGraph.getCentreX()) / (kGraph.getWidth() * 0.5f - 24) * 100.0f));
        else
            setParam ("freq", jlimit (20.0f, 20000.0f, fOfX (p.x)));
        if (t == Vowel)
            setParam ("morph", jlimit (0.0f, 100.0f, (kGraph.getBottom() - 26 - p.y) / (kGraph.getHeight() - 52) * 100.0f));
        else if (t != Resample)
            setParam ("res", jlimit (0.0f, 100.0f, dragStart2 + (dragStartY - p.y) * 0.6f));
    }

    void mouseDown (const MouseEvent& e) override
    {
        const auto p = e.position;
        if (hoverZone == 1) { stepPreset (-1); return; }
        if (hoverZone == 2) { stepPreset (1); return; }
        if (hoverZone == 3) { showPresetMenu(); return; }
        const int h = hitTest (p);
        if (h < 0 && kGraph.contains (p))
        {
            // un clic dans l'ecran : la poignee vient au clic, puis suit la souris
            dragHandle = true;
            dragStartY = p.y;
            dragStart2 = value (type() == Vowel ? "morph" : "res");
            for (auto& pid : handlePids()) begin (pid);
            if (! handleAt (p)) dragHandleTo ({ p.x, p.y });
            dragStartY = p.y;
            dragStart2 = value (type() == Vowel ? "morph" : "res");
            return;
        }
        if (h < 0)
            return;
        auto& c = ctls[(size_t) h];
        const String pid = c.pid();
        auto* prm = c.prm;
        if (prm == nullptr)
            return;
        if (c.dim && c.dim() && c.kind != Kind::Knob)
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
            case Kind::BoolPill:
                begin (pid);
                prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f);
                end (pid);
                break;
            case Kind::ChoiceValue:
            case Kind::TypePill:
                begin (pid);
                setParam (pid, (float) c.value);
                end (pid);
                break;
            case Kind::MenuBox: showDivMenu (pid, c.hit); break;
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
        if (dragHandle)
        {
            if (fine < 1.0f)
            {
                // fin : la poignee bouge 6 fois moins que la souris
                const auto d = (p - e.mouseDownPosition) * 0.15f;
                dragHandleTo (e.mouseDownPosition + d);
            }
            else
                dragHandleTo (p);
            return;
        }
        if (dragging < 0)
            return;
        auto& c = ctls[(size_t) dragging];
        setNorm (c.pid(), dragStart + (dragStartY - p.y) / 220.0f * fine);
    }

    void mouseUp (const MouseEvent&) override
    {
        if (dragHandle)
            for (auto& pid : handlePids()) end (pid);
        if (dragging >= 0)
        {
            end (ctls[(size_t) dragging].pid());
            repaint (ctls[(size_t) dragging].hit.expanded (14, 34).toNearestInt());
        }
        dragHandle = false;
        dragging = -1;
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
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
        const float d = (w.deltaY != 0 ? w.deltaY : w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
        const int h = hitTest (e.position);
        if (h < 0)
        {
            if (kGraph.contains (e.position))
            {
                const String pid = type() == Vowel ? "morph" : type() == Resample ? "freq" : "res";
                if (auto* prm = param (pid)) setNorm (pid, prm->getValue() + d * (e.mods.isShiftDown() ? 0.02f : 0.08f));
            }
            return;
        }
        auto& c = ctls[(size_t) h];
        auto* prm = c.prm;
        if (prm == nullptr) return;
        if (c.kind == Kind::Knob)
            setNorm (c.pid(), prm->getValue() + d * (e.mods.isShiftDown() ? 0.02f : 0.08f));
    }

    // ---------------------------------------------------------------------------------------------------------
    // Le spectre de la sortie (FFT de 4096 points, fenetre de Hann), lisse : monte vite, redescend doucement
    void updateSpectrum()
    {
        const auto& m = proc.engine.meters;
        const int64_t w = m.written.load (std::memory_order_acquire);
        if (w == lastWritten)
        {
            for (auto& v : spec) v = jmax (-120.0f, v - 1.5f);
            return;
        }
        lastWritten = w;
        std::fill (fftBuf.begin(), fftBuf.end(), 0.0f);
        for (int i = 0; i < 4096; ++i)
            fftBuf[(size_t) i] = m.ring[(size_t) ((w - 4096 + i) & (Meters::kRing - 1))].load (std::memory_order_relaxed);
        window.multiplyWithWindowingTable (fftBuf.data(), 4096);
        fft.performFrequencyOnlyForwardTransform (fftBuf.data());
        for (int b = 0; b < 2048; ++b)
        {
            const float db = Decibels::gainToDecibels (fftBuf[(size_t) b] / 1024.0f, -120.0f);
            auto& s = spec[(size_t) b];
            s = db > s ? s + 0.45f * (db - s) : jmax (db, s - 1.2f);
        }
    }

    // Le tic de la face (60 Hz). Seul ce qui bouge est redessine.
    int tickCount = 0;
    String lastCpuText;
    float drawnBpm = -1;
    bool drawnPlaying = false;
    float shownEnv = -1, shownDet = -1, shownClip = -1;
    bool drawnSc = false;
    float graphSig = -1;
    String ctlSig;

    void tick()
    {
        auto& m = proc.engine.meters;
        ++tickCount;
        // les knobs qui changent de reglage selon un autre (FREQ / DJ, RATE / TIME / SYNC / 16TH, PHASE / SPIN, STEPS / S&H)
        const String sig = String (type()) + ":" + String (lfoMode()) + ":" + String ((int) spin()) + ":" + String (quant());
        if (sig != ctlSig)
        {
            ctlSig = sig;
            resolve();
            repaint();
        }
        // l'ecran : 30 images par seconde (le spectre et les courbes modulees bougent)
        if ((tickCount & 1) == 0)
        {
            updateSpectrum();
            repaint (kGraph.toNearestInt());
            repaint (kScope.toNearestInt());
        }
        if (std::abs (m.env.load() - shownEnv) > 0.004f || std::abs (m.det.load() - shownDet) > 0.004f)
            repaint (kEnvMeter.expanded (3).toNearestInt());
        if (std::abs (m.clip.load() - shownClip) > 0.02f)
            repaint (Rectangle<int> (1000, 590, 40, 20));
        if (drawnSc != m.scPresent.load())
            repaint (Rectangle<int> (480, 610, 200, 16));
        if (tickCount % 15 == 0)
        {
            const String c = String (m.cpu.load() * 100.0f, 1);
            if (c != lastCpuText || std::abs (drawnBpm - (float) proc.hostBpm.load()) > 0.01f || drawnPlaying != proc.hostPlaying.load())
            {
                lastCpuText = c;
                repaint (kHeaderLive.toNearestInt());
            }
        }
        // une commande qui change : sa section (les valeurs et les commandes grisees y sont)
        bool any = false;
        for (auto& c : ctls)
            if (c.prm != nullptr && std::abs (c.prm->getValue() - c.last) > 1.0e-5f)
            {
                repaint ((c.area.isEmpty() ? c.hit.expanded (14, 34) : c.area).toNearestInt());
                any = true;
            }
        if (any)
            for (auto& s : kSections) repaint (s.toNearestInt()); // les commandes grisees dependent d'autres sections
        if (proc.presetName != drawnPreset) repaint (kPreset.expanded (4).toNearestInt());
    }

    Image background;
    float bgScale = 0;
    std::unique_ptr<Drawable> wordmark;
    MMFilterProcessor& proc;
    dsp::FFT fft;
    dsp::WindowingFunction<float> window;
    std::array<float, 8192> fftBuf {};
    std::array<float, 2048> spec {};
    int64_t lastWritten = -1;
};

// =================================================================================================================
MMFilterEditor::MMFilterEditor (MMFilterProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    // La taille gardee, lue AVANT setResizeLimits : JUCE y ramene la fenetre (encore 0 x 0) a la taille minimale et
    // resized() l'aurait ecrite comme taille choisie (le bogue de MM-DISTO / MM-DELAY, corrige le 7 dec)
    const int saved = proc.editorWidth.load();
    face = std::make_unique<Face> (p);
    addAndMakeVisible (*face);
    ++liveEditors;
    setResizable (true, true);
    setResizeLimits (kW * 60 / 100, kH * 60 / 100, kW * 160 / 100, kH * 160 / 100);
    getConstrainer()->setFixedAspectRatio ((double) kW / kH);
    // une instance neuve s'ouvre a kOpenW ; une instance redimensionnee garde sa taille
    int w = saved > 0 ? saved : kOpenW;
    if (auto* dsp = Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = dsp->userArea;
        w = jmin (w, (int) (area.getWidth() * 0.97), (int) ((area.getHeight() - 40) * kW / kH));
    }
    w = jlimit (kW * 60 / 100, kW * 160 / 100, w);
    setSize (w, w * kH / kW);
    sizeReady = true;
    hideCorner();
    startTimerHz (60);
}

// Le coin de redimensionnement de JUCE dessine des traits sur le bois : on le garde (il sert) mais invisible
void MMFilterEditor::hideCorner()
{
    if (resizableCorner != nullptr)
        resizableCorner->setAlpha (0.0f);
}

MMFilterEditor::~MMFilterEditor()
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

void MMFilterEditor::paint (Graphics& g) { g.fillAll (Colour (0xff070707)); }

void MMFilterEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    face->setTransform (AffineTransform::scale (s));
    face->setBounds (0, 0, kW, kH);
    if (sizeReady) // pas pendant la construction (voir plus haut)
        proc.editorWidth = getWidth();
    hideCorner();
}

void MMFilterEditor::timerCallback() { face->tick(); }

// Le banc : faire tourner la face sans fenetre et regler l'echelle de capture
void faceTick (MMFilterEditor& e, int n)
{
    for (int i = 0; i < n; ++i)
        e.getFace().tick();
}
void faceSetCaptureScale (MMFilterEditor& e, float s) { e.getFace().forcedScale = s; }
void faceHover (MMFilterEditor& e, float x, float y)
{
    auto& f = e.getFace();
    f.hover = f.hitTest ({ x, y });
    f.hoverHandle = f.handleAt ({ x, y });
}
} // namespace mmfilter
