/* render_25d.c — 320x200 2.5D Convex-Portal, Parallax Skybox, Dynamic Halo, Animated Sprite & Victorian UI Rasterizer
 * Part of noom v1.1 ("The Quiet Ward — Director's Cut") — Apache-2.0
 * Bit-for-bit identical to npk/src/render_25d.npk; zero floats.
 */
#include "noom.h"
#include <stdio.h>
#include <string.h>

void init_render_buffers(RenderBuffers *rb) {
    for (int32_t i = 0; i < 64000; i++) {
        rb->fb_idx[i] = 1U;
    }
    for (int32_t x = 0; x < 320; x++) {
        rb->ytop[x] = 0;
        rb->ybot[x] = 159;
        rb->zbuf[x] = 2147483647;
    }
    rb->pqueue_count = 0;
    rb->mids_count = 0;
}

static int32_t shade_for_depth(int32_t sec_light, int32_t z_q16, int32_t wall_bias, int32_t muzzle_light) {
    int32_t mboost = 0;
    if (muzzle_light > 0) {
        int32_t atten = z_q16 / 49152;
        if (atten < muzzle_light) {
            mboost = muzzle_light - atten;
        }
    }
    int32_t eff_light = clamp_i32(sec_light + mboost, 0, 31);
    int32_t base_dark = 31 - eff_light;
    int32_t dist_dark = z_q16 / 36044;
    return clamp_i32(base_dark + dist_dark + wall_bias, 0, 31);
}

static void draw_sky_column(uint8_t fb[64000], const EngineState *st, int32_t x, int32_t y0, int32_t y1) {
    if (y0 > y1) { return; }
    int32_t ang_col = (st->player.angle + (((x - 160) * 1024) / 320)) & 4095;
    int32_t sky_u = ang_col >> 2;

    if (st->awakened != 0) {
        int32_t ad = ((ang_col - 3072 + 2048) & 4095) - 2048;
        int32_t sdx = abs_i32(ad) / 5;
        int32_t tree_h = 62 - (((sky_u * 13) & 15) / 3) - ((((sky_u + 19) * 7) & 15) / 4);
        for (int32_t y = y0; y <= y1; y++) {
            uint8_t px = 182U;
            int32_t sdy = abs_i32(y - 24);
            int32_t sr2 = (sdx * sdx) + (sdy * sdy);
            if (y >= tree_h) {
                px = (uint8_t)(198 + ((y + sky_u) & 5));
            } else if (sr2 <= 36) {
                px = 159U;
            } else if (sr2 <= 144) {
                px = 126U;
            } else {
                int32_t grad = 180 + (y / 8);
                if (y >= 46) {
                    grad = 151 + ((y - 46) / 6);
                }
                int32_t cld = (sky_u + (st->tic / 3) + (y * 3)) & 63;
                if ((y >= 12) && (y < 44) && (cld < 14)) {
                    grad = 157;
                }
                px = (uint8_t)grad;
            }
            fb[(y * 320) + x] = px;
        }
        return;
    }

    if (is_delusion_active(st)) {
        int32_t ad2 = ((ang_col - 3072 + 2048) & 4095) - 2048;
        int32_t odx = abs_i32(ad2) / 5;
        int32_t tooth = (sky_u + (st->tic / 2)) & 15;
        int32_t gear_y = (tooth < 7) ? 52 : 60;
        for (int32_t y2 = y0; y2 <= y1; y2++) {
            uint8_t px2 = 230U;
            int32_t ody = abs_i32(y2 - 24);
            int32_t or2 = (odx * odx) + (ody * ody);
            if (y2 >= gear_y) {
                px2 = (uint8_t)(102 + ((sky_u + y2) & 7));
            } else if (or2 <= 16) {
                px2 = 226U;
            } else if (or2 <= 81) {
                px2 = 124U;
            } else if (or2 <= 144) {
                px2 = 250U;
            } else {
                int32_t sw = ((sky_u * 2) + (y2 * 3) + (st->tic * 2)) & 31;
                px2 = (uint8_t)(228 + (sw / 2));
            }
            fb[(y2 * 320) + x] = px2;
        }
        return;
    }

    int32_t sp_mod = sky_u & 63;
    int32_t spire_y = 64 - (abs_i32(32 - sp_mod) / 2);
    if ((sp_mod >= 28) && (sp_mod <= 36)) {
        spire_y = 34 + (abs_i32(32 - sp_mod) * 2);
    }
    for (int32_t y3 = y0; y3 <= y1; y3++) {
        uint8_t px3 = 163U;
        if (y3 >= spire_y) {
            px3 = 5U;
            if ((sp_mod == 32) && ((y3 == 48) || (y3 == 49))) {
                px3 = 122U;
            }
        } else if (st->lucid_flash_tics > 0) {
            px3 = (uint8_t)(182 + ((y3 / 8) & 7));
        } else {
            px3 = (uint8_t)(162 + (y3 / 10));
            int32_t rain = ((sky_u * 3) + (1024 - (y3 * 2)) + (4096 - ((st->tic * 5) & 1023))) & 31;
            if (rain == 0) {
                px3 = 178U;
            }
        }
        fb[(y3 * 320) + x] = px3;
    }
}

static void draw_tex_column(
    uint8_t fb[64000],
    const AssetBank *ab,
    int32_t cmap_id,
    int32_t x,
    int32_t draw_y0,
    int32_t draw_y1,
    int32_t proj_y0,
    int32_t proj_y1,
    int32_t tex_id,
    int32_t tex_u,
    int32_t v_span_texels,
    int32_t shade,
    bool skip_zero
) {
    if (draw_y0 > draw_y1) { return; }
    int32_t span_h = proj_y1 - proj_y0;
    if (span_h < 1) { span_h = 1; }
    int32_t u = tex_u & 63;
    int32_t tbase = (tex_id & 15) * 4096;
    int32_t v_step_q16 = (v_span_texels * 65536) / span_h;
    int32_t v_pos_q16 = (draw_y0 - proj_y0) * v_step_q16;
    int32_t cm_base = (((cmap_id & 3) * 32) + clamp_i32(shade, 0, 31)) * 256;

    for (int32_t y = draw_y0; y <= draw_y1; y++) {
        int32_t tv = ((int32_t)asr64((int64_t)v_pos_q16, 16)) & 63;
        uint8_t raw_px = ab->textures[tbase + (tv * 64) + u];
        if ((!skip_zero) || (raw_px != 0U)) {
            uint8_t lit = ab->cmaps[cm_base + (int32_t)raw_px];
            fb[(y * 320) + x] = lit;
        }
        v_pos_q16 += v_step_q16;
    }
}

