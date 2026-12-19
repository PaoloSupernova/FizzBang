// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Paul Holliday
// FizzBang's own part of the emulator's page (fm1-base's tools/build.py builds it in as app_own.js; app_worklet.js is
// its worklet side): a panel below the FM-1 to save the open project as a .fzb file and open one, to export the
// pattern or the song as a WAV file, and a table of the computer keyboard's shortcuts in FizzBang's own terms.

const RATE = 44100;
const KEYS = [
  ["Q W E R T Y U I", "Step keys 1 to 8 (the white keys from the left)"],
  ["A S D F G H J K", "Step keys 9 to 16"],
  ["1 to 8", "Tracks 1 to 8 (the black keys from the left)"],
  ["9", "MUTE (hold it with a track key)"],
  ["0", "FILL (hold)"],
  ["Minus", "KEYS (play the tracks from the keys)"],
  ["P", "PLAY"],
  ["O", "REC"],
  ["Escape", "HOME"],
  ["Z, X", "OCT down, OCT up"],
  ["Up, Down", "Turn the SELECT knob"],
];

let port = null, status = () => {}, wav = null;
const $ = (id) => document.getElementById(id);

function el(tag, attrs, ...kids) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs || {})) {
    if (k === "text") e.textContent = v;
    else e.setAttribute(k, v);
  }
  for (const k of kids) e.append(k);
  return e;
}

function fileName(name, tail) {          // letters, digits, spaces, dots, dashes and underscores only
  const base = (name || "").replace(/[^A-Za-z0-9 ._-]/g, "").trim() || "FizzBang";
  return base + tail;
}

function download(blob, name) {
  const a = el("a", { href: URL.createObjectURL(blob), download: name });
  document.body.append(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(a.href), 10000);
}

function say(t) {                        // the panel's own line, read out politely
  $("fzb-said").textContent = t;
}

function send(m, transfer) {
  if (!port) return say("Switch the FM-1 on first.");
  port.postMessage({ ...m, type: "app" }, transfer || []);
}

async function openFile(file) {
  if (!file) return;
  if (file.size > 51200) return say(file.name + " is too big for a FizzBang project.");
  const bytes = new Uint8Array(await file.arrayBuffer());
  say("Opening " + file.name + "...");
  send({ op: "import", bytes }, [bytes.buffer]);
}

/* a 24-bit stereo WAV from the render's parts, as they come */
function wavHeader(frames) {
  const data = frames * 6, h = new DataView(new ArrayBuffer(44));
  const s = (o, t) => { for (let i = 0; i < 4; i++) h.setUint8(o + i, t.charCodeAt(i)); };
  s(0, "RIFF"); h.setUint32(4, 36 + data, true); s(8, "WAVE");
  s(12, "fmt "); h.setUint32(16, 16, true); h.setUint16(20, 1, true); h.setUint16(22, 2, true);
  h.setUint32(24, RATE, true); h.setUint32(28, RATE * 6, true); h.setUint16(32, 6, true); h.setUint16(34, 24, true);
  s(36, "data"); h.setUint32(40, data, true);
  return h.buffer;
}

function pcm24(f) {
  const out = new Uint8Array(f.length * 3);
  for (let i = 0, o = 0; i < f.length; i++, o += 3) {
    const v = Math.max(-8388608, Math.min(8388607, Math.round(f[i] * 8388607)));
    out[o] = v & 255; out[o + 1] = (v >> 8) & 255; out[o + 2] = (v >> 16) & 255;
  }
  return out;
}

function wavBusy(on) {
  $("fzb-wav").disabled = on;
  $("fzb-cancel").hidden = !on;
  $("fzb-progress").hidden = !on;
}

export function message(m) {
  if (m.op === "exported") {
    download(new Blob([m.bytes], { type: "application/octet-stream" }), fileName(m.name, ".fzb"));
    say("Saved the open project as " + fileName(m.name, ".fzb") + ".");
  } else if (m.op === "imported") {
    say(m.result === 0
      ? "Opened. The project is in the FM-1 now, not saved: press SAVE on the panel to keep it in this slot."
      : "That file is not a FizzBang project, or it is damaged. Nothing changed.");
  } else if (m.op === "wav_start") {
    const what = m.song ? "the song" : "pattern " + m.pattern;
    wav = { frames: m.frames, parts: [], name: fileName(m.name, (m.song ? " song" : " pattern " + m.pattern) + ".wav") };
    $("fzb-progress").max = m.frames;
    $("fzb-progress").value = 0;
    wavBusy(true);
    say("Recording " + what + " (" + (m.frames / RATE).toFixed(1) + " s with its tail)...");
  } else if (m.op === "wav_part" && wav) {
    wav.parts.push(pcm24(m.samples));
    $("fzb-progress").value = m.done;
  } else if (m.op === "wav_end") {
    wavBusy(false);
    if (m.cancelled || !wav) {
      say("WAV export cancelled.");
    } else {
      const frames = wav.parts.reduce((n, p) => n + p.length / 6, 0);
      download(new Blob([wavHeader(frames), ...wav.parts], { type: "audio/wav" }), wav.name);
      say("Exported " + wav.name + ".");
    }
    wav = null;
  } else if (m.op === "failed") {
    say(m.what === "wav" ? "The WAV export failed." : "The project could not be saved.");
  }
}

