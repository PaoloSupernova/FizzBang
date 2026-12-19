# The sequencer

`app/engine/seq.c` plays a project's patterns into the engine. Like the engine it is pure C99 with no platform calls, and it runs inside the render, so each hit lands on its own frame of the block. The FM-1, the host renderer and the browser emulator all run the same code.

## Time

A beat has 96 ticks; a step (a sixteenth note) has 24.

- **Internal clock.** The tempo sets the frames between ticks, held in 1/65536 of a frame in integer arithmetic. A render therefore repeats exactly, on any build and at any block size, and the golden hashes cover the sequencer as well as the engine.
- **External clock.** Each MIDI clock pulse (24 a beat) is 4 ticks. The sequencer runs one tick at the pulse and spreads the other 3 over the measured interval between pulses (smoothed over 4), and never runs past the next pulse: a late pulse runs any ticks still owed at once. Start (FA) plays from the top, Continue (FB) carries on, Stop (FC) stops. Transport that came in is not sent back out.
- **Clock out.** With the internal clock, the sequencer reports a clock pulse every 4 ticks and Start, Stop and Continue, for the app to send as MIDI.

## Steps

Each track weighs a step 12 ticks before its place on the grid:

- **Step condition**: FILL, NOT FILL, FIRST, NOT FIRST, or A:B (plays on pass A of every B, B from 2 to 8). Each track counts its own passes. FIRST is a track's first pass since play or since a change of pattern.
- **Probability**: 0 to 100 %. The random numbers come from the project's seed, restarted at each play, so a pattern with probability plays the same way each time from the top.
- **Micro-timing**: -11 to +11 ticks, so a step can sound up to 11 ticks early. That is why the sequencer looks 12 ticks ahead.
- **Swing**: the off-beat sixteenths sound late by (swing - 50) x 24 / 50 ticks, rounded: 50 % is straight, 75 % is 12 ticks (a triplet feel). Each track takes the project's swing or its own.
- **Ratchets**: 1 to 4 hits, spaced 12, 8, 6, 4 or 3 ticks apart (1/2 to 1/8 of a step).
- **Velocity and accent**: an accented step adds the project's accent amount.
- **Step locks**: each hit carries its step's locks into the engine, which applies them to that hit alone.

Mutes and solos apply when a hit is due, not when it is weighed, so a mute takes effect on the next hit.

## Patterns, chains and the song

- A pattern has a length of 1 to 64 steps. Each track may have its own length (a polymeter); while a pattern repeats, each track loops on its own. A change of pattern starts all tracks together.
- The next pattern is settled 12 ticks before the current one ends, so its first step can also be early. Choosing a pattern while playing queues it for the end of the current one; a chain plays a list of patterns in turn and repeats.
- The song plays its rows in order, each pattern its number of times, then stops or loops. A song cut short or emptied while it plays ends after the pattern playing.

## Live recording

`fzb_seq_record` puts a hit played on a track key into the pattern while it plays: on the nearer step, with the distance in micro-timing (or on the step itself when quantised). A hit on a step that the sequencer has already weighed replaces what it queued, so the new hit does not sound twice.

## Use

From the render (or locked against it):

    fzb_seq_init(q, fs)
    fzb_seq_play(q, p, from_song) / fzb_seq_stop(q) / fzb_seq_select(q, p, pattern) / fzb_seq_queue(q, list, n)
    fzb_seq_clock_in(q, status, offset)      each clock message with its frame in the block
    fzb_seq_render(q, p, e, frames)          before fzb_render: queues this block's hits in the engine; p read-only (Phase 4)
    q->out[0 .. q->nout)                     this block's events for the app: hits (for MIDI out), clock, transport

## Tests

`tests/seq_test.c` checks the timing of each feature against expected frame positions, the conditions over many passes, probability against its expected rate, polymeters, chains, the song, mutes and locks, clock out, an external clock (each hit on its pulse's frame, the measured tempo, the transport), and recording. Four golden scenes (`seq_basic`, `seq_features`, `seq_chain`, `seq_stress`) render through the sequencer and the engine together; `seq_stress` is the worst case of eight tracks of 4-hit ratchets on each step with 256 locks and every master effect on.
