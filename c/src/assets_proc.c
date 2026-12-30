/* assets_proc.c — Procedural Victorian & Delusion Palette, Colormaps, 64x64 Textures, 16x 32x32 Animated Dual Sprites & 8x8 Font
 * Part of noom v1.1 ("The Quiet Ward — Director's Cut") — Apache-2.0
 * Bit-for-bit identical to npk/src/assets_proc.npk; zero floats.
 */
#include "noom.h"

uint32_t pack_rgb(int32_t r, int32_t g, int32_t b) {
    uint32_t cr = (uint32_t)clamp_i32(r, 0, 255);
    uint32_t cg = (uint32_t)clamp_i32(g, 0, 255);
    uint32_t cb = (uint32_t)clamp_i32(b, 0, 255);
    return (cr << 16U) | (cg << 8U) | cb;
}

static int32_t lerp_c(int32_t a, int32_t b, int32_t t, int32_t tmax) {
    if (tmax <= 0) { return a; }
    return a + (((b - a) * t) / tmax);
}

static void build_palette(uint32_t pal[256]) {
    int p = 0;
    pal[p++] = 0U;
    for (int32_t i = 1; i < 32; i++) {
        pal[p++] = pack_rgb(lerp_c(9, 132, i, 31), lerp_c(11, 140, i, 31), lerp_c(16, 154, i, 31));
    }
    for (int32_t k = 0; k < 32; k++) {
        pal[p++] = pack_rgb(lerp_c(24, 178, k, 31), lerp_c(13, 112, k, 31), lerp_c(8, 62, k, 31));
    }
    for (int32_t k = 0; k < 32; k++) {
        pal[p++] = pack_rgb(lerp_c(30, 204, k, 31), lerp_c(8, 54, k, 31), lerp_c(14, 68, k, 31));
    }
    for (int32_t k = 0; k < 32; k++) {
        pal[p++] = pack_rgb(lerp_c(34, 255, k, 31), lerp_c(24, 224, k, 31), lerp_c(6, 118, k, 31));
    }
    for (int32_t k = 0; k < 32; k++) {
        pal[p++] = pack_rgb(lerp_c(36, 246, k, 31), lerp_c(36, 241, k, 31), lerp_c(38, 228, k, 31));
    }
    for (int32_t k = 0; k < 32; k++) {
        pal[p++] = pack_rgb(lerp_c(10, 176, k, 31), lerp_c(20, 218, k, 31), lerp_c(38, 255, k, 31));
    }
    for (int32_t k = 0; k < 32; k++) {
        pal[p++] = pack_rgb(lerp_c(8, 108, k, 31), lerp_c(32, 252, k, 31), lerp_c(18, 146, k, 31));
    }
    for (int32_t k = 0; k < 32; k++) {
        pal[p++] = pack_rgb(lerp_c(24, 232, k, 31), lerp_c(8, 114, k, 31), lerp_c(38, 255, k, 31));
    }
}

static uint8_t nearest_pal(const uint32_t pal[256], int32_t r, int32_t g, int32_t b) {
    int32_t cr = clamp_i32(r, 0, 255);
    int32_t cg = clamp_i32(g, 0, 255);
    int32_t cb = clamp_i32(b, 0, 255);
    int32_t best_idx = 1;
    int32_t best_d = 2000000000;
    for (int32_t i = 1; i < 256; i++) {
        uint32_t c = pal[i];
        int32_t pr = (int32_t)((c >> 16U) & 255U);
        int32_t pg = (int32_t)((c >> 8U) & 255U);
        int32_t pb = (int32_t)(c & 255U);
        int32_t dr = cr - pr;
        int32_t dg = cg - pg;
        int32_t db = cb - pb;
        int32_t d = (dr * dr) + (dg * dg) + (db * db);
        if (d < best_d) {
            best_d = d;
            best_idx = i;
        }
    }
    return (uint8_t)best_idx;
}

