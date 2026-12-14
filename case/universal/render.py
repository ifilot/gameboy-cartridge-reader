"""Render the complete reader using the KiCad board studio and print meshes."""
import math
from pathlib import Path
import runpy
import sys

import bpy
from mathutils import Vector

here = Path(__file__).resolve().parent
root = here.parents[1]
studio = runpy.run_path(str(root / "pcb/universal/models/render.py"))
scene, cam, floor = (studio[k] for k in ("scene", "cam", "floor"))
z0 = studio["base_top"]
studio["slot"].location = (11, -33.975 + studio["slot_top"], z0 + 39.81 + 46)
floor.hide_render = True
scene.world.use_nodes = True
background = scene.world.node_tree.nodes.get("Background")
world = scene.world.node_tree
rays = world.nodes.new("ShaderNodeLightPath")
mix = world.nodes.new("ShaderNodeMixRGB")
mix.inputs[1].default_value = (0.25, 0.28, 0.34, 1)
mix.inputs[2].default_value = (1.5, 1.6, 1.7, 1)
world.links.new(rays.outputs["Is Camera Ray"], mix.inputs[0])
world.links.new(mix.outputs[0], background.inputs["Color"])


def material(name, color, metallic=0):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    node = mat.node_tree.nodes.get("Principled BSDF")
    rgb = [(a/255)**2.2 for a in bytes.fromhex(color)]
    node.inputs["Base Color"].default_value = (*rgb, 1)
    node.inputs["Metallic"].default_value = metallic
    node.inputs["Roughness"].default_value = 0.38
    return mat


def finish(obj, mat, radius):
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    if radius:
        bevel = obj.modifiers.new("Edge", "BEVEL")
        bevel.width = radius
        bevel.segments = 3


def printed(name, position, angle, mat):
    path = root / "build/print" / (name + ".stl")
    bpy.ops.wm.stl_import(filepath=str(path))
    obj = bpy.context.object
    obj.location = Vector(position) + Vector((0, 0, z0))
    obj.rotation_euler.x = math.radians(angle)
    finish(obj, mat, 0.12)


def post(x, y, z, diameter, length, mat, horizontal=False, edge=0):
    bpy.ops.mesh.primitive_cylinder_add(vertices=32, radius=diameter/2, depth=length,
                                       location=(x, y, z0+z))
    obj = bpy.context.object
    if horizontal:
        obj.rotation_euler.x = -math.pi/2
    finish(obj, mat, edge)


navy = material("Ink", "192747")
teal = material("Teal", "00B69E")
coral = material("Coral", "FF554B")
steel = material("Steel", "9DA8B7", 0.8)
guide = material("Alignment", "547A88")
for name, mat in [("lid", material("Ivory", "F8EEDC")), ("ink", navy),
                  ("teal", teal), ("coral", coral), ("gold", material("Gold", "FFB320"))]:
    printed(name, (51, -36, 224.6), 180, mat)
printed("tray", (51, -36, -62), 0, navy)
printed("button", (29, -65, 116), 0, teal)
printed("button", (73, -65, 116), 0, coral)
post(25, -7, 120.3, 3, 40.6, material("Light pipe", "9EE1CE"), edge=0.15)


def alignment(x, y, start, end):
    for z in range(start, end, 4):
        post(x, y, z, 0.23, 2, guide)


# Simplified M3 heads and shanks. The two feet slide up behind the upright.
for x, name in [(17, "left"), (85, "right")]:
    printed(name, (x, -26.375, 22), 90, navy)
    alignment(x, -30, 42, 54)
    post(x, -51, 59.81, 3, 6, steel, True, 0.18)
    post(x, -55, 59.81, 5.6, 2, steel, True, 0.4)
    for y in range(-46, -34, 3):
        post(x, y, 59.81, 0.23, 1.5, guide, True)
for x in (4, 98):
    for y in (-4, -68):
        alignment(x, y, -53, -3)
        alignment(x, y, -100, -62)
        post(x, y, -109, 3, 12, steel, edge=0.15)
        post(x, y, -115.9, 5.8, 1.8, steel, edge=0.4)
for x in (29, 73):
    alignment(x, -65, 9, 115)
    alignment(x, -65, 158, 181)
for x in (26.87, 75.13):
    alignment(x, -37.785, 11, 48)

# Keep the lighting above the separated lid.
for light in [o for o in scene.objects if o.type == "LIGHT"]:
    light.location.z += 160
    light.data.energy *= 1.3
    studio["aim"](light, (51, -36, 80))
bpy.ops.object.light_add(type="AREA", location=(16, -220, 48))
fill = bpy.context.object
fill.data.energy = 320000
fill.data.size = 160
studio["aim"](fill, (51, -36, 10))
cam.location = (171, -376, 228)
studio["aim"](cam, (51, -36, 56))
cam.data.ortho_scale = 380
scene.render.resolution_x = 1400
scene.render.resolution_y = 3160
scene.cycles.samples = 24
preview = "--preview" in sys.argv
if preview:
    scene.render.resolution_percentage = 34
    scene.cycles.samples = 3
scene.render.filepath = str((root / "build/print" if preview else here) / "exploded.png")
bpy.ops.render.render(write_still=True)
