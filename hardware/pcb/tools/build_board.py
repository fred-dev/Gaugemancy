#!/usr/bin/env python3
"""Build hw787_carrier.kicad_pcb from design.py with KiCad's own Python:
place every part, route it (a small two-layer grid router, below), pour GND on
both sides and save. Run with KiCad's bundled Python:

    PY=/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3
    $PY tools/build_board.py

Everything is regenerated from scratch; edit design.py, not the board.
"""
import heapq
import math
import os
import sys
import uuid

import pcbnew

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import design as D  # noqa: E402
import set_3d_models  # noqa: E402

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NAME = "hw787_carrier"
KLIB = "/Applications/KiCad/KiCad.app/Contents/SharedSupport/footprints/"
MYLIB = os.path.join(HERE, "lib", "hw787_carrier.pretty")
OX, OY = 100.0, 80.0          # board origin on the KiCad page (mm)

# Rules (well inside JLCPCB / PCBWay standard 2-layer capabilities)
CLEAR = 0.2
W_SIG, W_PWR = 0.25, 0.5
VIA_D, VIA_DRILL = 0.7, 0.35
EDGE_CLEAR = 0.4
POWER = {"+5V", "+3V3", "GND"}
KEEPOUT_M3 = 3.3              # radius kept free of copper round the M3 holes (metal spacers / screw heads)
KEEPOUT_M25 = 2.9             # same round the LSM6DS3TR-C's M2.5 standoffs


def mm(v):
    return pcbnew.FromMM(v)


def pt(x, y):
    return pcbnew.VECTOR2I(mm(OX + x), mm(OY + y))


def uid(*key):
    return str(uuid.uuid5(uuid.NAMESPACE_URL, "gaugemancy/hw787_carrier/" + "/".join(map(str, key))))


# ----------------------------------------------------------------- custom footprints

def text_item(fp, layer, txt, x, y, size=1.0, thick=0.15, mirror=False, angle=0):
    t = pcbnew.PCB_TEXT(fp)
    t.SetText(txt)
    t.SetLayer(layer)
    t.SetPosition(pcbnew.VECTOR2I(mm(x), mm(y)))
    t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size)))
    t.SetTextThickness(mm(thick))
    if mirror:
        t.SetMirrored(True)
    if angle:
        t.SetTextAngleDegrees(angle)
    fp.Add(t)


def rect_item(fp, layer, x0, y0, x1, y1, width=0.12):
    for (ax, ay, bx, by) in [(x0, y0, x1, y0), (x1, y0, x1, y1), (x1, y1, x0, y1), (x0, y1, x0, y0)]:
        s = pcbnew.PCB_SHAPE(fp)
        s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetStart(pcbnew.VECTOR2I(mm(ax), mm(ay)))
        s.SetEnd(pcbnew.VECTOR2I(mm(bx), mm(by)))
        s.SetLayer(layer)
        s.SetWidth(mm(width))
        fp.Add(s)


def circle_item(fp, layer, x, y, r, width=0.05):
    s = pcbnew.PCB_SHAPE(fp)
    s.SetShape(pcbnew.SHAPE_T_CIRCLE)
    s.SetCenter(pcbnew.VECTOR2I(mm(x), mm(y)))
    s.SetEnd(pcbnew.VECTOR2I(mm(x + r), mm(y)))
    s.SetLayer(layer)
    s.SetWidth(mm(width))
    fp.Add(s)


def npth(fp, x, y, d):
    p = pcbnew.PAD(fp)
    p.SetAttribute(pcbnew.PAD_ATTRIB_NPTH)
    p.SetShape(pcbnew.PAD_SHAPE_CIRCLE)
    p.SetSize(pcbnew.VECTOR2I(mm(d), mm(d)))
    p.SetDrillSize(pcbnew.VECTOR2I(mm(d), mm(d)))
    p.SetLayerSet(pcbnew.PAD.UnplatedHoleMask())
    p.SetPosition(pcbnew.VECTOR2I(mm(x), mm(y)))
    p.SetNumber("")
    fp.Add(p)


def make_m3_hole():
    fp = pcbnew.FOOTPRINT(None)
    fp.SetFPID(pcbnew.LIB_ID("hw787_carrier", "MountingHole_3.3mm_M3_HW787"))
    fp.SetLibDescription("M3 clearance hole, 3.3 mm, matching the HW-787AB corner holes; "
                      "copper kept back for metal spacers")
    fp.SetAttributes(pcbnew.FP_EXCLUDE_FROM_POS_FILES | pcbnew.FP_EXCLUDE_FROM_BOM | pcbnew.FP_BOARD_ONLY)
    npth(fp, 0, 0, D.M3_HOLE_D)
    circle_item(fp, pcbnew.F_CrtYd, 0, 0, KEEPOUT_M3)
    circle_item(fp, pcbnew.B_CrtYd, 0, 0, KEEPOUT_M3)
    circle_item(fp, pcbnew.F_Fab, 0, 0, 2.75, 0.1)    # M3 spacer, 5.5 mm
    fp.Reference().SetVisible(False)
    fp.Value().SetVisible(False)
    return fp


