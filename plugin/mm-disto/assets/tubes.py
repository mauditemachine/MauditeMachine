#!/usr/bin/env python3
"""MM-DISTO : les lampes de la TUBE STAGE en vrai rendu 3D (Blender 5.3 / Cycles), 2026-12-07.

Mika : "les lampes sont vraiment degueulasses je veux quelque chose de presque reel".
Une lampe de preampli double triode (type ECC83, sans marque) modelisee piece par piece : ampoule en verre epais
(arrondi du sommet, queusot de scellement) avec l'impression blanche MM / ECC83, getter argente depose dans le dome,
anneau de getter, micas dentes, plaques en tole noircie a nervures (une fente au milieu laisse voir la cathode),
grille en helice, cathodes, filaments, tiges de grille en cuivre, montants, fils de sortie, bague chromee, chassis noir
brosse.

Quatre rendus a la taille de la vitrine (kTubes, 588 x 214 unites de la face) : la vitrine froide (eclairage de
studio seul) et, pour chaque lampe, sa lueur seule (chauffage allume, studio eteint ; seulement sa colonne). La
lumiere s'additionne : chaud = froid + lueur. post() en tire tubes-cold.jpg (toute la vitrine) et tubes-hot-1..3.jpg
(la colonne de chaque lampe, froid + lueur avec son halo ; la lueur s'eteint en douceur aux bords de la colonne pour
que les colonnes se raccordent sans couture). La face fond le froid vers le chaud selon la chaleur de chaque bande.

  uv venv bpyenv --python 3.13 && uv pip install --python bpyenv/bin/python bpy==5.3.0 numpy pillow
  bpyenv/bin/python plugin/mm-disto/assets/tubes.py --out /tmp/tubes --samples 192     (3x, ~10 min sur 4 coeurs)
  cp /tmp/tubes/tubes-*.jpg plugin/mm-disto/assets/out/
  bpyenv/bin/python plugin/mm-disto/assets/tubes.py --out /tmp/t --preview             (1x, apercu rapide)
  ... --middle --only cold,glow2c,glow2h : la lampe du milieu, cathode et filament a part, en blanc (reglages)
"""
import argparse
import math
import os
import sys

import bpy  # avant bmesh et mathutils (le module bpy les met sur le chemin)
import bmesh
import numpy as np
from mathutils import Matrix, Vector

ap = argparse.ArgumentParser()
ap.add_argument("--out", default="out")
ap.add_argument("--scale", type=float, default=3.0, help="pixels par unite de la face")
ap.add_argument("--samples", type=int, default=400)
ap.add_argument("--preview", action="store_true")
ap.add_argument("--only", default="", help="cold, glow1, glow2, glow3 (essais)")
ap.add_argument("--post-only", action="store_true", help="refaire seulement les JPEG depuis les EXR")
ap.add_argument("--middle", action="store_true", help="seulement la lampe du milieu (essais)")
args = ap.parse_args()
if args.preview:
    args.scale, args.samples = 1.0, 48
os.makedirs(args.out, exist_ok=True)
EXR = os.path.join(args.out, "exr")
os.makedirs(EXR, exist_ok=True)

# --- la vitrine dans la face ---
PANEL_W, PANEL_H = 588, 214
FACE_TUBE_X = (134, 294, 454)          # kTubeX - kTubes.x
U = 0.3                                # mm par unite de la face (48 mm entre deux lampes = 160 unites)
TUBE_X = tuple((fx - PANEL_W / 2) * U for fx in FACE_TUBE_X)   # -48, 0, +48 mm
Z_TOP = 52.2                            # le haut de l'image, au plan des lampes (12 unites au-dessus du queusot)
Z_BOT = Z_TOP - PANEL_H * U
DIST = 490.0                            # camera -> plan des lampes
LENS = 100.0
ELEV = math.radians(9.0)                # on regarde un peu d'en haut : le dessus des bagues se voit

R_GLASS, T_GLASS = 10.4, 0.75           # ampoule (rayon exterieur, epaisseur)
# la lueur a pleine chauffe : couleur (RGB lineaire, orange de corps noir vers 1150 K / 1350 K) et intensite
CATH_RGB, CATH_EM = (1.0, 0.16, 0.022), 1.8
HEAT_RGB, HEAT_EM = (1.0, 0.27, 0.055), 9.0
CHASSIS_Z = -3.0


# ================================================================================================= materiaux
def nodes_of(m):
    try:
        m.use_nodes = True
    except Exception:
        pass
    return m.node_tree


def principled(name, base, metallic=0.0, rough=0.5, **kw):
    m = bpy.data.materials.new(name)
    nt = nodes_of(m)
    p = nt.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*base, 1.0)
    p.inputs["Metallic"].default_value = metallic
    p.inputs["Roughness"].default_value = rough
    for k, v in kw.items():
        p.inputs[k.replace("_", " ")].default_value = v
    return m


