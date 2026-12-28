#!/usr/bin/env python3
"""Paints art/loading/screen.png: Sam at his telephone, and somebody with a gun behind the blind.

The first and the last eight lines of the original are bytes of the game, which its colours hide.
Here they are dark. The places below are pixels of the screen.
"""
import numpy as np
from PIL import Image, ImageDraw

from common import orig, save, save_palette
from palette import LOADING
from town import around, chequer, noise

HAT = [(66, 30), (70, 8), (100, 8), (108, 28), (118, 32), (119, 36), (108, 44), (96, 34), (76, 40), (64, 44), (55, 38), (55, 32)]
FACE = [(64, 43), (76, 40), (96, 34), (108, 44), (106, 52), (92, 50), (91, 64), (95, 70), (82, 76), (66, 74), (62, 66)]
HAND = [(70, 80), (92, 70), (116, 69), (130, 76), (130, 83), (118, 88), (104, 104), (98, 104), (88, 105), (75, 106), (74, 98), (70, 90)]
COAT = [(62, 66), (53, 80), (50, 92), (24, 128), (24, 143), (190, 153), (196, 166), (194, 150), (178, 126), (168, 104), (152, 82), (140, 64),
        (128, 54), (108, 48), (92, 50), (91, 64), (95, 70)]
PHONE = [(33, 55), (40, 49), (53, 56), (53, 64), (48, 69), (48, 142), (58, 154), (66, 162), (62, 168), (40, 172), (20, 166), (19, 160), (36, 144),
         (37, 69), (33, 62)]


def main():
    mem = orig.raw()[0]
    lit = np.zeros((192, 256), np.uint8)
    for y in range(192):
        for x in range(32):
            v = mem[0x4000 | (y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x]
            a = mem[0x5800 + (y >> 3) * 32 + x]
            for b in range(8):
                lit[y, 8 * x + b] = (a & 7 if v & 128 >> b else a >> 3 & 7) != 0
    yy, xx = np.mgrid[0:192, 0:256]
    out = np.zeros((192, 256), np.uint8)
    dots = chequer(lit)

    def put(where, name, shade):
        first, colours = LOADING[name]
        v = first + np.clip(shade, 0, len(colours) - 1)
        out[where] = v[where] if isinstance(v, np.ndarray) else v

    def inside(points):
        im = Image.new('1', (256, 192))
        ImageDraw.Draw(im).polygon(points, fill=1, outline=1)
        return np.array(im, bool)
    on = lit.astype(bool)
    slat = (yy % 6 == 5) & (yy < 120)                       # the blind
    put(yy >= 0, 'dark', 1)
    # the window, and the man behind the blind
    window = (yy >= 8) & (yy < 120) & (xx >= 24)
    glow = 8 - np.abs(yy - 50) // 14 - np.abs(xx - 100) // 40
    put(window & on, 'glow', glow - 2 * slat)
    lamp = (xx >= 160) & (xx < 248) & (yy >= 16)
    put(window & on & lamp & (around(on, 1) > 0), 'pale', 4 - np.abs(xx - 200) // 20 - slat)
    put(window & ~on & (xx >= 136), 'man', np.where(slat, 2, 1))
    put(window & ~on & (xx >= 126) & (xx < 137), 'dark', 0)
    # the desk
    put((yy > 142 + (xx - 48) * 10 // 132) & (yy < 184), 'desk', 1 + (noise(xx // 23, yy) < 70).astype(int) + (yy > 160))
    # Sam
    coat, hat, face, hand, phone = (inside(p) for p in (COAT, HAT, FACE, HAND, PHONE))
    put(coat, 'coat', 2 + (noise(xx // 3, yy // 9) < 60).astype(int))
    put(coat & dots, 'coat', 5)
    put(coat & on & ~dots, 'rim', 2)
    put(coat & on & ~dots & (xx < 100), 'coat', 6)
    put(face, 'skin', 2 + (xx < 76).astype(int))
    put(face & dots, 'skin', 4)
    put(face & on & ~dots, 'skin', 6)
    put(hat, 'hat', 3 - (yy > 36) - (yy < 14) + (xx < 84).astype(int))
    put(hat & on, 'hat', 5)
    put(hand & ~on, 'skin', 1)
    put(hand & on, 'skin', 7 - (around(on, 1) < 7).astype(int) - (yy > 92))
    low = hand & (yy > 91)
    put(low & ~on, 'coat', 2)
    put(low & dots, 'coat', 5)
    # the telephone
    put(phone, 'brass', 2 + ((xx > 38) & (xx < 44)).astype(int))
    put(phone & dots, 'brass', 5)
    put(phone & on & ~dots, 'brass', 7)
    put(~phone & on & (xx < 70) & (yy > 80) & (yy < 184) & (xx >= 24) & ~dots & ~window, 'brass', 6)
    # letters
    put((xx >= 8) & (xx < 25) & (yy >= 8) & (yy < 184), 'dark', 2)
    put(on & (xx >= 8) & (xx < 24) & (yy >= 8) & (yy < 160), 'steel', 2)
    script = on & (xx >= 104) & (xx < 178) & (yy >= 128) & (yy < 160) & ((yy > 134) | (xx > 130))
    put(script, 'red', 2)
    put(script & (np.roll(on, 1, 0) == 0), 'red', 3)
    name = (xx >= 93) & (xx < 243) & (yy >= 161) & (yy < 184)
    # an area that the lines of a letter go round
    empty = ~on & name
    reach = np.zeros_like(empty)
    reach[161, 93:243] = reach[183, 93:243] = True
    reach[161:184, 93] = reach[161:184, 242] = True
    reach &= empty
    for _ in range(200):
        p = np.pad(reach, 1)
        more = empty & (p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:])
        if (more == reach).all():
            break
        reach |= more
    put(empty & ~reach, 'cyan', (yy - 161) // 6)
    put(name & on, 'cyan', 7 - (yy - 161) // 8)
    put(name & (around(around(on, 1) == 9, 1) > 0) & on, 'cyan', 1)
    put((yy < 8) | (yy >= 184), 'dark', 1)
    colours = {first + i: c for first, ramp in LOADING.values() for i, c in enumerate(ramp)}
    save('art/loading/screen.png', out, colours)
    save_palette('loading', colours)


if __name__ == '__main__':
    main()
