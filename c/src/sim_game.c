/* sim_game.c — Deterministic Q16.16 Physics, Title/Intermission/Epilogue State Machine, Secrets, Lucid Flashes & AI
 * Part of noom v1.1 ("The Quiet Ward — Director's Cut") — Apache-2.0
 * Zero floating point; 1-to-1 lockstep twin of npk/src/sim_game.npk.
 */
#include "noom.h"

bool is_lucid_reality(const EngineState *st) {
    return (st->awakened != 0) || (st->lucid_flash_tics > 0);
}

bool is_delusion_active(const EngineState *st) {
    if (is_lucid_reality(st)) { return false; }
    if (st->level_num == 3) { return true; }
    if (st->delusion_spike_tics > 0) { return true; }
    if (st->player.lucidity < 35) { return true; }
    return false;
}

int32_t active_colormap_id(const EngineState *st) {
    if (st->awakened != 0) { return 3; }
    if (st->lucid_flash_tics > 0) { return 2; }
    if (is_delusion_active(st)) { return 1; }
    return 0;
}

/* A segment between points in a convex sector cannot cross a wall.
 * Otherwise check both sides of each solid edge, including closed portals. */
static bool clear_shot(const EngineState *st, int32_t idx) {
    Entity e = st->entities[idx];
    if (e.sector == st->player.sector) { return true; }
    int64_t dx = e.x - st->player.x;
    int64_t dy = e.y - st->player.y;
    for (int32_t i = 0; i < st->wall_count; i++) {
        Wall w = st->walls[i];
        bool solid = (w.portal_sec < 0) || (w.blocks_move != 0);
        if (!solid) {
            Sector next_sec = st->sectors[w.portal_sec];
            solid = (next_sec.ceil_h - next_sec.floor_h) < 49152;
        }
        if (solid) {
            int64_t ax = w.x0 - st->player.x;
            int64_t ay = w.y0 - st->player.y;
            int64_t wx = w.x1 - w.x0;
            int64_t wy = w.y1 - w.y0;
            int64_t den = dx * wy - dy * wx;
            int64_t t = ax * wy - ay * wx;
            int64_t u = ax * dy - ay * dx;
            if (((t > 0) && (t < den) && (u >= 0) && (u <= den)) ||
                ((t < 0) && (t > den) && (u <= 0) && (u >= den))) { return false; }
        }
    }
    return true;
}

static bool can_occupy_pos(const EngineState *st, int32_t cur_sec, int32_t nx, int32_t ny, int32_t cur_z, int32_t radius) {
    int32_t target_sec = find_sector_containing(st->sectors, st->sector_count, st->walls, cur_sec, nx, ny);
    if (!point_in_sector(st->sectors, st->sector_count, st->walls, target_sec, nx, ny)) {
        return false;
    }
    Sector ts = st->sectors[target_sec];
    if ((ts.floor_h - cur_z) > 27525) { return false; }
    if ((ts.ceil_h - ts.floor_h) < 49152) { return false; }

    for (int32_t pass_idx = 0; pass_idx < 2; pass_idx++) {
        int32_t chk_sec = (pass_idx == 1) ? target_sec : cur_sec;
        if ((pass_idx == 0) || (target_sec != cur_sec)) {
            int32_t fw = st->sectors[chk_sec].first_wall;
            int32_t wc = st->sectors[chk_sec].wall_count;
            for (int32_t i = 0; i < wc; i++) {
                Wall w = st->walls[fw + i];
                bool blocking = (w.portal_sec < 0) || (w.blocks_move != 0);
                if (!blocking && (w.portal_sec >= 0)) {
                    Sector ps = st->sectors[w.portal_sec];
                    if ((ps.floor_h - cur_z) > 27525) { blocking = true; }
                    if ((ps.ceil_h - ps.floor_h) < 49152) { blocking = true; }
                    if ((ps.ceil_h - cur_z) < 49152) { blocking = true; }
                }
                if (blocking) {
                    int64_t wx = (int64_t)(w.x1 - w.x0);
                    int64_t wy = (int64_t)(w.y1 - w.y0);
                    int64_t len2 = asr64((wx * wx) + (wy * wy), 16);
                    if (len2 > 0) {
                        int64_t px = (int64_t)(nx - w.x0);
                        int64_t py = (int64_t)(ny - w.y0);
                        int64_t dot = asr64((px * wx) + (py * wy), 16);
                        int64_t t_q16 = (dot * 65536LL) / len2;
                        if (t_q16 < 0)     { t_q16 = 0; }
                        if (t_q16 > 65536) { t_q16 = 65536; }
                        int32_t cx = w.x0 + clamp_i64_to_i32(asr64(wx * t_q16, 16));
                        int32_t cy = w.y0 + clamp_i64_to_i32(asr64(wy * t_q16, 16));
                        int64_t dx = nx - cx;
                        int64_t dy = ny - cy;
                        if ((dx * dx + dy * dy) < (int64_t)radius * radius) {
                            return false;
                        }
                    }
                }
            }
        }
    }
    return true;
}

