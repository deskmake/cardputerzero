/*
 * test_korean.c — unit test for the independent Korean composition engine.
 * Simulates the app's text buffer: feeds evdev key-downs, applies the
 * delete-then-retype replacement lists, and compares the resulting code
 * points against known Hangul syllables.
 *
 * Build (host, x86):  gcc -I src test/test_korean.c src/engine.c src/hangul.c -o build/test_korean
 */
#include "engine.h"
#include <stdio.h>

static czime_state_t *S;
static unsigned buf[64];
static int buflen;

/* Feed one key event into the simulated buffer. */
static void feed(unsigned code, int pressed)
{
    czime_vkey_t out[32];
    int n = 0;
    czime_result_t r = czime_key(S, code, pressed, out, &n);
    if (r == 2) {
        for (int i = 0; i < n; i++) {
            if (out[i].text) {                    /* insert code point */
                if (buflen < 64) buf[buflen++] = out[i].text;
            } else if (out[i].code == 14 && out[i].pressed == 1) {
                if (buflen > 0) buflen--;         /* backspace = one delete (on key-down) */
            }
        }
    }
    /* r==0 pass-through (shift, non-jamo): nothing added to the buffer */
}

static int check(const char *name, const unsigned *expected, int expn)
{
    if (buflen != expn) { printf("FAIL %-8s len %d != %d\n", name, buflen, expn); return 1; }
    for (int i = 0; i < expn; i++)
        if (buf[i] != expected[i]) {
            printf("FAIL %-8s [%d] U+%04X != U+%04X\n", name, i, buf[i], expected[i]);
            return 1;
        }
    printf("PASS %-8s\n", name);
    return 0;
}

static void reset(void)
{
    buflen = 0;
    czime_state_free(S);   /* fresh engine state so tests don't leak into each other */
    S = czime_state_new();
}

