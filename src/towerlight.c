/*
 * Challenge Tower 29, "Ancestral Light" (Nightwolf against Scorpion): the opponent only takes damage inside a
 * cone of light. Reported 2026-11-27: the light is only seen, so the challenge could not be done by ear.
 *
 * How the game decides (found 2026-11-28 on the test saves, tools notes in NOTES.md "Ancestral Light"):
 *   tower.mko (TowerBlock5) runs p_cone_mover, which keeps the light's spot in its script data:
 *     [script + 0x84] = the script's static data, + 0x27C = the spot's X (float, fight units like the
 *     fighters' actor +0xE0), + 0x284 = 7.47 while the light shines, 0 for about a second when it moves.
 *   Every 10-15 s the script takes the opponent's position at that moment as the new spot (so the light starts
 *   on them and they walk out of it). A hit counts when the opponent is within about 133 of the spot: of 62 hits
 *   measured, all 18 damaging ones were 137 or nearer, the 44 others 129 or farther (bot hits, 50 ms samples).
 *   The script is found when the game looks its functions up by name (82A10380, hooked in fatality.c): any
 *   "ancestral_light_*" or "p_cone_mover" lookup hands over the script object.
 *
 * Sound (one meaning per channel, like the distance cue):
 *   a soft shimmering tone      = the light; its pan is where the light is from me
 *   its pitch                   = how near the opponent is to the light (G6 and level once inside, an octave
 *                                 lower 400 away; above the clicks and the distance hum)
 *   two rising notes            = the opponent stepped into the light; two falling = out of it
 *   three quick rising notes    = the light moved to a new spot (from where it is now)
 * The new spot is sometimes the opponent's position, sometimes mine, at the moment of the move.
 * Verified 2026-11-28 by bot on the test saves: script found on every load and Retry, spot moves logged, the
 * bot's damaging hits fell while the cue said "in" (in/out at 3-114 / 130-279 from the spot); mix peaks -14 to
 * -21 dBFS with the tone (audiorec).
 *
 * The same light in 40 Healing Light (Kabal against Stryker, "You can be healed inside the cone of light") and 278 Seek
 * The Warmth (both heal inside, take damage outside): the cue follows MY place in the light instead. Healing Light's
 * spot is at static data + 0x160 (shine + 0x168), found 2026-11-29 by its steps following a fighter. Health rose at
 * 1-142 from the spot (bot, 129 heal ticks), so 29's 115 / 130 margins fit.
 *
 * Also here, from the same lookup hook: the button-prompt challenges (33 Pulling My Strings, 286 Puppet Master), read
 * in menu.c from the lone [TutorialMissions] "[FK]" lookups; tower_qte_success chimes on each right answer.
 */
#include "access.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define SLOT_LIGHT 5
#define S_DATA     0x84u
#define D_SPOT     0x27Cu
#define D_SEEK     0x154u        /* 278 Seek The Warmth (found 2026-11-29) */
#define R_IN       115.0f        /* inside: comfortably within the measured 129-137 edge */
#define R_OUT      130.0f

static volatile uint32_t s_script;    /* set on the game thread by the lookup hook */
static volatile int s_qte;
/* An opponent state only seen on screen (2026-11-30, forum report "many tower challenges still not accessible"):
 *   152 Together Forever (Noob against Smoke): "Smoke is faster and hits harder when he turns red". Found by diffing
 *   Smoke's fighter object over 40 s: while red its speed scale (+0xF4) is 1.5 instead of 1.0 and +0x7860 is 1;
 *   red about 4 s, then 10 s normal (screenshots matched: red at 1.5). */
/*   209 Orange You Glad I Came (Sub-Zero and Scorpion, tag, against Shao Kahn): "When Shao Kahn is blue only
 *   Sub-Zero's attack will do damage. When orange only Scorpion's". The game looks up orange_you_glad_i_came_mission;
 *   its script data + 0x1B4 flips 0 / 1 every 10 s. Checked by damage (bot hitting him for 60 s): Scorpion's 37 hits
 *   that hurt all came at 0, so 0 = orange (Scorpion), 1 = blue (Sub-Zero). The tint itself is too faint to see in
 *   screenshots of the dark stage. */
/*   219 Red Light Green Light (Kabal against Cyrax): "When your opponent is red, damage will be reflected back at
 *   you". Cyrax's fighter object has the same flag as Smoke: +0x7860 = 1 for 3 s, then 0 for 8 s (speed unchanged). */
