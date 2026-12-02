"""
Gaugemancy control panel enclosure, v3: the HW-787AB, the carrier board (pcb/) and the
ATtiny1616 + LSM6DS3TR-C plugged into it, no wires. Parametric build for Blender (4.x / 5.x).

Run headless from hardware/enclosure:
    Blender -b --factory-startup --python blender/build_enclosure.py
It builds everything, checks every part for collisions, saves blend/i2c_enclosure_v3.blend
and prints @@RESULT@@{json}. Then blender/export_parts.py and blender/render_views.py.

Units mm. Board coordinates: front view of the HW-787AB, origin top-left, x right, y DOWN;
Blender (x, -y). z = 0 is the HW-787AB PCB front face, +z toward the viewer.

The stack, front to back (no sockets: every board is soldered on 2.54 mm male headers):
  front plate 2.5 (perspex window, flexure buttons, knob hole)
  5.0 clearance (screen 3.3, encoder body 4.5)
  HW-787AB 1.2
  3 mm: 4 x M3 x 3 mm nylon spacers; J1's header plastic (2.5) on the carrier front, its short
        end soldered in the carrier, its long end through the HW-787AB (4.3 mm out of its front)
  carrier 1.6
  2.5 mm: the module headers' plastic, on the carrier back
  ATtiny1616 and LSM6DS3TR-C (parts facing out), soldered on the headers' long ends (the LSM on
  J4 + J7, both its rows; its M2.5 holes are not used)
  the header pins' ends (untrimmed), clearance, base floor 3.0

Fixing:
  4 x M3x16 countersunk from the front: plate -> HW-787AB -> spacer -> carrier -> M3 nut.
  So the shell carries the whole electronics stack. The base is a tray inside the shell
  walls, fixed to the aluminium by 2 countersunk screws, and the shell is fixed to the
  base by 2 x M3x6 screws through the long walls into heat-set inserts (Adafruit 4256)
  in the base rim. Undo those 2 and the shell lifts off with the boards: the UPDI header
  and the JST plug are then right there.

v3 changes from the professional's notes: walls 2.5 (was 2.0), floor 3.0 (was 2.0),
plate 2.5 (was 2.0); heat-set inserts instead of nut pockets (no thin nut flanges).
"""
import json
import math
import os

import bmesh
import bpy
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))   # hardware/enclosure

# --------------------------------------------------------------------------- parameters (mm)
P = dict(
    # HW-787AB (measured 2026-11-25)
    pcb_w=65.0, pcb_h=35.0, pcb_t=1.2,
    holes=[(2.8, 2.85), (62.2, 2.85), (2.8, 32.15), (62.2, 32.15)], hole_d=3.3,
    glass=(9.0, 35.4, 11.0, 30.0), glass_top=3.3,
    sw=[(53.5, 6.2), (53.5, 29.3)], sw_body=(6.0, 3.0), plunger_top=2.5,
    enc=(53.45, 17.6), enc_body=12.0, enc_body_top=4.5, enc_shaft_d=6.9, enc_shaft_top=20.6,
    header=(10.9, 1.8), header_n=9, hdr_plastic=2.5, hdr_pin=6.0,     # header position: ESTIMATED
    # stack
    spacer_len=3.0, spacer_d=5.0, carrier_t=1.6,            # nylon M3 spacers (Harwin R30-6700394)
    nut_af=5.5, nut_t=2.4, screw_len=16.0,                  # M3 nut; M3x16 countersunk (overall length)
    mod_hdr_plastic=2.5, mod_t=1.6, mod_parts_h=2.9,
    hdr_long=6.0,       # header pin above its plastic (KiCad model 6.0; Sullins PREC 5.84), untrimmed
    # case
    wall=2.5, clr=0.3, corner_r=3.0, front_t=2.5, front_gap=5.0, rear_clear=1.0, floor_t=3.0,
    window=(9.5, 34.9, 11.5, 25.0), window_chamfer=0.8,
    perspex=(8.7, 35.7, 10.6, 26.2), perspex_t=1.0, perspex_clr=0.15,
    knob_hole_d=7.8,
    boss_d=6.4, m3_clear=3.4, csk_d=6.4,
    # flexure buttons (unchanged from v2: they print flush and test well)
    btn_anchor_x=40.0, btn_pad_x1=57.0, btn_half=2.5, btn_slot=0.6, btn_arm_t=1.4, btn_gap=0.2,
    btn_peg_r0=1.6, btn_peg_r1=1.0, btn_recess=0.8, btn_bump_r=1.9,
    # base tray
    rim_t=2.0, rim_h=6.0, insert_d=4.0, insert_depth=4.5, boss_w=8.0, boss_depth=5.0, side_x=32.5,
    mounts=[(22.0, 17.5), (46.0, 17.5)],
    # JST-XH plug opening in the left wall (the socket's face is flush with the carrier's left edge)
    jst_cy=17.5, jst_open_w=14.0, jst_open_h=8.0,
)

