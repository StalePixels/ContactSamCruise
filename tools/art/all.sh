#!/bin/sh
# Paints every picture again, then writes the palettes and the masks and checks them.
set -e
cd "$(dirname "$0")/../.."
for painter in town cast panel loading; do
	python3 "tools/art/$painter.py"
done
python3 tools/scene.py make
python3 tools/masks.py make loading
python3 tools/scene.py check
python3 tools/masks.py check
