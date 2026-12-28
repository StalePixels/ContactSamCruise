# Tests

The original runs in MAME's 48K Spectrum, and this game in its Next. The tape must be in `original/`. All output goes to `build/test/`.

| Variable | |
|---|---|
| `PINESY` | the emulator for the original. The default is the Pinesy app |
| `CRUISE_ROMS` | the folder of MAME's ROM sets, with `spectrum`. The default is the one in the app |
| `CRUISE_JOBS` | how many runs at a time, 6 |
| `CRUISE_HARNESS` | the folder of pinesy-harness, for `test/next` |
| `PINESY_HARNESS_IMAGES` | a folder for copies of the SD card, for `test/next` |

| Program | What it compares |
|---|---|
| `rules/rules.py [-k] [-c] [NAME ...]` | `src/rules`, compiled for this computer, with the original, after each pass. Each scenario has keys and changes of memory. The rules get the original's random numbers and frame counts. `-k` uses the logs that are there, `-c` lists the lines that no scenario reached |
| `rules/time.py` | the time of a pass: fits the constants of `src/main.c` to the logs. It needs NumPy |
| `next/loads.py` | what the start makes in RAM with what the tools make of the same tape and masks |
| `next/lockstep.py [--60] [NAME ...]` | the state on the Next with the original's, after each pass, for scenarios with a log. It also shows how long the program works on each picture. A frame at 50 Hz is 20 ms |
| `next/still.py [NAME:PASS ...]` | every pixel of the town and the people on the screen, at a pass, with a picture made from the state |
| `next/sound.py` | the length of the sounds with `docs/map.md` |
| `next/profile.py [--slow MS] NAME` | nothing: it lists where the CPU is while it makes a picture |
| `next/next.py` | nothing: it runs the program, with keys and snapshots |

Those in `next/` take `--release` for that build. A log of the original comes from `rules.py`, so run the scenario there first. Name only the scenarios that you need.

The joystick question is in no scenario, because the original waits for the key inside a loop of its own.
