#include "PluginEditor.h"

#include <complex>

#include "Art.h"
#include "FontData.h"
#include "Presets.h"

namespace mmverb
{
using namespace juce;

namespace
{
// ---------------------------------------------------------------------------------------------------------------
// Les cotes (les memes que assets/render.py). Reprises de MM-DELAY v2 (Mika, 7 dec : gros knobs lisibles, chaque visuel
// sert a quelque chose) : l'ecran SPACE sur toute la largeur (a gauche la queue, a droite la decroissance par bande),
// deux rangees de sections, chaque knob avec son nom et sa valeur.
const Rectangle<float> kMap { 60, 68, 1160, 200 };
const Rectangle<float> kTail { 84, 104, 692, 148 };  // la queue (le temps)
const Rectangle<float> kEq { 838, 104, 360, 148 };   // la decroissance par bande (la frequence)
const Rectangle<float> kSpace { 60, 292, 270, 240 };
const Rectangle<float> kVerb { 342, 292, 360, 240 };
const Rectangle<float> kChar { 714, 292, 240, 240 };
const Rectangle<float> kOut { 966, 292, 254, 240 };
const Rectangle<float> kBands { 60, 546, 224, 260 };
const Rectangle<float> kWet { 294, 546, 224, 260 };
const Rectangle<float> kMove { 528, 546, 224, 260 };
const Rectangle<float> kShim { 762, 546, 224, 260 };
const Rectangle<float> kDyn { 996, 546, 224, 260 };
const Rectangle<float> kSections[] = { kSpace, kVerb, kChar, kOut, kBands, kWet, kMove, kShim, kDyn };
const Point<float> kSel { 195, 404 };                 // le selecteur d'espace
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
// Mika (7 dec, capture dans Ableton) : "les ecritures un peu trop petites, augmente de 1px voire 2" : tous les petits
// textes de la face gagnent 1,5 unite (les grands titres ne bougent pas)
constexpr float kTextBoost = 1.5f;
Font font (float size, int weight = 700, float tracking = 0.0f)
{
    if (size < 13.0f) size += kTextBoost;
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

// Le temps sur l'axe de la queue : en racine (le pre-delay et les premieres reflexions restent lisibles a cote d'une
// queue de plusieurs secondes)
inline float tailFrac (float t, float span) { return std::sqrt (jlimit (0.0f, 1.0f, t / span)); }
inline float tailTime (float f, float span) { return f * f * span; }
} // namespace


// =================================================================================================================
class Face : public Component, public FileDragAndDropTarget
{
public:
    explicit Face (MMVerbProcessor& p) : proc (p)
    {
        setOpaque (true);
        setLookAndFeel (&look);
        buildControls();
        resolve();
        loadLogo();
    }
    ~Face() override { setLookAndFeel (nullptr); }

    // --- l'IR : un bouton LOAD IR (espace IR) et le glisser-deposer d'un WAV / AIFF n'importe ou sur la face ---
    static constexpr float kIrBtnY = 505;
    Rectangle<float> irButton() const { return { kSpace.getCentreX() - 60, kIrBtnY, 120, 22 }; }
    std::unique_ptr<FileChooser> chooser;
    String irError;
    static bool isAudio (const String& f)
    {
        return File (f).hasFileExtension ("wav;aif;aiff;flac");
    }
    bool isInterestedInFileDrag (const StringArray& files) override
    {
        for (auto& f : files)
            if (isAudio (f)) return true;
        return false;
    }
    void filesDropped (const StringArray& files, int, int) override
    {
        for (auto& f : files)
            if (isAudio (f)) { loadIr (File (f)); return; }
    }
    void loadIr (const File& f)
    {
        irError = {};
        if (! proc.loadIrFile (f, &irError))
        {
            repaint (kSpace.toNearestInt());
            return;
        }
        begin ("space");
        setParam ("space", (float) kIr);
        end ("space");
        repaint();
    }
    void chooseIr()
    {
        chooser = std::make_unique<FileChooser> ("Load an impulse response (WAV / AIFF)",
                                                 proc.irPath.isNotEmpty() ? File (proc.irPath).getParentDirectory() : File::getSpecialLocation (File::userMusicDirectory),
                                                 "*.wav;*.aif;*.aiff;*.flac");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                              [this] (const FileChooser& fc) {
                                  if (fc.getResult().existsAsFile()) loadIr (fc.getResult());
                              });
    }

    // ---------------------------------------------------------------------------------------------------------
    // Les commandes
    enum class Kind { Knob, Selector, Key, ChoiceValue, BoolPill };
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

    bool preSynced() const { return value ("presync") > 0.5f; }
    bool decaySynced() const { return value ("decaysync") > 0.5f; }
    bool isIr() const { return (int) value ("space") == kIr; }
    String decayText() const
    {
        if (decaySynced()) return decayDivNames()[(int) value ("decaydiv")];
        return fmtSeconds (value ("decay"));
    }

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

    String preText() const
    {
        if (preSynced()) return preDivNames()[(int) value ("prediv")];
        const float ms = value ("predelay");
        return String (ms, ms < 10 ? 1 : 0) + " ms";
    }