def add_bump(m, scale, strength, distance=0.05, stretch=(1, 1, 1), detail=6.0):
    """Un relief de bruit (tole, poussiere), etire si besoin (brossage)"""
    nt = m.node_tree
    p = nt.nodes["Principled BSDF"]
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = stretch
    nz = nt.nodes.new("ShaderNodeTexNoise")
    nz.inputs["Scale"].default_value = scale
    nz.inputs["Detail"].default_value = detail
    bp = nt.nodes.new("ShaderNodeBump")
    bp.inputs["Strength"].default_value = strength
    bp.inputs["Distance"].default_value = distance
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
    nt.links.new(mp.outputs["Vector"], nz.inputs["Vector"])
    nt.links.new(nz.outputs["Fac"], bp.inputs["Height"])
    nt.links.new(bp.outputs["Normal"], p.inputs["Normal"])
    return bp


def shadow_transparent(m):
    """Les rayons d'ombre traversent le verre (sinon ni le studio ni le chauffage n'eclairent a travers)"""
    nt = m.node_tree
    out = nt.nodes["Material Output"]
    p = nt.nodes["Principled BSDF"]
    lp = nt.nodes.new("ShaderNodeLightPath")
    tr = nt.nodes.new("ShaderNodeBsdfTransparent")
    mx = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(lp.outputs["Is Shadow Ray"], mx.inputs["Fac"])
    nt.links.new(p.outputs["BSDF"], mx.inputs[1])
    nt.links.new(tr.outputs["BSDF"], mx.inputs[2])
    nt.links.new(mx.outputs["Shader"], out.inputs["Surface"])


def emitter(name, color, strength):
    m = bpy.data.materials.new(name)
    nt = nodes_of(m)
    nt.nodes.remove(nt.nodes["Principled BSDF"])
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = (*color, 1.0)
    em.inputs["Strength"].default_value = strength
    nt.links.new(em.outputs["Emission"], nt.nodes["Material Output"].inputs["Surface"])
    return m


def hot_material(name, base, metallic=0.0, rough=0.8):
    """Cathode ou filament : couleur a froid ; l'emission (couleur et intensite) est reglee par set_mode"""
    m = principled(name, base, metallic, rough)
    m.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = 0.0
    return m


def getter_material():
    """Le depot de getter : miroir argente au sommet, qui s'eclaircit en voile brun puis disparait vers le bas"""
    m = principled("getter", (0.62, 0.6, 0.57), 1.0, 0.07)
    nt = m.node_tree
    p = nt.nodes["Principled BSDF"]
    out = nt.nodes["Material Output"]
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nz = nt.nodes.new("ShaderNodeTexNoise")
    nz.inputs["Scale"].default_value = 0.35
    nz.inputs["Detail"].default_value = 8.0
    add = nt.nodes.new("ShaderNodeMath")
    add.operation = "MULTIPLY_ADD"
    add.inputs[1].default_value = 3.2
    ramp_in = nt.nodes.new("ShaderNodeMath")
    ramp_in.operation = "ADD"
    mr = nt.nodes.new("ShaderNodeMapRange")
    mr.inputs["From Min"].default_value = 33.6
    mr.inputs["From Max"].default_value = 37.4
    nt.links.new(tc.outputs["Object"], sep.inputs["Vector"])
    nt.links.new(tc.outputs["Object"], nz.inputs["Vector"])
    # z + 3.2 * (bruit - 0.5) : un bord irregulier
    sub = nt.nodes.new("ShaderNodeMath")
    sub.operation = "SUBTRACT"
    sub.inputs[1].default_value = 0.5
    nt.links.new(nz.outputs["Fac"], sub.inputs[0])
    nt.links.new(sub.outputs[0], add.inputs[0])
    nt.links.new(sep.outputs["Z"], add.inputs[2])
    nt.links.new(add.outputs[0], mr.inputs["Value"])
    cr = nt.nodes.new("ShaderNodeValToRGB")
    cr.color_ramp.elements[0].position = 0.0
    cr.color_ramp.elements[0].color = (0, 0, 0, 1)
    cr.color_ramp.elements[1].position = 1.0
    cr.color_ramp.elements[1].color = (1, 1, 1, 1)
    e = cr.color_ramp.elements.new(0.45)
    e.color = (0.22, 0.22, 0.22, 1)
    nt.links.new(mr.outputs["Result"], cr.inputs["Fac"])
    # le voile : un peu brun la ou il est fin
    tint = nt.nodes.new("ShaderNodeMix")
    tint.data_type = "RGBA"
    tint.inputs["A"].default_value = (0.32, 0.24, 0.16, 1)
    tint.inputs["B"].default_value = (0.66, 0.64, 0.6, 1)
    nt.links.new(cr.outputs["Color"], tint.inputs["Factor"])
    nt.links.new(tint.outputs["Result"], p.inputs["Base Color"])
    tr = nt.nodes.new("ShaderNodeBsdfTransparent")
    mx = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(cr.outputs["Color"], mx.inputs["Fac"])
    nt.links.new(tr.outputs["BSDF"], mx.inputs[1])
    nt.links.new(p.outputs["BSDF"], mx.inputs[2])
    nt.links.new(mx.outputs["Shader"], out.inputs["Surface"])
    return m


