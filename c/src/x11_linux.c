/* x11_linux.c — Zero-Dependency Linux Raw AF_UNIX X11 + MIT-SHM + Mouse-Look/WarpPointer + PCM Pipe + PPM/WAV Writers
 * Part of noom v1.1 ("The Quiet Ward — Director's Cut") — Apache-2.0
 * Zero libX11, zero libxcb, zero SDL2, zero ALSA/PulseAudio C libraries, zero floats.
 */
#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE   700

#include "noom.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/stat.h>

int64_t monotonic_usec(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) { return 0; }
    return ((int64_t)ts.tv_sec * 1000000LL) + ((int64_t)ts.tv_nsec / 1000LL);
}

void sleep_usec(int64_t usec) {
    if (usec <= 0) { return; }
    struct timespec ts;
    ts.tv_sec  = (time_t)(usec / 1000000LL);
    ts.tv_nsec = (long)((usec % 1000000LL) * 1000LL);
    (void)nanosleep(&ts, NULL);
}

static void put_u16_le(uint8_t *b, size_t off, int32_t v) {
    uint32_t u = (uint32_t)v;
    b[off]     = (uint8_t)(u & 255U);
    b[off + 1] = (uint8_t)((u >> 8U) & 255U);
}

static void put_u32_le(uint8_t *b, size_t off, uint32_t v) {
    b[off]     = (uint8_t)(v & 255U);
    b[off + 1] = (uint8_t)((v >> 8U) & 255U);
    b[off + 2] = (uint8_t)((v >> 16U) & 255U);
    b[off + 3] = (uint8_t)((v >> 24U) & 255U);
}

static int32_t get_u16_le(const uint8_t *b, size_t off) {
    return (int32_t)b[off] | ((int32_t)b[off + 1] << 8);
}

static int32_t get_i16_le(const uint8_t *b, size_t off) {
    int32_t u = get_u16_le(b, off);
    return (u >= 32768) ? (u - 65536) : u;
}

static int32_t get_u16_be(const uint8_t *b, size_t off) {
    return ((int32_t)b[off] << 8) | (int32_t)b[off + 1];
}

static uint32_t get_u32_le(const uint8_t *b, size_t off) {
    return (uint32_t)b[off]
         | ((uint32_t)b[off + 1] << 8U)
         | ((uint32_t)b[off + 2] << 16U)
         | ((uint32_t)b[off + 3] << 24U);
}

static bool sock_write_all(int sfd, const uint8_t *buf, size_t n) {
    size_t off = 0;
    while (off < n) {
        ssize_t w = write(sfd, buf + off, n - off);
        if (w < 0) {
            if (errno == EINTR) { continue; }
            return false;
        }
        if (w == 0) { return false; }
        off += (size_t)w;
    }
    return true;
}

static bool sock_read_exact(int sfd, uint8_t *buf, size_t n) {
    size_t off = 0;
    while (off < n) {
        ssize_t r = read(sfd, buf + off, n - off);
        if (r < 0) {
            if (errno == EINTR) { continue; }
            return false;
        }
        if (r == 0) { return false; }
        off += (size_t)r;
    }
    return true;
}

static void x11_warp_pointer_center(X11Client *x) {
    if (x->sock_fd < 0) { return; }
    int32_t cx = x->win_w / 2;
    int32_t cy = x->win_h / 2;
    uint8_t wp[24];
    memset(wp, 0, sizeof(wp));
    wp[0] = 41U; /* WarpPointer */
    put_u16_le(wp, 2, 6);
    put_u32_le(wp, 4, 0U);
    put_u32_le(wp, 8, x->wid);
    put_u16_le(wp, 20, cx);
    put_u16_le(wp, 22, cy);
    (void)sock_write_all(x->sock_fd, wp, sizeof(wp));
    x->ignore_warp_event = true;
    x->last_mouse_x = cx;
    x->has_last_mouse = true;
}

static void x11_set_mouse_grab(X11Client *x, bool grab) {
    x->mouse_grabbed = grab;
    if (x->sock_fd < 0) { return; }
    uint8_t cwa[16];
    memset(cwa, 0, sizeof(cwa));
    cwa[0] = 2U; /* ChangeWindowAttributes */
    put_u16_le(cwa, 2, 4);
    put_u32_le(cwa, 4, x->wid);
    put_u32_le(cwa, 8, 16384U); /* CWCursor */
    put_u32_le(cwa, 12, grab ? x->blank_cursor : 0U);
    (void)sock_write_all(x->sock_fd, cwa, sizeof(cwa));
    if (grab) {
        x11_warp_pointer_center(x);
    }
}

