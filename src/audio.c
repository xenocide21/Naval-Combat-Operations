#include <libdragon.h>
#include <math.h>
#include "audio.h"
#include "gfx.h"
#include "battle.h"

/*
 * The sounds are made by tools/gen_audio.py and packed into the ROM as
 * VADPCM wav64 files (see the Makefile).
 *
 * Mixer channels: one each for the music, the sea and menu sounds, two for
 * the engine, two for incoming-shell whistles, and a pool for everything
 * else. When the pool is full, a new sound takes the channel of the quietest.
 *
 * Everything plays at its own pitch, at the output rate (22050 Hz): the
 * mixer's resampling would leave audible images. Variety comes from volume,
 * and the engine cross-fades between a slow and a fast recording.
 *
 * Sound travels: a distant gun is seen (muzzle flash) before it is heard.
 * With the game's 4x time compression sound covers about 137 units (1.4 km)
 * a game second; the delay is capped so far battles still sound connected.
 */

enum { CH_MUSIC, CH_SEA, CH_ENGINE_SLOW, CH_ENGINE_FAST, CH_UI, CH_WHISTLE0, CH_WHISTLE1, CH_POOL0, NUM_CH = 23 };

enum { W_GUN_HEAVY, W_GUN_MEDIUM, W_GUN_LIGHT, W_GUN_FAR, W_WHISTLE, W_SPLASH_BIG, W_SPLASH_SMALL,
       W_HIT_BIG, W_HIT_SMALL, W_DUST, W_SINK, W_ENGINE_SLOW, W_ENGINE_FAST, W_SEA, W_UI_MOVE, W_UI_SELECT, W_UI_BACK,
       W_UI_ALERT, W_THEME, NUM_WAVES };
static const char *const WAVE_FILE[NUM_WAVES] = {
    "gun_heavy", "gun_medium", "gun_light", "gun_far", "whistle", "splash_big", "splash_small",
    "hit_big", "hit_small", "dust", "sink", "engine_slow", "engine_fast", "sea", "ui_move", "ui_select", "ui_back",
    "ui_alert", "theme",
};
static wav64_t *wav[NUM_WAVES];
static bool ready;

#define SOUND_SPEED   137.0f      /* units per game second (343 m/s at 4x time) */
#define MAX_DELAY     3.0f        /* seconds */
#define VOL_SFX       0.6f
#define MASTER        0.62f       /* headroom for a close-range battle */
#define VOL_MUSIC     0.85f
#define VOL_SEA       0.34f

/* our own random numbers, so sound never moves the game's random sequence */
static uint32_t arng = 0x2545F491u;
static float arand(void) { arng = arng * 1664525u + 1013904223u; return (arng >> 8) * (1.0f / 16777216.0f); }

/* ---------------------------------------------------------------- the listener */

static int listener_ship(void)
{
    if (game_state == ST_TITLE || num_ships <= 0) return -1;
    return player_ship[0];
}

/* volume and stereo pan of a sound at (x, z); `ref` is the distance (units)
 * where it is at half volume. Split screen: everyone shares the speakers,
 * so the distance is to the nearest player and the sound stays centred. */
static float place(float x, float z, float ref, float *pan, float *dist)
{
    *pan = 0.5f;
    int li = listener_ship();
    if (li < 0) { *dist = 0.0f; return 1.0f; }
    float best = 1e9f;
    int n = num_players > 0 ? num_players : 1;
    for (int p = 0; p < n && p < MAX_PLAYERS; p++) {
        const ship_t *s = &ships[player_ship[p]];
        float dx = x - s->x, dz = z - s->z, d = sqrtf(dx * dx + dz * dz);
        if (d < best) best = d;
    }
    *dist = best;
    if (n == 1) {
        const ship_t *s = &ships[li];
        float dx = x - s->x, dz = z - s->z;
        if (dx * dx + dz * dz > 4.0f) {
            /* bearing relative to where the camera looks; positive is to port (left) */
            float rel = atan2f(dx, dz) - (s->h + s->aim_rel);
            *pan = 0.5f - 0.4f * sinf(rel);
        }
    }
    float k = best / ref;
    return 1.0f / (1.0f + k * k);
}

/* ---------------------------------------------------------------- playing */

typedef struct { float vol; float started; } chinfo_t;
static chinfo_t chs[NUM_CH];
static uint32_t frame_no;
static float audio_clock;   /* seconds, for the age of a sound */

static void set_vol(int ch, float vol, float pan)
{
    /* equal power pan: centre is 0.71 a side, hard left or right is 1 */
    mixer_ch_set_vol(ch, vol * sqrtf(1.0f - pan), vol * sqrtf(pan));
}

static int pool_channel(float vol)
{
    int quiet = -1;
    float qv = 1e9f;
    for (int ch = CH_POOL0; ch < NUM_CH; ch++) {
        if (!mixer_ch_playing(ch)) return ch;
        /* a sound fades as it plays: weigh its volume by its age */
        float age = audio_clock - chs[ch].started;
        float v = chs[ch].vol / (1.0f + age * 2.0f);
        if (v < qv) { qv = v; quiet = ch; }
    }
    return qv < vol ? quiet : -1;
}

