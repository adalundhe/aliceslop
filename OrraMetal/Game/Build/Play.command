#!/bin/bash
set -euo pipefail
cd -P "$(dirname "$0")"

# A build installed under a project's Saved directory shares its job slot.
# A portable install ships the CLI, its binary and the project settings.
host="$PWD"
parent="$(dirname "$PWD")"
while [[ "$parent" != / ]]; do
    if [[ "$PWD" == "$parent"/Saved/* && -x "$parent/Tools/orra" &&
          -f "$parent/OrraMetal/Engine/CLI/OrraCli.mm" ]]; then
        host="$parent"
        break
    fi
    parent="$(dirname "$parent")"
done
if [[ ! -x "$host/Tools/orra" || ( "$host" == "$PWD" && ! -x Saved/OrraMetal/orra ) ]]; then
    echo "Saint Orra requires the native Tools/orra launcher and a compiled CLI." >&2
    exit 1
fi
read -r ORRA_BUILD_ID < Saved/OrraMetal/Build.id
if [[ ! "$ORRA_BUILD_ID" =~ ^[0-9a-f]{64}$ ]]; then
    echo "Invalid Saint Orra build ID." >&2
    exit 1
fi
export ORRA_BUILD_ID
exec "$host/Tools/orra" lock --backend flock --class exclusive -- /bin/bash -c '
    cd "$1" || exit 1
    shift
    exec Saved/OrraMetal/SaintOrra "$@"
' Play.command "$PWD" "$@"
