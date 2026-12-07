#!/usr/bin/env python3
"""MM-HELL v2.0 : le panneau de la face (2026-12-07, Mika : "ameliore, vraiment realiste"), sur le modele de MM-DISTO et
MM-DELAY : cuir de MM-ARP en relief, joues de bois sur toute la hauteur (coupees net, sans noir), creux des sections,
ecrans noirs enfonces, vis. Les knobs Moog et le selecteur sont les rendus de MM-DECKS, les inverseurs ceux de MM-ARP,
repris tels quels.

    python3 plugin/mm-hell/assets/render.py

Les cotes ici et dans src/PluginEditor.cpp doivent rester les memes.
"""
import math
import os
import shutil

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "../../.."))
OUT = os.path.join(HERE, "out")
FONTS = os.path.join(HERE, "../fonts")
S = 2
W, H = 1280, 820
rng = np.random.default_rng(1982)

LIGHT = np.array([-0.35, -0.55, 0.76])
LIGHT = LIGHT / np.linalg.norm(LIGHT)
HALF = (LIGHT + np.array([0, 0, 1.0]))
HALF = HALF / np.linalg.norm(HALF)

# --- la mise en page (la meme que src/PluginEditor.cpp) ---
WOOD = 36
MAP = (60, 68, 1160, 190)
# rangee du haut : le delay, le decaleur, la sortie
DELAY = (60, 282, 330, 240)
SHIFTER = (402, 282, 476, 240)
OUTPUT = (890, 282, 330, 240)
# rangee du bas : la boucle, le LFO, la dynamique
LOOP = (60, 536, 330, 270)
LFO = (402, 536, 476, 270)
DYN = (890, 536, 330, 270)
SCOPE = (418, 572, 216, 98)


def font(size, weight="Bold"):
    return ImageFont.truetype(os.path.join(FONTS, f"SFProDisplay-{weight}.otf"), int(size * S))


def save(img, name):
    os.makedirs(OUT, exist_ok=True)
    p = os.path.join(OUT, name)
    if name.endswith(".jpg"):
        img.convert("RGB").save(p, quality=92, optimize=True, progressive=True)
    else:
        img.save(p, optimize=True)
    print("ok", name, img.size)


def rr_alpha(w, h, r, aa=1.2):
    y, x = np.mgrid[0:h, 0:w] + 0.5
    dx = np.maximum(np.maximum(r - x, x - (w - r)), 0)
    dy = np.maximum(np.maximum(r - y, y - (h - r)), 0)
    d = np.sqrt(dx * dx + dy * dy) - r
    inside = np.minimum(np.minimum(x, w - x), np.minimum(y, h - y))
    d = np.where((dx > 0) & (dy > 0), d, -inside)
    return np.clip(0.5 - d / aa, 0, 1), d


def normals(h, k):
    gy, gx = np.gradient(h)
    nx, ny, nz = -gx * k, -gy * k, np.ones_like(h)
    l = np.sqrt(nx * nx + ny * ny + nz * nz)
    return nx / l, ny / l, nz / l


def shade(h, albedo, k=1.0, spec=0.3, shin=30, amb=0.4, env=0.15):
    nx, ny, nz = normals(h, k)
    ndl = np.clip(nx * LIGHT[0] + ny * LIGHT[1] + nz * LIGHT[2], 0, 1)
    ndh = np.clip(nx * HALF[0] + ny * HALF[1] + nz * HALF[2], 0, 1)
    sky = np.clip(0.5 - 0.5 * ny, 0, 1)
    return np.clip(albedo * (amb + 0.7 * ndl)[..., None] + (spec * ndh ** shin + env * sky * (1 - nz) * 2)[..., None], 0, 1)


def _box(a, k, axis):
    if k < 1:
        return a
    pad = [(0, 0)] * a.ndim
    pad[axis] = (k + 1, k)
    p = np.pad(a, pad, mode="edge")
    c = np.cumsum(p, axis=axis)
    n = a.shape[axis]
    hi = np.take(c, np.arange(n) + 2 * k + 1, axis=axis)
    lo = np.take(c, np.arange(n), axis=axis)
    return (hi - lo) / (2 * k + 1)


def blur(a, r):
    """Flou gaussien approche (trois boites)"""
    a = np.asarray(a, dtype=np.float32)
    k = max(0, int(round(math.sqrt(4 * r * r / 3 + 1) / 2 - 0.5 + 0.5)))
    if r <= 0.3 or k == 0:
        return a
    for _ in range(3):
        a = _box(_box(a, k, 0), k, 1)
    return a


def paste(dst, src_rgb, alpha, x, y):
    h, w = alpha.shape
    region = dst[y:y + h, x:x + w]
    a = alpha[..., None]
    dst[y:y + h, x:x + w] = region * (1 - a) + src_rgb * a


# ------------------------------------------------------------------------------------------------------------------
def leather(w, h):
    """Le cuir de MM-ARP (src/v4/plugin/arp/retro/leather.png, gris), en relief, sombre et chaud."""
    tile = np.array(Image.open(os.path.join(REPO, "src/v4/plugin/arp/retro/leather.png")).convert("L"), dtype=np.float32) / 255.0
    ty = int(math.ceil(h / tile.shape[0])) + 1
    tx = int(math.ceil(w / tile.shape[1])) + 1
    big = np.tile(tile, (ty, tx))[:h, :w]
    hgt = blur(big, 1.0)
    alb = np.dstack([0.105 + big * 0.42, 0.100 + big * 0.40, 0.094 + big * 0.37])
    return shade(hgt * 4.0, alb, k=6.0, spec=0.05, shin=12, amb=0.55, env=0.03)


