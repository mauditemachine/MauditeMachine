#include "PluginProcessor.h"

#include "Analysis.h"

#ifndef MMDECKS_HEADLESS
 #include "PluginEditor.h"
#endif

namespace mmdecks
{
const double MMDecksProcessor::kFxTimes[6] = { 0.25, 0.5, 0.75, 1.0, 2.0, 4.0 };
const char* MMDecksProcessor::kFxTimeNames[6] = { "1/4", "1/2", "3/4", "1", "2", "4" };
const int MMDecksProcessor::kLooperBars[4] = { 1, 2, 4, 8 };

namespace
{
const char* kChNames[4] = { "OLD 1", "OLD 2", "A", "B" };
const char* kFxNames[7] = { "OVERDRIVE", "CRUSH", "CHORUS", "FLANGER", "TRANS", "DUB ECHO", "REVERB" };

juce::String chId (int c, const char* what) { return "ch" + juce::String (c + 1) + what; }

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto f01 = [&] (const String& id, const String& name, float def) {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f), def));
    };
    for (int c = 0; c < 4; ++c)
    {
        const String n (kChNames[c]);
        f01 (chId (c, "gain"), n + " GAIN", 0.5f);
        f01 (chId (c, "hi"), n + " HI", 0.5f);
        f01 (chId (c, "mid"), n + " MID", 0.5f);
        f01 (chId (c, "low"), n + " LOW", 0.5f);
        f01 (chId (c, "filter"), n + " FILTER", 0.5f);
        f01 (chId (c, "fader"), n + " FADER", c < 2 ? 1.0f : 0.8f);
    }
    f01 ("master", "MASTER", 0.8f);
    for (int i = 0; i < 7; ++i)
        f01 ("fx" + String (i), kFxNames[i], 0.0f);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "fxTime", 1 }, "FX TIME", StringArray { "1/4", "1/2", "3/4", "1", "2", "4" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "fxTo", 1 }, "FX TO", StringArray { "ALL (1)", "ALL (2)", "A", "B", "ALL" }, 4));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "pitchA", 1 }, "DECK A PITCH", NormalisableRange<float> (-1.0f, 1.0f), 0.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "pitchB", 1 }, "DECK B PITCH", NormalisableRange<float> (-1.0f, 1.0f), 0.0f));
    // v3 (toujours en fin de liste)
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "looperBars", 1 }, "LOOPER BARS", StringArray { "1", "2", "4", "8" }, 2));
    f01 ("looperLevel", "LOOPER LEVEL", 0.8f);
    return l;
}

// Decode un fichier en 16 bits stereo, et en meme temps sa version mono ramenee vers ~11 kHz pour l'analyse
// La forme d'onde de l'ecran : par tranche, la crete et l'energie des basses (< 200 Hz), des mediums et des aigus (> 3 kHz)
struct WaveBuilder
{
    explicit WaveBuilder (double sr) : per (juce::jmax (1, (int) std::lround (sr / TrackData::kWaveRate)))
    {
        aLo = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * 200.0f / (float) sr);
        aHi = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * 3000.0f / (float) sr);
    }
    void add (float x)
    {
        lo += aLo * (x - lo);
        lp3 += aHi * (x - lp3);
        const float hi = x - lp3, mid = lp3 - lo;
        pk = juce::jmax (pk, std::abs (x));
        bl = juce::jmax (bl, std::abs (lo));
        bm = juce::jmax (bm, std::abs (mid));
        bh = juce::jmax (bh, std::abs (hi));
        if (++count >= per)
            flush();
    }
    void flush()
    {
        v.insert (v.end(), { pk, bl, bm, bh });
        pk = bl = bm = bh = 0;
        count = 0;
    }
    std::vector<uint8_t> bytes()
    {
        if (count > 0)
            flush();
        float top[4] = { 1e-4f, 1e-4f, 1e-4f, 1e-4f };
        for (size_t i = 0; i < v.size(); ++i)
            top[i % 4] = juce::jmax (top[i % 4], v[i]);
        std::vector<uint8_t> out (v.size());
        for (size_t i = 0; i < v.size(); ++i)
        {
            // chaque bande a sa propre echelle, la crete garde la sienne ; une racine pour voir les passages calmes
            const float x = std::sqrt (juce::jlimit (0.0f, 1.0f, v[i] / top[i % 4]));
            out[i] = (uint8_t) juce::jlimit (0, 255, (int) std::lround (x * 255.0f));
        }
        return out;
    }
    int per, count = 0;
    float aLo = 0, aHi = 0, lo = 0, lp3 = 0, pk = 0, bl = 0, bm = 0, bh = 0;
    std::vector<float> v;
};

