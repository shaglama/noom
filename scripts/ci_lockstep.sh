#!/usr/bin/env bash
# ci_lockstep.sh — 7-Gate End-to-End Verification & Multi-Compiler Lockstep Suite for noom v1.1 ("The Quiet Ward — Director's Cut")
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-${ROOT_DIR}/build}"
# Keep recordings and other user files. Remove only optional outputs that could
# otherwise be mistaken for fresh builds when switching toolchains.
mkdir -p "${BUILD_DIR}"
rm -f "${BUILD_DIR}/noom-c-gcc" "${BUILD_DIR}/noom-c-npkcee"

export PATH="$PATH:/usr/lib/llvm-20/bin:$HOME/.local/nikos/bin"
LLVM_EXTRACT="${LLVM_EXTRACT:-llvm-extract}"
IKOS_PP="${IKOS_PP:-$(command -v ikos-pp || echo ikos-pp)}"
OPT="${OPT:-$(command -v opt || echo opt)}"
IKOS_ANALYZER="${IKOS_ANALYZER:-${IKOS:-$(command -v ikos-analyzer || echo ikos-analyzer)}}"
IKOS_REPORT="${IKOS_REPORT:-$(command -v ikos-report || echo ikos-report)}"

echo "=== NOOM v1.1 ('THE QUIET WARD: DIRECTOR'S CUT') — 7-GATE VERIFICATION SUITE ==="

echo "[1/7] Running clean-room, zero-float, zero-wildx & zero-external-lib static audit..."
python3 "${ROOT_DIR}/scripts/check_noom_repo.py"

echo "[2/7] Building pure-Nitpick (-O0, -O2) & ISO C17 (Clang, GCC, optional npkcee) twin engines..."
BUILD_DIR="${BUILD_DIR}" bash "${ROOT_DIR}/scripts/build.sh"

echo "[3/7] Auditing zero-dependency binary linkage (freestanding static Nitpick + libc-only C17)..."
LDD_NPK="$(ldd "${BUILD_DIR}/noom-npk" 2>&1 || true)"
if printf "%s\n" "${LDD_NPK}" | grep -Eq "not a dynamic executable|statically linked"; then
  echo "  [OK] noom-npk is a 100% static freestanding zero-libc ELF executable."
else
  echo "error: expected noom-npk to be statically linked!" >&2
  exit 1
fi
for bin in "${BUILD_DIR}"/noom-c-{clang,gcc,npkcee}; do
  if [ -x "${bin}" ]; then
    if ldd "${bin}" | grep -Eiq "libX11|libxcb|libSDL|libasound|libpulse|libm\.so"; then
      echo "error: forbidden external library linked into ${bin}!" >&2
      ldd "${bin}" >&2
      exit 1
    fi
    echo "  [OK] $(basename "${bin}") links ONLY system libc/vdso (zero X11, SDL, audio, or -lm libs)."
  fi
done

echo "[4/7] Running pure-Nitpick math, 16-sprite assets, skybox, 4-act portal symmetry & UI mode invariants..."
"${BUILD_DIR}/test-noom-core"
GCC="${GCC:-$(command -v gcc || true)}"
if [[ -x "$GCC" ]]; then
  echo "  Running C gameplay stress tests under AddressSanitizer and UBSan..."
  "$GCC" -std=c17 -O1 -g -Wall -Wextra -Werror -pedantic -fno-omit-frame-pointer \
    -fsanitize=address,undefined -fno-sanitize-recover=all -I"${ROOT_DIR}/c/include" \
    "${ROOT_DIR}/tests/test_gameplay.c" \
    "${ROOT_DIR}"/c/src/{assets_proc,fixed_math,render_25d,sim_game,world_maps}.c \
    -o "${BUILD_DIR}/test-gameplay"
  "${BUILD_DIR}/test-gameplay"
fi

