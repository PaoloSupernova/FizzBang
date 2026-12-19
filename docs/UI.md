# The FizzBang app: controls, pages, lights and the screen reader

This is the reference for the app as Phase 3 built it (`app/fields.c`, `app/draw.c`, `app/ui.c`), after the button and key map approved in Phase 0 (P2, P3, P4). The user manual in Phase 4 grows from it.

## Buttons

| Button | What it does |
| --- | --- |
| HOME | PATTERN page |
| EDIT | SOUND page; again for FM, again for MACROS, again back to SOUND |
| ENV | ENVELOPES page |
| LFO | STEP page: the step last touched |
| FX | TRACK FX page; again for MASTER FX |
| GLO | MIX page; again for SETTINGS |
| SEQ | a tap: SONG page. Held: tap step keys to choose patterns; one makes the next pattern, several make a chain, in the order tapped |
| ARP | PROJECT page |
| SAVE | saves the project. On the PROJECT page it runs the chosen action instead; actions that change or replace work ask for a second press within 4 seconds |
| SEL | shift: with a step key, accent on or off; with a track key, solo on or off; with PLAY, play from the top; while a step key is held, clears that step's locks; while turning TEMPO, 0.1 BPM steps |
| PLAY | play and stop; on the SONG page's PLAY setting, the song instead of the pattern |
| REC | arms live recording; arming also turns KEYS on |
| OCT- and OCT+ | the selected track's previous and next 16-step page (steps 1 to 16, 17 to 32, 33 to 48, 49 to 64) |

FizzBang has no LFO or arpeggiator, so two printed labels do not match their pages; the screen names each page, and the screen reader says it.

## Keys

| Keys | What they do |
| --- | --- |
| 16 white keys, F3 to G5 | step keys: steps 1 to 16 of the page in view, on the selected track |
| 8 black keys, F#3 to A#4 | track keys: select tracks 1 to 8; with KEYS on, they also play their track at the key's velocity |
| C#5 | MUTE: held, track keys mute and unmute, and the track lights show which play |
| D#5 | FILL: held, the FILL step condition plays and NOT FILL does not |
| F#5 | KEYS: play mode on or off (off also disarms REC) |

Step keys:

- A tap on an empty step turns it on. A tap on a step that is on turns it off.
- **Step locks**: hold a step key and turn an encoder that edits a sound parameter. The turn sets that parameter for that step alone; the encoder cells turn amber where a lock is set. The step stays on when released. Each pattern holds 256 locks and each step 16; the PATTERN and STEP pages show the count.
- On the STEP page, a step key chooses the step to edit and changes nothing.
- On the SONG page, a step key sets the chosen row's pattern.

Live recording: with REC armed and the sequencer playing, each track key played goes into the pattern at its velocity, on the nearer step, with the distance kept as micro-timing unless QUANTISE is on (SETTINGS, KEYS).

## Encoders and pages

Each page gives the seven encoders a parameter each, shown at the foot of the screen in their 3 + 4 arrangement: SELECT, ALGO and PRESET on the first row, K1 to K4 on the second. Where a page has sections, SELECT chooses the section and the others edit it. Edits apply to the selected track. Fast turns move further on parameters with a wide range.

| Page | SELECT | ALGO | PRESET | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| PATTERN | pattern (queued while playing) | tempo | swing | pattern length | track length | track swing | accent amount |
| STEP | step | condition | chance | velocity | timing | ratchets | ratchet rate |
| SOUND | tune | algorithm | sound library | macro 1 | macro 2 | macro 3 | macro 4 |
| FM | operator 1 to 4 | algorithm | feedback | mode (ratio or fixed) | ratio or frequency | fine | level |
| MACROS | macro 1 to 4 | target slot | target | depth | the macro's value | | |
| ENVELOPES | amp, pitch, noise, filter, operator 1 to 4 | the chosen envelope's attack, hold, decay, amount and the related level or setting | | | | | |
| TRACK FX | filter type | cutoff | resonance | drive type | drive | delay send | reverb send |
| MIX | track | level | pan | delay send | reverb send | choke group | mute |
| MASTER FX | delay, reverb, compressor, bitcrush | the chosen effect's settings | | | | | |
| SONG | row | the row's pattern | its repeats | song length | loop | PLAY plays the pattern or the song | |
| PROJECT | action | slot | | name: position | name: letter | | |
| SETTINGS | MIDI, KEYS, NOTES 1-4, NOTES 5-8, DEVICE | the group's settings | | | | | |

