#!/usr/bin/env python3
"""The time of a pass: fits the constants of src/main.c to logs of the original. Run rules.py first.

It takes the passes that last longer than a frame, because the original waits after a shorter one."""
import os
import re

import numpy as np

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), 'build', 'test')
NAMES = ('play11', 'play12', 'play21', 'law1', 'gangs2', 'tour1', 'demo', 'phones1', 'hands1', 'notes')
FRAME = 69888

rows, times = [], []
for name in NAMES:
    with open(os.path.join(OUT, name + '.cells')) as f:
        cells = {int(line.split()[0]): [int(v) for v in line.split()[1:]] for line in f}
    with open(os.path.join(OUT, name + '.log'), 'rb') as f:
        log = f.read()
    for n, t in re.findall(rb'\nT (\d+) (\d+)\n', log):
        c = cells.get(int(n))
        if c and not c[5] and FRAME + 1200 < int(t) < 900000:      # no other sound and no scroll
            rows.append([1] + c[:5])
            times.append(int(t))
x, y = np.array(rows, float), np.array(times, float)
with np.errstate(all='ignore'):
    k = np.linalg.lstsq(x, y, rcond=None)[0]
    for _ in range(10):
        w = 1 / np.maximum(np.abs(y - x @ k), 2000)
        k = np.linalg.solve((x.T * w) @ x, (x.T * w) @ y)
    off = np.abs(y - x @ k)
print('T-states: %.0f, for a cell of the kinds 0 to 3 %.0f, %.0f, %.0f, %.0f, for a step sound %.0f' % tuple(k))
print(f'{len(y)} passes, half of them within {np.median(off):.0f} T-states')
