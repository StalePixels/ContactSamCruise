#!/usr/bin/env python3
"""Compares src/rules with the original, pass by pass.

usage: rules.py [-k] [-c] [NAME ...]
       -k  with the logs that are there
       -c  lists the lines of the rules that no scenario reached

Each scenario runs the original in MAME with a list of keys and changes of memory, and then
the C rules on this computer with the same random numbers, frame counts and keys. After each
pass, everybody's bytes and the state must be equal. CRUISE_ROMS is the folder of MAME's ROM sets.
"""
import os
import random
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(ROOT, 'build', 'test')
sys.path.insert(0, os.path.join(ROOT, 'tools', 'map'))
SAM = 230 * 256
STATUS, VIEW_X, VIEW_Y, KEYS, THINGS, BUCKS, POLICE = 32764, 32766, 32767, 32746, 32745, 32670, 32747
WALKS = 'QAOP' * 8 + 'qaop' * 2 + 'OOOPPP' * 4
HANDS = 'KKFLBGTCDDRSMKKLB'
DIALS = ['7162', '7337', '999', '6124', '8864', '2522', '1234', '0', '7832']


def pokes(n, *pairs):
    return [f'poke {n} {a} {v & 255}' for a, v in pairs]


def bucks(n, v):
    return pokes(n, (BUCKS, v), (BUCKS + 1, v >> 8))


