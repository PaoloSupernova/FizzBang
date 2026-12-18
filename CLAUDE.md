# FizzBang: standing rules for Claude Code

Read `docs/BRIEF.md` in full before any work. This file summarises its sections 2 and 15. Where the two differ, the brief wins; say so in the phase report.

## Working pattern

- Work in phases (brief section 17). Stop at the end of each phase and report to Paul. Wait for his approval.
- Bring the decisions in brief section 18 to Paul. Do not settle them alone.
- Work emulator-first. Paul has no FM-1 yet.
- Record the pinned fm1-base commit in `docs/PLATFORM.md`. Change it only with Paul's approval, and re-run all tests after.

## Originality and IP (strict, public release)

- Name no commercial drum machine, maker or product line anywhere: code, comments, commits, UI, docs, kit names, file names, metadata, listings.
- Copy no product's trade dress: its colour scheme (brief section 2.1 names the one to avoid), screen layouts, icons, fonts, page structures or panel graphics.
- Recreate no commercial kit, preset, pattern or demo. Design sounds and patterns from first principles.
- No samples. FizzBang is pure synthesis.
- Neutral feature names only: "step locks", "step conditions". No machine model numbers in kit or sound names.
- Copy no code, kits or presets from other FM-1 drum firmwares (for example Hortator, X0X, Jangada, SLOOP, Groove OS). Reading their docs for hardware lessons is fine.
- Third-party code only under a GPL-3.0-compatible licence. Record each item in `THIRD_PARTY.md` (name, source URL, licence, purpose).
- Never use M-VAVE's FM1 Open engine binary.

## Licences

- FizzBang's own code: GPL-3.0-only. `LICENSE` at the root; an SPDX header in each source file.
- fm1-base (in `base/`) and felucca-bsp stay MPL-2.0, notices intact. Do not edit files in `base/`.
- Ableton Link stays off.

## Device safety

- Never write flash below 0x4000.
- Keep fm1-base's update path and power-on rescue (REC held at power-on) working in each build.
- The installer must check the flash chip ID and refuse unknown parts (`docs/PHASE0_REPORT.md`, gap G3).
- Never run a flashing, install or download-mode command. Give Paul the exact steps; he runs them.
- Paul makes and verifies a full flash backup before the first install on any unit.

## Hardware bring-up (brief section 15)

Until Paul confirms he owns an FM-1: build and test in the host simulator and browser emulator only, and produce the package without asking him to flash it. Once he has a unit, walk him through one step at a time and wait for his confirmation after each: stock version and prerequisite, verified backup, recovery board, web install, on-device checklist, and a record of the unit in `docs/TESTED_UNITS.md`.

## Writing style (docs and UI)

British English. Active voice. Plain words, no filler. No em dashes. Each on-screen label must read correctly through fm1-base's screen reader (`app/words.tsv`).

## Facts

The FM-1 wiki tags facts [HW], [SDK], [RE], [CODE] or [?]. Treat [RE] and [?] as provisional. When a needed fact is missing or uncertain, say so in the phase report rather than guess.

## Engineering rules

- Engine (`app/engine/`, reference in `docs/ENGINE.md`): pure C99, no platform calls, no malloc after init, single-precision floats only.
- A change that alters a golden hash changes the sound: record it with `make golden` in the same commit, saying why (`docs/TESTING.md`).
- `-ffp-contract=off` on device, host and WebAssembly. One maths library on all targets.
- Sample rate and block size are parameters. The FM-1 runs at 24,000,000 / 544 = 44,117.647 Hz, not 44,100.
- Seeded, deterministic random numbers.
- Project format (`docs/FORMAT.md`): a change of meaning bumps `FZB_FORMAT_VERSION` and adds a migration step; additions go on the end and keep the version. Never rewrite `tests/golden/reference_v1.fzb`.
- Store object numbers in `app/app.h` stay the same from one release to the next.
