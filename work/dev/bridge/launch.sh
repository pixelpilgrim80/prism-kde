#!/bin/bash
set -euo pipefail
export LC_ALL=C
here=$(dirname -- "$(realpath -- "$0")")
lib="$here/../lib/prism-kde-wallpaper-bridge"
if [[ ${1:-} = --rollback ]]; then
    shift
    exec /usr/bin/python3 -IB "$lib/rollback.py" "$@"
fi
exec /usr/bin/python3 -IB "$lib/bridge.py" "$@"
