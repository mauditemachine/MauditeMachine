#include "PluginProcessor.h"

#include "PluginEditor.h"
#include "Presets.h"

namespace mmdisto
{
using namespace juce;

MMDistoProcessor::MMDistoProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true).withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MMDISTO", createLayout())
{
    for (auto* p : getParameters())
        if (auto* rpm = dynamic_cast<RangedAudioParameter*> (p))
        {
            rawIndex[rpm->getParameterID()] = (int) raw.size();
            raw.push_back (apvts.getRawParameterValue (rpm->getParameterID()));
        }
    auto P_ = [this] (const String& pid) {
        auto* r = apvts.getRawParameterValue (pid);
        jassert (r != nullptr);
        return r;
    };
    rp.in = P_ ("in"); rp.lowcut = P_ ("lowcut"); rp.thump = P_ ("thump"); rp.tone = P_ ("tone"); rp.punish = P_ ("punish");
    rp.highcut = P_ ("highcut"); rp.steep = P_ ("steep"); rp.autoGain = P_ ("auto"); rp.mix = P_ ("mix"); rp.out = P_ ("out");
    rp.quality = P_ ("quality"); rp.bands = P_ ("bands"); rp.xo1 = P_ ("xo1"); rp.xo2 = P_ ("xo2"); rp.chmode = P_ ("chmode");
    rp.bal = P_ ("bal"); rp.eatk = P_ ("eatk"); rp.erel = P_ ("erel"); rp.esens = P_ ("esens");
    for (int b = 0; b < kBands; ++b)
    {
        auto& B = rp.band[b];
        B.style = P_ (id::band (b, "style")); B.drive = P_ (id::band (b, "drive")); B.dyn = P_ (id::band (b, "dyn"));
        B.fb = P_ (id::band (b, "fb")); B.fbf = P_ (id::band (b, "fbf")); B.tone = P_ (id::band (b, "tone"));
        B.level = P_ (id::band (b, "level")); B.mix = P_ (id::band (b, "mix")); B.on = P_ (id::band (b, "on"));
        B.solo = P_ (id::band (b, "solo")); B.mute = P_ (id::band (b, "mute"));
    }
    for (int l = 0; l < 2; ++l)
        rp.lfo[l] = { P_ (id::lfo (l, "rate")), P_ (id::lfo (l, "sync")), P_ (id::lfo (l, "div")), P_ (id::lfo (l, "shape")) };
    for (int k = 0; k < kSlots; ++k)
        rp.slot[k] = { P_ (id::slot (k, "src")), P_ (id::slot (k, "dst")), P_ (id::slot (k, "amt")) };
}

float MMDistoProcessor::get (const String& pid) const
{
    auto it = rawIndex.find (pid);
    return it == rawIndex.end() ? 0.0f : raw[(size_t) it->second]->load (std::memory_order_relaxed);
}

bool MMDistoProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (in != out)
        return false;
    return out == AudioChannelSet::stereo() || out == AudioChannelSet::mono();
}

void MMDistoProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    Snapshot s;
    fillSnapshot (s);
    AudioBuffer<float> b (2, 1);
    b.clear();
    engine.process (b, s); // fixe la qualite (et donc la latence) avant de l'annoncer
    engine.reset();
    lastLatency = engine.latency();
    setLatencySamples (lastLatency);
    for (auto& r : bypassRing) r.fill (0.0f);
    bypassPos = 0;
}

void MMDistoProcessor::fillSnapshot (Snapshot& s)
{
    auto v = [] (P p) { return p->load (std::memory_order_relaxed); };
    auto on = [] (P p) { return p->load (std::memory_order_relaxed) > 0.5f; };
    s.in = v (rp.in);
    s.lowcut = v (rp.lowcut);
    s.thump = on (rp.thump);
    s.tone = v (rp.tone);
    s.punish = on (rp.punish);
    s.highcut = v (rp.highcut);
    s.steep = on (rp.steep);
    s.autoGain = on (rp.autoGain);
    s.mix = v (rp.mix);
    s.out = v (rp.out);
    s.quality = (int) v (rp.quality);
    s.bands = 1 + (int) v (rp.bands);
    s.xo1 = v (rp.xo1);
    s.xo2 = v (rp.xo2);
    s.midSide = on (rp.chmode);
    s.bal = v (rp.bal);
    for (int b = 0; b < kBands; ++b)
    {
        auto& B = s.band[b];
        const auto& R = rp.band[b];
        B.style = (int) v (R.style);
        B.drive = v (R.drive);
        B.dyn = v (R.dyn);
        B.fb = v (R.fb);
        B.fbf = v (R.fbf);
        B.tone = v (R.tone);
        B.level = v (R.level);
        B.mix = v (R.mix);
        B.on = on (R.on);
        B.solo = on (R.solo);
        B.mute = on (R.mute);
    }
    for (int l = 0; l < 2; ++l)
    {
        s.lfo[l].rate = v (rp.lfo[l].rate);
        s.lfo[l].sync = on (rp.lfo[l].sync);
        s.lfo[l].div = (int) v (rp.lfo[l].div);
        s.lfo[l].shape = (int) v (rp.lfo[l].shape);
    }
    s.eatk = v (rp.eatk);
    s.erel = v (rp.erel);
    s.esens = v (rp.esens);
    for (int k = 0; k < kSlots; ++k)
    {
        s.slot[k].src = (int) v (rp.slot[k].src);
        s.slot[k].dst = (int) v (rp.slot[k].dst);
        s.slot[k].amt = v (rp.slot[k].amt);
    }
}

void MMDistoProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals nd;
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());
    Snapshot s;
    fillSnapshot (s);
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            s.playing = pos->getIsPlaying();
            if (auto bpm = pos->getBpm()) s.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) { s.ppq = *ppq; s.hasPpq = true; }
        }
    engine.process (buffer, s);
    if (engine.latency() != lastLatency)
    {
        lastLatency = engine.latency();
        setLatencySamples (lastLatency);
    }
}

void MMDistoProcessor::processBlockBypassed (AudioBuffer<float>& buffer, MidiBuffer&)
{
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());
    const int lat = jlimit (0, 127, lastLatency);
    const int nc = jmin (2, buffer.getNumChannels());
    const int n = buffer.getNumSamples();
    int pos = bypassPos;
    for (int ch = 0; ch < nc; ++ch)
    {
        auto& ring = bypassRing[(size_t) ch];
        float* d = buffer.getWritePointer (ch);
        pos = bypassPos;
        for (int i = 0; i < n; ++i)
        {
            ring[(size_t) pos] = d[i];
            d[i] = ring[(size_t) ((pos - lat) & 127)];
            pos = (pos + 1) & 127;
        }
    }
    bypassPos = nc > 0 ? pos : bypassPos;
}

AudioProcessorEditor* MMDistoProcessor::createEditor() { return new MMDistoEditor (*this); }

// --- presets ---
int MMDistoProcessor::getNumPrograms() { return (int) factoryPresets().size(); }
const String MMDistoProcessor::getProgramName (int i)
{
    const auto& p = factoryPresets();
    return i >= 0 && i < (int) p.size() ? String (p[(size_t) i].name) : String();
}
void MMDistoProcessor::setCurrentProgram (int index)
{
    const auto& bank = factoryPresets();
    if (index < 0 || index >= (int) bank.size())
        return;
    program = index;
    for (auto* p : getParameters())
        if (auto* rpm = dynamic_cast<RangedAudioParameter*> (p))
            if (rpm->getParameterID() != "quality") // la qualite reste celle de l'instance, sauf si le preset la donne
                rpm->setValueNotifyingHost (rpm->getDefaultValue());
    for (const auto& [pid, v] : bank[(size_t) index].values)
        if (auto* rpm = apvts.getParameter (pid))
            rpm->setValueNotifyingHost (rpm->convertTo0to1 (v));
    presetName = bank[(size_t) index].name;
}

// --- etat ---
void MMDistoProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<XmlElement> xml (state.createXml());
    xml->setAttribute ("uiBand", uiBand.load());
    xml->setAttribute ("winW", editorWidth.load()); // editorW (avant le 7 dec) gardait toujours 640, le minimum : ignore
    xml->setAttribute ("preset", presetName);
    xml->setAttribute ("program", program);
    copyXmlToBinary (*xml, dest);
}

void MMDistoProcessor::setStateInformation (const void* data, int size)
{
    std::unique_ptr<XmlElement> xml (getXmlFromBinary (data, size));
    if (xml == nullptr || !xml->hasTagName (apvts.state.getType()))
        return;
    uiBand = jlimit (0, kBands - 1, xml->getIntAttribute ("uiBand", 0));
    editorWidth = xml->getIntAttribute ("winW", 0);
    presetName = xml->getStringAttribute ("preset", "INIT");
    program = xml->getIntAttribute ("program", 0);
    apvts.replaceState (ValueTree::fromXml (*xml));
}
} // namespace mmdisto

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new mmdisto::MMDistoProcessor(); }
