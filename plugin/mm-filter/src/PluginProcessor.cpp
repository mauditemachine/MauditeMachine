#include "PluginProcessor.h"

#include "PluginEditor.h"
#include "Presets.h"

namespace mmfilter
{
using namespace juce;

MMFilterProcessor::MMFilterProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "MMFILTER", createLayout())
{
    for (auto* p : getParameters())
        if (auto* rpm = dynamic_cast<RangedAudioParameter*> (p))
            raw[rpm->getParameterID()] = apvts.getRawParameterValue (rpm->getParameterID());
#define MMF_SET(n)                                                                                                                                                           \
    rp.n = apvts.getRawParameterValue (#n);                                                                                                                                  \
    jassert (rp.n != nullptr);
    MMF_PARAMS (MMF_SET)
#undef MMF_SET
}

float MMFilterProcessor::get (const String& pid) const
{
    auto it = raw.find (pid);
    return it == raw.end() ? 0.0f : it->second->load (std::memory_order_relaxed);
}

bool MMFilterProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (in != out)
        return false;
    if (out != AudioChannelSet::stereo() && out != AudioChannelSet::mono())
        return false;
    if (l.inputBuses.size() > 1)
    {
        const auto sc = l.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != AudioChannelSet::stereo() && sc != AudioChannelSet::mono())
            return false;
    }
    return true;
}

void MMFilterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    midiEv.reserve (1024);
    Snapshot s;
    fillSnapshot (s);
    reportedLatency = engine.latencySamples (s);
    setLatencySamples (reportedLatency);
}

void MMFilterProcessor::fillSnapshot (Snapshot& s) const
{
#define MMF_GET(n) s.n = rp.n->load (std::memory_order_relaxed);
    MMF_PARAMS (MMF_GET)
#undef MMF_GET
    s.bpm = hostBpm.load();
    s.playing = hostPlaying.load();
    s.ppq = lastPpq;
}

void MMFilterProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals nd;
    auto main = getBusBuffer (buffer, true, 0);
    const int mainIn = getChannelCountOfBus (true, 0);
    for (int c = mainIn; c < main.getNumChannels(); ++c)
        main.clear (c, 0, main.getNumSamples());
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            if (auto bpm = pos->getBpm()) hostBpm = *bpm;
            if (auto q = pos->getPpqPosition()) lastPpq = *q;
        }
    hostPlaying = playing;
    Snapshot s;
    fillSnapshot (s);
    AudioBuffer<float> scBuf;
    const AudioBuffer<float>* sc = nullptr;
    if (getBusCount (true) > 1 && getChannelCountOfBus (true, 1) > 0)
    {
        scBuf = getBusBuffer (buffer, true, 1);
        sc = &scBuf;
    }
    // AUTO SHIFT : la latence suit RANGE / LIVE / ON
    const int lat = engine.latencySamples (s);
    if (lat != reportedLatency)
    {
        reportedLatency = lat;
        setLatencySamples (lat);
    }
    midiEv.clear();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        MidiEv e;
        e.pos = meta.samplePosition;
        if (m.isNoteOn()) { e.type = 1; e.note = m.getNoteNumber(); }
        else if (m.isNoteOff()) { e.type = 0; e.note = m.getNoteNumber(); }
        else if (m.isPitchWheel()) { e.type = 2; e.val = (float) (m.getPitchWheelValue() - 8192) / 8192.0f; }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) e.type = 3;
        else continue;
        if (midiEv.size() < 1024) midiEv.push_back (e);
    }
    engine.process (main, sc, s, midiEv.data(), (int) midiEv.size());
    midi.clear();
}

AudioProcessorEditor* MMFilterProcessor::createEditor() { return new MMFilterEditor (*this); }

// --- presets ---
int MMFilterProcessor::getNumPrograms() { return (int) factoryPresets().size(); }
const String MMFilterProcessor::getProgramName (int i)
{
    const auto& p = factoryPresets();
    return i >= 0 && i < (int) p.size() ? String (p[(size_t) i].name) : String();
}
void MMFilterProcessor::setCurrentProgram (int index)
{
    const auto& bank = factoryPresets();
    if (index < 0 || index >= (int) bank.size())
        return;
    program = index;
    for (auto* p : getParameters())
        if (auto* rpm = dynamic_cast<RangedAudioParameter*> (p))
            if (rpm->getParameterID() != "mix" && ! rpm->getParameterID().startsWith ("sc")) // le dosage et le sidechain restent ceux de la piste
                rpm->setValueNotifyingHost (rpm->getDefaultValue());
    for (const auto& [pid, v] : bank[(size_t) index].values)
        if (auto* rpm = apvts.getParameter (pid))
            rpm->setValueNotifyingHost (rpm->convertTo0to1 (v));
    presetName = bank[(size_t) index].name;
}

// --- etat ---
void MMFilterProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<XmlElement> xml (state.createXml());
    xml->setAttribute ("winW", editorWidth.load());
    xml->setAttribute ("preset", presetName);
    xml->setAttribute ("program", program);
    xml->setAttribute ("page", page.load());
    copyXmlToBinary (*xml, dest);
}

void MMFilterProcessor::setStateInformation (const void* data, int size)
{
    std::unique_ptr<XmlElement> xml (getXmlFromBinary (data, size));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    editorWidth = xml->getIntAttribute ("winW", 0);
    presetName = xml->getStringAttribute ("preset", "INIT");
    program = xml->getIntAttribute ("program", 0);
    page = jlimit (0, 2, xml->getIntAttribute ("page", 0));
    apvts.replaceState (ValueTree::fromXml (*xml));
}
} // namespace mmfilter

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new mmfilter::MMFilterProcessor(); }
