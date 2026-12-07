/*
 * Test Your Might / Test Your Strike meters and Test Your Sight (Fight menu, also in the Challenge Tower).
 *
 * Meters (Flash, found 2026-11-20): the minigame clip resolves "meter.fill" and sets its frame every game
 * frame (Invoke gotoAndStop %d, about +15..+23 per button press, -1 a frame). Might's target is a frame on the
 * same scale: "meter.pointPosition.gotoAndStop" (157 on Pine Boards; 161 at the trigger won, 75 lost).
 * Strike sends "meter.pointCell.gotoAndStop" P and "meter.pointCell.Cell.gotoAndStop" C (the band's size).
 * The band to hold is NOT around P: measured 2026-12-06 on tower 18 (P 235, C 131), 48 (262, 79) and 78 (272, 63)
 * by holding the fill and reading Success/Failure at time up, the band runs from P - C to about P - 14
 * (18: wins 115-209, losses 73 and 227+; 48: wins 188/231, loss 264; 78: wins 230/248, never charged at 262 or 196).
 * Charging takes about 1.5 s inside it. After "ready" the fill stops falling but presses still raise it, and it must
 * be inside when the strike lands (trigger press, or time up), so the cues carry on after Charged until
 * "meter.pointCell.Cell.nav.gotoAndPlay trigger" (seen right after a Space press, and at time up).
 * The meter runs from "gotoAndPlay buildOn" on the minigame clip to "meter.fill.fill_loop.fill.gotoAndPlay
 * lockIn" (Might, trigger pressed or time up) / the Cell.nav trigger (Strike) / "gotoAndPlay buildOff".
 * Sound, one meaning per channel (spatial-audio-kit):
 *   steady tone, slot 3: pitch = the fill, 220 Hz empty, 440 Hz at the target (Strike: the band's middle), up to 880
 *   short reference pip at 440 Hz every 0.8 s: the target's pitch, match it (the user's gap-jump model)
 *   tremolo on the tone: in the good zone (Might: above the marker; Strike: inside the band)
 *   rising ding: entered the good zone; falling tick: dropped below it
 *   Strike too hard: low buzz pair on going over the band, repeated while over it
 *   bright double ding + "Charged": Strike is charged, press the trigger
 *
 * Test Your Sight (3D, guest memory, found 2026-11-20 on the heads table; UE3 actor Location at +0xDC =
 * depth, side, height): the heads are actors of class vtable 0x820b4148 at height 100.0 (each has a twin
 * at 100.2 that moves with it); on Begin they lift to ~110 over the eyeball, come down, and swap places
 * in pairs, side -110 (left), -90, -70 (right). The eyeball is a class 0x8249a188 actor at the start side
 * of the right head (always the middle on challenge 1). The spotlight is class 0x82152140 (depth 62.5):
 * its side is the head picked with Left/Right. Predicting by following the eyeball's head won 3 of 3 picks.
 * Sound: after the lift, "The eye is under the middle cup of 7"; then a soft tone panned with that object
 * through the shuffle (what a sighted player follows by eye), its pitch rising from left to right too; it stays
 * at rest into the pick until the spotlight first moves (4 s at most). In the selection a tick at the same pitch and
 * pan, and "middle" / "far left" / "2nd from the left" for the spotlight.
 * Cups (7 on challenge 246, verified 2026-11-30) are actors of the same class at the same height as the heads.
 */
#include "access.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SLOT_MG 3
static uint32_t bswap(uint32_t v) { return (v >> 24) | ((v >> 8) & 0xff00) | ((v << 8) & 0xff0000) | (v << 24); }
static float rdf(uint32_t a) { uint32_t u = g32(a); float f; memcpy(&f, &u, 4); return f; }

/* ---------------- meters ---------------- */
static volatile uint32_t s_fill_h;
static volatile int s_fill = -1, s_target = -1, s_cell, s_strike, s_on, s_charged;
static volatile DWORD s_target_t, s_fill_t;
static int s_above, s_was_on, s_over, s_over_logged;
static DWORD s_pip_t, s_over_t;