static void build_colormaps(const uint32_t pal[256], uint8_t cm[32768]) {
    int pos = 0;
    for (int32_t mode = 0; mode < 4; mode++) {
        for (int32_t sh = 0; sh < 32; sh++) {
            int32_t bright = 256 - (sh * 7);
            cm[pos++] = 0U;
            for (int32_t ci = 1; ci < 256; ci++) {
                uint32_t rgb = pal[ci];
                int32_t r = (int32_t)((rgb >> 16U) & 255U);
                int32_t g = (int32_t)((rgb >> 8U) & 255U);
                int32_t b = (int32_t)(rgb & 255U);
                int32_t tr = r, tg = g, tb = b;

                if (mode == 0) {
                    tr = ((r * (bright + 18)) / 256) + ((31 - sh) / 5);
                    tg = (g * bright) / 256;
                    tb = ((b * (bright - 22)) / 256) + (sh / 4);
                } else if (mode == 1) {
                    int32_t luma = ((r * 77) + (g * 150) + (b * 29)) / 256;
                    if (((ci / 32) == 2) || ((ci / 32) == 7)) {
                        tr = ((luma * bright) / 260) + 28;
                        tg = (g * bright) / 420;
                        tb = ((luma * (bright + 40)) / 230) + 34;
                    } else {
                        tr = ((r * bright) / 360) + (sh / 2);
                        tg = (luma * (bright + 28)) / 235;
                        tb = ((b * bright) / 270) + ((sh * 2) / 3);
                    }
                } else if (mode == 2) {
                    int32_t luma2 = ((r * 77) + (g * 150) + (b * 29)) / 256;
                    int32_t lb = 256 - (sh * 5);
                    tr = (((r + luma2) / 2) * lb) / 275;
                    tg = ((((g + luma2) / 2) * lb) / 250) + 10;
                    tb = ((((b + luma2) / 2) * (lb + 32)) / 235) + 22;
                } else {
                    int32_t mb = 256 - (sh * 4);
                    tr = ((r * mb) / 256) + 24;
                    tg = ((g * mb) / 256) + 22;
                    tb = ((b * mb) / 256) + 18;
                }
                cm[pos++] = nearest_pal(pal, tr, tg, tb);
            }
        }
    }
}

static int32_t tex_noise(int32_t x, int32_t y, int32_t seed) {
    uint32_t h = ((uint32_t)x * 374761393U) + ((uint32_t)y * 668265263U) + ((uint32_t)seed * 2246822519U);
    h = (h ^ (h >> 13U)) * 1274126177U;
    h = h ^ (h >> 16U);
    return (int32_t)(h & 255U);
}

