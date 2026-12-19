#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Paul Holliday
"""FizzBang's factory kits, from readable text in kits/ to C for the firmware, the emulator and the tests:

    tools/gen_kits.py                  kits/*.kit -> app/engine/fzb_kits_data.h
    tools/gen_kits.py --check          fails when fzb_kits_data.h is not what kits/ gives (make test runs it)
    tools/gen_kits.py --dump KIT.kit   the kit as the C build reads it, one value a line (for a diff)

kits/README.md describes the format. The kits load in the order kits/order.txt gives: the Init kit first."""
import math
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
KITS = ROOT / "kits"
OUT = ROOT / "app" / "engine" / "fzb_kits_data.h"

TRACKS, PATTERNS, STEPS, LOCKS, STEP_LOCKS, SONG_ROWS = 8, 16, 64, 256, 16, 64
OPS, MACROS, MACRO_TARGETS = 4, 4, 4

# ------------------------------------------------------------------------------- the engine's parameters ---
# (key, values) in FZB_P_* order (app/engine/fzb_engine.h); the operator block is FZB_P_OP1 + k * 9 + field
SOUND_HEAD = ["algo", "feedback", "tune", "fine", "pitch_amount", "pitch_decay", "attack", "hold", "decay",
              "amp_level", "vel_sens", "noise", "colour", "noise_attack", "noise_decay"]
OP_FIELDS = ["mode", "ratio", "freq", "fine", "level", "attack", "hold", "decay", "vel"]
SOUND_TAIL = ["filter", "cutoff", "reso", "filter_env", "filter_decay", "drive_type", "drive", "pan", "level",
              "delay", "reverb", "choke", "macro1", "macro2", "macro3", "macro4"]
SOUND_KEYS = SOUND_HEAD + [f"op{k + 1}_{f}" for k in range(OPS) for f in OP_FIELDS] + SOUND_TAIL
P = {k: i for i, k in enumerate(SOUND_KEYS)}
P_COUNT = len(SOUND_KEYS)

# each parameter's range and default, read from the engine's own tables (app/engine/fzb_params.c)
def engine_table(name):
    src = (ROOT / "app" / "engine" / "fzb_params.c").read_text()
    body = src[src.index(name):]
    body = body[body.index("{") + 1:body.index("};")]
    return [(int(lo), int(hi), int(d)) for lo, hi, d in re.findall(r'\{"[^"]*",\s*(\d+),\s*(\d+),\s*(\d+)\}', body)]


SOUND_INFO = engine_table("fzb_sound_info[FZB_P_COUNT]")
if len(SOUND_INFO) != P_COUNT:
    raise SystemExit(f"kits: the engine has {len(SOUND_INFO)} sound parameters, this tool knows {P_COUNT}")

MASTER_KEYS = ["delay_sync", "delay_div", "delay_time", "delay_feedback", "delay_tone", "pingpong", "delay_level",
               "reverb_size", "reverb_damping", "predelay", "reverb_level", "comp", "comp_attack", "comp_release",
               "makeup", "crush_rate", "crush_bits", "crush_mix"]
MASTER_INFO = engine_table("fzb_master_info[FZB_M_COUNT]")
if len(MASTER_INFO) != len(MASTER_KEYS):
    raise SystemExit(f"kits: the engine has {len(MASTER_INFO)} master parameters, this tool knows {len(MASTER_KEYS)}")
MASTER_DEF = [d for _, _, d in MASTER_INFO]

ALGOS = ["STACK", "2 PAIRS", "3 TO 1", "BRANCH", "1 TO 3", "ADDITIVE", "STACK+1", "PAIR+2"]
RATIOS = [0.25, 0.5, 0.71, 1, 1.41, 1.5, 1.73, 2, 2.5, 2.76, 3, 3.5, 4, 4.24, 5, 5.4, 6, 6.5, 7, 7.5, 8, 9, 10, 11,
          12, 13, 14, 15, 16, 18, 24, 32]
