#include "PluginEditor.h"

#include <complex>

#include "Art.h"
#include "FontData.h"
#include "Presets.h"

namespace mmcomp
{
using namespace juce;

namespace
{
// ---------------------------------------------------------------------------------------------------------------
// Les cotes (les memes que assets/render.py)
const Rectangle<float> kVu[2] = { { 60, 80, 270, 200 }, { 950, 80, 270, 200 } };
const Rectangle<float> kVuWin { 16, 16, 238, 144 };
const Point<float> kVuPivot { 135, 196 };
const Rectangle<float> kScreen { 346, 74, 588, 214 };
const Rectangle<float> kDeck { 60, 304, 1160, 500 };
// dans l'ecran : l'historique et la courbe de transfert
const Rectangle<float> kHist { 362, 104, 366, 168 };
const Rectangle<float> kCurve { 752, 96, 166, 176 };
// les onglets des pages
Rectangle<float> tabRect (int i) { return { 718.0f + 82.0f * (float) i, 19, 78, 20 }; }
// la page SIDECHAIN : l'ecran du filtre du detecteur
const Rectangle<float> kScEq { 84, 344, 532, 214 };
// la page MIDI : la liste des reglages
const Rectangle<float> kMidiList { 84, 344, 720, 436 };
const Rectangle<float> kLearnKey { 880, 360, 280, 58 };
const Rectangle<float> kClearAll { 960, 700, 120, 22 };
// la page DRUM : la jauge de TRANSIENTS
const Rectangle<float> kDrumMeter { 700, 572, 500, 14 };
const Rectangle<float> kDrumZone { 690, 548, 530, 66 };
const Point<float> kBoomLamp { 590, 656 };
const Rectangle<float> kBoomLampZone { 556, 622, 68, 76 };
// le choix entree / sortie sous le VU de droite
const Rectangle<float> kVuIn { 1040, 258, 40, 16 }, kVuOut { 1088, 258, 44, 16 };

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
// Mika (2026-12-07, sur MM-HELL / VERB / FILTER) : "ecriture un peu trop petite ! augmente de 1px voire 2" : tous les
// petits textes de la face prennent 1,5 a 2 unites de plus
inline float bump (float size) { return size < 9.0f ? size + 2.0f : size < 12.0f ? size + 1.5f : size + 1.0f; }
Font font (float size, int weight = 700, float tracking = 0.0f)
{
    size = bump (size);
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
// Les knobs Moog de MM-ARP (k1 ; sel : le selecteur)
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
// L'inverseur a levier de MM-ARP (toggle-body / toggle-lever) ; sa LED a droite quand il est leve
void toggleSwitch (Graphics& g, Rectangle<float> r, bool on)
{
    art::draw (g, "toggle-body.png", r, gS);
    art::draw (g, on ? "toggle-lever-on.png" : "toggle-lever-off.png", r, gS);
    const float lx = r.getRight() + 7, ly = r.getCentreY();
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
// Une grosse touche (LEARN) : s'allume en ambre
void bigKey (Graphics& g, Rectangle<float> r, const String& s, bool on, bool hot)
{
    g.setColour (Colour (0x80000000));
    g.fillRoundedRectangle (r.translated (0, 3), 8);
    if (on)
    {
        g.setColour (col::amber.withAlpha (0.25f));
        g.fillRoundedRectangle (r.expanded (6), 12);
        g.setGradientFill (ColourGradient (Colour (0xffffa040), r.getX(), r.getY(), Colour (0xffc85208), r.getX(), r.getBottom(), false));
    }
    else
        g.setGradientFill (ColourGradient (Colour (hot ? 0xff3a3632 : 0xff2e2b28), r.getX(), r.getY(), Colour (0xff151412), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 8);
    g.setColour (on ? Colour (0x55ffffff) : Colour (0x22ffffff));
    g.fillRoundedRectangle (r.getX() + 12, r.getY() + 6, r.getWidth() - 24, 2.5f, 1.2f);
    g.setColour (on ? Colour (0x40000000) : Colour (0x18ffffff));
    g.drawRoundedRectangle (r.reduced (0.5f), 8, 1.0f);
    text (g, s, r.getCentreX(), r.getCentreY() + 2, 13.0f, 700, on ? Colour (0xff2a1205) : col::silk, Justification::horizontallyCentred, 0.18f);
}
void darkBox (Graphics& g, Rectangle<float> r, float rad = 8)
{
    g.setColour (Colour (0x2affffff));
    g.drawRoundedRectangle (r.translated (0, 1).expanded (0.6f), rad, 1.0f);
    g.setColour (col::screen);
    g.fillRoundedRectangle (r, rad);
}
void groove (Graphics& g, float x, float y0, float y1)
{
    g.setColour (Colour (0x40000000));
    g.fillRect (x, y0, 1.0f, y1 - y0);
    g.setColour (Colour (0x14ffffff));
    g.fillRect (x + 1, y0, 1.0f, y1 - y0);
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

// La position d'un VU de niveau (meme loi que render.py) : 0 VU = 100 %, +3 = 141 % ; celle du VU de reduction :
// 0 dB a droite, 20 dB tout a gauche (10^(-gr/20))
float vuPos (float db) { return jlimit (0.0f, 1.08f, std::pow (10.0f, db / 20.0f) / 1.4125f); }
float grPos (float gr) { return jlimit (-0.02f, 1.0f, std::pow (10.0f, -gr / 20.0f)); }

String ccName (int k) { return "CC " + String (k % 128) + "  CH " + String (k / 128 + 1); }
} // namespace


// =================================================================================================================
class Face : public Component
{
public:
    explicit Face (MMCompProcessor& p) : proc (p)
    {
        setOpaque (true);
        setLookAndFeel (&look);
        buildControls();
        resolve();
        loadLogo();
        hist.fill ({ -100, -100, 0 });
    }
    ~Face() override { setLookAndFeel (nullptr); }

    // ---------------------------------------------------------------------------------------------------------
    // Les commandes (une page chacune)
    enum class Kind { Knob, Selector, Toggle, ChoiceValue };
    struct Ctl
    {
        Kind kind;
        String pid;
        int page;
        Point<float> c;
        float r = 0;
        Rectangle<float> hit;
        String name;
        int value = 0;      // ChoiceValue : la valeur posee au clic
        bool centre = false;
        RangedAudioParameter* prm = nullptr;
        int index = -1;     // le rang du reglage (MIDI LEARN)
        float last = -1.0f; // la valeur au dernier dessin
    };
    std::vector<Ctl> ctls;
    MenuLook look;

    int page() const { return proc.uiPage.load(); }

    void addKnob (int pg, const String& pid, float cx, float cy, float r, const String& name, bool centre = false)
    {
        Ctl c { Kind::Knob, pid, pg, { cx, cy }, r, Rectangle<float> (cx - r - 8, cy - r - 8, 2 * r + 16, 2 * r + 46), name, 0, centre };
        ctls.push_back (c);
    }
    void addToggle (int pg, const String& pid, Rectangle<float> r, const String& name)
    {
        Ctl c { Kind::Toggle, pid, pg, r.getCentre(), 0, r.expanded (4).withTrimmedRight (-10).withTrimmedBottom (-18), name };
        ctls.push_back (c);
    }

    void buildControls()
    {
        // --- page COMP ---
        {
            Ctl sel { Kind::Selector, "char", 0, { 195, 440 }, 40, Rectangle<float> (150, 395, 90, 90), "CHARACTER" };
            ctls.push_back (sel);
        }
        addKnob (0, "in", 130, 668, 28, "INPUT", true);
        addKnob (0, "color", 260, 668, 28, "COLOR");
        addKnob (0, "thresh", 405, 432, 46, "THRESHOLD");
        addKnob (0, "ratio", 555, 432, 46, "RATIO");
        addKnob (0, "attack", 705, 432, 46, "ATTACK");
        addKnob (0, "release", 855, 432, 46, "RELEASE");
        addKnob (0, "knee", 405, 668, 28, "KNEE");
        addKnob (0, "range", 555, 668, 28, "RANGE");
        addKnob (0, "hold", 705, 668, 28, "HOLD");
        addToggle (0, "autorel", { 833, 650, 44, 20 }, "AUTO REL");
        addKnob (0, "makeup", 1010, 432, 38, "MAKEUP", true);
        addKnob (0, "mix", 1150, 432, 38, "MIX");
        addKnob (0, "out", 1010, 668, 28, "OUTPUT", true);
        addToggle (0, "autogain", { 1128, 622, 44, 20 }, "AUTO GAIN");
        addToggle (0, "clip", { 1128, 690, 44, 20 }, "CLIP");

        // --- page SIDECHAIN ---
        addKnob (1, "schpf", 155, 660, 30, "HIGH PASS");
        addKnob (1, "sclpf", 285, 660, 30, "LOW PASS");
        addKnob (1, "focusf", 415, 660, 30, "FOCUS FREQ");
        addKnob (1, "focusg", 545, 660, 30, "FOCUS GAIN", true);
        addKnob (1, "detect", 735, 420, 40, "PEAK / RMS");
        addKnob (1, "link", 930, 420, 40, "STEREO LINK");
        addKnob (1, "look", 1125, 420, 40, "LOOKAHEAD");
        for (int i = 0; i < 4; ++i)
        {
            Ctl c { Kind::ChoiceValue, "chmode", 1, {}, 0, Rectangle<float> (676 + 134.0f * (float) i, 548, 124, 24), chModeNames()[i] };
            c.value = i;
            ctls.push_back (c);
        }
        addToggle (1, "extsc", { 713, 650, 44, 20 }, "EXTERNAL");
        addToggle (1, "listen", { 908, 650, 44, 20 }, "LISTEN");

        // --- page DRUM ---
        addKnob (2, "boom", 165, 662, 34, "BOOM");
        addKnob (2, "boomf", 335, 662, 34, "FREQUENCY");
        addKnob (2, "boomd", 505, 662, 34, "DECAY");
        addKnob (2, "trans", 765, 420, 44, "TRANSIENTS", true);
        addKnob (2, "crunch", 950, 420, 40, "CRUNCH");
        addKnob (2, "damp", 1125, 420, 40, "DAMPING");
        addToggle (2, "drumon", { 908, 672, 44, 20 }, "DRUM ON");
    }

    void resolve()
    {
        for (auto& c : ctls)
        {
            c.prm = proc.apvts.getParameter (c.pid);
            c.index = proc.indexOf (c.pid);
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
    float forcedScale = 1.0f; // le banc : capture a 2x

    Point<float> charPos (int i, float rad) const
    {
        const float a = degreesToRadians (-135.0f + 270.0f * (float) i / (float) (CNum - 1));
        return { 195 + rad * std::sin (a), 440 - rad * std::cos (a) };
    }

    // Tout ce qui ne bouge pas, une fois par taille de fenetre et par page
    void renderBackground()
    {
        bgScale = currentScale();
        bgPage = page();
        background = Image (Image::RGB, roundToInt (getWidth() * bgScale), roundToInt (getHeight() * bgScale), false);
        Graphics g (background);
        g.addTransform (AffineTransform::scale (bgScale));
        gS = bgScale;
        art::draw (g, "panel.jpg", { 0, 0, (float) getWidth(), (float) getHeight() }, gS);

        // l'en-tete : le wordmark (la meme serigraphie que MM-ARP), MM-COMP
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
        text (g, "MM-COMP", 322, 30, 19, 600, col::silk, Justification::centredLeft, 0.14f);
        // l'ecran : ses titres
        text (g, "GAIN REDUCTION HISTORY", kHist.getX(), 87, 7.5f, 700, col::dim, Justification::centredLeft, 0.18f);
        text (g, "TRANSFER", kCurve.getX(), 87, 7.5f, 700, col::dim, Justification::centredLeft, 0.18f);
        // les levres des VU
        text (g, "REDUCTION", kVu[0].getCentreX(), kVu[0].getY() + 186, 7.5f, 700, Colour (0xff6b665e), Justification::horizontallyCentred, 0.3f);

        const int pg = bgPage;
        if (pg == 0)
        {
            groove (g, 330, 322, 786);
            groove (g, 940, 322, 786);
            label (g, "CHARACTER", 195, 322, col::silk, 9.5f);
            label (g, "DYNAMICS", 635, 322, col::silk, 9.5f);
            label (g, "OUTPUT", 1080, 322, col::silk, 9.5f);
            // les traits du selecteur de caractere
            for (int i = 0; i < CNum; ++i)
            {
                const auto tk0 = charPos (i, 46.0f), tk1 = charPos (i, 52.0f);
                g.setColour (Colour (0xff8e887e));
                g.drawLine (tk0.x, tk0.y, tk1.x, tk1.y, 1.3f);
            }
            helpLine (g, { { "DRAG :", false }, { "TURN", true }, { "  SHIFT :", false }, { "FINE", true }, { "  DOUBLE-CLICK :", false }, { "DEFAULT", true },
                           { "  RIGHT-CLICK :", false }, { "MIDI LEARN", true }, { "  DRAG ON THE CURVE :", false }, { "THRESHOLD", true } });
        }
        else if (pg == 1)
        {
            groove (g, 640, 322, 786);
            label (g, "SIDECHAIN FILTER", 350, 322, col::silk, 9.5f);
            label (g, "DETECTOR", 930, 322, col::silk, 9.5f);
            darkBox (g, kScEq);
            label (g, "CHANNELS", 930, 528, col::dim, 8.0f);
            helpLine (g, { { "THE FILTER ONLY SHAPES WHAT THE DETECTOR HEARS, NEVER THE AUDIO.", false }, { "  LISTEN :", false }, { "HEAR IT", true },
                           { "  EXTERNAL :", false }, { "USE THE SIDECHAIN INPUT", true } });
        }
        else if (pg == 2)
        {
            groove (g, 640, 322, 786);
            label (g, "BOOM", 340, 322, col::silk, 9.5f);
            label (g, "SHAPE", 930, 322, col::silk, 9.5f);
            darkBox (g, kScEq);
            darkBox (g, kDrumMeter.expanded (6, 6), 5);
            helpLine (g, { { "AFTER MIX, BEFORE OUTPUT.", false }, { "  BOOM :", false }, { "TUNED LOW END THAT RINGS", true }, { "  TRANSIENTS :", false },
                           { "ATTACK + / SUSTAIN -", true }, { "  CRUNCH :", false }, { "GRIT ABOVE 600 HZ", true }, { "  DAMPING :", false }, { "SOFTER TOP", true } });
        }
        else
        {
            groove (g, 828, 322, 786);
            label (g, "MIDI MAP", 444, 322, col::silk, 9.5f);
            label (g, "MIDI LEARN", 1020, 322, col::silk, 9.5f);
            darkBox (g, kMidiList);
            helpLine (g, { { "CLICK A LINE (OR A KNOB IN LEARN MODE), THEN MOVE A KNOB ON YOUR CONTROLLER.", false }, { "  RIGHT-CLICK A LINE :", false }, { "FORGET", true } });
        }
        // graduations autour des knobs de la page
        for (auto& c : ctls)
            if (c.page == pg && c.kind == Kind::Knob)
                knobScale (g, c.c.x, c.c.y, c.r, c.centre, 10);
    }
    void helpLine (Graphics& g, std::initializer_list<std::pair<const char*, bool>> parts)
    {
        float x = 76;
        for (auto& [s, hi] : parts)
        {
            text (g, s, x, 792, 7.2f, 700, hi ? col::dim : col::faint, Justification::centredLeft, 0.14f);
            x += textWidth (s, 7.2f, 700, 0.14f) + 3;
        }
    }

    // ---------------------------------------------------------------------------------------------------------
    void paint (Graphics& g) override
    {
        if (background.isNull() || std::abs (bgScale - currentScale()) > 0.001f || bgPage != page())
            renderBackground();
        gS = bgScale;
        const auto clip = g.getClipBounds().toFloat();
        g.drawImage (background, getLocalBounds().toFloat());

        if (clip.intersects (Rectangle<float> (470, 10, 770, 40))) paintHeader (g);
        for (int m = 0; m < 2; ++m)
            if (clip.intersects (kVu[m].withHeight (204))) paintVu (g, m);
        if (clip.intersects (kScreen)) paintScreen (g);
        const int pg = page();
        if (pg == 0 && clip.intersects (Rectangle<float> (64, 480, 262, 120))) paintCharHint (g);
        if (pg == 1)
        {
            if (clip.intersects (kScEq)) paintScEq (g);
            if (clip.intersects (Rectangle<float> (1000, 630, 210, 50))) paintScStatus (g);
        }
        if (pg == 2)
        {
            if (clip.intersects (kScEq)) paintDrumEq (g);
            if (clip.intersects (kDrumZone)) paintDrumMeter (g);
            if (clip.intersects (kBoomLampZone)) paintBoomLamp (g);
        }
        if (pg == 3) paintMidi (g, clip);
        for (int i = 0; i < (int) ctls.size(); ++i)
            if (ctls[(size_t) i].page == pg && clip.intersects (ctls[(size_t) i].hit.expanded (16, 12))) paintCtl (g, i);
    }

    String drawnPreset;
    int drawnLatency = -1;
    void paintHeader (Graphics& g)
    {
        // le preset : < NOM >
        const Rectangle<float> pr (476, 17, 232, 24);
        darkBox (g, pr, 5);
        text (g, "<", pr.getX() + 14, pr.getCentreY(), 12, 700, hoverZone == 1 ? col::amberHi : col::dim, Justification::horizontallyCentred);
        text (g, ">", pr.getRight() - 14, pr.getCentreY(), 12, 700, hoverZone == 2 ? col::amberHi : col::dim, Justification::horizontallyCentred);
        drawnPreset = proc.presetName;
        text (g, drawnPreset, pr.getCentreX(), pr.getCentreY(), 11, 700, hoverZone == 3 ? col::amberHi : col::amber, Justification::horizontallyCentred, 0.12f);
        // les pages
        static const char* names[] = { "COMP", "SIDECHAIN", "DRUM", "MIDI" };
        for (int i = 0; i < 4; ++i)
            pillKey (g, tabRect (i), names[i], page() == i, col::amber, 8.0f, hoverZone == 10 + i);
        // la charge et la latence reelle
        const float cpu = proc.engine.meters.cpu.load();
        drawnLatency = proc.getLatencySamples();
        const double fs = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
        text (g, "CPU " + String (cpu * 100.0f, 1) + " %", 1226, 22, 7.5f, 700, col::dim, Justification::right, 0.14f);
        text (g, "LATENCY " + String (drawnLatency) + " SMP / " + String (1000.0 * drawnLatency / fs, 2) + " MS", 1226, 36, 7.5f, 700,
              drawnLatency == 0 ? col::dim : col::amberHi, Justification::right, 0.14f);
    }

    // --- les VU ---
    float vuNeedle[2] { 1, 0 }, vuVel[2] { 0, 0 }, vuDrawn[2] { -1, -1 };
    bool lampDrawn[2] { false, false };
    int vuModeDrawn = -1;
    bool vuLamp (int m) const { return m == 0 ? smoothGr > 10.0f : (proc.vuMode.load() == 1 ? proc.engine.meters.outPeak.load() : proc.engine.meters.inPeak.load()) > 0.98f; }
    void paintVu (Graphics& g, int m)
    {
        const auto box = kVu[m];
        const auto win = kVuWin + box.getPosition();
        art::draw (g, m == 0 ? "vu-gr.png" : "vu-out.png", win, gS);
        {
            Graphics::ScopedSaveState ss (g);
            Path clipP;
            clipP.addRoundedRectangle (win, 7);
            g.reduceClipRegion (clipP);
            const auto pv = kVuPivot + box.getPosition();
            const float a = degreesToRadians (-48.0f + 96.0f * vuNeedle[m]);
            const float len = 158.0f, sx = std::sin (a), cy = std::cos (a);
            g.setColour (Colour (0x2a000000));
            g.drawLine (pv.x + 2.5f + sx * 40, pv.y + 3 - cy * 40, pv.x + 2.5f + sx * len, pv.y + 3 - cy * len, 2.2f);
            g.setColour (Colour (0xff141210));
            g.drawLine (pv.x + sx * 30, pv.y - cy * 30, pv.x + sx * len, pv.y - cy * len, 1.5f);
            g.setColour (col::red);
            g.drawLine (pv.x + sx * (len - 16), pv.y - cy * (len - 16), pv.x + sx * len, pv.y - cy * len, 1.5f);
        }
        art::draw (g, "vu-glass.png", win, gS);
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
        if (m == 1)
        {
            // le choix de la mesure : entree ou sortie
            vuModeDrawn = proc.vuMode.load();
            for (int k = 0; k < 2; ++k)
            {
                const auto r = k == 0 ? kVuIn : kVuOut;
                const bool on = vuModeDrawn == k;
                text (g, k == 0 ? "IN" : "OUT", r.getCentreX(), r.getCentreY(), 8.0f, 700, on ? col::amberHi : (hoverZone == 20 + k ? col::silk : Colour (0xff6b665e)),
                      Justification::horizontallyCentred, 0.25f);
                if (on)
                {
                    g.setColour (col::amber);
                    g.fillRoundedRectangle (r.getCentreX() - 8, r.getBottom() - 1, 16, 1.4f, 0.7f);
                }
            }
        }
        else
        {
            // la reduction en chiffres
            text (g, String (smoothGr, 1) + " dB", box.getX() + 24, box.getY() + 186, 8.5f, 700, smoothGr > 0.05f ? col::amberHi : Colour (0xff6b665e),
                  Justification::centredLeft, 0.1f);
        }
    }

    // --- l'ecran : historique et courbe ---
    static constexpr int kCols = 183; // une colonne tous les 2 points de l'ecran
    std::array<HistPoint, kCols> hist {};
    int histHead = 0;
    float colAcc[3] { -100, -100, 0 };
    int colCount = 0;
    float smoothGr = 0, detDb = -100;
    float histY (float db) const { return kHist.getBottom() - kHist.getHeight() * jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); }
    float grY (float gr) const { return kHist.getY() + kHist.getHeight() * jlimit (0.0f, 1.0f, gr / 30.0f); }
    float curveX (float db) const { return kCurve.getX() + kCurve.getWidth() * jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); }
    float curveY (float db) const { return kCurve.getBottom() - kCurve.getHeight() * jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); }
    float curveDbAt (float x) const { return -60.0f + 60.0f * (x - kCurve.getX()) / kCurve.getWidth(); }

    void paintScreen (Graphics& g)
    {
        const auto s = proc.snapshot();
        // --- l'historique ---
        g.setColour (Colour (0x10ffffff));
        for (int d = 1; d < 6; ++d)
            g.fillRect (kHist.getX(), histY (-10.0f * (float) d), kHist.getWidth(), 1.0f);
        for (int d : { 0, -20, -40 })
            text (g, String (d), kHist.getX() + 3, histY ((float) d) + (d == 0 ? 6.0f : 0.0f), 6.5f, 700, col::faint, Justification::centredLeft, 0.1f);
        const float cw = kHist.getWidth() / (float) kCols;
        Path inP, outP, grP;
        for (int i = 0; i < kCols; ++i)
        {
            const auto& h = hist[(size_t) ((histHead + i) % kCols)];
            const float x = kHist.getX() + cw * (float) i;
            if (i == 0)
            {
                inP.startNewSubPath (x, kHist.getBottom());
                outP.startNewSubPath (x, histY (h.outDb));
                grP.startNewSubPath (x, kHist.getY());
            }
            inP.lineTo (x, histY (h.inDb));
            inP.lineTo (x + cw, histY (h.inDb));
            outP.lineTo (x + cw * 0.5f, histY (h.outDb));
            grP.lineTo (x + cw * 0.5f, grY (h.grDb));
        }
        inP.lineTo (kHist.getRight(), kHist.getBottom());
        inP.closeSubPath();
        g.setColour (Colour (0x30d9d3c7));
        g.fillPath (inP);
        g.setColour (col::silk.withAlpha (0.75f));
        g.strokePath (outP, PathStrokeType (1.1f));
        Path grFill (grP);
        grFill.lineTo (kHist.getRight(), kHist.getY());
        grFill.closeSubPath();
        g.setGradientFill (ColourGradient (col::amber.withAlpha (0.34f), 0, kHist.getY(), col::amber.withAlpha (0.04f), 0, grY (18), false));
        g.fillPath (grFill);
        g.setColour (col::amberHi);
        g.strokePath (grP, PathStrokeType (1.5f));
        for (int d : { 10, 20 })
            text (g, "-" + String (d), kHist.getRight() - 3, grY ((float) d), 6.5f, 700, col::amber.withAlpha (0.6f), Justification::right, 0.1f);
        // le seuil
        {
            const float ty = histY (s.thresh);
            Path dash;
            for (float x = kHist.getX(); x < kHist.getRight(); x += 8)
            {
                dash.startNewSubPath (x, ty);
                dash.lineTo (jmin (x + 4, kHist.getRight()), ty);
            }
            g.setColour (col::amber.withAlpha (0.7f));
            g.strokePath (dash, PathStrokeType (1.0f));
            text (g, "THRESHOLD " + fmt::db (s.thresh), kHist.getX() + 26, ty - 7, 6.5f, 700, col::amber, Justification::centredLeft, 0.1f);
        }
        // la legende
        g.setColour (Colour (0x60d9d3c7));
        g.fillRect (kHist.getRight() - 130, 86.5f, 8.0f, 3.0f);
        text (g, "IN", kHist.getRight() - 119, 88, 6.5f, 700, col::faint, Justification::centredLeft, 0.1f);
        g.setColour (col::silk);
        g.fillRect (kHist.getRight() - 100, 87.5f, 8.0f, 1.2f);
        text (g, "OUT", kHist.getRight() - 89, 88, 6.5f, 700, col::faint, Justification::centredLeft, 0.1f);
        g.setColour (col::amberHi);
        g.fillRect (kHist.getRight() - 64, 87.5f, 8.0f, 1.5f);
        text (g, "GR", kHist.getRight() - 53, 88, 6.5f, 700, col::faint, Justification::centredLeft, 0.1f);
        text (g, String (-smoothGr, 1), kHist.getRight() - 4, 88, 8.0f, 700, col::amberHi, Justification::right, 0.1f);

        // --- la courbe de transfert ---
        g.setColour (Colour (0x14ffffff));
        for (int d = 1; d < 6; ++d)
        {
            g.fillRect (curveX (-10.0f * (float) d), kCurve.getY(), 1.0f, kCurve.getHeight());
            g.fillRect (kCurve.getX(), curveY (-10.0f * (float) d), kCurve.getWidth(), 1.0f);
        }
        g.setColour (Colour (0x26ffffff));
        g.drawLine (kCurve.getX(), kCurve.getBottom(), kCurve.getRight(), kCurve.getY(), 1.0f);
        Path cp;
        for (int i = 0; i <= 120; ++i)
        {
            const float in = -60.0f + 0.5f * (float) i;
            const float o = Engine::staticGainDb (in, s);
            const float x = curveX (in), y = curveY (o);
            if (i == 0) cp.startNewSubPath (x, y);
            else cp.lineTo (x, y);
        }
        g.setColour (col::amber.withAlpha (0.3f));
        g.strokePath (cp, PathStrokeType (4.0f));
        g.setColour (hoverCurve || dragCurve ? col::amberHi : col::amber);
        g.strokePath (cp, PathStrokeType (1.6f));
        // le seuil sur la courbe
        g.setColour (col::amber.withAlpha (0.35f));
        g.fillRect (curveX (s.thresh) - 0.5f, kCurve.getY(), 1.0f, kCurve.getHeight());
        // le point : le niveau vu par le detecteur
        if (detDb > -60.0f)
        {
            const float x = curveX (detDb), y = curveY (Engine::staticGainDb (detDb, s));
            g.setColour (col::amberHi.withAlpha (0.3f));
            g.fillEllipse (x - 6, y - 6, 12, 12);
            g.setColour (Colours::white);
            g.fillEllipse (x - 2.5f, y - 2.5f, 5, 5);
        }
        text (g, fmt::ratio (s.ratio).replace (" ", ""), kCurve.getRight() - 4, kCurve.getBottom() - 8, 7.5f, 700, col::amberHi, Justification::right, 0.1f);
        if (s.listen) text (g, "SIDECHAIN LISTEN", kHist.getCentreX(), kHist.getCentreY(), 12.0f, 700, col::red, Justification::horizontallyCentred, 0.2f);
    }

    void paintCharHint (Graphics& g)
    {
        const int c = (int) value ("char");
        // les etiquettes du selecteur (le caractere choisi en ambre)
        for (int i = 0; i < CNum; ++i)
        {
            const auto p = charPos (i, 66.0f);
            const float a = degreesToRadians (-135.0f + 270.0f * (float) i / (float) (CNum - 1));
            Justification j = std::sin (a) > 0.3f ? Justification::centredLeft : std::sin (a) < -0.3f ? Justification::right : Justification::horizontallyCentred;
            const float px = p.x + (j == Justification::centredLeft ? -6.0f : j == Justification::right ? 6.0f : 0.0f);
            text (g, charNames()[i], px, p.y, 8.2f, 700, i == c ? col::amberHi : (hoverChar == i ? col::silk : col::dim), j, 0.1f);
        }
        // ce que fait le caractere
        StringArray lines;
        lines.addTokens (charHints()[c], ",", "");
        float y = 528;
        for (auto l : lines)
        {
            text (g, l.trim(), 195, y, 7.6f, 700, col::dim, Justification::horizontallyCentred, 0.12f);
            y += 12;
        }
    }

    // --- la page SIDECHAIN ---
    void paintScEq (Graphics& g)
    {
        const auto s = proc.snapshot();
        const auto r = kScEq.reduced (14, 22).withTrimmedBottom (8);
        auto xOf = [&] (float f) { return r.getX() + r.getWidth() * std::log (f / 20.0f) / std::log (1000.0f); };
        auto yOf = [&] (float db) { return r.getCentreY() - r.getHeight() * 0.5f * jlimit (-1.0f, 1.0f, db / 24.0f); };
        text (g, "WHAT THE DETECTOR HEARS", kScEq.getX() + 14, kScEq.getY() + 12, 7.5f, 700, col::dim, Justification::centredLeft, 0.18f);
        g.setColour (Colour (0x10ffffff));
        for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
            g.fillRect (xOf (f), r.getY(), 1.0f, r.getHeight());
        for (float d : { -12.0f, 0.0f, 12.0f })
        {
            g.fillRect (r.getX(), yOf (d), r.getWidth(), 1.0f);
            text (g, (d > 0 ? "+" : "") + String ((int) d), r.getX() - 2, yOf (d), 6.5f, 700, col::faint, Justification::right, 0.1f);
        }
        for (auto [f, t] : { std::pair<float, const char*> { 50, "50" }, { 100, "100" }, { 200, "200" }, { 500, "500" }, { 1000, "1K" }, { 2000, "2K" }, { 5000, "5K" }, { 10000, "10K" } })
            text (g, t, xOf (f), r.getBottom() + 10, 6.5f, 700, col::faint, Justification::horizontallyCentred, 0.1f);
        // la reponse (les memes filtres que le moteur)
        const double fs = 48000.0;
        Biquad hp, lp, fo;
        hp.setHP (s.schpf, 0.7071, fs);
        lp.setLP (s.sclpf, 0.7071, fs);
        fo.setPeak (s.focusf, 1.2, s.focusg, fs);
        Path p, fill;
        for (int i = 0; i <= 200; ++i)
        {
            const float f = 20.0f * std::pow (1000.0f, (float) i / 200.0f);
            float db = 0;
            if (s.schpf > 20.5f) db += hp.magDb (f, fs);
            if (s.sclpf < 19900.0f) db += lp.magDb (f, fs);
            if (std::abs (s.focusg) > 0.05f) db += fo.magDb (f, fs);
            const float x = xOf (f), y = yOf (db);
            if (i == 0) { p.startNewSubPath (x, y); fill.startNewSubPath (x, yOf (0)); }
            else p.lineTo (x, y);
            fill.lineTo (x, y);
        }
        fill.lineTo (r.getRight(), yOf (0));
        fill.closeSubPath();
        g.setColour (col::amber.withAlpha (0.16f));
        g.fillPath (fill);
        g.setColour (col::amberHi);
        g.strokePath (p, PathStrokeType (1.6f));
        if (s.listen) text (g, "LISTENING", r.getRight() - 4, kScEq.getY() + 12, 8.0f, 700, col::red, Justification::right, 0.2f);
    }
    bool scDrawn = false;
    void paintScStatus (Graphics& g)
    {
        const bool sc = proc.engine.meters.scPresent.load();
        scDrawn = sc;
        const bool ext = value ("extsc") > 0.5f;
        text (g, "SIDECHAIN INPUT", 1105, 646, 7.5f, 700, col::dim, Justification::horizontallyCentred, 0.18f);
        text (g, ext ? (sc ? "IN USE" : "NO SIGNAL ROUTED") : "OFF (INTERNAL)", 1105, 662, 8.5f, 700, ext ? (sc ? col::amberHi : col::red) : col::faint,
              Justification::horizontallyCentred, 0.14f);
    }

    // --- la page DRUM ---
    void paintDrumEq (Graphics& g)
    {
        const auto s = proc.snapshot();
        const auto r = kScEq.reduced (14, 22).withTrimmedBottom (8);
        auto xOf = [&] (float f) { return r.getX() + r.getWidth() * std::log (f / 20.0f) / std::log (1000.0f); };
        auto yOf = [&] (float db) { return r.getCentreY() - r.getHeight() * 0.5f * jlimit (-1.0f, 1.0f, db / 18.0f); };
        text (g, "WHAT DRUM DOES TO THE SOUND", kScEq.getX() + 14, kScEq.getY() + 12, 7.5f, 700, col::dim, Justification::centredLeft, 0.18f);
        g.setColour (Colour (0x10ffffff));
        for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
            g.fillRect (xOf (f), r.getY(), 1.0f, r.getHeight());
        for (float d : { -12.0f, 0.0f, 12.0f })
        {
            g.fillRect (r.getX(), yOf (d), r.getWidth(), 1.0f);
            text (g, (d > 0 ? "+" : "") + String ((int) d), r.getX() - 2, yOf (d), 6.5f, 700, col::faint, Justification::right, 0.1f);
        }
        for (auto [f, t] : { std::pair<float, const char*> { 50, "50" }, { 100, "100" }, { 200, "200" }, { 500, "500" }, { 1000, "1K" }, { 2000, "2K" }, { 5000, "5K" }, { 10000, "10K" } })
            text (g, t, xOf (f), r.getBottom() + 10, 6.5f, 700, col::faint, Justification::horizontallyCentred, 0.1f);
        const bool on = s.drumOn;
        // CRUNCH : la zone saturee, d'autant plus chaude que CRUNCH monte
        if (s.crunch > 0.5f)
        {
            const float x0 = xOf (600.0f);
            g.setGradientFill (ColourGradient (col::red.withAlpha (0.0f), x0 - 30, 0, col::red.withAlpha ((on ? 0.28f : 0.1f) * s.crunch * 0.01f), x0 + 60, 0, false));
            g.fillRect (Rectangle<float> (x0 - 30, r.getY(), r.getRight() - x0 + 30, r.getHeight()));
            text (g, "CRUNCH", r.getRight() - 4, r.getY() + 10, 7.0f, 700, col::red.withAlpha (on ? 0.9f : 0.4f), Justification::right, 0.18f);
        }
        // la reponse : BOOM (le passe-bande ajoute) et DAMPING (memes filtres que le moteur)
        const double fs = 48000.0;
        Biquad bp, lp;
        bp.setBP (s.boomf, Engine::boomQ (s.boomd), fs);
        lp.setLP (s.damp, 0.7071, fs);
        const float gB = 4.0f * s.boom * 0.01f;
        Path p, fill;
        for (int i = 0; i <= 240; ++i)
        {
            const float f = 20.0f * std::pow (1000.0f, (float) i / 240.0f);
            const auto z = std::polar (1.0, -MathConstants<double>::twoPi * f / fs);
            const auto h = ((double) bp.b0 + (double) bp.b2 * z * z) / (1.0 + (double) bp.a1 * z + (double) bp.a2 * z * z);
            float db = s.boom > 0.5f ? (float) (20.0 * std::log10 (jmax (1.0e-6, std::abs (1.0 + (double) gB * h)))) : 0.0f;
            if (s.damp < 19900.0f) db += lp.magDb (f, fs);
            const float x = xOf (f), y = yOf (db);
            if (i == 0) { p.startNewSubPath (x, y); fill.startNewSubPath (x, yOf (0)); }
            else p.lineTo (x, y);
            fill.lineTo (x, y);
        }
        fill.lineTo (r.getRight(), yOf (0));
        fill.closeSubPath();
        g.setColour (col::amber.withAlpha (on ? 0.16f : 0.06f));
        g.fillPath (fill);
        g.setColour (on ? col::amberHi : col::faint);
        g.strokePath (p, PathStrokeType (1.6f));
        if (s.boom > 0.5f)
        {
            const float x = xOf (s.boomf);
            text (g, String (roundToInt (s.boomf)) + " HZ  " + fmt::note (s.boomf), x + 8, yOf (20.0f * std::log10 (1.0f + gB)) + 4, 8.0f, 700,
                  on ? col::amberHi : col::faint, Justification::centredLeft, 0.12f);
        }
        if (! on) text (g, "DRUM OFF", r.getRight() - 4, kScEq.getY() + 12, 8.0f, 700, col::red, Justification::right, 0.2f);
    }
    float trDrawn = 0, trShown = 0, boomShown = 0, boomDrawn = 0;
    void paintDrumMeter (Graphics& g)
    {
        trDrawn = trShown;
        const auto r = kDrumMeter;
        text (g, "TRANSIENT GAIN", r.getX(), r.getY() - 14, 7.5f, 700, col::dim, Justification::centredLeft, 0.18f);
        text (g, (trShown > 0.05f ? "+" : "") + String (trShown, 1) + " dB", r.getRight(), r.getY() - 14, 8.0f, 700, col::amber, Justification::right, 0.12f);
        g.setColour (Colour (0xff060606));
        g.fillRoundedRectangle (r, 3);
        const float cx = r.getCentreX(), w = r.getWidth() * 0.5f * jlimit (-1.0f, 1.0f, trShown / 15.0f);
        g.setColour (trShown >= 0 ? col::amber : Colour (0xff4fa3ff));
        g.fillRoundedRectangle (Rectangle<float> (jmin (cx, cx + w), r.getY() + 2, std::abs (w), r.getHeight() - 4), 2);
        g.setColour (Colour (0x30ffffff));
        g.fillRect (cx - 0.5f, r.getY() - 2, 1.0f, r.getHeight() + 4);
        text (g, "SUSTAIN", r.getX() + 6, r.getBottom() + 11, 7.0f, 700, col::faint, Justification::centredLeft, 0.18f);
        text (g, "ATTACK", r.getRight() - 6, r.getBottom() + 11, 7.0f, 700, col::faint, Justification::right, 0.18f);
    }
    void paintBoomLamp (Graphics& g)
    {
        // la lampe du BOOM : s'allume quand le BOOM sonne
        boomDrawn = boomShown;
        const float b = jlimit (0.0f, 1.0f, boomShown * 4.0f);
        const Point<float> lamp = kBoomLamp;
        g.setColour (Colour (0xff1a0d05));
        g.fillEllipse (lamp.x - 9, lamp.y - 9, 18, 18);
        if (b > 0.01f)
        {
            g.setGradientFill (ColourGradient (col::amberHi.withAlpha (b), lamp.x, lamp.y, col::amber.withAlpha (0.0f), lamp.x + 22 * b + 6, lamp.y, true));
            g.fillEllipse (lamp.x - 30, lamp.y - 30, 60, 60);
        }
        g.setColour (Colour (0x40ffffff));
        g.drawEllipse (lamp.x - 9, lamp.y - 9, 18, 18, 1.0f);
        text (g, "RING", lamp.x, lamp.y + 24, 8.0f, 700, b > 0.05f ? col::amberHi : col::dim, Justification::horizontallyCentred, 0.18f);
    }

    // --- la page MIDI ---
    Rectangle<float> midiRow (int i) const
    {
        const int perCol = 17;
        const float cw = (kMidiList.getWidth() - 36) / 2.0f;
        return { kMidiList.getX() + 12 + (float) (i / perCol) * (cw + 12), kMidiList.getY() + 34 + 23.5f * (float) (i % perCol), cw, 21 };
    }
    int drawnMap = -1, drawnLast = -2, drawnLearning = -2;
    void paintMidi (Graphics& g, Rectangle<float> clip)
    {
        drawnMap = proc.mapVersion.load();
        drawnLearning = proc.learning();
        const auto& ps = proc.params();
        if (clip.intersects (kMidiList))
        {
            text (g, "CONTROL", kMidiList.getX() + 22, kMidiList.getY() + 17, 7.0f, 700, col::faint, Justification::centredLeft, 0.18f);
            text (g, "CONTROL", midiRow (17).getX() + 10, kMidiList.getY() + 17, 7.0f, 700, col::faint, Justification::centredLeft, 0.18f);
            for (int i = 0; i < (int) ps.size(); ++i)
            {
                const auto r = midiRow (i);
                const int k = proc.ccFor (i);
                const bool armed = drawnLearning == i, hot = hoverRow == i;
                const float pulse = armed ? 0.5f + 0.5f * std::sin ((float) tickCount * 0.25f) : 0.0f;
                g.setColour (armed ? col::amber.withAlpha (0.14f + 0.14f * pulse) : (hot ? Colour (0x14ffffff) : Colour (0x08ffffff)));
                g.fillRoundedRectangle (r, 4);
                g.setColour (armed ? col::amber : Colour (0x1cffffff));
                g.drawRoundedRectangle (r.reduced (0.5f), 4, armed ? 1.2f : 0.8f);
                text (g, ps[(size_t) i]->getName (40).toUpperCase(), r.getX() + 10, r.getCentreY(), 8.0f, 700, k >= 0 || armed ? col::silk : col::dim, Justification::centredLeft, 0.1f);
                const String right = armed ? String ("MOVE A CONTROL...") : k >= 0 ? ccName (k) : String ("---");
                text (g, right, r.getRight() - 10, r.getCentreY(), 8.0f, 700, armed ? col::amberHi : (k >= 0 ? col::amber : col::faint), Justification::right, 0.1f);
            }
        }
        const Rectangle<float> side (840, 330, 370, 460);
        if (! clip.intersects (side))
            return;
        bigKey (g, kLearnKey, learnMode ? "LEARN : ON" : "LEARN", learnMode, hoverZone == 30);
        float y = 448;
        for (const char* l : { "1. PRESS LEARN, THEN CLICK A KNOB ON ANY PAGE", "   (OR CLICK A LINE OF THE MIDI MAP).", "2. MOVE A KNOB OR FADER ON YOUR CONTROLLER.",
                               "3. DONE : THE CC NOW DRIVES THAT CONTROL.", "", "IN ABLETON : ON THE MIDI TRACK OF YOUR CONTROLLER,", "SET \"MIDI TO\" TO THE TRACK OF MM-COMP.",
                               "ALL CONTROLS CAN ALSO BE AUTOMATED OR MAPPED", "WITH ABLETON'S OWN MIDI MAP (CMD + M)." })
        {
            text (g, l, 862, y, 7.8f, 700, col::dim, Justification::centredLeft, 0.1f);
            y += 17;
        }
        const int last = proc.lastCc.load();
        drawnLast = last;
        text (g, "LAST MIDI IN", 1020, 640, 7.5f, 700, col::faint, Justification::horizontallyCentred, 0.18f);
        text (g, last < 0 ? String ("---") : ccName (last) + "  =  " + String (proc.lastCcValue.load()), 1020, 658, 10.0f, 700, last < 0 ? col::faint : col::amberHi,
              Justification::horizontallyCentred, 0.12f);
        pillKey (g, kClearAll, "CLEAR ALL", false, col::red, 8.0f, hoverZone == 31);
    }

    // --- une commande ---
    int tickCount = 0;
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
        const bool armed = proc.learning() == c.index && c.index >= 0;
        const int cc = learnMode || armed ? proc.ccFor (c.index) : -1;
        // COLOR ne sert pas en CLEAN
        const bool dimmed = c.pid == "color" && (int) value ("char") == CClean;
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
                const float ly = c.c.y + c.r + 18.0f;
                label (g, c.name, c.c.x, ly, hot ? col::amberHi : (dimmed ? col::faint : col::silk), c.r > 35 ? 9.5f : 8.5f);
                label (g, dimmed ? String ("---") : p->getCurrentValueAsText(), c.c.x, ly + 13, dimmed ? col::faint : col::amber, 8.0f);
                break;
            }
            case Kind::Selector:
            {
                const float idx = (float) roundToInt (v);
                const float a = degreesToRadians (-135.0f + 270.0f * idx / (float) (CNum - 1));
                selectorKnob (g, c.c.x, c.c.y, c.r, a);
                break;
            }
            case Kind::Toggle:
            {
                const auto r = Rectangle<float> (c.c.x - 22, c.c.y - 10, 44, 20);
                toggleSwitch (g, r, v > 0.5f);
                label (g, c.name, c.c.x, r.getBottom() + 12, hot ? col::amberHi : col::silk, 8.5f);
                break;
            }
            case Kind::ChoiceValue:
                pillKey (g, c.hit, c.name, roundToInt (v) == c.value, col::amber, 8.5f, hot);
                break;
        }
        // MIDI LEARN : le reglage arme pulse ; en mode LEARN chaque commande montre son CC
        if (learnMode || armed)
        {
            const auto r = c.kind == Kind::Knob || c.kind == Kind::Selector ? Rectangle<float> (c.c.x - c.r - 6, c.c.y - c.r - 6, 2 * c.r + 12, 2 * c.r + 12)
                                                                             : c.hit.withHeight (c.kind == Kind::Toggle ? 26.0f : c.hit.getHeight());
            const float pulse = armed ? 0.5f + 0.5f * std::sin ((float) tickCount * 0.25f) : 0.0f;
            g.setColour (col::amber.withAlpha (armed ? 0.5f + 0.5f * pulse : (hot ? 0.8f : 0.35f)));
            if (c.kind == Kind::Knob || c.kind == Kind::Selector) g.drawEllipse (r, armed ? 2.4f : 1.4f);
            else g.drawRoundedRectangle (r.expanded (3), 5, armed ? 2.0f : 1.2f);
            if (cc >= 0 && c.kind != Kind::ChoiceValue)
            {
                const String t = "CC " + String (cc % 128);
                const float tw = textWidth (t, 7.0f, 700, 0.1f) + 10;
                const Rectangle<float> tag (c.c.x - tw / 2, r.getY() - 15, tw, 12);
                g.setColour (col::amber);
                g.fillRoundedRectangle (tag, 3);
                text (g, t, tag.getCentreX(), tag.getCentreY(), 7.0f, 700, col::ink, Justification::horizontallyCentred, 0.1f);
            }
        }
    }

