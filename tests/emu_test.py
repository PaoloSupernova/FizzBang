#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Paul Holliday
"""The browser emulator (app/build/emu, ./build.sh --web) in headless Chrome, through FizzBang's own panel
(app/web/emu/app.js): it switches on; a .fzb opened and saved again comes back byte for byte; the pattern exported as
a WAV file has the length the tempo gives and is not silent; a damaged file is refused; the keyboard shortcuts start
the sequencer; through Web MIDI (a stand-in port, since a headless browser has none), clock, Start and the notes go
out at the tempo, and with CLOCK IN set to USB, the sequencer follows the clock that comes in and stops with it.
Needs Playwright for Python and Chrome or Chromium.

    tests/emu_test.py EMU_DIR FZB_FILE FZB_TOOL [SHOT.png]

The WAV file must equal, byte for byte, what tests/fzb_tool.c renders from the same project on this computer: the
engine in WebAssembly and in C give the same numbers (docs/TESTING.md, -ffp-contract=off and one maths library).
"""
import functools
import http.server
import os
import struct
import sys
import tempfile
import threading

from playwright.sync_api import sync_playwright

fails = checks = 0

# a stand-in for Web MIDI: one port each way. What the page sends is kept in window.__midiOut ([bytes, time]);
# window.__clockIn(ms) sends Start and then a clock every ms milliseconds, window.__clockStop() stops it
FAKE_MIDI = """
(() => {
  const listeners = [];
  const input = { id: "in1", name: "FizzBang test port", state: "connected", type: "input", onmidimessage: null };
  const output = { id: "out1", name: "FizzBang test port", state: "connected", type: "output",
                   send(data) { window.__midiOut.push([Array.from(data), performance.now()]); } };
  window.__midiOut = [];
  const send = (bytes) => { if (input.onmidimessage) input.onmidimessage({ data: Uint8Array.from(bytes) }); };
  let timer = null;
  window.__clockIn = (ms) => { send([0xFA]); timer = setInterval(() => send([0xF8]), ms); };
  window.__clockStop = () => clearInterval(timer);
  const access = { inputs: new Map([["in1", input]]), outputs: new Map([["out1", output]]), sysexEnabled: true,
                   onstatechange: null };
  navigator.requestMIDIAccess = async () => access;
})();
"""


def check(ok, what):
    global fails, checks
    checks += 1
    print(("  ok  " if ok else "FAIL  ") + what)
    if not ok:
        fails += 1


def press(page, name):
    """a panel button held for 120 ms, as a finger presses it (the emulator reads the panel once a frame)"""
    page.get_by_role("button", name=name).first.hover()
    page.mouse.down()
    page.wait_for_timeout(120)
    page.mouse.up()


def serve(root):
    """the emulator as a site would have it: emu/ beside fonts/ (fm1-base's fonts, when there)"""
    class Quiet(http.server.SimpleHTTPRequestHandler):
        def log_message(self, *a):
            pass
    h = functools.partial(Quiet, directory=root)
    s = http.server.ThreadingHTTPServer(("127.0.0.1", 0), h)
    threading.Thread(target=s.serve_forever, daemon=True).start()
    return s


