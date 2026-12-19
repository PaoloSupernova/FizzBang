# The site

FizzBang's site lives at https://paolosupernova.github.io/fizzbang/ once the release workflow publishes it (Phase 7). For now, `make site` builds a preview in `build/site`, and `python3 -m http.server -d build/site 8000` serves it.

| Page | Made from | What it does |
| --- | --- | --- |
| Front page | `app/site/landing.md` | What FizzBang is, the screen, links to each page |
| Emulator (`emu/`) | fm1-base's emulator, FizzBang's parts in `app/web/emu/` | FizzBang in the browser, with sound: mouse, touch, keyboard shortcuts (listed on the page), Web MIDI in and out with clock, save and open `.fzb` projects, WAV export of the pattern (1, 2 or 4 passes) or the song |
| Projects (`companion/`) | fm1-base's companion page | An FM-1 over Web MIDI (SysEx), or the emulator in another tab: list, download and replace `project1.fzb` to `project3.fzb`, back them all up into a zip and put them back |
| Backup (`backup/`) | fm1-base's backup page | All FizzBang keeps, the three projects and the settings, to one `.fzbak` file and back |
| Install (`install/`) | fm1-base's installer, FizzBang's checklist in `app/web/install_app.js` | Chrome and Edge; the checklist, the install, and the way back to the stock firmware |
| Manual (`manual/`) | `app/docs/MANUAL.md`, its pictures in `app/docs/img` | The panel, each page, saving, projects on a computer, MIDI, the emulator |

`tools/site.py OUT` builds the preview. `tools/site.py OUT PACKAGE VERSION` builds the release site through fm1-base's `tools/make_site.py`, from a release package that only the JieLi toolchain makes (`./build.sh --release VERSION`).

## The install checklist

fm1-base's install page asks first for a backup of the firmware's saved data. FizzBang's `before()` step shows its own checklist next, and nothing is written until each line is ticked:

- the FM-1 charged, it and the computer on until the page says Done;
- a USB cable that carries data, plugged straight into the computer;
- M-VAVE's stock firmware V15 or V16, or a firmware built on fm1-base;
- a full backup of the flash: the whole 1 MiB read twice, both files 1,048,576 bytes with the same SHA-256, a copy away from the computer (M-Flasher, MvaveFM1Unbricker's `backup`, jl-uboot-tool's `read`, as the FM-1 wiki's Recovery page describes);
- how to go back: the install page's stock section, or the Recovery page.

It also asks for the flash chip's ID, as the backup tool showed it, and refuses any ID but `856014` and `B36014`. This is the approved answer to gap G3 (`docs/PHASE0_REPORT.md`): nothing on the FM-1 reads the chip's ID before a first install writes, so the person reads it during the backup. The wording explains that the page is free software with no warranty, installed at the person's own risk, and that a failed install can need the recovery tools.

Where the ID comes from is provisional ([?] in the wiki's terms). jl-uboot-tool's source prints `ID: 0x%06x` under `Online device` when it connects, and its README's example shows `0x856014`, the FM-1's Puya part, so this is most likely the JEDEC ID. Nobody has confirmed it on an FM-1 yet, and the other backup tools may not show it. Paul checks it on his first unit (Phase 6). If the tools show nothing, the checklist's last line sends the person to the issue page, and the open question goes to fm1-base: a chip-ID check in its installer or its update loader would replace the typed ID.

## Words for the screen reader

The site publishes `words/<id>.json`, the screen reader's words, which `./build.sh` writes into `app/web/words/`. fm1-base's generator adds a common list to each file, and that list holds a vendor-style shorthand that FizzBang's rules keep out (`docs/PHASE0_REPORT.md` D11). The file's name is a fingerprint of its content, so filtering it after the build would break the link from the firmware. The preview site carries the file only on this computer; before the first publication (Phase 7), either fm1-base gains a way to leave common words out, or FizzBang's build writes its own words file before it compiles. `app/web/words/` stays out of git for now.
