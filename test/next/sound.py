#!/usr/bin/env python3
"""The length and the changes of the speaker in each sound, against docs/map.md.

usage: sound.py [--release]

It runs scenarios with the sounds, and takes each unbroken sound from the levels for the DAC.
"""
import os
import sys

import lockstep
import next as nx


def sweep(n, p, step, base):
    t = 0
    for _ in range(n):
        t, p = t + 13 * (p or 256) + base, (p + step) % 256
    return t


STEP = 7 * 2532
THING = 253 * (13 * 144 + 33 + 10 * (13 * 111 + 33) + 9 * (13 * 16 + 33))
# scenario: sound, its T-states, in slow memory
CASES = {'notes': ('banknote', sweep(1273, 249, -1, 44), True), 'shots1': ('hit', sweep(255, 253, -3, 56), True),
         'play11': ('step', STEP, False), 'story': ('thing', THING, False)}


def main():
    build, good = 'release' if '--release' in sys.argv else 'debug', True
    os.environ['CRUISE_HERE'] = nx.HERE
    was = nx.run
    nx.run = lambda name, *a, **k: was(name, *a, **{**k, 'probe': 'sound.lua'})
    for name, (what, want, slow) in CASES.items():
        lockstep.run(name, build, False)
        data, at, lines = open(os.path.join(nx.OUT, f'lock-{name}.out.levels'), 'rb').read(), 0, bytearray()
        while at < len(data):
            n = data[at] | data[at + 1] << 8
            lines += data[at + 2:at + 2 + n]
            at += 2 + n
        # runs of lines with a sound: silence is 0x80 for more lines than the longest half wave
        runs, start, quiet = [], None, 0
        for i, v in enumerate(lines):
            if v != 0x80:
                start = i if start is None else start
                quiet = 0
            elif start is not None:
                quiet += 1
                if quiet > (40 if slow else 20):
                    runs.append(i - quiet - start + 1)
                    start = None
        want_lines = want * (1.27 if slow else 1) / 224
        near = min(runs, key=lambda r: abs(r - want_lines))
        ok = abs(near - want_lines) < .03 * want_lines + 14
        good &= ok
        print(f'{what}: {near} lines, {want_lines:.0f} by the map{"" if ok else ": WRONG"}')
    sys.exit(not good)


if __name__ == '__main__':
    main()
