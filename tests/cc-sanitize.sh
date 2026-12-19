#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Paul Holliday
# The C compiler with AddressSanitizer and UndefinedBehaviorSanitizer, for `make sim-sanitize` (fm1-base's build
# takes one program as CC). shift-base is left out: fm1-base's fastmath.h shifts a negative int (docs/TESTING.md).
exec gcc -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -fno-omit-frame-pointer -g "$@"
