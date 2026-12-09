#!/bin/sh
set -eu
cd "$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
make
printf '\nBuilt bin/server. Run ./bin/server --port 5500\n'
