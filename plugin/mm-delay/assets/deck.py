#!/usr/bin/env python3
"""MM-DELAY : la mecanique a bande de la face en vrai rendu 3D (Blender 5.3 / Cycles), 2026-12-07.

Mika : "un gros plugin de delai avec un super beau fini". Comme les lampes de MM-DISTO (assets/tubes.py), la matiere
vient d'un vrai rendu, pas d'un dessin : une platine a bobines vue de dessus (plaque d'aluminium anodise brosse, vis,
deux axes, bobines en aluminium brosse a trois fenetres, galette de bande, rouleaux de guidage, tete d'effacement et
trois tetes de lecture (les HEADS du delay), cabestan et galet presseur en caoutchouc, bande qui court de bobine a
bobine).

Deux sortes de rendus, a la meme camera :
  deck-bg.jpg       la platine sans les bobines (les bobines invisibles a la camera mais toujours la pour les ombres et
                    les reflets) ;
  reel-a-NN.png     la bobine de gauche (debitrice, galette pleine), tournee de NN x 2,5 degres (48 vues = 120 degres :
  reel-b-NN.png     la bobine a trois fenetres se repete), fond transparent ; idem a droite (receptrice, galette mince).
La camera regarde la platine un peu de face (26 degres) : la bande se voit. La face pose la vue la plus proche.

  python3.13 -m venv bvenv && bvenv/bin/pip install bpy==5.3.0 numpy pillow
  bvenv/bin/python plugin/mm-delay/assets/deck.py --out /tmp/deck            (~8 min sur 4 coeurs)
  cp /tmp/deck/deck-bg.jpg /tmp/deck/reel-*.png plugin/mm-delay/assets/out/
  bvenv/bin/python plugin/mm-delay/assets/deck.py --out /tmp/d --preview     (apercu rapide)

Les cotes ici et dans src/PluginEditor.cpp (kDeck, kReel) doivent rester les memes.
"""
import argparse
import math
import os

import bpy  # avant bmesh et mathutils
import bmesh
import numpy as np
from mathutils import Matrix, Vector

ap = argparse.ArgumentParser()
ap.add_argument("--out", default="out")
ap.add_argument("--scale", type=float, default=3.0, help="pixels par unite de la face (la platine)")
ap.add_argument("--reel-scale", type=float, default=2.0, help="pixels par unite de la face (les bobines)")
ap.add_argument("--samples", type=int, default=96)
ap.add_argument("--frames", type=int, default=48)
ap.add_argument("--preview", action="store_true")
ap.add_argument("--only", default="", help="bg, a, b")
args = ap.parse_args()
if args.preview:
    args.scale, args.reel_scale, args.samples, args.frames = 1.0, 1.0, 24, 2
os.makedirs(args.out, exist_ok=True)

# --- la fenetre de la platine dans la face (unites de la face = mm du monde) ---
DECK_W, DECK_H = 354, 226
REELS = [(-92.0, 10.0, 60.0), (92.0, 10.0, 44.0)]    # x, y (y vers le haut), rayon de la galette
REEL_R = 76.0
TAPE_Y = -96.0                                        # le bas du trajet de la bande
GUIDES = [(-122.0, TAPE_Y + 6.0, 6.0), (122.0, TAPE_Y + 6.0, 6.0)]
HEADS = [-62.0, -24.0, 12.0, 48.0]                    # effacement, puis les tetes 1, 2, 3
CAPSTAN = (88.0, TAPE_Y + 3.2, 3.2)
PINCH = (88.0, TAPE_Y - 8.6, 8.2)
Z_PLATE = 0.0
TILT = math.radians(26.0)                             # la camera regarde la platine un peu de face
LENS = 90.0
CAM_Y0 = -4.0                                         # le point vise sur la plaque
REEL_Z = 6.0                                          # le dessous de la bobine
TAPE_W = 6.3                                          # largeur de la bande (1/4 de pouce)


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


def add_bump(m, scale, strength, distance=0.05, stretch=(1, 1, 1), detail=6.0, coord="Object"):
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
    nt.links.new(tc.outputs[coord], mp.inputs["Vector"])
    nt.links.new(mp.outputs["Vector"], nz.inputs["Vector"])
    nt.links.new(nz.outputs["Fac"], bp.inputs["Height"])
    nt.links.new(bp.outputs["Normal"], p.inputs["Normal"])
    return bp


