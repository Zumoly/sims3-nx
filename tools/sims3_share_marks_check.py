"""sims3-nx (2026-12-25): the functions marked `share_registers = true` in app/perf_overrides.toml must not have a save helper of their own.

The mark leaves out the function's `bl __savegprlr_N` / `b __restgprlr_N`: right for a split piece that works in its parent's registers, wrong
for a whole function, which then destroys its caller's r14-r31 (27 such marks crashed the game's run-time shader compiler).
Reads the generated code (raw or after post_codegen.py).   python tools/sims3_share_marks_check.py [MARKS.toml]   exit code 1 when it finds one"""
import glob
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "app")
marks = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "perf_overrides.toml")
SAVE = range(0x88F12D40, 0x88F12D90, 4)  # Sims3.xex: __savegprlr_14 .. __savegprlr_31 (the restore half starts at 0x88F12D90)
want = set(re.findall(r'^"0x([0-9A-Fa-f]{8})" = \{ share_registers = true', open(marks, encoding="utf-8").read(), re.M))
seen, bad = set(), []
for path in glob.glob(os.path.join(ROOT, "generated", "renut_recomp.*.cpp")):
    name = None
    for line in open(path, encoding="utf-8", errors="replace"):
        m = re.match(r"DEFINE_REX_FUNC\(sub_([0-9A-F]{8})\)", line)
        if m:
            name = m[1] if m[1] in want else None
            seen.add(m[1]) if name else None
        elif name:
            m = re.match(r"\s*// (\w+) (?:0x([0-9a-f]{8})$)?", line)
            if m and m[1] == "bl" and m[2] and int(m[2], 16) in SAVE:
                bad.append(name)
            if m and m[1] != "mflr":  # the helper's call is the second instruction, right behind mflr r12
                name = None
print(f"share_registers marks: {len(want)}, found in the generated code: {len(seen)}, with a save helper of their own: {len(bad)}")
if bad:
    print("  take these out of", os.path.basename(marks) + ":", " ".join(sorted(bad)))
sys.exit(1 if bad else 0)
