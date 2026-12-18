#!/bin/bash
set -eu
exec /bin/bash "$(dirname "$0")/Play.command" "$@" --lighting hybrid --bake Districts.orb