enum { ST_NONE, ST_SMOKE_RED, ST_KAHN_COLOUR, ST_CYRAX_RED };
static volatile int s_state;
static volatile uint32_t s_state_script;
#define D_KAHN     0x1B4u
#define SLOT_STATE 6
#define O_SPEED    0xF4u
#define O_POWERED  0x7860u             /* a button-prompt challenge is running (same hook) */
static int s_qte_n;                    /* prompts answered right in this try */
static volatile int s_kind;            /* 1 Ancestral Light (the opponent must be in it), 2 Healing Light (you heal in it) */
static uint32_t s_used;                /* the script the cue runs from */
static int s_on, s_inside, s_told, s_want;
static float s_spot;
static DWORD s_used_t, s_want_t, s_chime_t;

static float rdf(uint32_t a) { uint32_t u = g32(a); float f; memcpy(&f, &u, 4); return f; }
static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

/* game thread (script lookup hook): a function of the light challenge was looked up in this script */
void light_lookup(const char *name, uint32_t script) {
    if (!_strnicmp(name, "ancestral_light", 15) || !strcmp(name, "p_cone_mover")) { s_kind = 1; s_script = script; }
    /* 40 Healing Light (Kabal against Stryker): "You can be healed inside the cone of light." The game looks up
     * "healing_light_mission"; its p_cone_mover is called directly. Same light data, spot at + 0x160. */
    if (!_strnicmp(name, "healing_light", 13)) { s_kind = 2; s_script = script; }
    /* 278 Seek The Warmth (Mileena against Kung Lao): both heal inside the light, take damage outside it */
    if (!_strnicmp(name, "seek_the_warmth", 15)) { s_kind = 3; s_script = script; }
    /* button-prompt challenges: 33 Pulling My Strings and 286 Puppet Master show one button at a time on the
     * practice HUD. The game looks the challenge's entry function up by name right after "mission_init"
     * ("pulling_my_strings"); its prompt functions (p_pulling_my_strings_qte) are called directly. */
    if (!_strnicmp(name, "pulling_my_strings", 18) || !_strnicmp(name, "puppet_master", 13)) { s_qte = 1; s_qte_n = 0; }
    hazard_lookup(name);
    b2b_lookup(name, script);
    /* opponent states only seen on screen (tower_state_poll) */
    if (!strcmp(name, "together_forever")) s_state = ST_SMOKE_RED;
    if (!strcmp(name, "redlight_greenlight")) s_state = ST_CYRAX_RED;
    if (!strcmp(name, "orange_you_glad_i_came_mission")) { s_state = ST_KAHN_COLOUR; s_state_script = script; }
}

/* a menu came up (tower card, main menu): whatever challenge ran is over */
void light_reset(void) { s_script = 0; s_kind = 0; s_qte = 0; s_state = ST_NONE; s_state_script = 0; hazard_reset(); b2b_reset(); }

int tower_qte(void) { return s_qte; }

/* a prompt was answered right (the prompt clip plays "TaskSuccess"): a quick chime that climbs with each one,
 * C6 D6 E6 G6 C7 for the five needed. Mod thread. */
void tower_qte_success(void) {
    static const float k[] = { 1047, 1175, 1319, 1568, 2093 };
    int i = s_qte_n < 4 ? s_qte_n : 4;
    s_qte_n++;
    log_line("tower: prompt %d answered", s_qte_n);
    tone_at(0.00f, k[i], k[i], 0.05f, 0.05f, 0, W_SINE);
    tone_at(0.06f, k[i] * 1.5f, k[i] * 1.5f, 0.08f, 0.05f, 0, W_SINE);
}

static void off(void) {
    if (s_on) { hum_set(SLOT_LIGHT, 660, 0, 0, W_SINE); hum_trem(SLOT_LIGHT, 0); s_on = 0; }
}

