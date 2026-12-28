#!/usr/bin/env bash
# DK Secret Link 愛 - build da casca VST3 (Windows x64 via mingw-w64)
# Uso: ./build-shell.sh
# Saida: bin/DKSecretLink.vst3/Contents/x86_64-win/DKSecretLink.vst3
set -e
cd "$(dirname "$0")"

# Instalar o compilador cruzado (Ubuntu/Debian):
#   sudo apt-get install g++-mingw-w64-x86-64
export CC=x86_64-w64-mingw32-gcc
export CXX=x86_64-w64-mingw32-g++
export PKG_CONFIG=false

# DPF nao vai commitado no repo; baixa no commit fixado se faltar.
DPF_COMMIT="b2db699be0a10fb06690313ac5e097bfb4fe5d66"
if [ ! -f vendor/DPF/Makefile.base.mk ]; then
    rm -rf vendor/DPF
    git clone --quiet https://github.com/DISTRHO/DPF.git vendor/DPF
    git -C vendor/DPF checkout --quiet "$DPF_COMMIT"
fi

rm -rf build bin
make -C plugins/DKSecretLink -j"$(nproc)" vst3

echo "--- binarios gerados ---"
find bin -type f -exec file {} \;
find bin -type f -exec ls -lh {} \;
