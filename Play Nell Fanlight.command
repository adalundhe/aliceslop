#!/bin/bash
# West arcade, dry by default. Wheel dollies through the lens stops. F6 for portrait.
set -eu
cd "$(dirname "$0")"
export ORRA_LOG=${ORRA_LOG:-NellFanlightPlay}
export ORRA_WIDTH=${ORRA_WIDTH:-1600} ORRA_HEIGHT=${ORRA_HEIGHT:-1000}
export ORRA_SCALE=${ORRA_SCALE:-120} ORRA_SHARPEN=${ORRA_SHARPEN:-0}
export ORRA_SHADOW_PAGES=${ORRA_SHADOW_PAGES:-16384}
export ORRA_FREE_GIB=${ORRA_FREE_GIB:-22}
exec ./"Play Nell Yard.command" -YardFanlight "$@"
