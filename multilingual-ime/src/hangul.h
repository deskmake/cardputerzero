/*
 * hangul.h — independent Korean (2-beolsik) jamo composition.
 */
#ifndef CZIME_HANGUL_H
#define CZIME_HANGUL_H

#include "engine.h"   /* czime_vkey_t, czime_result_t */

typedef struct hangul_state hangul_state_t;

hangul_state_t *hangul_state_new(void);
void            hangul_state_free(hangul_state_t *s);
void            hangul_reset(hangul_state_t *s);

/* Feed one key (evdev keycode + pressed). Composes on key-down.
 * Fills out[] (caller must provide capacity >= 24) and sets *n.
 * Returns: 0 pass-through, 1 consume, 2 replace with out[0..*n). */
czime_result_t hangul_key(hangul_state_t *s, unsigned code, int pressed,
                          czime_vkey_t *out, int *n);

#endif /* CZIME_HANGUL_H */