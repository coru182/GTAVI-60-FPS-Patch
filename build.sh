#!/bin/bash
# GTAVI-60-FPS-Patch 2.0 - one-step build (bash: Linux or WSL).
#
#   PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk ./build.sh        -> out/gtavi-60fps-patch.elf
#
# Builds gk-lzp-lsfg v0.9's frame generation twice (the "moved" layout and gk's tested "classic" one), downloads
# VI-Patch 1.9.1's ELF from ZiZc3's repository (checked by SHA-256, never stored in this repository), and links
# everything into one launcher ELF.
#
# Needs: the PS5 Payload SDK (github.com/ps5-payload-dev/sdk), clang + ld.lld + llvm-objcopy + llvm-nm (LLVM 18 or
# newer; set LLVM_BIN if they are not on PATH), Python 3, curl (or set VIPATCH_ELF to a vi-patch.elf you have).
#
# Optional:
#   VIPATCH_ELF=path   use this vi-patch.elf instead of downloading it (it must still be the pinned 1.9.1 file)
#   OUT=dir            output folder (default out/)
#   ONLY=moved|classic build one frame generation layout only (tests; the launcher needs both)
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
S="${PS5_PAYLOAD_SDK:?set PS5_PAYLOAD_SDK to your ps5-payload-sdk folder}"
S="$(cd "$S" && pwd)"; export PS5_PAYLOAD_SDK="$S"
OUT="${OUT:-$ROOT/out}"; mkdir -p "$OUT"; OUT="$(cd "$OUT" && pwd)"
[ -n "${LLVM_BIN:-}" ] && export PATH="$LLVM_BIN:$PATH"
[ -x "$S/bin/prospero-lld" ] && export PATH="$PATH:$S/bin"     # clang runs prospero-lld for the PS5 link
PY="${PYTHON:-python3}"
for t in clang ld.lld llvm-objcopy llvm-nm "$PY"; do command -v "$t" >/dev/null || { echo "missing: $t (set LLVM_BIN / PYTHON)"; exit 1; }; done
command -v prospero-lld >/dev/null || { echo "missing: prospero-lld (in the SDK's bin/)"; exit 1; }

VERSION="2.0.1"
LPZ_VERSION="gk-lzp-lsfg-v0.9+gtavi-60fps-$VERSION"
# gk-lzp-lsfg v0.9's release profile (build_v0.9.sh), plus: no weather fix and no motion blur patch of its own
# (VI-Patch's Weather fix and No Motion Blur switch are used instead).
GK_FLAGS="-DLPZ_HEADLESS -DLPZ_TIMING_ONLY -DLPZ_PERF_EXTRAS -DLPZ_NO_GUARD -DGK_HDR_AUTO -DGK_FOCUS_PAUSE -DGK_FOCUS_KEEP_LAST -DGK_BOOT3_NO_FINAL_NOTIFY -DGK_EXIT_GUARD -DGK_ONE_SESSION -DGK_LSFG_ONLY -DGK_DRS40"
GK_FLAGS="$GK_FLAGS -DGK_NO_WEATHER_FIX -DGK_NO_MB_FIX"

# VI-Patch 1.9.1 (ZiZc3/VI-Patch a65de04, src/vi-patch.elf). No licence is published for it: it is fetched here and
# put inside the built ELF only. Do not share the built ELF.
VIPATCH_URL="https://raw.githubusercontent.com/ZiZc3/VI-Patch/a65de0449a2a7382eae0a8e7e3076b2d0579b1c5/src/vi-patch.elf"
VIPATCH_SHA256="42d1d52c60ed69eb5b3e9470e4635f28bd6ab51d18975e0fa9d2dbb1c3e48994"
CACHE="$OUT/cache"; mkdir -p "$CACHE"
VIP="${VIPATCH_ELF:-$CACHE/vi-patch-1.9.1.elf}"
if [ ! -f "$VIP" ]; then
  echo "downloading VI-Patch 1.9.1 ..."
  curl -fsSL --retry 3 -o "$VIP.part" "$VIPATCH_URL" && mv "$VIP.part" "$VIP"
fi
echo "$VIPATCH_SHA256  $VIP" | sha256sum -c --quiet - || { echo "vi-patch.elf is not VI-Patch 1.9.1 (SHA-256 differs): $VIP"; exit 1; }

echo "GTAVI-60-FPS-Patch $VERSION build ($(clang --version | head -1))"
PS5CC=(clang --sysroot="$S" -target x86_64-sie-ps5 -isysroot "$S" -isystem "$S/target/include"
       -L "$S/target/lib" -L "$S/target/user/homebrew/lib" -fno-stack-protector -fno-plt -femulated-tls -Wall -O2
       -Wl,--build-id=sha1)
# Only libraries that payloads known to run on firmware 11.60 also load (PS5 KBM Bridge, VI-Patch, the FPS unlocker):
# the SDK's start-up code stops a payload before main if one cannot be loaded. tests/check_imports.py checks this.
PS5LIBS=(-lc -lkernel_web -lSceLibcInternal -lSceNet -lSceSystemService)
# clang < 20 does not add the startup object for the PS5 target (the SDK's prospero-clang adds it the same way)
[ "$(clang -dumpversion | cut -d. -f1)" -lt 20 ] && PS5LIBS+=("$S/target/lib/crt1.o")

# 1. layout-independent parts, as gk-lzp-lsfg's build.sh: GPU sequence for the generator, menu font
( cd "$ROOT/source/lsfg" && LSFG_MIHAWK=1 LSFG_NAME=MG "$PY" -I -B mklsfg.py ) > "$OUT/mklsfg.log"
( cd "$ROOT/source/mihawk" && "$PY" -I -B -c "b=open('../menu/font.bin','rb').read();open('font_bin.h','w',newline='').write('#define FONT_LEN %d\nstatic const unsigned char FONT[%d] = {%s};\n'%(len(b),len(b),','.join(str(x) for x in b)))" )