def ribbed(m, period=1.15, strength=0.55):
    """Les nervures embouties des plaques (horizontales) + le grain de la tole carbonisee"""
    nt = m.node_tree
    p = nt.nodes["Principled BSDF"]
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Object"], sep.inputs["Vector"])
    w = nt.nodes.new("ShaderNodeMath")
    w.operation = "SINE"
    sc = nt.nodes.new("ShaderNodeMath")
    sc.operation = "MULTIPLY"
    sc.inputs[1].default_value = 2 * math.pi / period
    nt.links.new(sep.outputs["Z"], sc.inputs[0])
    nt.links.new(sc.outputs[0], w.inputs[0])
    nz = nt.nodes.new("ShaderNodeTexNoise")
    nz.inputs["Scale"].default_value = 9.0
    nz.inputs["Detail"].default_value = 10.0
    nt.links.new(tc.outputs["Object"], nz.inputs["Vector"])
    mix = nt.nodes.new("ShaderNodeMath")
    mix.operation = "MULTIPLY_ADD"
    mix.inputs[1].default_value = 0.35
    nt.links.new(nz.outputs["Fac"], mix.inputs[0])
    nt.links.new(w.outputs[0], mix.inputs[2])
    bp = nt.nodes.new("ShaderNodeBump")
    bp.inputs["Strength"].default_value = strength
    bp.inputs["Distance"].default_value = 0.06
    nt.links.new(mix.outputs[0], bp.inputs["Height"])
    nt.links.new(bp.outputs["Normal"], p.inputs["Normal"])


# ================================================================================================= geometrie
def link(ob):
    bpy.context.scene.collection.objects.link(ob)
    return ob


def mesh_obj(name, bm, mat=None, smooth=True, recalc=True, flip=False):
    if recalc:
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if flip:
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    if smooth:
        me.shade_smooth()
    ob = link(bpy.data.objects.new(name, me))
    if mat is not None:
        me.materials.append(mat)
    return ob


def lathe_bm(prof, segs=144, closed=False):
    bm = bmesh.new()
    pts = list(prof) + ([prof[0]] if closed else [])
    vs = [bm.verts.new((r, 0.0, z)) for r, z in pts]
    es = [bm.edges.new((vs[i], vs[i + 1])) for i in range(len(vs) - 1)]
    bmesh.ops.spin(bm, geom=vs + es, cent=(0, 0, 0), axis=(0, 0, 1), dvec=(0, 0, 0), angle=2 * math.pi, steps=segs,
                   use_merge=True)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    return bm


def lathe(name, prof, mat, segs=144, closed=False, smooth=True, recalc=True, at=(0, 0, 0)):
    bm = lathe_bm(prof, segs, closed)
    bmesh.ops.translate(bm, vec=at, verts=bm.verts)
    return mesh_obj(name, bm, mat, smooth=smooth, recalc=recalc)


def rod(name, p0, p1, r, mat, segs=12):
    p0, p1 = Vector(p0), Vector(p1)
    d = p1 - p0
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=segs, radius1=r, radius2=r, depth=d.length)
    rot = d.to_track_quat("Z", "Y").to_matrix().to_4x4()
    bmesh.ops.transform(bm, matrix=Matrix.Translation((p0 + p1) / 2) @ rot, verts=bm.verts)
    return mesh_obj(name, bm, mat, smooth=True)


def sheet(name, pts, z0, z1, thick, mat, at=(0, 0, 0), bevel=0.05):
    """Une tole pliee : la polyligne pts (plan XY) extrudee de z0 a z1, epaisseur thick"""
    bm = bmesh.new()
    lo = [bm.verts.new((x + at[0], y + at[1], z0)) for x, y in pts]
    hi = [bm.verts.new((x + at[0], y + at[1], z1)) for x, y in pts]
    for i in range(len(pts) - 1):
        bm.faces.new((lo[i], lo[i + 1], hi[i + 1], hi[i]))
    ob = mesh_obj(name, bm, mat, smooth=False, recalc=False)
    m = ob.modifiers.new("solid", "SOLIDIFY")
    m.thickness = thick
    m.offset = 0.0
    m.use_even_offset = True
    if bevel > 0:
        b = ob.modifiers.new("bevel", "BEVEL")
        b.width = bevel
        b.segments = 2
        b.limit_method = "ANGLE"
    return ob


def torus(name, center, R, r, mat, tilt=0.0):
    bpy.ops.mesh.primitive_torus_add(major_radius=R, minor_radius=r, major_segments=48, minor_segments=12,
                                     location=center, rotation=(tilt, 0, 0))
    ob = bpy.context.active_object
    ob.name = name
    ob.data.materials.append(mat)
    ob.data.shade_smooth()
    return ob


def helix(name, c, rx, ry, z0, z1, pitch, r, mat):
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "3D"
    cu.bevel_depth = r
    cu.bevel_resolution = 1
    sp = cu.splines.new("POLY")
    n = int((z1 - z0) / pitch * 20)
    sp.points.add(n)
    for i in range(n + 1):
        z = z0 + (z1 - z0) * i / n
        a = 2 * math.pi * (z - z0) / pitch
        sp.points[i].co = (c[0] + rx * math.cos(a), c[1] + ry * math.sin(a), z, 1.0)
    ob = link(bpy.data.objects.new(name, cu))
    cu.materials.append(mat)
    return ob