def radial_brush(m, strength=0.35):
    """Brossage circulaire (tournage) : stries concentriques autour de l'axe de l'objet, et anisotropie tangente"""
    nt = m.node_tree
    p = nt.nodes["Principled BSDF"]
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Object"], sep.inputs["Vector"])
    # rayon = longueur (x, y)
    comb = nt.nodes.new("ShaderNodeCombineXYZ")
    nt.links.new(sep.outputs["X"], comb.inputs["X"])
    nt.links.new(sep.outputs["Y"], comb.inputs["Y"])
    ln = nt.nodes.new("ShaderNodeVectorMath")
    ln.operation = "LENGTH"
    nt.links.new(comb.outputs["Vector"], ln.inputs[0])
    nz = nt.nodes.new("ShaderNodeTexNoise")
    nz.noise_dimensions = "1D"
    nz.inputs["Scale"].default_value = 9.0
    nz.inputs["Detail"].default_value = 12.0
    nt.links.new(ln.outputs["Value"], nz.inputs["W"])
    bp = nt.nodes.new("ShaderNodeBump")
    bp.inputs["Strength"].default_value = strength
    bp.inputs["Distance"].default_value = 0.02
    nt.links.new(nz.outputs["Fac"], bp.inputs["Height"])
    nt.links.new(bp.outputs["Normal"], p.inputs["Normal"])
    try:
        p.inputs["Anisotropic"].default_value = 0.6
        tg = nt.nodes.new("ShaderNodeTangent")
        tg.direction_type = "RADIAL"
        tg.axis = "Z"
        nt.links.new(tg.outputs["Tangent"], p.inputs["Tangent"])
    except Exception:
        pass


def emitter(name, color, strength):
    m = bpy.data.materials.new(name)
    nt = nodes_of(m)
    nt.nodes.remove(nt.nodes["Principled BSDF"])
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = (*color, 1.0)
    em.inputs["Strength"].default_value = strength
    nt.links.new(em.outputs["Emission"], nt.nodes["Material Output"].inputs["Surface"])
    return m


# ================================================================================================= geometrie
def link(ob):
    bpy.context.scene.collection.objects.link(ob)
    return ob


def mesh_obj(name, bm, mat=None, smooth=True, recalc=True):
    if recalc:
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    if smooth:
        me.shade_smooth()
    ob = link(bpy.data.objects.new(name, me))
    if mat is not None:
        me.materials.append(mat)
    return ob


def cylinder(name, x, y, z0, z1, r, mat, segs=96, bevel=0.0):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=segs, radius1=r, radius2=r, depth=z1 - z0)
    bmesh.ops.translate(bm, vec=(x, y, (z0 + z1) / 2), verts=bm.verts)
    ob = mesh_obj(name, bm, mat, smooth=True)
    if bevel > 0:
        b = ob.modifiers.new("bevel", "BEVEL")
        b.width = bevel
        b.segments = 3
        b.limit_method = "ANGLE"
        ob.data.set_sharp_from_angle(angle=math.radians(40))
    return ob


def rbox(name, x0, y0, x1, y1, z0, z1, r, mat, bevel=0.4):
    """Une boite a coins arrondis (vue de dessus), extrudee de z0 a z1"""
    bm = bmesh.new()
    pts = []
    cs = [(x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180), (x1 - r, y0 + r, 270)]
    for cx, cy, a0 in cs:
        for k in range(9):
            a = math.radians(a0 + 90 * k / 8)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    vs = [bm.verts.new((px, py, z0)) for px, py in pts]
    f = bm.faces.new(vs)
    ext = bmesh.ops.extrude_face_region(bm, geom=[f])
    top = [e for e in ext["geom"] if isinstance(e, bmesh.types.BMVert)]
    bmesh.ops.translate(bm, vec=(0, 0, z1 - z0), verts=top)
    ob = mesh_obj(name, bm, mat, smooth=False)
    if bevel > 0:
        b = ob.modifiers.new("bevel", "BEVEL")
        b.width = bevel
        b.segments = 3
        b.limit_method = "ANGLE"
    return ob


