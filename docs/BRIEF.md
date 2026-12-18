FizzBang: build brief for Claude Code

To start: create an empty GitHub repo called fizzbang, clone it inside WSL2 (in your Linux home folder, not under /mnt/c), save this file as docs/BRIEF.md, open Claude Code in the repo folder and send:

Read docs/BRIEF.md in full, then start Phase 0. Stop at the end of each phase and report back before you continue.

1. Role and goal

You are the lead firmware, DSP and web engineer for FizzBang, a free and open-source FM drum machine firmware for the M-VAVE FM-1 pocket synthesiser, plus a browser emulator and web tools that run the same C code.

FizzBang must:

• install simply, from a web page in Chrome or Edge over USB, with no command line for the end user
• run reliably on every FM-1 hardware revision currently known (see section 3)
• run identically in a browser emulator built from the same engine sources
• be an original instrument. It takes general inspiration from the idea of a compact FM drum machine, but copies nothing from any commercial product (see section 2.1)

The owner is Paul. He builds on Windows with WSL2 (Ubuntu) and flashes from Chrome or Edge on Windows. He does not own an FM-1 yet, so work emulator-first and gate every hardware step (section 15).

2. Ground rules

2.1 Originality and IP (strict)

FizzBang is a public release, so treat this section as non-negotiable.

• Never name, reference or allude to any commercial drum machine, its maker or its product line anywhere: code, comments, commit messages, UI, docs, kit names, file names, metadata, store listings.
• Do not imitate any product's trade dress: no pink-led colour scheme, no copied screen layouts, icons, fonts, page structures or panel graphics.
• Do not recreate any commercial factory kit, preset, pattern or demo. Design every sound and pattern from first principles.
• Do not use samples of any kind (FizzBang is pure synthesis).
• Do not use vendor trademarked terms for features. Use neutral names: step locks (not "parameter locks"), step conditions (not "trig conditions"). Do not name kits or sounds after classic machine model numbers (no "808", "909" and so on).
• General concepts are fine and expected: 8-track step sequencing, 4-operator FM, choke groups, swing, probability, song mode.
• Do not copy code, kits or presets from other FM-1 drum firmwares (for example Hortator, X0X, Jangada, SLOOP, Groove OS). You may read their docs for lessons on the hardware.
• Bring in third-party code only under a GPL-3.0-compatible licence, and record each item (name, source URL, licence, what it does) in THIRD_PARTY.md.
• Never use M-VAVE's FM1 Open engine binary: its licence restricts it to M-VAVE devices.

2.2 Licences

• FizzBang's own code: GPL-3.0-only. Add LICENSE and SPDX headers to every source file.
• fm1-base is MPL-2.0. Keep its files under MPL-2.0 with their notices intact.
• Do not enable Ableton Link (it is out of scope).

2.3 Device safety (from the community wiki; verify against the current pages)

• Never write flash below 0x4000.
• Keep fm1-base's update path and power-on rescue working in every build. Never remove or bypass them.
• The installer must check the flash chip ID and refuse to write to any chip it does not recognise.
• Never run a flashing command yourself. Give Paul the exact steps and let him run them.
• Before the first install on any unit, Paul must make and verify a full flash backup.

2.4 Writing style for all docs and UI text

• British English (colour, behaviour, organise, centre).
• Active voice, plain words, no filler. No em dashes.
• Every on-screen label must be readable by fm1-base's screen reader.

2.5 Facts and gaps

The FM-1 community wiki tags each fact by confidence ([HW] measured, [SDK], [RE] reverse engineered, [CODE] used by working firmware, [?] unverified). Treat [?] and [RE] facts as provisional. When a fact you need is missing or uncertain, say so in your phase report. Do not guess.

3. Target hardware (verify against the wiki before relying on any figure)

Key references:

• fm1-base: https://github.com/charlesvestal/fm1-base (template emulator: https://charlesvestal.github.io/fm1-base/emu/)
• FM-1 developers' wiki: https://fm1-dev.github.io/wiki/ (read Getting Started, Choosing a Base, Recovery, Controls, Hardware Overview, Audio Output, Display, MIDI and USB, Flash Storage, Firmware Package Format, Update Protocol and Installers, Programming Guide, Performance, Second Core, Debugging, Simulators and Emulators)
• Community index: https://github.com/cicloid/awesome-fm-1

