#!/usr/bin/env bash
# .github/ci/setup-tools.sh TOOLS_DIR
#
# Gets every tool scripts/ci_lockstep.sh needs onto a GitHub-hosted Ubuntu 24.04 runner, from the pins in
# .github/ci/pins.env, and writes TOOLS_DIR/env.sh for the next step to source. Everything downloaded is
# checked against its sha256 before use, on a cache hit too. The Nitpick compiler and npkcee are built from
# source at their pinned commits; the compiler's IR, binary and runtime must match their pinned sha256s.
#
# NOOM_CI_SKIP_APT=1 still fetches and checks the LLVM/Clang packages, but skips installing them, and uses
# the llc/opt/ld.lld/clang already on the host (for a local trial run without root); their version is still asserted.
set -euo pipefail

T="$(mkdir -p "$1" && cd "$1" && pwd)"
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=pins.env
source "$HERE/pins.env"

say() { echo "[setup] $*"; }
die() { echo "[setup] error: $*" >&2; exit 1; }
check_sha() { # file sha256
    local got
    got="$(sha256sum "$1" | cut -d' ' -f1)"
    [[ "$got" == "$2" ]] || die "$1: sha256 $got, expected $2"
}
fetch() { # url file sha256: download unless a good copy is already there
    if [[ -f "$2" ]] && [[ "$(sha256sum "$2" | cut -d' ' -f1)" == "$3" ]]; then return 0; fi
    curl -fsSL --retry 3 -o "$2.part" "$1"
    check_sha "$2.part" "$3"
    mv "$2.part" "$2"
}

# 1. LLVM and Clang 20.1.8 (llc, opt, ld.lld, clang)
mkdir -p "$T/debs"
debs=()
while read -r spec; do
    [[ -n "$spec" ]] || continue
    pkg="${spec%%:*}"; sha="${spec#*:}"
    f="$T/debs/${pkg}_${LLVM_DEB_VER}_amd64.deb"
    fetch "$LLVM_POOL/${pkg}_${LLVM_DEB_VER}_amd64.deb" "$f" "$sha"
    debs+=("$f")
done <<< "$LLVM_DEBS"
say "${#debs[@]} LLVM/Clang packages fetched and checked"
if [[ "${NOOM_CI_SKIP_APT:-0}" != "1" ]]; then
    say "installing ${#debs[@]} LLVM/Clang packages"
    sudo apt-get update -qq
    sudo apt-get install -y -qq --no-install-recommends "${debs[@]}" >/dev/null
    LLVM_BIN=/usr/lib/llvm-20/bin
else
    LLVM_BIN="${LLVM_BIN:-/usr/lib/llvm-20/bin}"
    [[ -x "$LLVM_BIN/llc" ]] || LLVM_BIN="$(dirname "$(readlink -f "$(command -v llc)")")"
fi
for t in llc opt ld.lld clang; do
    [[ -x "$LLVM_BIN/$t" ]] || die "$LLVM_BIN/$t is missing"
    "$LLVM_BIN/$t" --version | grep -q "$LLVM_VERSION" || die "$LLVM_BIN/$t is not LLVM $LLVM_VERSION"
done
say "LLVM/Clang $LLVM_VERSION: $LLVM_BIN"
GCC_BIN="$(command -v gcc || true)"
[[ -x "$GCC_BIN" ]] || die "gcc is missing"
say "GCC: $("$GCC_BIN" --version | head -n 1)"
export PATH="$LLVM_BIN:$PATH"
LLC="$LLVM_BIN/llc"; LLD="$LLVM_BIN/ld.lld"

# 2. The Nitpick compiler at NITPICK_COMMIT (INSTALL.md section 3), cached as $T/npk/build/{npkc,npkrt.o,npkc.ll}
#    with its lib/ (imported by npkcee).
B="$T/npk/build"
if [[ -f "$B/npkc.ll" && -x "$B/npkc" && -f "$B/npkrt.o" && -d "$T/npk/lib" ]] \
   && [[ "$(sha256sum "$B/npkc.ll" | cut -d' ' -f1)" == "$NITPICK_IR_SHA256" ]]; then
    say "compiler from cache"
