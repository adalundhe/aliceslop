#!/bin/bash
set -eu
cd "$(dirname "$0")"
exec python3 -B OrraMetal/Engine/Graph/studio.py --require-project-shaders
