# Phase 4 report: the web site

Date: 19 December 2026. Branch: `phase-4` (on top of `phase-3`). Status: waiting for Paul's approval before Phase 5.

## What Phase 4 built

The site of brief section 12, as a preview (`make site`; `docs/SITE.md`), with the firmware's side of it.

- **The emulator.** fm1-base's browser emulator with FizzBang's own panel below the FM-1 (`app/web/emu/`): save the open project as a `.fzb` file, open one (button or drop), export a WAV file of the pattern once, twice or four times, or of the song, and a table of the computer keyboard's shortcuts in FizzBang's terms (MUTE, FILL and KEYS included). Mouse, touch and Tab with the arrow keys work as fm1-base gives them. Web MIDI in and out, clock and transport included, comes from fm1-base's MIDI part.
- **WAV export.** A new engine module, `app/engine/offline.c`, plays the pattern or the song on an engine and a sequencer of its own at 44,100 Hz, with two seconds of tail after it, up to ten minutes. The emulator's worklet renders it about 1.5 ms before each audio quantum, so the sound you hear goes on; the page writes 24-bit stereo.
- **Projects as files** (`app/files.c`, `docs/FORMAT.md`): fm1-base's companion services show `project1.fzb` to `project3.fzb`. A read builds the file from the slot's objects as it goes. A write goes into the autosave scratch piece by piece (a new `fzb_scratch_prepare` erases only the sectors each piece needs), checked as it comes, committed only when whole; after that, the open slot loads and saves it, another slot takes it a step a frame while you play on. A power cut after the commit finishes at the next power-on.
- **Backup and restore** of the three projects and the settings, all or nothing, through fm1-base's backup service (`.fzbak`).
- **Projects page**: fm1-base's companion page reaches an FM-1 over Web MIDI (SysEx) or the emulator in another tab, so a project moves between the two through the computer. **Backup page**: fm1-base's.
- **Install page**: FizzBang's checklist (`app/web/install_app.js`) runs before anything is written: a charged FM-1, a data cable, stock firmware V15 or V16, a full flash backup read twice with matching SHA-256, the way back, at-own-risk wording, and the flash chip's ID, which must be 856014 or B36014 (gap G3, below). The page's own last section puts the stock firmware back.
- **Manual draft** (`app/docs/MANUAL.md`): installing and going back, the panel with two diagrams (`tools/draw_panel.py`), the screen, a first beat, each of the twelve pages with its screenshot from the simulator (`make shots`), saving, projects on a computer, MIDI and audio, the emulator, troubleshooting. British English, in the manual renderer fm1-base provides.
- **The site** (`tools/site.py`): a preview without a package now; the release site through fm1-base's `make_site.py` from a release package in Phase 7.

## Results

| Check | Result |
| --- | --- |
| Unit tests: engine 138, sequencer 98, format 29, scratch 21 (5 new: pieces, sectors erased, a cut at each of 113 flash operations), store layout 12 | all pass |
| Loader fuzzer, 20,000 inputs; `make sanitize` | 0 failed; clean |
| Golden hashes, host | 42 scenes, all unchanged |
| Golden hashes from the engine as WebAssembly (`make wasm-golden`) | 42 scenes, all the same as the host's |
| Simulator: smoke 10, data 58, ui 106, files 39 (new), backup 19 (new), and 4,000 random actions | all pass |
| The same under AddressSanitizer and UndefinedBehaviorSanitizer, the companion test included | clean |
| `make companion-test`: fm1-base's companion protocol on the simulator (10 checks) | pass |
| `make emu-test`: the emulator in headless Chrome (19 checks) | pass |
| `tests/site_test.py`: the site in headless Chrome (9 checks) | pass |
| Commercial names, em dashes, licence headers, pink in FizzBang's new and changed files | none, none, all present, none |

Three results worth naming:

- **The emulator plays the same numbers as the host.** A WAV export from the emulator equals, byte for byte, the C engine's render of the same project on the host, and the WebAssembly build gives each golden hash. That settles the WebAssembly half of the golden rule (`docs/TESTING.md`).
- **Web MIDI, both ways, with a stand-in port.** PLAY sends Start, clock at 48 a second at 120 BPM and the beat's notes on channel 10; with CLOCK IN on USB, a clock coming in at 100 BPM plays the pattern, no clock goes out, and the steps stop when the clock does.
- **Projects through the browser.** The Projects page, in one tab, found the emulator in another, read back the project saved on its panel byte for byte, and replaced another slot's file.