def to(n, x, y, z=1, state=0):
    """Sam stands somewhere else, and the view is there."""
    left = min(224, max(0, (x - 14) & ~7))
    top = min(20, max(2, (y - 7) // 6 * 6 + 2))
    return pokes(n, (SAM, state), (SAM + 1, x), (SAM + 2, y), (SAM + 4, z), (SAM + 7, 0), (SAM + 8, 2), (SAM + 9, 0),
                 (STATUS, 0), (VIEW_X, left), (VIEW_Y, top))


def play(seed, passes, first=70, keys=WALKS + HANDS):
    """Random keys, held for a while."""
    r, out, n, held, left = random.Random(seed), [], first, 'P', 0
    while n < passes:
        if not left:
            held, left = r.choice(keys), r.choice((1, 1, 2, 5, 9, 20))
            if held not in 'QAOPqaop':
                left = 1
        left -= 1
        out.append(f'key {n} {ord(held)}')
        n += r.randint(3, 9)
        if held == 'T' and r.random() < .8:
            for c in r.choice(DIALS) + r.choice('csabdefgz') + 'h':
                out.append(f'key {n} {ord(c)}')
                n += r.randint(12, 50)
    return out


def rich(passes):
    return [x for n in range(60, passes, 700) for x in bucks(n, 900)]


PHONES = (7, 36, 44, 54, 66, 68, 71, 91, 92, 94, 102, 109, 121, 132, 151)


def phones(seed, passes, mode=1):
    r, out, n = random.Random(seed), rich(passes), 80
    while n < passes - 300:
        p = r.choice(PHONES)
        out += to(n, (p & 31) * 8 + r.randint(1, 5), (p >> 5) * 6 + 7, 1, r.choice((0, 128)))
        if r.random() < .5:
            out += pokes(n, (27467 + 3 * r.randint(0, 5), p), (27506 + 3 * r.randint(0, 7), r.choice(PHONES)), (32665, 100))
        n += 6
        out.append(f'key {n} {ord("t")}')
        n += 20
        for c in r.choice(DIALS):
            out.append(f'key {n} {ord(c)}')
            n += 45
        n += r.choice((5, 40, 90))
        for c in r.choice(('s', 'd', 'e', 'a', 'xs')) + 'h':
            out.append(f'key {n} {ord(c)}')
            n += 40
        out.append(f'key {n + 10} {ord("h")}')
        n += 30
    return out


EDGES = [(23, 6, 1, 128), (206, 6, 1, 128), (223, 6, 1, 0), (175, 6, 1, 0), (175, 11, 2, 0), (175, 17, 2, 0), (175, 23, 2, 0),
         (124, 5, 1, 0), (118, 11, 1, 128), (177, 28, 2, 0), (223, 6, 1, 128), (206, 6, 1, 0)]


def edges(seed, passes):
    r, out, n = random.Random(seed), rich(passes), 80
    while n < passes - 200:
        x, y, z, s = r.choice(EDGES)
        out += to(n, x, y, z, s)
        out += pokes(n, (47386, r.choice((9, 11))), (47387, 11))
        if r.random() < .4:         # somebody stands below
            who = r.choice((222, 224, 215, 219))
            out += pokes(n, (who * 256 + 1, x + r.randint(-4, 8) & 255), (who * 256 + 2, 34), (who * 256 + 4, 4), (who * 256, 32))
        for k in range(4):
            out.append(f'key {n + 5 + 8 * k} {ord("P" if s else "O")}')
        n += r.randint(110, 170)
    return out


def hands(seed, passes):
    """Switches, blinds, fuses, doors, the hook, clothes."""
    r, out, n = random.Random(seed), rich(passes), 80
    fuses = [(33, 19), (66, 7), (105, 19), (208, 13), (224, 25), (241, 13)]
    doors = [(0, 33), (15, 33), (16, 33), (42, 31), (43, 31), (114, 31), (155, 31), (156, 31), (210, 31), (235, 31), (251, 31),
             (252, 31), (223, 33), (239, 33)]
    while n < passes - 60:
        kind = r.random()
        if kind < .2:
            x, y = r.choice(fuses)
            out += to(n, x, y) + pokes(n, (32694, 0)) + [f'key {n + 5} {ord("f")}']
        elif kind < .6:
            x, y = r.choice(doors)
            out += to(n, x, y, r.choice((1, 2)), r.choice((0, 128))) + pokes(n, (KEYS, r.choice((0, 0, 8, 248))))
            out += [f'key {n + 5} {ord("k")}'] + [f'key {n + 20 + 7 * k} {ord(r.choice("QAOP"))}' for k in range(5)]
        elif kind < .9:
            x, y = r.randint(0, 252), r.choice((7, 13, 19, 25, 31, 33))
            out += to(n, x, y, 1, r.choice((0, 128))) + [f'key {n + 5 + 12 * k} {ord(r.choice("lbLBd"))}' for k in range(4)]
        else:
            out += to(n, r.choice((200, 224, 100, 20, 60, 150, 110)), r.choice((7, 13, 34)), r.choice((1, 4)), r.choice((0, 128)))
            out += pokes(n, (THINGS, 64)) + [f'key {n + 5} {ord("c")}']
        n += r.randint(40, 90)
    return out


def law(seed, passes, cash=900):
    """The police want him."""
    r, out, n = random.Random(seed), [], 80
    while n < passes - 100:
        out += pokes(n, (POLICE, 1), (32744, r.choice((0, 1, 128, 255))), (32713, r.randint(0, 7))) + bucks(n, cash)
        x, y = r.choice(((60, 34), (20, 34), (130, 34), (170, 35), (230, 19), (150, 13), (45, 31), (80, 19), (250, 34), (190, 7)))
        out += to(n, x, y, 4 if y >= 34 else 1, r.choice((0, 128)))
        for who in (222, 223):
            if r.random() < .7:
                out += pokes(n, (who * 256, 16 | r.choice((0, 128))), (who * 256 + 1, max(0, min(250, x + r.randint(-20, 20)))), (who * 256 + 2, y),
                             (who * 256 + 4, 4 if y >= 34 else 1), (who * 256 + 7, 0), (who * 256 + 15, 0))
        for k in range(r.randint(0, 40)):
            out.append(f'key {n + 5 + 9 * k} {ord(r.choice(WALKS + "LDK"))}')
        n += r.randint(150, 600)
    return out


def gangs(seed, passes, mode):
    """Where the gangsters wait."""
    r, out, n = random.Random(seed), rich(passes), 80
    while n < passes - 100:
        x, y, z = r.choice(((30, 13, 1), (22, 13, 1), (45, 25, 1), (52, 25, 1), (212, 25, 1), (218, 19, 1), (216, 31, 1), (249, 25, 1), (140, 34, 4),
                            (120, 34, 4), (212, 34, 4)))
        out += to(n, x, y, z, r.choice((0, 128))) + pokes(n, (32713, r.choice((0, 0, 7))))
        for k in range(r.randint(0, 30)):
            out.append(f'key {n + 5 + 9 * k} {ord(r.choice(WALKS))}')
        n += r.randint(200, 700)
    return out


def shots(seed, passes, kits=240):
    """Bullets, and the sniper."""
    r, out, n = random.Random(seed), rich(passes), 80
    while n < passes - 50:
        x = r.choice((50, 60, 30, 100, 120, 150, 165, 215, 240))
        out += to(n, x, 34, 4, r.choice((0, 128))) + pokes(n, (32751, kits), (32743, 1))
        left = min(224, max(0, (x - 14) & ~7))
        for b in (32704, 32708):
            right = r.choice((0, 128))
            out += pokes(n, (b, left), (b + 1, 1 if right else 30), (b + 2, r.randint(14, 19)), (b + 3, right | r.randint(0, 127)))
        if r.random() < .6:
            out += pokes(n, (227 * 256 + 10, 1), (227 * 256 + 9, 0), (227 * 256 + 22, 0), (227 * 256 + 15, 0), (227 * 256 + 2, 50))
        for k in range(r.randint(0, 9)):
            out.append(f'key {n + 5 + 9 * k} {ord(r.choice("OPSRop"))}')
        n += r.randint(60, 250)
    return out


def notes(seed, passes):
    """He rolls onto banknotes."""
    r, out, n = random.Random(seed), rich(passes), 80
    while n < passes - 50:
        x = r.choice((20, 60, 100, 150, 170, 180, 210, 240, 1, 252, 251, 3))
        y = 34 if x < 7 or 15 <= x < 164 or x >= 199 else 35
        right = r.choice((0, 128))
        out += to(n, x, y, 4, right) + [f'key {n + 5} {ord(r.choice("sSrs"))}']
        at = x + (1 if right else -1) * r.choice((0, 1, 2, 3, 4))
        for k in range(20, 70, 4):
            out += pokes(n + k, (228 * 256 + 1, at), (228 * 256 + 2, y), (228 * 256, 62), (228 * 256 + 4, 4))
        n += r.randint(75, 100)
    return out


def story(passes):
    """From event to event, through all parts to the end."""
    out, n = rich(passes), 80
    steps = [(252, 13, 1, 'p'), (106, 25, 1, 'o'), (249, 29, 1, 'q'), (64, 7, 1, ''), (58, 7, 1, ''), (100, 13, 1, 'd'), (34, 13, 1, ''),
             (23, 12, 1, 'q'), (22, 9, 1, 'q'), (19, 8, 1, 'q'), (51, 13, 1, 'g'), (170, 35, 4, ''), (214, 6, 1, ''), (228, 13, 1, ''), (225, 13, 1, 'g'), (228, 19, 1, '')]
    for turn in range(3):
        for x, y, z, keys in steps:
            for g in range(8 if keys == 'd' else 1):
                out += to(n, x, y, z) + pokes(n, (32713, g))
                out += [f'key {n + 6 + 9 * k} {ord(c)}' for k, c in enumerate(keys)]
                n += 25 if keys == 'd' else 60
    for turn in range(4):
        out += pokes(n, (KEYS, 248), (THINGS, 192), (32668, 60))
        for x, y in ((236, 19), (232, 19), (240, 19)):
            out += to(n, x, y)
            n += 60
    return out


def ends(kind):
    """The ends of a game."""
    out = []
    for n in range(100, 2400, 460):
        if kind == 'broke':
            out += bucks(n, 1) + pokes(n, (32725, 200))
        elif kind == 'hospital':
            out += to(n, 60, 34, 4) + pokes(n, (32751, 0), (32743, 1), (32704, 40), (32705, 28), (32706, 16), (32707, 4))
        elif kind == 'court':
            out += to(n, 60, 34, 4, 128) + bucks(n, 20) + pokes(n, (POLICE, 1), (32744, 255), (222 * 256, 16), (222 * 256 + 1, 62), (222 * 256 + 2, 34), (222 * 256 + 4, 4),
                                                                (222 * 256 + 8, 245), (222 * 256 + 9, 114), (222 * 256 + 3, 128))
        elif kind == 'roof':
            out += to(n, 175, 6, 1) + bucks(n, 25) + [f'key {n + 6} {ord("O")}']
        out.append(f'key {n + 300} {ord("p")}')
    return out


def hit(seed, passes):
    """People fall on people, and get a blow."""
    r, out, n = random.Random(seed), rich(passes), 80
    while n < passes - 150:
        x = r.choice((40, 60, 100, 130, 170, 180, 230, 24))
        out += to(n, x, 34 if x not in (170, 180) else 35, 4)
        for who in (215, 216, 217, 222, 223, 224, 225, 226):
            if r.random() < .5:
                a = who * 256
                out += pokes(n, (a, r.choice((16, 32, 88, 96)) | r.choice((0, 128))), (a + 1, x + r.randint(-9, 9)), (a + 2, 34), (a + 4, 4), (a + 7, 0),
                             (a + 18, r.choice((5, 9))), (a + 19, 250))
        n += r.randint(150, 260)
    return out


def person(n, who, x, y, z, *more):
    a = who * 256
    return pokes(n, (a + 1, x), (a + 2, y), (a + 4, z), (a + 7, 0), (a + 15, 0), (a + 19, 0), *[(a + i, v) for i, v in more])


def escape(seed, passes):
    """The police and a gangster come for him over the fire escape and the roofs."""
    r, out, n = random.Random(seed), rich(passes), 80
    high = [(175, 11, 2), (172, 17, 2), (180, 23, 2), (177, 28, 2), (170, 8, 2), (165, 12, 2), (180, 7, 1), (175, 6, 1), (178, 7, 1)]
    roofs = [(124, 5, 1), (126, 7, 1), (154, 7, 1), (118, 11, 1), (110, 13, 1), (206, 6, 1), (223, 6, 1), (212, 6, 1), (130, 19, 1), (150, 25, 1)]
    steps = [(67, 34, 4), (72, 32, 2), (76, 31, 2), (79, 31, 1), (82, 31, 2), (86, 33, 2), (89, 33, 2), (43, 31, 1), (156, 31, 2), (252, 31, 1)]
    while n < passes - 100:
        spots = r.choice((high, high, roofs, steps, steps))
        x, y, z = r.choice(spots)
        out += to(n, x, y, z, r.choice((0, 128))) + pokes(n, (POLICE, 1), (32744, 255))
        x1, y1, z1 = r.choice(spots)
        for who in (222, 223):
            out += person(n, who, x1, y1, z1, (0, 16 | r.choice((0, 128))), (3, 128), (8, 190), (9, 114))
            x1, y1, z1 = r.choice(((168, 35, 4), r.choice(spots)))
        n += r.randint(100, 400)
    return out


TOUR = [(126, 7), (154, 7), (125, 5), (150, 13), (79, 31), (66, 7), (76, 31), (88, 34), (252, 31), (246, 33), (16, 33), (3, 33), (200, 7), (109, 13),
        (43, 31), (22, 7), (18, 31), (81, 31), (130, 13), (215, 13), (156, 31), (6, 19)]


def tour(seed, passes):
    """Somebody goes to every kind of place. His list is in bytes that the original does not use."""
    r, out, n = random.Random(seed), rich(passes), 80
    while n < passes - 50:
        for k, base in ((225, 56910), (226, 56928), (224, 56946)):
            for i, (x, y) in enumerate(r.sample(TOUR, 2)):
                out += pokes(n, (base + 4 * i, 0), (base + 4 * i + 1, 246), (base + 4 * i + 2, x), (base + 4 * i + 3, y))
            out += pokes(n, (base + 8, 222), (base + 9, 246))
            x, y = r.choice(TOUR + [(60, 34), (180, 35)] * 3)
            out += person(n, k, x, y, 4 if y > 33 else 1, (0, r.choice((56, 72, 64)) | r.choice((0, 128))), (3, 128), (9, 0),
                          (22, 0), (23, base), (24, base >> 8))
        out += to(n, r.choice((60, 180, 240, 20, 120)), 34, 4)
        n += r.randint(500, 900)
    return out


def jail(passes, cash):
    """From the arrest to the bail."""
    out = []
    for n in range(80, passes - 400, 800):
        out += to(n, 132, 34, 4, 128) + bucks(n, cash) + pokes(n, (POLICE, 1), (32744, 255))
        out += person(n, 222, 134, 34, 4, (0, 16), (3, 128), (8, 245), (9, 114), (29, 0))
        for k in range(60):
            out.append(f'key {n + 100 + 11 * k} {ord("PPPO"[k % 4])}')
    return out


def lana(seed, passes, police):
    """The last scene of part 3."""
    r, out = random.Random(seed), rich(passes)
    for n in range(90, passes - 300, 900):
        out += to(n, 236, 19) + pokes(n, (STATUS, 2), (SAM + 8, 1), (SAM + 13, 0))
        if police:
            for k in range(0, 500, 25):
                for who in (222, 223)[:r.randint(1, 2)]:
                    out += pokes(n + k, (who * 256 + 1, 226 + k % 10), (who * 256 + 2, 19), (who * 256 + 4, 1))
        out.append(f'key {n + 700} {ord("p")}')
    return out


def rope(seed, passes):
    """The hook from the roofs beside number 19, and other places. He then loses his things."""
    r, out, n = random.Random(seed), rich(passes), 80
    while n < passes - 200:
        x, y, s = r.choice(((206, 7, 128), (204, 7, 128), (200, 7, 128), (6, 34, 0), (223, 6, 0)))
        out += to(n, x, y, 1 if y < 9 else 4, s) + pokes(n, (THINGS, 192), (32028, 65), (32032, 193), (47386, 11), (47387, 11), (229 * 256 + 19, 0))
        out += [f'key {n + 5} {ord("c")}'] + [f'key {n + 150 + 8 * k} {ord("P")}' for k in range(10)]
        n += 240
        out += to(n, 175, 6) + pokes(n, (THINGS, 192), (32028, 65), (32032, 193)) + [f'key {n + 6 + 8 * k} {ord("O")}' for k in range(3)]
        n += r.randint(250, 300)
    return out


def strays(passes):
    """Others on the edges of roofs, a break-in, and cases that are rare."""
    out, n = rich(passes), 80
    while n < passes - 420:
        for x, y, s in ((23, 6, 128), (206, 6, 128), (223, 6, 0), (177, 28, 0), (175, 6, 0)):
            out += to(n, x + (3 if s else -3), y, 1 if y < 9 else 2)
            z = 1 if y < 9 else 2
            out += person(n, 222, x, y, z, (0, 16 | s), (3, 128), (8, 0), (9, 246), (22, 0), (23, 78), (24, 222))
            out += pokes(n, (56910, 0), (56911, 246), (56912, x + (12 if s else -12)), (56913, 34), (56914, 222), (56915, 246))
            # his next turn is a step over the edge
            out += pokes(n, (222 * 256 + 14, 206), (222 * 256 + 15, 245), (222 * 256 + 16, x + (9 if s else -9)), (222 * 256 + 23, 78), (222 * 256 + 24, 222),
                         (222 * 256 + 8, 0), (222 * 256 + 9, 0))
            n += 60
        # Sam breaks in at number 27, and the police come to him
        out += to(n, 155, 31, 2, 128) + pokes(n, (KEYS, 0), (POLICE, 0), (32754, 39), (48403, 81))
        out += [f'key {n + 5 + 9 * k} {ord(c)}' for k, c in enumerate('QPPO')]
        n += 60
        # the gangster at number 15 takes him, and goes back
        out += to(n, 249, 27, 1) + pokes(n, (224 * 256, 32), (224 * 256 + 1, 248), (224 * 256 + 2, 26), (224 * 256 + 9, 0), (224 * 256 + 15, 0))
        n += 180
        # the edge of the roof of the police station, from the wrong side
        out += to(n, 128, 7) + person(n, 222, 126, 7, 1, (0, 144), (3, 128), (9, 0), (22, 0), (23, 78), (24, 222))
        out += pokes(n, (56910, 0), (56911, 246), (56912, 124), (56913, 5), (56914, 0), (56915, 246), (56916, 128), (56917, 5), (56918, 222), (56919, 246))
        n += 80
    return out


def bail(passes):
    """He is in the cell, and the jailer's list is at its place."""
    out = rich(passes)
    for n in range(80, passes - 100, 120):
        out += to(n, 129, 31) + pokes(n, (POLICE, 128)) + person(n, 222, 131, 31, 1, (0, 16), (3, 128), (8, 106), (9, 123))
        out += bucks(n + 1, 30 + n % 70)
    return out


def queue(passes):
    """More messages than there is room for, and Daisy at the telephone."""
    out = rich(passes)
    for n in range(80, passes - 400, 450):
        out += pokes(n, *[(32696 + i, 53) for i in range(8)]) + to(n, 34, 19) + pokes(n, (32665, 100), *[(27506 + 3 * i, 0) for i in range(8)])
        out.append(f'key {n + 6} {ord("t")}')
        for k, c in enumerate('7337'):
            out.append(f'key {n + 30 + 45 * k} {ord(c)}')
        for k in range(200, 340, 20):
            out += pokes(n + k, (225 * 256 + 1, 234), (225 * 256 + 2, 19), (225 * 256 + 4, 1))
        out.append(f'key {n + 380} {ord("h")}')
        # and one on the screen that nobody takes, and then somebody does
        if n % 4:
            out += pokes(n + 5, (225 * 256 + 2, 50))
    return out


def answered(passes):
    """A call to a phone that is in the view."""
    out = rich(passes)
    for n in range(80, passes - 400, 420):
        out += to(n, 226, 19) + pokes(n, (32665, 100)) + [f'key {n + 6} {ord("t")}']
        out += [f'key {n + 30 + 45 * k} {ord(c)}' for k, c in enumerate('2522')]
        out += pokes(n + 300, (224 * 256 + 1, 243), (224 * 256 + 2, 19), (224 * 256 + 4, 1)) + [f'key {n + 390} {ord("h")}']
    return out


SCENARIOS = {
    # at pass 2671 of escape1 the original stops for ever: docs/map.md, faults
    'escape1': (escape(1, 3000), 2600, 1),
    **{f'escape{s}': (escape(s, 3000), 3000, 1) for s in (2, 3)},
    **{f'tour{s}': (tour(s, 3000), 3000, 1 + s) for s in (1, 2, 3)},
    'strays': (strays(2500), 2500, 1),
    'bail': (bail(1500), 1500, 1),
    'jail1': (jail(3000, 900), 3000, 1),
    'jail2': (jail(3000, 95), 3000, 2),
    'lana1': (lana(1, 3000, True), 3000, 3),
    'lana2': (lana(2, 2000, False), 2000, 3),
    'rope': (rope(1, 3000), 3000, 2),
    'queue': (queue(2500), 2500, 1),
    'answered': (answered(2000), 2000, 1),
    'demo': ([], 3000, 0),
    'demo2': (pokes(200, (32734, 77), (32735, 200)) + ['key 1500 80'], 3000, 0),
    **{f'play{m}{s}': (play(10 * m + s, 3000), 3000, m) for m in (1, 2, 3, 4) for s in (1, 2)},
    **{f'phones{s}': (phones(s, 3500), 3500, 1 + s % 3) for s in (1, 2, 3)},
    **{f'edges{s}': (edges(s, 3000), 3000, 1 + s) for s in (1, 2)},
    **{f'hands{s}': (hands(s, 3000), 3000, 1) for s in (1, 2, 3)},
    **{f'law{s}': (law(s, 3000), 3000, s) for s in (1, 2, 3)},
    **{f'gangs{m}': (gangs(m, 3000, m), 3000, m) for m in (1, 2, 3, 4)},
    **{f'shots{s}': (shots(s, 3000), 3000, s) for s in (1, 2)},
    'notes': (notes(1, 3000), 3000, 1),
    'story': (story(4000), 4000, 1),
    'hit': (hit(1, 2500), 2500, 2),
    **{k: (ends(k), 2500, 1) for k in ('broke', 'hospital', 'court', 'roof')},
}


def run(name, keep):
    todo, passes, mode = SCENARIOS[name]
    path = os.path.join(OUT, name)
    if not keep:
        with open(path + '.lst', 'w') as f:
            f.write('\n'.join(todo) + '\n')
        if os.path.exists(path + '.log'):
            os.remove(path + '.log')
        done = subprocess.run([os.path.join(HERE, 'original.sh'), path + '.lst', path + '.log', str(passes), str(mode)],
                              capture_output=True, text=True)
        if not os.path.exists(path + '.log'):
            return name, False, done.stdout + done.stderr
    env = dict(os.environ, LLVM_PROFILE_FILE=path + '.profraw')
    result = subprocess.run([os.path.join(OUT, 'host'), os.path.join(ROOT, 'build', 'map', 'memory.bin'), path + '.log', path + '.cells'],
                            capture_output=True, text=True, env=env)
    text = result.stdout.strip() or f'it stopped: {result.returncode}'
    return name, 'equal in' in text, text


def main():
    import orig
    names = [a for a in sys.argv[1:] if a not in ('-k', '-c')] or list(SCENARIOS)
    names = [n for a in names for n in SCENARIOS if n.startswith(a)]
    os.makedirs(OUT, exist_ok=True)
    os.makedirs(os.path.join(ROOT, 'build', 'map'), exist_ok=True)
    with open(os.path.join(ROOT, 'build', 'map', 'memory.bin'), 'wb') as f:
        f.write(orig.memory()[0])
    files = [os.path.join(ROOT, 'src', 'rules', f + '.c') for f in ('town', 'way', 'camera', 'people', 'law', 'air', 'talk', 'phone', 'sam', 'story')]
    subprocess.run(['cc', '-std=gnu99', '-g', '-w', '-fprofile-instr-generate', '-fcoverage-mapping', '-DHOST', '-I' + os.path.join(ROOT, 'src'),
                    '-o', os.path.join(OUT, 'host'), os.path.join(HERE, 'host.c')] + files, check=True)
    good = True
    with ThreadPoolExecutor(int(os.environ.get('CRUISE_JOBS', '6'))) as pool:
        for name, ok, text in pool.map(lambda n: run(n, '-k' in sys.argv), names):
            print(f'{name}: {text}')
            good &= ok
    if '-c' in sys.argv:
        raw = [os.path.join(OUT, n + '.profraw') for n in SCENARIOS if os.path.exists(os.path.join(OUT, n + '.profraw'))]
        data = os.path.join(OUT, 'all.profdata')
        subprocess.run(['xcrun', 'llvm-profdata', 'merge', '-o', data] + raw, check=True)
        shown = subprocess.run(['xcrun', 'llvm-cov', 'show', os.path.join(OUT, 'host'), '-instr-profile=' + data] + files, capture_output=True, text=True).stdout
        name = ''
        for line in shown.splitlines():
            if line.startswith('/'):
                name = os.path.basename(line.rstrip(':'))
            part = line.split('|')
            if len(part) > 2 and part[1].strip() == '0':
                print(f'not reached: {name}:{part[0].strip()}: {part[2].strip()}')
    sys.exit(not good)


if __name__ == '__main__':
    main()
