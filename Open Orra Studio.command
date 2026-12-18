#!/bin/bash
# Opens Orra Studio. Builds it first when it is missing or was not built from its sources as they are now. The
# build script is the one that says which, and it takes the shared machine lock, so it may wait behind another job.
set -eu
cd "$(dirname "$0")"
bash OrraMetal/Studio/build.sh --current >/dev/null || bash OrraMetal/Studio/build.sh
open "Saved/OrraMetal/Studio/Orra Studio.app"