static void trigger_use_ahead(EngineState *st, const TrigTable *trig) {
    int32_t fx = trig_cos(trig, st->player.angle);
    int32_t fy = trig_sin(trig, st->player.angle);
    for (int32_t step = 1; step <= 3; step++) {
        int32_t reach = step * 45875;
        int32_t px = st->player.x + fx_mul(fx, reach);
        int32_t py = st->player.y + fx_mul(fy, reach);
        int32_t sec = find_sector_containing(st->sectors, st->sector_count, st->walls, st->player.sector, px, py);
        if ((sec >= 0) && (sec < st->sector_count)) {
            int32_t sp = st->sectors[sec].special;
            if ((sp == 1) || (sp == 2)) {
                if ((st->sectors[sec].tag == 1) && (st->player.has_key == 0)) {
                    st->banner_id = 5;
                    st->banner_tics = 55;
                } else if (st->sectors[sec].active == 0) {
                    st->sectors[sec].active = 1;
                    st->pending_sfx |= (1 << 6);
                    st->banner_id = 6;
                    st->banner_tics = 45;
                }
                return;
            }
            if (sp == 6) {
                if (st->sectors[sec].active == 0) {
                    st->sectors[sec].active = 1;
                    st->secrets_found += 1;
                    st->pending_sfx |= (1 << 6) | (1 << 8);
                    st->banner_id = 11;
                    st->banner_tics = 80;
                }
                return;
            }
        }
    }
}

static void awaken(EngineState *st) {
    load_campaign_level(st, 4, false);
    st->automap_on = 0;
    st->pending_sfx = 1 << 10;
}

/* Returns true when the hit replaced the current map and invalidated entity indices. */
static bool hit_foe(EngineState *st, int32_t idx, int32_t dmg) {
    st->entities[idx].hp -= dmg;
    st->entities[idx].state = 3;
    st->entities[idx].timer = 8;
    st->pending_sfx |= (1 << 9);
    if (st->entities[idx].hp > 0) { return false; }
    st->entities[idx].state = 4;
    st->foes_dissolved += 1;
    st->player.lucidity = clamp_i32(st->player.lucidity + 8, 0, 100);
    if (st->entities[idx].kind != 4) { return false; }
    awaken(st);
    return true;
}

