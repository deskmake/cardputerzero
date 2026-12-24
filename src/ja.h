#ifndef CZIME_JA_H
#define CZIME_JA_H

#include "engine.h"   /* czime_vkey_t */

/* Japanese romaji -> hiragana handler.
 *
 * Input model: a romaji buffer. Each letter key appends to the buffer; the
 * buffer is greedily converted to hiragana (longest-match rules + geminate
 * っ + sentence-final ん). Whatever romaji cannot be converted yet stays as
 * "pending" and is emitted as literal text (the preedit). Backspace removes
 * the last romaji letter and re-converts. Output uses the same
 * delete-then-retype VKey protocol as the Korean handler, so the shim can
 * treat every language identically.
 */

typedef struct ja_state ja_state_t;

ja_state_t *ja_state_new(void);
void        ja_state_free(ja_state_t *s);

/* Feed one key (evdev keycode + pressed). Composes on key-down.
 * Fills out[] (caller must provide capacity >= 48) and sets *n.
 * Returns: 0 pass-through, 1 consume, 2 replace with out[0..*n). */
czime_result_t ja_key(ja_state_t *s, unsigned code, int pressed,
                      czime_vkey_t *out, int *n);

void        ja_reset(ja_state_t *s);

#endif /* CZIME_JA_H */