# --------------------------------------------------------------------------- derived
Z_HW_BACK = -P["pcb_t"]
Z_CAR_FRONT = Z_HW_BACK - P["spacer_len"]
Z_CAR_BACK = Z_CAR_FRONT - P["carrier_t"]
Z_MOD_IN = Z_CAR_BACK - P["mod_hdr_plastic"]      # module face toward the carrier
Z_MOD_OUT = Z_MOD_IN - P["mod_t"]
Z_PIN_END = Z_MOD_IN - P["hdr_long"]               # the header pins' ends, through the modules
Z_DEEPEST = min(Z_MOD_OUT - P["mod_parts_h"], Z_PIN_END)
Z_NUT = Z_CAR_BACK - P["nut_t"]                    # the corner nuts' outer face
Z_FLOOR_TOP = round(Z_DEEPEST - P["rear_clear"], 2)
Z_BOTTOM = Z_FLOOR_TOP - P["floor_t"]
Z_PLATE_IN = P["front_gap"]
Z_PLATE_OUT = Z_PLATE_IN + P["front_t"]
Z_SCREW_END = Z_PLATE_OUT - P["screw_len"]         # countersunk: length includes the head
Z_SIDE = Z_FLOOR_TOP + P["rim_h"] / 2                            # side screw axis
CAV = (-P["clr"], P["pcb_w"] + P["clr"], -P["clr"], P["pcb_h"] + P["clr"])
OUT = (CAV[0] - P["wall"], CAV[1] + P["wall"], CAV[2] - P["wall"], CAV[3] + P["wall"])
BC = 0.2
E = 0.05

# Carrier layout (same numbers as hardware/pcb/tools/design.py)
W = P["pcb_w"]
TINY_AT_BACK, TINY_SIZE = (8.0, 2.26), (12.70, 30.48)
LSM_AT_BACK, LSM_SIZE = (23.0, 8.6), (25.40, 17.78)
LSM_HOLES = [(2.54, 15.24), (22.86, 15.24)]


def module_rect(at_back, size):
    return W - at_back[0] - size[0], at_back[1], W - at_back[0], at_back[1] + size[1]


def module_xy(at_back, size, ex, ey):
    """Eagle coords (top view of the module, y up) -> board coords (front view)."""
    x0, y0, x1, y1 = module_rect(at_back, size)
    return x1 - ex, y0 + (size[1] - ey)


# --------------------------------------------------------------------------- helpers
def coll(name, color=None):
    c = bpy.data.collections.get(name)
    if c is None:
        c = bpy.data.collections.new(name)
        bpy.context.scene.collection.children.link(c)
    for o in list(c.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    if color:
        c.color_tag = color
    return c


def obj_from_bm(name, bm, c):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    c.objects.link(o)
    return o


def _bm_box(x0, x1, y0, y1, z0, z1):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co.x = x1 if v.co.x > 0 else x0
        v.co.y = -y0 if v.co.y > 0 else -y1
        v.co.z = z1 if v.co.z > 0 else z0
    return bm


def box(name, c, x0, x1, y0, y1, z0, z1, r=0.0, top_chamfer=0.0, seg=8):
    bm = _bm_box(min(x0, x1), max(x0, x1), min(y0, y1), max(y0, y1), min(z0, z1), max(z0, z1))
    if r > 0:
        edges = [e for e in bm.edges if abs(e.verts[0].co.z - e.verts[1].co.z) > 1e-6]
        bmesh.ops.bevel(bm, geom=edges, offset=r, offset_type='OFFSET', segments=seg, profile=0.5,
                        affect='EDGES', clamp_overlap=True)
    if top_chamfer > 0:
        top = max(v.co.z for v in bm.verts)
        edges = [e for e in bm.edges if all(abs(v.co.z - top) < 1e-6 for v in e.verts)]
        bmesh.ops.bevel(bm, geom=edges, offset=top_chamfer, offset_type='OFFSET', segments=1,
                        affect='EDGES', clamp_overlap=True)
    return obj_from_bm(name, bm, c)


def frustum(name, c, x0, x1, y0, y1, z0, z1, grow_top):
    bm = _bm_box(x0, x1, y0, y1, z0, z1)
    for v in bm.verts:
        if v.co.z > (z0 + z1) / 2:
            v.co.x += grow_top if v.co.x > (x0 + x1) / 2 else -grow_top
            v.co.y += grow_top if v.co.y > -(y0 + y1) / 2 else -grow_top
    return obj_from_bm(name, bm, c)


def cyl(name, c, cx, cy, z0, z1, r, r_top=None, seg=48):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=seg,
                          radius1=r, radius2=r if r_top is None else r_top, depth=abs(z1 - z0))
    for v in bm.verts:
        v.co.x += cx
        v.co.y += -cy
        v.co.z += (z0 + z1) / 2
    return obj_from_bm(name, bm, c)


