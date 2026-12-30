/* main.c — CLI Entry, Live 35 Hz X11 Loop & Headless Deterministic Lockstep Benchmark Driver for noom-c
 * Part of noom v1.1 ("The Quiet Ward — Director's Cut") — Apache-2.0
 * Bit-for-bit identical CLI & simulation loop to npk/src/main.npk.
 */
#include "noom.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int32_t parse_pos_int(const char *s, int32_t fallback) {
    if (!s || s[0] == '\0') { return fallback; }
    int32_t acc = 0;
    for (size_t i = 0; s[i] != '\0'; i++) {
        if (s[i] < '0' || s[i] > '9') { return fallback; }
        acc = (acc * 10) + (int32_t)(s[i] - '0');
        if (acc > 1000000) { return 1000000; }
    }
    return acc;
}

static bool is_keyframe_tic(int32_t t) {
    return (t == 12) || (t == 198) || (t == 240) || (t == 280) || (t == 316) || (t == 416) || (t == 580) || (t == 700);
}

static void print_help(void) {
    puts("noom v1.1 (ISO C17 build) — The Quiet Ward: Director's Cut");
    puts("Usage: noom-c [options]");
    puts("  --headless              Run without opening an X11 window");
    puts("  --demo                  Replay the 720-tic Director's Cut deterministic tour");
    puts("  --skip-title            Enter active gameplay immediately without Title Screen");
    puts("  --grab-mouse            Enable raw X11 WarpPointer mouse-look capture on startup");
    puts("  --tics <N>              Override number of tics to run (default: 720 in demo/headless)");
    puts("  --level <1..4>          Start in Act 1..4 (default: 1; implies --skip-title unless --demo)");
    puts("  --scale <1..4>          X11 window integer scale factor (default: 2 -> 640x400)");
    puts("  --audio-fifo <path>     Stream live 22,050 Hz s16le stereo PCM to FIFO");
    puts("  --dump-ppm-dir <dir>    Write 8 keyframe .ppm screenshots (frame_0012.ppm .. frame_0700.ppm)");
    puts("  --dump-ppm-every <K>    With --dump-ppm-dir, also dump every K-th tic frame");
    puts("  --dump-ppm <file.ppm>   Write final rendered frame to a single .ppm file");
    puts("  --dump-wav <file.wav>   Write full 22,050 Hz stereo RIFF .wav soundtrack");
    puts("  --trace-hashes <f.tsv>  Write per-tic (tic, mode, act, state, frame, audio) FNV-1a64 TSV");
    puts("  --bench                 Print cumulative lockstep digest and FPS summary");
}

