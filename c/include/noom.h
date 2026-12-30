/* noom.h — Canonical ISO C17 Header for noom v1.1 ("The Quiet Ward — Director's Cut")
 * Apache-2.0 License. Clean-room 1-to-1 twin of npk/src/ modules.
 * Zero floating-point tokens, zero VLAs, zero external display/audio C libraries.
 */
#ifndef NOOM_H
#define NOOM_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define FX_ONE           65536
#define FX_HALF          32768
#define ANG_COUNT        4096
#define ANG_MASK         4095
#define ANG_90           1024
#define ANG_180          2048
#define ANG_270          3072

#define SCR_W            320
#define SCR_H            200
#define VIEW_H           160
#define HUD_Y            160
#define HUD_H            40

#define AUDIO_HZ         22050
#define TIC_HZ           35
#define SAMPLES_PER_TIC  630

#define DEMO_TOTAL_TICS  720

#define MODE_TITLE        0
#define MODE_PLAYING      1
#define MODE_INTERMISSION 2
#define MODE_EPILOGUE     3
#define MODE_PAUSED       4
#define BTN_PAUSE         64U

#define TEX_SKY_PARALLAX  99

#define MAX_SECTORS      64
#define MAX_WALLS        512
#define MAX_ENTITIES     512
#define MAX_PORTAL_QUEUE 96
#define MAX_MID_GRATES   640
#define MAX_SFX_VOICES   6

typedef struct {
    int32_t sin_tab[4096];
} TrigTable;

typedef struct {
    int32_t  fwd;
    int32_t  strafe;
    int32_t  turn;
    uint32_t buttons;
    int32_t  weapon_req;
} InputCmd;

typedef struct {
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;
    int32_t portal_sec;
    int32_t tex_main;
    int32_t tex_upper;
    int32_t tex_mid;
    int32_t u_scale;
    int32_t blocks_move;
} Wall;

typedef struct {
    int32_t first_wall;
    int32_t wall_count;
    int32_t floor_h;
    int32_t ceil_h;
    int32_t base_floor_h;
    int32_t base_ceil_h;
    int32_t target_h;
    int32_t floor_tex;
    int32_t ceil_tex;
    int32_t light;
    int32_t special;
    int32_t tag;
    int32_t active;
    int32_t timer;
} Sector;

typedef struct {
    int32_t kind;
    int32_t state;
    int32_t x;
    int32_t y;
    int32_t z;
    int32_t vx;
    int32_t vy;
    int32_t sector;
    int32_t angle;
    int32_t hp;
    int32_t timer;
    int32_t radius;
} Entity;

typedef struct {
    int32_t x;
    int32_t y;
    int32_t z;
    int32_t eye_z;
    int32_t vx;
    int32_t vy;
    int32_t angle;
    int32_t sector;
    int32_t hp;
    int32_t lucidity;
    int32_t oil;
    int32_t has_key;
    int32_t weapon;
    int32_t wpn_cooldown;
    int32_t wpn_frame;
    int32_t bob_phase;
    int32_t hurt_tics;
    int32_t muzzle_light;
    int32_t turn_glance;
} Player;

typedef struct {
    int32_t sfx_id;
    int32_t pos;
    int32_t dur;
    int32_t phase;
    int32_t freq_q16;
} SfxVoice;

typedef struct {
    int32_t  music_step;
    int32_t  music_sample_in_step;
    int32_t  lead_phase;
    int32_t  arp_phase;
    int32_t  drone_phase;
    int32_t  pendulum_timer;
    uint32_t noise_lfsr;
    SfxVoice voices[MAX_SFX_VOICES];
} AudioState;

typedef struct {
    uint32_t pal_rgb[256];
    uint8_t  cmaps[4 * 32 * 256];
    uint8_t  textures[16 * 64 * 64];
    uint8_t  sprites[16 * 32 * 32];
    uint8_t  font8x8[96 * 8];
} AssetBank;

typedef struct {
    int32_t  screen_mode;
    int32_t  intermission_next;
    int32_t  mode_tics;
    int32_t  level_num;
    int32_t  tic;
    int32_t  level_tic;
    uint32_t rng;
    int32_t  lucid_flash_tics;
    int32_t  delusion_spike_tics;
    int32_t  awakened;
    int32_t  automap_on;
    int32_t  campaign_complete;
    int32_t  banner_id;
    int32_t  banner_tics;
    int32_t  pending_sfx;
    int32_t  foes_dissolved;
    int32_t  secrets_found;
    int32_t  secrets_total;
    int32_t  journals_read;
    Player   player;
    int32_t  sector_count;
    Sector   sectors[MAX_SECTORS];
    int32_t  wall_count;
    Wall     walls[MAX_WALLS];
    int32_t  entity_count;
    Entity   entities[MAX_ENTITIES];
} EngineState;

typedef struct {
    int32_t sec_id;
    int32_t x0;
    int32_t x1;
    int32_t depth;
} PortalSlice;

typedef struct {
    int32_t x;
    int32_t y_top;
    int32_t y_bot;
    int32_t ceil_y;
    int32_t floor_y;
    int32_t z;
    int32_t tex_id;
    int32_t tex_u;
    int32_t shade;
} MidGrateCol;

typedef struct {
    int32_t z;
    int32_t top;
    int32_t bottom;
    int32_t prev;
} PortalClip;

typedef struct {
    int32_t dist;
    int32_t cmap;
} PlaneRow;

