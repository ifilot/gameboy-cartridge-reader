"""Blender scene for the reader PCB renders; started by render.py.

Run as: blender -b --factory-startup --python scene.py -- --glb ... (see
render.py). Works in metres at real size: the board is 68.2 x 51.9 mm.
"""
import argparse
import math
import os
import re
import sys

import bmesh
import bpy
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Matrix, Vector

MM = 0.001

ap = argparse.ArgumentParser()
for name in ("--glb", "--pcb", "--layers", "--case", "--out"):
    ap.add_argument(name, required=True)
ap.add_argument("--views", default="hero,top")
ap.add_argument("--samples", type=int, default=1024)
ap.add_argument("--width", type=int, default=1600)
ap.add_argument("--save-blend")
A = ap.parse_args(sys.argv[sys.argv.index("--") + 1:])

bpy.ops.wm.read_factory_settings(use_empty=True)  # no default cube, camera or light
scene = bpy.context.scene


# --------------------------------------------------------------------------
# Render device: the NVIDIA GPU through OptiX (CUDA as a fallback), never CPU.

def use_gpu():
    prefs = bpy.context.preferences.addons["cycles"].preferences
    for kind in ("OPTIX", "CUDA"):
        try:
            prefs.compute_device_type = kind
        except TypeError:
            continue
        prefs.get_devices()
        gpus = [d for d in prefs.devices if d.type == kind]
        if gpus:
            for d in prefs.devices:
                d.use = d.type == kind
            scene.cycles.device = "GPU"
            print("RENDER DEVICE:", kind, ", ".join(d.name for d in gpus), flush=True)
            return
    sys.exit("No OptiX or CUDA GPU found; refusing to render on the CPU")


# --------------------------------------------------------------------------
# Board file: footprint positions, needed for the parts without a model.

PCB = open(A.pcb, encoding="utf-8").read()


def footprints():
    starts = [m.start() for m in re.finditer(r"\n\t\(footprint \"", PCB)] + [len(PCB)]
    out = {}
    for a, b in zip(starts, starts[1:]):
        block = PCB[a:b]
        ref = re.search(r'\(property "Reference" "([^"]+)"', block).group(1)
        at = [float(v) for v in re.search(r"\n\t\t\(at ([^)]+)\)", block).group(1).split()]
        layer = re.search(r'\(layer "([^"]+)"\)', block).group(1)
        pads = []
        for m in re.finditer(r'\(pad "[^"]*" (thru_hole|np_thru_hole|smd|connect) (\w+)\s*\(at ([^)]+)\)\s*'
                             r'(?:\(locked[^)]*\)\s*)?\(size ([^)]+)\)', block):
            pads.append((m.group(1), [float(v) for v in m.group(3).split()],
                         [float(v) for v in m.group(4).split()]))
        out[ref] = dict(x=at[0], y=at[1], rot=at[2] if len(at) > 2 else 0.0, layer=layer, pads=pads)
    return out


FP = footprints()


def fp_point(fp, u, v):
    """Footprint-local point (KiCad mm, y down) to board coordinates."""
    t = math.radians(fp["rot"])
    return (fp["x"] + u * math.cos(t) + v * math.sin(t),
            fp["y"] - u * math.sin(t) + v * math.cos(t))


# --------------------------------------------------------------------------
# Import and centre the board.

bpy.ops.import_scene.gltf(filepath=A.glb)
meshes = [o for o in scene.objects if o.type == "MESH"]


def world_bbox(objs):
    pts = [o.matrix_world @ Vector(c) for o in objs for c in o.bound_box]
    return (Vector([min(p[i] for p in pts) for i in range(3)]),
            Vector([max(p[i] for p in pts) for i in range(3)]))


def xy_area(o):
    lo, hi = world_bbox([o])
    return (hi.x - lo.x) * (hi.y - lo.y)


body = max(meshes, key=xy_area)
lo, hi = world_bbox([body])
CX, CY = (lo.x + hi.x) / 2, (lo.y + hi.y) / 2
BW, BH = hi.x - lo.x, hi.y - lo.y
for o in scene.objects:
    if o.parent is None:
        o.location -= Vector((CX, CY, 0))
bpy.context.view_layer.update()

# Board body: own transform applied, so object space is world space.
mw = body.matrix_world.copy()
body.parent = None
body.matrix_world = mw
body.data = body.data.copy()
body.data.transform(body.matrix_world)
body.matrix_world = Matrix()
lo, hi = world_bbox([body])
TOP, BOTTOM = hi.z, lo.z
PADZ = TOP + 0.09 * MM  # where KiCad seats the components


def k2b(x, y, z=0.0):
    """KiCad board mm to scene metres."""
    return Vector((x * MM - CX, -y * MM - CY, z))


def ref_of(o):
    """Reference of the component a model mesh belongs to, or None."""
    p = o.parent
    while p is not None:
        if p.name.split(".")[0] in FP:
            return p.name.split(".")[0]
        p = p.parent
    return None