static void build_textures(uint8_t tx[65536]) {
    int pos = 0;
    for (int32_t tx_id = 0; tx_id < 16; tx_id++) {
        for (int32_t y = 0; y < 64; y++) {
            for (int32_t x = 0; x < 64; x++) {
                int32_t n = tex_noise(x, y, tx_id + 1) / 32;
                uint8_t px = 16U;

                if (tx_id == 0) {
                    if (y < 26) {
                        int32_t damp = tex_noise(x / 2, y / 2, 91) / 28;
                        px = (uint8_t)(142 + (n / 2) - damp);
                    } else if (y < 30) {
                        px = (uint8_t)(106 + ((29 - y) * 3));
                    } else {
                        int32_t px_mod = x & 15;
                        bool frame = (px_mod < 2) || (px_mod > 13) || (y < 33) || (y > 60);
                        bool bevel = (px_mod == 2) || (px_mod == 13) || (y == 33) || (y == 60);
                        int32_t grain = tex_noise(x, y / 4, 17) / 32;
                        if (bevel)      { px = (uint8_t)(52 + (grain / 2)); }
                        else if (frame) { px = (uint8_t)(40 + (grain / 2)); }
                        else            { px = (uint8_t)(45 + grain); }
                    }
                } else if (tx_id == 1) {
                    int32_t dx = abs_i32((x & 15) - 8);
                    int32_t dy = abs_i32((y & 15) - 8);
                    int32_t dm = dx + dy;
                    bool motif = (dm == 6) || (dm == 7) || ((dx <= 1) && (dy <= 3)) || ((dy <= 1) && (dx <= 3));
                    if ((y < 3) || (y > 60)) {
                        px = (uint8_t)(108 + (n / 2));
                    } else if (motif) {
                        px = (uint8_t)(104 + (n / 2));
                    } else {
                        px = (uint8_t)(74 + (n / 2) - (y / 16));
                    }
                } else if (tx_id == 2) {
                    int32_t row = y / 16;
                    int32_t bx = (x + ((row & 1) * 16)) & 31;
                    int32_t by = y & 15;
                    if ((by == 0) || (bx == 0)) {
                        px = (uint8_t)(6 + (n / 2));
                    } else {
                        int32_t blk_tone = tex_noise(row, (x + ((row & 1) * 16)) / 32, 55) / 32;
                        px = (uint8_t)(14 + blk_tone + (n / 2));
                    }
                } else if (tx_id == 3) {
                    int32_t brow = y / 8;
                    int32_t bx2 = (x + ((brow & 1) * 8)) & 15;
                    int32_t by2 = y & 7;
                    if ((by2 == 0) || (bx2 == 0)) {
                        px = (uint8_t)(10 + (n / 3));
                    } else {
                        px = (uint8_t)(67 + (n / 2) + ((brow * 3) & 3));
                    }
                } else if (tx_id == 4) {
                    int32_t cell = ((x / 8) + (y / 8)) & 1;
                    int32_t plank = (cell == 0) ? (y & 7) : (x & 7);
                    int32_t seam  = (cell == 0) ? (x & 7) : (y & 7);
                    if ((plank == 0) || (seam == 0)) {
                        px = 35U;
                    } else {
                        px = (uint8_t)(43 + (cell * 4) + (n / 2));
                    }
                } else if (tx_id == 5) {
                    int32_t u = (x + y) / 16;
                    int32_t v = (x - y + 128) / 16;
                    bool edge = (((x + y) & 15) == 0) || (((x - y + 128) & 15) == 0);
                    int32_t vein = tex_noise(x / 2, (x + y) / 3, 77) / 32;
                    if (edge) {
                        px = 12U;
                    } else if (((u + v) & 1) == 0) {
                        px = (uint8_t)(146 + (vein / 2));
                    } else {
                        px = (uint8_t)(10 + (vein / 2));
                    }
                } else if (tx_id == 6) {
                    int32_t cx = abs_i32(x - 32);
                    int32_t cy = abs_i32(y - 32);
                    if ((cx < 5) && (cy < 5)) {
                        px = (uint8_t)(108 + (n / 2));
                    } else if ((cx > 26) || (cy > 26) || (cx == 20) || (cy == 20)) {
                        px = (uint8_t)(135 + (n / 3));
                    } else {
                        px = (uint8_t)(141 + (n / 3));
                    }
                } else if (tx_id == 7) {
                    bool lock_plate = (x >= 26) && (x <= 37) && (y >= 28) && (y <= 40);
                    bool keyhole = (x >= 31) && (x <= 32) && (y >= 32) && (y <= 37);
                    if (keyhole) {
                        px = 2U;
                    } else if (lock_plate) {
                        px = (uint8_t)(110 + (n / 2));
                    } else {
                        bool rib = ((x & 7) < 2) || ((y & 15) < 2);
                        bool rivet = ((x & 7) == 4) && ((y & 15) == 8);
                        if (rivet)    { px = 26U; }
                        else if (rib) { px = (uint8_t)(19 + (n / 3)); }
                        else          { px = (uint8_t)(11 + (n / 2)); }
                    }
                } else if (tx_id == 8) {
                    int32_t xm = x & 7;
                    bool bar = (xm == 3) || (xm == 4);
                    bool rail = (y < 4) || (y > 59) || ((y >= 29) && (y <= 32));
                    bool finial = (y >= 6) && (y <= 10) && ((xm == 2) || (xm == 5));
                    if (bar || rail || finial) {
                        px = (uint8_t)(14 + ((xm & 1) * 6) + (n / 3));
                    } else {
                        px = 0U;
                    }
                } else if (tx_id == 9) {
                    int32_t cx9 = abs_i32(x - 32);
                    bool arch_stone = (cx9 > 24) || (y < 5) || (y > 58) || ((y < 22) && ((cx9 + (((22 - y) * 3) / 4)) > 25));
                    bool mullion = (cx9 <= 1) || (y == 32) || (((x + y) & 7) == 0) || (((x - y + 64) & 7) == 0);
                    if (arch_stone) {
                        px = (uint8_t)(13 + (n / 2));
                    } else if (mullion) {
                        px = 7U;
                    } else {
                        int32_t rain = tex_noise(x, y / 6, 203) / 26;
                        px = (uint8_t)(176 + rain);
                    }
                } else if (tx_id == 10) {
                    int32_t sy = y & 15;
                    if ((x < 3) || (x > 60) || (sy < 2)) {
                        px = (uint8_t)(38 + (n / 2));
                    } else {
                        int32_t book = x / 5;
                        int32_t bcol = tex_noise(book, y / 16, 303) & 3;
                        if ((x % 5) == 0) {
                            px = 34U;
                        } else if (sy < 4) {
                            px = 5U;
                        } else {
                            if (bcol == 0) { px = (uint8_t)(76 + (n / 2)); }
                            if (bcol == 1) { px = (uint8_t)(46 + (n / 2)); }
                            if (bcol == 2) { px = (uint8_t)(105 + (n / 2)); }
                            if (bcol == 3) { px = (uint8_t)(172 + (n / 2)); }
                        }
                    }
                } else if (tx_id == 11) {
                    bool frame11 = ((x & 15) == 0) || ((x & 15) == 15) || ((y & 15) == 0) || (y > 54);
                    if (frame11) {
                        px = (uint8_t)(149 + (n / 3));
                    } else {
                        px = (uint8_t)(182 + ((64 - y) / 8));
                    }
                } else if (tx_id == 12) {
                    int32_t cx12 = abs_i32(x - 32);
                    bool pilaster = (cx12 > 23) || ((y < 18) && ((cx12 + (18 - y)) > 26));
                    if (pilaster) {
                        px = (uint8_t)(147 + (n / 2));
                    } else if (y < 38) {
                        px = (uint8_t)(184 + ((38 - y) / 6));
                    } else {
                        px = (uint8_t)(206 + (n / 2));
                    }
                } else if (tx_id == 13) {
                    int32_t ex = ((x + ((y & 7) - 3)) & 15) - 8;
                    int32_t ey = (y & 15) - 8;
                    int32_t ed = (ex * ex) + (ey * ey * 2);
                    if (ed <= 4) {
                        px = 252U;
                    } else if ((ed >= 14) && (ed <= 26)) {
                        px = (uint8_t)(212 + (n / 2));
                    } else {
                        px = (uint8_t)(232 + (n / 2));
                    }
                } else if (tx_id == 14) {
                    int32_t vx = x - 32;
                    int32_t vy = y - 32;
                    int32_t ring = ((vx * vx) + (vy * vy)) / 36;
                    int32_t twist = ((x + ring) / 8) + ((y - ring) / 8);
                    if ((twist & 1) == 0) {
                        px = (uint8_t)(204 + (n / 2));
                    } else {
                        px = (uint8_t)(230 + (n / 2));
                    }
                } else {
                    int32_t wave = (x + ((y & 7) - 4)) & 15;
                    if ((wave < 3) || ((y & 15) < 2)) {
                        px = (uint8_t)(242 + (n / 2));
                    } else {
                        px = (uint8_t)(198 + (n / 2));
                    }
                }
                tx[pos++] = px;
            }
        }
    }
}

