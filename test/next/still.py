#!/usr/bin/env python3
"""Every pixel of the town and the people on the screen, against one that this program puts together.

usage: still.py [--release] [NAME:PASS ...]

It runs a scenario to a pass as lockstep.py does, stops the rules there, and takes the picture. The other
picture comes from the state in the original's memory, art/scene/ and the depth of each pixel: somebody
indoors is behind what has an index of 128 and more.
"""
import glob
import os
import sys

import lockstep
import next as nx

sys.path.insert(0, os.path.join(nx.ROOT, 'tools'))
import scene  # noqa: E402
from scene import orig  # noqa: E402
from PIL import Image  # noqa: E402

CASES = ['gangs2:700', 'play11:420', 'play11:1210', 'tour1:900', 'tour2:1300', 'hit:900', 'law1:1100', 'hands1:1000', 'escape2:800', 'notes:600']


def colours(name):
    p = Image.open(os.path.join(scene.ART, name + '.png')).getpalette()
    return [tuple(p[3 * i:3 * i + 3]) for i in range(256)]


TOWN, DOORS, ROPE, PANES, CAST = (scene.pixels_of(n) for n in ('town', 'doors', 'rope', 'panes', 'cast'))
ROOMS = open(os.path.join(scene.OUT, 'rooms.bin'), 'rb').read()
LIST = {(g, s): n for n, (g, s, _) in enumerate(scene.cast_list())}