def parts(ref):
    """Mesh objects of the component with this reference."""
    return [o for o in meshes if ref_of(o) == ref]


# --------------------------------------------------------------------------
# Materials.

def new_material(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    return m, nt, out


def bsdf(nt, color, rough, metal=0.0, coat=0.0, coat_rough=0.05, emission=None, strength=0.0):
    p = nt.nodes.new("ShaderNodeBsdfPrincipled")
    p.inputs["Base Color"].default_value = (*color, 1)
    p.inputs["Roughness"].default_value = rough
    p.inputs["Metallic"].default_value = metal
    p.inputs["Coat Weight"].default_value = coat
    p.inputs["Coat Roughness"].default_value = coat_rough
    if emission:
        p.inputs["Emission Color"].default_value = (*emission, 1)
        p.inputs["Emission Strength"].default_value = strength
    return p


def micro_bump(nt, scale, strength, distance=0.02 * MM):
    """Fine noise bump in object space, for cast plastic and solder."""
    tc = nt.nodes.new("ShaderNodeTexCoord")
    nz = nt.nodes.new("ShaderNodeTexNoise")
    nz.inputs["Scale"].default_value = scale
    nz.inputs["Detail"].default_value = 6
    nt.links.new(tc.outputs["Object"], nz.inputs["Vector"])
    bp = nt.nodes.new("ShaderNodeBump")
    bp.inputs["Strength"].default_value = strength
    bp.inputs["Distance"].default_value = distance
    nt.links.new(nz.outputs["Fac"], bp.inputs["Height"])
    return bp


def simple(name, color, rough, metal=0.0, bump=None, **kw):
    m, nt, out = new_material(name)
    p = bsdf(nt, color, rough, metal, **kw)
    if bump:
        nt.links.new(micro_bump(nt, *bump).outputs["Normal"], p.inputs["Normal"])
    nt.links.new(p.outputs[0], out.inputs["Surface"])
    return m


MAT = {
    "tin": simple("tin", (0.86, 0.86, 0.86), 0.2, 1.0, bump=(4000, 0.05)),
    "gold": simple("gold", (1.0, 0.77, 0.34), 0.18, 1.0),
    "bronze": simple("phosphor bronze", (0.62, 0.42, 0.24), 0.35, 1.0),
    "nickel": simple("nickel", (0.74, 0.72, 0.68), 0.14, 1.0),
    "epoxy": simple("epoxy", (0.016, 0.016, 0.018), 0.55, bump=(9000, 0.25)),
    "black": simple("black plastic", (0.018, 0.018, 0.02), 0.45),
    "mlcc": simple("mlcc", (0.20, 0.13, 0.075), 0.5, bump=(9000, 0.15)),
    "ceramic": simple("ceramic", (0.70, 0.70, 0.66), 0.5),
    "res_top": simple("resistor overcoat", (0.012, 0.012, 0.012), 0.35),
    "fuse_top": simple("fuse overcoat", (0.03, 0.20, 0.05), 0.35),
    "marking": simple("laser marking", (0.30, 0.30, 0.30), 0.85),
    "ink": simple("printed ink", (0.012, 0.012, 0.014), 0.6),
    "slot": simple("slot plastic", (0.075, 0.076, 0.08), 0.68, bump=(12000, 0.45)),
    "steel": simple("zinc steel", (0.74, 0.74, 0.76), 0.3, 1.0),
    "solder": simple("solder", (0.82, 0.82, 0.84), 0.12, 1.0),
}

LED_COLOR = {  # from the photo of the board
    "D5": (0.05, 1.0, 0.12),   # ON, lit in the renders
    "D1": (1.0, 0.70, 0.04),   # RD
    "D2": (1.0, 0.02, 0.015),  # WR
    "D3": (0.05, 1.0, 0.12),   # RST
    "D4": (0.85, 0.85, 0.80),  # RAM
}
LIT = {"D5"}


def led_material(ref):
    c = LED_COLOR[ref]
    lit = ref in LIT
    return simple(f"led {ref}", tuple(0.25 + 0.75 * v for v in c) if lit else tuple(0.08 + 0.75 * v for v in c), 0.2, coat=1.0,
                  emission=c if lit else None, strength=4.0 if lit else 0.0)


def classify(col):
    """KiCad's model colours to one of the materials above."""
    r, g, b = col[:3]
    near = lambda *t: all(abs(x - y) < 0.03 for x, y in zip((r, g, b), t))
    if near(0.65, 0.64, 0.57):
        return "tin"
    if near(0.71, 0.5, 0.21):
        return "gold"
    if near(0.12, 0.06, 0.04):
        return "mlcc"
    if near(0.78, 0.77, 0.63):
        return "ceramic"
    if near(0.44, 0.4, 0.32):
        return "epoxy"
    if near(0.09, 0.42, 0.17):
        return "led"
    if max(r, g, b) < 0.012:
        return "res_top"
    if max(r, g, b) < 0.05:
        return "epoxy"
    if abs(r - g) < 0.02 and abs(g - b) < 0.02 and r > 0.1:
        return "nickel"
    if near(0.133, 0.061, 0.0):
        return "nickel"  # HC-49 crystal base
    return None


for o in meshes:
    if o is body:
        continue
    ref = ref_of(o)
    o.data = o.data.copy()  # per-part overrides must not leak to shared meshes
    for i, slot in enumerate(o.data.materials):
        if slot is None:
            continue
        kind = classify(slot.diffuse_color)
        if kind is None:
            print("unmapped material", slot.name, tuple(round(v, 3) for v in slot.diffuse_color), "on", ref)
            kind = "black"
        if ref in LED_COLOR and kind == "ceramic":
            # The large light top of KiCad's LED model is the lens.
            o.data.materials[i] = led_material(ref)
        elif kind == "led":
            o.data.materials[i] = MAT["epoxy"]  # the die, under the lens
        elif kind == "res_top" and ref == "F1":
            o.data.materials[i] = MAT["fuse_top"]
        else:
            o.data.materials[i] = MAT[kind]


# Board surface: copper, mask openings and silkscreen from the KiCad layers.

def image(name):
    img = bpy.data.images.load(os.path.join(A.layers, name))
    img.colorspace_settings.name = "Non-Color"
    return img


def tex(nt, uv, name, interp="Cubic"):
    t = nt.nodes.new("ShaderNodeTexImage")
    t.image = image(name)
    t.interpolation = interp
    t.extension = "EXTEND"
    nt.links.new(uv.outputs["UV"], t.inputs["Vector"])
    return t.outputs["Color"]


def math_node(nt, op, a, b=None):
    n = nt.nodes.new("ShaderNodeMath")
    n.operation = op
    for i, v in enumerate((a, b)):
        if v is None:
            continue
        if isinstance(v, (int, float)):
            n.inputs[i].default_value = v
        else:
            nt.links.new(v, n.inputs[i])
    return n.outputs[0]


def mix_shader(nt, fac, a, b):
    n = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(fac, n.inputs[0])
    nt.links.new(a, n.inputs[1])
    nt.links.new(b, n.inputs[2])
    return n.outputs[0]


MASK = (0.010, 0.070, 0.022)       # standard green mask over bare laminate
MASK_CU = (0.045, 0.190, 0.030)    # the same mask over copper


def board_surface(side):
    m, nt, out = new_material(f"pcb {side}")
    uv = nt.nodes.new("ShaderNodeUVMap")
    cu = tex(nt, uv, f"{side}.Cu.png")
    soft = tex(nt, uv, f"{side}.Cu.soft.png")
    opening = tex(nt, uv, f"{side}.Mask.png")
    silk = tex(nt, uv, f"{side}.SilkS.png")
    covered = math_node(nt, "SUBTRACT", 1.0, opening)
    silk = math_node(nt, "MULTIPLY", silk, covered)

    tint = nt.nodes.new("ShaderNodeMix")
    tint.data_type = "RGBA"
    nt.links.new(soft, tint.inputs["Factor"])
    tint.inputs["A"].default_value = (*MASK, 1)
    tint.inputs["B"].default_value = (*MASK_CU, 1)
    mask = bsdf(nt, (0, 0, 0), 0.32, coat=0.7, coat_rough=0.1)
    nt.links.new(tint.outputs["Result"], mask.inputs["Base Color"])

    hasl = bsdf(nt, (0.80, 0.80, 0.82), 0.20, 1.0)
    laminate = bsdf(nt, (0.42, 0.33, 0.15), 0.55)
    ink = bsdf(nt, (0.82, 0.82, 0.80), 0.7)

    shader = mix_shader(nt, opening, mask.outputs[0], mix_shader(nt, cu, laminate.outputs[0], hasl.outputs[0]))
    shader = mix_shader(nt, silk, shader, ink.outputs[0])

    # Relief: copper under the mask, the mask itself, ink on top, domed solder.
    h = math_node(nt, "MULTIPLY", soft, 0.5)
    h = math_node(nt, "ADD", h, math_node(nt, "MULTIPLY", covered, 0.6))
    h = math_node(nt, "ADD", h, math_node(nt, "MULTIPLY", silk, 0.5))
    h = math_node(nt, "ADD", h, math_node(nt, "MULTIPLY", math_node(nt, "MULTIPLY", opening, cu), 0.9))
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Distance"].default_value = 0.03 * MM
    bump.inputs["Strength"].default_value = 1.0 if side == "F" else -1.0
    nt.links.new(h, bump.inputs["Height"])
    solder_bump = micro_bump(nt, 2500, 0.25)
    for p, n in ((mask, bump), (ink, bump), (laminate, bump), (hasl, solder_bump)):
        nt.links.new(n.outputs["Normal"], p.inputs["Normal"])
    nt.links.new(solder_bump.outputs["Normal"], hasl.inputs["Normal"])
    nt.links.new(shader, out.inputs["Surface"])
    return m


def board_edge():
    m, nt, out = new_material("pcb edge")
    uv = nt.nodes.new("ShaderNodeUVMap")
    plated = math_node(nt, "MAXIMUM", tex(nt, uv, "F.Cu.closed.png", "Linear"),
                       tex(nt, uv, "B.Cu.closed.png", "Linear"))
    plated = math_node(nt, "GREATER_THAN", plated, 0.5)
    fr4 = bsdf(nt, (0.30, 0.25, 0.12), 0.6)
    nt.links.new(micro_bump(nt, 6000, 0.3).outputs["Normal"], fr4.inputs["Normal"])
    tin = bsdf(nt, (0.78, 0.78, 0.80), 0.25, 1.0)
    nt.links.new(mix_shader(nt, plated, fr4.outputs[0], tin.outputs[0]), out.inputs["Surface"])
    return m


def texture_board():
    me = body.data
    me.materials.clear()
    for m in (board_surface("F"), board_surface("B"), board_edge()):
        me.materials.append(m)
    uvl = me.uv_layers.new(name="UVMap")
    x0, y0 = -BW / 2, -BH / 2
    for poly in me.polygons:
        nz = poly.normal.z
        poly.material_index = 0 if nz > 0.5 else 1 if nz < -0.5 else 2
        for li in poly.loop_indices:
            co = me.vertices[me.loops[li].vertex_index].co
            uvl.data[li].uv = ((co.x - x0) / BW, (co.y - y0) / BH)


texture_board()


# --------------------------------------------------------------------------
# Geometry helpers.

def mesh_object(name, bm, mat, bevel=0.0):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    scene.collection.objects.link(o)
    me.materials.append(mat)
    for p in me.polygons:
        p.use_smooth = False
    if bevel:
        mod = o.modifiers.new("bevel", "BEVEL")
        mod.width = bevel
        mod.segments = 2
        mod.limit_method = "ANGLE"
        mod.harden_normals = True
        for p in me.polygons:
            p.use_smooth = True
    return o


def add_box(bm, lo, hi):
    r = bmesh.ops.create_cube(bm, size=1.0)
    for v in r["verts"]:
        v.co = Vector([lo[i] + (v.co[i] + 0.5) * (hi[i] - lo[i]) for i in range(3)])


def footprint_box(bm, fp, u0, u1, v0, v1, z0, z1):
    """Box in footprint mm (v down, z up from the pads), rotation 0 or 180."""
    a = fp_point(fp, u0, v0)
    b = fp_point(fp, u1, v1)
    p, q = k2b(*a, PADZ + z0 * MM), k2b(*b, PADZ + z1 * MM)
    add_box(bm, [min(p[i], q[i]) for i in range(3)], [max(p[i], q[i]) for i in range(3)])


# --------------------------------------------------------------------------
# U1: the cartridge slot has no 3D model. Modelled on close-ups of the slot
# on the board (a GBA SP style slot), with the 1.5 mm contact pitch as scale:
# a thin top plate whose front edge overhangs as a 1 mm lip, short comb teeth
# hanging under the lip with the spring contacts across between them, a wide
# floor in front with a thin rail along the front edge (broken at the two
# flat clips), end posts, and a ribbed comb on the back down which the pins
# run to their feet.

def footprint_prism(bm, fp, u0, u1, profile):
    """Side profile [(v, z), ...] in footprint mm, extruded from u0 to u1."""
    rings = [[bm.verts.new(k2b(*fp_point(fp, u, v), PADZ + z * MM)) for v, z in profile] for u in (u0, u1)]
    bm.faces.new(rings[0][::-1])
    bm.faces.new(rings[1])
    n = len(profile)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((rings[0][i], rings[0][j], rings[1][j], rings[1][i]))


def cartridge_slot():
    fp = FP["U1"]
    assert fp["rot"] % 180 == 0, "slot model expects a footprint at 0 or 180 degrees"
    W, POST = 28.5, 26.9                    # half width outside, inside the end posts
    BACK, FRONT = -8.2, 8.3
    TOP, REAR_TOP, BAND = 4.3, 4.5, -3.0    # top, raised rear band, where it starts
    BODY, LIP = 2.4, 4.4                    # front of the body under the lip, front of the lip
    LIP_LO, TOOTH_LO, FLOOR = 3.25, 1.45, 0.8
    RAIL = 7.3                              # back edge of the front rail
    pitch = lambda i: 23.25 - 1.5 * i       # pin 1 .. 32

    def plate(rear):
        """Side profile of the body and its top plate, crisp but for a small chamfer."""
        return [(BACK, 0), (BODY, 0), (BODY, LIP_LO), (LIP, LIP_LO), (LIP, TOP - 0.2), (LIP - 0.2, TOP),
                (BAND, TOP), (BAND - 0.2, rear), (BACK + 0.6, rear), (BACK + 0.25, rear - 0.12),
                (BACK + 0.07, rear - 0.35), (BACK, rear - 0.65)]

    bm = bmesh.new()
    box = lambda *a: footprint_box(bm, fp, *a)
    # Body and top plate, with a key notch and a seam in the raised rear band.
    for u0, u1, rear in ((-POST, -10.5, REAR_TOP), (-10.5, -6.6, TOP - 0.25), (-6.6, 7.0, REAR_TOP),
                         (7.0, 7.25, TOP), (7.25, POST, REAR_TOP)):
        footprint_prism(bm, fp, u0, u1, plate(rear))
    # End posts, set back from the floor, with a window in the end face.
    for s in (-1, 1):
        box(*sorted((s * POST, s * (W - 0.6))), BACK, 5.6, 0, REAR_TOP)
        skin = sorted((s * (W - 0.6), s * W))
        box(*skin, BACK, -7.5, 0, REAR_TOP)
        box(*skin, -4.8, 5.6, 0, REAR_TOP)
        box(*skin, -7.5, -4.8, 0, 0.8)
        box(*skin, -7.5, -4.8, 3.5, REAR_TOP)
    # Comb teeth under the lip, short of the floor; none beyond the contacts,
    # which leaves a pocket at each end.
    for i in range(-1, 32):
        u = pitch(i) - 0.75
        box(u - 0.18, u + 0.18, BODY, LIP - 0.05, TOOTH_LO, LIP_LO)
        box(u - 0.24, u + 0.24, LIP - 0.45, LIP - 0.05, TOOTH_LO - 0.15, TOOTH_LO + 0.2)  # nub
    # Floor out to the front edge, with a rail along it, broken at the clips.
    box(-W, W, BODY, FRONT, 0, FLOOR)
    for u0, u1 in ((-W, -16.0), (-10.0, 10.0), (16.0, W)):
        box(u0, u1, RAIL, FRONT, FLOOR, FLOOR + 0.6)
    for s in (-1, 1):  # the floor is cut back where the clips sit
        box(*sorted((s * 10.0, s * 16.0)), RAIL, FRONT, 0, 0.001)
    # Comb on the back: ribs between the pins.
    for i in range(-1, 32):
        u = pitch(i) - 0.75
        box(u - 0.17, u + 0.17, BACK - 0.35, BACK, 0, 3.7)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    slot = mesh_object("U1 slot", bm, MAT["slot"], bevel=0.04 * MM)

    bm = bmesh.new()
    box = lambda *a: footprint_box(bm, fp, *a)
    for i in range(32):
        u = pitch(i)
        box(u - 0.4, u + 0.4, BACK - 0.35, BACK + 0.2, 3.45, 3.65)    # out of the body
        box(u - 0.4, u + 0.4, BACK - 0.35, BACK - 0.15, 0.15, 3.65)   # flat strip down the back
        box(u - 0.3, u + 0.3, -10.9, BACK - 0.15, 0, 0.2)             # foot on the pad
    for s in (-1, 1):  # flat clips, soldered to the pads at the front edge
        x = s * 13
        box(x - 2.2, x + 2.2, RAIL + 0.2, 10.9, 0, 0.2)
        box(x - 2.2, x + 2.2, RAIL + 0.2, RAIL + 0.4, 0, FLOOR)
    mesh_object("U1 pins", bm, MAT["tin"], bevel=0.04 * MM)

    bm = bmesh.new()
    for i in range(32):  # spring contacts, across the cell near the bottom of the teeth
        u = pitch(i)
        footprint_box(bm, fp, u - 0.55, u + 0.55, BODY + 0.3, LIP - 0.55, TOOTH_LO + 0.1, TOOTH_LO + 0.22)
    mesh_object("U1 contacts", bm, MAT["bronze"], bevel=0.04 * MM)
    return slot


# Small pan-head screws in the four mounting holes: 3.4 mm across, 0.9 mm
# tall, with a slightly domed top and a Phillips recess.

SCREW_PROFILE = [(0.0, 0.9), (0.55, 0.885), (1.0, 0.845), (1.33, 0.78), (1.55, 0.69), (1.66, 0.6),
                 (1.7, 0.52), (1.7, 0.47), (1.7, 0.0), (0.0, 0.0)]  # (radius, height) in mm


def screws():
    for ref in ("H1", "H2", "H3", "H4"):
        fp = FP[ref]
        base = k2b(fp["x"], fp["y"], TOP)
        bm = bmesh.new()
        vs = [bm.verts.new(base + Vector((r, 0, z)) * MM) for r, z in SCREW_PROFILE]
        es = [bm.edges.new((vs[i], vs[i + 1])) for i in range(len(vs) - 1)]
        bmesh.ops.spin(bm, geom=vs + es, cent=base, axis=(0, 0, 1), angle=2 * math.pi, steps=64,
                       use_merge=True)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4 * MM)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        head = mesh_object(f"{ref} screw", bm, MAT["steel"])
        for p in head.data.polygons:
            p.use_smooth = abs(p.normal.z) > 0.05  # dome smooth, side and bottom flat
        # Phillips recess: one plus-shaped prism, so the boolean stays manifold.
        c = base + Vector((0, 0, 0.5 * MM))
        arm, half = 0.8 * MM, 0.19 * MM
        plus = [(half, half), (arm, half), (arm, -half), (half, -half), (half, -arm), (-half, -arm),
                (-half, -half), (-arm, -half), (-arm, half), (-half, half), (-half, arm), (half, arm)]
        cut = bmesh.new()
        face = cut.faces.new([cut.verts.new(c + Vector((x, y, 0))) for x, y in plus])
        ext = bmesh.ops.extrude_face_region(cut, geom=[face])
        bmesh.ops.translate(cut, verts=[g for g in ext["geom"] if isinstance(g, bmesh.types.BMVert)],
                            vec=(0, 0, 1.0 * MM))
        bmesh.ops.recalc_face_normals(cut, faces=cut.faces)
        cutter = mesh_object(f"{ref} recess", cut, MAT["steel"])
        cutter.hide_render = cutter.hide_viewport = True
        mod = head.modifiers.new("recess", "BOOLEAN")
        mod.operation = "DIFFERENCE"
        mod.object = cutter
        mod.solver = "EXACT"