/* fight.c, every poll while a fight is live and not paused; mx / ox = my and the opponent's positions */
void light_poll(float mx, float ox, float vol) {
    uint32_t scr = s_script;
    int kind = s_kind;
    uint32_t d_spot = kind == 3 ? D_SEEK : kind == 2 ? 0x160u : D_SPOT;   /* the shine flag is 8 after the spot */
    float who = kind >= 2 ? mx : ox;                 /* whose place in the light matters */
    if (!d_spot) {                                   /* RE: offset not known yet, only log the data address */
        static uint32_t told; if (scr != told && guest_ok(scr + S_DATA, 4)) { told = scr; log_line("light: kind %d script %08x data %08x (offset unknown)", kind, scr, g32(scr + S_DATA)); }
        off(); return;
    }
    if (!scr || !guest_ok(scr + S_DATA, 4)) { off(); return; }
    uint32_t data = g32(scr + S_DATA);
    if (data < 0x40000000u || !guest_ok(data + d_spot, 12)) { off(); return; }
    float spot = rdf(data + d_spot), shine = rdf(data + d_spot + 8);
    if (!isfinite(spot) || fabsf(spot) > 3000 || !isfinite(shine)) { off(); return; }
    DWORD now = GetTickCount();
    if (scr != s_used) {
        s_used = scr; s_inside = s_want = 0; s_spot = spot; s_used_t = now;
        log_line("light: %s script %08x, data %08x, spot %.0f", kind == 3 ? "Seek The Warmth" : kind == 2 ? "Healing Light" : "Ancestral Light", scr, data, spot);
    }
    /* once per game, after the challenge's own objective and narrator line (they come 3-5 s after the load) */
    if (!(s_told & (1 << kind)) && now - s_used_t > 7000) {
        s_told |= 1 << kind;
        int was = speech_force(1);
        speak_utf8(kind == 3 ? "Light sound: the shimmer is the light. It rises as you near it, and chimes when you are in it. Outside it you lose health."
                 : kind == 2 ? "Light sound: the shimmer is the healing light. It rises as you near it, and chimes when you are in it."
                             : "Light sound: the shimmer is the light. It rises as your opponent nears it, and chimes when they are in it.", 1);
        speech_force(was);
    }
    float pan = 0.8f * clampf((spot - mx) / 200.0f, -1, 1);
    if (fabsf(spot - s_spot) > 30) {                 /* the light moved on */
        log_line("light: moved %.0f -> %.0f (me %.0f, opponent %.0f)", s_spot, spot, mx, ox);
        tone_at(0.00f, 1568, 1568, 0.06f, 0.045f * vol, pan, W_SINE);
        tone_at(0.07f, 1976, 1976, 0.06f, 0.045f * vol, pan, W_SINE);
        tone_at(0.14f, 2349, 2349, 0.09f, 0.045f * vol, pan, W_SINE);
        s_spot = spot;
    }
    /* in or out: with a margin (115 in, 130 out) and held 150 ms, so a fighter rocking at the edge does not chatter;
     * the notes at most every 0.6 s */
    float d = fabsf(who - spot);
    int want = s_inside ? d <= R_OUT : d < R_IN;
    if (want != s_want) { s_want = want; s_want_t = now; }
    if (s_want != s_inside && now - s_want_t >= 150) {
        s_inside = s_want;
        log_line("light: %s %s the light (%.0f from it)", kind >= 2 ? "me" : "opponent", s_inside ? "in" : "out of", d);
        if (now - s_chime_t >= 600) {
            s_chime_t = now;
            if (s_inside) { tone_at(0, 1047, 1047, 0.06f, 0.06f * vol, pan, W_SINE); tone_at(0.07f, 1568, 1568, 0.09f, 0.06f * vol, pan, W_SINE); }
            else { tone_at(0, 1047, 1047, 0.06f, 0.05f * vol, pan, W_SINE); tone_at(0.07f, 784, 784, 0.09f, 0.05f * vol, pan, W_SINE); }
        }
    }
    /* level pitch inside (G6); outside it falls an octave over the next 400 - above the clicks (700/935 Hz) and the
     * distance hum (110-330 Hz) */
    float f = s_inside ? 1568.0f : 1568.0f * powf(0.5f, clampf((d - R_IN) / 400.0f, 0, 1));
    float g = (s_inside ? 0.05f : 0.035f) * vol;
    if (shine <= 0.01f) g *= 0.4f;                   /* moving to its next spot */
    hum_set(SLOT_LIGHT, f, g, pan, W_SINE);
    hum_trem(SLOT_LIGHT, 0.25f);                     /* a slow shimmer: not mistaken for the distance hum */
    s_on = 1;
}

static int s_st_on = -1, s_st_snd, s_st_told;
static void state_off(void) { if (s_st_snd) { hum_set(SLOT_STATE, 220, 0, 0, W_SOFT); hum_trem(SLOT_STATE, 0); s_st_snd = 0; } }

/* 209: Shao Kahn's colour, 0 orange, 1 blue, -1 unknown */
static int kahn_colour(void) {
    uint32_t scr = s_state_script;
    if (!scr || !guest_ok(scr + S_DATA, 4)) return -1;
    uint32_t data = g32(scr + S_DATA);
    if (data < 0x40000000u || !guest_ok(data + D_KAHN, 4)) return -1;
    uint32_t v = g32(data + D_KAHN);
    return v <= 1 ? (int)v : -1;
}

