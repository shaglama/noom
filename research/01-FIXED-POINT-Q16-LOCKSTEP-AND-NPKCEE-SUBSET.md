# Integer math and lockstep

Noom runs one simulation step, one render and one audio mix per tic. A recording supplies input commands in tic order. Wall-clock time controls presentation and benchmark reporting only. Integer arithmetic makes the rounding rules explicit across the Nitpick and C implementations.

## Coordinates, angles and distances

- Positions, velocities and heights use signed Q16.16. One world unit is 65,536. Timers, palette indices and screen coordinates are integers in their own units.
- `fx_mul` widens both inputs to 64 bits, multiplies and shifts down by 16 bits. The shift rounds negative results toward negative infinity. `fx_div` widens its numerator, multiplies by 65,536 and divides toward zero. Both clamp the result to ±2,147,483,647. Division by zero saturates according to the numerator's sign.
- `asr64` masks the shift count to 0–63 and uses unsigned shifts plus bitwise complements for negative values. The supported Linux x86-64 builds use two's-complement representation.
- One turn spans 4,096 angles. East is 0, south is 1,024 and north is 3,072. `init_trig_table` builds the first quadrant using a seventh-order sine polynomial with explicit cardinal endpoints, then mirrors it. Cosine uses a quarter-turn offset. `bam12_atan2` approximates the angle from the ratio of the smaller and larger axis magnitudes.
- `fx_hypot` uses an integer square root. For the small coordinates of the campaign, a circle touches a blocking wall when the squared distance to the nearest point is below the squared radius. This comparison saves a square root per wall. Combat checks segment intersections with 64-bit cross products. The same-sector shortcut relies on convex geometry.

The two implementations are [fixed_math.npk](../npk/src/fixed_math.npk) and [fixed_math.c](../c/src/fixed_math.c). Keep new map dimensions within the bounds of intermediate calculations, including projections and squared distances.

## Replays and hashes

Gameplay randomness uses xorshift32 seeded with `0x4e4f4f4d` on a fresh run. Audio has its own noise generator. The renderer and input layer never advance the gameplay generator. Live projectiles stay in spawn order, with expired shots removed after entity updates. This keeps the C array and Nitpick list in sync on long runs.

Each trace row has three FNV-1a 64-bit hashes. Multi-byte integers enter the hash least significant byte first.

| Column | Input |
| --- | --- |
| `state_fnv1a64` | Selected simulation fields in `hash_engine_state`, including mode, act, global tic, RNG, progression counters, player position and resources, sector heights and activity, and entity kind, state, position and HP |
| `frame_fnv1a64` | All 64,000 palette indices, including the HUD, before RGB lookup or window scaling |
| `audio_fnv1a64` | 630 stereo frames, with the left sample first, or 2,520 bytes per tic |

The cumulative digest folds the three hashes in that order across all tics. The state hash is a diagnostic projection. It omits fields such as cooldowns and velocities, so the suite also checks behavior directly. Comparing PPMs catches palette changes that leave the indexed frame hash unchanged.

## C implementation

The C build uses C17 with Linux and POSIX interfaces in the platform layer. It avoids floating point, variable-length arrays and external graphics, audio and math libraries. [noom.h](../c/include/noom.h) defines the C capacities, including 64 sectors, 512 walls, 512 entities and 96 portal slices. Nitpick uses growable lists and the same traversal limits. Keep the two paths synchronized when changing entity order, rounding, input or hash fields.

See the [verification guide](../roadmap/02-THREE-WAY-BENCHMARK-PROTOCOL.md) to compare compilers or investigate a divergence.
