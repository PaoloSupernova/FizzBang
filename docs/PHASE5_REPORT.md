# Phase 5 report: factory content

Date: 19 December 2026. Branch: `phase-5` (on top of `phase-4`). Status: waiting for Paul's review of the renders and his approval.

## What Phase 5 built

Eight factory kits, each with a demo, and the Init kit (brief section 13). Paul chose the styles: the brief's five, and drum and bass, IDM and glitch, and UK garage.

| Kit | Style | Tempo | What its demo shows |
| --- | --- | --- | --- |
| INIT | a plain start | 120 | no demo: plain, balanced sounds to build from |
| NEON SIGNAL | electro | 127 | a broken kick; tom melodies from step locks; a fill pattern with ratchet rolls |
| IRON FLOOR | techno | 132 | a 12-step anvil against the four; a rumble whose cutoff opens by locks; A:B claps; hat ratchets |
| SUNDAY CELLAR | house | 124 | swing; congas answering; chance on ghost notes; a lock opening the hat |
| DUSTY CORNER | hip hop | 90 | heavy swing; ghost snares; hats played late with micro-timing; a bass line of locks; the bitcrush |
| RUST FOUNDRY | industrial | 126 | a 6-step chain loop; flams; a siren; the bitcrush and a hard compressor |
| TIDAL BREAK | drum and bass | 174 | two-step kicks; ghosts on chance; a sub line of locks; a dub stab on alternate bars |
| SPLINTER CODE | IDM and glitch | 112 | tracks of 16, 12, 10, 7 and 5 steps; ratchets in thirds and sixths; A:B conditions; blip and buzz melodies |
| NIGHT SHUFFLE | UK garage | 132 | two-step kicks; hats and stick swung harder than the rest (per-track swing); bass and organ stab lines |

- **One source for all.** Each kit is a text file in `kits/` (format: `kits/README.md`). `tools/gen_kits.py` checks it and writes `app/engine/fzb_kits_data.h`, so the firmware, the emulator and the host tools build from the same files. `make test` fails if the two disagree.
- **A shared layout.** Each kit puts the same kind of sound on each track (kick, snare, clap or second snare, closed hat, open hat or ride, low, high, percussion or effect), so a pattern keeps working under another kit and the default MIDI notes fit each one. Each sound's four macros follow one plan: pitch, decay, tone, character.
- **Demos.** Each factory kit has two or three patterns and a song that loops, 17 to 25 seconds once through.
- **In the app.** A slot never saved opens a demo (slot 1 NEON SIGNAL, slot 2 IRON FLOOR, slot 3 SUNDAY CELLAR). PROJECT has two new actions, LOAD KIT and LOAD DEMO. NEW gives the Init kit. PRESET browses 73 sounds: the plain INIT sound and the kits' 72.
- **Tools.** `tools/kit_audit.py` measures each sound and demo (`make kit-audit`); `tools/kit_review.py` renders the review WAVs; `make kits` and `make kit-wavs`.
- **Docs.** `docs/KITS.md` (the kits, their sounds, how they were made); a new section 5 in the manual, with its pictures taken again from the electro demo; `docs/UI.md`, `docs/TESTING.md`, `docs/PLATFORM.md`, the flash budget, the README and the front page.

## Results

| Check | Result |
| --- | --- |
| Unit tests: engine 138, sequencer 98, format 29, scratch 21, store 12, kits 3,943 (new) | all pass |
| Loader fuzzer, 20,000 inputs; `make sanitize` | 0 failed; clean |
| Golden hashes, host | 59 scenes: the 42 old ones unchanged, 17 new (one of each kit's eight sounds, one of each demo song) |
| Golden hashes from the engine as WebAssembly (`make wasm-golden`) | 59 scenes, all the same as the host's |
| Simulator: smoke 10, data 60, ui 106, files 39, backup 19, kits 22 (new), and 4,000 random actions | all pass |
| The same under AddressSanitizer and UndefinedBehaviorSanitizer, the companion test included | clean |
| `make companion-test` (10), `make emu-test` (19), `tests/site_test.py` (9) | all pass |
| Demo loudness | -17.9 to -18.9 dBFS (RMS) once through; the limiter touches fewer than 0.02 % of samples |
| Commercial names, em dashes, licence headers, pink in FizzBang's new and changed files | none, none, all present, none |

The engine itself did not change: the kits are data, and the 42 scenes from Phase 4 give the same hashes.

### How the sounds were made, and what that leaves out

Claude cannot hear. Each sound was designed from synthesis principles (the FM recipes are in `docs/KITS.md`) and checked by measurement: peak, loudness, decay to -20 and -60 dB, spectral centroid, strongest frequency, energy below 150 Hz and above 5 kHz, and the drop at velocity 40. Measurements catch a thin hat or a kick with no weight; they do not judge feel, taste, or whether a kit sounds like its style. Paul's review of the renders is the real test.

### Faults found and fixed

1. **The first hats were thin.** More than half their energy sat above 15 kHz. They now use two FM pairs at fixed frequencies through a band-pass, with most energy between 5 and 11 kHz.
2. **Decimation dragged two hats down** to under 1.5 kHz. Lower drive amounts fixed both.
3. **Drive flattened velocity.** A snare at velocity 40 came out only 0.7 dB quieter than at full. The driven sounds now have more velocity sensitivity and less drive.
4. **Note names with a sharp** (D#3) read as comments in the kit files. A comment now needs a space or the line's start before its #.
5. **A fast PRESET turn moved one sound.** The library now takes the knobs' speed-up, like the other fields.

## Choices within the approved plan

None of these needs a decision unless Paul wants it otherwise.

1. **A slot never saved opens a demo**, so a new FM-1 plays something at once. It shows as saved until you change it; SAVE keeps it in the slot. A slot that holds a project opens as before.
2. **LOAD KIT keeps your patterns** and changes the sounds, their names and the master effects. **LOAD DEMO replaces the open project**, unsaved, so REVERT brings the slot's last save back. Both ask for a second press of SAVE.
3. **The drum and bass kit puts a ride on track 5**, not an open hat, so it does not cut the closed hat off.
4. **The demos leave FILL alone.** A demo plays hands-free, so its fills are patterns in the song.
5. **Demo loudness** sits at about -18.5 dBFS (RMS), through each kit's compressor make-up, leaving headroom for your own changes.
6. **Kit names.** During the checks the electro kit became NEON SIGNAL: its first name held a word that also names a commercial product line.
7. **Flash.** The kits take about 17 KB of constant data, measured on the host.

## Gaps and open questions

- **The sounds need ears.** The renders are for Paul's review. Changes to a sound or a demo are quick: edit its `.kit` file, `make kits`, and record the golden hashes again.
- **Sample rate.** The renders run at 44,100 Hz; the FM-1 runs at 44,117.647 Hz. The pitch differs by 0.04 %, too little to hear.
- **D11, the words file**: still open from Phase 4, and must be settled before the site goes public in Phase 7.
- **G1, the device toolchain**: the flash size of the kits is a host measurement until a device build.
- **A real FM-1**: none yet, so nothing here has run on a unit.

## Next

Paul reviews the nine renders. Any changes come back as one round on this branch. Phase 6 needs a unit. Without one, the parts of Phase 7 that need no unit (CI, licence and name checks, the docs) could go ahead, with the tagged release waiting for a tested unit.