/* Strike band in fill frames (see the header); a small margin inside the measured edges */
#define STRIKE_TOP_GAP 16
static int strike_lo(void) { return s_target - s_cell + 2; }
static int strike_hi(void) { return s_target - STRIKE_TOP_GAP; }

void mg_resolve(uint32_t holder, const char *path) {
    if (!strcmp(path, "meter.fill")) s_fill_h = holder;
}

/* every Invoke (game thread): p = path.method, arg = its first value */
void mg_invoke(uint32_t holder, const char *p, const char *arg) {
    if (s_fill_h && holder == s_fill_h && !strcmp(p, "gotoAndStop")) { s_fill = atoi(arg); s_fill_t = GetTickCount(); return; }
    if (strncmp(p, "meter", 5) && strcmp(p, "gotoAndPlay")) return;
    if (!strcmp(p, "meter.pointPosition.gotoAndStop")) { s_target = atoi(arg); s_strike = 0; s_target_t = GetTickCount(); }
    else if (!strcmp(p, "meter.pointCell.gotoAndStop")) { s_target = atoi(arg); s_strike = 1; s_cell = 0; s_target_t = GetTickCount(); }
    else if (!strcmp(p, "meter.pointCell.Cell.gotoAndStop")) {
        s_cell = atoi(arg);
        log_line("minigame: strike band %d-%d (point %d, cell %d)", strike_lo(), strike_hi(), s_target, s_cell);
    }
    else if (!strcmp(p, "meter.pointCell.Cell.nav.gotoAndPlay") && s_strike && s_on) {
        if (!_stricmp(arg, "trigger")) { s_on = 0; log_line("minigame: strike at %d, band %d-%d", s_fill, strike_lo(), strike_hi()); s_target = -1; }
    }
    else if (!strcmp(p, "meter.fill.fill_loop.fill.gotoAndPlay")) {
        /* the meter is over: a later buildOn (the result and next screens use the same frame label) must not restart it */
        if (!_stricmp(arg, "lockIn")) { s_on = 0; log_line("minigame: lock in at %d, target %d", s_fill, s_target); s_target = -1; }
        else if (!_stricmp(arg, "ready")) { s_charged = 1; log_line("minigame: charged at %d", s_fill); }
    } else if (!strcmp(p, "gotoAndPlay")) {
        if (!_stricmp(arg, "buildOn") && s_target > 0 && GetTickCount() - s_target_t < 30000) { s_on = 1; s_charged = 0; s_fill = 0; s_fill_t = GetTickCount(); }
        else if (!_stricmp(arg, "buildOff")) s_on = 0;
    }
}

