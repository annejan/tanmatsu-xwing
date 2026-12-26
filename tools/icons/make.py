#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Draws the two icons: a gunsight over stars. Own art, nothing from the games.
# Needs Pillow.   tools/icons/make.py
import pathlib
import random

from PIL import Image, ImageDraw

root = pathlib.Path(__file__).resolve().parents[2] / "metadata"
S = 16  # drawn this much larger, then made smaller


def icon(name, seed, near, far, line, square):
    n = 64 * S
    img = Image.new("RGBA", (n, n))
    sky = Image.new("RGBA", (64, 64))
    for y in range(64):
        for x in range(64):
            t = min(1, ((x - 26) ** 2 + (y - 22) ** 2) ** 0.5 / 50)
            sky.putpixel((x, y), tuple(round(a + (b - a) * t) for a, b in zip(near, far)) + (255,))
    mask = Image.new("L", (n, n))
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, n - 1, n - 1), 12 * S, fill=255)
    img.paste(sky.resize((n, n), Image.BICUBIC), (0, 0), mask)
    d = ImageDraw.Draw(img)
    r = random.Random(seed)
    for _ in range(22):
        x, y, b, g = r.randint(5, 59) * S, r.randint(5, 59) * S, r.choice((0.7, 0.9, 1.3)) * S, r.randint(150, 255)
        d.ellipse((x - b, y - b, x + b, y + b), fill=(g, g, g, 255))

    def stroke(*p):
        p = [(x * S, y * S) for x, y in p]
        w = 1.9 * S
        d.line(p, fill=line, width=round(2 * w), joint="curve")
        for x, y in p:
            d.ellipse((x - w, y - w, x + w, y + w), fill=line)

    if square:
        for x, y, dx, dy in ((14, 14, 1, 1), (50, 14, -1, 1), (14, 50, 1, -1), (50, 50, -1, -1)):
            stroke((x + 9 * dx, y), (x, y), (x, y + 9 * dy))
    else:
        d.ellipse((13 * S, 13 * S, 51 * S, 51 * S), outline=line, width=round(3.8 * S))
    for p in (((32, 8), (32, 21)), ((32, 43), (32, 56)), ((8, 32), (21, 32)), ((43, 32), (56, 32))):
        stroke(*p)
    d.ellipse((28.4 * S, 28.4 * S, 35.6 * S, 35.6 * S), fill=line)
    for size in (16, 32, 64):
        img.resize((size, size), Image.LANCZOS).save(root / name / f"icon{size}.png", optimize=True)


icon("xwing", 7, (31, 50, 110), (5, 6, 15), (255, 179, 71, 255), True)
icon("tiefighter", 12, (96, 24, 40), (10, 4, 8), (125, 255, 176, 255), False)
