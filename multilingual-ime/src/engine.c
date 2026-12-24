/*
 * engine.c — multilingual composition engine for libczime (independent).
 *
 * Korean: own 2-beolsik jamo composition (hangul.c) — no vendor dependency.
 * English: pass-through. Japanese (romaji->kana) and Chinese (pinyin->hanzi):
 * handlers below.
 */
#include "engine.h"
#include "hangul.h"
#include "ja.h"
#include "zh.h"
#include <stdlib.h>
#include <string.h>

#define CZIME_BUF 32

struct czime_state {
    czime_lang_t lang;
    int          enabled[CZIME_LANG_COUNT];
    hangul_state_t *ko;          /* Korean composition */
    ja_state_t     *ja;          /* Japanese romaji -> kana */
    zh_state_t     *zh;          /* Chinese pinyin -> hanzi */
};

czime_state_t *czime_state_new(void)
{
    czime_state_t *s = calloc(1, sizeof(*s));
    if (!s) return NULL;
    s->lang = CZIME_LANG_KO;
    s->enabled[CZIME_LANG_KO] = 1;
    s->enabled[CZIME_LANG_EN] = 1;
    s->enabled[CZIME_LANG_JA] = 0;
    s->enabled[CZIME_LANG_ZH] = 0;
    s->ko = hangul_state_new();
    s->ja = ja_state_new();
    s->zh = zh_state_new();
    return s;
}

void czime_state_free(czime_state_t *s)
{
    if (!s) return;
    hangul_state_free(s->ko);
    ja_state_free(s->ja);
    zh_state_free(s->zh);
    free(s);
}

void czime_set_lang(czime_state_t *s, czime_lang_t lang)
{
    s->lang = lang;
    hangul_reset(s->ko);
    ja_reset(s->ja);
    zh_reset(s->zh);
}
czime_lang_t czime_get_lang(const czime_state_t *s) { return s->lang; }
void czime_set_lang_enabled(czime_state_t *s, czime_lang_t lang, int en) { s->enabled[lang] = en; }
int  czime_get_lang_enabled(const czime_state_t *s, czime_lang_t lang) { return s->enabled[lang]; }

const char *czime_lang_name(czime_lang_t lang)
{
    switch (lang) {
    case CZIME_LANG_KO: return "ko";
    case CZIME_LANG_EN: return "en";
    case CZIME_LANG_JA: return "ja";
    case CZIME_LANG_ZH: return "zh";
    default: return "?";
    }
}

/* Korean: delegate to the independent composition module. */
static czime_result_t key_korean(czime_state_t *s, unsigned code, int pressed,
                                 czime_vkey_t *out, int *n)
{
    if (!s->ko) return 0;
    return hangul_key(s->ko, code, pressed, out, n);
}

/* Japanese: delegate to the romaji->kana module. */
static czime_result_t key_japanese(czime_state_t *s, unsigned code, int pressed,
                                   czime_vkey_t *out, int *n)
{
    if (!s->ja) return 0;
    return ja_key(s->ja, code, pressed, out, n);
}

/* Chinese: delegate to the pinyin->hanzi module. */
static czime_result_t key_chinese(czime_state_t *s, unsigned code, int pressed,
                                  czime_vkey_t *out, int *n)
{
    if (!s->zh) return 0;
    return zh_key(s->zh, code, pressed, out, n);
}

czime_result_t czime_key(czime_state_t *s, unsigned evdev_code, int pressed,
                         czime_vkey_t *out, int *n)
{
    *n = 0;
    switch (s->lang) {
    case CZIME_LANG_KO: return key_korean(s, evdev_code, pressed, out, n);
    case CZIME_LANG_EN: return 0; /* pass-through */
    case CZIME_LANG_JA: return key_japanese(s, evdev_code, pressed, out, n);
    case CZIME_LANG_ZH: return key_chinese(s, evdev_code, pressed, out, n);
    default: return 0;
    }
}