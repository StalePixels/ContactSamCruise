#!/usr/bin/env python3
"""Writes tools/map/map.json: every item of the original, at its address when the game runs.

An item is `count` blocks of `length` bytes, `step` apart. The tape has the bytes in another order
(orig.py), so an item has no offset in the file: check.py finds the offsets, and what has no item.
Lower lines of ITEMS win where two lines name a byte.
"""
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))

# id, kind, address, length, count, step, what it is
ITEMS = [
    ('tape/screen', 'screen', 0x4000, 6912, 1, 0, 'the loading screen. Its first and last 8 lines are texts and events, which go to 23904'),
    ('code/start', 'code', 32972, 13, 1, 0, 'on the tape only: copies lines of the screen'),
    ('code/rules1', 'code', 24832, 1536, 1, 0, 'Lana, scenes, the sniper, chases, banknotes, rolls, bullets'),
    ('text/low', 'text', 23296, 1248, 1, 0, 'messages'),
    ('system/variables', 'free', 23551, 353, 1, 0, 'the system variables of the Spectrum; the tape has bytes there'),
    ('text/low2', 'text', 23904, 640, 1, 0, 'messages, from the lines of the loading screen'),
    ('rules/events', 'events', 24544, 288, 1, 0, 'what happens when: conditions, then changes of memory'),
    ('keys/numbers', 'table', 25019, 20, 1, 0, 'the number keys for two kinds of joystick'),
    ('lists/at15', 'commands', 25066, 8, 1, 0, 'what the gangster at number 15 does'),
    ('rules/sniper', 'table', 25106, 7, 1, 0, 'columns where the sniper can be'),
    ('rules/note', 'table', 25395, 25, 1, 0, 'how a banknote flies, for five heights'),
    ('rules/roll', 'table', 25724, 60, 1, 0, 'the pictures and steps of a roll, then of a somersault'),
    ('rules/hit', 'table', 25990, 12, 1, 0, 'tiles of Sam that a bullet can hit'),
    ('text/main', 'text', 26368, 1024, 1, 0, 'messages'),
    ('phone/numbers', 'table', 27392, 75, 1, 0, '15 telephones: a place, and four digits'),
    ('phone/ringing', 'table', 27467, 39, 1, 0, 'telephones that ring: place, name to give, message'),
    ('phone/waiting', 'table', 27506, 38, 1, 0, 'messages that wait at a telephone, the same way'),
    ('phone/start', 'table', 27544, 25, 1, 0, 'the first byte of each of these in a new game'),
    ('text/phone', 'text', 27569, 80, 1, 0, 'messages'),
    ('text/addresses', 'table', 27649, 129, 1, 0, 'low bytes of the addresses of the messages'),
    ('text/names', 'text', 27848, 44, 1, 0, 'messages'),
    ('code/rules2', 'code', 27892, 13, 1, 0, 'telephones'),
    ('text/addresses2', 'table', 27905, 129, 1, 0, 'high bytes of the addresses'),
    ('code/rules3', 'code', 28150, 3878, 1, 0, 'messages, money, the panel, police, gangsters, telephone, things, the hook'),
    ('rules/speed', 'table', 28612, 3, 1, 0, 'the time of a message, and the last ones taken at random'),
    ('panel/telephone', 'bitmap', 28722, 38, 1, 0, 'the telephone, when it rings and when it does not'),
    ('rules/sight', 'table', 29194, 24, 1, 0, 'how far a policeman sees Sam: down, across, together'),
    ('rules/fuses', 'table', 29635, 12, 1, 0, 'where the six fuses are'),
    ('rules/doors', 'table', 29647, 21, 1, 0, 'columns of the doors of houses, then of shops'),
    ('rules/actions', 'table', 29896, 16, 1, 0, 'a routine for each thing that Sam can be doing'),
    ('rules/demo', 'table', 31104, 22, 1, 0, 'keys for the moves, and eight places that he goes to in the demo'),
    ('rules/things', 'table', 32028, 61, 1, 0, 'what there is to find: flags, place, value'),
    ('text/late', 'text', 32089, 167, 1, 0, 'messages'),
    ('state/mirror', 'free', 32256, 256, 1, 0, 'bytes turned round, which the game makes. The tape has tiles for 32768 there'),
    ('state/all', 'state', 32512, 256, 1, 0, 'the state of the game'),
    ('town/tiles', 'tiles', 32768, 8192, 1, 0, 'four sets of 256 tiles, a line of all in each page. The first set has the fronts too'),
    ('town/tiles5', 'tiles', 40960, 21, 8, 256, 'a fifth set'),
    ('town/bits', 'table', 40981, 1, 8, 256, '128, 64, 32 to 1'),
    ('steps/special', 'table', 40982, 2, 7, 256, 'what handles a step at a special place'),
    ('steps/ways', 'table', 40985, 4, 6, 256, 'the ways to try, for each direction'),
    ('town/buffer', 'free', 40990, 1, 9, 256, 'room for a tile'),
    ('town/cells', 'table', 40988, 2, 24, 256, 'the kind and the tile of columns of 6 cells'),
    ('town/cells2', 'table', 40991, 225, 24, 256, 'more of them'),
    ('town/cells3', 'table', 44032, 31, 12, 256, 'and the rest'),
    ('town/colours', 'table', 43008, 28, 4, 256, 'attributes'),
    ('town/blocks', 'table', 47104, 96, 7, 256, 'for each 8 x 6 cells: a block, a set of attributes, the state of its windows'),
    ('town/columns', 'table', 47232, 102, 8, 256, 'for each block, the column of cells for each of its 8 columns'),
    ('town/halves', 'table', 48896, 102, 1, 0, 'which of these are in the second set of pages'),
    ('town/fronts', 'table', 49152, 254, 2, 256, 'the two halves of each front tile'),
    ('keys/letters', 'table', 49968, 80, 1, 0, 'the number of a routine for each key'),
    ('steps/street', 'table', 50176, 256, 1, 0, 'the ways that are open in the street, for each column'),
    ('steps/addresses', 'table', 50432, 256, 2, 256, 'where the list of steps of each column is'),
    ('cast/tiles', 'tiles', 50944, 256, 16, 256, 'tiles of people: a line, then what stays of the ground'),
    ('state/groups', 'state', 55040, 125, 7, 256, 'seven groups of five people. The view decides which one of a group lives'),
    ('state/people', 'state', 56832, 32, 9, 256, 'two policemen, seven others, Sam'),
    ('start/people', 'table', 56864, 30, 9, 256, 'who these are in the demo and in each part, and Sam\'s scene'),
    ('cast/pictures', 'table', 55170, 118, 15, 256, 'the tile of each part of a picture, by state'),
    ('cast/more', 'tiles', 55168, 82, 16, 256, 'tiles between the pictures, for disguises and rolls'),
    ('cast/guises', 'table', 57150, 15, 8, 256, 'the tiles of each disguise'),
    ('cast/guise', 'table', 56894, 16, 1, 0, 'the tiles that a disguise replaces'),
    ('cast/guise_tiles', 'tiles', 57168, 46, 8, 256, 'tiles of disguises'),
    ('code/view', 'code', 59136, 1536, 1, 0, 'drawing, scrolling, keys, steps'),
    ('keys/routines', 'table', 60672, 42, 1, 0, 'a routine for each number of a key'),
    ('code/way', 'code', 60720, 474, 1, 0, 'the way to a place'),
    ('steps/houses', 'table', 61194, 272, 1, 0, 'for each floor: houses, and where their stairs are'),
    ('code/loop', 'code', 61440, 1280, 1, 0, 'the main loop, doors, lights, turns, commands'),
    ('rules/keys', 'table', 62177, 15, 1, 0, 'which keys of doors each person has'),
    ('rules/fixtures', 'table', 62720, 160, 1, 0, 'switches, blinds and telephones, for five floors'),
    ('code/people', 'code', 62880, 1874, 1, 0, 'commands, cats, falls, the rope'),
    ('rules/falls', 'table', 64326, 5, 1, 0, 'where a fall from each edge ends'),
    ('lists/commands', 'commands', 64756, 442, 1, 0, 'what people do, with the regions that gangsters watch'),
    ('start/groups', 'table', 65198, 210, 1, 0, 'who the 35 people of the groups are'),
    ('steps/doors', 'table', 65432, 30, 1, 0, 'the columns of the entrance of each house'),
    ('rules/door', 'table', 65462, 10, 1, 0, 'the last column of each door'),
    ('rules/fuse', 'table', 65472, 32, 1, 0, 'the fuse for each 8 columns'),
    ('start/state', 'table', 65504, 32, 1, 0, 'the last 32 bytes of the state in a new game'),
]

# The lists of steps lie in what the other tables leave free.
STEPS = [(47200, 32), (47334, 26), (47456, 32), (47590, 26), (47712, 32), (47846, 26), (47970, 30), (48102, 26), (48238, 18), (48358, 26),
         (48480, 32), (48614, 26), (48736, 32), (48870, 26), (48998, 26), (49126, 26), (49406, 2), (49662, 306), (50048, 128), (56568, 8), (65408, 24)]

def main():
    out = [dict(id=i, kind=k, address=f'0x{a:04X}', length=n, count=c, step=s, what=w) for i, k, a, n, c, s, w in ITEMS]
    out += [dict(id=f'steps/list{n}', kind='steps', address=f'0x{a:04X}', length=k, count=1, step=0,
                 what='for a column: heights, and the ways that are open there') for n, (a, k) in enumerate(STEPS)]
    with open(os.path.join(HERE, 'map.json'), 'w') as f:
        f.write('[\n' + ',\n'.join(' ' + json.dumps(i) for i in out) + '\n]\n')


if __name__ == '__main__':
    main()
