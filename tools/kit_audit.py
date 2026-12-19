#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Paul Holliday
"""Measure each factory sound, dry, one hit at velocity 100 (tests/fzb_tool.c kit-hit): peak and loudness, how
fast it falls 20 and 60 dB, its brightness (spectral centroid), its strongest frequency, where its energy lies,
and how far velocity 40 brings it down. A way to check a sound against what its role needs without listening:

    tools/kit_audit.py FZB_TOOL [KIT ...]        (make kit-audit)
    tools/kit_audit.py FZB_TOOL --demos [KIT ...] each demo's song: length, peak, loudness, and how often the
                                                  limiter holds the peak (samples within 0.2 dB of -0.5 dBFS)

Needs numpy."""
import os
import subprocess
import sys
import tempfile

import numpy as np

RATE = 44100


def hit(tool, k, t, vel=100, dry=True):
    with tempfile.NamedTemporaryFile(suffix=".raw", delete=False) as f:
        path = f.name
    subprocess.run([tool, "kit-hit", str(k), str(t), str(vel), path] + (["dry"] if dry else []), check=True)
    x = np.fromfile(path, dtype=np.float32).reshape(-1, 2)
    os.unlink(path)
    return x


def db(v):
    return 20 * np.log10(max(v, 1e-9))


def measure(x):
    m = x.mean(axis=1)
    peak = float(np.abs(x).max())
    w = int(0.005 * RATE)
    env = np.sqrt(np.convolve(m * m, np.ones(w) / w, mode="same"))
    top = int(env.argmax())
    ref = env[top]

    def fall(d):
        below = np.nonzero(env[top:] < ref * 10 ** (-d / 20))[0]
        return (below[0] / RATE * 1000) if len(below) else float("inf")

    seg = m[: int(0.2 * RATE)] * np.hanning(int(0.2 * RATE))
    spec = np.abs(np.fft.rfft(seg, 1 << 15))
    fr = np.fft.rfftfreq(1 << 15, 1 / RATE)
    centroid = float((spec * fr).sum() / max(spec.sum(), 1e-12))
    body = m[int(0.03 * RATE): int(0.25 * RATE)]
    if len(body) and np.abs(body).max() > 1e-6:
        bs = np.abs(np.fft.rfft(body * np.hanning(len(body)), 1 << 15))
        strongest = float(fr[int(bs[fr > 25].argmax()) + int((fr <= 25).sum())])
    else:
        strongest = 0.0
    e = spec ** 2
    low = float(e[fr < 150].sum() / max(e.sum(), 1e-12))
    high = float(e[fr > 5000].sum() / max(e.sum(), 1e-12))
    loud = db(float(np.sqrt((m[: int(0.3 * RATE)] ** 2).mean())))
    return dict(peak=db(peak), loud=loud, t20=fall(20), t60=fall(60), centroid=centroid, strongest=strongest,
                low=low, high=high)


def read_wav24(path):
    import wave
    w = wave.open(path)
    b = np.frombuffer(w.readframes(w.getnframes()), dtype=np.uint8).reshape(-1, 3).astype(np.int32)
    v = b[:, 0] | b[:, 1] << 8 | b[:, 2] << 16
    v = np.where(v >= 1 << 23, v - (1 << 24), v).astype(np.float64) / 8388607.0
    return v.reshape(-1, 2)


def demos(tool, kits):
    names = subprocess.run([tool, "kits"], check=True, capture_output=True, text=True).stdout.splitlines()
    for line in names[1:]:
        k = int(line.split()[0])
        if kits and str(k) not in kits:
            continue
        path = tempfile.mktemp(suffix=".wav")
        subprocess.run([tool, "kit-demo", str(k), "song", path], check=True, capture_output=True)
        v = read_wav24(path)
        os.unlink(path)
        held = float((np.abs(v) > 10 ** (-0.7 / 20)).mean() * 100)
        print(f"{line}: {len(v) / RATE:5.1f} s, peak {db(np.abs(v).max()):5.1f} dBFS, "
              f"loudness {db(np.sqrt((v ** 2).mean())):5.1f} dBFS, limiter {held:.3f} %")


def main(tool, kits):
    if kits[:1] == ["--demos"]:
        return demos(tool, kits[1:])
    names = subprocess.run([tool, "kits"], check=True, capture_output=True, text=True).stdout.splitlines()
    for line in names:
        k = int(line.split()[0])
        if kits and str(k) not in kits:
            continue
        print(line)
        print(f"  {'trk':>3}  {'peak':>6} {'loud':>6} {'-20dB':>7} {'-60dB':>7} {'bright':>7} {'strong':>7} "
              f"{'<150':>5} {'>5k':>5} {'v40':>5}")
        for t in range(1, 9):
            a = measure(hit(tool, k, t))
            soft = measure(hit(tool, k, t, 40))
            print(f"  {t:>3}  {a['peak']:6.1f} {a['loud']:6.1f} {a['t20']:6.0f}ms {a['t60']:6.0f}ms "
                  f"{a['centroid']:6.0f}Hz {a['strongest']:6.0f}Hz {a['low']:5.2f} {a['high']:5.2f} "
                  f"{soft['peak'] - a['peak']:5.1f}")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    main(sys.argv[1], sys.argv[2:])
