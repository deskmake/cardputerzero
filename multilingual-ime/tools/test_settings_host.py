#!/usr/bin/env python3
"""Host smoke test for the czime settings app logic (no framebuffer needed).

Run:  python3 tools/test_settings_host.py
Exercises the Practice ctypes wiring against the host-built libczime_host.so,
the language-cycle toggle, the pure config helpers, and config read/write.
"""
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'settings'))
import czime_settings_app as m

m.LIB = str(ROOT / 'build' / 'libczime_host.so')
SCRATCH = '/home/deskmake/.hermes/profiles/cardputer/cache/scratch'
m.CONFIG = Path(tempfile.mkdtemp(dir=SCRATCH)) / 'config'

fails = 0

# 1) Practice: Korean 가 = ㄱ(19) ㅏ(37)
p = m.Practice({'start': 'ko', 'langs': 'ko,en', 'toggle': 'ctrl+space'})
p.key(19, 1); p.key(37, 1)
ok = p.text == '가'
print(('OK  ' if ok else 'FAIL') + f' Practice ko  -> {p.text!r} (expect 가)')
fails += not ok

# 2) toggle cycles ko -> ja when only ko,ja are enabled
p2 = m.Practice({'start': 'ko', 'langs': 'ko,ja', 'toggle': 'ctrl+space'})
p2.key(29, 1); p2.key(57, 1); p2.key(57, 0); p2.key(29, 0)
ok = p2.lang == 2  # ja
print(('OK  ' if ok else 'FAIL') + f' toggle cycle ko->ja (lang={p2.lang}, expect 2)')
fails += not ok

# 3) pure helpers
ok = m.langs_label('ko,en,ja') == '한영일' and m.langs_label('ko') == '한'
print(('OK  ' if ok else 'FAIL') + ' langs_label')
fails += not ok
c = {'start': 'ja', 'langs': 'ko,en', 'toggle': 'ctrl+space'}
m.ensure_start_in_langs(c)
ok = 'ja' in c['langs'].split(',')
print(('OK  ' if ok else 'FAIL') + f' ensure_start_in_langs -> {c["langs"]}')
fails += not ok

# 4) config write/read round-trip
m.write_config({'start': 'zh', 'langs': 'ko,zh', 'toggle': 'shift+space'})
r = m.read_config()
ok = r == {'start': 'zh', 'langs': 'ko,zh', 'toggle': 'shift+space'}
print(('OK  ' if ok else 'FAIL') + f' config round-trip -> {r}')
fails += not ok

print('\n' + ('ALL SMOKE PASS' if not fails else f'{fails} FAILURES'))
sys.exit(1 if fails else 0)