bool decodeFile (juce::AudioFormatManager& fm, const juce::File& f, TrackData& t, std::vector<float>* monoDec, double& monoSr,
                 juce::String& error, bool withWave = false)
{
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
    if (r == nullptr)
    {
        error = "FORMAT NON LU";
        return false;
    }
    const juce::int64 len = r->lengthInSamples;
    if (len <= 0 || len > (juce::int64) (r->sampleRate * 60 * 60 * 3)) // 3 h au plus
    {
        error = len <= 0 ? "FICHIER VIDE" : "TROP LONG (3 H MAX)";
        return false;
    }
    t.sampleRate = r->sampleRate;
    t.numSamples = (int) len;
    t.left.resize ((size_t) len);
    t.right.resize ((size_t) len);
    const int d = juce::jmax (1, (int) std::lround (r->sampleRate / 11025.0));
    monoSr = r->sampleRate / d;
    if (monoDec != nullptr)
        monoDec->assign ((size_t) (len / d), 0.0f);
    const int block = 65536;
    juce::AudioBuffer<float> buf (2, block);
    std::unique_ptr<WaveBuilder> wb;
    if (withWave)
        wb = std::make_unique<WaveBuilder> (r->sampleRate);
    for (juce::int64 pos = 0; pos < len; pos += block)
    {
        const int n = (int) juce::jmin ((juce::int64) block, len - pos);
        buf.clear();
        r->read (&buf, 0, n, pos, true, true);
        const float* L = buf.getReadPointer (0);
        const float* R = r->numChannels > 1 ? buf.getReadPointer (1) : L;
        for (int i = 0; i < n; ++i)
        {
            t.left[(size_t) (pos + i)] = (int16_t) juce::jlimit (-32768, 32767, (int) std::lround (L[i] * 32767.0f));
            t.right[(size_t) (pos + i)] = (int16_t) juce::jlimit (-32768, 32767, (int) std::lround (R[i] * 32767.0f));
            if (wb != nullptr)
                wb->add (0.5f * (L[i] + R[i]));
            if (monoDec != nullptr)
            {
                const juce::int64 k = (pos + i) / d;
                if (k < (juce::int64) monoDec->size())
                    (*monoDec)[(size_t) k] += 0.5f * (L[i] + R[i]) / d;
            }
        }
    }
    if (wb != nullptr)
        t.wave = wb->bytes();
    return true;
}

juce::String titleFor (const juce::File& f) { return f.getFileNameWithoutExtension().replaceCharacter ('_', ' ').trim(); }

juce::String lengthText (double s)
{
    if (s <= 0)
        return {};
    const int t = (int) std::lround (s);
    if (t >= 3600)
        return juce::String (t / 3600) + ":" + juce::String ((t / 60) % 60).paddedLeft ('0', 2) + ":" + juce::String (t % 60).paddedLeft ('0', 2);
    return juce::String (t / 60) + ":" + juce::String (t % 60).paddedLeft ('0', 2);
}

juce::String subFor (const juce::File& f, double len)
{
    juce::String s = f.getParentDirectory().getFileName() + ", " + f.getFileExtension().substring (1).toUpperCase();
    if (len > 0)
        s << ", " << lengthText (len);
    return s;
}
} // namespace

// ------------------------------------------------------------------------------------------------------------------

bool Recorder::start (const juce::File& f, double sr)
{
    stop();
    f.getParentDirectory().createDirectory();
    std::unique_ptr<juce::FileOutputStream> out (f.createOutputStream());
    if (out == nullptr)
        return false;
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (out.get(), sr, 2, 24, {}, 0));
    if (w == nullptr)
        return false;
    out.release();
    thread.startThread();
    writer = std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (w.release(), thread, 32768);
    file = f;
    started = juce::Time::currentTimeMillis();
    const juce::ScopedLock sl (lock);
    active = writer.get();
    return true;
}

juce::File Recorder::stop()
{
    {
        const juce::ScopedLock sl (lock);
        active = nullptr;
    }
    writer.reset();
    auto f = file;
    file = juce::File();
    return f;
}

void Recorder::write (const float* L, const float* R, int n)
{
    const juce::ScopedLock sl (lock);
    if (auto* w = active.load())
    {
        const float* ch[2] = { L, R };
        w->write (ch, n);
    }
}

// ------------------------------------------------------------------------------------------------------------------

class LoadJob : public juce::ThreadPoolJob
{
public:
    LoadJob (MMDecksProcessor& p, int d, juce::String path, double startSec)
        : juce::ThreadPoolJob ("load"), proc (p), deck (d), file (path), start (startSec), alive (p.alive)
    {
    }