static void draw_flat_column(
    uint8_t fb[64000],
    const AssetBank *ab,
    int32_t cmap_id,
    int32_t x,
    int32_t y0,
    int32_t y1,
    int32_t plane_dz_q16,
    int32_t cam_x,
    int32_t cam_y,
    int32_t cos_a,
    int32_t sin_a,
    int32_t tex_id,
    int32_t sec_light,
    int32_t muzzle_light
) {
    if (y0 > y1) { return; }
    int32_t abs_dz = abs_i32(plane_dz_q16);
    if (abs_dz < 1024) { abs_dz = 1024; }
    int32_t dx_scr = x - 160;
    int32_t ray_wx = cos_a + (((-sin_a) * dx_scr) / 160);
    int32_t ray_wy = sin_a + ((cos_a * dx_scr) / 160);
    int32_t tbase = (tex_id & 15) * 4096;
    int32_t cm_mode_off = (cmap_id & 3) * 8192;

    for (int32_t y = y0; y <= y1; y++) {
        int32_t dy_scr = abs_i32(y - 80);
        if (dy_scr < 1) { dy_scr = 1; }
        int32_t dist_q16 = clamp_i64_to_i32(((int64_t)abs_dz * 160LL) / (int64_t)dy_scr);
        int32_t wx = cam_x + fx_mul(dist_q16, ray_wx);
        int32_t wy = cam_y + fx_mul(dist_q16, ray_wy);
        int32_t tu = ((int32_t)asr64((int64_t)wx, 11)) & 63;
        int32_t tv = ((int32_t)asr64((int64_t)wy, 11)) & 63;
        uint8_t raw_px = ab->textures[tbase + (tv * 64) + tu];
        int32_t sh = shade_for_depth(sec_light, dist_q16, 0, muzzle_light);
        uint8_t lit = ab->cmaps[cm_mode_off + (sh * 256) + (int32_t)raw_px];
        fb[(y * 320) + x] = lit;
    }
}

static void fill_rect(uint8_t fb[64000], int32_t x0, int32_t y0, int32_t w, int32_t h, uint8_t col) {
    int32_t y_beg = max_i32(0, y0);
    int32_t y_end = min_i32(200, y0 + h);
    int32_t x_beg = max_i32(0, x0);
    int32_t x_end = min_i32(320, x0 + w);
    for (int32_t y = y_beg; y < y_end; y++) {
        for (int32_t x = x_beg; x < x_end; x++) {
            fb[(y * 320) + x] = col;
        }
    }
}

static void draw_text_8x8(uint8_t fb[64000], const AssetBank *ab, int32_t x0, int32_t y0, const char *s, uint8_t fg, int32_t shadow_col) {
    size_t len = strlen(s);
    for (size_t i = 0; i < len; i++) {
        int32_t ch = (int32_t)((uint8_t)s[i]);
        if ((ch >= 32) && (ch <= 127)) {
            int32_t goff = (ch - 32) * 8;
            for (int32_t ry = 0; ry < 8; ry++) {
                uint8_t bits = ab->font8x8[goff + ry];
                for (int32_t rx = 0; rx < 8; rx++) {
                    uint32_t mask = 128U >> (uint32_t)rx;
                    if (((uint32_t)bits & mask) != 0U) {
                        int32_t px = x0 + ((int32_t)i * 8) + rx;
                        int32_t py = y0 + ry;
                        if ((shadow_col >= 0) && ((px + 1) < 320) && ((py + 1) < 200) && (px >= 0) && (py >= 0)) {
                            fb[((py + 1) * 320) + (px + 1)] = (uint8_t)shadow_col;
                        }
                        if ((px >= 0) && (px < 320) && (py >= 0) && (py < 200)) {
                            fb[(py * 320) + px] = fg;
                        }
                    }
                }
            }
        }
    }
}

static void draw_text_2x(uint8_t fb[64000], const AssetBank *ab, int32_t x0, int32_t y0, const char *s, uint8_t fg, int32_t shadow_col) {
    size_t len = strlen(s);
    for (size_t i = 0; i < len; i++) {
        int32_t ch = (int32_t)((uint8_t)s[i]);
        if ((ch >= 32) && (ch <= 127)) {
            int32_t goff = (ch - 32) * 8;
            for (int32_t ry = 0; ry < 8; ry++) {
                uint8_t bits = ab->font8x8[goff + ry];
                for (int32_t rx = 0; rx < 8; rx++) {
                    uint32_t mask = 128U >> (uint32_t)rx;
                    if (((uint32_t)bits & mask) != 0U) {
                        int32_t px = x0 + ((int32_t)i * 16) + (rx * 2);
                        int32_t py = y0 + (ry * 2);
                        if (shadow_col >= 0) {
                            fill_rect(fb, px + 2, py + 2, 2, 2, (uint8_t)shadow_col);
                        }
                        fill_rect(fb, px, py, 2, 2, fg);
                    }
                }
            }
        }
    }
}

static void fmt_int3(int32_t v, char out[4]) {
    int32_t c = clamp_i32(v, 0, 999);
    out[0] = (c >= 100) ? (char)('0' + (c / 100)) : ' ';
    out[1] = (c >= 10)  ? (char)('0' + ((c / 10) % 10)) : ' ';
    out[2] = (char)('0' + (c % 10));
    out[3] = '\0';
}

