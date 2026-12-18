#!/bin/bash
set -euo pipefail
exec "$(dirname "$0")/nell-match.sh" window "$@"