static void build_sprites(uint8_t sp[16384]) {
    int pos = 0;
    for (int32_t sid = 0; sid < 16; sid++) {
        for (int32_t y = 0; y < 32; y++) {
            for (int32_t x = 0; x < 32; x++) {
                int32_t cx = abs_i32(x - 16);
                uint8_t px = 0U;

                if ((sid == 0) || (sid == 12)) {
                    int32_t by_off = (sid == 12) ? 1 : 0;
                    bool head = (y >= (3 + by_off)) && (y <= (10 + by_off)) && (cx <= 4);
                    bool eyes = (y == (6 + by_off)) && ((x == 14) || (x == 18));
                    bool crack = (x == 17) && (y >= (4 + by_off)) && (y <= (9 + by_off));
                    bool coat = (y >= 11) && (y <= 29) && (cx <= (4 + ((y - 11) / 4)));
                    bool blade = (x >= 23) && (x <= 24) && (y >= 6) && (y <= 16);
                    if (sid == 12) {
                        blade = (x >= 22) && (x <= 26) && (y >= 11) && (y <= 13);
                    }
                    if (eyes)       { px = 216U; }
                    else if (crack) { px = 68U; }
                    else if (head)  { px = 152U; }
                    else if (blade) { px = 184U; }
                    else if (coat)  { px = ((cx <= 1) && (y < 22)) ? 78U : (uint8_t)(10 + (cx & 3)); }
                    /* Cracked porcelain mask, high collar, brass buttons and a gloved sword hand. */
                    int32_t row = y - by_off;
                    if (head && (cx == 4) && ((row == 3) || (row >= 9))) { px = 0U; }
                    if (head && (cx == 3) && (row >= 4)) { px = 143U; }
                    if ((row == 6) && (cx >= 1) && (cx <= 3)) { px = 4U; }
                    if (eyes) { px = 222U; }
                    if ((row == 9) && (cx <= 1)) { px = 39U; }
                    if ((y >= 12) && (y <= 17) && (cx == 17 - y)) { px = 148U; }
                    if ((y >= 18) && (y <= 26) && (cx == 0) && (y % 3 == 0)) { px = 123U; }
                    if ((y >= 13) && (y <= 21) && (cx >= 5) && (cx <= 7)) { px = 19U; }
                    if ((y >= 15) && (y <= 17) && (x >= 22) && (x <= 24)) { px = 46U; }
                    if ((y == 14) && (x >= 21) && (x <= 26)) { px = 118U; }
                    if (blade && (x == 23) && (y < 14)) { px = 158U; }
                } else if ((sid == 1) || (sid == 13)) {
                    bool helm = (y >= 2) && (y <= 8) && (cx <= 4);
                    bool torso = (y >= 9) && (y <= 23) && (cx <= 7);
                    bool legs = (y >= 24) && (y <= 30) && (cx >= 2) && (cx <= 5);
                    int32_t pend_x = (sid == 13) ? 18 : 14;
                    bool core = (y >= 13) && (y <= 18) && (abs_i32(x - pend_x) <= 2);
                    if (core) { px = 124U; }
                    else if (helm || torso || legs) {
                        px = ((x == 16) || (y == 9) || (y == 23)) ? 98U : (uint8_t)(108 + ((x + y) & 7));
                    }
                    /* Recessed dial, swinging bob and bright escapement. */
                    if (helm && (y == 5)) { px = 4U; }
                    if ((y == 5) && (cx == 2)) { px = 254U; }
                    if (torso && (cx < 5) && (y > 10) && (y < 22) && !core) { px = 37U; }
                    if (core && (x == pend_x) && (y == 15)) { px = 159U; }
                    if (torso && (cx == 6)) { px = 122U; }
                } else if ((sid == 2) || (sid == 14)) {
                    int32_t phase_s = (sid == 14) ? 7 : 5;
                    int32_t tatter = ((x * phase_s) + sid) & 3;
                    bool shroud = (y >= 4) && (y <= (27 - tatter)) && (cx <= (3 + ((y - 4) / 3)));
                    bool eyes2 = (y == 9) && ((x == 14) || (x == 18));
                    if (eyes2)       { px = 126U; }
                    else if (shroud) { px = (uint8_t)(236 + ((28 - y) / 2)); }
                    /* Open hood and torn folds. */
                    if ((y >= 7) && (y <= 12) && (cx <= 3) && (cx + y < 14)) { px = 3U; }
                    if (eyes2) { px = 127U; }
                    if (shroud && (y >= 14) && ((cx + tatter) % 4 == 1)) { px = 233U; }
                    if ((y >= 12) && (y <= 17) && (cx == y - 8)) { px = 251U; }
                } else if (sid == 3) {
                    bool crown = (y >= 1) && (y <= 5) && (cx <= 6) && (((x & 1) == 0) || (y >= 4));
                    bool body3 = (y >= 6) && (y <= 30) && (cx <= (6 + ((y - 6) / 5)));
                    bool lanterns = (y >= 12) && (y <= 16) && (cx >= 8) && (cx <= 10);
                    bool visor = (y == 8) && (cx <= 4);
                    if (lanterns || visor) { px = 252U; }
                    else if (crown)        { px = 114U; }
                    else if (body3)        { px = (uint8_t)(72 + (cx * 2)); }
                    /* A gilded chain and the Warden's single unblinking eye. */
                    if (body3 && (y < 11) && (cx <= 5)) { px = 3U; }
                    if (visor) { px = 127U; }
                    if ((y >= 7) && (y <= 9) && (cx == 0)) { px = 254U; }
                    if ((y >= 11) && (y <= 17) && (cx == 17 - y)) { px = 123U; }
                    if ((y >= 17) && (y <= 28) && (cx == 0)) { px = 111U; }
                    if ((y == 18) && (cx <= 1)) { px = 159U; }
                    if (lanterns && (cx == 9) && (y != 16)) { px = 127U; }
                    if (body3 && (y == 29)) { px = 116U; }
                } else if (sid == 4) {
                    int32_t brim = (y == 7) ? 4 : 2;
                    bool hat = (y >= 4) && (y <= 7) && (cx <= brim);
                    bool pole = (cx <= 1) && (y >= 8) && (y <= 29);
                    bool hooks = (y == 9) && (cx <= 5);
                    bool draped_coat = (y >= 11) && (y <= 23) && (x >= 12) && (x <= 20);
                    bool feet = (y >= 28) && (y <= 30) && (cx <= 5);
                    if (hat || draped_coat)         { px = 18U; }
                    else if (pole || hooks || feet) { px = 48U; }
                } else if (sid == 5) {
                    bool case_box = (y >= 3) && (y <= 30) && (cx <= 5);
                    bool dial = (y >= 5) && (y <= 11) && (cx <= 3);
                    bool hands = ((x == 16) && (y >= 6) && (y <= 8)) || ((y == 8) && (x >= 16) && (x <= 18));
                    bool pend = (y >= 15) && (y <= 23) && (cx <= 1);
                    if (hands)         { px = 4U; }
                    else if (dial)     { px = 152U; }
                    else if (pend)     { px = 118U; }
                    else if (case_box) { px = (uint8_t)(44 + (cx * 2)); }
                } else if (sid == 6) {
                    bool stand6 = ((cx == 5) && (y >= 10) && (y <= 30)) || ((y == 29) && (cx <= 6));
                    bool sheet = (y >= 5) && (y <= 25) && (cx <= 4);
                    if (sheet)       { px = (uint8_t)(144 + (cx * 2)); }
                    else if (stand6) { px = 46U; }
                } else if (sid == 7) {
                    bool back7 = (y >= 8) && (y <= 23) && (cx <= 6);
                    bool arms7 = (y >= 17) && (y <= 24) && (cx <= 8);
                    bool legs7 = (y >= 25) && (y <= 30) && ((cx == 5) || (cx == 6));
                    if (arms7 || back7) {
                        px = (((x + y) & 3) == 0) ? 72U : 82U;
                    } else if (legs7) {
                        px = 44U;
                    }
                } else if (sid == 8) {
                    bool cork = (y >= 14) && (y <= 16) && (cx <= 1);
                    bool vial = (y >= 17) && (y <= 28) && (cx <= 3);
                    if (cork)      { px = 50U; }
                    else if (vial) { px = (uint8_t)(178 + (28 - y)); }
                } else if (sid == 9) {
                    bool handle9 = (y == 15) && (cx <= 2);
                    bool can = (y >= 17) && (y <= 29) && (cx <= 4);
                    if (handle9 || can) { px = (uint8_t)(108 + (cx * 3)); }
                } else if (sid == 10) {
                    bool bow = (y >= 14) && (y <= 19) && (cx <= 3) && ((cx >= 2) || (y == 14) || (y == 19));
                    bool shaft = (x == 16) && (y >= 20) && (y <= 28);
                    bool teeth = (y >= 25) && (y <= 28) && (x >= 17) && (x <= 19) && ((y & 1) == 1);
                    if (bow || shaft || teeth) { px = 122U; }
                } else if (sid == 11) {
                    int32_t dy11 = y - 16;
                    int32_t dx11 = x - 16;
                    int32_t r2 = (dx11 * dx11) + (dy11 * dy11);
                    if (r2 <= 9)       { px = 254U; }
                    else if (r2 <= 25) { px = 244U; }
                } else {
                    bool folio = (y >= 13) && (y <= 28) && (cx <= 5);
                    bool seal = (y >= 23) && (y <= 25) && (x >= 17) && (x <= 19);
                    bool ink = ((y == 16) || (y == 19) || (y == 22)) && (cx <= 3);
                    if (seal)       { px = 86U; }
                    else if (ink)   { px = 38U; }
                    else if (folio) { px = 152U; }
                }
                sp[pos++] = px;
            }
        }
    }
}

