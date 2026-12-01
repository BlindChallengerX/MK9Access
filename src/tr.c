/*
 * The mod's own phrases in the game's language (forum request 2026-11-30: "full Spanish, moves, attacks and the
 * mod's menus"). Everything the mod says goes through speak(), so the translation happens there, on the finished
 * English text: MK9Access\lang\<code>.tsv ("English<TAB>translation", # comments) is loaded when the game runs in
 * that language (es = user_language 5).
 *
 * A text is translated by the first of these that fits:
 *   1. the whole text is a row ("Settings closed"), also without a final "." or ":", also ignoring letter case;
 *   2. a pattern row (one that spans ". " or ", " before the text is split there, others on the pieces): %s stands for any text, %d for a number ("Wall sounds %d of 4", "%s tags in"). The text
 *      under each %s is translated again (it may be the game's own Spanish, which passes through unchanged); the
 *      translation takes the pieces in order with %s / %d, or by number with {1} {2} when the order changes;
 *   3. split at ". ", then ", ", then ": ", and each piece translated on its own (the mod joins label, value and position
 *      with commas: "Distance cue, clicks, 1 of 16").
 * Pieces with English letters that nothing matched are logged ("tr miss"), to find gaps; the game's own English
 * text (move names, which the Spanish game shows in English too) stays as it is.
 */
#include "access.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>

typedef struct { wchar_t *en, *tx; int pat, lit; } Row;
static Row *g_rows;
static int g_n, g_cap;
static int g_state;                 /* 0 not tried, 1 loaded, -1 none (English or no file) */
static INIT_ONCE g_once = INIT_ONCE_STATIC_INIT;

static int lang_tag(void) { return lang_code() == 5 ? 'e' : 0; }   /* only Spanish has a table so far */

static int cmp_rows(const void *a, const void *b) {
    const Row *x = (const Row *)a, *y = (const Row *)b;
    if (x->pat != y->pat) return x->pat - y->pat;          /* plain rows first, then patterns */
    return y->lit - x->lit;                                 /* the most literal pattern first */
}

static void add_row(wchar_t *en, wchar_t *tx) {      /* takes both strings */
    if (g_n == g_cap) {
        int nc = g_cap ? g_cap * 2 : 512;
        Row *r = (Row *)realloc(g_rows, sizeof(Row) * (size_t)nc);
        if (!r) { free(en); free(tx); return; }
        g_rows = r; g_cap = nc;
    }
    Row *r = &g_rows[g_n++];
    r->en = en; r->tx = tx;
    r->pat = wcsstr(en, L"%s") || wcsstr(en, L"%d");
    r->lit = 0;
    for (const wchar_t *p = en; *p; p++) {
        if (p[0] == L'%' && (p[1] == L's' || p[1] == L'd')) { p++; continue; }
        r->lit++;
    }
}
/* "A. B. C." -> "A." "B." "C." (copies) */
static int split_sent(const wchar_t *s, wchar_t **out, int max) {
    int n = 0;
    const wchar_t *p = s;
    while (*p && n < max) {
        const wchar_t *e = wcsstr(p, L". ");
        size_t len = e ? (size_t)(e - p) + 1 : wcslen(p);
        out[n] = (wchar_t *)malloc((len + 1) * sizeof(wchar_t));
        if (!out[n]) break;
        wmemcpy(out[n], p, len); out[n][len] = 0; n++;
        if (!e) break;
        p = e + 2;
    }
    return n;
}