static int32_t parse_display_number(const char *disp, char out_str[16]) {
    out_str[0] = '0';
    out_str[1] = '\0';
    if (!disp || disp[0] == '\0') { return 0; }
    const char *colon = strchr(disp, ':');
    if (!colon || colon[1] == '\0') { return 0; }
    int32_t num = 0;
    int pos = 0;
    for (const char *p = colon + 1; *p != '\0' && *p != '.'; p++) {
        if (*p < '0' || *p > '9') { break; }
        num = (num * 10) + (*p - '0');
        if (pos < 15) { out_str[pos++] = *p; }
    }
    if (pos == 0) { out_str[0] = '0'; out_str[1] = '\0'; return 0; }
    out_str[pos] = '\0';
    return num;
}

static size_t read_xauth_cookie(const char *disp_num_str, uint8_t cookie_out[64]) {
    char path[512];
    const char *xa = getenv("XAUTHORITY");
    if (xa && xa[0] != '\0') {
        snprintf(path, sizeof(path), "%s", xa);
    } else {
        const char *home = getenv("HOME");
        if (!home || home[0] == '\0') { return 0; }
        snprintf(path, sizeof(path), "%s/.Xauthority", home);
    }

    int afd = open(path, O_RDONLY);
    if (afd < 0) { return 0; }
    uint8_t buf[16384];
    ssize_t n = read(afd, buf, sizeof(buf));
    close(afd);
    if (n < 12) { return 0; }

    size_t len = (size_t)n;
    size_t pos = 0;
    size_t dlen = strlen(disp_num_str);
    while ((pos + 10) <= len) {
        size_t alen = (size_t)get_u16_be(buf, pos + 2);
        pos += 4;
        if ((pos + alen + 2) > len) { break; }
        pos += alen;

        size_t num_len = (size_t)get_u16_be(buf, pos);
        pos += 2;
        if ((pos + num_len + 2) > len) { break; }
        size_t num_off = pos;
        pos += num_len;

        size_t name_len = (size_t)get_u16_be(buf, pos);
        pos += 2;
        if ((pos + name_len + 2) > len) { break; }
        size_t name_off = pos;
        pos += name_len;

        size_t data_len = (size_t)get_u16_be(buf, pos);
        pos += 2;
        if ((pos + data_len) > len) { break; }
        size_t data_off = pos;
        pos += data_len;

        bool num_ok = (num_len == 0) || ((num_len == dlen) && (memcmp(buf + num_off, disp_num_str, dlen) == 0));
        bool proto_ok = (name_len == 18) && (memcmp(buf + name_off, "MIT-MAGIC-COOKIE-1", 18) == 0);
        if (num_ok && proto_ok && data_len > 0 && data_len <= 64) {
            memcpy(cookie_out, buf + data_off, data_len);
            return data_len;
        }
    }
    return 0;
}

static void handle_x11_event(X11Client *x, const uint8_t ev[32]) {
    uint8_t ev_type = ev[0] & 127U;
    uint8_t detail  = ev[1];
    if (ev_type == 10U) {
        /* FocusOut can swallow releases when the player changes windows. */
        memset(x->keys, 0, sizeof(x->keys));
        x->mouse_btns = 0U;
        x->mouse_dx_accum = 0;
        x->wheel_delta = 0;
        x->has_last_mouse = false;
        if (x->mouse_grabbed) { x11_set_mouse_grab(x, false); }
        return;
    }
    /* Keep a tap until the next poll even if both events arrived during one frame.
     * Key bits 0/1 are held/pressed, mouse bits 0..2/3..5 play the same roles. */
    if (ev_type == 2U) {
        x->keys[detail] = 3U;
        if (detail == 9U) {
            x->should_quit = true;
        }
    } else if (ev_type == 3U) {
        x->keys[detail] &= 2U;
    } else if (ev_type == 4U) {
        if (detail == 1U) { x->mouse_btns |= 9U; }
        if (detail == 2U) { x->mouse_btns |= 18U; }
        if (detail == 3U) { x->mouse_btns |= 36U; }
        if (detail == 4U) { x->wheel_delta += 1; }
        if (detail == 5U) { x->wheel_delta -= 1; }
    } else if (ev_type == 5U) {
        if (detail == 1U) { x->mouse_btns &= (uint8_t)~1U; }
        if (detail == 2U) { x->mouse_btns &= (uint8_t)~2U; }
        if (detail == 3U) { x->mouse_btns &= (uint8_t)~4U; }
    } else if (ev_type == 6U) {
        int32_t ex = get_i16_le(ev, 24);
        int32_t ey = get_i16_le(ev, 26);
        int32_t cx = x->win_w / 2;
        int32_t cy = x->win_h / 2;
        if (x->mouse_grabbed) {
            if (x->ignore_warp_event && (ex == cx) && (ey == cy)) {
                x->ignore_warp_event = false;
                x->last_mouse_x = cx;
            } else {
                x->mouse_dx_accum += (ex - x->last_mouse_x);
                x->last_mouse_x = ex;
                x->has_last_mouse = true;
            }
        } else {
            if (x->has_last_mouse) {
                x->mouse_dx_accum += clamp_i32(ex - x->last_mouse_x, -120, 120);
            }
            x->last_mouse_x = ex;
            x->has_last_mouse = true;
        }
    } else if (ev_type == 17U) {
        x->should_quit = true;
    } else if (ev_type == 33U) {
        uint32_t atom = get_u32_le(ev, 12);
        if ((x->atom_wm_delete != 0U) && (atom == x->atom_wm_delete)) {
            x->should_quit = true;
        }
    }
}

