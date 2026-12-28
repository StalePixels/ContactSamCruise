"""The original's memory, 0x4000 to 0xFFFF, made from the tape as its loader
and its start do it. docs/map.md has the steps.

memory() gives (bytes, places): 65536 bytes, and for each address the offset in
the file that its byte comes from, or None. raw() is the same before the
program's start moves things: the loading screen is still there.
"""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
FILE = 'Contact Sam Cruise.tzx'
MAIN = 761              # the data of the long block, after its flag byte
PLAIN = 16572           # these go to 0x4000 and up, one after the other
STEP = 247              # and each of these goes this many bytes further on
REST = 32891
FAST = 512              # the turbo block, after its flag byte. It loads downwards
FAST_TOP = 33195
MARK = 0x4000 + PLAIN    # the loader's pointer is here when they start
HOLES = 132             # bytes at 33149 + 247 n that the long block lacks


def path():
    return os.path.join(ROOT, 'original', FILE)


def order():
    """The addresses of the REST bytes, in the order of the tape."""
    ix = MARK
    for _ in range(REST):
        yield (ix + 20) & 0xFFFF
        ix += STEP
        if ix > 0xFFFF:
            ix = (ix & 0xFF) | 0x7F00


def raw():
    data = open(path(), 'rb').read()
    mem, place = bytearray(65536), [None] * 65536

    def put(address, offset):
        mem[address], place[address] = data[offset], offset
    for n in range(PLAIN):
        put(0x4000 + n, MAIN + n)
    for n in range(HOLES):
        put(33149 + STEP * n, FAST + FAST_TOP - (33064 + n))
    for n, address in enumerate(order()):
        put(address, MAIN + PLAIN + n)
    return mem, place


def memory():
    mem, place = raw()

    def copy(to, start, n):
        mem[to:to + n] = mem[start:start + n]
        place[to:to + n] = place[start:start + n]
    for n in range(8):
        copy(23904 + 32 * n, 16384 + 256 * n, 32)
        copy(24160 + 32 * n, 20704 + 256 * n, 32)
    copy(32768, 32256, 512)
    return mem, place


# --- the town ----------------------------------------------------------------

DOOR_COLUMN = [0, 2, 5, 14, 19, 26, 28, 29, 30, 31]     # blocks of 8 cells, in the order of the ten doors
SHOPS = (0, 1, 6, 8)


def doors_set(mem, opened=(), rope=False):
    """The state of the town: every door closed but these, and the rope."""
    mem = bytearray(mem)
    for n, column in enumerate(DOOR_COLUMN):
        at = 48384 + column
        if (n not in opened) != bool(mem[at] & 4):
            mem[at] ^= 4
        if not mem[at] & 3:
            mem[at + 256] = 83 if mem[at] & 4 else 79
    mem[47386] = mem[47387] = 9 if rope else 11
    return mem


def cell(mem, x, y):
    """(kind, attribute, the 8 lines of the picture, for each line the bits that are in
    front of people indoors, the number of the front tile)."""
    page, column = 184 + y // 6, x & 7
    block = mem[page * 256 + (x >> 3)]
    at = 160 + 2 * (y % 6) + (12 if mem[191 * 256 + block] & 128 >> column else 0)
    low = mem[(184 + column) * 256 + 128 + block]
    t, t2 = mem[at * 256 + low], mem[at * 256 + 256 + low]
    attribute = mem[(168 + (t & 3)) * 256 + mem[page * 256 + 32 + (x >> 3)]]
    kind = t >> 6
    if kind < 2:
        base = 256 * (128 + ((t & 0x1C) << 1)) + t2
        return kind, attribute, [mem[base + 256 * n] for n in range(8)], [255 * kind] * 8, None
    if kind == 2:
        back, front = 159, t2 | window_bits(mem[page * 256 + 64 + (x >> 3)], t & 4)
    else:
        back, front = 128 | (t & 0x3C) >> 1 | t2 >> 7, t2 | 128
    lines, over = [], []
    for n, (o, a) in enumerate(front_tile(mem, front)):
        lines.append((mem[(128 + n) * 256 + back] | o) & a)
        over.append(o & a | ~a & 255)
    return kind, attribute, lines, over, front


def window_bits(flags, right):
    """The three high bits of a front tile: the state of a window."""
    if right:
        flags = (flags & 35) + 96
        flags = flags >> 2 | flags << 6
    return flags & 0xE0


def front_tile(mem, n):
    """Pairs of bytes: (background | first) & second."""
    out = []
    for half in (192, 193):
        low = mem[half * 256 + n]
        out += [(mem[(128 + 2 * k) * 256 + low], mem[(129 + 2 * k) * 256 + low]) for k in range(4)]
    return out


# --- people ------------------------------------------------------------------

def picture(mem, state):
    """Rows of 0 (the ground), 1 (paper) and 2 (ink) of a picture that faces left."""
    w, h = (2, 2) if state >= 120 else (5, 3) if state & 7 == 7 else (3, 5)
    low = (state if state & 7 else state + 2) | 128
    out = [[0] * (8 * w) for _ in range(8 * h)]
    for c in range(w):
        for r in range(h):
            tile_draw(mem, out, 8 * c, 8 * r, mem[(215 + c * h + r) * 256 + low])
    return out


def tile_draw(mem, out, x, y, ref, base=199):
    if not ref:
        return
    for n in range(8):
        o, a = mem[(base + 2 * n) * 256 + ref], mem[(base + 1 + 2 * n) * 256 + ref]
        for b in range(8):
            m = 128 >> b
            out[y + n][x + b] = 1 if not a & m else 2 if o & m else 0


def disguise(mem, n):
    """Sam's tiles as they are in disguise n."""
    mem = bytearray(mem)
    refs, at = 56894, (223 + n) * 256 + 62
    while mem[refs]:
        to, ref = 199 * 256 + mem[refs], mem[at]
        if ref < 126:
            for k in range(8):
                mem[to + 512 * k] = mem[(223 + k) * 256 + ref]
                mem[to + 512 * k + 256] = mem[(223 + k) * 256 + ref + 1]
        else:
            for k in range(16):
                mem[to + 256 * k] = mem[(215 + k) * 256 + ref]
        refs, at = refs + 1, at + 1
    return mem


def ball(mem):
    """Sam rolled up, 24 x 24, before the first turn. mem is that of his disguise."""
    tiles = [(199, r) for r in (2, 3, 4, 170, 6, 7)] + [(215, r) for r in (181, 189, 197)]
    out = [[0] * 24 for _ in range(24)]
    for n, (base, ref) in enumerate(tiles):
        tile_draw(mem, out, 8 * (n // 3), 8 * (n % 3), ref, base)
    for k in range(8):          # his arms over the middle
        o, a = mem[(215 + 2 * k) * 256 + 205], mem[(216 + 2 * k) * 256 + 205]
        v = (mem[(199 + 2 * k) * 256 + 6] | o) & a
        for b in range(8):
            out[8 + k][8 + b] = 2 if v & 128 >> b else 1
    return out
