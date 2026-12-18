#!/bin/bash
set -euo pipefail
exec "$(dirname "$0")/nell-yard-course.sh" "$@"
