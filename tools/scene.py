#!/usr/bin/env python3
"""The pictures that gfx/pictures.json cannot describe: the town, its windows, the cast and the panel.

usage: tools/scene.py png [NAME ...] [--force]    art/scene/*.png, from the masks
       tools/scene.py make                        gfx/scene/*.msk, from the PNGs
       tools/scene.py check                       compares every PNG with its mask

The original has these pictures in cells of 8 x 8 pixels that lie apart in memory. This
program and the game put them together in the same way, and a mask lies over the result.
With no mask, png writes the original in plain colours, as a start.

town.png     2048 x 320. The town with every door closed, no rope, and nothing in its windows.
             Index 128 and up is in front of people indoors: walls, doors, frames and bars. It
             must be so where the original has a front, and nowhere else. 227 is not used.
doors.png    640 x 80. The ten doors open: the 64 x 80 pixels from line 240 down.
rope.png     128 x 48. The rope, with the wall behind it, from 1664, 48.
panes.png    256 x 64. The 256 front tiles of windows, 32 in a row. A pixel is a code: see panes().
cast.png     384 x 320. The pictures of cast_list(), 16 in a row, each 24 x 40, all to the left.
panel.png    192 x 24. The bottom of the screen without its numbers.

A pixel of cast.png and panel.png is 16 x slice + colour. In the cast, colour 0 is the ground.

The masks: town.msk, doors.msk and rope.msk have one byte for each pixel, index XOR 0xFF where the
original has ink. town.msk has the parts of 256 x 320 from the left. panes.msk has 64 bytes a tile:
code XOR 0xFF for ink, XOR 0x55 where the room shows. cast.msk has 480 bytes a picture and
panel.msk 32 bytes a tile, by columns: half bytes, XOR 15 for ink and 6 for paper; the ground is 0.
"""
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, 'map'))
import orig  # noqa: E402
from PIL import Image  # noqa: E402

ART, OUT = os.path.join(orig.ROOT, 'art', 'scene'), os.path.join(orig.ROOT, 'gfx', 'scene')
FRONT, NONE = 128, 227
WALKS = (0, 1, 2, 3, 4)
SIZES = {'town': (2048, 320), 'doors': (640, 80), 'rope': (128, 48), 'panes': (256, 64), 'cast': (384, 320), 'panel': (192, 24)}
PALETTES = {'town': 'town', 'doors': 'town', 'rope': 'town', 'panes': 'panes', 'cast': 'sprites', 'panel': 'panel'}

# Who has which slice of the sprite palette. A disguise of Sam has one of its own.
SLICES = {16: 8, 32: 9, 48: 10, 56: 11, 72: 12, 80: 13, 88: 14, 96: 13, 104: 15, 112: 14, 62: 12, 70: 12, 117: 15, 121: 15}


def cast_list():
    """(disguise or None, state, slice) of each picture. State 10 is Sam rolled up, 54 is the
    sniper when he fires. The game makes the others by turning these."""
    out = [(g, s, g) for g in range(8) for s in (*WALKS, 5, 6, 10)]
    out += [(None, 16 + s, 8) for s in (*WALKS, 8, 9, 10, 11)]
    out += [(None, 32 + s, 9) for s in (*WALKS, 8, 9, 10, 11)]
    out += [(None, b + s, SLICES[b]) for b in (48, 56, 72, 80, 88, 96, 104, 112) for s in WALKS]
    return out + [(None, s, SLICES[117 if s == 118 else 32 if s == 54 else s]) for s in (62, 70, 117, 118, 121, 54)]


MEM = orig.doors_set(orig.memory()[0])


def cast_shape(guise, state):
    mem = MEM if guise is None else orig.disguise(MEM, guise)
    if state == 10:
        out = [[0] * 24 for _ in range(40)]
        tiles = {(1, 1): (199, 170), (0, 2): (199, 2), (1, 2): (199, 3), (2, 2): (199, 4), (0, 3): (215, 181), (1, 3): (199, 6),
                 (2, 3): (199, 7), (0, 4): (215, 189), (1, 4): (215, 197)}
        for (x, y), (base, ref) in tiles.items():
            orig.tile_draw(mem, out, 8 * x, 8 * y, ref, base)
        for k in range(8):              # his arms over the middle
            o, a = mem[(215 + 2 * k) * 256 + 205], mem[(216 + 2 * k) * 256 + 205]
            v = (mem[(199 + 2 * k) * 256 + 6] | o) & a
            for b in range(8):
                out[24 + k][8 + b] = 2 if v & 128 >> b else 1
        return out
    if state == 54:                     # the gangster with his gun up
        mem = bytearray(mem)
        for page, ref in ((217, 234), (218, 0), (222, 235)):
            mem[page * 256 + 162] = ref
        state = 34
    out = orig.picture(mem, state)
    out = [row + [0] * (24 - len(row)) for row in out]
    return out + [[0] * 24 for _ in range(40 - len(out))]


