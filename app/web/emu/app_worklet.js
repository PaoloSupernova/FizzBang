// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Paul Holliday
// FizzBang's own part of the emulator's worklet (fm1-base's worklet.js loads it first; app/web.c has the exports):
//   { op: "export" }                  -> { op: "exported", bytes, name } or { op: "failed", what }
//   { op: "import", bytes }           -> { op: "imported", result }  (0 taken, else the format's error)
//   { op: "wav", song, loops }        -> { op: "wav_start", frames, name, pattern, song }, then { op: "wav_part",
//                                        samples (stereo float, interleaved), done }, then { op: "wav_end" }
//   { op: "wav_cancel" }              -> { op: "wav_end", cancelled: true }
// The render runs a little at a time before each quantum (about 1.5 ms of work), so the emulator plays on meanwhile.

const BLOCK = 256;                     // the engine's block (app.h APP_BLOCK)
const SLICE_MS = 1.5;                  // the most work before one quantum
const SLICE_BLOCKS = 48;               // (and the most blocks, should the clock be coarse)
const PART = 1 << 16;                  // frames a message carries to the page
const clock = globalThis.performance ? () => globalThis.performance.now() : () => Date.now();

let job = null;                        // the WAV render under way: { left, part, n }

function text(fm1, ptr, max) {         // a C string from the wasm's memory
  const b = new Uint8Array(fm1.ex.memory.buffer, ptr, max);
  let n = 0;
  while (n < max && b[n]) n++;
  return String.fromCharCode(...b.subarray(0, n));
}

function post(fm1, m, transfer) {
  fm1.port.postMessage({ ...m, type: "app" }, transfer || []);
}

function flush(fm1, last) {
  if (!job || (!job.n && !last)) return;
  const samples = job.part.slice(0, job.n * 2);
  job.done += job.n;
  post(fm1, { op: "wav_part", samples, done: job.done }, [samples.buffer]);
  job.n = 0;
  if (last) {
    post(fm1, { op: "wav_end" });
    job = null;
  }
}

globalThis.fm1App = {
  message(fm1, m) {
    const ex = fm1.ex;
    if (!ex || !ex.fzb_web_export) return;
    if (m.op === "export") {
      const n = ex.fzb_web_export();
      if (n <= 0) return post(fm1, { op: "failed", what: "export" });
      const bytes = new Uint8Array(ex.memory.buffer, ex.fzb_web_buf(), n).slice();
      post(fm1, { op: "exported", bytes, name: text(fm1, ex.fzb_web_name(), 16) }, [bytes.buffer]);
    } else if (m.op === "import") {
      const b = new Uint8Array(m.bytes);
      if (b.length > 51200) return post(fm1, { op: "imported", result: -1 });
      new Uint8Array(ex.memory.buffer, ex.fzb_web_buf(), b.length).set(b);
      post(fm1, { op: "imported", result: ex.fzb_web_import(b.length) });
    } else if (m.op === "wav") {
      const song = m.song && ex.fzb_web_song_len() > 0 ? 1 : 0;
      const frames = ex.fzb_web_wav_begin(song, m.loops | 0 || 1);
      if (!frames) return post(fm1, { op: "failed", what: "wav" });
      job = { left: frames, part: new Float32Array(PART * 2), n: 0, done: 0 };
      post(fm1, { op: "wav_start", frames, song: !!song, pattern: ex.fzb_web_pattern(),
                  name: text(fm1, ex.fzb_web_name(), 16) });
    } else if (m.op === "wav_cancel" && job) {
      job = null;
      post(fm1, { op: "wav_end", cancelled: true });
    }
  },
  process(fm1) {
    if (!job) return;
    const ex = fm1.ex, t0 = clock();
    let blocks = 0;
    do {
      const want = Math.min(BLOCK, PART - job.n, job.left);
      const n = ex.fzb_web_wav_render(want);
      if (n) {
        job.part.set(new Float32Array(ex.memory.buffer, ex.fzb_web_wav_buf(), n * 2), job.n * 2);
        job.n += n;
        job.left -= n;
      }
      if (!n || !job.left) return flush(fm1, true);
      if (job.n === PART) flush(fm1, false);
    } while (++blocks < SLICE_BLOCKS && clock() - t0 < SLICE_MS);
  },
};