static void draw_brass_frame(uint8_t fb[64000], int32_t x0, int32_t y0, int32_t w, int32_t h, uint8_t bg, uint8_t outer_c, uint8_t inner_c) {
    fill_rect(fb, x0, y0, w, h, bg);
    fill_rect(fb, x0, y0, w, 2, outer_c);
    fill_rect(fb, x0, y0 + h - 2, w, 2, outer_c);
    fill_rect(fb, x0, y0, 2, h, outer_c);
    fill_rect(fb, x0 + w - 2, y0, 2, h, outer_c);
    fill_rect(fb, x0 + 4, y0 + 4, w - 8, 1, inner_c);
    fill_rect(fb, x0 + 4, y0 + h - 5, w - 8, 1, inner_c);
    fill_rect(fb, x0 + 4, y0 + 4, 1, h - 8, inner_c);
    fill_rect(fb, x0 + w - 5, y0 + 4, 1, h - 8, inner_c);
    fill_rect(fb, x0 + 2, y0 + 2, 2, 2, 126U);
    fill_rect(fb, x0 + w - 4, y0 + 2, 2, 2, 126U);
    fill_rect(fb, x0 + 2, y0 + h - 4, 2, 2, 126U);
    fill_rect(fb, x0 + w - 4, y0 + h - 4, 2, 2, 126U);
}

static void draw_viewmodel(uint8_t fb[64000], const EngineState *st, const TrigTable *trig) {
    int32_t bob_x = fx_mul(trig_cos(trig, st->player.bob_phase), 393216) / 65536;
    int32_t bob_y = abs_i32(fx_mul(trig_sin(trig, st->player.bob_phase), 262144) / 65536);
    int32_t rec_y = st->player.wpn_frame * 2;
    int32_t bx = 160 + bob_x;
    int32_t by = 160 + bob_y - (rec_y / 2);
    int32_t w = st->player.weapon;

    if (w == 0) {
        int32_t sx = bx + 26 - (st->player.wpn_frame * 3);
        int32_t sy = by - 54 + rec_y;
        for (int32_t r = 0; r < 48; r++) {
            int32_t half = (r > 34) ? 5 : ((r / 4) + 1);
            uint8_t c = (r > 34) ? 72U : (((r & 3) == 0) ? 156U : 186U);
            fill_rect(fb, sx - half + (r / 5), sy + r, half * 2, 1, c);
        }
    } else if (w == 1) {
        int32_t lx = bx + 34;
        int32_t ly = by - 56 + (rec_y / 2);
        fill_rect(fb, lx - 10, ly, 20, 5, 110U);
        fill_rect(fb, lx - 12, ly + 5, 24, 26, 174U);
        uint8_t flame_c = (st->player.wpn_frame > 4) ? 158U : 125U;
        fill_rect(fb, lx - 6, ly + 10, 12, 16, flame_c);
        fill_rect(fb, lx - 13, ly + 5, 2, 26, 104U);
        fill_rect(fb, lx + 11, ly + 5, 2, 26, 104U);
        fill_rect(fb, lx - 14, ly + 31, 28, 18, 108U);
    } else if (w == 2) {
        int32_t fx0 = bx + 18;
        int32_t fy0 = by - 58 + (rec_y / 2);
        int32_t vib = (st->player.wpn_frame > 0) ? (((st->tic & 1) * 2) - 1) : 0;
        fill_rect(fb, fx0 - 10 + vib, fy0, 4, 30, 118U);
        fill_rect(fb, fx0 + 6 - vib, fy0, 4, 30, 118U);
        fill_rect(fb, fx0 - 10, fy0 + 28, 20, 5, 112U);
        fill_rect(fb, fx0 - 3, fy0 + 33, 6, 24, 46U);
        if (st->player.wpn_frame > 3) {
            fill_rect(fb, fx0 - 16, fy0 + 6, 32, 2, 250U);
        }
    } else {
        int32_t cx0 = bx + 10;
        int32_t cy0 = by - 50 + rec_y;
        if (st->awakened != 0) {
            fill_rect(fb, cx0 - 8, cy0, 14, 5, 48U);
            fill_rect(fb, cx0 - 10, cy0 + 4, 5, 10, 44U);
            fill_rect(fb, cx0 + 2, cy0 + 4, 6, 48, 50U);
        } else {
            if (st->player.wpn_frame > 6) {
                fill_rect(fb, cx0 - 8, cy0 - 10, 18, 12, 126U);
            }
            fill_rect(fb, cx0 - 2, cy0, 8, 12, 152U);
            fill_rect(fb, cx0 - 3, cy0 + 12, 10, 40, 20U);
            fill_rect(fb, cx0 - 3, cy0 + 22, 10, 3, 114U);
        }
    }
}

static void draw_automap(uint8_t fb[64000], const AssetBank *ab, const EngineState *st, const TrigTable *trig) {
    draw_brass_frame(fb, 10, 10, 136, 136, 4U, 112U, 98U);

    for (int32_t si = 0; si < st->sector_count; si++) {
        Sector sec = st->sectors[si];
        for (int32_t k = 0; k < sec.wall_count; k++) {
            Wall w = st->walls[sec.first_wall + k];
            int32_t x0 = 78 + ((w.x0 - st->player.x) / 24576);
            int32_t y0 = 78 + ((w.y0 - st->player.y) / 24576);
            int32_t x1 = 78 + ((w.x1 - st->player.x) / 24576);
            int32_t y1 = 78 + ((w.y1 - st->player.y) / 24576);
            uint8_t col = (w.portal_sec >= 0) ? 46U : 114U;
            if (sec.special == 6) {
                col = (sec.active > 0) ? 126U : 246U;
            } else if ((w.portal_sec >= 0) && (st->sectors[w.portal_sec].special == 6)) {
                col = (st->sectors[w.portal_sec].active > 0) ? 126U : 246U;
            }
            int32_t steps = max_i32(abs_i32(x1 - x0), abs_i32(y1 - y0));
            if (steps > 160) { steps = 160; }
            if (steps < 1)   { steps = 1; }
            for (int32_t s = 0; s <= steps; s++) {
                int32_t px = x0 + (((x1 - x0) * s) / steps);
                int32_t py = y0 + (((y1 - y0) * s) / steps);
                if ((px >= 15) && (px <= 140) && (py >= 15) && (py <= 140)) {
                    fb[(py * 320) + px] = col;
                }
            }
        }
    }
    fill_rect(fb, 77, 77, 3, 3, 218U);
    int32_t nx = 78 + (trig_cos(trig, st->player.angle) / 10922);
    int32_t ny = 78 + (trig_sin(trig, st->player.angle) / 10922);
    fill_rect(fb, nx, ny, 2, 2, 156U);
    char nsec[4], slbl[16];
    fmt_int3(st->secrets_found, nsec);
    snprintf(slbl, sizeof(slbl), "SEC:%s/2", nsec);
    draw_text_8x8(fb, ab, 18, 134, slbl, 122U, 1);
}