def cells(mem, x0, y0, w, h):
    """(ink, front, start colour) for each pixel of w x h cells. Windows are empty."""
    n = 64 * w * h
    ink, front, start = bytearray(n), bytearray(n), bytearray(n)
    for y in range(h):
        for x in range(w):
            kind, attribute, lines, over, _ = orig.cell(mem, x0 + x, y0 + y)
            if kind == 2:
                continue
            bright = 8 if attribute & 64 else 0
            for line in range(8):
                at = (8 * y + line) * 8 * w + 8 * x
                for b in range(8):
                    i, f = lines[line] >> 7 - b & 1, over[line] >> 7 - b & 1
                    ink[at + b], front[at + b] = i, f
                    start[at + b] = (attribute & 7 if i else attribute >> 3 & 7) + bright + (FRONT if f else 0)
    return ink, front, start


def town():
    return cells(MEM, 0, 0, 256, 40)


def beside(parts, w, h):
    """Pictures of w x h, side by side."""
    return bytes(p[y * w + x] for y in range(h) for p in parts for x in range(w))


def doors():
    parts = [cells(orig.doors_set(MEM, (n,)), 8 * c, 30, 8, 10) for n, c in enumerate(orig.DOOR_COLUMN)]
    return tuple(beside([p[k] for p in parts], 64, 80) for k in range(3))


def rope():
    return cells(orig.doors_set(MEM, (), True), 208, 6, 16, 6)


