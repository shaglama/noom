# Research Note 02 — 2.5D Convex-Portal Software Rasterizer & $O(1)$ Lucid Flash Architecture

**Project:** `noom` (*The Quiet Ward*)

## 1. Iterative Convex-Sector Portal Traversal

`noom` represents each asylum ward as a connected graph of convex 2D polygonal sectors (`Sector`), where each directed edge (`Wall`) is either:
- **Solid (`portal_sector == -1`)**: opaque masonry, wainscot paneling, damask wall, or conservatory stonework, or
- **Portal (`portal_sector >= 0`)**: an opening into an adjacent sector with independent `floor_h`, `ceil_h`, `light_level`, `ceil_tex`, `floor_tex`, and optional translucent mid-texture (`mid_tex`, used for wrought-iron asylum gates and rain-lit lancet windows) or vertical door height (`door_h`).

Rendering proceeds in `320x200` (`320x160` 3D viewport + `320x40` Victorian brass/mahogany HUD) without recursion:
1. Initialize per-column vertical open windows `ytop[0..319] = 0`, `ybot[0..319] = 159`, and column depth buffer `zbuf[0..319] = MAX_Z`.
2. Push `{ sector: player.sector, x0: 0, x1: 319, depth: 0 }` onto a fixed-capacity ring queue (`MAX_PORTAL_QUEUE = 96`).
3. Pop each frustum slice `(sec, x0, x1, depth)`:
   - Transform each wall's endpoints into camera space `(z0, rx0)` and `(z1, rx1)` via `Bam12` `cos`/`sin`.
   - Back-face cull (a wall draws only when its screen span has `sx1 > sx0`) and clip against `Z_NEAR = 4096` (`0.0625` units), interpolating horizontal texel coordinate `u` linearly at the near plane.
   - Project `sx0 = 160 + (rx0 * 160) / z0` and `sx1 = 160 + (rx1 * 160) / z1`; skip if outside `[x0, x1]`.
   - Step across columns `x in [max(x0, sx0), min(x1, sx1)]` where `ytop[x] <= ybot[x]`:
     - Interpolate `inv_z` (`1/z`) and `u_over_z` (`u/z`) linearly in screen space and recover true depth `z` and perspective-correct `tex_u` per column (eliminating affine texture warping on angled rotunda walls).
     - Project ceiling and floor rows `cy0, cy1` from `(sec.ceil_h - eye_z) / z` and `(sec.floor_h - eye_z) / z`.
     - Rasterize ceiling rows `[ytop[x], cy0 - 1]` and floor rows `[cy1 + 1, ybot[x]]` by projecting ray `(x - 160, y - horizon)` onto the horizontal plane `h - eye_z` (`dist = ((h - eye_z) * 160) / (y - horizon)`), sampling `64x64` flats `(wx & 63, wy & 63)` through the active `COLORMAP[shade]`.
     - For solid walls, fill `[max(ytop[x], cy0), min(ybot[x], cy1)]`, write `zbuf[x] = z`, and mark column closed (`ytop[x] = 160, ybot[x] = -1`).
     - For portals into `next`, draw the upper step (`sec.ceil_h > next.ceil_h`, e.g. descending iron gates or arch lintels) and lower step (`next.floor_h > sec.floor_h`, e.g. stairs and raised dais platforms), narrow `[ytop[x], ybot[x]]`, record any translucent `mid_tex` bars into `MidGrateCol`, and enqueue contiguous open column spans for `next` (while `depth < 18`).

## 2. Depth-Clipped Sprites, Translucent Iron Bars & $O(1)$ Reality / Delusion Swaps

After opaque walls and flats complete:
1. **Translucent Mid-Grates (`MidGrateCol`):** Wrought-iron bars and leaded lancet rain-panes stored during portal traversal are composited back-to-front (`texel != 0` skips transparent gaps, drawn only where `z <= zbuf[x]`).
2. **Dual-Identity Billboard Entities:** Every world entity has **two sprite definitions** occupying the exact same world `(x, y, z)` footprint:
   - **Delusion Form (`lucid_mode == false`):** *Porcelain Orderly*, *Pendulum Sentinel*, *Wailing Apparition*, *Panopticon Warden*, and glowing aether projectiles.
   - **Lucid Reality Form (`lucid_mode == true`):** *Wooden Coat Rack*, *Grandfather Clock*, *Draped Mirror / IV Stand*, and *Empty Wingback Chair* (with hostile projectiles fading into harmless dust motes).
3. **$O(1)$ Table Indirection:** Four `32 x 256` colormaps are precomputed procedurally at boot:
   - `CMAP_GASLIGHT` (warm amber gaslamps fading into Victorian slate shadow — Acts I & II baseline),
   - `CMAP_DELUSION` (sickly absinthe-green and bruise-violet fever shift + warped texture alias table — Act III & low-lucidity spikes),
   - `CMAP_LUCID_RAIN` / `CMAP_MORNING` (crisp rain-lit blue-white thunderclap flash in Acts I–III, transitioning permanently to warm morning conservatory sunlight in Act IV).

Swapping between feverish horror and quiet Victorian reality requires **zero geometry rebuilds and zero extra raster passes**—a single table-pointer/index selection per frame transforms the entire scene while keeping `npkc == npkcee == clang/gcc` 100% deterministic.
