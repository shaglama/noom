# Noom · The Quiet Ward

[![CI](https://github.com/shaglama/noom/actions/workflows/ci.yml/badge.svg)](https://github.com/shaglama/noom/actions/workflows/ci.yml)

**Can [Nitpick](https://github.com/alternative-intelligence-cp/nitpick) run Doom?** Noom takes that question as a challenge to build an original 2.5D shooter from scratch. It runs a four-act campaign, paints every pixel in software, synthesizes its own soundtrack and talks directly to X11. The Nitpick executable is a static Linux x86-64 ELF with no libc or C FFI.

It's 1889. You're checking into St. Jude Sanatorium with a whale-oil lantern and a cane. The clocks are following you. Press **F** for a moment of clarity.

![Two pendulum sentinels flank an apparition in the Gaslit Gallery](docs/frame_0316.png) ![The Silver Cane fires at the Warden beneath the Panopticon sky](docs/frame_0416.png)

These are native 320×200 frames from the built-in tour. Noom takes inspiration from Doom and uses its own engine, maps, artwork and audio. It doesn't load WADs.

## Build and play

Use Linux x86-64. Interactive play needs a local X11 or XWayland display. Headless runs need no display or audio device.

### Nitpick

Install [npkc and its runtime](https://github.com/alternative-intelligence-cp/nitpick/blob/2ab8d2c4b258d516400371dc8211d513b915d3cf/INSTALL.md), LLVM 20.1.8 (`opt`, `llc`, `ld.lld`) and Clang. The builder looks for `npkrt.o` beside `npkc` or under the same installation's `lib/nitpick`. Set `NPKRT_O` to override it. With the tools on your path, run these commands from the repository root.

```bash
bash scripts/build.sh
./scripts/play.sh --scale 3 --grab-mouse
```

To watch the whole story in about 21 seconds, run `./scripts/play.sh --demo --scale 3`. For a benchmark without a window, run `./build/noom-npk --headless --demo --bench`.

The launcher streams stereo PCM to `aplay` or `paplay` when available. Running the binary directly is silent unless you pass `--audio-fifo`. The engine always synthesizes audio, including during headless tests.

### C17 quick start

To play with just a C compiler and Linux development headers, build the matching C implementation.

```bash
mkdir -p build
cc -std=c17 -O2 -Ic/include c/src/*.c -o build/noom-c
NOOM_BIN=./build/noom-c ./scripts/play.sh --scale 3
```

### First steps

Press **Enter** or click to start. Turn right toward the library and collect the brass key. Return to the rotunda, face the iron gate and press **E**. Check the map for violet niches. Each of the first two wards hides a clinical folio.

| Input | Action |
| --- | --- |
| W / S or ↑ / ↓ | Move forward / backward |
| A / D | Strafe left / right |
| Mouse, Q / R or ← / → | Turn |
| Shift | Sprint |
| Left click, Space or left Ctrl | Fire or advance from the title or ledger |
| Right click or E | Use a gate, bookcase or lift |
| Middle click or F | Spend 10 lucidity for a glimpse of reality. Requires 15 or more |
| 1–4 or wheel | Select a starting ward on the title, or an instrument in play |
| M | Toggle mouse capture. Losing focus releases it |
| Tab | Toggle the map. Gold marks the key, red a closed gate and green the exit |
| P | Pause, see controls and the current objective, or resume |
| Enter | Start, advance a ledger or return to the title after discharge |
| Esc | Quit |

The mirror shard costs no oil. The lantern launches a flare for 3 oil, the tuning fork costs 5, and the silver cane costs 6. You'll switch to the shard if you run dry. Vitals bottom out at 1 in this demo. Low lucidity changes how the ward looks and sounds.

## Run and record

```bash
# Start directly in the gallery. Use --skip-title for the first ward.
./scripts/play.sh --level 2 --scale 3

# Export eight keyframes, the last frame, stereo sound and a per-tic trace.
mkdir -p build/tour
./build/noom-npk --headless --demo --bench \\
  --dump-ppm-dir build/tour --dump-ppm build/tour/final.ppm \\
  --dump-wav build/tour/ward.wav --trace-hashes build/tour/trace.tsv
```

- `--scale 1` through `--scale 4` set the window size. The default is 640×400.
- `--demo` supplies every input, beginning at the title in Ward I. It takes precedence over `--level` and `--skip-title`. The tour contains spoilers.
- `--headless` alone stays on the title. Both headless and demo runs default to 720 tics. Use `--tics N` for a positive run length. Live play otherwise runs until you quit.
- `--dump-ppm-every K` adds every Kth frame starting at zero to `--dump-ppm-dir`. Create the directory first. WAV and trace recording can use substantial memory on long runs.
- `--bench` removes live pacing and prints a digest and throughput. Omit file exports when comparing performance. See `--help` for the full option list.

If the window is blank, try `NOOM_DISABLE_SHM=1 ./scripts/play.sh` to force ordinary X11 image transfers. If sound is missing, check the player and default audio device or use `--dump-wav` to listen offline. [Display and audio details](research/03-ZERO-DEP-LINUX-X11-WIRE-AND-PCM-PIPE.md) cover the wire protocol and custom players.

## The compiler challenge

The [Nitpick engine](npk/src) and [C17 engine](c/src) run the same fixed-point simulation at 35 tics per second. CI builds Nitpick at two optimization levels and C with Clang, GCC and [npkcee](https://github.com/shaglama/npkcee), a C compiler written in Nitpick. The five builds must agree on every state, frame and audio digest, on the exported images and on every byte of the WAV.

The current 720-tic tour ends with `final_act=4 awakened=1 complete=1 secrets=1 journals=1 digest=5135e68678f9937c`. The second secret is available during interactive play.

Run `bash scripts/ci_lockstep.sh` for the full local suite. It writes binaries and replay files under `build/`. See the [verification guide](roadmap/02-THREE-WAY-BENCHMARK-PROTOCOL.md) for pinned tools, optional compilers, sanitizer tests and the local NIKOS check.

- [Campaign guide and engine layout](roadmap/01-ARCHITECTURE-AND-CAMPAIGN-ROADMAP.md) · includes spoilers
- [Integer math and deterministic hashes](research/01-FIXED-POINT-Q16-LOCKSTEP-AND-NPKCEE-SUBSET.md)
- [Portal rendering and lucid flashes](research/02-25D-PORTAL-SECTOR-RENDERER-AND-LUCID-FLASH.md)

Noom and Nitpick are experimental projects. Noom is licensed under [Apache 2.0](LICENSE). See [NOTICE](NOTICE) for attribution.