static bool x11_wait_reply(X11Client *x, uint8_t rep32[32]) {
    for (int guard = 0; guard < 256; guard++) {
        if (!sock_read_exact(x->sock_fd, rep32, 32)) { return false; }
        uint8_t code = rep32[0];
        if (code == 1U) {
            uint32_t extra_w = get_u32_le(rep32, 4);
            if ((extra_w > 0U) && (extra_w < 16384U)) {
                size_t eb = (size_t)extra_w * 4U;
                uint8_t *sink = (uint8_t *)malloc(eb);
                if (sink) {
                    (void)sock_read_exact(x->sock_fd, sink, eb);
                    free(sink);
                }
            }
            return true;
        }
        if (code == 0U) { return false; }
        handle_x11_event(x, rep32);
    }
    return false;
}

static uint32_t x11_intern_atom(X11Client *x, const char *name) {
    size_t nlen = strlen(name);
    size_t pad = (4U - (nlen & 3U)) & 3U;
    size_t req_bytes = 8U + nlen + pad;
    if (req_bytes > 128U) { return 0U; }
    uint8_t req[128];
    memset(req, 0, req_bytes);
    req[0] = 16U;
    req[1] = 0U;
    put_u16_le(req, 2, (int32_t)(req_bytes / 4U));
    put_u16_le(req, 4, (int32_t)nlen);
    memcpy(req + 8, name, nlen);
    if (!sock_write_all(x->sock_fd, req, req_bytes)) { return 0U; }
    uint8_t rep[32];
    if (!x11_wait_reply(x, rep)) { return 0U; }
    return get_u32_le(rep, 8);
}

X11Client x11_empty_client(int32_t scale) {
    int32_t sc = clamp_i32(scale, 1, 4);
    X11Client xc;
    memset(&xc, 0, sizeof(xc));
    xc.scale = sc;
    xc.win_w = 320 * sc;
    xc.win_h = 200 * sc;
    xc.last_mouse_x = xc.win_w / 2;
    xc.sock_fd = -1;
    xc.shmid = -1;
    xc.root_depth = 24U;
    xc.max_req_words = 16384;
    return xc;
}