def mica(name, z, mat, at):
    n, a, b, pw = 120, 9.45, 4.25, 2.3
    pts = []
    for i in range(n):
        t = 2 * math.pi * i / n
        c, s = math.cos(t), math.sin(t)
        x = a * math.copysign(abs(c) ** (2 / pw), c)
        y = b * math.copysign(abs(s) ** (2 / pw), s)
        if abs(c) > 0.82:  # les dents qui pincent le verre
            k = 1.0 + (0.028 if i % 2 else -0.01)
            x, y = x * k, y * k
        pts.append((x + at[0], y + at[1]))
    bm = bmesh.new()
    vs = [bm.verts.new((x, y, z)) for x, y in pts]
    f = bm.faces.new(vs)
    ext = bmesh.ops.extrude_face_region(bm, geom=[f])
    vv = [e for e in ext["geom"] if isinstance(e, bmesh.types.BMVert)]
    bmesh.ops.translate(bm, vec=(0, 0, 0.3), verts=vv)
    return mesh_obj(name, bm, mat, smooth=False)


# ================================================================================================= l'impression
FONT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "fonts", "SFProDisplay-Bold.otf")
PRINT_A, PRINT_Z = math.radians(38.0), (3.0, 8.6)   # demi-angle sur le verre, hauteur (mm)


def print_texture(path):
    """L'encre blanche serigraphiee sur le verre (MM / ECC83), un peu usee"""
    from PIL import Image, ImageDraw, ImageFilter, ImageFont

    arc = 2 * PRINT_A * (R_GLASS + 0.02)
    H = 480
    W = int(round(H * arc / (PRINT_Z[1] - PRINT_Z[0])))
    px_mm = H / (PRINT_Z[1] - PRINT_Z[0])
    font = FONT
    im = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(im)

    def line(txt, cap_mm, y_mm, track):
        f = ImageFont.truetype(font, int(round(cap_mm * px_mm / 0.705)))
        ws = [d.textlength(c, font=f) for c in txt]
        total = sum(ws) + track * f.size * (len(txt) - 1)
        x = (W - total) / 2
        asc = f.getbbox("H")[1]
        for c, w in zip(txt, ws):
            d.text((x, y_mm * px_mm - asc), c, fill=255, font=f)
            x += w + track * f.size

    line("MM", 2.0, 1.0, 0.06)
    line("ECC83", 1.0, 3.55, 0.12)
    a = np.asarray(im, dtype=np.float32) / 255.0
    rng = np.random.default_rng(83)
    n = rng.random((H // 8, W // 8)).astype(np.float32)
    n = np.asarray(Image.fromarray((n * 255).astype(np.uint8)).resize((W, H), Image.BICUBIC), dtype=np.float32) / 255.0
    a = a * (0.72 + 0.28 * n)
    a = np.asarray(Image.fromarray((a * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2)))
    Image.fromarray(a).convert("RGB").save(path)


def print_material(path):
    m = principled("print", (0.84, 0.83, 0.8), 0.0, 0.6)
    nt = m.node_tree
    p = nt.nodes["Principled BSDF"]
    out = nt.nodes["Material Output"]
    tx = nt.nodes.new("ShaderNodeTexImage")
    tx.image = bpy.data.images.load(path)
    tx.image.colorspace_settings.name = "Non-Color"
    tx.extension = "CLIP"
    uv = nt.nodes.new("ShaderNodeUVMap")
    nt.links.new(uv.outputs["UV"], tx.inputs["Vector"])
    k = nt.nodes.new("ShaderNodeMath")
    k.operation = "MULTIPLY"
    k.inputs[1].default_value = 0.92
    nt.links.new(tx.outputs["Color"], k.inputs[0])
    tr = nt.nodes.new("ShaderNodeBsdfTransparent")
    mx = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(k.outputs[0], mx.inputs["Fac"])
    nt.links.new(tr.outputs["BSDF"], mx.inputs[1])
    nt.links.new(p.outputs["BSDF"], mx.inputs[2])
    nt.links.new(mx.outputs["Shader"], out.inputs["Surface"])
    return m


def print_decal(name, x0, mat):
    """Un morceau de cylindre colle au verre, face a la camera, avec ses UV"""
    R = R_GLASS + 0.02
    nu, nv = 48, 2
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVMap")
    rows = []
    for j in range(nv + 1):
        z = PRINT_Z[0] + (PRINT_Z[1] - PRINT_Z[0]) * j / nv
        row = []
        for i in range(nu + 1):
            a = -PRINT_A + 2 * PRINT_A * i / nu
            row.append(bm.verts.new((x0 + R * math.sin(a), -R * math.cos(a), z)))
        rows.append(row)
    for j in range(nv):
        for i in range(nu):
            f = bm.faces.new((rows[j][i], rows[j][i + 1], rows[j + 1][i + 1], rows[j + 1][i]))
            for lp, (ii, jj) in zip(f.loops, ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))):
                lp[uvl].uv = (ii / nu, jj / nv)
    return mesh_obj(name, bm, mat, smooth=True, recalc=False)


