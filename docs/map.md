# The original

`Contact Sam Cruise.tzx`, 50225 bytes, CRC32 F31B13C6. `tools/map/map.json` has the place of every item, `tools/map/check.py` decodes them into `build/map/`, and `tools/map/items.py` writes the table. This page says how the game works.

Richard Dymond's published disassembly, <https://github.com/skoolkid/contactsamcruise>, has the original's code with comments. Its bytes are those of this tape, but for variables. The numbers of commands in `src/rules/routines.h` are addresses in it.

## The tape

| Offset | Length | What |
|---|---|---|
| 159 | 333 | the BASIC loader, with a part that decodes itself |
| 511 | 244 | a fast block. It loads backwards from 33195. It has 132 bytes of the game, and what changes the loader for the next block |
| 760 | 49465 | the game: a flag byte, 49463 bytes, a checksum |

The long block is not in the order of memory. Its first 16572 bytes go to 0x4000 and up. Each of the other 32891 goes 247 further on than the one before, from 32976. The loader's pointer is 20 less than the place. When it passes 65535, its low byte stays and it goes on from 0x7F00. The places 33149 + 247n that this leaves out get the 132 bytes of the fast block. Some bytes fall on addresses 0 to 19, in the ROM.

At its start the game moves three things: the top line of the loading screen to 23904, its bottom line to 24160, and 32256 to 32767 to 32768. The two lines are texts and events, and the colours of the screen hide them. The loading screen is `761:6912`, and plain.

`tools/map/orig.py` does all of this in Python, and `load_unpack` in `src/load/load.c` on the Next. The bytes that are in no item lie between tables, and no code reads them.

## The town

256 x 42 cells of 8 x 8. The view is 32 x 20 cells, and shows the rows 2 to 39. Its left column goes in steps of 8, its top row is 2, 8, 14 or 20. The left column moves when Sam is less than 10 columns from the left edge of the view or more than 21, the top row when he is less than 2 rows from the top or more than 13.

The town is in blocks of 8 x 6 cells. Page 184 + y / 6 has at x / 8 the number of a block, at 32 + x / 8 the place of its attribute, and at 64 + x / 8 the state of its windows. Page 184 + x % 8 has at 128 + block a column of cells. Page 191 has 8 bits for each block, which say if this column is in the pages from 160 or from 172. There, each of the six rows has two pages, for the two bytes of the cell:

| Bits 7, 6 of the first | |
|---|---|
| 0 | a tile. People indoors are in front of it |
| 1 | a tile. People indoors are behind it, and do not show |
| 2 | a window or a house number: a front tile over an empty one |
| 3 | bars, a wire: a front tile over another tile |

Bits 4 to 2 are the set of tiles, 1 and 0 the page of the attribute. A front tile has two halves of 8 bytes, pairs of a byte that is ORed and one that is ANDed. For a window its three high bits are the state: bit 5 dark, bits 7 and 6 the blind, 2 up and 3 down. In a pair of windows, the right one has its blind in bits 1 and 0.

**Doors.** Bit 2 of the block number in page 189 is set when a door is closed. A shop has its door in page 190 too: 79 open, 83 closed. The ten doors have flags at 32752: bits 0 to 2 how long it stays open, the others which key opens it. An open door closes after 7 times 16 passes.

**Lights.** The table at 62720 has a byte for each room: 128 and 64 a switch at the left and right wall, 16, 4 and 8 a blind at the left, middle and right window, 2 a telephone, 32 the switch is for more windows: four in the hotel, else three floors. A blown fuse makes its house dark for 96 times 8 passes, and everybody but Sam stands still there.

## People

There are 16 at a time, with the numbers 215 to 230. The bytes of each are at the start of the page with his number (`person_t` in `src/rules/rules.h`). 222 and 223 are the police, 228 and 229 banknotes, 230 Sam. 215 to 221 are groups of five people, 25 bytes each, in one page. Only the one at the start of the page lives. When the view moves by a block, one group turns, and another person of it is at the start. In this way 35 people are in the town.

A place has x, y and z: 1 indoors, 2 before a wall, 4 in the street, 8 nowhere.

A picture is 3 x 5 tiles, 5 x 3 for the states 7, 15 and so on, and 2 x 2 from 120. Bit 7 of the state: he faces right, a mirror. The tile numbers are in the pages 215 to 229 at 128 + state, by columns; a state that is a multiple of 8 has the tiles of the one two later. Of each eight: 0 to 3 walk, 4 the arm is up, 7 lies.

| State | |
|---|---|
| 0 | Sam. 5 carried, 6 bends, 15, 9, 31, 10 a roll |
| 16, 24 | the police, and with somebody on the shoulder |
| 32, 40 | gangsters, the same |
| 48, 56, 72 | Lana, the fat man, Daisy |
| 54 | the sniper: the picture of a gangster, cut at the ground. The game writes his tile numbers |
| 62, 70 | banknotes |
| 80, 88, 96, 104, 112 | people of the town |
| 117, 118 | a cat |
| 121 | the hook |

Sam has eight disguises. Each replaces 15 of his tiles. The tiles of somebody who lies, and of a roll, are made by turning others.

## A pass

1. The timer at 32681 goes down. In turn, one in every second pass: doors close, messages go on, fuses are mended, the score and the money change.
2. The things of the panel. Bullets. The event table. Things that Sam found.
3. The next three of the 15 others have a turn.
4. Sam: what takes several passes goes on (a fall, a roll, the telephone, a scene with Lana), or a stride ends, or he takes a key.
5. The cells that changed are drawn again. It waits for an interrupt, if there was none since the last pass.