def cyl_y(name, c, cx, cz, y0, y1, r, seg=40):
    """Cylinder along the board y axis (side screw holes)."""
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=seg, radius1=r, radius2=r,
                          depth=abs(y1 - y0))
    for v in bm.verts:
        x, y, z = v.co.x, v.co.y, v.co.z
        v.co.x, v.co.y, v.co.z = x + cx, -((y0 + y1) / 2 + z), y + cz
    return obj_from_bm(name, bm, c)


def hexprism(name, c, cx, cy, z0, z1, af):
    return cyl(name, c, cx, cy, z0, z1, af / math.sqrt(3), seg=6)


def boolean(target, cutters, op):
    for i, cu in enumerate(cutters):
        m = target.modifiers.new(f"b{i}", 'BOOLEAN')
        m.operation = op
        m.object = cu
        m.solver = 'MANIFOLD' if bpy.app.version >= (4, 5, 0) else 'EXACT'
        cu.hide_set(True)
    dg = bpy.context.evaluated_depsgraph_get()
    dg.update()
    new = bpy.data.meshes.new_from_object(target.evaluated_get(dg))
    old = target.data
    target.modifiers.clear()
    target.data = new
    bpy.data.meshes.remove(old)
    for cu in cutters:
        bpy.data.objects.remove(cu, do_unlink=True)


def material(name, rgba):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.diffuse_color = rgba
    return m


# --------------------------------------------------------------------------- scene
sc = bpy.context.scene
sc.unit_settings.system = 'METRIC'
sc.unit_settings.scale_length = 0.001
sc.unit_settings.length_unit = 'MILLIMETERS'
for nm in ("Cube", "Light", "Camera"):
    if (o := bpy.data.objects.get(nm)) is not None:
        bpy.data.objects.remove(o, do_unlink=True)

PRINT = coll("PRINT", 'COLOR_04')
CUT = coll("CUT", 'COLOR_05')
REF = coll("REF", 'COLOR_01')
TMP = coll("_tmp")

# =========================================================================== SHELL
shell = box("Shell", PRINT, OUT[0], OUT[1], OUT[2], OUT[3], Z_BOTTOM, Z_PLATE_OUT, r=P["corner_r"], top_chamfer=0.8)
adds = []
for i, (hx, hy) in enumerate(P["holes"]):        # bosses: plate -> HW-787AB front, round the M3 screws
    adds.append(cyl(f"boss{i}", TMP, hx, hy, 0.0, Z_PLATE_IN + E, P["boss_d"] / 2))
for i, (sx, sy) in enumerate(P["sw"]):            # button pegs
    adds.append(cyl(f"peg{i}", TMP, sx, sy, P["plunger_top"] + P["btn_gap"], Z_PLATE_IN + E,
                    P["btn_peg_r1"], r_top=P["btn_peg_r0"], seg=32))
boolean(shell, [box("cavity", TMP, CAV[0], CAV[1], CAV[2], CAV[3], Z_BOTTOM - 1, Z_PLATE_IN, r=0.3, seg=4)], "DIFFERENCE")
boolean(shell, adds, 'UNION')