static void load(void) {
    g_state = -1;
    if (!lang_tag()) return;
    wchar_t path[MAX_PATH];
    swprintf(path, MAX_PATH, L"%lslang\\es.tsv", g_mod_dir);
    FILE *f = _wfopen(path, L"rb");
    if (!f) { log_line("tr: no lang\\es.tsv, the mod speaks English"); return; }
    char line[2048];
    while (fgets(line, sizeof line, f)) {
        char *s = line;
        if (!strncmp(s, "\xEF\xBB\xBF", 3)) s += 3;
        size_t l = strlen(s);
        while (l && (s[l - 1] == '\n' || s[l - 1] == '\r')) s[--l] = 0;
        if (!*s || *s == '#') continue;
        char *tab = strchr(s, '\t');
        if (!tab || !tab[1]) continue;
        *tab = 0;
        wchar_t *en = from_utf8(s), *tx = from_utf8(tab + 1);
        if (!en || !tx) { free(en); free(tx); continue; }
        add_row(en, tx);
        /* a row of several sentences, the same number on both sides: each sentence is a row too, so it is found
         * when the mod says it on its own or joined to other text */
        if (!wcsstr(en, L"%s") && !wcsstr(en, L"%d") && wcsstr(en, L". ")) {
            wchar_t *pe[16], *pt[16]; int ne = split_sent(en, pe, 16), nt = split_sent(tx, pt, 16);
            if (ne == nt && ne > 1) for (int i = 0; i < ne; i++) { add_row(pe[i], pt[i]); pe[i] = pt[i] = NULL; }
            for (int i = 0; i < ne; i++) free(pe[i]);
            for (int i = 0; i < nt; i++) free(pt[i]);
        }
    }
    fclose(f);
    qsort(g_rows, (size_t)g_n, sizeof(Row), cmp_rows);
    g_state = 1;
    log_line("tr: %d Spanish phrases", g_n);
}

static BOOL CALLBACK once_load(PINIT_ONCE o, PVOID p, PVOID *c) { (void)o; (void)p; (void)c; load(); return TRUE; }
int tr_on(void) {
    if (!g_state) {
        if (!lang_known()) return 0;        /* before keys_init: English, decide later */
        InitOnceExecuteOnce(&g_once, once_load, NULL, NULL);
    }
    return g_state == 1;
}

/* ---------- a growing wide string ---------- */
typedef struct { wchar_t *s; size_t n, cap; } WB;
static void wb_add(WB *b, const wchar_t *s, size_t n) {
    if (b->n + n + 1 > b->cap) {
        size_t nc = (b->n + n + 1) * 2;
        wchar_t *p = (wchar_t *)realloc(b->s, nc * sizeof(wchar_t));
        if (!p) return;
        b->s = p; b->cap = nc;
    }
    wmemcpy(b->s + b->n, s, n); b->n += n; b->s[b->n] = 0;
}
static void wb_str(WB *b, const wchar_t *s) { wb_add(b, s, wcslen(s)); }
static wchar_t *wb_done(WB *b) { if (!b->s) { wchar_t *e = (wchar_t *)calloc(1, sizeof(wchar_t)); return e; } return b->s; }

static wchar_t *tr_rec(const wchar_t *s, size_t n, int depth);

/* ---------- patterns ---------- */
#define NCAP 8
typedef struct { const wchar_t *s; size_t n; int num; } Cap;
static int isnum(wchar_t c) { return c >= L'0' && c <= L'9'; }
static int pmatch(const wchar_t *p, const wchar_t *s, const wchar_t *end, Cap *caps, int nc, int *out_nc, int *budget) {
    if (--*budget < 0) return 0;
    if (!*p) { *out_nc = nc; return s == end || (s + 1 == end && *s == L'.'); }   /* a final "." may follow */
    if (p[0] == L'%' && p[1] == L's') {
        if (nc >= NCAP) return 0;
        wchar_t next = p[2];                   /* quick skip: the next literal must be there */
        for (const wchar_t *e = s + 1; e <= end; e++) {
            if (next && next != L'%' && (e == end || *e != next)) continue;
            caps[nc].s = s; caps[nc].n = (size_t)(e - s); caps[nc].num = 0;
            if (pmatch(p + 2, e, end, caps, nc + 1, out_nc, budget)) return 1;
        }
        return 0;
    }
    if (p[0] == L'%' && p[1] == L'd') {
        if (nc >= NCAP) return 0;
        const wchar_t *e = s;
        if (e < end && *e == L'-') e++;
        if (e >= end || !isnum(*e)) return 0;
        while (e < end && isnum(*e)) e++;
        if (e + 1 < end && (*e == L'.' || *e == L',') && isnum(e[1])) { e++; while (e < end && isnum(*e)) e++; }
        caps[nc].s = s; caps[nc].n = (size_t)(e - s); caps[nc].num = 1;
        return pmatch(p + 2, e, end, caps, nc + 1, out_nc, budget);
    }
    if (s >= end || *p != *s) return 0;
    return pmatch(p + 1, s + 1, end, caps, nc, out_nc, budget);
}

