#!/usr/bin/python3
"""czime (다국어 입력) settings screen — PNG preview renderer.

Draws the language-settings UI at the CardputerZero panel resolution
(320x170) with the same Pillow + Noto CJK approach as the hangul-ime
settings app, and saves it to a PNG. Headless: no framebuffer needed.

Usage:  python3 czime_render.py [out.png]
"""
import sys
from PIL import Image, ImageDraw, ImageFont

W, H = 320, 170
BG, FG, MUTED, ROW = '#000000', '#ffffff', '#9aa4af', '#1c232b'
GREEN, ACCENT = '#33e06a', '#38d6ff'

FONT_CANDIDATES = [
    '/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc',
    '/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc',
]
FONT_BOLD_CANDIDATES = [
    '/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc',
    '/usr/share/fonts/truetype/noto/NotoSansCJK-Bold.ttc',
]
FONT_KR = 1  # "Noto Sans CJK KR" index inside the .ttc


def _font(cands, size):
    for p in cands:
        try:
            return ImageFont.truetype(p, size, index=FONT_KR)
        except OSError:
            continue
    return ImageFont.load_default()


def render(selected=3, on=True):
    img = Image.new('RGB', (W, H), BG)
    d = ImageDraw.Draw(img)
    title = _font(FONT_BOLD_CANDIDATES, 17)
    font = _font(FONT_CANDIDATES, 14)
    small = _font(FONT_CANDIDATES, 11)

    d.text((10, 6), '다국어 입력', font=title, fill=FG)
    status = '켜짐' if on else '꺼짐'
    tw = d.textlength(status, font=small)
    d.text((W - 10 - tw, 10), status, font=small, fill=GREEN if on else MUTED)

    rows = [
        ('다국어 입력기', '켜짐' if on else '꺼짐', GREEN if on else MUTED),
        ('전환 키', 'Ctrl+Space', ACCENT),
        ('시작 언어', '한글', ACCENT),
        ('사용 언어', '한영일중', ACCENT),
    ]
    y0 = 32
    for i, (name, value, vc) in enumerate(rows):
        y = y0 + i * 20
        if i == selected:
            d.rounded_rectangle((6, y - 2, W - 6, y + 16), radius=5, fill=ROW)
        d.text((14, y), name, font=font, fill=FG)
        vw = d.textlength(value, font=font)
        d.text((W - 14 - vw, y), value, font=font, fill=vc)

    # practice box (runs the real engine in the live app)
    py = 116
    d.rounded_rectangle((6, py, W - 6, py + 28), radius=6, fill=ROW, outline=ACCENT, width=1)
    d.text((W - 28, py + 5), '한', font=font, fill=ACCENT)
    d.text((14, py + 5), '입력 연습', font=font, fill=MUTED)

    d.text((10, H - 18), 'FX ↑↓ 고르기   ZC Enter 바꾸기   Esc 나가기', font=small, fill=MUTED)
    return img


if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else '/tmp/czime_settings.png'
    render().save(out)
    print('saved', out)