    // ---------------------------------------------------------------------------------------------------------
    // Les gestes
    int hover = -1, dragging = -1, hoverZone = 0, hoverChar = -1, hoverRow = -1;
    bool hoverCurve = false, dragCurve = false;
    float dragStart = 0, dragStartY = 0;
    bool learnMode = false;

    int hitTest (Point<float> p) const
    {
        const int pg = page();
        for (int i = (int) ctls.size() - 1; i >= 0; --i)
        {
            const auto& c = ctls[(size_t) i];
            if (c.page != pg) continue;
            if (c.kind == Kind::Knob || c.kind == Kind::Selector)
            {
                if (p.getDistanceFrom (c.c) <= c.r + 8) return i;
            }
            else if (c.hit.contains (p))
                return i;
        }
        return -1;
    }
    int charLabelAt (Point<float> p) const
    {
        if (page() != 0) return -1;
        for (int i = 0; i < CNum; ++i)
        {
            const auto q = charPos (i, 66.0f);
            const float a = degreesToRadians (-135.0f + 270.0f * (float) i / (float) (CNum - 1));
            const float w = textWidth (charNames()[i], 8.2f, 700, 0.1f);
            float x0 = q.x - w / 2;
            if (std::sin (a) > 0.3f) x0 = q.x - 6;
            else if (std::sin (a) < -0.3f) x0 = q.x + 6 - w;
            if (Rectangle<float> (x0 - 3, q.y - 7, w + 6, 14).contains (p)) return i;
        }
        return -1;
    }
    int midiRowAt (Point<float> p) const
    {
        if (page() != 3) return -1;
        for (int i = 0; i < (int) proc.params().size(); ++i)
            if (midiRow (i).contains (p)) return i;
        return -1;
    }
    int zoneAt (Point<float> p) const
    {
        if (Rectangle<float> (476, 17, 30, 24).contains (p)) return 1;
        if (Rectangle<float> (678, 17, 30, 24).contains (p)) return 2;
        if (Rectangle<float> (506, 17, 172, 24).contains (p)) return 3;
        for (int i = 0; i < 4; ++i)
            if (tabRect (i).contains (p)) return 10 + i;
        if (kVuIn.expanded (2).contains (p)) return 20;
        if (kVuOut.expanded (2).contains (p)) return 21;
        if (page() == 3 && kLearnKey.contains (p)) return 30;
        if (page() == 3 && kClearAll.contains (p)) return 31;
        return 0;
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

    void setPage (int pg)
    {
        proc.uiPage = jlimit (0, 3, pg);
        hover = -1;
        repaint();
    }

    void mouseMove (const MouseEvent& e) override
    {
        const auto p = e.position;
        const int h = hitTest (p), z = zoneAt (p), hc = charLabelAt (p), hr = midiRowAt (p);
        const bool hcv = kCurve.contains (p);
        if (h != hover || z != hoverZone || hc != hoverChar || hr != hoverRow || hcv != hoverCurve)
        {
            for (int k : { hover, h })
                if (k >= 0) repaint (ctls[(size_t) k].hit.expanded (16, 12).toNearestInt());
            if (z != hoverZone) repaint();
            if (hc != hoverChar) repaint (Rectangle<int> (64, 330, 262, 270));
            if (hr != hoverRow) repaint (kMidiList.toNearestInt());
            if (hcv != hoverCurve) repaint (kScreen.toNearestInt());
            hover = h;
            hoverZone = z;
            hoverChar = hc;
            hoverRow = hr;
            hoverCurve = hcv;
        }
        setMouseCursor (h >= 0 || z > 0 || hc >= 0 || hr >= 0 || hcv ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    }
    void mouseExit (const MouseEvent&) override
    {
        hover = -1;
        hoverZone = 0;
        hoverChar = -1;
        hoverRow = -1;
        hoverCurve = false;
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
        m.showMenuAsync (menuAt ({ 506, 17, 172, 24 }), [this] (int r) { if (r > 0) { proc.setCurrentProgram (r - 1); repaint(); } });
    }
    void stepPreset (int d)
    {
        const int n = proc.getNumPrograms();
        proc.setCurrentProgram ((proc.getCurrentProgram() + d + n) % n);
        repaint();
    }
    // Le clic droit sur un reglage : MIDI LEARN, oublier son CC, valeur par defaut
    void showMidiMenu (int paramIndex, Rectangle<float> at)
    {
        if (paramIndex < 0) return;
        PopupMenu m;
        m.setLookAndFeel (&look);
        const int k = proc.ccFor (paramIndex);
        m.addSectionHeader (proc.params()[(size_t) paramIndex]->getName (40).toUpperCase());
        m.addItem (1, "MIDI LEARN");
        m.addItem (2, k >= 0 ? "FORGET " + ccName (k) : String ("FORGET MIDI"), k >= 0);
        m.addSeparator();
        m.addItem (3, "DEFAULT VALUE");
        m.showMenuAsync (menuAt (at), [this, paramIndex] (int r) {
            auto* prm = proc.params()[(size_t) paramIndex];
            if (r == 1) proc.learn (paramIndex);
            if (r == 2) proc.unmap (paramIndex);
            if (r == 3) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getDefaultValue()); prm->endChangeGesture(); }
            repaint();
        });
    }

