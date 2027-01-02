# ContactSamCruise

A NEX program for the ZX Spectrum Next, written in C for z88dk with zsdcc. It uses
the framework at `lib/gitinit2gameshit` (the `sp_` functions).

## Where to read

- The framework's `README.md`, then `docs/tools.md` and `docs/getting-started.md`.
- One doc per library folder in the framework's `docs/`. Read a folder's doc
  before you call its functions: it gives each function's arguments, the MMU
  slots and registers it changes, the library functions it calls, and where it
  may be linked.

## How this project is built

- `Makefile` is the hand-written build. It includes `banks.mk`.
- `banks.mk` belongs to `sp.py`. Do not edit it; run `sp.py` to change it.
- `src/main.lst` lists the files compiled into main memory. Each bank has
  `src/<bank>/<bank>.lst`. Paths in a `.lst` are relative to the `.lst`.
  A line `@path.lst` takes in another list; `sp.py lib add` writes one for a
  library function with a list of its own (the framework's docs/tools.md).
- `make` builds `build/debug/ContactSamCruise.nex`. `make release` builds `build/release/ContactSamCruise.nex`,
  with zsdcc's slower, deeper register allocator search. Each type builds only
  what changed in its own folder: change type without `make clean`.

## Use sp.py, not hand edits

`sp.py` is `lib/gitinit2gameshit/tools/sp.py`. Run it from this directory.

- `sp.py bank add NAME NUMBER` makes a 16K bank and adds it to `banks.mk`.
  `sp.py bank add NAME PAGE --page` makes an 8K page instead.
- `sp.py bank list` shows main memory and the banks, with their files.
- `sp.py lib add FUNCTION BANK` adds a library function, and every library
  function it calls, to a list. `BANK` is a bank name, a bank number, a page
  name, or `main`. Read its warnings: they quote the doc rules about where the
  function may be linked.
- `sp.py core set VERSION` states the core version the project requires, for
  example 3.03.03. A framework folder that needs a newer core stops the build.
- `sp.py check` compiles every framework file.
- `sp.py size` lists the bytes that each bank and page uses and has free, after
  a build. With a bank or page name, or `main`, it lists what is in it.
- `sp.py trk compile SONG.spm --out FILE` compiles a song for the music player,
  the framework's `tracker` folder (`docs/tracker.md`).

Your own `.c` files go in the `.lst` of the bank, or of main memory, where they
belong. Code in a bank runs at 0xC000; call it from main memory with `sp_far16`
or `sp_far16_ptr`. Code in a page runs at 0xC000 too; call it with `sp_far8` or
`sp_far8_ptr` (see the framework's `docs/mem.md`).

## The original game

The program reads its graphics and data from the original files on the SD card.

**Nothing of the original goes into git, the NEX or a release zip**: no code, no
data, no picture made from it. `.gitignore` covers the original files and the
finished PNGs. Masks and palettes are tracked.

- `game.cfg` has the original files, their size and CRC32, the server, the
  start-up screen's text and colours, and the place of the loading screen.
  `tools/config.py` checks it and writes `src/config.h`.
- A `.z80` file is unpacked to RAM at start-up, from its `page` in `game.cfg` on.
  A place in it is a place in the unpacked memory, in every table, tool and call.
  `tools/originals.py` gives the tools those bytes.
- `src/spooge.h` has the memory plan, the results and the start-up.
- `src/disk/disk.h` is the interface for the game: load a group of pictures and
  its data, load a palette, find a picture, read any bytes of an original file.
- `gfx/pictures.json` has the tables of the pictures and the data.
  `tools/pack.py` writes `src/disk/pics.h` and `src/disk/regions.h` from it.
  `gfx/README.md` describes the tables, the masks and `tools/masks.py`.
- `gfx/own/` has data of our own, for `own_load`. `make` writes the numbers of its files in
  `src/disk/own.h`.
- `spooge.py lib add` of SPO/OGE adds library functions: the original's memory, `own_load`,
  file calls without the ROM, the original's time, a menu before the game and a text reader. SPO/OGE's `docs/library.md` describes
  them, and the tools `dis.py`, `z80.h` and `leaks.py`.
- `spooge.mk` has the build rules for all of these. The `Makefile` includes it.

Do not edit `src/config.h`, `src/disk/pics.h`, `src/disk/regions.h` or `src/disk/own.h`:
`make` writes them. A change to the tables can change the numbers in them.

The pages `boot` (40) and `disk` (41) run at 0xC000. Main memory calls them with
`sp_far8` and `sp_far8_ptr`, and a request or a file name for them is in main
memory. The start-up runs with interrupts off. `src/boot/net.lst` has the
network functions, and `make` leaves it out when no file has an `nbn_path`.

RAM from page 48 up is the game's. `gfx/pictures.json` gives out the pages that
the tape uses; `src/spooge.h` has the ones below, and `src/game.h` the rest.

## How the game works

| Path | What it is | Where |
|---|---|---|
| `src/main.c` | start, clock, the length of a pass, what the rules call | main memory |
| `src/send.c` | what goes to the hardware in the vertical blank | main memory |
| `src/sound.c` | the original's beeper on the DAC, and the copper's list | main memory |
| `src/keys.c` | the keyboard as the Spectrum's ROM reads it | main memory |
| `src/rules/town.c` | places, steps, falls, doors, windows: what all rules use | main memory |
| `src/rules/people.c`, `way.c`, `law.c`, `air.c` | turns and commands, the way to a place, police and gangsters, banknotes, hook and sniper | bank 22 |
| `src/rules/sam.c`, `story.c`, `phone.c`, `talk.c`, `camera.c` | keys and Sam, events and scenes, the telephone, messages, the view follows Sam | bank 23 |
| `src/view/view.c` | the town on Layer 2, windows, doors | bank 16 |
| `src/view/cast.c` | everybody as sprites | bank 16 |
| `src/view/panel.c` | the panel and the messages, on the tilemap | bank 16 |
| `src/load/load.c` | makes the original's memory from the tape, then the town, the cast and the panel | bank 17 |

`src/game.h` has the page plan and the interfaces. `docs/map.md` describes the original. The game needs a Next with 2 MB.

### Memory

The rules keep their state in the original's memory, at the original's addresses, because its event table has them. During play MMU0 has 0x6000 to 0x7FFF, and MMU1 to MMU3 have 0xA000 to 0xFFFF. `ORIG(address)` is a pointer. It uses its argument twice, so that must have no side effects. What the original has from 0x5B00 to 0x60FF is a copy at 0xE700, and `orig_at()` knows that: use it for an address that comes from the data.

The view uses MMU0 and MMU1 as windows and puts the original back with `win_end()`. MMU2 is a window only inside `cut_make()`. The interrupt saves the slots that it changes. No ROM is mapped and no file can be read during play.

The banks 22 and 23 call each other only through `src/main.c`.

### Rules

- `src/rules/` changes the state and never draws. What must be seen or heard, it asks for with the functions at the end of `rules.h`. It has no hardware in it and compiles for the computer too.
- `person_t` has the bytes of the original in its order.
- A comment that starts with `Fault` marks a mistake of the original that is here on purpose.
- The order of the calls of `chance()` and `frames_now()` is part of the rules.
- Something that ends a game or a part sets `cut_message`, and the pass returns at once.
- After a change in `src/rules/`, run the scenarios of `test/rules/rules.py` and `test/next/lockstep.py` that reach it. `rules.py -k -c` lists the lines that no scenario reaches.

### Time

A pass lasts as long as it did in the original. `flush()` counts the cells that the original draws again, by kind, and `work()` in `src/main.c` makes T-states of them. `frames_of` gives whole frames of 50 Hz. At 60 Hz, `frame_time` makes a picture count for less. `cast_pass` notes who moved and how long the move takes, and `cast_frame` puts each sprite at its part of the way, so everybody moves in each frame.

### Picture

The whole town is in RAM, one byte a pixel. Pixel x, y of it is always in column x & 255 and line y % 192 of Layer 2, so a part has the same offset in both, and a scroll needs only the new columns or rows. A change goes into the town in RAM first, then `cell_show` copies it.

Depth: an index of the town from 128 up is in front of people indoors. Each of the 16 people has six 4-bit patterns of his own. In the street they are those of his picture, turned by the hardware. Indoors, `cut_make` makes them for the block of cells where he is, without what the fronts hide. `PAGE_MAP` has the kind and the front of each cell, and `map_age` changes with it. At most `CUTS` people get new patterns indoors in one picture; the others keep theirs, with their place, until the next.

Windows are tiles of 64 codes, and `rooms.bin` has the colours of the codes for each colour of a room. So a light or a blind changes the tile, and `view_window` draws it again. Doors and the rope change places with a second picture.

The interrupt comes at the end of the visible lines. It sends the scroll, then sprites, columns, rows and patterns. `frame_next` waits until it has sent the last picture.

`tools/scene.py` makes the masks that `gfx/pictures.json` cannot describe, and `src/load/load.c` does the same work on the Next. `tools/art/all.sh` paints everything.

### Sound

The rules put a sound in a queue, and its length goes to the length of the pass. The interrupt makes a level for each video line, and the copper writes one to the DAC on each line. Only the lines that change are sent. The loops that are in the slow memory of the Spectrum are slowed in 192 of 312 lines.

### Release

`make release` has a lower limit for the register search than the framework's default, because the banks take very long to compile with it.
