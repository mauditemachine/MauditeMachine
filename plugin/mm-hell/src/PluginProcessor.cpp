#include "PluginProcessor.h"

#if !MMHELL_HEADLESS
#include "PluginEditor.h"
#endif

#include <cmath>

using juce::AudioParameterBool;
using juce::AudioParameterChoice;
using juce::AudioParameterFloat;
using juce::ParameterID;

namespace {

juce::StringArray names(const char* const* n, int count) {
    juce::StringArray a;
    for (int i = 0; i < count; ++i) a.add(n[i]);
    return a;
}

// Un reglage 0..1 (les lois du MM-ARP), son texte pour l'hote
std::unique_ptr<AudioParameterFloat> unit(const char* id, const char* name, float def, std::function<std::string(double)> txt) {
    return std::make_unique<AudioParameterFloat>(
        ParameterID{id, 1}, name, juce::NormalisableRange<float>(0.f, 1.f), def,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction([txt](float v, int) { return juce::String(txt(static_cast<double>(v))); }));
}

std::unique_ptr<AudioParameterBool> onOff(const char* id, const char* name, bool def) {
    return std::make_unique<AudioParameterBool>(ParameterID{id, 1}, name, def, juce::AudioParameterBoolAttributes().withStringFromValueFunction([](bool v, int) {
        return juce::String(v ? "ON" : "OFF");
    }));
}

} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout MMHellProcessor::layout(MMHellProcessor* self) {
    namespace t = mmhell::text;
    const mmhell::HellPatch d; // les valeurs par defaut : INIT
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    // l'ordre : celui de l'hote (Ableton montre les premiers dans la barre du plugin)
    l.add(unit(pid::mix, "MIX", kDefaultMix, t::mix));
    l.add(unit(pid::shift, "SHIFT", static_cast<float>(d.shift), [self](double v) {
        const int r = self && self->raw_.range ? static_cast<int>(self->raw_.range->load()) : 0;
        return t::shift(v, r);
    }));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{pid::range, 1}, "RANGE", names(mmhell::kRangeNames, 4), d.range));
    l.add(unit(pid::sideband, "SIDEBAND", static_cast<float>(d.sideband), t::sideband));
    l.add(unit(pid::phase, "PHASE", static_cast<float>(d.phase), t::phase));
    l.add(onOff(pid::antiRefl, "ANTI REFL", d.antiRefl));
    l.add(onOff(pid::sync, "DELAY SYNC", d.sync));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{pid::note, 1}, "DELAY NOTE", names(mmhell::kNoteNames, mmhell::kNotes), d.note));
    l.add(unit(pid::time, "DELAY TIME", static_cast<float>(d.time), t::time));
    l.add(unit(pid::feedback, "FEEDBACK", static_cast<float>(d.feedback), t::percent));
    l.add(onOff(pid::cross, "CROSS", d.cross));
    l.add(unit(pid::hp, "HIGH-PASS", static_cast<float>(d.hp), t::hp));
    l.add(unit(pid::lp, "LOW-PASS", static_cast<float>(d.lp), t::lp));
    l.add(unit(pid::smear, "SMEAR", static_cast<float>(d.smear), t::percent));
    l.add(unit(pid::spread, "SPREAD", static_cast<float>(d.spread), t::percent));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{pid::lfoShape, 1}, "LFO SHAPE", names(mmhell::kShapeNames, 4), d.lfoShape));
    l.add(onOff(pid::lfoSync, "LFO SYNC", d.lfoSync));
    l.add(unit(pid::lfoRate, "LFO RATE", static_cast<float>(d.lfoRate), t::lfoRate));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{pid::lfoNote, 1}, "LFO NOTE", names(mmhell::kLfoNoteNames, mmhell::kLfoNotes), d.lfoNote));
    l.add(std::make_unique<AudioParameterFloat>(
        ParameterID{pid::lfoAmt, 1}, "LFO AMOUNT", juce::NormalisableRange<float>(-1.f, 1.f), static_cast<float>(d.lfoAmt),
        juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return juce::String(t::bipolar(static_cast<double>(v))); })));
    l.add(onOff(pid::lfoStereo, "LFO STEREO", d.lfoStereo));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{pid::lfoTarget, 1}, "LFO TARGET", names(mmhell::kTargetNames, 4), d.lfoTarget));
    // v2.0 (2026-12-07) : toujours en fin de liste (les projets gardent les anciens)
    const auto real = [&](const char* id, const char* name, juce::NormalisableRange<float> r, float def, std::function<std::string(double)> txt) {
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{id, 2}, name, r, def,
                                                    juce::AudioParameterFloatAttributes().withStringFromValueFunction(
                                                        [txt](float v, int) { return juce::String(txt(static_cast<double>(v))); })));
    };
    real(pid::in, "INPUT", {-24.f, 12.f, 0.01f}, 0.f, t::db);
    real(pid::out, "OUTPUT", {-24.f, 12.f, 0.01f}, 0.f, t::db);
    real(pid::drive, "DRIVE", {0.f, 1.f}, 0.f, t::percent);
    l.add(std::make_unique<AudioParameterBool>(ParameterID{pid::freeze, 2}, "FREEZE", false));
    real(pid::duck, "DUCK", {0.f, 1.f}, 0.f, t::percent);
    juce::NormalisableRange<float> rel(20.f, 2000.f);
    rel.setSkewForCentre(250.f);
    real(pid::duckRel, "DUCK RELEASE", rel, 250.f, t::ms);
    real(pid::width, "WIDTH", {0.f, 2.f}, 1.f, t::width);
    real(pid::env, "ENV TO SHIFT", {-1.f, 1.f}, 0.f, t::bipolar);
    return l;
}

