/*
 * Fights: the opponent distance hum, health tones and the fight hotkeys.
 *
 * Game data (found by Lauta for the port's online play, docs/online/engine-map.md
 * in mk9-lauta; checked in Practice 2026-11-16):
 *   match info 0x833C6C54, one block of 0xC8C bytes per player:
 *     +0xB6C character name ("CHAR_SCORPION"), +0xDF4 the fighter object
 *   fighter object: +0x78C0 health (float, 1 full), +8 its actor
 *   actor: +0xE0 position along the fight (grows to the right of the screen),
 *          +0xE4 height (0 on the ground)
 *   game state: [0x833848D4]+4, 8 = fighting (3 main menu, 7 character select,
 *     9 game over, 11 Finish Him + fatality, 12 ladder)
 *   paused: u32 0x833DD100 is 1 while the pause menu is up (found 2026-11-16)
 * The camera keeps the fighters at most 600 apart; standing in contact is
 * about 89.
 *
 * Distance cue, chosen with F8 (saved in MK9Access\settings.txt): clicks (default since 2026-11-25), the hum, or off.
 * Sound channels, one meaning each (spatial-audio-kit rules):
 *   click rate          = distance (a parking sensor: 2.2 ticks/s far .. 11.8 touching, geometric)
 *   click pitch         = the opponent is in the air (a fourth up, with hysteresis)
 *   hum pitch and level = distance (110 Hz far .. 330 Hz touching, as SC2 Access)
 *   hum tremolo         = the opponent is in the air
 *   pan (both)          = the opponent's side (equal power, width 0.8)
 *   short note pairs    = a fighter's health passed half / a quarter
 *                         (mine fall and sit in the middle, theirs rise from their side)
 *   wooden knock pitch  = an attack's height as it lands or is blocked (low D4, mid A4, high E5, overhead a falling
 *                         sweep); bright = it landed, muffled = blocked; from the opponent's side when I touch them,
 *                         in the middle when they touch me (Alt+F8 volume or off, Ctrl+Alt+F8 learn them)
 */
#include "access.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define GAMEINFO 0x833C6C54u
#define PSTRIDE  0xC8Cu
#define P_NAME   0xB6Cu
#define P_OBJ    0xDF4u
#define O_HEALTH 0x78C0u
#define A_X      0xE0u
#define A_Z      0xE4u
#define GAMEOBJ  0x833848D4u
#define GS_PLAY  8
#define GS_FATALITY 11
#define PAUSED   0x833DD100u
#define O_ACTION 0x1D4u          /* what a fighter does, its kind in bits 8-15 (mk9-lauta fight_state.h) */
#define O_DEALT  0x3014u         /* float: the damage this fighter has dealt */
#define O_HITLVL 0x7D84u         /* the level of the last attack that touched this fighter (height_of) */

#define D_FAR   600.0f
#define D_NEAR  89.0f

/* Which fighter is the player's. Offline it is player 1. In an online session the game is started again with
 * --mk9_net_role=host|guest (mk9-lauta session.cpp; a direct test session: --mk9_net_host / --mk9_net_join): the
 * host's pad is player 1 and the guest's player 2 on both machines (netplay.h), so the guest is player 2. */
static int me_slot(void) {
    static int slot = -1;
    if (slot < 0) {
        const wchar_t *cl = GetCommandLineW();
        slot = cl && (wcsstr(cl, L"--mk9_net_role=guest") || wcsstr(cl, L"--mk9_net_join=")) ? 1 : 0;
        if (slot) log_line("fight: online guest, player 2 is mine");
    }
    return slot;
}

/* The distance cue: off, the built-in wooden clicks, the hum, or one of TBlaze's recorded ticks from MKX Access 1.1
 * (proximity.wav "tick and tone", proximity_blip.wav, proximity_wood.wav; MIT), played by the same sample-accurate
 * clicker at the same rates. Its position (2026-12-07, as MKX's "Proximity sound position"): follows the opponent
 * (default) or always in the middle. */
enum { CUE_OFF, CUE_CLICKS, CUE_HUM, CUE_TICK, CUE_BLIP, CUE_WOOD, CUE_N };
static const char *k_cue_key[CUE_N] = { "off", "clicks", "hum", "tick", "blip", "woodblock" };
static const char *k_cue_name[CUE_N] = { "off", "clicks", "hum", "tick and tone", "sonar blip", "woodblock" };
static const wchar_t *k_cue_file[CUE_N] = { NULL, NULL, NULL, L"proximity.wav", L"proximity_blip.wav", L"proximity_wood.wav" };
static int s_cue_snd[CUE_N] = { -2, -2, -2, -2, -2, -2 };
static int s_cue_center;
static int s_cue = CUE_CLICKS, s_hp_tones = 1, s_vol = 2, s_fight_speech = 0;   /* health tones: 0 off, 1 at 50/25 %, 2 also 75 % */
/* who the health tones are for, X-ray ready sounds (2026-12-07, MKX Access 1.1 has one volume per fighter):
 * 0 both fighters, 1 me only, 2 the opponent only */
static int s_hp_who;
static const char *k_who[3] = { "me and my opponent", "me only", "my opponent only" };
/* Enhanced move sound (MKX Access 1.1): a fighter spent one bar of meter at once. TBlaze's enhanced.wav, from where
 * that fighter is on screen; a volume each, 0 off, 1-4. */
static int s_enh[2] = { 2, 2 };
static int s_enh_snd = -2;
/* Ducking sounds (MKX Access 1.1): a sound when a fighter goes down into a duck and another as they stand up again,
 * from where that fighter is on screen. Packs are folders in MK9Access\sounds\Ducking sounds (duck.wav, rise.wav);
 * for both fighters / me / the opponent; order normal (low down, high up) or swapped; 0 off, 1-4. */
static int s_duck = 2, s_duck_who, s_duck_inv;
/* combo readout: the damage numbers (MKX's F10); off = hit counts and levels only */
static int s_combo_dmg = 1;
static int s_menu_snd = 1;                /* the accessibility menu's own tones */
static int s_updates;                     /* 0 install when the game closes, 1 check and tell me, 2 off */
/* Combo readout (2026-11-27, from TBlaze's MKX Access): "3 hits, 14 percent" when a combo ends; 0 off, 1 in Practice
 * (default: speech only as a learning aid), 2 in every fight. Overall volume of the mod's sounds 0-100 (0 off). */
enum { COMBO_OFF, COMBO_PRACTICE, COMBO_ALL, COMBO_N };
static int s_combo = COMBO_PRACTICE, s_master = 100;
/* X-ray ready (user request 2026-11-27, as in MKX Access): the super meter is a float 0-1 at the player's info block
 * +0xC14 (mk9-lauta engine-map; the info block is our player block +0x208, where the name sits at info +2404), so
 * GAMEINFO + p * PSTRIDE + 0xE1C; bars at 1/3, 2/3 and 1 (seen 2026-11-27: 0.333 with one bar, 1.0 with the X-ray
 * icon lit). A sound when it fills: mine bright in the middle, the opponent's lower from their side. */
#define P_METER 0xE1Cu
static int s_xray_snd = 1;               /* 0 off, 1 both fighters, 2 mine only, 3 the opponent's only */
/* character select: a fighter's look is read on F6, and (1, default) also after resting on them (menu.c) */
static int s_fdesc = 1;
static int s_xr_ready[2] = { -1, -1 };     /* by side: 0 me, 1 the opponent; -1 not known yet (no sound) */
static int s_hvol = 2;                  /* attack height sounds: 0 off, 1-4 */
/* Wall sounds (user request 2026-11-30, "like in TBlaze's MKX mod", switchable): TBlaze's own wall_loop.wav (MKX
 * Access, MIT), a steady hum from the wall's side while a fighter is near a wall, louder the closer, loudest in the
 * corner; one hum for both fighters, the one nearer a wall decides. 0 off, 1-4 its volume. */
static int s_wall = 2;
static const float k_wgain[5] = { 0, 0.25f, 0.35f, 0.5f, 0.7f };
static int s_wall_snd = -2;             /* sfx id of wall_loop.wav, -2 not loaded yet, -1 missing */
static const float k_hgain[5] = { 0, 0.5f, 0.71f, 1.0f, 1.41f };
static const float k_vol[4] = { 0.5f, 0.71f, 1.0f, 1.41f };    /* about -6, -3, 0, +3 dB */
/* Descriptions (story movies, fatalities): the recorded voice, the screen reader, or off (Alt+F12), and the
 * recorded voice's volume (Alt+Shift+F12). The clips are about -18 LUFS and the story movies' English tracks -23 to
 * -28 LUFS (measured 2026-11-25), so the voice sat 5-10 dB over the dialogue (forum report): default 3 = -6 dB. */
