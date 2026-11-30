/*
 * Challenge Tower hazards seen only on screen (forum report 2026-11-30, "many tower challenges are still not
 * accessible"): things that fall onto the fighters, and fire spots on the floor.
 *
 * Falling (51 Rain Of Ice, 100 Meteor Kombat, 212 Total Chaos, 242 The Shokan Inquisition, 262 Brother On Brother,
 * 297 Lock On!), found 2026-11-30 on the test saves (NOTES.md "Falling hazards and floor fire"):
 *   the ice, fireballs, rocks and missiles are drawn by pooled effect actors of class 0x82152140 (also Test Your
 *   Sight's spotlight and the hit sparks). They appear 300-630 above the floor and fall about 300 a second (ice
 *   straight down, meteors on a steady slant, missiles homing on you), so there are 1-2 s to move. They are not in the
 *   level's actor list: a thread scans the guest heap for the class every 2 s (about 15 ms) and each poll reads their
 *   places (Location +0xDC depth, +0xE0 along the fight like the fighters', +0xE4 height). Counted: falling 3 polls
 *   in a row, first seen above 250 (hit sparks fall from about 150), landing within 25 of depth 0 (212 also drops
 *   things far behind the fighters; the flames stand at 35). The landing place is straight on along its slant.
 *   Measured: ice that landed 1 away hit, 39-68 away did not; meteors burnt at 34-64; missiles hit at 12 and 17.
 *
 * Floor fire (176 Floor of Flame, 154 Home Team Advantage's exploding floor, 212): each round the script puts three
 *   spots on the floor, each a group of the same effect actors at depth about 35 and height 0; about 0.7 s later they
 *   rise (the flames) for about 2.5 s.
 *
 * Sound (one meaning per channel, like the other cues):
 *   a falling whistle      = something is falling; its pitch drops with its height (time left before it lands)
 *   its pan                = where it will land, from me (full side 200 away)
 *   a fast wobble on it    = it will land on me (within the challenge's radius): move
 *   a low roar (noise)     = the nearest fire spot within 300, from its side; louder nearer and while it burns;
 *                            higher with a wobble when I stand in it
 */
#include "access.h"
#include <math.h>
#include <string.h>
#include <wchar.h>
#include <stdio.h>

#define VT_FX      0x82152140u
#define A_LOC      0xDCu
#define SLOT_HAZ   7
#define MAXO       64
#define R_HIT      50.0f       /* ice landing 1 away hit; 39-68 away did not (bot, 51) */

static volatile int s_on;              /* a falling-hazard challenge runs (script lookup) */
static volatile int s_fire;            /* floor fire (176 Floor of Flame, 212 Total Chaos) */
static volatile int s_fall;            /* falling things (the k_haz list) */
#define SLOT_FIRE  2
#define R_FIRE     70.0f
static volatile LONG s_scan_busy;
static uint32_t s_pool[MAXO];
static volatile int s_npool;
static CRITICAL_SECTION s_cs;
static int s_cs_ok;
static DWORD s_scan_t;
static int s_snd;
static void snd_off(void);
static float s_land_y, s_land_mx, s_land_hp; static DWORD s_land_t; static int s_land_on;
static float s_cur_y = 1e9f, s_cur_z;

typedef struct { uint32_t a; float x, y, z, ztop, ytop, xtop; int falls; } Track;
static Track s_tr[MAXO];

static float rdf(uint32_t a) { uint32_t u = g32(a); float f; memcpy(&f, &u, 4); return f; }

/* game thread (fatality.c's script lookup hook via towerlight.c) */
/* which challenges, and how near counts as "on me": the ice hit 1 away, not 39-68; a meteor burnt at 34-64 */
static const struct { const char *script; float radius; } k_haz[] = { { "rain_of_ice", R_HIT }, { "meteor_kombat", 80.0f }, { "total_chaos", 80.0f },
    { "shokan_inquisition", 70.0f },       /* 242 rocks (drop_rocks), from about 300 up */
    { "brother_on_brother", R_HIT },       /* 262 ice (it runs the rain_of_ice procs too) */
    { "death_from_above", 60.0f },         /* 297 Lock On: Sektor's missiles from about 630 up, homing on you; hit at 12 and 17 */
    { NULL, 0 } };
