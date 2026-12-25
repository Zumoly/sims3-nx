#!/bin/bash
# A clean code generation, the Sims 3 inserts, the check of the register marks, then every post-codegen pass (over an hour).
# Needs app/assets (default.xex, Sims3.xex, Sims3.xexp) and the generator (tools\build_host.bat). Run it from Git Bash; PYTHON names another
# Python. Logs: out/codegen.log, out/post_codegen.log.
cd "$(dirname "$0")/../app" || exit 1
PYTHON=${PYTHON:-python}
mkdir -p ../out
export REXGLUE_DUMP_IMAGE="$(cd ../out && (pwd -W 2>/dev/null || pwd))/renut_image.bin" RENUT_POST_FRESH=1 PYTHONUNBUFFERED=1
../sdk/out/win-amd64/rexglue.exe codegen --ignore-stamp renut_manifest.toml > ../out/codegen.log 2>&1 || { echo "codegen failed"; tail -5 ../out/codegen.log; exit 1; }
cd ..
$PYTHON tools/sims3_inserts.py || exit 1
[ ! -f app/perf_overrides.toml ] || $PYTHON tools/sims3_share_marks_check.py || exit 1   # wrong share_registers marks crash the game
$PYTHON tools/post_codegen.py > out/post_codegen.log 2>&1; r=$?
echo "post_codegen exit $r"; tail -4 out/post_codegen.log | cut -c1-300; exit $r
