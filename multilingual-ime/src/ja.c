/*
 * ja.c — Japanese romaji -> hiragana handler for libczime.
 *
 * Standalone: no external dictionary, just romaji->kana rules. The romaji
 * buffer is greedily converted (longest match); geminate consonants become
 * っ, sentence-terminal / pre-consonant n becomes ん, and any romaji that is
 * not yet a complete kana stays as literal "pending" text (the preedit).
 *
 * Output uses the same delete-then-retype VKey protocol as hangul.c.
 */
#include "ja.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define KC_DEL 14

/* ---- evdev keycode -> romaji letter (device US-layout positions) ---- */
static int code_to_romaji(int code) {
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

static int is_vowel(char c) { return c=='a'||c=='e'||c=='i'||c=='o'||c=='u'; }
static int is_cons(char c)  { return c>='a'&&c<='z' && !is_vowel(c) && c!='n' && c!='y'; }

/* ---- romaji -> hiragana rules (UTF-8) ---- */
typedef struct { const char *romaji; const char *kana; } rule_t;
static const rule_t RULES[] = {
    /* 1-letter vowels */
    {"a","あ"},{"i","い"},{"u","う"},{"e","え"},{"o","お"},
    /* 2-letter */
    {"ka","か"},{"ki","き"},{"ku","く"},{"ke","け"},{"ko","こ"},
    {"sa","さ"},{"si","し"},{"su","す"},{"se","せ"},{"so","そ"},
    {"ta","た"},{"ti","ち"},{"te","て"},{"to","と"},
    {"na","な"},{"ni","に"},{"nu","ぬ"},{"ne","ね"},{"no","の"},
    {"ha","は"},{"hi","ひ"},{"fu","ふ"},{"hu","ふ"},{"he","へ"},{"ho","ほ"},
    {"ma","ま"},{"mi","み"},{"mu","む"},{"me","め"},{"mo","も"},
    {"ya","や"},{"yu","ゆ"},{"yo","よ"},
    {"ra","ら"},{"ri","り"},{"ru","る"},{"re","れ"},{"ro","ろ"},
    {"wa","わ"},{"wo","を"},
    {"ga","が"},{"gi","ぎ"},{"gu","ぐ"},{"ge","げ"},{"go","ご"},
    {"za","ざ"},{"zu","ず"},{"ze","ぜ"},{"zo","ぞ"},
    {"da","だ"},{"de","で"},{"do","ど"},
    {"ba","ば"},{"bi","び"},{"bu","ぶ"},{"be","べ"},{"bo","ぼ"},
    {"pa","ぱ"},{"pi","ぴ"},{"pu","ぷ"},{"pe","ぺ"},{"po","ぽ"},
    {"ji","じ"},{"ja","じゃ"},{"ju","じゅ"},{"jo","じょ"},
    /* 3-letter digraphs / yōon */
    {"shi","し"},{"chi","ち"},{"tsu","つ"},
    {"sha","しゃ"},{"shu","しゅ"},{"sho","しょ"},
    {"cha","ちゃ"},{"chu","ちゅ"},{"cho","ちょ"},
    {"kya","きや"},{"kyu","きゅ"},{"kyo","きょ"},
    {"nya","にゃ"},{"nyu","にゅ"},{"nyo","にょ"},
    {"hya","ひゃ"},{"hyu","ひゅ"},{"hyo","ひょ"},
    {"mya","みゃ"},{"myu","みゅ"},{"myo","みょ"},
    {"rya","りゃ"},{"ryu","りゅ"},{"ryo","りょ"},
    {"gya","ぎゃ"},{"gyu","ぎゅ"},{"gyo","ぎょ"},
    {"bya","びゃ"},{"byu","びゅ"},{"byo","びょ"},
    {"pya","ぴゃ"},{"pyu","ぴゅ"},{"pyo","ぴょ"},
};

/* ---- UTF-8 helpers ---- */
static size_t ap_cp(char *b, size_t ci, size_t cap, uint32_t cp) {
    if (cp < 0x80)        { if (ci+1 < cap) b[ci++] = (char)cp; return 1; }
    else if (cp < 0x800)  { if (ci+2 < cap){ b[ci++]=(char)(0xC0|(cp>>6)); b[ci++]=(char)(0x80|(cp&0x3F)); } return 2; }
    else if (cp < 0x10000){ if (ci+3 < cap){ b[ci++]=(char)(0xE0|(cp>>12)); b[ci++]=(char)(0x80|((cp>>6)&0x3F)); b[ci++]=(char)(0x80|(cp&0x3F)); } return 3; }
    else                  { if (ci+4 < cap){ b[ci++]=(char)(0xF0|(cp>>18)); b[ci++]=(char)(0x80|((cp>>12)&0x3F)); b[ci++]=(char)(0x80|((cp>>6)&0x3F)); b[ci++]=(char)(0x80|(cp&0x3F)); } return 4; }
}
static size_t ap_str(char *b, size_t ci, size_t cap, const char *s) {
    size_t l = strlen(s);
    if (ci + l < cap) memcpy(b + ci, s, l);
    return l;
}
static int cp_count(const char *s) {
    int n = 0;
    while (*s) { if (((unsigned char)*s & 0xC0) != 0x80) n++; s++; }
    return n;
}
static const char *u8_next(const char *p) {
    p++;
    while ((*p & 0xC0) == 0x80) p++;
    return p;
}

/* Longest romaji match at buf[i..]; returns kana or NULL, sets *rlen. */
static const char *match_at(const char *buf, size_t i, size_t len, size_t *rlen) {
    size_t nr = sizeof(RULES) / sizeof(RULES[0]);
    for (size_t l = 4; l >= 1; l--) {
        if (i + l > len) continue;
        for (size_t r = 0; r < nr; r++) {
            if (strlen(RULES[r].romaji) == l && strncmp(buf + i, RULES[r].romaji, l) == 0) {
                *rlen = l;
                return RULES[r].kana;
            }
        }
    }
    return NULL;
}

/* Convert buf -> composition (hiragana + pending romaji). Returns codepoints. */
static int build_comp(const char *buf, char *comp, size_t cap) {
    size_t ci = 0, len = strlen(buf), i = 0;
    comp[0] = 0;
    while (i < len) {
        char c = buf[i];
        /* geminate consonant -> っ (consume one, next combines with vowel) */
        if (i + 1 < len && buf[i] == buf[i+1] && is_cons(c)) {
            ci += ap_cp(comp, ci, cap, 0x3063);  /* っ */
            i++;
            continue;
        }
        /* n -> ん only when terminal or before a non-y consonant */
        if (c == 'n') {
            size_t rl;
            const char *k = match_at(buf, i, len, &rl);
            if (k) { ci += ap_str(comp, ci, cap, k); i += rl; continue; }
            char nxt = (i + 1 < len) ? buf[i+1] : 0;
            if (nxt == 0 || (!is_vowel(nxt) && nxt != 'y')) {
                ci += ap_cp(comp, ci, cap, 0x3093);  /* ん */
                i++;
                continue;
            }
            break;  /* n + y (incomplete yōon) -> pending */
        }
        size_t rl;
        const char *k = match_at(buf, i, len, &rl);
        if (k) { ci += ap_str(comp, ci, cap, k); i += rl; continue; }
        break;  /* incomplete romaji -> pending */
    }
    for (; i < len && ci + 1 < cap; i++) comp[ci++] = buf[i];  /* pending romaji */
    comp[ci] = 0;
    return cp_count(comp);
}

/* ---- state ---- */
struct ja_state {
    char   buf[32];
    size_t buflen;
    int    prev_cp;   /* code points of the previous composition */
};

ja_state_t *ja_state_new(void) {
    ja_state_t *s = calloc(1, sizeof(*s));
    return s;
}
void ja_state_free(ja_state_t *s) { free(s); }
void ja_reset(ja_state_t *s) {
    if (!s) return;
    s->buflen = 0;
    s->buf[0] = 0;
    s->prev_cp = 0;
}

#define JA_CAP 48
/* Emit delete-then-retype for the current composition. Fills out[0..cap),
 * sets *n. Returns 2 if anything was emitted, else 1. */
static czime_result_t emit(ja_state_t *s, czime_vkey_t out[], int cap, int *n) {
    char comp[96];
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
        p = u8_next(p);
    }
    s->prev_cp = cp;
    *n = oi;
    return oi > 0 ? 2 : 1;
}

czime_result_t ja_key(ja_state_t *s, unsigned code, int pressed,
                      czime_vkey_t *out, int *n) {
    *n = 0;
    if (!s || !pressed) return 0;
    if (code == KC_DEL) {
        if (s->buflen == 0) return 0;          /* nothing buffered: app handles */
        s->buf[--s->buflen] = 0;
        return emit(s, out, JA_CAP, n);
    }
    int c = code_to_romaji(code);
    if (!c) { ja_reset(s); return 0; }         /* non-letter key: commit + pass */
    if (s->buflen < sizeof(s->buf) - 1) s->buf[s->buflen++] = (char)c;
    s->buf[s->buflen] = 0;
    return emit(s, out, JA_CAP, n);
}