static const char *banner_string(int32_t bid) {
    if (bid == 1)  { return "ACT I: ST. JUDE ADMISSIONS"; }
    if (bid == 2)  { return "ACT II: THE GASLIT GALLERY"; }
    if (bid == 3)  { return "ACT III: THE CLOCKWORK PANOPTICON"; }
    if (bid == 4)  { return "ACT IV: MORNING SUN - ONLY FURNITURE"; }
    if (bid == 5)  { return "GATE LOCKED - SEEK THE BRASS WARD KEY"; }
    if (bid == 6)  { return "IRON MECHANISM ENGAGED"; }
    if (bid == 7)  { return "LUCID FLASH: ONLY COAT RACKS & CLOCKS"; }
    if (bid == 8)  { return "ONLY A WOODEN CANE IN MORNING LIGHT"; }
    if (bid == 9)  { return "ACQUIRED THE BRASS WARD KEY"; }
    if (bid == 10) { return "THE QUIET WARD - THE DOOR WAS OPEN"; }
    if (bid == 11) { return "SECRET APOTHECARY NICHE UNCOVERED"; }
    if (bid == 12) { return "FOLIO: 'PATIENT FOUGHT ONLY FURNITURE'"; }
    return "";
}

static void draw_hud(uint8_t fb[64000], const AssetBank *ab, const EngineState *st) {
    fill_rect(fb, 0, 160, 320, 2, 114U);
    fill_rect(fb, 0, 162, 320, 36, 37U);
    fill_rect(fb, 0, 198, 320, 2, 98U);

    fill_rect(fb,   6, 166,  74, 28,  6U);
    fill_rect(fb,  86, 166,  82, 28,  6U);
    fill_rect(fb, 174, 166,  34, 28, 10U);
    fill_rect(fb, 214, 166, 100, 28,  6U);

    char nbuf[4], lbuf[16];
    draw_text_8x8(fb, ab, 14, 169, "VITALS", 110U, 2);
    fmt_int3(st->player.hp, nbuf);
    snprintf(lbuf, sizeof(lbuf), "%s%%", nbuf);
    draw_text_8x8(fb, ab, 24, 181, lbuf, 86U, 2);

    draw_text_8x8(fb, ab, 95, 169, "LUCIDITY", 180U, 2);
    uint8_t luc_col = 184U;
    if (is_delusion_active(st)) { luc_col = 248U; }
    if (st->awakened != 0)      { luc_col = 122U; }
    fmt_int3(st->player.lucidity, nbuf);
    snprintf(lbuf, sizeof(lbuf), "%s%%", nbuf);
    draw_text_8x8(fb, ab, 106, 181, lbuf, luc_col, 2);

    fill_rect(fb, 183, 170, 16, 18, 144U);
    fill_rect(fb, 182, 168, 18,  4,  36U);
    int32_t gx = clamp_i32(st->player.turn_glance, -1, 1);
    bool blinking = ((st->tic % 95) < 4);
    if (blinking) {
        fill_rect(fb, 186, 177, 3, 1, 42U);
        fill_rect(fb, 193, 177, 3, 1, 42U);
    } else {
        uint8_t eye_c = 12U;
        if (is_delusion_active(st)) { eye_c = 250U; }
        if (is_lucid_reality(st))   { eye_c = 178U; }
        fill_rect(fb, 186 + gx, 176, 3, 3, eye_c);
        fill_rect(fb, 193 + gx, 176, 3, 3, eye_c);
    }
    if (st->player.hurt_tics > 0) {
        fill_rect(fb, 187, 183, 8, 2, 84U);
    } else {
        fill_rect(fb, 188, 183, 6, 1, 68U);
    }

    const char *wlbl = "SHARD";
    if (st->player.weapon == 1) { wlbl = "LANTRN"; }
    if (st->player.weapon == 2) { wlbl = "CHIME"; }
    if (st->player.weapon == 3) { wlbl = (st->awakened != 0) ? "W.CANE" : "S.CANE"; }
    draw_text_8x8(fb, ab, 218, 169, wlbl, 118U, 2);

    fmt_int3(st->level_num, nbuf);
    snprintf(lbuf, sizeof(lbuf), "W%s", nbuf);
    draw_text_8x8(fb, ab, 274, 169, lbuf, 148U, 2);

    fmt_int3(st->player.oil, nbuf);
    snprintf(lbuf, sizeof(lbuf), "OIL:%s", nbuf);
    draw_text_8x8(fb, ab, 218, 181, lbuf, 114U, 2);

    if (st->player.has_key != 0) {
        draw_text_8x8(fb, ab, 286, 181, "KEY", 124U, 2);
    } else if (st->journals_read > 0) {
        draw_text_8x8(fb, ab, 286, 181, "JNL", 154U, 2);
    }

    if (st->awakened == 0) {
        fill_rect(fb, 159, 80, 3, 1, 120U);
        fill_rect(fb, 160, 79, 1, 3, 120U);
    }

    if ((st->banner_tics > 0) && (st->banner_id > 0)) {
        const char *btxt = banner_string(st->banner_id);
        size_t blen = strlen(btxt);
        if (blen > 0U) {
            int32_t tx = (320 - ((int32_t)blen * 8)) / 2;
            if (tx < 4) { tx = 4; }
            fill_rect(fb, 0, 4, 320, 12, 3U);
            uint8_t banner_fg = is_lucid_reality(st) ? 186U : 122U;
            draw_text_8x8(fb, ab, tx, 6, btxt, banner_fg, 1);
        }
    }
}

