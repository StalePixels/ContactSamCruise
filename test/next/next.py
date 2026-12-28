#!/usr/bin/env python3
"""Runs the program on the Next, started from NextZXOS beside the original.

usage: next.py [--release] [--60] [--seconds N] [--snap T,T...] [--key T TEXT] [--probe FILE] [NAME]

The program is ready about 15 seconds after the start. It prints the folder of the run, with
the snapshots. A probe is a Lua file of pinesy-harness; it gets CRUISE_MAP, the link map.
CRUISE_HARNESS is the folder of pinesy-harness, and PINESY_HARNESS_IMAGES one for copies of
the SD card. Other test programs here use run().
"""
import argparse
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(ROOT, 'build', 'test')
TAPE = 'Contact Sam Cruise.tzx'


def run(name, build='debug', sixty=False, seconds=40, snaps=(), keys=(), probe=None, env=(), timeout=100):
    """Returns the folder of the run and what the harness said."""
    for need in ('CRUISE_HARNESS', 'PINESY_HARNESS_IMAGES'):
        if need not in os.environ:
            sys.exit(f'{need} is not set')
    os.makedirs(OUT, exist_ok=True)
    scn = os.path.join(OUT, name + '.scn')
    with open(scn, 'w') as f:
        f.write(f'put {ROOT}/build/{build}/ContactSamCruise.nex /cruise/cruise.nex\nput $CRUISE_TAPE /cruise/tape.tzx\n')
        if sixty:
            f.write('autostart OUT 9275,5: OUT 9531,5\n')
        f.write(f'autostart .cd "/cruise"\nautostart MOVE "tape.tzx" TO "{TAPE}"\nautostart .nexload cruise.nex\nno-network\nmame -nothrottle\n')
        if snaps:
            f.write('snap ' + ' '.join(str(s) for s in snaps) + '\n')
        for t, text in keys:
            f.write(f'key {t} {text}\n')
        f.write(f'seconds {seconds}\ntimeout {timeout}\n')
    e = dict(os.environ, CRUISE_TAPE=os.path.join(ROOT, 'original', TAPE), PINESY_HARNESS_RUNS=os.path.join(OUT, 'runs'),
             CRUISE_MAP=f'{ROOT}/build/{build}/tmp/ContactSamCruise.map', CRUISE_OUT=os.path.join(OUT, name + '.out'))
    e.update(dict(env))
    if probe:
        e['PINESY_HARNESS_PROBE'] = os.path.join(HERE, probe)
    done = subprocess.run([sys.executable, os.path.join(os.environ['CRUISE_HARNESS'], 'run.py'), scn], env=e, capture_output=True, text=True)
    folder = os.path.join(OUT, 'runs', name)
    folder = os.path.join(folder, sorted(n for n in os.listdir(folder) if n != 'latest')[-1])
    image = os.path.join(folder, 'sd.img')
    if os.path.islink(image) and os.path.exists(image):
        os.remove(os.path.realpath(image))
    return folder, done.stdout + done.stderr


if __name__ == '__main__':
    p = argparse.ArgumentParser(usage=__doc__)
    p.add_argument('name', nargs='?', default='look')
    p.add_argument('--release', action='store_true')
    p.add_argument('--60', dest='sixty', action='store_true')
    p.add_argument('--seconds', type=float, default=40)
    p.add_argument('--snap', default='')
    p.add_argument('--key', nargs=2, action='append', default=[])
    p.add_argument('--probe')
    a = p.parse_args()
    folder, said = run(a.name, 'release' if a.release else 'debug', a.sixty, a.seconds, [s for s in a.snap.split(',') if s], a.key, a.probe)
    print(said[-600:])
    print(folder)
