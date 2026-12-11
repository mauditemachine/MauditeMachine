#pragma once
// MM-DECKS : analyse d'un morceau (tempo, premiere pulsation, tonalite en notation Camelot), sans JUCE.
#include <string>
#include <vector>

namespace mmdecks
{
struct AnalysisResult
{
    double bpm = 0.0;         // 0 : inconnu
    double firstBeatSec = 0.0; // position de la premiere pulsation (grille)
    std::string key;          // "8A", "11B"... ; vide : inconnue
};

// mono : le morceau en mono, a sampleRate. Plie le tempo entre 85 et 175 BPM (house, disco, techno).
AnalysisResult analyse (const float* mono, int numSamples, double sampleRate);

// Les tonalites compatibles (meme numero, +/- 1, relative) : pour le filtre KEYS.
bool camelotCompatible (const std::string& a, const std::string& b);
} // namespace mmdecks