def ring_sector_cutter(name, r0, r1, a0, a1, z0, z1, fillet=4.0):
    """Le volume d'une fenetre de bobine (secteur d'anneau, coins arrondis par un biseau)"""
    bm = bmesh.new()
    n = 28
    outer = [(r1 * math.cos(a0 + (a1 - a0) * k / n), r1 * math.sin(a0 + (a1 - a0) * k / n)) for k in range(n + 1)]
    inner = [(r0 * math.cos(a1 - (a1 - a0) * k / n), r0 * math.sin(a1 - (a1 - a0) * k / n)) for k in range(n + 1)]
    pts = outer + inner
    vs = [bm.verts.new((px, py, z0)) for px, py in pts]
    f = bm.faces.new(vs)
    ext = bmesh.ops.extrude_face_region(bm, geom=[f])
    top = [e for e in ext["geom"] if isinstance(e, bmesh.types.BMVert)]
    bmesh.ops.translate(bm, vec=(0, 0, z1 - z0), verts=top)
    ob = mesh_obj(name, bm, None, smooth=False)
    return ob


def chaikin(pts, n=3):
    for _ in range(n):
        out = []
        for i in range(len(pts)):
            a, b = pts[i], pts[(i + 1) % len(pts)]
            out.append((0.75 * a[0] + 0.25 * b[0], 0.75 * a[1] + 0.25 * b[1]))
            out.append((0.25 * a[0] + 0.75 * b[0], 0.25 * a[1] + 0.75 * b[1]))
        pts = out
    return pts


def flange(name, z, thick, mat, windows=True):
    """Un flasque de bobine : disque d'alu (courbe 2D remplie, extrudee, bord arrondi), trois fenetres et trois rivets"""
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "2D"
    cu.fill_mode = "BOTH"
    cu.extrude = thick / 2
    cu.bevel_depth = 0.32
    cu.bevel_resolution = 3
    cu.resolution_u = 1

    def poly(pts):
        sp = cu.splines.new("POLY")
        sp.points.add(len(pts) - 1)
        for i, (x, y) in enumerate(pts):
            sp.points[i].co = (x, y, 0, 1)
        sp.use_cyclic_u = True

    n = 240
    poly([(REEL_R * math.cos(2 * math.pi * k / n), REEL_R * math.sin(2 * math.pi * k / n)) for k in range(n)])
    if windows:
        for k in range(3):
            a0 = math.radians(120 * k + 16)
            a1 = math.radians(120 * k + 104)
            m = 40
            outer = [(64 * math.cos(a0 + (a1 - a0) * i / m), 64 * math.sin(a0 + (a1 - a0) * i / m)) for i in range(m + 1)]
            inner = [(25 * math.cos(a1 - (a1 - a0) * i / m), 25 * math.sin(a1 - (a1 - a0) * i / m)) for i in range(m + 1)]
            poly(chaikin(outer + inner, 3))
        for k in range(3):
            a = math.radians(120 * k + 120 - 8)
            cx, cy = 31 * math.cos(a), 31 * math.sin(a)
            poly([(cx + 1.7 * math.cos(2 * math.pi * i / 20), cy + 1.7 * math.sin(2 * math.pi * i / 20)) for i in range(20)])
    cu.materials.append(mat)
    ob = link(bpy.data.objects.new(name, cu))
    ob.location = (0, 0, z + thick / 2)
    return ob


def build_reel(tag, cx, cy, pack_r, mats):
    """Une bobine complete, groupee sous un empty (son axe), pour la tourner"""
    root = link(bpy.data.objects.new(f"reel_{tag}", None))
    root.location = (cx, cy, REEL_Z)
    parts = []
    lo = flange(f"flo_{tag}", 0.0, 1.1, mats["flange"])
    hi = flange(f"fhi_{tag}", 1.1 + TAPE_W + 0.6, 1.1, mats["flange"])
    parts += [lo, hi]
    # la galette de bande (symetrique : elle ne trahit pas la rotation)
    pk = cylinder(f"pack_{tag}", 0, 0, 1.15, 1.1 + TAPE_W + 0.55, pack_r, mats["tape"], segs=160)
    parts.append(pk)
    # le moyeu : plastique noir, trois encoches, la clavette de l'axe
    hub = cylinder(f"hub_{tag}", 0, 0, 0.0, 1.1 + TAPE_W + 1.7 + 1.0, 21.0, mats["hub"], segs=96, bevel=0.5)
    parts.append(hub)
    for k in range(3):
        a = math.radians(120 * k + 60)
        n = rbox(f"notch_{tag}{k}", -3.0, -2.2, 3.0, 2.2, 1.1 + TAPE_W + 1.0, 1.1 + TAPE_W + 3.6, 1.0, mats["hubdark"], 0.2)
        n.rotation_euler = (0, 0, a)
        n.location = (8.5 * math.cos(a), 8.5 * math.sin(a), 0)
        parts.append(n)
    bore = cylinder(f"bore_{tag}", 0, 0, 0.0, 1.1 + TAPE_W + 3.8, 4.6, mats["hubdark"], segs=48)
    parts.append(bore)
    # un trait blanc sur le moyeu (le repere de la bobine)
    mk = rbox(f"mark_{tag}", 11.0, -0.8, 19.5, 0.8, 1.1 + TAPE_W + 2.65, 1.1 + TAPE_W + 2.75, 0.4, mats["paint"], 0.0)
    parts.append(mk)
    for p in parts:
        p.parent = root
    return root, parts


