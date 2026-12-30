# The portal renderer and lucid flashes

[render_25d.npk](../npk/src/render_25d.npk) and [render_25d.c](../c/src/render_25d.c) paint a 320×160 view above a 40-pixel instrument panel. The full 320×200 framebuffer holds 8-bit palette indices. A separate presentation step scales it to an X11 window or exports RGB pixels.

## Following a column through the ward

1. Each sector is a convex polygon. A wall with a reversed twin in an adjacent sector becomes a portal. Walls without twins are solid. A portal can also block movement, as at the barred storm windows.
2. Initialize each column's open rows to 0–159 and its opaque depth to the largest signed 32-bit value. Queue the player's sector across columns 0–319. The queue holds 96 slices and traversal stops at a depth of 18.
3. Transform wall endpoints into forward depth and lateral displacement. Clip against the near plane at 1/16 of a world unit and project with a focal length of 160 pixels. Skip back-facing spans. Interpolate reciprocal depth and the texture coordinate divided by depth, then recover the texture column.
4. Draw the visible ceiling and floor at each column. For solid walls, fill the space between them, record the opaque depth and close the column.
5. For a portal, compare the two sectors' heights. Paint any upper face or rising step and restrict the opening. A shut door covers the last rounded row. The iron gate and moving bookcases use the adjoining sector's face texture. Enqueue contiguous runs of open columns.
6. Draw the masked grates over the inaccessible scenery bays. Zero texels leave gaps. Draw actors in the accessible rooms from far to near, then the instrument, damage indicator, map and HUD. Intermissions use their own full-screen ledger.

## Reusing work across flat surfaces

For a horizontal plane, depth depends on eye height and the distance between the screen row and the horizon. It is constant across the row for a given sector. `prepare_plane` computes depth and the colormap offset for the 81 possible absolute offsets from row 80. The renderer reuses that table across the slice. It skips the ceiling table for a sky.

The inner pixel loop keeps the ray product and camera origin at Q32 precision. Bits 27–32 of the sum select the wrapping 64×64 texel. This gives the same indices as shifting the product by 16, adding the Q16 camera coordinate and taking bits 11–16. It works across negative coordinates too.

## Why a single depth per column is insufficient

A rising gate exposes feet before faces. A distant actor can pass the solid-wall depth test and still be partly hidden. Each open portal records its depth, cumulative top and bottom rows, and a link to the previous opening in that column. A billboard walks backward to the last opening closer than the sprite. Its visible rows are clipped to that opening. This also handles successive steps and leaves actors in front of the gate unobscured.

## Light, sky and reality

The asset generator builds 16 textures, 16 sprites, a palette and four sets of 32 shade tables. Sector light, distance, wall orientation and a short muzzle flash select a shade. Ceiling texture 99 selects an angular sky whose appearance follows the storm, fever or morning state.

A lucid flash freezes foes, clears hostile shots and selects furniture sprites at the same positions. The four color modes are gaslight, delusion, a cool lucid flash and warm morning light. The switch uses table lookups without rebuilding geometry. Wall and floor aliases add the Panopticon's distorted patterns. The lantern flame and instrument recoil are drawn in screen space after the world.
