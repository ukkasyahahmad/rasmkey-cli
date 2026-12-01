#!/usr/bin/env bash
set -euo pipefail

project_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
cd "$project_root"

arch=$(dpkg --print-architecture)
stage="$project_root/build/linux/package"
mkdir -p "$stage/DEBIAN" "$stage/usr/libexec" "$stage/usr/share/ibus/component" \
    "$stage/usr/share/rasmkey" "$stage/usr/share/doc/rasmkey" dist/linux

# pkg-config emits a list of compiler flags and libraries.
read -r -a ibus_cflags <<< "$(pkg-config --cflags ibus-1.0)"
read -r -a ibus_libs <<< "$(pkg-config --libs ibus-1.0)"
cc -std=c11 -O2 -Wall -Wextra -Werror "${ibus_cflags[@]}" -Iengine \
    platforms/linux/engine.c engine/rasmkey.c "${ibus_libs[@]}" -o "$stage/usr/libexec/rasmkey-ibus"

install -m 0644 platforms/linux/rasmkey.xml "$stage/usr/share/ibus/component/rasmkey.xml"
install -m 0644 assets/brand/app-icon.png "$stage/usr/share/rasmkey/app-icon.png"
install -D -m 0755 simulator/rasmkeysim "$stage/usr/bin/rasmkeysim"
install -m 0644 simulator/index.html "$stage/usr/share/rasmkey/simulator.html"
install -m 0644 LICENSE "$stage/usr/share/doc/rasmkey/copyright"
cat > "$stage/DEBIAN/control" <<CONTROL
Package: rasmkey
Version: 0.1.2
Section: utils
Priority: optional
Architecture: $arch
Maintainer: RasmKey contributors <ukkasyahahmad@users.noreply.github.com>
Depends: ibus, libibus-1.0-5, xdg-utils
Description: Phonetic Arabic input method for IBus
 Types standard Arabic on a Latin QWERTY keyboard.
CONTROL
"$stage/usr/libexec/rasmkey-ibus" --version
dpkg-deb --root-owner-group --build "$stage" "dist/linux/rasmkey_0.1.2_${arch}.deb"
