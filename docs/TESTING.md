# Testing

## On the host (any Linux, WSL2 included)

    make test        the unit tests, the loader fuzzer (20,000 inputs), then the golden hashes
    make sanitize    the same under AddressSanitizer and UndefinedBehaviorSanitizer
    make sim         the app in fm1-base's host simulator: its test scripts, then 4,000 random actions
    make sim-sanitize the same under AddressSanitizer and UndefinedBehaviorSanitizer
    make libfuzz     the loaders under libFuzzer for FUZZ_SECS seconds (default 300; clang and its runtimes)
    make wav         each test scene as a 24-bit WAV in build/wav
    make golden      rewrite tests/golden/engine.txt, only after a deliberate change to the sound
    make companion-test  the projects as files through fm1-base's companion services, as a computer sends them
    make wasm-golden the golden hashes from the engine compiled to WebAssembly (Emscripten), run by Node
    make emu-test    the browser emulator in headless Chrome (Emscripten, Node, Playwright for Python)
    make kits        the factory kits from kits/ into app/engine/fzb_kits_data.h (make test checks the two agree)
    make kit-audit   each factory sound measured, and each demo's loudness (tools/kit_audit.py, numpy)
    make kit-wavs    each demo song as a WAV in build/kits
    make shots       the manual's pictures of the screen, its diagrams, and docs/img/screen.png
    make site        a preview of the site in build/site (tests/site_test.py checks it in headless Chrome)

| Test | What it checks |
| --- | --- |
| `tests/engine_test.c` | the engine: memory, silence, repeatable renders, pitch at three rates, timing, envelopes, chokes, retriggers, idle operators, locks and macros, delay time, the compressor's meter, random settings, the tables, the hit queue |
| `tests/seq_test.c` | the sequencer (`docs/SEQUENCER.md`): timing, swing, micro-timing, ratchets, probability, conditions, polymeters, chains, the song, mutes, locks, clock out and in, recording |
| `tests/format_test.c` | the format (`docs/FORMAT.md`): .fzb and store object round trips of random projects, save stamps, sizes, streaming, the version 1 reference file, damaged and truncated files, a later version's extra fields and sections |
| `tests/fuzz_format.c` | the loaders against mutated files and objects (bits, bytes, insertions, deletions, cuts, copied chunks, length fields), half with their CRC made right so the section parser sees them: none may crash or read out of bounds, and each must leave a valid project |
| `tests/scratch_test.c` | the autosave scratch on a model NOR flash that loses power at each erase and program |
| `tests/kits_test.c` | the factory kits (`docs/KITS.md`): nine kits, the Init kit first; each kit already in range, named in A-Z, 0-9, space and - with no three digits in a row, round-tripping through a .fzb and fitting the autosave scratch; each sound with four macros that move sound parameters; the hats choking each other; each demo pattern and song row with steps; LOAD KIT changing the sounds and keeping the patterns; no two kits sharing a sound |
| `tests/store_test.c` | FizzBang's store layout (`app/app.h`) on fm1-base's own store code, on the same model flash: every write inside the store's places, the largest objects fit, 200 slot saves each with room to keep the previous copies, power cuts at each step |
| `app/tests/smoke.txt` | in the simulator: track keys, KEYS, MIDI in, sound, the screen reader |

A slot never saved opens a demo (Phase 5), so `ui.txt` opens with `fzb_new`, a NEW counted as saved, and tests the panel from the Init kit and empty patterns; `data.txt` and `kits.txt` check the demos.
| `app/tests/data.txt` | in the simulator: the sequencer playing, an autosave and its return after a restart, SAVE, a save cut short by a power cut and finished at the next start, the slots |
| `app/tests/ui.txt` | in the simulator (`docs/UI.md`): every page button and cycle, sections, track and step keys, accents, step locks by hold and turn and their clearing, encoder edits, tempo steps, step pages, patterns by SEQ, mute, solo, fill, KEYS, PLAY and its lights, MIDI notes and clock out, live recording, settings kept across a restart, USB audio level, copy and paste, the name, SAVE AS, LOAD, NEW, REVERT, an external clock |
| `app/tests/files.txt` | in the simulator (`docs/FORMAT.md`, Projects as files): a first SAVE's file reads as `fzb_save_fzb` writes it; files sent to the open slot and to another read back byte for byte; refusals (unsaved changes, a wrong CRC-32, an unknown section, nothing changed after them); unsaved work kept and autosaved again after a file takes the scratch; a restart; a power cut after the fourth pattern of an import, finished at the next start |
| `app/tests/kits.txt` | in the simulator: the first slot opens its demo and plays; LOAD DEMO and LOAD KIT with their second SAVE and what they say; PRESET through the library from the sound loaded last; NEW with the Init kit |
| `app/tests/backup.txt` | in the simulator: a backup of three slots, other projects after it, a restore refused while playing and from a damaged file, then a restore that brings each file back, and a restart after it |
| `tests/companion_test.py` | through fm1-base's companion protocol (`base/tools/fm1_companion.py` and the simulator's serve mode): three files, empty at first; files to another slot and to the open slot read back the same; a file too big and one with a wrong CRC-32 refused; busy while the sequencer plays, taken once it stops |
| `tests/emu_test.py` | the browser emulator in headless Chrome: a .fzb opened and saved again comes back byte for byte; a WAV export of one pass equals, byte for byte, the C engine's render of the same project on the host (`fzb_tool render`), is 24-bit stereo at 44,100 Hz and has the length the tempo gives; a damaged file refused; through a stand-in Web MIDI port, Start, clock at 48 a second at 120 BPM, the notes on channel 10 and Stop; with CLOCK IN on USB, the clock coming in plays the pattern, no clock goes out, and the steps stop when the clock does |
| `tests/site_test.py` | the site in headless Chrome: the front page's links, the manual's pictures, the install checklist (lines not ticked, an unknown chip, and 856014), and the Projects page finding the emulator in another tab, reading the project saved on its panel byte for byte and replacing another slot's file |
| `tests/fzb_tool.c` | .fzb files for those tests: random projects, a plain beat, a render as the emulator's WAV export makes it, a comparison |
| `tests/monkey.py` | random presses, keys, turns, MIDI and restarts (4,000 actions, a fixed seed; any seed and length on its command line): nothing may crash or read out of bounds, and no save may fail |