wx0, wx1, wy0, wy1 = P["window"]
px0, px1, py0, py1 = P["perspex"]
pc = P["perspex_clr"]
cuts = [
    box("window", TMP, wx0, wx1, wy0, wy1, Z_PLATE_IN - 1, Z_PLATE_OUT + 1),
    frustum("win_chamfer", TMP, wx0, wx1, wy0, wy1, Z_PLATE_OUT - P["window_chamfer"], Z_PLATE_OUT + E,
            P["window_chamfer"] + E),
    box("perspex_pocket", TMP, px0 - pc, px1 + pc, py0 - pc, py1 + pc, Z_PLATE_IN - 1, Z_PLATE_IN + P["perspex_t"] + 0.1),
    cyl("knob_hole", TMP, P["enc"][0], P["enc"][1], Z_PLATE_IN - 1, Z_PLATE_OUT + 1, P["knob_hole_d"] / 2),
]
for i, (hx, hy) in enumerate(P["holes"]):
    cuts.append(cyl(f"m3_{i}", TMP, hx, hy, -1, Z_PLATE_OUT + 1, P["m3_clear"] / 2))
    csk_depth = (P["csk_d"] - P["m3_clear"]) / 2
    cuts.append(cyl(f"csk_{i}", TMP, hx, hy, Z_PLATE_OUT - csk_depth, Z_PLATE_OUT + E, P["m3_clear"] / 2,
                    r_top=P["csk_d"] / 2 + E))
s, h = P["btn_slot"], P["btn_half"]
for i, (sx, sy) in enumerate(P["sw"]):
    ax0, ax1 = P["btn_anchor_x"], P["btn_pad_x1"]
    cuts += [
        box(f"slotT{i}", TMP, ax0, ax1 + s, sy - h - s, sy - h, Z_PLATE_IN - 1, Z_PLATE_OUT + 1),
        box(f"slotB{i}", TMP, ax0, ax1 + s, sy + h, sy + h + s, Z_PLATE_IN - 1, Z_PLATE_OUT + 1),
        box(f"slotE{i}", TMP, ax1, ax1 + s, sy - h - s, sy + h + s, Z_PLATE_IN - 1, Z_PLATE_OUT + 1),
        box(f"thin{i}", TMP, ax0 + 1.0, sx - 3.5, sy - h - E, sy + h + E, Z_PLATE_IN - 1, Z_PLATE_OUT - P["btn_arm_t"]),
        cyl(f"reliefT{i}", TMP, ax0, sy - h - s / 2, Z_PLATE_IN - 1, Z_PLATE_OUT + 1, s / 2 + 0.25, seg=24),
        cyl(f"reliefB{i}", TMP, ax0, sy + h + s / 2, Z_PLATE_IN - 1, Z_PLATE_OUT + 1, s / 2 + 0.25, seg=24),
        box(f"padrec{i}", TMP, sx - 3.3, ax1 - 0.4, sy - h + 0.4, sy + h - 0.4, Z_PLATE_OUT - P["btn_recess"],
            Z_PLATE_OUT + 1, r=0.8),
    ]
# reliefs in the walls round the corner nuts and spacers (nut corners reach 3.18 mm from the hole centre)
for i, (hx, hy) in enumerate(P["holes"]):
    cuts.append(cyl(f"so_relief{i}", TMP, hx, hy, Z_NUT - 0.6, Z_HW_BACK + 0.6, P["nut_af"] / math.sqrt(3) + 0.4))
# JST-XH plug opening, left wall, centred on the socket (below the carrier's back face)
cuts.append(box("jst_open", TMP, OUT[0] - 1, CAV[0] + 1, P["jst_cy"] - P["jst_open_w"] / 2, P["jst_cy"] + P["jst_open_w"] / 2,
                Z_CAR_BACK - P["jst_open_h"], Z_CAR_BACK + 0.4))
# side screws into the base rim (long walls), with a shallow counterbore for the pan head
for side, (y_out, y_in) in {"top": (OUT[2] - 1, CAV[2] + 1), "bottom": (OUT[3] + 1, CAV[3] - 1)}.items():
    cuts.append(cyl_y(f"side_{side}", TMP, P["side_x"], Z_SIDE, y_out, y_in, P["m3_clear"] / 2))
    cb_y = (OUT[2] - 1, OUT[2] + 1.0) if side == "top" else (OUT[3] - 1.0, OUT[3] + 1)
    cuts.append(cyl_y(f"side_cb_{side}", TMP, P["side_x"], Z_SIDE, cb_y[0], cb_y[1], 3.1))
