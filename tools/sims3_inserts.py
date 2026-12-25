#!/usr/bin/env python3
"""Sims3-NX: this game's edits of the generated code. Run after rexglue codegen, before tools/post_codegen.py.

sub_88F5CD18 (a D3D worker) walks a job list and calls each job's callback. Creating a Sim reached a job with no callback, and
the indirect call to 0 ended the game. The job is reported by sims3_NullWorkerJob (app/src/deko3d_graphics.cpp) and skipped.

The jump tables codegen reads past their end (sub_88D79700, sub_88DF10A0; tools/switch_proof.py in the first port shows the cases
cannot be reached) leave REX_FATAL("Unresolved ...") markers there. A marker in any other function is a split routine: stop."""
import glob, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GEN = os.path.join(ROOT, "app", "generated")
LR = "0x88F5CEB8"
UNREACHABLE = {"sub_88D79700", "sub_88DF10A0"}
WORKER = "DEFINE_REX_FUNC(sub_88F5CD18)"
# elide_lr_stores leaves the link register's line out: then the worker's only indirect call is the one.
CALL_NO_LR = re.compile(r"\t(REX_CALL_INDIRECT_FUNC)()\(((?:ctx\.)?ctr)\.u32\);(\r?\n)")
CALL = re.compile(r"((?:ctx\.)?lr) = " + LR + r";(\r?\n)\tREX_CALL_INDIRECT_FUNC\(((?:ctx\.)?ctr)\.u32\);")
FIELDS = "16, 20, 24, 28, 32, 36, 56, 60, 72, 76, 104, 356, 360, 364"
DECLARATION = ('extern "C" void sims3_NullWorkerJob(uint32_t device, uint32_t worker, '
               'const uint32_t* fields, const uint32_t* stream);\n')
guards, bad, known = 0, [], 0
for path in sorted(glob.glob(os.path.join(GEN, "renut_recomp.*.cpp"))):
    text = open(path, encoding="utf-8", newline="").read()
    if 'REX_FATAL("Unresolved' in text:
        for part in re.split(r"(?m)^(?=DEFINE_REX_FUNC\()", text):
            n = part.count('REX_FATAL("Unresolved')
            if n:
                name = re.match(r"DEFINE_REX_FUNC\((\w+)\)", part).group(1)
                known += n
                if name not in UNREACHABLE:
                    bad.append(name)
    if WORKER not in text:
        continue
    if "sims3_NullWorkerJob" in text:
        guards += 1
        continue

    first = text.index(WORKER)
    last = text.find("\nDEFINE_REX_FUNC(", first)
    body = text[first:last if last > 0 else len(text)]

    def guard(m):
        r31 = "r31" if "PPCRegister r31{};" in body else "ctx.r31"
        r30 = "r30" if "PPCRegister r30{};" in body else "ctx.r30"
        lines = [
            *([f"{m.group(1)} = {LR};"] if with_lr else []), f"\tif ({m.group(3)}.u32) {{", f"\t\tREX_CALL_INDIRECT_FUNC({m.group(3)}.u32);", "\t} else {",
            "\t\tstatic const uint32_t offsets[14] = {" + FIELDS + "};", "\t\tuint32_t fields[14], stream[24];",
            f"\t\tfor (int i = 0; i < 14; ++i) fields[i] = REX_LOAD_U32({r31}.u32 + offsets[i]);",
            "\t\tconst uint32_t start = fields[9];",
            "\t\tfor (int i = 0; i < 24; ++i) stream[i] = start ? REX_LOAD_U32(start + i * 4) : 0;",
            f"\t\tsims3_NullWorkerJob({r31}.u32, {r30}.u32, fields, stream);", "\t}"]
        return m.group(2).join(lines) if with_lr else m.group(4).join(lines) + m.group(4)

    with_lr = LR in body
    new_body, n = (CALL if with_lr else CALL_NO_LR).subn(guard, body)
    new = text[:first] + new_body + text[first + len(body):]
    if n:
        new = re.sub(r"(?m)^#include [^\n]*\n", lambda m: m.group(0) + DECLARATION, new, count=1)
        open(path, "w", encoding="utf-8", newline="").write(new)
        guards += n
print(f"sims3_inserts: null job guards {guards}, unreachable-branch markers {known}, in other functions {sorted(set(bad))}")
if guards != 1 or bad:
    sys.exit("sims3_inserts: expected one guard and no marker outside the two known functions")
