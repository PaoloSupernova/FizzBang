# Phase 3 report: the app

Date: 19 December 2026. Branch: `phase-3` (on top of `phase-2`). Status: waiting for Paul's approval before Phase 4.

## What Phase 3 built

The whole app on fm1-base, as approved in Phase 0 (P2 buttons, P3 shortcut keys, P4 pages, P7 autosave, P8 MIDI, P10 USB audio). `docs/UI.md` is the reference.

- **Twelve pages**: PATTERN, STEP, SOUND, FM, MACROS, ENVELOPES, TRACK FX, MIX, MASTER FX, SONG, PROJECT and SETTINGS. Each gives the seven encoders a parameter each; pages with sections use SELECT to choose one (an operator, an envelope, an effect, a settings group).
- **Input**: every button, the 16 step keys, the 8 track keys and the three shortcut keys (MUTE, FILL, KEYS) as approved. Step locks by holding a step key and turning an encoder, cleared with SEL. Accents with SEL. Patterns and chains with SEQ. Live recording with REC and KEYS, quantised or not. Encoders speed up on fast turns.
- **Lights**: the page's button, PLAY green while playing, REC, SAVE as the unsaved-changes marker, OCT- and OCT+ when there is a page that way; step keys show the selected track's steps and the playhead, or the patterns while SEQ is held; track keys show the selected track and mutes.
- **The screen**: a header, the page's main area and the encoder cells, each drawn again only when its contents change. The PATTERN and STEP pages show the pattern's lock count against its 256 cap, as the brief asks.
- **The screen reader**: page names, each turn's parameter and value once it settles, every message, and the whole screen on request. `app/words.tsv` covers the screen's short forms.
- **PROJECT**: SAVE, SAVE AS, LOAD, NEW, REVERT, copy and paste of a pattern, a track or a sound, clearing a pattern or a track, and the project's name. SAVE runs the chosen action; actions that drop or replace work ask for a second press.
- **SETTINGS**: MIDI channel, clock in (internal, USB or the TRS jack), clock out, notes out, key velocity, quantise, each track's MIDI note, screen brightness, autosave, and USB audio at full level (P10). They live in the settings object, now version 2 (`docs/FORMAT.md`).
- **MIDI timing**: clock, transport and the sequencer's notes now leave from fm1-base's 10 kHz tick, each timed to its sound, not at the edge of its 5.8 ms block. That closes Phase 2's design choice 7.

## Results

| Check | Result |
| --- | --- |
| Host simulator, `app/tests/ui.txt`: every control and page (106 checks) | pass |
| Host simulator, `app/tests/data.txt` and `app/tests/smoke.txt` (68 checks) | pass |
| The same three scripts under AddressSanitizer and UndefinedBehaviorSanitizer | clean |
| Random input (`tests/monkey.py`) under both sanitisers: 9 runs, 52,000 actions, about 50 minutes of FM-1 time with restarts | clean, after the fix below |
| Unit tests: engine 138, sequencer 98, format 29, scratch 16, store layout 12 | all pass |
| Golden hashes | 42 scenes, all unchanged |
| `make sanitize` | clean |
| Warnings in FizzBang's own files under fm1-base's flags | none |
| fm1-base's register-access rules over `app/` | 0 findings |
| Track colour contrast against black | 5.6 to 13.0; all text above 4.5 (`docs/UI.md`) |

A contact sheet of all twelve pages, taken in the simulator, comes with this report; it is not kept in the repo.

### A fault that random input found

The sequencer read past the end of the song's rows when the song was emptied while it played: the SONG page's LENGTH turned to 0 during playback. `app/engine/seq.c` now ends the song after the pattern playing, and `seq_test` checks both an emptied song and one cut short. The golden hashes did not change: no scene edits a song while it plays.

## Choices within the approved plan

None of these needs a decision unless Paul wants it otherwise.

1. **A MACROS page.** EDIT cycles SOUND, FM and a third page, MACROS, where each macro's four targets and depths are set. P4 listed no page for macro targets.
2. **Track keys select silently unless KEYS is on**, as P3 describes. In the Phase 2 shell they always played.
3. **Step keys**: a tap toggles a step; a hold with a turn sets a lock and leaves the step on. On the STEP page a step key only chooses the step; on the SONG page it sets the chosen row's pattern.
4. **Solo is not saved** with the project: it is a performance control, like FILL.
5. **PRESET on the SOUND page loads library sounds**, one entry a detent. In Phase 3 the library holds the Init sound alone; the factory sounds arrive in Phase 5.
6. **REVERT and LOAD with dropped changes clear the autosave copy** as well, so dropped work does not come back at the next start. That settles Phase 2's design choice 2.
7. **A clipboard, no undo.** It takes 3,208 bytes of the pool, half the estimate for clipboard and undo together.
8. **Colours**: the eight track colours from Phase 0, with fm1-base's amber as the accent. No pink anywhere.

## Gaps

- **The browser emulator.** Phase 3 asked for the app in the browser emulator as well. Emscripten cannot be installed in this workspace without your approval (the workspace refused it in Phase 1), so only the host simulator ran. The emulator build is part of Phase 4 in any case.
- **Device build.** Still gap G1: one WSL2 run of `./build.sh` gives FizzBang's real flash and RAM figures with the whole app in.
- **Tuning on the FM-1** (Phase 6): encoder speed-up, key velocity curves, light levels, the time each frame takes to draw, and MIDI timing on a real USB host.
- **Encoder layout.** The cells assume SELECT, ALGO and PRESET in one row and K1 to K4 in the other (Phase 0's 3 + 4). A look at a real unit confirms it.
- **Words files.** fm1-base asks each firmware to publish every words file its builds point at. `app/web/words/` is ignored by git for now; Phase 4 publishes them with the site and stops ignoring them.

## Next

Phase 4: the web site. The emulator panel with Web MIDI and computer-keyboard shortcuts, WAV export, the project manager for `.fzb` files and SysEx backup, the install page with its pre-flight checklist and return-to-stock steps, and a first draft of the manual from `docs/UI.md`.
