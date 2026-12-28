/* fixed_math.c — Q16.16 Two's-Complement Math, Bam12 Trig, Deterministic PRNG & FNV-1a64
 * Part of noom v1.1 ("The Quiet Ward") — Apache-2.0
 * Bit-for-bit identical to npk/src/fixed_math.npk; zero floats.
 */
#include "noom.h"

int64_t asr64(int64_t v, int32_t sh) {
    uint64_t s = (uint64_t)((uint32_t)(sh & 63));
    if (v >= 0) {
        uint64_t uv = (uint64_t)v;
        return (int64_t)(uv >> s);
    }
    uint64_t inv = ~((uint64_t)v);
    uint64_t shifted = ~(inv >> s);
    return (int64_t)shifted;
}

int32_t clamp_i64_to_i32(int64_t v) {
    if (v > 2147483647LL)  { return 2147483647; }
    if (v < -2147483647LL) { return -2147483647; }
    return (int32_t)v;
}

int32_t clamp_i32(int32_t v, int32_t lo, int32_t hi) {
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

int32_t min_i32(int32_t a, int32_t b) {
    return (a < b) ? a : b;
}

int32_t max_i32(int32_t a, int32_t b) {
    return (a > b) ? a : b;
}

int32_t abs_i32(int32_t v) {
    int64_t w = (int64_t)v;
    if (w < 0) { w = -w; }
    return clamp_i64_to_i32(w);
}

int32_t fx_mul(int32_t a, int32_t b) {
    int64_t prod = (int64_t)a * (int64_t)b;
    return clamp_i64_to_i32(asr64(prod, 16));
}

int32_t fx_div(int32_t num, int32_t den) {
    if (den == 0) {
        return (num >= 0) ? 2147483647 : -2147483647;
    }
    int64_t n64 = (int64_t)num * 65536LL;
    int64_t q = n64 / (int64_t)den;
    return clamp_i64_to_i32(q);
}

int32_t isqrt_i64(int64_t n) {
    if (n <= 0) { return 0; }
    uint64_t rem = (uint64_t)n;
    uint64_t root = 0ULL;
    uint64_t bit = 1ULL << 62U;
    int32_t guard0 = 32;
    while ((bit > rem) && (guard0 > 0)) {
        bit >>= 2U;
        guard0--;
    }
    int32_t guard1 = 33;
    while ((bit != 0ULL) && (guard1 > 0)) {
        uint64_t cand = root + bit;
        if (rem >= cand) {
            rem -= cand;
            root = (root >> 1U) + bit;
        } else {
            root >>= 1U;
        }
        bit >>= 2U;
        guard1--;
    }
    if (root > 2147483647ULL) { return 2147483647; }
    return (int32_t)root;
}

int32_t fx_hypot(int32_t dx, int32_t dy) {
    int64_t x = (int64_t)dx;
    int64_t y = (int64_t)dy;
    int64_t ax = (x < 0) ? -x : x;
    int64_t ay = (y < 0) ? -y : y;
    if ((ax > 536870912LL) || (ay > 536870912LL)) {
        int64_t xs = asr64(x, 8);
        int64_t ys = asr64(y, 8);
        int32_t rs = isqrt_i64((xs * xs) + (ys * ys));
        return clamp_i64_to_i32((int64_t)rs * 256LL);
    }
    return isqrt_i64((x * x) + (y * y));
}

void init_trig_table(TrigTable *t) {
    int32_t q1[1025];
    for (int32_t i = 0; i <= 1024; i++) {
        int32_t val = 0;
        if (i == 0) {
            val = 0;
        } else if (i == 1024) {
            val = 65536;
        } else {
            int64_t x  = ((int64_t)i * 102944LL) / 1024LL;
            int64_t x2 = asr64(x * x, 16);
            int64_t x3 = asr64(x2 * x, 16);
            int64_t x5 = asr64(x3 * x2, 16);
            int64_t x7 = asr64(x5 * x2, 16);
            int64_t s  = x - (x3 / 6LL) + (x5 / 120LL) - (x7 / 5040LL);
            if (s < 0LL)     { s = 0LL; }
            if (s > 65536LL) { s = 65536LL; }
            val = (int32_t)s;
        }
        q1[i] = val;
    }
    for (int32_t a = 0; a < 4096; a++) {
        int32_t sv = 0;
        if (a <= 1024) {
            sv = q1[a];
        } else if (a < 2048) {
            sv = q1[2048 - a];
        } else if (a <= 3072) {
            sv = -q1[a - 2048];
        } else {
            sv = -q1[4096 - a];
        }
        t->sin_tab[a] = sv;
    }
}

int32_t trig_sin(const TrigTable *t, int32_t ang) {
    return t->sin_tab[ang & 4095];
}

int32_t trig_cos(const TrigTable *t, int32_t ang) {
    return t->sin_tab[(ang + 1024) & 4095];
}

int32_t bam12_atan2(int32_t dy, int32_t dx) {
    if ((dx == 0) && (dy == 0)) { return 0; }
    int64_t ax = (int64_t)dx;
    if (ax < 0) { ax = -ax; }
    int64_t ay = (int64_t)dy;
    if (ay < 0) { ay = -ay; }

    int64_t mn = ax;
    int64_t mx = ay;
    if (ay < ax) {
        mn = ay;
        mx = ax;
    }
    int64_t r = (mn * 65536LL) / mx;
    int64_t num = r * (33554432LL + (140LL * (65536LL - r)));
    int32_t oct = clamp_i64_to_i32(asr64(num, 32));
    if (oct < 0)   { oct = 0; }
    if (oct > 512) { oct = 512; }

    int32_t q_ang = oct;
    if (ay > ax) {
        q_ang = 1024 - oct;
    }
    int32_t ang = q_ang;
    if (dx < 0) {
        if (dy >= 0) {
            ang = 2048 - q_ang;
        } else {
            ang = 2048 + q_ang;
        }
    } else {
        if (dy < 0) {
            ang = (4096 - q_ang) & 4095;
        }
    }
    return ang & 4095;
}

uint32_t prng_next(uint32_t *state) {
    uint32_t x = *state;
    if (x == 0U) { x = 1313820493U; }
    x ^= (x << 13U);
    x ^= (x >> 17U);
    x ^= (x << 5U);
    *state = x;
    return x;
}

uint64_t fnv1a64_init(void) {
    return ((uint64_t)3421674724ULL << 32U) | 2216829733ULL;
}

uint64_t fnv1a64_u8(uint64_t h, uint8_t b) {
    uint64_t x = h ^ (uint64_t)b;
    return x * 1099511628211ULL;
}

uint64_t fnv1a64_i16(uint64_t h, int16_t v) {
    uint32_t u = (uint32_t)((uint16_t)v);
    uint64_t h1 = fnv1a64_u8(h, (uint8_t)(u & 255U));
    return fnv1a64_u8(h1, (uint8_t)((u >> 8U) & 255U));
}

uint64_t fnv1a64_i32(uint64_t h, int32_t v) {
    uint32_t u = (uint32_t)v;
    uint64_t h0 = fnv1a64_u8(h,  (uint8_t)(u & 255U));
    uint64_t h1 = fnv1a64_u8(h0, (uint8_t)((u >> 8U) & 255U));
    uint64_t h2 = fnv1a64_u8(h1, (uint8_t)((u >> 16U) & 255U));
    return fnv1a64_u8(h2, (uint8_t)((u >> 24U) & 255U));
}

void u64_to_hex16(uint64_t v, char out[17]) {
    static const char HEX[16] = {
        '0','1','2','3','4','5','6','7','8','9','a','b','c','d','e','f'
    };
    int pos = 0;
    for (int32_t sh = 60; sh >= 0; sh -= 4) {
        uint64_t nib = (v >> (uint32_t)sh) & 15ULL;
        out[pos++] = HEX[(int)nib];
    }
    out[16] = '\0';
}