DIVS = ["1/32", "1/16T", "1/32D", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D", "1/4", "1/2T", "1/4D", "1/2",
        "1/1T", "1/2D", "1/1"]
FILTERS, DRIVES = ["off", "lp", "hp", "bp"], ["soft", "hard", "fold", "decimate"]
RATES = ["1/2", "1/3", "1/4", "1/6", "1/8"]
NOTES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}

# where 64 means none: "+n" and "-n" count from 64
CENTRED = {"fine", "pitch_amount", "filter_env", "pan", "macro1", "macro2", "macro3", "macro4", "delay_tone"} | \
          {f"op{k + 1}_fine" for k in range(OPS)}
TIMES = {"pitch_decay": "decay", "attack": "attack", "hold": "hold", "decay": "decay", "noise_attack": "attack",
         "noise_decay": "decay", "filter_decay": "decay"} | \
        {f"op{k + 1}_{f}": f for k in range(OPS) for f in ("attack", "hold", "decay")}


class KitError(Exception):
    pass


def num(tok, where):
    try:
        return float(tok)
    except ValueError:
        raise KitError(f"{where}: '{tok}' is not a number")


def time_value(tok, curve, where):
    """'250ms' or '1.2s' on the engine's curve (fzb_dsp.h): decay 1 ms x 2^(v/11), attack 0.1 ms x 2^(v/11)"""
    m = re.fullmatch(r"([0-9.]+)(ms|s)", tok)
    if not m:
        return int(num(tok, where))
    ms = float(m.group(1)) * (1000.0 if m.group(2) == "s" else 1.0)
    if ms <= 0:
        return 0
    base = 0.1 if curve == "attack" else 1.0
    v = round(11.0 * math.log2(ms / base))
    return max(1 if curve in ("attack", "hold") else 0, min(127, v))


def hz_value(tok, lo, octaves, where):
    """'3200Hz' or '3.2kHz' on an exponential 0..127 scale from lo Hz over the given octaves"""
    m = re.fullmatch(r"([0-9.]+)(Hz|kHz)", tok)
    if not m:
        return int(num(tok, where))
    hz = float(m.group(1)) * (1000.0 if m.group(2) == "kHz" else 1.0)
    return max(0, min(127, round(127.0 * math.log2(hz / lo) / octaves)))


def note_value(tok, where):
    m = re.fullmatch(r"([A-G])(#|b)?(-?\d)", tok)
    if not m:
        return int(num(tok, where))
    n = 12 * (int(m.group(3)) + 1) + NOTES[m.group(1)] + {"#": 1, "b": -1, None: 0}[m.group(2)]
    return n


def sound_value(key, tok, where):
    """a sound parameter's byte from its text"""
    base = key.split("_", 1)[1] if re.match(r"op\d_", key) else key
    if key == "algo":
        name = tok.replace("_", " ").upper()
        return ALGOS.index(name) if name in ALGOS else int(num(tok, where))
    if key == "tune":
        return note_value(tok, where)
    if key == "filter":
        return FILTERS.index(tok) if tok in FILTERS else int(num(tok, where))
    if key == "drive_type":
        return DRIVES.index(tok) if tok in DRIVES else int(num(tok, where))
    if key == "cutoff":
        return hz_value(tok, 20.0, math.log2(1000.0), where)
    if key == "colour":
        m = re.fullmatch(r"(lp|hp):(.+)", tok)
        if m:
            if m.group(1) == "lp":
                return max(0, min(63, round(63.0 * math.log2(hz(m.group(2), where) / 200.0) / math.log2(100.0))))
            return 64 + max(0, min(63, round(63.0 * math.log2(hz(m.group(2), where) / 20.0) / math.log2(500.0))))
        return int(num(tok, where))
    if base == "freq":
        return hz_value(tok, 20.0, math.log2(800.0), where)
    if base == "ratio":
        r = num(tok, where)
        best = min(range(len(RATIOS)), key=lambda i: abs(RATIOS[i] - r))
        if abs(RATIOS[best] - r) > 0.011:
            raise KitError(f"{where}: no ratio {tok} (the table: {', '.join(str(x) for x in RATIOS)})")
        return best
    if key in TIMES:
        return time_value(tok, TIMES[key], where)
    if key in CENTRED and tok[:1] in "+-":
        return 64 + int(num(tok, where))
    return int(num(tok, where))


