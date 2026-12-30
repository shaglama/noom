#!/usr/bin/env python3
"""Validate the demo independently of compiler agreement, then exercise other CLI paths."""
from __future__ import annotations

import csv
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

KEYFRAMES = (12, 198, 240, 280, 316, 416, 580, 700)
TRANSITIONS = [(0, 0, 1), (19, 1, 1), (266, 2, 1), (289, 1, 2),
               (362, 2, 2), (394, 1, 3), (455, 1, 4), (655, 3, 4)]


def check_demo(out: Path) -> None:
    with (out / "hashes.tsv").open() as f:
        rows = list(csv.DictReader(f, delimiter="\t"))
    assert [int(row["tic"]) for row in rows] == list(range(720))
    screens = [(int(row["mode"]), int(row["act"])) for row in rows]
    assert [(i, *s) for i, s in enumerate(screens) if not i or s != screens[i - 1]] == TRANSITIONS

    paths = [out / "ppms" / f"frame_{t:04}.ppm" for t in KEYFRAMES]
    assert sorted((out / "ppms").glob("*.ppm")) == paths
    header = b"P6\n320 200\n255\n"
    for path in [*paths, out / "final.ppm"]:
        data = path.read_bytes()
        assert data.startswith(header) and len(data) == len(header) + 320 * 200 * 3, path
    with wave.open(str(out / "demo.wav")) as w:
        assert w.getparams()[:4] == (2, 2, 22050, 720 * 630)
        audio = w.readframes(w.getnframes())
        assert len(audio) == 720 * 2520 and any(audio)


def run(exe: Path, *args: str | Path, status: int = 0) -> None:
    proc = subprocess.run([exe, "--headless", *args], capture_output=True, timeout=15)
    assert proc.returncode == status, (proc.args, proc.returncode, proc.stderr)


def check_cli(exe: Path, root: Path) -> list[bytes]:
    results = []
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        trace = folder / "trace.tsv"
        for act in range(1, 5):
            run(exe, "--level", str(act), "--tics", "110", "--trace-hashes", trace)
            results.append(trace.read_bytes())
            rows = trace.read_text().splitlines()[1:]
            assert len(rows) == 110
            assert all(r.split("\t")[1:3] == ["1", str(act)] for r in rows)
        run(exe, "--demo", "--level", "4", "--skip-title", "--tics", "25",
            "--dump-ppm-dir", folder, "--dump-ppm-every", "10", "--trace-hashes", trace)
        assert trace.read_bytes().splitlines() == (root / "hashes.tsv").read_bytes().splitlines()[:26]
        assert sorted(p.name for p in folder.glob("*.ppm")) == [
            "frame_0000.ppm", "frame_0010.ppm", "frame_0012.ppm", "frame_0020.ppm"]
        run(exe, "--tics", "0", status=2)
        run(exe, "--level", status=2)
        for option in ("--dump-ppm", "--dump-wav", "--trace-hashes"):
            run(exe, "--tics", "1", option, "/dev/full", status=3)
        guard = folder / "regular"
        guard.write_bytes(b"preserve")
        run(exe, "--tics", "3", "--audio-fifo", guard)
        assert guard.read_bytes() == b"preserve"
    return results


def main() -> None:
    reference = None
    for arg in sys.argv[2:]:
        exe = Path(arg).resolve()
        out = Path(sys.argv[1]) / exe.name
        check_demo(out)
        results = check_cli(exe, out)
        if reference is None:
            reference = results
        assert results == reference, f"{exe.name} diverged on a direct ward start"
    print("  [OK] Demo transitions, files, direct ward starts, CLI failures and FIFO guard.")


if __name__ == "__main__":
    main()
