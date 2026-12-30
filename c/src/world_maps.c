/* world_maps.c — 4-Act Non-Orthogonal Convex-Sector Portal Campaign ("The Quiet Ward — Director's Cut")
 * Part of noom v1.1 — Apache-2.0
 * Bit-for-bit identical to npk/src/world_maps.npk; zero floats.
 */
#include "noom.h"

typedef struct {
    int32_t x;
    int32_t y;
} MapVert;

static MapVert mv(int32_t gx, int32_t gy) {
    MapVert v;
    v.x = gx * 65536;
    v.y = gy * 65536;
    return v;
}

static int32_t push_sector_ring(
    EngineState *st,
    const MapVert *verts,
    const int32_t *ring,
    int32_t n,
    int32_t fl_q16,
    int32_t cl_q16,
    int32_t tgt_q16,
    int32_t fl_tex,
    int32_t cl_tex,
    int32_t wall_tex,
    int32_t upper_tex,
    int32_t light,
    int32_t special,
    int32_t tag
) {
    int32_t first_w = st->wall_count;
    for (int32_t i = 0; i < n; i++) {
        int32_t ni = (i + 1 >= n) ? 0 : (i + 1);
        MapVert a = verts[ring[i]];
        MapVert b = verts[ring[ni]];
        int32_t len_fx = fx_hypot(b.x - a.x, b.y - a.y);
        int32_t usc = (int32_t)asr64((int64_t)len_fx * 32LL, 16);
        if (usc < 16) { usc = 16; }
        if (st->wall_count < MAX_WALLS) {
            Wall *w = &st->walls[st->wall_count++];
            w->x0 = a.x;
            w->y0 = a.y;
            w->x1 = b.x;
            w->y1 = b.y;
            w->portal_sec = -1;
            w->tex_main = wall_tex;
            w->tex_upper = upper_tex;
            w->tex_mid = -1;
            w->u_scale = usc;
            w->blocks_move = 0;
        }
    }
    int32_t sec_id = st->sector_count;
    if (st->sector_count < MAX_SECTORS) {
        Sector *s = &st->sectors[st->sector_count++];
        s->first_wall = first_w;
        s->wall_count = n;
        s->floor_h = fl_q16;
        s->ceil_h = cl_q16;
        s->base_floor_h = fl_q16;
        s->base_ceil_h = cl_q16;
        s->target_h = tgt_q16;
        s->floor_tex = fl_tex;
        s->ceil_tex = cl_tex;
        s->light = light;
        s->special = special;
        s->tag = tag;
        s->active = 0;
        s->timer = 0;
    }
    return sec_id;
}

static void link_reciprocal_portals(EngineState *st) {
    int32_t ns = st->sector_count;
    for (int32_t s1 = 0; s1 < ns; s1++) {
        int32_t fw1 = st->sectors[s1].first_wall;
        int32_t wc1 = st->sectors[s1].wall_count;
        for (int32_t k1 = 0; k1 < wc1; k1++) {
            int32_t wi1 = fw1 + k1;
            if (st->walls[wi1].portal_sec < 0) {
                int32_t ax0 = st->walls[wi1].x0;
                int32_t ay0 = st->walls[wi1].y0;
                int32_t ax1 = st->walls[wi1].x1;
                int32_t ay1 = st->walls[wi1].y1;
                for (int32_t s2 = s1 + 1; s2 < ns; s2++) {
                    int32_t fw2 = st->sectors[s2].first_wall;
                    int32_t wc2 = st->sectors[s2].wall_count;
                    for (int32_t k2 = 0; k2 < wc2; k2++) {
                        int32_t wi2 = fw2 + k2;
                        if ((st->walls[wi2].x0 == ax1) && (st->walls[wi2].y0 == ay1) &&
                            (st->walls[wi2].x1 == ax0) && (st->walls[wi2].y1 == ay0)) {
                            st->walls[wi1].portal_sec = s2;
                            st->walls[wi2].portal_sec = s1;
                        }
                    }
                }
            }
        }
    }
}

static void set_portal_mid_grate(EngineState *st, int32_t sec_a, int32_t sec_b, int32_t mid_tex, int32_t blocks) {
    int32_t nw = st->wall_count;
    int32_t fa = st->sectors[sec_a].first_wall;
    int32_t ca = st->sectors[sec_a].wall_count;
    int32_t fb = st->sectors[sec_b].first_wall;
    int32_t cb = st->sectors[sec_b].wall_count;
    for (int32_t wi = 0; wi < nw; wi++) {
        int32_t p = st->walls[wi].portal_sec;
        if ((p == sec_b) || (p == sec_a)) {
            bool in_a = (wi >= fa) && (wi < (fa + ca)) && (p == sec_b);
            bool in_b = (wi >= fb) && (wi < (fb + cb)) && (p == sec_a);
            if (in_a || in_b) {
                st->walls[wi].tex_mid = mid_tex;
                st->walls[wi].blocks_move = blocks;
            }
        }
    }
}