# ================================================================================================= la lampe
def glass_outer():
    R, rc = R_GLASS, 1.9
    p = [(0.0, 0.0), (5.0, 0.04), (R - rc, 0.12)]
    for a in np.linspace(-math.pi / 2, 0, 9)[1:]:
        p.append((R - rc + rc * math.cos(a), rc + rc * math.sin(a)))
    for z in np.arange(4.0, 37.6, 2.5):
        p.append((R, float(z)))
    zc, b = 37.6, 8.4
    for th in np.linspace(0, math.radians(77.5), 26)[1:]:
        p.append((R * math.cos(th), zc + b * math.sin(th)))
    p += [(1.62, 46.35), (1.58, 46.9), (1.52, 47.5), (1.34, 48.0), (0.95, 48.35), (0.45, 48.52), (0.0, 48.56)]
    return p


def build_tube(k, x0, mats):
    at = (x0, 0.0, 0.0)
    T = f"T{k}"
    # l'ampoule : verre epais (la tranche fait les filets clairs et sombres des bords)
    g = lathe(f"{T}.glass", glass_outer(), mats["glass"], segs=160, at=at)
    sm = g.modifiers.new("solid", "SOLIDIFY")
    sm.thickness = T_GLASS
    sm.offset = -1.0
    sm.use_even_offset = True
    sm.use_quality_normals = True
    print_decal(f"{T}.print", x0, mats["print"])
    # le getter depose dans le dome (juste sous le verre)
    R = R_GLASS - T_GLASS - 0.035
    prof = [(R, 33.0), (R, 35.0), (R, 37.6)]
    for th in np.linspace(0, math.radians(89.0), 24)[1:]:
        prof.append((R * math.cos(th), 37.6 + (8.4 - T_GLASS - 0.035) * math.sin(th)))
    prof.append((0.0, 37.6 + 8.4 - T_GLASS - 0.035))
    lathe(f"{T}.getter", prof, mats["getter"], segs=160, at=at)
    # l'anneau de getter et son support
    torus(f"{T}.gring", (x0, 0.6, 34.4), 2.5, 0.42, mats["nickel"], tilt=math.radians(8))
    rod(f"{T}.gwire", (x0 + 2.4, 0.6, 34.5), (x0 + 3.4, 0.0, 31.9), 0.16, mats["nickel"])
    # les micas
    mica(f"{T}.mica_top", 31.6, mats["mica"], at)
    mica(f"{T}.mica_bot", 10.1, mats["mica"], at)
    # deux triodes cote a cote
    for u in (-1, 1):
        cx = x0 + u * 4.75
        # la plaque : deux demi-coquilles soudees par les ailes ; une fente au milieu de la face avant
        half = [(-3.95, -0.19), (-2.6, -0.19), (-2.6, -1.0), (-2.42, -1.38), (-2.0, -1.58), (-0.21, -1.58)]
        right = [(-x, y) for x, y in reversed(half)]
        sheet(f"{T}.plateFL{u}", half, 13.4, 28.1, 0.2, mats["plate"], at=(cx, 0, 0))
        sheet(f"{T}.plateFR{u}", right, 13.4, 28.1, 0.2, mats["plate"], at=(cx, 0, 0))
        back_full = [(x, -y) for x, y in half[:-1]] + [(0.0, 1.58)] + [(-x, -y) for x, y in reversed(half[:-1])]
        sheet(f"{T}.plateB{u}", back_full, 13.4, 28.1, 0.2, mats["plate"], at=(cx, 0, 0))
        # la cathode (oxyde blanc, rougeoie a chaud) et les deux bouts de filament sous la cathode
        rod(f"{T}.cath{u}", (cx, 0, 10.6), (cx, 0, 30.4), 0.56, mats[f"cath{k}"], segs=16)
        for s in (-1, 1):
            rod(f"{T}.heat{u}{s}", (cx + s * 0.25, 0, 10.7), (cx + s * 0.55, -0.15, 8.2), 0.11, mats[f"heat{k}"], segs=8)
        # la grille : un fil fin enroule en ovale autour des deux tiges ; elle raye la lueur de la cathode
        helix(f"{T}.helix{u}", (cx, 0.0), 1.26, 0.82, 13.0, 28.4, 0.36, 0.05, mats["moly"])
        # le bout du filament, visible au sommet de la cathode
        bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=8, radius=0.22, location=(cx, 0, 30.42))
        dot = bpy.context.active_object
        dot.name = f"{T}.tip{u}"
        dot.data.materials.append(mats[f"heat{k}"])
        # les tiges de grille (cuivre) et les montants des plaques (nickel)
        for s in (-1, 1):
            rod(f"{T}.grid{u}{s}", (cx + s * 1.28, 0, 9.6), (cx + s * 1.28, 0, 32.3), 0.2, mats["copper"])
            rod(f"{T}.post{u}{s}", (cx + s * 3.62, 0, 1.4), (cx + s * 3.62, 0, 32.6), 0.3, mats["nickel"])
    # les fils de sortie : du pied (9 broches en cercle) vers le mica du bas
    targets = [(-8.37, 0), (-5.98, 0.1), (-4.75, 0.25), (-3.47, -0.1), (-1.13, 0), (1.13, 0), (3.47, 0.1), (4.75, -0.25),
               (8.37, 0)]
    pins = [(5.9 * math.cos(math.radians(198 + 36 * i)), 5.9 * math.sin(math.radians(198 + 36 * i))) for i in range(9)]
    pins.sort(key=lambda p: p[0])
    for i, ((px, py), (tx, ty)) in enumerate(zip(pins, targets)):
        rod(f"{T}.lead{i}", (x0 + px, py, 0.6), (x0 + tx * 0.92, ty, 9.9), 0.17, mats["nickel"], segs=8)
    # le pied en verre presse et la bague chromee du support
    lathe(f"{T}.stem", [(0.0, 0.9), (6.5, 0.9), (7.2, 1.3), (0.0, 1.3)], mats["glassbase"], segs=96, closed=True, at=at)
    ring = [(10.75, CHASSIS_Z), (13.5, CHASSIS_Z), (13.5, 0.4), (13.35, 1.05), (12.95, 1.5), (12.3, 1.72), (11.5, 1.72),
            (11.0, 1.5), (10.75, 1.0)]
    lathe(f"{T}.ring", ring, mats["chrome"], segs=160, closed=True, at=at)
    lathe(f"{T}.socket", [(0.0, -0.4), (10.8, -0.4), (10.8, -0.1), (0.0, -0.1)], mats["socket"], segs=96, closed=True,
          at=at)


