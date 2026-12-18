#!/bin/bash
# Construit PARTIAL-<version>-macOS.pkg à partir du VST3 compilé. À lancer sur macOS.
# Variables optionnelles : APP_SIGN_ID (Developer ID Application), PKG_SIGN_ID (Developer ID Installer)
set -euo pipefail
cd "$(dirname "$0")/.."
VERSION="${VERSION:-1.0.0}"
VST3="$(find build -type d -name 'PARTIAL.vst3' | head -1)"
[ -n "$VST3" ] || { echo "PARTIAL.vst3 introuvable : compiler d'abord"; exit 1; }

rm -rf pkgroot dist; mkdir -p pkgroot/Library/Audio/Plug-Ins/VST3 dist
cp -R "$VST3" pkgroot/Library/Audio/Plug-Ins/VST3/
BUNDLE=pkgroot/Library/Audio/Plug-Ins/VST3/PARTIAL.vst3

# Signature (ad-hoc par défaut ; obligatoire pour arm64)
codesign --force --deep --timestamp=none -s "${APP_SIGN_ID:--}" "$BUNDLE"
lipo -archs "$BUNDLE/Contents/MacOS/PARTIAL"

pkgbuild --root pkgroot --identifier com.sh4dxyz.partial.vst3 --version "$VERSION" \
         --install-location / dist/partial-component.pkg
SIGN=(); [ -n "${PKG_SIGN_ID:-}" ] && SIGN=(--sign "$PKG_SIGN_ID")
productbuild --package dist/partial-component.pkg "${SIGN[@]}" "dist/PARTIAL-${VERSION}-macOS.pkg"
rm dist/partial-component.pkg
echo "OK -> dist/PARTIAL-${VERSION}-macOS.pkg"
