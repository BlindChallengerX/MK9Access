/*
 * Challenge Tower 101, "Back To Back" (Baraka and Mileena against 15 Tarkatans; forum report 2026-12-20). One attacker
 * at a time comes from the left (Mileena answers) or the right (Baraka). Some run in, some jump in, and each needs its
 * own button: front punch / front kick = left air / ground, back punch / back kick = right air / ground. One
 * attacker getting through ends the challenge.
 *
 * Measured on the test saves 2026-12-20 (NOTES.md "Challenge 101"): each attacker is the opponent's fighter, put at
 * x = 441 or -784 about 0.65 s after the last one was hit (one every ~2.0-2.2 s), and runs in. The jumpers leave the
 * floor 0.87 s after that and land 0.62 s later. An aerial attack has to hit before the landing, so it must be pressed
 * within about 0.25 s of the jump: too late for anyone who waits to hear the jump. But the script decides 0.28 s after
 * the attacker appears: a jumper then has a process of the challenge's own script (function 0x14F) waiting for its
 * moment, a runner has none (15 of 15, several loads). Presses that work: air 0.6 to ~1.05 s after they appear, ground
 * 0.5 to ~1.6 s. So the cue plays at the decision, and pressing on hearing it is right.
 *
 * Sound, from the attacker's side:
 *   a quick note gliding up   = in the air (aerial attack)
 *   a low note gliding down   = on the ground (ground attack)
 * The usual distance cue follows the attacker between, and is silent from their death until the next one (fight.c
 * asks b2b_attacker_gone: the body flies off to the far side, which would sound like a new attacker there).
 *
 * Script processes: records of 0xE0 bytes in one pool, +0 stack, +0x14 class word 0x82003CB0, +0x18 the script object
 * (as handed over by the by-name lookup), +0x24 the function's code address, +0x28 its number, +0x30 where it is now.
 */
#include "access.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define VT_PROC   0x82003CB0u
#define P_SIZE    0xE0u
#define P_SCRIPT  0x18u
#define P_FUNC    0x28u
#define FN_JUMPER 0x14Fu
#define REACH     48                 /* records looked at each side of a known one */
#define MAXHIT    2048

static volatile uint32_t s_script;   /* the challenge's script while it runs (lookup hook, game thread) */
static volatile uint32_t s_pool;     /* one record of the process pool */
static volatile LONG s_busy;
static DWORD s_scan_t;
enum { B_NONE, B_COMING, B_TOLD, B_GONE };
static int s_st = B_NONE, s_air;
static float s_px = 1e9f, s_x0;

static float rdf(uint32_t a) { uint32_t u = g32(a); float f; memcpy(&f, &u, 4); return f; }

/* game thread */
void b2b_lookup(const char *name, uint32_t script) {
    if (strcmp(name, "back_to_back")) return;
    s_script = script;
    s_pool = 0; s_scan_t = 0;
    log_line("back to back: script %08x", script);
}
void b2b_reset(void) { if (s_script) log_line("back to back: off"); s_script = 0; }
int b2b_on(void) { return s_script != 0; }

static int is_proc(uint32_t a) { return guest_ok(a, P_SIZE) && g32(a + 0x14) == VT_PROC && g32(a); }

/* The pool: records of the class word in line with each other (there are single stray copies elsewhere), one of them
 * running this challenge's script. */
static DWORD WINAPI scan_thread(LPVOID unused) {
    (void)unused;
    uint32_t scr = s_script;
    uint32_t *hit = (uint32_t *)malloc(sizeof(uint32_t) * MAXHIT);
    int n = hit ? mg_scan_class(VT_PROC, hit, MAXHIT) : 0, best = 0;
    uint32_t pool = 0;
    for (int i = 0; i < n; i++) {
        uint32_t a = hit[i] - 0x14;
        if (!is_proc(a) || g32(a + P_SCRIPT) != scr) continue;
        int mates = 0;
        for (int k = -REACH; k <= REACH; k++) mates += is_proc(a + (uint32_t)(k * (int)P_SIZE));
        if (mates > best) { best = mates; pool = a; }
    }
    free(hit);
    if (best >= 4 && scr == s_script) { s_pool = pool; log_line("back to back: process pool at %08x (%d running)", pool, best); }
    InterlockedExchange(&s_busy, 0);
    return 0;
}

static int jumper_waiting(void) {
    uint32_t p = s_pool, scr = s_script;
    if (!p) return 0;
    for (int k = -REACH; k <= REACH; k++) {
        uint32_t a = p + (uint32_t)(k * (int)P_SIZE);
        if (is_proc(a) && g32(a + P_SCRIPT) == scr && g32(a + P_FUNC) == FN_JUMPER) return 1;
    }
    return 0;
}

static void cue(int air, float pan, float delay, float vol) {
    if (air) tone_at(delay, 880, 1760, 0.15f, 0.11f * vol, pan, W_TRI);
    else tone_at(delay, 330, 196, 0.17f, 0.17f * vol, pan, W_TRI);
}

/* menu.c: the help prompts (1 left air, 2 right air, 3 left ground, 4 right ground) play their sound twice */
void b2b_demo(int n) {
    int air = n <= 2;
    float pan = n % 2 ? -0.9f : 0.9f;
    cue(air, pan, 0, 1);
    cue(air, pan, 0.45f, 1);
}

/* fight.c, every live poll: the attacker's actor and action, my place. */
void b2b_poll(uint32_t actor, uint32_t action, float mx, float vol) {
    if (!s_script) { s_st = B_NONE; s_px = 1e9f; return; }
    DWORD now = GetTickCount();
    if (!s_pool && now - s_scan_t > 1000 && !InterlockedExchange(&s_busy, 1)) {
        s_scan_t = now;
        HANDLE h = CreateThread(NULL, 0, scan_thread, NULL, 0, NULL);
        if (h) CloseHandle(h); else InterlockedExchange(&s_busy, 0);
    }
    float x = rdf(actor + 0xE0), z = rdf(actor + 0xE4), depth = rdf(actor + 0xDC);
    if (!isfinite(x) || !isfinite(z) || !isfinite(depth)) return;
    int kind = (int)(action >> 8 & 0xFF);
    /* a new attacker: put far away on the floor (the last one's body had flown off behind the fighting plane), and
     * running (kind 0x46; the one who stands there during the help prompts has 0) */
    if (s_px < 1e8f && kind == 0x46 && fabsf(x - s_px) > 60 && fabsf(depth) < 2 && z < 2 && fabsf(x - mx) > 400) { s_st = B_COMING; s_x0 = x; }
    else if (s_st != B_NONE && s_st != B_GONE && fabsf(depth) > 2) s_st = B_GONE;     /* hit: thrown back */
    s_px = x;
    if (s_st != B_COMING) return;
    float run = fabsf(x - s_x0), pan = x < mx ? -0.9f : 0.9f;
    /* The script decides after a run of about 172; a runner is known a moment later, when no jumper process came.
     * Without the pool (not found): the jump itself, or running past the place where they jump (290). */
    int air = kind == 0x20 || jumper_waiting();
    if (!air && run < (s_pool ? 186.0f : 300.0f)) return;
    s_st = B_TOLD; s_air = air;
    cue(air, pan, 0, vol);
    log_line("back to back: %s %s (x %.0f, ran %.0f)", x < mx ? "left" : "right", air ? "air" : "ground", x, run);
}

/* No attacker to follow now: the last one was hit, or none has come yet. */
int b2b_attacker_gone(void) { return s_script && (s_st == B_NONE || s_st == B_GONE); }