    void mouseDown (const MouseEvent& e) override
    {
        const auto p = e.position;
        const int z = zoneAt (p);
        if (z == 1) { stepPreset (-1); return; }
        if (z == 2) { stepPreset (1); return; }
        if (z == 3) { showPresetMenu(); return; }
        if (z >= 10 && z <= 13) { setPage (z - 10); return; }
        if (z == 20 || z == 21) { proc.vuMode = z - 20; repaint (kVu[1].withHeight (204).toNearestInt()); return; }
        if (z == 30) { learnMode = ! learnMode; if (! learnMode) proc.learn (-1); repaint(); return; }
        if (z == 31) { proc.unmapAll(); repaint(); return; }
        // la page MIDI : une ligne arme son reglage, clic droit l'oublie
        if (const int row = midiRowAt (p); row >= 0)
        {
            if (e.mods.isPopupMenu()) proc.unmap (row);
            else proc.learn (proc.learning() == row ? -1 : row);
            repaint (kMidiList.toNearestInt());
            return;
        }
        // la courbe : tirer horizontalement regle le seuil
        if (kCurve.contains (p) && ! e.mods.isPopupMenu())
        {
            dragCurve = true;
            begin ("thresh");
            setParam ("thresh", jlimit (-60.0f, 0.0f, curveDbAt (p.x)));
            return;
        }
        // les etiquettes du selecteur de caractere
        if (const int c = charLabelAt (p); c >= 0) { begin ("char"); setParam ("char", (float) c); end ("char"); return; }
        const int h = hitTest (p);
        if (h < 0)
            return;
        auto& c = ctls[(size_t) h];
        auto* prm = c.prm;
        if (prm == nullptr)
            return;
        if (e.mods.isPopupMenu()) { showMidiMenu (c.index, c.hit); return; }
        if (learnMode) { proc.learn (proc.learning() == c.index ? -1 : c.index); repaint(); return; }
        if (e.mods.isCommandDown() && c.kind == Kind::Knob)
        {
            begin (c.pid);
            prm->setValueNotifyingHost (prm->getDefaultValue());
            end (c.pid);
            return;
        }
        switch (c.kind)
        {
            case Kind::Toggle:
                begin (c.pid);
                prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f);
                end (c.pid);
                break;
            case Kind::ChoiceValue:
                begin (c.pid);
                setParam (c.pid, (float) c.value);
                end (c.pid);
                break;
            default:
                dragging = h;
                dragStart = prm->getValue();
                dragStartY = p.y;
                begin (c.pid);
                break;
        }
    }

