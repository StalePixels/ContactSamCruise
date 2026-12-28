#!/usr/bin/env python3
"""Paints art/scene/panel.png: the logo, the things and the box of the scores."""
from common import save, save_palette, scene
from palette import panel_table


def main():
    ink = scene.panel()[0]
    rows = []
    for y in range(24):
        row = bytearray()
        for x in range(192):
            slice_ = 0 if x < 64 else 1 if x < 160 else 2
            ground = 2 if y == 0 else 3 if y == 23 else 1
            if not ink[192 * y + x]:
                c = ground
            elif slice_ == 0:
                c = 5 if y < 11 else 4
            elif slice_ == 2:
                c = 4
            elif y >= 16:
                c = 8 if x < 128 else 7                     # kits, keys
            else:
                c = {0: 10, 1: 11, 2: 12, 3: 13, 4: 14, 5: 9}[(x - 64) // 16]
            row.append(16 * slice_ + c)
        rows.append(row)
    save('art/scene/panel.png', rows, panel_table())
    save_palette('panel', panel_table())


if __name__ == '__main__':
    main()
