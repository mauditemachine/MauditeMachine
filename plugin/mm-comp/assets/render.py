#!/usr/bin/env python3
"""MM-COMP : les matieres de la face (2026-12-07, repris de MM-DISTO : cuir et bois de MM-ARP, VU a aiguille en
bakelite).

Rendu hors ligne (numpy + PIL) a 2x les cotes de la face (1280 x 820 unites) : le panneau (cuir, joues de bois, l'ecran
du haut, le plateau des pages, les cadres des deux VU), les cadrans (GAIN REDUCTION et LEVEL) et leur verre. Les knobs
Moog sont les PNG de MM-ARP / MM-DECKS (jamais redessines).

    python3 plugin/mm-comp/assets/render.py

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

# --- la mise en page (la meme que src/Layout.h) ---
WOOD = 36
VU = [(60, 80, 270, 200), (950, 80, 270, 200)]  # x, y, w, h
VU_WIN = (16, 16, 238, 144)  # la fenetre du cadran dans le cadre
VU_PIVOT = (135, 196)
VU_R = 150.0
SCREEN = (346, 74, 588, 214)  # l'ecran : historique et courbe
DECK = (60, 304, 1160, 500)  # le plateau des pages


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


def bakelite(img, box, r=16):
    """Le cadre d'un VU : bakelite noire, bord arrondi brillant, fenetre creusee."""
    x, y, w, h = [int(v * S) for v in box]
    a, d = rr_alpha(w, h, r * S)
    # ombre portee
    sh = blur(np.pad(a, 30), 9 * S)
    sy, sx = y - 30 + 7 * S, x - 30 + 3 * S
    hh, ww = sh.shape
    img[sy:sy + hh, sx:sx + ww] *= (1 - 0.65 * sh)[..., None]
    bevel = np.clip(-d / (9 * S), 0, 1)
    hgt = np.sin(bevel * math.pi / 2) * 9.0
    noise = blur(rng.random((h, w)), 1.5) * 0.15
    alb = np.dstack([np.full((h, w), 0.045)] * 3) + noise[..., None] * 0.04
    col = shade(hgt + noise, alb, k=1.4, spec=0.55, shin=60, amb=0.6, env=0.25)
    paste(img, col, a, x, y)
    # la fenetre (le cadran vient par-dessus dans le plugin) : creux noir a bord chanfreine
    wx, wy, wwd, whh = VU_WIN
    recess(img, (box[0] + wx - 3, box[1] + wy - 3, wwd + 6, whh + 6), r=8, depth=1.4, fill=(0.01, 0.01, 0.01))


def screw_img(R=7):
    n = R * 2 * S + 4
    c = n / 2
    y, x = np.mgrid[0:n, 0:n] + 0.5
    rr = np.sqrt((x - c) ** 2 + (y - c) ** 2) / (R * S)
    a = np.clip((1 - rr) * R * S * 0.8, 0, 1)
    hgt = np.sqrt(np.clip(1 - rr ** 2, 0, 1)) * 3
    slot = (np.abs((x - c) * 0.8 + (y - c) * 0.6) < 0.9 * S) & (rr < 0.8)
    hgt = np.where(slot, hgt - 1.6, hgt)
    alb = np.dstack([np.full(a.shape, 0.55), np.full(a.shape, 0.54), np.full(a.shape, 0.52)])
    col = shade(hgt, alb, k=2.5, spec=0.8, shin=40, amb=0.35, env=0.3)
    return col, a


def socket(img, cx, cy):
    """Le support de la lampe : bague chromee + bakelite"""
    R = 40
    n = R * 2 * S
    y, x = np.mgrid[0:n, 0:n] + 0.5
    rr = np.sqrt((x - n / 2) ** 2 + ((y - n / 2) * 2.4) ** 2) / (R * S)
    a = np.clip((1 - rr) * 40, 0, 1)
    ring = np.clip(1 - np.abs(rr - 0.86) / 0.12, 0, 1)
    hgt = ring * 2 + np.clip(1 - rr, 0, 1) * 0.5
    alb = np.dstack([0.05 + ring * 0.55] * 3)
    col = shade(hgt, alb, k=3, spec=0.9, shin=50, amb=0.5, env=0.4)
    paste(img, col, a, int((cx - R) * S), int((cy - R) * S))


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
    recess(img, SCREEN, r=14, depth=1.6, fill=(0.012, 0.012, 0.012))
    recess(img, DECK, r=14, depth=0.7, fill=(0.07, 0.066, 0.062))

    # les cadres des VU
    for b in VU:
        bakelite(img, b)
        scol, sa = screw_img()
        for (sx, sy) in ((b[0] + 9, b[1] + 186), (b[0] + b[2] - 9, b[1] + 186)):
            paste(img, scol, sa, int(sx * S - sa.shape[1] / 2), int(sy * S - sa.shape[0] / 2))

    out = Image.fromarray((np.clip(img, 0, 1) * 255 + 0.5).astype(np.uint8), "RGB")
    save(out, "panel.jpg")