    void mouseDrag (const MouseEvent& e) override
    {
        const auto p = e.position;
        const float fine = e.mods.isShiftDown() ? 0.15f : 1.0f;
        if (dragCurve)
        {
            setParam ("thresh", jlimit (-60.0f, 0.0f, curveDbAt (p.x)));
            return;
        }
        if (dragging < 0)
            return;
        auto& c = ctls[(size_t) dragging];
        if (c.kind == Kind::Selector)
        {
            const float d = (dragStartY - p.y) / 22.0f;
            setParam (c.pid, (float) jlimit (0, CNum - 1, roundToInt (dragStart * (float) (CNum - 1) + d)));
            return;
        }
        const float range = c.r > 35 ? 240.0f : 200.0f;
        setNorm (c.pid, dragStart + (dragStartY - p.y) / range * fine);
    }

    void mouseUp (const MouseEvent&) override
    {
        if (dragCurve) end ("thresh");
        if (dragging >= 0)
        {
            end (ctls[(size_t) dragging].pid);
            repaint (ctls[(size_t) dragging].hit.expanded (16, 12).toNearestInt());
        }
        dragCurve = false;
        dragging = -1;
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        if (learnMode) return;
        const int h = hitTest (e.position);
        if (h < 0) return;
        auto& c = ctls[(size_t) h];
        if (c.kind == Kind::Knob)
            if (auto* prm = c.prm)
            {
                begin (c.pid);
                prm->setValueNotifyingHost (prm->getDefaultValue());
                end (c.pid);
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
            setParam (c.pid, jlimit (0.0f, (float) (CNum - 1), prm->convertFrom0to1 (prm->getValue()) + (d > 0 ? 1.0f : -1.0f)));
            return;
        }
        if (c.kind == Kind::Knob)
            setNorm (c.pid, prm->getValue() + d * (e.mods.isShiftDown() ? 0.02f : 0.08f));
    }

