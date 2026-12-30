# The Quiet Ward · campaign and engine guide

**Spoilers ahead.** For a first visit, start with the [controls and opening moves](../README.md#first-steps).

## A route through all four wards

You start each ward facing north. Press Tab to see the floor plan or P for the current objective. The map stays live while you move. Pausing freezes the ward and silences the mixer.

### I · St. Jude Admissions

Turn east from the octagonal rotunda and enter the library. Pick up the brass key. For the first secret, stand by the eastern bookshelves beyond the key, face east and press E. The shelf rises. Walk through to read the folio.

Back in the rotunda, use the iron gate in the north wall. Watch the opening rise before walking through. The gate waits four seconds at the top and can be reopened with the same key. Head north through the next room to reach the first case ledger. Press Enter to continue.

### II · The Gaslit Gallery

Two sentinels flank the checkerboard floor. For the second folio, explore the eastern wing, collect the oil and use the bookcase at the far end. Each bookcase counts as a secret when opened. Each folio counts separately when collected and restores up to 15 lucidity.

Step onto the north lift and ride it to the raised exit. E also starts the lift from nearby. If you miss it, the platform starts descending once it has been up for five seconds and you're off it. Continue through the second ledger.

### III · The Clockwork Panopticon

Pick up the oil near the entrance. The Warden starts with 110 HP. Three clean hits from the silver cane will do it. You can also cross the arena and leave by the north exit. Both paths take you straight to the conservatory.

### IV · The Morning Conservatory

The room is quiet. Health and lucidity return to 100, the cane becomes a walking stick and the enemies are ordinary furnishings. Walk north through the garden arch for the certificate of discharge. Press Enter after the certificate settles to return to the title.

## What a flash reveals

Below 35 lucidity the walls and sound change. The Panopticon has that effect at any lucidity. Press F with at least 15 lucidity to spend 10 on an 18-tic flash, just over half a second. Foes stop moving and incoming orbs dissipate. The first two wards also have periodic lightning flashes.

| Encounter | While lucid | Behavior in combat |
| --- | --- | --- |
| Porcelain Orderly | Coat rack | Closes the distance to strike |
| Pendulum Sentinel | Grandfather clock | Advances slowly and fires orbs |
| Wailing Apparition | Draped mirror | Pursues faster and fires orbs |
| Panopticon Warden | Wingback chair | Guards the arena and fires orbs |

Vitals stop at 1. A tonic restores up to 25 vitals and 30 lucidity, and an oil pickup restores up to 35 oil. A defeated foe restores up to 8 lucidity.

| Key | Instrument | Oil | Damage per hit | Recovery in tics |
| --- | --- | ---: | ---: | ---: |
| 1 | Mirror shard | 0 | 26 | 10 |
| 2 | Lantern flare | 3 | 30 | 13 |
| 3 | Tuning fork | 5 | 38 | 16 |
| 4 | Silver cane | 6 | 50 | 18 |

The flare travels through the room. The other instruments strike the nearest visible foe within their reach and aiming cone. The shard works at close range and comes out automatically when an attack would cost more oil than you have.

## Where to make changes

The [Nitpick source](../npk/src) and [C source](../c/src) use matching module names. Update both implementations together.

| Module | Responsibility |
| --- | --- |
| `main` | Options, main loop, pacing, recording and final digest |
| `world_maps` | Sector polygons, matching portal edges, moving surfaces, spawns and fresh-run defaults |
| `sim_game` | Input, collisions, AI, combat, screen transitions and state hashing |
| `fixed_math` | [Coordinates, trigonometry, RNG and hashes](../research/01-FIXED-POINT-Q16-LOCKSTEP-AND-NPKCEE-SUBSET.md) |
| `assets_proc`, `render_25d` | [Generated art, portal traversal, sprites and overlays](../research/02-25D-PORTAL-SECTOR-RENDERER-AND-LUCID-FLASH.md) |
| `audio_synth`, `x11_linux` | [Mixer, device-independent output, input and display](../research/03-ZERO-DEP-LINUX-X11-WIRE-AND-PCM-PIPE.md) |
| `demo_lump` | The 720-tic input sequence and capture times |

Shared layouts and limits live in [world_types.npk](../npk/src/world_types.npk) and [noom.h](../c/include/noom.h). Each tic goes through input, simulation, rendering and synthesis in that order. The title, active play, ledger, discharge and pause have distinct screen modes.

## Coverage and next steps

The campaign and the five-build comparison, including npkcee, are implemented. The [standard replay](02-THREE-WAY-BENCHMARK-PROTOCOL.md) follows a route with one secret. Gameplay tests cover the other bookcase, a missed lift, long fights and both projectile and direct hits on the Warden. Useful extensions would be an all-folios replay and remappable controls. Neither is required to finish this campaign.
