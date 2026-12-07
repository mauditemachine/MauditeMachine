#include "PluginProcessor.h"

#include "PluginEditor.h"
#include "Presets.h"

namespace mmverb
{
using namespace juce;

MMVerbProcessor::MMVerbProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true).withOutput ("Output", AudioChannelSet::stereo(), true)
                                          .withInput ("Sidechain", AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "MMVERB", createLayout())
{
    for (auto* p : getParameters())
        if (auto* rpm = dynamic_cast<RangedAudioParameter*> (p))
            raw[rpm->getParameterID()] = apvts.getRawParameterValue (rpm->getParameterID());
    auto P_ = [this] (const String& pid) {
        auto* r = apvts.getRawParameterValue (pid);
        jassert (r != nullptr);
        return r;
    };
    rp.space = P_ ("space"); rp.era = P_ ("era"); rp.decay = P_ ("decay"); rp.size = P_ ("size"); rp.presync = P_ ("presync");
    rp.predelay = P_ ("predelay"); rp.prediv = P_ ("prediv"); rp.early = P_ ("early"); rp.diffusion = P_ ("diffusion");
    rp.bloom = P_ ("bloom"); rp.bassmult = P_ ("bassmult"); rp.xover = P_ ("xover"); rp.damp = P_ ("damp"); rp.lowcut = P_ ("lowcut");
    rp.highcut = P_ ("highcut"); rp.moddepth = P_ ("moddepth"); rp.modrate = P_ ("modrate"); rp.shimmer = P_ ("shimmer");
    rp.shimpitch = P_ ("shimpitch"); rp.freeze = P_ ("freeze"); rp.duck = P_ ("duck"); rp.duckrel = P_ ("duckrel"); rp.gate = P_ ("gate");
    rp.in = P_ ("in"); rp.mix = P_ ("mix"); rp.width = P_ ("width"); rp.out = P_ ("out"); rp.wetonly = P_ ("wetonly");
    rp.drive = P_ ("drive"); rp.drivetype = P_ ("drivetype"); rp.decaysync = P_ ("decaysync"); rp.decaydiv = P_ ("decaydiv");
    rp.eqfreq = P_ ("eqfreq"); rp.eqgain = P_ ("eqgain"); rp.eqtilt = P_ ("eqtilt"); rp.blackhole = P_ ("blackhole"); rp.duckext = P_ ("duckext");
}

float MMVerbProcessor::get (const String& pid) const
{
    auto it = raw.find (pid);
    return it == raw.end() ? 0.0f : it->second->load (std::memory_order_relaxed);
}

bool MMVerbProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (in != out)
        return false;
    if (l.inputBuses.size() > 1)
    {
        const auto sc = l.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != AudioChannelSet::stereo() && sc != AudioChannelSet::mono())
            return false;
    }
    return out == AudioChannelSet::stereo() || out == AudioChannelSet::mono();
}

void MMVerbProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (0);
}

void MMVerbProcessor::fillSnapshot (Snapshot& s) const
{
    auto v = [] (P p) { return p->load (std::memory_order_relaxed); };
    auto on = [] (P p) { return p->load (std::memory_order_relaxed) > 0.5f; };
    s.space = (int) v (rp.space);
    s.era = (int) v (rp.era);
    s.decay = v (rp.decay);
    s.size = v (rp.size);
    s.presync = on (rp.presync);
    s.predelay = v (rp.predelay);
    s.prediv = (int) v (rp.prediv);
    s.early = v (rp.early);
    s.diffusion = v (rp.diffusion);
    s.bloom = v (rp.bloom);
    s.bassmult = v (rp.bassmult);
    s.xover = v (rp.xover);
    s.damp = v (rp.damp);
    s.lowcut = v (rp.lowcut);
    s.highcut = v (rp.highcut);
    s.moddepth = v (rp.moddepth);
    s.modrate = v (rp.modrate);
    s.shimmer = v (rp.shimmer);
    s.shimpitch = (int) v (rp.shimpitch);
    s.freeze = on (rp.freeze);
    s.duck = v (rp.duck);
    s.duckrel = v (rp.duckrel);
    s.gate = v (rp.gate);
    s.in = v (rp.in);
    s.mix = v (rp.mix);
    s.width = v (rp.width);
    s.out = v (rp.out);
    s.wetonly = on (rp.wetonly);
    s.drive = v (rp.drive);
    s.drivetype = (int) v (rp.drivetype);
    s.decaysync = on (rp.decaysync);
    s.decaydiv = (int) v (rp.decaydiv);
    s.eqfreq = v (rp.eqfreq);
    s.eqgain = v (rp.eqgain);
    s.eqtilt = v (rp.eqtilt);
    s.blackhole = v (rp.blackhole);
    s.duckext = on (rp.duckext);
    s.bpm = hostBpm.load();
    if (s.decaysync) s.decay = Engine::syncedDecay (s.decaydiv, s.bpm);
}

void MMVerbProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals nd;
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            hostPlaying = pos->getIsPlaying();
            if (auto bpm = pos->getBpm()) hostBpm = *bpm;
        }
    Snapshot s;
    fillSnapshot (s);
    auto mainIo = getBusBuffer (buffer, true, 0);
    if (getBusCount (true) > 1 && getBus (true, 1) != nullptr && getBus (true, 1)->isEnabled() && getBus (true, 1)->getNumberOfChannels() > 0)
    {
        auto sc = getBusBuffer (buffer, true, 1);
        engine.process (mainIo, s, &sc);
    }
    else
        engine.process (mainIo, s, nullptr);
}

AudioProcessorEditor* MMVerbProcessor::createEditor() { return new MMVerbEditor (*this); }

// --- presets ---
int MMVerbProcessor::getNumPrograms() { return (int) factoryPresets().size(); }
const String MMVerbProcessor::getProgramName (int i)
{
    const auto& p = factoryPresets();
    return i >= 0 && i < (int) p.size() ? String (p[(size_t) i].name) : String();
}
void MMVerbProcessor::setCurrentProgram (int index)
{
    const auto& bank = factoryPresets();
    if (index < 0 || index >= (int) bank.size())
        return;
    program = index;
    for (auto* p : getParameters())
        if (auto* rpm = dynamic_cast<RangedAudioParameter*> (p))
            if (rpm->getParameterID() != "mix" && rpm->getParameterID() != "wetonly") // le dosage reste celui de la piste
                rpm->setValueNotifyingHost (rpm->getDefaultValue());
    for (const auto& [pid, v] : bank[(size_t) index].values)
        if (auto* rpm = apvts.getParameter (pid))
            rpm->setValueNotifyingHost (rpm->convertTo0to1 (v));
    presetName = bank[(size_t) index].name;
}

// --- etat ---
void MMVerbProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<XmlElement> xml (state.createXml());
    xml->setAttribute ("winW", editorWidth.load());
    xml->setAttribute ("preset", presetName);
    xml->setAttribute ("program", program);
    copyXmlToBinary (*xml, dest);
}

void MMVerbProcessor::setStateInformation (const void* data, int size)
{
    std::unique_ptr<XmlElement> xml (getXmlFromBinary (data, size));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    editorWidth = xml->getIntAttribute ("winW", 0);
    presetName = xml->getStringAttribute ("preset", "INIT");
    program = xml->getIntAttribute ("program", 0);
    apvts.replaceState (ValueTree::fromXml (*xml));
}
} // namespace mmverb

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new mmverb::MMVerbProcessor(); }
