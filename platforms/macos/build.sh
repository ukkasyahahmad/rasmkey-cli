#!/usr/bin/env bash
set -euo pipefail

project_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
cd "$project_root"

archive_dir="$project_root/dist/macos"
app="$archive_dir/RasmKey.app"
contents="$app/Contents"
swift_target="$(uname -m)-apple-macosx13.0"
build_dir="$project_root/build/macos"

mkdir -p "$contents/MacOS" "$contents/Resources" "$build_dir"
plutil -lint platforms/macos/Info.plist
cp simulator/index.html "$contents/Resources/simulator.html"
cp platforms/macos/Info.plist "$contents/Info.plist"

xcrun clang -std=c11 -O2 -Wall -Wextra -Werror -target "$swift_target" \
    -c engine/rasmkey.c -o "$build_dir/rasmkey.o"
xcrun swiftc -swift-version 5 -O -target "$swift_target" \
    -module-cache-path "$build_dir/module-cache" -import-objc-header engine/rasmkey.h \
    platforms/macos/*.swift "$build_dir/rasmkey.o" \
    -o "$contents/MacOS/RasmKey"

iconset="$build_dir/RasmKey.iconset"
mkdir -p "$iconset"
for size in 16 32 128 256 512; do
    sips -z "$size" "$size" assets/brand/app-icon.png --out "$iconset/icon_${size}x${size}.png" >/dev/null
    retina=$((size * 2))
    sips -z "$retina" "$retina" assets/brand/app-icon.png --out "$iconset/icon_${size}x${size}@2x.png" >/dev/null
done
icon="$contents/Resources/RasmKey.icns"
if ! iconutil -c icns -o "$icon" "$iconset"; then
    sips -s format icns "$iconset/icon_512x512.png" --out "$icon" >/dev/null
fi
application_identity=${RASMKEY_MAC_APPLICATION_IDENTITY:-}
installer_identity=${RASMKEY_MAC_INSTALLER_IDENTITY:-}
notary_profile=${RASMKEY_MAC_NOTARY_PROFILE:-}
case "${application_identity:+a}${installer_identity:+b}${notary_profile:+c}" in
    abc) codesign --force --options runtime --timestamp --sign "$application_identity" "$app" ;;
    "") codesign --force --sign - "$app" ;;
    *) echo "Set all three macOS signing and notarization settings or leave them empty." >&2; exit 1 ;;
esac
codesign --verify --strict "$app"

installer_root="$build_dir/package-root"
input_methods="$installer_root/Library/Input Methods"
mkdir -p "$input_methods" "$installer_root/usr/local/bin"
ditto "$app" "$input_methods/RasmKey.app"
install -m 0755 simulator/rasmkeysim "$installer_root/usr/local/bin/rasmkeysim"
components="$build_dir/installer-components.plist"
pkgbuild --analyze --root "$installer_root" "$components"
plutil -replace 0.BundleIsRelocatable -bool NO "$components"
installer="$archive_dir/RasmKey-macOS-$(uname -m).pkg"
set -- --root "$installer_root" --component-plist "$components" \
    --scripts platforms/macos/installer-scripts --install-location / \
    --identifier io.github.ukkasyahahmad.rasmkey.installer --version 0.1.2
if [[ -n "$installer_identity" ]]; then
    set -- --sign "$installer_identity" "$@"
fi
pkgbuild "$@" "$installer"

if [[ -n "$notary_profile" ]]; then
    xcrun notarytool submit "$installer" --keychain-profile "$notary_profile" --wait
    xcrun stapler staple "$installer"
    xcrun stapler validate "$installer"
fi
pkgutil --payload-files "$installer"
ditto -c -k --keepParent "$app" "$archive_dir/RasmKey-macOS-$(uname -m).zip"
