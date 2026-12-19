# The factory kits

Each `.kit` file here is one kit: its eight sounds, its master effects and, for the factory kits, a demo of up to
16 patterns and a song. `order.txt` gives the order they load in; the Init kit comes first. `tools/gen_kits.py`
turns them into `app/engine/fzb_kits_data.h`, which the firmware, the browser emulator and the tests all compile:

    make kits          after a change here; make test fails while the two differ
    make kit-audit     each sound measured (level, decay, brightness, pitch), each demo's loudness
    make kit-wavs      each demo song as a WAV in build/kits

`docs/KITS.md` describes the kits themselves. Everything in them is original: no sound, kit, pattern or demo copies
another product's, and no name refers to one (brief section 2.1; the generator refuses three digits in a row).

## The shared layout

Each kit puts the same kind of sound on each track, so a pattern keeps working under another kit (LOAD KIT keeps
the patterns), and the default MIDI notes (36, 38, 39, 42, 46, 45, 50, 37) fit each kit.

| Track | Sound | Note |
| --- | --- | --- |
| 1 | kick | 36 |
| 2 | snare | 38 |
| 3 | clap, snap or a second snare | 39 |
| 4 | closed hat, choke group 1 | 42 |
| 5 | open hat (choke group 1) or a ride | 46 |
| 6 | low: a tom, a conga, a rumble or a tuned bass | 45 |
| 7 | high: a tom, a conga, a bell or a percussion | 50 |
| 8 | a rim, a percussion, a stab or an effect | 37 |

Each sound's four macros follow one plan: 1 pitch, 2 decay, 3 tone, 4 character (drive, noise, click or a send).

## The format

A line holds a heading, or, indented, the heading's settings as `key value` pairs. `#` starts a comment, except
inside a word: `D#3` is a note.

    kit NAME              1 to 15 of A-Z, 0-9, space and -
    style electro         a word or two, for the docs
    tempo 127             30 to 300 BPM; decimals allowed
    swing 52              50 to 75 %
    accent 22             what an accent adds to the velocity
    seed 4101             the seed of the chance's random numbers
    mutes 4 6             tracks muted when the demo opens (optional)

    master                the master effects: delay_sync on|off, delay_div 1/8D (1/32 to 1/1, T and D),
      ...                 delay_time 250ms, delay_feedback, delay_tone (+n or -n from flat), pingpong on|off,
                          delay_level, reverb_size, reverb_damping, predelay 12ms, reverb_level, comp,
                          comp_attack, comp_release, makeup, crush_rate, crush_bits, crush_mix

    sound 1 NAME          track 1 to 8; 1 to 11 characters; starts from the plain INIT sound
      algo STACK          the algorithm by name (STACK, 2_PAIRS, 3_TO_1, BRANCH, 1_TO_3, ADDITIVE, STACK+1,
                          PAIR+2) or 0 to 7
      tune G1             a note (C3 = 48) or 0 to 127
      op2 ratio 2.76  level 46  decay 40ms  vel 30
      op3 fixed 3200Hz  level 80
      ...
      macro1 tune 20  pitch_amount 10       up to four parameters and a depth each, -64 to 63

The sound's keys: `algo feedback tune fine pitch_amount pitch_decay attack hold decay amp_level vel_sens noise colour
noise_attack noise_decay filter cutoff reso filter_env filter_decay drive_type drive pan level delay reverb choke
macro1 macro2 macro3 macro4`, and on an `opN` line: `ratio fixed fine level attack hold decay vel`. `docs/ENGINE.md`
says what each does. A plain number is the parameter's own value, 0 to 127 or its range. Where 64 means none (`fine`,
`pitch_amount`, `filter_env`, `pan`, the macros), `+n` and `-n` count from 64. Times take `ms` or `s`, frequencies
`Hz` or `kHz`, `colour` takes `lp:9kHz` or `hp:1500Hz`, `filter` takes `off lp hp bp`, `drive_type` takes `soft hard
fold decimate`, and `ratio` takes a value from the engine's table (0.25 to 32).

    pattern 1 [length 16]
      1 x...x...x...x...  a track's steps: . off, x on, X accent, o softer (72), - a ghost (44), ? on at 50 %
      track 7 len 12 swing 66               its own length (1 to 64) and swing (50 to 75)
      step 2 16 ratchet 4 1/4 vel 90 prob 50 micro +3 cond 1:2 accent
      lock 6 4 tune C3 decay 300ms          step locks: a track, a step, and sound parameters with values

A step line can also turn a step on, and `step T S off` turns one off. Conditions: `NONE FILL NOT_FILL 1ST NOT_1ST`
and `A:B` (B from 2 to 8).

    song [loop on|off]
      1x3 3 2x3 3         rows: a pattern, and `xN` for N repeats (1 to 16)
