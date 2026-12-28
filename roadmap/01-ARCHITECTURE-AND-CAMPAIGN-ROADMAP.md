# Roadmap 01 — Architecture & Four-Act Campaign (*The Quiet Ward: Director's Cut*)

## 1. Narrative, Screen Flow & Level Progression

`noom` v1.1 (*Director's Cut*) ships a complete 4-act Victorian asylum campaign (**"The Quiet Ward"**) framed by a live 3D Title Screen (`MODE_TITLE`), aged-vellum **St. Jude Clinical Case Ledgers** (`MODE_INTERMISSION`) between Wards, and a sunlit **Certificate of Full Discharge** (`MODE_EPILOGUE`):

| Act | Map ID | Title | Architectural & Skybox Signature | Psychological State, Secrets & Twist Beat |
| :---: | :---: | :--- | :--- | :--- |
| **I** | Act I | *St. Jude Admissions* | Octagonal entry rotunda, storm-spire lancet window bay (`TEX_SKY_PARALLAX`), iron portcullis gate, sliding mahogany **Secret Bookcase Niche** | Warm amber `CMAP_GASLIGHT` punctuated by thunderclap **Lucid Flashes**; uncovering the secret apothecary niche reveals *Clinical Case Folio #1*. |
| **II** | Act II | *The Gaslit Gallery* | Checker-marble grand gallery, rising brass lift dais, storm-lit hydrotherapy overlook, secret reading-wing alcove | Animated *Pendulum Sentinels* and *Wailing Apparitions*, dynamic whale-oil lantern halos, and *Clinical Case Folio #2*. |
| **III** | Act III | *The Clockwork Panopticon* | Hexagonal central bridge under an open swirling violet/brass **Clockwork Fever Skybox** with breathing ceilings | Full fever state (`CMAP_DELUSION` + warped damask/vortex wall aliases + ocular moon) culminating in **The Panopticon Warden** boss fight. |
| **IV** | Act IV | *The Morning Conservatory* | Sun-lit conservatory rotunda beneath a golden **Morning Sun & Cypress Skybox**, opening onto an unlocked garden archway | **Permanent Awakening (`CMAP_MORNING`)**: every foe stands peacefully as ordinary Victorian furniture; your cane-gun is a wooden walking cane; stepping through the garden arch unfurls the **Certificate of Full Discharge**. |

## 2. Animated Dual-Form Entity & Prop Roster (`16 x 32x32` Procedural Sprites)

| Entity Slot | Delusion Form (Animated 2-Frame Hostiles in Acts I–III) | Lucid / Act IV Reality Form (Harmless Prop) | Behavior in Delusion vs. Lucid State |
| :--- | :--- | :--- | :--- |
| `ENT_ORDERLY` | **Porcelain Orderly** (`SPR_ORDERLY_A`/`B` stride) | **Victorian Coat Rack** (`SPR_COATRACK`) | Advances & slashes in Delusion; freezes harmlessly in place during Lucid Flashes and in Act IV. |
| `ENT_SENTINEL` | **Pendulum Sentinel** (`SPR_SENTINEL_A`/`B` swinging pendulum) | **Grandfather Clock** (`SPR_CLOCK`) | Fires rhythmic chime-orbs in Delusion; stands ticking peacefully when Lucid. |
| `ENT_APPARITION` | **Wailing Apparition** (`SPR_APPARITION_A`/`B` billowing shroud) | **Draped Cheval Mirror** (`SPR_DRAPED_MIRROR`) | Glides and casts aether orbs in Delusion; inert furniture in Reality. |
| `ENT_WARDEN` | **The Panopticon Warden** (`SPR_WARDEN_A` iron crown) | **Empty Tufted Wingback Chair** (`SPR_WINGBACK_CHAIR`) | Act III boss; defeating it shatters the fever dream directly into Act IV. |
| `ENT_PICKUP_JOURNAL` | **Clinical Case Folio** (`SPR_JOURNAL_PAGE` wax-sealed vellum) | **Clinical Case Folio** | Hidden inside sliding `SEC_SECRET_NICHE` chambers; restores `+15` Lucidity and triggers a Lucid Flash. |

## 3. Milestone Status

- [x] **M0 — Clean-Room `Q16.16` Math & `Bam12` Trig Core** (`npk/src/fixed_math.npk` $\leftrightarrow$ `c/src/fixed_math.c`)
- [x] **M1 — Procedural `64x64` Textures & `16 x 32x32` Animated Dual-Form Sprites** (`assets_proc.npk` $\leftrightarrow$ `assets_proc.c`)
- [x] **M2 — 2.5D Convex-Portal, Parallax Skybox, Dynamic Halo & `1/z` Sprite Renderer** (`render_25d.npk` $\leftrightarrow$ `render_25d.c`)
- [x] **M3 — 4-Act Campaign, Secret Bookcase Niches, Clinical Ledgers & 3-Voice Baroque PCM Synth** (`world_maps`, `sim_game`, `audio_synth`)
- [x] **M4 — Zero-Dependency Linux X11 / `MIT-SHM` / `WarpPointer` Mouse-Look & Audio Pipe Frontends** (`x11_linux.npk` $\leftrightarrow$ `x11_linux.c`)
- [x] **M5 — 720-Tic Director's Cut Tour & 7-Gate Multi-Compiler Lockstep CI (`scripts/ci_lockstep.sh`)**
- [ ] **M6 — Live `npkcee` Stage-1 C17 Compilation Benchmark** (pre-wired in `scripts/build.sh` and `scripts/ci_lockstep.sh` via `NPKCEE=/path/to/npkcee`)
