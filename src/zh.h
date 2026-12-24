#ifndef CZIME_ZH_H
#define CZIME_ZH_H

#include "engine.h"   /* czime_vkey_t */

/* Chinese pinyin -> hanzi handler.
 *
 * The user types pinyin letters (no tones). The buffer is segmented into
 * pinyin syllables (greedy longest match against the dictionary's syllable
 * set) and each complete syllable is converted to its most frequent hanzi
 * (from the generated zh_dict.h). A trailing incomplete syllable stays as
 * literal pinyin (the preedit). Output uses the same delete-then-retype
 * VKey protocol as the other handlers.
 *
 * Note: pinyin is ambiguous (one syllable -> many hanzi); this basic handler
 * emits the single most frequent candidate per syllable. Candidate selection
 * / cycling can be layered on later.
 */

typedef struct zh_state zh_state_t;

zh_state_t *zh_state_new(void);
void        zh_state_free(zh_state_t *s);

/* Feed one key (evdev keycode + pressed). Fills out[] (capacity >= 48),
 * sets *n. Returns: 0 pass-through, 1 consume, 2 replace with out[0..*n). */
czime_result_t zh_key(zh_state_t *s, unsigned code, int pressed,
                      czime_vkey_t *out, int *n);

void        zh_reset(zh_state_t *s);

#endif /* CZIME_ZH_H */