static wchar_t *fill(const wchar_t *tx, const Cap *caps, int nc, int depth) {
    WB b = { 0 };
    int next = 0;
    for (const wchar_t *p = tx; *p; p++) {
        int idx = -1;
        if (p[0] == L'%' && (p[1] == L's' || p[1] == L'd')) { idx = next++; p++; }
        else if (p[0] == L'{' && p[1] >= L'1' && p[1] <= L'8' && p[2] == L'}') { idx = p[1] - L'1'; p += 2; }
        if (idx < 0) { wb_add(&b, p, 1); continue; }
        if (idx >= nc) continue;
        if (caps[idx].num) {
            /* a decimal point becomes a comma in Spanish */
            for (size_t i = 0; i < caps[idx].n; i++) { wchar_t c = caps[idx].s[i] == L'.' ? L',' : caps[idx].s[i]; wb_add(&b, &c, 1); }
        } else {
            wchar_t *t = tr_rec(caps[idx].s, caps[idx].n, depth + 1);
            if (t) { wb_str(&b, t); free(t); }
        }
    }
    return wb_done(&b);
}

static const Row *exact(const wchar_t *s, size_t n, int icase) {
    for (int i = 0; i < g_n && !g_rows[i].pat; i++) {
        const wchar_t *e = g_rows[i].en;
        if (wcslen(e) != n) continue;
        if (icase ? !_wcsnicmp(e, s, n) : !wcsncmp(e, s, n)) return &g_rows[i];
    }
    return NULL;
}

static int has_latin(const wchar_t *s, size_t n) {
    int letters = 0;
    for (size_t i = 0; i < n; i++) if ((s[i] >= L'a' && s[i] <= L'z') || (s[i] >= L'A' && s[i] <= L'Z')) letters++;
    return letters >= 2;
}

/* split at sep; NULL when sep is not there */
static wchar_t *split_tr(const wchar_t *s, size_t n, const wchar_t *sep, int depth) {
    size_t sl = wcslen(sep);
    const wchar_t *end = s + n, *p = s, *hit = NULL;
    for (const wchar_t *q = s; q + sl <= end; q++) if (!wcsncmp(q, sep, sl)) { hit = q; break; }
    if (!hit) return NULL;
    WB b = { 0 };
    while (1) {
        const wchar_t *q = p, *h = NULL;
        for (; q + sl <= end; q++) if (!wcsncmp(q, sep, sl)) { h = q; break; }
        const wchar_t *pe = h ? h : end;
        /* ". " keeps its full stop with the sentence before it */
        size_t keep = (h && sep[0] == L'.') ? 1 : 0;
        wchar_t *t = tr_rec(p, (size_t)(pe - p) + keep, depth + 1);
        if (t) { wb_str(&b, t); free(t); }
        if (!h) break;
        wb_add(&b, h + keep, sl - keep);
        p = h + sl;
    }
    return wb_done(&b);
}

static wchar_t *dupn(const wchar_t *s, size_t n) {
    wchar_t *d = (wchar_t *)malloc((n + 1) * sizeof(wchar_t));
    if (d) { wmemcpy(d, s, n); d[n] = 0; }
    return d;
}

