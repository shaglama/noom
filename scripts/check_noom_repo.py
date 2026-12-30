#!/usr/bin/env python3
"""check_noom_repo.py — Clean-Room, Zero-Float, Zero-wildx & Zero-External-Lib Static Audit for noom v1.1"""
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

REQUIRED_FILES = [
    "LICENSE",
    "NOTICE",
    "README.md",
    "docs/frame_0316.png",
    "docs/frame_0416.png",
    "nitpick.toml",
    "research/01-FIXED-POINT-Q16-LOCKSTEP-AND-NPKCEE-SUBSET.md",
    "research/02-25D-PORTAL-SECTOR-RENDERER-AND-LUCID-FLASH.md",
    "research/03-ZERO-DEP-LINUX-X11-WIRE-AND-PCM-PIPE.md",
    "roadmap/01-ARCHITECTURE-AND-CAMPAIGN-ROADMAP.md",
    "roadmap/02-THREE-WAY-BENCHMARK-PROTOCOL.md",
    "npk/src/fixed_math.npk",
    "npk/src/world_types.npk",
    "npk/src/assets_proc.npk",
    "npk/src/world_maps.npk",
    "npk/src/sim_game.npk",
    "npk/src/render_25d.npk",
    "npk/src/audio_synth.npk",
    "npk/src/demo_lump.npk",
    "npk/src/x11_linux.npk",
    "npk/src/main.npk",
    "c/include/noom.h",
    "c/src/fixed_math.c",
    "c/src/assets_proc.c",
    "c/src/world_maps.c",
    "c/src/sim_game.c",
    "c/src/render_25d.c",
    "c/src/audio_synth.c",
    "c/src/demo_lump.c",
    "c/src/x11_linux.c",
    "c/src/main.c",
    "tests/test_noom_core.npk",
    "tests/test_exports.py",
    "tests/test_gameplay.c",
    "scripts/play.sh",
    "tests/test_x11_mock_server.py",
    "scripts/build.sh",
    "scripts/ci_lockstep.sh",
]

FLOAT_TOKEN_RE = re.compile(r"\b(float|double|float32|float64|f32|f64)\b")
FLOAT_LIT_RE = re.compile(r"(?<![A-Za-z0-9_])\d+\.\d+(?![A-Za-z0-9_\.])")
FORBIDDEN_C_INCLUDES = [
    "X11/Xlib.h",
    "X11/extensions/XShm.h",
    "xcb/xcb.h",
    "SDL.h",
    "SDL2/SDL.h",
    "<math.h>",
    "alsa/asoundlib.h",
    "pulse/simple.h",
]
FORBIDDEN_NPK_TOKENS = re.compile(r"\b(wildx|extern_c|dlopen|dlsym)\b")


def strip_comments_and_strings(src: str) -> str:
    src = re.sub(r"/\*.*?\*/", " ", src, flags=re.S)
    src = re.sub(r"//[^\n]*", " ", src)
    src = re.sub(r'"(?:\\.|[^"\\])*"', '""', src)
    return src


def main() -> int:
    errors: list[str] = []

    for rel in REQUIRED_FILES:
        if not (ROOT / rel).is_file():
            errors.append(f"Missing required file: {rel}")

    lic = (ROOT / "LICENSE").read_text(encoding="utf-8", errors="replace")
    if "Apache License" not in lic or "Version 2.0" not in lic:
        errors.append("LICENSE must be Apache-2.0")

    # Ensure zero binary WADs or external media lumps in repo source tree
    for p in ROOT.rglob("*"):
        if "build" in p.parts or ".git" in p.parts:
            continue
        if p.is_file() and p.suffix.lower() in {".wad", ".pk3", ".lmp", ".bmp", ".ogg", ".mp3"}:
            errors.append(f"Forbidden binary asset in clean-room source tree: {p.relative_to(ROOT)}")

    code_files = (
        list((ROOT / "npk" / "src").glob("*.npk"))
        + list((ROOT / "tests").glob("*.npk"))
        + list((ROOT / "tests").glob("*.c"))
        + list((ROOT / "c" / "include").glob("*.h"))
        + list((ROOT / "c" / "src").glob("*.c"))
    )

    for p in sorted(code_files):
        raw = p.read_text(encoding="utf-8")
        clean = strip_comments_and_strings(raw)
        rel = p.relative_to(ROOT)

        m_ft = FLOAT_TOKEN_RE.search(clean)
        if m_ft:
            errors.append(f"{rel}: forbidden floating-point type token '{m_ft.group(0)}'")

        m_fl = FLOAT_LIT_RE.search(clean)
        if m_fl:
            errors.append(f"{rel}: forbidden floating-point literal '{m_fl.group(0)}'")

        if p.suffix == ".npk":
            m_wx = FORBIDDEN_NPK_TOKENS.search(clean)
            if m_wx:
                errors.append(f"{rel}: forbidden C FFI / wildx token '{m_wx.group(0)}'")

        if p.suffix in {".c", ".h"}:
            for inc in FORBIDDEN_C_INCLUDES:
                if inc in raw:
                    errors.append(f"{rel}: forbidden external C header '{inc}'")

    if errors:
        for e in errors:
            print(f"[AUDIT FAIL] {e}", file=sys.stderr)
        return 1

    print(
        f"  [OK] Audited {len(REQUIRED_FILES)} required files & {len(code_files)} source modules: "
        "Apache-2.0 clean-room, 0 floats, 0 wildx FFI, 0 external X11/SDL/audio/math headers."
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