typedef struct {
    uint8_t     fb_idx[64000];
    int32_t     ytop[320];
    int32_t     ybot[320];
    int32_t     zbuf[320];
    int32_t     clip_head[320];
    PortalClip  clips[SCR_W * 19];
    PlaneRow    floor_rows[81];
    PlaneRow    ceil_rows[81];
    int32_t     pqueue_count;
    PortalSlice pqueue[MAX_PORTAL_QUEUE];
    int32_t     mids_count;
    MidGrateCol mids[MAX_MID_GRATES];
} RenderBuffers;

typedef struct {
    bool     connected;
    bool     should_quit;
    bool     use_shm;
    bool     mouse_grabbed;
    int      sock_fd;
    int32_t  scale;
    int32_t  win_w;
    int32_t  win_h;
    uint32_t wid;
    uint32_t gcid;
    uint32_t shmseg;
    uint32_t blank_cursor;
    int      shmid;
    uint8_t *shm_ptr;
    uint8_t  root_depth;
    uint8_t  shm_opcode;
    int32_t  max_req_words;
    uint32_t atom_wm_delete;
    uint8_t  keys[256];
    uint8_t  mouse_btns;
    int32_t  mouse_dx_accum;
    int32_t  wheel_delta;
    bool     has_last_mouse;
    int32_t  last_mouse_x;
    bool     ignore_warp_event;
    bool     prev_pause;
    bool     prev_tab;
    bool     prev_lucid;
    bool     prev_use;
    bool     prev_start;
    bool     prev_mgrab;
    bool     prev_rmb;
    bool     prev_mmb;
} X11Client;

typedef struct {
    const char *fifo_path;
    int pipe_fd;
} AudioPipe;

/* fixed_math.c */
int64_t  asr64(int64_t v, int32_t sh);
int32_t  clamp_i64_to_i32(int64_t v);
int32_t  clamp_i32(int32_t v, int32_t lo, int32_t hi);
int32_t  min_i32(int32_t a, int32_t b);
int32_t  max_i32(int32_t a, int32_t b);
int32_t  abs_i32(int32_t v);
int32_t  fx_mul(int32_t a, int32_t b);
int32_t  fx_div(int32_t num, int32_t den);
int32_t  isqrt_i64(int64_t n);
int32_t  fx_hypot(int32_t dx, int32_t dy);
void     init_trig_table(TrigTable *t);
int32_t  trig_sin(const TrigTable *t, int32_t ang);
int32_t  trig_cos(const TrigTable *t, int32_t ang);
int32_t  bam12_atan2(int32_t dy, int32_t dx);
uint32_t prng_next(uint32_t *state);
uint64_t fnv1a64_init(void);
uint64_t fnv1a64_u8(uint64_t h, uint8_t b);
uint64_t fnv1a64_i16(uint64_t h, int16_t v);
uint64_t fnv1a64_i32(uint64_t h, int32_t v);
void     u64_to_hex16(uint64_t v, char out[17]);

/* assets_proc.c */
uint32_t pack_rgb(int32_t r, int32_t g, int32_t b);
void     init_asset_bank(AssetBank *ab);
int32_t  resolve_texture_id(int32_t tex_id, bool delusion_active);
int32_t  resolve_entity_sprite(int32_t ent_kind, bool lucid_reality, int32_t anim_tic);

/* world_maps.c */
bool     point_in_sector(const Sector *sectors, int32_t sector_count, const Wall *walls, int32_t sec_id, int32_t px, int32_t py);
int32_t  find_sector_containing(const Sector *sectors, int32_t sector_count, const Wall *walls, int32_t hint_sec, int32_t px, int32_t py);
void     load_campaign_level(EngineState *st, int32_t level_num, bool fresh_run);

/* sim_game.c */
bool     is_lucid_reality(const EngineState *st);
bool     is_delusion_active(const EngineState *st);
int32_t  active_colormap_id(const EngineState *st);
void     sim_step(EngineState *st, const TrigTable *trig, InputCmd cmd);
uint64_t hash_engine_state(const EngineState *st);

/* render_25d.c */
void     init_render_buffers(RenderBuffers *rb);
void     render_frame(RenderBuffers *rb, const AssetBank *ab, const EngineState *st, const TrigTable *trig);
uint64_t hash_framebuffer(const RenderBuffers *rb);

/* audio_synth.c */
void     init_audio_state(AudioState *au);
void     audio_mix_tic(AudioState *au, const EngineState *st, int16_t pcm_out[1260]);
uint64_t hash_audio_tic(const int16_t pcm[1260]);

/* demo_lump.c */
InputCmd   demo_cmd_for_tic(int32_t t);

/* x11_linux.c */
int64_t   monotonic_usec(void);
void      sleep_usec(int64_t usec);
X11Client x11_empty_client(int32_t scale);
X11Client x11_connect_window(const char *title, int32_t scale, bool grab_mouse);
InputCmd    x11_poll_cmd(X11Client *x, int32_t cur_weapon);
void      x11_present_frame(X11Client *x, const uint8_t fb_idx[64000], const uint32_t pal_rgb[256]);
void      x11_close_window(X11Client *x);
AudioPipe audio_pipe_init(const char *fifo_path);
void      audio_pipe_write_tic(AudioPipe *ap, const int16_t pcm_s16[1260]);
void      audio_pipe_close(AudioPipe *ap);
bool      write_ppm_frame(const char *path, const uint8_t fb_idx[64000], const uint32_t pal_rgb[256]);
bool      write_wav_file(const char *path, const int16_t *all_pcm, size_t sample_count);

#endif /* NOOM_H */