X11Client x11_connect_window(const char *title, int32_t scale, bool grab_mouse) {
    X11Client xc = x11_empty_client(scale);
    const char *disp_env = getenv("DISPLAY");
    const char *sock_override = getenv("NOOM_X11_SOCK");
    if ((!disp_env || disp_env[0] == '\0') && (!sock_override || sock_override[0] == '\0')) {
        return xc;
    }
    char disp_str[16];
    int32_t dnum = parse_display_number(disp_env, disp_str);

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    if (sock_override && sock_override[0] != '\0') {
        snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", sock_override);
    } else {
        snprintf(addr.sun_path, sizeof(addr.sun_path), "/tmp/.X11-unix/X%d", (int)dnum);
    }

    int sfd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sfd < 0) { return xc; }
    if (connect(sfd, (const struct sockaddr *)&addr, sizeof(addr)) != 0) {
        close(sfd);
        return xc;
    }

    uint8_t cookie[64];
    size_t clen = read_xauth_cookie(disp_str, cookie);
    const char *aname = (clen > 0) ? "MIT-MAGIC-COOKIE-1" : "";
    size_t nlen = strlen(aname);
    size_t npad = (4U - (nlen & 3U)) & 3U;
    size_t dpad = (4U - (clen & 3U)) & 3U;
    size_t setup_len = 12U + nlen + npad + clen + dpad;

    uint8_t setup[160];
    memset(setup, 0, sizeof(setup));
    setup[0] = 'l';
    put_u16_le(setup, 2, 11);
    put_u16_le(setup, 4, 0);
    put_u16_le(setup, 6, (int32_t)nlen);
    put_u16_le(setup, 8, (int32_t)clen);
    if (nlen > 0) { memcpy(setup + 12, aname, nlen); }
    if (clen > 0) { memcpy(setup + 12 + nlen + npad, cookie, clen); }

    if (!sock_write_all(sfd, setup, setup_len)) { close(sfd); return xc; }

    uint8_t shdr[8];
    if (!sock_read_exact(sfd, shdr, 8) || shdr[0] != 1U) {
        close(sfd);
        return xc;
    }
    int32_t add_words = get_u16_le(shdr, 6);
    if (add_words < 8 || add_words > 65535) { close(sfd); return xc; }
    size_t add_bytes = (size_t)add_words * 4U;
    uint8_t *sbody = (uint8_t *)calloc(1, add_bytes);
    if (!sbody) { close(sfd); return xc; }
    if (!sock_read_exact(sfd, sbody, add_bytes)) {
        free(sbody);
        close(sfd);
        return xc;
    }

    uint32_t rid_base  = get_u32_le(sbody, 4);
    uint32_t rid_mask  = get_u32_le(sbody, 8);
    int32_t vendor_len = get_u16_le(sbody, 16);
    int32_t max_req_w  = get_u16_le(sbody, 18);
    int32_t num_fmts   = (int32_t)sbody[21];
    size_t vpad = (4U - ((size_t)vendor_len & 3U)) & 3U;
    size_t screen_off = 32U + (size_t)vendor_len + vpad + ((size_t)num_fmts * 8U);
    if ((screen_off + 40U) > add_bytes) {
        free(sbody);
        close(sfd);
        return xc;
    }
    uint32_t root_wid   = get_u32_le(sbody, screen_off);
    uint32_t black_pix  = get_u32_le(sbody, screen_off + 12U);
    uint32_t root_vis   = get_u32_le(sbody, screen_off + 32U);
    uint8_t  root_depth = sbody[screen_off + 38U];
    free(sbody);

    uint32_t step = rid_mask & (0U - rid_mask);
    if (step == 0U) { step = 1U; }
    xc.sock_fd      = sfd;
    xc.wid          = rid_base + step;
    xc.gcid         = rid_base + (step * 2U);
    xc.shmseg       = rid_base + (step * 3U);
    uint32_t pix_1x1 = rid_base + (step * 4U);
    uint32_t tmp_gc  = rid_base + (step * 5U);
    xc.blank_cursor = rid_base + (step * 6U);
    xc.root_depth   = root_depth;
    if (max_req_w > 64) { xc.max_req_words = max_req_w; }

    int32_t ww = xc.win_w;
    int32_t wh = xc.win_h;

    uint8_t cw[160];
    memset(cw, 0, sizeof(cw));
    cw[0] = 1U;
    cw[1] = root_depth;
    put_u16_le(cw, 2, 10);
    put_u32_le(cw, 4, xc.wid);
    put_u32_le(cw, 8, root_wid);
    put_u16_le(cw, 12, 60);
    put_u16_le(cw, 14, 60);
    put_u16_le(cw, 16, ww);
    put_u16_le(cw, 18, wh);
    put_u16_le(cw, 20, 0);
    put_u16_le(cw, 22, 1);
    put_u32_le(cw, 24, root_vis);
    put_u32_le(cw, 28, 2050U);
    put_u32_le(cw, 32, black_pix);
    put_u32_le(cw, 36, 2261071U); /* 0x22804F: Key/Button/PointerMotion/Exposure/StructureNotify/FocusChange */

    cw[40] = 55U; /* CreateGC */
    put_u16_le(cw, 42, 4);
    put_u32_le(cw, 44, xc.gcid);
    put_u32_le(cw, 48, xc.wid);
    put_u32_le(cw, 52, 0U);

    cw[56] = 53U; /* CreatePixmap 1x1 depth 1 */
    cw[57] = 1U;
    put_u16_le(cw, 58, 4);
    put_u32_le(cw, 60, pix_1x1);
    put_u32_le(cw, 64, xc.wid);
    put_u16_le(cw, 68, 1);
    put_u16_le(cw, 70, 1);

    cw[72] = 55U; /* CreateGC tmp_gc fg=0 */
    put_u16_le(cw, 74, 5);
    put_u32_le(cw, 76, tmp_gc);
    put_u32_le(cw, 80, pix_1x1);
    put_u32_le(cw, 84, 4U);
    put_u32_le(cw, 88, 0U);

    cw[92] = 70U; /* PolyFillRectangle 1x1 -> 0 */
    put_u16_le(cw, 94, 5);
    put_u32_le(cw, 96, pix_1x1);
    put_u32_le(cw, 100, tmp_gc);
    put_u16_le(cw, 104, 0);
    put_u16_le(cw, 106, 0);
    put_u16_le(cw, 108, 1);
    put_u16_le(cw, 110, 1);

    cw[112] = 60U; /* FreeGC */
    put_u16_le(cw, 114, 2);
    put_u32_le(cw, 116, tmp_gc);

    cw[120] = 93U; /* CreateCursor */
    put_u16_le(cw, 122, 8);
    put_u32_le(cw, 124, xc.blank_cursor);
    put_u32_le(cw, 128, pix_1x1);
    put_u32_le(cw, 132, pix_1x1);

    cw[152] = 54U; /* FreePixmap */
    put_u16_le(cw, 154, 2);
    put_u32_le(cw, 156, pix_1x1);

    if (!sock_write_all(sfd, cw, sizeof(cw))) { close(sfd); xc.sock_fd = -1; return xc; }

    size_t tlen = strlen(title);
    if (tlen > 120U) { tlen = 120U; }
    size_t tpad = (4U - (tlen & 3U)) & 3U;
    size_t cp_len = 24U + tlen + tpad;
    uint8_t cp[160];
    memset(cp, 0, cp_len);
    cp[0] = 18U;
    cp[1] = 0U;
    put_u16_le(cp, 2, (int32_t)(cp_len / 4U));
    put_u32_le(cp, 4, xc.wid);
    put_u32_le(cp, 8, 39U);
    put_u32_le(cp, 12, 31U);
    cp[16] = 8U;
    put_u32_le(cp, 20, (uint32_t)tlen);
    memcpy(cp + 24, title, tlen);
    (void)sock_write_all(sfd, cp, cp_len);

    uint32_t wm_proto = x11_intern_atom(&xc, "WM_PROTOCOLS");
    uint32_t wm_del   = x11_intern_atom(&xc, "WM_DELETE_WINDOW");
    if (wm_proto != 0U && wm_del != 0U) {
        xc.atom_wm_delete = wm_del;
        uint8_t wmp[28];
        memset(wmp, 0, sizeof(wmp));
        wmp[0] = 18U;
        wmp[1] = 0U;
        put_u16_le(wmp, 2, 7);
        put_u32_le(wmp, 4, xc.wid);
        put_u32_le(wmp, 8, wm_proto);
        put_u32_le(wmp, 12, 4U);
        wmp[16] = 32U;
        put_u32_le(wmp, 20, 1U);
        put_u32_le(wmp, 24, wm_del);
        (void)sock_write_all(sfd, wmp, sizeof(wmp));
    }

    const char *no_shm = getenv("NOOM_DISABLE_SHM");
    bool allow_shm = (!no_shm || strcmp(no_shm, "1") != 0) && ((root_depth == 24U) || (root_depth == 32U));
    if (allow_shm) {
        uint8_t qe[16];
        memset(qe, 0, sizeof(qe));
        qe[0] = 98U;
        put_u16_le(qe, 2, 4);
        put_u16_le(qe, 4, 7);
        memcpy(qe + 8, "MIT-SHM", 7);
        if (sock_write_all(sfd, qe, sizeof(qe))) {
            uint8_t qrep[32];
            if (x11_wait_reply(&xc, qrep) && qrep[8] != 0U) {
                xc.shm_opcode = qrep[9];
            }
        }
    }

    if (xc.shm_opcode != 0U) {
        size_t fb_bytes = (size_t)ww * (size_t)wh * 4U;
        int sid = shmget(IPC_PRIVATE, fb_bytes, IPC_CREAT | 0600);
        if (sid >= 0) {
            void *at_ptr = shmat(sid, NULL, 0);
            if (at_ptr != (void *)-1 && at_ptr != NULL) {
                uint8_t at_req[20];
                memset(at_req, 0, sizeof(at_req));
                at_req[0] = xc.shm_opcode;
                at_req[1] = 1U;
                put_u16_le(at_req, 2, 4);
                put_u32_le(at_req, 4, xc.shmseg);
                put_u32_le(at_req, 8, (uint32_t)sid);
                at_req[12] = 0U;
                at_req[16] = 43U;
                put_u16_le(at_req, 18, 1);
                bool at_ok = sock_write_all(sfd, at_req, sizeof(at_req));
                uint8_t srep[32];
                bool sync_ok = at_ok && x11_wait_reply(&xc, srep);
                (void)shmctl(sid, IPC_RMID, NULL);
                if (sync_ok) {
                    xc.shmid = sid;
                    xc.shm_ptr = (uint8_t *)at_ptr;
                    xc.use_shm = true;
                } else {
                    (void)shmdt(at_ptr);
                }
            } else {
                (void)shmctl(sid, IPC_RMID, NULL);
            }
        }
    }

    uint8_t mw[12];
    memset(mw, 0, sizeof(mw));
    mw[0] = 8U;
    put_u16_le(mw, 2, 2);
    put_u32_le(mw, 4, xc.wid);
    mw[8] = 43U;
    put_u16_le(mw, 10, 1);
    uint8_t mrep[32];
    if (!sock_write_all(sfd, mw, sizeof(mw)) || !x11_wait_reply(&xc, mrep)) {
        if (xc.use_shm && xc.shm_ptr) {
            (void)shmdt(xc.shm_ptr);
            xc.use_shm = false;
        }
        close(sfd);
        xc.sock_fd = -1;
        return xc;
    }

    xc.connected = true;
    if (grab_mouse) {
        x11_set_mouse_grab(&xc, true);
    }
    return xc;
}

