#!/usr/bin/python3
"""다국어 입력기 (libczime) 설정 앱 for CardputerZero.

한국어·일본어·중국어 입력기를 켜고 시작 언어 / 전환 키 / 사용 언어를 고른다.
아래 입력 연습 칸은 같은 엔진을 ctypes로 돌려므로 실제 입력과 동일하게 동작한다.

켜기/끄기는 APPLaunch preload 드롭인을 쓰고 런처를 재시작한다.
시작 언어·전환 키·사용 언어는 ~/.config/czime/config에 쓰고 라이브러리가
파일 변경(mtime)을 감지해 자동 반영하므로 재시작이 필요 없다.
"""
import array
import ctypes
import fcntl
import mmap
import os
import select
import signal
import struct
import subprocess
import sys
import time
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

LIB = os.path.expanduser('~/czime-deploy/libczime.so')
CONFIG = Path.home() / '.config/czime/config'
DROPIN = Path.home() / '.config/systemd/user/APPLaunch.service.d/90-hangul-ime.conf'
KEYBOARD = '/dev/input/cardputer-zero-internal'
FONT = '/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc'
FONT_BOLD = '/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc'
FONT_KR = 1  # .ttc 안 "Noto Sans CJK KR" 인덱스

W, H = 320, 170
BG, FG, MUTED, ROW = '#000000', '#ffffff', '#9aa4af', '#1c232b'
GREEN, ACCENT = '#33e06a', '#38d6ff'

NROWS = 4          # 설정 행 수
PRACTICE = 4       # 입력 연습 칸의 행 인덱스

LANG_ORDER = ['ko', 'en', 'ja', 'zh']
LANG_LABEL = {'ko': '한국어', 'en': '영문', 'ja': '일본어', 'zh': '중국어'}
LANG_SHORT = {'ko': '한', 'en': '영', 'ja': '일', 'zh': '중'}
TOGGLES = [('ctrl+space', 'Ctrl+Space'), ('shift+space', 'Shift+Space')]
LANG_PRESETS = [
    ('ko,en', '한영'),
    ('ko,en,ja', '한영일'),
    ('ko,en,ja,zh', '한영일중'),
    ('ko,ja', '한일'),
    ('ko,zh', '한중'),
]

# evdev 코드 -> (일반, Shift 포함) — 연습 칸에서 입력하는 키들
_ROWS = [(2, '1234567890-=', '!@#$%^&*()_+'), (16, 'qwertyuiop[]', 'QWERTYUIOP{}'),
         (30, "asdfghjkl;'`", 'ASDFGHJKL:"~'), (43, '\\zxcvbnm,./', '|ZXCVBNM<>?')]
CHARS = {code + i: (a, b) for code, plain, shifted in _ROWS
         for i, (a, b) in enumerate(zip(plain, shifted))}
CHARS[57] = (' ', ' ')
KEY_BACKSPACE, KEY_LEFTSHIFT, KEY_RIGHTSHIFT = 14, 42, 54
KEY_LCTRL, KEY_RCTRL = 29, 97
KEY_SPACE = 57
CH_REPLACE = 2


class VKey(ctypes.Structure):
    _fields_ = [('code', ctypes.c_uint32), ('pressed', ctypes.c_int), ('text', ctypes.c_uint32)]


def lang_index(code):
    return LANG_ORDER.index(code) if code in LANG_ORDER else 0


def parse_langs(spec):
    en = [False] * len(LANG_ORDER)
    for tok in str(spec).split(','):
        tok = tok.strip()
        if tok in LANG_ORDER:
            en[lang_index(tok)] = True
    return en


def langs_label(spec):
    en = parse_langs(spec)
    s = ''.join(LANG_SHORT[L] for L, on in zip(LANG_ORDER, en) if on)
    return s or '(없음)'


def cycle(options, current, step):
    keys = [k for k, _ in options]
    i = keys.index(current) if current in keys else 0
    return keys[(i + step) % len(keys)]


def label(options, current):
    return dict(options).get(current, options[0][1])


