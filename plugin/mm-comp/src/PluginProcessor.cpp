#include "PluginProcessor.h"

#include "PluginEditor.h"
#include "Presets.h"

namespace mmcomp
{
using namespace juce;

MMCompProcessor::MMCompProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MMCOMP", createLayout())
{
    for (auto& c : ccMap) c.store (-1);
    for (auto* p : getParameters())
        if (auto* rpm = dynamic_cast<RangedAudioParameter*> (p))
        {
            index[rpm->getParameterID()] = (int) plist.size();
            plist.push_back (rpm);
            raw.push_back (apvts.getRawParameterValue (rpm->getParameterID()));
        }
    auto P_ = [this] (const char* pid) {
        auto* r = apvts.getRawParameterValue (pid);
        jassert (r != nullptr);
        return r;
    };
    rp.in = P_ ("in"); rp.thresh = P_ ("thresh"); rp.ratio = P_ ("ratio"); rp.attack = P_ ("attack"); rp.release = P_ ("release");
    rp.autorel = P_ ("autorel"); rp.knee = P_ ("knee"); rp.range = P_ ("range"); rp.hold = P_ ("hold"); rp.makeup = P_ ("makeup");
    rp.autogain = P_ ("autogain"); rp.mix = P_ ("mix"); rp.out = P_ ("out"); rp.chr = P_ ("char"); rp.color = P_ ("color"); rp.clip = P_ ("clip");
    rp.detect = P_ ("detect"); rp.link = P_ ("link"); rp.chmode = P_ ("chmode"); rp.schpf = P_ ("schpf"); rp.sclpf = P_ ("sclpf");
    rp.focusf = P_ ("focusf"); rp.focusg = P_ ("focusg"); rp.extsc = P_ ("extsc"); rp.listen = P_ ("listen"); rp.look = P_ ("look");
    rp.drumon = P_ ("drumon"); rp.trans = P_ ("trans"); rp.crunch = P_ ("crunch"); rp.damp = P_ ("damp"); rp.boom = P_ ("boom");
    rp.boomf = P_ ("boomf"); rp.boomd = P_ ("boomd");
}

float MMCompProcessor::get (const String& pid) const
{
    auto it = index.find (pid);
    return it == index.end() ? 0.0f : raw[(size_t) it->second]->load (std::memory_order_relaxed);
}
int MMCompProcessor::indexOf (const String& pid) const
{
    auto it = index.find (pid);
    return it == index.end() ? -1 : it->second;
}

bool MMCompProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (in != out || ! (out == AudioChannelSet::stereo() || out == AudioChannelSet::mono()))
        return false;
    if (l.inputBuses.size() > 1)
    {
        const auto sc = l.getChannelSet (true, 1);
        if (! (sc.isDisabled() || sc == AudioChannelSet::mono() || sc == AudioChannelSet::stereo()))
            return false;
    }
    return true;
}

void MMCompProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    Snapshot s;
    fillSnapshot (s);
    lastLatency = Engine::lookSamples (s.look, sampleRate);
    setLatencySamples (lastLatency);
    for (auto& r : bypassRing) r.fill (0.0f);
    bypassPos = 0;
}

void MMCompProcessor::fillSnapshot (Snapshot& s) const
{
    auto v = [] (P p) { return p->load (std::memory_order_relaxed); };
    auto on = [] (P p) { return p->load (std::memory_order_relaxed) > 0.5f; };
    s.in = v (rp.in); s.thresh = v (rp.thresh); s.ratio = v (rp.ratio); s.attack = v (rp.attack); s.release = v (rp.release);
    s.autoRel = on (rp.autorel); s.knee = v (rp.knee); s.range = v (rp.range); s.hold = v (rp.hold); s.makeup = v (rp.makeup);
    s.autoGain = on (rp.autogain); s.mix = v (rp.mix); s.out = v (rp.out); s.character = (int) v (rp.chr); s.color = v (rp.color);
    s.clip = on (rp.clip); s.detect = v (rp.detect); s.link = v (rp.link); s.chmode = (int) v (rp.chmode); s.schpf = v (rp.schpf);
    s.sclpf = v (rp.sclpf); s.focusf = v (rp.focusf); s.focusg = v (rp.focusg); s.extSc = on (rp.extsc); s.listen = on (rp.listen);
    s.look = v (rp.look);
    s.drumOn = on (rp.drumon); s.trans = v (rp.trans); s.crunch = v (rp.crunch); s.damp = v (rp.damp); s.boom = v (rp.boom);
    s.boomf = v (rp.boomf); s.boomd = v (rp.boomd);
}
Snapshot MMCompProcessor::snapshot() const
{
    Snapshot s;
    fillSnapshot (s);
    return s;
}

void MMCompProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals nd;
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        if (msg.isController())
            onCC (msg.getChannel() - 1, msg.getControllerNumber(), msg.getControllerValue());
    }
    auto main = getBusBuffer (buffer, true, 0);
    const AudioBuffer<float>* sc = nullptr;
    AudioBuffer<float> scBuf;
    if (getBusCount (true) > 1 && getBus (true, 1) != nullptr && getBus (true, 1)->isEnabled() && getBus (true, 1)->getNumberOfChannels() > 0)
    {
        scBuf = getBusBuffer (buffer, true, 1);
        sc = &scBuf;
    }
    for (int c = getMainBusNumInputChannels(); c < main.getNumChannels(); ++c)
        main.clear (c, 0, main.getNumSamples());
    Snapshot s;
    fillSnapshot (s);
    engine.process (main, sc, s);
    if (engine.latency() != lastLatency)
    {
        lastLatency = engine.latency();
        setLatencySamples (lastLatency);
    }
}

