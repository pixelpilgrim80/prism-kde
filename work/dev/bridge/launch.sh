#!/bin/bash
set -euo pipefail
export LC_ALL=C
here=$(dirname -- "$(realpath -- "$0")")
lib="$here/../lib/prism-kde-wallpaper-bridge"
exec /usr/bin/python3 -IB "$lib/bridge.py" "$@"