static float s_radius = R_HIT;
void hazard_lookup(const char *name) {
    int on = 0;
    for (int i = 0; k_haz[i].script; i++)
        if (!_strnicmp(name, k_haz[i].script, strlen(k_haz[i].script))) { on = 1; s_radius = k_haz[i].radius; }
    /* RE: MK9Access\hazard_any.txt turns the detector on in every tower challenge (mission_init), to try others */
    if (!on && !strcmp(name, "mission_init")) {
        wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%lshazard_any.txt", g_mod_dir);
        on = GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES;
    }
    if (on) { if (!s_fall) log_line("hazard: falling hazards on (%s)", name); s_fall = 1; s_on = 1; }
    /* the flames of 176 also rise and sink: no falling cue there, only the fire (212 has both) */
    if (!_strnicmp(name, "floor_of_flame", 14) || !_strnicmp(name, "total_chaos", 11)) {
        if (!s_fire) log_line("hazard: floor fire on (%s)", name);
        s_fire = 1; s_on = 1;
    }
}
void hazard_reset(void) { if (s_on) log_line("hazard: off"); s_on = 0; s_fire = 0; s_fall = 0; s_cur_y = 1e9f; s_land_on = 0; }

static DWORD WINAPI scan_thread(LPVOID unused) {
    (void)unused;
    uint32_t buf[MAXO];
    DWORD t = GetTickCount();
    int n = mg_scan_class(VT_FX, buf, MAXO);
    EnterCriticalSection(&s_cs);
    memcpy(s_pool, buf, sizeof(uint32_t) * (size_t)n);
    s_npool = n;
    LeaveCriticalSection(&s_cs);
    static int logged;
    if (logged < 3) { logged++; log_line("hazard: %d effect actors (scan %lu ms)", n, GetTickCount() - t); }
    InterlockedExchange(&s_scan_busy, 0);
    return 0;
}

static int s_fsnd;
static void fire_off(void) { if (s_fsnd) { hum_set(SLOT_FIRE, 200, 0, 0, W_WIND); hum_trem(SLOT_FIRE, 0); s_fsnd = 0; } }
static void snd_off(void) { if (s_snd) { hum_set(SLOT_HAZ, 800, 0, 0, W_SINE); hum_trem(SLOT_HAZ, 0); s_snd = 0; } fire_off(); }

/* Floor of Flame (found 2026-11-30 on 176): each round of fire the script puts three spots on the floor, each a group
 * of effect actors (same class) at depth about 35, height 0, at one place along the fight; about 0.7 s later they rise
 * (the flames, up to ~45 high) for about 2.5 s. Sound: a low roar (band-passed noise) from the nearest spot within 300,
 * louder as I get nearer and while it burns; higher with a wobble when I stand in it. */
static void fire_poll(const uint32_t *pool, int n, float mx, float vol) {
    float best = 1e9f, by = 0, bz = 0;
    for (int i = 0; i < n; i++) {
        Track *t = &s_tr[i];
        if (t->a != pool[i] || t->falls || t->z < -2 || t->z > 120 || fabsf(t->x) < 15 || fabsf(t->x) > 60) continue;
        int mates = 0; float zmax = t->z;
        for (int j = 0; j < n; j++) {
            Track *u = &s_tr[j];
            if (j == i || u->a != pool[j] || u->falls || u->z < -2 || u->z > 120 || fabsf(u->x - t->x) > 10 || fabsf(u->y - t->y) > 20) continue;
            mates++; if (u->z > zmax) zmax = u->z;
        }
        if (!mates) continue;
        float d = fabsf(t->y - mx);
        if (d < best) { best = d; by = t->y; bz = zmax; }
    }
    if (best > 300) { fire_off(); return; }
    static float s_logged = 1e9f;
    int onme = best < R_FIRE, burning = bz > 5;
    if (fabsf(by - s_logged) > 30) { s_logged = by; log_line("hazard: fire spot at %.0f (me %.0f)%s", by, mx, burning ? ", burning" : ""); }
    float pan = 0.8f * fmaxf(-1.0f, fminf(1.0f, (by - mx) / 200.0f));
    float closeness = 1.0f - best / 300.0f;
    hum_set(SLOT_FIRE, onme ? 420.0f : 190.0f, (0.03f + 0.06f * closeness) * (burning ? 1.5f : 1.0f) * vol, onme ? pan * 0.3f : pan, W_WIND);
    hum_trem(SLOT_FIRE, onme ? 0.8f : 0);
    s_fsnd = 1;
}

/* a landing being checked: did my health drop in the next 400 ms? (RE log for the hit radius) */

