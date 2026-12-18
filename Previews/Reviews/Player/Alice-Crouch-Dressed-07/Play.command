#!/bin/bash
# The joined movement lives in a separate source tree during the engine migration.
# Use the project's own job lock and launcher with that exact character.
set -euo pipefail
review="$(cd "$(dirname "$0")" && pwd -P)"
root="$(cd "$review/../../../.." && pwd -P)"
actor="$root/Saved/OrraMetal/Movement203/Seal433"
serial="$root/Tools/serial-unreal.py"
if [[ ! -f "$actor/Variant.sha256" || ! -f "$actor/Play Saint Orra Metal.command" || ! -f "$serial" ]]; then
    echo "The integrated movement build is missing. This command runs from the AliceSlop project. For portable playback, open Crouch.html." >&2
    exit 1
fi
cd "$actor"
printf '%s  %s\n' 8f36b0fac280837703bb782653da933a3ca835d9e8959794ba9b0322c9f4ad42 Variant.sha256 | shasum -a 256 -c - >/dev/null
shasum -a 256 -c Variant.sha256 >/dev/null
if (( $# > 1 )); then
    echo "Use Play.command alone, with --interactive, or with --check." >&2
    exit 2
fi
case "${1-}" in
    --check) echo "Matched all 60 joined movement inputs." ; exit 0 ;;
    --interactive) set -- --review ;;
    "") set -- --live-player crouch-pace ;;
    *) echo "Use Play.command alone, with --interactive, or with --check." >&2; exit 2 ;;
esac
cd "$root"
exec python3 "$serial" /bin/bash "$actor/Play Saint Orra Metal.command" "$@" \
   --yaw 1.57079632679 --ev .17 --rays software --width 1920
