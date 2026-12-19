# FizzBang

A free and open-source FM drum machine firmware for the M-VAVE FM-1 pocket synthesiser, with a browser emulator and web tools built from the same C code.

Status: Phase 3. The sound engine (`docs/ENGINE.md`), the sequencer (`docs/SEQUENCER.md`), the project format with its storage on the FM-1 (`docs/FORMAT.md`) and the app's pages and controls (`docs/UI.md`), with an offline renderer and tests (`docs/TESTING.md`). The web site comes in Phase 4. Nothing here installs on an FM-1 yet. Reports: `docs/PHASE0_REPORT.md` to `docs/PHASE3_REPORT.md`.

- Platform: [fm1-base](https://github.com/charlesvestal/fm1-base) (beta), pinned in `base/` (details in `docs/PLATFORM.md`).
- Licence: GPL-3.0-only for FizzBang's own code (`LICENSE`). fm1-base and felucca-bsp stay MPL-2.0. Third-party items: `THIRD_PARTY.md`.

Installing custom firmware on an FM-1 is at your own risk. When FizzBang has a release, its install page will list the checks to make first, including a verified full flash backup.