    void buildControls()
    {
        auto fixed = [] (const char* s) { return [p = String (s)] { return p; }; };
        auto fPct = [] (float v) { return String (roundToInt (v)) + " %"; };
        auto offPct = [] (float v) { return v < 0.5f ? String ("OFF") : String (roundToInt (v)) + " %"; };

        // --- l'espace ---
        {
            Ctl sel { Kind::Selector, fixed ("space"), kSel, kSelR, Rectangle<float> (kSelR * 2 + 16, kSelR * 2 + 16).withCentre (kSel), "SPACE" };
            sel.area = kSpace;
            ctls.push_back (sel);
        }

        // --- la reverbe : DECAY, SIZE, PRE-DELAY ---
        addKnob ([this] { return decaySynced() ? String ("decaydiv") : String ("decay"); }, 432, 404, 52, "DECAY",
                 [this] (float) { return isIr() ? fmtSeconds (proc.irRt.load()) + " IR" : decayText(); }, false, [this] { return isIr(); });
        addPill (Kind::BoolPill, "decaysync", { 392, 507, 80, 20 }, "SYNC", 0, [this] { return isIr(); });
        addKnob (fixed ("size"), 562, 392, 34, "SIZE", fPct, false, [this] { const int sp = (int) value ("space"); return sp == kIr || sp == kReverse; });
        addKnob ([this] { return preSynced() ? String ("prediv") : String ("predelay"); }, 650, 392, 34, "PRE-DELAY", [this] (float) { return preText(); });
        addPill (Kind::BoolPill, "presync", { 604, 300, 90, 24 }, "SYNC");

        // --- le caractere : l'epoque, EARLY, DIFFUSION, BLOOM ---
        for (int i = 0; i < 3; ++i)
            addPill (Kind::ChoiceValue, "era", { 728 + 72.0f * (float) i, 326, 66, 28 }, eraNames()[i], i);
        addKnob (fixed ("early"), 756, 432, 30, "EARLY", fPct, false, [this] { const int sp = (int) value ("space"); return sp == 2 || sp >= kSpring; });
        addKnob (fixed ("diffusion"), 834, 432, 30, "DIFFUSION", fPct, false, [this] { return isIr(); });
        addKnob (fixed ("bloom"), 912, 432, 30, "BLOOM", offPct, false, [this] { return isIr(); });

        // --- la sortie ---
        addKnob (fixed ("mix"), 1040, 404, 46, "MIX", fPct, false, [this] { return value ("wetonly") > 0.5f; });
        addKnob (fixed ("in"), 1168, 368, 24, "INPUT", fmtDb, true);
        addKnob (fixed ("out"), 1168, 458, 24, "OUTPUT", fmtDb, true);
        addPill (Kind::BoolPill, "wetonly", { 1116, 300, 96, 24 }, "WET ONLY");

        // --- la decroissance par bande ---
        addKnob (fixed ("bassmult"), 116, 628, 32, "BASS MULT", [] (float v) { return String (v, 2) + " x"; }, true);
        addKnob (fixed ("xover"), 228, 628, 32, "CROSSOVER", fmtFreq);
        addKnob (fixed ("damp"), 172, 734, 32, "HIGH DAMP", fmtFreq);

        // --- les filtres du wet, la largeur ---
        addKnob (fixed ("lowcut"), 346, 616, 24, "LOW CUT", [] (float v) { return v <= 20.5f ? String ("OFF") : fmtFreq (v); });
        addKnob (fixed ("eqtilt"), 406, 616, 24, "TILT", [] (float v) {
            return std::abs (v) < 0.05f ? String ("FLAT") : (v > 0 ? "BRIGHT +" : "DARK ") + String (v, 1); }, true);
        addKnob (fixed ("highcut"), 466, 616, 24, "HIGH CUT", [] (float v) { return v >= 19900 ? String ("OFF") : fmtFreq (v); });
        addKnob (fixed ("eqfreq"), 346, 726, 24, "BELL FREQ", fmtFreq, false, [this] { return std::abs (value ("eqgain")) < 0.05f; });
        addKnob (fixed ("eqgain"), 406, 726, 24, "BELL", [] (float v) { return std::abs (v) < 0.05f ? String ("OFF") : fmtDb (v); }, true);
        addKnob (fixed ("width"), 466, 726, 24, "WIDTH", fPct);

        // --- le mouvement ---
        addKnob (fixed ("moddepth"), 588, 622, 30, "DEPTH", offPct, false, [this] { const int sp = (int) value ("space"); return sp == kReverse || sp == kIr; });
        addKnob (fixed ("modrate"), 692, 622, 30, "RATE", [] (float v) { return String (v, v < 1 ? 2 : 1) + " Hz"; }, false,
                 [this] { return value ("moddepth") < 0.5f || (int) value ("space") >= kReverse; });
        addKnob (fixed ("drive"), 588, 734, 30, "DRIVE", offPct);
        for (int i = 0; i < 2; ++i)
            addPill (Kind::ChoiceValue, "drivetype", { 650, 712 + 30.0f * (float) i, 80, 24 }, driveNames()[i], i,
                     [this] { return value ("drive") < 0.5f; });

        // --- le shimmer et FREEZE ---
        addKnob (fixed ("shimmer"), 874, 612, 30, "SHIMMER", offPct, false, [this] { return isIr(); });
        for (int i = 0; i < shimNames().size(); ++i)
            addPill (Kind::ChoiceValue, "shimpitch", { 772 + 41.0f * (float) i, 692, 37, 24 }, shimNames()[i], i,
                     [this] { return value ("shimmer") < 0.5f; });
        {
            Ctl c { Kind::Key, fixed ("freeze"), { 832, 748 }, 0, Rectangle<float> (776, 728, 112, 40), "FREEZE" };
            c.area = kShim;
            ctls.push_back (c);
        }

        addKnob (fixed ("blackhole"), 932, 746, 22, "BLACK HOLE", offPct);

        // --- la dynamique ---
        addPill (Kind::BoolPill, "duckext", { 1118, 555, 92, 22 }, "SIDECHAIN", 0, [this] { return value ("duck") < 0.5f; });
        addKnob (fixed ("duck"), 1052, 628, 32, "DUCK", offPct);
        addKnob (fixed ("duckrel"), 1164, 628, 32, "RELEASE", [] (float v) { return String (roundToInt (v)) + " ms"; }, false,
                 [this] { return value ("duck") < 0.5f; });
        addKnob (fixed ("gate"), 1108, 734, 32, "GATE", [] (float v) { return v < 0.5f ? String ("OFF") : String (roundToInt (v)) + " ms"; });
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
        text (g, "MM-VERB", 322, 30, 19, 600, col::silk, Justification::centredLeft, 0.14f);
        text (g, "FIRMWARE V.2.1 / 2026", 1226, 37, 7.0f, 700, col::faint, Justification::right, 0.18f);

        sectionTitle (g, kSpace, "SPACE");
        sectionTitle (g, kVerb, "REVERB");
        sectionTitle (g, kChar, "CHARACTER");
        sectionTitle (g, kOut, "OUTPUT");
        sectionTitle (g, kBands, "DECAY BANDS");
        sectionTitle (g, kWet, "WET EQ");
        sectionTitle (g, kMove, "MOVEMENT + DRIVE");
        sectionTitle (g, kShim, "SHIMMER");
        sectionTitle (g, kDyn, "DYNAMICS");
        text (g, "INTERVAL", kShim.getX() + 16, 682, 7.5f, 700, col::dim, Justification::centredLeft, 0.18f);

        // graduations autour des knobs
        for (auto& c : ctls)
            if (c.kind == Kind::Knob)
                knobScale (g, c.c.x, c.c.y, c.r, c.centre, c.r >= 38 ? 10 : 8);
        // les traits du selecteur d'espace
        for (int i = 0; i < spaceNames().size(); ++i)
        {
            const auto tk0 = spacePos (i, kSelR + 5), tk1 = spacePos (i, kSelR + 11);
            g.setColour (Colour (0xff8e887e));
            g.drawLine (tk0.x, tk0.y, tk1.x, tk1.y, 1.4f);
        }
        // l'ecran : les titres des deux traces, le filet entre les deux ; l'aide sous l'ecran
        text (g, "REVERB TAIL", kMap.getX() + 18, 86, 9.0f, 700, col::dim, Justification::centredLeft, 0.22f);
        text (g, "DECAY BANDS", kEq.getX() - 10, 86, 9.0f, 700, col::dim, Justification::centredLeft, 0.22f);
        g.setColour (Colour (0x14ffffff));
        g.fillRect (kEq.getX() - 26, kMap.getY() + 14, 1.0f, kMap.getHeight() - 28);
        {
            float x = 66;
            auto part = [&] (const String& s, Colour c) {
                text (g, s, x, 280, 8.0f, 700, c, Justification::centredLeft, 0.14f);
                x += textWidth (s, 8.0f, 700, 0.14f) + 4;
            };
            part ("DRAG THE HANDLES:", col::dim);
            part ("PRE-DELAY, DECAY", col::silk);
            part ("   DRAG THE DOTS:", col::dim);
            part ("LOW, MID, HIGH DECAY", col::silk);
            part ("   DOUBLE-CLICK THE SCREEN:", col::dim);
            part ("FREEZE", col::silk);
            part ("   DOUBLE-CLICK A KNOB:", col::dim);
            part ("RESET", col::silk);
        }
    }

