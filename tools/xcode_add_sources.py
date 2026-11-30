#!/usr/bin/env python3
"""Add source files under src/ to Gaugemancy.xcodeproj (the project lists every file).

    tools/xcode_add_sources.py src/core/NewThing.cpp src/core/NewThing.h ...

Each file goes into the Xcode group of its folder (found through a file that
is already in the project in the same folder, or the parent folder for a new
sub-folder: the reference then carries the sub-path, e.g. "i2c/I2cBus.cpp").
.cpp files are also added to the app target's Sources phase. Files already in
the project are skipped. Regenerating the project with the openFrameworks
project generator does the same, but rewrites the whole file.
"""
import os
import re
import sys
import uuid

PROJECT = os.path.join(os.path.dirname(__file__), "..", "Gaugemancy.xcodeproj", "project.pbxproj")


def new_id():
    return '"' + str(uuid.uuid4()).upper() + '"'


def main(paths):
    text = open(PROJECT).read()
    for path in paths:
        name = os.path.basename(path)
        folder = os.path.dirname(path)
        sub = ""
        # A file of the same folder that is already referenced finds the group.
        group_dir = folder
        while True:
            siblings = [f for f in os.listdir(group_dir) if f != name and re.search(r"\bpath = " + re.escape(f) + ";", text)]
            if siblings:
                break
            sub = os.path.join(os.path.basename(group_dir), sub) if sub else os.path.basename(group_dir)
            group_dir = os.path.dirname(group_dir)
        ref_path = os.path.join(sub, name) if sub else name
        if re.search(r"path = \"?" + re.escape(ref_path) + r"\"?;", text):
            print("already in the project:", path)
            continue
        sibling = siblings[0]
        sibling_ref = re.search(r'("[0-9A-F-]+") /\* ' + re.escape(sibling) + r' \*/ = \{isa = PBXFileReference', text).group(1)
        file_ref = new_id()
        kind = "sourcecode.cpp.cpp" if name.endswith(".cpp") else "sourcecode.cpp.h"
        quoted = '"' + ref_path + '"' if "/" in ref_path else ref_path
        ref_line = (f'\t\t{file_ref} /* {name} */ = {{isa = PBXFileReference; fileEncoding = 4; '
                    f'lastKnownFileType = {kind}; name = {name}; path = {quoted}; sourceTree = "<group>"; }};\n')
        text = text.replace("/* Begin PBXFileReference section */\n", "/* Begin PBXFileReference section */\n" + ref_line, 1)
        # Group: the children list that holds the sibling.
        child = f"\t\t\t\t{sibling_ref} /* {sibling} */,\n"
        text = text.replace(child, child + f"\t\t\t\t{file_ref} /* {name} */,\n", 1)
        if name.endswith(".cpp"):
            build = new_id()
            build_line = f"\t\t{build} /* {name} in Sources */ = {{isa = PBXBuildFile; fileRef = {file_ref} /* {name} */; }};\n"
            text = text.replace("/* Begin PBXBuildFile section */\n", "/* Begin PBXBuildFile section */\n" + build_line, 1)
            # Sources phase: next to the sibling's .cpp (or any app source).
            anchor = re.search(r"\t\t\t\t\"[0-9A-F-]+\" /\* (Instrument|SensorSource|MotionProcessor)\.cpp in Sources \*/,\n", text)
            text = text[:anchor.end()] + f"\t\t\t\t{build} /* {name} in Sources */,\n" + text[anchor.end():]
        print("added", path, "as", ref_path)
    open(PROJECT, "w").write(text)


if __name__ == "__main__":
    main(sys.argv[1:])