static void meter_poll(void) {
    if (s_charged) {
        s_charged = 0;
        tone(880, 880, 0.07f, 0.10f, 0, W_SINE); tone_at(0.09f, 1320, 1320, 0.10f, 0.10f, 0, W_SINE);
        speak(L"Charged", 0);
    }
    /* The meter's frame is set every game frame while it runs. No update for a second = paused, or the minigame left
     * without its lockIn / buildOff (Quit from the pause menu: the tone used to carry on into the Challenge Tower
     * menu, forum report 2026-11-24). Silent then; it comes back if the frames do. */
    int stale = GetTickCount() - s_fill_t > 1000;
    if (s_on && GetTickCount() - s_fill_t > 20000) s_on = 0;
    if (!s_on || stale) {
        if (s_was_on) { hum_set(SLOT_MG, 220, 0, 0, W_TRI); hum_trem(SLOT_MG, 0); s_was_on = 0; s_above = 0; s_over = 0; log_line("minigame: meter tone off (%s)", s_on ? "no meter frames" : "ended"); }
        return;
    }
    if (!s_was_on) { log_line("minigame: meter tone on"); s_over_logged = 0; }
    s_was_on = 1;
    DWORD now = GetTickCount();
    /* Strike's band glow stays "idle" the whole time (checked 2026-11-20): the band comes from P and C instead. A
     * band missing its Cell size (not seen) falls back to a 60-frame band under P. */
    int strike_band = s_strike && s_target > 0;
    int lo = strike_band ? (s_cell > 0 ? strike_lo() : s_target - 60) : 0, hi = strike_band ? strike_hi() : 0;
    float mid = strike_band ? (lo + hi) * 0.5f : (float)s_target;
    float r = mid > 0 && s_fill > 0 ? (float)s_fill / mid : 0;
    if (r > 2) r = 2;
    hum_set(SLOT_MG, 220.0f * powf(2.0f, r), 0.06f, 0, W_TRI);
    int good = strike_band ? (s_fill >= lo && s_fill <= hi) : r >= 1.0f;
    int over = strike_band && s_fill > hi;
    hum_trem(SLOT_MG, good ? 0.5f : 0);
    if (good && !s_above) tone(660, 990, 0.08f, 0.09f, 0, W_SINE);
    else if (!good && s_above && !over) tone(330, 250, 0.06f, 0.06f, 0, W_SINE);
    s_above = good;
    /* too hard: a low buzz pair at once, then every 0.4 s while still over the band */
    if (over && (!s_over || now - s_over_t > 400)) {
        if (!s_over && !s_over_logged) { s_over_logged = 1; log_line("minigame: too hard, %d over the band top %d", s_fill, hi); }
        s_over_t = now;
        tone(196, 196, 0.07f, 0.10f, 0, W_SQUARE); tone_at(0.10f, 175, 175, 0.07f, 0.10f, 0, W_SQUARE);
    }
    s_over = over;
    if (now - s_pip_t > 800) { s_pip_t = now; tone(440, 440, 0.04f, 0.035f, 0, W_SINE); }
}

/* ---------------- Test Your Sight ---------------- */
#define VT_HEAD  0x820b4148u
#define VT_EYE   0x8249a188u
#define VT_SPOT  0x82152140u
#define A_LOC    0xDCu
#define MAXC 32
enum { TS_IDLE, TS_ARMED, TS_RUN, TS_SELECT };
static volatile int s_ts_req;          /* requests from the game thread: 1 armed, 2 begin pressed, 3 select, 4 end */
static int s_ts = TS_IDLE;
static uint32_t s_cand[MAXC]; static float s_cand_y0[MAXC], s_cand_z0[MAXC]; static int s_ncand;
static uint32_t s_head[8]; static float s_head_y0[8]; static int s_nhead;
static uint32_t s_spot; static float s_eye_y = 1e9f;
static int s_target_head = -1, s_said_eye, s_spot_slot = -1, s_spot_cand = -1, s_spot_same;
static DWORD s_follow_until;           /* the followed tone carries on into the pick until the spotlight first moves */
static DWORD s_run_t;
static float s_ymin, s_ymax;

void mg_sight(int what) { s_ts_req = what; }

/* every actor of class vt in the guest heap (16-byte aligned objects), host-side scan of committed pages */
static int scan_class(uint32_t vt, uint32_t *out, int max) {
    int n = 0;
    uint32_t want = bswap(vt);
    uint8_t *lo = gptr(0x40000000u), *hi = gptr(0x50000000u), *a = lo;
    while (a < hi && n < max) {
        MEMORY_BASIC_INFORMATION m;
        if (!VirtualQuery(a, &m, sizeof m)) break;
        uint8_t *end = (uint8_t *)m.BaseAddress + m.RegionSize;
        if (end > hi) end = hi;
        if (m.State == MEM_COMMIT && (m.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE))
            && !(m.Protect & PAGE_GUARD)) {
            for (uint8_t *p = a; p + 16 <= end && n < max; p += 16)
                if (*(uint32_t *)p == want) out[n++] = (uint32_t)(0x40000000u + (p - lo));
        }
        a = end;
    }
    return n;
}

