#!/bin/bash
set -eu
cd "$(dirname "$0")"
exec /usr/bin/open -a Safari "$PWD/Previews/index.html"