else
    rm -rf "$T/npk-src" "$T/npk"
    git init -q "$T/npk-src"
    git -C "$T/npk-src" fetch -q --depth 1 "$NITPICK_REPO" "$NITPICK_COMMIT"
    git -C "$T/npk-src" checkout -q FETCH_HEAD
    [[ "$(git -C "$T/npk-src" rev-parse HEAD)" == "$NITPICK_COMMIT" ]] || die "compiler checkout is not $NITPICK_COMMIT"
    mkdir -p "$B"
    (
        cd "$T/npk-src"
        asm="$LLC -O0 -filetype=obj -relocation-model=static"
        $asm runtime/npkrt.ll -o "$B/npkrt.o"
        $asm bootstrap/seed/stage1.ll -o "$B/builder.o"
        "$LLD" -static -o "$B/builder" "$B/builder.o" "$B/npkrt.o"
        ulimit -n 1024
        "$B/builder" src/npkc.npk -o "$B/npkc.ll"
        check_sha "$B/npkc.ll" "$NITPICK_IR_SHA256"
        $asm "$B/npkc.ll" -o "$B/npkc.o"
        "$LLD" -static -o "$B/npkc" "$B/npkc.o" "$B/npkrt.o"
    )
    cp -R "$T/npk-src/lib" "$T/npk/lib"
    rm -rf "$T/npk-src" "$B/builder" "$B/builder.o" "$B/npkc.o"
    say "compiler built at $NITPICK_COMMIT"
fi
check_sha "$B/npkc.ll" "$NITPICK_IR_SHA256"
check_sha "$B/npkc" "$NPKC_SHA256"
check_sha "$B/npkrt.o" "$NPKRT_O_SHA256"
say "npkc.ll, npkc and npkrt.o match their pinned sha256"

# 3. npkcee at NPKCEE_COMMIT, built by its own scripts with the compiler above
C="$T/npkcee"
if [[ -x "$C/build/npkcee" && -x "$C/build/npkcee_core" && -d "$C/include/npkcee" && -f "$C/.built-at" ]] \
   && [[ "$(cat "$C/.built-at")" == "$NPKCEE_COMMIT $NITPICK_IR_SHA256" ]]; then
    say "npkcee from cache"
else
    rm -rf "$T/npkcee-src" "$C"
    git init -q "$T/npkcee-src"
    git -C "$T/npkcee-src" fetch -q --depth 1 "$NPKCEE_REPO" "$NPKCEE_COMMIT"
    git -C "$T/npkcee-src" checkout -q FETCH_HEAD
    [[ "$(git -C "$T/npkcee-src" rev-parse HEAD)" == "$NPKCEE_COMMIT" ]] || die "npkcee checkout is not $NPKCEE_COMMIT"
    (
        cd "$T/npkcee-src"
        NITPICK="$T/npk" sh scripts/toolchain.sh
        ulimit -n 1024
        sh scripts/build.sh src/npkcee_core.npk
        sh scripts/build.sh src/npkcee.npk
    )
    mkdir -p "$C/build"
    cp "$T/npkcee-src/build/npkcee" "$T/npkcee-src/build/npkcee_core" "$C/build/"
    cp -R "$T/npkcee-src/include" "$C/include"
    rm -rf "$T/npkcee-src"
    echo "$NPKCEE_COMMIT $NITPICK_IR_SHA256" > "$C/.built-at"
    say "npkcee built at $NPKCEE_COMMIT"
fi
say "npkcee sha256 $(sha256sum "$C/build/npkcee" | cut -d' ' -f1)"
say "npkcee_core sha256 $(sha256sum "$C/build/npkcee_core" | cut -d' ' -f1)"

cat > "$T/env.sh" <<EOF
export PATH="$B:$C/build:$LLVM_BIN:\$PATH"
export NPKC="$B/npkc"
export NPKRT_O="$B/npkrt.o"
export NPKCEE="$C/build/npkcee"
export OPT="$LLVM_BIN/opt"
export LLC="$LLVM_BIN/llc"
export LLD="$LLVM_BIN/ld.lld"
export CLANG="$LLVM_BIN/clang"
export GCC="$GCC_BIN"
export NOOM_ALLOW_NO_NIKOS=1
EOF
say "tools ready; source $T/env.sh"
