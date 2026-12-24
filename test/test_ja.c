/*
 * test_ja.c — unit tests for the Japanese romaji->hiragana handler.
 * Simulates typing through czime_key (lang=JA) with a text buffer, exactly
 * like test_korean.c. Run:  gcc -I src test/test_ja.c src/engine.c src/hangul.c src/ja.c -o build/test_ja
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include "../src/engine.h"

static int letter_to_code(char c) {
    switch (c) {
        case 'a': return 30; case 'b': return 48; case 'c': return 46;
        case 'd': return 32; case 'e': return 18; case 'f': return 33;
        case 'g': return 34; case 'h': return 35; case 'i': return 23;
        case 'j': return 36; case 'k': return 37; case 'l': return 38;
        case 'm': return 50; case 'n': return 49; case 'o': return 24;
        case 'p': return 25; case 'q': return 16; case 'r': return 19;
        case 's': return 31; case 't': return 20; case 'u': return 22;
        case 'v': return 47; case 'w': return 17; case 'x': return 45;
        case 'y': return 21; case 'z': return 44;
    }
    return 0;
}

static int fails = 0;
static uint32_t buf[64];
static int buflen = 0;

static void apply(czime_vkey_t *vk, int n) {
    for (int i = 0; i < n; i++) {
        if (vk[i].code == 14 && vk[i].pressed) {   /* backspace */
            if (buflen > 0) buflen--;
        } else if (vk[i].text) {
            if (buflen < 64) buf[buflen++] = (uint32_t)vk[i].text;
        }
    }
}

static void feed(czime_state_t *s, unsigned code, int pressed) {
    czime_vkey_t out[64];
    int n = 0;
    czime_result_t r = czime_key(s, code, pressed, out, &n);
    if (r == 2) apply(out, n);
}

static void type(czime_state_t *s, const char *romaji) {
    for (const char *p = romaji; *p; p++) {
        int code = letter_to_code(*p);
        if (code) feed(s, code, 1);
    }
}

static void expect_cp(const char *name, const uint32_t *want, int wn) {
    int ok = (buflen == wn);
    if (ok) for (int i = 0; i < wn; i++) if (buf[i] != want[i]) { ok = 0; break; }
    printf("%-24s %s\n", name, ok ? "PASS" : "FAIL");
    if (!ok) {
        fails++;
        printf("   got :");
        for (int i = 0; i < buflen; i++) printf(" %04X", buf[i]);
        printf("\n   want:");
        for (int i = 0; i < wn; i++) printf(" %04X", want[i]);
        printf("\n");
    }
    buflen = 0;
}

int main(void) {
    czime_state_t *s = czime_state_new();
    czime_set_lang(s, CZIME_LANG_JA);

    czime_set_lang(s, CZIME_LANG_JA); type(s, "tokyo");                       /* と + きょ */
    uint32_t e1[] = {0x3068, 0x304D, 0x3087};
    expect_cp("tokyo", e1, 3);

    czime_set_lang(s, CZIME_LANG_JA); type(s, "nihon");                       /* に ほん */
    uint32_t e2[] = {0x306B, 0x307B, 0x3093};
    expect_cp("nihon", e2, 3);

    czime_set_lang(s, CZIME_LANG_JA); type(s, "konna");                       /* こ ん な */
    uint32_t e3[] = {0x3053, 0x3093, 0x306A};
    expect_cp("konna", e3, 3);

    czime_set_lang(s, CZIME_LANG_JA); type(s, "shi");                         /* し */
    uint32_t e4[] = {0x3057};
    expect_cp("shi", e4, 1);

    czime_set_lang(s, CZIME_LANG_JA); type(s, "kka");                         /* っ か (geminate) */
    uint32_t e5[] = {0x3063, 0x304B};
    expect_cp("kka geminate", e5, 2);

    czime_set_lang(s, CZIME_LANG_JA); type(s, "san");                         /* さ ん */
    uint32_t e6[] = {0x3055, 0x3093};
    expect_cp("san", e6, 2);

    czime_set_lang(s, CZIME_LANG_JA); type(s, "arigatou");                    /* あ り が と う */
    uint32_t e7[] = {0x3042, 0x308A, 0x304C, 0x3068, 0x3046};
    expect_cp("arigatou", e7, 5);

    /* backspace un-converts: type "to" then backspace -> "t" pending */
    czime_set_lang(s, CZIME_LANG_JA); type(s, "to");
    feed(s, 14, 1);                         /* backspace */
    uint32_t e8[] = {'t'};
    expect_cp("to + backspace -> t", e8, 1);

    czime_state_free(s);
    printf("\n%s (%d failures)\n", fails ? "SOME FAILED" : "ALL PASS", fails);
    return fails ? 1 : 0;
}