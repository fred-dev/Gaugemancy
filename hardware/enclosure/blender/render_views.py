"""Check renders of the v3 enclosure (Workbench) into renders/:

    Blender -b blend/i2c_enclosure_v3.blend --python blender/render_views.py
"""
import json
import os

import bmesh
import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(HERE, "renders")
os.makedirs(OUT_DIR, exist_ok=True)
sc = bpy.context.scene
sc.render.engine = 'BLENDER_WORKBENCH'
sc.display.shading.light = 'STUDIO'
sc.display.shading.color_type = 'OBJECT'
sc.display.shading.show_cavity = True
sc.display.shading.show_object_outline = True
sc.render.resolution_x, sc.render.resolution_y = 1400, 1000
if sc.world is None:
    sc.world = bpy.data.worlds.new("World")
sc.world.color = (0.92, 0.92, 0.94)

cam = bpy.data.objects.get("CheckCam") or bpy.data.objects.new("CheckCam", bpy.data.cameras.new("CheckCam"))
if cam.name not in sc.collection.objects:
    sc.collection.objects.link(cam)
cam.data.clip_start, cam.data.clip_end = 1, 2000
sc.camera = cam
CENTER = Vector((32.5, -17.5, -13.0))
# the carrier from KiCad keeps its own materials: colour it by object in Workbench
for o in bpy.data.objects:
    if o.name.startswith("ref_carrier_") and o.type == 'MESH':
        o.color = (0.12, 0.35, 0.18, 1) if "Node" in o.name or "=>" in o.name else (0.15, 0.15, 0.15, 1)


def look(loc, target=CENTER, ortho=None, lens=50):
    cam.location = Vector(loc)
    d = (Vector(target) - cam.location).normalized()
    cam.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
    if ortho:
        cam.data.type, cam.data.ortho_scale = 'ORTHO', ortho
    else:
        cam.data.type, cam.data.lens = 'PERSP', lens


def show(prefixes, hide=()):
    for o in bpy.data.objects:
        if o.type in ('MESH', 'CURVE'):
            vis = any(o.name.startswith(n) for n in prefixes) and not any(o.name.startswith(n) for n in hide)
            o.hide_render = not vis
            o.hide_set(not vis)


def render(name, views):
    sc.render.filepath = os.path.join(OUT_DIR, name + ".png")
    bpy.ops.render.render(write_still=True)
    views.append(name)


def section(x_cut):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    me = bpy.data.meshes.new("SecCut")
    bm.to_mesh(me)
    bm.free()
    cutter = bpy.data.objects.new("SecCut", me)
    sc.collection.objects.link(cutter)
    cutter.scale = (200, 200, 200)
    cutter.location = (x_cut + 100, 0, 0)
    cutter.hide_render = True
    cutter.display_type = 'WIRE'
    for o in bpy.data.objects:
        if o.type == 'MESH' and o is not cutter and not o.hide_get():
            m = o.modifiers.new("sec", 'BOOLEAN')
            m.operation, m.object, m.solver = 'DIFFERENCE', cutter, 'EXACT'
    return cutter


def unsection(cutter):
    for o in bpy.data.objects:
        if o.type == 'MESH' and "sec" in o.modifiers:
            o.modifiers.remove(o.modifiers["sec"])
    bpy.data.objects.remove(cutter, do_unlink=True)


views = []
ALL = ["Shell", "Base", "Perspex", "ref_"]
show(["Shell", "Perspex", "ref_encoder_shaft"]); look((32.5, -17.5, 200), ortho=82); render("01_front", views)
show(["Shell", "Perspex", "ref_encoder_shaft"]); look((150, -130, 130), lens=55); render("02_front_3q", views)
show(["Shell", "ref_carrier_"]); look((-150, -40, -40), target=(0, -17.5, -18), lens=60); render("03_left_side_jst", views)
show(["ref_"], hide=["ref_OLED", "ref_encoder_shaft"]); look((-110, 110, -120), target=(32.5, -17.5, -15), lens=55)
render("04_stack_from_back", views)
show(["Base"]); look((120, -140, 90), target=(32.5, -17.5, -30), lens=60); render("05_base_3q", views)
show(ALL); look((260, -17.5, -13), target=(32.5, -17.5, -13), ortho=60)
c = section(46.0); render("06_section_x46_ATtiny", views); unsection(c)
show(ALL); look((260, -17.5, -13), target=(32.5, -17.5, -13), ortho=60)
c = section(30.0); render("07_section_x30_LSM", views); unsection(c)
# exploded: shell up, boards a little, base down
show(ALL)
moves = {"Shell": 45, "Perspex_1mm": 38, "Base": -25}
for o in bpy.data.objects:
    if o.type in ('MESH', 'EMPTY') and o.parent is None:
        o["z0"] = o.location.z
        o.location.z += moves.get(o.name, 0)
look((190, -190, 140), target=(32.5, -17.5, -5), lens=50); render("08_exploded", views)
for o in bpy.data.objects:
    if "z0" in o:
        o.location.z = o["z0"]
        del o["z0"]
show(ALL)
print("@@RESULT@@" + json.dumps({"rendered": views, "dir": OUT_DIR}))