def make_module_outline(name, size, holes, label, rows):
    """Back-side outline of an Adafruit breakout (drawn in its own top view,
    origin = its top-left corner as seen from the back of the carrier)."""
    fp = pcbnew.FOOTPRINT(None)
    fp.SetFPID(pcbnew.LIB_ID("hw787_carrier", name))
    fp.SetLibDescription("Outline of the %s plugged into the back of the carrier" % label)
    fp.SetAttributes(pcbnew.FP_EXCLUDE_FROM_POS_FILES | pcbnew.FP_EXCLUDE_FROM_BOM | pcbnew.FP_BOARD_ONLY)
    w, h = size
    rect_item(fp, pcbnew.F_Fab, 0, 0, w, h, 0.1)
    # silk corner marks just outside the module (a full outline would run over its headers)
    for (cx, cy, sx, sy) in [(0, 0, 1, 1), (w, 0, -1, 1), (0, h, 1, -1), (w, h, -1, -1)]:
        ox, oy = cx - 0.6 * sx, cy - 0.6 * sy
        for (ax, ay, bx, by) in [(ox, oy, ox + 2.0 * sx, oy), (ox, oy, ox, oy + 2.0 * sy)]:
            seg = pcbnew.PCB_SHAPE(fp)
            seg.SetShape(pcbnew.SHAPE_T_SEGMENT)
            seg.SetStart(pcbnew.VECTOR2I(mm(ax), mm(ay)))
            seg.SetEnd(pcbnew.VECTOR2I(mm(bx), mm(by)))
            seg.SetLayer(pcbnew.F_SilkS)
            seg.SetWidth(mm(0.12))
            fp.Add(seg)
    for (hx, hy, d) in holes:
        npth(fp, hx, hy, d)
        circle_item(fp, pcbnew.F_CrtYd, hx, hy, KEEPOUT_M25)
        circle_item(fp, pcbnew.F_Fab, hx, hy, 2.5, 0.1)   # M2.5 standoff, 5 mm hex
    for (tx, ty, txt, sz, ang) in rows:
        text_item(fp, pcbnew.F_SilkS, txt, tx, ty, sz, 0.12, angle=ang)
    fp.Reference().SetVisible(False)
    fp.Value().SetVisible(False)
    return fp


def build_library():
    os.makedirs(MYLIB, exist_ok=True)
    fps = {}
    fps["MountingHole_3.3mm_M3_HW787"] = make_m3_hole()
    tw, th = D.TINY_SIZE
    fps["Outline_Adafruit_ATtiny1616_5690"] = make_module_outline(
        "Outline_Adafruit_ATtiny1616_5690", (tw, th), [], "Adafruit ATtiny1616 seesaw #5690",
        [(tw / 2 - 1.3, th / 2, "ATtiny1616 seesaw", 0.9, 90), (tw / 2 + 0.6, th / 2, "parts out, SJ1: 3V", 0.8, 90)])
    lw, lh = D.LSM_SIZE
    fps["Outline_Adafruit_LSM6DS3TRC_4503"] = make_module_outline(
        "Outline_Adafruit_LSM6DS3TRC_4503", (lw, lh),
        [(hx, lh - hy, 2.7) for (hx, hy) in D.LSM_HOLES], "Adafruit LSM6DS3TR-C #4503",
        [(lw / 2, lh / 2 - 2.5, "LSM6DS3TR-C", 1.0, 0), (lw / 2, lh / 2 - 0.6, "parts face out", 0.8, 0)])
    io = pcbnew.PCB_IO_MGR.FindPlugin(pcbnew.PCB_IO_MGR.KICAD_SEXP)
    for name, fp in fps.items():
        io.FootprintSave(MYLIB, fp)
    return fps


# ----------------------------------------------------------------------- placement

def load(lib, name):
    if lib == "hw787_carrier":
        return pcbnew.PCB_IO_MGR.FindPlugin(pcbnew.PCB_IO_MGR.KICAD_SEXP).FootprintLoad(MYLIB, name)
    return pcbnew.FootprintLoad(KLIB + lib + ".pretty", name)


