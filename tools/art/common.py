"""What the painters share: the original's pixels, ramps and saving."""
import os
import sys

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import scene  # noqa: E402,F401
from scene import orig  # noqa: E402,F401
from PIL import Image  # noqa: E402

STEP = (0, 36, 73, 109, 146, 182, 219, 255)


def save(path, rows, colours):
    """An 8-bit palette PNG. colours is {index: 0xRGB}, with 3 bits for each."""
    im = Image.new('P', (len(rows[0]), len(rows)))
    im.putpalette([STEP[colours.get(i, 0) >> s & 7] for i in range(256) for s in (8, 4, 0)])
    im.putdata(b''.join(bytes(row) for row in rows))
    path = os.path.join(ROOT, path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im.save(path)


def save_palette(name, colours):
    """gfx/palettes/NAME.nxp: 256 colours, RRRGGGBB and then the low bit of blue."""
    out = bytearray()
    for i in range(256):
        c = colours.get(i, 0)
        r, g, b = c >> 8, c >> 4 & 7, c & 7
        assert (r, g, b >> 1) != (7, 0, 3), 'that colour hides Layer 2'
        out += bytes((r << 5 | g << 2 | b >> 1, b & 1))
    path = os.path.join(ROOT, 'gfx', 'palettes', name + '.nxp')
    with open(path, 'wb') as f:
        f.write(out)
