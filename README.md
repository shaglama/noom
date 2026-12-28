# noom v1.1 — *The Quiet Ward: Director's Cut*

A clean-room 2.5D first-person shooter written in [Nitpick](https://github.com/alternative-intelligence-cp/nitpick) (`--extra-picky=no-wildx`) and mirrored 1-for-1 in zero-dependency ISO C17, inspired by the 2.5D sector shooters of 1993.

`noom` is its own game, the way *SuperTux* is its own game beside *Super Mario Bros.*: you can see the 1993 2.5D lineage, but the convex-portal rasterizer, angular parallax skyboxes, Victorian asylum setting, procedural textures and animated sprites, 3-voice music-box/harpsichord/reed-organ PCM synthesizer, clinical intermission ledgers, and four-act hallucination campaign are 100% original. It uses zero code and zero assets from Doom or any other game.

## 1. One Game, Two Languages, Three Compilers, Frame for Frame

"Can it run Doom?" is how people ask whether a language and toolchain can really handle real-time 3D rendering, low-latency mouse-look input, and synthesized polyphonic sound. `noom` answers that question for Nitpick in its own way—and turns the game into a deterministic multi-compiler benchmark:

1. **`noom-npk` (`npk/`)** — Pure `--extra-picky=no-wildx` Nitpick compiled by `npkc` (verified at commit `3f8b455`, LLVM `20.1.8`, `-O0` and `opt -O2`), linked into a freestanding zero-libc static ELF using direct Linux x86_64 syscalls (`sys(...)`) with zero `wildx` C FFI.
2. **`noom-c` via `npkcee` (`c/`)** — The exact same engine written in freestanding-friendly ISO C17 (zero floats, zero VLAs, zero `-lX11` or `-lm` external libraries), targeted at [npkcee](https://github.com/shaglama/npkcee) (a C compiler written in Nitpick).
3. **`noom-c` via `clang` / `gcc` (`c/`)** — Standard C17 reference builds (`clang 20.1.8` and `gcc 12.2`).

Because every trig lookup, portal projection, skybox column, perspective wall/floor span, dynamic point-light halo, AI sightcheck, sanity transition, and `22,050 Hz` PCM audio sample runs in defined two's-complement `Q16.16` integer arithmetic, replaying the built-in 720-tic Director's Cut demo tour (`--demo`) produces **bit-for-bit identical `320x200` indexed framebuffers, identical 64-bit per-tic `FNV-1a` world/frame/audio hashes, and byte-identical `.ppm` frames and `.wav` audio** across all builds.

## 2. Campaign & Director's Cut Features: *The Quiet Ward*

Set inside **St. Jude's Victorian Conservatory & Sanatorium (Autumn 1889)**, `noom` v1.1 uses its 8-bit paletted 2.5D sector architecture to blur Victorian reality and feverish delusion:

- **Interactive 3D Title Screen, Clinical Case Ledgers & Discharge Epilogue:**
  - **Title Screen (`MODE_TITLE`):** Live rotating 3D camera orbiting the St. Jude Rotunda behind an ornate brass title plaque with selectable starting Ward (`1`–`4`) and instant mouse-look toggle (`M` or `--grab-mouse`).
  - **Clinical Case Ledgers (`MODE_INTERMISSION`):** Aged vellum physician dossiers between Wards tallying phantoms dispelled, secret niches uncovered, clinical folios read, and Dr. Vane's notes foreshadowing the twist.
  - **Certificate of Full Discharge (`MODE_EPILOGUE`):** Unfurled in morning sunlight upon stepping through Act IV's unlocked garden archway.
- **4 Non-Orthogonal 2.5D Acts (Act I..Act IV), Parallax Skyboxes & Secret Niches:**
  - **Act I (`--level 1`) — *St. Jude Admissions*:** Gaslit octagonal rotunda, parallax Gothic storm-spire lancet window bay with falling rain, wrought-iron ward gates, and a **sliding mahogany Secret Bookcase Niche** hiding *Clinical Case Folio #1*.
  - **Act II (`--level 2`) — *The Gaslit Gallery*:** Checker-marble grand gallery, rising brass lift platform, sunken storm-lit hydrotherapy basin, and a secret reading-wing alcove hiding *Clinical Case Folio #2*.
  - **Act III (`--level 3`) — *The Clockwork Panopticon*:** Full fever delusion—ceilings actively breathe via `Bam12` sine phases, open sky vaults swirl with rotating brass clockwork gears and an amber ocular moon, damask walls warp under `CMAP_DELUSION`, and **The Panopticon Warden** guards the central bridge.
  - **Act IV (`--level 4`) — *The Morning Conservatory*:** Shattering the Panopticon Warden breaks the fever permanently into golden morning sunlight under a sun-lit conservatory skybox—revealing that every "monster" you fought across St. Jude was ordinary furniture in the exact same `(x, y)` coordinates, and your antique cane-gun was an ordinary wooden walking cane all along.
- **$O(1)$ "Lucid Flashes" & Animated Dual-Form Sprites (`16` Procedural `32x32` Sprites):**
  - *Porcelain Orderlies (2-frame stride)* $\leftrightarrow$ **Wooden Coat Racks**
  - *Pendulum Sentinels (2-frame swinging blade)* $\leftrightarrow$ **Ticking Grandfather Clocks**
  - *Wailing Apparitions (2-frame billowing shroud)* $\leftrightarrow$ **Draped Cheval Mirrors**
  - *The Panopticon Warden* $\leftrightarrow$ **An Empty Tufted Wingback Chair**
- **Dynamic Point-Light Halos & 3-Voice Baroque PCM Score:** Firing the *Whale-Oil Lantern* or *Silver Cane* casts a warm inverse-distance light halo across nearby stone walls and sprites, accompanied by a 3-voice `22,050 Hz` stereo score (music-box celesta + plucked harpsichord triad arpeggios + reed-organ bass + 1 Hz pendulum tick + rain/thunder, resolving to C major in Act IV).

## 3. Zero-Dependency Linux X11 + `MIT-SHM` + `WarpPointer` Mouse-Look & Audio Pipe

Both `noom-npk` and `noom-c` speak the **raw X11 wire protocol** directly over `/tmp/.X11-unix/X<display>` (parsing `~/.Xauthority` `MIT-MAGIC-COOKIE-1`, negotiating `MIT-SHM` shared-memory blitting with automatic chunked `PutImage` fallback, handling `MotionNotify` + `WarpPointer` mouse-look capture with a 1x1 transparent X11 cursor, and handling `WM_DELETE_WINDOW` cleanly) with **zero external library dependencies** (no `libX11`, no `SDL2`, no `ALSA` headers, no `-lm`).

### Quickstart: Build & Run All 7 Lockstep CI Gates

```bash
bash scripts/ci_lockstep.sh
```

### Play Live in an X11 / XWayland Window (with Mouse-Look & Live PCM Audio Pipe)

```bash
bash scripts/build.sh

# Launch live 960x600 (3x) window with raw X11 mouse-look capture on DISPLAY=:0
./build/noom-npk --scale 3 --grab-mouse

# Stream live 22,050 Hz s16le stereo PCM audio to aplay / pw-play via FIFO:
mkfifo /tmp/noom.pcm
aplay -q -f S16_LE -r 22050 -c 2 /tmp/noom.pcm &
./build/noom-npk --scale 3 --grab-mouse --audio-fifo /tmp/noom.pcm
```

### Controls (Live X11 Window)

| Input | Action |
| :--- | :--- |
| `Mouse Move` | Smooth horizontal `Bam12` mouse-look turning |
| `Left Click` / `Space` / `Ctrl` | Fire active period instrument (or Admit / Advance on Title & Ledgers) |
| `Right Click` / `E` | Open iron ward gate, slide secret bookcase niche, or trigger lift |
| `Middle Click` / `F` | Trigger brief Lucid Glimpse (reveals furniture in place) |
| `Mouse Wheel` / `1`–`4` | Cycle or select Mirror Shard / Whale-Oil Lantern / Tuning Fork / Silver Cane |
| `M` | Toggle X11 `WarpPointer` window-center capture & hidden blank cursor |
| `Enter` | Admit patient on Title Screen / advance Clinical Case Ledger |
| `W` / `A` / `S` / `D` or Arrows | Move forward / backward & strafe left / right (`Q` / `R` also turn) |
| `Shift` | Sprint |
| `Tab` | Toggle Gothic Blueprint 2D Automap (highlights Secret Niches in violet/gold) |
| `Esc` | Close window and exit cleanly |

### Headless Deterministic Benchmark & Frame / Video / WAV Export

```bash
# Run the 720-tic Director's Cut deterministic benchmark and print lockstep digest + FPS:
./build/noom-npk --headless --demo --bench
./build/noom-c-clang --headless --demo --bench
./build/noom-c-gcc --headless --demo --bench

# Export 8 keyframe .ppm screenshots (or every K-th frame via --dump-ppm-every) and full .wav soundtrack:
./build/noom-npk --headless --demo --dump-ppm-dir /tmp/noom_frames --dump-wav /tmp/noom_demo.wav
```

## 4. Repository Layout

- `npk/` — Pure `--extra-picky=no-wildx` Nitpick implementation (`fixed_math`, `world_types`, `assets_proc`, `world_maps`, `sim_game`, `render_25d`, `audio_synth`, `demo_lump`, `x11_linux`, `main`).
- `c/` — Twin zero-dependency ISO C17 implementation (`include/noom.h`, `src/*.c`) ready for `npkcee`, `clang`, and `gcc`.
- `research/` — Technical design notes on `Q16.16` lockstep & `npkcee` C17 subset rules, the 2.5D convex-portal software rasterizer & $O(1)$ Lucid Flash tables, and the zero-dependency Linux X11/`MIT-SHM`/`WarpPointer`/PCM wire layer.
- `roadmap/` — Four-act campaign architecture and 3-way (`npkc` vs `npkcee` vs `clang`/`gcc`) differential benchmark protocol.
- `tests/` — Pure-Nitpick unit & `NIKOS` soundness test (`test_noom_core.npk`) and live UNIX-socket X11/`MIT-SHM`/`WarpPointer` wire-protocol integration server (`test_x11_mock_server.py`).
- `scripts/` — Repository hygiene & C17-subset verifier (`check_noom_repo.py`), builder (`build.sh`), and 7-gate lockstep CI (`ci_lockstep.sh`).

## 5. Status

Experimental. Like Nitpick itself, noom is an experimental, personal project, and it comes with no promises: Nitpick is a work in progress, not for production use, and will be unstable for a while.

## 6. License

Licensed under the **Apache License, Version 2.0** (see `LICENSE` and `NOTICE`).
