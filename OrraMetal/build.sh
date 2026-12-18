#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Saved/OrraMetal/Cache
exec Tools/orra lock -- make -f OrraMetal/Makefile "$@"