static void draw_title_overlay(uint8_t fb[64000], const AssetBank *ab, const EngineState *st) {
    fill_rect(fb, 0, 160, 320, 40, 35U);
    fill_rect(fb, 0, 160, 320, 2, 114U);

    draw_brass_frame(fb, 24, 10, 272, 54, 5U, 118U, 102U);
    draw_text_2x(fb, ab, 104, 18, "N O O M", 125U, 36);
    draw_text_8x8(fb, ab, 40, 40, "THE QUIET WARD: DIRECTOR'S CUT", 154U, 2);
    draw_text_8x8(fb, ab, 68, 51, "ST. JUDE SANATORIUM, 1889", 112U, 2);

    draw_brass_frame(fb, 16, 136, 288, 56, 5U, 114U, 98U);
    uint8_t pcol = (((st->mode_tics / 12) & 1) != 0) ? 158U : 126U;
    draw_text_8x8(fb, ab, 36, 145, "[ENTER / CLICK] ADMIT PATIENT", pcol, 2);

    char nbuf[4], wline[40];
    fmt_int3(st->level_num, nbuf);
    snprintf(wline, sizeof(wline), "STARTING WARD: ACT %s  [1-4]", nbuf);
    draw_text_8x8(fb, ab, 32, 159, wline, 182U, 2);
    draw_text_8x8(fb, ab, 32, 173, "[M] X11 MOUSE-LOOK   [ESC] QUIT", 146U, 2);
}

static void draw_intermission_screen(uint8_t fb[64000], const AssetBank *ab, const EngineState *st) {
    fill_rect(fb, 0, 0, 320, 200, 34U);
    draw_brass_frame(fb, 12, 8, 296, 184, 148U, 112U, 52U);

    for (int32_t ly = 44; ly < 168; ly += 14) {
        fill_rect(fb, 24, ly, 272, 1, 138U);
    }
    fill_rect(fb, 276, 19, 16, 16, 84U);
    fill_rect(fb, 280, 23,  8,  8, 92U);

    draw_text_8x8(fb, ab, 26, 18, "ST. JUDE CLINICAL CASE LEDGER", 34U, -1);
    if (st->intermission_next == 2) {
        draw_text_8x8(fb, ab, 32, 32, "WARD I CLEARED: ADMISSIONS", 76U, -1);
        draw_text_8x8(fb, ab, 28, 50, "DR. VANE: 'HE STRUCK AT COAT", 36U, -1);
        draw_text_8x8(fb, ab, 28, 64, "RACKS, SWEARING FOES STOOD BY'", 36U, -1);
    } else {
        draw_text_8x8(fb, ab, 32, 32, "WARD II CLEARED: GAS GALLERY", 76U, -1);
        draw_text_8x8(fb, ab, 28, 50, "DR. VANE: 'THE BRASS CLOCK", 36U, -1);
        draw_text_8x8(fb, ab, 28, 64, "CHIMED & HE FIRED UPON IT'", 36U, -1);
    }

    char nbuf[4], line[48];
    fmt_int3(st->foes_dissolved, nbuf);
    snprintf(line, sizeof(line), "PHANTOMS DISPELLED : %s", nbuf);
    draw_text_8x8(fb, ab, 32, 86, line, 4U, -1);

    fmt_int3(st->secrets_found, nbuf);
    snprintf(line, sizeof(line), "SECRET NICHES      : %s / 2", nbuf);
    draw_text_8x8(fb, ab, 32, 102, line, 4U, -1);

    fmt_int3(st->journals_read, nbuf);
    snprintf(line, sizeof(line), "CASE FOLIOS READ   : %s / 2", nbuf);
    draw_text_8x8(fb, ab, 32, 118, line, 4U, -1);

    fmt_int3(st->player.lucidity, nbuf);
    snprintf(line, sizeof(line), "PATIENT LUCIDITY   : %s%%", nbuf);
    draw_text_8x8(fb, ab, 32, 134, line, 4U, -1);

    fill_rect(fb, 24, 162, 272, 18, 36U);
    draw_text_8x8(fb, ab, 36, 167, "[ENTER / CLICK] NEXT WARD", 125U, 2);
}

static void draw_epilogue_overlay(uint8_t fb[64000], const AssetBank *ab, const EngineState *st) {
    fill_rect(fb, 0, 160, 320, 40, 42U);
    fill_rect(fb, 0, 160, 320, 2, 122U);

    draw_brass_frame(fb, 16, 18, 288, 164, 155U, 122U, 106U);
    fill_rect(fb, 276, 28, 16, 16, 120U);
    fill_rect(fb, 280, 32,  8,  8, 126U);

    draw_text_8x8(fb, ab, 28, 30, "CERTIFICATE OF FULL DISCHARGE", 35U, -1);
    draw_text_8x8(fb, ab, 44, 44, "ST. JUDE MORNING CONSERVATORY", 100U, -1);

    draw_text_8x8(fb, ab, 32, 66, "FEVER BROKEN IN MORNING LIGHT.", 6U, -1);
    draw_text_8x8(fb, ab, 32, 80, "NO MONSTERS WALKED ST. JUDE -", 6U, -1);
    draw_text_8x8(fb, ab, 28, 94, "ONLY COAT RACKS, CLOCKS & CHAIRS.", 6U, -1);

    char nf[4], ns[4], nj[4], line[48];
    fmt_int3(st->foes_dissolved, nf);
    fmt_int3(st->secrets_found, ns);
    fmt_int3(st->journals_read, nj);
    snprintf(line, sizeof(line), "DISPELLED:%s  SECRETS:%s/2", nf, ns);
    draw_text_8x8(fb, ab, 32, 116, line, 38U, -1);
    snprintf(line, sizeof(line), "CASE FOLIOS:%s/2  LUCIDITY:100%%", nj);
    draw_text_8x8(fb, ab, 32, 130, line, 38U, -1);

    fill_rect(fb, 28, 150, 264, 18, 202U);
    draw_text_8x8(fb, ab, 32, 155, "THE GARDEN GATE WAS NEVER LOCKED", 159U, 2);
}