Working figures from the wiki (confirm each in Phase 0):

• SoC: JieLi AC791N (WL82), two pi32v2 cores, single-precision hardware FPU (doubles run in software). Clock reported as 360 MHz under the V15 bootloader; sources disagree.
• RAM: no PSRAM; firmware uses a 512 KB on-chip window.
• Flash: 1 MiB SPI NOR, shared by firmware and user data. Two chips in the field: Puya (0x856014) and UC25HQ80 (0xB36014).
• Audio: stereo I2S at about 44,117.6 Hz. fm1-base's default app block is 256 frames (about 5.8 ms).
• Display: 240 x 240 colour TFT, RGB565. Newer units with the logo under the screen need fm1-base's lcd_panel set-up (on by default since 29 Nov 2026).
• Controls: 27 keys (F3 to G5), 14 buttons (only OCT−, OCT+, REC and PLAY are named on the wiki), 7 relative encoders with no push switch, 1 MASTER pot, LEDs under keys and buttons.
• Velocity: F3 to C5 support velocity and pressure through fm1-base's optional velocity code; C#5 to G5 support velocity only.
• MIDI: USB-MIDI device; TRS MIDI in only (no TRS out).
• Custom firmware is reported to expect stock M-VAVE V15 first. Confirm the current prerequisite from fm1-base.

4. Platform

Build on fm1-base (beta). Follow its README to start a new firmware from its template. Expect include/plat.h and fm1.toml settings to change before 1.0: pin fm1-base to a known commit, and record the commit in docs/PLATFORM.md. Update deliberately, and re-run all tests after each update.

fm1.toml choices:

• Name: FizzBang (fm1-base derives the package ID from the lower-case name: fizzbang).
• Velocity on (via app.h, as fm1-base documents).
• USB audio: enable the path that lets a computer record FizzBang's master output over USB.
• Bluetooth off, WiFi off, Ableton Link off.
• Browser emulator build on (tools/build.py --web).

Optional agent references (read with care; they can be stale, and the first is written around a different firmware):

• https://github.com/maxfridbe/mvave-fm1 (MIT): two Claude Code skills for FM-1 install and development. You may copy them into .claude/skills/ for reference, but check every fact against the wiki tags.
• Dinghy's docs/RULES.md: chip rules written for agents.

5. Architecture and repo layout

One engine, three hosts (device, host simulator, browser).

fizzbang/
  fm1.toml, app.h          fm1-base app configuration
  engine/                  pure C99: no platform calls, no malloc after init
    voice_fm4.c            4-op FM + noise drum voice
    fx_*.c                 filter, drive, delay, reverb, compressor, bitcrush, limiter
    seq.c                  sequencer, clock, swing, conditions, song
    project.c              data model, defaults, migration
    format.c               project file read/write, CRC, versioning
  app/                     UI, input mapping, pages, storage glue (uses plat.h)
  host/                    offline render CLI, test runner
  web/                     GitHub Pages site: emulator, projects, installer, manual
  kits/                    factory kits and demo patterns as source data
  tests/                   unit tests, golden hashes, fuzz corpus
  docs/                    BRIEF, PLATFORM, FORMAT, MANUAL, RAM_FLASH_BUDGET, TESTING
  .github/workflows/       CI
  CLAUDE.md                standing rules (summarise sections 2 and 15 here)
  LICENSE, THIRD_PARTY.md, README.md

