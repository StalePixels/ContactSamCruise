#!/usr/bin/env python3
"""Paints art/scene/town.png, doors.png, rope.png and panes.png, and gfx/scene/rooms.bin.

The shapes come from the original: its lines, its areas and its colours. This program says what
each part is made of. It is dusk: the light is that of a red sky behind the roofs, of the lamps in
the street and of the rooms.
"""
import numpy as np

from common import orig, save, save_palette, scene
from palette import Indexes, TOWN
import os

W, H = 2048, 320
IX = Indexes()
NAMES = list(TOWN)

# The houses: first cell, end, and what they are of where the original has yellow, and white.
HOUSES = [(0, 8, 'rust', 'stone'), (8, 25, 'stone', 'stone'), (25, 32, 'brown', 'slate'), (32, 56, 'brown', 'pale'),
          (56, 104, 'gold', 'cream'), (104, 121, 'brick', 'pale'), (121, 125, 'brown', 'slate'), (125, 151, 'sand', 'pale'),
          (151, 163, 'brown', 'slate'), (163, 176, 'plum', 'slate'), (176, 208, 'stone', 'stone'), (208, 224, 'ochre', 'pale'),
          (224, 240, 'brown', 'pale'), (240, 256, 'rust', 'pale')]
FLAT = {'cream', 'pale', 'gold', 'slate', 'sand'}      # stucco or stone blocks, with no bricks
HUES = {1: 'blue', 2: 'red', 3: 'violet', 4: 'green', 5: 'teal'}
KERB = 313              # the line between pavement and road
STEPS = [(8, 16, 33, 40), (40, 48, 36, 39), (112, 120, 36, 39), (152, 160, 35, 39), (174, 184, 33, 40), (208, 216, 36, 39),
         (232, 240, 35, 39), (248, 256, 35, 39)]
LAMPS = [(233, 242, 198, 204), (988, 998, 199, 204), (1320, 1330, 199, 204)]      # in pixels
RAILS = [(32, 40, 35, 38), (48, 56, 35, 38), (104, 112, 35, 38), (184, 192, 35, 38)]


def composite(mem, x0, y0, w, h, windows=True):
    """ink, front, paper and ink colour, kind: arrays of h x w cells of 8 x 8."""
    shape = (8 * h, 8 * w)
    ink, front, paper, pen, kind = (np.zeros(shape, np.uint8) for _ in range(5))
    for y in range(h):
        for x in range(w):
            k, a, lines, over, _ = orig.cell(mem, x0 + x, y0 + y)
            s = np.s_[8 * y:8 * y + 8, 8 * x:8 * x + 8]
            kind[s], paper[s], pen[s] = k, a >> 3 & 7, a & 7
            ink[s] = np.unpackbits(np.array(lines, np.uint8)).reshape(8, 8)
            front[s] = np.unpackbits(np.array(over, np.uint8)).reshape(8, 8)
    return ink, front, paper, pen, kind


def around(a, n):
    """The sum over a square of 2n + 1."""
    p = np.pad(a.astype(np.int32), n, mode='edge')
    c = np.pad(p.cumsum(0).cumsum(1), ((1, 0), (1, 0)))
    k = 2 * n + 1
    return c[k:, k:] - c[:-k, k:] - c[k:, :-k] + c[:-k, :-k]


def chequer(ink):
    """Where the original shades with a pattern of dots."""
    dx = np.zeros_like(ink)
    dy = np.zeros_like(ink)
    dx[:, 1:] = ink[:, 1:] ^ ink[:, :-1]
    dy[1:] = ink[1:] ^ ink[:-1]
    n = around(ink, 2)
    busy = around(dx, 2) + around(dy, 2)
    dots = (busy >= 24) & (n >= 6) & (n <= 19)
    # a pixel alone among others, near more of them, is the edge of such a pattern
    p = np.pad(ink, 1, mode='edge')
    alone = (p[:-2, 1:-1] != ink) & (p[2:, 1:-1] != ink) & (p[1:-1, :-2] != ink) & (p[1:-1, 2:] != ink)
    return dots | alone & (around(alone, 3) >= 5)


