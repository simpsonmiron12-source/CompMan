#!/bin/bash
# Packages the universal macOS build into the Mac versions you asked for.
#   tools/ci/mac-package.sh all | universal | apple-silicon | intel   (several can be given, space-separated)
# Each version gets:  CompMan-macOS-<Version>.zip  (plugins + install-mac.command + instructions)
#                     dist/Installers/CompMan-<ver>-macOS-<Version>.pkg
# Apple Silicon / Intel versions are cut out of the universal build with `ditto --arch` (smaller download,
# identical code), then signed again.
set -euo pipefail
cd "$(dirname "$0")/../.."

ART=build/CompMan_artefacts/Release
REQ="${*:-all}"
[ "$REQ" = "all" ] && REQ="universal apple-silicon intel"
mkdir -p dist/Installers

for v in $REQ; do
    case "$v" in
        universal)     ARCH="";       LABEL="Universal";    HOST="arm64,x86_64"; WHO="every Mac (Apple Silicon M1/M2/M3/M4 and Intel)";;
        apple-silicon) ARCH="arm64";  LABEL="AppleSilicon"; HOST="arm64";        WHO="Apple Silicon Macs (M1, M2, M3, M4...)";;
        intel)         ARCH="x86_64"; LABEL="Intel";        HOST="x86_64";       WHO="Intel Macs";;
        *) echo "Unknown Mac version '$v' (use all, universal, apple-silicon or intel)"; exit 1;;
    esac
    OUT="CompMan-macOS-$LABEL"
    echo "=== $OUT  ($WHO) ==="
    rm -rf "$OUT"; mkdir -p "$OUT"
    for b in VST3/CompMan.vst3 AU/CompMan.component Standalone/CompMan.app; do
        if [ -z "$ARCH" ]; then ditto "$ART/$b" "$OUT/$(basename "$b")"
        else ditto --arch "$ARCH" "$ART/$b" "$OUT/$(basename "$b")"; fi
    done
    echo "Architectures: $(lipo -archs "$OUT/CompMan.vst3/Contents/MacOS/CompMan")"

    if [ "${MAC_SIGN:-false}" = "true" ]; then
        tools/ci/mac-sign.sh "$OUT"
    else
        # No Apple Developer account: ad-hoc signature (required for Apple Silicon to load the plugin at all)
        for b in "$OUT/CompMan.vst3" "$OUT/CompMan.component" "$OUT/CompMan.app"; do codesign --force --deep --sign - "$b"; done
    fi

    cp docs/manual/CompMan-Manual.html "$OUT/"
    cp tools/install-mac.command "$OUT/"; chmod +x "$OUT/install-mac.command"
    sed "s|{{WHO}}|$WHO|" "docs/INSTALL-MAC.txt" > "$OUT/INSTALL ON MAC - READ ME FIRST.txt"
    ditto -c -k --sequesterRsrc --keepParent "$OUT" "$OUT.zip"

    installer/mac/build-pkg.sh "$OUT" dist/Installers "$LABEL" "$HOST"
    if [ "${MAC_SIGN:-false}" = "true" ] && [ -n "${APPLE_ID:-}" ]; then
        PKG="dist/Installers/CompMan-$(grep -m1 -oE 'project\(CompMan VERSION [0-9.]+' CMakeLists.txt | awk '{print $3}')-macOS-$LABEL.pkg"
        xcrun notarytool submit "$PKG" --apple-id "$APPLE_ID" --team-id "$APPLE_TEAM_ID" --password "$APPLE_APP_PASSWORD" --wait
        xcrun stapler staple "$PKG"
    fi
done
cp docs/INSTALL-MAC.txt "dist/Installers/INSTALL ON MAC - READ ME FIRST.txt"
sed -i '' "s|{{WHO}}|the Mac it was made for|" "dist/Installers/INSTALL ON MAC - READ ME FIRST.txt"
ls -la CompMan-macOS-*.zip dist/Installers
