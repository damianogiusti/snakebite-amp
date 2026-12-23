#!/bin/sh
# Checks the real plugin against an approved render. The recordings are not in
# the repository: pass your own, or set them once in the environment.
#   tests/plugin.sh di.wav impulse.wav approved.wav window.png [second-di.wav]
cd "$(dirname "$0")/.." || exit 1
cmake --build build-plugin --target SnakebiteTest -j 8 >build-plugin/test.log 2>&1 || { grep "error:" build-plugin/test.log; exit 1; }
"$(find build-plugin/SnakebiteTest_artefacts -name SnakebiteTest -type f | head -1)" "$@"
