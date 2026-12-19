# The factory kits

Phase 5's content: the Init kit and eight original kits, each with a demo. Their source is readable text in `kits/`
(format and shared layout: `kits/README.md`). Paul chose the eight styles: the brief's five, and drum and bass, IDM
and glitch, and UK garage.

| # | Kit | Style | Tempo | Swing | The demo shows |
| --- | --- | --- | --- | --- | --- |
| 0 | INIT | none | 120 | 50 % | no demo: NEW starts from it |
| 1 | NEON SIGNAL | electro | 127 | 52 % | a broken kick; tom melodies from step locks; a fill pattern with ratchet rolls |
| 2 | IRON FLOOR | techno | 132 | 50 % | a 12-step anvil against the four; a rumble whose cutoff opens by locks; A:B claps; hat ratchets |
| 3 | SUNDAY CELLAR | house | 124 | 56 % | swing; congas answering; chance on ghost notes; a lock opening the hat |
| 4 | DUSTY CORNER | hip hop | 90 | 62 % | heavy swing; ghost snares; hats played late with micro-timing; a bass line of locks; the bitcrush |
| 5 | RUST FOUNDRY | industrial | 126 | 50 % | a 6-step chain loop; flams; a siren; the bitcrush and a hard compressor |
| 6 | TIDAL BREAK | drum and bass | 174 | 50 % | two-step kicks; ghosts on chance; a sub line of locks; a dub stab on alternate bars |
| 7 | SPLINTER CODE | IDM and glitch | 112 | 50 % | tracks of 16, 12, 10, 7 and 5 steps; ratchets in thirds and sixths; A:B conditions; blip and buzz melodies |
| 8 | NIGHT SHUFFLE | UK garage | 132 | 62 % | two-step kicks; hats and stick swung harder than the rest (per-track swing); bass and organ stab lines |

Each demo has two or three patterns chained in a song that loops: 17 to 25 seconds once through. Slots never
saved open the first three demos (slot 1 NEON SIGNAL, slot 2 IRON FLOOR, slot 3 SUNDAY CELLAR), so a new FM-1 plays
as soon as PLAY is pressed. LOAD DEMO on the PROJECT page opens any demo; LOAD KIT puts a kit's sounds under the
patterns you have; PRESET on the SOUND page browses the plain INIT sound and
all 72 kit sounds, one track at a time.

## The sounds

| Kit | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| INIT | KICK | SNARE | CLAP | CLOSED HAT | OPEN HAT | LOW TOM | HIGH TOM | RIM |
| NEON SIGNAL | SUB DROP | ZAP SNARE | STATIC CLAP | TICK HAT | SIZZLE HAT | LASER TOM | CHROME BELL | DATA ZAP |
| IRON FLOOR | STEEL KICK | IRON SNARE | WIDE CLAP | PIN HAT | SHIMMER HAT | RUMBLE | ANVIL | STEEL RIDE |
| SUNDAY CELLAR | WARM KICK | SOFT SNARE | ROOM CLAP | SILK HAT | AIR HAT | LOW CONGA | HIGH CONGA | SHAKER |
| DUSTY CORNER | THUMP | CRACK | SNAP | DUST HAT | OPEN DUST | LONG BOOM | WOOD BLOCK | SCRATCH |
| RUST FOUNDRY | HAMMER | SHEET METAL | STEAM | SPARK | GRINDER | CHAIN | IRON PIPE | SIREN |
| TIDAL BREAK | TIGHT KICK | RIFLE SNARE | GHOST SNARE | STEEL HAT | RIDE | SUB WAVE | TAMBOURINE | DUB STAB |
| SPLINTER CODE | PULSE KICK | GLASS SNARE | BLIP | CLICK | FIZZ | BUZZ | GRAIN | BENT BELL |
| NIGHT SHUFFLE | ROUND KICK | SNAP SNARE | VELVET CLAP | SHUFFLE HAT | SPLASH HAT | BUMP BASS | STICK | ORGAN STAB |

## How they were made

Each sound starts from the engine's plain INIT sound and comes from FM first principles:

- **Kicks**: one sine carrier at 44 to 65 Hz (F1 to C2) with a pitch envelope that starts 22 to 44 semitones higher
  and falls in 14 to 70 ms; a short modulator and a few milliseconds of high-passed noise for the click; drive for
  weight in the harder styles.
- **Snares**: a body from one carrier at 185 to 330 Hz with two inharmonic modulators (1.41, 2.5, 2.76, 3.5, 5.4),
  a short pitch drop, and noise for the wires, high-passed or low-passed to set the brightness.
- **Claps, steam, shakers, grains**: noise alone through a band-pass or high-pass filter, some with a filter envelope.
  The demos make a clap's flam from ratchets.
- **Hats and rides**: two FM pairs at fixed frequencies (480 to 1,220 Hz carriers, 1.7 to 3.7 kHz modulators), driven
  hard enough to give a dense, metallic spectrum, through a band-pass at 6 to 10 kHz, with a little noise on top.
  An earlier version high-passed instead, and the measurements showed over half the energy above 15 kHz; the
  band-pass keeps most of it between 5 and 11 kHz.
- **Toms, congas, blocks, bells**: a tuned carrier with a gentle pitch drop and one or two modulators; bells and the
  anvil use inharmonic ratios that ring longer than the amp envelope.
- **Tuned basses** (LONG BOOM, SUB WAVE, BUMP BASS, RUMBLE): a carrier at the bass note with a low-pass and drive.
  Their demos play lines by locking TUNE on each step.

Without ears on the result, each sound was checked by measurement (`make kit-audit`, `tools/kit_audit.py`): its
peak and loudness, how fast it falls 20 and 60 dB, its spectral centroid, its strongest frequency, the share of its
energy below 150 Hz and above 5 kHz, and how far velocity 40 brings it down. Those numbers found the harsh hats above
and two lo-fi hats whose decimation had pulled their energy down to 700 Hz, and set the levels: on their own, kicks peak at -7 to
-9 dBFS, snares at -7 to -12, closed hats at -10 to -15. Driven sounds got more velocity sensitivity, since drive flattens
velocity. Each kit's compressor make-up sets its demo at about -18.5 dBFS (RMS) once through, from -17.9 to
-18.9, with the limiter holding fewer than 0.02 % of samples.

## Size

The kits compile to about 17 KB of constant data (`app/engine/fzb_kits_data.h`), in flash on the FM-1.
