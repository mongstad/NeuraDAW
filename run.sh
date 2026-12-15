#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
here="$(cd -- "$(dirname -- "$0")" && pwd)"
cmake -S "$here" -B "$here/build"
cmake --build "$here/build" --target neuradaw --parallel 4
exec "$here/build/neuradaw" "$@"