def painted(guise, state):
    n = LIST[guise, state]
    out = [[CAST[(n // 16 * 40 + y) * 384 + n % 16 * 24 + x] for x in range(24)] for y in range(40)]
    return [[v if v & 15 else 0 for v in row] for row in out]


def turned(guise, s):
    """A picture that the program makes: the tiles of another one, turned. The numbers of the tiles in the
    original's tables say where each one goes."""
    ball = s in (9, 15, 31)
    turns = {15: 1, 9: 2, 31: 3}.get(s, 3)      # to the left
    w, h = (5, 3) if s & 7 == 7 else (3, 5)
    mem, out = scene.MEM, [[0] * 40 for _ in range(40)]
    # tile number: its place in the picture that is not turned
    if ball:
        source, places = painted(guise, 10), {242: (1, 1), 239: (0, 2), 240: (1, 2), 241: (2, 2), 245: (0, 3), 243: (1, 3), 244: (2, 3), 246: (0, 4), 247: (1, 4)}
    else:
        source, places = painted(guise if s < 8 else None, s & 120), {248 + 4 * c + r: (c, r + 1) for c in (0, 1) for r in range(4)}
    for c in range(w):
        for r in range(h):
            ref = mem[(215 + c * h + r) * 256 + (128 | s)]
            if not ref:
                continue
            x0, y0 = places[ref]
            tile = [[source[8 * y0 + y][8 * x0 + x] for x in range(8)] for y in range(8)]
            for _ in range(turns):
                tile = [[tile[x][7 - y] for x in range(8)] for y in range(8)]
            for y in range(8):
                out[8 * r + y][8 * c:8 * c + 8] = tile[y]
    return [row[:8 * w] for row in out[:8 * h]]


def person(mem, state, guise):
    """Rows of indexes of the sprite palette, 0 for the ground."""
    s = state & 127
    if s & 7 == 7 or s == 9:
        out = turned(guise, s)
    else:
        out = painted(guise if s < 16 else None, 34 if s == 54 and mem[57014] != 235 else s)
    if s == 121:
        out = [row[:16] for row in out]
    return [row[::-1] for row in out] if state & 128 else out


def picture(mem, got):
    """In a stride on a stair somebody shows half a cell lower. The state does not say if he goes up or
    level, so then both are right."""
    left, top = mem[32766], mem[32767]
    out = [[0] * 256 for _ in range(160)]
    opened = {d for d, c in enumerate(orig.DOOR_COLUMN) if not mem[48384 + c] & 4}
    for y in range(20):
        for x in range(32):
            cx, cy = left + x, top + y
            for d in range(10):
                if d in opened and cx >> 3 == orig.DOOR_COLUMN[d] and cy >= 30:
                    source, at, width = DOORS, 640 * 8 * (cy - 30) + 64 * d + 8 * (cx & 7), 640
                    break
            else:
                source, at, width = TOWN, 2048 * 8 * cy + 8 * cx, 2048
                if mem[47386] != 11 and 208 <= cx < 224 and 6 <= cy < 12:
                    source, at, width = ROPE, 128 * 8 * (cy - 6) + 8 * (cx - 208), 128
            shown = mem
            fuse = mem[0x7F00 + mem[65472 + (cx >> 3)]]
            if fuse:
                shown = bytearray(mem)
                shown[(184 + cy // 6) * 256 + 64 + (cx >> 3)] |= 32
            kind, attribute, _, _, front = orig.cell(shown, cx, cy)
            for line in range(8):
                for b in range(8):
                    if kind == 2:
                        code = PANES[(front // 32 * 8 + line) * 256 + front % 32 * 8 + b]
                        v = ROOMS[64 * (attribute >> 3 & 15) + code]
                    else:
                        v = source[at + width * line + b]
                    out[8 * y + line][8 * x + b] = v
    town, cast = colours('town'), colours('cast')
    done = [[town[v] for v in row] for row in out]
    for z in (1, 2, 4):
        for n in range(215, 231):
            p = mem[256 * n:256 * n + 8]
            if p[4] != z:
                continue
            sx, sy = 8 * (p[1] - left), 8 * (p[2] - top)
            if not (-40 < sx < 256 and -40 < sy < 160):
                continue
            who = person(mem, p[0], mem[32713])
            low = 304 - 8 * p[2] if p[0] & 127 == 54 else 40
            tries = []
            for down in (0, 4) if p[0] & 1 and p[7] else (0,):
                new = {}
                for y, row in enumerate(who[:max(low, 0)]):
                    for x, v in enumerate(row):
                        at = sx + x, sy + y + down
                        if v and 0 <= at[0] < 256 and 0 <= at[1] < 160 and not (z == 1 and out[at[1]][at[0]] >= 128):
                            new[at] = cast[v]
                tries.append((sum(1 for at, c in new.items() if got[at] != c), new))
            for (x, y), c in min(tries, key=lambda t: t[0])[1].items():
                done[y][x] = c
    return done


def run(case, build):
    name, still = case.split(':')
    was = nx.run
    out = os.path.join(nx.OUT, f'lock-{name}')
    folder = {}

    def run_still(n, *a, **k):
        env = dict(k.pop('env'), CRUISE_STILL=still, CRUISE_HERE=nx.HERE, CRUISE_OUT=os.path.join(nx.OUT, f'still-{name}-{still}'))
        folder['is'], said = was(f'still-{name}-{still}', *a, **{**k, 'probe': 'still.lua', 'env': env.items()})
        return folder['is'], said
    lockstep.nx = type('Nx', (), {**vars(nx), 'run': staticmethod(run_still)})
    lockstep.run(name, build, False)
    mem = bytearray(16384) + open(os.path.join(nx.OUT, f'still-{name}-{still}.mem'), 'rb').read()
    shot = Image.open(sorted(glob.glob(folder['is'] + '/snap/**/*.png', recursive=True))[-1]).convert('RGB')
    shot = shot.resize((360, 288), Image.NEAREST).crop((48, 48, 304, 208))
    got = shot.load()
    want = picture(mem, got)
    wrong = [(x, y) for y in range(160) for x in range(256) if max(abs(a - b) for a, b in zip(got[x, y], want[y][x])) > 8]
    im = Image.new('RGB', (768, 160))
    im.paste(shot, (0, 0))
    im.putdata([im.getpixel((x, y)) if x < 256 else want[y][x - 256] if x < 512 else (255, 0, 0) if (x - 512, y) in set(wrong) else (0, 0, 0)
                for y in range(160) for x in range(768)]) if wrong else None
    im.save(os.path.join(nx.OUT, f'still-{name}-{still}.png'))
    return case, wrong


def main():
    build = 'release' if '--release' in sys.argv else 'debug'
    good = True
    for case in [a for a in sys.argv[1:] if a[0] != '-'] or CASES:
        case, wrong = run(case, build)
        good &= not wrong
        print(f'{case}: {"equal" if not wrong else str(len(wrong)) + " pixels differ, the first at " + str(wrong[0])}')
    sys.exit(not good)


if __name__ == '__main__':
    main()
