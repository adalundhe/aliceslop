#!/bin/bash
# Audit complete captures and their published comparison movies.
set -euo pipefail
cd "$(dirname "$0")/.."
py=${BLENDER_PYTHON:-/Applications/Blender.app/Contents/Resources/5.3/python/bin/python3.13}
if [[ ! -x "$py" ]]; then py=python3; fi
python3 Tools/check-nell-idle.py --self-test
python3 Tools/check-nell-turn.py --self-test
python3 Tools/check-nell-wiring.py --self-test
python3 Tools/check-nell-fold.py
python3 Tools/check-nell-support.py listening walk strands performance
python3 Tools/check-nell-materials.py --labels Listening Hands Strands Walk Performance
python3 Tools/check-nell-transfer.py --self-test --strict walk listening hands strands performance
python3 Tools/check-nell-turn.py
python3 Tools/check-nell-idle.py
python3 Tools/check-nell-idle.py --walk
python3 Tools/check-yard-walk.py
python3 Tools/check-yard-performance.py --performance
"$py" Tools/check-nell-eyes.py
"$py" Tools/check-nell-crease.py --profiles
"$py" Tools/check-nell-pairs.py --require-shadows listening hands strands window previous
python3 Tools/check-nell-yoke.py --self-test listening hands strands walk performance
python3 Tools/check-nell-topology.py --self-test listening strands
"$py" Tools/check-nell-pixels.py --previous
