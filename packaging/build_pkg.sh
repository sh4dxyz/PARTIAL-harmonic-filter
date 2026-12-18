#!/bin/bash
# Construit PARTIAL-<version>-macOS.pkg à partir du VST3 compilé. À lancer sur macOS.
# Variables optionnelles : APP_SIGN_ID (Developer ID Application), PKG_SIGN_ID (Developer ID Installer)
set -euo pipefail
cd "$(dirname "$0")/.."
VERSION="${VERSION:-1.0.0}"
echo "--- bundles .vst3 trouvés :"; find build -name '*.vst3' -maxdepth 6 || true
VST3="$(find build -type d -name '*.vst3' | head -1 || true)"
[ -n "$VST3" ] || { echo "::error::aucun .vst3 trouvé dans build/"; exit 1; }
NAME="$(basename "$VST3")"
echo "bundle: $VST3"; ls -R "$VST3" | head -30

rm -rf pkgroot dist; mkdir -p pkgroot/Library/Audio/Plug-Ins/VST3 dist
cp -R "$VST3" pkgroot/Library/Audio/Plug-Ins/VST3/
BUNDLE="pkgroot/Library/Audio/Plug-Ins/VST3/$NAME"

# Signature (ad-hoc par défaut ; obligatoire pour arm64)
codesign --force --deep --timestamp=none -s "${APP_SIGN_ID:--}" "$BUNDLE"
for b in "$BUNDLE"/Contents/MacOS/*; do lipo -archs "$b" || true; done

pkgbuild --root pkgroot --identifier com.sh4dxyz.partial.vst3 --version "$VERSION" \
         --install-location / dist/partial-component.pkg
SIGN=(); [ -n "${PKG_SIGN_ID:-}" ] && SIGN=(--sign "$PKG_SIGN_ID")
productbuild --package dist/partial-component.pkg ${SIGN[@]+"${SIGN[@]}"} "dist/PARTIAL-${VERSION}-macOS.pkg"
rm dist/partial-component.pkg
echo "OK -> dist/PARTIAL-${VERSION}-macOS.pkg"
