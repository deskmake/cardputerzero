/*
 * engine.h — multilingual composition engine for libczime.
 *
 * The engine turns a stream of physical key events (evdev keycodes) into a
 * list of "replacement keys" the LD_PRELOAD shim injects into the app. It
 * mirrors the proven hangul-ime VKey protocol so the injection side stays
 * identical to the vendor shim that already works in ZClaw.
 *
 * Per-language behaviour:
 *   KO  Korean    jamo composition (delegates to the vendor hangul-ime engine)
 *   EN  English   pass-through
 *   JA  Japanese  romaji -> kana
 *   ZH  Chinese   pinyin -> hanzi (basic conversion, bundled dictionary)
 *
 * The user cycles the active language with the toggle key (see ime.c).
 */
#ifndef CZIME_ENGINE_H
#define CZIME_ENGINE_H

/* Supported input languages. Order defines the toggle cycle. */
typedef enum {
    CZIME_LANG_KO = 0,
    CZIME_LANG_EN = 1,
    CZIME_LANG_JA = 2,
    CZIME_LANG_ZH = 3,
    CZIME_LANG_COUNT
} czime_lang_t;

/* One replacement key — mirrors the hangul-ime VKey protocol (12 bytes):
 *   code    evdev keycode (used when text == 0)
 *   pressed 1 = key down, 0 = key up
 *   text    Unicode code point to insert, or 0 for "normal key event"
 * The consumer MUST honour KEY_BACKSPACE (14) inside a replace list, because
 * composition is delete-then-retype (e.g. ㄱ+ㅏ -> BS, BS, 가). */
typedef struct {
    unsigned code;
    int      pressed;
    unsigned text;
} czime_vkey_t;

/* Result of feeding one key:
 *   0 = pass the physical key through untouched
 *   1 = consumed (swallow the key, inject nothing)
 *   2 = replace with out[0 .. *n) */
typedef int czime_result_t;

/* Opaque engine state (composition buffers + delegated Korean engine handle). */
typedef struct czime_state czime_state_t;

czime_state_t *czime_state_new(void);
void           czime_state_free(czime_state_t *s);

/* Active language control (the toggle key cycles through enabled languages). */
void          czime_set_lang(czime_state_t *s, czime_lang_t lang);
czime_lang_t  czime_get_lang(const czime_state_t *s);

/* Enable/disable a language in the toggle cycle (settings). */
void czime_set_lang_enabled(czime_state_t *s, czime_lang_t lang, int enabled);
int  czime_get_lang_enabled(const czime_state_t *s, czime_lang_t lang);

/* Feed one key event. evdev_code is the raw keycode (NOT +8; the shim adds the
 * xkb offset when it needs an xkbcommon keysym). Fills out[] (capacity >= 8)
 * and sets *n. Returns czime_result_t. */
czime_result_t czime_key(czime_state_t *s, unsigned evdev_code, int pressed,
                         czime_vkey_t *out, int *n);

/* Name of a language (for logging / status), e.g. "ko","en","ja","zh". */
const char *czime_lang_name(czime_lang_t lang);

#endif /* CZIME_ENGINE_H */