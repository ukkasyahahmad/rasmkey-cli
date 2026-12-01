#!/usr/bin/env bash
set -euo pipefail

read -r -a compiler_flags <<< "$(pkg-config --cflags --libs ibus-1.0)"
mkdir -p build/linux
cc -std=c11 -O2 -Wall -Wextra -Werror platforms/linux/smoke.c "${compiler_flags[@]}" \
    -o build/linux/ibus-smoke

socket="$(mktemp -d)/ibus.sock"
export IBUS_ADDRESS="unix:path=$socket"
xvfb-run -a dbus-run-session -- bash -e -c '
    ibus-daemon --daemonize --address "$IBUS_ADDRESS" --panel disable --config disable \
        --emoji-extension disable --cache none
    for attempt in {1..50}; do
        if [[ -S "${IBUS_ADDRESS#unix:path=}" ]]; then break; fi
        sleep 0.1
    done
    timeout 25s build/linux/ibus-smoke
'
