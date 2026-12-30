#!/usr/bin/env bash
# Give the game a private, nonblocking PCM pipe. Keep stdout available for --bench.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
game="${NOOM_BIN:-$root/build/noom-npk}"
if [[ ! -x "$game" ]]; then
    echo "Build Noom first with bash scripts/build.sh or set NOOM_BIN." >&2
    exit 1
fi
for arg in "$@"; do
    case "$arg" in
        --audio-fifo|--headless|--help|-h|--version) exec "$game" "$@" ;;
    esac
done
if command -v aplay >/dev/null; then
    exec "$game" "$@" --audio-fifo /dev/fd/3 3> >(exec aplay -q -t raw -f S16_LE -c 2 -r 22050)
elif command -v paplay >/dev/null; then
    exec "$game" "$@" --audio-fifo /dev/fd/3 3> >(exec paplay --raw --format=s16le --channels=2 --rate=22050)
else
    echo "No aplay or paplay found. Starting without live sound." >&2
    exec "$game" "$@"
fi
