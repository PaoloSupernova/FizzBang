# The sound engine

Source: `app/engine/`. Pure C99, single-precision floats, fm1-base's `fastmath.h` as the only maths library, no allocation. The same files build for the FM-1, the host simulator, the browser emulator and the offline renderer (`host/fzb_render`).

## Signal flow

    per track (8):  FM voice (4 operators) + noise
                    -> filter (off, low-pass, high-pass, band-pass) with its own envelope
                    -> drive (soft clip, hard clip, wavefold, decimate)
                    -> level and pan -> dry bus
                                     -> post-fader sends -> delay bus (stereo), reverb bus (mono)

    master:         dry + delay return + reverb return
                    -> bitcrush -> compressor -> limiter (always on) -> MASTER (the app)

Work runs in chunks of at most 32 frames. Coefficients change at chunk edges; levels, pans and sends ramp across each chunk; pitch moves sample by sample between a chunk's two ends. A trigger splits the chunk, so each hit lands on its exact frame. The limiter adds 32 frames (0.7 ms) of latency.

## The voice

- Four sine operators on 32-bit phase accumulators, read from a 1,024-point table in RAM with linear interpolation.
- Phase modulation in turns: a modulator at full level moves its target by 2 turns.
- Feedback on operator 4, averaged over its last two outputs, up to 0.4 turns.
- Each operator: ratio (32-step table) or fixed frequency (20 Hz to 16 kHz), fine tune, level, attack, hold, decay, velocity sensitivity. Fixed-frequency operators ignore TUNE and the pitch envelope.
- Pitch envelope: up to 63 semitones either way, decaying to the base pitch.
- Noise: white noise through its own 2-pole filter (COLOUR), with its own attack and decay.
- The amp envelope shapes the FM part. The noise follows its own envelope, so a noise tail can outlast the body. AMP LVL and VEL SENS apply to both.
- Each hit resets the phases. The previous output fades with a 1 ms time constant, so a retrigger never clicks.
- A choke group (1 to 4) fades the other sounding tracks of its group to -60 dB in 4 ms.
- Envelopes decay exponentially (one multiply a frame) and end at -80 dB; a track stops costing CPU once its envelopes end and its filter has rung out.

### Algorithms

Operators 4 to 1 run in that order; a higher number only ever modulates a lower one.

| # | Label | Routing | Carriers |
| --- | --- | --- | --- |
| 0 | STACK | 4 > 3 > 2 > 1 | 1 |
| 1 | 2 PAIRS | 4 > 3, 2 > 1 | 3, 1 |
| 2 | 3 TO 1 | 4, 3 and 2 into 1 | 1 |
| 3 | BRANCH | 4 > 3 > 1, 2 > 1 | 1 |
| 4 | 1 TO 3 | 4 into 3, 2 and 1 | 3, 2, 1 |
| 5 | ADDITIVE | none | 4, 3, 2, 1 |
| 6 | STACK+1 | 4 > 3 > 2, 1 alone | 2, 1 |
| 7 | PAIR+2 | 4 > 3, 2 and 1 alone | 3, 2, 1 |

Carriers are summed at 1.0, 0.7, 0.55 or 0.5 each for one to four carriers, so switching algorithm keeps a similar loudness. `fzb_algo_mod` and `fzb_algo_car` give the routing to the screen's diagrams.

## Sound parameters (one byte each; lockable; macro targets)

Times use one curve: 1 ms x 2^(v/11), from 1 ms (0) to about 3 s (127). Attack and hold are off at 0; attack runs from 0.1 ms. Decay times are to -60 dB.

| Label | Range | Meaning |
| --- | --- | --- |
| ALGO | 0..7 | algorithm |
| FEEDBK | 0..127 | operator 4 feedback, square curve |
| TUNE | 0..127 | base pitch as a MIDI note (48 = C3) |
| FINE | 0..127 | 64 = 0, +-50 cents |
| PENV AMT | 0..127 | 64 = 0, +-63 semitones |
| PENV DEC | 0..127 | pitch envelope decay |
| ATTACK, HOLD, DECAY | 0..127 | amp envelope |
| AMP LVL | 0..127 | voice level, (v/100)^2: 100 = unity |
| VEL SENS | 0..127 | how far level follows velocity (squared) |
| NOISE | 0..127 | noise level, square curve |
| COLOUR | 0..127 | 0..63 low-pass 200 Hz..20 kHz; 64..127 high-pass 20 Hz..10 kHz |
| N ATTACK, N DECAY | 0..127 | noise envelope |
| OPn MODE | 0..1 | ratio or fixed frequency |
| OPn RAT | 0..31 | ratio: 0.25, 0.5, 0.71, 1, 1.41, 1.5, 1.73, 2, 2.5, 2.76, 3, 3.5, 4, 4.24, 5, 5.4, 6, 6.5, 7, 7.5, 8, 9 .. 16, 18, 24, 32 |
| OPn FREQ | 0..127 | fixed frequency, 20 Hz..16 kHz |
| OPn FINE | 0..127 | 64 = 0, +-1 semitone |
| OPn LVL | 0..127 | level, square curve |
| OPn ATK, HOLD, DEC | 0..127 | operator envelope |
| OPn VEL | 0..127 | velocity to level (brightness for a modulator) |
| FILTER | 0..3 | off, low-pass, high-pass, band-pass |
| CUTOFF | 0..127 | 20 Hz..20 kHz, exponential |
| RESO | 0..127 | damping 2 (flat) to 0.05 |
| FENV AMT | 0..127 | 64 = 0, +-8 octaves on the cutoff |
| FENV DEC | 0..127 | filter envelope decay |
| DRV TYPE | 0..3 | soft clip, hard clip, wavefold, decimate |
| DRIVE | 0..127 | 0 = bypass; gain 0..30 dB; decimate holds 1..32 frames |
| PAN | 0..127 | equal power, 64 = centre |
| LEVEL | 0..127 | track level, (v/100)^2, with 6 dB of headroom built in |
| DELAY, REVERB | 0..127 | post-fader sends, square curve |
| CHOKE | 0..4 | 0 = none |
| MACRO 1..4 | 0..127 | 64 = no offset |

