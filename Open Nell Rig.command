#!/bin/bash
# Use a fresh Blender process. The panel lives in this session only.
set -euo pipefail
cd "$(dirname "$0")"
rig="$PWD/Art/Nell-Night-Live.blend"
case "${1:-}" in
    --dialogue) rig="$PWD/Art/Nell-Night.blend" ;;
    --standing) rig="$PWD/Art/Nell-Night-Standing.blend" ;;
    --listening) rig="$PWD/Art/Nell-Night-Listening.blend" ;;
    --turn) rig="$PWD/Art/Nell-Night-Turn.blend" ;;
    --glove) rig="$PWD/Art/Nell-Night-Glove.blend" ;;
    --watch) rig="$PWD/Art/Nell-Night-Watch.blend" ;;
    --live|"") ;;
    *) echo "Choose --live, --dialogue, --standing, --listening, --turn, --watch or --glove." >&2; exit 2 ;;
esac
[[ -f "$rig" ]] || { echo "Missing $rig" >&2; exit 1; }
extra=()
case "$rig" in
    */Nell-Night-Live.blend|*/Nell-Night-Watch.blend) extra=(--python "$PWD/Art/nell_attention.py") ;;
esac
exec "${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}" --disable-autoexec "$rig" --python "$PWD/Art/nell_live_follow.py" --python "$PWD/Art/nell_controls.py" "${extra[@]}"