def pad_xy(fp, num):
    for p in fp.Pads():
        if p.GetNumber() == str(num):
            v = p.GetPosition()
            return pcbnew.ToMM(v.x) - OX, pcbnew.ToMM(v.y) - OY
    raise KeyError(num)


def place_by_pins(fp, back, p1, p2, body_dir=None):
    """Put pad 1 at p1 with pad 2 toward p2 (both front-view mm), on the back if
    `back`. Tries the four orientations; body_dir (dx, dy) also picks the side
    the footprint body lies on, from its courtyard centre."""
    if back and not fp.IsFlipped():
        fp.Flip(fp.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
    want = (p2[0] - p1[0], p2[1] - p1[1])
    best = None
    for angle in (0, 90, 180, 270):
        fp.SetOrientationDegrees(angle)
        fp.SetPosition(pt(0, 0))
        a = pad_xy(fp, 1)
        fp.SetPosition(pt(p1[0] - a[0], p1[1] - a[1]))
        b = pad_xy(fp, 2)
        d = (b[0] - p1[0], b[1] - p1[1])
        # pins first; the body side only breaks a tie
        score = (round(d[0] * want[0] + d[1] * want[1], 3), 0.0)
        if body_dir is not None:
            bb = fp.GetBoundingBox(False)
            c = (pcbnew.ToMM(bb.GetCenter().x) - OX - p1[0], pcbnew.ToMM(bb.GetCenter().y) - OY - p1[1])
            score = (score[0], c[0] * body_dir[0] + c[1] * body_dir[1])
        if best is None or score > best[0]:
            best = (score, angle)
    fp.SetOrientationDegrees(best[1])
    fp.SetPosition(pt(0, 0))
    a = pad_xy(fp, 1)
    fp.SetPosition(pt(p1[0] - a[0], p1[1] - a[1]))
    got = pad_xy(fp, 1)
    assert abs(got[0] - p1[0]) < 1e-3 and abs(got[1] - p1[1]) < 1e-3, (fp.GetReference(), got, p1)


def set_ref(fp, ref, value, back):
    fp.SetReference(ref)
    fp.SetValue(value)
    fp.SetPath(pcbnew.KIID_PATH("/" + uid("sym", ref)))
    fp.SetSheetname("Root")
    fp.SetSheetfile(NAME + ".kicad_sch")
    for f in (fp.Reference(), fp.Value()):
        f.SetTextSize(pcbnew.VECTOR2I(mm(0.8), mm(0.8)))
        f.SetTextThickness(mm(0.12))
    fp.Value().SetVisible(False)


def place_all(board, nets):
    fps = {}

    def add(ref, back, pins, body_dir=None):
        sym, value, fpname, names, desc = D.PARTS[ref]
        lib, name = fpname.split(":")
        fp = load(lib, name)
        board.Add(fp)
        set_ref(fp, ref, value, back)
        place_by_pins(fp, back, pins[0], pins[1], body_dir)
        if back:   # back-side names are printed next to the headers; keep the designators on Fab
            fp.Reference().SetLayer(pcbnew.B_Fab)
        fp.SetFPID(pcbnew.LIB_ID(lib, name))
        try:
            fp.SetField("Description", desc)
        except Exception:
            pass
        set_3d_models.apply(fp)       # header 3D models (design.MODEL3D)
        for p in fp.Pads():
            num = p.GetNumber()
            n = D.NETS[ref].get(int(num)) if num.isdigit() else None   # J7: none at all
            if n:
                p.SetNet(nets[n])
                if ref == "J3" and n == "GND":   # boxed in by tracks on the back: solid, not spokes
                    p.SetLocalZoneConnection(pcbnew.ZONE_CONNECTION_FULL)
            else:   # same name the schematic gives a pin with a no-connect flag
                nc = pcbnew.NETINFO_ITEM(board, "unconnected-(%s-Pin_%s-Pad%s)" % (ref, num, num))
                board.Add(nc)
                p.SetNet(nc)
        fps[ref] = fp
        return fp

    add("J1", False, [D.hw_pin(1), D.hw_pin(2)])
    add("J2", True, [D.tiny_pin("L", 1), D.tiny_pin("L", 2)])
    add("J3", True, [D.tiny_pin("R", 1), D.tiny_pin("R", 2)])
    add("J4", True, [D.lsm_pin(1), D.lsm_pin(2)])
    # JST-XH: pins in a column 9.2 mm in from the left edge so the plug face is flush
    # with the edge; pin 1 (5V) at the top, the body (and the opening) toward the edge.
    jx = 9.2
    jy0 = D.JST_AT_BACK_Y - 3.75
    j5 = add("J5", True, [(jx, jy0), (jx, jy0 + 2.5)], body_dir=(-1, 0))
    bb = j5.GetBoundingBox(False)
    if pcbnew.ToMM(bb.GetCenter().x) - OX > jx:     # mirrored onto the wrong side: run the pins upward
        place_by_pins(j5, True, (jx, jy0 + 7.5), (jx, jy0 + 5.0))
    bb = j5.GetBoundingBox(False)
    assert pcbnew.ToMM(bb.GetCenter().x) - OX < jx, "JST body must face the left edge"
    a, b = pad_xy(j5, 1), pad_xy(j5, 4)
    assert abs(a[0] - b[0]) < 1e-3, "JST pins must run along the edge"
    add("J6", True, [D.prog_pin(1), D.prog_pin(2)])
    add("R1", True, [D.r1_pin(1), D.r1_pin(2)])
    add("J7", True, [D.lsm_pin2(1), D.lsm_pin2(2)])

    # Mounting holes and module outlines (board only, not in the schematic)
    for i, (x, y) in enumerate(D.M3_HOLES, start=1):
        fp = load("hw787_carrier", "MountingHole_3.3mm_M3_HW787")
        board.Add(fp)
        fp.SetReference("H%d" % i)
        fp.SetValue("M3")
        fp.SetPosition(pt(x, y))
    for ref, name, at, size in [("M1", "Outline_Adafruit_ATtiny1616_5690", D.TINY_AT_BACK, D.TINY_SIZE),
                                ("M2", "Outline_Adafruit_LSM6DS3TRC_4503", D.LSM_AT_BACK, D.LSM_SIZE)]:
        fp = load("hw787_carrier", name)
        board.Add(fp)
        fp.SetReference(ref)
        fp.Flip(fp.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
        # Its origin is the module's top-left corner seen from the back -> front-view top-RIGHT corner.
        fp.SetPosition(pt(D.W - at[0], at[1]))
    return fps


# --------------------------------------------------------------------------- router
#
# A grid A* over both copper layers. Each net is grown pin by pin from its first
# pad; a cell is usable if no other net's copper (pads, earlier tracks, vias,
# holes, the board edge) is closer than the clearance plus half the track width.

G = 0.127                         # grid step (5 mil)
NX, NY = int(D.W / G) + 1, int(D.H / G) + 1
BLOCK = 255


class Grid:
    def __init__(self):
        # per layer: owner net index per cell (0 free, BLOCK anything, k net k)
        self.own = [bytearray(NX * NY) for _ in range(2)]

    def mark_disc(self, layer, x, y, r, net):
        i0, i1 = max(0, int((x - r) / G)), min(NX - 1, int((x + r) / G) + 1)
        j0, j1 = max(0, int((y - r) / G)), min(NY - 1, int((y + r) / G) + 1)
        r2 = r * r
        own = self.own[layer]
        for j in range(j0, j1 + 1):
            dy = j * G - y
            for i in range(i0, i1 + 1):
                dx = i * G - x
                if dx * dx + dy * dy <= r2:
                    k = j * NX + i
                    v = own[k]
                    own[k] = net if v in (0, net) else BLOCK

    def mark_rect(self, layer, x0, y0, x1, y1, infl, net):
        i0, i1 = max(0, int((x0 - infl) / G)), min(NX - 1, int((x1 + infl) / G) + 1)
        j0, j1 = max(0, int((y0 - infl) / G)), min(NY - 1, int((y1 + infl) / G) + 1)
        own = self.own[layer]
        for j in range(j0, j1 + 1):
            yy = j * G
            dy = max(y0 - yy, 0, yy - y1)
            for i in range(i0, i1 + 1):
                xx = i * G
                dx = max(x0 - xx, 0, xx - x1)
                if dx * dx + dy * dy <= infl * infl:
                    k = j * NX + i
                    v = own[k]
                    own[k] = net if v in (0, net) else BLOCK

    def mark_segment(self, layer, ax, ay, bx, by, r, net):
        n = max(1, int(math.hypot(bx - ax, by - ay) / (G * 0.5)))
        for s in range(n + 1):
            t = s / n
            self.mark_disc(layer, ax + (bx - ax) * t, ay + (by - ay) * t, r, net)


def route_all(board, fps, nets, netcode):
    """Route every net; returns [(net, [(layer, [(x, y), ...]) or ('via', (x, y))])]."""
    pads = []     # (net name, layer set, shape, geometry)
    for ref, fp in fps.items():
        for p in fp.Pads():
            n = p.GetNetname()
            n = n[1:] if n.startswith("/") else ("" if n.startswith("unconnected") else n)
            bb = p.GetBoundingBox()
            x0, y0 = pcbnew.ToMM(bb.GetX()) - OX, pcbnew.ToMM(bb.GetY()) - OY
            x1, y1 = x0 + pcbnew.ToMM(bb.GetWidth()), y0 + pcbnew.ToMM(bb.GetHeight())
            c = pcbnew.ToMM(p.GetPosition().x) - OX, pcbnew.ToMM(p.GetPosition().y) - OY
            circle = p.GetShape() == pcbnew.PAD_SHAPE_CIRCLE
            pads.append((n, (x0, y0, x1, y1), c, circle))

    holes = [(x, y, D.M3_HOLE_D / 2, KEEPOUT_M3) for (x, y) in D.M3_HOLES]
    holes += [(*D.lsm_hole(i), 1.35, KEEPOUT_M25) for i in range(2)]

    order = ["UPDI_TX", "UPDI", "CONFIRM", "BACK", "PUSH", "ENC_A", "ENC_B", "SDA", "SCL", "+5V", "+3V3", "GND"]
    idx = {n: k + 1 for k, n in enumerate(order)}
    routes = []
    tracks_so_far = []   # (net, layer, ax, ay, bx, by, width) and vias (net, 'via', x, y)

    def build_grid(width):
        g = Grid()
        half = width / 2
        # board edge
        for layer in (0, 1):
            own = g.own[layer]
            e = EDGE_CLEAR + half
            for j in range(NY):
                for i in range(NX):
                    x, y = i * G, j * G
                    if x < e or y < e or x > D.W - e or y > D.H - e:
                        own[j * NX + i] = BLOCK
        for (x, y, r, keep) in holes:
            for layer in (0, 1):
                g.mark_disc(layer, x, y, max(keep, r + CLEAR) + half, BLOCK)
        for (n, (x0, y0, x1, y1), c, circle) in pads:
            k = idx.get(n, BLOCK - 1) if n else BLOCK - 1     # unconnected pads: own private id
            for layer in (0, 1):
                if circle:
                    g.mark_disc(layer, c[0], c[1], (x1 - x0) / 2 + CLEAR + half, k)
                else:
                    g.mark_rect(layer, x0, y0, x1, y1, CLEAR + half, k)
        for t in tracks_so_far:
            if t[1] == "via":
                for layer in (0, 1):
                    g.mark_disc(layer, t[2], t[3], VIA_D / 2 + CLEAR + half, idx[t[0]])
            else:
                net, layer, ax, ay, bx, by, w = t
                g.mark_segment(layer, ax, ay, bx, by, w / 2 + CLEAR + half, idx[net])
        return g

    def cell(x, y):
        return min(NX - 1, max(0, int(round(x / G)))), min(NY - 1, max(0, int(round(y / G))))

    for net in order:
        k = idx[net]
        width = W_PWR if net in POWER else W_SIG
        g = build_grid(width)
        gv = build_grid(VIA_D)    # where a via fits
        net_pads = [c for (n, bb, c, circle) in pads if n == net]
        if len(net_pads) < 2:
            continue
        # connect pads nearest-first to the growing tree
        tree_cells = set()
        sx, sy = cell(*net_pads[0])
        for layer in (0, 1):
            tree_cells.add((layer, sx, sy))
        pad_cells = {cell(*c): c for c in net_pads}
        remaining = net_pads[1:]
        segs = []
        while remaining:
            remaining.sort(key=lambda c: min(math.hypot(c[0] - tx * G, c[1] - ty * G) for (_, tx, ty) in tree_cells))
            start = remaining.pop(0)
            path = astar(g, gv, k, cell(*start), tree_cells)
            if path is None and width > W_SIG:     # squeeze through at signal width
                path = astar(build_grid(W_SIG), gv, k, cell(*start), tree_cells)
            if path is None and net == "GND":       # the GND pour on both sides joins it
                print("  GND pin at (%.2f, %.2f) left to the copper pour" % start)
                continue
            if path is None:
                raise RuntimeError("could not route %s to %s" % (net, start))
            for st in path:
                tree_cells.add(st)
            if len(path) > 0:
                for layer in (0, 1):
                    tree_cells.add((layer,) + cell(*start))
            segs.append((path, start))
            # let later pins of this net join these cells too, and block them for others
            for (a, b) in zip(path, path[1:]):
                if a[0] == b[0]:
                    tracks_so_far.append((net, a[0], a[1] * G, a[2] * G, b[1] * G, b[2] * G, width))
                else:
                    tracks_so_far.append((net, "via", a[1] * G, a[2] * G))
            g = build_grid(width)
            gv = build_grid(VIA_D)
        routes.append((net, width, segs, pad_cells))
        print("routed %-8s %d connection(s)" % (net, len(segs)))

    # GND stitching vias join the front and back pours wherever a via fits.
    gv = build_grid(VIA_D + 0.6)
    k = idx["GND"]
    stitch = []
    step = 3.0
    y = 2.0
    while y < D.H - 1.5:
        x = 2.0
        while x < D.W - 1.5:
            i, j = cell(x, y)
            if all(gv.own[layer][j * NX + i] in (0, k) for layer in (0, 1)):
                stitch.append((i, j))
            x += step
        y += step
    routes.append(("GND", W_PWR, [([(0, i, j), (1, i, j)], None) for (i, j) in stitch], {}))
    print("GND stitching vias: %d" % len(stitch))
    return routes


def astar(g, gv, k, start, targets):
    """A* from `start` (i, j, either layer) to any cell in `targets`."""
    sx, sy = start
    ti0 = min(t[1] for t in targets)
    ti1 = max(t[1] for t in targets)
    tj0 = min(t[2] for t in targets)
    tj1 = max(t[2] for t in targets)

    def h(i, j):   # octile distance to the targets' bounding box (never overestimates)
        dx = max(ti0 - i, 0, i - ti1)
        dy = max(tj0 - j, 0, j - tj1)
        return max(dx, dy) + 0.414 * min(dx, dy)
    own = g.own
    viao = gv.own
    openq = []
    best = {}
    came = {}
    for layer in (0, 1):
        s = (layer, sx, sy)
        best[s] = 0.0
        heapq.heappush(openq, (h(sx, sy), 0.0, s))
    moves = [(1, 0, 1.0), (-1, 0, 1.0), (0, 1, 1.0), (0, -1, 1.0),
             (1, 1, 1.414), (1, -1, 1.414), (-1, 1, 1.414), (-1, -1, 1.414)]
    VIA_COST = 25.0
    LAYER_BIAS = (0.0, 0.15)     # slight preference for the front layer
    tset = targets
    expanded = 0
    while openq:
        f, gc, s = heapq.heappop(openq)
        if gc > best.get(s, 1e18) + 1e-9:
            continue
        layer, i, j = s
        if s in tset and (i, j) != (sx, sy):
            path = [s]
            while path[-1] in came:
                path.append(came[path[-1]])
            return path[::-1]
        expanded += 1
        if expanded > 400000:
            return None
        for (di, dj, c) in moves:
            ni, nj = i + di, j + dj
            if not (0 <= ni < NX and 0 <= nj < NY):
                continue
            v = own[layer][nj * NX + ni]
            if v not in (0, k):
                continue
            if di and dj:   # no corner cutting between two blocked cells
                if own[layer][j * NX + ni] not in (0, k) or own[layer][nj * NX + i] not in (0, k):
                    continue
            ns = (layer, ni, nj)
            ng = gc + c + LAYER_BIAS[layer]
            if ng < best.get(ns, 1e18):
                best[ns] = ng
                came[ns] = s
                heapq.heappush(openq, (ng + h(ni, nj), ng, ns))
        # via
        if viao[0][j * NX + i] in (0, k) and viao[1][j * NX + i] in (0, k):
            ns = (1 - layer, i, j)
            ng = gc + VIA_COST
            if ng < best.get(ns, 1e18):
                best[ns] = ng
                came[ns] = s
                heapq.heappush(openq, (ng + h(i, j), ng, ns))
    return None


def simplify(path):
    """Grid path -> list of runs [(layer, [points])] and vias, merging straight steps."""
    out = []
    run = [path[0]]
    for a, b in zip(path, path[1:]):
        if a[0] != b[0]:
            out.append(("run", run))
            out.append(("via", b))
            run = [b]
        else:
            run.append(b)
    out.append(("run", run))
    result = []
    for kind, item in out:
        if kind == "via":
            result.append(("via", item))
            continue
        pts = item
        if len(pts) < 2:
            result.append(("run", pts))
            continue
        keep = [pts[0]]
        for p, q, r in zip(pts, pts[1:], pts[2:]):
            d1 = (q[1] - p[1], q[2] - p[2])
            d2 = (r[1] - q[1], r[2] - q[2])
            if d1 != d2:
                keep.append(q)
        keep.append(pts[-1])
        result.append(("run", keep))
    return result


def add_tracks(board, routes, netcode, fps):
    layers = (pcbnew.F_Cu, pcbnew.B_Cu)
    count = 0
    for net, width, segs, pad_cells in routes:
        ni = netcode[net]
        for path, start in segs:
            parts = simplify(path)
            for n_part, (kind, item) in enumerate(parts):
                if kind == "via":
                    v = pcbnew.PCB_VIA(board)
                    v.SetPosition(pt(item[1] * G, item[2] * G))
                    v.SetWidth(mm(VIA_D))
                    v.SetDrill(mm(VIA_DRILL))
                    v.SetNetCode(ni)
                    board.Add(v)
                    continue
                pts = [(p[0], p[1] * G, p[2] * G) for p in item]
                # snap run ends that sit on a pad cell to the exact pad centre
                for idx_end in (0, len(pts) - 1):
                    c = pad_cells.get((item[idx_end][1], item[idx_end][2]))
                    if c:
                        pts[idx_end] = (pts[idx_end][0], c[0], c[1])
                for a, b in zip(pts, pts[1:]):
                    if abs(a[1] - b[1]) < 1e-6 and abs(a[2] - b[2]) < 1e-6:
                        continue
                    t = pcbnew.PCB_TRACK(board)
                    t.SetStart(pt(a[1], a[2]))
                    t.SetEnd(pt(b[1], b[2]))
                    t.SetWidth(mm(width))
                    t.SetLayer(layers[a[0]])
                    t.SetNetCode(ni)
                    board.Add(t)
                    count += 1
    return count


# ------------------------------------------------------------------------- the rest

def outline(board):
    corners = [(0, 0), (D.W, 0), (D.W, D.H), (0, D.H)]
    for a, b in zip(corners, corners[1:] + corners[:1]):
        s = pcbnew.PCB_SHAPE(board)
        s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetStart(pt(*a))
        s.SetEnd(pt(*b))
        s.SetLayer(pcbnew.Edge_Cuts)
        s.SetWidth(mm(0.1))
        board.Add(s)


def zone(board, netcode, layer, name, priority=0):
    z = pcbnew.ZONE(board)
    z.SetLayer(layer)
    z.SetNetCode(netcode)
    z.SetZoneName(name)
    z.SetAssignedPriority(priority)
    z.SetLocalClearance(mm(0.3))
    z.SetMinThickness(mm(0.25))
    z.SetThermalReliefGap(mm(0.4))
    z.SetThermalReliefSpokeWidth(mm(0.5))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
    z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    ol = z.Outline()
    ol.NewOutline()
    for (x, y) in [(0, 0), (D.W, 0), (D.W, D.H), (0, D.H)]:
        ol.Append(mm(OX + x), mm(OY + y))
    board.Add(z)
    return z


def keepout(board, x, y, r, name):
    z = pcbnew.ZONE(board)
    z.SetIsRuleArea(True)
    z.SetDoNotAllowTracks(True)
    z.SetDoNotAllowVias(True)
    z.SetDoNotAllowZoneFills(True)
    z.SetDoNotAllowPads(False)
    z.SetDoNotAllowFootprints(False)
    ls = pcbnew.LSET()
    ls.AddLayer(pcbnew.F_Cu)
    ls.AddLayer(pcbnew.B_Cu)
    z.SetLayerSet(ls)
    z.SetZoneName(name)
    ol = z.Outline()
    ol.NewOutline()
    for k in range(32):
        a = 2 * math.pi * k / 32
        ol.Append(mm(OX + x + r * math.cos(a)), mm(OY + y + r * math.sin(a)))
    board.Add(z)


def board_text(board, txt, x, y, layer, size=1.0, mirror=False, angle=0):
    t = pcbnew.PCB_TEXT(board)
    t.SetText(txt)
    t.SetPosition(pt(x, y))
    t.SetLayer(layer)
    t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size)))
    t.SetTextThickness(mm(max(0.12, size * 0.15)))
    if mirror:
        t.SetMirrored(True)
    if angle:
        t.SetTextAngleDegrees(angle)
    board.Add(t)