/* fight.c, every live poll: mx = my place along the fight, hp = my health */
void hazard_poll(float mx, float hp, float vol) {
    if (!s_on) { snd_off(); return; }
    if (!s_cs_ok) { InitializeCriticalSection(&s_cs); s_cs_ok = 1; }
    DWORD now = GetTickCount();
    if (now - s_scan_t > 2000 && !InterlockedExchange(&s_scan_busy, 1)) {
        s_scan_t = now;
        HANDLE h = CreateThread(NULL, 0, scan_thread, NULL, 0, NULL);
        if (h) CloseHandle(h); else InterlockedExchange(&s_scan_busy, 0);
    }
    if (s_land_on && now - s_land_t > 400) {
        s_land_on = 0;
        log_line("hazard: landed at %.0f, me %.0f (%.0f away), health %.3f -> %.3f%s", s_land_y, s_land_mx,
                 fabsf(s_land_y - s_land_mx), s_land_hp, hp, hp < s_land_hp - 0.005f ? " HIT" : "");
    }
    uint32_t pool[MAXO]; int n;
    EnterCriticalSection(&s_cs);
    n = s_npool; memcpy(pool, s_pool, sizeof(uint32_t) * (size_t)n);
    LeaveCriticalSection(&s_cs);
    for (int i = 0; i < n; i++) {
        uint32_t a = pool[i];
        Track *t = &s_tr[i];
        if (t->a != a) { memset(t, 0, sizeof *t); t->a = a; t->z = -1e9f; }
        if (g32(a) != VT_FX) { t->falls = 0; continue; }
        float x = rdf(a + A_LOC), y = rdf(a + A_LOC + 4), z = rdf(a + A_LOC + 8);
        int ok = isfinite(y) && isfinite(z) && z > 2 && z < 900 && fabsf(y) < 4000;
        /* meteors (100) come down at a slant: up to 15 sideways a poll */
        if (ok && t->z - z > 1.0f && fabsf(y - t->y) < 15) { if (!t->falls) { t->ztop = t->z; t->ytop = t->y; t->xtop = t->x; } t->falls++; }
        else if (!ok || z > t->z + 0.5f || fabsf(y - t->y) >= 15) t->falls = 0;
        t->x = x; t->y = y; t->z = z;
    }
    if (s_fire) fire_poll(pool, n, mx, vol);
    if (!s_fall) return;
    /* a hazard = two or more actors falling together at one place (the ice is drawn by three); the nearest to me */
    float best_y = 0, best_z = 0, bd = 1e9f;
    for (int i = 0; i < n; i++) {
        /* the ice starts 400-500 up; hit sparks in any fight fall in pairs from about 150 */
        /* fallen 40 so the slant is known, and landing on the fighting plane: some fall far behind the fighters
         * (212: from depth 160 down to 125), debris flies off sideways */
        if (s_tr[i].falls < 3 || s_tr[i].ztop < 250 || s_tr[i].ztop - s_tr[i].z < 40) continue;
        {
            Track *u = &s_tr[i];
            float xl = u->x + (u->x - u->xtop) / (u->ztop - u->z) * u->z;
            if (fabsf(xl) > 25) continue;          /* drops land at depth 0-20; the flames stand at 35 */
        }
        /* where it lands: straight on along its slant so far */
        Track *t = &s_tr[i];
        float slope = t->ztop - t->z > 20 ? (t->y - t->ytop) / (t->ztop - t->z) : 0;
        float land = t->y + slope * t->z;
        float d = fabsf(land - mx);
        if (d < bd) { bd = d; best_y = land; best_z = t->z; }
    }
    if (bd > 1e8f) {
        if (s_cur_y < 1e8f) {                      /* the one we followed came down (or vanished) */
            s_land_y = s_cur_y; s_land_mx = mx; s_land_hp = hp; s_land_t = now; s_land_on = 1;
            s_cur_y = 1e9f;
        }
        if (s_snd) { hum_set(SLOT_HAZ, 800, 0, 0, W_SINE); hum_trem(SLOT_HAZ, 0); s_snd = 0; }
        return;
    }
    float y = best_y, z = best_z;
    if (fabsf(y - s_cur_y) > 40) log_line("hazard: falling at %.0f (me %.0f, %.0f high)", y, mx, z);
    s_cur_y = y; s_cur_z = z;
    float dx = y - mx, pan = 0.8f * fmaxf(-1.0f, fminf(1.0f, dx / 200.0f));
    int onme = fabsf(dx) < s_radius;
    /* 1400 Hz up high (about 480) falling to 500 at the floor, as a falling whistle */
    float k = fmaxf(0.0f, fminf(1.0f, z / 480.0f));
    float f = 500.0f * powf(2.8f, k);
    hum_set(SLOT_HAZ, f, (onme ? 0.07f : 0.045f) * vol, onme ? pan * 0.3f : pan, W_SINE);
    hum_trem(SLOT_HAZ, onme ? 0.9f : 0);
    s_snd = 1;
}

void hazard_quiet(void) { snd_off(); }
