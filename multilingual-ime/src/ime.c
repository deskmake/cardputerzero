/*
 * ime.c — libczime LD_PRELOAD shim for CardputerZero.
 *
 * Injects composed text (Korean jamo, Japanese kana, Chinese hanzi) into apps
 * that read keys through libinput + convert through xkbcommon (ZClaw, APPLaunch,
 * AppStore, LaunchWizard). Reimplements the proven vendor hangul-ime mechanism
 * (decoded from /usr/lib/hangul-ime/libhangul-ime.so) on top of our own engine.
 *
 * Mechanism (delete-then-retype):
 *   - libinput_get_event: pull a real keyboard event, feed it to the engine.
 *     On "replace" the engine returns a VKey list (e.g. BS,BS,가). We keep the
 *     original libinput_event object alive as `pending` and serve the VKey list
 *     one item per subsequent libinput_get_event call. The hooked getters below
 *     report the currently-served VKey, so the app sees a sequence of key
 *     events: delete the previous composition, insert the new code point.
 *   - libinput_event_destroy: the pending event is protected (app destroy calls
 *     are no-ops) because several served VKeys share that one event object.
 *   - xkb_state_key_get_utf8 / _one_sym: while a composition is pending, hand
 *     back the composed code point (UTF-8 / custom keysym 0x01000000|cp).
 *
 * Real symbols are resolved with dlsym(RTLD_NEXT, ...): no libinput/xkbcommon
 * headers or -dev packages are needed, and we never EVIOCGRAB (read-only).
 *
 * Toggle key cycles the active language through the enabled set.
 * Config: ~/.config/czime/config, re-read when the file mtime changes:
 *   start=ko|en|ja|zh            initial active language (default ko)
 *   langs=ko,en,ja,zh            languages in the toggle cycle (default ko,en)
 *   toggle=ctrl+space|shift+space (default ctrl+space)
 *   skip=<substr,...>            exe basenames excluded from composition
 *                                (default: M5CardputerZero-APPLaunch — the
 *                                launcher navigates with F/X/Z/C letter keys;
 *                                M5CardputerZero-AppStore — same F/X/Z/C nav alias)
 * Log:    ~/.cache/czime/czime.log (load + language toggles only).
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include "engine.h"

/* ---- hand-declared ABI (no -dev headers) ---- */
typedef struct libinput               libinput;
typedef struct libinput_event         libinput_event;
typedef struct libinput_event_keyboard libinput_event_keyboard;
typedef struct xkb_state              xkb_state;
typedef struct xkb_keymap             xkb_keymap;
typedef uint32_t                      xkb_keysym_t;
typedef uint32_t                      xkb_keycode_t;

enum { EV_KEYBOARD = 300 };              /* LIBINPUT_EVENT_KEYBOARD */
enum { KS_RELEASED = 0, KS_PRESSED = 1 };/* libinput_key_state */

#define KC_LCTRL 29
#define KC_RCTRL 97
#define KC_LSHIFT 42
#define KC_RSHIFT 54
#define KC_SPACE 57
#define CUSTOM_KEYSYM_BIT 0x01000000u    /* vendor's custom-keysym plane */

/* ---- resolved real symbols ---- */
static libinput_event      *(*r_get_event)(libinput *);
static void                (*r_event_destroy)(libinput_event *);
static int                 (*r_event_get_type)(libinput_event *);
static libinput_event_keyboard *(*r_get_keyboard_event)(libinput_event *);
static uint32_t            (*r_kb_get_key)(libinput_event_keyboard *);
static int                 (*r_kb_get_key_state)(libinput_event_keyboard *);
static xkb_keysym_t        (*r_xkb_one_sym)(const xkb_state *, xkb_keycode_t);
static int                 (*r_xkb_utf8)(const xkb_state *, xkb_keycode_t, char *, size_t);
static int                 (*r_xkb_syms)(const xkb_state *, xkb_keycode_t, const xkb_keysym_t **);
static uint32_t            (*r_xkb_utf32)(const xkb_state *, xkb_keycode_t);
static int                 (*r_xkb_repeats)(xkb_keymap *, xkb_keycode_t);

