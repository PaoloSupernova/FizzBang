# The FizzBang project format

FizzBang keeps a project in one binary encoding everywhere: the `.fzb` file that the web tools load and save, the FM-1's store objects, and the autosave scratch. One set of code (`app/engine/format.c`) writes and reads all three, on the device, in the emulator and in the web project manager.

Version 1 is the current version (`FZB_FORMAT_VERSION`). All numbers are little-endian. All lengths are in bytes.

## What a project holds

| Part | Contents |
| --- | --- |
| Globals | name (15 characters: A to Z, 0 to 9, space, hyphen), tempo (30.0 to 300.0 BPM in tenths), swing (50 to 75 %), accent amount (0 to 127), track mutes, random seed |
| Master | the master effects' settings, one byte each |
| Song | up to 64 rows, each a pattern (1 to 16) and a repeat count (1 to 16); loop on or off |
| Kit | eight sounds, each with an 11-character name, its parameters (one byte each) and its 4 macros of 4 targets |
| Patterns | 16 patterns, each with a length (1 to 64 steps), a length and a swing for each track, 8 tracks of 64 steps, and up to 256 step locks |

## Sections

Every encoding is a run of sections. A section is a 4-byte header, then its payload:

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 1 | type |
| 1 | 1 | index (a track or a pattern number, from 0) |
| 2 | 2 | payload length |
| 4 | length | payload |

| Type | Name | Index | Payload |
| --- | --- | --- | --- |
| 1 | PROJECT | 0 | name (16, NUL padded), tempo x 10 (2), swing (1), accent (1), mutes (1, a bit a track), seed (4) |
| 2 | SOUND | track 0 to 7 | name (12, NUL padded), parameter count N (1), N parameters (1 each), macro target count M (1), M pairs of target parameter (1) and depth (1, signed) |
| 3 | PATTERN | pattern 0 to 15 | length (1), 8 track lengths (1 each, 0 = the pattern's), 8 track swings (1 each, 0 = the project's), then for each track a step count S (1) and S steps (4 each), then a lock count L (2) and L locks of track, step, parameter, value (1 each) |
| 4 | SONG | 0 | row count R (1), loop (1), R rows of pattern (1) and repeats (1) |
| 5 | MASTER | 0 | parameter count N (1), N parameters (1 each) |
| 6 | STAMP | 0 | save stamp (4): store objects only (see below) |

A sound's parameters and the master's go by their number in `app/engine/fzb_engine.h` (`FZB_P_*`, `FZB_M_*`). A number never changes its meaning. A new parameter takes the next number.

A track's steps run only to its last step that differs from the default step, so an empty track costs one byte. Steps past the count take the default.

### A step

Each step is 32 bits:

| Bits | Field | Range |
| --- | --- | --- |
| 0 | on | 0 or 1 |
| 1 | accent | 0 or 1 |
| 2 to 8 | velocity | 0 to 127 |
| 9 to 13 | micro-timing + 11 | -11 to +11 ticks (24 ticks a step) |
| 14 to 15 | ratchet count - 1 | 1 to 4 hits |
| 16 to 18 | ratchet rate | 1/2, 1/3, 1/4, 1/6, 1/8 of a step |
| 19 to 25 | probability | 0 to 100 % |
| 26 to 31 | step condition | 0 none, 1 FILL, 2 NOT FILL, 3 FIRST, 4 NOT FIRST, 5 to 39 A:B (A of every B, B from 2 to 8) |

The default step is off, velocity 100, no micro-timing, one hit, probability 100 %, no condition.

### Step locks

A lock is a track, a step, a sound parameter's number and a value. A pattern holds at most 256, and a step at most 16. They are stored sorted by track, step and parameter, one per parameter on a step.

## The .fzb file