boolean(shell, cuts, 'DIFFERENCE')
boolean(shell, [cyl(f"bump{i}", TMP, sx, sy, Z_PLATE_OUT - P["btn_recess"] - E, Z_PLATE_OUT, P["btn_bump_r"],
                    r_top=P["btn_bump_r"] * 0.55, seg=40) for i, (sx, sy) in enumerate(P["sw"])], 'UNION')

# =========================================================================== BASE (tray inside the walls)
bx0, bx1, by0, by1 = CAV[0] + BC, CAV[1] - BC, CAV[2] + BC, CAV[3] - BC
base = box("Base", PRINT, bx0, bx1, by0, by1, Z_BOTTOM, Z_FLOOR_TOP + P["rim_h"], r=1.0 - BC)
rt = P["rim_t"]
inner = box("rim_inner", TMP, bx0 + rt, bx1 - rt, by0 + rt, by1 - rt, Z_FLOOR_TOP, Z_FLOOR_TOP + P["rim_h"] + 1, r=0.5)
boolean(base, [inner], 'DIFFERENCE')
adds = []
for side, (yw, d) in {"top": (by0, +1), "bottom": (by1, -1)}.items():   # insert bosses on the long sides
    adds.append(box(f"iboss_{side}", TMP, P["side_x"] - P["boss_w"] / 2, P["side_x"] + P["boss_w"] / 2,
                    yw, yw + d * P["boss_depth"], Z_FLOOR_TOP - E, Z_FLOOR_TOP + P["rim_h"]))
boolean(base, adds, 'UNION')
cuts = []
for side, (yw, d) in {"top": (by0, +1), "bottom": (by1, -1)}.items():
    cuts.append(cyl_y(f"insert_{side}", TMP, P["side_x"], Z_SIDE, yw - 1 * d, yw + d * P["insert_depth"], P["insert_d"] / 2))
for i, (mx, my) in enumerate(P["mounts"]):                           # to the aluminium, countersunk
    cuts.append(cyl(f"mh{i}", TMP, mx, my, Z_BOTTOM - 1, Z_FLOOR_TOP + 1, P["m3_clear"] / 2))
    cuts.append(cyl(f"mcsk{i}", TMP, mx, my, Z_FLOOR_TOP - 1.55, Z_FLOOR_TOP + E, P["m3_clear"] / 2, r_top=P["csk_d"] / 2 + E))
# the left rim is notched where the JST-XH socket and the Pi plug come through the wall
cuts.append(box("jst_notch", TMP, bx0 - 1, bx0 + rt + 1, P["jst_cy"] - P["jst_open_w"] / 2, P["jst_cy"] + P["jst_open_w"] / 2,
                Z_FLOOR_TOP, Z_FLOOR_TOP + P["rim_h"] + 1))
boolean(base, cuts, 'DIFFERENCE')

# =========================================================================== PERSPEX
perspex = box("Perspex_1mm", CUT, px0, px1, py0, py1, Z_PLATE_IN, Z_PLATE_IN + P["perspex_t"], r=1.0)

# =========================================================================== REFERENCE parts
pcb = box("ref_HW787_PCB", REF, 0, P["pcb_w"], 0, P["pcb_h"], Z_HW_BACK, 0, r=1.5)
boolean(pcb, [cyl(f"rh{i}", TMP, hx, hy, -5, 5, P["hole_d"] / 2) for i, (hx, hy) in enumerate(P["holes"])], 'DIFFERENCE')
g = P["glass"]
box("ref_OLED_glass", REF, g[0], g[1], g[2], g[3], 0, P["glass_top"])
ex_, ey_ = P["enc"]
eb = P["enc_body"] / 2
box("ref_encoder_body", REF, ex_ - eb, ex_ + eb, ey_ - eb, ey_ + eb, 0, P["enc_body_top"])
cyl("ref_encoder_shaft", REF, ex_, ey_, P["enc_body_top"], P["enc_shaft_top"], P["enc_shaft_d"] / 2)
for i, (sx, sy) in enumerate(P["sw"]):
    bw, bh = P["sw_body"]
    box(f"ref_switch{i}", REF, sx - bw / 2, sx + bw / 2, sy - bh / 2, sy + bh / 2, 0, P["plunger_top"] - 0.8)
    cyl(f"ref_plunger{i}", REF, sx, sy, 0, P["plunger_top"], 0.8, seg=16)
