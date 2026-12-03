#!/bin/bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CXX="${CXX:-c++}"
mkdir -p "$ROOT/build"

for program in seq par; do
    "$CXX" -std=c++20 -O2 -Wall -Wextra -pedantic -pthread \
        "$ROOT/cpp/$program.cpp" -o "$ROOT/build/$program"
done