def hz(tok, where):
    m = re.fullmatch(r"([0-9.]+)(Hz|kHz)?", tok)
    if not m:
        raise KitError(f"{where}: '{tok}' is not a frequency")
    return float(m.group(1)) * (1000.0 if m.group(2) == "kHz" else 1.0)


def hi(key):
    return SOUND_INFO[P[key]][1]


def check_range(key, v, top, where):
    if not 0 <= v <= top:
        raise KitError(f"{where}: {key} {v} is outside 0..{top}")
    return v


def check_name(name, most, where):
    if not name or len(name) > most or not re.fullmatch(r"[A-Z0-9 \-]+", name) or name != name.strip():
        raise KitError(f"{where}: '{name}': names are 1 to {most} of A-Z, 0-9, space and -")
    if re.search(r"\d{3}", name):
        raise KitError(f"{where}: '{name}': no runs of three digits in a name (brief section 2.1)")
    return name


def pairs(toks, where):
    if len(toks) % 2:
        raise KitError(f"{where}: keys and values must pair up: {' '.join(toks)}")
    return list(zip(toks[0::2], toks[1::2]))


# ----------------------------------------------------------------------------------------------- steps ---
def step(on=1, accent=0, vel=100, micro=0, ratchets=1, rate=0, prob=100, cond=0):
    """fzb_step_t (app/engine/fzb_project.h)"""
    return (on | accent << 1 | vel << 2 | (micro + 11) << 9 | (ratchets - 1) << 14 | rate << 16 | prob << 19
            | cond << 26)


def cond_value(tok, where):
    t = tok.upper()
    fixed = {"NONE": 0, "FILL": 1, "NOT_FILL": 2, "NOTFILL": 2, "1ST": 3, "FIRST": 3, "NOT_1ST": 4, "NOT_FIRST": 4}
    if t in fixed:
        return fixed[t]
    m = re.fullmatch(r"(\d):(\d)", t)
    if m:
        a, b = int(m.group(1)), int(m.group(2))
        if 2 <= b <= 8 and 1 <= a <= b:
            return 5 + (b - 2) * (b + 1) // 2 + (a - 1)       # fzb_cond_of_ab: A:B in order of B, then A
    raise KitError(f"{where}: no condition '{tok}' (NONE, FILL, NOT_FILL, 1ST, NOT_1ST, A:B with B 2..8)")


GRID = {"x": dict(vel=100), "X": dict(vel=100, accent=1), "o": dict(vel=72), "-": dict(vel=44),
        "?": dict(vel=100, prob=50)}