def areas(mask):
    """The size of the 4-connected area that each pixel of mask is in."""
    h, w = mask.shape
    label = np.zeros((h, w), np.int32)
    parent, last = [0], []

    def root(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i
    for y in range(h):
        row = np.concatenate(([0], mask[y].astype(np.int8), [0]))
        edge = np.flatnonzero(np.diff(row))
        runs = []
        j = 0
        for a, b in zip(edge[::2], edge[1::2]):
            n = 0
            while j < len(last) and last[j][1] <= a:
                j += 1
            i = j
            while i < len(last) and last[i][0] < b:
                r = root(last[i][2])
                if n and r != n:
                    parent[max(r, n)] = min(r, n)
                    n = min(r, n)
                else:
                    n = r
                i += 1
            if not n:
                n = len(parent)
                parent.append(n)
            runs.append((a, b, n))
            label[y, a:b] = n
        last = runs
    roots = np.array([root(i) for i in range(len(parent))])
    label = roots[label]
    return np.where(mask, np.bincount(label.ravel(), minlength=len(parent))[label], 0)


def noise(x, y):
    """A fixed random number from 0 to 255 for a place."""
    v = (x * 73856093) ^ (y * 19349663)
    v = (v ^ v >> 13) * 1274126177 & 0x7FFFFFFF
    return v >> 8 & 255


class Picture:
    """What each pixel is of: a ramp and a shade."""

    def __init__(self, shape):
        self.ramp = np.zeros(shape, np.uint8)
        self.shade = np.zeros(shape, np.int8)

    def put(self, where, name, shade):
        self.ramp[where] = NAMES.index(name)
        self.shade[where] = shade[where] if isinstance(shade, np.ndarray) else shade


def sky(yy, xx):
    """Bands from night to the last light. Long thin clouds lie a step beside them."""
    band = np.clip((yy - 12) * 18 // 150, 0, 17)
    cloud = np.zeros(yy.shape, bool)
    r = np.random.RandomState(7)
    for _ in range(60):
        cx, cy, w = r.randint(0, W), r.randint(40, 200), r.randint(60, 240)
        for k in range(4):
            x, y = cx + r.randint(-w // 2, w // 2), cy + r.randint(-3, 4)
            cloud |= ((xx - x) / (w / 2)) ** 2 + ((yy - y) / r.randint(2, 5)) ** 2 < 1
    return np.clip(band - cloud * (band > 5) + cloud * (band <= 5), 0, 17)


def paint(mem, x0=0, y0=0, w=256, h=40):
    ink, front, paper, pen, kind = composite(mem, x0, y0, w, h)
    yy, xx = np.mgrid[8 * y0:8 * (y0 + h), 8 * x0:8 * (x0 + w)]
    cx, cy = xx >> 3, yy >> 3
    p = Picture(ink.shape)
    dots = chequer(ink)
    solid = around(ink, 1) == 9
    solid = around(solid, 1) > 0                # areas of ink at least 3 thick
    solid &= ink.astype(bool)
    size = areas(ink == 0)
    lines = around(ink, 1) > 0
    house = np.zeros(ink.shape, np.int32)
    for n, (a, b, _, _) in enumerate(HOUSES):
        house[(cx >= a) & (cx < b)] = n
    wall = np.zeros(ink.shape, bool)
    facade = kind >= 1

    # --- the sky, and what is behind the houses
    back = kind == 0
    heaven = back & np.isin(paper, (1, 3, 5)) & (yy < 250)
    p.put(np.ones(ink.shape, bool), 'night', 1)
    s = sky(yy, xx)
    p.put(heaven, 'sky', s)
    p.put(heaven & solid & (yy > 100), 'night', 1)
    p.put(heaven & (ink == 1) & ~dots & ~solid, 'night', 2)
    # a far tower, which the original has as dots of black
    tower = heaven & (pen == 0) & (around(dots, 4) > 40)
    p.put(tower, 'slate', 1)
    star = heaven & (noise(xx, yy) == 3) & (noise(yy, xx) < 60) & (yy < 120) & ~lines
    p.put(star, 'star', (noise(xx + 5, yy) & 1).astype(np.int8))

    # --- walls
    for n, (a, b, yellow, white) in enumerate(HOUSES):
        for colour, name in ((6, yellow), (7, white)):
            here = (house == n) & (paper == colour) & ~heaven & (yy < 304)
            tone = np.full(ink.shape, 3, np.int8)
            if name not in FLAT:
                course = yy >> 2
                joint = (yy & 3 == 3) | ((xx + 4 * (course & 1)) & 7 == 7)
                one = noise((xx + 4 * (course & 1)) >> 3, course)
                tone = np.where(joint, 2, np.where(one < 40, 4, np.where(one > 225, 2, 3))).astype(np.int8)
            elif name in ('sand', 'pale'):              # blocks of stone
                course = yy // 12
                joint = (yy % 12 == 11) | ((xx + 12 * (course & 1)) % 24 == 23)
                tone = np.where(joint, 3, 4).astype(np.int8)
            else:
                tone[:] = 4
            clean = ~lines | dots
            p.put(here & facade, name, 3 if name not in FLAT else 4)
            p.put(here & facade & clean, name, tone)
            p.put(here & ~facade, name, 2)
            p.put(here & (ink == 1), name, 1)
            p.put(here & dots, name, 2)
            wall |= here & facade

    # --- frames, sills and cornices: small areas that a line goes round
    small = wall & (ink == 0) & (size < 700) & ~dots
    p.put(small, 'trim', 2)
    light = np.zeros_like(ink)
    light[1:] = ink[:-1]
    p.put(small & (light == 1), 'trim', 3)
    roof = wall & (ink == 0) & ~dots & np.isin(cy, (11, 16, 10)) & (size >= 700) & (size < 9000)
    p.put(roof, 'trim', 2)

    # --- the ground
    ground = back & (paper == 7) & ((yy >= 296) | (yy >= 262) & (cx >= 163) & (cx < 176)) | (kind == 1) & (paper == 7) & (yy >= 304)
    slab = ((xx + (yy - 296) // 2) % 40 == 0) | (yy == 304)
    p.put(ground & (yy < KERB), 'walk', np.where(slab, 2, 3).astype(np.int8))
    p.put(ground & (yy >= KERB), 'road', np.where(noise(xx, yy) < 24, 3, 2).astype(np.int8))
    p.put(ground & (yy == KERB - 2), 'walk', 4)
    p.put(ground & (ink == 1), 'road', 0)

    for a, b, c, d in STEPS:
        r = (cx >= a) & (cx < b) & (cy >= c) & (cy < d) & (paper == 7) & (yy < 316)
        r &= ~((ink == 0) & (size > 150))
        p.put(r & (ink == 0), 'step', 3)
        p.put(r & (ink == 0) & (light == 1), 'step', 4)
        p.put(r & dots, 'step', 2)
        p.put(r & (ink == 1) & ~dots, 'step', 0)
    for a, b, c, d in RAILS:
        r = (cx >= a) & (cx < b) & (cy >= c) & (cy < d) & (yy < 304)
        p.put(r & (ink == 1), 'iron', 0)
        p.put(r & (ink == 0) & (size < 700), 'iron', 2)

    for a, b, c, d in LAMPS:
        r = (xx >= a) & (xx < b) & (yy >= c) & (yy < d) & (ink == 0)
        p.put(r, 'gold', 4)

    # --- things with a colour of their own
    for colour, name in HUES.items():
        r = (paper == colour) & ~heaven & ~((kind == 0) & (yy < 236) & (colour == 5)) & (kind != 3)
        p.put(r & (ink == 0), name, 3)
        p.put(r & (ink == 0) & (light == 1), name, 4)
        p.put(r & (ink == 1), name, 1)
        p.put(r & dots, name, 2)
        r = (pen == colour) & (ink == 1) & np.isin(paper, (0, 6, 7)) & ~heaven
        p.put(r, name, 3)
    neon = (pen == 1) & (ink == 1) & (paper == 7) & (cx >= 56) & (cx < 104)
    p.put(neon, 'blue', 4)
    p.put(neon & (around(ink, 1) < 9), 'blue', 3)
    p.put((kind == 1) & (paper == 5) & (yy < 140) & (cx >= 200), 'sky', s)        # beside a slope
    # the wire of the catwalk, with the sky behind it
    wire = (kind == 3) & (paper == 5)
    p.put(wire, 'sky', s)
    p.put(wire & (front == 1), 'iron', 2)
    p.put(solid & facade & ~neon & ~np.isin(pen, (1, 2, 3, 4, 5)), 'night', 1)
    p.put(solid & back & (yy >= 100) & (yy < 300), 'night', 0)
    p.put(solid & back & (yy >= 236) & (yy < 300) & (around(ink, 6) > 150), 'night', 1)
    return p, front, kind


def indexed(p, front, kind):
    """Pixels as (ramp, shade, front), counted; the windows are 0."""
    p.shade = np.clip(p.shade, 0, np.array([len(TOWN[n]) for n in NAMES])[p.ramp] - 1)
    key = p.ramp.astype(np.int32) * 64 + p.shade * 2 + front
    for k in np.unique(key[kind != 2]):
        IX.add(NAMES[k >> 6], k >> 1 & 31, k & 1)
    return key


def finish(key, kind, table):
    look = np.zeros(64 * len(NAMES), np.uint8)
    for (name, shade, front), i in table.items():
        look[NAMES.index(name) * 64 + shade * 2 + front] = i
    return np.where(kind == 2, 0, look[key])


# --- windows ------------------------------------------------------------------
#
# A code of a tile: 0 to 7 the room behind people, 32 to 39 the same colour in front, 8 to 31 and
# 40 to 63 fixed colours. rooms.bin has 64 indexes for each paper colour of the Spectrum, 0 to 15.
ROOMS = {1: 'aqua', 2: 'rose', 3: 'rose', 4: 'jade', 5: 'aqua', 6: 'amber', 7: 'lamp', 0: 'glass'}
FIXED = {8: ('night', 1), 9: ('night', 2), 40: ('night', 0), 41: ('trim', 1), 42: ('trim', 2), 43: ('trim', 3), 44: ('glass', 0), 45: ('glass', 1),
         46: ('glass', 2), 47: ('glass', 3), 48: ('iron', 1), 49: ('iron', 2)}


def panes():
    ink, front, _ = scene.panes()
    ink, front = (np.array(a, np.uint8).reshape(64, 256) for a in (ink, front))
    out = np.zeros((64, 256), np.uint8)
    for n in range(256):
        s = np.s_[n // 32 * 8:n // 32 * 8 + 8, n % 32 * 8:n % 32 * 8 + 8]
        i, f = ink[s], front[s]
        yy, xx = np.mgrid[0:8, 0:8]
        off = n & 32
        v = np.where(f == 1, np.where(i == 1, 40, 42), np.where(i == 1, 8, 5))
        if f.all() and off:                     # a dark window: the last of the sky is in it
            v = np.where(i == 1, np.where((xx + yy) % 8 < 2, 46, 45), 42)
        elif off:
            v = np.where((f == 1) & (i == 1), 45, v)
        else:                                   # curtains and blinds have the light behind them
            busy = around(i, 1)
            v = np.where((f == 1) & (i == 1) & (busy < 7), 33, v)
            v = np.where((f == 1) & (i == 1) & (busy >= 7), 41, v)
        out[s] = v
    return out


def rooms(table=None):
    """The 64 colours of each room. Without a table, only counts what is in use."""
    out = bytearray()
    for a in range(16):
        name, row = ROOMS[a & 7], [IX.add('black', 0, False)] * 64
        for k in range(8):
            shade = min(k, 5 if a & 8 else 4)
            row[k], row[32 + k] = IX.add(name, shade, False), IX.add(name, shade, True)
        for k, (n, shade) in FIXED.items():
            row[k] = IX.add(n, shade, k >= 32)
        if table:
            out += bytes(table[r] for r in row)
    return bytes(out)


def main():
    mem = scene.MEM
    parts = [paint(mem)]
    for n, c in enumerate(orig.DOOR_COLUMN):
        x = min(max(8 * c - 8, 0), 256 - 24)
        q, f, k = paint(orig.doors_set(mem, (n,)), x, 24, 24, 16)
        s = np.s_[48:128, 8 * (8 * c - x):8 * (8 * c - x) + 64]
        q.ramp, q.shade = q.ramp[s], q.shade[s]
        parts.append((q, f[s], k[s]))
    q, f, k = paint(orig.doors_set(mem, (), True), 200, 0, 32, 20)
    s = np.s_[48:96, 64:192]
    q.ramp, q.shade = q.ramp[s], q.shade[s]
    parts.append((q, f[s], k[s]))
    keys = [(indexed(*x), x[2]) for x in parts]
    rooms()
    table, colours = IX.table(), IX.colours()
    done = [finish(key, kind, table) for key, kind in keys]
    save('art/scene/town.png', done[0], colours)
    save('art/scene/doors.png', np.concatenate(done[1:11], 1), colours)
    save('art/scene/rope.png', done[11], colours)
    save_palette('town', colours)
    data = rooms(table)
    with open(os.path.join(scene.OUT, 'rooms.bin'), 'wb') as f:
        f.write(data)
    codes = panes()
    save('art/scene/panes.png', codes, {i: colours[data[64 * 5 + i]] for i in range(64)})
    print(sum(1 for i in table.values() if i < 128), 'colours behind,', sum(1 for i in table.values() if i >= 128), 'in front')


if __name__ == '__main__':
    main()