class Practice:
    """한 줄 입력 칸 — 실제 czime 엔진을 ctypes로 돌려 조립 결과를 보여 준다."""

    def __init__(self, conf):
        self.text = ''
        self.shift = False
        self.ctrl = False
        self.lib = ctypes.CDLL(LIB)
        self.lib.czime_state_new.restype = ctypes.c_void_p
        self.lib.czime_set_lang.argtypes = [ctypes.c_void_p, ctypes.c_int]
        self.lib.czime_key.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int,
                                       ctypes.POINTER(VKey), ctypes.POINTER(ctypes.c_int)]
        self.eng = self.lib.czime_state_new()
        self.lang = lang_index(conf['start'])
        self.enabled = parse_langs(conf['langs'])
        self.shift_space = conf['toggle'] == 'shift+space'
        self.lib.czime_set_lang(self.eng, self.lang)
        self.out = (VKey * 8)()

    def sync(self, conf):
        self.shift_space = conf['toggle'] == 'shift+space'
        self.enabled = parse_langs(conf['langs'])
        if not self.enabled[self.lang]:
            self.cycle()

    def cycle(self):
        for i in range(1, len(LANG_ORDER)):
            nl = (self.lang + i) % len(LANG_ORDER)
            if self.enabled[nl]:
                self.lang = nl
                self.lib.czime_set_lang(self.eng, self.lang)
                return

    def apply(self, code, pressed, text=0):
        if not pressed:
            return
        if text:
            self.text += chr(text)
        elif code == KEY_BACKSPACE:
            self.text = self.text[:-1]
        elif code in CHARS:
            self.text += CHARS[code][1 if self.shift else 0]

    def key(self, code, pressed):
        if code in (KEY_LEFTSHIFT, KEY_RIGHTSHIFT):
            self.shift = pressed
            return
        if code in (KEY_LCTRL, KEY_RCTRL):
            self.ctrl = pressed
            return
        if pressed and code == KEY_SPACE and (self.shift if self.shift_space else self.ctrl):
            self.cycle()
            return
        if not pressed:
            return
        n = ctypes.c_int(0)
        verdict = self.lib.czime_key(self.eng, code, pressed, self.out, ctypes.byref(n))
        if verdict == 0:
            self.apply(code, pressed)
        elif verdict == CH_REPLACE:
            for v in self.out[:n.value]:
                self.apply(v.code, v.pressed, v.text)


class Bitfield(ctypes.Structure):
    _fields_ = [('offset', ctypes.c_uint32), ('length', ctypes.c_uint32), ('msb_right', ctypes.c_uint32)]


class VarInfo(ctypes.Structure):
    _fields_ = ([(n, ctypes.c_uint32) for n in ('xres', 'yres', 'xres_virtual', 'yres_virtual', 'xoffset',
                                                 'yoffset', 'bits_per_pixel', 'grayscale')]
                + [(n, Bitfield) for n in ('red', 'green', 'blue', 'transp')]
                + [(n, ctypes.c_uint32) for n in ('nonstd', 'activate', 'height', 'width', 'accel_flags',
                                                   'pixclock', 'left_margin', 'right_margin', 'upper_margin',
                                                   'lower_margin', 'hsync_len', 'vsync_len', 'sync', 'vmode',
                                                   'rotate', 'colorspace')]
                + [('reserved', ctypes.c_uint32 * 4)])


class FixInfo(ctypes.Structure):
    _fields_ = [('id', ctypes.c_char * 16), ('smem_start', ctypes.c_ulong), ('smem_len', ctypes.c_uint32),
                ('type', ctypes.c_uint32), ('type_aux', ctypes.c_uint32), ('visual', ctypes.c_uint32),
                ('xpanstep', ctypes.c_uint16), ('ypanstep', ctypes.c_uint16), ('ywrapstep', ctypes.c_uint16),
                ('line_length', ctypes.c_uint32), ('mmio_start', ctypes.c_ulong), ('mmio_len', ctypes.c_uint32),
                ('accel', ctypes.c_uint32), ('capabilities', ctypes.c_uint16), ('reserved', ctypes.c_uint16 * 2)]