int mg_scan_class(uint32_t vt, uint32_t *out, int max) { return scan_class(vt, out, max); }

static int on_table(uint32_t a) {
    float x = rdf(a + A_LOC), z = rdf(a + A_LOC + 8);
    return x > 40 && x < 100 && z > 50 && z < 130;
}

/* Positions on the table, for any number of objects (3 heads on challenge 12; 5 or 7 heads, skulls or cups higher
 * up the tower: 42 Kabal 5 skulls, 102/192 3 cups, 246/270 7 cups, 222 Kabal 5 heads; forum report 2026-11-30:
 * "Test Your Sight with Kabal not accessible" - with 5 or 7 the words were only "left"/"right", and the middle of 7
 * was called "right"). Slot 0 = leftmost; they stand an equal step apart (20 units, side -150..-30 with 7). */
static char s_noun[12] = "head";
void mg_sight_noun(const char *what) {       /* the game's details key: TEST_YOUR_SIGHT_DETAILS_CUPS / _HEADS / _SKULLS */
    if (!_stricmp(what, "CUPS")) strcpy(s_noun, "cup");
    else if (!_stricmp(what, "SKULLS")) strcpy(s_noun, "skull");
    else strcpy(s_noun, "head");
}
static float side_k(float y) { return s_ymax - s_ymin < 1 ? 0.5f : (y - s_ymin) / (s_ymax - s_ymin); }
static int nslots(void) { return s_nhead >= 2 ? s_nhead : 3; }
static int slot_of(float y) {
    int n = nslots(), sl = (int)lroundf(side_k(y) * (float)(n - 1));
    return sl < 0 ? 0 : sl >= n ? n - 1 : sl;
}
static int slot_settled(float y) { float f = side_k(y) * (float)(nslots() - 1); return fabsf(f - lroundf(f)) < 0.2f; }
static const char *ordinal(int i) {
    static const char *o[] = { "", "1st", "2nd", "3rd", "4th", "5th", "6th", "7th", "8th" };
    return i >= 1 && i <= 8 ? o[i] : "next";
}
/* the spotlight's words: "middle", "far left", "2nd from the left" (3 objects: left, middle, right) */
static void slot_word(int sl, char *out, size_t cap) {
    int n = nslots(), mid = n % 2 && sl == n / 2;
    if (mid) snprintf(out, cap, "middle");
    else if (sl == 0) snprintf(out, cap, n <= 3 ? "left" : "far left");
    else if (sl == n - 1) snprintf(out, cap, n <= 3 ? "right" : "far right");
    else if (sl < n / 2 + (n % 2)) snprintf(out, cap, "%s from the left", ordinal(sl + 1));
    else snprintf(out, cap, "%s from the right", ordinal(n - sl));
}
/* "the middle cup", "the far left cup", "the cup 2nd from the left" */
static void slot_phrase(int sl, char *out, size_t cap) {
    int n = nslots(), mid = n % 2 && sl == n / 2;
    char w[40]; slot_word(sl, w, sizeof w);
    if (n <= 3 || mid || sl == 0 || sl == n - 1) snprintf(out, cap, "the %s %s", w, s_noun);
    else snprintf(out, cap, "the %s %s", s_noun, w);
}
/* pitch = position too (an octave, C4 at the far left to C5 at the far right): with 7 the pan steps alone are close;
 * the spotlight tick has the same pitch at the same place, so the pick is "move until the tick sounds like the cup" */
static float side_pitch(float y) { float k = side_k(y); k = k < 0 ? 0 : k > 1 ? 1 : k; return 262.0f * powf(2.0f, k); }

static float side_pan(float y) {
    if (s_ymax - s_ymin < 1) return 0;
    float k = (y - s_ymin) / (s_ymax - s_ymin) * 2 - 1;
    return 0.8f * (k < -1 ? -1 : k > 1 ? 1 : k);
}

