# Phase 1 report: the sound engine

Date: 18 December 2026. Branch: `phase-1` (on top of `phase-0`). Status: waiting for Paul's approval before Phase 2.

## What Phase 1 built

- `app/engine/`: the engine, as brief section 6 and 7 describe it, in pure C99. Voice (`voice_fm4.c`), track filter (`fx_filter.c`) and drive (`fx_drive.c`), master delay, reverb, compressor, bitcrush and limiter (`fx_*.c`), the mixer and trigger queue (`engine.c`), the parameter tables (`fzb_params.c`). Reference: `docs/ENGINE.md`.
- `host/fzb_render`: the offline renderer. It plays 38 test scenes in 256-frame blocks at the FM-1's rate, writes 24-bit WAV files and hashes each render.
- `tests/engine_test.c` (138 checks) and `tests/golden/engine.txt` (38 hashes), run by `make test`; `make sanitize` runs both under AddressSanitizer and UndefinedBehaviorSanitizer. `docs/TESTING.md` explains them.
- `app/`: a thin shell on fm1-base so the engine builds and runs inside the platform: the track keys and MIDI channel 10 play the eight tracks, MASTER sets the volume, the screen shows each track's activity and the audio load. Phases 2 and 3 replace it. `./build.sh` builds it through fm1-base.

## Results

| Check | Result |
| --- | --- |
| Unit tests: memory, silence, repeatability, pitch at two rates, frame-exact timing, envelope end, choke, retrigger, muted-operator phase, locks and macros, delay timing, compressor meter, four sample rates, queue limits, 200 random settings | 138 checks, all pass |
| Golden hashes, gcc -O2 | 38 scenes, all match |
| The same hashes from gcc -O0, -Os, -O3 and clang -O0, -O2 | identical |
| AddressSanitizer and UndefinedBehaviorSanitizer | clean, apart from one check in fm1-base's own file (below) |
| No `double` anywhere in `app/`; strict warnings (`-Wdouble-promotion -Wconversion -Werror`) on the engine | clean |
| fm1-base's register-access check over `app/` | 0 findings |
| fm1-base host simulator with the shell, `app/tests/smoke.txt` | keys, MIDI, sound and screen reader pass |
| Random settings: 200 runs of all eight tracks and the master at random values, with random hits and locks | no NaN, nothing past full scale, no denormal left in the state |

Spectrograms of the renders show what the scenes intend: pitch sweeps on the kick and tom, an open hat cut cleanly by its choke group, ping-pong repeats at 0.25 s intervals fading through the tone filter, and a reverb tail falling smoothly over about 1.8 s.

## CPU

Host timings say little about the FM-1 (brief section 14.2), so Phase 1 also modelled the inner loops with llvm-mca on a Cortex-M7 model, an in-order core with a single-precision FPU standing in for the pi32v2. The first version computed all four operators frame by frame: each frame's operators fed one another in a chain, and the model put the loop at about 784 cycles a frame. Phase 1 restructured it to run one operator across the whole chunk at a time. The output is identical (the golden hashes did not move), and the model now puts a whole voice with noise at about 375 cycles a frame: roughly 270 us a block at 360 MHz, or about 37 % of a block for eight voices before the effects. That keeps gap G5 open but improves the odds. The real figure comes from the FM-1 in Phase 6, and the first levers there are the hot path in RAM (`PLAT_RAM_CODE`) and control-rate envelopes.

## Memory

The engine's state is 11,512 B of `.bss`, the sine table 4,100 B, and the delay and reverb lines 216,582 B of pool at the FM-1's rate: inside the Phase 0 plan (`docs/RAM_FLASH_BUDGET.md`).

## Design choices within the brief

None of these needs a decision unless Paul wants it otherwise.

1. The amp envelope shapes the FM part; the noise follows its own envelope, so a snare's noise can outlast its body. AMP LVL and VEL SENS apply to both.
2. The filter has an OFF setting besides low-pass, high-pass and band-pass. It saves CPU on sounds that need no filter.
3. Each track carries 6 dB of headroom, so eight loud hits at once leave the limiter little to do.
4. A hit carries up to 16 step locks. The pattern-wide cap comes with the format in Phase 2.
5. Fixed-frequency operators ignore TUNE and the pitch envelope, so metallic partials stay put while the body sweeps.
6. Each hit resets the operators' phases, for a consistent attack; the old sound fades over about a millisecond.
7. A delay division longer than 1 s at a slow tempo stops at 1 s, the length of the lines.
8. The engine sits in `app/engine/`, not `engine/` at the root: fm1-base compiles only units inside the app directory. `docs/PLATFORM.md` has the settled layout.

## Gaps

- **WebAssembly hashes.** Brief section 14.1 asks for identical hashes from the host and WebAssembly. This workspace cannot install Emscripten, so that check waits for Paul's WSL2 build or for CI in Phase 7. The cross-compiler results above make a match likely; they do not prove it.
- **Device build.** Still gap G1. `./build.sh` now builds FizzBang itself, so one WSL2 run gives FizzBang's own flash and RAM figures, not only the template's.
- **fm1-base's `fastmath.h`.** `fm_exp2_nf` shifts a negative int to the left, which C99 leaves undefined; each compiler FizzBang uses gives the intended result. FizzBang does not edit fm1-base, so the sanitiser build leaves that one check out, and the fix (shift the unsigned view of the float) belongs upstream. Raising it is Paul's call, as the repository owner's contact with fm1-base.
- **Words file.** fm1-base's build writes `app/web/words/*.json`, which includes the common list flagged in Phase 0 (D11). Git ignores it until Phase 4 adds the filter, ahead of the site.

## Listening

`groove.wav` (sent with this report) plays two bars of all eight tracks through the full master chain. Its sounds are test fixtures for the engine, not FizzBang's factory kits, which come in Phase 5.

## Next

Phase 2: the sequencer (96 PPQN, swing, micro-timing, ratchets, probability, step conditions, step locks, chaining, song mode), the project model, the `.fzb` format with CRC and migration, and a fuzzer for the loader.