class Framebuffer:
    def __init__(self):
        path = '/dev/fb_lcd' if os.path.exists('/dev/fb_lcd') else '/dev/fb0'
        self.fd = os.open(path, os.O_RDWR)
        self.var, self.fix = VarInfo(), FixInfo()
        fcntl.ioctl(self.fd, 0x4600, self.var)  # FBIOGET_VSCREENINFO
        fcntl.ioctl(self.fd, 0x4602, self.fix)  # FBIOGET_FSCREENINFO
        v = self.var
        if (v.xres, v.yres, v.bits_per_pixel) != (W, H, 16):
            os.close(self.fd)
            raise RuntimeError('Unsupported LCD framebuffer format')
        self.memory = mmap.mmap(self.fd, self.fix.smem_len, mmap.MAP_SHARED,
                                mmap.PROT_READ | mmap.PROT_WRITE)
        self.previous = None

    def draw(self, image):
        data = image.tobytes()
        if data == self.previous:
            return
        self.previous = data
        raw = array.array('H', (((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
                                for r, g, b in image.getdata())).tobytes()
        for y in range(H):
            start = (y + self.var.yoffset) * self.fix.line_length + self.var.xoffset * 2
            self.memory[start:start + W * 2] = raw[y * W * 2:(y + 1) * W * 2]

    def close(self):
        self.memory.close()
        os.close(self.fd)


def read_config():
    conf = {'start': 'ko', 'langs': 'ko,en', 'toggle': 'ctrl+space'}
    try:
        for line in CONFIG.read_text().splitlines():
            key, _, value = line.strip().partition('=')
            if key in conf and value:
                conf[key] = value
    except OSError:
        pass
    return conf


def write_config(conf):
    CONFIG.parent.mkdir(parents=True, exist_ok=True)
    tmp = CONFIG.with_suffix('.tmp')
    tmp.write_text(''.join(f'{k}={v}\n' for k, v in conf.items()))
    tmp.replace(CONFIG)  # 라이브러리는 mtime 변경에서만 다시 읽음


def enabled():
    try:
        return 'libczime.so' in DROPIN.read_text()
    except OSError:
        return False


def set_enabled(on):
    if on:
        DROPIN.parent.mkdir(parents=True, exist_ok=True)
        DROPIN.write_text('# 다국어 입력기 (libczime)\n[Service]\n'
                          f'Environment=LD_PRELOAD={LIB}\n')
    else:
        DROPIN.unlink(missing_ok=True)
    subprocess.run(['systemctl', '--user', 'daemon-reload'], check=False)
    # --no-block: 이 재시작은 방금 이 앱을 띄운 APPLaunch도 함께 끝낸다.
    subprocess.run(['systemctl', '--user', '--no-block', 'restart', 'APPLaunch.service'], check=False)


def ensure_start_in_langs(conf):
    en = parse_langs(conf['langs'])
    if not en[lang_index(conf['start'])]:
        en[lang_index(conf['start'])] = True
        conf['langs'] = ','.join(L for L, on in zip(LANG_ORDER, en) if on)


class App:
    def __init__(self):
        self.running = True
        self.selected = 0
        self.conf = read_config()
        ensure_start_in_langs(self.conf)
        self.on = enabled()
        self.message = None
        self.practice = Practice(self.conf)
        self.font = ImageFont.truetype(FONT, 13, index=FONT_KR)
        self.small = ImageFont.truetype(FONT, 11, index=FONT_KR)
        self.title = ImageFont.truetype(FONT_BOLD, 15, index=FONT_KR)

    def rows(self):
        return [
            ('다국어 입력기', '켜짐' if self.on else '꺼짐'),
            ('시작 언어', LANG_LABEL.get(self.conf['start'], self.conf['start'])),
            ('사용 언어', langs_label(self.conf['langs'])),
            ('전환 키', label(TOGGLES, self.conf['toggle'])),
        ]

    def render(self):
        img = Image.new('RGB', (W, H), BG)
        d = ImageDraw.Draw(img)
        d.text((10, 4), '다국어 입력기', font=self.title, fill=FG)
        status, color = ('켜짐', GREEN) if self.on else ('꺼짐', MUTED)
        tw = d.textlength(status, font=self.small)
        d.text((W - 10 - tw, 7), status, font=self.small, fill=color)
        if self.message:
            for i, line in enumerate(self.message):
                d.text((10, 46 + i * 24), line, font=self.font, fill=FG)
            return img
        for i, (name, value) in enumerate(self.rows()):
            y = 26 + i * 22
            if i == self.selected:
                d.rounded_rectangle((6, y, W - 6, y + 20), radius=5, fill=ROW)
            d.text((14, y + 1), name, font=self.font, fill=FG)
            vw = d.textlength(value, font=self.font)
            vc = (GREEN if self.on else MUTED) if i == 0 else ACCENT
            d.text((W - 14 - vw, y + 1), value, font=self.font, fill=vc)
        self.render_practice(d, 116)
        hint = ('Esc 목록으로   ' + label(TOGGLES, self.conf['toggle']) + ' 한/영'
                if self.selected == PRACTICE
                else 'FX ↑↓ 고르기   ZC 바꾸기   Esc 나가기')
        d.text((10, H - 16), hint, font=self.small, fill=MUTED)
        return img

    def render_practice(self, d, y):
        focused = self.selected == PRACTICE
        d.rounded_rectangle((6, y, W - 6, y + 26), radius=5, fill=ROW,
                            outline=ACCENT if focused else None, width=1)
        mode = LANG_SHORT[LANG_ORDER[self.practice.lang]]
        d.text((W - 28, y + 3), mode, font=self.font, fill=ACCENT)
        text = self.practice.text
        if not text and not focused:
            d.text((14, y + 3), '입력 연습', font=self.font, fill=MUTED)
            return
        room = W - 48 - 14
        while text and d.textlength(text, font=self.font) > room:
            text = text[1:]  # 끝 글자가 보이게
        d.text((14, y + 3), text, font=self.font, fill=FG)
        if focused:
            x = 14 + d.textlength(text, font=self.font) + 1
            d.line((x, y + 5, x, y + 21), fill=FG, width=1)

    def change(self, step):
        if self.selected == 0:  # 켜기/끄기
            self.on = not self.on
            self.message = (['다국어 입력기를 켭니다.',
                             f'전환 키: {label(TOGGLES, self.conf["toggle"])}',
                             '런처를 다시 시작합니다...'] if self.on else
                            ['다국어 입력기를 끕니다.', '런처를 다시 시작합니다...'])
            write_config(self.conf)
            return True  # 메시지 표시 후 적용
        if self.selected == 1:  # 시작 언어
            starts = [(L, LANG_LABEL[L]) for L in LANG_ORDER]
            self.conf['start'] = cycle(starts, self.conf['start'], step)
            ensure_start_in_langs(self.conf)
        elif self.selected == 2:  # 사용 언어
            self.conf['langs'] = cycle(LANG_PRESETS, self.conf['langs'], step)
            en = parse_langs(self.conf['langs'])
            if not en[lang_index(self.conf['start'])]:
                self.conf['start'] = self.conf['langs'].split(',')[0]
        elif self.selected == 3:  # 전환 키
            self.conf['toggle'] = cycle(TOGGLES, self.conf['toggle'], step)
        write_config(self.conf)
        self.practice.sync(self.conf)
        return False

    def key(self, code, pressed):
        """런처를 다시 시작해야 하면 True를 돌려준다."""
        if self.selected == PRACTICE:
            if pressed and code in (1, 103):  # Esc 또는 Up은 칸에서 나감
                self.selected = PRACTICE - 1
            else:
                self.practice.key(code, pressed)
            return False
        if not pressed:
            return False
        # F/X/Z/C와 ;/./,//가 위/아래/좌/우로 동작 (다른 CardputerZero 앱과 동일)
        code = {33: 103, 39: 103, 45: 108, 52: 108, 44: 105, 51: 105, 46: 106, 53: 106}.get(code, code)
        if code in (1, 41):  # Esc 또는 단독 백틱
            self.running = False
        elif code == 103:
            self.selected = (self.selected - 1) % (PRACTICE + 1)
        elif code == 108:
            self.selected = (self.selected + 1) % (PRACTICE + 1)
        elif code in (105, 106, 28, 57):  # 좌, 우, Enter, Space
            return self.change(-1 if code == 105 else 1)
        return False


def run():
    app = App()
    frame = Framebuffer()
    keyboard = os.open(KEYBOARD if os.path.exists(KEYBOARD) else '/dev/input/event3',
                       os.O_RDONLY | os.O_NONBLOCK)
    # EVIOCGRAB 쓰지 않음: APPLaunch의 비상 복귀 단축키를 살리기 위해.
    event = struct.Struct('llHHi')
    signal.signal(signal.SIGTERM, lambda *_: setattr(app, 'running', False))
    signal.signal(signal.SIGINT, lambda *_: setattr(app, 'running', False))
    try:
        while app.running:
            frame.draw(app.render())
            ready, _, _ = select.select([keyboard], [], [], 0.25)
            if not ready:
                continue
            data = os.read(keyboard, event.size * 64)
            for offset in range(0, len(data) - event.size + 1, event.size):
                _, _, kind, code, value = event.unpack_from(data, offset)
                if kind == 1 and value in (0, 1) and app.key(code, value == 1):
                    frame.draw(app.render())
                    time.sleep(1.5)
                    set_enabled(app.on)
                    app.running = False
                    break
    finally:
        os.close(keyboard)
        frame.close()


if __name__ == '__main__':
    sys.exit(run())