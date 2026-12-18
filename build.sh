#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# FizzBang through fm1-base: the firmware package, or --host (simulator), --web (browser emulator), --rfm1.
#   ./build.sh [--release X.Y] [--host | --web | --rfm1]
set -e
cd "$(dirname "$0")"
PY=python3
[ -x base/.venv/bin/python ] && PY=base/.venv/bin/python
exec "$PY" base/tools/build.py app "$@"
