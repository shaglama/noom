/* audio_synth.c — Procedural 22,050 Hz s16le 3-Voice Music-Box, Harpsichord Arpeggio, Reed-Organ & SFX Synthesizer
 * Part of noom v1.1 ("The Quiet Ward — Director's Cut") — Apache-2.0
 * Zero floating point; 1-to-1 lockstep twin of npk/src/audio_synth.npk.
 */
#include "noom.h"
#include <string.h>

static const int32_t K_OSTINATO_GASLIGHT[16] = {
    654, 778, 980, 778, 1038, 980, 778, 654,
    617, 778, 925, 778,  980, 778, 617, 490
};

static const int32_t K_OSTINATO_MORNING[16] = {
    778, 980, 1165, 1556, 1308, 1165, 980, 778,
    873, 1038, 1308, 1556, 1165, 980, 873, 778
};

void init_audio_state(AudioState *au) {
    memset(au, 0, sizeof(*au));
    au->noise_lfsr = 2223334445U;
}

static void spawn_sfx_voice(AudioState *au, int32_t sfx_id) {
    int32_t dur = 3200;
    int32_t freq = 900;
    if (sfx_id == 1)  { dur = 2400;  freq = 2400; }
    if (sfx_id == 2)  { dur = 4400;  freq =  520; }
    if (sfx_id == 3)  { dur = 8800;  freq = 1760; }
    if (sfx_id == 4)  { dur = 5000;  freq =  420; }
    if (sfx_id == 5)  { dur = 1600;  freq =  680; }
    if (sfx_id == 6)  { dur = 9000;  freq =  190; }
    if (sfx_id == 7)  { dur = 11025; freq =  210; }
    if (sfx_id == 8)  { dur = 3600;  freq = 1320; }
    if (sfx_id == 9)  { dur = 2600;  freq =  340; }
    if (sfx_id == 10) { dur = 15435; freq =  778; }

    int32_t slot = 0;
    for (int32_t i = 0; i < MAX_SFX_VOICES; i++) {
        if (au->voices[i].sfx_id == 0) {
            slot = i;
            break;
        }
        if (au->voices[i].pos > au->voices[slot].pos) {
            slot = i;
        }
    }
    au->voices[slot].sfx_id   = sfx_id;
    au->voices[slot].pos      = 0;
    au->voices[slot].dur      = dur;
    au->voices[slot].phase    = 0;
    au->voices[slot].freq_q16 = freq;
}