static void fire_player_instrument(EngineState *st, const TrigTable *trig) {
    int32_t w = st->player.weapon;
    if (st->awakened != 0) {
        st->player.wpn_cooldown = 14;
        st->player.wpn_frame = 10;
        st->pending_sfx |= (1 << 5);
        st->banner_id = 8;
        st->banner_tics = 70;
        return;
    }

    int32_t cost = 0;
    int32_t cd = 12;
    int32_t dmg = 22;
    int32_t max_range = 1048576;
    if (w == 0) {
        cost = 0; cd = 10; dmg = 26; max_range = 114688;
        st->pending_sfx |= (1 << 1);
    } else if (w == 1) {
        cost = 3; cd = 13; dmg = 30;
    } else if (w == 2) {
        cost = 5; cd = 16; dmg = 38; max_range = 589824;
    } else {
        cost = 6; cd = 18; dmg = 50; max_range = 1310720;
    }

    if (st->player.oil < cost) {
        st->player.weapon = 0;
        w = 0;
        cost = 0; cd = 10; dmg = 26; max_range = 114688;
        st->pending_sfx |= (1 << 1);
    }
    st->player.oil -= cost;
    st->player.wpn_cooldown = cd;
    st->player.wpn_frame = 10;

    if (w == 1) { st->player.muzzle_light = 10; }
    if (w == 2) { st->player.muzzle_light = 6; }
    if (w == 3) { st->player.muzzle_light = 12; }

    int32_t fx = trig_cos(trig, st->player.angle);
    int32_t fy = trig_sin(trig, st->player.angle);

    if (w == 1) {
        st->pending_sfx |= (1 << 2);
        if (st->entity_count < MAX_ENTITIES) {
            Entity e;
            e.kind = 8;
            e.state = 1;
            e.x = st->player.x + fx_mul(fx, 24576);
            e.y = st->player.y + fx_mul(fy, 24576);
            e.z = st->player.z + 32768;
            e.vx = fx_mul(fx, 26214);
            e.vy = fx_mul(fy, 26214);
            e.sector = st->player.sector;
            e.angle = st->player.angle;
            e.hp = dmg;
            e.timer = 55;
            e.radius = 12288;
            st->entities[st->entity_count++] = e;
        }
        return;
    }

    if (w == 2) { st->pending_sfx |= (1 << 3); }
    if (w == 3) { st->pending_sfx |= (1 << 4); }

    int32_t cone_tol = 180;
    if (w == 0) { cone_tol = 380; }
    if (w == 2) { cone_tol = 340; }

    int32_t best_idx = -1;
    int32_t best_dist = max_range;
    int32_t ent_count = st->entity_count;
    for (int32_t i = 0; i < ent_count; i++) {
        int32_t ek = st->entities[i].kind;
        if ((ek >= 1) && (ek <= 4) && (st->entities[i].state != 4)) {
            int32_t dx = st->entities[i].x - st->player.x;
            int32_t dy = st->entities[i].y - st->player.y;
            int32_t dist = fx_hypot(dx, dy);
            if ((dist <= best_dist) && (dist > 0)) {
                int32_t aim = bam12_atan2(dy, dx);
                int32_t adiff = (aim - st->player.angle) & 4095;
                if (adiff > 2048) { adiff = 4096 - adiff; }
                if ((adiff <= cone_tol) && (clear_shot(st, i))) {
                    best_dist = dist;
                    best_idx = i;
                }
            }
        }
    }

    if (best_idx >= 0) {
        (void)hit_foe(st, best_idx, dmg);
    }
}

static void update_sectors(EngineState *st, const TrigTable *trig) {
    for (int32_t i = 0; i < st->sector_count; i++) {
        int32_t sp = st->sectors[i].special;
        if (sp == 1) {
            if (st->sectors[i].active == 1) {
                st->sectors[i].ceil_h += 9830;
                if (st->sectors[i].ceil_h >= st->sectors[i].target_h) {
                    st->sectors[i].ceil_h = st->sectors[i].target_h;
                    st->sectors[i].active = 2;
                    st->sectors[i].timer = 140;
                }
            } else if (st->sectors[i].active == 2) {
                if (st->sectors[i].timer > 0) {
                    st->sectors[i].timer -= 1;
                } else if (st->player.sector != i) {
                    st->sectors[i].active = 3;
                }
            } else if (st->sectors[i].active == 3) {
                if (st->player.sector == i) {
                    st->sectors[i].active = 1;
                } else {
                    st->sectors[i].ceil_h -= 6553;
                    if (st->sectors[i].ceil_h <= st->sectors[i].base_ceil_h) {
                        st->sectors[i].ceil_h = st->sectors[i].base_ceil_h;
                        st->sectors[i].active = 0;
                    }
                }
            }
        } else if (sp == 2) {
            if ((st->player.sector == i) && (st->sectors[i].active == 0)) {
                st->sectors[i].active = 1;
                st->pending_sfx |= (1 << 6);
            }
            if (st->sectors[i].active == 1) {
                st->sectors[i].floor_h += 3276;
                if (st->sectors[i].floor_h >= st->sectors[i].target_h) {
                    st->sectors[i].floor_h = st->sectors[i].target_h;
                    st->sectors[i].active = 2;
                    st->sectors[i].timer = 175;
                }
            } else if (st->sectors[i].active == 2) {
                if (st->sectors[i].timer > 0) {
                    st->sectors[i].timer--;
                } else if (st->player.sector != i) {
                    st->sectors[i].active = 3;
                    st->pending_sfx |= (1 << 6);
                }
            } else if (st->sectors[i].active == 3) {
                st->sectors[i].floor_h -= 3276;
                if (st->sectors[i].floor_h <= st->sectors[i].base_floor_h) {
                    st->sectors[i].floor_h = st->sectors[i].base_floor_h;
                    st->sectors[i].active = 0;
                }
            }
        } else if (sp == 4) {
            int32_t ph = ((st->level_tic * 36) + (st->sectors[i].tag * 1024)) & 4095;
            int32_t wave = fx_mul(trig_sin(trig, ph), 26214);
            st->sectors[i].ceil_h = st->sectors[i].base_ceil_h + wave;
        } else if (sp == 6) {
            if (st->sectors[i].active == 1) {
                st->sectors[i].ceil_h += 9830;
                if (st->sectors[i].ceil_h >= st->sectors[i].target_h) {
                    st->sectors[i].ceil_h = st->sectors[i].target_h;
                    st->sectors[i].active = 2;
                }
            }
        }
    }
}

