# Research Note 01 — `Q16.16` Fixed-Point Lockstep & `npkcee` C17 Subset Discipline

**Project:** `noom` (*The Quiet Ward*)
**Goal:** Guarantee bit-for-bit identical simulation, `320x200` software rasterization, and `22,050 Hz` PCM audio synthesis across `npkc` (`-O0` and `opt -O2`), `npkcee` (the Nitpick C compiler), `clang -O2`, and `gcc -O2`.

## 1. Why Floating-Point Is Excluded Everywhere

Even under IEEE-754, C compilers differ across optimization levels and targets in:
- FMA contraction (`-ffp-contract=on` fusing `a * b + c` into a single rounding step),
- libm transcendental implementations (`sin`, `cos`, `atan2`, `sqrt` differing by 0.5–2 ULP across `glibc` versions, or requiring `-lm`), and
- x87 vs SSE2 intermediate precision and signed-zero / NaN canonicalization.

In a 2.5D portal renderer with enemy line-of-sight and wall sliding, a 1-ULP divergence on tic 40 shifts a collision coordinate by `1` fixed-point unit on tic 120, which changes a PRNG consumption order on tic 180 and desynchronizes the demo replay. `noom` eliminates this class of drift by excluding `float` and `double` from the entire repository (`check_noom_repo.py` rejects floating-point tokens across both `npk/` and `c/`).

## 2. Defined Two's-Complement `Q16.16` Primitives

All world coordinates, velocities, heights, texture coordinates, and reciprocal depths use signed 32-bit `Q16.16` fixed-point (`1.0 == 65536 == 0x00010000`, range `[-32768.0, +32767.99998]`, sub-unit precision `1/65536`).

To ensure **zero Nitpick overflow traps** (`IntOverflow`, `DivByZero`, `ShiftRange`) and **zero ISO C17 undefined behavior** (`UBSan`-clean):

1. **Portable Arithmetic Right Shift (`asr64`):**
   In Nitpick, `v >> sh` on `int64` (`0 <= sh < 64`) is defined arithmetic right shift. In ISO C17 (`§6.5.7`), right-shifting a negative signed integer is implementation-defined. `c/src/fixed_math.c` defines:
   ```c
   static inline int64_t asr64(int64_t v, int32_t sh) {
       uint32_t s = (uint32_t)(sh & 63);
       if (v >= 0) {
           return (int64_t)((uint64_t)v >> s);
       }
       return (int64_t)(~((~(uint64_t)v) >> s));
   }
   ```
   Modern compilers fold `asr64` to a single `sar` instruction while keeping semantics 100% standard-defined.

2. **Saturating Widened Fixed Multiply & Divide (`fx_mul`, `fx_div`):**
   - `fx_mul(a, b)` widens both `int32` operands to `int64`, computes `prod = asr64((int64)a * (int64)b, 16)`, and clamps `prod` to `[-0x7FFFFFFF, +0x7FFFFFFF]` before narrowing to `int32`.
   - `fx_div(num, den)` explicitly guards `den == 0` (returning signed saturation `±0x7FFFFFFF`), computes `q = ((int64)num * 65536) / (int64)den` (truncation toward zero is identical in Nitpick and C99/C17), and clamps `q` to `[-0x7FFFFFFF, +0x7FFFFFFF]`.

3. **Pure-Integer `Bam12` (`4096`-Angle) Trig Generation:**
   Rather than linking `-lm` at build time or shipping multi-kilobyte magic tables, `init_trig_tables()` computes Quadrant 1 (`i = 0..1024`, representing `[0, pi/2]`) using a 7th-order `int64` fixed-point minimax/Taylor evaluation with `PI_HALF_FX = 102944` (`round((pi/2) * 65536)`):
   $$x = \lfloor (i \cdot 102944) / 1024 \rfloor, \qquad \sin(x) \approx x - \frac{x^3}{6} + \frac{x^5}{120} - \frac{x^7}{5040}$$
   Quadrants 2, 3, and 4 are populated by exact symmetry (`sin(2048 - i) = sin(i)`, `sin(2048 + i) = -sin(i)`), guaranteeing `sin(0) == 0`, `sin(1024) == 65536`, `cos(a) == sin((a + 1024) & 4095)`, monotonicity on every quadrant, and max error `<= 2 / 65536`.

4. **Deterministic PRNG & 64-Bit `FNV-1a` State/Frame/Audio Hashes:**
   - Gameplay randomness uses an explicit `uint32` `xorshift32` state stored inside `EngineState` (seeded to `0x4E4F4F4Du` at the start of each campaign run and never touched by the HUD, audio mixer, or X11 event poller).
   - Every tic, benchmark mode computes three 64-bit `FNV-1a` digests:
     1. `state_hash`: the world fields `(screen_mode, mode_tics, level_num, tic, rng, lucid_flash_tics, awakened, campaign_complete, foes_dissolved, secrets_found, journals_read)` + player `(x, y, z, eye_z, angle, sector, hp, lucidity, oil, weapon, muzzle_light)` + all sector `(floor_h, ceil_h, active)` + all entity `(kind, state, x, y, hp)`.
     2. `frame_hash`: all `64,000` bytes of the `320x200` 8-bit indexed framebuffer prior to X11 scaling.
     3. `audio_hash`: all `1,260` `int16` stereo samples (`630` frames/tic at `35 Hz` tic rate = `22,050 Hz`) synthesized for that tic.

## 3. `npkcee`-Compatible ISO C17 Subset Rules

To ensure `c/` compiles cleanly under `npkcee` as soon as `npkcee` reaches its C17 milestone (as well as `clang -std=c17 -pedantic -Werror` and `gcc -std=c17 -pedantic -Werror`):
- Fixed-width integer types (`int8_t`, `uint8_t`, `int16_t`, `uint16_t`, `int32_t`, `uint32_t`, `int64_t`, `uint64_t`) for all engine state (a few local loop counters use plain `int`).
- Flat static/heap struct arrays with compile-time capacities (`MAX_SECTORS = 32`, `MAX_WALLS = 160`, `MAX_ENTITIES = 64`, `MAX_PORTAL_QUEUE = 96`) — zero VLAs, zero `_Generic`, zero `_Atomic`, zero `_Complex`, zero GNU statement-expressions, and zero bitfields.
- All unsigned wraparound arithmetic is performed in `uint32_t` / `uint64_t` ( matching Nitpick `+%`, `-%`, `*%`, `^`, `<<`, `>>` on `uint32` / `uint64`).