static int s_desc = DESC_VOICE, s_dvol = 3;
static const float k_dgain[6] = { 0, 0.25f, 0.35f, 0.5f, 0.71f, 1.0f };
static volatile int s_live;             /* both fighters in play (fight_live adds pause, port window, result menu) */
static volatile int s_hold;             /* a challenge result menu is up (fight_hold) */
static volatile int s_over;             /* the round was won ("WINS!" banner): speech is free until the next round */
static int s_air;                       /* opponent airborne, with hysteresis */

/* ---------- sound packs (as MKX Access 1.1) ----------
 * A pack is a folder in MK9Access\sounds\<kind>\ holding the kind's files; its folder name is what the menu says.
 * Attack heights: high, mid, low, overhead (.wav); the first choice is the mod's own wooden knocks (height_*.wav, with
 * their own muffled blocked sounds); a pack's blocked hit is its hit sound, quieter. Ducking: duck, rise. TBlaze's
 * packs come with the mod (MK1, Drum kit, Notes; Woodblock, MK1). Saved by name; a player can add their own. */
#define MAXPACK 16
typedef struct {
    const wchar_t *folder; const wchar_t *files[4]; int nfiles; int builtin;   /* builtin: index 0 is the mod's own */
    char name[MAXPACK][64]; wchar_t wname[MAXPACK][64]; int n, listed, cur; char want[64];
    int snd[MAXPACK][4];
} Pack;
static Pack s_pk_hit = { L"Hit sounds", { L"high", L"mid", L"low", L"overhead" }, 4, 1 };
static Pack s_pk_duck = { L"Ducking sounds", { L"duck", L"rise" }, 2, 0, .want = "Woodblock" };
static void pack_list(Pack *pk) {
    if (pk->listed) return;
    pk->listed = 1;
    if (pk->builtin) { snprintf(pk->name[0], 64, "Wooden knocks"); pk->n = 1; }
    wchar_t pat[MAX_PATH]; swprintf(pat, MAX_PATH, L"%lssounds\\%ls\\*", g_mod_dir, pk->folder);
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == L'.' || pk->n >= MAXPACK) continue;
            if (wcslen(fd.cFileName) >= 64) continue;
            wcscpy(pk->wname[pk->n], fd.cFileName);
            WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, pk->name[pk->n], 64, NULL, NULL);
            pk->n++;
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    for (int i = 0; i < MAXPACK; i++) for (int k = 0; k < 4; k++) pk->snd[i][k] = -2;
    pk->cur = 0;
    for (int i = 0; i < pk->n; i++) if (!_stricmp(pk->name[i], pk->want)) pk->cur = i;
    log_line("fight: %d %ls packs, using %s", pk->n, pk->folder, pk->n ? pk->name[pk->cur] : "none");
}
/* the sound id of file k in the pack in use; -1 missing (or the built-in pack) */
static int pack_snd(Pack *pk, int k) {
    pack_list(pk);
    int i = pk->cur;
    if (i < 0 || i >= pk->n || (pk->builtin && i == 0) || k >= pk->nfiles) return -1;
    if (pk->snd[i][k] == -2) {
        wchar_t f[MAX_PATH]; swprintf(f, MAX_PATH, L"%ls\\%ls\\%ls.wav", pk->folder, pk->wname[i], pk->files[k]);
        pk->snd[i][k] = sfx_load(f);
    }
    return pk->snd[i][k];
}
static const char *pack_name(Pack *pk) { pack_list(pk); return pk->n ? pk->name[pk->cur] : "none"; }
static int pack_step(Pack *pk, int d) {
    pack_list(pk);
    if (pk->n < 2) return 0;
    pk->cur = (pk->cur + pk->n + d) % pk->n;
    snprintf(pk->want, sizeof pk->want, "%s", pk->name[pk->cur]);
    return 1;
}

/* MK9Access\settings.txt: "distance_cue=clicks" etc. The updater overlays the zip, which has no settings file. */
static void settings_path(wchar_t *p) { swprintf(p, MAX_PATH, L"%lssettings.txt", g_mod_dir); }
static void settings_save(void) {
    const char *const *cue = k_cue_key;
    wchar_t p[MAX_PATH]; settings_path(p);
    FILE *f = _wfopen(p, L"w");
    if (!f) { log_line("fight: settings not saved"); return; }
    static const char *desc[DESC_N] = { "voice", "screen_reader", "off" };
    fprintf(f, "distance_cue=%s\ndistance_volume=%d\nhealth_tones=%d\nfight_speech=%d\nheight_sounds=%d\n"
            "descriptions=%s\ndescription_volume=%d\ncombo_readout=%d\nvolume=%d\nframe_data_auto=%d\nxray_sounds=%d\n"
            "fighter_descriptions=%d\nwall_sounds=%d\n", cue[s_cue], s_vol + 1, s_hp_tones, s_fight_speech, s_hvol, desc[s_desc],
            s_dvol, s_combo, s_master, im_fd_auto(), s_xray_snd, s_fdesc, s_wall);
    fprintf(f, "distance_position=%s\nhealth_tones_for=%d\nenhanced_mine=%d\nenhanced_opponent=%d\nhit_sound_pack=%s\n"
            "ducking_sounds=%d\nducking_sound_pack=%s\nducking_for=%d\nducking_swapped=%d\ncombo_damage=%d\n"
            "menu_sounds=%d\nupdates=%d\n", s_cue_center ? "center" : "follow", s_hp_who, s_enh[0], s_enh[1],
            pack_name(&s_pk_hit), s_duck, pack_name(&s_pk_duck), s_duck_who, s_duck_inv, s_combo_dmg, s_menu_snd, s_updates);
    fclose(f);
}
static void master_apply(void) { g_master = 1.2f * (float)s_master / 100.0f; }
static void settings_load(void) {
    static int done;
    if (done) return;
    done = 1;
    wchar_t p[MAX_PATH]; settings_path(p);
    FILE *f = _wfopen(p, L"r");
    if (!f) return;
    char line[160], v[64];
    int n;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "distance_cue=%63s", v) == 1) { s_cue = CUE_CLICKS; for (int c = 0; c < CUE_N; c++) if (!strcmp(v, k_cue_key[c])) s_cue = c; }
        else if (sscanf(line, "distance_position=%63s", v) == 1) s_cue_center = !strcmp(v, "center");
        else if (sscanf(line, "health_tones_for=%d", &n) == 1 && n >= 0 && n <= 2) s_hp_who = n;
        else if (sscanf(line, "enhanced_mine=%d", &n) == 1 && n >= 0 && n <= 4) s_enh[0] = n;
        else if (sscanf(line, "enhanced_opponent=%d", &n) == 1 && n >= 0 && n <= 4) s_enh[1] = n;
        else if (!strncmp(line, "hit_sound_pack=", 15)) { snprintf(s_pk_hit.want, 64, "%.63s", line + 15); s_pk_hit.want[strcspn(s_pk_hit.want, "\r\n")] = 0; }
        else if (!strncmp(line, "ducking_sound_pack=", 19)) { snprintf(s_pk_duck.want, 64, "%.63s", line + 19); s_pk_duck.want[strcspn(s_pk_duck.want, "\r\n")] = 0; }
        else if (sscanf(line, "ducking_sounds=%d", &n) == 1 && n >= 0 && n <= 4) s_duck = n;
        else if (sscanf(line, "ducking_for=%d", &n) == 1 && n >= 0 && n <= 2) s_duck_who = n;
        else if (sscanf(line, "ducking_swapped=%d", &n) == 1) s_duck_inv = n != 0;
        else if (sscanf(line, "combo_damage=%d", &n) == 1) s_combo_dmg = n != 0;
        else if (sscanf(line, "menu_sounds=%d", &n) == 1) s_menu_snd = n != 0;
        else if (sscanf(line, "updates=%d", &n) == 1 && n >= 0 && n <= 2) s_updates = n;
        else if (sscanf(line, "distance_volume=%d", &n) == 1 && n >= 1 && n <= 4) s_vol = n - 1;
        else if (sscanf(line, "health_tones=%d", &n) == 1) s_hp_tones = n < 0 ? 0 : n > 2 ? 2 : n;
        else if (sscanf(line, "combo_readout=%d", &n) == 1 && n >= 0 && n < COMBO_N) s_combo = n;
        else if (sscanf(line, "volume=%d", &n) == 1 && n >= 0 && n <= 200) s_master = n / 10 * 10;
        else if (sscanf(line, "frame_data_auto=%d", &n) == 1) im_fd_auto_set(n);
        else if (sscanf(line, "xray_sounds=%d", &n) == 1) s_xray_snd = n < 0 || n > 3 ? 1 : n;
        else if (sscanf(line, "fighter_descriptions=%d", &n) == 1) s_fdesc = n != 0;
        else if (sscanf(line, "fight_speech=%d", &n) == 1) s_fight_speech = n != 0;
        else if (sscanf(line, "height_sounds=%d", &n) == 1 && n >= 0 && n <= 4) s_hvol = n;
        else if (sscanf(line, "wall_sounds=%d", &n) == 1 && n >= 0 && n <= 4) s_wall = n;
        else if (sscanf(line, "descriptions=%63s", v) == 1)
            s_desc = !strcmp(v, "off") ? DESC_OFF : !strcmp(v, "screen_reader") ? DESC_READER : DESC_VOICE;
        else if (sscanf(line, "description_volume=%d", &n) == 1 && n >= 1 && n <= 5) s_dvol = n;
    }
    fclose(f);
    master_apply();
    log_line("fight: settings cue %d volume %d health tones %d fight speech %d height sounds %d descriptions %d "
             "voice %d combo %d overall %d", s_cue, s_vol + 1, s_hp_tones, s_fight_speech, s_hvol, s_desc, s_dvol,
             s_combo, s_master);
}