static void update_entities(EngineState *st, const TrigTable *trig) {
    bool lucid = is_lucid_reality(st);
    int32_t ent_count = st->entity_count;
    for (int32_t i = 0; i < ent_count; i++) {
        int32_t ek = st->entities[i].kind;
        int32_t est = st->entities[i].state;

        if ((((ek >= 5) && (ek <= 7)) || (ek == 10)) && (est != 4)) {
            int32_t pd = fx_hypot(st->entities[i].x - st->player.x, st->entities[i].y - st->player.y);
            if (pd < 42598) {
                st->entities[i].state = 4;
                st->pending_sfx |= (1 << 8);
                if (ek == 5) {
                    st->player.hp = clamp_i32(st->player.hp + 25, 0, 100);
                    st->player.lucidity = clamp_i32(st->player.lucidity + 30, 0, 100);
                    st->lucid_flash_tics = 32;
                    st->pending_sfx |= (1 << 7);
                    st->banner_id = 7;
                    st->banner_tics = 85;
                }
                if (ek == 6) {
                    st->player.oil = clamp_i32(st->player.oil + 35, 0, 100);
                }
                if (ek == 7) {
                    st->player.has_key = 1;
                    st->banner_id = 9;
                    st->banner_tics = 70;
                }
                if (ek == 10) {
                    st->journals_read += 1;
                    st->player.lucidity = clamp_i32(st->player.lucidity + 15, 0, 100);
                    st->lucid_flash_tics = max_i32(st->lucid_flash_tics, 16);
                    st->banner_id = 12;
                    st->banner_tics = 90;
                }
            }
        } else if ((ek == 8) || (ek == 9)) {
            if ((est != 4) && (st->entities[i].timer > 0)) {
                st->entities[i].timer -= 1;
                int32_t nx = st->entities[i].x + st->entities[i].vx;
                int32_t ny = st->entities[i].y + st->entities[i].vy;
                if (!can_occupy_pos(st, st->entities[i].sector, nx, ny, st->entities[i].z, 8192)) {
                    st->entities[i].state = 4;
                } else {
                    st->entities[i].x = nx;
                    st->entities[i].y = ny;
                    st->entities[i].sector = find_sector_containing(st->sectors, st->sector_count, st->walls, st->entities[i].sector, nx, ny);
                    if (ek == 8) {
                        for (int32_t fi = 0; fi < st->entity_count; fi++) {
                            int32_t fk = st->entities[fi].kind;
                            if ((fk >= 1) && (fk <= 4) && (st->entities[fi].state != 4)) {
                                if (fx_hypot(nx - st->entities[fi].x, ny - st->entities[fi].y) < 36044) {
                                    st->entities[i].state = 4;
                                    if (hit_foe(st, fi, st->entities[i].hp)) { return; }
                                    break;
                                }
                            }
                        }
                    } else {
                        if (lucid) {
                            st->entities[i].state = 4;
                        } else if (fx_hypot(nx - st->player.x, ny - st->player.y) < 29491) {
                            st->entities[i].state = 4;
                            st->player.hp = clamp_i32(st->player.hp - 9, 1, 100);
                            st->player.lucidity = clamp_i32(st->player.lucidity - 5, 5, 100);
                            st->player.hurt_tics = 8;
                        }
                    }
                }
                if (st->entities[i].timer <= 0) { st->entities[i].state = 4; }
            }
        } else if ((ek >= 1) && (ek <= 4) && (est != 4)) {
            if (!lucid) {
                if (st->entities[i].timer > 0) {
                    st->entities[i].timer -= 1;
                } else {
                    int32_t dx = st->player.x - st->entities[i].x;
                    int32_t dy = st->player.y - st->entities[i].y;
                    int32_t dist = fx_hypot(dx, dy);
                    if ((dist < 917504) && clear_shot(st, i)) {
                        int32_t ang = bam12_atan2(dy, dx);
                        st->entities[i].angle = ang;
                        st->entities[i].state = 1;
                        int32_t spd = 3604;
                        if (ek == 2) { spd = 2293; }
                        if (ek == 3) { spd = 4259; }
                        if (ek == 4) { spd = 3112; }

                        if (dist > 58982) {
                            int32_t mx = st->entities[i].x + fx_mul(trig_cos(trig, ang), spd);
                            int32_t my = st->entities[i].y + fx_mul(trig_sin(trig, ang), spd);
                            if (can_occupy_pos(st, st->entities[i].sector, mx, my, st->entities[i].z, st->entities[i].radius)) {
                                st->entities[i].x = mx;
                                st->entities[i].y = my;
                                st->entities[i].sector = find_sector_containing(st->sectors, st->sector_count, st->walls, st->entities[i].sector, mx, my);
                                st->entities[i].z = st->sectors[st->entities[i].sector].floor_h;
                            }
                        }

                        uint32_t rv = prng_next(&st->rng);
                        if ((ek == 1) && (dist <= 65536)) {
                            st->player.hp = clamp_i32(st->player.hp - 7, 1, 100);
                            st->player.lucidity = clamp_i32(st->player.lucidity - 4, 5, 100);
                            st->player.hurt_tics = 7;
                            st->entities[i].timer = 24;
                        } else if ((ek >= 2) && (dist < 655360) && ((rv & 31U) == 0U)) {
                            int32_t cfx = trig_cos(trig, ang);
                            int32_t cfy = trig_sin(trig, ang);
                            if (st->entity_count < MAX_ENTITIES) {
                                Entity pe;
                                pe.kind = 9;
                                pe.state = 1;
                                pe.x = st->entities[i].x + fx_mul(cfx, 19660);
                                pe.y = st->entities[i].y + fx_mul(cfy, 19660);
                                pe.z = st->entities[i].z + 32768;
                                pe.vx = fx_mul(cfx, 16384);
                                pe.vy = fx_mul(cfy, 16384);
                                pe.sector = st->entities[i].sector;
                                pe.angle = ang;
                                pe.hp = 9;
                                pe.timer = 65;
                                pe.radius = 10240;
                                st->entities[st->entity_count++] = pe;
                            }
                            st->entities[i].timer = 28;
                        }
                    }
                }
            }
        }
    }

    /* Retire spent shots after iteration, preserving map entity indices and spawn order. */
    int32_t keep = 0;
    for (int32_t i = 0; i < st->entity_count; i++) {
        Entity e = st->entities[i];
        if ((e.state != 4) || ((e.kind != 8) && (e.kind != 9))) {
            if (keep != i) { st->entities[keep] = e; }
            keep++;
        }
    }
    st->entity_count = keep;
}