# ------------------------------------------------------------------------------------------- the parser ---
def parse(path):
    kit = {"file": path.name, "tempo": 120.0, "swing": 50, "accent": 20, "seed": 1, "mutes": 0,
           "master": list(MASTER_DEF), "sounds": [None] * TRACKS, "patterns": {}, "song": [], "loop": 1}
    block, cur, pat = None, None, None
    for n, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        where = f"{path.name}:{n}"
        line = re.sub(r"(^|\s)#.*$", "", raw).rstrip()          # (a "#" inside a word is a sharp: D#3)
        if not line.strip():
            continue
        indented = line[:1] in " \t"
        toks = line.split()
        head = toks[0]
        if not indented:
            block, cur = head, None
            if head == "kit":
                kit["name"] = check_name(" ".join(toks[1:]), 15, where)
            elif head == "style":
                kit["style"] = " ".join(toks[1:])
            elif head in ("tempo", "swing", "accent", "seed"):
                kit[head] = num(toks[1], where) if head == "tempo" else int(num(toks[1], where))
            elif head == "mutes":
                for t in toks[1:]:
                    kit["mutes"] |= 1 << (int(t) - 1)
            elif head == "master":
                pass
            elif head == "sound":
                t = int(num(toks[1], where)) - 1
                if not 0 <= t < TRACKS:
                    raise KitError(f"{where}: tracks are 1 to 8")
                vals = [d for _, _, d in SOUND_INFO]          # (fzb_sound_init)
                cur = {"name": check_name(" ".join(toks[2:]), 11, where), "p": vals,
                       "macro": [[] for _ in range(MACROS)]}
                kit["sounds"][t] = cur
            elif head == "pattern":
                i = int(num(toks[1], where)) - 1
                if not 0 <= i < PATTERNS:
                    raise KitError(f"{where}: patterns are 1 to 16")
                length = 16
                for k, v in pairs(toks[2:], where):
                    if k == "length":
                        length = int(num(v, where))
                pat = {"length": check_range("length", length, 64, where), "len": [0] * TRACKS,
                       "swing": [0] * TRACKS, "steps": {}, "locks": {}}
                if length < 1:
                    raise KitError(f"{where}: a pattern is 1 to 64 steps")
                kit["patterns"][i] = pat
                cur = pat
            elif head == "song":
                for k, v in pairs(toks[1:], where):
                    if k == "loop":
                        kit["loop"] = 1 if v in ("on", "1") else 0
            else:
                raise KitError(f"{where}: '{head}' is not a heading (kit, style, tempo, swing, accent, seed, mutes, "
                               "master, sound, pattern, song)")
            continue
        # an indented line belongs to the heading above it
        if block == "master":
            for k, v in pairs(toks, where):
                if k not in MASTER_KEYS:
                    raise KitError(f"{where}: no master setting '{k}' ({', '.join(MASTER_KEYS)})")
                if k == "delay_div":
                    val = DIVS.index(v) if v in DIVS else int(num(v, where))
                elif k in ("delay_sync", "pingpong"):
                    val = {"on": 1, "off": 0}.get(v, None)
                    val = int(num(v, where)) if val is None else val
                elif k == "delay_time" and v.endswith("ms"):
                    val = max(0, min(127, round(127.0 * math.log2(float(v[:-2]) / 10.0) / math.log2(100.0))))
                elif k == "predelay" and v.endswith("ms"):
                    val = max(0, min(127, round(float(v[:-2]) * 127.0 / 100.0)))
                elif k in CENTRED and v[:1] in "+-":
                    val = 64 + int(num(v, where))
                else:
                    val = int(num(v, where))
                kit["master"][MASTER_KEYS.index(k)] = check_range(k, val, MASTER_INFO[MASTER_KEYS.index(k)][1], where)
        elif block == "sound":
            parse_sound_line(cur, toks, where)
        elif block == "pattern":
            parse_pattern_line(pat, toks, where)
        elif block == "song":
            for tok in toks:
                m = re.fullmatch(r"(\d+)(?:x(\d+))?", tok)
                if not m:
                    raise KitError(f"{where}: song rows are PATTERN or PATTERNxREPEATS: '{tok}'")
                p, r = int(m.group(1)) - 1, int(m.group(2) or 1)
                if not 0 <= p < PATTERNS or not 1 <= r <= 16:
                    raise KitError(f"{where}: '{tok}': patterns 1 to 16, repeats 1 to 16")
                kit["song"].append((p, r))
        else:
            raise KitError(f"{where}: an indented line with no heading above it")
    if "name" not in kit:
        raise KitError(f"{path.name}: no 'kit NAME' line")
    for t, s in enumerate(kit["sounds"]):
        if s is None:
            raise KitError(f"{path.name}: no sound {t + 1}")
    if len(kit["song"]) > SONG_ROWS:
        raise KitError(f"{path.name}: a song has 64 rows at most")
    for p, _ in kit["song"]:
        if p not in kit["patterns"]:
            raise KitError(f"{path.name}: the song plays pattern {p + 1}, which the kit does not have")
    if not 30.0 <= kit["tempo"] <= 300.0 or not 50 <= kit["swing"] <= 75:
        raise KitError(f"{path.name}: tempo 30 to 300, swing 50 to 75")
    return kit