static void sight_arm(void) {
    uint32_t buf[MAXC * 4];
    int n = scan_class(VT_HEAD, buf, MAXC * 4);
    s_ncand = 0;
    /* heads and cups rest at height 100.0, skulls at 102.0 (challenge 222, 2026-11-30); each has a twin 0.2 higher
     * that moves with it: keep the lower of each pair */
    for (int i = 0; i < n && s_ncand < MAXC; i++) {
        float z = rdf(buf[i] + A_LOC + 8), y = rdf(buf[i] + A_LOC + 4);
        if (!on_table(buf[i]) || z < 95 || z > 106) continue;
        int twin_below = 0;
        for (int j = 0; j < n && !twin_below; j++) {
            if (j == i || !on_table(buf[j])) continue;
            float zj = rdf(buf[j] + A_LOC + 8);
            twin_below = fabsf(rdf(buf[j] + A_LOC + 4) - y) < 0.5f && zj < z - 0.05f && zj > z - 0.5f;
        }
        if (twin_below) continue;
        s_cand[s_ncand] = buf[i]; s_cand_y0[s_ncand] = y; s_cand_z0[s_ncand++] = z;
    }
    s_eye_y = 1e9f;
    n = scan_class(VT_EYE, buf, MAXC * 4);
    for (int i = 0; i < n; i++) if (on_table(buf[i])) { s_eye_y = rdf(buf[i] + A_LOC + 4); break; }
    s_spot = 0;                          /* the spotlight is made when the pick starts (find_spot) */
    s_nhead = 0; s_target_head = -1; s_said_eye = 0; s_spot_slot = -1; s_spot_cand = -1; s_spot_same = 0; s_follow_until = 0;
    log_line("sight: %d head candidates, eye side %.1f, spotlight %08x", s_ncand, s_eye_y, s_spot);
}

static DWORD s_spot_try;
static void find_spot(void) {
    uint32_t buf[MAXC];
    int n = scan_class(VT_SPOT, buf, MAXC);
    for (int i = 0; i < n; i++) { float x = rdf(buf[i] + A_LOC); if (x > 40 && x < 100) { s_spot = buf[i]; break; } }
    if (s_spot) log_line("sight: spotlight %08x", s_spot);
}