# ================================================================================================= scene
def build():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    cy = sc.cycles
    cy.device = "CPU"
    cy.samples = args.samples
    cy.use_adaptive_sampling = True
    cy.adaptive_threshold = 0.01
    cy.use_denoising = True
    cy.denoiser = "OPENIMAGEDENOISE"
    cy.max_bounces = 24
    cy.diffuse_bounces = 3
    cy.glossy_bounces = 8
    cy.transmission_bounces = 24
    cy.transparent_max_bounces = 24
    cy.volume_bounces = 0
    cy.caustics_reflective = False
    cy.caustics_refractive = False
    cy.blur_glossy = 0.4
    cy.sample_clamp_indirect = 8.0
    sc.render.threads_mode = "AUTO"
    sc.render.resolution_x = int(round(PANEL_W * args.scale))
    sc.render.resolution_y = int(round(PANEL_H * args.scale))
    sc.render.resolution_percentage = 100
    sc.render.film_transparent = False
    sc.view_settings.view_transform = "Standard"
    sc.view_settings.look = "None"
    sc.render.image_settings.file_format = "OPEN_EXR"
    sc.render.image_settings.color_depth = "32"
    sc.render.image_settings.exr_codec = "ZIP"

    world = bpy.data.worlds.new("world")
    sc.world = world
    wn = nodes_of(world)
    wn.nodes["Background"].inputs["Color"].default_value = (0.0016, 0.0015, 0.0014, 1)
    wn.nodes["Background"].inputs["Strength"].default_value = 1.0

    mats = {
        "nickel": principled("nickel", (0.62, 0.6, 0.56), 1.0, 0.28),
        "copper": principled("copper", (0.86, 0.52, 0.34), 1.0, 0.3),
        "chrome": principled("chrome", (0.92, 0.92, 0.93), 1.0, 0.045),
        "socket": principled("socket", (0.02, 0.02, 0.02), 0.0, 0.45),
        "moly": principled("moly", (0.5, 0.49, 0.47), 1.0, 0.35),
        "getter": getter_material(),
    }
    gl = principled("glass", (1.0, 1.0, 1.0), 0.0, 0.012, IOR=1.47, Transmission_Weight=1.0)
    shadow_transparent(gl)
    mats["glass"] = gl
    gb = principled("glassbase", (0.5, 0.46, 0.4), 0.0, 0.2, IOR=1.47, Transmission_Weight=0.85)
    shadow_transparent(gb)
    mats["glassbase"] = gb
    mc = principled("mica", (0.55, 0.5, 0.42), 0.15, 0.32, Transmission_Weight=0.35)
    add_bump(mc, 22.0, 0.35, 0.02)
    shadow_transparent(mc)
    mats["mica"] = mc
    tex = os.path.join(EXR, "print.png")
    print_texture(tex)
    mats["print"] = print_material(tex)
    pl = principled("plate", (0.075, 0.073, 0.077), 0.7, 0.42)
    ribbed(pl)
    mats["plate"] = pl
    for k in (1, 2, 3):
        mats[f"cath{k}"] = hot_material(f"cath{k}", (0.6, 0.58, 0.54), 0.0, 0.85)
        mats[f"heat{k}"] = hot_material(f"heat{k}", (0.45, 0.44, 0.42), 1.0, 0.35)

    for k, x0 in enumerate(TUBE_X, start=1):
        build_tube(k, x0, mats)

    # le chassis : tole noire brossee (stries le long de x), et le fond de la vitrine
    ch = principled("chassis", (0.03, 0.03, 0.032), 0.7, 0.3)
    add_bump(ch, 30.0, 0.25, 0.02, stretch=(0.04, 6.0, 1.0), detail=8.0)
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=1.0)
    bmesh.ops.scale(bm, vec=(300, 220, 1), verts=bm.verts)
    bmesh.ops.translate(bm, vec=(0, 60, CHASSIS_Z), verts=bm.verts)
    mesh_obj("chassis", bm, ch, smooth=False)
    wall = principled("wall", (0.022, 0.021, 0.02), 0.2, 0.55)
    add_bump(wall, 3.0, 0.15, 0.1, stretch=(0.05, 1.0, 4.0))
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=1.0)
    bmesh.ops.scale(bm, vec=(300, 1, 160), verts=bm.verts)
    bmesh.ops.rotate(bm, cent=(0, 0, 0), matrix=Matrix.Rotation(math.radians(90), 3, "X"), verts=bm.verts)
    bmesh.ops.translate(bm, vec=(0, 150, 60), verts=bm.verts)
    mesh_obj("wall", bm, wall, smooth=False)

    # le studio : une grande boite a lumiere en haut a gauche, deux bandes derriere (les filets des bords du verre),
    # un plafonnier doux ; invisibles a la camera
    def softbox(name, size, loc, look, strength, color=(1.0, 0.96, 0.9)):
        bm = bmesh.new()
        bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=0.5)
        bmesh.ops.scale(bm, vec=(size[0], size[1], 1), verts=bm.verts)
        ob = mesh_obj(name, bm, emitter(name, color, strength), smooth=False, recalc=False)
        ob.location = loc
        d = Vector(look) - Vector(loc)
        ob.rotation_euler = d.to_track_quat("Z", "Y").to_euler()
        ob.visible_camera = False
        ob.visible_shadow = False
        return ob

    softbox("key", (240, 300), (-230, -230, 210), (0, 0, 22), 3.2)
    softbox("rimL", (16, 150), (-118, 95, 40), (-40, 0, 26), 9.0, (0.92, 0.95, 1.0))
    softbox("rimR", (16, 150), (118, 95, 40), (40, 0, 26), 9.0, (0.92, 0.95, 1.0))
    softbox("top", (160, 120), (30, -20, 280), (0, 0, 20), 1.1)
    softbox("front", (300, 60), (0, -420, 10), (0, 0, 20), 0.25)

    # la camera : axe horizontal (verticales droites), decentrement pour cadrer la vitrine
    cam = bpy.data.cameras.new("cam")
    cam.lens = LENS
    cam.sensor_width = 36.0
    cam.sensor_fit = "HORIZONTAL"
    zc = (Z_TOP + Z_BOT) / 2
    zcam = zc + DIST * math.tan(ELEV)
    width = DIST * 36.0 / LENS
    cam.shift_y = (zc - zcam) / width
    co = link(bpy.data.objects.new("cam", cam))
    co.location = (0, -DIST, zcam)
    co.rotation_euler = (math.radians(90), 0, 0)
    sc.camera = co
    return mats