def parse_sound_line(s, toks, where):
    head = toks[0]
    m = re.fullmatch(r"op([1-4])", head)
    if m:
        k = int(m.group(1))
        for f, v in pairs(toks[1:], where):
            if f == "fixed":
                s["p"][P[f"op{k}_mode"]] = 1
                s["p"][P[f"op{k}_freq"]] = check_range("freq", sound_value(f"op{k}_freq", v, where), hi(f"op{k}_freq"), where)
            elif f == "ratio":
                s["p"][P[f"op{k}_mode"]] = 0
                s["p"][P[f"op{k}_ratio"]] = sound_value(f"op{k}_ratio", v, where)
            elif f in OP_FIELDS:
                key = f"op{k}_{f}"
                s["p"][P[key]] = check_range(key, sound_value(key, v, where), hi(key), where)
            else:
                raise KitError(f"{where}: no operator field '{f}' (ratio, fixed, fine, level, attack, hold, decay, vel)")
        return
    m = re.fullmatch(r"macro([1-4])", head)
    if m and len(toks) > 1 and not re.fullmatch(r"[+-]?\d+", toks[1]):
        i = int(m.group(1)) - 1
        for key, depth in pairs(toks[1:], where):
            if key not in P or key.startswith("macro"):
                raise KitError(f"{where}: a macro cannot move '{key}'")
            d = int(num(depth, where))
            if not -64 <= d <= 63:
                raise KitError(f"{where}: a macro's depth is -64 to 63")
            s["macro"][i].append((P[key], d))
        if len(s["macro"][i]) > MACRO_TARGETS:
            raise KitError(f"{where}: a macro moves four parameters at most")
        return
    for key, v in pairs(toks, where):
        if key not in P or re.match(r"op\d_", key):
            raise KitError(f"{where}: no sound parameter '{key}'")
        s["p"][P[key]] = check_range(key, sound_value(key, v, where), hi(key), where)


def parse_pattern_line(pat, toks, where):
    head = toks[0]
    if re.fullmatch(r"[1-8]", head):
        t = int(head) - 1
        grid = "".join(toks[1:]).replace("|", "")
        if len(grid) > pat["length"]:
            raise KitError(f"{where}: {len(grid)} steps in a pattern of {pat['length']}")
        for i, c in enumerate(grid):
            if c == ".":
                continue
            if c not in GRID:
                raise KitError(f"{where}: '{c}' is not a step (. x X o - ?)")
            pat["steps"][(t, i)] = dict(GRID[c])
        return
    if head == "track":
        t = int(num(toks[1], where)) - 1
        for k, v in pairs(toks[2:], where):
            if k == "len":
                pat["len"][t] = check_range("len", int(num(v, where)), 64, where)
            elif k == "swing":
                sw = int(num(v, where))
                if not 50 <= sw <= 75:
                    raise KitError(f"{where}: a track's swing is 50 to 75")
                pat["swing"][t] = sw
            else:
                raise KitError(f"{where}: a track takes len and swing")
        return
    if head == "step":
        t, i = int(num(toks[1], where)) - 1, int(num(toks[2], where)) - 1
        st = pat["steps"].setdefault((t, i), dict(vel=100))
        rest = toks[3:]
        while rest:
            k = rest.pop(0)
            if k == "accent":
                st["accent"] = 1
            elif k == "off":
                pat["steps"].pop((t, i))
                return
            elif k == "ratchet":
                st["ratchets"] = int(num(rest.pop(0), where))
                st["rate"] = RATES.index(rest.pop(0)) if rest and rest[0] in RATES else 0
                if not 1 <= st["ratchets"] <= 4:
                    raise KitError(f"{where}: ratchets 1 to 4")
            elif k in ("vel", "prob", "micro"):
                v = int(num(rest.pop(0), where))
                lim = {"vel": (1, 127), "prob": (0, 100), "micro": (-11, 11)}[k]
                if not lim[0] <= v <= lim[1]:
                    raise KitError(f"{where}: {k} {lim[0]} to {lim[1]}")
                st[k] = v
            elif k == "cond":
                st["cond"] = cond_value(rest.pop(0), where)
            else:
                raise KitError(f"{where}: a step takes accent, vel, prob, micro, ratchet N RATE, cond, off")
        return
    if head == "lock":
        t, i = int(num(toks[1], where)) - 1, int(num(toks[2], where)) - 1
        for key, v in pairs(toks[3:], where):
            if key not in P:
                raise KitError(f"{where}: no sound parameter '{key}' to lock")
            pat["locks"][(t, i, P[key])] = check_range(key, sound_value(key, v, where), hi(key), where)
        return
    raise KitError(f"{where}: a pattern takes track grids (1 to 8), track, step and lock lines")