void MMCompProcessor::processBlockBypassed (AudioBuffer<float>& buffer, MidiBuffer&)
{
    auto main = getBusBuffer (buffer, true, 0);
    const int lat = jlimit (0, 4095, lastLatency);
    const int nc = jmin (2, main.getNumChannels());
    const int n = main.getNumSamples();
    int pos = bypassPos;
    for (int ch = 0; ch < nc; ++ch)
    {
        auto& ring = bypassRing[(size_t) ch];
        float* d = main.getWritePointer (ch);
        pos = bypassPos;
        for (int i = 0; i < n; ++i)
        {
            ring[(size_t) pos] = d[i];
            d[i] = ring[(size_t) ((pos - lat) & 4095)];
            pos = (pos + 1) & 4095;
        }
    }
    bypassPos = nc > 0 ? pos : bypassPos;
}

AudioProcessorEditor* MMCompProcessor::createEditor() { return new MMCompEditor (*this); }

// --- MIDI LEARN ---
void MMCompProcessor::onCC (int ch, int cc, int value)
{
    if (ch < 0 || ch > 15 || cc < 0 || cc > 127)
        return;
    const int k = ch * 128 + cc;
    lastCc.store (k);
    lastCcValue.store (value);
    const int l = learn_.load();
    if (l >= 0)
    {
        for (auto& c : ccMap) // un seul CC par reglage : l'ancien part
            if (c.load() == l) c.store (-1);
        ccMap[(size_t) k].store (l);
        learn_.store (-1);
        ++mapVersion;
    }
    const int i = ccMap[(size_t) k].load();
    if (i >= 0 && i < (int) plist.size())
        plist[(size_t) i]->setValueNotifyingHost ((float) value / 127.0f);
}
void MMCompProcessor::learn (int i)
{
    learn_.store (i >= 0 && i < (int) plist.size() ? i : -1);
    ++mapVersion;
}
void MMCompProcessor::unmap (int i)
{
    for (auto& c : ccMap)
        if (c.load() == i) c.store (-1);
    ++mapVersion;
}
void MMCompProcessor::unmapAll()
{
    for (auto& c : ccMap) c.store (-1);
    learn_.store (-1);
    ++mapVersion;
}
int MMCompProcessor::ccFor (int i) const
{
    for (int k = 0; k < 16 * 128; ++k)
        if (ccMap[(size_t) k].load() == i) return k;
    return -1;
}

// --- presets ---
int MMCompProcessor::getNumPrograms() { return (int) factoryPresets().size(); }
const String MMCompProcessor::getProgramName (int i)
{
    const auto& p = factoryPresets();
    return i >= 0 && i < (int) p.size() ? String (p[(size_t) i].name) : String();
}
void MMCompProcessor::setCurrentProgram (int i)
{
    const auto& bank = factoryPresets();
    if (i < 0 || i >= (int) bank.size())
        return;
    program = i;
    for (auto* rpm : plist)
        rpm->setValueNotifyingHost (rpm->getDefaultValue());
    for (const auto& [pid, v] : bank[(size_t) i].values)
        if (auto* rpm = apvts.getParameter (pid))
            rpm->setValueNotifyingHost (rpm->convertTo0to1 (v));
    presetName = bank[(size_t) i].name;
}

// --- etat ---
void MMCompProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<XmlElement> xml (state.createXml());
    xml->setAttribute ("uiPage", uiPage.load());
    xml->setAttribute ("winW", editorWidth.load());
    xml->setAttribute ("vuMode", vuMode.load());
    xml->setAttribute ("preset", presetName);
    xml->setAttribute ("program", program);
    auto* mm = xml->createNewChildElement ("MIDIMAP");
    for (int k = 0; k < 16 * 128; ++k)
    {
        const int i = ccMap[(size_t) k].load();
        if (i < 0 || i >= (int) plist.size()) continue;
        auto* e = mm->createNewChildElement ("CC");
        e->setAttribute ("ch", k / 128);
        e->setAttribute ("cc", k % 128);
        e->setAttribute ("id", plist[(size_t) i]->getParameterID());
    }
    copyXmlToBinary (*xml, dest);
}

void MMCompProcessor::setStateInformation (const void* data, int size)
{
    std::unique_ptr<XmlElement> xml (getXmlFromBinary (data, size));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    uiPage = jlimit (0, 3, xml->getIntAttribute ("uiPage", 0));
    editorWidth = xml->getIntAttribute ("winW", 0);
    vuMode = xml->getIntAttribute ("vuMode", 1);
    presetName = xml->getStringAttribute ("preset", "INIT");
    program = xml->getIntAttribute ("program", 0);
    for (auto& c : ccMap) c.store (-1);
    if (auto* mm = xml->getChildByName ("MIDIMAP"))
    {
        for (auto* e : mm->getChildIterator())
        {
            const int i = indexOf (e->getStringAttribute ("id"));
            const int k = jlimit (0, 15, e->getIntAttribute ("ch")) * 128 + jlimit (0, 127, e->getIntAttribute ("cc"));
            if (i >= 0) ccMap[(size_t) k].store (i);
        }
        xml->removeChildElement (mm, true);
    }
    ++mapVersion;
    apvts.replaceState (ValueTree::fromXml (*xml));
}
} // namespace mmcomp

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new mmcomp::MMCompProcessor(); }