/* ---- process-wide state (single LD_PRELOAD instance) ---- */
#define QMAX 16
static struct {
    czime_state_t   *eng;
    czime_vkey_t     q[QMAX];     /* replacement queue for the current key */
    int              qlimit;      /* items in queue */
    int              qpos;        /* next item to serve */
    libinput_event  *pending;     /* event object being served (protected) */
    int              have_pending;/* a replacement list is being served */
    czime_vkey_t     cur;         /* VKey currently being served */
    int              ctrl;        /* Ctrl held (for the toggle) */
    int              shift;       /* Shift held (for shift+space toggle) */
    int              loaded;
    int              skip;        /* this process is excluded (pure pass-through) */
} G;

static void log_line(const char *msg) {
    const char *home = getenv("HOME");
    char dir[256], path[320], cachedir[256];
    if (!home) return;
    snprintf(cachedir, sizeof(cachedir), "%s/.cache", home);
    mkdir(cachedir, 0755);
    snprintf(dir, sizeof(dir), "%s/.cache/czime", home);
    mkdir(dir, 0755);
    snprintf(path, sizeof(path), "%s/czime.log", dir);
    FILE *f = fopen(path, "a");
    if (f) { fprintf(f, "[czime] %s\n", msg); fclose(f); }
}

static void resolve(void) {
    /* Lazy: re-resolve any symbol still NULL. At constructor time the host
     * app's libinput/xkbcommon may not be loaded yet, so dlsym(RTLD_NEXT)
     * can fail; by the first hook call they are present. */
    if (!r_get_event)          r_get_event          = (void *)dlsym(RTLD_NEXT, "libinput_get_event");
    if (!r_event_destroy)      r_event_destroy      = (void *)dlsym(RTLD_NEXT, "libinput_event_destroy");
    if (!r_event_get_type)     r_event_get_type     = (void *)dlsym(RTLD_NEXT, "libinput_event_get_type");
    if (!r_get_keyboard_event) r_get_keyboard_event = (void *)dlsym(RTLD_NEXT, "libinput_event_get_keyboard_event");
    if (!r_kb_get_key)         r_kb_get_key         = (void *)dlsym(RTLD_NEXT, "libinput_event_keyboard_get_key");
    if (!r_kb_get_key_state)   r_kb_get_key_state   = (void *)dlsym(RTLD_NEXT, "libinput_event_keyboard_get_key_state");
    if (!r_xkb_one_sym)        r_xkb_one_sym        = (void *)dlsym(RTLD_NEXT, "xkb_state_key_get_one_sym");
    if (!r_xkb_utf8)           r_xkb_utf8           = (void *)dlsym(RTLD_NEXT, "xkb_state_key_get_utf8");
    if (!r_xkb_syms)           r_xkb_syms           = (void *)dlsym(RTLD_NEXT, "xkb_state_key_get_syms");
    if (!r_xkb_utf32)          r_xkb_utf32          = (void *)dlsym(RTLD_NEXT, "xkb_state_key_get_utf32");
    if (!r_xkb_repeats)        r_xkb_repeats        = (void *)dlsym(RTLD_NEXT, "xkb_keymap_key_repeats");
}

/* ---- config (~/.config/czime/config) ----
 * Re-read when the file mtime changes so edits apply without a restart. */
typedef struct {
    czime_lang_t start;
    int          enabled[CZIME_LANG_COUNT];
    int          shift_space;   /* 0 = ctrl+space, 1 = shift+space */
    char         skip[200];     /* comma list; substring of exe basename */
    long         mtime;
    int          loaded;
} czime_cfg_t;

#define CZIME_SKIP_DEFAULT "M5CardputerZero-APPLaunch,M5CardputerZero-AppStore"

static czime_cfg_t CFG = {
    .start = CZIME_LANG_KO,
    .enabled = {1, 1, 0, 0},   /* ko, en enabled by default */
    .skip = CZIME_SKIP_DEFAULT,
};

