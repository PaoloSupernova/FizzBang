# FizzBang

A free and open-source FM drum machine firmware for the M-VAVE FM-1 pocket synthesiser, with a browser emulator and web tools built from the same C code.

Status: Phase 5. The sound engine (`docs/ENGINE.md`), the sequencer (`docs/SEQUENCER.md`), the project format with its storage on the FM-1 (`docs/FORMAT.md`), the app's pages and controls (`docs/UI.md`), and the web site: the browser emulator with project files, WAV export and Web MIDI, the Projects and Backup pages, the install page's checklist and a draft manual (`docs/SITE.md`, `app/docs/MANUAL.md`); the Init kit and eight factory kits with demos (`docs/KITS.md`, sources in `kits/`). Tests: `docs/TESTING.md`. Nothing here installs on an FM-1 yet: the device build needs the JieLi toolchain, and Paul has no unit. Reports: `docs/PHASE0_REPORT.md` to `docs/PHASE5_REPORT.md`.

- Platform: [fm1-base](https://github.com/charlesvestal/fm1-base) (beta), pinned in `base/` (details in `docs/PLATFORM.md`).
- Licence: GPL-3.0-only for FizzBang's own code (`LICENSE`). fm1-base and felucca-bsp stay MPL-2.0. Third-party items: `THIRD_PARTY.md`.

Installing custom firmware on an FM-1 is at your own risk. FizzBang's install page lists the checks to make first, including a verified full flash backup and the flash chip's ID, and puts the stock firmware back.