Pictures of the emulator page, the front page, the install checklist and the Projects page come with this report; they are not kept in the repo.

### Faults found and fixed

1. **A first save's file differed from the .fzb format's own.** A first SAVE writes no store object for a pattern that was and stayed empty, so the slot's file left those patterns out. It loaded the same, but it did not match `fzb_save_fzb` byte for byte. A slot's file now gives the empty pattern's 31 bytes in their place, and `files.txt` checks it.
2. **A long message ran into the tempo** at the top of the screen. A message now takes the head up to the transport; its second part shows only where it fits, and the screen reader says both.
3. **Exports in the app's files did nothing in the browser.** fm1-base's host build turns `__attribute__` off inside the app's sources, so the emulator's exports moved to `app/web.c` (`APP_WEB`), which fm1-base includes where attributes work.

The engine changed in two ways that leave the sound as it was: the offline render is a new module, and `fzb_seq_render` now takes the project read-only, which it always treated it as.

## Choices within the approved plan

None of these needs a decision unless Paul wants it otherwise.

1. **A project file holds 44,940 bytes at most**, the room in the autosave scratch, so a file never half-writes a slot. That is about 14 patterns full of locks. The test projects ran from 1.7 KB (a plain beat) to 38.9 KB (random steps on 70 % of each track in all 16 patterns, with locks). The Backup page moves a project of any size.
2. **A file to the open slot waits while it has unsaved changes**, so nothing you have not saved is lost without asking. Save or revert first; the Projects page shows the FM-1's refusal.
3. **A file sent takes the scratch**, so the open project's unsaved changes lose their autosave copy for a moment. The next autosave comes as soon as the panel is idle.
4. **The WAV file is at 44,100 Hz**, a rate any program reads, not the FM-1's 44,117.647 Hz. The emulator's live sound runs at the browser's rate in any case.
5. **The checklist asks at each install.** It keeps nothing between visits.
6. **The release site is fm1-base's**, filled with FizzBang's pages. The front page links each page; fm1-base's header carries Emulator, Install, Manual and Source.

## Gaps and open questions

- **G3, the chip ID: provisional.** The checklist asks the person to type the ID their backup tool showed. jl-uboot-tool's source prints `ID: 0x…` under `Online device` as it connects, and its README's example is `0x856014`, the FM-1's Puya part, so it is most likely the JEDEC ID. Nobody has confirmed it on an FM-1, and other backup tools may not show it. Paul can check on his first unit (Phase 6). The lasting fix is upstream: a chip-ID check in fm1-base's installer or update loader (Phase 0, proposal b).
- **D11, the words file.** fm1-base's generator adds a common word list to the screen reader's file, and it holds a vendor-style shorthand FizzBang's rules keep out. The file's name is a fingerprint of its content, so filtering after the build is not safe. `app/web/words/` stays out of git, and the preview carries the file only on this computer. It must be settled before the site goes public in Phase 7: either fm1-base lets a firmware leave common words out, or FizzBang's build writes its own file before it compiles.
- **Emscripten version.** Built and tested here with Ubuntu's Emscripten 3.1.6, because emsdk's downloads were blocked; fm1-base's workflow pins 6.0.10. One `make wasm-golden` and `make emu-test` run in WSL2 with emsdk 6.0.10 confirms the same results (`docs/PLATFORM.md`).
- **The real installer and a real FM-1.** The install page needs a release package, which needs the JieLi toolchain (gap G1), and a unit. The preview shows its checklist only. Web MIDI was tested against a stand-in port, the companion and backup protocols against the simulator.
- **The manual is a draft.** Its screenshots show the Phase 1 test voices; Phase 5's kits change them and the kit section. Facts from the FM-1 wiki (stock V15 and V16, the backup tools, download mode) carry the wiki's own uncertainty.

## Next

Phase 5: factory content. Eight original kits, demo patterns and the Init kit, designed from first principles, with WAV renders of each for Paul to review.
