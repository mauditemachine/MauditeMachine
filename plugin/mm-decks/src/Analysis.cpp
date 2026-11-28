// MM-DECKS : tempo (flux spectral puis coefficient de Fourier de l'enveloppe des attaques, sur tout le morceau, d'ou
// une precision au 1/100 de BPM et la phase de la grille), tonalite (chroma + profils de Krumhansl, notation Camelot).
#include "Analysis.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdlib>

namespace mmdecks
{
namespace
{
constexpr double kPi = 3.14159265358979323846;
using cpx = std::complex<double>;

void fft (std::vector<cpx>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2.0 * kPi / (double) len;
        const cpx wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            cpx w (1.0, 0.0);
            for (size_t k = 0; k < len / 2; ++k)
            {
                const cpx u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

// Le morceau ramene vers ~11 kHz (moyenne par blocs : un passe-bas suffisant pour l'analyse)
std::vector<float> decimate (const float* x, int n, double sr, double& outSr)
{
    const int d = std::max (1, (int) std::lround (sr / 11025.0));
    outSr = sr / d;
    std::vector<float> y ((size_t) (n / d));
    for (size_t i = 0; i < y.size(); ++i)
    {
        double s = 0.0;
        for (int k = 0; k < d; ++k)
            s += x[i * (size_t) d + (size_t) k];
        y[i] = (float) (s / d);
    }
    return y;
}

const int kMajorCamelot[12] = { 8, 3, 10, 5, 12, 7, 2, 9, 4, 11, 6, 1 };
const int kMinorCamelot[12] = { 5, 12, 7, 2, 9, 4, 11, 6, 1, 8, 3, 10 };
const double kMajorProfile[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
const double kMinorProfile[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

double correlate (const double* chroma, const double* profile, int tonic)
{
    double ma = 0, mb = 0;
    for (int i = 0; i < 12; ++i)
    {
        ma += chroma[i];
        mb += profile[i];
    }
    ma /= 12;
    mb /= 12;
    double num = 0, da = 0, db = 0;
    for (int i = 0; i < 12; ++i)
    {
        const double a = chroma[(i + tonic) % 12] - ma, b = profile[i] - mb;
        num += a * b;
        da += a * a;
        db += b * b;
    }
    return (da > 0 && db > 0) ? num / std::sqrt (da * db) : 0.0;
}
} // namespace

AnalysisResult analyse (const float* mono, int numSamples, double sampleRate)
{
    AnalysisResult r;
    if (mono == nullptr || numSamples < (int) (sampleRate * 4) || sampleRate <= 0)
        return r;

    double sr = 0;
    const std::vector<float> x = decimate (mono, numSamples, sampleRate, sr);

    // --- tempo : flux spectral (log), trames de 1024, pas de 256 ---
    const int N = 1024, hop = 256;
    const int frames = (int) ((x.size() - (size_t) N) / (size_t) hop);
    if (frames > 64)
    {
        std::vector<double> win ((size_t) N);
        for (int i = 0; i < N; ++i)
            win[(size_t) i] = 0.5 - 0.5 * std::cos (2 * kPi * i / (N - 1));
        std::vector<double> prev ((size_t) N / 2, 0.0), onset ((size_t) frames, 0.0), lowOnset ((size_t) frames, 0.0);
        const int lowBins = std::max (2, (int) (160.0 * N / sr)); // le kick : jusqu'a 160 Hz
        std::vector<cpx> buf ((size_t) N);
        for (int f = 0; f < frames; ++f)
        {
            for (int i = 0; i < N; ++i)
                buf[(size_t) i] = cpx (x[(size_t) (f * hop + i)] * win[(size_t) i], 0.0);
            fft (buf);
            double flux = 0, lowFlux = 0;
            for (int k = 1; k < N / 2; ++k)
            {
                const double m = std::log1p (100.0 * std::abs (buf[(size_t) k]));
                const double dd = std::max (0.0, m - prev[(size_t) k]);
                flux += dd;
                if (k <= lowBins)
                    lowFlux += dd;
                prev[(size_t) k] = m;
            }
            onset[(size_t) f] = flux;
            lowOnset[(size_t) f] = lowFlux;
        }
        // moins la moyenne glissante (1 s), redresse
        const double fr = sr / hop;
        const int w = (int) fr;
        auto detrend = [&] (const std::vector<double>& o) {
            std::vector<double> out ((size_t) frames);
            double acc = 0;
            for (int i = 0; i < frames; ++i)
            {
                acc += o[(size_t) i];
                if (i >= w)
                    acc -= o[(size_t) (i - w)];
                const double mean = acc / std::min (i + 1, w);
                out[(size_t) i] = std::max (0.0, o[(size_t) i] - mean);
            }
            return out;
        };
        const std::vector<double> lowDet = detrend (lowOnset);
        std::vector<double> det = detrend (onset);
        auto coefOf = [&] (const std::vector<double>& sig, double hz) {
            // Coefficient de Fourier de l'enveloppe a la frequence des pulsations (recurrence, sans trigo par trame)
            const double ang = -2 * kPi * hz / fr;
            const cpx step (std::cos (ang), std::sin (ang));
            cpx rot (1, 0), s (0, 0);
            for (int i = 0; i < frames; ++i)
            {
                s += sig[(size_t) i] * rot;
                rot *= step;
                if ((i & 1023) == 1023)
                    rot /= std::abs (rot);
            }
            return s;
        };
        auto coef = [&] (double hz) { return coefOf (det, hz); };
        double best = -1, bestBpm = 0;
        for (double bpm = 85.0; bpm <= 175.0; bpm += 0.05)
        {
            const double hz = bpm / 60.0;
            const double score = std::abs (coef (hz)) + 0.5 * std::abs (coef (hz * 2)) + 0.35 * std::abs (coef (hz / 2));
            if (score > best)
            {
                best = score;
                bestBpm = bpm;
            }
        }
        // affinage au 1/100 autour du pic
        double fine = bestBpm, fineBest = -1;
        for (double bpm = bestBpm - 0.06; bpm <= bestBpm + 0.06; bpm += 0.005)
        {
            const double s = std::abs (coef (bpm / 60.0));
            if (s > fineBest)
            {
                fineBest = s;
                fine = bpm;
            }
        }
        // la plupart des morceaux de club sont a un BPM entier
        if (std::abs (fine - std::round (fine)) < 0.08)
            fine = std::round (fine);
        r.bpm = fine;
        // la phase de la grille : sur les basses (le kick), pas sur les charlestons a contretemps
        double lowEnergy = 0;
        for (double v : lowDet)
            lowEnergy += v;
        const cpx s = lowEnergy > 1e-6 ? coefOf (lowDet, fine / 60.0) : coef (fine / 60.0);
        const double period = 60.0 / fine;
        const double latency = (N / 2.0) / sr; // le centre de la trame
        double t0 = -std::arg (s) / (2 * kPi * (fine / 60.0)) + latency;
        t0 = std::fmod (t0, period);
        if (t0 < 0)
            t0 += period;
        r.firstBeatSec = t0;
    }

    // --- tonalite : chroma de 65 Hz a 2 kHz, trames de 8192 ---
    const int K = 8192;
    if (x.size() > (size_t) K * 4)
    {
        double chroma[12] = {};
        std::vector<cpx> buf ((size_t) K);
        const int kmin = (int) (65.0 * K / sr), kmax = (int) (2000.0 * K / sr);
        for (size_t start = 0; start + (size_t) K < x.size(); start += (size_t) K / 2)
        {
            for (int i = 0; i < K; ++i)
                buf[(size_t) i] = cpx (x[start + (size_t) i] * (0.5 - 0.5 * std::cos (2 * kPi * i / (K - 1))), 0.0);
            fft (buf);
            for (int k = kmin; k <= kmax; ++k)
            {
                const double hz = k * sr / K;
                const int pc = ((int) std::lround (12.0 * std::log2 (hz / 440.0)) % 12 + 12 + 9) % 12;
                chroma[pc] += std::sqrt (std::abs (buf[(size_t) k]));
            }
        }
        double best = -2;
        for (int t = 0; t < 12; ++t)
        {
            const double ma = correlate (chroma, kMajorProfile, t), mi = correlate (chroma, kMinorProfile, t);
            if (ma > best)
            {
                best = ma;
                r.key = std::to_string (kMajorCamelot[t]) + "B";
            }
            if (mi > best)
            {
                best = mi;
                r.key = std::to_string (kMinorCamelot[t]) + "A";
            }
        }
    }
    return r;
}

bool camelotCompatible (const std::string& a, const std::string& b)
{
    if (a.size() < 2 || b.size() < 2)
        return false;
    const int na = std::atoi (a.c_str()), nb = std::atoi (b.c_str());
    const char la = a.back(), lb = b.back();
    if (na == nb)
        return true; // meme tonalite ou relative
    if (la != lb)
        return false;
    const int d = (na - nb + 12) % 12;
    return d == 1 || d == 11;
}
} // namespace mmdecks
