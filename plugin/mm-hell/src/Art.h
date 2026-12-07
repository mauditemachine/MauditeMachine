#pragma once
// MM-HELL v2.0 (repris de MM-DELAY et MM-DISTO) : les matieres de la face (assets/out, rendues par assets/render.py a 2x ; les knobs
// Moog sont les PNG de MM-ARP). Chaque image est reduite une fois a la taille ou elle s'affiche (par moities, puis le
// reste) et gardee en cache : les rotations ne font plus qu'un filtrage bilineaire sur une image a la bonne taille.
#include <map>
#include <memory>
#include <tuple>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ArtData.h"

namespace mmhell::art
{
using namespace juce;

// Les caches vivent tant qu'une fenetre du plugin est ouverte : release() les vide quand la derniere se ferme, pour
// qu'aucune image ne soit detruite a la sortie de l'hote, apres JUCE (2026-11-28, Mika : erreur en quittant Ableton)
struct Caches
{
    std::map<String, Image> raw;
    std::map<std::tuple<String, int, int>, Image> sized;
};
inline std::unique_ptr<Caches>& cachesSlot()
{
    static std::unique_ptr<Caches> c;
    return c;
}
inline Caches& caches()
{
    auto& c = cachesSlot();
    if (c == nullptr)
        c = std::make_unique<Caches>();
    return *c;
}
inline void release() { cachesSlot().reset(); }

// L'image d'origine, par son nom de fichier (assets/out/<name>)
inline Image raw (const String& name)
{
    auto& cache = caches().raw;
    if (auto it = cache.find (name); it != cache.end())
        return it->second;
    Image img;
    for (int i = 0; i < ArtData::namedResourceListSize; ++i)
        if (name == ArtData::originalFilenames[i])
        {
            int size = 0;
            if (auto* data = ArtData::getNamedResource (ArtData::namedResourceList[i], size))
                img = ImageFileFormat::loadFrom (data, (size_t) size);
            break;
        }
    if (img.isValid() && img.getFormat() != Image::ARGB)
        img = img.convertedToFormat (Image::ARGB);
    cache[name] = img;
    return img;
}

// L'image reduite a w x h pixels (cache par nom et taille)
inline Image sized (const String& name, int w, int h)
{
    auto& cache = caches().sized;
    w = jmax (1, w);
    h = jmax (1, h);
    const auto key = std::make_tuple (name, w, h);
    if (auto it = cache.find (key); it != cache.end())
        return it->second;
    Image cur = raw (name);
    if (cur.isNull())
        return {};
    while (cur.getWidth() >= w * 2 && cur.getHeight() >= h * 2)
        cur = cur.rescaled (cur.getWidth() / 2, cur.getHeight() / 2, Graphics::highResamplingQuality);
    if (cur.getWidth() != w || cur.getHeight() != h)
        cur = cur.rescaled (w, h, Graphics::highResamplingQuality);
    if (cache.size() > 400)
        cache.clear();
    cache[key] = cur;
    return cur;
}

// Dessine 'name' dans la boite logique (x, y, w, h), 'scale' = pixels par unite logique
inline void draw (Graphics& g, const String& name, Rectangle<float> box, float scale, float opacity = 1.0f)
{
    const auto img = sized (name, roundToInt (box.getWidth() * scale), roundToInt (box.getHeight() * scale));
    if (img.isNull())
        return;
    Graphics::ScopedSaveState ss (g);
    g.setOpacity (opacity);
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImageTransformed (img, AffineTransform::scale (box.getWidth() / (float) img.getWidth(), box.getHeight() / (float) img.getHeight())
                                     .translated (box.getX(), box.getY()));
}

// Dessine 'name' centre sur (cx, cy), tourne de 'angle' (radians, sens horaire) autour du point (ax, ay) de l'image
// d'origine ; 'logicalW' = la largeur logique de toute l'image d'origine
inline void drawRotated (Graphics& g, const String& name, float cx, float cy, float logicalW, float ax, float ay, float angle, float scale,
                         float opacity = 1.0f)
{
    const auto src = raw (name);
    if (src.isNull())
        return;
    const float k = logicalW / (float) src.getWidth(); // unites logiques par pixel d'origine
    const auto img = sized (name, roundToInt (src.getWidth() * k * scale), roundToInt (src.getHeight() * k * scale));
    const float sx = (float) src.getWidth() / (float) img.getWidth(), sy = (float) src.getHeight() / (float) img.getHeight();
    Graphics::ScopedSaveState ss (g);
    g.setOpacity (opacity);
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImageTransformed (img, AffineTransform::scale (sx, sy)
                                     .translated (-ax, -ay)
                                     .scaled (k)
                                     .rotated (angle)
                                     .translated (cx, cy));
}
} // namespace mmhell::art
