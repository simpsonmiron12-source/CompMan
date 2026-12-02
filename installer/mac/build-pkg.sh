#!/bin/bash
# Builds CompMan-<version>-macOS[-<label>].pkg from a folder containing CompMan.vst3, CompMan.component, CompMan.app.
# Usage: installer/mac/build-pkg.sh <folder-with-built-plugins> <output-dir> [label] [host-architectures]
#   label: Universal | AppleSilicon | Intel     host-architectures: "arm64,x86_64" | arm64 | x86_64
# Runs in the cloud build; also works on any Mac with Xcode command line tools.
set -euo pipefail
cd "$(dirname "$0")/../.."

SRC="${1:-dist/macOS}"
OUT="${2:-dist/Installers}"
LABEL="${3:-}"
HOSTARCH="${4:-arm64,x86_64}"
VERSION=$(grep -m1 -oE 'project\(CompMan VERSION [0-9.]+' CMakeLists.txt | awk '{print $3}')
WORK=$(mktemp -d)
mkdir -p "$OUT"

make_component () {   # name  source-bundle  install-location  identifier  [scripts-dir]
    local name="$1" bundle="$2" location="$3" ident="$4" scripts="${5:-}"
    mkdir -p "$WORK/$name/root"
    cp -R "$bundle" "$WORK/$name/root/"
    # Stop macOS from "relocating" the install if a copy of the bundle exists elsewhere on disk
    pkgbuild --analyze --root "$WORK/$name/root" "$WORK/$name/component.plist"
    plutil -replace 0.BundleIsRelocatable -bool NO "$WORK/$name/component.plist"
    local extra=()
    if [ -n "$scripts" ]; then chmod +x "$scripts"/*; extra=(--scripts "$scripts"); fi
    pkgbuild --root "$WORK/$name/root" --component-plist "$WORK/$name/component.plist" \
             --identifier "$ident" --version "$VERSION" --install-location "$location" \
             ${extra[@]+"${extra[@]}"} "$WORK/CompMan-$name.pkg"
}

make_component VST3 "$SRC/CompMan.vst3"      "/Library/Audio/Plug-Ins/VST3"       com.ocraudio.compman.vst3
make_component AU   "$SRC/CompMan.component" "/Library/Audio/Plug-Ins/Components" com.ocraudio.compman.au installer/mac/scripts
make_component App  "$SRC/CompMan.app"       "/Applications"                      com.ocraudio.compman.app

NAME="CompMan-$VERSION-macOS${LABEL:+-$LABEL}"
# The installer refuses to run on the wrong kind of Mac (e.g. the Intel version on an M-series Mac)
sed "s/hostArchitectures=\"[^\"]*\"/hostArchitectures=\"$HOSTARCH\"/" installer/mac/distribution.xml > "$WORK/distribution.xml"

productbuild --distribution "$WORK/distribution.xml" \
             --resources installer/mac/resources \
             --package-path "$WORK" \
             --version "$VERSION" \
             "$OUT/$NAME.pkg"

# Optional: sign the installer if a Developer ID Installer identity is available
if [ -n "${MAC_INSTALLER_IDENTITY:-}" ]; then
    productsign --sign "$MAC_INSTALLER_IDENTITY" "$OUT/$NAME.pkg" "$OUT/$NAME-signed.pkg"
    mv "$OUT/$NAME-signed.pkg" "$OUT/$NAME.pkg"
fi

rm -rf "$WORK"
echo "Built $OUT/$NAME.pkg"