int main(void)
{
    int fails = 0;
    S = czime_state_new();

    /* 가  = ㄱ(R) ㅏ(K) */
    reset(); feed(19,1); feed(37,1);
    { unsigned e[] = {0xAC00}; fails += check("ga", e, 1); }

    /* 간 = ㄱ ㅏ ㄴ(S) */
    reset(); feed(19,1); feed(37,1); feed(31,1);
    { unsigned e[] = {0xAC04}; fails += check("gan", e, 1); }

    /* 강 = ㄱ ㅏ ㅇ(D) */
    reset(); feed(19,1); feed(37,1); feed(32,1);
    { unsigned e[] = {0xAC15}; fails += check("gang", e, 1); }

    /* 말 = ㅁ(A) ㅏ ㄹ(F) */
    reset(); feed(30,1); feed(37,1); feed(33,1);
    { unsigned e[] = {0xB9D0}; fails += check("mal", e, 1); }

    /* 글 = ㄱ ㅡ(M) ㄹ */
    reset(); feed(19,1); feed(50,1); feed(33,1);
    { unsigned e[] = {0xAE00}; fails += check("geul", e, 1); }

    /* 과 = ㄱ ㅗ(H) ㅏ  (겹모음 ㅘ) */
    reset(); feed(19,1); feed(35,1); feed(37,1);
    { unsigned e[] = {0xACFC}; fails += check("gwa", e, 1); }

    /* 닭 = ㄷ(E) ㅏ ㄹ ㄱ  (겹받침 ㄺ) — U+B2ED */
    reset(); feed(18,1); feed(37,1); feed(33,1); feed(19,1);
    { unsigned e[] = {0xB2ED}; fails += check("dallk", e, 1); }

    /* 한글 = ㅎ(G) ㅏ ㄴ  +  ㄱ ㅡ ㄹ  (두 음절) */
    reset(); feed(34,1); feed(37,1); feed(31,1); feed(19,1); feed(50,1); feed(33,1);
    { unsigned e[] = {0xD55C, 0xAE00}; fails += check("hangul", e, 2); }

    /* 까 = shift+ㄱ(R) -> ㄲ, ㅏ  (낱자 ㄲ) */
    reset(); feed(42,1); feed(19,1); feed(54,0); feed(37,1);
    { unsigned e[] = {0xAE4C}; fails += check("kka", e, 1); }

    /* 라라 = ㄹ ㅏ ㄹ ㅏ — 받침 ㄹ 뒤 모음이 오면 next syllable 로 이동 */
    reset(); feed(33,1); feed(37,1); feed(33,1); feed(37,1);
    { unsigned e[] = {0xB77C, 0xB77C}; fails += check("rara", e, 2); }

    /* 닭이 = ㄷ ㅏ ㄹ ㄱ + ㅣ — 겹받침 ㄺ 는 ㄹ 유지 + ㄱ 이동 -> 달기 */
    reset(); feed(18,1); feed(37,1); feed(33,1); feed(19,1); feed(38,1);
    { unsigned e[] = {0xB2EC, 0xAE30}; fails += check("dalgi", e, 2); }

    /* ㅋㅋ — 초성만 있는 상태에서 자음 연타: 영문 pass 아닌 새 음절 */
    reset(); feed(44,1); feed(44,1);
    { unsigned e[] = {0x314B, 0x314B}; fails += check("kk", e, 2); }

    /* 카 = ㅋ + ㅏ (초성 연타 후 모음) */
    reset(); feed(44,1); feed(37,1);
    { unsigned e[] = {0xCE74}; fails += check("ka", e, 1); }

    /* 스페이스는 조합을 커밋하고 상태를 리셋해야 함: 가  space  가 */
    reset(); feed(19,1); feed(37,1); feed(57,1); feed(19,1); feed(37,1);
    { unsigned e[] = {0xAC00, 0xAC00}; fails += check("space", e, 2); }

    /* ㄸ 은 받침 불가: 다 + (shift+ㄷ) -> 다ㄸ, 이어서 ㅏ -> 따 */
    reset(); feed(18,1); feed(37,1); feed(42,1); feed(18,1);
    { unsigned e[] = {0xB2E4, 0x3138}; fails += check("dd", e, 2); }
    reset(); feed(18,1); feed(37,1); feed(42,1); feed(18,1); feed(37,1);
    { unsigned e[] = {0xB2E4, 0xB530}; fails += check("dd+a", e, 2); }

    /* 자모 단위 백스페이스 (조합 중): 가 -> ㄱ -> 빈칸 */
    reset(); feed(19,1); feed(37,1);
    feed(14,1);
    { unsigned e[] = {0x3131}; fails += check("bs_g", e, 1); }
    feed(14,1);
    { fails += check("bs_empty", NULL, 0); }

    /* 한 -> 하 -> ㅎ -> 빈칸 */
    reset(); feed(34,1); feed(37,1); feed(31,1);   /* 한 */
    feed(14,1);
    { unsigned e[] = {0xD558}; fails += check("bs_han1", e, 1); }
    feed(14,1);
    { unsigned e[] = {0x314E}; fails += check("bs_han2", e, 1); }
    feed(14,1);
    { fails += check("bs_han3", NULL, 0); }

    /* 겹받침 분해: 닭 -> 달 -> 다 */
    reset(); feed(18,1); feed(37,1); feed(33,1); feed(19,1);  /* 닭 */
    feed(14,1);
    { unsigned e[] = {0xB2EC}; fails += check("bs_dalk1", e, 1); }
    feed(14,1);
    { unsigned e[] = {0xB2E4}; fails += check("bs_dalk2", e, 1); }

    /* 겹모음 분해: 과 -> 고 -> ㄱ */
    reset(); feed(19,1); feed(35,1); feed(37,1);   /* 과 */
    feed(14,1);
    { unsigned e[] = {0xACE0}; fails += check("bs_gwa1", e, 1); }
    feed(14,1);
    { unsigned e[] = {0x3131}; fails += check("bs_gwa2", e, 1); }

    /* 커밋된 글자(space 후) 뒤 백스페이스는 pass — 앱이 통째 삭제 */
    reset(); feed(19,1); feed(37,1); feed(57,1);
    {
        czime_vkey_t out[32]; int n = 0;
        czime_result_t r = czime_key(S, 14, 1, out, &n);
        if (r != 0) { printf("FAIL %-8s r=%d (want 0)\n", "bs_commit", (int)r); fails++; }
        else printf("PASS %-8s\n", "bs_commit");
    }

    /* 언어 전환 시 한글 상태 리셋: 가 -> EN -> KO -> 가 (새 음절) */
    reset(); feed(19,1); feed(37,1);
    czime_set_lang(S, CZIME_LANG_EN);
    czime_set_lang(S, CZIME_LANG_KO);
    feed(19,1); feed(37,1);
    { unsigned e[] = {0xAC00, 0xAC00}; fails += check("langsw", e, 2); }

    czime_state_free(S);
    printf(fails ? "\nFAILURES: %d\n" : "\nALL PASS\n", fails);
    return fails ? 1 : 0;
}