Determinism rules (from the wiki's simulator guidance):

• Single-precision floats only. Same maths routines on every target.
• Compile with -ffp-contract=off on device, host and WebAssembly.
• Engine takes sample rate and block size as parameters; never hard-code 44,100.
• Seeded, deterministic random numbers for probability and noise, so renders are repeatable.

6. Sound engine

6.1 Voice (one per track, 8 tracks, monophonic per track, retriggering)

• 4 operators. Per operator: ratio (with a fixed-frequency mode for metallic tones), fine tune, level, envelope (attack, hold, decay, with an exponential curve), velocity sensitivity.
• Feedback on one operator, with the classic two-sample averaging to tame noise.
• Algorithms: 6 to 8 drum-tuned routings, designed by you. Cover at least: full stack, two 2-op pairs, three modulators into one carrier, branched, all-carrier (additive/metallic). Draw each as a small diagram on screen.
• Pitch envelope: amount (in semitones, up to several octaves) and decay, essential for kicks and toms.
• Noise source: white noise through its own colour filter, with its own envelope and level, mixed with the FM output.
• Amp envelope and level.
• 4 macros per track on the main sound page (for example Tune, Decay, Tone, Snap). Each macro drives several underlying parameters through a per-sound mapping defined in the kit data. Deep pages expose every operator parameter.
• Implementation guidance: sine via an interpolated lookup table in SRAM (no sinf per sample); exponential envelopes by multiplication; per-block coefficient updates with per-sample smoothing to avoid zipper noise; flush denormals.

6.2 Per-track processing

• Multimode state-variable filter: low-pass, high-pass, band-pass, with cutoff, resonance and envelope amount.
• Drive with about four characters (for example soft clip, hard clip, wavefold, decimate).
• Pan, level, send to delay, send to reverb.
• Choke groups (none or 1 to 4): a hit in a group cuts the other tracks in that group with a short fade, not a click.

7. Master effects

• Delay: tempo-synced divisions plus free time, feedback, tone filter in the feedback path, optional ping-pong.
• Reverb: CPU-light (for example a small feedback delay network), with size, damping, pre-delay and level.
• Bus compressor: one Amount control plus attack, release and makeup, with gain-reduction metering.
• Bitcrush / lo-fi: sample-rate reduction, bit depth and mix.
• Output limiter (always on, not user-facing) to protect headphones and the speaker.
• Propose a signal order in Phase 0 with your reasons (a sensible start: track sum plus returns, then bitcrush, compressor, limiter).
• RAM is tight: store delay and reverb lines as int16, and size maximum delay time from the RAM budget, not the other way round.

8. Sequencer

• 8 tracks. Patterns up to 64 steps, default 16, shown in 16-step pages.
• Per-track length (1 to 64) for polymeters.
• Swing: global plus per-track.
• Per step: on/off, velocity, accent flag, micro-timing (early/late within the step), ratchet (repeat count and rate), probability (percentage), step conditions (fill, not fill, first loop, not first loop, A of every B loops), and step locks for any sound or send parameter. Cap the number of locks per pattern to bound memory, and show the cap in the UI.
• Internal resolution fine enough for micro-timing and ratchets (propose a PPQN in Phase 0).
• Pattern chaining (queue patterns live), song mode (list of pattern plus repeat count), live recording from the keys with quantise on/off, mutes, solos and a hold-to-fill control.
• Tempo from internal clock, USB MIDI clock or TRS MIDI clock.

9. Controls and screen

9.1 Key layout (decided)

• 16 white keys = step buttons 1 to 16, left to right: F3 G3 A3 B3 C4 D4 E4 F4 G4 A4 B4 C5 D5 E5 F5 G5. Steps 17 to 64 via page selection.
• 8 black keys F#3, G#3, A#3, C#4, D#4, F#4, G#4, A#4 = tracks 1 to 8. Tap to select; in play mode they trigger the track with velocity.
• 3 black keys C#5, D#5, F#5 = shortcuts. Propose their functions in Phase 0.
• PLAY starts/stops, REC arms live recording. Propose the mapping for the other buttons once you have the full button list from fm1-base or the wiki.
• 7 encoders edit the parameters on the current page (relative steps; use acceleration).
• MASTER pot = master volume.
• LEDs: active steps on the selected track, playhead, selected track, mute states. Keep scanning during flash writes so LEDs do not dim (wiki Controls page).
• Velocity: live play and live recording use key velocity; programmed steps use the accent flag, and velocity is lockable per step.

9.2 Screen (240 x 240)

• Look: dark background, each of the 8 tracks with its own bright colour. Check contrast for readability on a small screen. No pink-led palette.
• Suggested pages (refine in Phase 0): Pattern grid (all 8 tracks, current 16-step page, playhead), Sound (macros), FM (operators and algorithm diagram), Track FX (filter, drive, sends, choke), Mix (levels, pan, mutes), Master FX, Song, Project, Settings (MIDI channels and notes, clock source, velocity, theme brightness).
• Draw with dirty rectangles. Do not clear the full screen every frame (the wiki notes this costs real time and evicts cache).
• Every label must work with fm1-base's screen reader.

10. MIDI and audio I/O

• USB MIDI in and out: notes trigger tracks (default note map per track, editable, on a user-set channel); clock in and out with start, stop and continue.
• TRS MIDI in: notes and clock. There is no TRS out.
• USB audio out: master output recordable on a computer.
• No Bluetooth, WiFi or Ableton Link.

11. Storage and project format

• In Phase 0, build the measured flash and RAM budget (docs/RAM_FLASH_BUDGET.md) from an actual fm1-base template build: firmware size, free user flash, RAM used by platform, engine, FX lines, UI. Then propose slot counts (projects, patterns per project, song length) to Paul. Do not hard-code counts before he approves.
• One versioned binary project format (.fzb) used identically by device, emulator and web project manager. Header with magic, version and CRC32. Document it in docs/FORMAT.md. Write migration code for every version bump.
• Power-safe saves: write to the alternate slot, verify, then switch (never leave a half-written project as the only copy).
• Show an unsaved-changes marker. Save on request; propose an autosave policy in Phase 0.

12. Web site (GitHub Pages)

One site, built by CI from the repo, with four parts:

1. Emulator: fm1-base's browser build of FizzBang. Clickable, touch-friendly panel plus computer-keyboard shortcuts (documented on the page). Web MIDI in and out, including clock. WAV export of the current pattern or song via an offline render. Load and save .fzb project files.
2. Projects: connect to an FM-1 over Web MIDI (SysEx) to back up and restore projects, and move projects between emulator and device.
3. Install: web installer for Chrome and Edge using fm1-base's install tooling. Pre-flight checklist on the page: charged battery, a USB cable that carries data, the required stock firmware version, a verified full flash backup. Clear "return to stock" instructions. Plain-language warning that installing is at the user's own risk.
4. Manual: a user manual in British English with diagrams of the key layout and every page.

Note for Paul's set-up: Web MIDI and SysEx access need a permission prompt in the browser; WSL2 builds can be served locally (for example with Python's HTTP server) and opened from Windows Chrome via localhost.

