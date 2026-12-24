/*
 * hangul.c — independent Korean (2-beolsik) jamo composition for libczime.
 *
 * No vendor dependency. Tables derived from Unicode and verified empirically
 * (글=U+B97C, 물=U+BB3C, 구=U+AD6C, 강=U+AC15 ...). 2-beolsik key layout
 * confirmed against multiple references.
 *
 * Syllable formula:  S = 0xAC00 + (L*21 + V)*28 + T
 *   L initial 0..18 | V medial 0..20 | T final 0..27 (0 = none)
 *
 * Composition is delete-then-retype: a keystroke that changes the pending
 * syllable emits backspace(s) for the old pending text, then the new text.
 */
#include "hangul.h"
#include <stdlib.h>
#include <string.h>

#define KEY_BACKSPACE 14
#define KEY_LSHIFT    42
#define KEY_RSHIFT    54

/* ---- compatibility jamo code points, in syllable-index order ---- */
static const unsigned L_CP[19] = {           /* 초성 ㄱㄲㄴㄷㄸㄹㅁㅂㅃㅅㅆㅇㅈㅉㅊㅋㅌㅍㅎ */
    0x3131,0x3132,0x3134,0x3137,0x3138,0x3139,0x3141,0x3142,0x3143,0x3145,
    0x3146,0x3147,0x3148,0x3149,0x314A,0x314B,0x314C,0x314D,0x314E
};
static const unsigned V_CP[21] = {           /* 중성 ㅏㅐㅑㅒㅓㅔㅕㅖㅗㅘㅙㅚㅛㅜㅝㅞㅟㅠㅡㅢㅣ */
    0x314F,0x3150,0x3151,0x3152,0x3153,0x3154,0x3155,0x3156,0x3157,0x3158,
    0x3159,0x315A,0x315B,0x315C,0x315D,0x315E,0x315F,0x3160,0x3161,0x3162,0x3163
};

/* ---- 2-beolsik key map: evdev keycode -> jamo code point ---- */
enum { KC_Q=16,KC_W,KC_E,KC_R,KC_T,KC_Y,KC_U,KC_I,KC_O,KC_P,
       KC_A=30,KC_S,KC_D,KC_F,KC_G,KC_H,KC_J,KC_K,KC_L,
       KC_Z=44,KC_X,KC_C,KC_V,KC_B,KC_N,KC_M };

static const unsigned key_base[56] = {
    [KC_Q]=0x3142,[KC_W]=0x3148,[KC_E]=0x3137,[KC_R]=0x3131,[KC_T]=0x3145,
    [KC_Y]=0x315B,[KC_U]=0x3155,[KC_I]=0x3151,[KC_O]=0x3150,[KC_P]=0x3154,
    [KC_A]=0x3141,[KC_S]=0x3134,[KC_D]=0x3147,[KC_F]=0x3139,[KC_G]=0x314E,
    [KC_H]=0x3157,[KC_J]=0x3153,[KC_K]=0x314F,[KC_L]=0x3163,
    [KC_Z]=0x314B,[KC_X]=0x314C,[KC_C]=0x314A,[KC_V]=0x314D,
    [KC_B]=0x3160,[KC_N]=0x315C,[KC_M]=0x3161
};
static const unsigned key_shift[56] = {      /* tense consonants + ㅒㅖ */
    [KC_Q]=0x3143,[KC_W]=0x3149,[KC_E]=0x3138,[KC_R]=0x3132,[KC_T]=0x3146,
    [KC_O]=0x3152,[KC_P]=0x3156
};

