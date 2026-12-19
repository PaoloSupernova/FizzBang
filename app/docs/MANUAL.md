# FizzBang

FizzBang turns the M-VAVE FM-1 into an eight-track drum machine. Each track plays its own four-operator FM voice with
noise, a filter and drive, and the sequencer holds 16 patterns of up to 64 steps, with step locks, step conditions,
chance, ratchets and a song mode. A delay, a reverb, a compressor and a bitcrush sit on the master output. FizzBang
makes all of its sound from synthesis, with no samples, and it is free software under the GPL-3.0.

This manual is a draft. FizzBang comes with eight kits, each with a demo, and a plain Init kit to build from
(section 5).

![FizzBang's PATTERN page while it plays: eight tracks of 16 steps, the playhead framed in white, the pattern, tempo and swing at the foot](img/pattern.png "The PATTERN page")

---

## Contents

1. Try it, install it, go back
2. The panel
3. The screen
4. A first beat
5. The kits and demos
6. The pages
7. Saving
8. Projects on a computer
9. MIDI and audio
10. The emulator
11. Troubleshooting

---

## 1. Try it, install it, go back

### In the browser

The emulator on this site runs the same code as the FM-1, with sound. Play it with a mouse, a touch screen or your
computer's keyboard (section 10). Nothing you do there touches an FM-1.

### On an FM-1

Installing replaces the FM-1's firmware. You do it at your own risk: an install that fails can leave the FM-1 unable
to boot until you recover it, and FizzBang comes with no warranty. Before the first install on each FM-1:

1. Charge it, and keep it and the computer on until the installer says Done.
2. Use a USB cable that carries data, plugged straight into the computer.
3. Check that it runs M-VAVE's stock firmware V15 or V16, or a firmware built on fm1-base.
4. Make a full backup of its flash and check it. The FM-1 wiki's
   [Recovery](https://fm1-dev.github.io/wiki/Recovery.html) page names the tools: M-Flasher, MvaveFM1Unbricker's
   `backup`, or jl-uboot-tool's `read`. Read the whole 1 MiB twice; both files must be 1,048,576 bytes long with the
   same SHA-256. Keep a copy away from the computer too.
5. Note the flash chip's ID. jl-uboot-tool, and tools built on it, print it as they connect, on the line `ID: 0x…`
   under `Online device`. FizzBang knows two chips, `856014` and `B36014`, and the installer refuses any other.

Open the Install page in Chrome or Edge, connect the FM-1 and press Install. The browser asks once to allow MIDI with
SysEx: allow it. Before it writes anything, the page asks you to confirm each point above and to type the chip ID.

### Going back

The Install page's last section, "Back to the stock firmware", writes M-VAVE's own firmware back over the same cable.
Projects saved in FizzBang may not survive it, so back them up first (section 8). If an FM-1 no longer boots, hold
REC as you switch it on: FizzBang's base, fm1-base, opens the chip's download mode for the recovery tools. The
Recovery page lists each route, from a reinstall to a USB key dongle.

---

## 2. The panel

![The FM-1's knobs and buttons with FizzBang's use of each: MASTER is the volume; the other six knobs edit the page's fields; HOME, LFO, EDIT, ENV, FX, GLO, SEQ and ARP open pages; SAVE, PLAY, REC, SEL and the OCT buttons act](img/controls.svg "The knobs and buttons")

| Button | What it does |
| --- | --- |
| HOME | The PATTERN page. |
| LFO | The STEP page, for the step you last touched. FizzBang has no LFO; the screen names the page. |
| EDIT | The SOUND page; press again for FM, again for MACROS, again for SOUND. |
| ENV | The ENVELOPES page. |
| FX | The TRACK FX page; press again for MASTER FX. |
| GLO | The MIX page; press again for SETTINGS. |
| SEQ | Tap: the SONG page. Hold, and tap step keys to choose patterns: one queues the next pattern, more make a chain in the order you tap them. |
| ARP | The PROJECT page. FizzBang has no arpeggiator; the screen names the page. |
| SAVE | Saves the project. On the PROJECT page it runs the chosen action instead. |
| SEL | The shift. With a step key, accent on or off. With a track key, solo on or off. With PLAY, play from the top. Held while a step key is held, it clears that step's locks. Held while you turn TEMPO, it moves in steps of 0.1 BPM. |
| PLAY | Plays and stops. |
| REC | Arms live recording (section 4), and turns KEYS on. |
| OCT- and OCT+ | Move the selected track's view between steps 1 to 16, 17 to 32, 33 to 48 and 49 to 64. |

MASTER sets the volume. The other six knobs edit the page in view: SELECT, ALGORITHM and PRESETS take the first three
fields at the foot of the screen, KNOB1 to KNOB4 the last four. Where a page has sections, SELECT chooses the section.
A fast turn moves further on fields with a wide range.

![The 27 keys: 16 white keys are steps 1 to 16; black keys 1 to 8 are tracks 1 to 8; the last three black keys are MUTE, FILL and KEYS](img/keys.svg "The keys")

| Keys | What they do |
| --- | --- |
| White keys, F3 to G5 | Steps 1 to 16 of the view, on the selected track. Tap to turn a step on or off. |
| Black keys, F#3 to A#4 | Tracks 1 to 8: select a track. With KEYS on, they play it too, at the force you press. |
| C#5, MUTE | Hold it and press track keys to mute and unmute them. |
| D#5, FILL | Hold it for a fill: steps with the FILL condition play, steps with NOT FILL do not. |
| F#5, KEYS | Play mode on or off. Off also disarms REC. |

---

## 3. The screen

The screen has three parts.

- **The head**: the selected track's colour and number, the page's name, the tempo, the pattern playing (P1 to P16),
  the transport, and these marks: a red square while REC is armed, KEYS while play mode is on, and a small square while
  the project has changes not yet saved. After an action, a message takes the head for a moment.
- **The middle**: the page itself (section 6).
- **The foot**: the seven fields of the knobs, in the knobs' order. A field set by a step lock shows in amber.

Each track keeps its own colour: red, orange, yellow, lime, green, teal, sky blue and blue.

### The screen reader

FizzBang sends the screen's text to fm1-reader, a free screen reader for the FM-1 on a computer. It says a page as it
opens, a field and its value once a turn settles, and each message; its WHERE command reads the whole screen. The
screen's short forms come out in full: TRK LEN as "track length", for example.

---

## 4. A first beat

A new FM-1 opens a demo in each slot: press PLAY to hear the first. To program your own, open an empty project with
the Init kit: press ARP, turn SELECT to NEW, and press SAVE twice. After that:

1. Press HOME for the PATTERN page.
2. Press black key 1 to select track 1, and tap white keys 1, 5, 9 and 13.
3. Select track 2 and tap white keys 5 and 13. Select track 4 and tap all 16.
4. Press PLAY. Turn ALGORITHM to set the tempo.
5. Hold SEL and tap a step for an accent. Hold MUTE and press a track key to mute that track.

**Step locks.** Hold a step key and turn a knob on a sound page (SOUND, FM, ENVELOPES, TRACK FX or MIX): the change
applies to that step alone. The field turns amber, and the step stays on when you let go. A pattern holds 256 locks,
a step up to 16; the PATTERN and STEP pages count them.

**The STEP page.** LFO opens it on the step you last touched; there, a step key chooses the step and changes nothing.

| Field | What it sets |
| --- | --- |
| STEP | The step to edit. |
| CONDITION | When the step plays: NONE (always), FILL, NOT FILL, 1ST (the first pass only), NOT 1ST, or A:B, which plays on pass A of each B (2:4 plays on the second pass of each four). |
| CHANCE | The chance that the step plays, from 0 to 100 %. A new random draw comes with each pass; the project's seed makes the draws the same each time you press PLAY. |
| VELOCITY | How hard the step hits. |
| TIMING | Moves the step earlier or later, up to 11 ticks either way (a step is 24 ticks). |
| RATCHETS | Plays the step up to four times. |
| RATE | How far apart the ratchets fall: 1/2, 1/3, 1/4, 1/6 or 1/8 of a step. |

On the PATTERN page, a step with a chance below 100 % or a condition shows half filled, an accent shows a white bar,
and a step with locks shows a dot.

**Live recording.** Arm REC and press PLAY. Each track key you play goes into the pattern at its velocity. With QUANTISE
on (SETTINGS, KEYS) it lands on the nearest step; off, it keeps its timing too.

**Patterns and songs.** While a pattern plays, choosing another queues it for the end of the one playing. Hold SEQ and tap
step keys to chain patterns. The SONG page plays rows of patterns in order.

---

## 5. The kits and demos

| Kit | Style | Tempo | Its sounds, tracks 1 to 8 |
| --- | --- | --- | --- |
| INIT | a plain start | 120 | KICK, SNARE, CLAP, CLOSED HAT, OPEN HAT, LOW TOM, HIGH TOM, RIM |
| NEON SIGNAL | electro | 127 | SUB DROP, ZAP SNARE, STATIC CLAP, TICK HAT, SIZZLE HAT, LASER TOM, CHROME BELL, DATA ZAP |
| IRON FLOOR | techno | 132 | STEEL KICK, IRON SNARE, WIDE CLAP, PIN HAT, SHIMMER HAT, RUMBLE, ANVIL, STEEL RIDE |
| SUNDAY CELLAR | house | 124 | WARM KICK, SOFT SNARE, ROOM CLAP, SILK HAT, AIR HAT, LOW CONGA, HIGH CONGA, SHAKER |
| DUSTY CORNER | hip hop | 90 | THUMP, CRACK, SNAP, DUST HAT, OPEN DUST, LONG BOOM, WOOD BLOCK, SCRATCH |
| RUST FOUNDRY | industrial | 126 | HAMMER, SHEET METAL, STEAM, SPARK, GRINDER, CHAIN, IRON PIPE, SIREN |
| TIDAL BREAK | drum and bass | 174 | TIGHT KICK, RIFLE SNARE, GHOST SNARE, STEEL HAT, RIDE, SUB WAVE, TAMBOURINE, DUB STAB |
| SPLINTER CODE | IDM and glitch | 112 | PULSE KICK, GLASS SNARE, BLIP, CLICK, FIZZ, BUZZ, GRAIN, BENT BELL |
| NIGHT SHUFFLE | UK garage | 132 | ROUND KICK, SNAP SNARE, VELVET CLAP, SHUFFLE HAT, SPLASH HAT, BUMP BASS, STICK, ORGAN STAB |

Each kit keeps one layout: a kick on track 1, a snare on 2, a clap or a second snare on 3, a closed hat on 4, an open
hat or a ride on 5 (the hats cut each other off), something low on 6, something high on 7, and a rim, a percussion, a
stab or an effect on 8. A pattern made with one kit works under another, and the default MIDI notes fit each one.
Each sound's macros follow one plan: 1 pitch, 2 decay, 3 tone, 4 character (drive, noise, click or a send).

Each kit but the Init kit has a demo: two or three patterns and a song that loops, 17 to 25 seconds once
through. Each demo shows off a different part of the sequencer: polymeters in IDM and glitch, per-track swing in UK
garage, bass lines from step locks in hip hop and drum and bass.

- **A slot never saved** opens a demo: slot 1 NEON SIGNAL, slot 2 IRON FLOOR, slot 3 SUNDAY CELLAR. It stays a demo
  until you save over it.
- **LOAD DEMO** (PROJECT page) opens a kit's demo in the open slot, unsaved: SAVE keeps it there.
- **LOAD KIT** (PROJECT page) puts a kit's sounds and master effects under the patterns you have.
- **PRESET** (SOUND page) loads one sound into the selected track: the plain INIT sound first, and after it each kit's eight
  in the order above. A slow turn moves a sound at a time; a fast one skips ahead.

## 6. The pages

### PATTERN

![The PATTERN page](img/pattern.png "PATTERN")

All eight tracks, 16 steps at a time. White frames mark each track's playhead, which can differ when tracks have
lengths of their own. A muted track turns grey; a soloed one shows its number on grey.

| Field | Knob | What it sets |
| --- | --- | --- |
| PATTERN | SELECT | The pattern, 1 to 16 (queued while playing). |
| TEMPO | ALGORITHM | 30 to 300 BPM. |
| SWING | PRESETS | 50 to 75 %. |
| LENGTH | KNOB1 | The pattern's length, 1 to 64 steps. |
| TRK LEN | KNOB2 | The selected track's own length, or PATTERN. |
| TRK SWING | KNOB3 | The selected track's own swing, or PROJECT. |
| ACCENT | KNOB4 | How much an accent adds to the velocity. |

### STEP

![The STEP page](img/step.png "STEP")

The step's state, its 16-step view, and its locks with their values. Section 4 lists the fields.

### SOUND

![The SOUND page](img/sound.png "SOUND")

The selected track's sound: its name, its algorithm and its four macros.

| Field | Knob | What it sets |
| --- | --- | --- |
| TUNE | SELECT | The pitch, in semitones, shown as a note. |
| ALGO | ALGORITHM | How the four operators connect (the FM page draws it). |
| SOUND | PRESETS | Loads a sound from the library into the track: INIT and the kits' 72 (section 5). |
| MACRO 1 to 4 | KNOB1 to KNOB4 | The four macros (the MACROS page sets what each moves). |

### FM

![The FM page](img/fm.png "FM")

The algorithm drawn as four operators with their paths; the chosen operator shows white. SELECT chooses the operator.

| Field | What it sets |
| --- | --- |
| ALGO | Eight algorithms, from STACK (each operator modulating the next) to ADDITIVE (all four heard). |
| FEEDBK | Operator 1's feedback, from pure to noisy. |
| MODE | RATIO follows the track's pitch; FIXED holds a frequency of its own. |
| RATIO or FREQ | The operator's ratio to the pitch, or its frequency. |
| FINE | A fine offset. |
| LVL | The operator's level: how loud a carrier is, or how much a modulator bends the next. |

### MACROS

![The MACROS page](img/macros.png "MACROS")

A macro moves up to four parameters at once, each by a depth of its own. SELECT chooses the macro; SLOT chooses one of
its four targets, TARGET the parameter, DEPTH how far it moves; the last field turns the macro itself.

### ENVELOPES

![The ENVELOPES page](img/env.png "ENVELOPES")

SELECT chooses the envelope, and the page draws its shape.

| Envelope | Fields |
| --- | --- |
| AMP | ATTACK, HOLD, DECAY, AMP LVL, VEL SENS (how much the velocity changes the level) |
| PITCH | PENV AMT, PENV DEC, TUNE, FINE |
| NOISE | NOISE (its level), COLOUR, N ATTACK, N DECAY |
| FILTER | FENV AMT, FENV DEC, CUTOFF, RESO, FILTER |
| OP1 to OP4 | Each operator's ATTACK, HOLD, DECAY, LEVEL and VEL |

### TRACK FX

![The TRACK FX page](img/tfx.png "TRACK FX")

| Field | What it sets |
| --- | --- |
| FILTER | OFF, LP, HP or BP (low pass, high pass, band pass). |
| CUTOFF, RESO | The filter's frequency and resonance; the page draws the response. |
| DRV TYPE | SOFT, HARD, FOLD or DECIMATE. |
| DRIVE | How hard the drive works. |
| DELAY, REVERB | The track's sends to the master delay and reverb. |

### MIX

![The MIX page](img/mix.png "MIX")

Eight channel strips: level, pan, a light while the track sounds, and M or S for muted or soloed. TRACK selects a
track; LEVEL, PAN, DELAY, REVERB, CHOKE and MUTE act on it. Tracks in the same CHOKE group (1 to 4) cut each other off,
as an open hat stops when the closed hat plays.

### MASTER FX

![The MASTER FX page](img/mfx.png "MASTER FX")

SELECT chooses the effect; the page shows all four and the compressor's gain reduction.

| Effect | Fields |
| --- | --- |
| DELAY | SYNC (to the tempo or free), DIV or TIME, FEEDBK, TONE, PINGPONG, DLY LVL |
| REVERB | SIZE, DAMPING, PREDELAY, REV LVL |
| COMPRESSOR | AMOUNT, ATTACK, RELEASE, MAKEUP |
| BITCRUSH | RATE, BITS, MIX |

### SONG

![The SONG page](img/song.png "SONG")

A song is up to 64 rows, each a pattern and a number of repeats. ROW chooses a row, PATTERN and REPEATS set it (a step
key sets the pattern too), LENGTH sets the rows in use, LOOP sets whether the song plays again from its top, and PLAY
chooses what the PLAY button plays: the pattern or the song.

### PROJECT

![The PROJECT page](img/project.png "PROJECT")

The project's name, its slot, whether it is saved, and the clipboard. ACTION chooses an action and SAVE runs it;
an action that changes or replaces work asks for a second press of SAVE within 4 seconds. POSITION and LETTER edit
the name.

| Action | What SAVE does | Second press |
| --- | --- | --- |
| SAVE | Saves the project to its slot. | No |
| SAVE AS | Saves the whole project to the chosen slot, which becomes the open one. | When the slot is another |
| LOAD | Opens the chosen slot. | With unsaved changes (they go) |
| NEW | An empty project with the Init kit in the open slot, unsaved. | Yes |
| LOAD KIT | The chosen kit's sounds and master effects; the patterns stay. | Yes |
| LOAD DEMO | The chosen kit's demo in the open slot, unsaved. | Yes |
| REVERT | The slot's last save; unsaved changes go. | With unsaved changes |
| COPY PATTERN, COPY TRACK, COPY SOUND | Copies to the clipboard. | No |
| PASTE PATTERN, PASTE TRACK, PASTE SOUND | Pastes onto the pattern playing or the selected track. | Yes |
| CLEAR PATTERN, CLEAR TRACK | Empties them. | Yes |

### SETTINGS

![The SETTINGS page](img/settings.png "SETTINGS")

Settings save themselves two seconds after your last change.

| Group | Setting | Values | Default |
| --- | --- | --- | --- |
| MIDI | CHANNEL | 1 to 16 | 10 |
| | CLOCK IN | INTERNAL, USB, MIDI IN (the TRS jack) | INTERNAL |
| | CLOCK OUT | ON, OFF (clock and transport over USB) | ON |
| | NOTES OUT | ON, OFF (the sequencer's notes and the keys' over USB) | ON |
| KEYS | VELOCITY | SOFT, NORMAL, HARD, FIXED | NORMAL |
| | QUANTISE | ON, OFF (live recording) | ON |
| NOTES 1-4, NOTES 5-8 | each track's MIDI note | 0 to 127 | 36, 38, 39, 42, 46, 45, 50, 37 |
| DEVICE | BRIGHTNESS | 25, 50, 75, 100 % | 100 % |
| | AUTOSAVE | ON, OFF | ON |
| | USB AUDIO | AT MASTER, FULL | AT MASTER |

---

## 7. Saving

FizzBang keeps three projects, one in each slot. The open project lives in memory; SAVE writes it to its slot, and
the SAVE button stays lit while changes wait to be saved. A slot never saved opens a demo (section 5).

**Autosave.** With AUTOSAVE on, five seconds after your last change, and only while the sequencer is stopped,
FizzBang copies the open project to a scratch area of the flash. The slot keeps its last save. If the power fails,
the next power-on brings the unsaved work back, still marked unsaved: SAVE keeps it, REVERT drops it.

**Power cuts.** A save copies the whole project to the scratch area before it writes the slot. If the power fails
halfway, the next power-on finishes the save, and the head says SAVE FINISHED.

---

## 8. Projects on a computer

Each slot's last save is a file, `project1.fzb` to `project3.fzb`. The site's **Projects** page connects to an FM-1
running FizzBang over USB, in Chrome or Edge, and lists them: download one to keep it, replace one with a file, or
back up all three into one zip and put them back from it. It reaches the emulator too, in another tab of the same
browser, so a project moves between the emulator and an FM-1 through the computer.

- The FM-1 takes a file while the sequencer is stopped. A file sent to the open slot opens straight away and saves
  there; it waits while the open project has unsaved changes, so save or revert first.
- A file sent to another slot goes in a step at a time while you play on. The head says PROJECT 2 RECEIVED, for
  example. A power cut on the way changes nothing: the next power-on finishes it.
- A file holds at most 44,940 bytes, which the scratch area sets: about 14 patterns full of locks. FizzBang refuses
  a bigger one before any of it is sent.

The site's **Backup** page saves all FizzBang keeps, the three projects and the settings, to one `.fzbak`
file, and puts it all back. A restore replaces all of it, so the FM-1 asks first on its screen.

---

## 9. MIDI and audio

FizzBang sends and receives MIDI over USB, and receives clock on the TRS MIDI input.

- **Notes.** Each track plays and sends its note (SETTINGS, NOTES) on the MIDI channel (default 10). Notes coming in
  on that channel play the tracks.
- **Clock out.** With CLOCK OUT on, FizzBang sends clock, Start and Stop over USB while it plays from its own clock.
- **Clock in.** With CLOCK IN on USB or MIDI IN, the sequencer follows that port's clock, Start, Stop and Continue,
  and sends no clock of its own.
- **Audio.** The FM-1 records into a computer as a USB audio input. USB AUDIO: AT MASTER follows the MASTER knob;
  FULL sends it at full level whatever MASTER says.

---

## 10. The emulator

The emulator runs FizzBang in the browser. Press Switch on, and play it with the mouse, a touch screen or the
keyboard. It keeps what you save in this browser.

| Key | On FizzBang |
| --- | --- |
| Q W E R T Y U I | Step keys 1 to 8 |
| A S D F G H J K | Step keys 9 to 16 |
| 1 to 8 | Tracks 1 to 8 |
| 9 | MUTE (hold it with a track) |
| 0 | FILL (hold) |
| Minus | KEYS |
| P | PLAY |
| O | REC |
| Escape | HOME |
| Z, X | OCT down, OCT up |
| Up, Down | Turn the SELECT knob |

Click the panel first, or move to it with Tab, and leave Keyboard shortcuts ticked. Tab reaches each knob, button
and key; the arrow keys turn a knob.

Below the panel:

- **Save project as .fzb** and **Open a .fzb project** move the open project in and out as a file. An opened file
  replaces the open project, unsaved; press SAVE to keep it in the slot.
- **Export WAV** records the pattern (once, twice or four times) or the song as a 24-bit stereo WAV at 44,100 Hz,
  with two seconds after the music for the delay and reverb. It renders apart from the sound you hear, so the
  emulator plays on.
- **MIDI ports** connects the emulator to the computer's MIDI: what comes in plays it as through its USB port,
  clock included, and what it sends goes out.

---

## 11. Troubleshooting

| Problem | What to do |
| --- | --- |
| The Projects page says busy | Stop the sequencer. While a save runs, wait a moment and try again. |
| A file will not go to the open slot | The open project has unsaved changes: press SAVE, or REVERT on the PROJECT page. |
| The installer refuses the chip ID | FizzBang knows only the chips 856014 and B36014. Ask on the issue page before going further. |
| The FM-1 does not boot after an install | Hold REC as you switch it on, and follow the Recovery page. |
| No MIDI in the emulator | Press MIDI ports and allow MIDI in the browser's prompt. |
| No sound in the emulator | Press Switch on; check Mute and the MASTER knob. |

Report problems on [FizzBang's issue page](https://github.com/PaoloSupernova/fizzbang/issues). The emulator's Copy
session button copies what you played, which helps to reproduce a fault.

M-VAVE and FM-1 are trademarks of their owners. FizzBang is not affiliated with M-VAVE.
