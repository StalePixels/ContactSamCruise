# The painters

`tools/art/all.sh` paints every picture, writes the palettes and the masks, and checks them. It needs Python 3 with Pillow and NumPy, and the original in `original/`.

| File | What it paints |
|---|---|
| `town.py` | `art/scene/town.png`, `doors.png`, `rope.png`, `panes.png`, and `gfx/scene/rooms.bin`, the colours of the rooms |
| `cast.py` | `art/scene/cast.png` |
| `panel.py` | `art/scene/panel.png` |
| `loading.py` | `art/loading/screen.png` |
| `palette.py` | every ramp of the town, the 16 slices of the sprites and those of the panel |
| `common.py` | the original's pixels, and saving |

The programs read the shapes from the original through `tools/scene.py` and `tools/map/orig.py`. They have places that say what a thing is made of. Nothing of the original goes in them.

A colour of the town has an index below 128 behind people indoors, and one from 128 up in front of them. `town.py` gives the indexes in the order of `TOWN`, so a new ramp moves the others: paint everything again after it.
