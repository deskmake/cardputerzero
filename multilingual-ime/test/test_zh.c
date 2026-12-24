/*
 * test_zh.c — unit tests for the Chinese pinyin->hanzi handler.
 * Simulates typing through czime_key (lang=ZH). Run:
 *   gcc -I src test/test_zh.c src/engine.c src/hangul.c src/ja.c src/zh.c -o build/test_zh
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

static void type(czime_state_t *s, const char *pinyin) {
    for (const char *p = pinyin; *p; p++) {
        int code = letter_to_code(*p);
        if (code) feed(s, code, 1);
    }
}

static void expect_cp(const char *name, const uint32_t *want, int wn) {
    int ok = (buflen == wn);
    if (ok) for (int i = 0; i < wn; i++) if (buf[i] != want[i]) { ok = 0; break; }
    printf("%-26s %s\n", name, ok ? "PASS" : "FAIL");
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

    czime_set_lang(s, CZIME_LANG_ZH); type(s, "nihao");     /* 你 好 */
    uint32_t e1[] = {0x4F60, 0x597D};
    expect_cp("nihao", e1, 2);

    czime_set_lang(s, CZIME_LANG_ZH); type(s, "shi");       /* 是 */
    uint32_t e2[] = {0x662F};
    expect_cp("shi", e2, 1);

    czime_set_lang(s, CZIME_LANG_ZH); type(s, "zhong");     /* 中 */
    uint32_t e3[] = {0x4E2D};
    expect_cp("zhong", e3, 1);

    czime_set_lang(s, CZIME_LANG_ZH); type(s, "ren");       /* 人 */
    uint32_t e4[] = {0x4EBA};
    expect_cp("ren", e4, 1);

    czime_set_lang(s, CZIME_LANG_ZH); type(s, "hao");       /* 好 */
    uint32_t e5[] = {0x597D};
    expect_cp("hao", e5, 1);

    /* segmentation across syllables: renren -> 人 人 */
    czime_set_lang(s, CZIME_LANG_ZH); type(s, "renren");
    uint32_t e6[] = {0x4EBA, 0x4EBA};
    expect_cp("renren (segmentation)", e6, 2);

    /* backspace: "ni"->你, then backspace -> buffer "n" (pending literal) */
    czime_set_lang(s, CZIME_LANG_ZH); type(s, "ni");
    feed(s, 14, 1);
    uint32_t e7[] = {'n'};
    expect_cp("ni + backspace -> n", e7, 1);

    czime_state_free(s);
    printf("\n%s (%d failures)\n", fails ? "SOME FAILED" : "ALL PASS", fails);
    return fails ? 1 : 0;
}