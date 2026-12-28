#!/usr/bin/env bash
# DK Secret Link 愛 — build do instalador Windows (cross-compile do Linux, mingw-w64)
#
# Uso:
#   ./build.sh                    # RELEASE: exige os 4 payloads reais; falha alto se faltar algum
#   ./build.sh --placeholder-test # TESTE: se plugin/engine ainda não existirem, embute
#                                 # placeholders PE marcados; o .exe gerado se recusa a instalar
#
# Payloads (embutidos como RCDATA em tempo de build):
#   101  ../bin/DKSecretLink.vst3/Contents/x86_64-win/DKSecretLink.vst3  (ou $VST3_PATH)
#   102  ../engine/build/dksecretlink-engine.exe                          (ou $ENGINE_PATH)
#   103  payload/yt-dlp.exe
#   104  payload/ffmpeg.exe
# Saída: DKSecretLink-Setup.exe (nesta pasta)
set -euo pipefail

cd "$(dirname "$0")"
INSTALLER_DIR="$PWD"
PROJECT_DIR="$(dirname "$INSTALLER_DIR")"

CXX="${CXX:-x86_64-w64-mingw32-g++}"
WINDRES="${WINDRES:-x86_64-w64-mingw32-windres}"
VERSION="${DKSL_VERSION:-1.0.2}"
BUILD_DATE="$(date +%Y-%m-%d)"

MODE="release"
if [[ "${1:-}" == "--placeholder-test" ]]; then
  MODE="placeholder-test"
elif [[ -n "${1:-}" ]]; then
  echo "ERRO: argumento desconhecido: $1" >&2
  echo "Uso: $0 [--placeholder-test]" >&2
  exit 2
fi

VST3_PATH="${VST3_PATH:-$PROJECT_DIR/bin/DKSecretLink.vst3/Contents/x86_64-win/DKSecretLink.vst3}"
ENGINE_PATH="${ENGINE_PATH:-$PROJECT_DIR/engine/build/dksecretlink-engine.exe}"
YTDLP_PATH="$INSTALLER_DIR/payload/yt-dlp.exe"
FFMPEG_PATH="$INSTALLER_DIR/payload/ffmpeg.exe"

command -v "$CXX" >/dev/null || { echo "ERRO: $CXX não encontrado (instale mingw-w64)." >&2; exit 1; }
command -v "$WINDRES" >/dev/null || { echo "ERRO: $WINDRES não encontrado (instale mingw-w64)." >&2; exit 1; }

PLACEHOLDER=0
mkdir -p build

# --- placeholders (só no modo teste, e só pros payloads que faltarem) --------
make_placeholder_vst3() {
  mkdir -p build/placeholder
  cat > build/placeholder/placeholder.cpp <<'EOF'
// PLACEHOLDER — NÃO É O PLUGIN DK SECRET LINK DE VERDADE.
extern "C" __declspec(dllexport) const char *DKSecretLinkPlaceholder() {
    return "PLACEHOLDER DKSecretLink.vst3 - build de teste do instalador";
}
EOF
  "$CXX" -shared -o build/placeholder/DKSecretLink.vst3 build/placeholder/placeholder.cpp
  echo "!! PLACEHOLDER gerado: build/placeholder/DKSecretLink.vst3 (DLL vazia, só pra teste)"
}

make_placeholder_engine() {
  mkdir -p build/placeholder
  cat > build/placeholder/placeholder-engine.cpp <<'EOF'
// PLACEHOLDER — NÃO É O ENGINE DK SECRET LINK DE VERDADE.
#include <cstdio>
int main() { std::printf("PLACEHOLDER dksecretlink-engine - build de teste\n"); return 0; }
EOF
  "$CXX" -static -o build/placeholder/dksecretlink-engine.exe build/placeholder/placeholder-engine.cpp
  echo "!! PLACEHOLDER gerado: build/placeholder/dksecretlink-engine.exe (só pra teste)"
}

check_payload() {  # $1=rótulo $2=caminho
  if [[ ! -s "$2" ]]; then
    echo "ERRO (release): payload ausente ou vazio: $1" >&2
    echo "       esperado em: $2" >&2
    MISSING=1
  fi
}

MISSING=0
if [[ "$MODE" == "placeholder-test" ]]; then
  if [[ ! -s "$VST3_PATH" ]]; then make_placeholder_vst3; VST3_PATH="$INSTALLER_DIR/build/placeholder/DKSecretLink.vst3"; PLACEHOLDER=1; fi
  if [[ ! -s "$ENGINE_PATH" ]]; then make_placeholder_engine; ENGINE_PATH="$INSTALLER_DIR/build/placeholder/dksecretlink-engine.exe"; PLACEHOLDER=1; fi
