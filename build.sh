#!/usr/bin/env bash
# DK Secret Link 愛 - build completo (Linux -> Windows x64)
# Uso: ./build.sh
# Requer: mingw-w64 (g++-mingw-w64-x86-64), payloads em installer/payload/
#         (yt-dlp.exe + ffmpeg.exe, ver installer/payload/SOURCES.md)
set -e
cd "$(dirname "$0")"

echo "== motor (engine) =="
./engine/build.sh

echo "== casca VST3 (shell) =="
./build-shell.sh

echo "== instalador =="
./installer/build.sh

echo "== entregaveis =="
mkdir -p deliverables
cp installer/DKSecretLink-Setup.exe deliverables/
cp README.md deliverables/LEIA-ME.md
cd deliverables
rm -f DKSecretLink-windows.zip
zip -9 DKSecretLink-windows.zip DKSecretLink-Setup.exe LEIA-ME.md
cd ..
ls -lh deliverables/