`host/fzb_render` plays the test scenes (`host/scenes.c`) in 256-frame blocks at the FM-1's rate, 44,117.647 Hz, and hashes each render (FNV-1a 64 over the Q23 output). `--list`, `--scene NAME`, `--wav DIR`, `--rate HZ` and `--time` do what they say. The scenes named `seq_*` play a project through the sequencer and the engine together.

`tests/golden/reference_v1.fzb` is a version 1 .fzb file (`format_test --write-reference` wrote it once). Never rewrite it: each later format version must load it into the same project.

## The golden rule

A change that alters any hash changes the sound. If the change was meant to do that, `make golden` records the new hashes in the same commit, and the commit message says why. If it was not, the change is wrong. A refactor leaves each hash as it was.

The hashes hold across compilers and optimisation levels: gcc at -O0, -O2, -Os and -O3, and clang at -O0 and -O2, give the same hashes (checked in Phase 1 for the engine's 38 scenes and in Phase 2 for the four sequencer scenes at gcc -O0 and -O3 and clang -O2). That rests on the engine's rules: single-precision floats only, fm1-base's `fastmath.h` as the only maths, `-ffp-contract=off` so no compiler fuses a multiply and an add, and the sequencer's integer timing.

Phase 4 checked the WebAssembly build: `make wasm-golden` compiles the renderer and engine with Emscripten (`-O2 -ffp-contract=off`) and gives the same hashes (59 since Phase 5 added a scene for each kit, its eight sounds once, and one for each demo song), and `tests/emu_test.py` finds the emulator's WAV export identical, byte for byte, to the C engine's render on the host. Still to check: the FM-1 itself, by recording its USB audio (brief sections 14.1 and 20).

## Through fm1-base

    ./build.sh --host                                         the host simulator with the app
    app/build/host/fizzbang_host app/tests/data.txt /tmp/fzb   a test script (make sim runs both)
    ./build.sh                                                the device package (JieLi toolchain)
    ./build.sh --web                                          the browser emulator (Emscripten)

The simulator's `reboot` keeps its flash and runs the start again, so a script can save, restart and check what came back. `app/app.c` adds three commands for the scripts: `fzb_groove N` (a test pattern, as an edit), `fzb_open S` (open slot S) and `fzb_cut N` (the power fails after the next save's Nth store object), and checks for `expect`: the page (`is_pattern`, `is_fm`, ...), `track`, `section`, `spage`, `focus`, `tempo`, `pattern`, `mutes`, `solos`, `fill`, `keys_mode`, `rec`, `locks`, `clip`, `paramN` (the selected track's sound parameter N), `mparamN` (the master's), the lights (`lit_steps`, `lit_tracks`, `lit_PLAY`, ...), the settings (`set_channel`, `set_clock`, `set_dirty`) and the data (`dirty`, `stamp`, `saves`, `autosaves`, `restored`, `finished`, `steps_on`, `step_bits`, `lock_tune`, `name0`, `slot`). Phase 4 adds `fzb_put S FILE` (FILE sent to slot S through the file hooks in 512-byte pieces), `fzb_same S FILE` (slot S's file read back and compared), `fzb_export FILE` (the open project as `fzb_save_fzb` writes it) and the checks `file_put`, `file_ok`, `received` and `importing`; fm1-base's own `backup out:FILE`, `restore out:FILE` and `backup_damage` drive the backups.

Node's own WASI (`node:wasi`) crashed Node itself at times in this workspace (about one run in three), so `tests/wasi_run.mjs` gives the WebAssembly renderer the eight WASI calls it makes instead, with no file access: the renderer prints its hashes and `make wasm-golden` compares them.

Random input found one fault in Phase 3: the sequencer read past the song's rows when the song was emptied while it played. `seq.c` now ends the song there, and `seq_test` checks it.

## Sanitisers and fm1-base

The sanitiser build leaves out one check, `shift-base`: fm1-base's `fastmath.h` (`fm_exp2_nf`) shifts a negative int to the left. C99 leaves that undefined; each compiler FizzBang uses produces the intended result. The file belongs to fm1-base, which FizzBang does not edit, so the fix goes upstream (shift the unsigned view of the float instead).

`tests/store_test.c` builds fm1-base's `device/storage.c` as it is, with its warnings off: they are fm1-base's, not FizzBang's.
