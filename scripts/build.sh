#!/usr/bin/env bash
# build.sh — Reproducible Zero-Dependency Builder for noom v1.1 ("The Quiet Ward")
# Compiles pure-Nitpick (`noom-npk`, `noom-npk-o0`, `test-noom-core`) and ISO C17 (`noom-c-clang`, `noom-c-gcc`,
# `noom-c`, plus `noom-c-npkcee` automatically whenever `NPKCEE` is present on PATH or via $NPKCEE).
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-${ROOT_DIR}/build}"
mkdir -p "${BUILD_DIR}"

NPKC="${NPKC:-$(command -v npkc || echo npkc)}"
if [[ -z "${NPKRT_O:-}" ]]; then
  NPKRT_O="$(dirname "${NPKC}")/npkrt.o"
  if [[ ! -f "$NPKRT_O" ]]; then NPKRT_O="$(dirname "${NPKC}")/../lib/nitpick/npkrt.o"; fi
fi
if [[ -d /usr/lib/llvm-20/bin ]]; then export PATH="$PATH:/usr/lib/llvm-20/bin"; fi
OPT="${OPT:-$(command -v opt || echo opt)}"
LLC="${LLC:-$(command -v llc || echo llc)}"
LLD="${LLD:-$(command -v ld.lld || echo ld.lld)}"
CLANG="${CLANG:-$(command -v clang || echo clang)}"
GCC="${GCC:-$(command -v gcc || echo /usr/bin/gcc)}"
NPKCEE="${NPKCEE:-$(command -v npkcee || true)}"

C_SRCS=(
  "${ROOT_DIR}/c/src/fixed_math.c"
  "${ROOT_DIR}/c/src/assets_proc.c"
  "${ROOT_DIR}/c/src/world_maps.c"
  "${ROOT_DIR}/c/src/sim_game.c"
  "${ROOT_DIR}/c/src/render_25d.c"
  "${ROOT_DIR}/c/src/audio_synth.c"
  "${ROOT_DIR}/c/src/demo_lump.c"
  "${ROOT_DIR}/c/src/x11_linux.c"
  "${ROOT_DIR}/c/src/main.c"
)

echo "[build] Compiling pure-Nitpick engine (npkc --extra-picky=no-wildx)..."
"${NPKC}" --extra-picky=no-wildx "${ROOT_DIR}/npk/src/main.npk" -o "${BUILD_DIR}/noom_npk.ll"

# Unoptimized (-O0) Nitpick build
"${LLC}" -O0 -filetype=obj -relocation-model=static "${BUILD_DIR}/noom_npk.ll" -o "${BUILD_DIR}/noom_npk_o0.o"
"${LLD}" -static -o "${BUILD_DIR}/noom-npk-o0" "${BUILD_DIR}/noom_npk_o0.o" "${NPKRT_O}"

# Optimized (-O2) Nitpick build
"${OPT}" -O2 "${BUILD_DIR}/noom_npk.ll" -o "${BUILD_DIR}/noom_npk_opt.bc"
"${LLC}" -O2 -filetype=obj -relocation-model=static "${BUILD_DIR}/noom_npk_opt.bc" -o "${BUILD_DIR}/noom_npk.o"
"${LLD}" -static -o "${BUILD_DIR}/noom-npk" "${BUILD_DIR}/noom_npk.o" "${NPKRT_O}"

echo "[build] Compiling pure-Nitpick unit & NIKOS test harness..."
"${NPKC}" --extra-picky=no-wildx "${ROOT_DIR}/tests/test_noom_core.npk" -o "${BUILD_DIR}/test_noom_core.ll"
"${LLC}" -O2 -filetype=obj -relocation-model=static "${BUILD_DIR}/test_noom_core.ll" -o "${BUILD_DIR}/test_noom_core.o"
"${LLD}" -static -o "${BUILD_DIR}/test-noom-core" "${BUILD_DIR}/test_noom_core.o" "${NPKRT_O}"

echo "[build] Compiling zero-dependency ISO C17 twin with Clang (-std=c17 -O2 -Werror -pedantic)..."
"${CLANG}" -std=c17 -O2 -Wall -Wextra -Werror -pedantic -I"${ROOT_DIR}/c/include" \
  "${C_SRCS[@]}" -o "${BUILD_DIR}/noom-c-clang"
cp -f "${BUILD_DIR}/noom-c-clang" "${BUILD_DIR}/noom-c"

if [ -x "${GCC}" ]; then
  echo "[build] Compiling zero-dependency ISO C17 twin with GCC (-std=c17 -O2 -Werror -pedantic)..."
  "${GCC}" -std=c17 -O2 -Wall -Wextra -Werror -pedantic -I"${ROOT_DIR}/c/include" \
    "${C_SRCS[@]}" -o "${BUILD_DIR}/noom-c-gcc"
fi

if [ -n "${NPKCEE}" ] && [ -x "${NPKCEE}" ]; then
  echo "[build] Compiling zero-dependency ISO C17 twin with npkcee (${NPKCEE})..."
  "${NPKCEE}" -std=c17 -O2 -I"${ROOT_DIR}/c/include" \
    "${C_SRCS[@]}" -o "${BUILD_DIR}/noom-c-npkcee"
fi

echo "[build] Complete -> ${BUILD_DIR}/noom-npk, ${BUILD_DIR}/noom-c"
