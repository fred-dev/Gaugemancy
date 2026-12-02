"""
HW-787AB + ATtiny1616 + LSM6DS3TR-C enclosure: parametric build for Blender (5.x).  v2

Run inside Blender (Text editor > Run) or via enclosure/tools/bl.py exec <this file>.
Units: 1 Blender unit = 1 mm (scene unit scale 0.001).
Coordinates: X right, Y up, Z toward the viewer.
  Board coords (x right, y DOWN from the HW-787AB top-left corner) map to Blender (x, -y).
  z = 0 is the HW-787AB PCB front face.

Collections created:
  PRINT  - Shell (front + walls), Base (rear tray)      -> exported as STL
  CUT    - Perspex window (laser cut, 1 mm)
  REF    - dummy boards / parts for checking the fit (not printed)
  WIRES  - soldered wires with heat-shrink, service loops, STEMMA QT cables (not printed)
Re-running the script rebuilds everything from the parameters below.

v2 changes:
- Rear bay sized for wires soldered to header pins + 10 mm heat-shrink, with service loops.
- LSM6DS3TR-C screwed down (2 x M2.5 x 6 into a raised pad).
- ATtiny1616 held by 2 locating pegs (through its 1.78 mm corner holes) + 2 snap hooks over its header plastic.
- JST-XH moved to the left wall (STEMMA QT pigtail to the ATtiny's left socket).
- Base fixed to the aluminium by 2 countersunk screws hidden under the ATtiny.
"""
import math

import bmesh
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree

# --------------------------------------------------------------------------- parameters (mm)
P = dict(
    # HW-787AB (measured)
    pcb_w=65.0, pcb_h=35.0, pcb_t=1.2,
    holes=[(2.8, 2.85), (62.2, 2.85), (2.8, 32.15), (62.2, 32.15)], hole_d=3.3,
    glass=(9.0, 35.4, 11.0, 30.0), glass_top=3.3,           # x0, x1, y0, y1 ; height above the PCB front
    sw=[(53.5, 6.2), (53.5, 29.3)], sw_body=(6.0, 3.0), plunger_top=2.5, plunger_travel=0.4,
    enc=(53.45, 17.6), enc_body=12.0, enc_body_top=4.5, enc_shaft_d=6.9, enc_shaft_top=20.6,
    header=(10.9, 1.8), header_n=9,                          # first pin (CON) x, y
    hdr_plastic=2.5, hdr_pin=6.0,                            # standard 2.54 header: plastic + exposed pin
    # wires
    wire_d=1.2, shrink_d=2.2, shrink_len=10.0, solder_overlap=4.0,
    # case
    wall=2.0, clr=0.3, corner_r=3.0, front_t=2.0, front_gap=5.0,   # plate inner face is front_gap above the PCB
    rear_bay=19.0, floor_t=2.0,
    window=(9.5, 34.9, 11.5, 25.0), window_chamfer=0.8,     # visible opening (board coords)
    perspex=(8.7, 35.7, 10.6, 26.2), perspex_t=1.0, perspex_clr=0.15,
    knob_hole_d=7.8,
    standoff_d=6.4, m3_clear=3.4, csk_d=6.4,                # M3 countersunk (DIN 7991 head 6.0)
    nut_af=5.8, nut_t=2.8, nut_top_z=-15.6, column_d=8.0,   # M3x25 countersunk from the front
    # flexure buttons
    btn_anchor_x=40.0, btn_pad_x1=57.0, btn_half=2.5, btn_slot=0.6, btn_arm_t=1.4, btn_gap=0.2,
    btn_peg_r0=1.6, btn_peg_r1=1.0,
    btn_recess=0.8, btn_bump_r=1.9,                          # pad top recessed; dome rises back to flush
    board_t=1.6, pocket_clr=0.15,
    # LSM6DS3TR-C: top-left corner (board coords), raised pad, 2 x M2.5 screws
    lsm=(32.0, 1.25), lsm_size=(25.40, 17.78), lsm_holes=[(2.54, 15.24), (22.86, 15.24)],  # Eagle coords (y up)
    lsm_pad_h=3.0, lsm_pilot_d=2.1,
    # ATtiny1616: Eagle (ex 0..12.7, ey 0..30.48) -> case (x = tiny_x + ey, y = tiny_y + ex)
    tiny=(21.0, 20.33), tiny_size=(30.48, 12.70), tiny_ledge=1.5,
    tiny_holes=[(1.524, 1.524), (11.176, 28.956)], tiny_hole_d=1.78,
    tiny_hook_x=32.43, hook_w=3.0, hook_t=1.0, hook_lip=0.8,
    # JST-XH side entry (S4B-XH-A default; confirm), against the LEFT wall
    xh=dict(w=12.4, d=11.5, h=6.1, cy=17.5, plug_w=12.9, plug_h=6.4),   # S4B-XH-A(LF)(SN): 12.4 x 11.5 x 6.1
    # base -> aluminium: countersunk screws in the ATtiny rail (hidden under the board)
    mounts=[(29.0, 26.68), (43.0, 26.68)],
)