A 16-byte header, then the sections (the body):

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 4 | magic "FZBP" |
| 4 | 2 | version |
| 6 | 2 | header size (16) |
| 8 | 4 | body length |
| 12 | 4 | CRC-32 of the body (zlib's) |

The body is PROJECT, MASTER, SONG, the eight SOUND sections, then the 16 PATTERN sections. An empty project takes 1,506 bytes; 16 patterns of 16 steps with 20 locks each take about 10 KB; the largest possible project (each step of each pattern set, 256 locks in each, a full song) takes 50,786 bytes. `FZB_FILE_MAX` (51,200) bounds a file.

## Store objects on the FM-1

fm1-base's store keeps objects of up to 3,840 bytes, each with its own CRC-32, and keeps the previous copy until a new one is whole. A project slot is 17 objects:

| Object | Contents | Largest |
| --- | --- | --- |
| project | header, PROJECT, MASTER, SONG, the eight SOUND sections, STAMP | 1,134 bytes |
| pattern 1 to 16 | header, one PATTERN section | 3,107 bytes |

An object's header is 4 bytes: 'F', 'Z', its kind (1 project, 2 pattern) and the format version.

The settings object (version 2, Phase 3) is 24 bytes; `docs/UI.md` lists what each setting does:

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 4 | 'F', 'Z', 'S', version (2) |
| 4 | 1 | the open slot, 0 to 2 |
| 5 | 1 | MIDI channel, 1 to 16 |
| 6 | 1 | clock in: 0 internal, 1 USB, 2 the TRS jack |
| 7 | 1 | clock out: 0 off, 1 on |
| 8 | 1 | notes out: 0 off, 1 on |
| 9 | 1 | key velocity: 0 soft, 1 normal, 2 hard, 3 fixed |
| 10 | 1 | screen brightness: 1 to 4 (25 % to 100 %) |
| 11 | 1 | autosave: 0 off, 1 on |
| 12 | 1 | live recording quantise: 0 off, 1 on |
| 13 | 1 | USB audio: 0 at MASTER, 1 full level |
| 14 | 2 | spare (0) |
| 16 | 8 | each track's MIDI note |

A version 1 object (Phase 2: the open slot alone) still gives its slot; the other settings take their defaults. Each field is forced into its range when read.

### Save stamps

Each save of a slot adds 1 to the slot's stamp and writes it in a STAMP section at the end of the project object. The loaders skip STAMP as a type they do not know; `fzb_object_stamp` reads it. A save writes the changed pattern objects first and the project object last, so the stamp only moves once the whole slot is written.

## The autosave scratch

The scratch holds one project outside the store: two copies of 11 sectors in `PLAT_XDATA1` (copy A from 0xE5000, copy B from 0xF0000). `app/engine/scratch.c` writes a copy, reads it all back and checks its CRC-32, then writes its 32-byte head, which makes it current; a power cut at any point leaves the other copy current. Bytes 0xF00 to 0xF07 of each sector stay erased, because fm1-base's update loader reads them as a possible update record there. A copy holds 44,936 bytes.

A scratch copy's data is a 12-byte prefix, then the .fzb body's sections:

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 3 | magic "FZW" |
| 3 | 1 | format version |
| 4 | 1 | kind: 1 autosave, 2 save |
| 5 | 1 | slot |
| 6 | 2 | spare (0) |
| 8 | 4 | stamp: an autosave's is its slot's stamp; a save's is the stamp it gives the slot |

How the FM-1 uses the slots and the scratch:

- **SAVE** writes the whole project to the scratch first (kind save, the new stamp), then each pattern object that changed, then the project object with the new stamp.
- **Autosave**: with unsaved changes, the sequencer stopped and 5 seconds without an edit, the project goes to the scratch (kind autosave, the slot's stamp). The slot keeps the last save.
- **At the start**, and when a slot opens: if the scratch holds a save for that slot whose stamp is one past the slot's, a power cut stopped that save, and the FM-1 finishes it from the scratch. If the scratch holds an autosave for that slot with the slot's own stamp, the unsaved work comes back, still marked unsaved.

The largest project does not fit the scratch (about 14 full patterns do). Then autosave pauses until the next SAVE, and SAVE still writes the slot, without its copy in the scratch first.

## Projects as files (Phase 4)

fm1-base's companion services (`base/docs/COMPANION.md`, `companion = true` in `app/fm1.toml`) show a computer three files, `project1.fzb` to `project3.fzb` (kind project, readable and writable, not deletable). `app/files.c` makes them.

**Reading** builds the .fzb as it goes from the slot's store objects, decoding nothing: the 16-byte header (the project object's format version, the body's length and CRC-32), the project object's sections up to its save stamp, and patterns 1 to 16, each pattern section's index set to its number. A pattern with no object, or one with no section, gives the empty pattern's 31 bytes, as `fzb_save_fzb` writes them (a first SAVE writes no object for a pattern that was and stayed empty). So a slot's file is byte for byte the .fzb of its last save. A slot never saved is an empty file. The sizes and CRCs are cached per slot until a save, an import or a restore changes it; a read while a save or an import writes that slot answers busy.

**Writing** goes through the autosave scratch, so a cut cable or a power cut never leaves half a project in a slot:

1. The begin gives the size: 16 + up to 44,924 bytes of sections (the scratch's 44,936 less its 12-byte prefix), so the largest projects cannot be sent. The open slot refuses while it has unsaved changes. The FM-1 refuses while it plays (busy), and an autosave under way gives way.
2. The header comes first and is checked (magic, a version from 1 to the current, the header's size, the body's length). The scratch gets a prefix of kind save, the target slot and the slot's stamp + 1. Each piece after it erases only the sectors it needs (`fzb_scratch_prepare`) and goes in. Each section's head is checked as it passes: a type this version knows, each pattern once and in range, each section small enough for its store object.
3. The commit checks the body's CRC-32 against the header's and that the last section ended with the file, then commits the scratch copy. Until then the slot and the scratch's old copy are as they were. A write with nothing new for 10 seconds is given up.
4. For the open slot, the project loads from the scratch as a LOAD would and saves each object a step a frame (SAVE, forced). For another slot, an import writes patterns 1 to 16 a frame each, from the file's sections as they are (an empty object for a pattern the file leaves out), and the project object with the stamp last. The open project stays open and playing.

A power cut after the commit changes nothing: at the next start, a save in the scratch for a slot that is not open, one past that slot's stamp, finishes as an import; one for the open slot finishes as the save it is. The open project's unsaved changes lose their autosave copy when a file takes the scratch, so the next autosave comes as soon as the panel is idle.

**Backup and restore** (`backup = true`, `base/docs/BACKUP.md`): the settings object and the 51 slot objects, all or nothing, as a `.fzbak` file (magic `FZBK`, version 1). A backup finishes a save or an import under way first; nothing is saved while it streams. After a restore, the settings and the open slot load again from the flash, and the scratch is cleaned, so no older autosave comes back over the restored project.

## Reading safely

No loader trusts its input. Each read is bounded by its section, and each section by the file. A section that runs past the end fails the load; a damaged CRC, a wrong magic or a newer version fails it too, and the loader leaves a fresh project, never half of one. A section of a type the reader does not know is skipped. A payload shorter than the reader expects leaves the rest at their defaults; a longer one has its extra bytes ignored. After every load, `fzb_project_sanitise` forces each field into its range and sorts and caps the locks.

The tests feed the loaders round trips of random projects, a damaged and a truncated copy of each, a later version's extra fields and sections, and a mutation fuzzer's output (`docs/TESTING.md`).

## Versions and migration

A change that only adds (a new parameter at the end, a new field at the end of a payload, a new section type) keeps the version: older readers ignore it and newer readers default it when it is missing. A change of meaning adds 1 to `FZB_FORMAT_VERSION` and adds a step to `migrate` in `format.c`, which takes a project read under one version's meaning to the next. A reader refuses a version newer than its own.

`tests/golden/reference_v1.fzb` is a version 1 file kept as written. Each later version must still load it into the same project (`format_test`).
