#pragma once
// MM-DISTO : les 12 circuits de saturation (2026-12-07). Tout tourne au rythme sur-echantillonne : un echantillon
// entre, un sort, l'etat d'un circuit vit dans Shaper (un par canal et par bande). Pas de std::tanh ni de std::exp par
// echantillon : des approximations rationnelles bornees, moins cheres et sans saut.
#include <cmath>
#include <cstdint>

namespace mmdisto
{
enum Style
{
    SWarm,
    SHot,
    STape,
    SConsole,
    SIron,
    SAmp,
    SFuzz,
    SClip,
    SFold,
    SRectify,
    SCrush,
    SSub,
    SNumStyles
};

// tanh rationnelle (Pade 3/2) : exacte a 0, lisse, |y| <= 1 des |x| >= 3
inline float ftanh (float x)
{
    x = x < -3.0f ? -3.0f : (x > 3.0f ? 3.0f : x);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// pentode : coude plus franc, harmoniques impaires ; x / (1 + x^4)^(1/4)
inline float fhard (float x)
{
    const float x2 = x * x;
    return x / std::sqrt (std::sqrt (1.0f + x2 * x2));
}

// Un filtre a un pole (passe-bas) : y += a (x - y)
struct OnePole
{
    float y = 0;
    inline float lp (float x, float a) { return y += a * (x - y); }
};

inline float onePoleCoef (double fc, double fs) { return (float) (1.0 - std::exp (-2.0 * 3.14159265358979 * fc / fs)); }

// Les coefficients d'un circuit, fixes au rythme sur-echantillonne (prepare) ou par sous-bloc (CRUSH)
struct ShaperCoefs
{
    float a4k = 0, a14k = 0, a150 = 0, a120 = 0, a6k = 0, a80 = 0, a3k = 0;
    // le baffle de l'AMP : un passe-bas a deux poles (biquad, forme directe transposee)
    float cb0 = 1, cb1 = 0, cb2 = 0, ca1 = 0, ca2 = 0;
    // CRUSH : pas de quantification et maintien en echantillons sur-echantillonnes
    float crushStep = 0, crushInv = 0;
    int crushHold = 1;

    void prepare (double fsOs)
    {
        a4k = onePoleCoef (4000, fsOs);
        a14k = onePoleCoef (std::fmin (14000.0, fsOs * 0.45), fsOs);
        a150 = onePoleCoef (150, fsOs);
        a120 = onePoleCoef (120, fsOs);
        a6k = onePoleCoef (6000, fsOs);
        a80 = onePoleCoef (80, fsOs);
        a3k = onePoleCoef (3000, fsOs);
        // passe-bas de Butterworth a 4,8 kHz (le haut-parleur)
        const double w = 2.0 * 3.14159265358979 * 4800.0 / fsOs, c = std::cos (w), s = std::sin (w), q = 0.85;
        const double al = s / (2 * q), a0 = 1 + al;
        cb0 = (float) ((1 - c) / 2 / a0);
        cb1 = (float) ((1 - c) / a0);
        cb2 = cb0;
        ca1 = (float) (-2 * c / a0);
        ca2 = (float) ((1 - al) / a0);
    }
    // amt 0..1 (le DRIVE de la bande), os = facteur de sur-echantillonnage
    void setCrush (float amt, int os)
    {
        const float bits = 14.0f - 11.0f * amt; // 14 a 3 bits
        crushStep = std::pow (2.0f, 1.0f - bits);
        crushInv = 1.0f / crushStep;
        crushHold = (int) (1.0f + amt * amt * 23.0f) * os;
    }
};

struct Shaper
{
    OnePole p1, p2, p3, p4;
    float z1 = 0, z2 = 0; // biquad
    float flip = 1, lastX = 0, held = 0, prevY = 0;
    int holdCount = 0;
    bool armed = true;

    void reset() { *this = Shaper(); }

    // x deja pousse par le DRIVE ; rend la sortie du circuit (niveau proche de l'entree a faible drive)
    inline float process (int style, float x, const ShaperCoefs& c)
    {
        switch (style)
        {
            case SWarm:
            {
                // triode : un biais decale la courbe, harmoniques paires ; pente 1 a l'origine
                constexpr float b = 0.28f, tb = 0.27290508f, k = 1.0f / (1.0f - tb * tb);
                return (ftanh (x + b) - tb) * k * 0.82f;
            }
            case SHot: return fhard (x * 1.15f) * 0.87f;
            case STape:
            {
                // pre-accentuation des aigus, saturation douce, desaccentuation, perte d'aigus et un peu d'hysteresis
                const float lo = p1.lp (x, c.a4k);
                const float e = lo + 1.7f * (x - lo) + 0.12f * prevY;
                float y = ftanh (e * 0.9f) / 0.9f - 0.12f * ftanh (prevY);
                prevY = y;
                const float lo2 = p2.lp (y, c.a4k);
                y = lo2 + (y - lo2) / 1.7f;
                return p3.lp (y, c.a14k);
            }
            case SConsole:
            {
                // germanium : la moitie positive arrondie, la negative qui s'ecrase plus tot
                const float y = x >= 0 ? ftanh (x) : x / (1.0f - 0.85f * x);
                return ftanh (y * 1.1f) * 0.95f;
            }
            case SIron:
            {
                // transformateur : le grave sature d'abord (le flux), les aigus passent
                const float lo = p1.lp (x, c.a150);
                const float y = (x - lo) + ftanh (lo * 1.6f) / 1.6f;
                return ftanh (y * 0.7f) / 0.7f * 0.9f;
            }
            case SAmp:
            {
                // deux etages de preampli puis le baffle
                const float h = x - p1.lp (x, c.a120);
                float y = ftanh (2.2f * h + 0.35f) - 0.3363755f;
                y = p2.lp (y, c.a6k);
                y = fhard (2.6f * y);
                const float o = c.cb0 * y + z1;
                z1 = c.cb1 * y - c.ca1 * o + z2;
                z2 = c.cb2 * y - c.ca2 * o;
                return o * 0.8f;
            }
            case SFuzz:
            {
                // fuzz : asymetrie forte, porte qui crachote sous un seuil
                const float g = x * 3.0f + 0.25f;
                float y = g > 0 ? 0.9f * ftanh (g / 0.9f) : 0.55f * ftanh (g / 0.55f);
                const float lvl = p1.lp (std::fabs (x), c.a80);
                const float gate = lvl * 40.0f;
                y *= gate >= 1.0f ? 1.0f : gate;
                return y * 0.8f;
            }
            case SClip:
            {
                // clippeur a genou doux : lineaire jusqu'a 0,7, arrondi jusqu'a 1, plat au-dela
                const float a = std::fabs (x);
                float y;
                if (a <= 0.7f) y = a;
                else if (a < 1.3f)
                {
                    const float t = (a - 0.7f) / 0.6f;
                    y = 0.7f + 0.6f * (t - 0.5f * t * t);
                }
                else y = 1.0f;
                return x < 0 ? -y : y;
            }
            case SFold:
            {
                // replieur : triangle lisse, une ondulation de plus a chaque depassement
                float t = x * 0.25f + 0.25f;
                t -= std::floor (t);
                const float tri = 1.0f - 4.0f * std::fabs (t - 0.5f);
                return tri * (1.5f - 0.5f * tri * tri) * 0.9f;
            }
            case SRectify:
            {
                const float y = ftanh (x);
                return (0.45f * y + 0.85f * (std::fabs (y) - 0.5f)) * 1.05f;
            }
            case SCrush:
            {
                if (--holdCount <= 0)
                {
                    holdCount = c.crushHold;
                    const float v = x > 1.0f ? 1.0f : (x < -1.0f ? -1.0f : x);
                    held = std::floor (v * c.crushInv + 0.5f) * c.crushStep;
                }
                return p1.lp (held, c.a14k);
            }
            case SSub:
            {
                // octave dessous : le signe bascule a chaque passage par zero montant (bascule a hysteresis) ; la
                // sortie passe par zero au meme moment, aucune marche
                if (armed && x > 0.02f && lastX <= 0.02f) { flip = -flip; armed = false; }
                if (x < -0.02f) armed = true;
                lastX = x;
                const float y = ftanh (x * 1.4f);
                return (0.35f * y + 0.75f * y * p2.lp (flip, c.a3k));
            }
            default: return x;
        }
    }
};
} // namespace mmdisto
