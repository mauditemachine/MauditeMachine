#include "PluginProcessor.h"

#include "PluginEditor.h"
#include "Presets.h"

namespace mmdelay
{
using namespace juce;

MMDelayProcessor::MMDelayProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true).withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MMDELAY", createLayout())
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
    rp.sync = P_ ("sync"); rp.link = P_ ("link"); rp.timel = P_ ("timel"); rp.timer = P_ ("timer"); rp.divl = P_ ("divl");
    rp.divr = P_ ("divr"); rp.offset = P_ ("offset"); rp.mode = P_ ("mode"); rp.head1 = P_ ("head1"); rp.head2 = P_ ("head2");
    rp.head3 = P_ ("head3"); rp.engine = P_ ("engine"); rp.fb = P_ ("fb"); rp.drive = P_ ("drive"); rp.wow = P_ ("wow");
    rp.flutter = P_ ("flutter"); rp.diffuse = P_ ("diffuse"); rp.pitch = P_ ("pitch"); rp.reverse = P_ ("reverse");
    rp.freeze = P_ ("freeze"); rp.lowcut = P_ ("lowcut"); rp.highcut = P_ ("highcut"); rp.duck = P_ ("duck");
    rp.duckrel = P_ ("duckrel"); rp.modrate = P_ ("modrate"); rp.moddepth = P_ ("moddepth"); rp.in = P_ ("in"); rp.mix = P_ ("mix");
    rp.width = P_ ("width"); rp.out = P_ ("out"); rp.wetonly = P_ ("wetonly");
}

float MMDelayProcessor::get (const String& pid) const
{
    auto it = rawIndex.find (pid);
    return it == rawIndex.end() ? 0.0f : raw[(size_t) it->second]->load (std::memory_order_relaxed);
}

bool MMDelayProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (in != out)
        return false;
    return out == AudioChannelSet::stereo() || out == AudioChannelSet::mono();
}

void MMDelayProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (0);
}

void MMDelayProcessor::fillSnapshot (Snapshot& s) const
{
    auto v = [] (P p) { return p->load (std::memory_order_relaxed); };
    auto on = [] (P p) { return p->load (std::memory_order_relaxed) > 0.5f; };
    s.sync = on (rp.sync);
    s.link = on (rp.link);
    s.timel = v (rp.timel);
    s.timer = v (rp.timer);
    s.divl = (int) v (rp.divl);
    s.divr = (int) v (rp.divr);
    s.offset = v (rp.offset);
    s.mode = (int) v (rp.mode);
    s.head[0] = on (rp.head1);
    s.head[1] = on (rp.head2);
    s.head[2] = on (rp.head3);
    s.engine = (int) v (rp.engine);
    s.fb = v (rp.fb);
    s.drive = v (rp.drive);
    s.wow = v (rp.wow);
    s.flutter = v (rp.flutter);
    s.diffuse = v (rp.diffuse);
    s.pitch = v (rp.pitch);
    s.reverse = on (rp.reverse);
    s.freeze = on (rp.freeze);
    s.lowcut = v (rp.lowcut);
    s.highcut = v (rp.highcut);
    s.duck = v (rp.duck);
    s.duckrel = v (rp.duckrel);
    s.modrate = v (rp.modrate);
    s.moddepth = v (rp.moddepth);
    s.in = v (rp.in);
    s.mix = v (rp.mix);
    s.width = v (rp.width);
    s.out = v (rp.out);
    s.wetonly = on (rp.wetonly);
    s.bpm = hostBpm.load();
}

void MMDelayProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals nd;
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            hostPlaying = pos->getIsPlaying();
            if (auto bpm = pos->getBpm()) hostBpm = *bpm;
            if (auto ppq = pos->getPpqPosition())
                hostPpq = *ppq + (double) buffer.getNumSamples() / jmax (1000.0, getSampleRate()) * hostBpm.load() / 60.0;
        }
    Snapshot s;
    fillSnapshot (s);
    engine.process (buffer, s);
}

AudioProcessorEditor* MMDelayProcessor::createEditor() { return new MMDelayEditor (*this); }

// --- presets ---
int MMDelayProcessor::getNumPrograms() { return (int) factoryPresets().size(); }
const String MMDelayProcessor::getProgramName (int i)
{
    const auto& p = factoryPresets();
    return i >= 0 && i < (int) p.size() ? String (p[(size_t) i].name) : String();
}
void MMDelayProcessor::setCurrentProgram (int index)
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
void MMDelayProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<XmlElement> xml (state.createXml());
    xml->setAttribute ("winW", editorWidth.load()); // editorW (v1) et faceW (v2) gardaient toujours 640 (le minimum, bogue de l'ouverture) : ignores
    xml->setAttribute ("preset", presetName);
    xml->setAttribute ("program", program);
    copyXmlToBinary (*xml, dest);
}

void MMDelayProcessor::setStateInformation (const void* data, int size)
{
    std::unique_ptr<XmlElement> xml (getXmlFromBinary (data, size));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    editorWidth = xml->getIntAttribute ("winW", 0);
    presetName = xml->getStringAttribute ("preset", "INIT");
    program = xml->getIntAttribute ("program", 0);
    apvts.replaceState (ValueTree::fromXml (*xml));
}
} // namespace mmdelay

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new mmdelay::MMDelayProcessor(); }