static void spawn_ent(EngineState *st, int32_t kind, int32_t gx_num, int32_t gy_num, int32_t sec, int32_t hp, int32_t ang) {
    if (st->entity_count >= MAX_ENTITIES) { return; }
    int32_t rad = 22938;
    if (kind == 4) { rad = 32768; }
    if (kind >= 5) { rad = 16384; }
    Entity *e = &st->entities[st->entity_count++];
    e->kind = kind;
    e->state = 0;
    e->x = gx_num * 32768;
    e->y = gy_num * 32768;
    e->z = 0;
    e->vx = 0;
    e->vy = 0;
    e->sector = sec;
    e->angle = ang & 4095;
    e->hp = hp;
    e->timer = 0;
    e->radius = rad;
}

bool point_in_sector(const Sector *sectors, int32_t sector_count, const Wall *walls, int32_t sec_id, int32_t px, int32_t py) {
    if ((sec_id < 0) || (sec_id >= sector_count)) { return false; }
    int32_t fw = sectors[sec_id].first_wall;
    int32_t wc = sectors[sec_id].wall_count;
    for (int32_t i = 0; i < wc; i++) {
        Wall w = walls[fw + i];
        int64_t ex = (int64_t)(w.x1 - w.x0);
        int64_t ey = (int64_t)(w.y1 - w.y0);
        int64_t dx = (int64_t)(px - w.x0);
        int64_t dy = (int64_t)(py - w.y0);
        int64_t cross = (ex * dy) - (ey * dx);
        if (cross < -16777216LL) { return false; }
    }
    return true;
}

int32_t find_sector_containing(const Sector *sectors, int32_t sector_count, const Wall *walls, int32_t hint_sec, int32_t px, int32_t py) {
    if (point_in_sector(sectors, sector_count, walls, hint_sec, px, py)) {
        return hint_sec;
    }
    for (int32_t i = 0; i < sector_count; i++) {
        if (point_in_sector(sectors, sector_count, walls, i, px, py)) {
            return i;
        }
    }
    return hint_sec;
}

