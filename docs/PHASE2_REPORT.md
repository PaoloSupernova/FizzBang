# Phase 2 report: the sequencer and the data

Date: 18 December 2026. Branch: `phase-2` (on top of `phase-1`). Status: waiting for Paul's approval before Phase 3.

## What Phase 2 built

- **The sequencer** (`app/engine/seq.c`, reference `docs/SEQUENCER.md`). 96 PPQN in integer ticks, swing, micro-timing of up to 11 ticks either way, ratchets of 1 to 4 hits at five rates, probability, step conditions (FILL, NOT FILL, FIRST, NOT FIRST and A:B), step locks on each hit, per-track lengths (polymeters), chains, the song, mutes and solos, live recording, MIDI clock out and an external MIDI clock in. It runs inside the render, so every hit lands on its own frame.
- **The project model** (`app/engine/project.c`): 16 patterns of up to 64 steps, 256 step locks a pattern, a 64-row song, the kit and the master. Every load goes through one function that forces each field into its range.
- **The `.fzb` format** (`app/engine/format.c`, reference `docs/FORMAT.md`): a versioned file with a magic, a version and a CRC-32, made of sections that a later version can add to without a migration. The same code writes the FM-1's store objects and the autosave scratch, so device, emulator and web tools share one encoding. Migration has its hook and its rule; version 1 has nothing to migrate yet.
- **Loader fuzzing**: a mutation fuzzer that runs with the normal tests, and a libFuzzer target (`make libfuzz`).
- **The autosave scratch** (`app/engine/scratch.c`): two copies in flash, the head written last, checked by reading back, safe against a power cut at any point, and keeping clear of the bytes fm1-base's update loader reads.
- **The data on the FM-1** (`app/data.c`, `app/app.h`): three project slots of 16 patterns in fm1-base's store pool, as approved (P1), the settings object, SAVE, and autosave as approved (P7).
- **The shell** (`app/app.c`): the sequencer now plays the open project. PLAY starts and stops it, SAVE saves, the SAVE light marks unsaved changes, and the screen shows the project, UNSAVED, the playhead and each track. The pages and the full control map come in Phase 3.

## Results

| Check | Result |
| --- | --- |
| Sequencer tests (`seq_test`) | 96 checks, all pass |
| Format tests (`format_test`): round trips, stamps, sizes, streaming, the reference file, damage, later versions | 29 checks, all pass |
| Scratch tests (`scratch_test`): a power cut at each of a save's 126 flash operations | 16 checks, all pass: the old copy or the new, never neither |
| Store layout on fm1-base's own store code (`store_test`) | 12 checks, all pass (below) |
| Engine tests (`engine_test`) | 138 checks, all pass |
| Mutation fuzzer, in `make test` | 20,000 inputs, no failure |
| Mutation fuzzer under AddressSanitizer and UndefinedBehaviorSanitizer | 200,000 inputs, no failure |
| libFuzzer with AddressSanitizer and UndefinedBehaviorSanitizer | 375,850 runs in 4 minutes, no crash |
| Golden hashes | 42 scenes match: the 38 from Phase 1 unchanged, plus 4 sequencer scenes |
| The sequencer scenes' hashes from gcc -O0, gcc -O3 and clang -O2 | identical |
| `make sanitize` (every test above under both sanitisers) | clean, with Phase 1's one fm1-base exception |
| Strict warnings on the engine, sequencer and format (`-Werror -Wconversion -Wdouble-promotion`) | clean |
| fm1-base's register-access rules over `app/` | 0 findings |
| fm1-base's store layout check (`store_errors`) on `app/app.h`, run on the host | no errors |
| Host simulator, `app/tests/smoke.txt` | pass |
| Host simulator, `app/tests/data.txt`: play, autosave, restart, SAVE, a save cut by a power cut, the slots | pass |

The worst-case scene through the sequencer (`seq_stress`: eight tracks of 4-hit ratchets on each step, 256 locks, every master effect on) costs the same on the host as the same load without it (88 us a block): the sequencer's own cost is small beside the voices. Host timings still say little about the FM-1; Phase 6 measures there.

## How saving works

`docs/FORMAT.md` has the details. In short:

- **SAVE** writes the whole project to the scratch first, then each pattern object that changed, then the project object, which carries the slot's save stamp. A power cut part way leaves the scratch holding the new save while the slot still has the old stamp; the next start finishes the save from the scratch and says SAVE FINISHED. The simulator test cuts a save after its first object and checks exactly that.
- **Autosave** writes to the scratch only, with unsaved changes, the sequencer stopped and 5 seconds without an edit. At the next start, the unsaved work comes back, marked UNSAVED; the slot still holds the last save.
- Each step of a save runs in its own frame of the main loop, so the screen and keys never wait for a whole save.

