#!/bin/sh
# Builds the command-line tools into build/
cd "$(dirname "$0")" && mkdir -p build
for t in tools/*.cpp; do
  clang++ -arch arm64 -std=c++17 -O3 -ffp-contract=fast -Wall -Wextra -o "build/$(basename "$t" .cpp)" "$t" || exit 1
done