A pass takes one frame, or longer when there is much to draw: about 15850 T-states, plus 7033, 4558, 7647 or 7224 for each cell of the kinds 0 to 3, plus the sounds. A move of the view stops the game for 31 frames across and 29 up or down.

**Turns.** A person who does not run moves in every second turn. He does the first that he has of `busy` (a fall, a blow, the hook's flight), `sub` (a walk to a column or a floor, a knock), and the command of his list. A list ends with a restart. The commands: go to a place, walk up and down for a while or until somebody knocks, open the door, wait for Sam, chase him, carry him to a place, drop him, patrol.

**The way to a place** (`src/rules/way.c`). A place has a number: the house, the floor, and if it is on stairs. In the same house he goes to the stairs and up or down; to another one, down to the street, across, and up its steps. Between the police station and number 27 he takes the roofs when that is shorter. The hotel has steps on both sides.

**Random numbers.** The original adds 257 to a pointer and takes the byte there XOR the frame counter. Here `chance()` in `src/main.c` gives them. The order in which the rules ask is part of the rules.

## The law

A policeman sees Sam at a distance that depends on light. The table at 29194 has eight rows of three limits: down, across, both together. The row is 6 when Sam is in sight from outside, or 4 when he stands at a switch that is on. When it is less than 6 and the policeman is in sight from outside, it is 2 more. When they know the disguise, it is 1 more. A disguise that they do not know gives Sam 16 looks. Then they know it, and come to where they saw him.

They want Sam after he found the body, called them, or went into a house without its key. Bail is 20 to 90, and less than he has. With less than 46, an arrest ends the game.

A gangster has two regions before his command list, where he hunts and where he watches, then a disguise that he lets pass, and where his list goes on. He carries Sam to a roof and drops him. After a deep fall Sam loses 20 to 90, the hook and the bird.

The sniper is at one of seven places, when the street is in view. He comes in every 16th turn with a chance of 31 of 256, and with each key after the first about twice as often. A bullet takes 3 to 6 passes for a cell, more when the high byte of the money is lower. Sam has eight first aid kits. A hit after the last is the end.

A banknote gives 1, 5, 10 or 20, when a somersault ends on it: 128, 82, 38 and 8 times in 256.

## Money and the end

Every 256 frames the score goes up by one and the money down by one. With no money the game ends. A call costs 2.

## Events and things

An event at 24544 has flags, its length, conditions (an address, equal, other, less or not less, a value), and changes (an address, a value). Once it happened it is over, unless bit 6 is set. A change can ask for a routine at the end of the table: the police come, or the next part starts.

A thing at 32028 has flags, x, y and a value. There are money, keys (each with 100 of money), messages, and two that Sam has to bend for: the hook and the bird.

The story has four parts, `MODE` 1 to 4, and 0 is the demo. Between them, and at the end, is a scene: Sam walks up and down in a lit room of a dark town until the message is over.

## The telephone

There are fifteen, with four digits. A digit clicks as often as its value, and 0 ten times. A telephone that is not in the view always answers; one in the view needs somebody near. It can ask for a name: A to G, or S. 999 is the police.

## Messages

A message has letters and numbers. A number below 32 or from 100 on is another message, 96 a new line, 97 one of eight people and 98 one of eight verbs. The line shows whole words, up to 32 letters, for 4 or 7 times 32 frames. Eight messages can wait. An urgent one makes the others go on at once.

## Keys

The table at 49968 gives each letter a number, and 60672 the routine for the number. O P Q A walk: capitals take 4 passes for half a step, small letters 8. R rolls, S turns a somersault, K knocks or opens, F blows a fuse, L a light, B a blind, G takes a thing, C throws the hook, T telephones, H hangs up, D changes clothes, M the speed of messages, J the joystick. The keys come from the ROM: a held key counts once, then after 35 frames, then every 5.

## Sounds

Loops that switch the speaker, in T-states between two changes:

| Sound | Changes | Time |
|---|---|---|
| a step, a click, a gesture | 7 | 2532 |
| the sniper fires | 94 | 13 p + 56; p from 162 up by 1 |
| Sam is hit | 255 | the same; p from 253 down by 3 |
| a banknote | 1273 | 13 p + 44; p from 249 down by 1 |
| a thing | 20 times 253 | 1905, then 1476 and 241 in turn |
| he hits the ground, 7 times | 128, then 256 | 2529, 1281, and the picture moves after each |
| he wakes, for each row | 160 down to 8 | 137 up to 1125 |

The loops of the sniper, the hit and the banknote are in the slow memory of the Spectrum. While the screen is drawn they get 147 of the 224 T-states of a line, so these sounds are 1.27 times as long and have a rough tone. The original stops for every sound.

## Faults that are in the new game too

- A policeman who should ask if Sam is on a roof compares his picture with the height of the roof.
- Who recovers from a blow does not go back to his place.
- The sniper can stay up after his time is over.
- A banknote stays in the picture when Sam has the hook.
- On the hotel's steps, one who should turn to the left looks for stairs down.
- The jailer looks for ever for a bail when Sam has too little for the lowest. An arrest needs 46, so this comes only when the money runs out in the cell.
- An urgent message is not found when the queue goes round its end, and waits.
- One disguise loses a part of its hat when the arm is up.

One is not in it. When a policeman hunts Sam and stands on the hotel's porch in the column where Sam is inside, he counts as there and does not count as there, and the original stops for ever. In the new game he waits until his next turn.