# J1's header (HW-787AB to carrier) and the module headers come with the carrier from KiCad
for i, (hx, hy) in enumerate(P["holes"]):
    cyl(f"ref_spacer_M3_{i}", REF, hx, hy, Z_CAR_FRONT, Z_HW_BACK, P["spacer_d"] / 2, seg=32)
    hexprism(f"ref_nut_M3_{i}", REF, hx, hy, Z_NUT, Z_CAR_BACK, P["nut_af"])
    cyl(f"ref_screw_end_{i}", REF, hx, hy, Z_SCREW_END, Z_NUT, 1.5, seg=24)
# carrier board + its headers, from KiCad (pcb/ -> enclosure/ref/hw787_carrier.glb)
glb = os.path.join(HERE, "ref", "hw787_carrier.glb")
carrier_parts = []
if os.path.exists(glb):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=glb)
    for o in set(bpy.data.objects) - before:
        for c in list(o.users_collection):
            c.objects.unlink(o)
        REF.objects.link(o)
        if o.type == 'MESH':
            carrier_parts.append(o)
    # Units differ between KiCad versions: scale so the board body (the widest mesh) is 65 mm,
    # then put its top-left corner at (0, 0) and its front face on the carrier front.
    roots = [o for o in set(bpy.data.objects) - before if o.parent is None]

    def world_bb(objs):
        vs = [o.matrix_world @ v.co for o in objs for v in o.data.vertices]
        return [min(v[i] for v in vs) for i in range(3)], [max(v[i] for v in vs) for i in range(3)]

    bpy.context.view_layer.update()
    board_mesh = max(carrier_parts, key=lambda o: world_bb([o])[1][0] - world_bb([o])[0][0])
    lo, hi = world_bb([board_mesh])
    f = P["pcb_w"] / (hi[0] - lo[0])
    for o in roots:
        o.scale = (o.scale[0] * f, o.scale[1] * f, o.scale[2] * f)
        o.location = (o.location[0] * f, o.location[1] * f, o.location[2] * f)
    bpy.context.view_layer.update()
    lo, hi = world_bb([board_mesh])
    for o in roots:
        o.location = (o.location[0] - lo[0], o.location[1] - hi[1], o.location[2] + Z_CAR_FRONT - hi[2])
    bpy.context.view_layer.update()
    board_mesh.name = "board"
    for o in carrier_parts:
        o.name = "ref_carrier_" + o.name
# modules: ATtiny1616 and LSM6DS3TR-C (parts face out), STEMMA QT sockets; their headers
# (plastic on the carrier, pins through the modules) are in the KiCad model
for nm, at, size in (("ATtiny1616", TINY_AT_BACK, TINY_SIZE), ("LSM6DS3TRC", LSM_AT_BACK, LSM_SIZE)):
    x0, y0, x1, y1 = module_rect(at, size)
    box(f"ref_{nm}", REF, x0, x1, y0, y1, Z_MOD_OUT, Z_MOD_IN)
for k, ey in enumerate((3.302, 27.178)):          # QT sockets at both short ends
    qx, qy = module_xy(TINY_AT_BACK, TINY_SIZE, 6.35, ey)
    box(f"ref_tiny_QT{k}", REF, qx - 3.0, qx + 3.0, qy - 2.15, qy + 2.15, Z_MOD_OUT - P["mod_parts_h"], Z_MOD_OUT)
for k, ex in enumerate((2.54, 22.86)):
    qx, qy = module_xy(LSM_AT_BACK, LSM_SIZE, ex, 8.89)
    box(f"ref_LSM_QT{k}", REF, qx - 2.15, qx + 2.15, qy - 3.0, qy + 3.0, Z_MOD_OUT - P["mod_parts_h"], Z_MOD_OUT)
for side in ("top", "bottom"):     # M3x6 pan heads sitting in the wall counterbores
    yy = OUT[2] if side == "top" else OUT[3]
    d = 1 if side == "top" else -1
    cyl_y(f"ref_screw_side_{side}", REF, P["side_x"], Z_SIDE, yy - d * 0.8, yy + d * 1.0, 2.75)

# =========================================================================== checks
bpy.data.collections.remove(TMP)
dg = bpy.context.evaluated_depsgraph_get()