static void play_at(int ch, int w, float vol, float pan)
{
    wav64_play(wav[w], ch);
    set_vol(ch, vol, pan);
    chs[ch].vol = vol; chs[ch].started = audio_clock;
}

/* how much is already playing loud: new sounds duck under a busy mix
 * instead of piling up past full scale */
static float busy(void)
{
    float sum = 0.0f;
    for (int ch = CH_POOL0; ch < NUM_CH; ch++) {
        if (!mixer_ch_playing(ch)) continue;
        float age = audio_clock - chs[ch].started;
        sum += chs[ch].vol / (1.0f + age * 2.0f);
    }
    return sum;
}

static void play(int w, float vol, float pan)
{
    if (!ready || vol < 0.015f) return;
    vol /= 1.0f + 0.8f * busy();
    int ch = pool_channel(vol);
    if (ch >= 0) play_at(ch, w, vol, pan);
}

/* sounds waiting for the sound to arrive */
typedef struct { int w; float t, vol, pan; } pending_t;
#define MAX_PENDING 32
static pending_t pend[MAX_PENDING];
static int npend;

static void play_later(int w, float vol, float pan, float dist)
{
    vol *= 0.88f + 0.12f * arand();      /* no two shots quite alike */
    float delay = fminf(dist / SOUND_SPEED, MAX_DELAY);
    if (delay < 0.05f) { play(w, vol, pan); return; }
    if (vol < 0.015f) return;
    if (npend == MAX_PENDING) {          /* full: drop the quietest */
        int q = 0;
        for (int i = 1; i < npend; i++) if (pend[i].vol < pend[q].vol) q = i;
        if (pend[q].vol >= vol) return;
        pend[q] = pend[--npend];
    }
    pend[npend++] = (pending_t){ w, delay, vol, pan };
}

/* ---------------------------------------------------------------- events */

void sfx_ui(int which)
{
    if (!ready) return;
    static const int W[] = { W_UI_MOVE, W_UI_SELECT, W_UI_BACK, W_UI_ALERT };
    play_at(CH_UI, W[which], 0.9f, 0.5f);
}

/* secondaries fire a whole broadside of mounts at once: one sound per ship
 * per frame for each kind of gun is plenty */
static uint32_t gun_frame[MAX_SHIPS][2];

void sfx_gun(int owner, float x, float z, float caliber_mm, bool main_battery)
{
    if (!ready || owner < 0 || owner >= MAX_SHIPS) return;
    if (gun_frame[owner][main_battery] == frame_no + 1) return;
    gun_frame[owner][main_battery] = frame_no + 1;
    float pan, dist;
    float ref = caliber_mm >= 250.0f ? 220.0f : caliber_mm >= 140.0f ? 140.0f : 80.0f;
    float vol = place(x, z, ref, &pan, &dist);
    int w = caliber_mm >= 250.0f ? W_GUN_HEAVY : caliber_mm >= 140.0f ? W_GUN_MEDIUM : W_GUN_LIGHT;
    /* far off, big guns become a rolling boom */
    if (dist > 250.0f && caliber_mm >= 140.0f) w = W_GUN_FAR;
    if (w == W_GUN_FAR && caliber_mm < 250.0f) vol *= 0.6f;     /* a cruiser's guns, far off */
    else if (caliber_mm < 110.0f) vol *= 0.8f;
    play_later(w, vol * VOL_SFX, pan, dist);
}

void sfx_impact(int kind, float x, float z, bool big)
{
    if (!ready) return;
    float pan, dist;
    float vol = place(x, z, big ? 70.0f : 35.0f, &pan, &dist);
    int w = kind >= IMPACT_TORPEDO ? W_HIT_BIG : kind == IMPACT_HIT ? (big ? W_HIT_BIG : W_HIT_SMALL)
          : kind == IMPACT_DUST ? W_DUST : (big ? W_SPLASH_BIG : W_SPLASH_SMALL);
    play_later(w, vol * VOL_SFX, pan, dist);
}

/* Incoming fire: an enemy heavy shell that will land near a player whistles
 * in for its last second and a half. */
static void watch_shells(void)
{
    int li = listener_ship();
    if (li < 0) return;
    int team = ships[li].team;
    for (int i = 0; i < MAX_SHELLS; i++) {
        shell_t *sh = &shells[i];
        if (!sh->active || sh->heard || !sh->big || sh->vy > 0.0f) continue;
        if (sh->owner >= 0 && sh->owner < num_ships && ships[sh->owner].team == team) continue;
        /* time until it reaches the sea: y + vy t - g/2 t^2 = 0 */
        float a = 0.5f * 40.0f, b = -sh->vy, c = -sh->y;      /* GRAVITY = 40 */
        float t = (-b + sqrtf(fmaxf(b * b - 4.0f * a * c, 0.0f))) / (2.0f * a);
        if (t > 1.6f) continue;
        sh->heard = true;
        float pan, dist;
        float vol = place(sh->x + sh->vx * t, sh->z + sh->vz * t, 45.0f, &pan, &dist);
        if (dist > 90.0f) continue;          /* lands more than 900 m away: not for us */
        int ch = !mixer_ch_playing(CH_WHISTLE0) ? CH_WHISTLE0 : !mixer_ch_playing(CH_WHISTLE1) ? CH_WHISTLE1 : -1;
        if (ch < 0) continue;
        /* checked every frame, so this starts about 1.6 s out: the 1.7 s
         * whistle ends as the shell lands */
        play_at(ch, W_WHISTLE, vol * 0.8f, pan);
    }
}

