#!/bin/bash
# PC tests. Run after ./build.sh (the layout check reads the routine sizes from out/).
#   tests/run.sh [out-dir]
# Uses out/cache/vi-patch-1.9.1.elf (or $VIPATCH_ELF) to check the first-person change against VI-Patch's real
# routine; without it the made-up routine is used.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${1:-$ROOT/out}"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
CC="${CC:-cc}"
SAN=(-fsanitize=address,undefined)
echo 'int main(void){return 0;}' > "$T/s.c"; "$CC" "${SAN[@]}" "$T/s.c" -o "$T/s" 2>/dev/null || SAN=()

echo "== gk-lzp-lsfg's render-scale controller"
"$CC" -std=c11 -Wall -O1 "$ROOT/tests/drs40_controller.c" -o "$T/drs" && "$T/drs" && echo "drs40_controller: ok"

echo "== game memory copies, page by page (the SDK's copy runs past a page boundary)"
"$CC" -std=gnu11 -Wall -Wextra -g "${SAN[@]}" -I "$ROOT/tests" -I "$ROOT/tests/host/include" "$ROOT/tests/test_proc_mem.c" -o "$T/pm" && "$T/pm"

echo "== settings and vipatch.txt"
"$CC" -std=c11 -Wall -Wextra -g "${SAN[@]}" "$ROOT/tests/test_cfg.c" "$ROOT/source/bundle/bundle_cfg.c" -o "$T/cfg" && "$T/cfg"

echo "== first person on R3 + D-pad Down"
"$CC" -std=c11 -Wall -Wextra -g "${SAN[@]}" "$ROOT/tests/test_fp_remap.c" "$ROOT/source/bundle/fp_remap.c" \
    "$ROOT/source/bundle/sha256.c" -o "$T/fp"
"$T/fp"
VIP="${VIPATCH_ELF:-$OUT/cache/vi-patch-1.9.1.elf}"
ROUTINE=()
if [ -f "$VIP" ] && python3 -I "$ROOT/tests/extract_fp_routine.py" "$VIP" "$T/fp_routine.bin"; then
  "$T/fp" "$T/fp_routine.bin"; ROUTINE=("$T/fp_routine.bin")
else
  echo "(no vi-patch.elf: VI-Patch's own routine not checked)"
fi

echo "== libraries the payloads need (the start-up code stops a payload whose library cannot load)"
python3 -I "$ROOT/tests/check_imports.py" "$OUT"

echo "== memory layout: frame generation vs VI-Patch vs KBM"
python3 -I "$ROOT/tests/check_layout.py" "$OUT"

echo "== launcher on a simulated console"
python3 -I "$ROOT/tests/test_launcher.py" "${ROUTINE[@]}"
echo "all tests passed"