13. Factory content

• 8 original kits, each with at least one demo pattern, across varied styles (for example electro, techno, house, hip hop, industrial, plus three of your choosing).
• Original kit and sound names only (section 2.1).
• Kits live as readable source data in kits/, compiled into the firmware and the emulator from the same files.
• One sensible Init kit for starting from scratch.

14. Testing and performance

14.1 Host and browser

• Unit tests for the sequencer: step timing, swing, micro-timing, ratchets, seeded probability, every step condition, per-track lengths, chaining, song mode, clock in/out.
• Golden-hash renders: every factory kit and demo pattern rendered offline; hashes compared with a committed golden file. Host and WebAssembly builds must produce identical hashes.
• Project format: round-trip tests, version migration tests, and a fuzzer for the loader (corrupt and truncated files must fail safely).
• ASan and UBSan builds of the host target in CI.
• Use fm1-base's host simulator scripting to drive key presses and encoder turns and capture screenshots of every page for review.

14.2 Device CPU budget (when hardware arrives)

• A 256-frame block lasts about 5.8 ms. Target a peak load of 70% or less with the worst-case stress pattern (all 8 tracks with ratchets, maximum step locks, all master effects on).
• Measure on the device with the method the wiki's Performance page gives (a 24 MHz timer, peak over a roughly 2-second window). Host profiles do not predict device timing.
• Put the hot audio path in SRAM (.fast_text, as the wiki describes) and measure before and after.
• Implement graceful load shedding (fade the oldest tail) if two blocks in a row exceed 85%.
• Do not use the second core unless measurements show you need it, and then only through fm1-base's supported path.

