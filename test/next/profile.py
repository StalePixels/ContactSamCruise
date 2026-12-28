#!/usr/bin/env python3
"""Where the CPU is while the program makes a picture.

usage: profile.py [--release] [--slow MS] NAME       MS: only pictures that take longer, 0 for all

NAME is a scenario, as for lockstep.py.
"""
import os
import sys

import lockstep
import next as nx

BANKS = {'view': 16, 'load': 17, 'folk': 22, 'sam': 23}


def main():
    build = 'release' if '--release' in sys.argv else 'debug'
    slow = sys.argv[sys.argv.index('--slow') + 1] if '--slow' in sys.argv else '0'
    nex = open(f'{nx.ROOT}/build/{build}/ContactSamCruise.nex', 'rb').read()
    at, signs = 512, []
    for bank in [5, 2, 0, 1, 3, 4, *range(6, 112)]:
        if nex[18 + bank]:
            signs += [f'{n}={int.from_bytes(nex[at:at + 4], "little")}' for n, b in BANKS.items() if b == bank]
            at += 16384
    os.environ.update(CRUISE_SIGNS=' '.join(signs), CRUISE_SLOW=slow, CRUISE_HERE=nx.HERE)
    was = nx.run
    nx.run = lambda name, *a, **k: was(name, *a, **{**k, 'probe': 'profile.lua'})
    name, ok, text, times = lockstep.run(sys.argv[-1], build, False)
    lines = [line.split() for line in open(os.path.join(nx.OUT, f'lock-{name}.out.prof'))]
    pictures = next(int(n) for n, what in lines if what == 'pictures')
    print(f'{name}: {pictures} pictures; ms a picture:')
    for n, what in lines[:30]:
        if what != 'pictures':
            print(f'{int(n) * .2 / pictures:7.2f}  {what}')


if __name__ == '__main__':
    main()