    JobStatus runJob() override
    {
        auto t = std::make_shared<TrackData>();
        std::vector<float> mono;
        double monoSr = 0;
        juce::String error;
        // l'analyse deja faite (bibliotheque) evite de la refaire
        LibItem cached;
        bool haveCache = false;
        {
            const juce::ScopedLock sl (proc.libLock);
            for (auto& it : proc.library)
                if (it.path == file.getFullPathName() && it.analysed)
                {
                    cached = it;
                    haveCache = true;
                }
        }
        if (! decodeFile (proc.formats, file, *t, haveCache ? nullptr : &mono, monoSr, error, true))
        {
            {
                const juce::ScopedLock sl (proc.libLock);
                proc.loadError[(size_t) deck] = error;
            }
            proc.decks[(size_t) deck].setLoading (false);
            proc.log ("  -> deck " + juce::String (deck) + " ERROR " + error + " : " + file.getFullPathName());
            return jobHasFinished;
        }
        if (shouldExit())
            return jobHasFinished;
        t->path = file.getFullPathName();
        t->title = titleFor (file);
        if (haveCache)
        {
            t->bpm = cached.bpm;
            t->firstBeat = cached.firstBeat;
            t->key = cached.key;
        }
        else
        {
            const auto a = analyse (mono.data(), (int) mono.size(), monoSr);
            t->bpm = a.bpm;
            t->firstBeat = a.firstBeatSec;
            t->key = a.key;
        }
        {
            const juce::ScopedLock sl (proc.deckLoadLock[(size_t) deck]);
            proc.decks[(size_t) deck].setTrack (t);
            if (start > 0)
                proc.decks[(size_t) deck].seekSeconds (start);
            const juce::ScopedLock sl2 (proc.libLock);
            auto it = proc.cueMemory.find (t->path);
            if (it != proc.cueMemory.end())
                proc.decks[(size_t) deck].setHotCues (it->second);
        }
        {
            const juce::ScopedLock sl (proc.libLock);
            proc.loadError[(size_t) deck] = {};
        }
        proc.log ("  -> deck " + juce::String (deck) + " OK " + juce::String (t->lengthSec(), 1) + " s, " + juce::String (t->wave.size())
                  + " octets de forme d'onde, " + juce::String (t->bpm, 1) + " BPM : " + t->path);
        auto a = alive;
        auto* pp = &proc;
        const juce::String path = t->path;
        const double bpm = t->bpm, first = t->firstBeat, len = t->lengthSec();
        const juce::String key = t->key;
        juce::MessageManager::callAsync ([a, pp, path, bpm, first, key, len] {
            if (a->load())
                pp->applyAnalysis (path, bpm, first, key, len);
        });
        return jobHasFinished;
    }

private:
    MMDecksProcessor& proc;
    int deck;
    juce::File file;
    double start;
    std::shared_ptr<std::atomic<bool>> alive;
};

class AnalyseJob : public juce::ThreadPoolJob
{
public:
    AnalyseJob (MMDecksProcessor& p, juce::String path) : juce::ThreadPoolJob ("analyse"), proc (p), file (path), alive (p.alive) {}

    JobStatus runJob() override
    {
        TrackData t;
        std::vector<float> mono;
        double monoSr = 0;
        juce::String error;
        if (! decodeFile (proc.formats, file, t, &mono, monoSr, error) || shouldExit())
            return jobHasFinished;
        t.left = {};
        t.right = {};
        const auto r = analyse (mono.data(), (int) mono.size(), monoSr);
        auto a = alive;
        auto* pp = &proc;
        const juce::String path = file.getFullPathName();
        const double len = t.lengthSec();
        const juce::String key (r.key);
        const double bpm = r.bpm, first = r.firstBeatSec;
        juce::MessageManager::callAsync ([a, pp, path, bpm, first, key, len] {
            if (a->load())
                pp->applyAnalysis (path, bpm, first, key, len);
        });
        return jobHasFinished;
    }

private:
    MMDecksProcessor& proc;
    juce::File file;
    std::shared_ptr<std::atomic<bool>> alive;
};

// ------------------------------------------------------------------------------------------------------------------