MMHellProcessor::MMHellProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "MMHELL", layout(this)) {
    const auto raw = [this](const char* id) { return apvts.getRawParameterValue(id); };
    raw_.mix = raw(pid::mix);
    raw_.sync = raw(pid::sync);
    raw_.note = raw(pid::note);
    raw_.time = raw(pid::time);
    raw_.feedback = raw(pid::feedback);
    raw_.cross = raw(pid::cross);
    raw_.range = raw(pid::range);
    raw_.shift = raw(pid::shift);
    raw_.sideband = raw(pid::sideband);
    raw_.spread = raw(pid::spread);
    raw_.phase = raw(pid::phase);
    raw_.antiRefl = raw(pid::antiRefl);
    raw_.smear = raw(pid::smear);
    raw_.hp = raw(pid::hp);
    raw_.lp = raw(pid::lp);
    raw_.lfoShape = raw(pid::lfoShape);
    raw_.lfoSync = raw(pid::lfoSync);
    raw_.lfoRate = raw(pid::lfoRate);
    raw_.lfoNote = raw(pid::lfoNote);
    raw_.lfoAmt = raw(pid::lfoAmt);
    raw_.lfoStereo = raw(pid::lfoStereo);
    raw_.lfoTarget = raw(pid::lfoTarget);
    raw_.in = raw(pid::in);
    raw_.out = raw(pid::out);
    raw_.drive = raw(pid::drive);
    raw_.freeze = raw(pid::freeze);
    raw_.duck = raw(pid::duck);
    raw_.duckRel = raw(pid::duckRel);
    raw_.width = raw(pid::width);
    raw_.env = raw(pid::env);
    program_ = mmhell::initIndex();
}

mmhell::HellPatch MMHellProcessor::patch() const {
    const auto on = [](const std::atomic<float>* a) { return a->load() >= 0.5f; };
    const auto ix = [](const std::atomic<float>* a) { return static_cast<int>(std::lround(a->load())); };
    const auto v = [](const std::atomic<float>* a) { return static_cast<double>(a->load()); };
    mmhell::HellPatch p;
    p.sync = on(raw_.sync);
    p.note = ix(raw_.note);
    p.time = v(raw_.time);
    p.feedback = v(raw_.feedback);
    p.cross = on(raw_.cross);
    p.range = ix(raw_.range);
    p.shift = v(raw_.shift);
    p.sideband = v(raw_.sideband);
    p.spread = v(raw_.spread);
    p.phase = v(raw_.phase);
    p.antiRefl = on(raw_.antiRefl);
    p.smear = v(raw_.smear);
    p.hp = v(raw_.hp);
    p.lp = v(raw_.lp);
    p.lfoShape = ix(raw_.lfoShape);
    p.lfoSync = on(raw_.lfoSync);
    p.lfoRate = v(raw_.lfoRate);
    p.lfoNote = ix(raw_.lfoNote);
    p.lfoAmt = v(raw_.lfoAmt);
    p.lfoStereo = on(raw_.lfoStereo);
    p.lfoTarget = ix(raw_.lfoTarget);
    p.inDb = v(raw_.in);
    p.drive = v(raw_.drive);
    p.duck = v(raw_.duck);
    p.duckRel = v(raw_.duckRel);
    p.width = v(raw_.width);
    p.env = v(raw_.env);
    return p;
}

void MMHellProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    hell_.prepare(sampleRate);
    meters.sampleRate = sampleRate;
    wetTmp_.assign(static_cast<size_t>(std::max(4096, samplesPerBlock * 2)), 0.f);
    lfo_.store(std::numeric_limits<float>::quiet_NaN());
}

void MMHellProcessor::reset() { hell_.reset(); }

bool MMHellProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

void MMHellProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    // la derniere note recue (RANGE MIDI), gardee apres son relachement
    for (const auto m : midi) {
        const auto msg = m.getMessage();
        if (msg.isNoteOn()) noteHz_.store(juce::MidiMessage::getMidiNoteInHertz(msg.getNoteNumber()), std::memory_order_relaxed);
    }
    midi.clear();
    double bpm = 120;
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
            if (const auto b = pos->getBpm())
                if (*b > 0) bpm = *b;
    bpm_.store(bpm, std::memory_order_relaxed);
    if (buffer.getNumChannels() < 2 || n <= 0) return;
    // une entree mono : la meme a droite
    if (getTotalNumInputChannels() == 1) buffer.copyFrom(1, 0, buffer, 0, 0, n);
    const double t0 = juce::Time::getMillisecondCounterHiRes();
    // l'entree : la crete (la face) et les coups (l'ECHO MAP s'allume quand le vrai signal revient)
    {
        const float* L = buffer.getReadPointer(0);
        const float* R = buffer.getReadPointer(1);
        const double sr = meters.sampleRate.load();
        const float aF = 1.f - std::exp(-1.f / (0.002f * static_cast<float>(sr))), aS = 1.f - std::exp(-1.f / (0.12f * static_cast<float>(sr)));
        float pk = 0;
        for (int i = 0; i < n; ++i) {
            const float x = std::max(std::fabs(L[i]), std::fabs(R[i]));
            pk = std::max(pk, x);
            inEnvFast_ += (x - inEnvFast_) * aF;
            inEnvSlow_ += (x - inEnvSlow_) * aS;
            ++sinceOnset_;
            if (inEnvFast_ > 0.02f && inEnvFast_ > inEnvSlow_ * 2.2f && sinceOnset_ > static_cast<int>(0.09 * sr)) {
                sinceOnset_ = 0;
                meters.onsetAt.store(counter_ + i);
                meters.onsetCount.fetch_add(1);
            }
        }
        meters.inPeak.store(std::max(pk, meters.inPeak.load() * 0.8f));
    }
    auto settings = mmhell::settingsOf(patch(), static_cast<double>(raw_.mix->load()), bpm, noteHz_.load(std::memory_order_relaxed));
    settings.freeze = raw_.freeze->load() >= 0.5f;
    hell_.set(settings, bpm);
    if (static_cast<int>(wetTmp_.size()) < n) wetTmp_.assign(static_cast<size_t>(n), 0.f); // un hote qui depasse sa taille de bloc
    hell_.process(buffer.getWritePointer(0), buffer.getWritePointer(1), n, wetTmp_.data());
    {
        int64_t w = meters.wetWritten.load(std::memory_order_relaxed);
        const bool on = hell_.active();
        for (int i = 0; i < n; ++i, ++w) meters.wet[static_cast<size_t>(w & (HellMeters::kWetSize - 1))].store(on ? wetTmp_[static_cast<size_t>(i)] : 0.f, std::memory_order_relaxed);
        meters.wetWritten.store(w, std::memory_order_release);
    }
    // OUTPUT : glisse (pas de clic), 0 dB = rien ne change au bit pres
    const float odb = raw_.out->load();
    // a 0 dB (a l'arrondi du parametre pres : la grille de 0.01 dB ne retombe pas toujours pile sur 0), rien ne change
    const float og = std::fabs(odb) < 0.005f ? 1.f : juce::Decibels::decibelsToGain(odb);
    if (og != 1.f || outGain_ != 1.f) {
        buffer.applyGainRamp(0, n, outGain_, og);
        outGain_ = og;
    }
    counter_ += n;
    meters.now.store(counter_);
    meters.outPeak.store(std::max(buffer.getMagnitude(0, n), meters.outPeak.load() * 0.8f));
    meters.duck.store(hell_.active() ? static_cast<float>(hell_.duckValue()) : 0.f);
    meters.env.store(hell_.active() ? static_cast<float>(hell_.envValue()) : 0.f);
    meters.freeze.store(hell_.active() ? static_cast<float>(hell_.freezeValue()) : 0.f);
    lfo_.store(hell_.active() ? static_cast<float>(hell_.lfoValue()) : std::numeric_limits<float>::quiet_NaN(), std::memory_order_relaxed);
    const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
    const double blockMs = 1000.0 * n / std::max(1000.0, meters.sampleRate.load());
    meters.cpu.store(meters.cpu.load() * 0.9f + 0.1f * static_cast<float>(ms / blockMs));
}

