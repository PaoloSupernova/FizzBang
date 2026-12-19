#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Paul Holliday
"""The .fzb files app/tests/files.txt sends (tests/fzb_tool.c makes the good ones):
    tests/make_files.py FZB_TOOL DIR"""
import os
import struct
import subprocess
import sys
import zlib

tool, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
for name, seed, density in (("f1", 21, 35), ("f2", 22, 70), ("f3", 23, 15)):
    subprocess.run([tool, "make", str(seed), str(density), os.path.join(out, name + ".fzb")], check=True,
                   capture_output=True)
good = bytearray(open(os.path.join(out, "f1.fzb"), "rb").read())
bad = bytearray(good)
bad[40] ^= 0x55                                  # the body changed after its CRC-32 was made
open(os.path.join(out, "bad_crc.fzb"), "wb").write(bad)
odd = bytearray(good)
odd[16] = 9                                      # the first section a type no version knows, the CRC-32 made again
struct.pack_into("<I", odd, 12, zlib.crc32(bytes(odd[16:])))
open(os.path.join(out, "bad_section.fzb"), "wb").write(odd)
open(os.path.join(out, "empty.fzb"), "wb").close()
subprocess.run([tool, "groove", os.path.join(out, "groove.fzb")], check=True, capture_output=True)