/* ---- compound tables (index-based) ---- */
/* 겹모음: (first V, second V) -> result V */
static const struct { int a, b, out; } vowel_combo[] = {
    {8,0,9}, {8,1,10}, {8,20,11},          /* ㅗ+ㅏ/ㅐ/ㅣ -> ㅘ/ㅙ/ㅚ */
    {13,4,14}, {13,5,15}, {13,20,16},      /* ㅜ+ㅓ/ㅔ/ㅣ -> ㅝ/ㅞ/ㅟ */
    {18,20,19}                             /* ㅡ+ㅣ -> ㅢ */
};
/* 겹받침: (first T, second T) -> result T */
static const struct { int a, b, out; } final_combo[] = {
    {1,19,3},   /* ㄱ+ㅅ -> ㄳ */
    {4,22,5},   /* ㄴ+ㅈ -> ㄵ */
    {4,27,6},   /* ㄴ+ㅎ -> ㄶ */
    {8,1,9},    /* ㄹ+ㄱ -> ㄺ */
    {8,16,10},  /* ㄹ+ㅁ -> ㄻ */
    {8,17,11},  /* ㄹ+ㅂ -> ㄼ */
    {8,19,12},  /* ㄹ+ㅅ -> ㄽ */
    {8,25,13},  /* ㄹ+ㅌ -> ㄾ */
    {8,26,14},  /* ㄹ+ㅍ -> ㄿ */
    {8,27,15},  /* ㄹ+ㅎ -> ㅀ */
    {17,19,18}  /* ㅂ+ㅅ -> ㅄ */
};
/* single-consonant batchim: cp -> T index (ㄸㅃㅉ are not batchim) */
static const struct { unsigned cp; int t; } single_batchim[] = {
    {0x3131,1},{0x3132,2},{0x3134,4},{0x3137,7},{0x3139,8},{0x3141,16},
    {0x3142,17},{0x3145,19},{0x3146,20},{0x3147,21},{0x3148,22},{0x314A,23},
    {0x314B,24},{0x314C,25},{0x314D,26},{0x314E,27}
};

/* ---- helpers ---- */
static int cp_to_L(unsigned cp){ for(int i=0;i<19;i++) if(L_CP[i]==cp) return i; return -1; }
static int cp_to_V(unsigned cp){ for(int i=0;i<21;i++) if(V_CP[i]==cp) return i; return -1; }
static int cp_to_T_single(unsigned cp){
    for(unsigned i=0;i<sizeof(single_batchim)/sizeof(single_batchim[0]);i++)
        if(single_batchim[i].cp==cp) return single_batchim[i].t;
    return -1;
}
static int is_vowel_cp(unsigned cp){ return cp>=0x314F && cp<=0x3163; }
static int is_compound_T(int t){
    static const int comp[] = {3,5,6,9,10,11,12,13,14,15,18};
    for(unsigned i=0;i<sizeof(comp)/sizeof(comp[0]);i++) if(comp[i]==t) return 1;
    return 0;
}
static int find_vowel_combo(int v1, int v2){
    for(unsigned i=0;i<sizeof(vowel_combo)/sizeof(vowel_combo[0]);i++)
        if(vowel_combo[i].a==v1 && vowel_combo[i].b==v2) return vowel_combo[i].out;
    return -1;
}
static int find_final_combo(int t1, int t2){
    for(unsigned i=0;i<sizeof(final_combo)/sizeof(final_combo[0]);i++)
        if(final_combo[i].a==t1 && final_combo[i].b==t2) return final_combo[i].out;
    return -1;
}
static int split_final_combo(int t, int *first, int *second){
    for(unsigned i=0;i<sizeof(final_combo)/sizeof(final_combo[0]);i++)
        if(final_combo[i].out==t){ *first=final_combo[i].a; *second=final_combo[i].b; return 1; }
    return 0;
}
static int split_vowel_combo(int v, int *first, int *second){
    for(unsigned i=0;i<sizeof(vowel_combo)/sizeof(vowel_combo[0]);i++)
        if(vowel_combo[i].out==v){ *first=vowel_combo[i].a; *second=vowel_combo[i].b; return 1; }
    return 0;
}

/* T (batchim) index -> L (initial) index, for moving a final consonant to
 * the next syllable. Compound batchim use the right-hand consonant; the
 * single-batchim map below covers the rest. */