/* fight.c, every live poll: op = the opponent's fighter object, pan = their side */
void tower_state_poll(uint32_t op, float pan, float vol) {
    int st = s_state;
    if (st == ST_NONE || !op || !guest_ok(op + O_POWERED, 4)) { state_off(); s_st_on = -1; return; }
    if (st == ST_KAHN_COLOUR) {
        /* each change: blue = two high bell notes, orange = two low warm notes, from his side; then, when the fighter
         * tagged in can't hurt him now, a buzz (tag); words the first times, and the tag hint each time it's needed */
        int c = kahn_colour();
        char me[48]; fighter_key(0, me, sizeof me);
        int sub = !_stricmp(me, "CHAR_SUBZERO"), scorp = !_stricmp(me, "CHAR_SCORPION");
        int wrong = c == 1 ? scorp : c == 0 ? sub : 0;
        static int s_wrong = -1, s_cand = -1;
        static DWORD s_cand_t;
        if (c < 0) { s_st_on = -1; s_cand = -1; return; }
        /* held 400 ms: as the fight starts the value is 0 for a moment before the script sets the first colour */
        if (c != s_cand) { s_cand = c; s_cand_t = GetTickCount(); }
        if (c != s_st_on && GetTickCount() - s_cand_t >= 400) {
            s_st_on = c;
            log_line("tower: Shao Kahn %s (me %s)", c ? "blue" : "orange", me);
            if (c) { tone_at(0, 1319, 1319, 0.10f, 0.06f * vol, pan, W_SINE); tone_at(0.12f, 1760, 1760, 0.16f, 0.06f * vol, pan, W_SINE); }
            else { tone_at(0, 330, 330, 0.12f, 0.08f * vol, pan, W_REED); tone_at(0.14f, 247, 247, 0.18f, 0.08f * vol, pan, W_REED); }
            if (wrong) { tone_at(0.40f, 147, 147, 0.10f, 0.07f * vol, 0, W_SQUARE); tone_at(0.55f, 147, 147, 0.10f, 0.07f * vol, 0, W_SQUARE); }
            char m[96];
            if (s_st_told < 2) snprintf(m, sizeof m, "Shao Kahn is %s: only %s hurts him%s", c ? "blue" : "orange", c ? "Sub-Zero" : "Scorpion", wrong ? ". Tag." : ".");
            else snprintf(m, sizeof m, "%s", wrong ? (c ? "Blue, tag" : "Orange, tag") : "");
            if (m[0]) { s_st_told++; int was = speech_force(1); speak_utf8(m, 0); speech_force(was); }
            s_wrong = wrong;
        } else if (wrong != s_wrong) {
            s_wrong = wrong;                       /* tagged: a short confirm when it's the right fighter now */
            if (!wrong) { tone_at(0, 1047, 1047, 0.05f, 0.05f * vol, 0, W_SINE); tone_at(0.06f, 1568, 1568, 0.07f, 0.05f * vol, 0, W_SINE); }
        }
        return;
    }
    int on = 0;
    if (st == ST_SMOKE_RED) on = g32(op + O_POWERED) == 1 || rdf(op + O_SPEED) > 1.2f;
    else if (st == ST_CYRAX_RED) on = g32(op + O_POWERED) == 1;
    if (on != s_st_on) {
        int first = s_st_on < 0;
        s_st_on = on;
        log_line("tower: opponent state %s (speed %.2f, flag %u)", on ? "on" : "off", rdf(op + O_SPEED), g32(op + O_POWERED));
        if (first && !on) return;                  /* the fight starts normal: nothing to say */
        /* turned red: a falling alarm pair from their side; back to normal: a soft rising pair */
        if (on) { tone_at(0, 880, 880, 0.08f, 0.08f * vol, pan, W_SQUARE); tone_at(0.10f, 659, 659, 0.12f, 0.08f * vol, pan, W_SQUARE); }
        else { tone_at(0, 392, 392, 0.07f, 0.06f * vol, pan, W_SOFT); tone_at(0.08f, 523, 523, 0.10f, 0.06f * vol, pan, W_SOFT); }
        if (s_st_told < 4) {                       /* words for the first two turns, to learn the sounds */
            s_st_told++;
            int was = speech_force(1);
            if (st == ST_CYRAX_RED) speak_utf8(on ? "Cyrax is red. Don't hit him." : "Cyrax is normal. Hit him.", 0);
            else speak_utf8(on ? "Smoke turned red. Stay away." : "Smoke is back to normal.", 0);
            speech_force(was);
        }
    }
    if (on) { hum_set(SLOT_STATE, 233, 0.045f * vol, pan, W_REED); hum_trem(SLOT_STATE, 0.8f); s_st_snd = 1; }
    else state_off();
}

void light_quiet(void) { off(); state_off(); }