int main(int argc, char **argv) {
    bool headless = false;
    bool demo_mode = false;
    bool bench_mode = false;
    bool skip_title = false;
    bool grab_mouse = false;
    bool explicit_level = false;
    int32_t max_tics = -1;
    int32_t start_level = 1;
    int32_t scale = 2;
    int32_t ppm_every = 0;
    const char *audio_fifo = "";
    const char *ppm_dir = "";
    const char *ppm_single = "";
    const char *wav_out = "";
    const char *trace_out = "";

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if ((strcmp(a, "--help") == 0) || (strcmp(a, "-h") == 0)) {
            print_help();
            return 0;
        } else if (strcmp(a, "--version") == 0) {
            puts("noom 1.1.0 (iso-c17)");
            return 0;
        } else if (strcmp(a, "--headless") == 0) {
            headless = true;
        } else if (strcmp(a, "--demo") == 0) {
            demo_mode = true;
        } else if (strcmp(a, "--bench") == 0) {
            bench_mode = true;
        } else if (strcmp(a, "--skip-title") == 0) {
            skip_title = true;
        } else if (strcmp(a, "--grab-mouse") == 0) {
            grab_mouse = true;
        } else if ((strcmp(a, "--tics") == 0) && ((i + 1) < argc)) {
            max_tics = parse_pos_int(argv[++i], 720);
        } else if ((strcmp(a, "--level") == 0) && ((i + 1) < argc)) {
            start_level = clamp_i32(parse_pos_int(argv[++i], 1), 1, 4);
            explicit_level = true;
        } else if ((strcmp(a, "--scale") == 0) && ((i + 1) < argc)) {
            scale = clamp_i32(parse_pos_int(argv[++i], 2), 1, 4);
        } else if ((strcmp(a, "--audio-fifo") == 0) && ((i + 1) < argc)) {
            audio_fifo = argv[++i];
        } else if ((strcmp(a, "--dump-ppm-dir") == 0) && ((i + 1) < argc)) {
            ppm_dir = argv[++i];
        } else if ((strcmp(a, "--dump-ppm-every") == 0) && ((i + 1) < argc)) {
            ppm_every = parse_pos_int(argv[++i], 0);
        } else if ((strcmp(a, "--dump-ppm") == 0) && ((i + 1) < argc)) {
            ppm_single = argv[++i];
        } else if ((strcmp(a, "--dump-wav") == 0) && ((i + 1) < argc)) {
            wav_out = argv[++i];
        } else if ((strcmp(a, "--trace-hashes") == 0) && ((i + 1) < argc)) {
            trace_out = argv[++i];
        } else {
            fprintf(stderr, "error: unknown option '%s'\n", a);
            return 2;
        }
    }

    if (max_tics < 0) {
        if (demo_mode || headless) { max_tics = DEMO_TOTAL_TICS; }
        else                       { max_tics = 0; }
    }
    if ((max_tics == 0) && (headless || demo_mode)) {
        fprintf(stderr, "error: --tics must be positive in headless or demo mode\n");
        return 2;
    }
    if (demo_mode) {
        start_level = 1;
        skip_title = false;
    } else if (explicit_level) {
        skip_title = true;
    }

    TrigTable *trig   = (TrigTable *)calloc(1, sizeof(TrigTable));
    AssetBank *assets = (AssetBank *)calloc(1, sizeof(AssetBank));
    EngineState *st   = (EngineState *)calloc(1, sizeof(EngineState));
    RenderBuffers *rb = (RenderBuffers *)calloc(1, sizeof(RenderBuffers));
    AudioState *au    = (AudioState *)calloc(1, sizeof(AudioState));
    if (!trig || !assets || !st || !rb || !au) {
        fprintf(stderr, "error: out of memory initializing engine\n");
        free(trig); free(assets); free(st); free(rb); free(au);
        return 2;
    }

    init_trig_table(trig);
    init_asset_bank(assets);
    load_campaign_level(st, start_level, true);
    st->screen_mode = skip_title ? MODE_PLAYING : MODE_TITLE;
    st->intermission_next = 2;
    st->mode_tics = 0;
    init_render_buffers(rb);
    init_audio_state(au);

    X11Client x11 = x11_empty_client(scale);
    if (!headless) {
        x11 = x11_connect_window("noom v1.1 - The Quiet Ward [ISO C17]", scale, grab_mouse);
        if (!x11.connected) {
            fprintf(stderr, "error: failed to connect to X11 UNIX socket (use --headless without DISPLAY)\n");
            free(trig); free(assets); free(st); free(rb); free(au);
            return 1;
        }
    }

    AudioPipe apipe = audio_pipe_init(audio_fifo);
    int16_t tic_pcm[1260];

    size_t wav_cap = (wav_out[0] != '\0') ? ((size_t)(max_tics > 0 ? max_tics : 1024) * 1260U) : 0U;
    size_t wav_len = 0U;
    int16_t *wav_pcm = (wav_cap > 0U) ? (int16_t *)malloc(wav_cap * sizeof(int16_t)) : NULL;

    if (wav_cap && !wav_pcm) {
        fprintf(stderr, "error: cannot allocate WAV recording buffer\n");
        if (!headless) { x11_close_window(&x11); }
        free(trig); free(assets); free(st); free(rb); free(au);
        return 3;
    }
    FILE *trace_fp = NULL;
    if (trace_out[0] != '\0') {
        trace_fp = fopen(trace_out, "wb");
        if (!trace_fp) {
            fprintf(stderr, "error: failed to open %s\n", trace_out);
            audio_pipe_close(&apipe);
            if (!headless) { x11_close_window(&x11); }
            free(wav_pcm); free(trig); free(assets); free(st); free(rb); free(au);
            return 3;
        }
        fprintf(trace_fp, "tic\tmode\tact\tstate_fnv1a64\tframe_fnv1a64\taudio_fnv1a64\n");
    }

    uint64_t cum_hash = fnv1a64_init();
    int64_t t0_us = monotonic_usec();
    int32_t ran_tics = 0;
    int32_t loop_cap = (max_tics > 0) ? max_tics : 10000000;

    for (int32_t t = 0; t < loop_cap; t++) {
        int64_t tic_start_us = monotonic_usec();
        InputCmd cmd = { 0, 0, 0, 0U, -1 };

        if (!headless) {
            int32_t selection = st->screen_mode == MODE_TITLE ? st->level_num - 1 : st->player.weapon;
            InputCmd live_cmd = x11_poll_cmd(&x11, selection);
            if (x11.should_quit) { break; }
            cmd = live_cmd;
        }
        if (demo_mode) {
            cmd = demo_cmd_for_tic(t);
        }

        sim_step(st, trig, cmd);
        render_frame(rb, assets, st, trig);
        audio_mix_tic(au, st, tic_pcm);
        audio_pipe_write_tic(&apipe, tic_pcm);

        if (wav_out[0] != '\0') {
            if ((wav_len + 1260U) > wav_cap) {
                size_t new_cap = (wav_cap == 0U) ? 80640U : (wav_cap * 2U);
                int16_t *grown = (int16_t *)realloc(wav_pcm, new_cap * sizeof(int16_t));
                if (!grown) {
                    fprintf(stderr, "error: cannot extend WAV recording buffer\n");
                    if (trace_fp) { fclose(trace_fp); }
                    audio_pipe_close(&apipe);
                    if (!headless) { x11_close_window(&x11); }
                    free(wav_pcm); free(trig); free(assets); free(st); free(rb); free(au);
                    return 3;
                }
                wav_pcm = grown;
                wav_cap = new_cap;
            }
            memcpy(wav_pcm + wav_len, tic_pcm, sizeof(tic_pcm));
            wav_len += 1260U;
        }

        if ((trace_fp != NULL) || bench_mode) {
            uint64_t hs = hash_engine_state(st);
            uint64_t hf = hash_framebuffer(rb);
            uint64_t ha = hash_audio_tic(tic_pcm);
            cum_hash = fnv1a64_i32(cum_hash, (int32_t)(hs & 4294967295ULL));
            cum_hash = fnv1a64_i32(cum_hash, (int32_t)((hs >> 32U) & 4294967295ULL));
            cum_hash = fnv1a64_i32(cum_hash, (int32_t)(hf & 4294967295ULL));
            cum_hash = fnv1a64_i32(cum_hash, (int32_t)((hf >> 32U) & 4294967295ULL));
            cum_hash = fnv1a64_i32(cum_hash, (int32_t)(ha & 4294967295ULL));
            cum_hash = fnv1a64_i32(cum_hash, (int32_t)((ha >> 32U) & 4294967295ULL));

            if (trace_fp != NULL) {
                char hxs[17], hxf[17], hxa[17];
                u64_to_hex16(hs, hxs);
                u64_to_hex16(hf, hxf);
                u64_to_hex16(ha, hxa);
                fprintf(trace_fp, "%d\t%d\t%d\t%s\t%s\t%s\n", (int)t, (int)st->screen_mode, (int)st->level_num, hxs, hxf, hxa);
            }
        }

        bool want_ppm = is_keyframe_tic(t) || ((ppm_every > 0) && ((t % ppm_every) == 0));
        if ((ppm_dir[0] != '\0') && want_ppm) {
            char pfile[1024];
            int len = snprintf(pfile, sizeof(pfile), "%s/frame_%04d.ppm", ppm_dir, (int)t);
            if (len < 0 || (size_t)len >= sizeof(pfile) || !write_ppm_frame(pfile, rb->fb_idx, assets->pal_rgb)) {
                fprintf(stderr, "error: failed to write %s\n", pfile);
                if (trace_fp) { fclose(trace_fp); }
                audio_pipe_close(&apipe);
                if (!headless) { x11_close_window(&x11); }
                free(wav_pcm); free(trig); free(assets); free(st); free(rb); free(au);
                return 3;
            }
        }

        if (!headless) {
            x11_present_frame(&x11, rb->fb_idx, assets->pal_rgb);
            if (x11.should_quit) { break; }
            if (!bench_mode) {
                int64_t elapsed_tic = monotonic_usec() - tic_start_us;
                if (elapsed_tic < 28571LL) {
                    sleep_usec(28571LL - elapsed_tic);
                }
            }
        }

        ran_tics++;
    }

    int64_t elapsed_us = monotonic_usec() - t0_us;
    if (elapsed_us < 1LL) { elapsed_us = 1LL; }

    bool trace_ok = true;
    if (trace_fp) {
        trace_ok = !ferror(trace_fp);
        if (fclose(trace_fp) != 0) { trace_ok = false; }
    }
    audio_pipe_close(&apipe);
    if (!headless) { x11_close_window(&x11); }

    if (!trace_ok) {
        fprintf(stderr, "error: failed to write %s\n", trace_out);
        free(wav_pcm); free(trig); free(assets); free(st); free(rb); free(au);
        return 3;
    }
    if (ppm_single[0] != '\0') {
        if (!write_ppm_frame(ppm_single, rb->fb_idx, assets->pal_rgb)) {
            fprintf(stderr, "error: failed to write %s\n", ppm_single);
            free(wav_pcm); free(trig); free(assets); free(st); free(rb); free(au);
            return 3;
        }
    }
    if (wav_out[0] != '\0') {
        if (!write_wav_file(wav_out, wav_pcm, wav_len)) {
            fprintf(stderr, "error: failed to write %s\n", wav_out);
            free(wav_pcm); free(trig); free(assets); free(st); free(rb); free(au);
            return 3;
        }
    }

    if (bench_mode) {
        int64_t fps_x10 = ((int64_t)ran_tics * 10000000LL) / elapsed_us;
        char dhex[17];
        u64_to_hex16(cum_hash, dhex);
        printf("NOOM_BENCH engine=c17 tics=%d final_act=%d awakened=%d complete=%d secrets=%d journals=%d digest=%s elapsed_us=%lld fps=%lld.%lld\n",
               (int)ran_tics,
               (int)st->level_num,
               (int)st->awakened,
               (int)st->campaign_complete,
               (int)st->secrets_found,
               (int)st->journals_read,
               dhex,
               (long long)elapsed_us,
               (long long)(fps_x10 / 10LL),
               (long long)(fps_x10 % 10LL));
    }

    free(wav_pcm);
    free(trig);
    free(assets);
    free(st);
    free(rb);
    free(au);
    return 0;
}