InputCmd x11_poll_cmd(X11Client *x, int32_t cur_weapon) {
    if (x->connected && !x->should_quit) {
        struct pollfd pfd;
        uint8_t ev[32];
        for (int guard = 0; guard < 128; guard++) {
            pfd.fd = x->sock_fd;
            pfd.events = POLLIN;
            pfd.revents = 0;
            int pv = poll(&pfd, 1, 0);
            if (pv <= 0) { break; }
            if ((pfd.revents & (POLLERR | POLLHUP)) != 0) {
                x->should_quit = true;
                break;
            }
            if ((pfd.revents & POLLIN) == 0) { break; }
            if (!sock_read_exact(x->sock_fd, ev, 32)) {
                x->should_quit = true;
                break;
            }
            handle_x11_event(x, ev);
        }
    }

    bool now_m = (x->keys[58] != 0U);
    if (now_m && !x->prev_mgrab && x->connected && !x->should_quit) {
        x11_set_mouse_grab(x, !x->mouse_grabbed);
    }
    x->prev_mgrab = (x->keys[58] & 1U) != 0U;

    int32_t fwd = 0;
    int32_t strf = 0;
    int32_t turn = 0;
    uint32_t btns = 0U;
    int32_t wreq = -1;

    if ((x->keys[25] != 0U) || (x->keys[111] != 0U)) { fwd += 128; }
    if ((x->keys[39] != 0U) || (x->keys[116] != 0U)) { fwd -= 128; }
    if (x->keys[40] != 0U) { strf += 112; }
    if (x->keys[38] != 0U) { strf -= 112; }
    if ((x->keys[114] != 0U) || (x->keys[27] != 0U)) { turn += 44; }
    if ((x->keys[113] != 0U) || (x->keys[24] != 0U)) { turn -= 44; }

    if (x->mouse_dx_accum != 0) {
        int32_t m_turn = clamp_i32((x->mouse_dx_accum * 3) / x->scale, -180, 180);
        turn += m_turn;
        x->mouse_dx_accum = 0;
        if (x->connected && !x->should_quit && x->mouse_grabbed) {
            x11_warp_pointer_center(x);
        }
    }

    if ((x->keys[50] != 0U) || (x->keys[62] != 0U)) { btns |= 16U; }
    if ((x->keys[65] != 0U) || (x->keys[37] != 0U) || ((x->mouse_btns & 9U) != 0U)) {
        btns |= 1U;
    }

    bool now_start = (x->keys[36] != 0U) || (x->keys[104] != 0U);
    if (now_start && !x->prev_start) { btns |= 32U; }
    x->prev_start = ((x->keys[36] | x->keys[104]) & 1U) != 0U;

    bool now_use = (x->keys[26] != 0U);
    bool now_rmb = ((x->mouse_btns & 36U) != 0U);
    if ((now_use && !x->prev_use) || (now_rmb && !x->prev_rmb)) { btns |= 2U; }
    x->prev_use = (x->keys[26] & 1U) != 0U;
    x->prev_rmb = (x->mouse_btns & 4U) != 0U;

    bool now_luc = (x->keys[41] != 0U);
    bool now_mmb = ((x->mouse_btns & 18U) != 0U);
    if ((now_luc && !x->prev_lucid) || (now_mmb && !x->prev_mmb)) { btns |= 4U; }
    x->prev_lucid = (x->keys[41] & 1U) != 0U;
    x->prev_mmb = (x->mouse_btns & 2U) != 0U;

    bool now_pause = (x->keys[33] != 0U);
    if (now_pause && !x->prev_pause) { btns |= BTN_PAUSE; }
    x->prev_pause = (x->keys[33] & 1U) != 0U;

    bool now_tab = (x->keys[23] != 0U);
    if (now_tab && !x->prev_tab) { btns |= 8U; }
    x->prev_tab = (x->keys[23] & 1U) != 0U;

    if (x->wheel_delta != 0) {
        wreq = (cur_weapon + x->wheel_delta) & 3;
        x->wheel_delta = 0;
    }
    if (x->keys[10] != 0U) { wreq = 0; }
    if (x->keys[11] != 0U) { wreq = 1; }
    if (x->keys[12] != 0U) { wreq = 2; }
    if (x->keys[13] != 0U) { wreq = 3; }
    x->mouse_btns &= 7U;
    for (int32_t k = 0; k < 256; k++) { x->keys[k] &= 1U; }

    InputCmd cmd = { fwd, strf, turn, btns, wreq };
    return cmd;
}

