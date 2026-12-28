#!/usr/bin/env python3
"""The rules on the Next beside the original, and the time that each picture takes.

usage: lockstep.py [--release] [--60] [NAME ...]

A NAME is a scenario of test/rules/rules.py with a log in build/test. The program gets the random numbers,
frame counts, keys and changes of the log. After each pass, its state must be the original's. next.py says
which variables it needs.
"""
import os
import re
import sys
from concurrent.futures import ThreadPoolExecutor

import next as nx

NAMES = ['demo', 'play11', 'hands1', 'law1', 'tour1', 'gangs2']
SIZE = 256 + 7 * 125 + 9 * 32
SKIP = [(32512, 32641), (32680, 32681), (32712, 32713), (32714, 32719), (32734, 32736)]
LIMIT = 1500


def address(i):
    if i < 256:
        return 32512 + i
    i -= 256
    return (215 + i // 125) * 256 + i % 125 if i < 875 else (222 + (i - 875) // 32) * 256 + (i - 875) % 32


ADDRESSES = [address(i) for i in range(SIZE)]
LOOK = [i for i, a in enumerate(ADDRESSES) if not any(x <= a < y for x, y in SKIP)]


def quiet(i, ours):
    """The low byte of a routine says nothing when the high one is 0."""
    a = ADDRESSES[i]
    n = a & 255 if a >> 8 >= 222 else (a & 255) % 25
    return 215 <= a >> 8 < 230 and n in (8, 14, 18) and not ours[i + 1]


def run(name, build, sixty):
    log = open(os.path.join(nx.OUT, name + '.log'), 'rb').read()
    states, events, at = [], [], log.index(b'\n') + 1
    mode = log[2:at].decode().strip()
    while at < len(log) and len(states) < LIMIT:
        end = log.index(b'\n', at)
        line, at = log[at:end].decode('latin1'), end + 1
        if line[0] == 'P':
            states.append(log[at:at + SIZE])
            at += SIZE + 1
            events.append('P')
        elif line[0] in 'RFKW':
            events.append(line)
    base = 'lock-' + name
    with open(os.path.join(nx.OUT, base + '.events'), 'w') as f:
        f.write('\n'.join(events) + '\n')
    out = os.path.join(nx.OUT, base + '.out')
    for p in (out, out + '.txt'):
        if os.path.exists(p):
            os.remove(p)
    folder, said = nx.run(base, build, sixty, seconds=420, probe='lockstep.lua',
                          env={'CRUISE_EVENTS': os.path.join(nx.OUT, base + '.events'), 'CRUISE_MODE': mode}.items())
    if not os.path.exists(out):
        return name, False, said[-300:], []
    data = open(out, 'rb').read()
    text = open(out + '.txt').read().splitlines() if os.path.exists(out + '.txt') else ['it did not end']
    times = [tuple(float(x) for x in line.split()) for line in text[1:] if re.match(r'\d', line)]
    for n in range(len(data) // SIZE):
        ours = data[n * SIZE:n * SIZE + SIZE]
        wrong = [i for i in LOOK if ours[i] != states[n][i] and not quiet(i, ours)]
        if wrong:
            return name, False, f'pass {n + 1}: ' + ', '.join(
                f'{ADDRESSES[i]} (person {ADDRESSES[i] >> 8}, byte {ADDRESSES[i] & 255}) is {ours[i]}, not {states[n][i]}' for i in wrong[:6]), times
    return name, text[0] in ('END',), f'{len(data) // SIZE} passes, {text[0]}', times


def main():
    build, sixty = 'release' if '--release' in sys.argv else 'debug', '--60' in sys.argv
    names = [a for a in sys.argv[1:] if a[0] != '-'] or NAMES
    good = True
    with ThreadPoolExecutor(int(os.environ.get('CRUISE_JOBS', '6'))) as pool:
        for name, ok, text, times in pool.map(lambda n: run(n, build, sixty), names):
            print(f'{name}: {"equal" if ok else "DIFFERENT"}: {text}')
            good &= ok
            # pictures of play only: the first scene is slow on purpose
            work = sorted(w for p, w, whole in times if p > 60)
            if work:
                frame = 16.7 if sixty else 20
                late = sum(1 for p, w, whole in times if p > 60 and whole > 1.5 * frame)
                print(f'    {len(work)} pictures, {late} late; work in ms: mean {sum(work) / len(work):.1f}, '
                      f'99 % {work[int(.99 * len(work))]:.1f}, most {work[-1]:.1f}')
    sys.exit(not good)


if __name__ == '__main__':
    main()