static wchar_t *tr_rec(const wchar_t *s, size_t n, int depth) {
    /* spaces around the piece stay where they are */
    size_t a = 0, z = n;
    while (a < z && s[a] == L' ') a++;
    while (z > a && s[z - 1] == L' ') z--;
    if (a > 0 || z < n) {
        WB b = { 0 };
        wb_add(&b, s, a);
        wchar_t *t = tr_rec(s + a, z - a, depth);
        if (t) { wb_str(&b, t); free(t); }
        wb_add(&b, s + z, n - z);
        return wb_done(&b);
    }
    if (!n || depth > 8 || !has_latin(s, n)) return dupn(s, n);
    const Row *r = exact(s, n, 0);
    if (r) return _wcsdup(r->tx);
    /* final "." or ":" not in the row */
    if (n > 1 && (s[n - 1] == L'.' || s[n - 1] == L':') && (r = exact(s, n - 1, 0))) {
        WB b = { 0 }; wb_str(&b, r->tx);
        size_t tl = wcslen(r->tx);
        if (!tl || r->tx[tl - 1] != s[n - 1]) wb_add(&b, s + n - 1, 1);
        return wb_done(&b);
    }
    int mark = n > 1 && (s[n - 1] == L'.' || s[n - 1] == L':');
    if ((r = exact(s, n, 1)) || (mark && (r = exact(s, n - 1, 1)))) {
        WB b = { 0 }; wb_str(&b, r->tx);
        if (b.s && b.s[0]) b.s[0] = iswupper(s[0]) ? towupper(b.s[0]) : towlower(b.s[0]);
        if (mark && wcslen(r->en) == n - 1 && (!b.n || b.s[b.n - 1] != s[n - 1])) wb_add(&b, s + n - 1, 1);
        return wb_done(&b);
    }
    /* A pattern that spans a separator is tried before the text is split there; short patterns ("%s and %s")
     * only on the pieces, or they would take a whole message apart at the wrong word. */
    static const wchar_t *const seps[3] = { L". ", L", ", L": " };
    for (int lv = 0; lv <= 3; lv++) {
        for (int i = 0; i < g_n; i++) {
            if (!g_rows[i].pat) continue;
            int lvl = 3;                                     /* the first separator the pattern spans */
            for (int k = 0; k < 3; k++) if (wcsstr(g_rows[i].en, seps[k])) { lvl = k; break; }
            if (lvl != lv) continue;
            Cap caps[NCAP]; int nc = 0, budget = 4000;
            if (pmatch(g_rows[i].en, s, s + n, caps, 0, &nc, &budget)) {
                wchar_t *t = fill(g_rows[i].tx, caps, nc, depth);
                size_t tl = t ? wcslen(t) : 0, el = wcslen(g_rows[i].en);
                int dot = s[n - 1] == L'.' && (!el || g_rows[i].en[el - 1] != L'.') &&
                          !(nc && caps[nc - 1].s + caps[nc - 1].n == s + n);   /* not inside the last piece */
                if (t && dot && (!tl || t[tl - 1] != L'.')) {
                    wchar_t *t2 = (wchar_t *)realloc(t, (tl + 2) * sizeof(wchar_t));
                    if (t2) { t = t2; t[tl] = L'.'; t[tl + 1] = 0; }
                }
                return t;
            }
        }
        if (lv < 3) { wchar_t *t = split_tr(s, n, seps[lv], depth); if (t) return t; }
    }
    char *u = NULL; wchar_t *w = dupn(s, n);
    if (w) { u = to_utf8(w); log_line("tr miss: %s", u ? u : "?"); free(u); }
    return w;
}

/* The text in the game's language, or NULL when it stays as it is (free() the result). */
wchar_t *tr_text(const wchar_t *text) {
    if (!text || !*text || !tr_on()) return NULL;
    return tr_rec(text, wcslen(text), 0);
}
