#!/usr/bin/env python3
"""Decodes the original through map.json, and lists the bytes that are in no item.

It stops when a pointer leads to something that is not such an item, or a list or a text does not
end inside its item. It writes the pictures and the texts to build/map/, which git ignores.
"""
import json
import os
import sys
from collections import Counter

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import scene  # noqa: E402
from scene import orig  # noqa: E402

OUT = os.path.join(orig.ROOT, 'build', 'map')
KIND = [None] * 65536
MEM, PLACE = orig.memory()


def fail(text):
    sys.exit('map: ' + text)


def word(a):
    return MEM[a] | MEM[a + 1] << 8


def inside(a, *kinds):
    if KIND[a] is None or KIND[a]['kind'] not in kinds:
        fail(f'{a} is not in {" or ".join(kinds)}, but {KIND[a] and KIND[a]["id"]}')
    return a


def texts():
    """All 129 messages. Below 32 and from 100 on, a letter is the number of another message."""
    out = {}
    for n in [*range(1, 77), *range(97, 130)]:
        a, line = inside(MEM[27648 + n] | MEM[27904 + n] << 8, 'text', 'state'), ''
        if 32512 <= a < 32768:
            out[n] = '{the digits or the name of the moment}'
            continue
        while MEM[inside(a, 'text')]:
            c = MEM[a]
            line += chr(c) if 32 <= c < 96 else {96: '/', 97: '{somebody}', 98: '{something}'}.get(c, f'<{c}>')
            a += 1
        out[n] = line
    for n, line in out.items():
        for part in line.split('<')[1:]:
            if int(part.split('>')[0]) not in out:
                fail(f'message {n} has {part}')
    return out


WITH_PLACE = {62976, 62981, 63304, 31338}
COMMANDS = WITH_PLACE | {63520, 63423, 63198, 63281, 25385, 31594, 29354, 63530, 25434, 25420, 25307, 59147, 24932, 25081, 24925}


def commands():
    """The command list of everybody, to its restart or to a command that never ends."""
    starts = {word(65198 + 6 * i + 4) for i in range(35)}
    starts |= {word(p * 256 + 36 + 6 * m) for p in range(222, 230) for m in range(5) if MEM[p * 256 + 37 + 6 * m]}
    for a in sorted(starts):
        for _ in range(30):
            c = word(a)
            inside(a, 'commands')
            if c not in COMMANDS:
                fail(f'{c} at {a} is not a command')
            a += 4 if c in WITH_PLACE else 2
            if c in (63198, 63281, 24932, 24925, 63530, 25434, 25420, 25307) or (c == 63304 and MEM[a - 2] == 168 and not MEM[a - 1]):
                break
        else:
            fail(f'the list at {a} has no end')
    return len(starts)


def steps():
    n = 0
    for x in range(256):
        a = MEM[50432 + x] | MEM[50688 + x] << 8
        while a & 255 and MEM[inside(a, 'steps', 'table')] != 255:
            a += 2 if MEM[a] < 128 else 3
            n += 1
    return n


def events():
    a, n = 24544, 0
    while MEM[inside(a, 'events')] != 255:
        c = a + 3
        for _ in range(MEM[a + 2]):
            if MEM[c + 2] not in (32, 40, 48, 56):
                fail(f'the condition at {c}')
            c += 4
        for _ in range(MEM[c]):
            if word(c + 1) < 23296:
                fail(f'the change at {c}')
            c += 3
        if c + 1 != a + 1 + MEM[a + 1]:
            fail(f'the event at {a} ends at {c}')
        a += MEM[a + 1] + 1
        n += 1
    return n


def main():
    with open(os.path.join(HERE, 'map.json')) as f:
        items = json.load(f)
    for i in items:
        for k in range(i['count']):
            for a in range(i['length']):
                KIND[int(i['address'], 16) + k * i['step'] + a] = i
    os.makedirs(OUT, exist_ok=True)
    said = texts()
    with open(os.path.join(OUT, 'texts.txt'), 'w') as f:
        f.writelines(f'{n}: {line}\n' for n, line in said.items())
    print(f'{len(said)} texts, {commands()} command lists, {steps()} steps, {events()} events')
    for name in scene.SIZES:
        path = os.path.join(OUT, name + '.png')
        ink, _, start = {'town': scene.town, 'doors': scene.doors, 'rope': scene.rope, 'panes': scene.panes, 'panel': scene.panel}.get(
            name, lambda: (None, None, None))()
        if start is None:
            start = [0] * (384 * 320)
            for n, (guise, state, _) in enumerate(scene.cast_list()):
                for y, row in enumerate(scene.cast_shape(guise, state)):
                    for x, v in enumerate(row):
                        start[(n // 16 * 40 + y) * 384 + n % 16 * 24 + x] = (0, 15, 8)[v]
        im = scene.Image.new('P', scene.SIZES[name])
        im.putpalette([v for c in (scene.START * 16) for v in c])
        im.putdata(bytes(start))
        im.save(path)
    # every byte of the tape that the game loads
    raw, places = orig.raw()
    free = [a for a in range(0x4000, 65536) if places[a] is not None and KIND[a] is None]
    runs = []
    for a in free:
        if runs and runs[-1][1] == a:
            runs[-1][1] = a + 1
        else:
            runs.append([a, a + 1])
    print(f'{len(free)} bytes are in no item:', ', '.join(f'{a} to {b - 1}' if b - a > 1 else str(a) for a, b in runs))
    print('kinds:', dict(Counter(i['kind'] for i in items)))
    used = {p for p in places if p is not None}
    size = os.path.getsize(orig.path())
    rest = [n for n in range(size) if n not in used]
    parts = []
    for n in rest:
        if parts and parts[-1][1] == n:
            parts[-1][1] = n + 1
        else:
            parts.append([n, n + 1])
    print('offsets of the file that do not get to memory:', ', '.join(f'{a}:{b - a}' for a, b in parts))


if __name__ == '__main__':
    main()
