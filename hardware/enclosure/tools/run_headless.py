"""Run one of the blender/*.py scripts inside a background Blender and print its `result` as JSON.
usage: Blender -b <file.blend> --python tools/run_headless.py -- <script.py> [--save]"""
import json, sys
import bpy
args = sys.argv[sys.argv.index("--") + 1:]
ns = {"__name__": "__main__", "result": {}}
exec(compile(open(args[0]).read(), args[0], "exec"), ns)
print("@@RESULT@@" + json.dumps(ns.get("result", {}), default=repr))
if "--save" in args:
    bpy.ops.wm.save_mainfile()