def panes():
    """Codes of a pixel in a window. Bit 5: in front. 0 to 7 and 32 to 39 are shades of the
    colour of the room, dark to light. 8 to 31 and 40 to 63 are colours of their own.
    Returns ink, front, start."""
    ink, front, start = (bytearray(256 * 64) for _ in range(3))
    for n in range(256):
        for line, (o, a) in enumerate(orig.front_tile(MEM, n)):
            blank = MEM[(128 + line) * 256 + 159]
            for b in range(8):
                m, at = 128 >> b, (n // 32 * 8 + line) * 256 + n % 32 * 8 + b
                ink[at] = bool((blank | o) & a & m)
                front[at] = bool((o & a | ~a) & m)
                start[at] = (40 if ink[at] else 37) if front[at] else (8 if ink[at] else 5)
    return ink, front, start


def panel():
    """The five parts of the panel are one after the other, by columns of 24 lines."""
    data = b''.join(bytes(MEM[a:a + n]) for a, n in ((55040, 126), (55296, 126), (55552, 126), (55808, 126), (56064, 72)))
    ink = bytearray(192 * 24)
    for x in range(24):
        for y in range(24):
            for b in range(8):
                ink[y * 192 + 8 * x + b] = data[24 * x + y] >> 7 - b & 1
    start = bytes((16 * (0 if x < 64 else 1 if x < 160 else 2)) + (15 if ink[y * 192 + x] else 1) for y in range(24) for x in range(192))
    return ink, None, start


START = [(0, 0, 0), (0, 0, 182), (182, 0, 0), (182, 0, 182), (0, 182, 0), (0, 182, 182), (182, 182, 0),
         (182, 182, 182), (0, 0, 0), (0, 0, 255), (255, 0, 0), (255, 0, 255), (0, 255, 0), (0, 255, 255),
         (255, 255, 0), (255, 255, 255)]


def palette_of(name):
    """The colours of a set, from its file or the start."""
    path = os.path.join(orig.ROOT, 'gfx', 'palettes', name + '.nxp')
    if os.path.exists(path):
        with open(path, 'rb') as f:
            data = f.read()
        step = [0, 36, 73, 109, 146, 182, 219, 255]
        rgb = [(step[a >> 5], step[a >> 2 & 7], step[(a & 3) << 1 | b & 1]) for a, b in zip(data[::2], data[1::2])]
    elif name == 'panes':
        rgb = [(0, 32 * n, 32 * n) for n in range(8)] * 5
        rgb[8] = rgb[40 % len(rgb)] = (0, 0, 0)
    elif name == 'town':
        rgb = (START + [(0, 0, 0)] * 112) * 2
    else:
        rgb = [(0, 0, 0) if n % 16 == 15 else (255, 255, 255) if n % 16 else (90, 120, 160) for n in range(256)]
    rgb += [(0, 0, 0)] * (256 - len(rgb))
    rgb[NONE] = (255, 0, 255)
    return [v for colour in rgb for v in colour]


def read(path):
    with open(path, 'rb') as f:
        return f.read()


def pixels_of(name):
    im = Image.open(os.path.join(ART, name + '.png'))
    if im.mode != 'P' or im.size != SIZES[name]:
        sys.exit(f'{name}.png must be a palette PNG of {SIZES[name][0]} x {SIZES[name][1]}')
    return im.tobytes()


def tiles_of(width, w, h, columns, count):
    """The places of a picture's pixels, picture by picture."""
    for n in range(count):
        for y in range(h):
            for x in range(w):
                yield (n // columns * h + y) * width + n % columns * w + x


def to_mask(name):
    data, width = pixels_of(name), SIZES[name][0]

    def wrong(at, why):
        sys.exit(f'{name}.png: index {data[at]} at {at % width},{at // width} {why}')
    if name in ('town', 'doors', 'rope'):
        ink, front, _ = {'town': town, 'doors': doors, 'rope': rope}[name]()
        for at, v in enumerate(data):
            if v == NONE:
                wrong(at, 'is not for the town')
            if (v >= FRONT) != bool(front[at]) and ink is not None:
                wrong(at, 'is on the wrong side: the original has ' + ('a front' if front[at] else 'no front') + ' there')
        out = bytes(v ^ (255 if i else 0) for v, i in zip(data, ink))
        part = {'town': 256, 'doors': 64, 'rope': 128}[name]
        return b''.join(out[y * width + x:y * width + x + part] for x in range(0, width, part) for y in range(SIZES[name][1]))
    if name == 'panes':
        ink, front, _ = panes()
        for at, v in enumerate(data):
            if v > 63 or bool(v & 32) != bool(front[at]):
                wrong(at, 'is not a code for this place')
        return bytes(data[at] ^ (255 if ink[at] else 0) ^ (0 if front[at] else 0x55) for at in tiles_of(256, 8, 8, 32, 256))
    if name == 'panel':
        ink = panel()[0]
        half = [data[24 * 0 + at] & 15 ^ (15 if ink[at] else 6) for at in range(len(data))]
        out = bytearray()
        for x in range(24):
            for y in range(24):
                at = y * 192 + 8 * x
                out += bytes(half[at + b] << 4 | half[at + b + 1] for b in range(0, 8, 2))
        return bytes(out)
    out = bytearray()
    for n, (guise, state, slice_) in enumerate(cast_list()):
        shape = cast_shape(guise, state)
        for y in range(40):
            row = []
            for x in range(24):
                at = (n // 16 * 40 + y) * 384 + n % 16 * 24 + x
                v, o = data[at], shape[y][x]
                if v >> 4 != slice_:
                    wrong(at, f'is not of slice {slice_}')
                if (o == 0) != (v & 15 == 0):
                    wrong(at, 'does not have the shape of the original')
                row.append(0 if not o else v & 15 ^ (15 if o == 2 else 6))
            out += bytes(row[x] << 4 | row[x + 1] for x in range(0, 24, 2))
    return bytes(out)


def to_png(name):
    path, (width, height) = os.path.join(OUT, name + '.msk'), SIZES[name]
    mask = read(path) if os.path.exists(path) else None
    if name == 'cast':
        out = bytearray(width * height)
        for n, (guise, state, slice_) in enumerate(cast_list()):
            for y, line in enumerate(cast_shape(guise, state)):
                for x, o in enumerate(line):
                    v = 15 if o == 2 else o
                    if mask and o:
                        byte = mask[480 * n + 12 * y + x // 2]
                        v = (byte >> 4 if x % 2 == 0 else byte & 15) ^ (15 if o == 2 else 6)
                    out[(n // 16 * 40 + y) * 384 + n % 16 * 24 + x] = 16 * slice_ + v
    else:
        ink, front, out = {'town': town, 'doors': doors, 'rope': rope, 'panes': panes, 'panel': panel}[name]()
        if mask:
            out = bytearray(out)
            if name == 'panel':
                for x in range(192):
                    for y in range(24):
                        byte, i = mask[96 * (x // 8) + 4 * y + x % 8 // 2], ink[y * 192 + x]
                        out[y * 192 + x] = out[y * 192 + x] & 0xF0 | (byte >> 4 if x % 2 == 0 else byte & 15) ^ (15 if i else 6)
            else:
                w, h, columns = {'town': (256, 320, 8), 'doors': (64, 80, 10), 'rope': (128, 48, 1), 'panes': (8, 8, 32)}[name]
                for v, at in zip(mask, tiles_of(width, w, h, columns, width * height // (w * h))):
                    out[at] = v ^ (255 if ink[at] else 0) ^ (0x55 if name == 'panes' and not front[at] else 0)
    im = Image.new('P', (width, height))
    im.putpalette(palette_of(PALETTES[name]))
    im.putdata(bytes(out))
    return im


def main(argv):
    if not argv or argv[0] not in ('png', 'make', 'check'):
        sys.exit(__doc__)
    names = [a for a in argv[1:] if a != '--force'] or list(SIZES)
    if argv[0] == 'png':
        os.makedirs(ART, exist_ok=True)
        for name in names:
            path = os.path.join(ART, name + '.png')
            if os.path.exists(path) and '--force' not in argv:
                print(f'{name}.png is there already')
                continue
            to_png(name).save(path)
    elif argv[0] == 'make':
        os.makedirs(OUT, exist_ok=True)
        for name in names:
            with open(os.path.join(OUT, name + '.msk'), 'wb') as f:
                f.write(to_mask(name))
    else:
        wrong = [n for n in names if read(os.path.join(OUT, n + '.msk')) != to_mask(n)]
        sys.exit(f'not the same: {", ".join(wrong)}' if wrong else 0)


if __name__ == '__main__':
    main(sys.argv[1:])