def recess(img, box, r=10, depth=1.0, fill=(0.035, 0.034, 0.033)):
    """Un creux dans le panneau : fond sombre, ombre interieure en haut, filet clair en bas."""
    x, y, w, h = [int(v * S) for v in box]
    a, d = rr_alpha(w, h, r * S)
    inner = np.clip(-d / (10 * S), 0, 1)
    shadow = 1 - 0.55 * depth * (1 - blur(np.pad(a, 12)[12:-12, 12:-12] * 0 + inner, 4 * S))
    yy = np.linspace(0, 1, h)[:, None]
    base = np.array(fill)[None, None, :] * (0.85 + 0.3 * yy)[..., None]
    col = base * shadow[..., None]
    # filet de lumiere sur le bord bas, ombre portee sur le bord haut
    edge = np.clip(1 - np.abs(d + 1.2 * S) / (1.2 * S), 0, 1)
    top = np.clip(1 - yy * 3, 0, 1)
    col = col + (edge * (1 - top) * 0.10)[..., None] - (edge * top * 0.05)[..., None]
    paste(img, np.clip(col, 0, 1), a, x, y)


def groove(img, x0, y0, x1, y1):
    """Un trait grave (separateur)"""
    x0, y0, x1, y1 = [int(v * S) for v in (x0, y0, x1, y1)]
    if x0 == x1:
        img[y0:y1, x0:x0 + 1] *= 0.45
        img[y0:y1, x0 + 1:x0 + 2] = np.clip(img[y0:y1, x0 + 1:x0 + 2] * 1.35 + 0.02, 0, 1)
    else:
        img[y0:y0 + 1, x0:x1] *= 0.45
        img[y0 + 1:y0 + 2, x0:x1] = np.clip(img[y0 + 1:y0 + 2, x0:x1] * 1.35 + 0.02, 0, 1)


# ------------------------------------------------------------------------------------------------------------------
def panel():
    w, h = W * S, H * S
    img = leather(w, h)
    # lumiere du panneau : plus claire en haut, vignette
    yy, xx = np.mgrid[0:h, 0:w]
    vig = 1.0 - 0.28 * (((xx / w - 0.5) * 1.6) ** 2 + ((yy / h - 0.42) * 1.5) ** 2)
    img *= np.clip(vig, 0.6, 1.05)[..., None]

    # joues de bois (celles de MM-ARP)
    for side, name in ((0, "wood-l.jpg"), (1, "wood-r.jpg")):
        wd = Image.open(os.path.join(REPO, "src/v4/plugin/arp/retro", name)).convert("RGB").resize((WOOD * S, h), Image.LANCZOS)
        a = np.asarray(wd, dtype=np.float32) / 255.0
        # bord arrondi : plus sombre vers l'interieur
        t = np.linspace(0, 1, WOOD * S)
        prof = 0.55 + 0.45 * np.sin(np.clip(t if side == 0 else 1 - t, 0, 1) * math.pi) ** 0.6
        a = a * prof[None, :, None] * 0.92
        x0 = 0 if side == 0 else w - WOOD * S
        img[:, x0:x0 + WOOD * S] = a
        # ombre de la joue sur le cuir
        sl = slice(WOOD * S, WOOD * S + 14 * S) if side == 0 else slice(w - WOOD * S - 14 * S, w - WOOD * S)
        g = np.linspace(0.55, 1, 14 * S)
        img[:, sl] *= (g if side == 0 else g[::-1])[None, :, None]

    groove(img, WOOD + 14, 58, W - WOOD - 14, 58)
    # l'ecran des echos
    recess(img, MAP, r=12, depth=1.5, fill=(0.010, 0.010, 0.010))
    for box in (DELAY, SHIFTER, OUTPUT, LOOP, LFO, DYN):
        recess(img, box, r=12, depth=0.7, fill=(0.07, 0.066, 0.062))
    # l'ecran du LFO
    recess(img, SCOPE, r=8, depth=1.4, fill=(0.010, 0.010, 0.010))
    # les vis aux coins des sections (rendu de MM-DECKS)
    screw = Image.open(os.path.join(REPO, "plugin/mm-decks/assets/out/screw.png")).convert("RGBA")
    sz = 9 * S
    sc = np.asarray(screw.resize((sz, sz), Image.LANCZOS), dtype=np.float32) / 255.0
    for (x, y, w, h) in (DELAY, SHIFTER, OUTPUT, LOOP, LFO, DYN):
        for (sx, sy) in ((x + w - 13, y + 9), (x + w - 13, y + h - 13), (x + 4, y + h - 13)):
            X, Y = int(sx * S), int(sy * S)
            paste(img, sc[..., :3], sc[..., 3], X, Y)

    out = Image.fromarray((np.clip(img, 0, 1) * 255 + 0.5).astype(np.uint8), "RGB")
    save(out, "panel.jpg")


# ------------------------------------------------------------------------------------------------------------------
def copy_knobs():
    src = os.path.join(REPO, "plugin/mm-decks/assets/out")
    for n in ("k1.png", "sel.png", "sel-cap.png"):
        shutil.copy(os.path.join(src, n), os.path.join(OUT, n))
        print("copie", n)
    # les inverseurs a levier de MM-ARP (src/v4/plugin/arp/retro), tels quels
    retro = os.path.join(REPO, "src/v4/plugin/arp/retro")
    for n in ("toggle-body.png", "toggle-lever-off.png", "toggle-lever-on.png"):
        shutil.copy(os.path.join(retro, n), os.path.join(OUT, n))
        print("copie", n)



if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    copy_knobs()
    panel()
