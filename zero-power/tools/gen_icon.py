#!/usr/bin/env python3
"""Generate the ZeroPowerApp icon (zeropower.png / zeropower_100.png / zeropower_80.png).

Design: dark rounded square + battery outline + bright green lightning bolt.
Run from the repo:  python3 tools/gen_icon.py
"""
import os
from PIL import Image, ImageDraw

OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "images")
S = 400  # supersampled canvas (4x of 100)

BG = (14, 42, 32, 255)        # deep green
BORDER = (40, 104, 78, 255)   # subtle rim
BATT = (236, 248, 240, 255)   # off-white battery outline
BOLT = (74, 222, 128, 255)    # bright green


def build(flat: bool = False) -> Image.Image:
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    if flat:
        # store icon: full-bleed square, no rounded corners / rim (store adds its own mask)
        d.rectangle((0, 0, S - 1, S - 1), fill=BG)
    else:
        # launcher icon: rounded square background with a subtle rim
        d.rounded_rectangle((0, 0, S - 1, S - 1), radius=104, fill=BG)
        d.rounded_rectangle((6, 6, S - 7, S - 7), radius=98, outline=BORDER, width=8)

    # battery body outline + terminal cap
    d.rounded_rectangle((84, 142, 300, 292), radius=34, outline=BATT, width=18)
    d.rounded_rectangle((300, 190, 338, 244), radius=10, fill=BATT)

    # lightning bolt
    bolt = [
        (238, 96),
        (148, 226),
        (196, 226),
        (162, 314),
        (262, 184),
        (212, 184),
        (252, 96),
    ]
    d.polygon(bolt, fill=BOLT)

    return img


def main() -> None:
    os.makedirs(OUT_DIR, exist_ok=True)
    base = build()
    flat = build(flat=True)
    targets = (
        (base, 100, "zeropower_100.png"),
        (base, 100, "zeropower.png"),
        (base, 80, "zeropower_80.png"),
        (flat, 256, "store_icon.png"),   # store requirement: square PNG 128..512, no rounded corners
    )
    for src, size, name in targets:
        out = src.resize((size, size), Image.LANCZOS)
        path = os.path.join(OUT_DIR, name)
        out.save(path)
        print("wrote", path, out.size)


if __name__ == "__main__":
    main()
