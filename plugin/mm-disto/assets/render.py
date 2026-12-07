#!/usr/bin/env python3
"""MM-DISTO : les matieres de la face (2026-12-07, Mika : "base toi sur le design de MM-ARP et RYTM met un cote vumetre
retro fluide et lampes ... quelque chose de beau design pro").

Rendu hors ligne (numpy + PIL) a 2x les cotes de la face (1280 x 820 unites) : le panneau (cuir de MM-ARP, joues de bois,
creux, cadres des VU en bakelite, vitrine des lampes), les cadrans des deux VU, le verre, la lampe (verre, plaques,
mica, getter) et son reflet. Les knobs Moog sont les PNG de MM-ARP (jamais redessines), repris tels quels.

    python3 plugin/mm-disto/assets/render.py

Les cotes ici et dans src/Layout.h doivent rester les memes.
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
TUBES = (346, 74, 588, 214)  # la vitrine
TUBE_X = [480, 640, 800]
TUBE_TOP, TUBE_W, TUBE_H = 88, 92, 176
SCREEN = (60, 304, 580, 220)
BAND = (656, 304, 564, 244)
MASTER = (60, 562, 744, 242)
MOD = (816, 562, 404, 242)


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
    # la vitrine des lampes
    recess(img, TUBES, r=14, depth=1.6, fill=(0.028, 0.024, 0.022))
    tx, ty, tw, th = [int(v * S) for v in TUBES]
    # fond de la vitrine : tole noire brossee, a peine visible
    br = blur(rng.random((th, tw)), 0.6)
    br = np.array(Image.fromarray((br * 255).astype(np.uint8)).resize((tw, th)).filter(ImageFilter.BoxBlur(0)))
    streak = blur(rng.random((th, 1)).repeat(tw, 1), 0.3)
    a, d = rr_alpha(tw, th, 14 * S)
    inner = np.clip(-d / (6 * S), 0, 1)
    back = (0.03 + streak * 0.025)[..., None] * np.array([1.0, 0.95, 0.9])[None, None, :] * inner[..., None]
    img[ty:ty + th, tx:tx + tw] = img[ty:ty + th, tx:tx + tw] * (1 - inner[..., None]) + back
    for cx in TUBE_X:
        socket(img, cx, TUBE_TOP + TUBE_H - 6)

    # les creux
    recess(img, SCREEN, r=12, depth=1.4, fill=(0.012, 0.012, 0.012))
    recess(img, BAND, r=12, depth=0.7, fill=(0.07, 0.066, 0.062))
    recess(img, MASTER, r=12, depth=0.7, fill=(0.07, 0.066, 0.062))
    recess(img, MOD, r=12, depth=0.7, fill=(0.07, 0.066, 0.062))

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


def vu_face(name, label):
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
    dr.text((ww - 12 * S, wh - 10 * S), "MM-DISTO", fill=(24, 20, 16, 120), font=font(5.5, "Semibold"), anchor="rm")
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
def tube():
    """La lampe (verre, plaques, mica, getter), vue de face. Le plugin dessine la lueur derriere (halo) et dans la
    fente de la plaque (filament), puis le reflet (tube-hl.png) par-dessus."""
    w, h = TUBE_W * S, TUBE_H * S
    y, x = np.mgrid[0:h, 0:w] + 0.5
    cx = w / 2
    # silhouette : cylindre a sommet arrondi, base en bakelite
    gw = w * 0.42  # demi-largeur du verre
    top = 10 * S + gw * 0.55
    body = (np.abs(x - cx) <= gw) & (y >= top) & (y <= h - 30 * S)
    dome = ((x - cx) / gw) ** 2 + ((y - top) / (gw * 0.75)) ** 2 <= 1
    tipr = ((x - cx) / (5 * S)) ** 2 + ((y - 7 * S) / (6 * S)) ** 2 <= 1  # le teton de scellement
    glass = body | (dome & (y < top)) | tipr
    base = (np.abs(x - cx) <= gw * 1.02) & (y > h - 32 * S) & (y <= h - 8 * S)
    # verre : teinte fumee, plus opaque sur les bords (epaisseur vue en biais)
    u = np.clip(np.abs(x - cx) / gw, 0, 1)
    edge = u ** 6
    rgb = np.zeros((h, w, 3))
    alpha = np.zeros((h, w))
    galpha = 0.10 + 0.55 * edge
    rgb[glass] = np.array([0.55, 0.58, 0.6])
    alpha[glass] = galpha[glass]
    # getter (miroir argente en haut de l'ampoule)
    get = glass & (y < top + 18 * S) & (y > 9 * S)
    gsh = 0.35 + 0.65 * np.exp(-(((x - cx + gw * 0.25) / (gw * 0.45)) ** 2)) * np.clip(1 - (y - 9 * S) / (30 * S), 0, 1)
    rgb[get] = (np.array([0.75, 0.74, 0.72])[None, :] * gsh[get][:, None]) * 0.9
    alpha[get] = np.clip(0.55 + 0.4 * (1 - (y[get] - 9 * S) / (20 * S)), 0, 0.95)
    # mica : deux plaquettes horizontales
    for my in (top + 22 * S, h - 50 * S):
        m = glass & (np.abs(y - my) < 1.6 * S) & (np.abs(x - cx) < gw * 0.92)
        rgb[m] = np.array([0.72, 0.68, 0.6])
        alpha[m] = 0.75
    # la plaque : boite grise mate, nervures, fente au milieu (la lueur passe par la)
    p0, p1 = top + 26 * S, h - 56 * S
    pw = gw * 0.62
    plate = (np.abs(x - cx) < pw) & (y > p0) & (y < p1)
    slit = (np.abs(x - cx) < 3.2 * S) & (y > p0 + 8 * S) & (y < p1 - 8 * S)
    rib = (np.abs(np.abs(x - cx) - pw * 0.55) < 1.0 * S)
    pt = 0.22 + 0.10 * np.cos((x - cx) / pw * 1.4) + 0.06 * rib - 0.05 * ((y - p0) / (p1 - p0))
    metal = np.dstack([pt * 0.95, pt * 0.92, pt * 0.88])
    m = plate & ~slit
    rgb[m] = metal[m]
    alpha[m] = 0.97
    # fils de support
    for sx in (-pw - 2.5 * S, pw + 2.5 * S):
        wire = glass & (np.abs(x - (cx + sx)) < 0.7 * S) & (y > top + 18 * S) & (y < h - 32 * S)
        rgb[wire] = np.array([0.5, 0.48, 0.45])
        alpha[wire] = 0.9
    # base en bakelite
    bt = 0.05 + 0.08 * np.cos((x - cx) / gw * 1.5) ** 2
    rgb[base] = np.dstack([bt, bt * 0.95, bt * 0.9])[base]
    alpha[base] = 1.0
    ring = base & (y < h - 28 * S)
    rgb[ring] = np.array([0.25, 0.24, 0.22])
    a = np.dstack([np.clip(rgb, 0, 1), np.clip(alpha, 0, 1)])
    save(Image.fromarray((a * 255 + 0.5).astype(np.uint8), "RGBA"), "tube.png")

    # la lueur dans l'ampoule (masque gris, teinte ambre par le plugin) : forte autour de la plaque, douce partout
    pcy = (p0 + p1) / 2
    core = np.exp(-(((x - cx) / (gw * 0.55)) ** 2 + ((y - pcy) / ((p1 - p0) * 0.62)) ** 2))
    inner = np.clip(0.22 + 0.9 * core, 0, 1) * (glass | dome) * (1 - 0.6 * edge)
    inner = np.where(plate & ~slit, inner * 0.18, inner)
    a = np.dstack([np.ones((h, w, 3)), np.clip(inner, 0, 1)])
    save(Image.fromarray((a * 255 + 0.5).astype(np.uint8), "RGBA"), "tube-glow.png")

    # le reflet du verre (par-dessus la lueur)
    hl = np.zeros((h, w))
    xl = cx - gw * 0.55
    hl += np.exp(-((x - xl) / (3.2 * S)) ** 2) * 0.55 * (glass | dome)
    hl += np.exp(-((x - (cx + gw * 0.72)) / (2 * S)) ** 2) * 0.22 * glass
    hl += (dome & (y < top)) * np.exp(-(((x - cx + gw * 0.3) / (gw * 0.3)) ** 2 + ((y - top + gw * 0.35) / (gw * 0.2)) ** 2)) * 0.5
    hl *= glass
    a = np.dstack([np.ones((h, w, 3)), np.clip(hl, 0, 1)])
    save(Image.fromarray((a * 255 + 0.5).astype(np.uint8), "RGBA"), "tube-hl.png")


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
    vu_face("vu-drive.png", "DRIVE")
    vu_face("vu-out.png", "OUTPUT")
    vu_glass()
    tube()
