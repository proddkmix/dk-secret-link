#!/usr/bin/env bash
# DK Secret Link 愛 — build completo pra macOS (universal: Apple Silicon + Intel)
#
# Roda NUM MAC com Xcode Command Line Tools (xcode-select --install),
# ou no GitHub Actions (runner macos — ver .github/workflows/build-mac.yml).
# Não roda no Linux: a UI usa Cocoa e o SDK da Apple só existe no Mac.
#
# Saída: deliverables/DKSecretLink-mac.pkg  (instalador, duplo clique)
#        deliverables/DKSecretLink-mac.zip  (pkg + LEIA-ME-MAC.md)
#
# O instalador é na pasta do usuário (~/Library), sem pedir senha de
# administrador: VST3 em ~/Library/Audio/Plug-Ins/VST3 e o motor em
# ~/Library/Application Support/DKSecretLink.
#
# Assinatura: ad-hoc (codesign -s -), que é o mínimo pra rodar em Apple
# Silicon. NÃO é assinatura de desenvolvedor nem notarizado, então o
# Gatekeeper avisa na primeira abertura (botão direito → Abrir).
# Assinatura + notarização de verdade exige conta Apple Developer
# (US$ 99/ano) — opcional, ver README.
set -euo pipefail
cd "$(dirname "$0")"

if [ "$(uname -s)" != "Darwin" ]; then
    echo "ERRO: este build precisa de um Mac (Xcode CLT). No Linux falta o SDK da Apple (Cocoa)." >&2
    echo "Alternativa sem Mac: GitHub Actions, ver .github/workflows/build-mac.yml" >&2
    exit 1
fi

VERSION="1.0.2"
ARCH_FLAGS="-arch arm64 -arch x86_64"
# 10.15 = mínimo do FL Studio no Mac; a fatia arm64 sobe pra 11.0 sozinha.
export MACOSX_DEPLOYMENT_TARGET="10.15"
export CFLAGS="${CFLAGS:-} $ARCH_FLAGS -mmacosx-version-min=10.15"
export CXXFLAGS="${CXXFLAGS:-} $ARCH_FLAGS -mmacosx-version-min=10.15 -stdlib=libc++"
export LDFLAGS="${LDFLAGS:-} $ARCH_FLAGS"
export PKG_CONFIG=false

echo "== 1/5 casca do plugin (VST3 universal) =="
# DPF nao vai commitado no repo; se nao estiver aqui (build local num
# Mac), baixa no commit fixado, o mesmo usado no build do Windows.
# No GitHub Actions o workflow ja faz esse checkout antes.
DPF_COMMIT="b2db699be0a10fb06690313ac5e097bfb4fe5d66"
if [ ! -f vendor/DPF/Makefile.base.mk ]; then
    echo "baixando DPF @ $DPF_COMMIT"
    rm -rf vendor/DPF
    git clone --quiet https://github.com/DISTRHO/DPF.git vendor/DPF
    git -C vendor/DPF checkout --quiet "$DPF_COMMIT"
fi
rm -rf build bin
make -C plugins/DKSecretLink -j"$(sysctl -n hw.ncpu)" vst3 au
VST3="bin/DKSecretLink.vst3"
[ -d "$VST3" ] || { echo "ERRO: $VST3 não foi gerado" >&2; exit 1; }
file "$VST3/Contents/MacOS/DKSecretLink"
AU="bin/DKSecretLink.component"
[ -d "$AU" ] && file "$AU/Contents/MacOS/DKSecretLink" || echo "aviso: AU não gerado (VST3 basta pro FL)"

echo "== 2/5 motor (universal) =="
mkdir -p engine/build
clang++ -std=c++17 -O2 -Wall -Wextra $ARCH_FLAGS \
    -mmacosx-version-min=10.15 -stdlib=libc++ \
    -o engine/build/dksecretlink-engine engine/main.cpp
file engine/build/dksecretlink-engine

echo "== 3/5 yt-dlp oficial (universal2) =="
# Fonte oficial: releases do yt-dlp no GitHub. Sem ffmpeg no Mac de
# propósito: o motor usa o afconvert do próprio macOS (ver engine/main.cpp).
YTDLP_URL="https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp_macos"
SUMS_URL="https://github.com/yt-dlp/yt-dlp/releases/latest/download/SHA2-256SUMS"
mkdir -p mac/payload-bin
curl -fL --retry 3 -o mac/payload-bin/yt-dlp "$YTDLP_URL"
curl -fL --retry 3 -o mac/payload-bin/SHA2-256SUMS "$SUMS_URL"
( cd mac/payload-bin && grep ' yt-dlp_macos$' SHA2-256SUMS | sed 's/yt-dlp_macos/yt-dlp/' | shasum -a 256 -c - )
chmod +x mac/payload-bin/yt-dlp
file mac/payload-bin/yt-dlp

echo "== 4/5 assinatura ad-hoc (obrigatória pra Apple Silicon carregar) =="
codesign --force --deep --sign - "$VST3"
[ -d "$AU" ] && codesign --force --deep --sign - "$AU"
codesign --force --sign - engine/build/dksecretlink-engine
# yt-dlp_macos já vem assinado/ad-hoc do projeto; não re-assinar pra
# não quebrar o auto-update (yt-dlp -U troca o próprio binário).

echo "== 5/5 instalador .pkg (pasta do usuário, sem senha) =="
bash mac/package-pkg.sh "$VERSION"

mkdir -p deliverables
cp deliverables/LEIA-ME-MAC.md /tmp/LEIA-ME-MAC.md 2>/dev/null || true
( cd deliverables && rm -f DKSecretLink-mac.zip && \
  zip -r DKSecretLink-mac.zip DKSecretLink-mac.pkg LEIA-ME-MAC.md >/dev/null )

echo "--- pronto ---"
ls -lh deliverables/DKSecretLink-mac.pkg deliverables/DKSecretLink-mac.zip
echo "Teste real ainda é num Mac com FL Studio: colar com Cmd+V é o item nº 1."