def set_mode(mats, glow_tube, part=""):
    """glow_tube = 0 : studio seul ; k : seulement la lueur de la lampe k. part = "c" ou "h" (essais) : la cathode ou
    le filament seul, en blanc a l'intensite 1 (le transport est lineaire par canal : couleur et intensite se
    choisissent ensuite sans refaire le rendu)"""
    studio = glow_tube == 0
    for ob in bpy.data.objects:
        if ob.name in ("key", "rimL", "rimR", "top", "front"):
            ob.hide_render = not studio
    bpy.context.scene.world.node_tree.nodes["Background"].inputs["Strength"].default_value = 1.0 if studio else 0.0
    white = (1.0, 1.0, 1.0)
    for k in (1, 2, 3):
        for kind, rgb, em in (("cath", CATH_RGB, CATH_EM), ("heat", HEAT_RGB, HEAT_EM)):
            on = k == glow_tube and part in ("", kind[0])
            p = mats[f"{kind}{k}"].node_tree.nodes["Principled BSDF"]
            p.inputs["Emission Color"].default_value = (*(white if part else rgb), 1.0)
            p.inputs["Emission Strength"].default_value = (1.0 if part else em) if on else 0.0


BOUNDS = [0, (FACE_TUBE_X[0] + FACE_TUBE_X[1]) / 2, (FACE_TUBE_X[1] + FACE_TUBE_X[2]) / 2, PANEL_W]   # 0 214 374 588


def col_px(x):
    return int(round(x * args.scale))


def set_region(x0, x1):
    """Ne rendre que la bande [x0, x1] (unites de la face) ; Blender tronque border * largeur : +0.5 pixel"""
    r = bpy.context.scene.render
    W = r.resolution_x
    if x0 <= 0 and x1 >= PANEL_W:
        r.use_border = False
        return
    r.use_border = True
    r.use_crop_to_border = True
    r.border_min_x = min(1.0, (col_px(x0) + 0.5) / W) if x0 > 0 else 0.0
    r.border_max_x = min(1.0, (col_px(x1) + 0.5) / W) if x1 < PANEL_W else 1.0
    r.border_min_y, r.border_max_y = 0.0, 1.0


def render(name):
    path = os.path.join(EXR, name + ".exr")
    bpy.context.scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    return path


# ================================================================================================= post
def load_exr(path):
    img = bpy.data.images.load(path, check_existing=False)
    w, h = img.size
    a = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(a)
    bpy.data.images.remove(img)
    return a.reshape(h, w, 4)[::-1, :, :3].copy()