void x11_present_frame(X11Client *x, const uint8_t fb_idx[64000], const uint32_t pal_rgb[256]) {
    if (!x->connected || x->should_quit) { return; }
    int32_t sc = x->scale;
    int32_t ww = x->win_w;
    int32_t wh = x->win_h;

    if (x->use_shm && x->shm_ptr) {
        for (int32_t sy = 0; sy < 200; sy++) {
            for (int32_t dy = 0; dy < sc; dy++) {
                size_t row_off = (size_t)(((sy * sc) + dy) * ww) * 4U;
                for (int32_t sx = 0; sx < 320; sx++) {
                    uint32_t bgrx = pal_rgb[fb_idx[(sy * 320) + sx]];
                    for (int32_t dx = 0; dx < sc; dx++) {
                        put_u32_le(x->shm_ptr, row_off + ((size_t)((sx * sc) + dx) * 4U), bgrx);
                    }
                }
            }
        }
        uint8_t req[44];
        memset(req, 0, sizeof(req));
        req[0] = x->shm_opcode;
        req[1] = 3U;
        put_u16_le(req, 2, 10);
        put_u32_le(req, 4, x->wid);
        put_u32_le(req, 8, x->gcid);
        put_u16_le(req, 12, ww);
        put_u16_le(req, 14, wh);
        put_u16_le(req, 20, ww);
        put_u16_le(req, 22, wh);
        req[28] = x->root_depth;
        req[29] = 2U;
        put_u32_le(req, 32, x->shmseg);
        req[40] = 43U;
        put_u16_le(req, 42, 1);
        uint8_t rep[32];
        if (!sock_write_all(x->sock_fd, req, sizeof(req)) || !x11_wait_reply(x, rep)) {
            x->should_quit = true;
        }
        return;
    }

    int32_t max_rows = (x->max_req_words - 6) / ww;
    if (max_rows < 1)  { max_rows = 1; }
    if (max_rows > 32) { max_rows = 32; }
    size_t sbuf_cap = 24U + ((size_t)max_rows * (size_t)ww * 4U);
    uint8_t *sbuf = (uint8_t *)calloc(1, sbuf_cap);
    if (!sbuf) { return; }

    int32_t y0 = 0;
    while (y0 < wh) {
        int32_t sh = min_i32(max_rows, wh - y0);
        size_t pix_bytes = (size_t)sh * (size_t)ww * 4U;
        size_t req_len = 24U + pix_bytes;
        sbuf[0] = 72U;
        sbuf[1] = 2U;
        put_u16_le(sbuf, 2, (int32_t)(req_len / 4U));
        put_u32_le(sbuf, 4, x->wid);
        put_u32_le(sbuf, 8, x->gcid);
        put_u16_le(sbuf, 12, ww);
        put_u16_le(sbuf, 14, sh);
        put_u16_le(sbuf, 16, 0);
        put_u16_le(sbuf, 18, y0);
        sbuf[20] = 0U;
        sbuf[21] = x->root_depth;
        sbuf[22] = 0U;
        sbuf[23] = 0U;

        for (int32_t r = 0; r < sh; r++) {
            int32_t sy = (y0 + r) / sc;
            size_t roff = 24U + ((size_t)r * (size_t)ww * 4U);
            for (int32_t c = 0; c < ww; c++) {
                int32_t sx = c / sc;
                uint32_t bgrx = pal_rgb[fb_idx[(sy * 320) + sx]];
                put_u32_le(sbuf, roff + ((size_t)c * 4U), bgrx);
            }
        }
        if (!sock_write_all(x->sock_fd, sbuf, req_len)) {
            x->should_quit = true;
            break;
        }
        y0 += sh;
    }
    free(sbuf);

    if (!x->should_quit) {
        uint8_t sync_req[4] = { 43U, 0U, 1U, 0U };
        uint8_t sync_rep[32];
        if (!sock_write_all(x->sock_fd, sync_req, 4) || !x11_wait_reply(x, sync_rep)) {
            x->should_quit = true;
        }
    }
}