static const uint32_t K_FONT_PACKED[96 * 2] = {
    0U, 0U, 404232216U, 402659328U, 1819026432U, 0U, 1828613228U, 4268490752U,
    410935356U, 108795904U, 3335264304U, 1724252160U, 946616438U, 3698720768U, 404238336U, 0U,
    202911792U, 806882304U, 806882316U, 202911744U, 6700287U, 1013317632U, 1579134U, 404226048U,
    0U, 404238336U, 126U, 0U, 0U, 404226048U, 101455920U, 1623195648U,
    2093403870U, 4142300160U, 406329368U, 404258304U, 2093354040U, 1623653888U, 2093352508U, 113671168U,
    473722060U, 4262202368U, 4274060294U, 113671168U, 945864956U, 3334896640U, 4274392088U, 808464384U,
    2093401724U, 3334896640U, 2093401726U, 101480448U, 1579008U, 404226048U, 1579008U, 404238336U,
    202911840U, 806882304U, 32256U, 2113929216U, 1613764620U, 405823488U, 2093354008U, 402659328U,
    2093407966U, 3737155584U, 946652870U, 4274439680U, 4234569340U, 1718025216U, 1013366976U, 3227925504U,
    4167853670U, 1718417408U, 4267862136U, 1751318016U, 4267862136U, 1751183360U, 1013366976U, 3462807040U,
    3334915838U, 3334915584U, 1008211992U, 404241408U, 504105996U, 3435952128U, 3865472120U, 1818682880U,
    4032847968U, 1650916864U, 3337551614U, 3603351040U, 3337025246U, 3469133312U, 2093401798U, 3334896640U,
    4234569340U, 1616965632U, 2093401798U, 3604904966U, 4234569340U, 1818682880U, 2093375544U, 247888896U,
    2119833624U, 404241408U, 3334915782U, 3334896640U, 3334915782U, 1815613440U, 3334919934U, 4277061120U,
    3328981048U, 1824966144U, 1717986876U, 404241408U, 4274424856U, 845610496U, 1009791024U, 808467456U,
    3227529240U, 201719808U, 1007422476U, 202128384U, 272133318U, 0U, 0U, 255U,
    806882304U, 0U, 30732U, 2093774336U, 3764419686U, 1718017024U, 31942U, 3234233344U,
    470580428U, 3435951616U, 31942U, 4274027520U, 1013342456U, 1616965632U, 30412U, 3430681848U,
    3764415606U, 1718019584U, 402667544U, 404241408U, 100664838U, 107374140U, 3764414060U, 2020402688U,
    941103128U, 404241408U, 60670U, 3603351040U, 56422U, 1717986816U, 31942U, 3334896640U,
    56422U, 1719427312U, 30412U, 3430681630U, 56438U, 1616965632U, 31936U, 2080831488U,
    808516656U, 808852480U, 52428U, 3435951616U, 50886U, 1815613440U, 50902U, 4268518400U,
    50796U, 946652672U, 50886U, 3463841404U, 64664U, 811924480U, 472920288U, 808459264U,
    404232192U, 404232192U, 3761254428U, 808509440U, 1994129408U, 0U, 4278124286U, 4278124032U
};