# ------------------------------------------------------------------------------------------------------------------
def vu_angle(db):
    """La position de l'aiguille : un VU suit la tension (0 VU = 100 %, +3 = 141 %) ; meme loi que Layout.h"""
    v = 10 ** (db / 20.0)
    pos = min(max(v / 1.4125, 0.0), 1.0)
    return math.radians(-48 + 96 * pos)


def vu_face(name, label, gr=False):
    ww, wh = VU_WIN[2] * S, VU_WIN[3] * S
    px, py = (VU_PIVOT[0] - VU_WIN[0]) * S, (VU_PIVOT[1] - VU_WIN[1]) * S
    # papier creme, eclaire par derriere (lampe chaude au centre bas)
    y, x = np.mgrid[0:wh, 0:ww] + 0.5
    glow = np.exp(-(((x - ww / 2) / (ww * 0.62)) ** 2 + ((y - wh * 0.75) / (wh * 0.9)) ** 2))
    paper = np.array([0.93, 0.86, 0.69])[None, None, :] * (0.62 + 0.45 * glow)[..., None]
    grain = blur(rng.random((wh, ww)), 0.7)
    paper = paper * (0.97 + 0.06 * grain)[..., None]
    img = Image.fromarray((np.clip(paper, 0, 1) * 255).astype(np.uint8), "RGB").convert("RGBA")
    dr = ImageDraw.Draw(img)
    ink = (24, 20, 16, 255)
    red = (196, 30, 22, 255)

    def pt(ang, r):
        return (px + math.sin(ang) * r * S, py - math.cos(ang) * r * S)

    # l'arc principal, le rouge de 0 a +3
    def arc(r0, db0, db1, col, width):
        steps = 80
        a0, a1 = vu_angle(db0), vu_angle(db1)
        pts = [pt(a0 + (a1 - a0) * i / steps, r0) for i in range(steps + 1)]
        dr.line(pts, fill=col, width=int(width * S), joint="curve")

    def gr_angle(r):
        return math.radians(-48 + 96 * 10 ** (-r / 20.0))

    if gr:
        def grarc(r0, g0, g1, col, width):
            pts = [pt(gr_angle(g0 + (g1 - g0) * i / 80), r0) for i in range(81)]
            dr.line(pts, fill=col, width=int(width * S), joint="curve")

        # la reduction de gain : l'aiguille repose sur 0 et part vers la gauche ; rouge au-dela de 10 dB
        grarc(VU_R - 26, 0, 20, ink, 1.2)
        grarc(VU_R - 24, 10, 20, red, 6)
        for db in (0, -1, -2, -3, -4, -6, -8, -10, -15, -20):
            a = gr_angle(-db)
            r0, r1 = VU_R - 26, VU_R - 14
            dr.line([pt(a, r0), pt(a, r1)], fill=red if db <= -10 else ink, width=int(1.8 * S))
            tx, ty = pt(a, VU_R - 6)
            dr.text((tx, ty), str(abs(db)), fill=red if db <= -10 else ink, font=font(9.5, "Semibold"), anchor="mm")
        for db in np.arange(-20, 0.01, 0.5):
            if db in (0, -1, -2, -3, -4, -6, -8, -10, -15, -20) or db < -10 or (db < -4 and db % 1):
                continue
            a = gr_angle(-db)
            dr.line([pt(a, VU_R - 26), pt(a, VU_R - 22)], fill=red if db <= -10 else ink, width=int(1 * S))
        dr.text((ww / 2, wh - 42 * S), "GR", fill=ink, font=font(17, "Bold"), anchor="mm")
        dr.text((ww / 2, wh - 25 * S), label, fill=(24, 20, 16, 210), font=font(7, "Bold"), anchor="mm")
        dr.text((ww - 12 * S, wh - 10 * S), "MM-COMP", fill=(24, 20, 16, 120), font=font(5.5, "Semibold"), anchor="rm")
        dr.text((20 * S, 18 * S), "dB", fill=ink, font=font(9, "Bold"), anchor="mm")
        finish(img, ww, wh, y, name)
        return
    arc(VU_R - 26, -20, 0, ink, 1.2)
    arc(VU_R - 24, 0, 3, red, 6)
    marks = [-20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3]
    for db in marks:
        a = vu_angle(db)
        big = db in (-20, -10, -7, -5, -3, 0, 3)
        r0, r1 = VU_R - 26, VU_R - (14 if big else 19)
        dr.line([pt(a, r0), pt(a, r1)], fill=red if db > 0 else ink, width=int((1.8 if big else 1.2) * S))
        txt = ("+" + str(db)) if db > 0 else str(abs(db)) if db < 0 else "0"
        f = font(9.5 if big else 8, "Semibold")
        tx, ty = pt(a, VU_R - 6)
        dr.text((tx, ty), txt, fill=red if db > 0 else ink, font=f, anchor="mm")
    # petites graduations
    for db in np.arange(-20, 3.01, 0.5):
        if db in marks:
            continue
        if db < -10 and db % 2:
            continue
        a = vu_angle(db)
        dr.line([pt(a, VU_R - 26), pt(a, VU_R - 22)], fill=red if db > 0 else ink, width=int(1 * S))
    # le pourcentage en dessous
    arc(VU_R - 40, -20, 3, (24, 20, 16, 150), 0.8)
    for pc in (0, 20, 40, 60, 80, 100):
        db = 20 * math.log10(max(pc, 0.01) / 100)
        if pc == 0:
            continue
        a = vu_angle(db)
        dr.line([pt(a, VU_R - 40), pt(a, VU_R - 44)], fill=(24, 20, 16, 160), width=int(1 * S))
        tx, ty = pt(a, VU_R - 51)
        dr.text((tx, ty), str(pc), fill=(24, 20, 16, 160), font=font(6, "Medium"), anchor="mm")
    dr.text((20 * S, 18 * S), "-", fill=ink, font=font(14, "Bold"), anchor="mm")
    dr.text((ww - 20 * S, 18 * S), "+", fill=red, font=font(13, "Bold"), anchor="mm")
    # VU et le nom
    dr.text((ww / 2, wh - 42 * S), "VU", fill=ink, font=font(17, "Bold"), anchor="mm")
    dr.text((ww / 2, wh - 25 * S), label, fill=(24, 20, 16, 210), font=font(7, "Bold"), anchor="mm")
    dr.text((ww - 12 * S, wh - 10 * S), "MM-COMP", fill=(24, 20, 16, 120), font=font(5.5, "Semibold"), anchor="rm")
    finish(img, ww, wh, y, name)