static void sight_poll(void) {
    int req = s_ts_req; s_ts_req = 0;
    if (req == 1) { sight_arm(); s_ts = TS_ARMED; }
    else if (req == 2 && s_ts == TS_ARMED) { s_ts = TS_RUN; s_run_t = GetTickCount(); }
    else if (req == 3 && s_ts == TS_RUN) {
        /* the shuffle stops only a moment before "Select": keep the followed tone where it came to rest for a while,
         * as a sighted player still sees the cup they followed (off at the first spotlight move or after 4 s) */
        s_ts = TS_SELECT; s_follow_until = s_target_head >= 0 ? GetTickCount() + 4000 : 0;
        if (s_target_head >= 0) {
            char w[48]; slot_word(slot_of(rdf(s_head[s_target_head] + A_LOC + 4)), w, sizeof w);
            log_line("sight: the followed %s rests at %s", s_noun, w);
        }
        if (!s_follow_until) hum_set(SLOT_MG + 1, 330, 0, 0, W_SOFT);
    }
    else if (req == 4) { s_ts = TS_IDLE; hum_set(SLOT_MG + 1, 330, 0, 0, W_SOFT); }
    /* Left without a result (Quit from the pause menu, a crash back to the menu): the head's actor is gone or reused,
     * or the shuffle has run far longer than any does. Paused: silent until play goes on. */
    if (s_ts == TS_RUN || s_ts == TS_SELECT) {
        int gone = GetTickCount() - s_run_t > 90000;
        for (int j = 0; j < s_nhead && !gone; j++) gone = g32(s_head[j]) != VT_HEAD;
        if (gone) { s_ts = TS_IDLE; hum_set(SLOT_MG + 1, 330, 0, 0, W_SOFT); log_line("sight: left without a result"); return; }
        if (g32(0x833DD100u)) { hum_set(SLOT_MG + 1, 330, 0, 0, W_SOFT); return; }
    }
    if (s_ts == TS_RUN) {
        DWORD dt = GetTickCount() - s_run_t;
        if (dt < 2500)                                  /* the heads lift off the table: that marks them */
            for (int i = 0; i < s_ncand; i++) {
                int known = 0;
                for (int j = 0; j < s_nhead; j++) known |= s_head[j] == s_cand[i];
                if (!known && s_nhead < 8 && rdf(s_cand[i] + A_LOC + 8) > s_cand_z0[i] + 4) { s_head[s_nhead] = s_cand[i]; s_head_y0[s_nhead++] = s_cand_y0[i]; }
            }
        else if (!s_said_eye) {
            s_said_eye = 1;
            if (s_nhead < 2) { log_line("sight: heads not found (%d)", s_nhead); s_ts = TS_IDLE; return; }
            s_ymin = s_ymax = s_head_y0[0];
            for (int j = 1; j < s_nhead; j++) { if (s_head_y0[j] < s_ymin) s_ymin = s_head_y0[j]; if (s_head_y0[j] > s_ymax) s_ymax = s_head_y0[j]; }
            float best = 1e9f;
            for (int j = 0; j < s_nhead; j++) if (fabsf(s_head_y0[j] - s_eye_y) < best) { best = fabsf(s_head_y0[j] - s_eye_y); s_target_head = j; }
            if (s_target_head >= 0 && best < 5) {
                char ph[64], m[128]; slot_phrase(slot_of(s_head_y0[s_target_head]), ph, sizeof ph);
                snprintf(m, sizeof m, "The eye is under %s of %d. Follow its sound.", ph, s_nhead);
                speak_utf8(m, 0);
            } else s_target_head = -1;
            log_line("sight: %d heads, eye under head %d", s_nhead, s_target_head);
        }
        if (s_target_head >= 0) {
            float y = rdf(s_head[s_target_head] + A_LOC + 4);
            hum_set(SLOT_MG + 1, side_pitch(y), 0.07f, side_pan(y), W_SOFT);
        }
    }
    if (s_ts == TS_SELECT && s_follow_until && GetTickCount() > s_follow_until) {
        s_follow_until = 0; hum_set(SLOT_MG + 1, 330, 0, 0, W_SOFT);
    }
    if (s_ts == TS_SELECT && !s_spot) {
        if (GetTickCount() - s_spot_try > 400) { s_spot_try = GetTickCount(); find_spot(); }
    } else if (s_ts == TS_SELECT && s_spot) {
        float y = rdf(s_spot + A_LOC + 4);
        int sl = slot_of(y);
        /* settled on one object for 3 polls (it slides between them, and it is made somewhere else before it moves to
         * its first place: "Spotlight on the left" was said for the middle) */
        if (!slot_settled(y)) { s_spot_same = 0; return; }
        if (sl != s_spot_cand) { s_spot_cand = sl; s_spot_same = 0; }
        if (++s_spot_same == 3 && sl != s_spot_slot) {
            char w[48], m[80]; slot_word(sl, w, sizeof w);
            snprintf(m, sizeof m, "%s%s", s_spot_slot < 0 ? "Spotlight: " : "", w);
            if (s_spot_slot >= 0 && s_follow_until) { s_follow_until = 0; hum_set(SLOT_MG + 1, 330, 0, 0, W_SOFT); }
            tone(side_pitch(y), side_pitch(y), 0.05f, 0.07f, side_pan(y), W_SINE);
            speak_utf8(m, s_spot_slot >= 0);
            s_spot_slot = sl;
        }
    }
}

void mg_poll(void) { meter_poll(); sight_poll(); }

/* A menu came up (Challenge Tower card, main menu): whatever minigame was running is over. Game thread: only flags. */
void mg_reset(void) { s_on = 0; s_ts_req = 4; light_reset(); }