int desc_mode(void) { settings_load(); return s_desc; }
int menu_sounds_on(void) { settings_load(); return s_menu_snd; }
int updates_mode(void) { settings_load(); return s_updates; }
float desc_gain(void) { settings_load(); return k_dgain[s_dvol]; }

/* Alt+F12: descriptions by the recorded voice, the screen reader, or off. Alt+Shift+F12: the voice's volume. */
void desc_key(int shift) {
    settings_load();
    if (shift) {
        s_dvol = s_dvol % 5 + 1;
        speakf(1, "Description voice volume %d of 5", s_dvol);
    } else {
        s_desc = (s_desc + 1) % DESC_N;
        static const wchar_t *names[DESC_N] = { L"Descriptions: recorded voice", L"Descriptions: screen reader",
                                                L"Descriptions off" };
        speak(names[s_desc], 1);
    }
    settings_save();
}

/* Read from any thread before speaking. The pause menu, the port overlay and a challenge result speak at once,
 * without waiting for the next poll. */
static volatile int s_end;              /* a Ladder ending or the credits (fight_ending) */
static volatile DWORD s_preview_until;  /* the accessibility menu is playing a cue for the player to hear */
int fight_live(void) { return s_live && !s_hold && !s_over && !s_end && !g32(PAUSED) && !im_menu_on() && !a11y_menu_open(); }
int fight_quiet(void) { return !s_fight_speech && fight_live(); }

static void wall_quiet(void);
static void cues_off(void) { hum_set(0, 110, 0, 0, W_SOFT); hum_trem(0, 0); click_set(0, 0, 0, 700); light_quiet(); hazard_quiet(); wall_quiet(); }
static float s_hp[2] = { -1, -1 };
static int s_inplay;

typedef struct { float x, z, hp; uint32_t obj; } Fighter;