def tangent_ext(c1, r1, c2, r2, side):
    """Tangente exterieure entre deux cercles ; side = +1 / -1 (a gauche / a droite du sens c1 -> c2)"""
    c1, c2 = Vector((c1[0], c1[1])), Vector((c2[0], c2[1]))
    d = c2 - c1
    L = d.length
    u = d / L
    nrm = Vector((-u.y, u.x)) * side
    s = (r1 - r2) / L
    c = math.sqrt(max(0.0, 1 - s * s))
    n = u * s + nrm * c
    return c1 + n * r1, c2 + n * r2


def tape_strip(name, p0, p1, mat):
    p0, p1 = Vector((p0[0], p0[1], 0)), Vector((p1[0], p1[1], 0))
    d = p1 - p0
    L = d.length
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=(L, 0.12, TAPE_W), verts=bm.verts)
    ang = math.atan2(d.y, d.x)
    bmesh.ops.rotate(bm, cent=(0, 0, 0), matrix=Matrix.Rotation(ang, 3, "Z"), verts=bm.verts)
    mid = (p0 + p1) / 2
    bmesh.ops.translate(bm, vec=(mid.x, mid.y, REEL_Z + 1.1 + TAPE_W / 2 + 0.3), verts=bm.verts)
    return mesh_obj(name, bm, mat, smooth=False)


def tape_arc(name, cx, cy, r, a0, a1, mat):
    """La bande enroulee sur un guide (arc de a0 a a1, radians)"""
    bm = bmesh.new()
    n = 24
    zc = REEL_Z + 1.1 + 0.3
    lo, hi = [], []
    for k in range(n + 1):
        a = a0 + (a1 - a0) * k / n
        x, y = cx + (r + 0.06) * math.cos(a), cy + (r + 0.06) * math.sin(a)
        lo.append(bm.verts.new((x, y, zc)))
        hi.append(bm.verts.new((x, y, zc + TAPE_W)))
    for k in range(n):
        bm.faces.new((lo[k], lo[k + 1], hi[k + 1], hi[k]))
    ob = mesh_obj(name, bm, mat, smooth=True, recalc=False)
    s = ob.modifiers.new("solid", "SOLIDIFY")
    s.thickness = 0.12
    return ob