# Solder joints under the through-hole parts on the top side.

def solder_joints():
    for ref in ("SW1", "Y1"):
        fp = FP[ref]
        for kind, (u, v, *_), size in fp["pads"]:
            if kind != "thru_hole":
                continue
            x, y = fp_point(fp, u, v)
            bm = bmesh.new()
            r = min(size) / 2 * 0.92
            # Wide where it wets the pad, narrow around the lead.
            bmesh.ops.create_cone(bm, cap_ends=True, segments=32, radius1=0.45 * MM, radius2=r * MM,
                                  depth=0.75 * MM)
            bmesh.ops.translate(bm, verts=bm.verts, vec=k2b(x, y, BOTTOM - 0.375 * MM))
            o = mesh_object(f"{ref} joint", bm, MAT["solder"])
            for p in o.data.polygons:
                p.use_smooth = True
            mod = o.modifiers.new("smooth", "SUBSURF")
            mod.levels = mod.render_levels = 1


# Part markings, as on the real board's chips.

def marking(ref, text, size, angle, mat="marking"):
    objs = parts(ref)
    lo, hi = world_bbox(objs)
    cu = bpy.data.curves.new(f"{ref} marking", "FONT")
    cu.body = text
    cu.size = size * MM
    cu.align_x = "CENTER"
    cu.align_y = "CENTER"
    cu.space_line = 1.15
    o = bpy.data.objects.new(f"{ref} marking", cu)
    scene.collection.objects.link(o)
    o.location = ((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, hi.z + 0.003 * MM)
    o.rotation_euler = (0, 0, math.radians(angle))
    cu.materials.append(MAT[mat])
    return o


cartridge_slot()
screws()
solder_joints()
marking("Y1", "16.000", 1.25, 0, "ink")


# The case, as printed: STL is Y-up and turned so its USB notch meets J1.

def case():
    bpy.ops.wm.stl_import(filepath=A.case)
    o = bpy.context.selected_objects[0]
    o.name = "case"
    o.data.transform(Matrix.Rotation(math.pi / 2, 4, "X"))   # Y-up to Z-up
    o.data.transform(Matrix.Rotation(math.pi, 4, "Z"))
    o.data.transform(Matrix.Scale(MM, 4))
    o.data.transform(Matrix.Translation((0, 0, BOTTOM - 5.0 * MM)))  # standoffs at 5.0 mm
    o.location = (0, 0, 0)
    m, nt, out = new_material("PLA")
    p = bsdf(nt, (0.016, 0.016, 0.017), 0.6)
    # Printed in two colours: the 2 mm floor orange, the rest black.
    orange = bsdf(nt, (0.80, 0.075, 0.018), 0.55)
    # 0.2 mm layer lines.
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Object"], sep.inputs[0])
    wave = math_node(nt, "SINE", math_node(nt, "MULTIPLY", sep.outputs["Z"], 2 * math.pi / (0.2 * MM)))
    bp = nt.nodes.new("ShaderNodeBump")
    bp.inputs["Strength"].default_value = 0.35
    bp.inputs["Distance"].default_value = 0.02 * MM
    nt.links.new(wave, bp.inputs["Height"])
    nt.links.new(bp.outputs["Normal"], p.inputs["Normal"])
    nt.links.new(bp.outputs["Normal"], orange.inputs["Normal"])
    floor = math_node(nt, "LESS_THAN", sep.outputs["Z"], BOTTOM - 3.0 * MM)
    nt.links.new(mix_shader(nt, floor, p.outputs[0], orange.outputs[0]), out.inputs["Surface"])
    o.data.materials.clear()
    o.data.materials.append(m)
    return o


CASE = case()


# --------------------------------------------------------------------------
# World, lights, ground.

def world():
    w = bpy.data.worlds.new("studio")
    scene.world = w
    w.use_nodes = True
    nt = w.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputWorld")
    env = nt.nodes.new("ShaderNodeTexEnvironment")
    path = os.path.join(bpy.utils.system_resource("DATAFILES"), "studiolights", "world", "studio.exr")
    env.image = bpy.data.images.load(path)
    # Dim as fill light, bright in reflections, so metal reads as metal.
    dim, bright = (nt.nodes.new("ShaderNodeBackground") for _ in range(2))
    dim.inputs["Strength"].default_value = 0.3
    bright.inputs["Strength"].default_value = 1.6
    for bg in (dim, bright):
        nt.links.new(env.outputs["Color"], bg.inputs["Color"])
    path_node = nt.nodes.new("ShaderNodeLightPath")
    mix = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(path_node.outputs["Is Glossy Ray"], mix.inputs[0])
    nt.links.new(dim.outputs[0], mix.inputs[1])
    nt.links.new(bright.outputs[0], mix.inputs[2])
    nt.links.new(mix.outputs[0], out.inputs["Surface"])


def area_light(name, loc, power, size, color=(1, 1, 1)):
    d = bpy.data.lights.new(name, "AREA")
    d.energy = power
    d.size = size
    d.color = color
    o = bpy.data.objects.new(name, d)
    scene.collection.objects.link(o)
    o.location = loc
    o.rotation_euler = (Vector((0, 0, 0)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    return o


def lights(below=False):
    s = -1 if below else 1
    rig = [
        area_light("key", (-0.22, -0.16, 0.36 * s), 3.0, 0.22),
        area_light("fill", (0.30, -0.08, 0.20 * s), 0.6, 0.35, (0.92, 0.95, 1.0)),
        area_light("rim", (0.28, 0.26, 0.09 * s), 0.9, 0.12, (1.0, 0.97, 0.92)),
    ]
    # Softbox over the board seen only in reflections, and only by metal parts:
    # tinned leads, clips and screws mirror it and read as metal.
    over = area_light("reflection", (0.0, -0.03, 0.28 * s), 1.3, 0.4)
    for flag in ("visible_camera", "visible_diffuse", "visible_transmission", "visible_volume_scatter"):
        setattr(over, flag, False)
    over.light_linking.receiver_collection = METAL_PARTS
    rig.append(over)
    if not below:
        x, y = FP["D5"]["x"], FP["D5"]["y"]
        d = bpy.data.lights.new("D5 glow", "POINT")
        d.energy = 0.004
        d.shadow_soft_size = 0.4 * MM
        d.color = LED_COLOR["D5"]
        o = bpy.data.objects.new("D5 glow", d)
        scene.collection.objects.link(o)
        o.location = k2b(x, y, PADZ + 1.4 * MM)
        rig.append(o)
    return rig


def metal_parts():
    """Collection of the metal surfaces. KiCad models are one mesh per part,
    so the metal faces of a part with plastic in it become their own object,
    and only the leads, not the package, see the reflection softbox."""
    metal = {MAT[k] for k in ("tin", "gold", "bronze", "nickel", "steel", "solder")}
    coll = bpy.data.collections.new("metal parts")
    for o in list(scene.objects):
        if o.type != "MESH" or o is body:
            continue
        mats = o.data.materials
        idx = {i for i, m in enumerate(mats) if m in metal}
        if not idx:
            continue
        if len(idx) < len(mats):
            leads = o.data.copy()
            for me, keep_metal in ((leads, True), (o.data, False)):
                bm = bmesh.new()
                bm.from_mesh(me)
                bmesh.ops.delete(bm, geom=[f for f in bm.faces if (f.material_index in idx) != keep_metal],
                                 context="FACES")
                bm.to_mesh(me)
                bm.free()
            n = bpy.data.objects.new(o.name + " metal", leads)
            for c in o.users_collection:
                c.objects.link(n)
            n.parent = o.parent
            n.matrix_parent_inverse = o.matrix_parent_inverse.copy()
            n.matrix_basis = o.matrix_basis.copy()
            n.hide_render = o.hide_render
            o = n
        coll.objects.link(o)
    return coll


def ground(z):
    bpy.ops.mesh.primitive_plane_add(size=2.0, location=(0, 0, z))
    g = bpy.context.active_object
    g.name = "ground"
    g.is_shadow_catcher = True
    return g


# --------------------------------------------------------------------------
# Cameras.

def fit_camera(cam, target, direction, objs, margin):
    """Move cam along direction and shift its lens until the objects' vertices
    fill the frame, minus margin on every side. Returns the distance."""
    pts = [o.matrix_world @ v.co for o in objs for v in o.data.vertices]
    aspect = scene.render.resolution_y / scene.render.resolution_x

    def bounds():
        bpy.context.view_layer.update()
        vs = [world_to_camera_view(scene, cam, p) for p in pts]
        return min(v.x for v in vs), max(v.x for v in vs), min(v.y for v in vs), max(v.y for v in vs)

    for _ in range(3):
        lo_d, hi_d = 0.01, 5.0
        for _ in range(40):
            d = (lo_d + hi_d) / 2
            cam.location = target + direction * d
            x0, x1, y0, y1 = bounds()
            ok = x0 >= margin and x1 <= 1 - margin and y0 >= margin and y1 <= 1 - margin
            lo_d, hi_d = (lo_d, d) if ok else (d, hi_d)
        cam.location = target + direction * hi_d
        x0, x1, y0, y1 = bounds()
        cam.data.shift_x += ((x0 + x1) / 2 - 0.5)
        cam.data.shift_y += ((y0 + y1) / 2 - 0.5) * aspect
    return hi_d


def camera(name, ortho=False):
    d = bpy.data.cameras.new(name)
    d.clip_start = 1 * MM
    d.clip_end = 10
    if ortho:
        d.type = "ORTHO"
    o = bpy.data.objects.new(name, d)
    scene.collection.objects.link(o)
    scene.camera = o
    return o


def visible(objs):
    return [o for o in objs if o.type == "MESH" and not o.hide_render and o.name != "ground"]


def setup_render(width, height):
    scene.render.engine = "CYCLES"
    use_gpu()
    scene.cycles.samples = A.samples
    scene.cycles.adaptive_threshold = 0.004
    scene.cycles.use_denoising = True
    scene.cycles.denoiser = "OPENIMAGEDENOISE"
    scene.cycles.denoising_use_gpu = True
    scene.cycles.max_bounces = 16
    scene.cycles.transmission_bounces = 12
    scene.render.film_transparent = True
    scene.render.resolution_x = width
    scene.render.resolution_y = height
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.image_settings.compression = 100
    scene.view_settings.view_transform = "AgX"
    try:
        scene.view_settings.look = "AgX - Medium High Contrast"
    except TypeError:
        pass


def clear(objs):
    for o in objs:
        bpy.data.objects.remove(o, do_unlink=True)


def render(name):
    path = os.path.join(A.out, f"render-{name}.png")
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    print("WROTE", path, flush=True)


world()
METAL_PARTS = metal_parts()
meshes = [o for o in scene.objects if o.type == "MESH"]
J2 = parts("J2")
views = [v.strip() for v in A.views.split(",") if v.strip()]

for view in views:
    temp = []
    if view == "hero":
        CASE.hide_render = False
        for o in J2:
            o.hide_render = True  # under the board, inside the case
        setup_render(A.width, round(A.width * 2 / 3))
        temp += lights()
        temp.append(ground(BOTTOM - 5.0 * MM))
        cam = camera("hero")
        cam.data.lens = 100
        cam.data.dof.use_dof = True
        cam.data.dof.aperture_fstop = 18
        target = Vector((0, -2 * MM, PADZ + 1.5 * MM))
        az, el = math.radians(-28), math.radians(42)
        direction = Vector((math.sin(az), -math.cos(az), 0)) * math.cos(el) + Vector((0, 0, math.sin(el)))
        cam.rotation_euler = (-direction).to_track_quat("-Z", "Y").to_euler()
        dist = fit_camera(cam, target, direction, [CASE], 0.07)
        cam.data.dof.focus_distance = dist
        temp.append(cam)
    elif view in ("top", "bottom"):
        CASE.hide_render = True
        for o in J2:
            o.hide_render = False
        setup_render(A.width, round(A.width * (BH * 1.08) / (BW * 1.08)))
        below = view == "bottom"
        temp += lights(below=below)
        if not below:
            temp.append(ground(min(world_bbox(J2)[0].z, BOTTOM) - 0.5 * MM))
        cam = camera(view, ortho=True)
        cam.data.ortho_scale = BW * 1.08
        cam.location = (0, 0, (-0.3 if below else 0.3))
        cam.rotation_euler = (math.pi, 0, 0) if below else (0, 0, 0)
        temp.append(cam)
    else:
        sys.exit(f"unknown view {view}")
    render(view)
    if A.save_blend and view == views[-1]:
        bpy.ops.wm.save_as_mainfile(filepath=A.save_blend)
    clear(temp)
