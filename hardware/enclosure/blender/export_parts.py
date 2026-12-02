"""Export the v3 printed parts as binary STL (mm, print orientation), the perspex window and the
aluminium drilling template as 1:1 SVG. Run on the saved model:

    Blender -b blend/i2c_enclosure_v3.blend --python blender/export_parts.py
"""
import json
import math
import os
import struct

import bmesh
import bpy
from mathutils import Matrix

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(HERE, "stl")
os.makedirs(OUT, exist_ok=True)


def write_stl(obj, path, flip=False):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.triangulate(bm, faces=bm.faces[:], quad_method='BEAUTY', ngon_method='EAR_CLIP')
    bm.transform(obj.matrix_world)
    if flip:   # the shell prints face-down: rotate 180 degrees about X
        bm.transform(Matrix.Rotation(math.pi, 4, 'X'))
    zmin = min(v.co.z for v in bm.verts)
    xmin = min(v.co.x for v in bm.verts)
    ymin = min(v.co.y for v in bm.verts)
    for v in bm.verts:
        v.co.x -= xmin
        v.co.y -= ymin
        v.co.z -= zmin
    bm.normal_update()
    with open(path, "wb") as f:
        f.write(b"Gaugemancy panel enclosure v3".ljust(80, b" "))
        f.write(struct.pack("<I", len(bm.faces)))
        for fc in bm.faces:
            n = fc.normal
            f.write(struct.pack("<3f", n.x, n.y, n.z))
            for v in fc.verts:
                f.write(struct.pack("<3f", v.co.x, v.co.y, v.co.z))
            f.write(b"\0\0")
    nonman = sum(1 for e in bm.edges if not e.is_manifold)
    dims = [round(max(v.co[i] for v in bm.verts), 2) for i in range(3)]
    tris = len(bm.faces)
    bm.free()
    return {"file": os.path.basename(path), "tris": tris, "non_manifold_edges": nonman, "size_mm": dims}


res = {
    "Shell": write_stl(bpy.data.objects["Shell"], os.path.join(OUT, "panel_v3_shell_print_face_down.stl"), flip=True),
    "Base": write_stl(bpy.data.objects["Base"], os.path.join(OUT, "panel_v3_base.stl")),
}

# Perspex window: 1:1 SVG, red hairline = cut
p = bpy.data.objects["Perspex_1mm"]
xs = [v.co.x for v in p.data.vertices]
ys = [v.co.y for v in p.data.vertices]
w, h = max(xs) - min(xs), max(ys) - min(ys)
with open(os.path.join(OUT, "perspex_window_1mm.svg"), "w") as f:
    f.write(f'''<svg xmlns="http://www.w3.org/2000/svg" width="{w + 4:.2f}mm" height="{h + 4:.2f}mm" viewBox="0 0 {w + 4:.2f} {h + 4:.2f}">
  <!-- HW-787AB window: 1 mm clear perspex, cut line = red hairline -->
  <rect x="2" y="2" width="{w:.2f}" height="{h:.2f}" rx="1" ry="1" fill="none" stroke="#ff0000" stroke-width="0.01"/>
</svg>
''')
res["Perspex"] = {"size_mm": [round(w, 2), round(h, 2)]}

# Aluminium drilling template: base outline + the 2 mounting holes (+ the JST cable side), 1:1
base = bpy.data.objects["Base"]
bx = [v.co.x for v in base.data.vertices]
by = [-v.co.y for v in base.data.vertices]
x0, x1, y0, y1 = min(bx), max(bx), min(by), max(by)
shell = bpy.data.objects["Shell"]
sx = [v.co.x for v in shell.data.vertices]
sy = [-v.co.y for v in shell.data.vertices]
X0, X1, Y0, Y1 = min(sx), max(sx), min(sy), max(sy)
mounts = [(22.0, 17.5), (46.0, 17.5)]
m = 5.0
W, H = X1 - X0 + 2 * m, Y1 - Y0 + 2 * m


def tx(x):
    return x - X0 + m


def ty(y):
    return y - Y0 + m


holes = "\n".join(f'  <circle cx="{tx(x):.2f}" cy="{ty(y):.2f}" r="1.6" fill="none" stroke="#000" stroke-width="0.2"/>\n'
                  f'  <path d="M{tx(x) - 3:.2f},{ty(y):.2f} H{tx(x) + 3:.2f} M{tx(x):.2f},{ty(y) - 3:.2f} V{ty(y) + 3:.2f}" stroke="#000" stroke-width="0.1"/>'
                  for x, y in mounts)
with open(os.path.join(OUT, "aluminium_drill_template.svg"), "w") as f:
    f.write(f'''<svg xmlns="http://www.w3.org/2000/svg" width="{W:.2f}mm" height="{H:.2f}mm" viewBox="0 0 {W:.2f} {H:.2f}">
  <!-- Print at 100 %. Case outline (front view) and the 2 base mounting holes: drill 2.5 and tap M3, or 3.4 clear. -->
  <rect x="{m:.2f}" y="{m:.2f}" width="{X1 - X0:.2f}" height="{Y1 - Y0:.2f}" rx="3" fill="none" stroke="#000" stroke-width="0.2"/>
  <rect x="{tx(x0):.2f}" y="{ty(y0):.2f}" width="{x1 - x0:.2f}" height="{y1 - y0:.2f}" rx="0.8" fill="none" stroke="#888" stroke-width="0.1" stroke-dasharray="1,1"/>
{holes}
  <text x="{m:.2f}" y="{H - 1.2:.2f}" font-size="2.4" font-family="sans-serif">Gaugemancy panel v3 - JST cable on the LEFT - 10 mm check: </text>
  <path d="M{W - m - 10:.2f},{H - 2:.2f} h10" stroke="#000" stroke-width="0.3"/>
</svg>
''')
res["drill_template"] = {"mounts": mounts}
bpy.ops.wm.save_mainfile()
print("@@RESULT@@" + json.dumps(res))
