# Roadmap 02 — Three-Way Frame-for-Frame Benchmark Protocol (`npkc` vs `npkcee` vs `clang`/`gcc`)

## 1. Lockstep Equivalence Contract (`v1.1` — `720` Tics)

Every build of `noom` (`build/noom-npk-o0`, `build/noom-npk`, `build/noom-c-clang`, `build/noom-c-gcc`, and `build/noom-c-npkcee`) implements the exact same CLI benchmark contract:

```bash
<binary> --headless --demo --bench [--trace-hashes <out.tsv>] [--dump-ppm-dir <dir>] [--dump-ppm-every <K>] [--dump-wav <out.wav>]
```

During `--demo` (`720` tics spanning the Title Screen, Act I + Secret Bookcase Niche + Clinical Journal Folio + Automap + Lucid Flash, Ward I Clinical Case Ledger, Act II + Brass Lift, Ward II Clinical Case Ledger, Act III Fever Skybox + Panopticon Warden Boss, Act IV Sunlit Morning Conservatory, and the Certificate of Full Discharge Epilogue):
1. At every tic `t in 0..719`, the engine feeds `demo_cmd_for_tic(t)` into `sim_step()`, renders the full `320x200` 8-bit indexed frame (`render_frame()`), and mixes `630` stereo `22,050 Hz` `int16` 3-voice PCM sample pairs (`audio_mix_tic()`).
2. Three 64-bit `FNV-1a` digests are folded at every tic:
   - `H_state(t)` — canonical serialization of screen mode, player, dynamic muzzle light, secrets/folios/phantoms counters, sectors, entities, and PRNG state.
   - `H_frame(t)` — exact `64,000`-byte `320x200` indexed framebuffer.
   - `H_audio(t)` — exact `2,520`-byte little-endian `s16le` stereo PCM slice.
3. `--trace-hashes <out.tsv>` writes all `720` rows (`tic`, `mode`, `act`, `H_state`, `H_frame`, `H_audio`), and `--bench` prints the cumulative digest plus `CLOCK_MONOTONIC` elapsed microseconds and effective FPS.

## 2. Seven-Gate Continuous Verification (`scripts/ci_lockstep.sh`)

1. **Gate `[1/7]` — Hygiene & `npkcee` C17 Subset Lint (`scripts/check_noom_repo.py`):** Verifies zero external data files, zero floating-point tokens in engine sources, zero `wildx` pragmas in `.npk` files, and zero external display/audio/math headers in `c/`.
2. **Gate `[2/7]` — Pure-Nitpick & C17 Twin Compilation (`scripts/build.sh`):** Compiles `build/noom-npk-o0` (`llc -O0`), `build/noom-npk` (`opt -O2` + `llc -O2`), `build/noom-c-clang`, `build/noom-c-gcc`, and optional `build/noom-c-npkcee`.
3. **Gate `[3/7]` — Binary Linkage Audit:** Verifies `noom-npk` is a 100% static freestanding zero-libc ELF executable and `noom-c-*` links only system `libc`.
4. **Gate `[4/7]` — Pure-Nitpick Unit Suite (`tests/test_noom_core.npk`):** Verifies `Bam12` trig identities, `Q16.16` saturation, 16-sprite animated asset bank, parallax skybox preservation, reciprocal portals, and all 4 UI rendering modes.
5. **Gate `[5/7]` — `NIKOS` Abstract-Interpretation Soundness Gate:** Runs `ikos-analyzer` (`-d=var-pack-dbm-congruence -a=boa -a=dbz -a=nullity -a=prover`) + `ikos-report` on `test_noom_core.bc`, requiring `SAFE` (`0` unsafe checks, `0` warnings).
6. **Gate `[6/7]` — 720-Tic Multi-Compiler Bit-Identical Lockstep Gate:** Runs all built binaries on the 720-tic Director's Cut tour (`tics=720 final_act=4 awakened=1 complete=1 secrets=1 journals=1`) and asserts `diff -u` / `cmp` byte-identity across all 720 TSV rows, all 8 keyframe `.ppm` images, `final.ppm`, and `demo.wav`.
7. **Gate `[7/7]` — Live UNIX-Socket X11 + `MIT-SHM` + `WarpPointer` Mouse-Look + Audio-FIFO Gate (`tests/test_x11_mock_server.py`):** Exercises both `noom-npk` and `noom-c` over a live `AF_UNIX` X11 socket across both `MIT-SHM` and Core `PutImage`, verifying `MIT-MAGIC-COOKIE-1`, 1x1 blank cursor hiding, `MotionNotify` + `WarpPointer` (`opcode 41`), LMB/wheel events, `--audio-fifo` PCM streaming, and `WM_DELETE_WINDOW` teardown.
