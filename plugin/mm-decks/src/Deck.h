#pragma once
// MM-DECKS : une platine. Le morceau decode en memoire (stereo, a sa frequence), lu a vitesse variable (pitch facon
// vinyle), CUE, PLAY, boucles 1/2/4/8 temps calees sur la grille, BEND, jog (nudge en lecture, scratch a l'arret),
// SYNC, et le sampler (SMPL capture 4 temps, PLAY les rejoue par dessus).
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

namespace mmdecks
{
struct TrackData
{
    // 16 bits par echantillon (un mix d'une heure : ~630 Mo au lieu de 1,3 Go en flottants)
    std::vector<int16_t> left, right;
    int numSamples = 0;
    double sampleRate = 44100;
    juce::String path, title;
    double bpm = 0, firstBeat = 0;
    juce::String key;
    // la forme d'onde de l'ecran : kWaveRate tranches par seconde, 4 octets chacune (crete, basses, mediums, aigus)
    static constexpr double kWaveRate = 150.0;
    std::vector<uint8_t> wave;
    int waveBins() const { return (int) (wave.size() / 4); }

    double lengthSec() const { return numSamples / sampleRate; }
    double beatSec() const { return bpm > 0 ? 60.0 / bpm : 0.5; }
};

using TrackPtr = std::shared_ptr<const TrackData>;

class Deck
{
public:
    // --- fil des messages (la face) ---
    void setTrack (TrackPtr t); // la position revient au debut (ou au premier temps)
    TrackPtr getTrack() const { return std::atomic_load (&track); }
    void setLoading (bool b) { loading = b; }
    bool isLoading() const { return loading; }

    void togglePlay();
    void setPlaying (bool b);
    bool isPlaying() const { return playing; }
    void cueDown();
    void cueUp();
    void loopBeats (int beats); // le meme a nouveau : sort de la boucle
    int activeLoopBeats() const { return loopBeatsActive; }
    void setBend (int dir) { bend = dir; }
    int getBend() const { return bend; }
    void jogTouch (bool down) { jogHeld = down; }
    void jogMove (double revolutions); // la main tourne le plateau
    bool isSyncOn() const { return syncOn; }
    void setSync (bool b) { syncOn = b; if (b) alignRequest = true; }
    void captureSample(); // SMPL
    void playSample(); // PLAY
    bool hasSample() const { return std::atomic_load (&sample) != nullptr; }
    bool isSamplePlaying() const { return samplePos.load() >= 0; }
    void seekSeconds (double s);
    // HOT CUES : vide = la pose (calee sur la grille), posee = y saute et joue ; clear l'efface
    static constexpr int kHotCues = 4;
    void hotCuePress (int i);
    void hotCueClear (int i) { if (i >= 0 && i < kHotCues) hotCues[(size_t) i] = -1.0; }
    double hotCueSec (int i) const; // -1 si vide
    std::array<double, kHotCues> getHotCues() const;
    void setHotCues (const std::array<double, kHotCues>& secs);
    double getCueSec() const;
    double getLoopStartSec() const;
    double getLoopEndSec() const;

    double getPositionSec() const;
    double getRateFactor() const { return lastRate; } // la vitesse effective (pitch, bend, jog), 1 = d'origine
    double effectiveBpm (double pitchFactor) const;
    double beatPhase() const; // 0..1 dans le temps courant, -1 sans grille

    // --- fil audio ---
    void prepare (double hostSampleRate);
    // pitchFactor : 1 + pitch ; ecrit le son de la platine dans L, R (remplace)
    void render (float* L, float* R, int n, double pitchFactor);
    bool consumeAlignRequest() { return alignRequest.exchange (false); }
    void alignTo (double phase); // cale la phase de ses temps sur 'phase' (0..1)

private:
    TrackPtr track;
    std::shared_ptr<const juce::AudioBuffer<float>> sample;
    TrackPtr retired; // l'ancien morceau, libere au chargement suivant (jamais par le fil audio)
    std::shared_ptr<const juce::AudioBuffer<float>> retiredSample;
    double sampleSr = 44100;

    std::atomic<double> pos { 0 }; // en echantillons du morceau
    std::atomic<double> pendingSeek { -1 };
    std::atomic<double> cuePos { 0 };
    std::atomic<double> loopStart { -1 }, loopEnd { -1 };
    std::atomic<int> loopBeatsActive { 0 };
    std::atomic<bool> playing { false }, cuePreview { false }, loading { false }, syncOn { false }, jogHeld { false };
    std::atomic<bool> alignRequest { false };
    std::atomic<int> bend { 0 };
    std::atomic<double> jogPending { 0 }; // revolutions a appliquer
    std::atomic<double> samplePos { -1 };
    std::atomic<double> lastRate { 1 };
    std::array<std::atomic<double>, kHotCues> hotCues { { -1.0, -1.0, -1.0, -1.0 } }; // en echantillons du morceau
    double snapToGrid (const TrackData& t, double p) const;
    double hostSr = 44100, bendSm = 0, jogSpeed = 0;
};
} // namespace mmdecks