def main(emu, fzb, tool, shot=None):
    site = tempfile.mkdtemp()
    os.symlink(os.path.abspath(emu), os.path.join(site, "emu"))
    fonts = os.path.join(os.path.dirname(os.path.abspath(emu)), "fonts")
    if os.path.isdir(fonts):
        os.symlink(fonts, os.path.join(site, "fonts"))
    srv = serve(site)
    url = f"http://127.0.0.1:{srv.server_port}/emu/index.html"
    want = open(fzb, "rb").read()
    tempo = struct.unpack_from("<H", want, 16 + 4 + 16)[0] / 10    # (the PROJECT section's tempo: docs/FORMAT.md)
    exe = next((p for p in ("/usr/bin/google-chrome", "/usr/bin/chromium") if os.path.exists(p)), None)
    with sync_playwright() as pw:
        b = pw.chromium.launch(executable_path=exe, args=["--autoplay-policy=no-user-gesture-required", "--disable-sync", "--no-first-run", "--disable-background-networking"])
        page = b.new_page(viewport={"width": 1100, "height": 1500}, accept_downloads=True)
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.add_init_script(FAKE_MIDI)
        page.goto(url)
        page.click("#go")
        page.wait_for_selector("#fzb-tools", timeout=15000)
        page.wait_for_timeout(1500)
        check(page.locator("#fzb-keys tbody tr").count() == 11, "the keyboard shortcuts' table shows")

        # a .fzb in, then out again: the same bytes
        page.set_input_files("#fzb-file", fzb)
        page.wait_for_function("document.getElementById('fzb-said').textContent.startsWith('Opened')", timeout=10000)
        check(True, "a .fzb file opens")
        with page.expect_download() as d:
            page.click("#fzb-save")
        got = open(d.value.path(), "rb").read()
        check(got == want, f"saved again, it comes back byte for byte ({len(got)} of {len(want)} bytes)")
        check(d.value.suggested_filename.endswith(".fzb"), f"its name ends .fzb ({d.value.suggested_filename})")

        # the pattern, once, as a WAV
        page.select_option("#fzb-what", "1")
        with page.expect_download(timeout=120000) as d:
            page.click("#fzb-wav")
        w = open(d.value.path(), "rb").read()
        riff, size, wave = struct.unpack_from("<4sI4s", w)
        ch, rate, bits = struct.unpack_from("<H", w, 22)[0], struct.unpack_from("<I", w, 24)[0], struct.unpack_from("<H", w, 34)[0]
        frames = (len(w) - 44) // 6
        check(riff == b"RIFF" and wave == b"WAVE" and size == len(w) - 8, "a well-formed WAV file")
        check(ch == 2 and rate == 44100 and bits == 24, "24-bit stereo at 44,100 Hz")
        peak = 0
        for i in range(44, len(w) - 2, 3 * 97):
            v = int.from_bytes(w[i:i + 3], "little", signed=True)
            peak = max(peak, abs(v))
        check(peak > 8388607 // 100, f"not silent (peak {20 * __import__('math').log10(max(peak, 1) / 8388607):.1f} dBFS)")
        ref = os.path.join(site, "ref.wav")
        import subprocess
        subprocess.run([tool, "render", fzb, "1", ref], check=True, capture_output=True)
        check(w == open(ref, "rb").read(), "the same bytes as the engine renders in C on this computer")
        check(abs(frames - round(44100 * (16 * 15 / tempo + 2))) <= 1, f"one pass at {tempo:g} BPM and the two-second tail ({frames / 44100:.3f} s)")

        # a damaged file: refused, nothing changed
        bad = os.path.join(site, "bad.fzb")
        open(bad, "wb").write(want[:16] + bytes(len(want) - 16))
        page.set_input_files("#fzb-file", bad)
        page.wait_for_function("document.getElementById('fzb-said').textContent.includes('not a FizzBang')", timeout=10000)
        check(True, "a damaged file is refused")
        with page.expect_download() as d:
            page.click("#fzb-save")
        check(open(d.value.path(), "rb").read() == want, "and the open project is as it was")

        # Web MIDI: the stand-in port as input and output
        page.get_by_role("button", name="MIDI ports").click()
        page.wait_for_timeout(300)
        page.select_option("select[aria-label^='MIDI input']", "FizzBang test port")
        page.select_option("select[aria-label^='MIDI output']", "FizzBang test port")

        def tap(key):
            page.keyboard.down(key)
            page.wait_for_timeout(100)
            page.keyboard.up(key)

        # P on the panel: PLAY. Clock out at 120 BPM is 48 a second; Start first; the beat's notes on channel 10
        page.focus("#controls .hit")
        page.evaluate("window.__midiOut = []")
        tap("p")
        page.wait_for_timeout(1500)
        out = page.evaluate("window.__midiOut.splice(0)")
        clocks = [m for m in out if m[0][0] == 0xF8]
        span = (clocks[-1][1] - clocks[0][1]) / 1000 if len(clocks) > 1 else 0
        rate = (len(clocks) - 1) / span if span else 0
        check(any(m[0][0] == 0xFA for m in out), "PLAY sends Start")
        check(40 <= rate <= 56, f"clock out at the tempo ({len(clocks)} clocks, {rate:.1f} a second, 48 at 120 BPM)")
        notes = [m for m in out if m[0][0] == 0x99 and m[0][2] > 0]
        check(len(notes) >= 4, f"the sequencer's notes go out on channel 10 ({len(notes)} in 1.5 s)")
        if shot:
            page.screenshot(path=shot, full_page=True)
        tap("p")
        page.wait_for_timeout(300)
        check(any(m[0][0] == 0xFC for m in page.evaluate("window.__midiOut.splice(0)")), "PLAY again sends Stop")

        # CLOCK IN to USB (SETTINGS, MIDI: the PRESETS knob), then a clock from the computer: the sequencer follows
        # it, sends no clock of its own, and stops when it stops
        press(page, "GLO")
        page.wait_for_timeout(150)
        press(page, "GLO")
        page.wait_for_timeout(150)
        page.get_by_role("button", name="PRESETS").first.focus()
        page.keyboard.press("ArrowUp")
        page.wait_for_timeout(300)
        page.focus("#controls .hit")
        page.evaluate("window.__midiOut = []")
        page.evaluate("window.__clockIn(25)")          # 100 BPM: a clock every 25 ms, Start first
        page.wait_for_timeout(1500)
        page.evaluate("window.__clockStop()")         # the clock stops (no Stop message): the sequencer waits
        out = page.evaluate("window.__midiOut.splice(0)")
        notes = [m for m in out if m[0][0] == 0x99 and m[0][2] > 0]
        check(len(notes) >= 3, f"with CLOCK IN on USB, the clock in plays the pattern ({len(notes)} notes)")
        check(not any(m[0][0] == 0xF8 for m in out), "and no clock of its own goes out")
        page.wait_for_timeout(800)
        later = [m for m in page.evaluate("window.__midiOut.splice(0)") if m[0][0] == 0x99 and m[0][2] > 0]
        check(len(later) <= 1, f"no clock in, no steps ({len(later)} notes after it stopped)")
        check(not errors, "no errors on the page" + ("" if not errors else ": " + "; ".join(errors[:3])))
        b.close()
    srv.shutdown()
    print(f"emulator tests: {checks} checks, {fails} failed")
    return fails != 0


if __name__ == "__main__":
    if len(sys.argv) not in (4, 5):
        raise SystemExit(__doc__)
    sys.exit(main(*sys.argv[1:]))