void sim_step(EngineState *st, const TrigTable *trig, InputCmd cmd) {
    /* Clamp the move inputs to -128..128 (every input source stays inside it). */
    int32_t cmd_fwd = clamp_i32(cmd.fwd, -128, 128);
    int32_t cmd_strafe = clamp_i32(cmd.strafe, -128, 128);
    st->pending_sfx = 0;
    if (st->screen_mode == MODE_PAUSED) {
        if ((cmd.buttons & BTN_PAUSE) != 0U) { st->screen_mode = MODE_PLAYING; }
        return;
    }
    if ((st->screen_mode == MODE_PLAYING) && ((cmd.buttons & BTN_PAUSE) != 0U)) {
        st->screen_mode = MODE_PAUSED;
        return;
    }
    st->tic += 1;

    if (st->screen_mode == MODE_TITLE) {
        st->mode_tics += 1;
        if (st->lucid_flash_tics > 0) { st->lucid_flash_tics -= 1; }
        if ((st->mode_tics % 120) == 75) {
            st->lucid_flash_tics = 8;
            st->pending_sfx |= (1 << 7);
        }
        int32_t orb_ang = (st->mode_tics * 14) & 4095;
        st->player.x = fx_mul(trig_cos(trig, orb_ang), 163840);
        st->player.y = fx_mul(trig_sin(trig, orb_ang), 163840);
        st->player.sector = 0;
        st->player.z = 0;
        st->player.eye_z = 45875;
        st->player.angle = (orb_ang + 1536) & 4095;

        if ((cmd.weapon_req >= 0) && (cmd.weapon_req <= 3)) {
            st->level_num = cmd.weapon_req + 1;
        }
        if ((cmd.buttons & 33U) != 0U) {
            int32_t keep_tic = st->tic;
            int32_t start_lv = clamp_i32(st->level_num, 1, 4);
            load_campaign_level(st, start_lv, true);
            st->tic = keep_tic;
            st->screen_mode = MODE_PLAYING;
            st->mode_tics = 0;
            st->pending_sfx |= (1 << 8);
        }
        return;
    }

    if (st->screen_mode == MODE_INTERMISSION) {
        st->mode_tics += 1;
        if ((st->mode_tics >= 6) && ((cmd.buttons & 35U) != 0U)) {
            int32_t nxt = clamp_i32(st->intermission_next, 1, 4);
            st->screen_mode = MODE_PLAYING;
            st->mode_tics = 0;
            load_campaign_level(st, nxt, false);
            st->pending_sfx |= (1 << 8);
        }
        return;
    }

    if (st->screen_mode == MODE_EPILOGUE) {
        st->mode_tics += 1;
        if ((st->mode_tics >= 20) && ((cmd.buttons & 32U) != 0U)) {
            int32_t keep_t2 = st->tic;
            load_campaign_level(st, 1, true);
            st->tic = keep_t2;
            st->screen_mode = MODE_TITLE;
            st->mode_tics = 0;
        }
        return;
    }

    st->level_tic += 1;

    if (st->banner_tics > 0)          { st->banner_tics -= 1; }
    if (st->lucid_flash_tics > 0)     { st->lucid_flash_tics -= 1; }
    if (st->delusion_spike_tics > 0)  { st->delusion_spike_tics -= 1; }
    if (st->player.hurt_tics > 0)     { st->player.hurt_tics -= 1; }
    if (st->player.wpn_cooldown > 0)  { st->player.wpn_cooldown -= 1; }
    if (st->player.wpn_frame > 0)     { st->player.wpn_frame -= 1; }
    if (st->player.muzzle_light > 0) {
        st->player.muzzle_light -= 2;
        if (st->player.muzzle_light < 0) { st->player.muzzle_light = 0; }
    }

    if (cmd.turn > 12)       { st->player.turn_glance = 1; }
    else if (cmd.turn < -12) { st->player.turn_glance = -1; }
    else                     { st->player.turn_glance = 0; }

    if ((st->awakened == 0) && (st->level_num <= 2) && ((st->level_tic % 135) == 85)) {
        st->lucid_flash_tics = 10;
        st->pending_sfx |= (1 << 7);
        if (st->banner_tics == 0) {
            st->banner_id = 7;
            st->banner_tics = 55;
        }
    }

    if ((cmd.buttons & 8U) != 0U) {
        st->automap_on = 1 - st->automap_on;
    }
    if (((cmd.buttons & 4U) != 0U) && (st->awakened == 0) && (st->lucid_flash_tics == 0) && (st->player.lucidity >= 15)) {
        st->player.lucidity -= 10;
        st->lucid_flash_tics = 18;
        st->pending_sfx |= (1 << 7);
    }

    if ((cmd.weapon_req >= 0) && (cmd.weapon_req <= 3)) {
        if (st->awakened == 0) {
            st->player.weapon = cmd.weapon_req;
        }
    }

    st->player.angle = (st->player.angle + cmd.turn) & 4095;
    int32_t fx = trig_cos(trig, st->player.angle);
    int32_t fy = trig_sin(trig, st->player.angle);
    int32_t rx = 0 - fy;
    int32_t ry = fx;

    int32_t move_scale = ((cmd.buttons & 16U) != 0U) ? 156 : 110;
    int32_t wish_vx = (((cmd_fwd * fx) / 1024) * move_scale / 64) + (((cmd_strafe * rx) / 1024) * move_scale / 64);
    int32_t wish_vy = (((cmd_fwd * fy) / 1024) * move_scale / 64) + (((cmd_strafe * ry) / 1024) * move_scale / 64);
    st->player.vx = ((st->player.vx * 3) + (wish_vx * 5)) / 8;
    st->player.vy = ((st->player.vy * 3) + (wish_vy * 5)) / 8;

    int32_t prad = 19660;
    int32_t try_x = st->player.x + st->player.vx;
    if (can_occupy_pos(st, st->player.sector, try_x, st->player.y, st->player.z, prad)) {
        st->player.x = try_x;
        st->player.sector = find_sector_containing(st->sectors, st->sector_count, st->walls, st->player.sector, st->player.x, st->player.y);
    } else {
        st->player.vx = 0;
    }

    int32_t try_y = st->player.y + st->player.vy;
    if (can_occupy_pos(st, st->player.sector, st->player.x, try_y, st->player.z, prad)) {
        st->player.y = try_y;
        st->player.sector = find_sector_containing(st->sectors, st->sector_count, st->walls, st->player.sector, st->player.x, st->player.y);
    } else {
        st->player.vy = 0;
    }

    int32_t sec_fl = st->sectors[st->player.sector].floor_h;
    if (st->player.z < sec_fl) {
        st->player.z += (sec_fl - st->player.z + 1) / 2;
    } else if (st->player.z > sec_fl) {
        st->player.z = max_i32(sec_fl, st->player.z - 8192);
    }

    int32_t spd_mag = fx_hypot(st->player.vx, st->player.vy);
    if (spd_mag > 1024) {
        st->player.bob_phase = (st->player.bob_phase + 180) & 4095;
    }
    int32_t bob_z = fx_mul(trig_sin(trig, st->player.bob_phase), min_i32(spd_mag, 3276));
    st->player.eye_z = st->player.z + 42598 + bob_z;

    if ((cmd.buttons & 2U) != 0U) {
        trigger_use_ahead(st, trig);
    }
    if (((cmd.buttons & 1U) != 0U) && (st->player.wpn_cooldown == 0)) {
        fire_player_instrument(st, trig);
    }

    update_sectors(st, trig);
    update_entities(st, trig);

    if (st->sectors[st->player.sector].special == 5) {
        if (st->level_num < 3) {
            st->intermission_next = st->level_num + 1;
            st->screen_mode = MODE_INTERMISSION;
            st->mode_tics = 0;
            st->automap_on = 0;
            st->pending_sfx |= (1 << 8);
        } else if (st->level_num == 3) {
            awaken(st);
        } else if (st->campaign_complete == 0) {
            st->campaign_complete = 1;
            st->screen_mode = MODE_EPILOGUE;
            st->mode_tics = 0;
            st->pending_sfx |= (1 << 10);
            st->banner_id = 10;
            st->banner_tics = 250;
        }
    }
}