export function attach(ctx) {
  port = ctx.node.port;
  status = ctx.status || status;
  const tools = el("section", { class: "speak", id: "fzb-tools", "aria-labelledby": "fzb-h" },
    el("h2", { id: "fzb-h", text: "Projects and audio", style: "font: 600 1.1rem 'Barlow Semi Condensed', 'Barlow', sans-serif; margin: 0 0 .5rem" }),
    el("p", { text: "Save the open project as a .fzb file, or open one: from another computer, from this site's " +
      "Projects page, or from an FM-1. Opening replaces the open project and leaves it unsaved, so the slot keeps " +
      "its last save until you press SAVE. You can also drop a .fzb file here." }),
    el("p", {},
      el("button", { type: "button", id: "fzb-save", text: "Save project as .fzb" }), " ",
      el("button", { type: "button", id: "fzb-open", text: "Open a .fzb project" }),
      el("input", { type: "file", id: "fzb-file", accept: ".fzb", hidden: "", "aria-label": "A .fzb project file" })),
    el("p", {},
      el("label", { for: "fzb-what", text: "Export as WAV: " }),
      el("select", { id: "fzb-what" },
        el("option", { value: "1", text: "the pattern, once" }),
        el("option", { value: "2", text: "the pattern, twice" }),
        el("option", { value: "4", text: "the pattern, four times" }),
        el("option", { value: "song", text: "the song" })), " ",
      el("button", { type: "button", id: "fzb-wav", text: "Export WAV" }), " ",
      el("progress", { id: "fzb-progress", hidden: "", "aria-label": "WAV export" }), " ",
      el("button", { type: "button", id: "fzb-cancel", hidden: "", text: "Cancel" })),
    el("p", { class: "note", text: "A WAV file is 24-bit stereo at 44,100 Hz, with two seconds after the music for " +
      "the delay and reverb to ring out, up to ten minutes. The emulator plays on while it records." }),
    el("p", { id: "fzb-said", role: "status" }));
  const rows = KEYS.map(([k, v]) => el("tr", {}, el("th", { scope: "row", text: k }), el("td", { text: v })));
  const keys = el("details", { class: "speak", id: "fzb-keys", open: "" },
    el("summary", {}, el("h2", { text: "Keyboard shortcuts" })),
    el("p", { text: "With Keyboard shortcuts ticked, click the FM-1's panel, or move to it with Tab, and play it " +
      "from your computer's keyboard. Hold a key as you would hold the button." }),
    el("table", { class: "fzb-keys" }, el("thead", {}, el("tr", {}, el("th", { scope: "col", text: "Key" }),
      el("th", { scope: "col", text: "On FizzBang" }))), el("tbody", {}, ...rows)),
    el("p", { text: "On a touch screen, tap and hold the controls themselves. Turn a knob by dragging up or down on it." }));
  const style = el("style", { text: ".fzb-keys { border-collapse: collapse; margin: .4rem 0 } " +
    ".fzb-keys th, .fzb-keys td { text-align: left; padding: .25rem 1rem .25rem 0; border-bottom: 1px solid var(--rule) } " +
    ".fzb-keys th[scope=row] { font-family: ui-monospace, monospace; font-weight: 600; white-space: nowrap } " +
    "#fzb-tools select, #fzb-tools button { font: inherit; color: var(--ink); background: var(--card); " +
    "border: 1px solid var(--muted); border-radius: 8px; padding: .3em .8em; min-height: 2.2em } " +
    "#fzb-tools button:disabled { opacity: .5 } #fzb-tools .note { color: var(--muted); font-size: .92rem } " +
    "#fzb-tools.drop { outline: 3px dashed var(--teal); outline-offset: 4px }" });
  const after = document.querySelector(".speak") || document.querySelector(".bar");
  after.after(tools, keys);
  document.head.append(style);

  $("fzb-save").addEventListener("click", () => send({ op: "export" }));
  $("fzb-open").addEventListener("click", () => $("fzb-file").click());
  $("fzb-file").addEventListener("change", (e) => { openFile(e.target.files[0]); e.target.value = ""; });
  $("fzb-wav").addEventListener("click", () => {
    const v = $("fzb-what").value;
    send({ op: "wav", song: v === "song", loops: v === "song" ? 1 : +v });
  });
  $("fzb-cancel").addEventListener("click", () => send({ op: "wav_cancel" }));
  tools.addEventListener("dragover", (e) => { e.preventDefault(); tools.classList.add("drop"); });
  tools.addEventListener("dragleave", () => tools.classList.remove("drop"));
  tools.addEventListener("drop", (e) => {
    e.preventDefault();
    tools.classList.remove("drop");
    openFile(e.dataTransfer.files[0]);
  });
}
