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
#include <string.h>

#define SLOT_LIGHT 5
#define S_DATA     0x84u
#define D_SPOT     0x27Cu
#define D_SEEK     0x154u        /* 278 Seek The Warmth (found 2026-11-29) */
#define R_IN       115.0f        /* inside: comfortably within the measured 129-137 edge */
#define R_OUT      130.0f

static volatile uint32_t s_script;    /* set on the game thread by the lookup hook */
static volatile int s_qte;             /* a button-prompt challenge is running (same hook) */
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
}

/* a menu came up (tower card, main menu): whatever challenge ran is over */
void light_reset(void) { s_script = 0; s_kind = 0; s_qte = 0; }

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

void light_quiet(void) { off(); }