    // ---------------------------------------------------------------------------------------------------------
    // Le tic de la face (60 Hz). Seul ce qui a bouge est redessine : face au repos, plus rien a dessiner.
    String lastCpuText;
    Snapshot drawnSnap;
    int histPerCol = 12;

    void tick (float dt = 1.0f / 60.0f)
    {
        auto& m = proc.engine.meters;
        ++tickCount;
        // la reduction (lissee pour les chiffres et le point)
        const float gr = m.gr.load();
        smoothGr += (gr > smoothGr ? 0.5f : 0.15f) * (gr - smoothGr);
        if (smoothGr < 0.01f) smoothGr = 0;
        // les VU : un ressort amorti (~300 ms, un rien de depassement), butees qui rebondissent
        const float lvl = proc.vuMode.load() == 1 ? m.outRms.load() : m.inRms.load();
        const float tgt[2] = { grPos (gr), vuPos (20.0f * std::log10 (jmax (1.0e-6f, lvl / 0.125893f))) };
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
            if (std::abs (vuNeedle[k] - vuDrawn[k]) > 0.0008f || vuLamp (k) != lampDrawn[k] || (k == 0 && (int) (smoothGr * 10) != (int) (lastGrText * 10)))
                repaint (kVu[k].withHeight (204).toNearestInt());
        }
        lastGrText = smoothGr;
        if (proc.vuMode.load() != vuModeDrawn) repaint (kVu[1].withHeight (204).toNearestInt());
        // l'historique : une colonne = histPerCol points du moteur (64 echantillons chacun), ~3 s a l'ecran
        {
            const double fs = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
            histPerCol = jmax (1, (int) std::lround (fs / 64.0 * 3.0 / kCols));
            auto& f = proc.engine.hist;
            int s1, n1, s2, n2;
            f.prepareToRead (f.getNumReady(), s1, n1, s2, n2);
            bool moved = false;
            auto eat = [&] (const HistPoint& h) {
                colAcc[0] = jmax (colAcc[0], h.inDb);
                colAcc[1] = jmax (colAcc[1], h.outDb);
                colAcc[2] = jmax (colAcc[2], h.grDb);
                if (++colCount >= histPerCol)
                {
                    hist[(size_t) histHead] = { colAcc[0], colAcc[1], colAcc[2] };
                    histHead = (histHead + 1) % kCols;
                    colAcc[0] = colAcc[1] = -100;
                    colAcc[2] = 0;
                    colCount = 0;
                    moved = true;
                }
            };
            for (int i = 0; i < n1; ++i) eat (proc.engine.histData[(size_t) (s1 + i)]);
            for (int i = 0; i < n2; ++i) eat (proc.engine.histData[(size_t) (s2 + i)]);
            f.finishedRead (n1 + n2);
            const float d = m.detDb.load();
            const float nd = d > detDb ? d : detDb + 0.3f * (d - detDb);
            if (std::abs (nd - detDb) > 0.05f) moved = true;
            detDb = nd;
            if (page() == 2)
            {
                const float t = m.transDb.load(), b = m.boomLvl.load();
                trShown = std::abs (t) > std::abs (trShown) ? t : trShown * 0.82f;
                boomShown = b > boomShown ? b : boomShown * 0.85f;
                if (std::abs (trShown - trDrawn) > 0.05f) repaint (kDrumZone.toNearestInt());
                if (std::abs (boomShown - boomDrawn) > 0.004f) repaint (kBoomLampZone.toNearestInt());
            }
            if (moved && (tickCount & 1) == 0) repaint (kScreen.toNearestInt());
        }
        // la charge et la latence, quatre fois par seconde
        if (tickCount % 15 == 0)
        {
            const String s = String (m.cpu.load() * 100.0f, 1);
            if (s != lastCpuText || proc.getLatencySamples() != drawnLatency) { lastCpuText = s; repaint (Rectangle<int> (1040, 12, 190, 34)); }
            if (page() == 1 && m.scPresent.load() != scDrawn) repaint (Rectangle<int> (1000, 630, 210, 50));
        }
        // les reglages qui ont change (automation, preset, souris, MIDI)
        bool any = false;
        const int pg = page();
        for (auto& c : ctls)
            if (c.page == pg && c.prm != nullptr && std::abs (c.prm->getValue() - c.last) > 1.0e-5f)
            {
                repaint (c.hit.expanded (16, 12).toNearestInt());
                any = true;
            }
        const auto s = proc.snapshot();
        if (any || ! same (s, drawnSnap))
        {
            drawnSnap = s;
            repaint (kScreen.toNearestInt());
            if (pg == 0) repaint (Rectangle<int> (64, 330, 262, 270));
            if (pg == 1) { repaint (kScEq.toNearestInt()); repaint (Rectangle<int> (1000, 630, 210, 50)); }
            if (pg == 2) repaint (kScEq.toNearestInt());
            if (pg == 0) repaint (Rectangle<int> (240, 620, 50, 100)); // COLOR suit le caractere
        }
        if (proc.presetName != drawnPreset) repaint (476, 14, 234, 30);
        // MIDI LEARN : le reglage arme pulse, la carte change, le dernier CC
        const int lr = proc.learning();
        if (lr >= 0 || proc.mapVersion.load() != drawnMap || lr != drawnLearning)
        {
            if (lr != drawnLearning || proc.mapVersion.load() != drawnMap) repaint();
            else
            {
                if (pg == 3) repaint (kMidiList.toNearestInt());
                for (auto& c : ctls)
                    if (c.page == pg && c.index == lr) repaint (c.hit.expanded (16, 20).toNearestInt());
            }
            drawnMap = proc.mapVersion.load();
            drawnLearning = lr;
        }
        if (pg == 3 && proc.lastCc.load() != drawnLast) repaint (Rectangle<int> (900, 630, 240, 40));
    }
    float lastGrText = -1;
    static bool same (const Snapshot& a, const Snapshot& b)
    {
        return a.in == b.in && a.thresh == b.thresh && a.ratio == b.ratio && a.attack == b.attack && a.release == b.release && a.knee == b.knee
               && a.range == b.range && a.hold == b.hold && a.makeup == b.makeup && a.mix == b.mix && a.out == b.out && a.color == b.color
               && a.autoRel == b.autoRel && a.autoGain == b.autoGain && a.clip == b.clip && a.character == b.character && a.detect == b.detect
               && a.link == b.link && a.schpf == b.schpf && a.sclpf == b.sclpf && a.focusf == b.focusf && a.focusg == b.focusg && a.look == b.look
               && a.chmode == b.chmode && a.extSc == b.extSc && a.listen == b.listen && a.drumOn == b.drumOn && a.trans == b.trans
               && a.crunch == b.crunch && a.damp == b.damp && a.boom == b.boom && a.boomf == b.boomf && a.boomd == b.boomd;
    }

    Image background;
    float bgScale = 0;
    int bgPage = -1;
    std::unique_ptr<Drawable> wordmark;
    MMCompProcessor& proc;
};

