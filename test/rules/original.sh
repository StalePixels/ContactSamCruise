#!/bin/sh
# original.sh LIST LOG PASSES MODE: one run of the original in MAME's 48K Spectrum.
# PINESY is the emulator, CRUISE_ROMS the folder of its ROM sets, with `spectrum`.
: "${PINESY:=/Applications/Pinesy.app/Contents/MacOS/Pinesy}"
roms=$(dirname "$PINESY")/../Resources/roms
[ -d "$roms" ] && : "${CRUISE_ROMS:=$roms}"
: "${CRUISE_ROMS:?the folder that has the spectrum ROM set of MAME}"
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$here/../../build/test"
w=$(mktemp -d "$here/../../build/test/run.XXXXXX")
CRUISE_LIST=$1 CRUISE_LOG=$2 CRUISE_PASSES=$3 CRUISE_MODE=$4 CRUISE_MEMORY="$here/../../build/map/memory.bin" SDL_VIDEODRIVER=dummy \
timeout -k 5 "${CRUISE_TIME:-50}" "$PINESY" -- spectrum -rompath "$CRUISE_ROMS" -video none -sound none -nothrottle -frameskip 10 \
 -skip_gameinfo -noplugins -autoboot_script "$here/original.lua" -autoboot_delay 0 -cfg_directory "$w" -nvram_directory "$w" \
 -snapshot_directory "$w" > "$w/out" 2>&1
tail -3 "$w/out"; rm -r "$w"