The main area of each page:

- **PATTERN**: all 8 tracks of the 16 steps in view. A step that is on is filled in its track's colour; half filled when a chance below 100 % or a condition may skip it; a white bar for an accent; a dot for its locks. White frames mark the playhead on each track, which may differ with per-track lengths. A muted track shows grey; a soloed one has a grey label background.
- **STEP**: the step's state, its 16-step page, and its locks with their values.
- **SOUND**: the sound's name, its algorithm, and the four macros with how many targets each has.
- **FM**: the algorithm drawn as four operators, with each modulation path and the carriers' path to the output; the chosen operator is white.
- **MACROS**: the chosen macro's four target slots: parameter and depth.
- **ENVELOPES**: the chosen envelope's shape.
- **TRACK FX**: the filter's response, the drive and the two sends.
- **MIX**: eight channel strips: level, pan, a light while the track sounds, and M for muted or S for solo.
- **MASTER FX**: the four effects' main settings and the compressor's gain reduction.
- **SONG**: the rows, with the one playing marked.
- **PROJECT**: the name with the letter under change underlined, the slot, saved or unsaved, the clipboard, and the actions.
- **SETTINGS**: the groups, and the chosen group's settings.

The PRESET encoder on the SOUND page browses the sound library: each detent loads the next entry into the selected track, and a fast turn skips ahead (the encoders' speed-up). The library holds the plain INIT sound and the 72 sounds of the nine kits, kit by kit, the Init kit's first (`docs/KITS.md`). LOAD KIT, LOAD DEMO and NEW set each track's place in it, so PRESET goes on from the sound the track has.

## PROJECT actions

The second field, the action's target, is a slot for SAVE AS and LOAD, a kit for LOAD KIT (INIT first), and a factory kit for LOAD DEMO. A slot never saved opens a demo: slot 1 the first factory kit's, slot 2 the second's, slot 3 the third's.


| Action | What SAVE does | Second press needed |
| --- | --- | --- |
| SAVE | saves the project to its slot | no |
| SAVE AS | saves the whole project to the chosen slot, which becomes the open one | when the slot is another |
| LOAD | opens the chosen slot | with unsaved changes (they are dropped) |
| NEW | an empty project with the Init kit in the open slot, unsaved | yes |
| LOAD KIT | the chosen kit's sounds, their names and its master effects; the patterns stay | yes |
| LOAD DEMO | the chosen kit's demo in the open slot, unsaved | yes |
| REVERT | the open slot's last save; unsaved changes dropped | with unsaved changes |
| COPY PATTERN, COPY TRACK, COPY SOUND | to the clipboard | no |
| PASTE PATTERN, PASTE TRACK, PASTE SOUND | from the clipboard, onto the pattern playing or the selected track | yes |
| CLEAR PATTERN, CLEAR TRACK | empties them | yes |

## SETTINGS

| Group | Setting | Values | Default |
| --- | --- | --- | --- |
| MIDI | CHANNEL | 1 to 16 | 10 |
| | CLOCK IN | INTERNAL, USB, MIDI IN (the TRS jack) | INTERNAL |
| | CLOCK OUT | ON, OFF (clock and transport over USB) | ON |
| | NOTES OUT | ON, OFF (the sequencer's and the keys' hits over USB) | ON |
| KEYS | VELOCITY | SOFT, NORMAL, HARD, FIXED | NORMAL |
| | QUANTISE | ON, OFF (live recording) | ON |
| NOTES 1-4, NOTES 5-8 | each track's MIDI note | 0 to 127 | 36, 38, 39, 42, 46, 45, 50, 37 |
| DEVICE | BRIGHTNESS | 25, 50, 75, 100 % | 100 % |
| | AUTOSAVE | ON, OFF | ON |
| | USB AUDIO | AT MASTER, FULL (the recording at full level, for test recordings) | AT MASTER |

Settings live in their own store object (`docs/FORMAT.md`) and save themselves 2 seconds after the last change.

With CLOCK IN on USB or MIDI IN, the sequencer follows that port's clock and Start, Stop and Continue, and sends no clock of its own. Clock out and the sequencer's notes leave from fm1-base's 10 kHz tick, each timed to the moment its sound leaves rather than to the edge of its 5.8 ms block. Clock and transport go ahead of other MIDI (`plat_midi_rt`, within 0.1 ms); notes go at fm1-base's next USB poll (within 0.5 ms). On the FM-1 itself this waits to be measured in Phase 6.

## Lights

| Light | Shows |
| --- | --- |
| page buttons | the button of the page in view, bright; the rest glow |
| PLAY | green while playing |
| REC | lit while armed |
| SAVE | lit while changes are unsaved or a save runs (the unsaved-changes marker; the header shows it too) |
| SEL | lit while held |
| OCT- and OCT+ | lit when there is a page that way |
| step keys | steps that are on, bright; empty steps within the track's length, dim; the playhead dims a lit step and lights an empty one. With SEQ held or on the SONG page: the pattern playing bright, the one queued half lit, the others dim |
| track keys | the selected track bright, the others dim, muted ones dark; with MUTE held, the tracks that play |
| C#5, D#5, F#5 | lit while MUTE or FILL is held and while KEYS is on |

## The screen

240 x 240, dark, with each track in its own colour, red round to blue, none pink or magenta. The theme's accent is fm1-base's amber palette.

- The header (rows 0 to 31): the selected track's colour and number, the page's name (or a message for a moment), the tempo, the pattern playing, the transport, REC, KEYS and the unsaved-changes marker. A message takes the header up to the transport: the tempo, the pattern and the marks wait until it goes, and its second part shows only where it fits (the reader says both parts).
- The main area (rows 32 to 175): the page.
- The encoder cells (rows 176 to 239): each encoder's parameter and value.

Each region is drawn again only when what it shows changes: a hash of its state against the last drawn. The main area goes out in three strips of 48 rows through the 240 x 48 canvas. Nothing clears the whole screen after the start.

Contrast, as the RGB565 panel shows the colours (WCAG ratio against black; text needs 4.5):

| Colour | On black | On an empty step's grey |
| --- | --- | --- |
| Track 1, red (240, 72, 56) | 5.7 | 4.4 |
| Track 2, orange (250, 140, 40) | 8.8 | 6.8 |
| Track 3, yellow (240, 200, 40) | 13.0 | 10.0 |
| Track 4, lime (150, 220, 60) | 12.5 | 9.6 |
| Track 5, green (60, 200, 110) | 9.6 | 7.4 |
| Track 6, teal (40, 200, 190) | 10.0 | 7.7 |
| Track 7, sky blue (60, 160, 250) | 7.6 | 5.8 |
| Track 8, blue (110, 120, 255) | 5.6 | 4.3 |
| Labels, grey (150, 150, 158) | 6.9 | |
| Lock values, amber (255, 176, 60) | 11.3 | |
| Warnings, red (255, 96, 64) | 6.7 | |

All text clears 4.5. Steps against their grey background clear the 3:1 that shapes need. fm1-base's darker grey (2.3) marks only empty cells and lines, never text.

## The screen reader

fm1-base's announce protocol sends the screen's text to fm1-reader on a computer. FizzBang says:

- a page, when it opens, with its section ("FM OP2", "SETTINGS MIDI");
- an encoder's parameter and value once the turn settles ("CUTOFF 64"; "CUTOFF 40 LOCK" for a step lock);
- each message the header shows ("SAVED", "PASTED", "LOCKS FULL 256 A PATTERN"), warnings held until heard whole. Phase 4 adds "PROJECT 2 RECEIVED" (a project file from a computer, whole), "RESTORED" (a backup put back), and in the emulator alone "PROJECT LOADED UNSAVED" and "NOT A PROJECT" with the reason;
- on request (the reader's WHERE), the whole screen: the page, the track, the pattern, playing or stopped, unsaved, and each encoder's parameter and value.

Spoken text follows the screen's, with two changes: a sharp is said as SHARP ("C SHARP 2"), and a condition's A:B as "3 OF 4". `app/words.tsv` says how the reader speaks the screen's short forms ("TRK LEN" as "track length", "1/8T" as "eighth triplet"); plain words need no entry.