static const int T_TO_L[28] = {
    0,               /* 0: none */
    0, 1, 0, 2, 2, 2, 3,   /* 1..7  ㄱ ㄲ (ㄳ) ㄴ (ㄵ) (ㄶ) ㄷ */
    5, 5, 5, 5, 5, 5, 5, 5,/* 8..15 ㄹ (ㄺ ㄻ ㄼ ㄽ ㄾ ㄿ ㅀ) */
    6, 7, 7, 9, 10, 11, 12, 14, /* 16..23 ㅁ ㅂ (ㅄ) ㅅ ㅆ ㅇ ㅈ ㅊ */
    15, 16, 17, 18         /* 24..27 ㅋ ㅌ ㅍ ㅎ */
};

/* ---- state ---- */
struct hangul_state {
    int L, V, T;        /* L,V = -1 if absent; T = 0 if none */
    int shift;
    unsigned pend[8];   /* code points currently displayed for pending syllable */
    int pend_n;
};

hangul_state_t *hangul_state_new(void){
    hangul_state_t *s = calloc(1, sizeof(*s));
    if(s){ s->L = s->V = -1; s->T = 0; }
    return s;
}
void hangul_state_free(hangul_state_t *s){ free(s); }

void hangul_reset(hangul_state_t *s){
    if(!s) return;
    s->L = s->V = -1; s->T = 0; s->pend_n = 0;
}

/* Render pending syllable -> code points. Returns count. */
static int render(hangul_state_t *s, unsigned *out){
    if(s->L < 0 && s->V < 0) return 0;
    if(s->L >= 0 && s->V < 0) { out[0] = L_CP[s->L]; return 1; }
    if(s->L >= 0 && s->V >= 0) { out[0] = 0xAC00 + (s->L*21 + s->V)*28 + s->T; return 1; }
    out[0] = V_CP[s->V]; return 1;   /* vowel without initial (edge) */
}

