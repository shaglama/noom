/* demo_lump.c — 720-Tic Deterministic Director's Cut Benchmark Replay Tour ("The Quiet Ward")
 * Part of noom v1.1 — Apache-2.0
 * 1-to-1 lockstep twin of npk/src/demo_lump.npk.
 */
#include "noom.h"

InputCmd demo_cmd_for_tic(int32_t t) {
    int32_t  fwd  = 0;
    int32_t  strf = 0;
    int32_t  turn = 0;
    uint32_t btns = 0U;
    int32_t  wreq = -1;

    if (t < 20) {
        if (t == 19) {
            btns = 32U;
        }
    } else if (t < 290) {
        int32_t lt = t - 20;
        if (lt < 15) {
            fwd = 124;
            btns = 16U;
            turn = -14;
        } else if (lt < 35) {
            turn = 61;
            if (lt == 22) { btns = 1U; }
        } else if (lt == 35) {
            turn = 14;
        } else if (lt < 93) {
            fwd = 128;
            btns = 16U;
            if (lt == 40) { wreq = 2; }
            if ((lt == 44) || (lt == 62)) { btns |= 1U; }
            if ((lt >= 66) && (lt <= 76)) { btns |= 2U; }
        } else if (lt < 125) {
            turn = 64;
        } else if (lt < 169) {
            fwd = 128;
            btns = 16U;
        } else if (lt < 185) {
            turn = 64;
            if (lt == 172) { btns = 8U; }
        } else if (t < 273) {
            fwd = 128;
            btns = 16U;
            if ((t >= 238) && (t <= 242)) { fwd = 40; }
            if (lt == 188) { btns |= 8U; }
            if ((lt >= 196) && (lt <= 208)) { btns |= 2U; }
            if (t == 256) { wreq = 1; }
        } else {
            if (t == 289) { btns = 32U; }
        }
    } else if (t < 395) {
        int32_t gt = t - 290;
        if (t < 386) {
            fwd = 128;
            btns = 16U;
            if ((gt >= 22) && (gt <= 26)) {
                fwd = 48;
            }
            if ((gt == 20) || (gt == 25) || (gt == 38)) {
                btns |= 1U;
            }
            if ((gt >= 56) && (gt < 72)) {
                btns |= 2U;
            }
        } else {
            if (t == 394) { btns = 32U; }
        }
    } else if (t < 495) {
        int32_t pt = t - 395;
        if (pt == 4) { wreq = 3; }
        if (pt < 24) {
            fwd = 55;
            if (pt == 20) { btns = 1U; }
        } else {
            fwd = 20;
            if ((pt == 40) || (pt == 60) || (pt == 80)) {
                btns = 1U;
            }
        }
    } else {
        int32_t at = t - 495;
        if (at < 14) {
            fwd = 45;
        } else if (at < 44) {
            turn = -6;
        } else if (at < 104) {
            turn = 6;
            if ((at == 75) || (at == 84)) { btns = 1U; }
        } else if (at < 134) {
            turn = -6;
        } else {
            fwd = 122;
            btns = 16U;
        }
    }

    InputCmd cmd = { fwd, strf, turn, btns, wreq };
    return cmd;
}
