#!/bin/sh
# Needs the build-core folder described in the README. Runs independent measurement sections in parallel. Usage: measure.sh di.wav [start seconds]
cd "$(dirname "$0")"; O=$(mktemp -d); DI="$1"; S="${2:-0}"
for s in basic level response alias; do ./build-core/snakebite-measure $s > $O/0$s & done; wait
echo gain heat cream tight bass middle treble presence master feel c.volume c.bass c.middle c.treble c.master | tr ' ' '\n' |
  xargs -P 5 -I{} sh -c './build-core/snakebite-measure knobs "$0" "$1" {} > "$2/1{}"' "$DI" "$S" "$O"
cat $O/0*; echo "\nbands re rms: 60-200 200-500 500-1k 1-2k 2-4k 4-8k"; cat $O/1*
./build-core/snakebite-measure cpu "$DI" "$S"