void x11_close_window(X11Client *x) {
    if (!x->connected) { return; }
    if (x->use_shm && x->shm_ptr) {
        uint8_t dt[8];
        memset(dt, 0, sizeof(dt));
        dt[0] = x->shm_opcode;
        dt[1] = 2U;
        put_u16_le(dt, 2, 2);
        put_u32_le(dt, 4, x->shmseg);
        (void)sock_write_all(x->sock_fd, dt, sizeof(dt));
        (void)shmdt(x->shm_ptr);
        x->shm_ptr = NULL;
        x->use_shm = false;
    }
    if (x->blank_cursor != 0U) {
        uint8_t fc[8];
        memset(fc, 0, sizeof(fc));
        fc[0] = 95U;
        put_u16_le(fc, 2, 2);
        put_u32_le(fc, 4, x->blank_cursor);
        (void)sock_write_all(x->sock_fd, fc, sizeof(fc));
        x->blank_cursor = 0U;
    }
    uint8_t dw[8];
    memset(dw, 0, sizeof(dw));
    dw[0] = 4U;
    put_u16_le(dw, 2, 2);
    put_u32_le(dw, 4, x->wid);
    (void)sock_write_all(x->sock_fd, dw, sizeof(dw));
    if (x->sock_fd >= 0) {
        close(x->sock_fd);
        x->sock_fd = -1;
    }
    x->connected = false;
}