/* Is this process's executable on the skip list? (pure pass-through) */
static int exe_on_skip_list(void) {
    char exe[512];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    if (n <= 0) return 0;
    exe[n] = 0;
    const char *base = strrchr(exe, '/');
    base = base ? base + 1 : exe;
    char list[200];
    snprintf(list, sizeof(list), "%s", CFG.skip);
    char *tok = strtok(list, ",");
    while (tok) {
        while (*tok == ' ') tok++;
        if (*tok && strstr(base, tok)) return 1;
        tok = strtok(NULL, ",");
    }
    return 0;
}

static czime_lang_t lang_from_str(const char *v, czime_lang_t dflt) {
    if (!strcmp(v, "en")) return CZIME_LANG_EN;
    if (!strcmp(v, "ja")) return CZIME_LANG_JA;
    if (!strcmp(v, "zh")) return CZIME_LANG_ZH;
    if (!strcmp(v, "ko")) return CZIME_LANG_KO;
    return dflt;
}

static void apply_config(void) {
    if (!G.eng) return;
    for (int i = 0; i < CZIME_LANG_COUNT; i++)
        czime_set_lang_enabled(G.eng, i, CFG.enabled[i]);
    if (!czime_get_lang_enabled(G.eng, czime_get_lang(G.eng)))
        czime_set_lang(G.eng, CFG.start);
}

/* Stat + re-read the config when it changed; cheap enough for the event loop. */
static void refresh_config(void) {
    const char *home = getenv("HOME");
    char path[320];
    if (!home) return;
    snprintf(path, sizeof(path), "%s/.config/czime/config", home);
    struct stat st;
    if (stat(path, &st) != 0) return;
    if (CFG.loaded && (long)st.st_mtime == CFG.mtime) return;
    CFG.mtime = (long)st.st_mtime;
    CFG.start = CZIME_LANG_KO;
    CFG.enabled[CZIME_LANG_KO] = 1; CFG.enabled[CZIME_LANG_EN] = 1;
    CFG.enabled[CZIME_LANG_JA] = 0; CFG.enabled[CZIME_LANG_ZH] = 0;
    CFG.shift_space = 0;
    snprintf(CFG.skip, sizeof(CFG.skip), "%s", CZIME_SKIP_DEFAULT);
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[128];
    while (fgets(line, sizeof(line), f)) {
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char *k = line, *v = eq + 1;
        char *nl = strchr(v, '\n'); if (nl) *nl = 0;
        if (!strcmp(k, "start")) {
            CFG.start = lang_from_str(v, CFG.start);
        } else if (!strcmp(k, "langs")) {
            for (int i = 0; i < CZIME_LANG_COUNT; i++) CFG.enabled[i] = 0;
            char *tok = strtok(v, ",");
            while (tok) {
                while (*tok == ' ') tok++;
                czime_lang_t l = lang_from_str(tok, CZIME_LANG_COUNT);
                if (l < CZIME_LANG_COUNT) CFG.enabled[l] = 1;
                tok = strtok(NULL, ",");
            }
        } else if (!strcmp(k, "toggle")) {
            CFG.shift_space = !strcmp(v, "shift+space");
        } else if (!strcmp(k, "skip")) {
            snprintf(CFG.skip, sizeof(CFG.skip), "%s", v);
        }
    }
    fclose(f);
    CFG.loaded = 1;
    G.skip = exe_on_skip_list();
    apply_config();
    char rmsg[200], ren[64] = "";
    for (int i = 0; i < CZIME_LANG_COUNT; i++)
        if (CFG.enabled[i]) { strcat(ren, czime_lang_name(i)); strcat(ren, ","); }
    snprintf(rmsg, sizeof(rmsg), "config start=%s en=%s toggle=%s skip=%s",
             czime_lang_name(CFG.start), ren,
             CFG.shift_space ? "shift+space" : "ctrl+space",
             G.skip ? "yes" : "no");
    log_line(rmsg);
}