Each macro drives up to four target parameters (`fzb_sound_t.macro`), each with a depth of -64..+63. The target's value moves by (macro - 64) x depth / 64, clamped to its range. Macros apply after step locks, so a locked macro value works too.

A hit carries up to 16 step locks (`FZB_STEP_LOCKS`); a pattern holds up to 256 (`FZB_PATTERN_LOCKS`, `docs/FORMAT.md`). The sequencer that triggers the engine is in `docs/SEQUENCER.md`.

## Master parameters (not lockable)

| Label | Range | Meaning |
| --- | --- | --- |
| SYNC | 0..1 | delay time from DIV (1) or TIME (0) |
| DIV | 0..15 | 1/32, 1/16T, 1/32D, 1/16, 1/8T, 1/16D, 1/8, 1/4T, 1/8D, 1/4, 1/2T, 1/4D, 1/2, 1/1T, 1/2D, 1/1 |
| TIME | 0..127 | 10 ms..1 s |
| FEEDBK | 0..127 | 0..0.97 |
| TONE | 0..127 | in the feedback path: below 64 low-pass 1..20 kHz, above high-pass 20 Hz..2 kHz |
| PINGPONG | 0..1 | the send enters left; the repeats cross sides |
| DLY LVL | 0..127 | return, 100 = unity |
| SIZE | 0..127 | reverb decay, 0.2 s..8 s |
| DAMPING | 0..127 | 20 kHz..1 kHz in each line |
| PREDELAY | 0..127 | 0..100 ms |
| REV LVL | 0..127 | return |
| AMOUNT | 0..127 | compressor: 0 = off; threshold 0..-30 dB with ratio 1:1..6:1 |
| ATTACK | 0..127 | 0.1..30 ms |
| RELEASE | 0..127 | 20 ms..1 s |
| MAKEUP | 0..127 | 0..18 dB |
| RATE | 0..127 | bitcrush sample hold, 1..64 frames |
| BITS | 0..127 | 16 bits..2 bits |
| MIX | 0..127 | bitcrush dry to wet |

Delay and reverb lines are int16 with 6 dB of headroom. A delay longer than the lines (1 s) stops at 1 s. The reverb is a pre-delay, two allpass diffusers and an eight-line feedback delay network (Hadamard mix, a damping low-pass in each line); SIZE changes the decay, never the line lengths, so it moves without glitches. The compressor's deepest gain reduction in each render is `fzb_comp_gr_db`, for the meter. The limiter, never on a page, holds the output under -0.5 dBFS.

## Memory

| What | Where | Bytes |
| --- | --- | --- |
| `fzb_engine_t` (voices, effects' state, the queue) | `.bss` | 11,512 |
| Sine table | `.bss` | 4,100 |
| Delay and reverb lines at 44,117.6 Hz | pool, lent by the app | 216,582 |

## API in brief

    fzb_engine_init(e, fs, mem, bytes)   fzb_engine_mem_bytes(fs) says how much
    e->sound[t], e->master               the live kit; after an edit: fzb_sound_changed(e, t), fzb_master_changed(e)
    fzb_trigger(e, t, vel, locks, n, offset)   offset: frames into the next render; later renders keep it queued
    fzb_render(e, lr, frames)            stereo float, +-1 full scale
    fzb_set_tempo(e, bpm)                fzb_engine_seed(e, seed)
    fzb_track_active(e, t)               fzb_comp_gr_db(e)

An offline render (`app/engine/offline.c`, `fzb_offline.h`) plays a project's pattern a number of times, or its song, then two seconds of tail, on an engine and a sequencer of its own: the emulator's WAV export uses it at 44,100 Hz, and `tests/fzb_tool.c` renders the same for the emulator's test. `fzb_seq_render` now takes the project read-only (it never wrote to it), so an offline render shares the open project with the live sequencer.

`fzb_trigger` and `fzb_render` share a queue: an app that triggers from its main loop while the render runs in the audio interrupt locks around the trigger (`plat_lock`), as `app/app.c` does.