AudioPipe audio_pipe_init(const char *fifo_path) {
    AudioPipe ap = { fifo_path, -1 };
    /* A disappearing audio reader should leave the game running. */
    if (fifo_path && fifo_path[0]) { (void)signal(SIGPIPE, SIG_IGN); }
    return ap;
}

void audio_pipe_close(AudioPipe *ap) {
    if (ap->pipe_fd >= 0) {
        close(ap->pipe_fd);
        ap->pipe_fd = -1;
    }
}

void audio_pipe_write_tic(AudioPipe *ap, const int16_t pcm_s16[1260]) {
    if (!ap->fifo_path || !ap->fifo_path[0]) { return; }
    if (ap->pipe_fd < 0) {
        int fd = open(ap->fifo_path, O_WRONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) { return; }
        struct stat sb;
        if ((fstat(fd, &sb) != 0) || !S_ISFIFO(sb.st_mode)) {
            fprintf(stderr, "warning: --audio-fifo path is not a FIFO; audio stream disabled\n");
            close(fd);
            ap->fifo_path = NULL;
            return;
        }
        ap->pipe_fd = fd;
    }
    uint8_t buf[2520];
    for (size_t i = 0; i < 1260U; i++) {
        put_u16_le(buf, i * 2U, (int32_t)pcm_s16[i]);
    }
    /* One atomic write per tic. Drop a tic on backpressure, reopen on disconnect. */
    if (write(ap->pipe_fd, buf, sizeof(buf)) < 0 && errno == EPIPE) {
        audio_pipe_close(ap);
    }
}

bool write_ppm_frame(const char *path, const uint8_t fb_idx[64000], const uint32_t pal_rgb[256]) {
    FILE *fp = fopen(path, "wb");
    if (!fp) { return false; }
    if (fprintf(fp, "P6\n320 200\n255\n") < 0) { fclose(fp); return false; }
    uint8_t *rgb_buf = (uint8_t *)malloc(192000U);
    if (!rgb_buf) { fclose(fp); return false; }
    for (size_t i = 0; i < 64000U; i++) {
        uint32_t rgb = pal_rgb[fb_idx[i]];
        rgb_buf[(i * 3U) + 0U] = (uint8_t)((rgb >> 16U) & 255U);
        rgb_buf[(i * 3U) + 1U] = (uint8_t)((rgb >>  8U) & 255U);
        rgb_buf[(i * 3U) + 2U] = (uint8_t)( rgb         & 255U);
    }
    bool ok = (fwrite(rgb_buf, 1U, 192000U, fp) == 192000U);
    free(rgb_buf);
    return (fclose(fp) == 0) && ok;
}

bool write_wav_file(const char *path, const int16_t *all_pcm, size_t sample_count) {
    FILE *fp = fopen(path, "wb");
    if (!fp) { return false; }
    uint32_t data_bytes = (uint32_t)(sample_count * 2U);
    uint8_t hdr[44];
    memset(hdr, 0, sizeof(hdr));
    memcpy(hdr + 0,  "RIFF", 4);
    put_u32_le(hdr, 4, 36U + data_bytes);
    memcpy(hdr + 8,  "WAVEfmt ", 8);
    put_u32_le(hdr, 16, 16U);
    put_u16_le(hdr, 20, 1);
    put_u16_le(hdr, 22, 2);
    put_u32_le(hdr, 24, 22050U);
    put_u32_le(hdr, 28, 88200U);
    put_u16_le(hdr, 32, 4);
    put_u16_le(hdr, 34, 16);
    memcpy(hdr + 36, "data", 4);
    put_u32_le(hdr, 40, data_bytes);

    if (fwrite(hdr, 1U, 44U, fp) != 44U) { fclose(fp); return false; }
    uint8_t *pbuf = (uint8_t *)malloc(data_bytes > 0U ? data_bytes : 1U);
    if (!pbuf) { fclose(fp); return false; }
    for (size_t i = 0; i < sample_count; i++) {
        put_u16_le(pbuf, i * 2U, (int32_t)all_pcm[i]);
    }
    bool ok = (data_bytes == 0U) || (fwrite(pbuf, 1U, data_bytes, fp) == data_bytes);
    free(pbuf);
    return (fclose(fp) == 0) && ok;
}