# --------------------------------------------------------------------------- derived
Z_PCB_BACK = -P["pcb_t"]
Z_FLOOR_TOP = Z_PCB_BACK - P["rear_bay"]
Z_BOTTOM = Z_FLOOR_TOP - P["floor_t"]
Z_PLATE_IN = P["front_gap"]
Z_PLATE_OUT = Z_PLATE_IN + P["front_t"]
CAV = (-P["clr"], P["pcb_w"] + P["clr"], -P["clr"], P["pcb_h"] + P["clr"])     # cavity (board coords)
OUT = (CAV[0] - P["wall"], CAV[1] + P["wall"], CAV[2] - P["wall"], CAV[3] + P["wall"])
BC = 0.2                       # base-to-wall clearance
E = 0.05                       # overlap so cutters never share a face with the target

TX, TY = P["tiny"]
TW, TH = P["tiny_size"]
Z_TINY_BOT = Z_FLOOR_TOP + P["tiny_ledge"]
Z_TINY_TOP = Z_TINY_BOT + P["board_t"]
Z_TINY_PLASTIC = Z_TINY_TOP + P["hdr_plastic"]
Z_TINY_PINTIP = Z_TINY_PLASTIC + P["hdr_pin"]
LX, LY = P["lsm"]
LW, LH = P["lsm_size"]
Z_LSM_BOT = Z_FLOOR_TOP + P["lsm_pad_h"]
Z_LSM_TOP = Z_LSM_BOT + P["board_t"]
Z_HDR_PINTIP = Z_PCB_BACK - P["hdr_plastic"] - P["hdr_pin"]


def tiny_xy(ex, ey):
    """ATtiny Eagle coords -> case board coords."""
    return TX + ey, TY + ex


TINY_PINS = {   # seesaw / signal name -> Eagle pad position (from the Adafruit .brd)
    "0": (1.27, 26.67), "1": (1.27, 24.13), "2": (1.27, 21.59), "3": (1.27, 19.05), "4": (1.27, 16.51),
    "5": (1.27, 13.97), "RX": (1.27, 11.43), "TX": (1.27, 8.89), "SDA": (1.27, 6.35), "SCL": (1.27, 3.81),
    "VIN": (11.43, 26.67), "3V3": (11.43, 24.13), "GND": (11.43, 21.59), "16": (11.43, 19.05),
    "15": (11.43, 16.51), "14": (11.43, 13.97), "UPDI": (11.43, 11.43), "13": (11.43, 8.89),
    "12": (11.43, 6.35), "11": (11.43, 3.81),
}
TINY_QT = {"left": tiny_xy(6.35, 3.30), "right": tiny_xy(6.35, 27.18)}       # STEMMA QT socket centres
HW_HEADER = ["CON", "SDA", "SCL", "PSH", "TRA", "TRB", "BAK", "GND", "VCC"]
HW_TO_TINY = {"CON": "3", "SDA": "SDA", "SCL": "SCL", "PSH": "2", "TRA": "0", "TRB": "1", "BAK": "4",
              "GND": "GND", "VCC": "3V3"}   # HW-787AB runs from the ATtiny's 3.3V regulator (SJ1 set to 3V)