def finish(img, ww, wh, y, name):
    # ombre interieure de la fenetre (le cadre fait de l'ombre sur le papier)
    a = np.asarray(img, dtype=np.float32) / 255.0
    _, d = rr_alpha(ww, wh, 8 * S)
    edge = np.clip(1 - (-d) / (14 * S), 0, 1)
    topsh = np.clip(1 - y / (26 * S), 0, 1)
    a[..., :3] *= (1 - 0.45 * edge - 0.25 * topsh)[..., None]
    alpha, _ = rr_alpha(ww, wh, 7 * S)
    a[..., 3] = alpha
    save(Image.fromarray((a * 255 + 0.5).astype(np.uint8), "RGBA"), name)


def vu_glass():
    ww, wh = VU_WIN[2] * S, VU_WIN[3] * S
    y, x = np.mgrid[0:wh, 0:ww] + 0.5
    # reflet en diagonale, bord du verre, legere teinte
    band = np.exp(-(((x * 0.55 + y) - wh * 0.55) / (wh * 0.22)) ** 2) * 0.10
    top = np.clip(1 - y / (wh * 0.45), 0, 1) ** 2 * 0.10
    _, d = rr_alpha(ww, wh, 8 * S)
    rim = np.clip(1 - np.abs(d + 2.5 * S) / (2 * S), 0, 1) * 0.16
    alpha = np.clip(band + top + rim, 0, 1)
    rgb = np.ones((wh, ww, 3))
    a = np.dstack([rgb, alpha])
    save(Image.fromarray((a * 255 + 0.5).astype(np.uint8), "RGBA"), "vu-glass.png")


# ------------------------------------------------------------------------------------------------------------------
def copy_knobs():
    src = os.path.join(REPO, "plugin/mm-decks/assets/out")
    for n in ("k1.png", "k3.png", "k3-cap.png", "sel.png", "sel-cap.png", "screw.png"):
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
    vu_face("vu-gr.png", "GAIN REDUCTION", gr=True)
    vu_face("vu-out.png", "LEVEL")
    vu_glass()
