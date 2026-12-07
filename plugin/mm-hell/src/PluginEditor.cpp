// MM-HELL v2.0 : la face. Voir PluginEditor.h.
#include "PluginEditor.h"

#include "Art.h"
#include "FontData.h"

#include <map>

#include <juce_dsp/juce_dsp.h>

namespace mmhell {
using namespace juce;

namespace {
// ---------------------------------------------------------------------------------------------------------------
// Les cotes (les memes que assets/render.py)
const Rectangle<float> kMap{60, 68, 1160, 190};
const Rectangle<float> kPlot{112, 98, 1084, 140}; // le trace de la SPIRAL MAP
const Rectangle<float> kDelay{60, 282, 330, 240};
const Rectangle<float> kShifter{402, 282, 476, 240};
const Rectangle<float> kOutput{890, 282, 330, 240};
const Rectangle<float> kLoop{60, 536, 330, 270};
const Rectangle<float> kLfo{402, 536, 476, 270};
const Rectangle<float> kDyn{890, 536, 330, 270};
const Rectangle<float> kScope{418, 572, 216, 98};
const Rectangle<float> kSections[] = {kDelay, kShifter, kOutput, kLoop, kLfo, kDyn};
const Rectangle<float> kPreset{430, 10, 380, 38};
const Rectangle<float> kTempo{826, 17, 170, 24};
const Rectangle<float> kHeaderLive{820, 8, 410, 44};
constexpr int K = 14; // les repetitions montrees

namespace col {
const Colour silk(0xffd9d3c7), dim(0xff8e887e), faint(0xff4a4640), ink(0xff0b0a09);
const Colour amber(0xffff7a1a), amberHi(0xffffb25a), red(0xffe2412a), screen(0xff030303), cream(0xffe9dcc0);
const Colour ice(0xff7cc4ff);
} // namespace col

// ---------------------------------------------------------------------------------------------------------------
// Polices (SF Pro Display, celles du site) : gardees tant qu'une fenetre est ouverte (un Typeface statique detruit
// apres le registre de JUCE plante l'hote a la sortie, voir MM-DECKS)
std::array<Typeface::Ptr, 3>& typefaceSlots() {
    static std::array<Typeface::Ptr, 3> tf;
    return tf;
}
Typeface::Ptr typeface(int weight) {
    auto& tf = typefaceSlots();
    const auto i = static_cast<size_t>(weight >= 700 ? 2 : weight >= 600 ? 1 : 0);
    if (tf[i] == nullptr) {
        if (i == 2) tf[i] = Typeface::createSystemTypefaceFor(FontData::SFProDisplayBold_otf, FontData::SFProDisplayBold_otfSize);
        if (i == 1) tf[i] = Typeface::createSystemTypefaceFor(FontData::SFProDisplaySemibold_otf, FontData::SFProDisplaySemibold_otfSize);
        if (i == 0) tf[i] = Typeface::createSystemTypefaceFor(FontData::SFProDisplayMedium_otf, FontData::SFProDisplayMedium_otfSize);
    }
    return tf[i];
}
// Les petits textes grossis (Mika, 7 dec : "les ecritures sont vraiment tres petites") : +32 % a 7 pt, rien a 13 pt et plus
float textScale(float size) { return size * (1.0f + 0.32f * jlimit(0.0f, 1.0f, (13.0f - size) / 6.0f)); }
Font font(float size, int weight = 700, float tracking = 0.0f) { return Font(FontOptions(typeface(weight)).withHeight(textScale(size))).withExtraKerningFactor(tracking); }
float textWidth(const String& s, float size, int weight, float tracking = 0.0f) {
    GlyphArrangement ga;
    ga.addLineOfText(font(size, weight, tracking), s, 0, 0);
    return ga.getBoundingBox(0, -1, true).getWidth();
}
// Un texte centre verticalement sur cy
void say(Graphics& g, const String& s, float x, float cy, float size, int weight, Colour c, Justification just = Justification::centredLeft, float tracking = 0.0f) {
    const Font f = font(size, weight, tracking);
    GlyphArrangement ga;
    ga.addLineOfText(f, s, 0, 0);
    const float w = ga.getBoundingBox(0, -1, true).getWidth();
    float x0 = x;
    if (just.testFlags(Justification::horizontallyCentred)) x0 = x - w / 2;
    if (just.testFlags(Justification::right)) x0 = x - w;
    const float base = cy + f.getAscent() * 0.36f;
    Path p;
    ga.createPath(p);
    g.setColour(c);
    g.fillPath(p, AffineTransform::translation(x0, base));
}
void label(Graphics& g, const String& s, float cx, float cy, Colour c = col::silk, float size = 9.5f) { say(g, s, cx, cy, size, 700, c, Justification::horizontallyCentred, 0.16f); }

float gS = 2.0f; // pixels par unite logique pour les images (fixe avant chaque dessin)

// ---------------------------------------------------------------------------------------------------------------
// Les knobs Moog (k1, rendu de MM-DECKS) ; le selecteur (sel)
void knobShadow(Graphics& g, float cx, float cy, float r) {
    const float rr = r * 1.24f, sx = cx + r * 0.06f, sy = cy + r * 0.16f;
    ColourGradient grad(Colour(0xb0000000), sx, sy, Colour(0x00000000), sx + rr, sy, true);
    grad.addColour(0.7, Colour(0x60000000));
    g.setGradientFill(grad);
    g.fillEllipse(sx - rr, sy - rr, 2 * rr, 2 * rr);
}
inline float knobAngle(float v) { return MathConstants<float>::pi * (-0.75f + 1.5f * v); }
void knobBig(Graphics& g, float cx, float cy, float r, float v) {
    knobShadow(g, cx, cy, r);
    art::drawRotated(g, "k1.png", cx, cy, 288.0f * r / 120.0f, 142.1f, 143.5f, knobAngle(v) - degreesToRadians(30.3f), gS);
}
// Les graduations serigraphiees autour d'un knob
void knobScale(Graphics& g, float cx, float cy, float r, bool centre, int n = 10) {
    for (int i = 0; i <= n; ++i) {
        const float a = MathConstants<float>::pi * (-0.75f + 1.5f * static_cast<float>(i) / static_cast<float>(n));
        const bool ends = i == 0 || i == n, major = ends || (centre && i * 2 == n);
        const float r0 = r + 4.0f, r1 = r + (major ? 10.0f : 7.0f);
        g.setColour(major ? Colour(0xffb9b3a8) : Colour(0xff6d6860));
        g.drawLine(cx + r0 * std::sin(a), cy - r0 * std::cos(a), cx + r1 * std::sin(a), cy - r1 * std::cos(a), major ? 1.5f : 1.1f);
    }
}
// L'anneau d'une modulation autour d'un knob (de v0 a v1, 0..1)
void ring(Graphics& g, float cx, float cy, float r, float v0, float v1, Colour c = col::amber) {
    if (std::abs(v1 - v0) < 0.003f) return;
    const float rr = r + 6.0f;
    Path p;
    p.addCentredArc(cx, cy, rr, rr, 0, knobAngle(jmin(v0, v1)), knobAngle(jmax(v0, v1)), true);
    g.setColour(c.withAlpha(0.25f));
    g.strokePath(p, PathStrokeType(5.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour(c);
    g.strokePath(p, PathStrokeType(2.0f, PathStrokeType::curved, PathStrokeType::rounded));
}

// Une touche pilule a LED (comme MM-ARP)
void pillKey(Graphics& g, Rectangle<float> r, const String& s, bool on, float size = 9.0f, bool hover = false) {
    const float rad = r.getHeight() * 0.5f;
    g.setColour(Colour(0x55000000));
    g.fillRoundedRectangle(r.translated(0, 1.5f).expanded(0.5f), rad);
    g.setGradientFill(ColourGradient(Colour(hover ? 0xff34312d : 0xff2a2724), r.getX(), r.getY(), Colour(0xff141311), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle(r, rad);
    g.setColour(Colour(0x1effffff));
    g.drawRoundedRectangle(r.reduced(0.5f), rad, 0.8f);
    const float lx = r.getX() + rad * 0.9f, ly = r.getCentreY();
    if (on) {
        g.setColour(col::amber.withAlpha(0.25f));
        g.fillEllipse(lx - 5, ly - 5, 10, 10);
        g.setColour(col::amber);
        g.fillEllipse(lx - 2.4f, ly - 2.4f, 4.8f, 4.8f);
        g.setColour(Colours::white.withAlpha(0.6f));
        g.fillEllipse(lx - 1.0f, ly - 1.6f, 1.8f, 1.4f);
    } else {
        g.setColour(Colour(0xff0d0c0b));
        g.fillEllipse(lx - 2.4f, ly - 2.4f, 4.8f, 4.8f);
    }
    say(g, s, r.getCentreX() + rad * 0.35f, r.getCentreY(), size, 700, on ? col::silk : col::dim, Justification::horizontallyCentred, 0.12f);
}
// Une case d'ecran (texte ambre sur noir)
void lcdPill(Graphics& g, Rectangle<float> r, const String& s, bool on, float size = 8.5f, bool hover = false) {
    g.setColour(Colour(0xff050505));
    g.fillRoundedRectangle(r, 3);
    g.setColour(on ? col::amber.withAlpha(0.18f) : (hover ? Colour(0x16ffffff) : Colour(0x0affffff)));
    g.fillRoundedRectangle(r, 3);
    g.setColour(on ? col::amber : Colour(0x30ffffff));
    g.drawRoundedRectangle(r.reduced(0.5f), 3, on ? 1.2f : 0.8f);
    say(g, s, r.getCentreX(), r.getCentreY(), size, 700, on ? col::amberHi : col::dim, Justification::horizontallyCentred, 0.1f);
}
// L'inverseur a levier de MM-ARP ; sa LED a droite quand il est leve
void toggleSwitch(Graphics& g, Rectangle<float> r, bool on) {
    art::draw(g, "toggle-body.png", r, gS);
    art::draw(g, on ? "toggle-lever-on.png" : "toggle-lever-off.png", r, gS);
    const float lx = r.getRight() + 6, ly = r.getCentreY();
    g.setColour(on ? col::amber.withAlpha(0.25f) : Colours::transparentBlack);
    g.fillEllipse(lx - 5, ly - 5, 10, 10);
    g.setColour(on ? col::amber : Colour(0xff0d0c0b));
    g.fillEllipse(lx - 2.3f, ly - 2.3f, 4.6f, 4.6f);
}
// La forme d'onde du LFO dessinee dans r
Path shapePath(int shape, Rectangle<float> r) {
    Path p;
    const float x0 = r.getX(), w = r.getWidth(), cy = r.getCentreY(), h = r.getHeight() * 0.5f;
    if (shape == 0)
        for (int i = 0; i <= 32; ++i) {
            const float t = static_cast<float>(i) / 32.0f, y = cy - h * std::sin(t * MathConstants<float>::twoPi);
            if (i == 0) p.startNewSubPath(x0, y); else p.lineTo(x0 + w * t, y);
        }
    else if (shape == 1) {
        p.startNewSubPath(x0, cy + h);
        p.lineTo(x0 + w * 0.5f, cy - h);
        p.lineTo(x0 + w * 0.5f, cy + h);
        p.lineTo(x0 + w, cy - h);
    } else if (shape == 2) {
        p.startNewSubPath(x0, cy);
        p.lineTo(x0, cy - h);
        p.lineTo(x0 + w * 0.5f, cy - h);
        p.lineTo(x0 + w * 0.5f, cy + h);
        p.lineTo(x0 + w, cy + h);
        p.lineTo(x0 + w, cy);
    } else {
        const float lv[] = {0.3f, -0.8f, 0.9f, -0.2f, 0.5f, -0.6f};
        p.startNewSubPath(x0, cy - h * lv[0]);
        for (int i = 0; i < 6; ++i) {
            p.lineTo(x0 + w * static_cast<float>(i) / 6.0f, cy - h * lv[i]);
            p.lineTo(x0 + w * static_cast<float>(i + 1) / 6.0f, cy - h * lv[i]);
        }
    }
    return p;
}

// Les menus deroulants aux couleurs de la face
struct MenuLook : public LookAndFeel_V4 {
    MenuLook() {
        setColour(PopupMenu::backgroundColourId, Colour(0xff121110));
        setColour(PopupMenu::textColourId, col::silk);
        setColour(PopupMenu::headerTextColourId, col::dim);
        setColour(PopupMenu::highlightedBackgroundColourId, col::amber.withAlpha(0.22f));
        setColour(PopupMenu::highlightedTextColourId, col::amberHi);
    }
    Font getPopupMenuFont() override { return font(14.0f, 700, 0.06f); }
    void drawPopupMenuBackground(Graphics& g, int w, int h) override {
        g.fillAll(findColour(PopupMenu::backgroundColourId));
        g.setColour(Colour(0x30ffffff));
        g.drawRect(0, 0, w, h, 1);
    }
};

String S(const std::string& s) { return String(s); }
// Une frequence courte pour une echelle : "30", "1.2K"
String shortHz(double hz) {
    const double a = std::fabs(hz);
    return a >= 1000 ? String(a / 1000, a >= 9950 ? 0 : 1) + "K" : String(roundToInt(a));
}
} // namespace

// =================================================================================================================
class Face : public Component {
public:
    explicit Face(MMHellProcessor& p) : proc(p) {
        setOpaque(true);
        setLookAndFeel(&look);
        buildControls();
        resolve();
        loadLogo();
        scopeHist.fill(0.0f);
    }
    ~Face() override { setLookAndFeel(nullptr); }

    // ---------------------------------------------------------------------------------------------------------
    enum class Kind { Knob, Toggle, Key, ChoiceValue, BoolPill, Shape };
    struct Ctl {
        Kind kind;
        std::function<String()> pid;
        Point<float> c;
        float r = 0;
        Rectangle<float> hit;
        String name;
        int value = 0;
        std::function<String(float)> fmt;
        bool centre = false;
        String lo, hi; // les mots aux bouts de course
        RangedAudioParameter* prm = nullptr;
        float last = -1.0f;
        std::function<bool()> dim;
        Rectangle<float> area;
    };
    std::vector<Ctl> ctls;
    MenuLook look;

    float value(const String& id) const { return proc.apvts.getRawParameterValue(id)->load(); }
    bool on(const char* id) const { return value(id) >= 0.5f; }
    int ix(const char* id) const { return roundToInt(value(id)); }
    RangedAudioParameter* param(const String& id) const { return proc.apvts.getParameter(id); }

    static Rectangle<float> sectionOf(Point<float> p) {
        for (auto& s : kSections)
            if (s.contains(p)) return s;
        return {};
    }
    Ctl& addKnob(std::function<String()> pid, float cx, float cy, float r, const String& name, std::function<String(float)> fmt, bool centre = false,
                 const String& lo = {}, const String& hi = {}, std::function<bool()> dim = {}) {
        Ctl c{Kind::Knob, std::move(pid), {cx, cy}, r, Rectangle<float>(cx - r - 6, cy - r - 6, 2 * r + 12, 2 * r + 12), name, 0, std::move(fmt), centre, lo, hi};
        c.dim = std::move(dim);
        c.area = sectionOf(c.c);
        ctls.push_back(std::move(c));
        return ctls.back();
    }
    void addPill(Kind k, const String& id, Rectangle<float> r, const String& name, int v = 0, std::function<bool()> dim = {}) {
        Ctl c{k, [p = id] { return p; }, r.getCentre(), 0, r, name, v};
        c.dim = std::move(dim);
        c.area = sectionOf(c.c);
        ctls.push_back(std::move(c));
    }
    void addToggle(const String& id, Point<float> centre, const String& name) {
        Ctl c{Kind::Toggle, [p = id] { return p; }, centre, 0, Rectangle<float>(66, 30).withCentre(centre), name};
        c.area = sectionOf(c.c);
        ctls.push_back(std::move(c));
    }

    static auto fixed(const char* s) {
        return [p = String(s)] { return p; };
    }
    std::function<String(float)> txt(std::string (*f)(double)) {
        return [f](float v) { return S(f(static_cast<double>(v))); };
    }

    void buildControls() {
        namespace t = mmhell::text;
        // --- DELAY ---
        addPill(Kind::BoolPill, pid::sync, {200, 289, 78, 24}, "SYNC");
        addPill(Kind::BoolPill, pid::cross, {284, 289, 78, 24}, "CROSS");
        addKnob([this] { return String(on(pid::sync) ? pid::note : pid::time); }, 140, 372, 42, "TIME", [this](float) { return timeText(); });
        addKnob(fixed(pid::feedback), 300, 372, 42, "FEEDBACK", txt(t::percent), false, "0", "100");
        // --- FREQUENCY SHIFTER ---
        for (int i = 0; i < 4; ++i) addPill(Kind::ChoiceValue, pid::range, {600 + 56.0f * static_cast<float>(i), 289, 52, 22}, mmhell::kRangeNames[i], i);
        addKnob(fixed(pid::shift), 640, 404, 56, "SHIFT", [this](float v) { return S(t::shift(v, ix(pid::range))); }, true);
        addKnob(fixed(pid::sideband), 474, 350, 28, "SIDEBAND", txt(t::sideband), true, "DOWN", "UP");
        addKnob(fixed(pid::phase), 474, 452, 28, "PHASE", txt(t::phase), false, String::fromUTF8("0\xC2\xB0"), String::fromUTF8("360\xC2\xB0"));
        addKnob(fixed(pid::spread), 806, 350, 28, "SPREAD", txt(t::percent), false, "0", "FULL");
        addToggle(pid::antiRefl, {800, 446}, "ANTI REFL");
        // --- OUTPUT ---
        addKnob(fixed(pid::mix), 975, 386, 46, "MIX", txt(t::mix), false, "DRY", "WET");
        addKnob(fixed(pid::in), 1104, 350, 24, "INPUT", txt(t::db), true);
        addKnob(fixed(pid::out), 1176, 350, 24, "OUTPUT", txt(t::db), true);
        {
            Ctl c{Kind::Key, fixed(pid::freeze), {1140, 450}, 0, Rectangle<float>(1084, 428, 112, 42), "FREEZE"};
            c.area = kOutput;
            ctls.push_back(c);
        }
        // --- IN THE LOOP ---
        addKnob(fixed(pid::hp), 140, 616, 34, "HIGH-PASS", txt(t::hp), false, "OFF", "4K");
        addKnob(fixed(pid::lp), 300, 616, 34, "LOW-PASS", txt(t::lp), false, "300", "OFF");
        addKnob(fixed(pid::smear), 140, 730, 34, "SMEAR", txt(t::percent), false, "0", "FULL");
        addKnob(fixed(pid::drive), 300, 730, 34, "DRIVE", txt(t::percent), false, "CLEAN", "HOT");
        // --- LFO ---
        for (int i = 0; i < 4; ++i) addPill(Kind::Shape, pid::lfoShape, {418 + 55.0f * static_cast<float>(i), 682, 50, 30}, mmhell::kShapeNames[i], i);
        addKnob([this] { return String(on(pid::lfoSync) ? pid::lfoNote : pid::lfoRate); }, 706, 614, 32, "RATE",
                [this](float v) { return on(pid::lfoSync) ? String(mmhell::kLfoNoteNames[jlimit(0, mmhell::kLfoNotes - 1, roundToInt(v))]) : S(t::lfoRate(v)); });
        addKnob(fixed(pid::lfoAmt), 818, 614, 32, "AMOUNT", txt(t::bipolar), true, "-", "+");
        addPill(Kind::BoolPill, pid::lfoSync, {662, 686, 88, 24}, "SYNC");
        addPill(Kind::BoolPill, pid::lfoStereo, {774, 686, 88, 24}, "STEREO");
        for (int i = 0; i < 4; ++i) addPill(Kind::ChoiceValue, pid::lfoTarget, {478 + 96.0f * static_cast<float>(i), 744, 90, 26}, mmhell::kTargetNames[i], i);
        // --- DYNAMICS ---
        addKnob(fixed(pid::duck), 970, 616, 34, "DUCK", txt(t::percent), false, "OFF", "FULL");
        addKnob(fixed(pid::duckRel), 1140, 616, 34, "RELEASE", txt(t::ms), false, "20", "2K", [this] { return value(pid::duck) < 0.005f; });
        addKnob(fixed(pid::env), 970, 730, 34, "ENV > SHIFT", txt(t::bipolar), true, "-", "+");
        addKnob(fixed(pid::width), 1140, 730, 34, "WIDTH", txt(t::width), true, "MONO", "200");
    }

    void resolve() {
        for (auto& c : ctls) {
            c.prm = param(c.pid());
            c.last = -1.0f;
        }
    }

    void loadLogo() {
        for (int i = 0; i < ArtData::namedResourceListSize; ++i)
            if (String(ArtData::originalFilenames[i]) == "wordmark.svg") {
                int size = 0;
                if (auto* data = ArtData::getNamedResource(ArtData::namedResourceList[i], size)) wordmark = Drawable::createFromImageData(data, static_cast<size_t>(size));
            }
    }

    String timeText() const {
        const auto p = proc.patch();
        if (p.sync) return mmhell::kNoteNames[jlimit(0, mmhell::kNotes - 1, p.note)];
        return S(mmhell::text::time(p.time));
    }

    // ---------------------------------------------------------------------------------------------------------
    float currentScale() const {
        const float t = std::sqrt(std::abs(getTransform().getDeterminant()));
        float disp = 1.0f;
        if (auto* top = getTopLevelComponent())
            if (auto* peer = top->getPeer()) disp = static_cast<float>(peer->getPlatformScaleFactor());
        if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay()) disp = jmax(disp, static_cast<float>(d->scale));
        return jmax(0.25f, t * disp * forcedScale);
    }
    float forcedScale = 1.0f;

    static void sectionTitle(Graphics& g, Rectangle<float> r, const String& s) { say(g, s, r.getX() + 16, r.getY() + 18, 11, 700, col::amberHi, Justification::centredLeft, 0.16f); }

    void renderBackground() {
        bgScale = currentScale();
        background = Image(Image::RGB, roundToInt(static_cast<float>(getWidth()) * bgScale), roundToInt(static_cast<float>(getHeight()) * bgScale), false);
        Graphics g(background);
        g.addTransform(AffineTransform::scale(bgScale));
        gS = bgScale;
        art::draw(g, "panel.jpg", {0, 0, static_cast<float>(getWidth()), static_cast<float>(getHeight())}, gS);
        if (wordmark != nullptr) {
            const float h = 14.0f, w = h * 972.0f / 57.0f;
            Image m(Image::ARGB, roundToInt(w * bgScale), roundToInt(h * bgScale), true);
            {
                Graphics mg(m);
                wordmark->drawWithin(mg, Rectangle<float>(0, 0, w * bgScale, h * bgScale), RectanglePlacement::stretchToFit, 1.0f);
            }
            g.setColour(col::silk);
            g.drawImage(m, Rectangle<float>(66, 23, w, h), RectanglePlacement::stretchToFit, true);
        }
        say(g, "MM-HELL", 322, 30, 19, 600, col::silk, Justification::centredLeft, 0.14f);
        say(g, "FIRMWARE V." + String(MMHELL_VERSION_STR) + " / 2026", 1226, 41, 7.0f, 700, col::faint, Justification::right, 0.18f);

        sectionTitle(g, kDelay, "DELAY");
        sectionTitle(g, kShifter, "FREQUENCY SHIFTER");
        sectionTitle(g, kOutput, "OUTPUT");
        sectionTitle(g, kLoop, "IN THE LOOP");
        sectionTitle(g, kLfo, "LFO");
        sectionTitle(g, kDyn, "DYNAMICS");
        say(g, "SHAPE", 418, 724, 7.5f, 700, col::dim, Justification::centredLeft, 0.18f);
        say(g, "TARGET", 418, 757, 7.5f, 700, col::dim, Justification::centredLeft, 0.18f);

        // graduations et bouts de course
        for (auto& c : ctls)
            if (c.kind == Kind::Knob) {
                if (c.name == "SHIFT") continue;
                knobScale(g, c.c.x, c.c.y, c.r, c.centre, c.r >= 38 ? 10 : 8);
                if (c.lo.isNotEmpty()) {
                    const float a0 = knobAngle(0), a1 = knobAngle(1), rr = c.r + 15.0f;
                    say(g, c.lo, c.c.x + rr * std::sin(a0) - 2, c.c.y - rr * std::cos(a0) + 4, 7.0f, 700, col::faint.brighter(0.5f), Justification::right, 0.1f);
                    say(g, c.hi, c.c.x + rr * std::sin(a1) + 2, c.c.y - rr * std::cos(a1) + 4, 7.0f, 700, col::faint.brighter(0.5f), Justification::centredLeft, 0.1f);
                }
            }
        // l'aide sous l'ecran
        {
            float x = 66;
            auto part = [&](const String& s, Colour c) {
                say(g, s, x, 270, 8.0f, 700, c, Justification::centredLeft, 0.14f);
                x += textWidth(s, 8.0f, 700, 0.14f) + 4;
            };
            part("DRAG THE MAP UP / DOWN:", col::dim);
            part("SHIFT", col::silk);
            part("   DOUBLE-CLICK THE MAP:", col::dim);
            part("FREEZE", col::silk);
            part("   DOUBLE-CLICK A KNOB:", col::dim);
            part("RESET", col::silk);
            part("   SHIFT + DRAG:", col::dim);
            part("FINE", col::silk);
        }
    }

    // ---------------------------------------------------------------------------------------------------------
    void paint(Graphics& g) override {
        if (background.isNull() || std::abs(bgScale - currentScale()) > 0.001f) renderBackground();
        gS = bgScale;
        const auto clip = g.getClipBounds().toFloat();
        g.drawImage(background, getLocalBounds().toFloat());
        if (clip.intersects(kHeaderLive.getUnion(kPreset.expanded(4)))) paintHeader(g);
        if (clip.intersects(kMap)) paintMap(g);
        if (clip.intersects(kDelay)) paintDelayExtras(g);
        if (clip.intersects(kShifter)) paintShifterScale(g);
        if (clip.intersects(kScope)) paintScope(g);
        for (int i = 0; i < static_cast<int>(ctls.size()); ++i)
            if (clip.intersects(ctls[static_cast<size_t>(i)].hit.expanded(16, 28))) paintCtl(g, i);
    }

    // --- l'en-tete ---
    int shownMatch = -2, shownLast = -2;
    void paintHeader(Graphics& g) {
        const auto pr = kPreset;
        g.setColour(Colour(0x2affffff));
        g.drawRoundedRectangle(pr.translated(0, 1).expanded(0.6f), 5, 1);
        g.setColour(col::screen);
        g.fillRoundedRectangle(pr, 5);
        say(g, "<", pr.getX() + 14, pr.getCentreY(), 13, 700, hoverZone == 1 ? col::amberHi : col::dim, Justification::horizontallyCentred);
        say(g, ">", pr.getRight() - 14, pr.getCentreY(), 13, 700, hoverZone == 2 ? col::amberHi : col::dim, Justification::horizontallyCentred);
        const auto& bank = mmhell::factory();
        const int n = static_cast<int>(bank.size());
        shownMatch = match;
        shownLast = proc.lastProgram();
        const bool known = match >= 0 && match < n;
        const int idx = known ? match : jlimit(0, n - 1, shownLast);
        const String top = known ? String(match + 1).paddedLeft('0', 2) + " / " + String(n) + "   " + S(bank[static_cast<size_t>(idx)].bank) : "EDITED FROM";
        say(g, top, pr.getCentreX(), pr.getY() + 10, 7.0f, 700, col::dim, Justification::horizontallyCentred, 0.22f);
        const String name = S(bank[static_cast<size_t>(idx)].name) + (known ? "" : " *");
        say(g, name, pr.getCentreX(), pr.getY() + 25, 12.5f, 700, hoverZone == 3 ? col::amberHi : col::amber, Justification::horizontallyCentred, 0.12f);
        // le tempo de l'hote, la note MIDI recue (RANGE MIDI)
        const auto tb = kTempo;
        g.setColour(Colour(0x2affffff));
        g.drawRoundedRectangle(tb.translated(0, 1).expanded(0.6f), 5, 1);
        g.setColour(col::screen);
        g.fillRoundedRectangle(tb, 5);
        drawnBpm = static_cast<float>(proc.bpm());
        say(g, String(drawnBpm, 1), tb.getX() + 48, tb.getCentreY(), 11, 700, col::amber, Justification::right, 0.1f);
        say(g, "BPM", tb.getX() + 53, tb.getCentreY(), 7.5f, 700, col::dim, Justification::centredLeft, 0.2f);
        drawnNote = proc.noteHz();
        const String note = drawnNote > 0 ? S(mmhell::text::noteName(drawnNote)) : String("--");
        say(g, "NOTE", tb.getX() + 98, tb.getCentreY(), 7.5f, 700, col::dim, Justification::centredLeft, 0.2f);
        say(g, note, tb.getRight() - 12, tb.getCentreY(), 11, 700, drawnNote > 0 ? col::amber : col::faint, Justification::right, 0.1f);
        const float cpu = proc.meters.cpu.load();
        say(g, "CPU " + String(cpu * 100.0f, 1) + " %", 1226, 23, 7.5f, 700, col::dim, Justification::right, 0.14f);
    }

    // --- la SPIRAL MAP ----------------------------------------------------------------------------------
    struct Dot {
        int k;
        double hz, amp;
        int chain;
        bool folded;
    };
    std::vector<Dot> dots;
    double hpHz = 0, lpHz = 0, f0 = 440, shownShift = 0, delayS = 0.375, delayR = 0.375;
    bool spreadOn = false, foldedAny = false;
    String head, foot;

    // Les repetitions d'un son de reference (la note MIDI, sinon un La 440) : le decalage du moment (LFO et ENV
    // compris), les deux bandes, ce que les filtres retirent, ce qui se replie sous 0 Hz
    void computeDots() {
        const auto p = proc.patch();
        const double bpm = proc.bpm(), noteHz = proc.noteHz();
        const auto st = mmhell::settingsOf(p, 1, bpm, noteHz);
        const float lfo = proc.lfo();
        const double lv = std::isnan(lfo) ? 0.0 : static_cast<double>(lfo);
        const double a = st.lfoAmt;
        double sL = st.shiftHz + (st.lfoTarget == 0 ? 400.0 * a * std::fabs(a) * lv : 0.0) + st.envDepthHz * proc.meters.env.load();
        shownShift = sL;
        const double spread = jlimit(0.0, 1.0, p.spread);
        const double sR = st.shiftHz * (1 - 2 * spread) + (sL - st.shiftHz);
        const double up = jlimit(0.0, 1.0, p.sideband);
        const double gUp = std::min(1.0, 2 * up), gDown = std::min(1.0, 2 * (1 - up));
        const double norm = 1.0 / std::max(1.0, gUp + gDown);
        const double wUp = gUp * norm, wDown = gDown * norm;
        hpHz = st.hpHz;
        lpHz = st.lpHz;
        if (st.lfoTarget == 2 && a != 0) lpHz = std::min(20000.0, std::max(60.0, (lpHz > 0 ? lpHz : 20000.0) * std::pow(2.0, 3 * a * lv)));
        f0 = noteHz > 0 ? noteHz : 440.0;
        const double fr = proc.meters.freeze.load();
        const double fb = jlimit(0.0, 1.0, p.feedback + (1 - p.feedback) * fr);
        spreadOn = std::abs(sR - sL) > 0.05;
        foldedAny = false;
        dots.clear();
        const auto filt = [&](double f) {
            double gn = 1;
            if (hpHz > 0) {
                const double x = std::pow(f / hpHz, 2);
                gn *= x / std::sqrt(1 + x * x);
            }
            if (lpHz > 0) {
                const double x = std::pow(f / lpHz, 2);
                gn *= 1 / std::sqrt(1 + x * x);
            }
            return f > 20000 ? 0.0 : gn;
        };
        using Comps = std::map<long, std::pair<double, bool>>;
        const auto pass = [&](const Comps& in, double sh) {
            Comps out;
            const bool down = (sh > 0 && gDown > 0) || (sh < 0 && gUp > 0);
            for (const auto& [key, ab] : in) {
                const double f = static_cast<double>(key) / 4.0;
                double am = ab.first;
                if (p.antiRefl && down && std::fabs(sh) > 5) {
                    const double x = std::pow(f / (1.2 * std::fabs(sh)), 2);
                    const double h = x / std::sqrt(1 + x * x);
                    am *= h * h;
                }
                for (int band = 0; band < 2; ++band) {
                    const double w = band == 0 ? wUp : wDown;
                    if (w <= 0) continue;
                    double nf = band == 0 ? f + sh : f - sh;
                    bool fold = ab.second;
                    if (nf < 0) {
                        nf = -nf;
                        fold = true;
                    }
                    const double na = am * w * filt(nf);
                    if (na < 0.004) continue;
                    auto& slot = out[std::lround(nf * 4)];
                    slot.first = std::sqrt(slot.first * slot.first + na * na);
                    slot.second = slot.second || fold;
                }
            }
            if (out.size() > 40) {
                std::vector<std::pair<long, std::pair<double, bool>>> v(out.begin(), out.end());
                std::nth_element(v.begin(), v.begin() + 40, v.end(), [](const auto& x, const auto& y) { return x.second.first > y.second.first; });
                v.resize(40);
                out = Comps(v.begin(), v.end());
            }
            return out;
        };
        for (int chain = 0; chain < (spreadOn || p.cross ? 2 : 1); ++chain) {
            Comps comps{{std::lround(f0 * 4), {1.0, false}}};
            for (int k = 1; k <= K; ++k) {
                const int ch = p.cross ? (chain + k - 1) % 2 : chain;
                comps = pass(comps, ch == 0 ? sL : sR);
                const double lvl = std::pow(fb, k - 1);
                for (const auto& [key, ab] : comps) {
                    const double am = ab.first * lvl;
                    if (am < 0.012) continue;
                    dots.push_back({k, static_cast<double>(key) / 4.0, std::min(1.0, am), chain, ab.second});
                    foldedAny = foldedAny || ab.second;
                }
                if (fb <= 0) break;
            }
        }
        delayS = mmhell::delaySeconds(p, bpm);
        delayR = delayS + 0.023 * spread;
        const String t = p.sync ? String(mmhell::kNoteNames[jlimit(0, mmhell::kNotes - 1, p.note)]) + "  " + String(roundToInt(delayS * 1000)) + " MS" : S(mmhell::text::time(p.time));
        head = t;
        const double aa = std::fabs(a);
        if (aa < 0.005)
            foot = {};
        else if (p.lfoTarget == 0)
            foot = "LFO  +/- " + String(roundToInt(400 * aa * aa)) + " HZ ON THE SHIFT";
        else if (p.lfoTarget == 1)
            foot = "LFO  +/- " + String(roundToInt(180 * aa)) + String::fromUTF8("\xC2\xB0") + " ON THE PHASE";
        else if (p.lfoTarget == 2)
            foot = "LFO  +/- " + String(3 * aa, 1) + " OCT ON THE LOW-PASS";
        else
            foot = "LFO  +/- " + String(roundToInt(25 * aa)) + " % ON THE DELAY";
    }


    // --- les animations de la SPIRAL MAP (au choix de Mika : A spectre reel, B cometes, C tire-bouchon) -------------
    int mapStyle = 2; // B, choisi par Mika le 7 dec
    double animClock = 0; // secondes de face (60 tics = 1 s)

    // A : le spectre reel du mouille, ecrit par la tete de lecture a l'endroit de la repetition qui sonne
    static constexpr int kFftOrder = 12, kFftN = 1 << kFftOrder;
    std::unique_ptr<dsp::FFT> fft;
    std::vector<float> fftBuf;
    std::vector<float> hann;
    Image spec;
    float specPeak = 1.0e-3f;
    int specLastX = -1, specOnset = -1;
    double specZLo = 0, specZHi = 0;

    static Colour heat(float v) {
        v = jlimit(0.0f, 1.0f, v);
        const Colour stops[] = {Colour(0x00000000), Colour(0xff3a0604), Colour(0xffa3170a), Colour(0xffff6a1a), Colour(0xffffc46b), Colour(0xfffff6e8)};
        const float pos = v * 5.0f;
        const int i = jmin(4, static_cast<int>(pos));
        return stops[i].interpolatedWith(stops[i + 1], pos - static_cast<float>(i));
    }

    void specTick(float playT) {
        const int W = 542, H = static_cast<int>(kPlot.getHeight());
        if (spec.isNull()) {
            spec = Image(Image::ARGB, W, H, true);
            fft = std::make_unique<dsp::FFT>(kFftOrder);
            fftBuf.assign(static_cast<size_t>(kFftN * 2), 0.0f);
            hann.resize(static_cast<size_t>(kFftN));
            for (int i = 0; i < kFftN; ++i) hann[static_cast<size_t>(i)] = 0.5f - 0.5f * std::cos(MathConstants<float>::twoPi * static_cast<float>(i) / static_cast<float>(kFftN));
        }
        auto& m = proc.meters;
        const int onsets = m.onsetCount.load();
        // un nouveau coup : l'ancien passage s'efface (il reste en fantome)
        if (onsets != specOnset) {
            specOnset = onsets;
            specLastX = -1;
            Image::BitmapData bd(spec, Image::BitmapData::readWrite);
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x) {
                    auto c = bd.getPixelColour(x, y);
                    bd.setPixelColour(x, y, c.withMultipliedAlpha(0.3f));
                }
        }
        // l'echelle a bouge : on repart d'une image vide
        if (std::abs(specZLo - zLo) / zLo > 0.02 || std::abs(specZHi - zHi) / zHi > 0.02) {
            if (specZLo > 0) spec.clear(spec.getBounds());
            specZLo = zLo;
            specZHi = zHi;
        }
        const float span = static_cast<float>(delayS) * (static_cast<float>(K) + 1.0f);
        if (playT < 0 || playT > span) return;
        // les 4096 derniers echantillons du mouille, fenetres
        const int64_t w = m.wetWritten.load(std::memory_order_acquire);
        for (int i = 0; i < kFftN; ++i) {
            const int64_t idx = w - kFftN + i;
            fftBuf[static_cast<size_t>(i)] = idx < 0 ? 0.0f : m.wet[static_cast<size_t>(idx & (HellMeters::kWetSize - 1))].load(std::memory_order_relaxed) * hann[static_cast<size_t>(i)];
        }
        std::fill(fftBuf.begin() + kFftN, fftBuf.end(), 0.0f);
        fft->performFrequencyOnlyForwardTransform(fftBuf.data(), true);
        float pk = 1.0e-6f;
        for (int b = 1; b < kFftN / 2; ++b) pk = jmax(pk, fftBuf[static_cast<size_t>(b)]);
        specPeak = jmax(pk, specPeak * 0.995f);
        const double fs = jmax(1000.0, m.sampleRate.load());
        // la colonne : la position de la tete (le centre de la repetition qui sonne, avec le retard de la fenetre)
        const float lag = static_cast<float>(kFftN) * 0.5f / static_cast<float>(fs);
        const float u = jmax(0.0f, playT - lag) / static_cast<float>(delayS);
        const int x1 = jlimit(0, W - 1, static_cast<int>((u + 0.5f) / static_cast<float>(K + 1) * static_cast<float>(W)));
        const int x0 = specLastX < 0 ? x1 : jmin(x1, specLastX + 1);
        specLastX = x1;
        Image::BitmapData bd(spec, Image::BitmapData::readWrite);
        for (int y = 0; y < H; ++y) {
            const double t = 1.0 - (static_cast<double>(y) + 0.5) / static_cast<double>(H);
            const double f = zLo * std::pow(zHi / zLo, t);
            const double bin = f / fs * kFftN;
            const int b0 = jlimit(1, kFftN / 2 - 2, static_cast<int>(bin));
            const float fr = static_cast<float>(bin - b0);
            const float mag = fftBuf[static_cast<size_t>(b0)] * (1 - fr) + fftBuf[static_cast<size_t>(b0 + 1)] * fr;
            const float db = Decibels::gainToDecibels(mag / specPeak, -100.0f);
            const Colour c = heat(std::pow(jlimit(0.0f, 1.0f, (db + 44.0f) / 44.0f), 0.8f));
            for (int x = x0; x <= x1; ++x) bd.setPixelColour(x, y, c);
        }
    }

    // B et C : le temps de l'animation (le vrai coup, sinon un coup fantome toutes les quelques secondes)
    float animTime(float playT) const {
        const float span = static_cast<float>(delayS) * (static_cast<float>(K) + 0.6f);
        if (playT >= 0 && playT < span) return playT;
        const float period = span + 1.2f;
        return static_cast<float>(std::fmod(animClock, static_cast<double>(period)));
    }

    // le chemin le plus fort d'une chaine : k = 0 (l'entree) puis chaque repetition
    std::vector<const Dot*> strongest(int chain) const {
        std::vector<const Dot*> path;
        for (int k = 1; k <= K; ++k) {
            const Dot* best = nullptr;
            for (const auto& d : dots)
                if (d.chain == chain && d.k == k && (!best || d.amp > best->amp)) best = &d;
            if (!best) break;
            path.push_back(best);
        }
        return path;
    }

    // B : une comete par chaine saute d'une repetition a la suivante et arrive quand elle sonne, puis la repetition eclate
    void paintComets(Graphics& g, float t) {
        const Colour cc[2] = {col::amberHi, col::cream};
        const float ds[2] = {static_cast<float>(delayS), static_cast<float>(delayR)};
        for (int chain = 0; chain < 2; ++chain) {
            const auto path = strongest(chain);
            if (path.empty()) continue;
            const float off = chain == 1 ? 4.0f : 0.0f;
            auto pt = [&](int k) {
                if (k == 0) return Point<float>(xOfK(0), yOfHz(f0));
                const auto* d = path[static_cast<size_t>(k - 1)];
                return Point<float>(xOfK(static_cast<float>(k)) + off, yOfHz(d->hz));
            };
            auto ampOf = [&](int k) { return k == 0 ? 1.0f : static_cast<float>(path[static_cast<size_t>(k - 1)]->amp); };
            const int n = static_cast<int>(path.size());
            // la position a l'instant tt : un arc (plus haut si le saut est grand) entre deux repetitions
            auto at = [&](float tt, float& a) -> Point<float> {
                const float u = jlimit(0.0f, static_cast<float>(n), tt / ds[chain]);
                const int k = jmin(n - 1, static_cast<int>(u));
                const float f = u - static_cast<float>(k);
                const auto p0 = pt(k), p1 = pt(k + 1);
                const float e = f * f * (3 - 2 * f);
                const float lift = 18.0f + 0.25f * std::abs(p1.y - p0.y);
                a = ampOf(k) + (ampOf(k + 1) - ampOf(k)) * f;
                return {p0.x + (p1.x - p0.x) * f, p0.y + (p1.y - p0.y) * e - lift * 4 * f * (1 - f)};
            };
            if (t > ds[chain] * (static_cast<float>(n) + 0.5f)) continue;
            // la trainee
            const int tail = 26;
            for (int i = tail; i >= 0; --i) {
                const float tt = t - static_cast<float>(i) * 0.012f;
                if (tt < 0) continue;
                float a = 1;
                const auto q = at(tt, a);
                const float life = 1.0f - static_cast<float>(i) / static_cast<float>(tail);
                const float r = (1.2f + 3.2f * std::sqrt(a)) * (0.35f + 0.65f * life);
                g.setColour(cc[chain].withAlpha(0.5f * life * life * (0.3f + 0.7f * a)));
                g.fillEllipse(q.x - r, q.y - r, 2 * r, 2 * r);
            }
            float a = 1;
            const auto h = at(t, a);
            const float r = 3.0f + 4.0f * std::sqrt(a);
            g.setColour(cc[chain].withAlpha(0.22f));
            g.fillEllipse(h.x - r * 3, h.y - r * 3, r * 6, r * 6);
            g.setColour(Colours::white.withAlpha(0.95f));
            g.fillEllipse(h.x - r * 0.7f, h.y - r * 0.7f, r * 1.4f, r * 1.4f);
            // les eclats : chaque repetition qui vient de sonner lache un anneau et des etincelles
            for (const auto& d : dots) {
                if (d.chain != chain) continue;
                const float hitT = ds[chain] * static_cast<float>(d.k);
                const float age = t - hitT;
                if (age < 0 || age > 0.6f) continue;
                const float x = xOfK(static_cast<float>(d.k)) + off, y = yOfHz(d.hz), amp = static_cast<float>(d.amp);
                const float life = 1.0f - age / 0.6f;
                const float rr = 4.0f + 26.0f * std::sqrt(age / 0.6f) * (0.5f + 0.5f * std::sqrt(amp));
                g.setColour(cc[chain].withAlpha(0.7f * life * (0.3f + 0.7f * amp)));
                g.drawEllipse(x - rr, y - rr, 2 * rr, 2 * rr, 1.5f);
                Random rnd(d.k * 131 + static_cast<int>(d.hz));
                for (int sIdx = 0; sIdx < 7; ++sIdx) {
                    const float ang = rnd.nextFloat() * MathConstants<float>::twoPi;
                    const float sp = (14.0f + 30.0f * rnd.nextFloat()) * std::sqrt(amp + 0.1f);
                    const float sx = x + std::cos(ang) * sp * age / 0.6f * 1.6f, sy = y + std::sin(ang) * sp * age / 0.6f * 1.6f + 20.0f * age * age;
                    g.setColour(Colours::white.withAlpha(0.8f * life * life));
                    g.fillEllipse(sx - 1.1f, sy - 1.1f, 2.2f, 2.2f);
                }
            }
        }
    }

    // C : le tire-bouchon. Chaque repetition est un anneau vu de biais ; une perle y tourne a une vitesse qui suit le
    // decalage, et l'angle d'un anneau au suivant est la vraie phase gagnee en un tour (decalage x temps) ; un ressort
    // relie les perles, il tourne sur lui-meme et monte ou descend avec la spirale
    void paintCorkscrew(Graphics& g) {
        const Colour cc[2] = {col::amberHi, col::cream};
        const double sh = shownShift;
        const double turnsPerRepeat = sh * delayS - std::floor(sh * delayS + 0.5); // -0.5 .. 0.5 : ce que l'oeil peut suivre
        const double spin = jlimit(-1.6, 1.6, sh / 40.0);                          // tours / s a l'ecran
        for (int chain = 0; chain < 2; ++chain) {
            const auto path = strongest(chain);
            if (path.empty()) continue;
            const float off = chain == 1 ? 4.0f : 0.0f;
            const int n = static_cast<int>(path.size());
            auto cy = [&](int k) { return k == 0 ? yOfHz(f0) : yOfHz(path[static_cast<size_t>(k - 1)]->hz); };
            auto rad = [&](int k) { return 6.0f + 22.0f * std::sqrt(k == 0 ? 1.0f : static_cast<float>(path[static_cast<size_t>(k - 1)]->amp)); };
            auto ang = [&](double u) { return MathConstants<double>::twoPi * (spin * animClock + (turnsPerRepeat + 0.08) * u * 1.0) + chain * 1.3; };
            // les anneaux
            for (int k = 0; k <= n; ++k) {
                const float x = xOfK(static_cast<float>(k)) + off, y = cy(k), r = rad(k);
                g.setColour(cc[chain].withAlpha(0.16f));
                g.drawEllipse(x - r * 0.34f, y - r, r * 0.68f, 2 * r, 1.2f);
            }
            // le ressort, en deux passes : l'arriere (sombre) puis l'avant (clair)
            for (int pass = 0; pass < 2; ++pass) {
                const int steps = n * 28;
                Point<float> prev;
                double prevZ = 0;
                for (int i = 0; i <= steps; ++i) {
                    const double u = static_cast<double>(i) / 28.0;
                    const int k = jmin(n - 1, static_cast<int>(u));
                    const float f = static_cast<float>(u - k);
                    const float e = f * f * (3 - 2 * f);
                    const float x = xOfK(static_cast<float>(u)) + off;
                    const float yc = cy(k) + (cy(k + 1) - cy(k)) * e;
                    const float r = rad(k) + (rad(k + 1) - rad(k)) * f;
                    const double a = ang(u) + MathConstants<double>::twoPi * u * 0.75; // trois quarts de tour par repetition en plus
                    const Point<float> q(x + static_cast<float>(std::sin(a)) * r * 0.34f, yc + static_cast<float>(std::cos(a)) * r);
                    const double z = std::sin(a + MathConstants<double>::halfPi);
                    if (i > 0 && ((pass == 0) == (z + prevZ < 0))) {
                        const float fade = 1.0f - 0.55f * static_cast<float>(u / jmax(1, n));
                        g.setColour(cc[chain].withAlpha((pass == 0 ? 0.22f : 0.85f) * fade));
                        g.drawLine(prev.x, prev.y, q.x, q.y, pass == 0 ? 1.2f : 2.0f);
                    }
                    prev = q;
                    prevZ = z;
                }
            }
            // les perles sur chaque anneau
            for (int k = 0; k <= n; ++k) {
                const double a = ang(k) + MathConstants<double>::twoPi * k * 0.75;
                const float x = xOfK(static_cast<float>(k)) + off, r = rad(k);
                const float px = x + static_cast<float>(std::sin(a)) * r * 0.34f, py = cy(k) + static_cast<float>(std::cos(a)) * r;
                const bool front = std::sin(a + MathConstants<double>::halfPi) >= 0;
                const float br = front ? 4.2f : 2.6f;
                g.setColour(cc[chain].withAlpha(front ? 0.3f : 0.12f));
                g.fillEllipse(px - br * 2.2f, py - br * 2.2f, br * 4.4f, br * 4.4f);
                g.setColour(front ? Colours::white.withAlpha(0.95f) : cc[chain].withAlpha(0.5f));
                g.fillEllipse(px - br * 0.7f, py - br * 0.7f, br * 1.4f, br * 1.4f);
            }
        }
    }

    // l'echelle des frequences suit les repetitions (au moins deux octaves) : un petit decalage se voit aussi
    double zLo = 25, zHi = 18000, zLoT = 25, zHiT = 18000;
    void zoomTarget() {
        double lo = f0, hi = f0;
        for (const auto& d : dots)
            if (d.amp > 0.03) {
                lo = std::min(lo, d.hz);
                hi = std::max(hi, d.hz);
            }
        lo = std::max(20.0, lo / 1.4);
        hi = std::min(20000.0, hi * 1.4);
        const double minRatio = 4.0;
        if (hi / lo < minRatio) {
            const double c = std::sqrt(lo * hi), k = std::sqrt(minRatio);
            lo = c / k;
            hi = c * k;
            if (lo < 20) { hi *= 20 / lo; lo = 20; }
            if (hi > 20000) { lo *= 20000 / hi; hi = 20000; }
        }
        zLoT = lo;
        zHiT = hi;
    }
    void zoomStep(float a) {
        zLo = std::exp(std::log(zLo) + (std::log(zLoT) - std::log(zLo)) * a);
        zHi = std::exp(std::log(zHi) + (std::log(zHiT) - std::log(zHi)) * a);
    }
    float yOfHz(double f) const {
        const double fLo = zLo, fHi = zHi;
        const double t = std::log(std::max(fLo, std::min(fHi, f)) / fLo) / std::log(fHi / fLo);
        return kPlot.getBottom() - static_cast<float>(t) * kPlot.getHeight();
    }
    float xOfK(float k) const { return kPlot.getX() + kPlot.getWidth() * (k + 0.5f) / static_cast<float>(K + 1); }

    // Le temps ecoule depuis le dernier coup de l'entree (s), -1 s'il n'y en a pas eu
    float playTime() const {
        const auto& m = proc.meters;
        if (m.onsetCount.load() <= 0) return -1.0f;
        const double fs = jmax(1000.0, m.sampleRate.load());
        return jmax(0.0f, static_cast<float>(static_cast<double>(m.now.load() - m.onsetAt.load()) / fs));
    }

    void paintMap(Graphics& g) {
        const auto p = proc.patch();
        const auto& m = proc.meters;
        // l'en-tete de l'ecran
        {
            float x = kMap.getX() + 116;
            auto chip = [&](const String& k, const String& v, Colour c) {
                if (k.isNotEmpty()) {
                    say(g, k, x, 85, 8.0f, 700, col::faint.brighter(0.4f), Justification::centredLeft, 0.16f);
                    x += textWidth(k, 8.0f, 700, 0.16f) + 6;
                }
                say(g, v, x, 85, 10.0f, 700, c, Justification::centredLeft, 0.1f);
                x += textWidth(v, 10.0f, 700, 0.1f) + 22;
            };
            chip("TIME", head, col::amberHi);
            chip("SHIFT", S(mmhell::text::hz(shownShift)) + " / REPEAT", col::amberHi);
            chip("FEEDBACK", String(roundToInt(p.feedback * 100)) + " %", col::silk);
            chip("RANGE", mmhell::kRangeNames[jlimit(0, 3, p.range)], col::silk);
            chip("SIDEBAND", S(mmhell::text::sideband(p.sideband)), col::silk);
            if (p.cross) chip("", "CROSS", col::amber);
            if (p.drive > 0.005) chip("DRIVE", String(roundToInt(p.drive * 100)) + " %", col::amber);
        }
        say(g, "SPIRAL MAP", kMap.getX() + 18, 85, 9.0f, 700, col::dim, Justification::centredLeft, 0.22f);
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(kMap.reduced(2).toNearestInt());
        // les filtres de la boucle : ce qu'ils retirent, assombri
        if (hpHz > zLo) {
            const float y = yOfHz(hpHz);
            g.setColour(Colours::black.withAlpha(0.5f));
            g.fillRect(kPlot.withTop(y));
            g.setColour(col::silk.withAlpha(0.25f));
            g.fillRect(kPlot.getX(), y, kPlot.getWidth(), 1.0f);
            say(g, "HIGH-PASS", kPlot.getRight() - 4, y + 8, 7.0f, 700, col::dim, Justification::right, 0.16f);
        }
        if (lpHz > 0 && lpHz < zHi) {
            const float y = yOfHz(lpHz);
            g.setColour(Colours::black.withAlpha(0.5f));
            g.fillRect(kPlot.withBottom(y));
            g.setColour(col::silk.withAlpha(0.25f));
            g.fillRect(kPlot.getX(), y, kPlot.getWidth(), 1.0f);
            say(g, "LOW-PASS", kPlot.getRight() - 4, y - 7, 7.0f, 700, col::dim, Justification::right, 0.16f);
        }
        // la grille : les frequences (1-2-5, plus fin quand l'echelle se resserre), les repetitions
        {
            const bool tight = zHi / zLo < 12;
            const double steps[] = {1, 1.25, 1.5, 2, 2.5, 3, 4, 5, 6, 8};
            float lastY = 1e9f;
            for (double dec = 10; dec <= 10000; dec *= 10)
                for (double m : steps) {
                    const double f = dec * m;
                    if (f < zLo || f > zHi) continue;
                    const bool major = m == 1;
                    const bool mid = m == 2 || m == 5;
                    if (!tight && !major && !mid) continue;
                    const float y = yOfHz(f);
                    g.setColour(Colour(major ? 0x16ffffff : 0x08ffffff));
                    g.fillRect(kPlot.getX(), y, kPlot.getWidth(), 1.0f);
                    if (std::abs(lastY - y) >= 11.0f) {
                        say(g, f >= 1000 ? String(f / 1000, std::fmod(f, 1000) == 0 ? 0 : 1) + "K" : String(roundToInt(f)), kPlot.getX() - 8, y, 7.0f, 700,
                            major ? col::dim : col::faint.brighter(0.3f), Justification::right, 0.08f);
                        lastY = y;
                    }
                }
        }
        const float playT = playTime();
        const float tEnd = static_cast<float>(delayS) * (static_cast<float>(K) + 0.5f);
        auto flashAt = [&](double t) { return playT >= static_cast<float>(t) ? jlimit(0.0f, 1.0f, 1.0f - (playT - static_cast<float>(t)) / 0.35f) : 0.0f; };
        for (int k = 0; k <= K; ++k) {
            const float x = xOfK(static_cast<float>(k));
            const float fl = flashAt(delayS * k);
            g.setColour(col::amber.withAlpha(0.03f + 0.16f * fl));
            g.fillRect(x - 10, kPlot.getY(), 20.0f, kPlot.getHeight());
            g.setColour(Colour(0x0cffffff));
            g.fillRect(x, kPlot.getY(), 1.0f, kPlot.getHeight());
            say(g, k == 0 ? String("IN") : String(k), x, kPlot.getBottom() + 9, 7.0f, 700, fl > 0.05f ? col::amberHi : col::faint.brighter(0.3f), Justification::horizontallyCentred, 0.1f);
        }
        // la tete de lecture : ou en est le dernier coup
        if (playT >= 0 && playT < tEnd) {
            const float x = xOfK(playT / static_cast<float>(delayS));
            g.setColour(col::silk.withAlpha(0.18f));
            g.fillRect(x, kPlot.getY(), 1.0f, kPlot.getHeight());
        }
        // A : le spectre reel, sous tout le reste
        if (mapStyle == 1 && spec.isValid()) {
            Graphics::ScopedSaveState s2(g);
            g.setImageResamplingQuality(Graphics::highResamplingQuality);
            const float x0 = xOfK(-0.5f), x1 = xOfK(static_cast<float>(K) + 0.5f);
            g.drawImage(spec, Rectangle<float>(x0, kPlot.getY(), x1 - x0, kPlot.getHeight()));
        }
        const float aT = animTime(playT);
        // la spirale : la plus forte de chaque tour reliee
        const Colour cc[2] = {col::amberHi, col::cream};
        if (mapStyle == 3) paintCorkscrew(g);
        else for (int chain = 0; chain < 2; ++chain) {
            Path line;
            line.startNewSubPath(xOfK(0), yOfHz(f0));
            bool any = false;
            for (int k = 1; k <= K; ++k) {
                const Dot* best = nullptr;
                for (const auto& d : dots)
                    if (d.chain == chain && d.k == k && (!best || d.amp > best->amp)) best = &d;
                if (!best) break;
                line.lineTo(xOfK(static_cast<float>(k)) + (chain == 1 ? 4.0f : 0.0f), yOfHz(best->hz));
                any = true;
            }
            if (any) {
                g.setColour(cc[chain].withAlpha(0.12f));
                g.strokePath(line, PathStrokeType(5.0f, PathStrokeType::curved, PathStrokeType::rounded));
                g.setColour(cc[chain].withAlpha(0.5f));
                g.strokePath(line, PathStrokeType(1.3f, PathStrokeType::curved, PathStrokeType::rounded));
            }
        }
        // l'entree
        {
            const float x = xOfK(0), y = yOfHz(f0), fl = flashAt(0);
            g.setColour(col::silk.withAlpha(0.2f + 0.3f * fl));
            g.fillEllipse(x - 8, y - 8, 16, 16);
            g.setColour(col::silk);
            g.fillEllipse(x - 4, y - 4, 8, 8);
        }
        // les repetitions (A : en contour, pour voir le vrai spectre dessous ; C : le ressort les porte)
        const float dotDim = mapStyle == 1 ? 0.55f : mapStyle == 2 ? 0.7f : mapStyle == 3 ? 0.45f : 1.0f;
        for (const auto& d : dots) {
            if (mapStyle == 1) {
                const float x = xOfK(static_cast<float>(d.k)) + (d.chain == 1 ? 4.0f : 0.0f), y = yOfHz(d.hz);
                const float r = 2.5f + 4.0f * std::sqrt(static_cast<float>(d.amp));
                g.setColour(cc[d.chain].withAlpha(dotDim * (0.3f + 0.6f * static_cast<float>(d.amp))));
                g.drawEllipse(x - r, y - r, 2 * r, 2 * r, 1.2f);
                continue;
            }
            const float x = xOfK(static_cast<float>(d.k)) + (d.chain == 1 ? 4.0f : 0.0f), y = yOfHz(d.hz);
            const float amp = static_cast<float>(d.amp);
            const float fl = flashAt((d.chain == 1 ? delayR : delayS) * d.k);
            const float r = 1.8f + 3.8f * std::sqrt(amp);
            const Colour c = cc[d.chain];
            g.setColour(c.withAlpha((0.10f + 0.22f * amp) * (1.0f + 2.0f * fl) * dotDim));
            g.fillEllipse(x - r * 2.4f, y - r * 2.4f, r * 4.8f, r * 4.8f);
            if (d.folded) {
                g.setColour(c.withAlpha(0.35f + 0.65f * amp));
                g.drawEllipse(x - r, y - r, 2 * r, 2 * r, 1.4f);
            } else {
                g.setColour(fl > 0.1f ? Colours::white.withAlpha(0.95f) : c.withAlpha((0.35f + 0.65f * amp) * dotDim));
                g.fillEllipse(x - r, y - r, 2 * r, 2 * r);
            }
        }
        if (mapStyle == 2) paintComets(g, aT);
        // le pied : la legende, le LFO, l'etat
        String legend;
        if (spreadOn || p.cross) legend << "AMBER L   CREAM R";
        if (foldedAny) legend << (legend.isEmpty() ? "" : "   ") << "O = FOLDED BELOW 0 HZ";
        if (proc.noteHz() <= 0) legend << (legend.isEmpty() ? "" : "   ") << "REFERENCE A 440";
        say(g, legend, kPlot.getX() + 6, kPlot.getY() + 6, 7.0f, 700, col::dim, Justification::centredLeft, 0.14f);
        say(g, foot, kPlot.getRight() - 6, kPlot.getY() + 6, 7.0f, 700, col::dim, Justification::right, 0.14f);
        const float frz = m.freeze.load();
        if (frz > 0.01f) {
            g.setColour(col::ice.withAlpha(0.08f * frz));
            g.fillRect(kPlot);
            say(g, "FREEZE", kPlot.getRight() - 8, kPlot.getY() + 20, 11.0f, 700, col::ice.withAlpha(frz), Justification::right, 0.3f);
        }
        if (proc.mix() <= 0.0005f) say(g, "MIX OFF : BYPASS", kPlot.getCentreX(), kPlot.getCentreY(), 12.0f, 700, col::dim, Justification::horizontallyCentred, 0.3f);
    }

    // --- DELAY : les afficheurs sous TIME et FEEDBACK ---
    void paintDelayExtras(Graphics& g) {
        const auto p = proc.patch();
        auto box = [&](float cx, const String& s, const String& sub) {
            const Rectangle<float> r(cx - 50, 446, 100, 26);
            g.setColour(Colour(0x2affffff));
            g.drawRoundedRectangle(r.translated(0, 1).expanded(0.6f), 4, 1);
            g.setColour(col::screen);
            g.fillRoundedRectangle(r, 4);
            say(g, s, r.getCentreX(), r.getCentreY(), 12.0f, 700, col::amberHi, Justification::horizontallyCentred, 0.1f);
            if (sub.isNotEmpty()) say(g, sub, r.getCentreX(), r.getBottom() + 12, 8.0f, 700, col::dim, Justification::horizontallyCentred, 0.14f);
        };
        box(140, timeText(), p.sync ? String(roundToInt(mmhell::delaySeconds(p, proc.bpm()) * 1000)) + " MS" : String("FREE TIME"));
        box(300, String(roundToInt(p.feedback * 100)) + " %", p.feedback > 0.9 ? String("NEAR INFINITE") : String("REPEATS"));
    }

    // --- FREQUENCY SHIFTER : l'echelle du gros knob (selon RANGE) et la valeur en clair ---
    void paintShifterScale(Graphics& g) {
        const auto p = proc.patch();
        const Point<float> c{640, 404};
        const float r = 56;
        for (int i = 0; i <= 40; ++i) {
            const float v = static_cast<float>(i) / 40.0f;
            const float a = knobAngle(v);
            const bool major = i % 5 == 0;
            const float r0 = r + 5.0f, r1 = r + (major ? 12.0f : 8.0f);
            g.setColour(i == 20 ? col::amberHi : major ? Colour(0xffb9b3a8) : Colour(0xff5d5850));
            g.drawLine(c.x + r0 * std::sin(a), c.y - r0 * std::cos(a), c.x + r1 * std::sin(a), c.y - r1 * std::cos(a), major ? 1.5f : 1.0f);
        }
        for (int i = 0; i <= 8; ++i) {
            const double v = i / 8.0;
            const float a = knobAngle(static_cast<float>(v));
            String s;
            if (i == 4) s = "0";
            else if (p.range < 2) s = shortHz(mmarp::Hell::shiftHzFor(v, p.range, 120, 0));
            else {
                s = S(mmhell::text::shift(v, p.range)).upToFirstOccurrenceOf(" ", false, false).trimCharactersAtStart("+-");
                if (p.range == 3) s << "x";
            }
            const float rr = r + 24.0f;
            say(g, s, c.x + rr * std::sin(a), c.y - rr * std::cos(a), 8.0f, 700, i == 4 ? col::amberHi : col::dim, Justification::horizontallyCentred, 0.06f);
        }
        say(g, "-", c.x - 26, c.y - r - 30, 12.0f, 700, col::dim, Justification::horizontallyCentred);
        say(g, "+", c.x + 26, c.y - r - 30, 12.0f, 700, col::dim, Justification::horizontallyCentred);
        // la valeur
        const String v = S(mmhell::text::shift(p.shift, p.range));
        say(g, v, c.x, 490, 15.0f, 700, col::amberHi, Justification::horizontallyCentred, 0.1f);
        String sub = S(mmhell::text::shiftHzNow(p.shift, p.range, proc.bpm(), proc.noteHz()));
        if (sub.isEmpty()) sub = p.range == 0 ? "FINE  +/- 3 TO 200 HZ" : "WIDE  +/- 10 HZ TO 5 KHZ";
        say(g, sub, c.x, 508, 7.5f, 700, col::dim, Justification::horizontallyCentred, 0.16f);
    }

    // --- l'ecran du LFO : sa sortie qui defile, sa cible ---
    std::array<float, 216> scopeHist{};
    int scopePos = 0;
    void paintScope(Graphics& g) {
        const auto r = kScope.reduced(8, 10);
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(kScope.reduced(2).toNearestInt());
        g.setColour(Colour(0x10ffffff));
        g.fillRect(r.getX(), r.getCentreY(), r.getWidth(), 1.0f);
        const auto p = proc.patch();
        const bool active = std::abs(p.lfoAmt) > 0.005 && proc.mix() > 0.0005f;
        // la forme choisie, en filigrane
        g.setColour(col::amber.withAlpha(0.10f));
        g.strokePath(shapePath(p.lfoShape, r.reduced(0, 6)), PathStrokeType(1.0f));
        // la sortie reelle (une valeur par image), la plus recente a droite
        Path tr;
        const int n = static_cast<int>(scopeHist.size());
        for (int i = 0; i < n; ++i) {
            const float v = scopeHist[static_cast<size_t>((scopePos + i) % n)];
            const float x = r.getX() + r.getWidth() * static_cast<float>(i) / static_cast<float>(n - 1);
            const float y = r.getCentreY() - v * (r.getHeight() * 0.5f - 6);
            if (i == 0) tr.startNewSubPath(x, y); else tr.lineTo(x, y);
        }
        g.setColour(col::amber.withAlpha(active ? 0.22f : 0.08f));
        g.strokePath(tr, PathStrokeType(4.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour(active ? col::amberHi : col::faint);
        g.strokePath(tr, PathStrokeType(1.4f, PathStrokeType::curved, PathStrokeType::rounded));
        const float last = scopeHist[static_cast<size_t>((scopePos + n - 1) % n)];
        g.setColour(active ? Colours::white : col::faint);
        g.fillEllipse(r.getRight() - 3, r.getCentreY() - last * (r.getHeight() * 0.5f - 6) - 3, 6, 6);
        say(g, active ? String(mmhell::kTargetNames[jlimit(0, 3, p.lfoTarget)]) : String("OFF"), kScope.getRight() - 8, kScope.getY() + 10, 7.0f, 700,
             active ? col::amberHi : col::faint, Justification::right, 0.2f);
        const String rate = p.lfoSync ? String(mmhell::kLfoNoteNames[jlimit(0, mmhell::kLfoNotes - 1, p.lfoNote)]) : S(mmhell::text::lfoRate(p.lfoRate));
        say(g, rate, kScope.getX() + 8, kScope.getY() + 10, 7.0f, 700, col::dim, Justification::centredLeft, 0.2f);
    }

    // --- une commande ---
    float duckShown = 0, envShown = 0;
    void paintCtl(Graphics& g, int i) {
        auto& c = ctls[static_cast<size_t>(i)];
        auto* p = c.prm;
        if (p == nullptr) return;
        const bool hot = i == hover || i == dragging;
        const float nv = p->getValue();
        const float v = p->convertFrom0to1(nv);
        c.last = nv;
        const bool dimmed = c.dim && c.dim();
        switch (c.kind) {
        case Kind::Knob: {
            knobBig(g, c.c.x, c.c.y, c.r, nv);
            if (dimmed) {
                g.setColour(Colour(0xa8121110));
                g.fillEllipse(c.c.x - c.r * 1.25f, c.c.y - c.r * 1.25f, c.r * 2.5f, c.r * 2.5f);
            }
            if (c.name == "DUCK" && duckShown > 0.01f) ring(g, c.c.x, c.c.y, c.r, 0, jlimit(0.0f, 1.0f, duckShown));
            if (c.name == "ENV > SHIFT" && envShown > 0.01f && std::abs(v) > 0.005f) ring(g, c.c.x, c.c.y, c.r, 0.5f, 0.5f + 0.5f * v * envShown);
            if (c.name == "SHIFT") {
                // ce que le LFO et l'enveloppe ajoutent en ce moment, en Hz rapportes a l'echelle (approche)
                const auto pp = proc.patch();
                if (pp.range < 2 && std::abs(shownShift - mmhell::shiftHz(pp, proc.bpm(), proc.noteHz())) > 0.5) {
                    double best = 0.5, bd = 1e9;
                    for (int k = 0; k <= 200; ++k) {
                        const double t = k / 200.0, d = std::abs(mmarp::Hell::shiftHzFor(t, pp.range, 120, 0) - shownShift);
                        if (d < bd) { bd = d; best = t; }
                    }
                    ring(g, c.c.x, c.c.y, c.r + 2, nv, static_cast<float>(best));
                }
            }
            if (c.name != "SHIFT") {
                const float ly = c.c.y + c.r + 18.0f;
                const String s = hot && c.fmt ? c.fmt(v) : c.name;
                label(g, s, c.c.x, ly, hot ? col::amberHi : (dimmed ? col::faint : col::silk), c.r >= 38 ? 10.5f : 9.5f);
            }
            break;
        }
        case Kind::Toggle:
            toggleSwitch(g, c.hit, v > 0.5f);
            label(g, c.name, c.c.x, c.hit.getBottom() + 14, hot ? col::amberHi : col::silk, 9.5f);
            break;
        case Kind::Key: {
            // FREEZE : une grosse touche qui s'allume en bleu glace (la boucle se referme)
            const auto r = c.hit;
            const bool lit = v > 0.5f;
            g.setColour(Colour(0x80000000));
            g.fillRoundedRectangle(r.translated(0, 3), 7);
            if (lit) {
                g.setColour(col::ice.withAlpha(0.25f));
                g.fillRoundedRectangle(r.expanded(6), 11);
                g.setGradientFill(ColourGradient(Colour(0xffbfe3ff), r.getX(), r.getY(), Colour(0xff3d86c8), r.getX(), r.getBottom(), false));
            } else
                g.setGradientFill(ColourGradient(Colour(hot ? 0xff3a3632 : 0xff2e2b28), r.getX(), r.getY(), Colour(0xff151412), r.getX(), r.getBottom(), false));
            g.fillRoundedRectangle(r, 7);
            g.setColour(lit ? Colour(0x66ffffff) : Colour(0x22ffffff));
            g.fillRoundedRectangle(r.getX() + 10, r.getY() + 5, r.getWidth() - 20, 2.5f, 1.2f);
            g.setColour(lit ? Colour(0x40000000) : Colour(0x18ffffff));
            g.drawRoundedRectangle(r.reduced(0.5f), 7, 1.0f);
            say(g, "FREEZE", r.getCentreX(), r.getCentreY() + 2, 11.5f, 700, lit ? Colour(0xff06223a) : col::silk, Justification::horizontallyCentred, 0.14f);
            label(g, "INFINITE LOOP", r.getCentreX(), r.getBottom() + 16, lit ? col::ice : col::dim, 8.5f);
            break;
        }
        case Kind::BoolPill:
            pillKey(g, c.hit, c.name, v > 0.5f, 9.5f, hot);
            break;
        case Kind::ChoiceValue:
            lcdPill(g, c.hit, c.name, roundToInt(v) == c.value, c.hit.getHeight() > 24 ? 9.5f : 8.5f, hot);
            break;
        case Kind::Shape: {
            const bool sel = roundToInt(v) == c.value;
            lcdPill(g, c.hit, {}, sel, 8.0f, hot);
            g.setColour(sel ? col::amberHi : col::dim);
            g.strokePath(shapePath(c.value, c.hit.reduced(10, 9)), PathStrokeType(1.5f, PathStrokeType::mitered, PathStrokeType::rounded));
            if (hot) label(g, c.name, c.c.x, c.hit.getY() - 9, col::amberHi, 7.5f);
            break;
        }
        }
    }

    // ---------------------------------------------------------------------------------------------------------
    // Les gestes
    int hover = -1, dragging = -1, hoverZone = 0;
    float dragStart = 0, dragStartY = 0;
    bool dragMap = false;

    int hitTest(Point<float> p) const {
        for (int i = static_cast<int>(ctls.size()) - 1; i >= 0; --i) {
            const auto& c = ctls[static_cast<size_t>(i)];
            if (c.kind == Kind::Knob) {
                if (p.getDistanceFrom(c.c) <= c.r + 6) return i;
            } else if (c.hit.expanded(c.kind == Kind::Toggle ? 4.0f : 0.0f).contains(p))
                return i;
        }
        return -1;
    }
    void setNorm(const String& id, float nv) {
        if (auto* p = param(id)) p->setValueNotifyingHost(jlimit(0.0f, 1.0f, nv));
    }
    void setReal(const String& id, float v) {
        if (auto* p = param(id)) p->setValueNotifyingHost(p->convertTo0to1(v));
    }
    void begin(const String& id) {
        if (auto* p = param(id)) p->beginChangeGesture();
    }
    void end(const String& id) {
        if (auto* p = param(id)) p->endChangeGesture();
    }

    void mouseMove(const MouseEvent& e) override {
        const auto p = e.position;
        const int h = hitTest(p);
        int z = 0;
        if (kPreset.withWidth(30).contains(p)) z = 1;
        else if (kPreset.withTrimmedLeft(kPreset.getWidth() - 30).contains(p)) z = 2;
        else if (kPreset.contains(p)) z = 3;
        if (h != hover || z != hoverZone) {
            for (int k : {hover, h})
                if (k >= 0) repaint(ctls[static_cast<size_t>(k)].hit.expanded(16, 30).toNearestInt());
            if (z != hoverZone) repaint(kPreset.expanded(4).toNearestInt());
            hover = h;
            hoverZone = z;
        }
        setMouseCursor(h >= 0 || z > 0 ? MouseCursor::PointingHandCursor : kPlot.contains(p) ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor);
    }
    void mouseExit(const MouseEvent&) override {
        hoverZone = 0;
        hover = -1;
        repaint();
    }

    PopupMenu::Options menuAt(Rectangle<float> r) {
        return PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(r.toNearestInt())).withStandardItemHeight(22);
    }
    void showPresetMenu() {
        PopupMenu m;
        m.setLookAndFeel(&look);
        const auto& bank = mmhell::factory();
        std::string cur;
        PopupMenu sub;
        auto flush = [&] {
            if (!cur.empty()) m.addSubMenu(String(cur), sub);
            sub = PopupMenu();
        };
        for (int i = 0; i < static_cast<int>(bank.size()); ++i) {
            const auto& pr = bank[static_cast<size_t>(i)];
            if (pr.bank != cur) {
                flush();
                cur = pr.bank;
            }
            sub.addItem(i + 1, String(pr.name), true, i == match);
        }
        flush();
        m.showMenuAsync(menuAt(kPreset), [this](int r) {
            if (r > 0) {
                proc.loadPreset(r - 1);
                repaint();
            }
        });
    }
    void stepPreset(int d) {
        const int n = proc.getNumPrograms();
        const int cur = match >= 0 ? match : proc.lastProgram();
        proc.loadPreset((cur + d + n) % n);
        repaint();
    }

    void mouseDown(const MouseEvent& e) override {
        const auto p = e.position;
        if (hoverZone == 1) { stepPreset(-1); return; }
        if (hoverZone == 2) { stepPreset(1); return; }
        if (hoverZone == 3) { showPresetMenu(); return; }
        if (kPlot.contains(p)) {
            dragMap = true;
            dragStart = param(pid::shift)->getValue();
            dragStartY = p.y;
            begin(pid::shift);
            return;
        }
        const int h = hitTest(p);
        if (h < 0) return;
        auto& c = ctls[static_cast<size_t>(h)];
        const String id = c.pid();
        auto* prm = c.prm;
        if (prm == nullptr) return;
        if (e.mods.isCommandDown() && c.kind == Kind::Knob) {
            begin(id);
            prm->setValueNotifyingHost(prm->getDefaultValue());
            end(id);
            return;
        }
        switch (c.kind) {
        case Kind::Toggle:
        case Kind::Key:
        case Kind::BoolPill:
            begin(id);
            prm->setValueNotifyingHost(prm->getValue() > 0.5f ? 0.0f : 1.0f);
            end(id);
            break;
        case Kind::ChoiceValue:
        case Kind::Shape:
            begin(id);
            setReal(id, static_cast<float>(c.value));
            end(id);
            break;
        default:
            dragging = h;
            dragStart = prm->getValue();
            dragStartY = p.y;
            begin(id);
            break;
        }
    }

    void mouseDrag(const MouseEvent& e) override {
        const auto p = e.position;
        const float fine = e.mods.isShiftDown() ? 0.15f : 1.0f;
        if (dragMap) {
            setNorm(pid::shift, dragStart + (dragStartY - p.y) / 300.0f * fine);
            return;
        }
        if (dragging < 0) return;
        auto& c = ctls[static_cast<size_t>(dragging)];
        setNorm(c.pid(), dragStart + (dragStartY - p.y) / (c.r >= 50 ? 300.0f : 220.0f) * fine);
    }

    void mouseUp(const MouseEvent&) override {
        if (dragMap) end(pid::shift);
        if (dragging >= 0) {
            end(ctls[static_cast<size_t>(dragging)].pid());
            repaint(ctls[static_cast<size_t>(dragging)].hit.expanded(16, 30).toNearestInt());
        }
        dragMap = false;
        dragging = -1;
    }

    void mouseDoubleClick(const MouseEvent& e) override {
        if (kPlot.contains(e.position)) {
            begin(pid::freeze);
            setReal(pid::freeze, on(pid::freeze) ? 0.0f : 1.0f);
            end(pid::freeze);
            return;
        }
        const int h = hitTest(e.position);
        if (h < 0) return;
        auto& c = ctls[static_cast<size_t>(h)];
        if (c.kind == Kind::Knob)
            if (auto* prm = c.prm) {
                begin(c.pid());
                prm->setValueNotifyingHost(prm->getDefaultValue());
                end(c.pid());
            }
    }

    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w) override {
        const int h = hitTest(e.position);
        if (h < 0) return;
        auto& c = ctls[static_cast<size_t>(h)];
        if (c.kind != Kind::Knob || c.prm == nullptr) return;
        const float d = (w.deltaY != 0 ? w.deltaY : w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
        setNorm(c.pid(), c.prm->getValue() + d * (e.mods.isShiftDown() ? 0.02f : 0.08f));
    }

    // ---------------------------------------------------------------------------------------------------------
    // Le tic de la face (60 Hz). Seul ce qui bouge est redessine.
    int tickCount = 0, match = -1, lastOnset = -1;
    String lastCpuText;
    bool lastSync = true, lastLfoSync = false, flashing = false;
    float drawnBpm = -1;
    double drawnNote = -1;
    float mapSig = -1;

    void tick() {
        auto& m = proc.meters;
        ++tickCount;
        // SYNC change ce que pilotent TIME et RATE
        if (on(pid::sync) != lastSync || on(pid::lfoSync) != lastLfoSync) {
            lastSync = on(pid::sync);
            lastLfoSync = on(pid::lfoSync);
            resolve();
            repaint(kDelay.toNearestInt());
            repaint(kLfo.toNearestInt());
        }
        if (tickCount % 6 == 1) {
            const int mm = mmhell::match(proc.patch());
            if (mm != shownMatch || proc.lastProgram() != shownLast) repaint(kPreset.expanded(4).toNearestInt());
            match = mm;
        }
        // la SPIRAL MAP : refaite si les reglages, le LFO ou l'enveloppe bougent, ou tant que des colonnes s'allument
        computeDots();
        zoomTarget();
        zoomStep(tickCount <= 1 ? 1.0f : 0.12f);
        float sig = static_cast<float>(shownShift) * 0.37f + static_cast<float>(f0) * 0.01f + static_cast<float>(hpHz) * 0.003f + static_cast<float>(lpHz) * 0.0007f +
                    static_cast<float>(delayS) * 50.0f + m.freeze.load() * 5.0f + proc.mix() * 3.0f + static_cast<float>(std::log(zLo) * 7 + std::log(zHi) * 3);
        for (const char* k : {pid::feedback, pid::sideband, pid::range, pid::cross, pid::spread, pid::antiRefl, pid::lfoAmt, pid::lfoTarget, pid::drive})
            sig += value(k) * static_cast<float>(k[0] + 3 * k[1]);
        const int onsets = m.onsetCount.load();
        const float playT = playTime();
        const bool lit = playT >= 0 && playT < static_cast<float>(delayS) * (static_cast<float>(K) + 1.0f) + 0.4f;
        animClock += 1.0 / 60.0;
        if (mapStyle == 1) specTick(playT);
        if (std::abs(sig - mapSig) > 1.0e-4f || onsets != lastOnset || lit || flashing || mapStyle >= 2) {
            mapSig = sig;
            lastOnset = onsets;
            repaint(kMap.toNearestInt());
        }
        flashing = lit;
        // l'ecran du LFO
        {
            const float l = proc.lfo();
            scopeHist[static_cast<size_t>(scopePos)] = std::isnan(l) ? 0.0f : l;
            scopePos = (scopePos + 1) % static_cast<int>(scopeHist.size());
            repaint(kScope.toNearestInt());
        }
        // DUCK, ENV : ce qu'ils font en ce moment ; SHIFT : ce que le LFO et l'enveloppe ajoutent
        {
            const float before = duckShown, beforeE = envShown;
            const float gr = m.duck.load(), ev = m.env.load();
            duckShown = gr > duckShown ? gr : duckShown + (gr - duckShown) * 0.15f;
            envShown = ev > envShown ? ev : envShown + (ev - envShown) * 0.15f;
            if (duckShown < 0.002f) duckShown = 0;
            if (envShown < 0.002f) envShown = 0;
            for (auto& c : ctls) {
                if ((c.name == "DUCK" && std::abs(duckShown - before) > 0.002f) || (c.name == "ENV > SHIFT" && std::abs(envShown - beforeE) > 0.002f))
                    repaint(c.hit.expanded(10).toNearestInt());
                if (c.name == "SHIFT" && (std::abs(value(pid::lfoAmt)) > 0.005f || std::abs(value(pid::env)) > 0.005f)) repaint(c.hit.expanded(10).toNearestInt());
            }
        }
        // l'en-tete : CPU, tempo, note
        if (tickCount % 15 == 0) {
            const String c = String(m.cpu.load() * 100.0f, 1);
            if (c != lastCpuText || std::abs(drawnBpm - static_cast<float>(proc.bpm())) > 0.01f || std::abs(drawnNote - proc.noteHz()) > 0.01) {
                lastCpuText = c;
                repaint(kHeaderLive.toNearestInt());
                repaint(kDelay.toNearestInt());
                repaint(kShifter.toNearestInt());
            }
        }
        // une commande qui change : sa section (les afficheurs y sont)
        for (auto& c : ctls)
            if (c.prm != nullptr && std::abs(c.prm->getValue() - c.last) > 1.0e-5f) repaint((c.area.isEmpty() ? c.hit.expanded(16, 30) : c.area).toNearestInt());
    }

    Image background;
    float bgScale = 0;
    std::unique_ptr<Drawable> wordmark;
    MMHellProcessor& proc;
};

void faceTick(MMHellEditor& e, int n) {
    for (int i = 0; i < n; ++i) e.getFace().tick();
}
void faceSetCaptureScale(MMHellEditor& e, float s) { e.getFace().forcedScale = s; }
void faceSetMapStyle(MMHellEditor& e, int style) { e.getFace().mapStyle = style; }
Image faceMapSnapshot(MMHellEditor& e, float scale) { return e.getFace().createComponentSnapshot(kMap.toNearestInt(), true, scale); }
void faceHover(MMHellEditor& e, float x, float y) { e.getFace().hover = e.getFace().hitTest({x, y}); }
} // namespace mmhell

// =================================================================================================================
using namespace juce;

MMHellEditor::MMHellEditor(MMHellProcessor& p) : AudioProcessorEditor(p), proc(p) {
    // La taille gardee, lue AVANT setResizeLimits : JUCE y ramene la fenetre (encore 0 x 0) a la taille minimale et
    // resized() l'aurait ecrite comme taille choisie (le plugin s'ouvrait tout petit ; bogue vu sur MM-DELAY et MM-DISTO)
    const int saved = proc.editorWidth();
    face = std::make_unique<mmhell::Face>(p);
    addAndMakeVisible(*face);
    ++liveEditors;
    setResizable(true, true);
    setResizeLimits(MMHellProcessor::kEditorMinW, MMHellProcessor::kEditorMinW * kH / kW, MMHellProcessor::kEditorMaxW, MMHellProcessor::kEditorMaxW * kH / kW);
    getConstrainer()->setFixedAspectRatio(static_cast<double>(kW) / kH);
    // une instance neuve s'ouvre a la taille de MM-DISTO (kOpenW) ; une instance redimensionnee garde sa taille
    int w = saved > 0 ? saved : kOpenW;
    if (auto* dsp = Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
        const auto area = dsp->userArea;
        w = jmin(w, static_cast<int>(area.getWidth() * 0.97), static_cast<int>((area.getHeight() - 40) * kW / kH));
    }
    w = jlimit(MMHellProcessor::kEditorMinW, MMHellProcessor::kEditorMaxW, w);
    setSize(w, w * kH / kW);
    sizeReady = true;
    hideCorner();
    startTimerHz(60);
}

// Le coin de redimensionnement de JUCE dessine des traits sur le bois : on le garde (il sert) mais invisible
void MMHellEditor::hideCorner() {
    if (resizableCorner != nullptr) resizableCorner->setAlpha(0.0f);
}

MMHellEditor::~MMHellEditor() {
    stopTimer();
    face.reset();
    if (--liveEditors == 0) {
        for (auto& tf : mmhell::typefaceSlots()) tf = nullptr;
        mmhell::art::release();
    }
}

void MMHellEditor::paint(Graphics& g) { g.fillAll(Colour(0xff070707)); }

void MMHellEditor::resized() {
    const float s = static_cast<float>(getWidth()) / static_cast<float>(kW);
    face->setTransform(AffineTransform::scale(s));
    face->setBounds(0, 0, kW, kH);
    if (sizeReady) proc.setEditorWidth(getWidth()); // pas pendant la construction (voir le constructeur)
    hideCorner();
}

void MMHellEditor::timerCallback() { face->tick(); }