def silk(board, fps):
    F, B = pcbnew.F_SilkS, pcbnew.B_SilkS
    board_text(board, "GAUGEMANCY PANEL CARRIER rev1", 33.5, 31.5, F, 1.0)
    board_text(board, "HW-787AB here, screen out", 29.3, 15.6, F, 0.8)
    for k, name in enumerate(D.HW_HEADER, start=1):
        x, y = D.hw_pin(k)
        board_text(board, name, x, y + 3.6, F, 0.8, angle=90)
    # back side labels (mirrored so they read from the back)
    board_text(board, "GAUGEMANCY rev1  2026-12", 33.5, 33.6, B, 0.8, True)
    jx, jy = pcbnew.ToMM(fps["J5"].GetPosition().x) - OX, pcbnew.ToMM(fps["J5"].GetPosition().y) - OY
    for k, name in enumerate(D.PARTS["J5"][3], start=1):
        x, y = pad_xy(fps["J5"], k)
        board_text(board, name, x + 3.2, y, B, 0.8, True)
    board_text(board, "to Pi", 4.6, 10.4, B, 0.9, True)
    p1, p2 = D.prog_pin(1), D.prog_pin(2)
    board_text(board, "RX", p1[0], p1[1] - 2.0, B, 0.8, True)
    board_text(board, "TX", p2[0], p2[1] - 2.0, B, 0.8, True)
    r1, r2 = D.r1_pin(1), D.r1_pin(2)
    board_text(board, "R1 2.2k", r2[0] - 4.3, r2[1], B, 0.8, True)