    // l'angle d'une position du selecteur d'espace (8 positions sur 280 degres)
    static float spaceAngle (float i) { return degreesToRadians (-140.0f + 280.0f * i / (float) (spaceNames().size() - 1)); }
    Point<float> spacePos (int i, float rad) const
    {
        const float a = spaceAngle ((float) i);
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
        if (clip.intersects (kSpace)) paintSpace (g);
        if (clip.intersects (kChar)) paintEra (g);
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
        text (g, "CPU " + String (cpu * 100.0f, 1) + " %", 1226, 23, 7.5f, 700, col::dim, Justification::right, 0.14f);
    }

    // --- l'ecran : la queue -------------------------------------------------------------------------------
    Snapshot snap() const
    {
        Snapshot s;
        proc.fillSnapshot (s);
        return s;
    }
    float span = 3.0f, spanTarget = 3.0f;
    float spanFor (const Snapshot& s) const
    {
        const float pre = Engine::preDelayMs (s) * 0.001f;
        if (s.space == kReverse) return jlimit (0.3f, 34.0f, (pre + jlimit (0.1f, kMaxReverse, s.decay)) * 1.15f + 0.05f);
        const float tail = s.gate > 0.5f ? jmin (s.decay, s.gate * 0.001f + 0.15f) : s.decay;
        return jlimit (0.3f, 34.0f, (pre + tail) * 1.12f + 0.05f);
    }
    float xOfT (float t) const { return kTail.getX() + 22 + (kTail.getWidth() - 30) * tailFrac (t, span); }
    float tOfX (float x) const { return tailTime (jlimit (0.0f, 1.0f, (x - kTail.getX() - 22) / (kTail.getWidth() - 30)), span); }
    float yOfDb (float db) const { return kTail.getY() + 6 + (kTail.getHeight() - 12) * jlimit (0.0f, 1.0f, -db / 66.0f); }
    // l'attaque de la queue : plus lente avec BLOOM et dans les grands espaces
    static float attackOf (const Snapshot& s) { return 0.006f + s.bloom * 0.01f * 0.30f * jmin (1.0f, s.decay) + (s.space == 4 || s.space == 5 ? 0.02f : 0.0f); }
    // le niveau theorique de la queue (dB, 0 = le niveau du coup) au temps t apres le coup
    static float tailDb (const Snapshot& s, float t, bool frozen)
    {
        const float pre = Engine::preDelayMs (s) * 0.001f;
        const float u = t - pre;
        if (u <= 0) return -120.0f;
        if (s.space == kReverse)
        {
            // l'inversion : la queue monte jusqu'a sa longueur, puis coupe net
            const float len = jlimit (0.1f, kMaxReverse, s.decay);
            if (u > len) return -120.0f;
            return -6.0f + 20.0f * 1.6f * std::log10 (jmax (1.0e-3f, u / len));
        }
        const float ta = attackOf (s);
        const float rise = 20.0f * std::log10 (jmax (1.0e-4f, 1.0f - std::exp (-u / ta)));
        float db = -6.0f + rise - (frozen ? 0.0f : 60.0f * u / jmax (0.05f, s.decay));
        if (s.gate > 0.5f && u > s.gate * 0.001f) db -= (u - s.gate * 0.001f) * 1600.0f;
        return db;
    }

