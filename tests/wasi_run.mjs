// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Paul Holliday
// A standalone WebAssembly program (emcc -sSTANDALONE_WASM) under Node, with the few WASI calls such a program makes
// (its arguments, the clock, stdout and stderr, its exit) and no files:
//   node tests/wasi_run.mjs PROGRAM.wasm ARGS...
// make wasm-golden uses it to have the engine, compiled as the browser emulator compiles it, print its hashes.
import { readFileSync, writeSync } from "node:fs";

const [path, ...rest] = process.argv.slice(2);
const args = [path, ...rest].map((a) => Buffer.from(a + "\0"));
let mem = null;
class Exit { constructor(code) { this.code = code; } }
const view = () => new DataView(mem.buffer);
const wasi = {
  args_sizes_get(argc, size) {
    view().setUint32(argc, args.length, true);
    view().setUint32(size, args.reduce((n, a) => n + a.length, 0), true);
    return 0;
  },
  args_get(argv, buf) {
    for (const a of args) {
      view().setUint32(argv, buf, true);
      new Uint8Array(mem.buffer, buf, a.length).set(a);
      argv += 4;
      buf += a.length;
    }
    return 0;
  },
  clock_time_get(id, prec, out) {
    view().setBigUint64(out, process.hrtime.bigint(), true);
    return 0;
  },
  fd_write(fd, iovs, n, out) {
    let total = 0;
    for (let i = 0; i < n; i++) {
      const p = view().getUint32(iovs + 8 * i, true), l = view().getUint32(iovs + 8 * i + 4, true);
      if (fd === 1 || fd === 2) writeSync(fd, new Uint8Array(mem.buffer, p, l));
      total += l;
    }
    view().setUint32(out, total, true);
    return fd === 1 || fd === 2 ? 0 : 8;
  },
  fd_read: () => 8,
  fd_close: () => 0,
  fd_seek: () => 8,
  proc_exit(code) { throw new Exit(code); },
};
const { instance } = await WebAssembly.instantiate(readFileSync(path), { wasi_snapshot_preview1: wasi });
mem = instance.exports.memory;
try {
  instance.exports._start();
  process.exitCode = 0;
} catch (e) {
  if (!(e instanceof Exit)) throw e;
  process.exitCode = e.code;
}
