#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Paul Holliday
"""The manual's two diagrams of the FM-1's panel as FizzBang uses it (app/docs/img/keys.svg, controls.svg). The
layout is the FM-1's own; the names are FizzBang's (docs/UI.md). Run it again after a change of either:

    tools/draw_panel.py app/docs/img"""
import sys
from pathlib import Path
from xml.sax.saxutils import escape

INK, MUTED, BODY, FACE, WHITE_K, BLACK_K, ACCENT, LINE = ("#1e2b5a", "#5d6585", "#2c2f36", "#454a54", "#efe7da",
                                                          "#8fc9c0", "#e8a23a", "#9aa0ad")
FONT = 'font-family="Helvetica Neue, Helvetica, Arial, sans-serif"'


def text(x, y, s, size=13, fill=INK, anchor="middle", weight=400):
    return (f'<text x="{x:.1f}" y="{y:.1f}" {FONT} font-size="{size}" font-weight="{weight}" fill="{fill}" '
            f'text-anchor="{anchor}">{escape(s)}</text>')


def svg(w, h, body, title, desc):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" role="img" '
            f'aria-labelledby="t d"><title id="t">{escape(title)}</title><desc id="d">{escape(desc)}</desc>\n'
            + "\n".join(body) + "\n</svg>\n")


def keys():
    """the 27 keys: 16 white (steps), 11 black (8 tracks, then MUTE, FILL, KEYS)"""
    W, GAP, X0, YB, YW, KW, KH = 52, 6, 64, 70, 160, 46, 110
    white = ["F3", "G3", "A3", "B3", "C4", "D4", "E4", "F4", "G4", "A4", "B4", "C5", "D5", "E5", "F5", "G5"]
    black_after = [0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14]          # the white key each black key sits after
    black_note = ["F#3", "G#3", "A#3", "C#4", "D#4", "F#4", "G#4", "A#4", "C#5", "D#5", "F#5"]
    black_role = ["TRACK 1", "TRACK 2", "TRACK 3", "TRACK 4", "TRACK 5", "TRACK 6", "TRACK 7", "TRACK 8",
                  "MUTE", "FILL", "KEYS"]
    w = X0 + 16 * W - GAP + 20
    body = [f'<rect x="0" y="0" width="{w}" height="330" rx="18" fill="#fbf8f1"/>',
            f'<rect x="8" y="58" width="{w - 16}" height="226" rx="14" fill="{BODY}"/>',
            text(w / 2, 26, "The keys", 18, INK, weight=700),
            text(w / 2, 46, "Black keys choose tracks and hold modes; white keys are the 16 steps of the page in view",
                 13, MUTED)]
    for i, n in enumerate(white):
        x = X0 + i * W
        body.append(f'<rect x="{x}" y="{YW}" width="{KW}" height="{KH}" rx="20" fill="{WHITE_K}"/>')
        body.append(text(x + KW / 2, YW + 50, str(i + 1), 20, INK, weight=700))
        body.append(text(x + KW / 2, YW + 72, "STEP", 10, MUTED))
        body.append(text(x + KW / 2, 302, n, 11, MUTED))
    for j, a in enumerate(black_after):
        x = X0 + a * W + W - GAP / 2 - KW / 2
        mode = j >= 8
        body.append(f'<rect x="{x:.1f}" y="{YB}" width="{KW}" height="78" rx="20" '
                    f'fill="{ACCENT if mode else BLACK_K}"/>')
        role = black_role[j]
        if mode:
            body.append(text(x + KW / 2, YB + 44, role, 11, INK, weight=700))
        else:
            body.append(text(x + KW / 2, YB + 36, role.split()[1], 20, INK, weight=700))
            body.append(text(x + KW / 2, YB + 56, "TRACK", 9, INK))
        body.append(text(x + KW / 2, 322, black_note[j], 11, MUTED))
    body.append(text(X0 - 12, 302, "white", 10, MUTED, "end"))
    body.append(text(X0 - 12, 322, "black", 10, MUTED, "end"))
    return svg(w, 330, body, "FizzBang's keys",
               "Sixteen white keys, F3 to G5, are steps 1 to 16. The first eight black keys, F sharp 3 to A sharp 4, "
               "are tracks 1 to 8. C sharp 5 is MUTE, D sharp 5 is FILL and F sharp 5 is KEYS.")