MMDecksProcessor::MMDecksProcessor()
    : juce::AudioProcessor (BusesProperties()
                                .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                                .withInput ("Sidechain", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", makeLayout())
{
    formats.registerBasicFormats();
#ifdef JucePlugin_VersionString
    const juce::String version (JucePlugin_VersionString);
#else
    const juce::String version ("banc");
#endif
    logger.reset (juce::FileLogger::createDefaultAppLogger ("MM-DECKS", "MM-DECKS.log", "MM-DECKS " + version + " (" __DATE__ " " __TIME__ ")", 256 * 1024));
#if ! JUCE_MAC && JUCE_USE_MP3AUDIOFORMAT
    // (sur Mac, CoreAudio lit deja le MP3)
#endif
    for (auto& r : recDeck)
        r = std::make_unique<Recorder> (writerThread);
    recMix = std::make_unique<Recorder> (writerThread);
    for (int c = 0; c < 4; ++c)
    {
        p.gain[(size_t) c] = apvts.getRawParameterValue (chId (c, "gain"));
        p.hi[(size_t) c] = apvts.getRawParameterValue (chId (c, "hi"));
        p.mid[(size_t) c] = apvts.getRawParameterValue (chId (c, "mid"));
        p.low[(size_t) c] = apvts.getRawParameterValue (chId (c, "low"));
        p.filter[(size_t) c] = apvts.getRawParameterValue (chId (c, "filter"));
        p.fader[(size_t) c] = apvts.getRawParameterValue (chId (c, "fader"));
    }
    for (int i = 0; i < 7; ++i)
        p.fx[(size_t) i] = apvts.getRawParameterValue ("fx" + juce::String (i));
    p.master = apvts.getRawParameterValue ("master");
    p.fxTime = apvts.getRawParameterValue ("fxTime");
    p.fxTo = apvts.getRawParameterValue ("fxTo");
    p.pitch[0] = apvts.getRawParameterValue ("pitchA");
    p.pitch[1] = apvts.getRawParameterValue ("pitchB");
    p.looperBars = apvts.getRawParameterValue ("looperBars");
    p.looperLevel = apvts.getRawParameterValue ("looperLevel");
    filesRoot = juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    startScan();
}

MMDecksProcessor::~MMDecksProcessor()
{
    alive->store (false);
    for (auto& r : recDeck)
        r->stop();
    recMix->stop();
    loadPool.removeAllJobs (true, 20000);
    analysisPool.removeAllJobs (true, 20000);
    writerThread.stopThread (4000);
}

bool MMDecksProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    const auto in = l.getMainInputChannelSet();
    if (! in.isDisabled() && in != juce::AudioChannelSet::stereo() && in != juce::AudioChannelSet::mono())
        return false;
    if (l.inputBuses.size() > 1)
    {
        const auto sc = l.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::stereo() && sc != juce::AudioChannelSet::mono())
            return false;
    }
    return true;
}

void MMDecksProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxBlock = juce::jmax (64, samplesPerBlock);
    work.setSize (8, maxBlock);
    for (auto& d : decks)
        d.prepare (sr);
    for (auto& s : strips)
        s.prepare (sr);
    fx.prepare (sr, maxBlock);
    looper.prepare (sr);
}

void MMDecksProcessor::rememberCues (int d)
{
    auto t = decks[(size_t) d].getTrack();
    if (t == nullptr)
        return;
    const juce::ScopedLock sl (libLock);
    cueMemory[t->path] = decks[(size_t) d].getHotCues();
}

float MMDecksProcessor::pitchFactor (int d) const
{
    if (decks[(size_t) d].isSyncOn())
    {
        const float sp = syncPitch[(size_t) d].load();
        return 1.0f + sp * (float) kPitchRange;
    }
    return 1.0f + p.pitch[(size_t) d]->load() * (float) kPitchRange;
}

void MMDecksProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm())
                hostBpm = *b;
            if (auto q = pos->getPpqPosition())
                hostPpq = *q;
            hostPlaying = pos->getIsPlaying();
        }

    // SYNC : le tempo vise par chaque platine en SYNC (l'autre platine, sinon Ableton)
    for (int d = 0; d < 2; ++d)
    {
        auto& deck = decks[(size_t) d];
        if (! deck.isSyncOn())
            continue;
        auto t = deck.getTrack();
        if (t == nullptr || t->bpm <= 0)
            continue;
        auto& other = decks[(size_t) (1 - d)];
        auto ot = other.getTrack();
        // le meneur : Ableton (SYNC de la table), sinon l'autre platine (si elle n'est pas elle-meme en SYNC, ou si
        // elle joue et pas celle-ci), sinon Ableton
        const bool otherOk = ot != nullptr && ot->bpm > 0;
        const bool followOther = ! hostSync && otherOk && (! other.isSyncOn() || (other.isPlaying() && ! deck.isPlaying()));
        double target = hostBpm.load(), phase = hostPlaying ? std::fmod (hostPpq, 1.0) : -1;
        if (followOther)
        {
            const double of = other.isSyncOn() ? 1.0 + syncPitch[(size_t) (1 - d)].load() * kPitchRange
                                               : 1.0 + p.pitch[(size_t) (1 - d)]->load() * kPitchRange;
            target = ot->bpm * of;
            phase = other.isPlaying() ? other.beatPhase() : -1;
        }
        const double factor = target / t->bpm;
        syncPitch[(size_t) d] = (float) ((factor - 1.0) / kPitchRange);
        if (deck.consumeAlignRequest() && phase >= 0 && deck.isPlaying())
            deck.alignTo (phase);
    }

    for (int offset = 0; offset < total; offset += maxBlock)
    {
        const int n = juce::jmin (maxBlock, total - offset);
        work.clear();
        float* chL[4];
        float* chR[4];
        for (int c = 0; c < 4; ++c)
        {
            chL[c] = work.getWritePointer (c * 2);
            chR[c] = work.getWritePointer (c * 2 + 1);
        }
        // l'entree de la piste : telle quelle dans le master (voie 0 du tampon de travail, sans reglage)
        auto in = getBusBuffer (buffer, true, 0);
        if (in.getNumChannels() > 0)
        {
            juce::FloatVectorOperations::copy (chL[0], in.getReadPointer (0, offset), n);
            juce::FloatVectorOperations::copy (chR[0], in.getReadPointer (juce::jmin (1, in.getNumChannels() - 1), offset), n);
        }

        // le tempo des effets, du LOOPER et de l'ecran : la platine qui joue le plus fort, sinon Ableton ; le LOOPER
        // part sur le prochain temps de cette platine (lu avant qu'elle avance)
        double bpm = hostBpm.load(), toBeat = -1;
        {
            float best = 0;
            for (int d = 0; d < 2; ++d)
                if (decks[(size_t) d].isPlaying())
                {
                    const double b = decks[(size_t) d].effectiveBpm (pitchFactor (d));
                    const float lvl = faderToGain (p.fader[(size_t) (2 + d)]->load()) + 0.001f;
                    const double ph = decks[(size_t) d].beatPhase();
                    if (b > 0 && lvl > best)
                    {
                        best = lvl;
                        bpm = b;
                        toBeat = ph >= 0 ? (ph < 1e-6 ? 0.0 : (1.0 - ph)) * 60.0 / b * sr : -1;
                    }
                }
        }
        shownBpm = bpm;

        // voies A et B : les platines
        for (int d = 0; d < 2; ++d)
        {
            decks[(size_t) d].render (chL[2 + d], chR[2 + d], n, pitchFactor (d));
            recDeck[(size_t) d]->write (chL[2 + d], chR[2 + d], n);
        }

        const int timeIdx = juce::jlimit (0, 5, (int) p.fxTime->load());
        const double fxSec = kFxTimes[timeIdx] * 60.0 / juce::jmax (40.0, bpm);
        float amt[7];
        for (int i = 0; i < 7; ++i)
            amt[i] = p.fx[(size_t) i]->load();
        const int fxTo = juce::jlimit (0, 4, (int) p.fxTo->load()); // 2 = A, 3 = B, le reste = ALL

        for (int c = 2; c < 4; ++c)
        {
            strips[(size_t) c].process (chL[c], chR[c], n, p.gain[(size_t) c]->load(), p.hi[(size_t) c]->load(), p.mid[(size_t) c]->load(),
                                        p.low[(size_t) c]->load(), p.filter[(size_t) c]->load(), p.fader[(size_t) c]->load());
            if (fxTo == c)
                fx.process (chL[c], chR[c], n, amt, fxSec, bpm);
            meters[(size_t) c][0] = strips[(size_t) c].peakL;
            meters[(size_t) c][1] = strips[(size_t) c].peakR;
        }

        float* outL = buffer.getWritePointer (0, offset);
        float* outR = buffer.getWritePointer (buffer.getNumChannels() > 1 ? 1 : 0, offset);
        const float mg = masterKnobToGain (p.master->load());
        float pkL = 0, pkR = 0;
        // le master : l'entree + A + B, effets en ALL, le LOOPER par-dessus, gain MASTER, ecretage doux au-dela de 0 dBFS
        float* mL = chL[1];
        float* mR = chR[1];
        for (int i = 0; i < n; ++i)
        {
            mL[i] = chL[0][i] + chL[2][i] + chL[3][i];
            mR[i] = chR[0][i] + chR[2][i] + chR[3][i];
        }
        if (fxTo != 2 && fxTo != 3)
            fx.process (mL, mR, n, amt, fxSec, bpm);
        // le LOOPER enregistre le mix sans lui-meme (chL[0] sert de copie) et s'y ajoute
        juce::FloatVectorOperations::copy (chL[0], mL, n);
        juce::FloatVectorOperations::copy (chR[0], mR, n);
        looper.process (chL[0], chR[0], mL, mR, n, kLooperBars[juce::jlimit (0, 3, (int) p.looperBars->load())], bpm, toBeat,
                        masterKnobToGain (p.looperLevel->load()));
        for (int i = 0; i < n; ++i)
        {
            float l = mL[i] * mg, r = mR[i] * mg;
            if (std::abs (l) > 0.9f) l = (l > 0 ? 1.0f : -1.0f) * (0.9f + 0.1f * std::tanh ((std::abs (l) - 0.9f) * 10.0f));
            if (std::abs (r) > 0.9f) r = (r > 0 ? 1.0f : -1.0f) * (0.9f + 0.1f * std::tanh ((std::abs (r) - 0.9f) * 10.0f));
            outL[i] = l;
            outR[i] = r;
            pkL = juce::jmax (pkL, std::abs (l));
            pkR = juce::jmax (pkR, std::abs (r));
        }
        masterMeters[0] = pkL;
        masterMeters[1] = pkR;
        recMix->write (outL, outR, n);
    }
    // les autres canaux de sortie (s'il y en a) : silence
    for (int c = 2; c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, total);
}

