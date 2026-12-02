"""Give the carrier's header footprints the 3D models and descriptions in design.py.

The footprints stay the PinSocket ones (identical pads and holes); only the 3D models
change, so the copper, the Gerbers and the routing are untouched. build_board.py calls
apply() for a fresh board; run this file on its own to update the routed board in place:

    $PY tools/set_3d_models.py
"""
import os
import sys

import pcbnew

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import design as D  # noqa: E402


def apply(fp):
    ref = fp.GetReference()
    if ref in D.PARTS:
        try:
            fp.SetField("Description", D.PARTS[ref][4])
        except Exception:
            pass
    if ref not in D.MODEL3D:
        return
    path, rot, off = D.MODEL3D[ref]
    models = fp.Models()
    models.clear()
    m = pcbnew.FP_3DMODEL()
    m.m_Filename = path
    m.m_Rotation = pcbnew.VECTOR3D(*rot)
    m.m_Offset = pcbnew.VECTOR3D(*off)
    m.m_Scale = pcbnew.VECTOR3D(1, 1, 1)
    models.push_back(m)


if __name__ == "__main__":
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    path = os.path.join(here, "hw787_carrier.kicad_pcb")
    board = pcbnew.LoadBoard(path)
    for fp in board.Footprints():
        apply(fp)
    pcbnew.SaveBoard(path, board)
    print("3D models set:", ", ".join(sorted(D.MODEL3D)))
