#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Saved/OrraMetal/Cache
exec python3 -B OrraMetal/Provenance.py --build "$@"
