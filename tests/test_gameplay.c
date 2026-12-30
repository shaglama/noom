/* Exercise long, interrupted and off-route play under AddressSanitizer and UBSan. */
#include "noom.h"
#include <assert.h>
#include <stdio.h>

static TrigTable trig;
static AssetBank assets;
static EngineState state;
static RenderBuffers buffers;

static void step(int32_t fwd, int32_t strafe, int32_t turn, uint32_t buttons, int32_t weapon) {
    sim_step(&state, &trig, (InputCmd){fwd, strafe, turn, buttons, weapon});
    assert(state.entity_count <= 16); /* Campaign spawns and live shots only. */
    assert(point_in_sector(state.sectors, state.sector_count, state.walls,
                           state.player.sector, state.player.x, state.player.y));
}

static void start(int32_t act) {
    load_campaign_level(&state, act, true);
    state.screen_mode = MODE_PLAYING;
}

static void test_gate(void) {
    start(1);
    state.player.y = -5 * FX_ONE;
    state.entities[0].state = 4;
    render_frame(&buffers, &assets, &state, &trig);
    uint64_t closed = hash_framebuffer(&buffers);
    state.entities[5].state = 4;
    render_frame(&buffers, &assets, &state, &trig);
    assert(closed == hash_framebuffer(&buffers));
    state.entities[5].state = 0;
    step(0, 0, 0, 1, 3);
    assert(state.entities[5].hp == 45 && state.entities[5].state == 0);
    step(0, 0, 0, 2, -1);
    assert(state.sectors[3].active == 0 && state.banner_id == 5);
    state.player.has_key = 1;
    step(0, 0, 0, 2, -1);
    for (int i = 0; i < 24; i++) { step(0, 0, 0, 0, -1); }
    assert(state.sectors[3].active == 2 && state.entities[5].state == 1);
    step(0, 0, 0, 1, 3);
    assert(state.foes_dissolved == 1);
}

static void test_gallery(void) {
    start(2);
    state.player.sector = 3;
    state.player.x = 11 * FX_ONE;
    state.player.y = -15 * FX_HALF;
    state.player.z = state.sectors[3].floor_h;
    state.player.angle = 0;
    for (int i = 0; i < 20; i++) { step(128, 0, 0, 2, -1); }
    assert(state.secrets_found == 1 && state.journals_read == 1);

    start(2);
    state.player.sector = 1;
    state.player.y = -13 * FX_ONE;
    step(0, 0, 0, 2, -1);
    assert(state.sectors[4].active == 1);
    for (int i = 0; i < 210; i++) { step(0, 0, 0, 0, -1); }
    assert(state.sectors[4].active == 0 && state.sectors[4].floor_h == state.sectors[4].base_floor_h);
    for (int i = 0; i < 28; i++) { step(128, 0, 0, 0, -1); }
    assert(state.screen_mode == MODE_INTERMISSION && state.intermission_next == 3);
}

static void test_warden(void) {
    start(3);
    for (int i = 0; i < 20000; i++) { step(0, 0, 0, 0, -1); }
    assert(state.player.hp == 1);
    for (int weapon = 1; weapon <= 3; weapon += 2) {
        start(3);
        state.entities[0].hp = 30;
        step(0, 0, 0, 9, weapon);
        for (int i = 0; i < 40 && state.level_num == 3; i++) { step(0, 0, 0, 0, -1); }
        assert(state.awakened && !state.automap_on && state.pending_sfx == (1 << 10));
    }
}

int main(void) {
    init_trig_table(&trig);
    init_asset_bank(&assets);
    init_render_buffers(&buffers);
    test_gate();
    test_gallery();
    test_warden();
    uint32_t seed = 173;
    for (int act = 1; act <= 4; act++) {
        start(act);
        for (int i = 0; i < 3000; i++) {
            uint32_t r = prng_next(&seed);
            step((int32_t)(r & 511) - 256, (int32_t)((r >> 9) & 511) - 256,
                 (int32_t)((r >> 18) & 511) - 256, (r >> 27) | (i % 127 == 0 ? BTN_PAUSE : 0),
                 (int32_t)(r % 5) - 1);
            if (i % 127 == 1) { step(0, 0, 0, BTN_PAUSE, -1); }
            if (state.screen_mode != MODE_PLAYING && state.screen_mode != MODE_PAUSED) { start(act); }
            if (i % 8 == 0) { render_frame(&buffers, &assets, &state, &trig); }
        }
    }
    puts("PASS: C campaign regressions, 20,000 combat tics and 12,000 mixed inputs.");
    return 0;
}