__attribute__((constructor))
static void czime_on_load(void) {
    resolve();
    G.eng = czime_state_new();
    refresh_config();                 /* reads start/langs/toggle + applies */
    G.skip = exe_on_skip_list();      /* also set when no config file exists */
    czime_set_lang(G.eng, CFG.start);
    char msg[256], en[64] = "";
    for (int i = 0; i < CZIME_LANG_COUNT; i++)
        if (CFG.enabled[i]) { strcat(en, czime_lang_name(i)); strcat(en, ","); }
    char exeb[128] = "?";
    ssize_t el = readlink("/proc/self/exe", exeb, sizeof(exeb) - 1);
    if (el > 0) exeb[el] = 0;
    const char *ebase = strrchr(exeb, '/');
    ebase = ebase ? ebase + 1 : exeb;
    snprintf(msg, sizeof(msg), "loaded lang=%s en=%s toggle=%s skip=%s exe=%s skipstr=%s",
             czime_lang_name(czime_get_lang(G.eng)), en,
             CFG.shift_space ? "shift+space" : "ctrl+space",
             G.skip ? "yes" : "no", ebase, CFG.skip);
    log_line(msg);
}

/* Advance to the next served VKey; returns the event object to hand back. */
libinput_event *libinput_get_event(libinput *li) {
    resolve();
    if (G.skip) return r_get_event ? r_get_event(li) : NULL;   /* excluded app */
    refresh_config();   /* pick up config edits (mtime change) */

    /* Serving a replacement list? */
    if (G.have_pending) {
        if (G.qpos < G.qlimit) {
            G.cur = G.q[G.qpos++];
            return G.pending;                 /* getters report G.cur */
        }
        /* list exhausted: release the protected event, fetch a real one */
        if (G.pending && r_event_destroy) r_event_destroy(G.pending);
        G.pending = NULL;
        G.have_pending = 0;
    }

    /* Fetch real events; swallow consumed / toggle events, pass the rest. */
    for (;;) {
        if (!r_get_event) return NULL;
        libinput_event *ev = r_get_event(li);
        if (!ev) return NULL;
        if (!r_event_get_type || r_event_get_type(ev) != EV_KEYBOARD)
            return ev;                        /* non-keyboard: pass through */

        libinput_event_keyboard *kb =
            r_get_keyboard_event ? r_get_keyboard_event(ev) : NULL;
        uint32_t code  = (kb && r_kb_get_key)       ? r_kb_get_key(kb)       : 0;
        int      state = (kb && r_kb_get_key_state) ? r_kb_get_key_state(kb) : 0;

        /* Modifier tracking + toggle-key language switch. */
        if (code == KC_LCTRL || code == KC_RCTRL) {
            G.ctrl = (state == KS_PRESSED);
            return ev;                        /* modifier: pass through */
        }
        if (code == KC_LSHIFT || code == KC_RSHIFT) {
            G.shift = (state == KS_PRESSED);
            return ev;                        /* modifier: pass through */
        }
        if (code == KC_SPACE && state == KS_PRESSED &&
            (CFG.shift_space ? G.shift : G.ctrl)) {
            czime_lang_t cur_l = czime_get_lang(G.eng), nl = cur_l;
            for (int i = 1; i < CZIME_LANG_COUNT; i++) {
                nl = (cur_l + i) % CZIME_LANG_COUNT;
                if (czime_get_lang_enabled(G.eng, nl)) break;
            }
            czime_set_lang(G.eng, nl);
            char msg[128];
            snprintf(msg, sizeof(msg), "toggle -> %s", czime_lang_name(nl));
            log_line(msg);
            if (r_event_destroy) r_event_destroy(ev);
            continue;                         /* consumed: fetch next event */
        }

        czime_vkey_t out[QMAX];
        int n = 0;
        czime_result_t r = czime_key(G.eng, code, state, out, &n);
        if (r == 0) return ev;                 /* pass the physical key through */
        if (r == 1) {                          /* consumed */
            if (r_event_destroy) r_event_destroy(ev);
            continue;                          /* fetch next event */
        }
        /* r == 2: replace — queue the VKeys and serve the first now. */
        G.qlimit = (n < QMAX) ? n : QMAX;
        G.qpos = 0;
        for (int i = 0; i < G.qlimit; i++) G.q[i] = out[i];
        G.pending = ev;
        G.have_pending = 1;
        G.cur = G.q[G.qpos++];
        return ev;
    }
}

