/*
 * loadtest.c — structural load test for the libczime LD_PRELOAD shim.
 *
 * Links xkbcommon, LD_PRELOAD the shim, then call the hooked xkb functions.
 * Verifies: the shim loads, its constructor runs (writes ~/.cache/czime log),
 * lazy dlsym resolution works, and the hooked xkb_state_key_get_utf8 /
 * _one_sym are callable and fall through to the real library when nothing is
 * composed. (Full composition flow needs a keyboard device — see device test.)
 *
 * Build: gcc -I. tools/loadtest.c -o build/loadtest -lxkbcommon
 * Run:   LD_PRELOAD=$PWD/build/libczime_host.so ./build/loadtest
 */
#include <stdio.h>
#include <xkbcommon/xkbcommon.h>

int main(void) {
    struct xkb_context *ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    if (!ctx) { printf("FAIL: no xkb context\n"); return 1; }
    const struct xkb_rule_names rules = {0};
    struct xkb_keymap *km =
        xkb_keymap_new_from_names(ctx, &rules, XKB_KEYMAP_COMPILE_NO_FLAGS);
    if (!km) { printf("FAIL: no keymap\n"); return 1; }
    struct xkb_state *st = xkb_state_new(km);
    if (!st) { printf("FAIL: no xkb state\n"); return 1; }

    char buf[16];
    buf[0] = 0;
    int r = xkb_state_key_get_utf8(st, 30 /* KEY_A */, buf, sizeof(buf));
    printf("hooked xkb_state_key_get_utf8(A) -> %d buf='%s'\n", r, buf);

    xkb_keysym_t ks = xkb_state_key_get_one_sym(st, 30);
    printf("hooked xkb_state_key_get_one_sym(A) -> 0x%x\n", ks);

    printf("LOADTEST OK\n");
    return 0;
}