int MMHellProcessor::getNumPrograms() { return static_cast<int>(mmhell::factory().size()); }

const juce::String MMHellProcessor::getProgramName(int index) {
    const auto& b = mmhell::factory();
    return index >= 0 && index < static_cast<int>(b.size()) ? juce::String(b[static_cast<size_t>(index)].name) : juce::String();
}

void MMHellProcessor::setCurrentProgram(int index) {
    // un hote qui repose le programme courant (a la reouverture d'un projet) ne doit rien changer
    if (index == program_.load()) return;
    loadPreset(index);
}

void MMHellProcessor::loadPreset(int index) {
    const auto& b = mmhell::factory();
    if (index < 0 || index >= static_cast<int>(b.size())) return;
    const mmhell::HellPatch& p = b[static_cast<size_t>(index)].p;
    program_.store(index);
    const auto put = [this](const char* id, float value) {
        if (auto* prm = apvts.getParameter(id)) {
            const float v = prm->convertTo0to1(value);
            if (std::fabs(prm->getValue() - v) < 1e-7f) return;
            prm->beginChangeGesture();
            prm->setValueNotifyingHost(v);
            prm->endChangeGesture();
        }
    };
    const auto b01 = [](bool x) { return x ? 1.f : 0.f; };
    const auto f = [](double x) { return static_cast<float>(x); };
    put(pid::sync, b01(p.sync));
    put(pid::note, f(p.note));
    put(pid::time, f(p.time));
    put(pid::feedback, f(p.feedback));
    put(pid::cross, b01(p.cross));
    put(pid::range, f(p.range));
    put(pid::shift, f(p.shift));
    put(pid::sideband, f(p.sideband));
    put(pid::spread, f(p.spread));
    put(pid::phase, f(p.phase));
    put(pid::antiRefl, b01(p.antiRefl));
    put(pid::smear, f(p.smear));
    put(pid::hp, f(p.hp));
    put(pid::lp, f(p.lp));
    put(pid::lfoShape, f(p.lfoShape));
    put(pid::lfoSync, b01(p.lfoSync));
    put(pid::lfoRate, f(p.lfoRate));
    put(pid::lfoNote, f(p.lfoNote));
    put(pid::lfoAmt, f(p.lfoAmt));
    put(pid::lfoStereo, b01(p.lfoStereo));
    put(pid::lfoTarget, f(p.lfoTarget));
    put(pid::in, f(p.inDb));
    put(pid::drive, f(p.drive));
    put(pid::duck, f(p.duck));
    put(pid::duckRel, f(p.duckRel));
    put(pid::width, f(p.width));
    put(pid::env, f(p.env));
    if (raw_.mix->load() <= 0.f) put(pid::mix, kDefaultMix);
}

void MMHellProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto st = apvts.copyState();
    st.setProperty("faceW", editorW_.load(), nullptr); // v2.0 (l'editorW de la v1 est ignore : la face s'ouvre plus grand)
    st.setProperty("program", program_.load(), nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary(*xml, destData);
}

void MMHellProcessor::setStateInformation(const void* data, int sizeInBytes) {
    const auto xml = getXmlFromBinary(data, sizeInBytes);
    if (!xml || !xml->hasTagName(apvts.state.getType())) return;
    const auto t = juce::ValueTree::fromXml(*xml);
    apvts.replaceState(t);
    setEditorWidth(static_cast<int>(t.getProperty("faceW", kEditorDefaultW)));
    program_.store(juce::jlimit(0, getNumPrograms() - 1, static_cast<int>(t.getProperty("program", mmhell::initIndex()))));
}

juce::AudioProcessorEditor* MMHellProcessor::createEditor() {
#if MMHELL_HEADLESS
    return nullptr;
#else
    return new MMHellEditor(*this);
#endif
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MMHellProcessor(); }