void audio_mix_tic(AudioState *au, const EngineState *st, int16_t pcm_out[1260]) {
    if (st->screen_mode == MODE_PAUSED) {
        memset(pcm_out, 0, 1260U * sizeof(int16_t));
        return;
    }
    int32_t mask = st->pending_sfx;
    for (int32_t sid = 1; sid <= 10; sid++) {
        if ((mask & (1 << sid)) != 0) {
            spawn_sfx_voice(au, sid);
        }
    }

    bool delus = is_delusion_active(st);
    bool awake = (st->awakened != 0);

    for (int32_t s = 0; s < 630; s++) {
        uint32_t lfsr = au->noise_lfsr;
        uint32_t bit = ((lfsr >> 0U) ^ (lfsr >> 2U) ^ (lfsr >> 3U) ^ (lfsr >> 5U)) & 1U;
        lfsr = (lfsr >> 1U) | (bit << 15U);
        au->noise_lfsr = lfsr;
        int32_t noise_val = (int32_t)(lfsr & 511U) - 256;

        int32_t step_idx = au->music_step & 15;
        int32_t inc = K_OSTINATO_GASLIGHT[step_idx];
        if (awake) {
            inc = K_OSTINATO_MORNING[step_idx];
        } else if (delus) {
            inc = inc - 29 + ((au->music_sample_in_step / 256) & 15);
        }
        au->lead_phase = (au->lead_phase + inc) & 65535;
        au->drone_phase = (au->drone_phase + (inc / 4)) & 65535;

        int32_t sub = (au->music_sample_in_step * 3) / 5512;
        int32_t sub_pos = au->music_sample_in_step % 1838;
        int32_t arp_inc = inc * 2;
        if (sub == 1) {
            arp_inc = awake ? ((inc * 5) / 4) : ((inc * 6) / 5);
        } else if (sub == 2) {
            arp_inc = delus ? ((inc * 7) / 5) : ((inc * 3) / 2);
        }
        au->arp_phase = (au->arp_phase + arp_inc) & 65535;

        int32_t tri = au->lead_phase;
        if (tri > 32768) { tri = 65536 - tri; }
        tri = (tri - 16384) / 16;
        int32_t env = 5512 - au->music_sample_in_step;
        if (env < 0) { env = 0; }
        int32_t lead_smp = (tri * env) / 4096;

        int32_t arp_raw = (au->arp_phase < 16384) ? 420 : -160;
        int32_t arp_env = 1838 - sub_pos;
        if (arp_env < 0) { arp_env = 0; }
        int32_t arp_smp = (arp_raw * arp_env) / 2048;

        int32_t drone_smp = (au->drone_phase < 32768) ? 280 : -280;

        au->music_sample_in_step += 1;
        if (au->music_sample_in_step >= 5512) {
            au->music_sample_in_step = 0;
            au->music_step = (au->music_step + 1) & 15;
        }

        int32_t pend_smp = 0;
        if (au->pendulum_timer < 220) {
            pend_smp = (noise_val * (220 - au->pendulum_timer)) / 48;
        }
        au->pendulum_timer += 1;
        if (au->pendulum_timer >= 11025) {
            au->pendulum_timer = 0;
        }

        int32_t rain_smp = awake ? 0 : (noise_val / 5);

        int32_t sfx_l = 0;
        int32_t sfx_r = 0;
        for (int32_t vi = 0; vi < MAX_SFX_VOICES; vi++) {
            int32_t id = au->voices[vi].sfx_id;
            if (id != 0) {
                int32_t pos = au->voices[vi].pos;
                int32_t dur = au->voices[vi].dur;
                int32_t rem = dur - pos;
                int32_t ph = (au->voices[vi].phase + au->voices[vi].freq_q16) & 65535;
                au->voices[vi].phase = ph;
                int32_t sq = (ph < 32768) ? 1800 : -1800;

                int32_t vsmp = 0;
                if ((id == 7) || (id == 4) || (id == 6)) {
                    vsmp = (((noise_val * 10) + (sq / 2)) * rem) / dur;
                } else if ((id == 3) || (id == 8) || (id == 10)) {
                    int32_t t2 = (ph > 32768) ? (65536 - ph) : ph;
                    vsmp = (((t2 - 16384) / 6) * rem) / dur;
                } else {
                    vsmp = (((sq / 2) + (noise_val * 4)) * rem) / dur;
                }
                sfx_l += vsmp;
                sfx_r += vsmp;

                au->voices[vi].pos = pos + 1;
                if (au->voices[vi].pos >= dur) {
                    au->voices[vi].sfx_id = 0;
                }
            }
        }

        int32_t mix_l = clamp_i32((lead_smp + (arp_smp / 2) + drone_smp + pend_smp + rain_smp + sfx_l) * 3, -32000, 32000);
        int32_t mix_r = clamp_i32((((lead_smp * 3) / 4) + arp_smp + drone_smp + pend_smp + rain_smp + sfx_r) * 3, -32000, 32000);
        pcm_out[(s * 2) + 0] = (int16_t)mix_l;
        pcm_out[(s * 2) + 1] = (int16_t)mix_r;
    }
}

uint64_t hash_audio_tic(const int16_t pcm[1260]) {
    uint64_t h = fnv1a64_init();
    for (int32_t i = 0; i < 1260; i++) {
        h = fnv1a64_i16(h, pcm[i]);
    }
    return h;
}