def build_deck(mats):
    # la plaque : aluminium anodise graphite, brosse horizontalement
    rbox("plate", -320, -260, 320, 300, -4.0, Z_PLATE, 2.0, mats["plate"], 0.0)
    # vis aux coins
    for sx in (-1, 1):
        for sy in (-1, 1):
            x, y = sx * (DECK_W / 2 - 12), sy * (DECK_H / 2 - 12)
            s = cylinder(f"screw{sx}{sy}", x, y, 0.0, 1.2, 3.4, mats["screw"], segs=48, bevel=0.5)
            slot = rbox(f"slot{sx}{sy}", x - 2.8, y - 0.35, x + 2.8, y + 0.35, 0.9, 1.4, 0.2, mats["hubdark"], 0.0)
            slot.rotation_euler = (0, 0, 0)
    # les axes et leurs embases
    for x, y, _ in REELS:
        cylinder(f"base{x}", x, y, 0.0, 2.0, 30.0, mats["chromeDull"], segs=96, bevel=0.6)
        cylinder(f"spindle{x}", x, y, 0.0, REEL_Z + 13.5, 4.4, mats["chrome"], segs=48, bevel=0.4)
    # le bloc des tetes : socle mat sous le trajet
    rbox("headbase", -86, TAPE_Y + 1.5, 70, TAPE_Y + 30, 0.0, 2.2, 3.0, mats["headbase"], 0.5)
    for i, hx in enumerate(HEADS):
        erase = i == 0
        # le blindage (mu-metal chrome satine), face arrondie contre la bande
        body = rbox(f"head{i}", hx - 9.5, TAPE_Y + 0.15, hx + 9.5, TAPE_Y + 15.5, 2.2, REEL_Z + 1.1 + TAPE_W + 1.6, 3.5,
                    mats["erase" if erase else "head"], 0.6)
        # l'entrefer (le trait sombre au contact de la bande), vu par-dessus
        rbox(f"gap{i}", hx - 0.35, TAPE_Y + 0.05, hx + 0.35, TAPE_Y + 3.0, REEL_Z + 1.1 + TAPE_W + 1.55,
             REEL_Z + 1.1 + TAPE_W + 1.75, 0.15, mats["hubdark"], 0.0)
        # deux vis de reglage
        for sx in (-5.2, 5.2):
            cylinder(f"hs{i}{sx}", hx + sx, TAPE_Y + 10.5, 2.2, REEL_Z + 1.1 + TAPE_W + 2.2, 1.5, mats["screw"], segs=32, bevel=0.3)
    # les guides
    for k, (gx, gy, gr) in enumerate(GUIDES):
        cylinder(f"guide{k}", gx, gy, 0.0, REEL_Z + 1.1 + TAPE_W + 1.2, gr, mats["chrome"], segs=64, bevel=0.4)
        cylinder(f"guidecap{k}", gx, gy, REEL_Z + 1.1 + TAPE_W + 1.2, REEL_Z + 1.1 + TAPE_W + 2.2, gr + 1.8, mats["chromeDull"], segs=64, bevel=0.4)
    # cabestan (acier) et galet presseur (caoutchouc noir sur moyeu chrome)
    cx, cy, cr = CAPSTAN
    cylinder("capstan", cx, cy, 0.0, REEL_Z + 1.1 + TAPE_W + 3.0, cr, mats["chrome"], segs=48, bevel=0.3)
    px, py, pr = PINCH
    cylinder("pinch", px, py, REEL_Z + 0.4, REEL_Z + 1.1 + TAPE_W + 1.0, pr, mats["rubber"], segs=96, bevel=0.8)
    cylinder("pinchhub", px, py, REEL_Z + 1.1 + TAPE_W + 1.0, REEL_Z + 1.1 + TAPE_W + 1.8, 3.4, mats["chrome"], segs=48, bevel=0.3)
    rbox("pinchArm", px - 3, py - 3, px + 30, py + 3, 2.0, 4.5, 2.5, mats["headbase"], 0.4)

    # la bande : de la galette gauche au guide gauche, sous les tetes, au guide droit, a la galette droite
    (lx, ly, lr), (rx, ry, rr) = REELS
    (g1x, g1y, g1r), (g2x, g2y, g2r) = GUIDES
    a0, b0 = tangent_ext((lx, ly), lr, (g1x, g1y), g1r, -1)
    tape_strip("tape1", a0, b0, mats["tape"])
    a1, b1 = tangent_ext((g2x, g2y), g2r, (rx, ry), rr, -1)
    tape_strip("tape3", a1, b1, mats["tape"])
    tape_strip("tape2", (g1x, g1y - g1r), (g2x, g2y - g2r), mats["tape"])
    ang_b0 = math.atan2(b0.y - g1y, b0.x - g1x)
    tape_arc("tapeg1", g1x, g1y, g1r, ang_b0, -math.pi / 2, mats["tape"])
    ang_a1 = math.atan2(a1.y - g2y, a1.x - g2x)
    tape_arc("tapeg2", g2x, g2y, g2r, -math.pi / 2, ang_a1 + 0.0 if ang_a1 > -math.pi / 2 else ang_a1 + 2 * math.pi, mats["tape"])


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
    cy.max_bounces = 8
    cy.diffuse_bounces = 3
    cy.glossy_bounces = 5
    cy.transmission_bounces = 2
    cy.transparent_max_bounces = 8
    cy.caustics_reflective = False
    cy.caustics_refractive = False
    cy.blur_glossy = 0.6
    cy.sample_clamp_indirect = 6.0
    sc.render.threads_mode = "AUTO"
    sc.view_settings.view_transform = "Standard"
    sc.view_settings.look = "None"
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_mode = "RGBA"
    sc.render.image_settings.color_depth = "8"

    world = bpy.data.worlds.new("world")
    sc.world = world
    wn = nodes_of(world)
    wn.nodes["Background"].inputs["Color"].default_value = (0.004, 0.0038, 0.0036, 1)
    wn.nodes["Background"].inputs["Strength"].default_value = 1.0

    plate = principled("plate", (0.045, 0.044, 0.046), 0.85, 0.32)
    add_bump(plate, 40.0, 0.12, 0.02, stretch=(0.02, 8.0, 1.0), detail=10.0)
    fl = principled("flange", (0.80, 0.80, 0.81), 1.0, 0.22)
    radial_brush(fl, 0.25)
    head = principled("head", (0.72, 0.72, 0.74), 1.0, 0.16)
    erase = principled("erase", (0.55, 0.53, 0.5), 1.0, 0.3)
    tape = principled("tape", (0.17, 0.09, 0.05), 0.0, 0.38, Coat_Weight=0.25, Coat_Roughness=0.25)
    add_bump(tape, 900.0, 0.08, 0.01, stretch=(1, 1, 30.0))
    mats = {
        "plate": plate,
        "flange": fl,
        "tape": tape,
        "hub": principled("hub", (0.018, 0.018, 0.019), 0.0, 0.32),
        "hubdark": principled("hubdark", (0.006, 0.006, 0.006), 0.0, 0.6),
        "paint": principled("paint", (0.85, 0.83, 0.78), 0.0, 0.5),
        "chrome": principled("chrome", (0.93, 0.93, 0.94), 1.0, 0.06),
        "chromeDull": principled("chromeDull", (0.7, 0.7, 0.71), 1.0, 0.28),
        "screw": principled("screw", (0.6, 0.6, 0.6), 1.0, 0.25),
        "head": head,
        "erase": erase,
        "headbase": principled("headbase", (0.012, 0.012, 0.013), 0.3, 0.45),
        "rubber": principled("rubber", (0.012, 0.012, 0.012), 0.0, 0.7),
    }
    add_bump(mats["rubber"], 60.0, 0.1, 0.02)
    build_deck(mats)
    reels = []
    for tag, (x, y, pr) in zip("ab", REELS):
        reels.append(build_reel(tag, x, y, pr, mats))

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

    # le studio : grande boite en haut a gauche (comme le reste de la face), un plafond doux, un filet chaud a droite
    softbox("key", (420, 260), (-330, 300, 420), (0, 0, 0), 2.6)
    softbox("top", (500, 400), (0, 0, 700), (0, 0, 0), 0.55)
    softbox("rim", (60, 400), (420, -120, 120), (0, 0, 0), 1.6, (1.0, 0.82, 0.62))
    softbox("strip", (600, 30), (0, -300, 200), (0, 0, 0), 1.2, (0.92, 0.95, 1.0))

    cam = bpy.data.cameras.new("cam")
    cam.lens = LENS
    cam.sensor_width = 36.0
    cam.sensor_fit = "HORIZONTAL"
    co = link(bpy.data.objects.new("cam", cam))
    dist = DECK_W * LENS / 36.0
    co.location = (0, CAM_Y0 - dist * math.sin(TILT), dist * math.cos(TILT))
    co.rotation_euler = (TILT, 0, 0)
    sc.camera = co
    return mats, reels