def gauss(a, sigma):
    """Flou gaussien separable (via trois boites successives)"""
    if sigma <= 0:
        return a
    r = max(1, int(round(sigma * 1.0)))
    out = a
    for _ in range(3):
        k = 2 * r + 1
        c = np.cumsum(np.pad(out, ((r + 1, r), (0, 0), (0, 0)), mode="edge"), axis=0)
        out = (c[k:] - c[:-k]) / k
        c = np.cumsum(np.pad(out, ((0, 0), (r + 1, r), (0, 0)), mode="edge"), axis=1)
        out = (c[:, k:] - c[:, :-k]) / k
    return out


def tonemap(x):
    """ACES (approximation de Narkowicz) puis sRGB"""
    x = np.maximum(x, 0)
    y = np.clip((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0, 1)
    return np.where(y <= 0.0031308, 12.92 * y, 1.055 * np.power(y, 1 / 2.4) - 0.055)


def recess_mask(h, w, s):
    """L'ombre interieure de la vitrine (creux de la face) : bords sombres, le haut plus que le bas ; le devant du
    chassis s'assombrit sous les noms des lampes (lisibles sur le reflet des bagues)"""
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    r = 14 * s
    dx = np.maximum(np.maximum(r - xx, xx - (w - 1 - r)), 0)
    dy = np.maximum(np.maximum(r - yy, yy - (h - 1 - r)), 0)
    d = np.minimum(np.minimum(xx, w - 1 - xx), np.minimum(yy, h - 1 - yy))
    d = np.where((dx > 0) & (dy > 0), r - np.hypot(dx, dy), d)
    edge = np.clip(d / (16 * s), 0, 1) ** 0.7
    top = np.clip(yy / (40 * s), 0, 1) ** 0.6
    bot = np.clip((h - 1 - yy) / (40 * s), 0, 1) ** 0.9
    return (0.25 + 0.75 * edge) * (0.55 + 0.45 * top) * (0.3 + 0.7 * bot)


def post():
    from PIL import Image

    s = args.scale
    cold = load_exr(os.path.join(EXR, "cold.exr"))
    h, w, _ = cold.shape
    expo = 1.0
    mask = recess_mask(h, w, s)[..., None]
    out_cold = tonemap(cold * expo) * mask
    Image.fromarray((out_cold * 255 + 0.5).astype(np.uint8)).save(os.path.join(args.out, "tubes-cold.jpg"), quality=92,
                                                                    subsampling=0)
    bounds = BOUNDS
    xs = np.arange(w, dtype=np.float32) / s
    for k in (1, 2, 3):
        part = load_exr(os.path.join(EXR, f"glow{k}.exr"))
        c0, c1 = col_px(bounds[k - 1]), col_px(bounds[k])
        if part.shape[1] != w:
            assert part.shape[1] == c1 - c0 and part.shape[0] == h, (part.shape, c0, c1)
            glow = np.zeros_like(cold)
            glow[:, c0:c1] = part
        else:
            glow = part
        # le halo de l'objectif : un coeur serre et une large lueur, a partir des parties les plus chaudes
        hot = np.maximum(glow - 0.6, 0)
        glow = glow + 0.22 * gauss(hot, 2.5 * s) + 0.14 * gauss(hot, 9 * s) + 0.06 * gauss(hot, 26 * s)
        # la lueur s'eteint vers les bords de la colonne (sauf aux bords de la vitrine)
        x0, x1 = bounds[k - 1], bounds[k]
        fade = np.ones_like(xs)
        if k > 1:
            fade *= np.clip((xs - x0) / 26.0, 0, 1)
        if k < 3:
            fade *= np.clip((x1 - xs) / 26.0, 0, 1)
        fade = (0.5 - 0.5 * np.cos(np.pi * fade))[None, :, None]
        hot_img = tonemap((cold + glow * fade) * expo) * mask
        Image.fromarray((hot_img[:, c0:c1] * 255 + 0.5).astype(np.uint8)).save(
            os.path.join(args.out, f"tubes-hot-{k}.jpg"), quality=92, subsampling=0)
        if k == 2:
            full = tonemap((cold + glow * fade) * expo) * mask
            Image.fromarray((full * 255 + 0.5).astype(np.uint8)).save(os.path.join(args.out, "preview-hot2.jpg"),
                                                                      quality=90)


if not args.post_only:
    import re
    import time

    mats = build()
    todo = (args.only or "cold,glow1,glow2,glow3").split(",")
    for name in todo:
        m = re.fullmatch(r"cold|glow([123])([ch]?)", name)
        if m is None:
            sys.exit(f"passe inconnue : {name}")
        k = int(m.group(1)) if m.group(1) else 0
        set_mode(mats, k, m.group(2) or "")
        # la lueur d'une lampe ne sort pas de sa colonne (post l'eteint aux bords) : on ne rend que la colonne
        if args.middle:
            set_region(BOUNDS[1], BOUNDS[2])
        elif k:
            set_region(BOUNDS[k - 1], BOUNDS[k])
        else:
            set_region(0, PANEL_W)
        t0 = time.time()
        render(name)
        print(f"rendu {name} : {time.time() - t0:.0f} s", flush=True)
if not args.middle and all(os.path.exists(os.path.join(EXR, n + ".exr")) for n in ("cold", "glow1", "glow2", "glow3")):
    post()
print("ok", flush=True)
