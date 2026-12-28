#!/usr/bin/env bash
# Builds DK Secret Link 愛 engine: Linux (for testing) + Windows x64 (shipping).
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build

echo "== Linux =="
g++ -std=c++17 -O2 -Wall -Wextra -o build/engine-linux main.cpp

echo "== Windows x64 (mingw-w64, static runtime) =="
x86_64-w64-mingw32-g++ -std=c++17 -O2 -Wall -Wextra \
  -static-libgcc -static-libstdc++ -municode -s \
  -o build/dksecretlink-engine.exe main.cpp

ls -la build/
file build/engine-linux build/dksecretlink-engine.exe
