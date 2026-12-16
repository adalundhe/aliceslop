#!/bin/bash
# A clean exit without a post-uninitialization receipt marker is a failure.
# Invoke as bash print.sh LOG [panels.py arguments...] in the reserved job.
set -euo pipefail
: "${ORRA_JOB_FD:?Use the project launcher}"
log=${1:?Specify a log path}
shift
here=$(cd "$(dirname "$0")" && pwd)
ma=${MAYAPY:-/Applications/Autodesk/maya2027/Maya.app/Contents/bin/mayapy}
if ! "$ma" -B "$here/panels.py" "$@" >"$log" 2>&1; then
    tail -18 "$log" >&2
    exit 1
fi
if grep -Eq '^Traceback \(most recent call last\):|^PANEL_FAILED' "$log" ||
   ! grep -Eq '^PANEL_OK (paused|batch|complete)$' "$log"; then
    echo "Missing clean Weaver completion in $log" >&2
    tail -18 "$log" >&2
    exit 1
fi
tail -6 "$log"