## Storage measured

| Item | Size |
| --- | --- |
| The open project in RAM (`fzb_project_t`, in the pool) | 50,536 B |
| The largest pattern object (64 steps on 8 tracks, 256 locks) | 3,107 B of 3,840 |
| The project object, with its stamp | 1,134 B at most |
| Three full slots in the 69-sector pool | 18 sectors left; 200 whole-slot saves in a row each found room to keep every previous copy |
| An empty project's `.fzb` | 1,506 B |
| 16 patterns of 16 steps, 20 locks each | about 10 KB |
| The largest possible `.fzb` | 50,786 B |
| An autosave scratch copy | 44,936 B: about 14 full patterns |

`docs/RAM_FLASH_BUDGET.md` carries these figures. The pool plan now totals 296,430 B of the 336 KB.

## Design choices within the brief

None of these needs a decision unless Paul wants it otherwise.

1. SAVE writes the scratch first and uses a save stamp, so a power cut during a save never leaves a slot half old and half new for long: the next start finishes the save.
2. The scratch keeps one slot's unsaved work until the next autosave or save. Opening that slot again brings it back, marked unsaved, as a restart does. Phase 3 can add a choice to drop it.
3. SAVE with nothing changed writes nothing and says SAVED.
4. Flash erases run in slices of about 1 ms with the sound running between them (fm1-base's `FM1B_ERASE_SLICED`), so SAVE while playing keeps time. Without it, each erase silences the sound for 8 to 17 ms.
5. A project too big for the scratch (more than about 14 full patterns) pauses autosave until the next SAVE, which then writes the slot without the scratch copy first. The screen says AUTOSAVE PAUSED.
6. A slot never saved starts with Phase 1's eight test voices, so the shell makes sound. The Init kit replaces them in Phase 5.
7. MIDI out goes to USB: the sequencer's hits as notes on channel 10, clock and transport. The external clock follows only once a setting chooses it. Both settings, and clock out timed to the tick (fm1-base's `plat_midi_rt`), come with the settings page in Phase 3; for now clock out leaves at the block's start, up to 5.8 ms early.
8. The format stores each track's steps only up to its last non-default step, and only the locks in use, so a typical project takes about a fifth of the worst case.
9. A save stamp lives in its own section at the end of the project object. Loaders skip it, so `.fzb` files and objects share one reader.

## Gaps

- **WebAssembly hashes.** As in Phase 1: Emscripten cannot be installed in this workspace, so the browser build and its hash check wait for Paul's WSL2 build or for CI in Phase 7.
- **Device build.** Still gap G1. One WSL2 run of `./build.sh` gives FizzBang's own flash and RAM figures, now including the sequencer and the data layer.
- **Main loop time during a save, on the FM-1.** With sliced erases, fm1-base notes that an erase holds the main loop for 40 to 90 ms while the sound plays. A full save can take up to 28 erases (11 for the scratch, 17 for objects), one a frame, so the screen updates slowly for about 1 to 3 seconds. Phase 6 measures it. If it proves too slow, the scratch could keep only what changed.
- **Edits during a save.** The data stays consistent, and a change made while saving stays marked unsaved. Phase 3 shows SAVING and can hold edits for that second or two.
- **The emulator and the scratch.** The browser emulator keeps store objects in the page's local storage. Whether it keeps fm1-base's data windows (the scratch) across a reload is for Phase 4 to check.
- **fm1-base's simulator flash image.** `flash_dump` and `flash_load` place each store object at its `APP_STORE_MAP` offset, which pooled objects do not have. FizzBang's tests do not use them; worth a note to fm1-base with the `fastmath.h` one, if Paul raises it.

## Listening

`seq_features.wav` (sent with this report) is the `seq_features` golden scene: 12 seconds of one 16-step pattern through the sequencer, with micro-timing, ratchets, probability, step conditions (the fill held in the fourth bar), a 5-step polymeter, step locks on tuning and cutoff, and a track with its own swing. The sounds are the engine's test fixtures, not factory kits.

## Next

Phase 3: the app. Pages, the full button, key and encoder map (P2, P3), LEDs, screen reader labels for each page, settings (MIDI, clock source and clock out), project slot management, and the whole app running in the host simulator and the browser emulator.