void render_frame(RenderBuffers *rb, const AssetBank *ab, const EngineState *st, const TrigTable *trig) {
    if (st->screen_mode == MODE_INTERMISSION) {
        draw_intermission_screen(rb->fb_idx, ab, st);
        return;
    }

    bool lucid = is_lucid_reality(st);
    bool delus = is_delusion_active(st);
    int32_t cmap_id = active_colormap_id(st);
    int32_t mlight = st->player.muzzle_light;

    for (int32_t x = 0; x < 320; x++) {
        rb->ytop[x] = 0;
        rb->ybot[x] = 159;
        rb->zbuf[x] = 2147483647;
    }
    rb->pqueue_count = 0;
    rb->mids_count = 0;

    int32_t cam_x = st->player.x;
    int32_t cam_y = st->player.y;
    int32_t eye_z = st->player.eye_z;
    int32_t cos_a = trig_cos(trig, st->player.angle);
    int32_t sin_a = trig_sin(trig, st->player.angle);

    rb->pqueue[rb->pqueue_count++] = (PortalSlice){ st->player.sector, 0, 319, 0 };

    int32_t qhead = 0;
    while ((qhead < rb->pqueue_count) && (qhead < MAX_PORTAL_QUEUE)) {
        PortalSlice cur = rb->pqueue[qhead++];
        Sector sec = st->sectors[cur.sec_id];
        int32_t ceil_dz = sec.ceil_h - eye_z;
        int32_t floor_dz = sec.floor_h - eye_z;
        int32_t ftex = resolve_texture_id(sec.floor_tex, delus);
        int32_t ctex = resolve_texture_id(sec.ceil_tex, delus);

        for (int32_t wi = 0; wi < sec.wall_count; wi++) {
            Wall w = st->walls[sec.first_wall + wi];
            int32_t dx0 = w.x0 - cam_x;
            int32_t dy0 = w.y0 - cam_y;
            int32_t dx1 = w.x1 - cam_x;
            int32_t dy1 = w.y1 - cam_y;

            int32_t z0  = fx_mul(dx0, cos_a) + fx_mul(dy0, sin_a);
            int32_t rx0 = fx_mul(dy0, cos_a) - fx_mul(dx0, sin_a);
            int32_t z1  = fx_mul(dx1, cos_a) + fx_mul(dy1, sin_a);
            int32_t rx1 = fx_mul(dy1, cos_a) - fx_mul(dx1, sin_a);

            int32_t u0_q16 = 0;
            int32_t u1_q16 = w.u_scale * 65536;
            int32_t z_near = 4096;

            if ((z0 >= z_near) || (z1 >= z_near)) {
                if (z0 < z_near) {
                    int32_t dz = z1 - z0;
                    if (dz > 0) {
                        int32_t t = fx_div(z_near - z0, dz);
                        rx0 += fx_mul(rx1 - rx0, t);
                        u0_q16 += fx_mul(u1_q16 - u0_q16, t);
                        z0 = z_near;
                    }
                } else if (z1 < z_near) {
                    int32_t dz2 = z0 - z1;
                    if (dz2 > 0) {
                        int32_t t2 = fx_div(z_near - z1, dz2);
                        rx1 += fx_mul(rx0 - rx1, t2);
                        u1_q16 += fx_mul(u0_q16 - u1_q16, t2);
                        z1 = z_near;
                    }
                }

                int32_t sx0 = 160 + clamp_i64_to_i32(((int64_t)rx0 * 160LL) / (int64_t)z0);
                int32_t sx1 = 160 + clamp_i64_to_i32(((int64_t)rx1 * 160LL) / (int64_t)z1);

                if ((sx1 > sx0) && (sx1 >= cur.x0) && (sx0 <= cur.x1)) {
                    int32_t cx0 = max_i32(cur.x0, sx0);
                    int32_t cx1 = min_i32(cur.x1, sx1 - 1);
                    if ((sx1 == 319) && (cur.x1 == 319)) { cx1 = 319; }

                    int64_t inv_z0 = 1073741824LL / (int64_t)z0;
                    int64_t inv_z1 = 1073741824LL / (int64_t)z1;
                    int64_t uoz0 = ((int64_t)u0_q16 * 16384LL) / (int64_t)z0;
                    int64_t uoz1 = ((int64_t)u1_q16 * 16384LL) / (int64_t)z1;
                    int64_t span_sx = (int64_t)(sx1 - sx0);

                    int32_t wall_bias = (abs_i32(w.x1 - w.x0) < abs_i32(w.y1 - w.y0)) ? 2 : 0;
                    int32_t wtex_main = resolve_texture_id(w.tex_main, delus);
                    int32_t wtex_up = resolve_texture_id(w.tex_upper, delus);
                    int32_t v_texels = (int32_t)asr64((int64_t)(sec.ceil_h - sec.floor_h) * 32LL, 16);
                    if (v_texels < 8) { v_texels = 8; }

                    int32_t open_run_start = -1;
                    for (int32_t col = cx0; col <= cx1; col++) {
                        int32_t yt = rb->ytop[col];
                        int32_t yb = rb->ybot[col];
                        if (yt <= yb) {
                            int64_t num_x = (int64_t)(col - sx0);
                            int64_t iz = inv_z0 + (((inv_z1 - inv_z0) * num_x) / span_sx);
                            if (iz < 16LL) { iz = 16LL; }
                            int32_t z_col = clamp_i64_to_i32(1073741824LL / iz);
                            if (z_col < z_near) { z_col = z_near; }
                            int64_t uoz = uoz0 + (((uoz1 - uoz0) * num_x) / span_sx);
                            int32_t tu = ((int32_t)asr64(uoz * (int64_t)z_col, 30)) & 63;

                            int32_t cy_ceil  = 80 - clamp_i64_to_i32(((int64_t)ceil_dz * 160LL) / (int64_t)z_col);
                            int32_t cy_floor = 80 - clamp_i64_to_i32(((int64_t)floor_dz * 160LL) / (int64_t)z_col);

                            int32_t ceil_end = min_i32(yb, cy_ceil - 1);
                            if (ceil_end >= yt) {
                                if (ctex == 99) {
                                    draw_sky_column(rb->fb_idx, st, col, yt, ceil_end);
                                } else {
                                    draw_flat_column(rb->fb_idx, ab, cmap_id, col, yt, ceil_end, ceil_dz, cam_x, cam_y, cos_a, sin_a, ctex, sec.light, mlight);
                                }
                                yt = ceil_end + 1;
                            }
                            int32_t floor_beg = max_i32(yt, cy_floor + 1);
                            if (floor_beg <= yb) {
                                draw_flat_column(rb->fb_idx, ab, cmap_id, col, floor_beg, yb, floor_dz, cam_x, cam_y, cos_a, sin_a, ftex, sec.light, mlight);
                                yb = floor_beg - 1;
                            }

                            int32_t sh_wall = shade_for_depth(sec.light, z_col, wall_bias, mlight);

                            if (w.portal_sec < 0) {
                                int32_t wy0 = max_i32(yt, cy_ceil);
                                int32_t wy1 = min_i32(yb, cy_floor);
                                if (wy0 <= wy1) {
                                    draw_tex_column(rb->fb_idx, ab, cmap_id, col, wy0, wy1, cy_ceil, cy_floor, wtex_main, tu, v_texels, sh_wall, false);
                                }
                                if (z_col < rb->zbuf[col]) {
                                    rb->zbuf[col] = z_col;
                                }
                                rb->ytop[col] = 160;
                                rb->ybot[col] = -1;
                            } else {
                                Sector nsec = st->sectors[w.portal_sec];
                                int32_t ncy_ceil  = 80 - clamp_i64_to_i32(((int64_t)(nsec.ceil_h - eye_z) * 160LL) / (int64_t)z_col);
                                int32_t ncy_floor = 80 - clamp_i64_to_i32(((int64_t)(nsec.floor_h - eye_z) * 160LL) / (int64_t)z_col);

                                if (nsec.ceil_h < sec.ceil_h) {
                                    int32_t uy0 = max_i32(yt, cy_ceil);
                                    int32_t uy1 = min_i32(yb, ncy_ceil - 1);
                                    if (uy0 <= uy1) {
                                        if (ctex == 99) {
                                            draw_sky_column(rb->fb_idx, st, col, uy0, uy1);
                                        } else {
                                            int32_t uv_tex = (int32_t)asr64((int64_t)(sec.ceil_h - nsec.ceil_h) * 32LL, 16);
                                            if (uv_tex < 4) { uv_tex = 4; }
                                            draw_tex_column(rb->fb_idx, ab, cmap_id, col, uy0, uy1, cy_ceil, ncy_ceil, wtex_up, tu, uv_tex, sh_wall, false);
                                        }
                                    }
                                    yt = max_i32(yt, ncy_ceil);
                                }
                                if (nsec.floor_h > sec.floor_h) {
                                    int32_t ly0 = max_i32(yt, ncy_floor + 1);
                                    int32_t ly1 = min_i32(yb, cy_floor);
                                    if (ly0 <= ly1) {
                                        int32_t lv_tex = (int32_t)asr64((int64_t)(nsec.floor_h - sec.floor_h) * 32LL, 16);
                                        if (lv_tex < 4) { lv_tex = 4; }
                                        draw_tex_column(rb->fb_idx, ab, cmap_id, col, ly0, ly1, ncy_floor, cy_floor, wtex_main, tu, lv_tex, sh_wall, false);
                                    }
                                    yb = min_i32(yb, ncy_floor);
                                }

                                rb->ytop[col] = yt;
                                rb->ybot[col] = yb;

                                if ((w.tex_mid >= 0) && (yt <= yb) && (rb->mids_count < MAX_MID_GRATES)) {
                                    rb->mids[rb->mids_count++] = (MidGrateCol){
                                        col, yt, yb,
                                        max_i32(cy_ceil, ncy_ceil),
                                        min_i32(cy_floor, ncy_floor),
                                        z_col, w.tex_mid, tu, sh_wall
                                    };
                                }

                                if (yt <= yb) {
                                    if (open_run_start < 0) { open_run_start = col; }
                                } else if ((open_run_start >= 0) && (cur.depth < 18) && (rb->pqueue_count < (MAX_PORTAL_QUEUE - 1))) {
                                    rb->pqueue[rb->pqueue_count++] = (PortalSlice){ w.portal_sec, open_run_start, col - 1, cur.depth + 1 };
                                    open_run_start = -1;
                                }
                                if ((yt > yb) && (z_col < rb->zbuf[col])) {
                                    rb->zbuf[col] = z_col;
                                }
                            }
                        } else if ((open_run_start >= 0) && (w.portal_sec >= 0) && (cur.depth < 18) && (rb->pqueue_count < (MAX_PORTAL_QUEUE - 1))) {
                            rb->pqueue[rb->pqueue_count++] = (PortalSlice){ w.portal_sec, open_run_start, col - 1, cur.depth + 1 };
                            open_run_start = -1;
                        }
                    }
                    if ((open_run_start >= 0) && (w.portal_sec >= 0) && (cur.depth < 18) && (rb->pqueue_count < (MAX_PORTAL_QUEUE - 1))) {
                        rb->pqueue[rb->pqueue_count++] = (PortalSlice){ w.portal_sec, open_run_start, cx1, cur.depth + 1 };
                    }
                }
            }
        }
    }

    Sector psec = st->sectors[st->player.sector];
    int32_t pctex = resolve_texture_id(psec.ceil_tex, delus);
    int32_t pftex = resolve_texture_id(psec.floor_tex, delus);
    for (int32_t gx = 0; gx < 320; gx++) {
        int32_t gyt = rb->ytop[gx];
        int32_t gyb = rb->ybot[gx];
        if (gyt <= gyb) {
            int32_t mid_h = min_i32(gyb, 79);
            if (gyt <= mid_h) {
                if (pctex == 99) {
                    draw_sky_column(rb->fb_idx, st, gx, gyt, mid_h);
                } else {
                    draw_flat_column(rb->fb_idx, ab, cmap_id, gx, gyt, mid_h, psec.ceil_h - eye_z, cam_x, cam_y, cos_a, sin_a, pctex, psec.light, mlight);
                }
            }
            int32_t fl_beg = max_i32(gyt, 80);
            if (fl_beg <= gyb) {
                draw_flat_column(rb->fb_idx, ab, cmap_id, gx, fl_beg, gyb, psec.floor_h - eye_z, cam_x, cam_y, cos_a, sin_a, pftex, psec.light, mlight);
            }
        }
    }

    int32_t vis_idx[MAX_ENTITIES];
    int32_t vis_z[MAX_ENTITIES];
    int32_t vis_rx[MAX_ENTITIES];
    int32_t vis_count = 0;
    for (int32_t ei = 0; ei < st->entity_count; ei++) {
        Entity e = st->entities[ei];
        if ((e.kind != 0) && (e.state != 4)) {
            int32_t edx = e.x - cam_x;
            int32_t edy = e.y - cam_y;
            int32_t ez  = fx_mul(edx, cos_a) + fx_mul(edy, sin_a);
            int32_t erx = fx_mul(edy, cos_a) - fx_mul(edx, sin_a);
            if (ez > 8192) {
                vis_idx[vis_count] = ei;
                vis_z[vis_count]   = ez;
                vis_rx[vis_count]  = erx;
                vis_count++;
            }
        }
    }

    for (int32_t si = 1; si < vis_count; si++) {
        int32_t ki = vis_idx[si];
        int32_t kz = vis_z[si];
        int32_t kr = vis_rx[si];
        int32_t sj = si;
        while ((sj > 0) && (vis_z[sj - 1] < kz)) {
            vis_idx[sj] = vis_idx[sj - 1];
            vis_z[sj]   = vis_z[sj - 1];
            vis_rx[sj]  = vis_rx[sj - 1];
            sj--;
        }
        vis_idx[sj] = ki;
        vis_z[sj]   = kz;
        vis_rx[sj]  = kr;
    }

    for (int32_t vi = 0; vi < vis_count; vi++) {
        int32_t raw_ei = vis_idx[vi];
        Entity ent = st->entities[raw_ei];
        int32_t ez2 = vis_z[vi];
        int32_t erx2 = vis_rx[vi];
        int32_t spr_id = resolve_entity_sprite(ent.kind, lucid, st->tic + (raw_ei * 5));
        int32_t spr_h_world = 85196;
        if (ent.kind == 4) { spr_h_world = 111411; }
        if (ent.kind >= 5) { spr_h_world = 45875; }

        int32_t scx   = 160 + clamp_i64_to_i32(((int64_t)erx2 * 160LL) / (int64_t)ez2);
        int32_t y_bot = 80 - clamp_i64_to_i32(((int64_t)(ent.z - eye_z) * 160LL) / (int64_t)ez2);
        int32_t y_top = 80 - clamp_i64_to_i32(((int64_t)(ent.z + spr_h_world - eye_z) * 160LL) / (int64_t)ez2);
        int32_t pix_h = y_bot - y_top;
        if (pix_h > 2) {
            int32_t half_w = pix_h / 2;
            int32_t sx_l = max_i32(0, scx - half_w);
            int32_t sx_r = min_i32(319, scx + half_w - 1);
            int32_t sy_t = max_i32(0, y_top);
            int32_t sy_b = min_i32(159, y_bot);
            int32_t slight = st->sectors[ent.sector].light;
            int32_t sshade = shade_for_depth(slight, ez2, -2, mlight);
            if ((ent.state == 3) && (!lucid)) { sshade = 0; }
            int32_t sp_base = (spr_id & 15) * 1024;
            int32_t cm_off = (((cmap_id & 3) * 32) + sshade) * 256;

            for (int32_t px = sx_l; px <= sx_r; px++) {
                if (ez2 < rb->zbuf[px]) {
                    int32_t su = (((px - (scx - half_w)) * 32) / (half_w * 2)) & 31;
                    for (int32_t py = sy_t; py <= sy_b; py++) {
                        int32_t sv = (((py - y_top) * 32) / pix_h) & 31;
                        uint8_t spx = ab->sprites[sp_base + (sv * 32) + su];
                        if (spx != 0U) {
                            rb->fb_idx[(py * 320) + px] = ab->cmaps[cm_off + (int32_t)spx];
                        }
                    }
                }
            }
        }
    }

    for (int32_t mi = rb->mids_count - 1; mi >= 0; mi--) {
        MidGrateCol mg = rb->mids[mi];
        if (mg.z <= rb->zbuf[mg.x]) {
            draw_tex_column(rb->fb_idx, ab, cmap_id, mg.x, mg.y_top, mg.y_bot, mg.ceil_y, mg.floor_y, mg.tex_id, mg.tex_u, 64, mg.shade, true);
        }
    }

    if (st->screen_mode == MODE_TITLE) {
        draw_title_overlay(rb->fb_idx, ab, st);
        return;
    }
    if (st->screen_mode == MODE_EPILOGUE) {
        draw_epilogue_overlay(rb->fb_idx, ab, st);
        return;
    }

    draw_viewmodel(rb->fb_idx, st, trig);

    if (st->player.hurt_tics > 0) {
        fill_rect(rb->fb_idx, 0, 0, 320, 3, 86U);
        fill_rect(rb->fb_idx, 0, 157, 320, 3, 86U);
        fill_rect(rb->fb_idx, 0, 0, 3, 160, 86U);
        fill_rect(rb->fb_idx, 317, 0, 3, 160, 86U);
    }

    if (st->automap_on != 0) {
        draw_automap(rb->fb_idx, ab, st, trig);
    }

    draw_hud(rb->fb_idx, ab, st);
}

uint64_t hash_framebuffer(const RenderBuffers *rb) {
    uint64_t h = fnv1a64_init();
    for (int32_t i = 0; i < 64000; i++) {
        h = fnv1a64_u8(h, rb->fb_idx[i]);
    }
    return h;
}
