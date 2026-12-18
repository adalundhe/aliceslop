#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ -z "${ORRA_JOB_FD:-}" ]]; then
    # A local installation under Saved shares the checkout's capture slot.
    run="$PWD/Tools/serial-unreal.py"
    parent=$(dirname "$PWD")
    while [[ "$parent" != / ]]; do
        if [[ -f "$parent/OrraMetal/Provenance.py" && -f "$parent/Tools/serial-unreal.py" ]]; then
            run="$parent/Tools/serial-unreal.py"
            break
        fi
        parent=$(dirname "$parent")
    done
    exec python3 -B "$run" /bin/bash "$PWD/Play.command" "$@"
fi
read -r ORRA_BUILD_ID < Saved/OrraMetal/Build.id
export ORRA_BUILD_ID
exec Saved/OrraMetal/SaintOrra "$@"