# ----------------------------------------------------------------------------------------------- output ---
def finish(kit):
    """the steps as fzb_step_t, sorted; the locks sorted and capped as the engine keeps them"""
    for i, pat in kit["patterns"].items():
        steps = []
        for (t, s), st in sorted(pat["steps"].items()):
            if s >= pat["length"] and not pat["len"][t]:
                raise KitError(f"{kit['file']}: pattern {i + 1}, track {t + 1}: step {s + 1} past the pattern's end")
            steps.append((t, s, step(**st)))
        pat["out_steps"] = steps
        locks = sorted((t, s, p, v) for (t, s, p), v in pat["locks"].items())
        if len(locks) > LOCKS:
            raise KitError(f"{kit['file']}: pattern {i + 1} has {len(locks)} locks; 256 at most")
        per = {}
        for t, s, _, _ in locks:
            per[(t, s)] = per.get((t, s), 0) + 1
            if per[(t, s)] > STEP_LOCKS:
                raise KitError(f"{kit['file']}: pattern {i + 1}, track {t + 1}, step {s + 1}: 16 locks at most")
            if (t, s) not in pat["steps"]:
                raise KitError(f"{kit['file']}: pattern {i + 1}: a lock on track {t + 1} step {s + 1}, which is off")
        pat["out_locks"] = locks
    return kit