/* a ship going down: watch every ship, so online guests hear it too */
static bool was_sinking[MAX_SHIPS];

static void watch_sinkings(void)
{
    for (int i = 0; i < MAX_SHIPS; i++) {
        bool s = i < num_ships && game_state != ST_TITLE && ships[i].sinking;
        if (s && !was_sinking[i]) {
            float pan, dist;
            float vol = place(ships[i].x, ships[i].z, 250.0f, &pan, &dist);
            play_later(W_SINK, fmaxf(vol, 0.25f) * VOL_SFX, pan, dist);
        }
        was_sinking[i] = s;
    }
}

/* ---------------------------------------------------------------- loops */

static bool music_on, battle_on;

static void update_loops(float dt)
{
    bool title = game_state == ST_TITLE;
    if (title != music_on) {
        music_on = title;
        if (title) { wav64_play(wav[W_THEME], CH_MUSIC); set_vol(CH_MUSIC, VOL_MUSIC, 0.5f); }
        else mixer_ch_stop(CH_MUSIC);
    }
    if (!title != battle_on) {
        battle_on = !title;
        if (battle_on) {
            wav64_play(wav[W_SEA], CH_SEA); set_vol(CH_SEA, VOL_SEA, 0.5f);
            wav64_play(wav[W_ENGINE_SLOW], CH_ENGINE_SLOW); set_vol(CH_ENGINE_SLOW, 0.0f, 0.5f);
            wav64_play(wav[W_ENGINE_FAST], CH_ENGINE_FAST); set_vol(CH_ENGINE_FAST, 0.0f, 0.5f);
            npend = 0;
        } else {
            mixer_ch_stop(CH_SEA); mixer_ch_stop(CH_ENGINE_SLOW); mixer_ch_stop(CH_ENGINE_FAST);
            mixer_ch_stop(CH_WHISTLE0); mixer_ch_stop(CH_WHISTLE1);
            for (int ch = CH_POOL0; ch < NUM_CH; ch++) mixer_ch_stop(ch);
            npend = 0;
        }
    }
    if (battle_on) {
        /* engine: louder, and over to the fast recording, as the ship works up speed */
        int li = listener_ship();
        static float level;
        float want = 0.0f;
        if (li >= 0 && !ships[li].sinking) want = fminf(fabsf(ships[li].speed_kn) / ships[li].c->max_knots, 1.0f);
        level += (want - level) * fminf(dt * 1.5f, 1.0f);
        float on = li >= 0 && !ships[li].sinking ? 1.0f : 0.0f;
        float loud = (0.16f + 0.45f * level) * on;
        set_vol(CH_ENGINE_SLOW, loud * sqrtf(1.0f - level), 0.5f);
        set_vol(CH_ENGINE_FAST, loud * sqrtf(level), 0.5f);
    }
}

/* ---------------------------------------------------------------- frame */

void audio_start(void)
{
    if (!g_fs_ok) { debugf("NCO: no filesystem, no sound\n"); return; }
    audio_init(22050, 4);   /* the sounds are made at 22050 Hz: no resampling, no images */
    mixer_init(NUM_CH);
    mixer_set_vol(MASTER);
    for (int i = 0; i < NUM_WAVES; i++) {
        char fn[48];
        snprintf(fn, sizeof(fn), "rom:/audio/%s.wav64", WAVE_FILE[i]);
        /* effects and loops sit in memory; streaming each playing sound from
         * the cartridge costs the CPU a wait on every read. Only the menu
         * theme, alone and long, streams. */
        wav64_loadparms_t parms = { .streaming_mode = i == W_THEME ? WAV64_STREAMING_FULL : WAV64_STREAMING_NONE };
        wav[i] = wav64_load(fn, &parms);
    }
    wav64_set_loop(wav[W_ENGINE_SLOW], true);
    wav64_set_loop(wav[W_ENGINE_FAST], true);
    wav64_set_loop(wav[W_SEA], true);
    wav64_set_loop(wav[W_THEME], true);
    ready = true;
    debugf("NCO: audio ok\n");
}

void audio_frame(float dt)
{
    if (!ready) return;
    frame_no++;
    audio_clock += dt;
    update_loops(dt);
    if (battle_on && !paused) {
        for (int i = 0; i < npend; ) {
            pending_t *p = &pend[i];
            p->t -= dt;
            if (p->t <= 0.0f) { play(p->w, p->vol, p->pan); pend[i] = pend[--npend]; }
            else i++;
        }
        watch_shells();
    }
    watch_sinkings();
    mixer_try_play();
}
