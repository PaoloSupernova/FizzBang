# RAM and flash budget

Status: provisional. The device figures below come from fm1-base's own measurement of its template (fm1-base README, October 2026), not from a FizzBang build at the pinned commit: no device build has run yet (gap G1 in `docs/PHASE0_REPORT.md`). Since Phase 1, `./build.sh` builds FizzBang itself, so one WSL2 build by Paul gives FizzBang's own numbers in `app/build/sizes.json` (commands in `docs/PLATFORM.md`). Lines marked "est." are estimates; lines marked "Phase 1" or "Phase 2" are actual sizes, counted on the host.

## Flash (1 MiB SPI NOR, 4 KiB sectors, default app end 0x93000)

| Range | Size | Use | FizzBang |
| --- | --- | --- | --- |
| 0x00000 to 0x03FFF | 16 KiB | boot area: bootloader, chip key | never written |
| 0x04000 to 0x92FFF | 572 KiB | app area; `app.bin` may be 581,564 B | firmware |
| 0x93000 to 0x96FFF | 16 KiB (4 sectors) | `PLAT_XDATA0` | spare |
| 0x97000 to 0xDBFFF | 276 KiB (69 sectors) | data area | project pool: 3 slots of 17 objects (Phase 2) |
| 0xDC000 to 0xDDFFF | 8 KiB | data area | panel calibration (`OBJ_PANEL`, the platform's) |
| 0xDE000 to 0xDFFFF | 8 KiB | data area | spare (the template's Bluetooth pair; FizzBang has none) |
| 0xE0000 to 0xE4FFF | 20 KiB | update staging; last sector holds debug stats | never written by FizzBang |
| 0xE5000 to 0xFAFFF | 88 KiB (22 sectors) | `PLAT_XDATA1` | autosave scratch: copy A from 0xE5000, copy B from 0xF0000 (Phase 2) |
| 0xFB000 to 0xFBFFF | 4 KiB | `PLAT_XDATA1` | spare |
| 0xFC000 to 0xFDFFF | 8 KiB | settings pair (as the template) | settings: the open slot (Phase 2) |
| 0xFE000 to 0xFEFFF | 4 KiB | spare | none |
| 0xFF000 to 0xFFFFF | 4 KiB | `key_mac` | never written |

Firmware size: fm1-base's template without a radio measured 77 KB of flash. FizzBang adds the engine, UI, fonts it needs and the factory kits. That leaves about 500 KB of the app slot for them, ample on paper; the first device build confirms it. The factory kits take about 17 KB of constant data (Phase 5, `app/engine/fzb_kits_data.h`, measured on the host; a little less with the FM-1's 32-bit pointers).

### Store objects (fm1-base pool, one 4 KiB sector per copy, payload up to 3,840 B)

| Object | Contents | Largest (Phase 2) |
| --- | --- | --- |
| Pattern | header, then a PATTERN section: each track's steps up to its last non-default one, 4 B each; up to 256 step locks, 4 B each | 3,107 B |
| Project | header, globals, master, song (64 rows), the eight sounds, the save stamp | 1,134 B |
| Settings | 'F', 'Z', 'S', version, the open slot | 8 B (MIDI and clock settings join it in Phase 3) |

A step packs into 32 bits: on 1, accent 1, velocity 7, micro-timing 5, ratchet count 2, ratchet rate 3, probability 7, step condition 6 (`docs/FORMAT.md`). The largest pattern object leaves 733 B of its 3,840 free for later format versions.

### Slot options for the 69-sector pool

A project costs one object per pattern plus one. Spare sectors let a full-project save keep each previous copy (the pool's copy-on-write).

| Option | Objects | Spare sectors | Full save keeps all previous copies |
| --- | --- | --- | --- |
| 3 projects x 16 patterns (recommended) | 51 | 18 | yes (needs 17) |
| 4 projects x 12 patterns | 52 | 17 | yes (needs 13) |
| 6 projects x 8 patterns | 54 | 15 | yes (needs 9) |
| 4 projects x 16 patterns | 68 | 1 | no; saves still safe, fewer old copies kept |

Songs: 64 rows, each a pattern and a repeat count (1 to 16). The web project manager stores any number of `.fzb` projects on a computer.

Phase 2 uses the recommended 3 x 16. Measured with fm1-base's own store code (`tests/store_test.c`): three full slots leave 18 free sectors, and each whole-slot save, 200 in a row, found room for all 17 objects, so it kept each object's previous copy. fm1-base's build check (`store_errors` in `base/tools/build.py`) passes on `app/app.h`'s layout when run on the host.

### Autosave scratch (XDATA1)

Two copies of 11 sectors hold the open project. The update loader treats bytes 0xF00 to 0xF07 of each XDATA1 sector as a possible update record, and fm1-base's `plat_file_*` does not avoid them, so FizzBang's own scratch writer (`app/engine/scratch.c`) leaves those 8 bytes erased in each sector. With its 32-byte head in the first sector, a copy holds 4,056 + 10 x 4,088 = 44,936 B (Phase 2).

The scratch uses the compact encoding of the format: each track's steps only up to its last non-default one, and only the locks in use. A project of 16 sixteen-step patterns with 20 locks each needs about 10 KB. The worst case (16 patterns of 64 steps, each with 256 locks) needs 50,782 B and does not fit; about 14 such patterns do. In that case autosave pauses and the screen says AUTOSAVE PAUSED until the next SAVE; nothing is lost, since the slot still holds the last save. `docs/FORMAT.md` describes how SAVE also uses the scratch to finish a save that a power cut stopped.

## RAM

| Region | Budget | Template without radio | FizzBang (est.) |
| --- | --- | --- | --- |
| `.data` + `.bss` | 96 KB | 27 KB | about 50 KB |
| pool (`PLAT_POOL`) | 336 KB | 68 KB | about 292 KiB (plan below) |
| RAM code (`PLAT_RAM_CODE`, `.app_ram`) | 32 KiB | not stated | hot audio path, size to measure |

`ram_layout = "packed"` merges RAM code, `.data`, `.bss` and pool into one 464 KB budget, if the split above proves too tight.

### Pool plan (est.)

| Item | Bytes |
| --- | --- |
| Drawing strip, 240 x 48 RGB565 (`APP_CANVAS_PX`; the template's 240 x 144 strip is 69,120 B) | 23,040 |
| Open project: 16 patterns and the project object (Phase 2: `fzb_project_t`) | 50,536 |
| Clipboard: a pattern and a sound (Phase 3; no undo) | 3,208 |
| Reverb: eight lines and two diffusers (15,638 int16 samples), 100 ms mono pre-delay (Phase 1) | 40,102 |
| Delay: stereo int16, 1.0 s per side (Phase 1) | 176,480 |
| Total | 293,366 (286.5 KiB): Phase 4 adds nothing here; an import builds each object in the data layer's object buffer |

That leaves about 38 to 46 KB of the 336 KB pool for fm1-base's other pool buffers and a reserve. Maximum delay time follows the measured budget: each 0.1 s of stereo delay costs 17,647 B. If the measured pool is tighter, the delay shortens first.

### `.data` and `.bss` plan (est.)

Platform 27 KB; the engine's state 11,512 B (Phase 1: eight voices, the effects, a 64-hit queue); the sine table 4,100 B (Phase 1); the sequencer 1,880 B and the data layer's object buffer 3,840 B and state 224 B (Phase 2); the UI's state 204 B, the settings 24 B and the timed MIDI queue 560 B (Phase 3); the project files' state 196 B (Phase 4: each slot's parts, size and CRC-32, and a write under way); MIDI and misc 1 KB. About 50 KB of the 96 KB. The browser emulator's own buffers (`app/web.c`: a .fzb, an offline engine's memory and state) exist in the WebAssembly only. A restore borrows the data layer's object buffer, as `APP_BACKUP_BUF` asks.

## CPU (for Phase 6; recorded now because it bounds the design)

A 256-frame block lasts 256 / 44,117.647 = 5.803 ms. The brief's target is a peak of 70 % (4.06 ms) under the worst-case stress pattern.

Measured references from the wiki's Performance page, all one unit at 360 MHz [HW]:

- A float VA voice with a 2-pole state-variable filter: about 360 us a block (6.2 %).
- One firmware's final mix (echoes, reverb, master): 1.0 to 1.1 ms from SRAM (about 18 %).
- Moving a hot path from flash to SRAM cut peaks by 6 to 35 %.

No one has published the cost of an FM operator on the FM-1 [?]. Phase 1 adds a modelled figure: llvm-mca on a Cortex-M7 model (a stand-in in-order core with a single-precision FPU, not the FM-1's pi32v2) puts each operator's loop at 56 to 70 cycles a frame and a whole voice with noise at about 375, which would be about 270 us a block at 360 MHz. Treat it as a pointer only. Scaling the VA voice to eight tracks gives 2.88 ms, and adding a similar master chain gives about 3.93 ms: 68 % with all eight voices sounding. That sits 2 points under the target. Phase 1 therefore designs for a voice cost under 300 us: control-rate envelopes and coefficients once each 32 frames, a 1,024-point sine table with linear interpolation, voices that cost almost nothing once silent, and the audio path in `PLAT_RAM_CODE`. The second core stays a fallback, through fm1-base's `plat_cpu2_*` path, only if device measurements demand it.