void libinput_event_destroy(libinput_event *ev) {
    resolve();
    if (ev && ev == G.pending) return;        /* protected: reused across VKeys */
    if (r_event_destroy) r_event_destroy(ev);
}

uint32_t libinput_event_keyboard_get_key(libinput_event_keyboard *kb) {
    resolve();
    if (G.have_pending) return G.cur.code;
    return r_kb_get_key ? r_kb_get_key(kb) : 0;
}

int libinput_event_keyboard_get_key_state(libinput_event_keyboard *kb) {
    resolve();
    if (G.have_pending) return G.cur.pressed ? KS_PRESSED : KS_RELEASED;
    return r_kb_get_key_state ? r_kb_get_key_state(kb) : 0;
}

/* Encode a code point as UTF-8 into buf; returns byte length (buf may be NULL). */
static int enc_utf8(uint32_t cp, char *buf, size_t n) {
    char tmp[4];
    int len;
    if (cp < 0x80)         { tmp[0]=cp; len=1; }
    else if (cp < 0x800)   { tmp[0]=0xC0|(cp>>6); tmp[1]=0x80|(cp&0x3F); len=2; }
    else if (cp < 0x10000) { tmp[0]=0xE0|(cp>>12); tmp[1]=0x80|((cp>>6)&0x3F); tmp[2]=0x80|(cp&0x3F); len=3; }
    else                   { tmp[0]=0xF0|(cp>>18); tmp[1]=0x80|((cp>>12)&0x3F); tmp[2]=0x80|((cp>>6)&0x3F); tmp[3]=0x80|(cp&0x3F); len=4; }
    if (buf && n) {
        size_t w = ((size_t)len < n) ? (size_t)len : n - 1;
        memcpy(buf, tmp, w);
        if (w < n) buf[w] = 0;
    }
    return len;
}

int xkb_state_key_get_utf8(const xkb_state *s, xkb_keycode_t key, char *buf, size_t n) {
    resolve();
    if (G.have_pending && G.cur.text)
        return enc_utf8(G.cur.text, buf, n);
    return r_xkb_utf8 ? r_xkb_utf8(s, key, buf, n) : -1;
}

xkb_keysym_t xkb_state_key_get_one_sym(const xkb_state *s, xkb_keycode_t key) {
    resolve();
    if (G.have_pending && G.cur.text)
        return G.cur.text | CUSTOM_KEYSYM_BIT;
    return r_xkb_one_sym ? r_xkb_one_sym(s, key) : 0;
}

/* ZClaw (and other LVGL-style consumers) call get_syms() first and drop the
 * key when it returns 0 syms — serve our composed code point as one sym. */
int xkb_state_key_get_syms(const xkb_state *s, xkb_keycode_t key,
                           const xkb_keysym_t **syms) {
    resolve();
    if (G.have_pending && G.cur.text) {
        static xkb_keysym_t custom;
        custom = G.cur.text | CUSTOM_KEYSYM_BIT;
        if (syms) *syms = &custom;
        return 1;
    }
    return r_xkb_syms ? r_xkb_syms(s, key, syms) : 0;
}

uint32_t xkb_state_key_get_utf32(const xkb_state *s, xkb_keycode_t key) {
    resolve();
    if (G.have_pending && G.cur.text)
        return G.cur.text;
    return r_xkb_utf32 ? r_xkb_utf32(s, key) : 0;
}

/* Never claim OS auto-repeat for a served virtual key (it is one-shot). */
int xkb_keymap_key_repeats(xkb_keymap *km, xkb_keycode_t key) {
    resolve();
    if (G.have_pending) return 0;
    return r_xkb_repeats ? r_xkb_repeats(km, key) : 0;
}