// ------------------------------------------------------------------------------------------------------------------

juce::StringArray MMDecksProcessor::audioExtensions()
{
    return { ".wav", ".aif", ".aiff", ".flac", ".mp3", ".ogg", ".m4a", ".aac", ".alac", ".caf", ".wma" };
}

void MMDecksProcessor::addToLibrary (const juce::StringArray& paths)
{
    for (auto& path : paths)
    {
        const juce::File f (path);
        if (f.isDirectory())
        {
            juce::StringArray inner;
            for (const auto& e : juce::RangedDirectoryIterator (f, true, "*", juce::File::findFiles))
                if (audioExtensions().contains (e.getFile().getFileExtension(), true))
                    inner.add (e.getFile().getFullPathName());
            addToLibrary (inner);
            continue;
        }
        if (! audioExtensions().contains (f.getFileExtension(), true))
        {
            if (f.hasFileExtension ("m3u;m3u8"))
                openPlaylist (f);
            continue;
        }
        bool isNew = true;
        {
            const juce::ScopedLock sl (libLock);
            for (auto& it : library)
                if (it.path == path)
                    isNew = false;
            if (isNew)
            {
                LibItem it;
                it.path = path;
                it.title = titleFor (f);
                it.sub = subFor (f, 0);
                library.push_back (it);
            }
        }
        if (isNew)
            queueAnalysis (path);
    }
}

void MMDecksProcessor::queueAnalysis (const juce::String& path) { analysisPool.addJob (new AnalyseJob (*this, path), true); }

void MMDecksProcessor::applyAnalysis (const juce::String& path, double bpm, double first, const juce::String& key, double len)
{
    const juce::ScopedLock sl (libLock);
    for (auto& it : library)
        if (it.path == path)
        {
            it.bpm = bpm;
            it.firstBeat = first;
            it.key = key;
            it.lengthSec = len;
            it.sub = subFor (juce::File (path), len);
            it.analysed = true;
        }
    for (int d = 0; d < 2; ++d)
        if (deckPaths[(size_t) d] == path)
            for (auto& it : library)
                if (it.path == path)
                    it.played = true;
}

void MMDecksProcessor::log (const juce::String& line)
{
    if (logger != nullptr)
        logger->logMessage (juce::Time::getCurrentTime().formatted ("%H:%M:%S ") + line);
}

juce::String MMDecksProcessor::firstAudioIn (const juce::StringArray& paths)
{
    for (auto& f : paths)
        if (audioExtensions().contains (juce::File (f).getFileExtension(), true) && juce::File (f).existsAsFile())
            return f;
    for (auto& f : paths)
        if (juce::File (f).isDirectory())
        {
            auto inner = juce::File (f).findChildFiles (juce::File::findFiles, true);
            inner.sort();
            for (auto& g : inner)
                if (audioExtensions().contains (g.getFileExtension(), true))
                    return g.getFullPathName();
        }
    return {};
}

bool MMDecksProcessor::addAndLoad (const juce::StringArray& paths, int d, bool evenIfPlaying)
{
    addToLibrary (paths);
    log ("ADD " + juce::String (paths.size()) + " -> deck " + juce::String (d) + " : " + paths.joinIntoString (" | "));
    if (d < 0 || d > 1 || (decks[(size_t) d].isPlaying() && ! evenIfPlaying))
        return false;
    const auto first = firstAudioIn (paths);
    if (first.isEmpty())
        return false;
    loadIntoDeck (d, first);
    return true;
}