    // Le temps ecoule depuis le dernier coup de l'entree (en secondes), -1 s'il n'y en a pas eu
    float playTime() const
    {
        const auto& m = proc.engine.meters;
        if (m.onsetCount.load() <= 0) return -1.0f;
        const double fs = jmax (1000.0, m.sampleRate.load());
        const int64_t now = m.envWritten.load (std::memory_order_acquire) * Meters::kEnvStep;
        return jmax (0.0f, (float) ((double) (now - m.onsetAt.load()) / fs));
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

    void paintMap (Graphics& g)
    {
        const auto s = snap();
        const auto& m = proc.engine.meters;
        const float frz = m.freeze.load();
        const bool frozen = frz > 0.5f;
        const float preS = m.preMs.load() * 0.001f;
        chipRow (g, kMap.getX() + 134, 86,
                 { { "", spaceNames()[s.space] }, { s.space == kReverse ? "LENGTH" : "DECAY",
                     s.blackhole > 0.5f ? String ("BLACK HOLE") : frozen ? String ("INFINITE")
                            : s.decaysync ? decayDivNames()[s.decaydiv] + " = " + fmtSeconds (s.space == kReverse ? jmin (kMaxReverse, s.decay) : s.decay).toUpperCase()
                                          : fmtSeconds (s.space == kReverse ? jmin (kMaxReverse, s.decay) : s.decay).toUpperCase() },
                   { "PRE", preText().toUpperCase() }, { "SIZE", String (roundToInt (s.size)) + " %" } },
                 col::amberHi);

        // --- la queue ---
        {
            Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (kTail.expanded (4, 0).toNearestInt());
            // la grille : -12 / -24 / -36 / -48 / -60 dB, et le temps (racine)
            for (int d = 0; d <= 60; d += 12)
            {
                const float y = yOfDb ((float) -d);
                g.setColour (Colour (d == 60 ? 0x1cffffff : 0x0bffffff));
                g.fillRect (kTail.getX() + 18, y, kTail.getWidth() - 18, 1.0f);
                text (g, d == 0 ? String ("0 DB") : String (-d), kTail.getX() + 2, y, 7.0f, 700, col::faint.brighter (0.3f));
            }
            const float marks[] = { 0.01f, 0.025f, 0.05f, 0.1f, 0.25f, 0.5f, 1, 2, 3, 5, 10, 15, 20, 30 };
            float lastX = -100;
            for (float t : marks)
            {
                if (t > span * 0.98f) break;
                const float x = xOfT (t);
                if (x - lastX < 34) continue;
                lastX = x;
                g.setColour (Colour (0x0dffffff));
                g.fillRect (x, kTail.getY(), 1.0f, kTail.getHeight());
                text (g, t < 1.0f ? String (roundToInt (t * 1000)) + " MS" : String (roundToInt (t)) + " S", x + 3, kTail.getBottom() - 6, 7.0f, 700,
                      col::faint.brighter (0.3f));
            }
            // le pre-delay : la zone vide avant la reverbe
            const float x0 = xOfT (0), xp = xOfT (preS);
            g.setColour (Colour (0x0affffff));
            g.fillRect (x0, kTail.getY(), xp - x0, kTail.getHeight());
            // le coup (DRY)
            const float playT = playTime();
            const float flash = playT >= 0 ? jlimit (0.0f, 1.0f, 1.0f - playT / 0.35f) : 0.0f;
            g.setColour (col::silk.withAlpha (0.10f + 0.25f * flash));
            g.fillRoundedRectangle (x0 - 5, yOfDb (0) - 2, 10, yOfDb (-66) - yOfDb (0) + 4, 4);
            g.setColour (col::silk.withAlpha (0.6f + 0.4f * flash));
            g.fillRoundedRectangle (x0 - 1.5f, yOfDb (0), 3, yOfDb (-66) - yOfDb (0), 1.5f);

            // la queue calculee : remplie et tracee
            Path fill, line;
            const int steps = 220;
            bool started = false;
            for (int k = 0; k <= steps; ++k)
            {
                const float t = tailTime ((float) k / (float) steps, span);
                if (t < preS) continue;
                const float db = jmax (-66.0f, tailDb (s, t, frozen));
                const float x = xOfT (t), y = yOfDb (db);
                if (! started)
                {
                    fill.startNewSubPath (x, yOfDb (-66));
                    line.startNewSubPath (x, y);
                    started = true;
                }
                else
                    line.lineTo (x, y);
                fill.lineTo (x, y);
            }
            if (started)
            {
                fill.lineTo (kTail.getRight(), yOfDb (-66));
                fill.closeSubPath();
                g.setGradientFill (ColourGradient (col::amber.withAlpha (0.30f), 0, kTail.getY(), col::amber.withAlpha (0.03f), 0, kTail.getBottom(), false));
                g.fillPath (fill);
                g.setColour (col::amber.withAlpha (0.9f));
                g.strokePath (line, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
            }
            // les reflexions precoces
            if (s.early > 0.5f)
            {
                std::vector<EarlyTap> taps;
                Engine::earlyTaps (s.space, s.size * 0.01f, taps);
                for (auto& e : taps)
                {
                    const float t = preS + e.ms * 0.001f;
                    const float db = 20.0f * std::log10 (jmax (1.0e-4f, std::abs (e.gain) * s.early * 0.01f * 0.5f));
                    const float x = xOfT (t) + (e.side == 0 ? -0.8f : 0.8f), y = yOfDb (db);
                    const float fl = playT >= t ? jlimit (0.0f, 1.0f, 1.0f - (playT - t) / 0.3f) : 0.0f;
                    g.setColour ((e.side == 0 ? col::amberHi : col::silk).withAlpha (0.55f + 0.45f * fl));
                    g.fillRect (x - 0.8f, y, 1.6f, yOfDb (-66) - y);
                    g.fillEllipse (x - 2.2f, y - 2.2f, 4.4f, 4.4f);
                }
            }
            // le vrai signal : l'enveloppe du wet depuis le dernier coup, par rapport au niveau du coup
            if (playT >= 0 && playT < span + 0.6f)
            {
                const double fs = jmax (1000.0, m.sampleRate.load());
                const int64_t w = m.envWritten.load (std::memory_order_acquire);
                const int64_t at = m.onsetAt.load() / Meters::kEnvStep;
                const float ref = jmax (1.0e-4f, m.onsetLevel.load());
                // une valeur par 2 unites de largeur (la plus forte du paquet), lissee en dB : une trace lisible
                const int nb = (int) ((kTail.getWidth() - 30) / 2.0f);
                std::vector<float> bucket ((size_t) nb + 1, -1.0f);
                const int64_t n = jmin ((int64_t) Meters::kEnvSize - 8, w - at);
                for (int64_t k = 0; k < n; ++k)
                {
                    const auto idx = (size_t) ((at + k) & (Meters::kEnvSize - 1));
                    const float e = jmax (m.envL[idx].load (std::memory_order_relaxed), m.envR[idx].load (std::memory_order_relaxed));
                    const float t = (float) ((double) (k * Meters::kEnvStep) / fs);
                    if (t > span) break;
                    const int b = jlimit (0, nb, (int) (tailFrac (t, span) * (float) nb));
                    bucket[(size_t) b] = jmax (bucket[(size_t) b], e);
                }
                Path live;
                bool st = false;
                float sm = -66.0f;
                for (int b = 0; b <= nb; ++b)
                {
                    if (bucket[(size_t) b] < 0) continue;
                    const float db = jlimit (-66.0f, 0.0f, 20.0f * std::log10 (jmax (1.0e-6f, bucket[(size_t) b] / ref)));
                    sm = st ? sm + 0.35f * (db - sm) : db;
                    const float x = kTail.getX() + 22 + (kTail.getWidth() - 30) * (float) b / (float) nb, y = yOfDb (sm);
                    if (! st) { live.startNewSubPath (x, yOfDb (-66)); st = true; }
                    live.lineTo (x, y);
                }
                if (st)
                {
                    const float fade = jlimit (0.0f, 1.0f, (span + 0.6f - playT) / 0.6f);
                    Path lf (live);
                    lf.lineTo (live.getCurrentPosition().x, yOfDb (-66));
                    lf.closeSubPath();
                    g.setColour (Colours::white.withAlpha (0.08f * fade));
                    g.fillPath (lf);
                    g.setColour (Colours::white.withAlpha (0.7f * fade));
                    g.strokePath (live, PathStrokeType (1.4f, PathStrokeType::curved, PathStrokeType::rounded));
                    const auto end = live.getCurrentPosition();
                    const bool before = end.x > kTail.getRight() - 80;
                    text (g, "YOUR SIGNAL", before ? end.x - 6 : end.x + 6, before ? jmin (end.y, yOfDb (-54)) - 10 : end.y, 7.5f, 700,
                          Colours::white.withAlpha (0.6f * fade), before ? Justification::right : Justification::centredLeft, 0.18f);
                }
            }
            // les poignees : PRE-DELAY (en haut), DECAY (sur la ligne de -60 dB)
            {
                const bool hot = dragHandle == 1 || hoverHandle == 1;
                const float x = xp, y = kTail.getY() + 2;
                g.setColour (hot ? col::amberHi : col::amber.withAlpha (0.85f));
                g.fillRoundedRectangle (x - 6, y, 12, 16, 3);
                g.setColour (col::screen);
                for (int j = 0; j < 3; ++j) g.fillRect (x - 3.0f, y + 4.5f + 3.0f * (float) j, 6.0f, 1.0f);
                text (g, "PRE " + preText().toUpperCase(), x + 11, y + 8, hot ? 10.0f : 8.0f, 700, hot ? col::amberHi : col::silk, Justification::centredLeft, 0.1f);
            }
            if (! frozen)
            {
                const bool hot = dragHandle == 2 || hoverHandle == 2;
                const float x = decayHandleX (s), y = yOfDb (-60) - 8;
                g.setColour (hot ? col::amberHi : col::amber.withAlpha (0.85f));
                g.fillRoundedRectangle (x - 6, y, 12, 16, 3);
                g.setColour (col::screen);
                for (int j = 0; j < 3; ++j) g.fillRect (x - 3.0f, y + 4.5f + 3.0f * (float) j, 6.0f, 1.0f);
                const String t = "DECAY " + fmtSeconds (s.decay).toUpperCase();
                const bool right = x + 12 + textWidth (t, 10, 700, 0.1f) < kTail.getRight();
                text (g, t, right ? x + 11 : x - 11, y - 9, hot ? 10.0f : 8.0f, 700, hot ? col::amberHi : col::dim,
                      right ? Justification::centredLeft : Justification::right, 0.1f);
            }
            if (s.gate > 0.5f)
            {
                const float x = xOfT (preS + s.gate * 0.001f);
                g.setColour (col::red.withAlpha (0.6f));
                g.fillRect (x, kTail.getY() + 22, 1.0f, kTail.getHeight() - 30);
                text (g, "GATE", x + 4, kTail.getY() + 28, 7.5f, 700, col::red, Justification::centredLeft, 0.2f);
            }
            if (frz > 0.01f)
            {
                g.setColour (Colour (0xff5fb4ff).withAlpha (0.08f * frz));
                g.fillRect (kTail);
                text (g, "FREEZE", kTail.getRight() - 8, kTail.getY() + 12, 10.0f, 700, Colour (0xff8cc8ff).withAlpha (frz), Justification::right, 0.3f);
            }
        }

        // --- la decroissance par bande ---
        paintEq (g, s);
    }

    // l'axe des frequences (20 Hz a 20 kHz, log) et des temps (log, de DECAY / 8 a DECAY x 5)
    float xOfF (float f) const { return kEq.getX() + kEq.getWidth() * std::log (jlimit (20.0f, 20000.0f, f) / 20.0f) / std::log (1000.0f); }
    float fOfX (float x) const { return 20.0f * std::pow (1000.0f, jlimit (0.0f, 1.0f, (x - kEq.getX()) / kEq.getWidth())); }
    float eqTop = 10, eqBot = 0.3f;
    float yOfRt (float rt) const
    {
        const float k = std::log (jlimit (eqBot, eqTop, rt) / eqBot) / std::log (eqTop / eqBot);
        return kEq.getBottom() - 14 - (kEq.getHeight() - 22) * k;
    }
    float rtOfY (float y) const
    {
        const float k = jlimit (0.0f, 1.0f, (kEq.getBottom() - 14 - y) / (kEq.getHeight() - 22));
        return eqBot * std::pow (eqTop / eqBot, k);
    }
    Point<float> lowDot (const Snapshot& s) const { return { xOfF (s.xover), yOfRt (Engine::decayAt (s, jmax (25.0f, s.xover * 0.25f))) }; }
    Point<float> midDot (const Snapshot& s) const
    {
        const float f = std::sqrt (jmax (s.xover * 2.0f, 200.0f) * jmin (s.damp * 0.5f, 5000.0f));
        return { xOfF (f), yOfRt (Engine::decayAt (s, f)) };
    }
    Point<float> highDot (const Snapshot& s) const { return { xOfF (s.damp), yOfRt (Engine::decayAt (s, s.damp)) }; }

    void paintEq (Graphics& g, const Snapshot& s)
    {
        // l'echelle suit DECAY (la courbe reste au milieu de l'ecran)
        eqTop = s.decay * 5.0f;
        eqBot = s.decay / 8.0f;
        const float lo = Engine::decayAt (s, 60), mi = Engine::decayAt (s, 1000), hi = Engine::decayAt (s, 8000);
        chipRow (g, kEq.getX() + 92, 86, { { "LOW", fmtSeconds (lo).toUpperCase() }, { "MID", fmtSeconds (mi).toUpperCase() }, { "HIGH", fmtSeconds (hi).toUpperCase() } }, col::silk);
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (kEq.expanded (4, 0).toNearestInt());
        for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const float x = xOfF (f);
            g.setColour (Colour (0x0dffffff));
            g.fillRect (x, kEq.getY(), 1.0f, kEq.getHeight() - 14);
            text (g, f >= 1000 ? String (roundToInt (f / 1000)) + "K" : String (roundToInt (f)), x, kEq.getBottom() - 5, 7.0f, 700, col::faint.brighter (0.3f),
                  Justification::horizontallyCentred);
        }
        {
            const float y = yOfRt (s.decay);
            g.setColour (Colour (0x16ffffff));
            g.fillRect (kEq.getX(), y, kEq.getWidth(), 1.0f);
        }
        // les filtres du wet : ce qui est coupe
        if (s.lowcut > 20.5f)
        {
            const float x = xOfF (s.lowcut);
            g.setColour (Colour (0x80000000));
            g.fillRect (kEq.getX(), kEq.getY(), x - kEq.getX(), kEq.getHeight() - 14);
            g.setColour (Colour (0x30ffffff));
            g.fillRect (x, kEq.getY(), 1.0f, kEq.getHeight() - 14);
            text (g, "LOW CUT", x - 4, kEq.getY() + 8, 7.0f, 700, col::dim, Justification::right, 0.14f);
        }
        if (s.highcut < 19900.0f)
        {
            const float x = xOfF (s.highcut);
            g.setColour (Colour (0x80000000));
            g.fillRect (x, kEq.getY(), kEq.getRight() - x, kEq.getHeight() - 14);
            g.setColour (Colour (0x30ffffff));
            g.fillRect (x, kEq.getY(), 1.0f, kEq.getHeight() - 14);
            const bool left = x > kEq.getRight() - 50;
            text (g, "HIGH CUT", left ? x - 4 : x + 4, kEq.getY() + 8, 7.0f, 700, col::dim, left ? Justification::right : Justification::centredLeft, 0.14f);
        }
        // la courbe
        Path p, f;
        const float yb = kEq.getBottom() - 14;
        for (int k = 0; k <= 120; ++k)
        {
            const float fr = 20.0f * std::pow (1000.0f, (float) k / 120.0f);
            const float x = xOfF (fr), y = yOfRt (Engine::decayAt (s, fr));
            if (k == 0) { p.startNewSubPath (x, y); f.startNewSubPath (x, yb); }
            else p.lineTo (x, y);
            f.lineTo (x, y);
        }
        f.lineTo (kEq.getRight(), yb);
        f.closeSubPath();
        g.setGradientFill (ColourGradient (col::amber.withAlpha (0.28f), 0, kEq.getY(), col::amber.withAlpha (0.03f), 0, yb, false));
        g.fillPath (f);
        g.setColour (col::amber);
        g.strokePath (p, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
        // les trois points
        auto dot = [&] (Point<float> d, int id, const String& name) {
            const bool hot = dragDot == id || hoverDot == id;
            g.setColour (col::amber.withAlpha (hot ? 0.35f : 0.18f));
            g.fillEllipse (d.x - 9, d.y - 9, 18, 18);
            g.setColour (hot ? Colours::white : col::amberHi);
            g.fillEllipse (d.x - 4.5f, d.y - 4.5f, 9, 9);
            g.setColour (col::screen);
            g.fillEllipse (d.x - 1.6f, d.y - 1.6f, 3.2f, 3.2f);
            text (g, name, d.x, d.y - 15, 7.5f, 700, hot ? col::amberHi : col::dim, Justification::horizontallyCentred, 0.18f);
        };
        dot (lowDot (s), 1, "LOW");
        dot (midDot (s), 2, "MID");
        dot (highDot (s), 3, "HIGH");
    }

    // --- l'espace : les noms autour du selecteur et ce qu'il fait ------------------------------------------
    void paintSpace (Graphics& g)
    {
        const int e = (int) value ("space");
        for (int i = 0; i < spaceNames().size(); ++i)
        {
            const auto p = spacePos (i, kSelR + 24);
            const float a = spaceAngle ((float) i);
            Justification j = std::sin (a) > 0.3f ? Justification::centredLeft : std::sin (a) < -0.3f ? Justification::right : Justification::horizontallyCentred;
            const float px = p.x + (j == Justification::centredLeft ? -6.0f : j == Justification::right ? 6.0f : 0.0f);
            text (g, spaceNames()[i], px, p.y, 9.0f, 700, i == e ? col::amberHi : (hoverSpace == i ? col::silk : col::dim), j, 0.1f);
        }
        if (e == kIr)
        {
            const String what = irError.isNotEmpty() ? irError
                              : proc.irName.isNotEmpty() ? proc.irName.toUpperCase() + "  " + String (proc.irSeconds.load(), 1) + " S"
                                                         : String ("NO IR YET: LOAD ONE OR DROP A WAV HERE");
            wrapped (g, what, kSpace.getCentreX(), 482, 8.0f, proc.irName.isNotEmpty() && irError.isEmpty() ? col::amber : col::dim, kSpace.getWidth() - 36, 13);
            pillKey (g, irButton(), "LOAD IR", false, col::amber, 9.5f, hoverIrBtn);
        }
        else
            wrapped (g, spaceHints()[e], kSpace.getCentreX(), 494, 8.0f, col::dim, kSpace.getWidth() - 36, 13);
    }

    void paintEra (Graphics& g)
    {
        text (g, eraHints()[(int) value ("era")], kChar.getCentreX(), 368, 7.5f, 700, col::dim, Justification::horizontallyCentred, 0.12f);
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
                knobBig (g, c.c.x, c.c.y, c.r, nv);
                // autour de DECAY : les secondes, ou les mesures quand il suit le tempo
                if (c.name == "DECAY")
                {
                    auto at = [&] (float n01, const String& t) {
                        const float a = knobAngle (n01);
                        text (g, t, c.c.x + 72 * std::sin (a), c.c.y - 72 * std::cos (a), 8.5f, 700, col::dim, Justification::horizontallyCentred);
                    };
                    if (decaySynced())
                    {
                        static const char* sh[] = { "1/4", "1/2", "1", "2", "4", "8" };
                        for (int k = 0; k < decayDivNames().size(); ++k) at (p->convertTo0to1 ((float) k), sh[k]);
                    }
                    else
                        for (float sec : { 0.1f, 0.5f, 1.0f, 2.5f, 5.0f, 10.0f, 30.0f })
                            at (p->convertTo0to1 (sec), sec < 1.0f ? String (sec, 1) : String (roundToInt (sec)));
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
                // le nom, puis la valeur (toujours lisible)
                const float big = c.r >= 44 ? 1.0f : 0.0f;
                const float ly = c.c.y + c.r + (c.name == "DECAY" ? 24.0f : 16.0f);
                label (g, c.name, c.c.x, ly, hot ? col::amberHi : (dimmed ? col::faint : col::silk), c.r >= 38 ? 10.5f : 9.5f);
                if (c.fmt)
                    text (g, c.fmt (v).toUpperCase(), c.c.x, ly + 13 + 2 * big, c.r >= 44 ? 10.5f : 8.5f, 700,
                          dimmed ? col::faint : (hot ? col::amberHi : col::amber.withAlpha (0.85f)), Justification::horizontallyCentred, 0.1f);
                break;
            }
            case Kind::Selector:
            {
                const float a = spaceAngle ((float) roundToInt (v));
                selectorKnob (g, c.c.x, c.c.y, c.r, a);
                break;
            }
            case Kind::Key:
            {
                // FREEZE : une grosse touche qui s'allume en bleu glace (la queue tient sans fin)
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
                g.fillRoundedRectangle (r.getX() + 10, r.getY() + 5, r.getWidth() - 20, 2.5f, 1.2f);
                g.setColour (on ? Colour (0x40000000) : Colour (0x18ffffff));
                g.drawRoundedRectangle (r.reduced (0.5f), 7, 1.0f);
                text (g, "FREEZE", r.getCentreX(), r.getCentreY() + 2, 11.5f, 700, on ? Colour (0xff06223a) : col::silk, Justification::horizontallyCentred, 0.14f);
                label (g, "INFINITE TAIL", r.getCentreX(), r.getBottom() + 15, on ? ice : col::dim, 8.5f);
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
                lcdPill (g, c.hit, c.name, on && ! dimmed, c.hit.getWidth() < 50 ? 9.0f : 10.5f, hot);
                break;
            }
        }
    }

    // ---------------------------------------------------------------------------------------------------------
    // Les gestes
    bool hoverIrBtn = false;
    int hover = -1, dragging = -1, hoverZone = 0, hoverSpace = -1, hoverHandle = 0, dragHandle = 0, hoverDot = 0, dragDot = 0;
    float dragStart = 0, dragStartY = 0;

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
            else if (c.hit.contains (p))
                return i;
        }
        return -1;
    }
    int spaceLabelAt (Point<float> p) const
    {
        for (int i = 0; i < spaceNames().size(); ++i)
        {
            const auto q = spacePos (i, kSelR + 24);
            const float a = spaceAngle ((float) i);
            const float w = textWidth (spaceNames()[i], 9.0f, 700, 0.1f);
            float x0 = q.x - w / 2;
            if (std::sin (a) > 0.3f) x0 = q.x - 6;
            else if (std::sin (a) < -0.3f) x0 = q.x + 6 - w;
            if (Rectangle<float> (x0 - 4, q.y - 8, w + 8, 16).contains (p)) return i;
        }
        return -1;
    }
    float decayHandleX (const Snapshot& s) const
    {
        return jmin (kTail.getRight() - 8, xOfT (proc.engine.meters.preMs.load() * 0.001f + s.decay));
    }
    int handleAt (Point<float> p) const
    {
        if (! kTail.expanded (0, 4).contains (p)) return 0;
        const auto s = snap();
        const float xp = xOfT (proc.engine.meters.preMs.load() * 0.001f);
        if (std::abs (p.x - xp) < 9 && p.y < kTail.getY() + 24) return 1;
        if (proc.engine.meters.freeze.load() < 0.5f && std::abs (p.x - decayHandleX (s)) < 9 && std::abs (p.y - yOfDb (-60)) < 16) return 2;
        return 0;
    }
    int dotAt (Point<float> p) const
    {
        if (! kEq.expanded (6).contains (p)) return 0;
        const auto s = snap();
        const Point<float> d[] = { lowDot (s), midDot (s), highDot (s) };
        for (int k = 0; k < 3; ++k)
            if (p.getDistanceFrom (d[k]) < 12) return k + 1;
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

    void mouseMove (const MouseEvent& e) override
    {
        const auto p = e.position;
        const int h = hitTest (p);
        int z = 0;
        if (kPreset.withWidth (30).contains (p)) z = 1;
        else if (kPreset.withTrimmedLeft (kPreset.getWidth() - 30).contains (p)) z = 2;
        else if (kPreset.contains (p)) z = 3;
        const bool hb = (int) value ("space") == kIr && irButton().expanded (4).contains (p);
        if (hb != hoverIrBtn) { hoverIrBtn = hb; repaint (irButton().expanded (6).toNearestInt()); }
        const int hs = kSpace.contains (p) ? spaceLabelAt (p) : -1;
        const int hh = handleAt (p), hd = dotAt (p);
        if (h != hover || z != hoverZone || hs != hoverSpace || hh != hoverHandle || hd != hoverDot)
        {
            for (int k : { hover, h })
                if (k >= 0) repaint (ctls[(size_t) k].hit.expanded (14, 34).toNearestInt());
            if (z != hoverZone) repaint (kPreset.expanded (4).toNearestInt());
            if (hs != hoverSpace) repaint (kSpace.toNearestInt());
            if (hh != hoverHandle || hd != hoverDot) repaint (kMap.toNearestInt());
            hover = h;
            hoverZone = z;
            hoverSpace = hs;
            hoverHandle = hh;
            hoverDot = hd;
        }
        setMouseCursor (h >= 0 || z > 0 || hs >= 0 || hh > 0 || hd > 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    }
    void mouseExit (const MouseEvent&) override
    {
        hoverZone = hoverHandle = hoverDot = 0;
        hover = hoverSpace = -1;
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

    String handlePid (int h) const
    {
        if (h == 1) return preSynced() ? String ("prediv") : String ("predelay");
        return decaySynced() ? String ("decaydiv") : String ("decay");
    }
    void dragHandleTo (int h, float x)
    {
        const float t = tOfX (jlimit (xOfT (0), kTail.getRight() - 6, x));
        if (h == 1)
        {
            if (preSynced())
            {
                const double beat = 60.0 / jlimit (20.0, 400.0, proc.hostBpm.load());
                int best = 0;
                double bd = 1e9;
                for (int i = 0; i < preDivNames().size(); ++i)
                {
                    const double d = std::abs (preDivBeats (i) * beat - t);
                    if (d < bd) { bd = d; best = i; }
                }
                setParam ("prediv", (float) best);
            }
            else
                setParam ("predelay", jlimit (0.0f, kMaxPreMs, t * 1000.0f));
        }
        else if (decaySynced())
        {
            const float want = t - proc.engine.meters.preMs.load() * 0.001f;
            int best = 0;
            float bd = 1e9f;
            for (int i = 0; i < decayDivNames().size(); ++i)
            {
                const float d = std::abs (std::log (Engine::syncedDecay (i, proc.hostBpm.load()) / jmax (0.05f, want)));
                if (d < bd) { bd = d; best = i; }
            }
            setParam ("decaydiv", (float) best);
        }
        else
            setParam ("decay", jlimit (0.1f, kMaxDecay, t - proc.engine.meters.preMs.load() * 0.001f));
    }
    StringArray dotPids (int d) const
    {
        if (d == 1) return { "xover", "bassmult" };
        if (d == 2) return { "decay" };
        return { "damp" };
    }
    void dragDotTo (int d, Point<float> p)
    {
        const auto s = snap();
        if (d == 1)
        {
            setParam ("xover", jlimit (50.0f, 2000.0f, fOfX (p.x)));
            // la hauteur : le temps voulu dans le grave, BASS MULT = ce temps / DECAY (approche : au point LOW)
            const float want = rtOfY (p.y);
            const float now = Engine::decayAt (s, jmax (25.0f, s.xover * 0.25f));
            setParam ("bassmult", jlimit (0.25f, 4.0f, s.bassmult * want / jmax (0.01f, now)));
        }
        else if (d == 2)
            setParam ("decay", jlimit (0.1f, kMaxDecay, dragStart * std::pow (2.0f, (dragStartY - p.y) / 40.0f)));
        else
            setParam ("damp", jlimit (1000.0f, 20000.0f, fOfX (p.x)));
    }

    void mouseDown (const MouseEvent& e) override
    {
        const auto p = e.position;
        if (hoverZone == 1) { stepPreset (-1); return; }
        if (hoverZone == 2) { stepPreset (1); return; }
        if (hoverZone == 3) { showPresetMenu(); return; }
        if (const int h = handleAt (p); h > 0)
        {
            dragHandle = h;
            begin (handlePid (h));
            return;
        }
        if (const int d = dotAt (p); d > 0)
        {
            dragDot = d;
            dragStart = value ("decay");
            dragStartY = p.y;
            for (auto& pid : dotPids (d)) begin (pid);
            return;
        }
        if ((int) value ("space") == kIr && irButton().expanded (4).contains (p)) { chooseIr(); return; }
        if (kSpace.contains (p))
            if (const int s = spaceLabelAt (p); s >= 0) { begin ("space"); setParam ("space", (float) s); end ("space"); return; }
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
            case Kind::Key:
            case Kind::BoolPill:
                begin (pid);
                prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f);
                end (pid);
                break;
            case Kind::ChoiceValue:
                if (c.dim && c.dim()) break;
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
        if (dragHandle > 0) { dragHandleTo (dragHandle, p.x); return; }
        if (dragDot > 0) { dragDotTo (dragDot, p); return; }
        if (dragging < 0)
            return;
        auto& c = ctls[(size_t) dragging];
        const String pid = c.pid();
        if (c.kind == Kind::Selector)
        {
            const int n = spaceNames().size();
            const float d = (dragStartY - p.y) / 22.0f;
            setParam (pid, (float) jlimit (0, n - 1, roundToInt (dragStart * (float) (n - 1) + d)));
            return;
        }
        setNorm (pid, dragStart + (dragStartY - p.y) / 220.0f * fine);
    }

    void mouseUp (const MouseEvent&) override
    {
        if (dragHandle > 0) end (handlePid (dragHandle));
        if (dragDot > 0)
            for (auto& pid : dotPids (dragDot)) end (pid);
        if (dragging >= 0)
        {
            end (ctls[(size_t) dragging].pid());
            repaint (ctls[(size_t) dragging].hit.expanded (14, 34).toNearestInt());
        }
        dragHandle = dragDot = 0;
        dragging = -1;
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        if (kMap.contains (e.position) && handleAt (e.position) == 0 && dotAt (e.position) == 0)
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
            setParam (c.pid(), jlimit (0.0f, (float) (spaceNames().size() - 1), prm->convertFrom0to1 (prm->getValue()) + (d > 0 ? 1.0f : -1.0f)));
            return;
        }
        if (c.kind == Kind::Knob)
            setNorm (c.pid(), prm->getValue() + d * (e.mods.isShiftDown() ? 0.02f : 0.08f));
    }

    // ---------------------------------------------------------------------------------------------------------
    // Le tic de la face (60 Hz). Seul ce qui bouge est redessine.
    int tickCount = 0;
    String lastCpuText;
    bool lastSync = false, lastDecaySync = false;
    int lastIrCount = 0;
    int lastOnset = -1;
    float drawnBpm = -1;
    bool drawnPlaying = false;
    float mapSig = -1;
    bool live = false;

    void tick (float dt = 1.0f / 60.0f)
    {
        auto& m = proc.engine.meters;
        ++tickCount;
        // SYNC change ce que pilote le knob de pre-delay
        const bool s = preSynced(), ds = decaySynced();
        if (s != lastSync || ds != lastDecaySync)
        {
            lastSync = s;
            lastDecaySync = ds;
            resolve();
            repaint (kVerb.toNearestInt());
        }
        const auto sn = snap();
        spanTarget = spanFor (sn);
        span += (spanTarget - span) * jmin (1.0f, dt * 6.0f);
        if (std::abs (spanTarget - span) < 0.001f) span = spanTarget;
        float sig = span * 7.0f + m.preMs.load() * 0.013f + m.freeze.load() * 3.0f;
        for (const char* k : { "space", "decay", "size", "early", "bloom", "bassmult", "xover", "damp", "lowcut", "highcut", "gate", "presync", "prediv", "predelay", "decaysync", "decaydiv" })
            sig += value (k) * (float) (k[0] + 3 * k[1]);
        sig += (float) proc.hostBpm.load() * 0.01f * (decaySynced() ? 1.0f : 0.0f);
        if (const int ic = proc.irCount.load(); ic != lastIrCount)
        {
            lastIrCount = ic;
            repaint();
        }
        const int on = m.onsetCount.load();
        const float playT = playTime();
        const bool lit = playT >= 0 && playT < span + 0.7f;
        // la trace du vrai signal : 30 images par seconde suffisent
        if (std::abs (sig - mapSig) > 1.0e-4f || on != lastOnset || (lit && (tickCount & 1) == 0) || live != lit)
        {
            mapSig = sig;
            lastOnset = on;
            repaint (kMap.toNearestInt());
        }
        live = lit;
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
        for (auto& c : ctls)
            if (c.prm != nullptr && std::abs (c.prm->getValue() - c.last) > 1.0e-5f)
            {
                repaint ((c.area.isEmpty() ? c.hit.expanded (14, 34) : c.area).toNearestInt());
                if (c.pid() == "space") repaint (); // des commandes grisees dans plusieurs sections
            }
        if (proc.presetName != drawnPreset) repaint (kPreset.expanded (4).toNearestInt());
    }

    Image background;
    float bgScale = 0;
    std::unique_ptr<Drawable> wordmark;
    MMVerbProcessor& proc;
};

// =================================================================================================================
MMVerbEditor::MMVerbEditor (MMVerbProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    // La taille gardee, lue AVANT setResizeLimits : JUCE y ramene la fenetre (encore 0 x 0) a la taille minimale et
    // resized() l'aurait ecrite comme taille choisie (le bogue de MM-DISTO / MM-DELAY, corrige le 7 dec)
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

// Le coin de redimensionnement de JUCE dessine des traits sur le bois : on le garde (il sert) mais invisible
void MMVerbEditor::hideCorner()
{
    if (resizableCorner != nullptr)
        resizableCorner->setAlpha (0.0f);
}

MMVerbEditor::~MMVerbEditor()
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

void MMVerbEditor::paint (Graphics& g) { g.fillAll (Colour (0xff070707)); }

void MMVerbEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    face->setTransform (AffineTransform::scale (s));
    face->setBounds (0, 0, kW, kH);
    if (sizeReady) // pas pendant la construction (voir plus haut)
        proc.editorWidth = getWidth();
    hideCorner();
}

void MMVerbEditor::timerCallback() { face->tick(); }

// Le banc : faire tourner la face sans fenetre et regler l'echelle de capture
void faceTick (MMVerbEditor& e, int n)
{
    for (int i = 0; i < n; ++i)
        e.getFace().tick();
}
void faceSetCaptureScale (MMVerbEditor& e, float s) { e.getFace().forcedScale = s; }
void faceHover (MMVerbEditor& e, float x, float y)
{
    auto& f = e.getFace();
    f.hover = f.hitTest ({ x, y });
    f.hoverHandle = f.handleAt ({ x, y });
    f.hoverDot = f.dotAt ({ x, y });
}
} // namespace mmverb
