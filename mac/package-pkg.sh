#!/usr/bin/env bash
# Monta o DKSecretLink-mac.pkg — instalador de duplo clique pra macOS.
#
# Instala SÓ na pasta do usuário (sem senha de administrador):
#   ~/Library/Audio/Plug-Ins/VST3/DKSecretLink.vst3
#   ~/Library/Application Support/DKSecretLink/dksecretlink-engine
#   ~/Library/Application Support/DKSecretLink/yt-dlp
#
# Pré-requisitos (build-mac.sh gera): bin/DKSecretLink.vst3,
# engine/build/dksecretlink-engine, mac/payload-bin/yt-dlp.
# Roda só no Mac (pkgbuild/productbuild são do Xcode CLT).
set -euo pipefail
cd "$(dirname "$0")/.."

VERSION="${1:-1.0.2}"
STAGE="mac/pkg-root"
SCRIPTS="mac/pkg-scripts"
rm -rf "$STAGE" "$SCRIPTS"
mkdir -p "$STAGE/Library/Audio/Plug-Ins/VST3" \
         "$STAGE/Library/Audio/Plug-Ins/Components" \
         "$STAGE/Library/Application Support/DKSecretLink" \
         "$SCRIPTS" deliverables

cp -R bin/DKSecretLink.vst3 "$STAGE/Library/Audio/Plug-Ins/VST3/"
# AU é bônus (Logic/GarageBand); FL usa o VST3. Só entra se foi gerado.
if [ -d bin/DKSecretLink.component ]; then
    cp -R bin/DKSecretLink.component "$STAGE/Library/Audio/Plug-Ins/Components/"
fi
cp engine/build/dksecretlink-engine "$STAGE/Library/Application Support/DKSecretLink/"
cp mac/payload-bin/yt-dlp "$STAGE/Library/Application Support/DKSecretLink/"
chmod +x "$STAGE/Library/Application Support/DKSecretLink/dksecretlink-engine" \
         "$STAGE/Library/Application Support/DKSecretLink/yt-dlp"

cat > "$SCRIPTS/postinstall" <<'EOS'
#!/bin/bash
# Roda como o usuário (instalação na pasta dele). Sem senha, sem terminal.
APP_SUPPORT="$HOME/Library/Application Support/DKSecretLink"
VST3="$HOME/Library/Audio/Plug-Ins/VST3/DKSecretLink.vst3"
chmod +x "$APP_SUPPORT/dksecretlink-engine" "$APP_SUPPORT/yt-dlp" 2>/dev/null || true
# Arquivos instalados via .pkg normalmente não herdam a quarentena do
# download, mas removemos por segurança pra pessoa nunca ver bloqueio
# do Gatekeeper dentro do FL.
xattr -dr com.apple.quarantine "$APP_SUPPORT" "$VST3" "$HOME/Library/Audio/Plug-Ins/Components/DKSecretLink.component" 2>/dev/null || true
mkdir -p "$HOME/Downloads/DK Secret Link" 2>/dev/null || true
exit 0
EOS
chmod +x "$SCRIPTS/postinstall"

# Componente: payload relativo à home do usuário.
pkgbuild --root "$STAGE" \
         --scripts "$SCRIPTS" \
         --identifier com.dkmixx.dk-secret-link \
         --version "$VERSION" \
         --install-location / \
         mac/DKSecretLink-component.pkg

# Distribuição: só domínio do usuário (sem pedir senha de administrador).
cat > mac/distribution.xml <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="1">
    <title>DK Secret Link 愛</title>
    <organization>com.dkmixx</organization>
    <domains enable_anywhere="false" enable_currentUserHome="true" enable_localSystem="false"/>
    <options customize="never" require-scripts="true" rootVolumeOnly="true"/>
    <choices-outline>
        <line choice="default"/>
    </choices-outline>
    <choice id="default" title="DK Secret Link 愛">
        <pkg-ref id="com.dkmixx.dk-secret-link"/>
    </choice>
    <pkg-ref id="com.dkmixx.dk-secret-link" version="$VERSION" onConclusion="none">DKSecretLink-component.pkg</pkg-ref>
</installer-gui-script>
EOF

productbuild --distribution mac/distribution.xml \
             --package-path mac \
             deliverables/DKSecretLink-mac.pkg

rm -f mac/DKSecretLink-component.pkg
ls -lh deliverables/DKSecretLink-mac.pkg