# 2. frame generation, once per layout
build_layout() {   # $1 = moved | classic
  local L="$1" D="$OUT/$1" LFLAG=""
  [ "$L" = classic ] && LFLAG="-DGK_LAYOUT_CLASSIC"
  mkdir -p "$D/gen"
  eval "$(CLANG=clang "$PY" -I "$ROOT/tools/layout_env.py" "$ROOT/source/shared/layout.h" "$L")"
  [ "$GKL_NAME" = "$L" ] || { echo "layout.h gives $GKL_NAME for $L"; exit 1; }
  echo "== layout $L: routine $GKL_BLOB1_RVA (+$GKL_BLOB2_RVA), third buffer $GKL_CAVE3_RVA, 120 Hz $GKL_FORCE120_RVA, state $GKL_STATE_RVA"
  # 2a. the in-game routine (flip hook), at the layout's addresses
  local CF=(-target x86_64-unknown-none -ffreestanding -fno-pic -fno-pie -mno-red-zone -fno-stack-protector -fno-builtin
            -mgeneral-regs-only -fno-jump-tables -O2 -Wall $GK_FLAGS $LFLAG)
  local R1=$((GKL_BASE + GKL_BLOB1_RVA)) R2=0
  [ $((GKL_BLOB2_RVA)) -ne 0 ] && R2=$((GKL_BASE + GKL_BLOB2_RVA))
  if [ "$L" = classic ]; then        # gk-lzp-lsfg's own link: one area, entry first
    clang "${CF[@]}" -c "$ROOT/source/mihawk/blob.c" -o "$D/blob.o"
    printf 'SECTIONS { . = %#x; .text : { *(.text.entry) *(.text.pad) *(.text .text.*) } .rodata : { *(.rodata .rodata.*) } /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.llvm_addrsig) } }\n' "$R1" > "$D/blob.ld"
  else                               # two areas: functions shared out by tools/blob_split.py
    clang "${CF[@]}" -ffunction-sections -fdata-sections -c "$ROOT/source/mihawk/blob.c" -o "$D/blob.o"
    "$PY" -I "$ROOT/tools/blob_split.py" script "$D/blob.o" "$D/blob.ld" "$R1" "$GKL_BLOB1_MAX" "$R2" "$GKL_BLOB2_MAX"
  fi
  ld.lld -m elf_x86_64 -e mh_flip -T "$D/blob.ld" -o "$D/blob.elf" "$D/blob.o"
  "$PY" -I "$ROOT/tools/blob_split.py" extract "$D/blob.elf" "$D/gen" "$R1" "$GKL_BLOB1_MAX" "$R2" "$GKL_BLOB2_MAX"
  # 2b. injector (release: AUTO, MODE 2, no Lossless code: the shaders come from your lossless.pack)
  ( cd "$ROOT/source/mihawk" && "${PS5CC[@]}" -I "$D/gen" -DMODE=2 -DAUTO -DNO_LSFG -DLPZ_VERSION="\"$LPZ_VERSION\"" \
      $GK_FLAGS $LFLAG -o "$D/lpz_mihawk.elf" main.c weights.c ../shared/fps_compat.c "${PS5LIBS[@]}" )
  # 2c. boot3 (waits for the game forever) with the third-buffer routine at the layout's address
  ( cd "$ROOT/source/boot3" && GKL_CAVE_OUT="$D/gen/cave.h" GKL_CAVE3_RVA="$GKL_CAVE3_RVA" GKL_CAVE3_MAX="$GKL_CAVE3_MAX" \
      GKL_CAVE_STATE_RVA="$GKL_CAVE_STATE_RVA" CLANG=clang OBJCOPY=llvm-objcopy "$PY" -I -B mkcave3.py )
  ( cd "$ROOT/source/boot3" && "${PS5CC[@]}" -I "$D/gen" -DLPZ_VERSION="\"$LPZ_VERSION\"" -DWAIT_FOREVER $GK_FLAGS $LFLAG \
      -o "$D/lpz_boot3.elf" main.c ../shared/fps_compat.c "${PS5LIBS[@]}" )
}
if [ -n "${ONLY:-}" ]; then build_layout "$ONLY"; exit 0; fi
build_layout moved
build_layout classic

# 3. the launcher with everything inside -> the one ELF to send
( cd "$ROOT/source/auto" && "${PS5CC[@]}" -DLPZ_VERSION="\"$LPZ_VERSION\"" $GK_FLAGS \
    -DBOOT3_MOVED_ELF="$OUT/moved/lpz_boot3.elf" -DMIHAWK_MOVED_ELF="$OUT/moved/lpz_mihawk.elf" \
    -DBOOT3_CLASSIC_ELF="$OUT/classic/lpz_boot3.elf" -DMIHAWK_CLASSIC_ELF="$OUT/classic/lpz_mihawk.elf" \
    -DVIPATCH_ELF="$VIP" \
    -o "$OUT/gtavi-60fps-patch.elf" main.c ../bundle/bundle_cfg.c ../bundle/fp_remap.c ../bundle/sha256.c \
    ../shared/fps_compat.c "${PS5LIBS[@]}" )
ls -l "$OUT/gtavi-60fps-patch.elf"
sha256sum "$OUT/gtavi-60fps-patch.elf"
echo "Contains VI-Patch 1.9.1 (no licence published): keep this ELF to yourself."