czime_result_t hangul_key(hangul_state_t *s, unsigned code, int pressed,
                          czime_vkey_t *out, int *n)
{
    *n = 0;

    /* shift tracking (modifier, pass through) */
    if(code == KEY_LSHIFT || code == KEY_RSHIFT){ s->shift = pressed ? 1 : 0; return 0; }
    if(!pressed) return 0;                       /* compose on key-down only */

    /* Backspace while composing: remove one jamo from the pending syllable.
     * With no pending syllable the key passes through so the app deletes a
     * committed character as a whole. */
    if(code == KEY_BACKSPACE){
        if(s->pend_n == 0) return 0;
        int old_n = s->pend_n;
        if(s->T != 0){
            int first = 0, second = 0;
            if(is_compound_T(s->T) && split_final_combo(s->T, &first, &second))
                s->T = first;                    /* 겹받침 -> 앞쪽만 남김 */
            else
                s->T = 0;
        } else if(s->V >= 0){
            int a = 0, b = 0;
            if(split_vowel_combo(s->V, &a, &b)) s->V = a;  /* 겹모음 -> 앞쪽만 */
            else s->V = -1;
        } else if(s->L >= 0){
            s->L = -1;
        }
        unsigned new_pend[8]; int new_n = render(s, new_pend);
        int idx = 0;
        for(int i = 0; i < old_n && idx < 20; i++){
            out[idx].code = KEY_BACKSPACE; out[idx].pressed = 1; out[idx].text = 0; idx++;
            out[idx].code = KEY_BACKSPACE; out[idx].pressed = 0; out[idx].text = 0; idx++;
        }
        for(int i = 0; i < new_n && idx < 23; i++){
            out[idx].code = 0; out[idx].pressed = 1; out[idx].text = new_pend[i]; idx++;
        }
        s->pend_n = new_n;
        for(int i = 0; i < new_n && i < 8; i++) s->pend[i] = new_pend[i];
        if(new_n == 0){ s->L = s->V = -1; s->T = 0; }
        *n = idx;
        return idx > 0 ? 2 : 0;
    }

    if(code >= 56){                              /* not a mapped key: commit + pass */
        s->L = s->V = -1; s->T = 0; s->pend_n = 0;
        return 0;
    }
    unsigned cp = key_base[code];
    if(s->shift && key_shift[code]) cp = key_shift[code];
    if(!cp){                                     /* non-jamo key: commit + pass through */
        s->L = s->V = -1; s->T = 0; s->pend_n = 0;
        return 0;
    }

    unsigned old_pend[8]; int old_n = s->pend_n;
    if(old_n > 8) old_n = 8;
    memcpy(old_pend, s->pend, old_n * sizeof(unsigned));

    int new_syllable = 0;

    if(is_vowel_cp(cp)){
        int vi = cp_to_V(cp);
        if(s->T != 0){
            /* Batchim splits off to lead the next syllable.
             * Compound batchim keep their left half as batchim. */
            int first = 0, second = 0, moved_L;
            if(is_compound_T(s->T) && split_final_combo(s->T, &first, &second)){
                s->T = first;
                moved_L = T_TO_L[second];
            } else {
                moved_L = T_TO_L[s->T];
                s->T = 0;
            }
            unsigned old_syll = (unsigned)(0xAC00 + (s->L*21 + s->V)*28 + s->T);
            s->L = moved_L;
            s->V = vi;
            s->T = 0;
            unsigned new_syll = (unsigned)(0xAC00 + (s->L*21 + s->V)*28);

            int idx = 0;
            for(int i = 0; i < old_n && idx < 20; i++){
                out[idx].code = KEY_BACKSPACE; out[idx].pressed = 1; out[idx].text = 0; idx++;
                out[idx].code = KEY_BACKSPACE; out[idx].pressed = 0; out[idx].text = 0; idx++;
            }
            out[idx].code = 0; out[idx].pressed = 1; out[idx].text = old_syll; idx++;
            out[idx].code = 0; out[idx].pressed = 1; out[idx].text = new_syll; idx++;
            s->pend[0] = new_syll;
            s->pend_n = 1;
            *n = idx;
            return 2;
        }
        if(s->V < 0){
            s->V = vi;                           /* medial (or vowel-first edge) */
        } else if(s->L >= 0){
            int comp = find_vowel_combo(s->V, vi);
            if(comp >= 0) s->V = comp;           /* 겹모음 */
            else { new_syllable = 1; s->L = -1; s->V = vi; s->T = 0; }
        } else { new_syllable = 1; s->V = vi; }
    } else {                                     /* consonant */
        int li = cp_to_L(cp);
        int ti = cp_to_T_single(cp);
        if(s->V < 0){
            if(s->L < 0) s->L = li;              /* new initial */
            else { new_syllable = 1; s->L = li; s->V = -1; s->T = 0; }
        } else if(s->L < 0){
            /* consonant after a lone vowel: commit it, new syllable */
            new_syllable = 1; s->L = li; s->V = -1; s->T = 0;
        } else if(ti < 0){
            /* ㄸ, ㅃ, ㅉ cannot be batchim */
            new_syllable = 1; s->L = li; s->V = -1; s->T = 0;
        } else if(s->T == 0){
            s->T = ti;                           /* batchim */
        } else if(!is_compound_T(s->T)){
            int comp = find_final_combo(s->T, ti);
            if(comp >= 0) s->T = comp;           /* 겹받침 */
            else { new_syllable = 1; s->L = li; s->V = -1; s->T = 0; }
        } else {
            new_syllable = 1; s->L = li; s->V = -1; s->T = 0;
        }
    }

    /* render new pending */
    unsigned new_pend[8]; int new_n = render(s, new_pend);

    int idx = 0;
    if(!new_syllable){
        /* delete old pending (backspace down+up per char) */
        for(int i = 0; i < old_n && idx < 22; i++){
            out[idx].code = KEY_BACKSPACE; out[idx].pressed = 1; out[idx].text = 0; idx++;
            out[idx].code = KEY_BACKSPACE; out[idx].pressed = 0; out[idx].text = 0; idx++;
        }
    }
    /* append new pending (for new_syllable the old syllable stays committed) */
    for(int i = 0; i < new_n && idx < 23; i++){
        out[idx].code = 0; out[idx].pressed = 1; out[idx].text = new_pend[i]; idx++;
    }
    *n = idx;

    s->pend_n = new_n;
    for(int i = 0; i < new_n && i < 8; i++) s->pend[i] = new_pend[i];

    return idx > 0 ? 2 : 0;
}