#!/usr/bin/env bash
# Builds DK Secret Link 愛 engine for macOS: universal (arm64 + x86_64).
#
# Two routes:
#   1. On a real Mac (Xcode Command Line Tools): clang per-arch + lipo.
#   2. Anywhere with zig >= 0.13: zig c++ cross-compile + lipo
#      (llvm-lipo from LLVM, or Apple's lipo on a Mac).
#      This is how build/dksecretlink-engine-macos was produced from Linux:
#        zig c++ -target aarch64-macos.11.0  -std=c++17 -O2 -o ...-arm64  main.cpp
#        zig c++ -target x86_64-macos.10.13  -std=c++17 -O2 -o ...-x86_64 main.cpp
#        llvm-lipo -create ...-arm64 ...-x86_64 -output dksecretlink-engine-macos
#
# Deployment targets: arm64 macOS 11.0 (first Apple Silicon release),
# x86_64 macOS 10.13. The engine only links libSystem; libc++ is static
# in the zig build (Apple clang links the system libc++ instead — also
# fine, std::filesystem there needs macOS 10.15+, so bump the x86_64
# min version below if the clang build complains about availability).
#
# The Mac install bundles this engine + yt-dlp_macos (renamed "yt-dlp")
# and NO ffmpeg: the engine detects the missing ffmpeg beside it and
# uses /usr/bin/afconvert with m4a audio instead (see main.cpp).
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build

ARM64=build/dksecretlink-engine-macos-arm64
X86_64=build/dksecretlink-engine-macos-x86_64
UNIVERSAL=build/dksecretlink-engine-macos

if [ "$(uname -s)" = "Darwin" ] && command -v clang++ >/dev/null 2>&1; then
    echo "== macOS clang (native) =="
    clang++ -arch arm64  -mmacosx-version-min=11.0  -std=c++17 -O2 -Wall -Wextra \
        -o "$ARM64" main.cpp
    clang++ -arch x86_64 -mmacosx-version-min=10.15 -std=c++17 -O2 -Wall -Wextra \
        -o "$X86_64" main.cpp
    lipo -create "$ARM64" "$X86_64" -output "$UNIVERSAL"
    # Ad-hoc signature: required for arm64 binaries to run at all.
    # (Not notarized — the installer must clear quarantine, e.g.
    #  xattr -dr com.apple.quarantine, or the user right-click > Open.)
    codesign --force -s - "$UNIVERSAL"
elif command -v zig >/dev/null 2>&1; then
    echo "== zig cross-compile =="
    zig c++ -target aarch64-macos.11.0  -std=c++17 -O2 -Wall -Wextra \
        -o "$ARM64" main.cpp
    zig c++ -target x86_64-macos.10.13  -std=c++17 -O2 -Wall -Wextra \
        -o "$X86_64" main.cpp
    LIPO="$(command -v llvm-lipo || ls /usr/lib/llvm*/bin/llvm-lipo 2>/dev/null | head -1)"
    "$LIPO" -create "$ARM64" "$X86_64" -output "$UNIVERSAL"
    # zig/lld already ad-hoc signs the arm64 slice (LC_CODE_SIGNATURE).
else
    echo "precisa de um Mac com clang ou de zig no PATH" >&2
    exit 1
fi

chmod +x "$ARM64" "$X86_64" "$UNIVERSAL"
ls -la build/
file "$UNIVERSAL"
