#!/usr/bin/env python3
"""Paints art/scene/cast.png.

A figure of the original is black lines with a white edge round them. Here the edge is the outline,
and each part of the figure has a colour of its own: hat, hair, face, coat, legs, shoes.
"""
from common import save, save_palette, scene
from palette import cast_table

OUTLINE, SKIN_2, SKIN, HAT_2, HAT, COAT_2, COAT, COAT_3, LEG_2, LEG, SHOE, TRIM, HAIR, LIGHT = 1, 2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15

# For each base: the first row of the head, the last of the hat, of the face, of the coat, and of a
# skirt, and if the legs are bare.
BODY = {0: (6, 11, 15, 32, 32), 16: (8, 11, 15, 29, 29), 32: (8, 12, 15, 29, 29), 48: (8, 7, 15, 30, 30), 56: (10, 9, 15, 28, 28),
        72: (9, 8, 14, 22, 29), 80: (7, 12, 15, 31, 31), 88: (8, 7, 14, 31, 31), 96: (9, 10, 14, 23, 30), 104: (8, 11, 15, 29, 29),
        112: (8, 10, 14, 27, 27)}


def figure(shape, state):
    h, w = 40, 24

    def at(x, y):
        return shape[y][x] if 0 <= x < w and 0 <= y < h else 0
    carries = (state & 120) in (24, 40)
    base = 32 if state == 54 else 0 if state in (6, 10) else (state & 120) - 8 * carries
    down = 8 if state in (6, 10) else 0
    top, hat, face, coat, skirt = (v + down for v in BODY[base])
    if state in (6, 10):
        coat = skirt = 33 if state == 6 else 36
    back = 4 if state & 1 and (state & 7) < 4 else 0      # a picture of a stride is half a cell further on
    out = [[0] * w for _ in range(h)]
    for y in range(h):
        for x in range(w):
            v = shape[y][x]
            if not v:
                continue
            four = [at(x - 1, y), at(x + 1, y), at(x, y - 1), at(x, y + 1)]
            ink = sum(at(x + i, y + j) == 2 for i in (-1, 0, 1) for j in (-1, 0, 1))
            edge = v == 1 and 0 in four
            deep = v == 2 and 1 not in four and 0 not in four       # inside black cloth
            lit = at(x - 1, y) != v and x > 0                       # the light comes from the left
            arm = x + back < (6 if base != 48 else 5) and y < face + 7 and ((state & 7) == 4 or carries)
            if edge:
                c = OUTLINE
            elif arm and y < face + 1:
                hand = y < 7 if carries else x < 4
                c = (SKIN if hand else COAT) if v == 1 or carries else SKIN_2 if hand else COAT_2
            elif y <= hat:
                c = HAT if v == 1 or deep else HAT_2
            elif y <= face:
                c = SKIN if v == 1 else HAIR
            elif y <= coat:
                c = (COAT_3 if lit and v == 1 else COAT) if v == 1 or deep else COAT_2
                if v == 1 and x + back <= 5 and y < 28 and base in (16, 32, 80, 88, 96):
                    c = SKIN                                        # a hand
            elif y <= skirt:
                c = LEG_2 if v == 2 and not deep else HAT_2 if deep else HAT
            elif y >= 38:
                c = SHOE
            else:
                c = LEG if v == 1 or deep else LEG_2
            out[y][x] = c
    return out


def small(shape, state):
    """Banknotes, cats and the hook."""
    line, fill = {62: (TRIM, LIGHT), 70: (TRIM, LIGHT), 117: (COAT_2, COAT), 118: (COAT_2, COAT), 121: (COAT_3, LIGHT)}[state]
    out = []
    for y, row in enumerate(shape):
        line_out = []
        for x, v in enumerate(row):
            edge = v == 1 and any(not (0 <= x + i < 24 and 0 <= y + j < 40) or not shape[y + j][x + i] for i, j in ((-1, 0), (1, 0), (0, -1), (0, 1)))
            line_out.append(0 if not v else line if v == 2 else OUTLINE if edge else fill)
        out.append(line_out)
    return out


def main():
    cast = scene.cast_list()
    rows = [bytearray(384) for _ in range(320)]
    for n, (guise, state, slice_) in enumerate(cast):
        shape = scene.cast_shape(guise, state)
        done = small(shape, state) if state in (62, 70, 117, 118, 121) else figure(shape, state)
        for y in range(40):
            for x in range(24):
                rows[n // 16 * 40 + y][n % 16 * 24 + x] = 16 * slice_ + done[y][x]
    save('art/scene/cast.png', rows, cast_table())
    save_palette('sprites', cast_table())


if __name__ == '__main__':
    main()
