/*
 * zh.c — Chinese pinyin -> hanzi handler for libczime.
 *
 * The pinyin letter buffer is segmented into syllables (greedy longest match
 * against the dictionary's syllable set, zh_dict.h) and each complete syllable
 * is converted to its most frequent hanzi. A trailing incomplete syllable stays
 * as literal pinyin (the preedit). Output uses delete-then-retype VKeys.
 *
 * Basic candidate policy: one (most frequent) hanzi per syllable. Pinyin is
 * ambiguous; candidate cycling / commit-on-space can be layered on later.
 */
#include "zh.h"
#include "zh_dict.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define KC_DEL 14
#define ZH_CAP 48

/* ---- evdev keycode -> letter (device US-layout positions) ---- */
static int code_to_letter(int code) {
    switch (code) {
        case 16: return 'q'; case 17: return 'w'; case 18: return 'e';
        case 19: return 'r'; case 20: return 't'; case 21: return 'y';
        case 22: return 'u'; case 23: return 'i'; case 24: return 'o';
        case 25: return 'p';
        case 30: return 'a'; case 31: return 's'; case 32: return 'd';
        case 33: return 'f'; case 34: return 'g'; case 35: return 'h';
        case 36: return 'j'; case 37: return 'k'; case 38: return 'l';
        case 44: return 'z'; case 45: return 'x'; case 46: return 'c';
        case 47: return 'v'; case 48: return 'b'; case 49: return 'n';
        case 50: return 'm';
        default: return 0;
    }
}

/* ---- UTF-8 helpers ---- */
static int cp_count(const char *s) {
    int n = 0;
    while (*s) { if (((unsigned char)*s & 0xC0) != 0x80) n++; s++; }
    return n;
}
/* Copy the first UTF-8 code point of `s` into comp at ci; return bytes copied. */
static size_t ap_first_cp(char *comp, size_t ci, size_t cap, const char *s) {
    size_t adv;
    if (((unsigned char)s[0] & 0x80) == 0)      adv = 1;
    else if (((unsigned char)s[0] & 0xE0) == 0xC0) adv = 2;
    else if (((unsigned char)s[0] & 0xF0) == 0xE0) adv = 3;
    else                                        adv = 4;
    if (ci + adv < cap) memcpy(comp + ci, s, adv);
    return adv;
}

/* Segment buf into syllables; each complete syllable -> most frequent hanzi.
 * Trailing incomplete pinyin is appended literally. Returns codepoint count. */
static int build_comp(const char *buf, char *comp, size_t cap) {
    size_t ci = 0, len = strlen(buf), i = 0;
    comp[0] = 0;
    while (i < len) {
        size_t best = 0;
        const char *best_hz = NULL;
        for (size_t r = 0; r < ZH_DICT_N; r++) {
            size_t kl = strlen(ZH_DICT[r].syl);
            if (kl > best && kl <= len - i &&
                strncmp(buf + i, ZH_DICT[r].syl, kl) == 0) {
                best = kl;
                best_hz = ZH_DICT[r].hanzi;
            }
        }
        if (best == 0) break;                 /* no syllable here -> pending */
        ci += ap_first_cp(comp, ci, cap, best_hz);
        i += best;
    }
    for (; i < len && ci + 1 < cap; i++) comp[ci++] = buf[i];  /* pending pinyin */
    comp[ci] = 0;
    return cp_count(comp);
}

/* ---- state ---- */
struct zh_state {
    char   buf[32];
    size_t buflen;
    int    prev_cp;
};

zh_state_t *zh_state_new(void) { return calloc(1, sizeof(zh_state_t)); }
void zh_state_free(zh_state_t *s) { free(s); }
void zh_reset(zh_state_t *s) {
    if (!s) return;
    s->buflen = 0;
    s->buf[0] = 0;
    s->prev_cp = 0;
}

static czime_result_t emit(zh_state_t *s, czime_vkey_t out[], int cap, int *n) {
    char comp[128];
    int cp = build_comp(s->buf, comp, sizeof(comp));
    int oi = 0;
    for (int b = 0; b < s->prev_cp && oi < cap; b++) {
        out[oi].code = KC_DEL; out[oi].pressed = 1; out[oi].text = 0; oi++;
    }
    const char *p = comp;
    while (*p && oi < cap) {
        uint32_t v = 0;
        const unsigned char *u = (const unsigned char *)p;
        if      ((*p & 0x80) == 0)    v = *p;
        else if ((*p & 0xE0) == 0xC0) v = ((*p & 0x1F) << 6) | (u[1] & 0x3F);
        else if ((*p & 0xF0) == 0xE0) v = ((*p & 0x0F) << 12) | ((u[1] & 0x3F) << 6) | (u[2] & 0x3F);
        else                          v = ((*p & 0x07) << 18) | ((u[1] & 0x3F) << 12) | ((u[2] & 0x3F) << 6) | (u[3] & 0x3F);
        out[oi].code = 0; out[oi].pressed = 1; out[oi].text = (int)v; oi++;
        p++;
        while ((*p & 0xC0) == 0x80) p++;
    }
    s->prev_cp = cp;
    *n = oi;
    return oi > 0 ? 2 : 1;
}

czime_result_t zh_key(zh_state_t *s, unsigned code, int pressed,
                      czime_vkey_t *out, int *n) {
    *n = 0;
    if (!s || !pressed) return 0;
    if (code == KC_DEL) {
        if (s->buflen == 0) return 0;
        s->buf[--s->buflen] = 0;
        return emit(s, out, ZH_CAP, n);
    }
    int c = code_to_letter(code);
    if (!c) { zh_reset(s); return 0; }         /* non-letter key: commit + pass */
    if (s->buflen < sizeof(s->buf) - 1) s->buf[s->buflen++] = (char)c;
    s->buf[s->buflen] = 0;
    return emit(s, out, ZH_CAP, n);
}