def controls():
    """the knobs and buttons, by the FM-1's labels, with what each does in FizzBang"""
    w, h = 900, 470
    body = [f'<rect x="0" y="0" width="{w}" height="{h}" rx="18" fill="#fbf8f1"/>',
            text(w / 2, 26, "The knobs and buttons", 18, INK, weight=700),
            text(w / 2, 46, "The FM-1's label on the control; FizzBang's use under it", 13, MUTED),
            f'<rect x="10" y="60" width="{w - 20}" height="{h - 70}" rx="16" fill="{BODY}"/>']

    def knob(x, y, label, use, accent=False):
        body.append(f'<circle cx="{x}" cy="{y}" r="24" fill="#1c1d21" stroke="{ACCENT if accent else LINE}" '
                    f'stroke-width="2"/>')
        body.append(f'<line x1="{x}" y1="{y - 6}" x2="{x}" y2="{y - 20}" stroke="#f2ede4" stroke-width="3" '
                    f'stroke-linecap="round"/>')
        body.append(text(x, y - 34, label, 12, "#f2ede4", weight=700))
        for i, part in enumerate(use.split("|")):
            body.append(text(x, y + 42 + 14 * i, part, 11, "#d8d2c6"))

    def button(x, y, label, use, wide=78):
        body.append(f'<rect x="{x - wide / 2}" y="{y - 17}" width="{wide}" height="34" rx="7" fill="{FACE}"/>')
        body.append(text(x, y + 5, label, 13, "#f2ede4", weight=700))
        for i, part in enumerate(use.split("|")):
            body.append(text(x, y + 32 + 13 * i, part, 10.5, "#d8d2c6"))

    knob(70, 125, "MASTER", "volume", True)
    knob(170, 125, "SELECT", "first field|of a page")
    knob(70, 235, "PRESETS", "third field")
    knob(170, 235, "ALGORITHM", "second field")
    button(70, 335, "OCT-", "page of|16 steps back", 72)
    button(165, 335, "OCT+", "page of|16 steps on", 72)
    body.append(f'<rect x="250" y="86" width="190" height="170" rx="12" fill="#000" stroke="{LINE}"/>')
    body.append(text(345, 165, "screen", 14, "#f2ede4"))
    body.append(text(345, 185, "240 x 240", 11, "#d8d2c6"))
    for i, k in enumerate(("KNOB1", "KNOB2", "KNOB3", "KNOB4")):
        knob(520 + i * 100, 125, k, f"field {4 + i}")
    row1 = [("FX", "TRACK FX,|MASTER FX"), ("SEL", "shift: accent,|solo, from top"), ("ENV", "ENVELOPES"),
            ("LFO", "STEP"), ("EDIT", "SOUND, FM,|MACROS"), ("GLO", "MIX,|SETTINGS")]
    row2 = [("HOME", "PATTERN"), ("SAVE", "save, or the|PROJECT action"), ("ARP", "PROJECT"),
            ("SEQ", "SONG; held:|chain patterns"), ("PLAY", "play, stop"), ("REC", "live|recording")]
    for i, (lbl, use) in enumerate(row1):
        button(478 + i * 71, 245, lbl, use, 62)
    for i, (lbl, use) in enumerate(row2):
        button(478 + i * 71, 340, lbl, use, 62)
    body.append(text(w / 2, h - 22, "Each page puts its fields on the seven encoders: SELECT, ALGORITHM and PRESETS, "
                                    "then KNOB1 to KNOB4, as the screen's foot shows them.", 12, "#d8d2c6"))
    return svg(w, h, body, "FizzBang's knobs and buttons",
               "MASTER is the volume. SELECT, ALGORITHM, PRESETS and KNOB1 to KNOB4 edit the fields of the page in "
               "view. HOME opens PATTERN, LFO opens STEP, EDIT opens SOUND then FM then MACROS, ENV opens ENVELOPES, "
               "FX opens TRACK FX then MASTER FX, GLO opens MIX then SETTINGS, SEQ opens SONG, ARP opens PROJECT. "
               "SAVE saves, PLAY plays and stops, REC arms live recording, SEL is the shift, OCT- and OCT+ move "
               "between pages of 16 steps.")


if __name__ == "__main__":
    out = Path(sys.argv[1] if len(sys.argv) > 1 else "app/docs/img")
    out.mkdir(parents=True, exist_ok=True)
    (out / "keys.svg").write_text(keys(), encoding="utf-8")
    (out / "controls.svg").write_text(controls(), encoding="utf-8")
    print(f"{out}/keys.svg, {out}/controls.svg")