def c_str(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def emit(kits):
    out = ["/* SPDX-License-Identifier: GPL-3.0-only",
           " * Copyright (C) 2026 Paul Holliday */",
           "/* Generated by tools/gen_kits.py from the .kit files in kits/: change the kits there, then run make kits. Included",
           " * by app/engine/kits.c alone. */", ""]
    for k, kit in enumerate(kits):
        out.append(f"/* {k}: {kit['name']} ({kit['file']}) */")
        steps, locks, pats = [], [], []
        for i in sorted(kit["patterns"]):
            pat = kit["patterns"][i]
            pats.append((i, pat, len(steps), len(pat["out_steps"]), len(locks), len(pat["out_locks"])))
            steps += pat["out_steps"]
            locks += pat["out_locks"]
        out.append(f"static const fzb_kit_step_t KIT{k}_STEPS[] = {{")
        out += [f"    {{{t}, {s}, 0x{v:08X}u}}," for t, s, v in steps] or ["    {0, 0, 0u},"]
        out.append("};")
        out.append(f"static const fzb_plock_t KIT{k}_LOCKS[] = {{")
        out += [f"    {{{t}, {s}, {p}, {v}}}," for t, s, p, v in locks] or ["    {0, 0, 0, 0},"]
        out.append("};")
        out.append(f"static const fzb_kit_pattern_t KIT{k}_PATTERNS[] = {{")
        for i, pat, s0, ns, l0, nl in pats:
            out.append(f"    {{{i}, {pat['length']}, {{{', '.join(map(str, pat['len']))}}}, "
                       f"{{{', '.join(map(str, pat['swing']))}}}, {s0}, {ns}, {l0}, {nl}}},")
        if not pats:
            out.append("    {0, 16, {0}, {0}, 0, 0, 0, 0},")
        out.append("};")
        song = kit["song"]
        out.append(f"static const fzb_song_row_t KIT{k}_SONG[] = {{")
        out += [f"    {{{p}, {r}}}," for p, r in song] or ["    {0, 1},"]
        out.append("};")
        out.append(f"static const fzb_kit_sound_t KIT{k}_SOUNDS[{TRACKS}] = {{")
        for s in kit["sounds"]:
            macro = []
            for m in s["macro"]:
                tg = [f"{{{p}, {d}}}" for p, d in m] + [f"{{{P_COUNT}, 0}}"] * (MACRO_TARGETS - len(m))
                macro.append("{" + ", ".join(tg) + "}")
            out.append(f"    {{{c_str(s['name'])}, {{{', '.join(map(str, s['p']))}}},")
            out.append(f"     {{{', '.join(macro)}}}}},")
        out.append("};")
        out.append("")
    out.append(f"static const fzb_kit_t KITS[{len(kits)}] = {{")
    for k, kit in enumerate(kits):
        tempo10 = round(kit["tempo"] * 10)
        out.append(f"    {{{c_str(kit['name'])}, {c_str(kit.get('style', ''))}, {tempo10}, {kit['swing']}, "
                   f"{kit['accent']}, {kit['mutes']}, {kit['loop']}, {kit['seed']}u,")
        out.append(f"     {{{', '.join(map(str, kit['master']))}}},")
        out.append(f"     KIT{k}_SOUNDS, KIT{k}_PATTERNS, {len(kit['patterns'])}, KIT{k}_STEPS, KIT{k}_LOCKS, "
                   f"KIT{k}_SONG, {len(kit['song'])}}},")
    out.append("};")
    return "\n".join(out) + "\n"


def load_all():
    order = [ln.split("#", 1)[0].strip() for ln in (KITS / "order.txt").read_text().splitlines()]
    order = [o for o in order if o]
    kits = [finish(parse(KITS / o)) for o in order]
    names = [k["name"] for k in kits]
    if len(set(names)) != len(names):
        raise KitError("two kits share a name")
    return kits


def dump(path):
    kit = finish(parse(Path(path)))
    print(f"kit {kit['name']} tempo {kit['tempo']} swing {kit['swing']} accent {kit['accent']}")
    for k, v in zip(MASTER_KEYS, kit["master"]):
        print(f"master {k} {v}")
    for t, s in enumerate(kit["sounds"]):
        for k, v in zip(SOUND_KEYS, s["p"]):
            print(f"sound {t + 1} {s['name']}: {k} {v}")
        for i, m in enumerate(s["macro"]):
            for p, d in m:
                print(f"sound {t + 1} {s['name']}: macro{i + 1} {SOUND_KEYS[p]} {d:+d}")


def main(argv):
    try:
        if argv[:1] == ["--dump"]:
            return dump(argv[1])
        text = emit(load_all())
    except KitError as e:
        raise SystemExit(f"kits: {e}")
    if argv[:1] == ["--check"]:
        if not OUT.exists() or OUT.read_text() != text:
            raise SystemExit(f"kits: {OUT.relative_to(ROOT)} is not what kits/ gives: run make kits")
        print("kits: fzb_kits_data.h matches kits/")
        return
    if not OUT.exists() or OUT.read_text() != text:
        OUT.write_text(text)
    print(f"kits: {len(text)} bytes -> {OUT.relative_to(ROOT)}")


if __name__ == "__main__":
    main(sys.argv[1:])