// =================================================================================================================
MMCompEditor::MMCompEditor (MMCompProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    // La taille gardee, lue AVANT setResizeLimits : JUCE y ramene la fenetre (encore 0 x 0) a la taille minimale et
    // resized() l'aurait ecrite comme taille choisie (le plugin s'ouvrait toujours a 50 % ; vu sur MM-DISTO et MM-DELAY,
    // corrige le 2026-12-07)
    const int saved = proc.editorWidth.load();
    face = std::make_unique<Face> (p);
    addAndMakeVisible (*face);
    ++liveEditors;
    setResizable (true, true);
    setResizeLimits (kW * 50 / 100, kH * 50 / 100, kW * 160 / 100, kH * 160 / 100);
    getConstrainer()->setFixedAspectRatio ((double) kW / kH);
    int w = saved > 0 ? saved : kOpenW;
    if (auto* dsp = Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = dsp->userArea;
        w = jmin (w, (int) (area.getWidth() * 0.97), (int) ((area.getHeight() - 40) * kW / kH));
    }
    w = jlimit (kW * 50 / 100, kW * 160 / 100, w);
    setSize (w, w * kH / kW);
    sizeReady = true;
    startTimerHz (60);
}

MMCompEditor::~MMCompEditor()
{
    stopTimer();
    proc.learn (-1);
    face.reset();
    if (--liveEditors == 0)
    {
        for (auto& tf : typefaceSlots())
            tf = nullptr;
        art::release();
    }
}

void MMCompEditor::paint (Graphics& g) { g.fillAll (Colour (0xff070707)); }

void MMCompEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    face->setTransform (AffineTransform::scale (s));
    face->setBounds (0, 0, kW, kH);
    if (sizeReady) // pas pendant la construction (voir le constructeur)
        proc.editorWidth = getWidth();
}

void MMCompEditor::timerCallback() { face->tick(); }

// Le banc : faire tourner la face sans fenetre, regler l'echelle de capture, survoler, passer en mode LEARN
void faceTick (MMCompEditor& e, int n)
{
    for (int i = 0; i < n; ++i)
        e.getFace().tick();
}
void faceSetCaptureScale (MMCompEditor& e, float s) { e.getFace().forcedScale = s; }
void faceHover (MMCompEditor& e, float x, float y)
{
    auto& f = e.getFace();
    f.hover = f.hitTest ({ x, y });
}
void faceLearnMode (MMCompEditor& e, bool on) { e.getFace().learnMode = on; }
} // namespace mmcomp