uint64_t hash_engine_state(const EngineState *st) {
    uint64_t h = fnv1a64_init();
    h = fnv1a64_i32(h, st->screen_mode);
    h = fnv1a64_i32(h, st->mode_tics);
    h = fnv1a64_i32(h, st->level_num);
    h = fnv1a64_i32(h, st->tic);
    h = fnv1a64_i32(h, (int32_t)st->rng);
    h = fnv1a64_i32(h, st->lucid_flash_tics);
    h = fnv1a64_i32(h, st->awakened);
    h = fnv1a64_i32(h, st->campaign_complete);
    h = fnv1a64_i32(h, st->foes_dissolved);
    h = fnv1a64_i32(h, st->secrets_found);
    h = fnv1a64_i32(h, st->journals_read);
    h = fnv1a64_i32(h, st->player.x);
    h = fnv1a64_i32(h, st->player.y);
    h = fnv1a64_i32(h, st->player.z);
    h = fnv1a64_i32(h, st->player.eye_z);
    h = fnv1a64_i32(h, st->player.angle);
    h = fnv1a64_i32(h, st->player.sector);
    h = fnv1a64_i32(h, st->player.hp);
    h = fnv1a64_i32(h, st->player.lucidity);
    h = fnv1a64_i32(h, st->player.oil);
    h = fnv1a64_i32(h, st->player.weapon);
    h = fnv1a64_i32(h, st->player.muzzle_light);
    for (int32_t si = 0; si < st->sector_count; si++) {
        h = fnv1a64_i32(h, st->sectors[si].floor_h);
        h = fnv1a64_i32(h, st->sectors[si].ceil_h);
        h = fnv1a64_i32(h, st->sectors[si].active);
    }
    for (int32_t ei = 0; ei < st->entity_count; ei++) {
        h = fnv1a64_i32(h, st->entities[ei].kind);
        h = fnv1a64_i32(h, st->entities[ei].state);
        h = fnv1a64_i32(h, st->entities[ei].x);
        h = fnv1a64_i32(h, st->entities[ei].y);
        h = fnv1a64_i32(h, st->entities[ei].hp);
    }
    return h;
}
