"""Run inside Blender with the two KiCad GLB exports in build/universal."""
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector

out = Path(__file__).resolve().parents[1]
src = out.parents[1] / "build" / "universal"
preview = "--preview" in sys.argv
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 4 if preview else 32
scene.cycles.use_denoising = True
scene.cycles.max_bounces = 5
scene.render.resolution_percentage = 48 if preview else 100
scene.render.image_settings.file_format = "PNG"
if bpy.app.version >= (4, 0, 0):
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
else:
    scene.view_settings.view_transform = "Filmic"
    scene.view_settings.look = "Medium High Contrast"
scene.world = bpy.data.worlds.new("Studio")
scene.world.color = (0.50, 0.53, 0.60)


def finish(mesh):
    # Keep KiCad's component colors. Give exposed metal and laminate different
    # surface finishes. The two solder masks are distinct meshes in the GLB.
    for mat in mesh.materials:
        if not mat or mat.get("finished"):
            continue
        mat["finished"] = True
        node = mat.node_tree.nodes.get("Principled BSDF")
        rgb = node.inputs["Base Color"].default_value[:3]
        rough, metal = 0.39, 0
        if "_soldermask" in mesh.name:
            rgb, rough = (0.016, 0.17, 0.134), 0.34
        elif "_copper" in mesh.name or "_via" in mesh.name:
            rgb, rough = (0.008, 0.055, 0.042), 0.33
        elif "_silkscreen" in mesh.name:
            rgb = (0.94, 0.96, 0.96)
        elif "_PCB" in mesh.name:
            rgb = (0.22, 0.23, 0.13)
        elif max(rgb) > 0.38:
            metal, rough = 0.77, 0.27
        node.inputs["Base Color"].default_value = (*rgb, 1)
        node.inputs["Alpha"].default_value = 0.88 if "_soldermask" in mesh.name else 1
        node.inputs["Roughness"].default_value = rough
        node.inputs["Metallic"].default_value = metal


def board(name):
    bpy.ops.object.select_all(action="DESELECT")
    bpy.ops.import_scene.gltf(filepath=str(src / (name + ".glb")))
    objects = list(bpy.context.selected_objects)
    meshes = [o for o in objects if o.type == "MESH"]
    for obj in meshes:
        finish(obj.data)
    if name == 'slot':
        assert any(o.data.name.startswith("Contact_springs") for o in meshes)
    root = bpy.data.objects.new(name, None)
    scene.collection.objects.link(root)
    for obj in objects:
        if not obj.parent:
            obj.parent = root
    root.scale = (1000,) * 3
    bpy.context.view_layer.update()
    top = max((o.matrix_world @ Vector(v)).z for o in meshes if '_PCB' in o.data.name for v in o.bound_box)
    return root, top, meshes


base, base_top, base_meshes = board('base')
slot, slot_top, slot_meshes = board('slot')
slot.rotation_euler.x = math.pi / 2
bpy.ops.mesh.primitive_plane_add(size=2000, location=(51, -36, -4))
floor = bpy.context.object
floor.data.materials.append(bpy.data.materials.new("Porcelain"))
floor.active_material.diffuse_color = (0.67, 0.71, 0.76, 1)


def aim(obj, point):
    obj.rotation_euler = (Vector(point) - obj.location).to_track_quat('-Z', 'Y').to_euler()


for loc, power, size, tint in [
    ((-48,-103,155), 296000, 115, (1,0.94,0.87)),
    ((122,44,124), 346000, 94, (0.85,0.93,1)),
    ((166,-126,62), 140000, 100, (0.95,0.97,1)),
]:
    bpy.ops.object.light_add(type="AREA", location=loc)
    light = bpy.context.object
    light.data.energy = power
    light.data.shape = 'DISK'
    light.data.size = size
    light.data.color = tint
    aim(light, (51,-36,10))

bpy.ops.object.camera_add()
cam = scene.camera = bpy.context.object
cam.data.type = 'ORTHO'
cam.data.clip_end = 2000


def render(name, separation, direction, width, height, detail=False):
    slot.location = (11, -33.975 + slot_top, base_top + 39.81 + separation)
    cam.location = Vector(direction) * 300
    aim(cam, (0,0,0))
    bpy.context.view_layer.update()
    rot = cam.rotation_euler.to_matrix()
    meshes = base_meshes + slot_meshes
    if detail:
        meshes = [o for o in slot_meshes if o.data.name in
                  ('Moulding','Clips','Solder_tails','Contact_springs')]
    points = [rot.transposed() @ (o.matrix_world @ Vector(v)) for o in meshes for v in o.bound_box]
    lo = Vector(min(p[i] for p in points) for i in range(3))
    hi = Vector(max(p[i] for p in points) for i in range(3))
    cam.location += rot @ ((lo + hi) / 2)
    extent = hi - lo
    cam.data.ortho_scale = max(extent.x, extent.y * width / height) * 1.12
    scene.render.resolution_x = width
    scene.render.resolution_y = height
    scene.render.filepath = str((src if preview else out) / (name + ".png"))
    bpy.ops.render.render(write_still=True)


# A plain orientation card marks the insertion plane. It is not a shell model.
def card_part(position, dimensions, color):
    bpy.ops.mesh.primitive_cube_add(size=1, location=position)
    obj = bpy.context.object
    obj.dimensions = dimensions
    obj.data.materials.append(bpy.data.materials.new('Card'))
    obj.active_material.diffuse_color = (*color, 1)
    slot_meshes.append(obj)


if __name__ == "__main__":
    render('exploded', 38, (0.52,-1,0.64), 1720, 1590)
    render('rear', 36, (-0.55,1,0.87), 1720, 1480)
    render('slot-detail', 0, (0.27,-1,0.76), 1640, 920, True)

    top = base_top + 39.81
    card_part((51, -36, top+13), (48,1,38), (0.65,0.70,0.75))
    card_part((51, -36.6, top+17), (42,0.2,23), (0.025,0.10,0.18))
    bpy.ops.object.text_add(location=(51,-36.74,top+17), rotation=(math.pi/2,0,0))
    letters = bpy.context.object
    letters.data.body = "LABEL"
    letters.data.size = 6
    letters.data.align_x = 'CENTER'
    letters.data.align_y = 'CENTER'
    render('orientation', 0, (0.42,-1,0.54), 1460, 1370)
