# Testing

## On the host (any Linux, WSL2 included)

    make test        unit tests (tests/engine_test.c), followed by the golden hashes
    make sanitize    the same under AddressSanitizer and UndefinedBehaviorSanitizer
    make wav         each test scene as a 24-bit WAV in build/wav
    make golden      rewrite tests/golden/engine.txt, only after a deliberate change to the sound

`host/fzb_render` plays the test scenes (`host/scenes.c`) in 256-frame blocks at the FM-1's rate, 44,117.647 Hz, and hashes each render (FNV-1a 64 over the Q23 output). `--list`, `--scene NAME`, `--wav DIR`, `--rate HZ` and `--time` do what they say.

## The golden rule

A change that alters any hash changes the sound. If the change was meant to do that, `make golden` records the new hashes in the same commit, and the commit message says why. If it was not, the change is wrong. A refactor leaves each hash as it was.

The hashes hold across compilers and optimisation levels: gcc at -O0, -O2, -Os and -O3, and clang at -O0 and -O2, all give the same 38 hashes (checked in Phase 1). That rests on the engine's rules: single-precision floats only, fm1-base's `fastmath.h` as the only maths, and `-ffp-contract=off` so no compiler fuses a multiply and an add.

Still to check: the WebAssembly build (Emscripten) against the same file, and the FM-1 itself by recording its USB audio (brief sections 14.1 and 20).

## Through fm1-base

    ./build.sh --host                                         the host simulator with the app
    app/build/host/fizzbang_host app/tests/smoke.txt /tmp/fzb  keys, MIDI, sound and the screen reader
    ./build.sh                                                the device package (JieLi toolchain)
    ./build.sh --web                                          the browser emulator (Emscripten)

## Sanitisers and fm1-base

The sanitiser build leaves out one check, `shift-base`: fm1-base's `fastmath.h` (`fm_exp2_nf`) shifts a negative int to the left. C99 leaves that undefined; each compiler FizzBang uses produces the intended result. The file belongs to fm1-base, which FizzBang does not edit, so the fix goes upstream (shift the unsigned view of the float instead).