def deck_px(scale):
    return int(round(DECK_W * scale)), int(round(DECK_H * scale))


def render_to(path, scale, border=None):
    """border = (u0, v0, u1, v1) : la part de l'image (0..1, v vers le haut) a rendre seule"""
    sc = bpy.context.scene
    w, h = deck_px(scale)
    sc.render.resolution_x, sc.render.resolution_y = w, h
    sc.render.resolution_percentage = 100
    r = sc.render
    if border is None:
        r.use_border = False
    else:
        r.use_border = True
        r.use_crop_to_border = True
        r.border_min_x, r.border_min_y, r.border_max_x, r.border_max_y = border
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)


def reel_box(k, scale):
    """La boite de la bobine k dans l'image (projection de son pourtour), calee sur les pixels"""
    from bpy_extras.object_utils import world_to_camera_view

    sc = bpy.context.scene
    bpy.context.view_layer.update()
    w, h = deck_px(scale)
    x, y, _ = REELS[k]
    us, vs = [], []
    for i in range(72):
        a = 2 * math.pi * i / 72
        for z in (REEL_Z - 1, REEL_Z + 12):
            p = world_to_camera_view(sc, sc.camera, Vector((x + (REEL_R + 1.5) * math.cos(a), y + (REEL_R + 1.5) * math.sin(a), z)))
            us.append(p.x)
            vs.append(p.y)
    px0, px1 = math.floor(min(us) * w) - 2, math.ceil(max(us) * w) + 2
    py0, py1 = math.floor(min(vs) * h) - 2, math.ceil(max(vs) * h) + 2
    return (px0 / w, py0 / h, px1 / w, py1 / h)