def bvh_of(o):
    me = bpy.data.meshes.new_from_object(o.evaluated_get(dg))
    me.transform(o.matrix_world)
    bm = bmesh.new()
    bm.from_mesh(me)
    t = BVHTree.FromBMesh(bm)
    verts = [v.co.copy() for v in bm.verts]
    bm.free()
    bpy.data.meshes.remove(me)
    return t, verts


printed = {o.name: bvh_of(o) for o in PRINT.objects}
collisions, gaps = [], {}
for o in REF.objects:
    if o.type != 'MESH' or o.name.startswith("ref_screw_side"):
        continue
    t, verts = bvh_of(o)
    for pn, (pt, _) in printed.items():
        if t.overlap(pt):
            collisions.append(f"{o.name} x {pn}")
        best = min(((pt.find_nearest(v)[0] - v).length for v in verts[::max(1, len(verts) // 400)]
                    if pt.find_nearest(v)[0] is not None), default=99)
        gaps[f"{o.name} - {pn}"] = round(best, 2)

# =========================================================================== finish
cols = {"Shell": (0.15, 0.15, 0.17, 1), "Base": (0.35, 0.36, 0.40, 1), "Perspex_1mm": (0.6, 0.8, 1.0, 0.35)}
for o in list(PRINT.objects) + list(CUT.objects) + [x for x in REF.objects if x.type == 'MESH' and not x.name.startswith("ref_carrier_")]:
    col = cols.get(o.name, (0.1, 0.45, 0.2, 1))
    n = o.name
    if "OLED" in n:
        col = (0.02, 0.02, 0.02, 1)
    if any(k in n for k in ("encoder", "plunger", "switch", "screw")):
        col = (0.75, 0.75, 0.78, 1)
    if "spacer" in n:     # nylon
        col = (0.92, 0.92, 0.88, 1)
    if "nut" in n:
        col = (0.75, 0.75, 0.78, 1)
    if n in ("ref_ATtiny1616", "ref_LSM6DS3TRC"):
        col = (0.1, 0.25, 0.6, 1)
    if "hdr" in n or "header" in n or "QT" in n:
        col = (0.12, 0.12, 0.12, 1) if "hdr" in n or "header" in n else (0.95, 0.95, 0.9, 1)
    if "tails" in n:
        col = (0.85, 0.75, 0.3, 1)
    o.color = col
    o.data.materials.clear()
    o.data.materials.append(material("m_" + n, col))


def size(o):
    vs = [o.matrix_world @ v.co for v in o.data.vertices]
    return [round(max(v[i] for v in vs) - min(v[i] for v in vs), 2) for i in range(3)]


os.makedirs(os.path.join(HERE, "blend"), exist_ok=True)
blend = os.path.join(HERE, "blend", "i2c_enclosure_v3.blend")
bpy.ops.wm.save_as_mainfile(filepath=blend)
result = {
    "outside_mm": [round(OUT[1] - OUT[0], 2), round(OUT[3] - OUT[2], 2), round(Z_PLATE_OUT - Z_BOTTOM, 2)],
    "shell": size(shell), "base": size(base),
    "z": {"plate_out": Z_PLATE_OUT, "hw_back": Z_HW_BACK, "carrier_front": Z_CAR_FRONT, "carrier_back": Z_CAR_BACK,
          "module_in": Z_MOD_IN, "module_out": Z_MOD_OUT, "pin_end": Z_PIN_END, "deepest": Z_DEEPEST,
          "floor_top": Z_FLOOR_TOP, "bottom": Z_BOTTOM, "nut": Z_NUT, "screw_end": Z_SCREW_END},
    "screw_past_nut": round(Z_NUT - Z_SCREW_END, 2),
    "carrier_glb_lowest_z": round(min((o.matrix_world @ v.co).z for o in carrier_parts for v in o.data.vertices), 2) if carrier_parts else None,
    "carrier_glb_highest_z": round(max((o.matrix_world @ v.co).z for o in carrier_parts for v in o.data.vertices), 2) if carrier_parts else None,
    "carrier_glb_parts": len(carrier_parts),
    "collisions": collisions,
    "closest": sorted(gaps.items(), key=lambda kv: kv[1])[:12],
    "blend": blend,
}
print("@@RESULT@@" + json.dumps(result))
