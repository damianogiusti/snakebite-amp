#!/bin/sh
# Rebuilds the pictures of landing/ from the 3D scenes: bare materials, the turning knob, lettered tape.
cd "$(dirname "$0")/.." && mkdir -p build/art && O=build/art
clang++ -arch arm64 -std=c++17 -O3 -ffast-math -o $O/render art/render.cpp || exit 1
for material in cloth gold black; do $O/render $material - $O/$material.pam 48; done
$O/render turns - $O/turn 40; $O/render tape - $O/tape.pam 60
cp web/page/marker.js $O/marker.mjs; cp art/tape-words.mjs $O/; node $O/tape-words.mjs core/MarkerGlyphs.h > $O/tape-words.json
arch -arm64 /usr/bin/python3 art/landing.py $O landing/images
ls -l landing/images