15. Hardware bring-up and install safety

Paul has no FM-1 yet. Until he confirms he has one:

• Build and test everything in the host simulator and browser emulator.
• Produce the installable package, but do not ask Paul to flash anything.

When he has a unit, walk him through, one step at a time, waiting for his confirmation after each:

1. Confirm the stock firmware version and the prerequisite fm1-base requires.
2. Make and verify a full flash backup.
3. Recommend he has a recovery board ready before the first install: either an ESP32-S3 board with two USB-C ports (fm1-esp32-unbrick) or a Seeed XIAO RP2040 (FM-1 Transporter). Explain why: the flash has a single bank and the board has no debug header, so mask-ROM USB mode is the only way back from a failed flash without opening the case.
4. Install FizzBang through the web installer.
5. Run the on-device test checklist: audio, keys, encoders, LEDs, screen colours, save and reload, power loss during save, USB and TRS MIDI, USB audio, update-from-FizzBang, rescue at power-on, return to stock.
6. Record the unit's flash chip ID and screen type in docs/TESTED_UNITS.md.

16. Release

• GitHub Actions: build firmware package, host tests, WebAssembly build, golden-hash check, Pages deploy. Use fm1-base's --release build for tagged releases so the manifest's source URL points at the tagged commit.
• Before the first public release, search GitHub and The Firmware Hub (https://thefirmwarehub.com/) for name clashes with "FizzBang" and report what you find.
• Prepare a Firmware Hub listing text and screenshots, but leave submission to Paul.
• README: what FizzBang is, a short demo, install link, emulator link, licence, credits, risk notice.

17. Phases (stop and report at the end of each)

• Phase 0, recon and plan. Read fm1-base and the wiki pages in section 3. Build and run the fm1-base template in the host simulator and browser. Report: current plat.h API, block size, sample rate, full button list, the measured RAM and flash budget, proposed slot counts, shortcut and button mapping, page list, PPQN, master FX order, autosave policy, anything uncertain. Wait for Paul's approval.
• Phase 1, engine. Voice, per-track processing, master FX, offline render CLI writing WAV files, golden tests.
• Phase 2, sequencer and data. Sequencer, project model, .fzb format, migration, fuzzing.
• Phase 3, app. Pages, input mapping, LEDs, screen reader labels, running in the host simulator and browser emulator.
• Phase 4, web site. Emulator panel, Web MIDI, WAV export, project manager, installer page, manual draft.
• Phase 5, factory content. 8 original kits, demo patterns, Init kit. Send Paul WAV renders for review.
• Phase 6, hardware. Only when Paul has a unit: section 15, CPU profiling, SRAM placement, tuning.
• Phase 7, release. CI, docs, licence checks, name check, tagged release, Pages deploy.

18. Decisions to bring back to Paul (do not decide alone)

• Slot counts for projects, patterns and song length (after measuring flash).
• Functions of the three shortcut keys and the unnamed buttons.
• Autosave policy.
• Any feature you think must be cut to meet the CPU or memory budget.
• Any update to the pinned fm1-base commit.
• Anything in section 2 you are unsure about.

19. Defaults proposed in this brief (Paul to confirm or change)

These were not specified by Paul; they are starting points.

• Ratchets up to 4 repeats per step; choke groups 1 to 4; 6 to 8 FM algorithms; 4 macros per track.
• About four drive characters, as listed in section 6.2.
• Delay with optional ping-pong; reverb as a small feedback delay network.
• Kit styles beyond the five listed in section 13.
• Default MIDI note map for tracks (propose one in Phase 0).

20. Definition of done

• FizzBang installs from the GitHub Pages site in Chrome or Edge, runs on both known flash chips and both screen types, and returns to stock cleanly.
• The worst-case stress pattern stays at or below a 70% peak load on device with no dropouts over 10 minutes.
• Host, browser and device produce matching output for the golden tests (device checked by recording USB audio).
• A project made in the emulator loads on the device, and back, with no loss.
• All tests pass in CI; docs, manual, licence and third-party notices are complete; no reference to any commercial product appears anywhere in the repo or site.