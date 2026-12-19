#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Paul Holliday
"""The projects as files (app/files.c) through fm1-base's companion services, on the host simulator, as a computer
(the site's companion page, tools/fm1_companion.py) uses them:

  - three files, empty at a first start;
  - a project file written to a slot that is not open reads back the same, byte for byte;
  - one written to the open slot loads into the open project and saves there, and reads back the same;
  - a file too big for the scratch and a damaged one are refused, and leave the slot as it was.

A restart, a power cut while a file goes in, and a file sent while the open project has unsaved changes:
app/tests/files.txt, which drives the same hooks in the simulator's script mode.

    tests/companion_test.py SIMULATOR FZB_TOOL      (make companion-test builds both and runs it)
"""
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "base", "tools"))
import fm1_companion as fc  # noqa: E402

fails = checks = 0


def check(ok, what):
    global fails, checks
    checks += 1
    if not ok:
        fails += 1
        print("FAIL", what)


def main(sim, tool):
    tmp = tempfile.mkdtemp()
    files = []
    for seed, density in ((11, 30), (12, 60), (13, 5)):
        path = os.path.join(tmp, f"p{seed}.fzb")
        subprocess.run([tool, "make", str(seed), str(density), path], check=True, capture_output=True)
        files.append(open(path, "rb").read())
    link = fc.ServeLink(f"{sim} --serve {tmp}")
    c = fc.Client(link)

    def settle(ms=3000):                                     # the device's frames: an import a step a frame
        link.run(ms)

    def read_when_ready(i):
        for _ in range(20):
            try:
                return c.read(i)
            except fc.CompanionError as e:
                if "busy" not in str(e) and "1" not in str(e):
                    raise
                settle(500)
        return None

    c.hello()
    fl = c.files()
    check([f["name"] for f in fl] == ["project1.fzb", "project2.fzb", "project3.fzb"], "three project files")
    check(all(f["size"] == 0 for f in fl), "empty at a first start")

    # a slot that is not open (the open one is slot 1, file 0)
    c.write(1, files[0])
    settle()
    back = read_when_ready(1)
    check(back == files[0], f"project2.fzb reads back as written ({len(files[0])} bytes)")

    # the open slot: it opens the project and saves it
    c.write(0, files[1])
    settle()
    back = read_when_ready(0)
    check(back == files[1], f"project1.fzb, the open slot, reads back as written ({len(files[1])} bytes)")

    # refusals: too big, damaged
    try:
        c.write(2, b"FZBP" + bytes(60000))
        check(False, "a file too big for the scratch is refused")
    except fc.CompanionError:
        check(True, "")
    bad = bytearray(files[2])
    bad[100] ^= 0xFF                                         # (the body's CRC-32 in the header no longer matches)
    try:
        c.write(2, bytes(bad))
        check(False, "a file whose own CRC-32 is wrong is refused")
    except fc.CompanionError:
        check(True, "")
    settle(200)
    check(c.files()[2]["size"] == 0, "project3.fzb unchanged by the refusals")
    c.write(2, files[2])
    settle()
    check(read_when_ready(2) == files[2], "project3.fzb then written whole")

    # while the sequencer plays, a file is not taken (status 1, busy) and reading it says busy too
    link.cmd(f"buttons {1 << 10}")                           # (PLAY, B_PLAY = 10, held then let go)
    link.run(60)
    link.cmd("buttons 0")
    link.run(200)
    try:
        c.write(2, files[0])
        check(False, "a file sent while the sequencer plays is refused")
    except fc.CompanionError as e:
        print("  refused while playing:", e)
        check("busy" in str(e).lower(), f"refused as busy ({e})")
    link.cmd(f"buttons {1 << 10}")
    link.run(60)
    link.cmd("buttons 0")
    link.run(200)
    c.write(2, files[0])
    settle()
    check(read_when_ready(2) == files[0], "taken once the sequencer stops")
    link.close()
    print(f"companion tests: {checks} checks, {fails} failed")
    return fails != 0


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    sys.exit(main(*sys.argv[1:3]))