static int game_state(void) {
    uint32_t o = g32(GAMEOBJ);
    return o >= 0x30000000u && o < 0xA0000000u ? (int)g32(o + 4) : -1;
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static int valid_ptr(uint32_t a) { return a >= 0x30000000u && a < 0xA0000000u; }

/* Tag matches (Tag Ladder, Tag Team Practice, 2v2 Versus, tag tower challenges): each side has two fighters. The
 * first picked is at P_OBJ (name P_NAME), the partner at P_OBJ2 (name P_NAME2). The one on screen now is the first
 * of a two-entry list at P_ACTIVE (entries of 12 bytes: object, id, ?), which swaps at every tag (found in Tag Team
 * Practice 2026-11-30 by diffing memory across tags; the benched fighter waits with action 0x4208 off screen). Before
 * this the cues always followed the first pick, so after a tag the clicks tracked the partner waiting off screen.
 * One-on-one fights have no partner: the list's first entry is P_OBJ there too; anything odd falls back to P_OBJ. */
#define P_OBJ2   0xE00u
#define P_NAME2  0xC58u
#define P_ACTIVE 0x224u
static int active_index(int p) {
    uint32_t b = GAMEINFO + (uint32_t)p * PSTRIDE, a = g32(b + P_ACTIVE);
    return valid_ptr(a) && a != g32(b + P_OBJ) && a == g32(b + P_OBJ2) ? 1 : 0;
}
uint32_t fighter_obj(int p) {
    uint32_t b = GAMEINFO + (uint32_t)p * PSTRIDE, o = g32(b + (active_index(p) ? P_OBJ2 : P_OBJ));
    return valid_ptr(o) ? o : 0;
}
/* "CHAR_SCORPION" of the fighter on screen (or of the partner, which = 1) */
static void fighter_raw(int p, int which, char *out, size_t cap) {
    uint32_t a = GAMEINFO + (uint32_t)p * PSTRIDE + ((active_index(p) ^ which) ? P_NAME2 : P_NAME);
    size_t i = 0;
    for (; i + 1 < cap && i < 47; i++) { char c = (char)g8(a + i); if (!c || c < 32 || c > 126) break; out[i] = c; }
    out[i] = 0;
}
void fighter_key(int p, char *out, size_t cap) { fighter_raw(p, 0, out, cap); }
static int tag_match(void) { return g32(GAMEINFO + 13436u) != 0; }

static int read_fighter(int p, Fighter *f) {
    uint32_t obj = fighter_obj(p);
    if (!valid_ptr(obj)) return 0;
    uint32_t act = g32(obj + 8);
    if (!valid_ptr(act)) return 0;
    f->hp = gf(obj + O_HEALTH); f->x = gf(act + A_X); f->z = gf(act + A_Z); f->obj = obj;
    return isfinite(f->hp) && isfinite(f->x) && isfinite(f->z) && f->hp >= -0.1f && f->hp <= 1.5f;
}

/* "Sub-Zero": the game's own text for the character select key of CHAR_SUBZERO. */
static void fighter_name_of(int p, int which, char *out, size_t cap) {
    char raw[48] = "";
    fighter_raw(p, which, raw, sizeof raw);
    const char *key = !strncmp(raw, "CHAR_", 5) ? raw + 5 : raw;
    const char *t = loc_get("PlayerSelect", key);
    if (t) { text_tidy(t, out, cap); return; }
    size_t n = 0;                                      /* not in the table: Title Case the key */
    for (const char *c = key; *c && n < cap - 1; c++) out[n++] = (char)(c == key ? *c : tolower((unsigned char)*c));
    out[n] = 0;
    if (!out[0]) snprintf(out, cap, p ? "Opponent" : "You");
}
static void fighter_name(int p, char *out, size_t cap) { fighter_name_of(p, 0, out, cap); }
/* F6 in a tag match: ", partner Scorpion 88 percent" (the one waiting off screen) */
static void tag_partner_words(int p, char *out, size_t cap) {
    uint32_t b = GAMEINFO + (uint32_t)p * PSTRIDE, o = g32(b + (active_index(p) ? P_OBJ : P_OBJ2));
    out[0] = 0;
    if (!valid_ptr(o)) return;
    float hp = gf(o + O_HEALTH);
    if (!isfinite(hp) || hp < -0.1f || hp > 1.5f) return;
    char nm[48]; fighter_name_of(p, 1, nm, sizeof nm);
    snprintf(out, cap, ", partner %s %d percent", nm, (int)lroundf(clampf(hp, 0, 1) * 100));
}


/* This player's online name: the port starts a session with --mk9_online_name=<name> (session.cpp; the whole
 * argument is quoted when the name has a space), saved before that in online_name.txt beside mk9.exe. */
static void own_online_name(char *out, size_t cap) {
    out[0] = 0;
    const wchar_t *cl = GetCommandLineW(), *a = cl ? wcsstr(cl, L"--mk9_online_name=") : NULL;
    if (a) {
        int quoted = a > cl && a[-1] == L'"';
        a += wcslen(L"--mk9_online_name=");
        wchar_t w[96]; int n = 0;
        while (a[n] && n < 95 && (quoted ? a[n] != L'"' : a[n] != L' ')) { w[n] = a[n]; n++; }
        w[n] = 0;
        WideCharToMultiByte(CP_UTF8, 0, w, -1, out, (int)cap, NULL, NULL);
    }
    if (!out[0]) {
        wchar_t path[MAX_PATH];
        swprintf(path, MAX_PATH, L"%lsonline_name.txt", g_game_dir);
        FILE *f = _wfopen(path, L"rb");
        if (f) { if (!fgets(out, (int)cap, f)) out[0] = 0; fclose(f); }
        if (!strncmp(out, "\xef\xbb\xbf", 3)) memmove(out, out + 3, strlen(out + 3) + 1);
    }
    size_t n = strlen(out);
    while (n && (out[n - 1] == '\r' || out[n - 1] == '\n' || out[n - 1] == ' ')) out[--n] = 0;
}

/* The round winner as a player, for "<who> wins" (forum request 2026-11-23: a multiplayer match names the player,
 * not the character). The winner is the side with more health left when the game says WINS (a KO leaves the loser
 * at 0, a time-out goes to the one ahead). Online 1-on-1 sessions: this player's name or the rival's from the
 * session corner. Local 2-player Versus Mode: "Player 1" / "Player 2". Returns 0 to
 * keep the character's name: against the CPU (Team Ladder too), an even double KO, watching or a replay, King of the Hill. */
int fight_winner_name(char *out, size_t cap) {
    Fighter f[2];
    if (!read_fighter(0, &f[0]) || !read_fighter(1, &f[1]) || fabsf(f[0].hp - f[1].hp) < 0.001f) return 0;
    int w = f[0].hp > f[1].hp ? 0 : 1;
    const wchar_t *cl = GetCommandLineW();
    int online = cl && (wcsstr(cl, L"--mk9_net_role=host") || wcsstr(cl, L"--mk9_net_role=guest") ||
                        wcsstr(cl, L"--mk9_net_join=") || wcsstr(cl, L"--mk9_net_host="))
                 && !wcsstr(cl, L"--mk9_net_koth") && !wcsstr(cl, L"--mk9_net_replay");
    out[0] = 0;
    if (online) {
        if (w == me_slot()) own_online_name(out, cap);
        else snprintf(out, cap, "%s", im_rival_name());
        if (!out[0]) snprintf(out, cap, "Player %d", w + 1);   /* a direct test session has no names */
    } else if (menu_local_versus()) {
        snprintf(out, cap, "Player %d", w + 1);
    } else return 0;
    log_line("fight: round won by player %d (%s), health %.2f / %.2f", w + 1, out, f[0].hp, f[1].hp);
    return 1;
}

static void hp_tones(int p, float before, float after, float pan) {
    if (!s_hp_tones) return;
    /* 75 % only when chosen (MKX Access warns at 75, 50 and 25); mine fall lower and theirs climb higher as health goes */
    static const float marks[3] = { 0.5f, 0.25f, 0.75f };
    static const float mine_f[3] = { 392, 294, 494 }, theirs_f[3] = { 587, 784, 440 };
    if ((s_hp_who == 1 && p) || (s_hp_who == 2 && !p)) return;
    for (int m = 0; m < (s_hp_tones == 2 ? 3 : 2); m++) {
        if (!(before > marks[m] && after <= marks[m])) continue;
        if (p == 0) {     /* mine: falling, low, centred */
            float f = mine_f[m];
            tone_at(0, f, f, 0.12f, 0.16f, 0, W_SOFT);
            tone_at(0.15f, f * 0.75f, f * 0.75f, 0.16f, 0.16f, 0, W_SOFT);
        } else {          /* theirs: rising, higher, from their side */
            float f = theirs_f[m];
            tone_at(0, f, f, 0.10f, 0.13f, pan, W_SOFT);
            tone_at(0.13f, f * 1.335f, f * 1.335f, 0.12f, 0.13f, pan, W_SOFT);
        }
        log_line("fight: player %d health under %.0f%%", p + 1, marks[m] * 100);
    }
}

/* Attack heights, as MK1 plays them (user request 2026-11-25). Found in Practice against the dummy with Block Mode
 * Always, standing and ducking (tools/hitlevel.py, NOTES.md "Attack height sounds"): at every contact, landed or
 * blocked, the attacker's damage dealt (+0x3014) rises - MK9 chips on block, a whiff leaves it alone - and the fighter
 * touched keeps the attack's level at +0x7D84 (projectiles too). The level is a kind times 2 plus a flag bit (both
 * values of each pair were seen); the kinds, checked by what the dummy could block:
 *   0 (0, 1)    high: Front Punch, Back Punch, Uppercut, Spear, Teleport (blocked standing, pass over a ducking block)
 *   1 (2, 3)    low: Sweep, Shin Blast, Takedown, down 3, down 4 (go through a standing block)
 *   2 (5)       overhead: Blade Overhead, jump punch (go through a crouching block); also 4, Takedown's slam after
 *               its grab connects
 *   3 (6)       a throw: no sound
 *   4 (8)       unblockable: Demon Fire went through both blocks. No sound (it is not a height)
 *   5 (0xB)     mid: Front Kick, Back Kick, down 1, jump kick (blocked either way)
 *   anything else is logged, silent.
 * Blocked: the fighter touched is blocking (kind 0x0A standing, 0x09 crouching) or in its crouching block reaction
 * (0x4F). A standing block shows a hit's kind (0x46) for an instant mid-frame, so the kind is read again a few ms on. */
enum { H_HIGH, H_MID, H_LOW, H_OVER, H_N };
static int height_of(uint32_t level) {
    switch (level >> 1) {
    case 0: return H_HIGH;
    case 1: return H_LOW;
    case 2: return H_OVER;
    case 5: return H_MID;
    default: return -1;                  /* 3 throw, 4 unblockable, others unknown */
    }
}

static int s_hsnd[H_N][2];               /* [height][blocked] sound ids, loaded on first use */
static void height_load(void) {
    static int done;
    if (done) return;
    done = 1;
    static const wchar_t *names[H_N] = { L"high", L"mid", L"low", L"over" };
    for (int h = 0; h < H_N; h++)
        for (int b = 0; b < 2; b++) {
            wchar_t file[64];
            swprintf(file, 64, L"height_%ls_%ls.wav", names[h], b ? L"block" : L"hit");
            s_hsnd[h][b] = sfx_load(file);
        }
}

static void height_play(int h, int blocked, float delay, float pan, float gain) {
    int id = pack_snd(&s_pk_hit, h);
    if (id >= 0) { sfx_play(id, delay, gain * (blocked ? 0.22f : 0.45f), pan, 1.0f); return; }   /* a pack: blocked = quieter; packs are 5-8 dB over the knocks */
    height_load();
    sfx_play(s_hsnd[h][blocked], delay, gain, pan, 1.0f);
}

static float s_dealt[2];                 /* damage dealt at the last poll: mine, the opponent's */
/* known since the last pause / round: the value itself can be negative (Practice, after the dummy's health refills:
 * -0.13 rising with each hit, seen 2026-11-27), so it can't double as the "not known" mark (before, every hit after
 * a refill went unheard: no knock, no combo) */
static int s_dealt_ok[2];
static DWORD s_hcue_at[2];

static int kind_of(uint32_t obj) { return (int)(g32(obj + O_ACTION) >> 8 & 0xFF); }

/* attacker 0 = me, 1 = the opponent; pan = the opponent's side. Returns 1 when the attack was blocked. */
static int height_contact(int attacker, uint32_t touched, float pan, int *what) {
    int k1 = kind_of(touched);
    Sleep(4);
    int k = kind_of(touched);
    if (k != k1) { Sleep(6); k = kind_of(touched); }
    uint32_t level = g32(touched + O_HITLVL);
    int h = height_of(level), blocked = k == 0x0A || k == 0x09 || k == 0x4F;
    *what = h >= 0 ? h : (level >> 1) == 3 ? H_N : -1;          /* H_N: a throw */
    static const char *hn[H_N] = { "high", "mid", "low", "overhead" };
    log_line("fight: %s %s %s (level %u, kind %02x)", attacker ? "opponent" : "me", h < 0 ? "no height" : hn[h],
             blocked ? "blocked" : "landed", level, k);
    if (h < 0 || !s_hvol) return blocked;
    DWORD now = GetTickCount();
    if (now - s_hcue_at[attacker] < 70) return blocked;  /* multi-hit specials: one knock per 70 ms */
    s_hcue_at[attacker] = now;
    height_play(h, blocked, 0, attacker ? 0 : pan, k_hgain[s_hvol]);
    return blocked;
}

/* ---------- combo readout ----------
 * The combo counter's numbers are not drawn through the hooked text calls (only its "HITS" / "Damage" labels are
 * localized), so the mod counts: a landed hit while the one hit is still reeling (action kind 0x40-0x5F except 0x4F,
 * the crouching block reaction: 0x46 while hit, through a launcher's air time and the knockdown; 0x62 getting up, 0x00
 * free - measured on the Practice dummy 2026-11-27) adds to the combo; the damage is the drop in their health since
 * just before the first hit. Said when they are free again: "3 hits, 14 percent", a single hit "4 percent"; the
 * opponent's on me "Took 3 hits, 14 percent". */
typedef struct { int n; float hp0; int free_polls; DWORD hit_t; int lv[16]; } Combo;
static Combo s_cb[2];                    /* by attacker: 0 me, 1 the opponent */
static int reeling(int kind) { return kind >= 0x40 && kind < 0x60 && kind != 0x4F; }

static int combo_wanted(void) {
    return s_combo == COMBO_ALL || (s_combo == COMBO_PRACTICE && im_practice_on());
}

static void combo_hit(int a, float victim_hp_before, int what) {
    Combo *c = &s_cb[a];
    if (!c->n) c->hp0 = victim_hp_before;
    if (c->n < 16) c->lv[c->n] = what;
    c->n++; c->free_polls = 0; c->hit_t = GetTickCount();
}

static void combo_poll(const uint32_t obj[2], const float hp[2]) {
    for (int a = 0; a < 2; a++) {
        Combo *c = &s_cb[a];
        if (!c->n) continue;
        if (reeling(kind_of(obj[1 - a]))) { c->free_polls = 0; continue; }
        /* free for two polls in a row (~30 ms), and not in the instant of the hit itself: over */
        if (++c->free_polls < 2 || GetTickCount() - c->hit_t < 150) continue;
        int pct = (int)floorf((c->hp0 - hp[1 - a]) * 100.0f + 0.001f);   /* rounded down, as the game's counter */
        /* As MKX Access 1.1: in Practice my own hits name their levels ("3 hits, 14 percent, high, mid, mid", one hit
         * "mid, 7 percent"); a throw says so ("throw, 12 percent"); damage numbers can be turned off. */
        static const char *lvn[H_N + 1] = { "high", "mid", "low", "overhead", "throw" };
        /* a throw's grab and slams count as several contacts (Scorpion's: 3 throw + 2 overhead): one throw */
        int levels = !a && im_practice_on(), throw1 = c->lv[0] == H_N;
        char msg[320], dmg[32] = "";
        if (s_combo_dmg) snprintf(dmg, sizeof dmg, "%d percent", pct);
        if (throw1) snprintf(msg, sizeof msg, "%sthrow%s%s", a ? "Took a " : "", dmg[0] ? ", " : "", dmg);
        else if (c->n >= 2) snprintf(msg, sizeof msg, "%s%d hits%s%s", a ? "Took " : "", c->n, dmg[0] ? ", " : "", dmg);
        else if (levels && c->lv[0] >= 0) snprintf(msg, sizeof msg, "%s%s%s", lvn[c->lv[0]], dmg[0] ? ", " : "", dmg);
        else snprintf(msg, sizeof msg, "%s%s", a && dmg[0] ? "Took " : "", dmg);
        if (levels && c->n >= 2 && !throw1)
            for (int i = 0; i < c->n && i < 16; i++)
                if (c->lv[i] >= 0) { strncat(msg, ", ", sizeof msg - strlen(msg) - 1); strncat(msg, lvn[c->lv[i]], sizeof msg - strlen(msg) - 1); }
        log_line("fight: combo %s (%d percent)%s", msg, pct, combo_wanted() ? "" : " (readout off)");
        /* queued, not interrupting: in Practice the frame data line comes within a few ms and must not cut it off */
        if (combo_wanted() && pct > 0 && msg[0]) { int was = speech_force(1); speak_utf8(msg, 0); speech_force(was); }
        c->n = 0;
    }
}

/* Ctrl+Alt+F8: each height named, then its sound landing, then blocked */
static volatile LONG s_learning;
static DWORD WINAPI height_learn_thread(LPVOID unused) {
    (void)unused;
    speech_force(1);
    static const wchar_t *names[H_N] = { L"High", L"Mid", L"Low", L"Overhead" };
    float gain = k_hgain[s_hvol ? s_hvol : 2];
    speak(L"Attack heights. Each one landing, then blocked.", 1);
    Sleep(2600);
    for (int h = 0; h < H_N; h++) {
        speak(names[h], 1);
        Sleep(650);
        height_play(h, 0, 0, 0, gain);
        height_play(h, 1, 0.5f, 0, gain);
        Sleep(1300);
    }
    InterlockedExchange(&s_learning, 0);
    return 0;
}

/* A Challenge Tower result (Success / Failure): the game stays in the fight state with both fighters behind the
 * "Continue? Retry" menu, so the hum played under that menu (forum report 2026-11-24). Held until something loads
 * (Retry, Return To Tower: [MainMenu] LOADING), the fight state ends, or both fighters are back at full health. */
void fight_hold(void) { s_hold = 1; log_line("fight: cues held (challenge result)"); }
void fight_resume(void) { if (s_hold) log_line("fight: cues resumed"); s_hold = 0; }

/* The round is over (menu.c saw the game's "<Fighter> WINS!" banner). Both fighters stay in the fight state
 * after the last round too, under the result menu (Rematch, Change Fighter, Continue? ...), so before this the
 * winner, Flawless Victory, the koins and that menu were held back as live-fight speech (stream report
 * 2026-11-25). Cleared when the next round starts (both back at full health) or the fight state ends. */
void fight_round_over(void) { if (!s_over) log_line("fight: round over, speech on"); s_over = 1; }

/* A Ladder ending or the credits (menu.c: the game looked up their text): no distance cue until the fight state
 * ends, whatever the fighters' health does meanwhile. */
void fight_ending(const char *sec) {
    if (!s_end) {
        char a[48], b[48]; fighter_name(0, a, sizeof a); fighter_name(1, b, sizeof b);
        log_line("fight: ending or credits ([%s]), cues held (state %d, %s / %s)", sec, game_state(), a, b);
    }
    s_end = 1;
}

static float meter_of(int slot) { return gf(GAMEINFO + (uint32_t)slot * PSTRIDE + P_METER); }

/* X-ray ready: three quick rising notes. Mine bright, in the middle; the opponent's an octave lower, from their side. */
static void xray_sound_at(float d, int side, float pan) {
    float f = side ? 392 : 784, p = side ? pan : 0;
    tone_at(d + 0.00f, f, f, 0.07f, 0.12f, p, W_SOFT);
    tone_at(d + 0.07f, f * 1.5f, f * 1.5f, 0.07f, 0.12f, p, W_SOFT);
    tone_at(d + 0.14f, f * 2.0f, f * 2.0f, 0.26f, 0.12f, p, W_SOFT);
}
static void xray_sound(int side, float pan) { xray_sound_at(0, side, pan); }

static void xray_poll(int ms, float pan) {
    for (int p = 0; p < 2; p++) {
        float m = meter_of(p ? 1 - ms : ms);
        if (!isfinite(m) || m < -0.01f || m > 1.5f) continue;
        int ready = m >= 0.999f;
        if (s_xr_ready[p] < 0) s_xr_ready[p] = ready;            /* full when first seen (Practice): no sound */
        else if (ready && !s_xr_ready[p]) {
            s_xr_ready[p] = 1;
            if (s_xray_snd == 1 || s_xray_snd == 2 + p) xray_sound(p, pan);
            log_line("fight: %s X-ray ready", p ? "opponent's" : "my");
        } else if (!ready && m < 0.98f) s_xr_ready[p] = 0;          /* used (or spent on a breaker): tell again */
    }
}

/* "1 bar", "X-ray ready" for F6 */
static void meter_words(int slot, char *out, size_t cap) {
    float m = meter_of(slot);
    if (!isfinite(m) || m < 0) { out[0] = 0; return; }
    int bars = (int)floorf(m * 3.0f + 0.01f);
    if (bars >= 3) snprintf(out, cap, ", X-ray ready");
    else snprintf(out, cap, ", %d %s", bars, bars == 1 ? "bar" : "bars");
}
/* ---------- walls ----------
 * The stage's fight line (as FGConstrain in MKX): left wall point (x, y, z) at 0x833863F8, right wall point at
 * 0x83386404, found 2026-11-30 in Practice: the dummy pushed into the right wall stopped at x 1300.0, and -1300 / 1300
 * sit there with the 600 camera separation (0x833863E0) and the 2600 length (0x83386414) beside them. The line runs
 * along x (both points' y and z are 0; a fighter's A_Z is height), so a fighter's place on it is x - left wall x.
 * Walking alone toward a wall stops 600 from the opponent (the camera), not at the wall. */
#define WALL_L 0x833863F8u
#define WALL_R 0x83386404u
#define WALL_NEAR 0.15f                 /* of the stage length: the hum starts (TBlaze's MKX numbers) */
static int wall_load(void) {
    if (s_wall_snd == -2) s_wall_snd = sfx_load(L"wall_loop.wav");
    return s_wall_snd;
}
static void wall_quiet(void) { if (s_wall_snd >= 0) loop_set(s_wall_snd, 0, 0); }
/* how near the nearer fighter is to a wall: volume 0 (not near) .. 1 (at it), and the wall's side (-1 left, 1 right) */
static float wall_near(const Fighter *a, const Fighter *b, float *pan) {
    float lx = gf(WALL_L), rx = gf(WALL_R), len = rx - lx;
    if (!isfinite(len) || len < 200 || len > 20000) return 0;
    float best = 0;
    const Fighter *f[2] = { a, b };
    for (int i = 0; i < 2; i++) {
        float t = f[i]->x - lx;
        int right = t > len - t;
        float d = clampf((right ? len - t : t) / len, 0, 1);
        float v = d < WALL_NEAR ? 0.12f + 0.88f * (1 - d / WALL_NEAR) : 0;
        if (v > best) { best = v; *pan = right ? 0.9f : -0.9f; }
    }
    return best;
}
static void wall_cue(const Fighter *me, const Fighter *op) {
    if (!s_wall || wall_load() < 0) { wall_quiet(); return; }
    float pan = 0, v = me->hp > 0 && op->hp > 0 ? wall_near(me, op, &pan) : 0;   /* knocked out: the round is over */
    static int was;
    int on = v > 0;
    if (on != was) { log_line("fight: wall hum %s%s", on ? "on, " : "off", on ? (pan < 0 ? "left" : "right") : ""); was = on; }
    loop_set(s_wall_snd, v * k_wgain[s_wall], pan);
}

/* the clicker's recorded tick for the cue in use (-1: the built-in wooden one) */
static void cue_sample(void) {
    static int last = -3;
    int id = -1;
    if (k_cue_file[s_cue]) {
        if (s_cue_snd[s_cue] == -2) s_cue_snd[s_cue] = sfx_load(k_cue_file[s_cue]);
        id = s_cue_snd[s_cue];
    }
    if (id != last) { click_sample(id); last = id; }
}

/* Where a fighter is on screen, -0.9 left .. 0.9 right (TBlaze's screen_pan): the camera follows the middle of the two
 * fighters, stopping at the stage's ends, and shows about 330 to each side (MK9 keeps them at most 600 apart). */
static float screen_pan(float x, float ax, float bx) {
    const float HALF = 330.0f;
    float mid = (ax + bx) / 2, lx = gf(WALL_L), rx = gf(WALL_R);
    if (isfinite(lx) && isfinite(rx) && rx - lx > 2 * HALF && rx - lx < 20000) mid = clampf(mid, lx + HALF, rx - HALF);
    return 0.9f * clampf((x - mid) / HALF, -1, 1);
}

/* ---------- enhanced moves ----------
 * MK9's meter (P_METER, 0-1, 3 bars) drops by a bar for an enhanced special, two for a breaker, three for an X-ray. A
 * drop is summed while it lasts (a poll or two) and judged when it stops: about a third = an enhanced move. */
/* levels (measured 2026-12-07 with audiorec): ducks under the knocks, the enhanced sound a little over them */
#define DUCK_G 0.6f
#define ENH_G 0.9f
static float s_mlast[2] = { -1, -1 }, s_mtop[2];
static int s_mfall[2];
static void enh_play(float pan, float gain) {
    if (s_enh_snd == -2) s_enh_snd = sfx_load(L"enhanced.wav");
    sfx_play(s_enh_snd, 0, gain, pan, 1.0f);
}
static void enhanced_poll(int ms, const float pans[2]) {
    for (int p = 0; p < 2; p++) {
        float m = meter_of(p ? 1 - ms : ms);
        if (!isfinite(m) || m < -0.01f || m > 1.5f) { s_mlast[p] = -1; continue; }
        if (s_mlast[p] < 0) { s_mlast[p] = m; s_mfall[p] = 0; continue; }
        if (m < s_mlast[p] - 0.002f) { if (!s_mfall[p]) { s_mfall[p] = 1; s_mtop[p] = s_mlast[p]; } }
        else if (s_mfall[p]) {
            float drop = s_mtop[p] - s_mlast[p];
            s_mfall[p] = 0;
            if (drop > 0.25f && drop < 0.45f) {
                log_line("fight: %s enhanced move (meter %.2f -> %.2f)", p ? "opponent" : "my", s_mtop[p], s_mlast[p]);
                if (s_enh[p]) enh_play(pans[p], k_wgain[s_enh[p]] * ENH_G);
            } else log_line("fight: %s meter spent %.2f", p ? "opponent" : "my", drop);
        }
        s_mlast[p] = m;
    }
}

/* ---------- ducking ----------
 * A fighter's action kind (O_ACTION bits 8-15, mk9-lauta fight_state.h): 0x00 standing, 0x01 crouching, 0x0A blocking
 * standing, 0x09 blocking crouched; anything else (walking, jumping, attacks, being hit) is neither, and waits. A
 * change has to hold for two polls; a crouching attack that goes back into the duck makes no sound (as MKX). */
static int s_dk_was[2] = { -1, -1 }, s_dk_seen[2] = { -1, -1 }, s_dk_n[2];
static int duck_state(const Fighter *f) {
    if (f->z > 5) return 2;
    int k = kind_of(f->obj);
    return k == 0x01 || k == 0x09 ? 1 : k == 0x00 || k == 0x0A ? 0 : 2;
}
static void duck_play(int down, float pan, float gain) {
    int id = pack_snd(&s_pk_duck, down ^ s_duck_inv ? 0 : 1);
    sfx_play(id, 0, gain, pan, 1.0f);
}
static void duck_poll(const Fighter *f[2], const float pans[2]) {
    for (int p = 0; p < 2; p++) {
        int st = duck_state(f[p]);
        if (st != s_dk_seen[p]) { s_dk_seen[p] = st; s_dk_n[p] = 1; continue; }
        if (++s_dk_n[p] < 2 || st == 2 || st == s_dk_was[p]) continue;
        int first = s_dk_was[p] < 0;
        s_dk_was[p] = st;
        if (first || !s_duck) continue;                    /* the start of a fight: just learn it */
        if ((s_duck_who == 1 && p) || (s_duck_who == 2 && !p)) continue;
        duck_play(st == 1, pans[p], k_wgain[s_duck] * DUCK_G);
        log_line("fight: %s %s sound (pan %.2f)", p ? "opponent" : "my", st == 1 ? "duck" : "rise", pans[p]);
    }
}
static void duck_reset(void) { s_dk_was[0] = s_dk_was[1] = s_dk_seen[0] = s_dk_seen[1] = -1; }

void fight_poll(void) {
    Fighter me, op;
    /* the hum carries on through Finish Him (state 11) until the fatality starts: range matters there */
    settings_load();
    int st = game_state();
    static int last_st = -2;
    if (st != last_st) { log_line("fight: game state %d -> %d", last_st, st); last_st = st; }
    int ms = me_slot();
    int inplay = (st == GS_PLAY || (st == GS_FATALITY && fatality_finish_him())) && read_fighter(ms, &me) && read_fighter(1 - ms, &op);
    /* Story Mode loads the next fight behind its movies (state 8 with both fighters from 3 s in): no cues there */
    if (story_playing()) inplay = 0;
    if (!inplay) {
        if (s_inplay) { cues_off(); s_hp[0] = s_hp[1] = -1; log_line("fight: cues off"); }
        s_dealt_ok[0] = s_dealt_ok[1] = 0;
        s_inplay = 0;
        s_live = 0;
        s_hold = 0;
        s_over = 0;
        s_cb[0].n = s_cb[1].n = 0;
        s_xr_ready[0] = s_xr_ready[1] = -1;
        s_mlast[0] = s_mlast[1] = -1;
        duck_reset();
        if (s_end) log_line("fight: ending over");
        s_end = 0;
        return;
    }
    if (s_over && me.hp >= 0.999f && op.hp >= 0.999f) { s_over = 0; log_line("fight: next round, speech quiet"); }
    if (s_hold && me.hp >= 0.999f && op.hp >= 0.999f) fight_resume();
    if (s_hold || s_end) {
        if (s_inplay) cues_off();
        s_live = 0;
        s_hp[0] = me.hp; s_hp[1] = op.hp;
        s_dealt_ok[0] = s_dealt_ok[1] = 0;
        return;
    }
    if (!s_inplay) log_line("fight: cues on");
    /* a tag swapped a side's fighter: their health, damage dealt and any combo on them start again with the new one
     * (no false health tone from the partner's different health). "<Name> tags in" only with speech in fights on. */
    static uint32_t s_obj[2];
    uint32_t now_obj[2] = { me.obj, op.obj };
    for (int sd = 0; sd < 2; sd++) {
        if (s_inplay && s_obj[sd] && now_obj[sd] != s_obj[sd]) {
            char nm[48]; fighter_name(sd ? 1 - ms : ms, nm, sizeof nm);
            log_line("fight: tag, %s now %s", sd ? "opponent" : "me", nm);
            s_hp[sd] = -1; s_dealt_ok[sd] = 0; s_cb[1 - sd].n = 0;
            if (s_fight_speech && !im_menu_on()) speakf(0, "%s tags in", nm);   /* not over F2 or the attract demo */
        }
        s_obj[sd] = now_obj[sd];
    }
    s_inplay = 1;
    s_live = 1;
    /* paused (engine flag 0x833DD100, found 2026-11-16) or the port's overlay up: hush, keep counting */
    /* the accessibility menu too, except while it previews a cue */
    if (g32(PAUSED) || im_menu_on() || a11y_menu_open()) {
        if (GetTickCount() >= s_preview_until) cues_off();
        s_dealt_ok[0] = s_dealt_ok[1] = 0;
        s_mlast[0] = s_mlast[1] = -1;
        duck_reset();
        return;
    }
    float dx = op.x - me.x, d = fabsf(dx);
    float k = clampf((D_FAR - d) / (D_FAR - D_NEAR), 0, 1);
    /* full side as soon as they are apart (contact is 89): the side matters most up close, for cross-ups */
    float pan = 0.8f * clampf(dx / 60.0f, -1, 1);
    float cpan = s_cue_center ? 0 : pan;           /* the distance cue's own position */
    float spans[2] = { screen_pan(me.x, me.x, op.x), screen_pan(op.x, me.x, op.x) };
    if (op.z > 40) s_air = 1; else if (op.z < 25) s_air = 0;
    float vol = k_vol[s_vol];
    b2b_poll(g32(op.obj + 8), g32(op.obj + O_ACTION), me.x, vol);    /* Challenge Tower 101 only (backtoback.c) */
    if (b2b_attacker_gone()) { hum_set(0, 110, 0, 0, W_SOFT); hum_trem(0, 0); click_set(0, 0, 0, 700); }
    else if (s_cue == CUE_HUM) {
        hum_set(0, 110.0f * powf(3.0f, k), (0.035f + 0.065f * k) * vol, cpan, W_SOFT);
        hum_trem(0, s_air ? 0.6f : 0);
    } else { hum_set(0, 110, 0, 0, W_SOFT); hum_trem(0, 0); }
    if (!b2b_attacker_gone() && (s_cue == CUE_CLICKS || k_cue_file[s_cue])) {
        /* 450 ms between ticks far away down to 85 ms touching: equal steps in ratio, so each step closer is
         * heard as the same speed-up; level rises a little with it */
        cue_sample();
        float interval = 0.450f * powf(0.085f / 0.450f, k);
        click_set(1.0f / interval, (0.075f + 0.035f * k) * vol, cpan, s_air ? 935.0f : 700.0f);
    } else click_set(0, 0, 0, 700);
    wall_cue(&me, &op);
    light_poll(me.x, op.x, vol);          /* Challenge Tower "Ancestral Light" only (towerlight.c) */
    tower_state_poll(op.obj, pan, vol);
    hazard_poll(me.x, me.hp, vol);              /* Challenge Tower falling hazards (hazard.c) */   /* Challenge Tower opponent states seen only on screen (Smoke turning red) */
    uint32_t obj[2] = { me.obj, op.obj };
    for (int a = 0; a < 2; a++) {
        float dealt = gf(obj[a] + O_DEALT);
        if (!isfinite(dealt)) continue;
        /* it rises at every contact; a new round starts it again from 0 (no sound) */
        int contact = s_dealt_ok[a] && dealt > s_dealt[a] + 0.00001f;
        s_dealt[a] = dealt; s_dealt_ok[a] = 1;
        int what = -1;
        if (contact && !height_contact(a, obj[1 - a], pan, &what)) combo_hit(a, s_hp[1 - a] >= 0 ? s_hp[1 - a] : (a ? me.hp : op.hp), what);
    }
    float hp[2] = { me.hp, op.hp };
    combo_poll(obj, hp);
    xray_poll(ms, pan);
    enhanced_poll(ms, spans);
    { const Fighter *fs[2] = { &me, &op }; duck_poll(fs, spans); }
    for (int p = 0; p < 2; p++) {
        /* a new round refills health: start counting again without tones */
        if (s_hp[p] >= 0 && hp[p] < s_hp[p]) hp_tones(p, s_hp[p], hp[p], pan);
        s_hp[p] = hp[p];
    }
}

void fight_key(int vk, int shift, int ctrl) {
    Fighter me, op;
    int st = game_state();
    int ms = me_slot();
    int ok = (st == GS_PLAY || (st == GS_FATALITY && fatality_finish_him())) && read_fighter(ms, &me) && read_fighter(1 - ms, &op);
    char a[64], b[64];
    switch (vk) {
    case VK_F6:                                   /* health: mine first */
        if (!ok) { speak(L"Not in a fight", 1); return; }
        fighter_name(ms, a, sizeof a); fighter_name(1 - ms, b, sizeof b);
        { char ma[32], mb[32], pa[80] = "", pb[80] = ""; meter_words(ms, ma, sizeof ma); meter_words(1 - ms, mb, sizeof mb);
          if (tag_match()) { tag_partner_words(ms, pa, sizeof pa); tag_partner_words(1 - ms, pb, sizeof pb); }
          int hn, ht;
          if (horde_count(&hn, &ht)) { speakf(1, "%d of %d defeated. %s %d percent.", hn, ht, a, (int)lroundf(clampf(me.hp, 0, 1) * 100)); return; }
          speakf(1, "%s %d percent%s%s. %s %d percent%s%s.", a, (int)lroundf(clampf(me.hp, 0, 1) * 100), pa, ma,
                 b, (int)lroundf(clampf(op.hp, 0, 1) * 100), pb, mb); }
        break;
    /* No spoken opponent-position key: in a fight there's no time to listen to it;
     * the distance hum carries side, distance and airborne. */
    case VK_F8:                                   /* settings, saved at once */
        settings_load();
        if (GetAsyncKeyState(VK_MENU) < 0 && shift) {   /* Alt+Shift: wall sounds off, 1-4 */
            s_wall = (s_wall + 1) % 5;
            if (!s_wall) { speak(L"Wall sounds off", 1); wall_quiet(); }
            else { speakf(1, "Wall sounds %d of 4", s_wall); fset_preview(FS_WALL); }
        } else if (GetAsyncKeyState(VK_MENU) < 0) {      /* Alt: attack height sounds */
            if (ctrl) {
                if (!InterlockedExchange(&s_learning, 1)) {
                    HANDLE t = CreateThread(NULL, 0, height_learn_thread, NULL, 0, NULL);
                    if (t) CloseHandle(t); else InterlockedExchange(&s_learning, 0);
                }
                return;
            }
            s_hvol = (s_hvol + 1) % 5;
            if (!s_hvol) speak(L"Attack height sounds off", 1);
            else {
                speakf(1, "Attack height sounds %d of 4", s_hvol);
                height_play(H_MID, 0, 1.3f, 0, k_hgain[s_hvol]);   /* the new level, after the words */
            }
        } else if (shift && ctrl) {
            s_fight_speech = !s_fight_speech;
            speak(s_fight_speech ? L"Speech during fights on" : L"Speech during fights off", 1);
        } else if (ctrl) {
            s_vol = (s_vol + 1) % 4;
            speakf(1, "Distance volume %d of 4", s_vol + 1);
        } else if (shift) {
            s_hp_tones = (s_hp_tones + 1) % 3;
            speak(!s_hp_tones ? L"Health tones off" : s_hp_tones == 1 ? L"Health tones at 50 and 25 percent"
                                                                     : L"Health tones at 75, 50 and 25 percent", 1);
        } else {
            s_cue = (s_cue + 1) % CUE_N;
            if (s_cue == CUE_OFF) speak(L"Distance cue off", 1);
            else speakf(1, "Distance %s", k_cue_name[s_cue]);
        }
        settings_save();
        break;
    }
}

/* ---------- settings for the accessibility menu (a11ymenu.c) ----------
 * The same settings as the F8 / F12 chords, one value each, saved at once. */
void fset_value(int id, char *out, size_t cap) {
    settings_load();
    const char *const *cue = k_cue_name;
    static const char *hp[3] = { "off", "at 50 and 25 percent", "at 75, 50 and 25 percent" };
    static const char *combo[COMBO_N] = { "off", "in Practice", "in every fight" };
    static const char *desc[DESC_N] = { "recorded voice", "screen reader", "off" };
    switch (id) {
    case FS_CUE: snprintf(out, cap, "%s", cue[s_cue]); break;
    case FS_CUE_VOL: snprintf(out, cap, "%d of 4", s_vol + 1); break;
    case FS_HEALTH: snprintf(out, cap, "%s", hp[s_hp_tones]); break;
    case FS_XRAY: { static const char *x[4] = { "off", "mine and my opponent's", "mine only", "my opponent's only" };
                    snprintf(out, cap, "%s", x[s_xray_snd]); break; }
    case FS_FDESC: snprintf(out, cap, "%s", s_fdesc ? "on F6 and after resting on a fighter" : "on F6 only"); break;
    case FS_HEIGHT: if (s_hvol) snprintf(out, cap, "%d of 4", s_hvol); else snprintf(out, cap, "off"); break;
    case FS_COMBO: snprintf(out, cap, "%s", combo[s_combo]); break;
    case FS_SPEECH: snprintf(out, cap, "%s", s_fight_speech ? "on" : "off"); break;
    case FS_DESC: snprintf(out, cap, "%s", desc[s_desc]); break;
    case FS_DESC_VOL: snprintf(out, cap, "%d of 5", s_dvol); break;
    case FS_VOLUME: if (s_master) snprintf(out, cap, "%d percent", s_master); else snprintf(out, cap, "off"); break;
    case FS_WALL: if (s_wall) snprintf(out, cap, "%d of 4", s_wall); else snprintf(out, cap, "off"); break;
    case FS_CUE_POS: snprintf(out, cap, "%s", s_cue_center ? "always in the middle" : "follows my opponent"); break;
    case FS_HP_WHO: snprintf(out, cap, "%s", k_who[s_hp_who]); break;
    case FS_ENH_ME: case FS_ENH_OP: { int v = s_enh[id == FS_ENH_OP];
                    if (v) snprintf(out, cap, "%d of 4", v); else snprintf(out, cap, "off"); break; }
    case FS_HPACK: snprintf(out, cap, "%s", pack_name(&s_pk_hit)); break;
    case FS_DUCK: if (s_duck) snprintf(out, cap, "%d of 4", s_duck); else snprintf(out, cap, "off"); break;
    case FS_DPACK: snprintf(out, cap, "%s", pack_name(&s_pk_duck)); break;
    case FS_DUCK_WHO: snprintf(out, cap, "%s", k_who[s_duck_who]); break;
    case FS_DUCK_ORDER: snprintf(out, cap, "%s", s_duck_inv ? "high when ducking, low when standing up"
                                                            : "low when ducking, high when standing up"); break;
    case FS_COMBO_DMG: snprintf(out, cap, "%s", s_combo_dmg ? "on" : "off"); break;
    case FS_MENU_SND: snprintf(out, cap, "%s", s_menu_snd ? "on" : "off"); break;
    case FS_UPDATES: { static const char *u[3] = { "install when the game closes", "check and tell me", "off" };
                       snprintf(out, cap, "%s", u[s_updates]); break; }
    default: out[0] = 0;
    }
}

static int clamp_step(int *v, int d, int lo, int hi) {
    int n = *v + d;
    if (n < lo || n > hi) return 0;
    *v = n;
    return 1;
}

/* Left (-1) or Right (+1). Lists go round; numbers stop at their ends (returns 0 there). */
int fset_step(int id, int d) {
    settings_load();
    int ok = 1;
    switch (id) {
    case FS_CUE: s_cue = (s_cue + CUE_N + d) % CUE_N; break;
    case FS_CUE_VOL: ok = clamp_step(&s_vol, d, 0, 3); break;
    case FS_HEALTH: s_hp_tones = (s_hp_tones + 3 + d) % 3; break;
    case FS_XRAY: s_xray_snd = (s_xray_snd + 4 + d) % 4; break;
    case FS_FDESC: s_fdesc = !s_fdesc; break;
    case FS_HEIGHT: ok = clamp_step(&s_hvol, d, 0, 4); break;
    case FS_COMBO: s_combo = (s_combo + COMBO_N + d) % COMBO_N; break;
    case FS_SPEECH: s_fight_speech = !s_fight_speech; break;
    case FS_DESC: s_desc = (s_desc + DESC_N + d) % DESC_N; break;
    case FS_DESC_VOL: ok = clamp_step(&s_dvol, d, 1, 5); break;
    case FS_VOLUME: ok = clamp_step(&s_master, 10 * d, 0, 200); master_apply(); break;
    case FS_WALL: ok = clamp_step(&s_wall, d, 0, 4); if (!s_wall) wall_quiet(); break;
    case FS_CUE_POS: s_cue_center = !s_cue_center; break;
    case FS_HP_WHO: s_hp_who = (s_hp_who + 3 + d) % 3; break;
    case FS_ENH_ME: ok = clamp_step(&s_enh[0], d, 0, 4); break;
    case FS_ENH_OP: ok = clamp_step(&s_enh[1], d, 0, 4); break;
    case FS_HPACK: ok = pack_step(&s_pk_hit, d); break;
    case FS_DUCK: ok = clamp_step(&s_duck, d, 0, 4); break;
    case FS_DPACK: ok = pack_step(&s_pk_duck, d); break;
    case FS_DUCK_WHO: s_duck_who = (s_duck_who + 3 + d) % 3; break;
    case FS_DUCK_ORDER: s_duck_inv = !s_duck_inv; break;
    case FS_COMBO_DMG: s_combo_dmg = !s_combo_dmg; break;
    case FS_MENU_SND: s_menu_snd = !s_menu_snd; break;
    case FS_UPDATES: s_updates = (s_updates + 3 + d) % 3; break;
    default: return 0;
    }
    if (ok) settings_save();
    return ok;
}

static DWORD WINAPI preview_off(LPVOID unused) {
    (void)unused;
    Sleep(1350);
    if (GetTickCount() >= s_preview_until) cues_off();
    return 0;
}
static DWORD WINAPI duck_up_later(LPVOID unused) { (void)unused; Sleep(450); duck_play(0, 0, k_wgain[s_duck ? s_duck : 2] * DUCK_G); return 0; }
static DWORD WINAPI clip_off(LPVOID unused) { (void)unused; Sleep(3000); clip_stop(); return 0; }
static void detach(LPTHREAD_START_ROUTINE fn) { HANDLE t = CreateThread(NULL, 0, fn, NULL, 0, NULL); if (t) CloseHandle(t); }

/* What a setting sounds like now: the distance cue at middle distance for a second, a health tone, a knock, a bit of
 * description voice. Settings without a sound play nothing. */
void fset_preview(int id) {
    settings_load();
    float vol = k_vol[s_vol];
    switch (id) {
    case FS_CUE: case FS_CUE_VOL: case FS_CUE_POS: {
        if (s_cue == CUE_OFF) return;
        s_preview_until = GetTickCount() + 1300;
        float pp = s_cue_center ? 0 : 0.8f;              /* following: as if the opponent stood to the right */
        if (s_cue == CUE_HUM) { hum_set(0, 110.0f * powf(3.0f, 0.5f), (0.035f + 0.065f * 0.5f) * vol, pp, W_SOFT); hum_trem(0, 0); }
        else { cue_sample(); click_set(1.0f / (0.450f * powf(0.085f / 0.450f, 0.5f)), (0.075f + 0.035f * 0.5f) * vol, pp, 700); }
        detach(preview_off);
        break;
    }
    case FS_HP_WHO:                       /* mine, then the opponent's from the right, as chosen */
        if (s_hp_who != 2) { tone_at(0, 392, 392, 0.12f, 0.16f, 0, W_SOFT); tone_at(0.15f, 294, 294, 0.16f, 0.16f, 0, W_SOFT); }
        if (s_hp_who != 1) { float d0 = s_hp_who ? 0 : 0.6f;
                             tone_at(d0, 587, 587, 0.10f, 0.13f, 0.8f, W_SOFT); tone_at(d0 + 0.13f, 784, 784, 0.12f, 0.13f, 0.8f, W_SOFT); }
        break;
    case FS_ENH_ME: case FS_ENH_OP: {
        int v = s_enh[id == FS_ENH_OP];
        if (v) enh_play(id == FS_ENH_OP ? 0.8f : -0.4f, k_wgain[v] * ENH_G);
        break;
    }
    case FS_HPACK:                        /* low, mid, high, overhead: the pack's four */
        if (!s_hvol) return;
        for (int h = 0, o[4] = { H_LOW, H_MID, H_HIGH, H_OVER }; h < 4; h++) height_play(o[h], 0, 0.45f * h, 0, k_hgain[s_hvol]);
        break;
    case FS_DUCK: case FS_DPACK: case FS_DUCK_ORDER: {   /* down, then up */
        int g = s_duck ? s_duck : 2;
        if (!s_duck && id == FS_DUCK) return;
        duck_play(1, 0, k_wgain[g] * DUCK_G);
        detach(duck_up_later);
        break;
    }
    case FS_HEALTH: case FS_VOLUME:
        if (id == FS_HEALTH && !s_hp_tones) return;
        tone_at(0, 392, 392, 0.12f, 0.16f, 0, W_SOFT);
        tone_at(0.15f, 294, 294, 0.16f, 0.16f, 0, W_SOFT);
        break;
    case FS_XRAY:                         /* mine, then the opponent's from the right */
        if (s_xray_snd) { xray_sound_at(0, 0, 0); xray_sound_at(0.6f, 1, 0.8f); }
        break;
    case FS_HEIGHT:
        if (s_hvol) height_play(H_MID, 0, 0, 0, k_hgain[s_hvol]);
        break;
    case FS_WALL:                         /* the hum from the right as at the wall, for a second */
        if (!s_wall || wall_load() < 0) return;
        s_preview_until = GetTickCount() + 1300;
        loop_set(s_wall_snd, k_wgain[s_wall], 0.9f);
        detach(preview_off);
        break;
    case FS_DESC_VOL: {
        wchar_t pat[MAX_PATH], p[MAX_PATH]; WIN32_FIND_DATAW fd;
        swprintf(pat, MAX_PATH, L"%lsfatalities\\*.wav", g_mod_dir);
        HANDLE h = FindFirstFileW(pat, &fd);
        if (h == INVALID_HANDLE_VALUE) return;
        FindClose(h);
        swprintf(p, MAX_PATH, L"%lsfatalities\\%ls", g_mod_dir, fd.cFileName);
        clip_play(p, desc_gain());
        detach(clip_off);
        break;
    }
    default: break;
    }
}

/* Ctrl+Alt+F8's walk through the attack heights, for the menu's Enter */
void fset_height_learn(void) {
    if (!InterlockedExchange(&s_learning, 1)) {
        HANDLE t = CreateThread(NULL, 0, height_learn_thread, NULL, 0, NULL);
        if (t) CloseHandle(t); else InterlockedExchange(&s_learning, 0);
    }
}

void fset_save(void) { settings_load(); settings_save(); }

int fighter_desc_auto(void) { settings_load(); return s_fdesc; }
int fight_game_state(void) { return game_state(); }
