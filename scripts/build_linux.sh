#!/bin/sh
set -eu
cd "$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
make
printf '\nBuilt bin/server-simple. Run ./bin/server-simple --port 5500\n'