void load_campaign_level(EngineState *st, int32_t level_num, bool fresh_run) {
    int32_t lv = clamp_i32(level_num, 1, 4);
    st->sector_count = 0;
    st->wall_count = 0;
    st->entity_count = 0;

    MapVert v[32];
    int vn = 0;

    st->level_num = lv;
    st->level_tic = 0;
    st->lucid_flash_tics = 0;
    st->delusion_spike_tics = 0;
    st->awakened = 0;
    st->campaign_complete = 0;
    st->pending_sfx = 0;

    if (fresh_run) {
        st->tic = 0;
        st->rng = 1313820493U;
        st->foes_dissolved = 0;
        st->secrets_found = 0;
        st->secrets_total = 2;
        st->journals_read = 0;
        st->automap_on = 0;
        st->player.hp = 100;
        st->player.lucidity = 78;
        st->player.oil = 60;
        st->player.weapon = 1;
        st->player.bob_phase = 0;
        st->banner_id = 0;
        st->banner_tics = 0;
    }
    st->player.has_key = 0;
    st->player.wpn_cooldown = 0;
    st->player.wpn_frame = 0;
    st->player.vx = 0;
    st->player.vy = 0;
    st->player.hurt_tics = 0;
    st->player.muzzle_light = 0;
    st->player.turn_glance = 0;

    if (lv == 1) {
        v[vn++] = mv(-3, -6); v[vn++] = mv( 3, -6); v[vn++] = mv( 6, -3); v[vn++] = mv( 6,  3);
        v[vn++] = mv( 3,  6); v[vn++] = mv(-3,  6); v[vn++] = mv(-6,  3); v[vn++] = mv(-6, -3);
        v[vn++] = mv(-9, -2); v[vn++] = mv(-9,  2);
        v[vn++] = mv(11, -3); v[vn++] = mv(11,  3);
        v[vn++] = mv(-3, -8); v[vn++] = mv( 3, -8);
        v[vn++] = mv(-5,-13); v[vn++] = mv(-3,-18); v[vn++] = mv( 3,-18); v[vn++] = mv( 5,-13);
        v[vn++] = mv(-3,-23); v[vn++] = mv( 3,-23);
        v[vn++] = mv(14, -2); v[vn++] = mv(14,  2);

        const int32_t r0[8] = {0, 1, 2, 3, 4, 5, 6, 7};
        const int32_t r1[4] = {8, 7, 6, 9};
        const int32_t r2[4] = {2, 10, 11, 3};
        const int32_t r3[4] = {12, 13, 1, 0};
        const int32_t r4[6] = {14, 15, 16, 17, 13, 12};
        const int32_t r5[4] = {18, 19, 16, 15};
        const int32_t r6[4] = {10, 20, 21, 11};

        (void)push_sector_ring(st, v, r0, 8, 0,     229376, 229376, 4,  6,  0,  2, 24, 0, 0);
        (void)push_sector_ring(st, v, r1, 4, 16384, 262144, 262144, 2, 99,  9,  2, 28, 3, 0);
        (void)push_sector_ring(st, v, r2, 4, 16384, 196608, 196608, 4,  6, 10,  0, 22, 0, 0);
        (void)push_sector_ring(st, v, r3, 4, 0,          0, 212992, 5,  7,  7,  7, 18, 1, 1);
        (void)push_sector_ring(st, v, r4, 6, 0,     229376, 229376, 5,  6,  1,  0, 21, 0, 0);
        (void)push_sector_ring(st, v, r5, 4, 24576, 212992, 212992, 5,  6,  2,  2, 26, 5, 0);
        (void)push_sector_ring(st, v, r6, 4, 16384,  16384, 196608, 4,  6, 10, 10, 27, 6, 0);

        link_reciprocal_portals(st);
        set_portal_mid_grate(st, 0, 1, 8, 1);

        st->player.x = 0;
        st->player.y = 4 * 65536;
        st->player.angle = 3072;
        st->player.sector = 0;

        spawn_ent(st,  1,  3,  -3, 0, 35, 1024);
        spawn_ent(st,  1, 16,   0, 2, 35, 2048);
        spawn_ent(st,  7, 19,   0, 2,  1,    0);
        spawn_ent(st, 10, 25,   0, 6,  1,    0);
        spawn_ent(st,  6, -4,   2, 0,  1,    0);
        spawn_ent(st,  3,  0, -26, 4, 45, 1024);
        spawn_ent(st,  1, -4, -30, 4, 35, 1024);
        spawn_ent(st,  5,  0, -21, 4,  1,    0);

        st->banner_id = 1;
        st->banner_tics = 95;
    } else if (lv == 2) {
        v[vn++] = mv(-4, -2); v[vn++] = mv( 4, -2); v[vn++] = mv( 4,  5); v[vn++] = mv(-4,  5);
        v[vn++] = mv(-8, -8); v[vn++] = mv(-4,-14); v[vn++] = mv( 4,-14); v[vn++] = mv( 8, -8);
        v[vn++] = mv(-12,-11);v[vn++] = mv(-12, -4);v[vn++] = mv(12,-11); v[vn++] = mv(12, -4);
        v[vn++] = mv(-3,-18); v[vn++] = mv( 3,-18); v[vn++] = mv(-3,-24); v[vn++] = mv( 3,-24);
        v[vn++] = mv(15,-10); v[vn++] = mv(15, -5);

        const int32_t g0[4] = {0, 1, 2, 3};
        const int32_t g1[6] = {4, 5, 6, 7, 1, 0};
        const int32_t g2[4] = {8, 4, 0, 9};
        const int32_t g3[4] = {7, 10, 11, 1};
        const int32_t g4[4] = {12, 13, 6, 5};
        const int32_t g5[4] = {14, 15, 13, 12};
        const int32_t g6[4] = {10, 16, 17, 11};

        (void)push_sector_ring(st, v, g0, 4,  0,     229376, 229376, 5,  6,  0, 2, 22, 0, 0);
        (void)push_sector_ring(st, v, g1, 6,  0,     275251, 275251, 5,  6,  1, 2, 20, 0, 0);
        (void)push_sector_ring(st, v, g2, 4, -49152, 262144, 262144, 2, 99,  9, 3, 25, 3, 0);
        (void)push_sector_ring(st, v, g3, 4,  16384, 212992, 212992, 4,  6, 10, 0, 22, 0, 0);
        (void)push_sector_ring(st, v, g4, 4,  16384, 262144,  52428, 4,  6,  7, 2, 24, 2, 0);
        (void)push_sector_ring(st, v, g5, 4,  52428, 262144, 262144, 5,  6,  1, 2, 26, 5, 0);
        (void)push_sector_ring(st, v, g6, 4,  16384,  16384, 212992, 4,  6,  1, 1, 27, 6, 0);

        link_reciprocal_portals(st);
        set_portal_mid_grate(st, 1, 2, 8, 1);

        st->player.x = 0;
        st->player.y = 3 * 65536;
        st->player.angle = 3072;
        st->player.sector = 0;

        spawn_ent(st,  2, -5, -16, 1, 55,  512);
        spawn_ent(st,  2,  5, -16, 1, 55, 1536);
        spawn_ent(st,  3,  0, -22, 1, 45, 1024);
        spawn_ent(st,  5,  5, -10, 1,  1,    0);
        spawn_ent(st,  6, 16, -14, 3,  1,    0);
        spawn_ent(st, 10, 27, -15, 6,  1,    0);

        st->banner_id = 2;
        st->banner_tics = 95;
    } else if (lv == 3) {
        v[vn++] = mv(-4, -1); v[vn++] = mv( 4, -1); v[vn++] = mv( 4,  5); v[vn++] = mv(-4,  5);
        v[vn++] = mv(-9, -8); v[vn++] = mv(-4,-16); v[vn++] = mv( 4,-16); v[vn++] = mv( 9, -8);
        v[vn++] = mv(-3,-21); v[vn++] = mv( 3,-21);

        const int32_t p0[4] = {0, 1, 2, 3};
        const int32_t p1[6] = {4, 5, 6, 7, 1, 0};
        const int32_t p2[4] = {8, 9, 6, 5};

        (void)push_sector_ring(st, v, p0, 4, 0,     245760, 245760, 14, 14, 15, 15, 21, 4, 0);
        (void)push_sector_ring(st, v, p1, 6, 0,     311296, 311296, 14, 99, 13, 15, 24, 4, 1);
        (void)push_sector_ring(st, v, p2, 4, 16384, 245760, 245760, 14,  6, 11, 15, 28, 5, 0);

        link_reciprocal_portals(st);

        st->player.x = 0;
        st->player.y = 3 * 65536;
        st->player.angle = 3072;
        st->player.sector = 0;
        st->delusion_spike_tics = 9999;

        spawn_ent(st, 4,  0, -17, 1, 110, 1024);
        spawn_ent(st, 3, -9, -14, 1,  40,  512);
        spawn_ent(st, 2,  9, -14, 1,  45, 1536);
        spawn_ent(st, 6,  0,   3, 0,   1,    0);

        st->banner_id = 3;
        st->banner_tics = 95;
    } else {
        st->awakened = 1;
        st->player.lucidity = 100;
        st->player.hp = 100;
        st->player.weapon = 3;

        v[vn++] = mv(-4, -6); v[vn++] = mv( 4, -6); v[vn++] = mv( 7, -3); v[vn++] = mv( 7,  3);
        v[vn++] = mv( 4,  6); v[vn++] = mv(-4,  6); v[vn++] = mv(-7,  3); v[vn++] = mv(-7, -3);
        v[vn++] = mv(-4,-12); v[vn++] = mv( 4,-12);

        const int32_t c0[8] = {0, 1, 2, 3, 4, 5, 6, 7};
        const int32_t c1[4] = {8, 9, 1, 0};

        (void)push_sector_ring(st, v, c0, 8, 0, 262144, 262144, 4, 99, 11, 11, 30, 0, 0);
        (void)push_sector_ring(st, v, c1, 4, 0, 262144, 262144, 5, 99, 12, 11, 31, 5, 0);

        link_reciprocal_portals(st);

        st->player.x = 0;
        st->player.y = 4 * 65536;
        st->player.angle = 3072;
        st->player.sector = 0;

        spawn_ent(st, 1, -5, -2, 0, 50, 0);
        spawn_ent(st, 2,  5, -2, 0, 50, 0);
        spawn_ent(st, 3, -3, -8, 0, 50, 0);
        spawn_ent(st, 4,  3, -8, 0, 50, 0);

        st->banner_id = 4;
        st->banner_tics = 180;
    }

    int32_t fl0 = st->sectors[st->player.sector].floor_h;
    st->player.z = fl0;
    st->player.eye_z = fl0 + 42598;
    for (int32_t ei = 0; ei < st->entity_count; ei++) {
        int32_t es = st->entities[ei].sector;
        st->entities[ei].z = st->sectors[es].floor_h;
    }
}
