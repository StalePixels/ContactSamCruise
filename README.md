# Contact Sam Cruise Enhancer

A mod for the ZX Spectrum Next of the 1986 Spectrum game Contact Sam Cruise, by Microsphere, with 256-colour pictures, hardware sprites and a town that scrolls smoothly in both directions. The rules, the story and the pace are those of the original. Its start-up is that of [SPO/OGE](https://github.com/StalePixels/SPOOGE).

<img src="docs/screenshots/street.png" width="256" height="192" alt="Sam in the street before the shops at dusk"> <img src="docs/screenshots/hotel.png" width="256" height="192" alt="Sam before the Hotel Royale, with the police behind him"> <img src="docs/screenshots/title.png" width="256" height="192" alt="The loading screen: Sam at his telephone, and a man with a gun behind the blind">

Sam is a private detective with fifty bucks and a telephone. A lady called Lana needs help. There is a body in the hotel, a fat man in number 15, and somebody has a very valuable budgie.

## Get the game

The game is on SPUN, the Next's package manager: [Contact Sam Cruise Enhancer](https://spun.nextbestnetwork.com/catalogue/3cramu). On a Next with SPUN:

```
.spun get 3cramu
```

Or download the [zip](https://spun.nextbestnetwork.com/catalogue/3cramu/download) and copy its files to a folder on the SD card. The game's page is [www.stalepixels.com/dev/spooge/contact_sam_cruise](https://www.stalepixels.com/dev/spooge/contact_sam_cruise/).

## Start it

You need a ZX Spectrum Next with 2 MB.

Open `ContactSamCruise.nex` in the NextZXOS Browser. The first run downloads the original tape image through the Next's WiFi and saves it as `Contact Sam Cruise.tzx`, beside the NEX. Later runs need no network. You can also put the file there yourself. It must be 50225 bytes with CRC32 `F31B13C6`. The program checks it at each start, and never writes over a file that is on the card.

## Play

The game starts with a demo. Press a letter or a digit to play.

| Key | |
|---|---|
| O, P | left, right |
| Q, A | up and down stairs and steps |
| R, S | roll, somersault. End a somersault on a banknote to get it |
| K | knock at a door, or open it |
| T | telephone. Then the digits of the number, or the first letter of a name. H hangs up |
| L, B | light, blind |
| F | blow the fuse of the house |
| G | take a thing |
| C | throw the hook |
| D | change clothes |
| M | messages slower or faster |
| J | joystick: K Kempston, C cursor, I Interface 2, N none |

With CAPS SHIFT, Sam runs. A held key repeats like on a Spectrum, so tap to turn.

- The panel shows what there is where you stand: a fuse, a door, a light, a telephone.
- Every five seconds cost a dollar. With no money the game is over.
- The police know you by your clothes. Change them where nobody sees you.
- Somebody who carries you off drops you from a roof.
- Your own number is 7337. Daisy takes the messages.

## Build

You need git, GNU make, Python 3.9 or later, and Docker with `z88dk/z88dk:latest`.

```
git submodule update --init
make            build/debug/ContactSamCruise.nex
make release    build/release/ContactSamCruise.nex
```

The build does not need the tape. The tools that make the pictures do, in `original/`, and they need Pillow and NumPy.

`game.cfg` has the settings of the start-up. [docs/map.md](docs/map.md) describes the original, [AGENTS.md](AGENTS.md) this program, and [test/README.md](test/README.md) the tests.

## Licence

The framework in the program, Git Init to Games Hit, is Copyright (c) 2026 Xalior/Stale Pixels, under the [MIT licence](https://github.com/StalePixels/gitinit2gameshit/blob/main/LICENSE).
