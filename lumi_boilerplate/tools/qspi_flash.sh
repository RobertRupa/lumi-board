#!/usr/bin/env bash
set -euo pipefail

image="${1:-build/firmware.bin}"
project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$project_dir"

if [[ ! -s "$image" ]]; then
    echo "Missing image: $image" >&2
    exit 1
fi

size="$(stat -c '%s' "$image")"
if (( size > 262144 )); then
    echo "Image exceeds 256 KiB active slot" >&2
    exit 1
fi

log="$(mktemp)"
st-util --connect-under-reset --freq=100 -m >"$log" 2>&1 &
server_pid=$!
cleanup() {
    kill "$server_pid" 2>/dev/null || true
    rm -f "$log"
}
trap cleanup EXIT

for _ in {1..50}; do
    grep -q "Listening at" "$log" && break
    if ! kill -0 "$server_pid" 2>/dev/null; then
        cat "$log" >&2
        exit 1
    fi
    sleep 0.1
done

FIRMWARE_IMAGE="$image" QSPI_PROBE_ONLY="${QSPI_PROBE_ONLY:-0}" \
gdb-multiarch -nx -batch \
    -ex "set pagination off" \
    -ex "set confirm off" \
    -ex "target remote localhost:4242" \
    -ex "monitor halt" \
    -ex "hbreak *0x0800604c" \
    -ex "continue" \
    -ex "source tools/qspi_flash.py" \
    -ex "monitor reset run"