WIRE_COLORS = {"CON": (0.9, 0.5, 0.1), "SDA": (0.1, 0.4, 0.9), "SCL": (0.95, 0.8, 0.1), "PSH": (0.6, 0.2, 0.8),
               "TRA": (0.1, 0.7, 0.3), "TRB": (0.2, 0.8, 0.8), "BAK": (0.95, 0.95, 0.95), "GND": (0.05, 0.05, 0.05),
               "VCC": (1.0, 0.45, 0.65)}   # pink = 3.3V (red is reserved for the 5V wire)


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
    """Box in BOARD coords (y down)."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co.x = x1 if v.co.x > 0 else x0
        v.co.y = -y0 if v.co.y > 0 else -y1
        v.co.z = z1 if v.co.z > 0 else z0
    return bm


def box(name, c, x0, x1, y0, y1, z0, z1, r=0.0, top_chamfer=0.0, seg=8):
    bm = _bm_box(x0, x1, y0, y1, z0, z1)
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
    """Box whose top face is grown by grow_top on every side (chamfer cutter)."""
    bm = _bm_box(x0, x1, y0, y1, z0, z1)
    for v in bm.verts:
        if v.co.z > (z0 + z1) / 2:
            v.co.x += grow_top if v.co.x > (x0 + x1) / 2 else -grow_top
            v.co.y += grow_top if v.co.y > -(y0 + y1) / 2 else -grow_top
    return obj_from_bm(name, bm, c)


def wedge_y(name, c, x0, x1, y_root, y_tip, z0, z1):
    """Snap-hook lip: full depth (root->tip) at z0, tapering back to the root at z1 (lead-in slope)."""
    bm = _bm_box(x0, x1, min(y_root, y_tip), max(y_root, y_tip), z0, z1)
    for v in bm.verts:
        if v.co.z > (z0 + z1) / 2 and abs(-v.co.y - y_tip) < 1e-6:
            v.co.y = -(y_root + 0.15 * (y_tip - y_root))
    return obj_from_bm(name, bm, c)


def cyl(name, c, cx, cy, z0, z1, r, r_top=None, seg=48):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=seg,
                          radius1=r, radius2=r if r_top is None else r_top, depth=z1 - z0)
    for v in bm.verts:
        v.co.x += cx
        v.co.y += -cy
        v.co.z += (z0 + z1) / 2
    return obj_from_bm(name, bm, c)


def hexprism(name, c, cx, cy, z0, z1, af):
    return cyl(name, c, cx, cy, z0, z1, af / math.sqrt(3), seg=6)


def boolean(target, cutters, op):
    """Apply a list of boolean operands (Manifold solver), then delete the operands."""
    for i, cu in enumerate(cutters):
        m = target.modifiers.new(f"b{i}", 'BOOLEAN')
        m.operation = op
        m.object = cu
        m.solver = 'MANIFOLD'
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


def wire(name, c, pts, r, color):
    """Smooth wire through board-coord points (NURBS, endpoint-clamped)."""
    cu = bpy.data.curves.new(name, 'CURVE')
    cu.dimensions = '3D'
    cu.bevel_depth = r
    cu.bevel_resolution = 3
    cu.resolution_u = 10
    cu.use_fill_caps = True
    sp = cu.splines.new('NURBS')
    sp.points.add(len(pts) - 1)
    for p, (x, y, z) in zip(sp.points, pts):
        p.co = (x, -y, z, 1.0)
    sp.order_u = 4
    sp.use_endpoint_u = True
    o = bpy.data.objects.new(name, cu)
    c.objects.link(o)
    o.color = (*color, 1)
    o.data.materials.append(material("m_" + name, (*color, 1)))
    return o


# --------------------------------------------------------------------------- scene setup
sc = bpy.context.scene
sc.unit_settings.system = 'METRIC'
sc.unit_settings.scale_length = 0.001
sc.unit_settings.length_unit = 'MILLIMETERS'
if (cube := bpy.data.objects.get("Cube")) is not None:
    bpy.data.objects.remove(cube, do_unlink=True)

PRINT = coll("PRINT", 'COLOR_04')
CUT = coll("CUT", 'COLOR_05')
REF = coll("REF", 'COLOR_01')
WIRES = coll("WIRES", 'COLOR_03')
TMP = coll("_tmp")

# =========================================================================== SHELL
shell = box("Shell", PRINT, OUT[0], OUT[1], OUT[2], OUT[3], Z_BOTTOM, Z_PLATE_OUT,
            r=P["corner_r"], top_chamfer=0.8)

adds = []
for i, (hx, hy) in enumerate(P["holes"]):                      # PCB standoffs on the plate
    adds.append(cyl(f"so{i}", TMP, hx, hy, 0.0, Z_PLATE_IN + E, P["standoff_d"] / 2))
for i, (sx, sy) in enumerate(P["sw"]):                         # button pegs
    adds.append(cyl(f"peg{i}", TMP, sx, sy, P["plunger_top"] + P["btn_gap"], Z_PLATE_IN + E,
                    P["btn_peg_r1"], r_top=P["btn_peg_r0"], seg=32))

cuts = [box("cavity", TMP, CAV[0], CAV[1], CAV[2], CAV[3], Z_BOTTOM - 1, Z_PLATE_IN, r=1.0)]
boolean(shell, cuts, 'DIFFERENCE')
boolean(shell, adds, 'UNION')

wx0, wx1, wy0, wy1 = P["window"]
px0, px1, py0, py1 = P["perspex"]
pc = P["perspex_clr"]
cuts = [
    box("window", TMP, wx0, wx1, wy0, wy1, Z_PLATE_IN - 1, Z_PLATE_OUT + 1),
    frustum("win_chamfer", TMP, wx0, wx1, wy0, wy1, Z_PLATE_OUT - P["window_chamfer"], Z_PLATE_OUT + E,
            P["window_chamfer"] + E),
    box("perspex_pocket", TMP, px0 - pc, px1 + pc, py0 - pc, py1 + pc, Z_PLATE_IN - 1,
        Z_PLATE_IN + P["perspex_t"] + 0.1),
    cyl("knob_hole", TMP, P["enc"][0], P["enc"][1], Z_PLATE_IN - 1, Z_PLATE_OUT + 1, P["knob_hole_d"] / 2),
]
for i, (hx, hy) in enumerate(P["holes"]):
    cuts.append(cyl(f"m3_{i}", TMP, hx, hy, -1, Z_PLATE_OUT + 1, P["m3_clear"] / 2))
    csk_depth = (P["csk_d"] - P["m3_clear"]) / 2
    cuts.append(cyl(f"csk_{i}", TMP, hx, hy, Z_PLATE_OUT - csk_depth, Z_PLATE_OUT + E,
                    P["m3_clear"] / 2, r_top=P["csk_d"] / 2 + E))
s, h = P["btn_slot"], P["btn_half"]
for i, (sx, sy) in enumerate(P["sw"]):
    ax0, ax1 = P["btn_anchor_x"], P["btn_pad_x1"]
    cuts += [
        box(f"slotT{i}", TMP, ax0, ax1 + s, sy - h - s, sy - h, Z_PLATE_IN - 1, Z_PLATE_OUT + 1),
        box(f"slotB{i}", TMP, ax0, ax1 + s, sy + h, sy + h + s, Z_PLATE_IN - 1, Z_PLATE_OUT + 1),
        box(f"slotE{i}", TMP, ax1, ax1 + s, sy - h - s, sy + h + s, Z_PLATE_IN - 1, Z_PLATE_OUT + 1),
        box(f"thin{i}", TMP, ax0 + 1.0, sx - 3.5, sy - h - E, sy + h + E, Z_PLATE_IN - 1,
            Z_PLATE_OUT - P["btn_arm_t"]),
        # hinge stress relief: round ends on the slots at the anchor
        cyl(f"reliefT{i}", TMP, ax0, sy - h - s / 2, Z_PLATE_IN - 1, Z_PLATE_OUT + 1, s / 2 + 0.25, seg=24),
        cyl(f"reliefB{i}", TMP, ax0, sy + h + s / 2, Z_PLATE_IN - 1, Z_PLATE_OUT + 1, s / 2 + 0.25, seg=24),
        # recessed pad top (the raised dome is added back below)
        box(f"padrec{i}", TMP, sx - 3.3, ax1 - 0.4, sy - h + 0.4, sy + h - 0.4, Z_PLATE_OUT - P["btn_recess"],
            Z_PLATE_OUT + 1, r=0.8),
    ]
xh = P["xh"]
cuts.append(box("xh_open", TMP, OUT[0] - 1, CAV[0] + 1, xh["cy"] - xh["plug_w"] / 2, xh["cy"] + xh["plug_w"] / 2,
                Z_FLOOR_TOP + 0.6, Z_FLOOR_TOP + 0.6 + xh["plug_h"]))
boolean(shell, cuts, 'DIFFERENCE')
# raised domes on the button pads (rise from the recessed pad back to flush, so the front still prints flat)
boolean(shell, [cyl(f"bump{i}", TMP, sx, sy, Z_PLATE_OUT - P["btn_recess"] - E, Z_PLATE_OUT,
                    P["btn_bump_r"], r_top=P["btn_bump_r"] * 0.55, seg=40) for i, (sx, sy) in enumerate(P["sw"])], 'UNION')

# =========================================================================== BASE
# floor starts oversize; its outline (and everything else's) comes from the single clip below
base = box("Base", PRINT, CAV[0] - 1, CAV[1] + 1, CAV[2] - 1, CAV[3] + 1, Z_BOTTOM, Z_FLOOR_TOP)

adds = []
for i, (hx, hy) in enumerate(P["holes"]):                      # corner columns up to the PCB back
    adds.append(cyl(f"col{i}", TMP, hx, hy, Z_FLOOR_TOP - 0.5, Z_PCB_BACK, P["column_d"] / 2))
    cx0, cx1 = (CAV[0] - 1, hx) if hx < P["pcb_w"] / 2 else (hx, CAV[1] + 1)
    cy0, cy1 = (CAV[2] - 1, hy) if hy < P["pcb_h"] / 2 else (hy, CAV[3] + 1)
    adds.append(box(f"colfx{i}", TMP, min(cx0, hx - P["column_d"] / 2), max(cx1, hx + P["column_d"] / 2),
                    cy0, cy1, Z_FLOOR_TOP - 0.5, Z_PCB_BACK))
    adds.append(box(f"colfy{i}", TMP, cx0, cx1, min(cy0, hy - P["column_d"] / 2),
                    max(cy1, hy + P["column_d"] / 2), Z_FLOOR_TOP - 0.5, Z_PCB_BACK))

pcl = P["pocket_clr"]
# --- LSM6DS3TR-C: raised pad with 2 pilot holes for M2.5 self-tapping screws
adds.append(box("lsm_pad", TMP, LX, LX + LW, LY, LY + LH, Z_FLOOR_TOP - 0.5, Z_LSM_BOT, r=1.0))
# --- ATtiny: centre rail (between the pin rows, solder joints hang free), corner pegs, side rims, snap hooks
adds.append(box("tiny_rail", TMP, TX + 2.0, TX + TW - 2.0, TY + 3.4, TY + TH - 3.4, Z_FLOOR_TOP - 0.5, Z_TINY_BOT))
for i, (ex, ey) in enumerate(P["tiny_holes"]):
    hx, hy = tiny_xy(ex, ey)
    adds.append(cyl(f"tpeg_base{i}", TMP, hx, hy, Z_FLOOR_TOP - 0.5, Z_TINY_BOT, 1.6, seg=24))
    adds.append(cyl(f"tpeg{i}", TMP, hx, hy, Z_TINY_BOT - E, Z_TINY_TOP + 0.6, P["tiny_hole_d"] / 2 - 0.15, r_top=0.6, seg=16))
hk_x0, hk_x1 = P["tiny_hook_x"] - P["hook_w"] / 2, P["tiny_hook_x"] + P["hook_w"] / 2
for side, (yb, out) in {"top": (TY - pcl, -1), "bot": (TY + TH + pcl, +1)}.items():
    # rim strips along the long side, with a gap for the hook
    yr0, yr1 = sorted((yb, yb + out * 1.0))
    for xa, xb in ((TX - 1.0, hk_x0 - 0.6), (hk_x1 + 0.6, TX + TW + 1.0)):
        adds.append(box(f"trim_{side}{xa:.0f}", TMP, xa, xb, yr0, yr1, Z_FLOOR_TOP - 0.5, Z_TINY_TOP + 0.6))
    # flex arm (root sunk into the floor for length) + lip over the header plastic
    ya0, ya1 = sorted((yb, yb + out * P["hook_t"]))
    adds.append(box(f"hook_{side}", TMP, hk_x0, hk_x1, ya0, ya1, Z_BOTTOM + 0.6, Z_TINY_PLASTIC + 1.2))
    adds.append(wedge_y(f"lip_{side}", TMP, hk_x0, hk_x1, yb, yb - out * P["hook_lip"], Z_TINY_PLASTIC + 0.05,
                        Z_TINY_PLASTIC + 1.2))
# --- JST-XH cradle against the left wall (open toward the wall and the top)
xl = CAV[0] + BC
cr = box("xh_cradle", TMP, xl, xl + xh["d"] + 1.6, xh["cy"] - xh["w"] / 2 - 1.6, xh["cy"] + xh["w"] / 2 + 1.6,
         Z_FLOOR_TOP - 0.5, Z_FLOOR_TOP + 4.0)
boolean(cr, [box("xh_in", TMP, xl - 1, xl + xh["d"] + 0.1, xh["cy"] - xh["w"] / 2 - 0.1, xh["cy"] + xh["w"] / 2 + 0.1,
                 Z_FLOOR_TOP, Z_FLOOR_TOP + 10),
             # slot in the back wall for the socket's solder tails + heat-shrink
             box("xh_tails", TMP, xl + xh["d"] - 0.5, xl + xh["d"] + 3, xh["cy"] - 5.5, xh["cy"] + 5.5,
                 Z_FLOOR_TOP + 0.8, Z_FLOOR_TOP + 10)], 'DIFFERENCE')
adds.append(cr)
boolean(base, adds, 'UNION')
boolean(base, [box("base_clip", TMP, CAV[0] + BC, CAV[1] - BC, CAV[2] + BC, CAV[3] - BC, Z_BOTTOM - 1,
                   Z_PCB_BACK + 0.01, r=1.0 - BC)], 'INTERSECT')

cuts = []
for i, (hx, hy) in enumerate(P["holes"]):
    cuts.append(cyl(f"bh{i}", TMP, hx, hy, Z_BOTTOM - 1, Z_PCB_BACK + 1, P["m3_clear"] / 2))
    cuts.append(hexprism(f"nut{i}", TMP, hx, hy, Z_BOTTOM - 1, P["nut_top_z"], P["nut_af"]))
for i, (ex, ey) in enumerate(P["lsm_holes"]):                  # LSM pilot holes
    cuts.append(cyl(f"lsm_pilot{i}", TMP, LX + ex, LY + (LH - ey), Z_BOTTOM + 0.6, Z_LSM_BOT + 1, P["lsm_pilot_d"] / 2, seg=24))
for i, (mx, my) in enumerate(P["mounts"]):                     # aluminium screws, countersunk into the rail
    cuts.append(cyl(f"mh{i}", TMP, mx, my, Z_BOTTOM - 1, Z_TINY_BOT + 1, P["m3_clear"] / 2))
    cuts.append(cyl(f"mcsk{i}", TMP, mx, my, Z_TINY_BOT - 1.55, Z_TINY_BOT + E, P["m3_clear"] / 2, r_top=P["csk_d"] / 2 + E))
for side, (yb, out) in {"top": (TY - pcl, -1), "bot": (TY + TH + pcl, +1)}.items():
    # free the hook arm: slot through the floor around it (keeps 0.6 mm skin at the bottom)
    ya0, ya1 = sorted((yb, yb + out * (P["hook_t"] + 1.0)))
    cuts.append(box(f"hook_relief_{side}", TMP, hk_x0 - 0.5, hk_x1 + 0.5, ya0, ya1, Z_BOTTOM + 0.6, Z_FLOOR_TOP + E))
    yk0, yk1 = sorted((yb, yb + out * P["hook_t"]))
    # (re-added below so the arm itself survives the relief cut)
boolean(base, cuts, 'DIFFERENCE')
re_add = []
for side, (yb, out) in {"top": (TY - pcl, -1), "bot": (TY + TH + pcl, +1)}.items():
    ya0, ya1 = sorted((yb, yb + out * P["hook_t"]))
    re_add.append(box(f"hook2_{side}", TMP, hk_x0, hk_x1, ya0, ya1, Z_BOTTOM + 0.6 - E, Z_TINY_PLASTIC + 1.2))
    re_add.append(wedge_y(f"lip2_{side}", TMP, hk_x0, hk_x1, yb, yb - out * P["hook_lip"], Z_TINY_PLASTIC + 0.05,
                          Z_TINY_PLASTIC + 1.2))
boolean(base, re_add, 'UNION')

# =========================================================================== PERSPEX (laser cut)
perspex = box("Perspex_1mm", CUT, px0, px1, py0, py1, Z_PLATE_IN, Z_PLATE_IN + P["perspex_t"], r=1.0)

# =========================================================================== REFERENCE parts
pcb = box("ref_HW787_PCB", REF, 0, P["pcb_w"], 0, P["pcb_h"], Z_PCB_BACK, 0, r=1.5)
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
hx0, hy0 = P["header"]
HW_PIN_XY = {n: (hx0 + 2.54 * i, hy0) for i, n in enumerate(HW_HEADER)}
box("ref_HW787_header", REF, hx0 - 1.27, hx0 + 2.54 * (P["header_n"] - 1) + 1.27, hy0 - 1.27, hy0 + 1.27,
    Z_PCB_BACK - P["hdr_plastic"], Z_PCB_BACK)
for n, (x, y) in HW_PIN_XY.items():
    cyl(f"ref_HW787_pin_{n}", REF, x, y, Z_HDR_PINTIP, Z_PCB_BACK, 0.32, seg=8)
# LSM board + both QT sockets
box("ref_LSM6DS3TRC", REF, LX, LX + LW, LY, LY + LH, Z_LSM_BOT, Z_LSM_TOP)
LSM_QT_Y = LY + (LH - 8.89)
for nm, x0, x1 in (("L", LX, LX + 4.3), ("R", LX + LW - 4.3, LX + LW)):
    box(f"ref_LSM_QT{nm}", REF, x0, x1, LSM_QT_Y - 3, LSM_QT_Y + 3, Z_LSM_TOP, Z_LSM_TOP + 2.9)
for i, (ex, ey) in enumerate(P["lsm_holes"]):
    cyl(f"ref_LSM_screw{i}", REF, LX + ex, LY + (LH - ey), Z_LSM_TOP, Z_LSM_TOP + 1.7, 2.25, seg=24)
# ATtiny board, header strips + all 20 pins, QT sockets
box("ref_ATtiny1616", REF, TX, TX + TW, TY, TY + TH, Z_TINY_BOT, Z_TINY_TOP)
for row in (1.27, 11.43):
    _, yy = tiny_xy(row, 0)
    box(f"ref_tiny_hdr{row}", REF, TX + 2.54, TX + TW - 2.54, yy - 1.27, yy + 1.27, Z_TINY_TOP, Z_TINY_PLASTIC)
for n, (ex, ey) in TINY_PINS.items():
    x, y = tiny_xy(ex, ey)
    cyl(f"ref_tiny_pin_{n}", REF, x, y, Z_TINY_TOP, Z_TINY_PINTIP, 0.32, seg=8)
for nm, (qx, qy) in TINY_QT.items():
    box(f"ref_tiny_QT_{nm}", REF, qx - 2.15, qx + 2.15, qy - 3, qy + 3, Z_TINY_TOP, Z_TINY_TOP + 2.9)
xl = CAV[0] + BC
box("ref_JST_XH", REF, xl, xl + xh["d"], xh["cy"] - xh["w"] / 2, xh["cy"] + xh["w"] / 2, Z_FLOOR_TOP, Z_FLOOR_TOP + xh["h"])

# =========================================================================== WIRES
wr = P["wire_d"] / 2
sr = P["shrink_d"] / 2
sl = P["shrink_len"]
ov = P["solder_overlap"]
lengths = {}


def sleeve(name, x, y, z0, z1):
    o = cyl(name, WIRES, x, y, min(z0, z1), max(z0, z1), sr, seg=16)
    o.color = (0.15, 0.15, 0.15, 1)
    o.data.materials.append(material("m_shrink", (0.15, 0.15, 0.15, 1)))
    return o


# HW-787AB header (pins point back) -> ATtiny header pins (point up).
# Each wire: soldered alongside the pin tip, 10 mm heat-shrink over the joint, then a service loop
# (S-fold in a ribbon lane) so the front can be lifted off / boards fitted one at a time.
LANE_X0, LANE_P = 14.5, 2.0            # ribbon lane: x of the first wire, pitch
Z_TRAVERSE = Z_PCB_BACK - 2.4          # horizontal run just behind the HW-787AB PCB
for k, n in enumerate(HW_HEADER):
    hx, hy = HW_PIN_XY[n]
    tx, ty = tiny_xy(*TINY_PINS[HW_TO_TINY[n]])
    lx = LANE_X0 + LANE_P * k
    yo = hy + 0.95                                            # wire runs beside the pin (toward the case centre)
    z_hj = Z_HDR_PINTIP + ov                                  # solder joint start (on the HW-787AB side)
    z_tj = Z_TINY_PINTIP - ov
    pts = [
        (hx, yo, z_hj), (hx, yo, Z_HDR_PINTIP - 1.0), (hx, yo, Z_HDR_PINTIP - 3.5),      # down along the pin
        (hx + (lx - hx) * 0.5, yo + 2.5, Z_HDR_PINTIP - 5.5),                            # bend into the lane
        (lx, 8.0, Z_FLOOR_TOP + 2.2), (lx, 13.0, Z_FLOOR_TOP + 2.0),                     # lane, low
        (lx, 16.0, Z_FLOOR_TOP + 5.0), (lx, 14.5, Z_FLOOR_TOP + 8.5),                    # fold 1 (back)
        (lx, 9.5, Z_FLOOR_TOP + 10.0), (lx, 7.0, Z_FLOOR_TOP + 13.0),                    # fold 2 (up)
        (lx, 10.0, Z_TRAVERSE - 0.3), (lx + (tx - lx) * 0.4, 15.0, Z_TRAVERSE),           # out of the lane
        (tx, ty - 4.0, Z_TRAVERSE), (tx, ty - 0.95, Z_TRAVERSE - 0.6),                   # over the target pin
        (tx, ty - 0.95, Z_TINY_PINTIP + 2.5), (tx, ty - 0.95, z_tj),                     # down along the pin
    ]
    o = wire(f"wire_{n}_to_{HW_TO_TINY[n]}", WIRES, pts, wr, WIRE_COLORS[n])
    sleeve(f"shrink_HW_{n}", hx, hy + 0.45, Z_HDR_PINTIP + ov + 1.0, Z_HDR_PINTIP + ov + 1.0 - sl)
    sleeve(f"shrink_tiny_{n}", tx, ty - 0.45, Z_TINY_PINTIP - ov - 1.0, Z_TINY_PINTIP - ov - 1.0 + sl)

# STEMMA QT cable: LSM right socket -> ATtiny right socket, looped in the right-hand space
qt_r = 1.0
lq = (LX + LW, LSM_QT_Y, Z_LSM_TOP + 1.4)
tq = TINY_QT["right"]
z_tq = Z_TINY_TOP + 1.4
pts = [(lq[0] + 4.5, lq[1], lq[2]), (lq[0] + 6.0, lq[1], lq[2]), (62.5, lq[1] + 3.0, lq[2] + 2.0),
       (63.0, 18.0, Z_FLOOR_TOP + 9.0), (60.0, 24.0, Z_FLOOR_TOP + 11.0), (56.0, 22.0, Z_FLOOR_TOP + 9.0),
       (59.5, 20.5, Z_FLOOR_TOP + 6.0), (62.0, 23.5, Z_FLOOR_TOP + 3.5),
       (tq[0] + 8.5, tq[1], z_tq), (tq[0] + 6.65, tq[1], z_tq)]
wire("qt_LSM_to_ATtiny", WIRES, pts, qt_r, (0.9, 0.9, 0.9))
box("qt_plug_LSM", WIRES, lq[0], lq[0] + 4.5, lq[1] - 2.2, lq[1] + 2.2, Z_LSM_TOP + 0.2, Z_LSM_TOP + 3.2).color = (0.95, 0.95, 0.9, 1)
box("qt_plug_tiny_R", WIRES, tq[0] + 2.15, tq[0] + 6.65, tq[1] - 2.2, tq[1] + 2.2, Z_TINY_TOP + 0.2, Z_TINY_TOP + 3.2).color = (0.95, 0.95, 0.9, 1)

# JST-XH socket (left wall) -> STEMMA QT pigtail -> ATtiny left socket
xq = TINY_QT["left"]
xs = (xl + xh["d"], xh["cy"], Z_FLOOR_TOP + 3.5)
pts = [(xs[0] + 0.3, xs[1], xs[2]), (xs[0] + 2.5, xs[1], xs[2]), (xs[0] + 5.0, xs[1] + 1.0, xs[2] + 2.0),
       (xs[0] + 6.0, xs[1] + 4.0, Z_FLOOR_TOP + 9.0), (xs[0] + 3.0, xs[1] + 7.0, Z_FLOOR_TOP + 10.0),
       (xs[0] + 1.5, xs[1] + 9.5, Z_FLOOR_TOP + 7.5), (xs[0] + 4.0, xq[1] + 1.5, z_tq + 0.5),
       (xq[0] - 8.5, xq[1], z_tq), (xq[0] - 6.65, xq[1], z_tq)]
wire("qt_XH_pigtail_to_ATtiny", WIRES, pts, qt_r, (0.6, 0.6, 0.65))   # GND/SDA/SCL only, red wire cut back

# Pi 5V: separate wire from the JST-XH tail to the ATtiny VIN pin (never into a STEMMA QT socket)
vx, vy = tiny_xy(*TINY_PINS["VIN"])
vyo = vy + 0.95                                    # beside the pin, on the board-edge side
pts = [(xs[0] + 0.4, xs[1] - 3.5, Z_FLOOR_TOP + 3.0), (xs[0] + 2.5, xs[1] - 3.5, Z_FLOOR_TOP + 3.0),
       (xs[0] + 4.5, xs[1] - 2.0, Z_FLOOR_TOP + 6.0), (xs[0] + 4.0, xs[1] + 6.0, Z_TRAVERSE - 3.5),
       (30.0, 34.2, Z_TRAVERSE - 3.0), (45.0, 34.3, Z_TRAVERSE - 2.5), (vx, vyo, Z_TRAVERSE - 3.0),
       (vx, vyo, Z_TINY_PINTIP + 2.5), (vx, vyo, Z_TINY_PINTIP - ov)]
wire("wire_5V_XH_to_VIN", WIRES, pts, wr, (0.85, 0.05, 0.05))
sleeve("shrink_tiny_5V", vx, vy + 0.45, Z_TINY_PINTIP - ov - 1.0, Z_TINY_PINTIP - ov - 1.0 + sl)
box("qt_plug_tiny_L", WIRES, xq[0] - 6.65, xq[0] - 2.15, xq[1] - 2.2, xq[1] + 2.2, Z_TINY_TOP + 0.2, Z_TINY_TOP + 3.2).color = (0.95, 0.95, 0.9, 1)

# =========================================================================== checks: wire clearances + lengths
bpy.data.collections.remove(TMP)
dg = bpy.context.evaluated_depsgraph_get()


def bvh_of(o):
    me = bpy.data.meshes.new_from_object(o.evaluated_get(dg))
    me.transform(o.matrix_world)
    bm = bmesh.new()
    bm.from_mesh(me)
    t = BVHTree.FromBMesh(bm)
    bm.free()
    bpy.data.meshes.remove(me)
    return t


solids = {o.name: bvh_of(o) for o in list(PRINT.objects) + [x for x in REF.objects if not x.name.startswith("ref_tiny_pin") and not x.name.startswith("ref_HW787_pin")]}
report = {}
for o in WIRES.objects:
    if o.type != 'CURVE':
        continue
    sp = o.data.splines[0]
    # centreline samples: temporarily drop the bevel and convert
    bev = o.data.bevel_depth
    o.data.bevel_depth = 0
    dg.update()
    me = bpy.data.meshes.new_from_object(o.evaluated_get(dg))
    o.data.bevel_depth = bev
    pts = [o.matrix_world @ v.co for v in me.vertices]
    bpy.data.meshes.remove(me)
    L = sum((pts[i + 1] - pts[i]).length for i in range(len(pts) - 1))
    r = bev
    worst = (99.0, "")
    for p in pts[2:-2]:                    # ignore the soldered ends
        for nm, t in solids.items():
            hit = t.find_nearest(p)
            if hit[0] is not None:
                d = (hit[0] - p).length - r
                if d < worst[0]:
                    worst = (d, nm)
    report[o.name] = {"length_mm": round(L, 1), "min_clearance_mm": round(worst[0], 2), "closest": worst[1]}

# =========================================================================== finish
mats = {"Shell": (0.15, 0.15, 0.17, 1), "Base": (0.35, 0.36, 0.40, 1), "Perspex_1mm": (0.6, 0.8, 1.0, 0.35)}
for o in list(PRINT.objects) + list(CUT.objects) + list(REF.objects):
    col = mats.get(o.name, (0.1, 0.45, 0.2, 1))
    if "OLED" in o.name:
        col = (0.02, 0.02, 0.02, 1)
    if "encoder" in o.name or "plunger" in o.name or "switch" in o.name or "screw" in o.name:
        col = (0.75, 0.75, 0.78, 1)
    if "ATtiny" in o.name or "LSM6" in o.name or o.name == "ref_ATtiny1616":
        col = (0.1, 0.25, 0.6, 1)
    if "JST" in o.name or "hdr" in o.name or "header" in o.name or "QT" in o.name:
        col = (0.9, 0.9, 0.85, 1)
    if "_pin" in o.name:
        col = (0.85, 0.75, 0.3, 1)
    o.color = col
    o.data.materials.clear()
    o.data.materials.append(material("m_" + o.name, col))


def stats(o):
    me = o.data
    xs = [v.co.x for v in me.vertices]; ys = [v.co.y for v in me.vertices]; zs = [v.co.z for v in me.vertices]
    return [round(max(xs) - min(xs), 2), round(max(ys) - min(ys), 2), round(max(zs) - min(zs), 2)]


result = {"shell_size": stats(shell), "base_size": stats(base), "depth_total": round(Z_PLATE_OUT - Z_BOTTOM, 2),
          "z": {"pcb_back": Z_PCB_BACK, "hdr_pintip": Z_HDR_PINTIP, "tiny_pintip": Z_TINY_PINTIP,
                "floor_top": Z_FLOOR_TOP, "bottom": Z_BOTTOM},
          "wires": report}