fi
check_payload "DKSecretLink.vst3 (shell VST3)" "$VST3_PATH"
check_payload "dksecretlink-engine.exe (engine)" "$ENGINE_PATH"
check_payload "yt-dlp.exe (payload/)" "$YTDLP_PATH"
check_payload "ffmpeg.exe (payload/)" "$FFMPEG_PATH"
if [[ "$MISSING" == 1 ]]; then
  echo "" >&2
  echo "BUILD DE RELEASE ABORTADO: faltam payloads reais (acima)." >&2
  echo "Compile o shell VST3 e o engine primeiro, ou rode '$0 --placeholder-test'" >&2
  echo "só pra validar que o instalador compila (o .exe de teste NÃO instala nada)." >&2
  exit 1
fi

# --- gera o .rc (manifesto + RCDATA + VERSIONINFO) ---------------------------
# windres aceita caminhos com / ; escapa aspas e barras invertidas.
rc_path() { printf '%s' "$1" | sed 's/\\/\\\\/g; s/"/\\"/g'; }
IFS=. read -r V1 V2 V3 _ <<<"$VERSION"
cat > build/payload.rc <<EOF
#include <windows.h>
LANGUAGE LANG_PORTUGUESE, SUBLANG_PORTUGUESE_BRAZILIAN
1 24 "$(rc_path "$INSTALLER_DIR/installer.manifest")"
101 RCDATA "$(rc_path "$VST3_PATH")"
102 RCDATA "$(rc_path "$ENGINE_PATH")"
103 RCDATA "$(rc_path "$YTDLP_PATH")"
104 RCDATA "$(rc_path "$FFMPEG_PATH")"
1 VERSIONINFO
 FILEVERSION ${V1:-0},${V2:-1},${V3:-0},0
 PRODUCTVERSION ${V1:-0},${V2:-1},${V3:-0},0
 FILEFLAGSMASK 0x3fL
 FILEFLAGS 0x0L
 FILEOS 0x40004L
 FILETYPE 0x1L
 FILESUBTYPE 0x0L
BEGIN
    BLOCK "StringFileInfo"
    BEGIN
        BLOCK "041604b0"
        BEGIN
            VALUE "CompanyName", "DKmixx"
            VALUE "FileDescription", "DK Secret Link - Instalador (plugin VST3 p/ FL Studio)"
            VALUE "FileVersion", "$VERSION"
            VALUE "InternalName", "DKSecretLink-Setup"
            VALUE "OriginalFilename", "DKSecretLink-Setup.exe"
            VALUE "ProductName", "DK Secret Link"
            VALUE "ProductVersion", "$VERSION"
        END
    END
    BLOCK "VarFileInfo"
    BEGIN
        VALUE "Translation", 0x416, 1200
    END
END
EOF

echo "== DK Secret Link 愛 — instalador (modo: $MODE, versão $VERSION, $BUILD_DATE) =="
for f in "$VST3_PATH" "$ENGINE_PATH" "$YTDLP_PATH" "$FFMPEG_PATH"; do
  printf '  payload  %12d bytes  %s\n' "$(stat -c%s "$f")" "$f"
done
[[ "$PLACEHOLDER" == 1 ]] && echo "  !! ATENÇÃO: build com PLACEHOLDER — o instalador gerado se recusa a instalar."

# Valida compilação+link do código de instalação REAL (DKSL_PLACEHOLDER=0)
# mesmo no modo placeholder-test, onde o compilador elimina esse caminho.
# Usa recursos dummy minúsculos; o .exe de checagem fica em build/ e não é entregável.
cat > build/check.rc <<EOF
#include <windows.h>
1 24 "$(rc_path "$INSTALLER_DIR/installer.manifest")"
101 RCDATA "$(rc_path "$INSTALLER_DIR/installer.manifest")"
102 RCDATA "$(rc_path "$INSTALLER_DIR/installer.manifest")"
103 RCDATA "$(rc_path "$INSTALLER_DIR/installer.manifest")"
104 RCDATA "$(rc_path "$INSTALLER_DIR/installer.manifest")"
EOF
"$WINDRES" --input build/check.rc --output build/check.o --output-format=coff
"$CXX" -O2 -mwindows -municode -static -static-libgcc -static-libstdc++ \
  -DDKSL_PLACEHOLDER=0 -o build/installer-link-check.exe installer.cpp build/check.o -lshell32 -lole32 -luuid
echo "  link-check do código release: OK (build/installer-link-check.exe, não distribuir)"

"$WINDRES" --input build/payload.rc --output build/payload.o --output-format=coff
"$CXX" -O2 -s -mwindows -municode -static -static-libgcc -static-libstdc++ \
  -DDKSL_VERSION="\"$VERSION\"" -DDKSL_BUILD_DATE="\"$BUILD_DATE\"" \
  -DDKSL_PLACEHOLDER="$PLACEHOLDER" \
  -o DKSecretLink-Setup.exe installer.cpp build/payload.o -lshell32 -lole32 -luuid

echo "== OK =="
printf '  instalador %12d bytes  %s\n' "$(stat -c%s DKSecretLink-Setup.exe)" "$INSTALLER_DIR/DKSecretLink-Setup.exe"
sha256sum DKSecretLink-Setup.exe
command -v file >/dev/null && file DKSecretLink-Setup.exe
