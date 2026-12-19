#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Paul Holliday
"""Review renders of the factory kits (brief section 13): for each kit, its eight sounds one after another (with the
kit's delay, reverb and master), then its demo song once. 16-bit stereo WAV at 44,100 Hz, with TPDF dither:

    tools/kit_review.py FZB_TOOL OUT_DIR

Needs numpy."""
import os
import subprocess
import sys
import tempfile
import wave

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit_audit import hit, read_wav24, RATE  # noqa: E402

GAP = 0.6                                       # seconds between the sounds of the tour


def write16(path, x, seed):
    rng = np.random.default_rng(seed)
    d = (rng.random(x.shape) - rng.random(x.shape)) / 32768.0          # TPDF, one LSB peak to peak
    y = np.clip(np.round((x + d) * 32767.0), -32768, 32767).astype("<i2")
    with wave.open(path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(y.tobytes())


def main(tool, out):
    os.makedirs(out, exist_ok=True)
    kits = subprocess.run([tool, "kits"], check=True, capture_output=True, text=True).stdout.splitlines()
    for line in kits:
        k = int(line.split()[0])
        name = line.split(" (")[0].split(" ", 1)[1]
        style = line.split(" (")[1].split(")")[0]
        tour = np.zeros((int((GAP * 8 + 2.0) * RATE), 2))
        for t in range(8):
            x = hit(tool, k, t + 1, 100, dry=False)
            at = int(GAP * t * RATE)
            n = min(len(x), len(tour) - at)
            tour[at:at + n] += x[:n]
        parts = [tour]
        if k:
            path = tempfile.mktemp(suffix=".wav")
            subprocess.run([tool, "kit-demo", str(k), "song", path], check=True, capture_output=True)
            parts += [np.zeros((int(0.5 * RATE), 2)), read_wav24(path)]
            os.unlink(path)
        audio = np.concatenate(parts)
        title = f"{k} {style} - {name}".replace("  ", " ")
        fname = "".join(c for c in title if c.isalnum() or c in " ._-") + ".wav"
        write16(os.path.join(out, fname), audio, 100 + k)
        print(f"{fname}: {len(audio) / RATE:.1f} s, peak {20 * np.log10(np.abs(audio).max()):.1f} dBFS")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    main(sys.argv[1], sys.argv[2])