def main():
    lib_fps = build_library()
    board = pcbnew.BOARD()
    ds = board.GetDesignSettings()
    ds.m_TrackMinWidth = mm(0.2)
    ds.m_ViasMinSize = mm(0.6)
    ds.m_MinClearance = mm(CLEAR)
    ds.SetCopperLayerCount(2)
    ds.SetBoardThickness(mm(1.6))
    try:
        nc = ds.m_NetSettings.GetDefaultNetclass()
        nc.SetClearance(mm(CLEAR))
        nc.SetTrackWidth(mm(W_SIG))
        nc.SetViaDiameter(mm(VIA_D))
        nc.SetViaDrill(mm(VIA_DRILL))
    except Exception as e:   # older/newer API: the defaults are close enough
        print("net class defaults not set:", e)

    names = sorted({n for part in D.NETS.values() for n in part.values()})
    nets = {"": board.GetNetInfo().GetNetItem(0)}
    netcode = {}
    for n in names:
        ni = pcbnew.NETINFO_ITEM(board, "/" + n)     # local labels on the root sheet
        board.Add(ni)
        nets[n] = ni
    if nets[""] is None:
        nets[""] = pcbnew.NETINFO_ITEM(board, "")
    for n in names:
        netcode[n] = nets[n].GetNetCode()

    outline(board)
    fps = place_all(board, nets)
    n_tracks = 0
    if "--own-router" in sys.argv:   # fallback without Java: the grid router in this file
        routes = route_all(board, fps, nets, netcode)
        n_tracks = add_tracks(board, routes, netcode, fps)
    for i, (x, y) in enumerate(D.M3_HOLES):
        keepout(board, x, y, KEEPOUT_M3, "M3 spacer %d" % (i + 1))
    for i in range(2):
        keepout(board, *D.lsm_hole(i), KEEPOUT_M25, "M2.5 standoff %d" % (i + 1))
    if "--own-router" in sys.argv:
        zone(board, netcode["GND"], pcbnew.F_Cu, "GND front")
        zone(board, netcode["GND"], pcbnew.B_Cu, "GND back")
    # (with FreeRouting the pours are added by finish_board.py, after GND is routed as a track)
    silk(board, fps)
    if "--own-router" not in sys.argv:
        path = os.path.join(HERE, NAME + ".kicad_pcb")
        board.SetFileName(path)
        pcbnew.SaveBoard(path, board)
        print("wrote %s (placed, not routed: run FreeRouting, then tools/finish_board.py)" % path)
        return
    filler = pcbnew.ZONE_FILLER(board)
    filler.Fill(board.Zones())
    # Keep only the stitching vias that land in GND copper on both sides.
    gnd = netcode["GND"]
    gzones = [z for z in board.Zones() if z.GetNetCode() == gnd and not z.GetIsRuleArea()]
    removed = 0
    for v in list(board.GetTracks()):
        if v.GetClass() != "PCB_VIA" or v.GetNetCode() != gnd:
            continue
        pos = v.GetPosition()
        hit = [any(z.HitTestFilledArea(layer, pos) for z in gzones if z.GetLayer() == layer)
               for layer in (pcbnew.F_Cu, pcbnew.B_Cu)]
        if not all(hit):
            board.Remove(v)
            removed += 1
    filler.Fill(board.Zones())
    print("stitching vias removed (not in both pours): %d" % removed)
    path = os.path.join(HERE, NAME + ".kicad_pcb")
    board.SetFileName(path)
    pcbnew.SaveBoard(path, board)
    print("wrote %s: %d tracks" % (path, n_tracks))


if __name__ == "__main__":
    main()
