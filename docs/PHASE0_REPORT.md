# Phase 0 report: recon and plan

Date: 18 December 2026. Status: approved by Paul on 18 December 2026, proposals P1 to P10 and recommendations D9 to D14 as written. The name stays FizzBang (D12) unless Paul changes it.

## What Phase 0 did

- Read fm1-base at `0dfcbf5` (README, DESIGN, `include/plat.h`, the template, the build and install tools) and felucca-bsp at `033f827`.
- Read the wiki pages the brief lists, plus fm1-base as a Base, Choosing a Base, Second Core and Open Questions. The wiki's source repository would not clone from this workspace, so the pages came through the published site.
- Built the template's host simulator and ran its three scripts (`basic`, `screens`, `companion`): all checks passed, screenshots and WAV captures came out.
- Could not build the device package or the browser emulator here (gaps G1 and G2). Paul can run both in WSL2 with the commands in `docs/PLATFORM.md`.
- Pinned fm1-base as the `base/` submodule, added `LICENSE` (GPL-3.0), `CLAUDE.md`, `THIRD_PARTY.md` and these docs. No FizzBang code yet.

## Hardware figures checked against the sources

| Brief's figure | What the sources say | Tag | Verdict |
| --- | --- | --- | --- |
| AC791N (WL82), two pi32v2 cores | Confirmed; package markings differ between units and sources | [RE] [SDK] [HW] | holds |
| Single-precision FPU, doubles in software | Firmwares build with `-mfprev1`; the wiki's Open Questions still lists "does it have an FPU" | [CODE] [?] | holds for design |
| 360 MHz under V15; sources disagree | 360 MHz under V15 [HW]; 320 MHz under the V16 bootloader on one unit [HW]; fm1-base sets 360 MHz at boot, whichever bootloader ran [CODE] | mixed | resolved for FizzBang |
| No PSRAM; 512 KB window | Confirmed; 578 KB on-chip in total per the SDK | [SDK] [CODE] | holds |
| 1 MiB flash; Puya 0x856014 and UC25HQ80 0xB36014 | Confirmed; fm1-base accepts both | [HW] [CODE] | holds |
| About 44,117.6 Hz | 24,000,000 / 544 = 44,117.647 Hz [CODE]; one Mac measured 44,122 Hz over USB [HW]; unrecorded under 320 MHz [?] | mixed | holds |
| 256-frame block, about 5.8 ms | Template `APP_BLOCK 256u`; 5.803 ms at the true rate | [CODE] | holds |
| 240 x 240 TFT, RGB565; newer units need `lcd_panel` | ST7789-class; `lcd_panel` on by default since 2026-11-29 (commit 9272e82); the fast SPI clock on newer panels is unconfirmed | [HW] [CODE] [?] | holds |
| 27 keys, 14 buttons, 7 encoders, no push switch, MASTER pot | Confirmed; all 14 button names now known (below) | [HW] [CODE] | holds |
| Velocity and pressure F3 to C5; velocity only C#5 to G5 | Confirmed for fm1-base's `APP_TOUCH`; the keys have no velocity sensor of their own | [CODE] | holds |
| USB-MIDI; TRS MIDI in only | UART1 RX on PH8 at 31,250 baud; no open firmware sends on the jack | [CODE] [HW] [?] | holds |
| Stock V15 first | Getting Started names V15; current fm1-base tools accept V15 and V16 [HW]; units matching neither are an open fm1-base issue (#36) | mixed | change to "V15 or V16" |

## Platform facts the brief asked for

- `plat.h` API: summarised in `docs/PLATFORM.md`. The app implements `app_init`, `app_render`, `app_panic`, `app_ui_init`, `app_frame`, `app_input_only` and `app_say`, plus optional hooks.
- Block size: 256 frames by default, set in `app.h`.
- Sample rate: 44,117.647 Hz. The template's own code assumes 44,100; FizzBang passes the true rate.
- Buttons, in `plat.h` order: FX, SEL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC, OCT-, OCT+. PLAY carries a second, green LED.
- Encoders: SELECT, ALGO, PRESET, K1, K2, K3, K4.
- Hot code in RAM: fm1-base's mechanism is `PLAT_RAM_CODE` (section `.app_ram`, a 32 KiB region, checked by `tools/ramcode.py`). The brief's `.fast_text` is another firmware's name for the same idea.
- Budget: `docs/RAM_FLASH_BUDGET.md`. Provisional until one device build.

## Proposals for approval

### P1. Slot counts

3 projects of 16 patterns each, songs of 64 rows (pattern and repeat count). Patterns 1 to 16 map onto the 16 step keys. That leaves 18 spare sectors in the pool, so a full-project save keeps each previous copy. Other options and the arithmetic are in the budget file.

### P2. Buttons

| Printed | FizzBang |
| --- | --- |
| HOME | PATTERN page |
| EDIT | SOUND page; tap again for the FM page |
| ENV | ENVELOPES page |
| LFO | STEP page (the last step touched) |
| FX | TRACK FX page; tap again for MASTER FX |
| GLO | MIX page; tap again for SETTINGS |
| SEQ | SONG page; hold and tap step keys to queue patterns (several in a row make a chain) |
| ARP | PROJECT page: load, save as, new, copy, paste, clear |
| SAVE | save the project; lit while changes are unsaved |
| SEL | shift: SEL + step key toggles accent; SEL + track key toggles solo; SEL + PLAY plays from step 1 |
| PLAY | play and stop (green while playing) |
| REC | arm live recording (red while armed); arming also turns KEYS on |
| OCT- / OCT+ | previous and next 16-step page (1 to 16, 17 to 32, 33 to 48, 49 to 64) |

FizzBang has no LFO or arpeggiator, so two printed labels will not match their function. The screen names the page each time, and the screen reader announces it.

### P3. Shortcut keys

| Key | Name | Use |
| --- | --- | --- |
| C#5 | MUTE | hold and tap track keys to mute or unmute; LEDs show mute states while held |
| D#5 | FILL | hold for fill; FILL and NOT FILL step conditions follow it |
| F#5 | KEYS | toggle play mode: track keys trigger with velocity and still select |

Step locks need no shortcut: hold a step key and turn an encoder.

### P4. Pages

PATTERN (8 tracks, 16-step page, playhead), STEP, SOUND (4 macros), FM (operators and algorithm diagram), ENVELOPES, TRACK FX, MIX, MASTER FX, SONG, PROJECT, SETTINGS. Each page shows its 7 parameters in the encoders' 3 + 4 arrangement. Where a sound is in focus, ALGO picks the FM algorithm and PRESET browses sounds, which matches their printed names.

Screen style: dark background, 8 track colours from red round to blue with no pinks or magentas, each checked for contrast against the background in Phase 3.

### P5. Sequencer resolution: 96 PPQN

24 ticks per sixteenth step. 24 divides by 2, 3, 4, 6 and 8, so ratchet rates of 1/2, 1/3, 1/4, 1/6 and 1/8 of a step land on whole ticks. Micro-timing covers -11 to +11 ticks. Swing moves the off-beat sixteenths by 0 to 12 ticks (50 % to 75 %). MIDI clock arrives at 24 PPQN, so each incoming pulse is 4 internal ticks. Events land at an exact sample inside the 256-frame block, so timing does not snap to 5.8 ms blocks.

### P6. Signal order

Per track: FM voice and noise, filter, drive, level and pan; post-fader sends feed delay and reverb.

Master, in order: dry sum plus delay and reverb returns; bitcrush; compressor; limiter; MASTER.

Reasons: crushing the summed mix gives tails and dry hits one shared lo-fi colour; the compressor after it reacts to the sound as it leaves; the limiter sits last as a fixed safety stage before MASTER. Delay and reverb run in parallel; feeding delay into reverb can come later as a single amount control.

### P7. Autosave

SAVE writes the project slot and stays the only commit. Autosave writes a working copy to a separate scratch area, never the project slot, and only when the transport is stopped, edits are unsaved and no control has moved for 5 seconds. It never runs during playback, because a flash erase can silence audio for 8 to 17 ms a sector [HW]. At power-on FizzBang reopens the scratch copy if it is newer than the saved project, with the unsaved marker lit; PROJECT offers REVERT. SETTINGS has AUTOSAVE ON or OFF, default ON. Erases use fm1-base's sliced erase, which keeps LEDs and audio running between 1 ms windows on the Puya part [HW] (untested on the UC25HQ80).

### P8. Default MIDI note map

Channel 10, following the General MIDI percussion map: track 1 note 36, track 2 note 38, track 3 note 39, track 4 note 42, track 5 note 46, track 6 note 45, track 7 note 50, track 8 note 37. Editable per track in SETTINGS. Clock in from USB or TRS (a setting); clock and transport out over USB only, sent from the 10 kHz tick for low jitter.

### P9. Repository layout

Adopt fm1-base's expected shape: `app/` holds `fm1.toml`, `app.h` and the UI; `base/` holds fm1-base; `engine/` stays at the root as pure C99. Details in `docs/PLATFORM.md`. This differs from the brief's section 5, which puts `fm1.toml` and `app.h` at the root.

### P10. fm1.toml

As listed in `docs/PLATFORM.md`: Bluetooth, WiFi and Link off; velocity on; USB audio input on (a computer records FizzBang); USB audio output off; companion and backup on; `id_prefix = "FM-1_47"` provisional. A SETTINGS switch, USB AUDIO FULL, sends the recording at full level instead of after MASTER, for golden-test recordings.

## Gaps and risks

**G1. No device build yet.** This workspace's network policy refuses JieLi's download host, so the pinned toolchain could not be fetched. The flash and RAM figures are fm1-base's October 2026 template measurement. Paul's one WSL2 build at the pinned commit settles them (`docs/PLATFORM.md`).

**G2. No browser build yet.** Installing Emscripten in this workspace was refused by the session's safety controls. The template's published emulator runs at https://charlesvestal.github.io/fm1-base/emu/ for a first try; Paul can build ours in WSL2 with emsdk 6.0.10.

**G3. The installer does not check the flash chip.** fm1-base's firmware keeps its store and data area RAM-only on an unknown part, but on a first install from stock firmware nothing reads the chip ID before writing. fm1-base removed the ID from its identity reply on 2026-11-06 because some installers failed with it [CODE], and felucca-bsp's loader checks the chip key, not the JEDEC ID. Proposal: (a) the install page will not proceed until the user confirms the chip ID read during the mandatory backup, and refuses anything but 856014 or B36014 (which backup tools display the ID is not yet confirmed: Phase 4 checks); (b) FizzBang raises an upstream request for a JEDEC check in felucca-bsp's loader before it erases. Both, until (b) lands.

**G4. Recovery board.** The wiki's Recovery page lists FM-1 Transporter (Seeed XIAO RP2040, recommended, or a Raspberry Pi Debug Probe), M-Unbricker (a second FM-1 as the key source), flipper-fm1-recovery and MvaveFM1Unbricker. I found no source for an ESP32-S3 "fm1-esp32-unbrick" board, and the pages read do not state "single bank" or "no debug header" in those words. They do say mask-ROM download mode is the recovery path [HW], and that a flat battery mid-update can leave no USB device until a USB_KEY dongle wakes it [HW] [?]. Proposal: name the XIAO RP2040 with FM-1 Transporter in section 15.

**G5. CPU headroom.** Scaling the wiki's measured voice and effects costs puts eight sounding voices plus a full master chain near 68 % of a block, against a 70 % target, and no one has published an FM operator's cost on the FM-1 [?]. Phase 1 designs for under 300 us a voice (budget file, CPU section). This is the main technical risk.

**G6. Unknowns to test on hardware.** UC25HQ80 erase and program times and erase suspend [?]; encoder detents (half or full quadrature cycle, by unit) [CODE]; the fast SPI clock on newer panels [?]; the true audio rate under 320 MHz [?].

**G7. Toolchain pins differ.** The wiki's Getting Started pins `jieli-linux-toolchains-20250324.1`; fm1-base's lock pins `20260730.1`. FizzBang follows fm1-base's lock.

## Decisions for Paul

**D1 to D8.** Approve or change P1 to P8.

**D9. Layout.** Approve P9, a change to brief section 5.

**D10. fastmath.h provenance.** fm1-base's `include/fastmath.h` describes itself as X0X's single-precision maths, now MPL-2.0 inside fm1-base. X0X is on the brief's do-not-copy list, but this file is platform maths with no drum content, shipped by the base the brief requires. Recommendation: use it, credited in `THIRD_PARTY.md`. The alternative is our own maths routines.

**D11. Commercial names outside FizzBang's own files.** Three items:
- fm1-base (8 lines) and felucca-bsp (9 lines) name commercial products in comments and tests, mostly hardware they were tested against. They sit in the pinned submodule, not in FizzBang's own files, and changing them would mean maintaining a fork. Recommendation: read "the repo" in the definition of done as FizzBang's own files.
- fm1-base's words generator appends a common list to each published words file, and that list includes a vendor-style shorthand for step locks. Our site would publish it. Options: ask upstream for a way to leave common words out, or filter the generated file in our build. Recommendation: filter now, ask upstream too.
- `docs/BRIEF.md` itself quotes forbidden model numbers and the trade-dress colour as examples. Recommendation: before the repository goes public, keep the brief outside it or reword those examples.

**D12. Name.** "FIZZ" by Quixotic7 is a released FM-1 firmware on The Firmware Hub. "FizzBang" sits close to it on the same hub. The full name check belongs to Phase 7, but a rename is cheaper now.

**D13. id_prefix.** `FM-1_47` is provisional; I found no registry of prefixes. Checking it against the hub before release is part of Phase 7.

**D14. Maximum delay time.** 1.0 s per side, sized from the provisional budget; confirm once G1 gives measured numbers.

## Next

Once Paul approves (or amends) the proposals: copy the template into `app/` with FizzBang's settings and move on to Phase 1: the engine with an offline WAV renderer and golden tests.
