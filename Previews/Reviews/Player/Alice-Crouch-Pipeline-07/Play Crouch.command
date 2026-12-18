#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
expected=$(awk '{print $1}' Release.sha256)
actual=$(shasum -a 256 Game/Release.json | awk '{print $1}')
if [ -z "$expected" ] || [ "$expected" != "$actual" ]; then
  echo "This copy of the game does not match the reviewed release." >&2
  exit 1
fi
exec /bin/bash Game/Play.command --live-player crouch-pace --yaw 1.57079632679 --zoom .97 --ev .17 --rays software --width 1920