def main():
    import time

    mats, reels = build()
    todo = (args.only or "bg,a,b").split(",")
    sc = bpy.context.scene
    reel_objs = {tag: parts + [root] for tag, (root, parts) in zip("ab", reels)}
    others = [o for o in bpy.data.objects if o.type == "MESH" and not any(o in v for v in reel_objs.values())
              and o.name not in ("key", "top", "rim", "strip")]
    # les tetes (le haut de l'entrefer) et le centre des bobines, dans la fenetre de la platine : pour la face
    from bpy_extras.object_utils import world_to_camera_view
    sc.render.resolution_x, sc.render.resolution_y = deck_px(1.0)
    bpy.context.view_layer.update()
    for i, hx in enumerate(HEADS):
        p = world_to_camera_view(sc, sc.camera, Vector((hx, TAPE_Y + 8.0, REEL_Z + 1.1 + TAPE_W + 1.7)))
        print(f"KHEAD {i} {p.x * DECK_W:.2f} {(1 - p.y) * DECK_H:.2f}", flush=True)
    for k, (x, y, _) in enumerate(REELS):
        p = world_to_camera_view(sc, sc.camera, Vector((x, y, REEL_Z + 10)))
        print(f"KHUB {k} {p.x * DECK_W:.2f} {(1 - p.y) * DECK_H:.2f}", flush=True)
    if "bg" in todo:
        sc.render.film_transparent = False
        for v in reel_objs.values():
            for o in v:
                o.visible_camera = False
        for o in others:
            o.visible_camera = True
        t0 = time.time()
        render_to(os.path.join(args.out, "deck-bg.png"), args.scale)
        print(f"rendu platine : {time.time() - t0:.0f} s", flush=True)
        from PIL import Image
        Image.open(os.path.join(args.out, "deck-bg.png")).convert("RGB").save(os.path.join(args.out, "deck-bg.jpg"), quality=92, subsampling=0)
        os.remove(os.path.join(args.out, "deck-bg.png"))
    for k, tag in enumerate("ab"):
        if tag not in todo:
            continue
        sc.render.film_transparent = True
        for o in others:
            o.visible_camera = False
        for t2, v in reel_objs.items():
            for o in v:
                o.visible_camera = t2 == tag
        root = reels[k][0]
        sc.render.resolution_x, sc.render.resolution_y = deck_px(args.reel_scale)
        border = reel_box(k, args.reel_scale)
        # la boite en unites de la fenetre de la platine (x, y vers le bas, w, h) : a recopier dans la face (kReel)
        u0, v0, u1, v1 = border
        print(f"KREEL {tag} {u0 * DECK_W:.3f} {(1 - v1) * DECK_H:.3f} {(u1 - u0) * DECK_W:.3f} {(v1 - v0) * DECK_H:.3f}", flush=True)
        for f in range(args.frames):
            root.rotation_euler = (0, 0, -math.radians(120.0 * f / args.frames))  # sens horaire vu de dessus
            t0 = time.time()
            render_to(os.path.join(args.out, f"reel-{tag}-{f:02d}.png"), args.reel_scale, border)
            print(f"bobine {tag} vue {f} : {time.time() - t0:.0f} s", flush=True)


main()
print("ok", flush=True)
