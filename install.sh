#!/usr/bin/env bash
set -euo pipefail

release_url='https://github.com/ukkasyahahmad/rasmkey-cli/releases/latest/download'

fail() {
    printf '%s\n' "$*" >&2
    exit 1
}

run_as_root() {
    if [[ $(id -u) == 0 ]]; then
        "$@"
    else
        sudo "$@"
    fi
}

os=$(uname -s)
case "$os" in
    Darwin)
        version=$(sw_vers -productVersion)
        [[ ${version%%.*} -ge 13 ]] || fail 'RasmKey requires macOS 13 or newer.'
        arch=$(uname -m)
        # Rosetta reports x86_64 to uname on Apple Silicon.
        if [[ $(sysctl -n hw.optional.arm64 2>/dev/null || true) == 1 ]]; then
            arch=arm64
        fi
        case "$arch" in
            arm64|x86_64) asset="RasmKey-macOS-$arch.pkg" ;;
            *) fail "Unsupported macOS architecture: $arch" ;;
        esac
        ;;
    Linux)
        [[ -r /etc/os-release ]] || fail 'This RasmKey installer supports Ubuntu 24.04.'
        source /etc/os-release
        [[ ${ID:-} == ubuntu && ${VERSION_ID:-} == 24.04 ]] ||
            fail 'This RasmKey installer supports Ubuntu 24.04.'
        arch=$(dpkg --print-architecture)
        case "$arch" in
            amd64|arm64) asset="RasmKey-Linux-$arch.deb" ;;
            *) fail "Unsupported Ubuntu architecture: $arch" ;;
        esac
        ;;
    *)
        fail "Unsupported OS: $os. On Windows, run install.ps1 in PowerShell."
        ;;
esac

work_dir=$(mktemp -d /tmp/rasmkey.XXXXXXXX)
trap 'rm -rf -- "$work_dir"' EXIT
package="$work_dir/$asset"

printf 'Downloading %s\n' "$asset"
curl --fail --silent --show-error --location --proto '=https' --proto-redir '=https' \
    --output "$package" "$release_url/$asset" ||
    fail "Could not download $asset from the latest RasmKey release."

case "$os" in
    Darwin)
        run_as_root /usr/sbin/installer -pkg "$package" -target /
        printf '%s\n' 'Select RasmKey from the input menu or add it in System Settings → Keyboard → Text Input.'
        ;;
    Linux)
        # The apt download sandbox needs to be able to read the local package.
        chmod a+x "$work_dir"
        chmod a+r "$package"
        run_as_root apt-get install -y "$package"
        printf '%s\n' 'Sign out and back in, then add RasmKey under Arabic in Settings → Keyboard → Input Sources.'
        ;;
esac