void MMDecksProcessor::loadIntoDeck (int d, const juce::String& path)
{
    if (d < 0 || d > 1)
        return;
    log ("LOAD deck " + juce::String (d) + " : " + path);
    if (! juce::File (path).existsAsFile())
    {
        // jamais en silence : l'en-tete de la platine le dit
        const juce::ScopedLock sl (libLock);
        loadError[(size_t) d] = "FILE NOT FOUND";
        log ("  -> FILE NOT FOUND");
        return;
    }
    addToLibrary ({ path });
    deckPaths[(size_t) d] = path;
    decks[(size_t) d].setLoading (true);
    {
        const juce::ScopedLock sl (libLock);
        loadError[(size_t) d] = {};
    }
    const double start = restorePos[(size_t) d];
    restorePos[(size_t) d] = 0;
    loadPool.addJob (new LoadJob (*this, d, path, start), true);
}

std::vector<LibItem> MMDecksProcessor::librarySnapshot() const
{
    const juce::ScopedLock sl (libLock);
    return library;
}

std::vector<LibItem> MMDecksProcessor::filesSnapshot() const
{
    const juce::ScopedLock sl (libLock);
    return files;
}

std::vector<LibItem> MMDecksProcessor::playlistsSnapshot() const
{
    const juce::ScopedLock sl (libLock);
    return playlists;
}

int MMDecksProcessor::filesCount() const
{
    const juce::ScopedLock sl (libLock);
    return (int) files.size();
}

void MMDecksProcessor::setFilesRoot (const juce::File& f)
{
    if (! f.isDirectory())
        return;
    filesRoot = f;
    startScan();
}

void MMDecksProcessor::startScan()
{
    const int gen = ++scanGeneration;
    const juce::File root = filesRoot;
    auto a = alive;
    analysisPool.addJob (
        [this, gen, root, a] {
            std::vector<LibItem> found, lists;
            const auto exts = audioExtensions();
            for (const auto& e : juce::RangedDirectoryIterator (root, true, "*", juce::File::findFiles))
            {
                if (! a->load() || scanGeneration.load() != gen || found.size() > 20000)
                    break;
                const auto f = e.getFile();
                if (exts.contains (f.getFileExtension(), true))
                {
                    LibItem it;
                    it.path = f.getFullPathName();
                    it.title = titleFor (f);
                    it.sub = subFor (f, 0);
                    found.push_back (it);
                }
                else if (f.hasFileExtension ("m3u;m3u8"))
                {
                    LibItem it;
                    it.path = f.getFullPathName();
                    it.title = titleFor (f);
                    it.sub = "PLAYLIST, " + f.getParentDirectory().getFileName();
                    lists.push_back (it);
                }
            }
            if (! a->load() || scanGeneration.load() != gen)
                return;
            std::sort (found.begin(), found.end(), [] (const LibItem& x, const LibItem& y) { return x.title.compareNatural (y.title) < 0; });
            const juce::ScopedLock sl (libLock);
            files = std::move (found);
            playlists = std::move (lists);
        });
}

void MMDecksProcessor::openPlaylist (const juce::File& m3u)
{
    juce::StringArray lines, paths;
    lines.addLines (m3u.loadFileAsString());
    for (auto l : lines)
    {
        l = l.trim();
        if (l.isEmpty() || l.startsWithChar ('#'))
            continue;
        const juce::File f = juce::File::isAbsolutePath (l) ? juce::File (l) : m3u.getParentDirectory().getChildFile (l);
        if (f.existsAsFile())
            paths.add (f.getFullPathName());
    }
    addToLibrary (paths);
}

juce::File MMDecksProcessor::recordingsFolder()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("MM-DECKS");
}

void MMDecksProcessor::toggleRecDeck (int d)
{
    auto& r = *recDeck[(size_t) d];
    if (r.isRecording())
    {
        const auto f = r.stop();
        if (f.existsAsFile())
        {
            lastRecording = f;
            addToLibrary ({ f.getFullPathName() });
        }
        return;
    }
    const auto name = "MM-DECKS Deck " + juce::String (d == 0 ? "A " : "B ") + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %Hh%M %S") + ".wav";
    r.start (recordingsFolder().getChildFile (name), sr);
}

void MMDecksProcessor::toggleRecMix()
{
    if (recMix->isRecording())
    {
        const auto f = recMix->stop();
        if (f.existsAsFile())
        {
            lastRecording = f;
            addToLibrary ({ f.getFullPathName() });
        }
        return;
    }
    const auto name = "MM-DECKS Mix " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %Hh%M %S") + ".wav";
    recMix->start (recordingsFolder().getChildFile (name), sr);
}

void MMDecksProcessor::machinesPlayPause()
{
    const bool any = decks[0].isPlaying() || decks[1].isPlaying();
    for (auto& d : decks)
        d.setPlaying (! any);
}

// ------------------------------------------------------------------------------------------------------------------

void MMDecksProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::XmlElement root ("MMDECKS");
    if (auto params = apvts.copyState().createXml())
        root.addChildElement (params.release());
    auto* lib = root.createNewChildElement ("LIB");
    {
        const juce::ScopedLock sl (libLock);
        for (auto& it : library)
        {
            auto* e = lib->createNewChildElement ("I");
            e->setAttribute ("path", it.path);
            if (it.analysed)
            {
                e->setAttribute ("bpm", it.bpm);
                e->setAttribute ("first", it.firstBeat);
                e->setAttribute ("key", it.key);
                e->setAttribute ("len", it.lengthSec);
            }
            if (it.played)
                e->setAttribute ("played", 1);
        }
    }
    for (int d = 0; d < 2; ++d)
    {
        auto* e = root.createNewChildElement ("DECK");
        e->setAttribute ("i", d);
        if (auto t = decks[(size_t) d].getTrack())
        {
            e->setAttribute ("path", t->path);
            e->setAttribute ("pos", decks[(size_t) d].getPositionSec());
            e->setAttribute ("sync", decks[(size_t) d].isSyncOn() ? 1 : 0);
        }
    }
    {
        // les HOT CUES : ceux des platines (a jour) et ceux gardes pour les autres morceaux
        auto* cues = root.createNewChildElement ("CUES");
        const juce::ScopedLock sl (libLock);
        auto mem = cueMemory;
        for (int d = 0; d < 2; ++d)
            if (auto t = decks[(size_t) d].getTrack())
                mem[t->path] = decks[(size_t) d].getHotCues();
        for (auto& [path, c] : mem)
        {
            bool any = false;
            for (double x : c)
                any = any || x >= 0;
            if (! any)
                continue;
            auto* e = cues->createNewChildElement ("C");
            e->setAttribute ("path", path);
            for (int i = 0; i < Deck::kHotCues; ++i)
                e->setAttribute ("h" + juce::String (i), c[(size_t) i]);
        }
    }
    root.setAttribute ("filesRoot", filesRoot.getFullPathName());
    root.setAttribute ("hostSync", hostSync.load() ? 1 : 0);
    root.setAttribute ("editorWidth", editorWidth.load()); // v4 : l'ancien "editorW" (70 %) est ignore, la fenetre s'ouvre plus grande
    copyXmlToBinary (root, dest);
}

void MMDecksProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("MMDECKS"))
        return;
    if (auto* params = xml->getChildByName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*params));
    if (auto* lib = xml->getChildByName ("LIB"))
    {
        const juce::ScopedLock sl (libLock);
        library.clear();
        for (auto* e : lib->getChildIterator())
        {
            LibItem it;
            it.path = e->getStringAttribute ("path");
            const juce::File f (it.path);
            it.title = titleFor (f);
            it.analysed = e->hasAttribute ("bpm");
            it.bpm = e->getDoubleAttribute ("bpm");
            it.firstBeat = e->getDoubleAttribute ("first");
            it.key = e->getStringAttribute ("key");
            it.lengthSec = e->getDoubleAttribute ("len");
            it.played = e->getIntAttribute ("played") != 0;
            it.sub = subFor (f, it.lengthSec);
            library.push_back (it);
        }
    }
    if (auto* cues = xml->getChildByName ("CUES"))
    {
        const juce::ScopedLock sl (libLock);
        for (auto* e : cues->getChildIterator())
        {
            std::array<double, Deck::kHotCues> c {};
            for (int i = 0; i < Deck::kHotCues; ++i)
                c[(size_t) i] = e->getDoubleAttribute ("h" + juce::String (i), -1.0);
            cueMemory[e->getStringAttribute ("path")] = c;
        }
    }
    for (auto* e : xml->getChildWithTagNameIterator ("DECK"))
    {
        const int d = e->getIntAttribute ("i");
        const auto path = e->getStringAttribute ("path");
        if (d >= 0 && d < 2 && path.isNotEmpty())
        {
            restorePos[(size_t) d] = e->getDoubleAttribute ("pos");
            decks[(size_t) d].setSync (e->getIntAttribute ("sync") != 0);
            loadIntoDeck (d, path);
        }
    }
    hostSync = xml->getIntAttribute ("hostSync") != 0;
    editorWidth = xml->getIntAttribute ("editorWidth");
    const juce::File root (xml->getStringAttribute ("filesRoot"));
    if (root.isDirectory() && root != filesRoot)
        setFilesRoot (root);
}

juce::AudioProcessorEditor* MMDecksProcessor::createEditor()
{
#ifdef MMDECKS_HEADLESS
    return nullptr;
#else
    return new MMDecksEditor (*this);
#endif
}
} // namespace mmdecks

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new mmdecks::MMDecksProcessor(); }