static void build_font(uint8_t f[768]) {
    int pos = 0;
    for (int g = 0; g < 96; g++) {
        uint32_t hi = K_FONT_PACKED[g * 2];
        uint32_t lo = K_FONT_PACKED[(g * 2) + 1];
        f[pos++] = (uint8_t)((hi >> 24U) & 255U);
        f[pos++] = (uint8_t)((hi >> 16U) & 255U);
        f[pos++] = (uint8_t)((hi >>  8U) & 255U);
        f[pos++] = (uint8_t)( hi         & 255U);
        f[pos++] = (uint8_t)((lo >> 24U) & 255U);
        f[pos++] = (uint8_t)((lo >> 16U) & 255U);
        f[pos++] = (uint8_t)((lo >>  8U) & 255U);
        f[pos++] = (uint8_t)( lo         & 255U);
    }
}

void init_asset_bank(AssetBank *ab) {
    build_palette(ab->pal_rgb);
    build_colormaps(ab->pal_rgb, ab->cmaps);
    build_textures(ab->textures);
    build_sprites(ab->sprites);
    build_font(ab->font8x8);
}

int32_t resolve_texture_id(int32_t tex_id, bool delusion_active) {
    if (tex_id == 99) { return 99; }
    int32_t t = tex_id & 15;
    if (!delusion_active) { return t; }
    if (t == 1) { return 13; }
    if ((t == 4) || (t == 5)) { return 14; }
    if ((t == 0) || (t == 2)) { return 15; }
    return t;
}

int32_t resolve_entity_sprite(int32_t ent_kind, bool lucid_reality, int32_t anim_tic) {
    bool alt = ((anim_tic & 16) != 0);
    if (ent_kind == 1) {
        if (lucid_reality) { return 4; }
        return alt ? 12 : 0;
    }
    if (ent_kind == 2) {
        if (lucid_reality) { return 5; }
        return alt ? 13 : 1;
    }
    if (ent_kind == 3) {
        if (lucid_reality) { return 6; }
        return alt ? 14 : 2;
    }
    if (ent_kind == 4)  { return lucid_reality ? 7 : 3; }
    if (ent_kind == 5)  { return 8; }
    if (ent_kind == 6)  { return 9; }
    if (ent_kind == 7)  { return 10; }
    if (ent_kind == 10) { return 15; }
    return 11;
}
