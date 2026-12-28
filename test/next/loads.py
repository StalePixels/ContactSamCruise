#!/usr/bin/env python3
"""What the start makes in RAM on the Next, against what the tools make of the same tape and masks.

usage: loads.py [--release]

The original's memory, the town with its windows empty, the doors, the rope and the cast must be those of
tools/map/orig.py and tools/scene.py. next.py says which variables it needs.
"""
import os
import sys

import next as nx

sys.path.insert(0, os.path.join(nx.ROOT, 'tools'))
import scene  # noqa: E402
from scene import orig  # noqa: E402


def main():
    build = 'release' if '--release' in sys.argv else 'debug'
    folder, said = nx.run('loads', build, seconds=60, probe='loads.lua')
    print(*[line for line in open(os.path.join(folder, 'mame.log')) if 'ready at' in line])
    ram = open(os.path.join(nx.OUT, 'loads.out'), 'rb').read()
    good = True

    def page(n):
        return (n - 48) * 8192

    def same(name, wrong, n):
        nonlocal good
        good &= not wrong
        print(f'{name}: {"equal, " + str(n) if not wrong else str(len(wrong)) + " wrong, the first at " + str(wrong[0])}')

    want = orig.doors_set(orig.memory()[0])
    want[0xE700:0xED00] = want[0x5B00:0x6100]
    # the page of the state is not compared: the view has put the fuses right in it
    same('memory', [hex(a) for a in range(0x5B00, 65536) if a >> 8 != 0x7F and ram[page(48) + a - 0x4000] != want[a]], 'bytes')
    pixels = scene.pixels_of('town')
    windows = {(x, y) for y in range(40) for x in range(256) if orig.cell(want, x, y)[0] == 2}
    same('town', [(x, y) for y in range(320) for x in range(2048) if (x // 8, y // 8) not in windows
                  and ram[page(96) + (x >> 8) * 81920 + y * 256 + (x & 255)] != pixels[y * 2048 + x]], 'pixels')
    doors = scene.pixels_of('doors')
    empty = [{(x, y) for y in range(10) for x in range(8) if orig.cell(orig.doors_set(want, (d,)), 8 * c + x, 30 + y)[0] == 2}
             for d, c in enumerate(orig.DOOR_COLUMN)]
    same('doors', [(d, x, y) for d in range(10) for y in range(80) for x in range(64) if (x // 8, y // 8) not in empty[d]
                   and ram[page(70 + d) + 64 * y + x] != doors[y * 640 + 64 * d + x]], 'pixels')
    rope = scene.pixels_of('rope')
    same('rope', [(x, y) for y in range(48) for x in range(128) if ram[page(80) + 128 * y + x] != rope[y * 128 + x]], 'pixels')
    cast, wrong = scene.pixels_of('cast'), []
    for n in range(128):
        at = page(81 + n // 10) + 256 + n % 10 * 768
        for y in range(40):
            for x in range(24):
                b = ram[at + 16 * y + x // 2]
                if (b & 15 if x & 1 else b >> 4) != cast[(n // 16 * 40 + y) * 384 + n % 16 * 24 + x] & 15:
                    wrong.append((n, x, y))
    same('cast', wrong, 'pictures')
    sys.exit(not good)


if __name__ == '__main__':
    main()