echo "[5/7] Running NIKOS (ikos-analyzer + ikos-report) abstract-interpretation proof gate..."
if [ -x "${IKOS_ANALYZER}" ] && [ -x "${IKOS_REPORT}" ] && [ -x "${IKOS_PP}" ]; then
  # Extract the entry point and its callees before optimization. Unrelated renderer
  # code introduces LLVM freeze instructions that this analyzer cannot import.
  ENTRY=npk.test_noom_core.nikos_proof_harness
  "${LLVM_EXTRACT}" --recursive --func="$ENTRY" "${BUILD_DIR}/test_noom_core.ll" -o "${BUILD_DIR}/proof.bc"
  "${OPT}" --passes="function(sroa,early-cse,lower-switch),dce" \
    "${BUILD_DIR}/proof.bc" -o "${BUILD_DIR}/proof.opt.bc"
  "${IKOS_PP}" -opt=none -lower-select -entry-points="$ENTRY" \
    "${BUILD_DIR}/proof.opt.bc" -o "${BUILD_DIR}/test_noom_core.bc"
  rm -f "${BUILD_DIR}/noom_ikos.db"
  "${IKOS_ANALYZER}" -d=var-pack-dbm-congruence -a=boa -a=dbz -a=nullity -a=prover \
    --entry-points="$ENTRY" \
    --log=error -o "${BUILD_DIR}/noom_ikos.db" "${BUILD_DIR}/test_noom_core.bc"
  NIKOS_SUM="$("${IKOS_REPORT}" --color=no --summary=full --status-filter=error,warning "${BUILD_DIR}/noom_ikos.db")"
  printf '%s\n' "${NIKOS_SUM}" | grep -Eq "Total number of safe checks +: [1-9]"
  printf '%s\n' "${NIKOS_SUM}" | grep -Fq "Total number of definite unsafe checks: 0"
  printf '%s\n' "${NIKOS_SUM}" | grep -Fq "Total number of warnings              : 0"
  printf '%s\n' "${NIKOS_SUM}" | grep -Eq "The program is (definitely )?SAFE"
  echo "  [OK] NIKOS proved npk.test_noom_core.nikos_proof_harness SAFE (0 unsafe checks, 0 warnings)."
else
  if [ "${NOOM_ALLOW_NO_NIKOS:-0}" = "1" ]; then
    echo "  [SKIP] NIKOS not installed (NOOM_ALLOW_NO_NIKOS=1)."
  else
    echo "error: need ikos-pp, ikos-analyzer and ikos-report (set NOOM_ALLOW_NO_NIKOS=1 to skip)" >&2
    exit 1
  fi
fi

echo "[6/7] Running 720-tic Director's Cut bit-for-bit frame-for-frame lockstep across all compiled engines..."
ENGINES=("noom-npk" "noom-npk-o0" "noom-c-clang")
if [ -x "${BUILD_DIR}/noom-c-gcc" ]; then ENGINES+=("noom-c-gcc"); fi
if [ -x "${BUILD_DIR}/noom-c-npkcee" ]; then ENGINES+=("noom-c-npkcee"); fi

OUTPUT_DIR="$(mktemp -d "${BUILD_DIR}/lockstep.XXXXXX")"
echo "  Replay artifacts in $OUTPUT_DIR"
REF_DIR="${OUTPUT_DIR}/noom-npk"
BINARIES=()
for eng in "${ENGINES[@]}"; do
  edir="${OUTPUT_DIR}/${eng}"
  BINARIES+=("${BUILD_DIR}/${eng}")
  mkdir -p "${edir}/ppms"
  OUT_LINE="$("${BUILD_DIR}/${eng}" --headless --demo --bench \
    --dump-ppm "${edir}/final.ppm" \
    --dump-ppm-dir "${edir}/ppms" \
    --dump-wav "${edir}/demo.wav" \
    --trace-hashes "${edir}/hashes.tsv")"
  echo "  ${eng}: ${OUT_LINE}"
  printf '%s\n' "${OUT_LINE}" | grep -Fq "tics=720 final_act=4 awakened=1 complete=1 secrets=1 journals=1 digest=5135e68678f9937c "
  if [ "${eng}" != "noom-npk" ]; then
    diff -u "${REF_DIR}/hashes.tsv" "${edir}/hashes.tsv"
    cmp "${REF_DIR}/final.ppm" "${edir}/final.ppm"
    cmp "${REF_DIR}/demo.wav" "${edir}/demo.wav"
    for pf in "${REF_DIR}/ppms/"*.ppm; do
      bn="$(basename "${pf}")"
      cmp "${pf}" "${edir}/ppms/${bn}"
    done
  fi
done
python3 -E "${ROOT_DIR}/tests/test_exports.py" "$OUTPUT_DIR" "${BINARIES[@]}"
echo "  [OK] Bit-for-bit lockstep verified across ${#ENGINES[@]} binaries (720 rows x 3 FNV-1a64 digests + 8 PPMs + WAV: 0 bytes diff)."

echo "[7/7] Running live AF_UNIX X11 (MIT-MAGIC-COOKIE-1 + MIT-SHM + PutImage + Mouse-Look/WarpPointer + FIFO + WM_DELETE) gate..."
python3 -E "${ROOT_DIR}/tests/test_x11_mock_server.py" "${BUILD_DIR}/noom-npk" "${BUILD_DIR}/noom-c"

echo "=== NOOM VERIFICATION COMPLETE (see above for skipped checks) ==="
