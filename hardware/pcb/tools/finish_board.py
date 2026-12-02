#!/usr/bin/env python3
"""After FreeRouting: add GND stitching vias wherever one fits clear of other
copper, fill both GND pours, drop any via that does not land in GND copper on
both sides, refill and save. Run with KiCad's Python:

    $PY tools/finish_board.py
"""
import os
import sys

import pcbnew

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_board as B  # noqa: E402
import design as D  # noqa: E402

VIA_D, VIA_DRILL = 0.8, 0.4      # Power net class via
STEP = 4.5


def main():
    path = os.path.join(B.HERE, B.NAME + ".kicad_pcb")
    board = pcbnew.LoadBoard(path)
    gnd = board.FindNet("/GND").GetNetCode()
    # GND pours on both sides (FreeRouting routed GND as tracks first, so every pin is joined)
    if not any(z.GetNetCode() == gnd and not z.GetIsRuleArea() for z in board.Zones()):
        B.zone(board, gnd, pcbnew.F_Cu, "GND front")
        B.zone(board, gnd, pcbnew.B_Cu, "GND back")
    # The ATtiny's GND pin (J3 pin 3) is boxed in by tracks on the back: solid, not spokes.
    # Set here too, because the FreeRouting import does not keep pad zone settings.
    # (found by position: iterating footprints here confuses KiCad 10's SWIG later on)
    full_at = D.tiny_pin("R", D.TINY_ROW_R.index("GND") + 1)
    # Pad boxes first: in KiCad 10's Python, footprint lists read after a board.Remove()
    # can come back as untyped objects.
    pad_boxes = []
    for p in board.GetPads():
        bb = p.GetBoundingBox()
        x0, y0 = pcbnew.ToMM(bb.GetX()) - B.OX, pcbnew.ToMM(bb.GetY()) - B.OY
        c = p.GetPosition()
        if p.GetNetCode() == gnd and abs(pcbnew.ToMM(c.x) - B.OX - full_at[0]) < 0.01 \
                and abs(pcbnew.ToMM(c.y) - B.OY - full_at[1]) < 0.01:
            p.SetLocalZoneConnection(pcbnew.ZONE_CONNECTION_FULL)
        pad_boxes.append((x0, y0, x0 + pcbnew.ToMM(bb.GetWidth()), y0 + pcbnew.ToMM(bb.GetHeight()),
                          p.GetNetCode() == gnd))
    # Read every track and via into plain tuples BEFORE removing anything: in KiCad 10's
    # Python, objects read after a board.Remove() come back untyped.
    ends = set()
    geo = []          # ("via", is_gnd, x, y, d) / ("track", is_gnd, layer, ax, ay, bx, by, w)
    stale = []        # earlier stitching vias: GND vias with no track ending on them
    tracks = list(board.GetTracks())
    for t in tracks:
        if t.GetClass() == "PCB_TRACK":
            ends.add((t.GetStart().x, t.GetStart().y))
            ends.add((t.GetEnd().x, t.GetEnd().y))
    for t in tracks:
        is_gnd = t.GetNetCode() == gnd
        if t.GetClass() == "PCB_VIA":
            c = t.GetPosition()
            if is_gnd and (c.x, c.y) not in ends:
                stale.append(t)
                continue
            geo.append(("via", is_gnd, pcbnew.ToMM(c.x) - B.OX, pcbnew.ToMM(c.y) - B.OY,
                        pcbnew.ToMM(t.GetWidth(pcbnew.F_Cu))))
        else:
            a, b = t.GetStart(), t.GetEnd()
            geo.append(("track", is_gnd, t.GetLayer(), pcbnew.ToMM(a.x) - B.OX, pcbnew.ToMM(a.y) - B.OY,
                        pcbnew.ToMM(b.x) - B.OX, pcbnew.ToMM(b.y) - B.OY, pcbnew.ToMM(t.GetWidth())))
    for v in stale:
        board.Remove(v)

    # occupancy grid of everything that is not GND, inflated for a via
    g = B.Grid()
    infl = B.CLEAR + VIA_D / 2
    GND_ID, OTHER = 1, B.BLOCK
    for layer in (0, 1):
        own = g.own[layer]
        e = B.EDGE_CLEAR + VIA_D / 2
        for j in range(B.NY):
            for i in range(B.NX):
                x, y = i * B.G, j * B.G
                if x < e or y < e or x > D.W - e or y > D.H - e:
                    own[j * B.NX + i] = OTHER
    holes = [(x, y, B.KEEPOUT_M3) for (x, y) in D.M3_HOLES] + [(*D.lsm_hole(i), B.KEEPOUT_M25) for i in range(2)]
    for (x, y, r) in holes:
        for layer in (0, 1):
            g.mark_disc(layer, x, y, r + VIA_D / 2, OTHER)
    for (x0, y0, x1, y1, is_gnd) in pad_boxes:
        k = GND_ID if is_gnd else OTHER
        for layer in (0, 1):
            g.mark_rect(layer, x0, y0, x1, y1, infl + 0.1, k)
    layer_of = {pcbnew.F_Cu: 0, pcbnew.B_Cu: 1}
    for item in geo:
        k = GND_ID if item[1] else OTHER
        if item[0] == "via":
            _, _, x, y, d = item
            for layer in (0, 1):
                g.mark_disc(layer, x, y, d / 2 + infl + 0.6, k)
        else:
            _, _, layer, ax, ay, bx, by, w = item
            g.mark_segment(layer_of[layer], ax, ay, bx, by, w / 2 + infl, k)

    added = []
    y = 2.0
    while y < D.H - 1.5:
        x = 2.0
        while x < D.W - 1.5:
            i, j = int(round(x / B.G)), int(round(y / B.G))
            if all(g.own[layer][j * B.NX + i] in (0, GND_ID) for layer in (0, 1)):
                v = pcbnew.PCB_VIA(board)
                v.SetPosition(B.pt(i * B.G, j * B.G))
                v.SetWidth(B.mm(VIA_D))
                v.SetDrill(B.mm(VIA_DRILL))
                v.SetNetCode(gnd)
                board.Add(v)
                added.append(v)
            x += STEP
        y += STEP

    filler = pcbnew.ZONE_FILLER(board)
    filler.Fill(board.Zones())
    gzones = [z for z in board.Zones() if z.GetNetCode() == gnd and not z.GetIsRuleArea()]
    removed = 0
    for v in added:
        pos = v.GetPosition()
        ok = all(any(z.HitTestFilledArea(layer, pos) for z in gzones if z.GetLayer() == layer)
                 for layer in (pcbnew.F_Cu, pcbnew.B_Cu))
        if not ok:
            board.Remove(v)
            removed += 1
    filler.Fill(board.Zones())
    pcbnew.SaveBoard(path, board)
    print("stitching vias: %d placed, %d removed (not in both pours)" % (len(added) - removed, removed))


if __name__ == "__main__":
    main()
