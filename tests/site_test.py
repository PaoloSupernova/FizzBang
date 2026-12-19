#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Paul Holliday
"""The site (tools/site.py, a preview or a release) in headless Chrome:
  - each link on the front page leads somewhere, and the manual's pictures load;
  - the install checklist refuses until each line is ticked and the chip ID is one FizzBang knows;
  - the Projects page (fm1-base's companion page) finds the emulator in another tab, lists FizzBang's three project
    files, reads back the project saved on the panel byte for byte, and replaces another slot's file with a .fzb.

    tests/site_test.py SITE_DIR GROOVE.fzb OTHER.fzb [SHOTS_DIR]
"""
import functools
import http.server
import os
import sys
import threading

from playwright.sync_api import sync_playwright

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from emu_test import press  # noqa: E402

fails = checks = 0
NO_MIDI = "navigator.requestMIDIAccess = async () => ({ inputs: new Map(), outputs: new Map(), onstatechange: null });"


def check(ok, what):
    global fails, checks
    checks += 1
    print(("  ok  " if ok else "FAIL  ") + what)
    if not ok:
        fails += 1


def serve(root):
    class Quiet(http.server.SimpleHTTPRequestHandler):
        def log_message(self, *a):
            pass
    s = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Quiet, directory=root))
    threading.Thread(target=s.serve_forever, daemon=True).start()
    return s


def main(site, groove, other, shots=None):
    srv = serve(os.path.abspath(site))
    base = f"http://127.0.0.1:{srv.server_port}/"
    exe = next((p for p in ("/usr/bin/google-chrome", "/usr/bin/chromium") if os.path.exists(p)), None)
    want, want2 = open(groove, "rb").read(), open(other, "rb").read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(executable_path=exe, args=["--autoplay-policy=no-user-gesture-required",
                                                          "--disable-sync", "--no-first-run"])
        ctx = b.new_context(viewport={"width": 1000, "height": 1300}, accept_downloads=True)
        ctx.add_init_script(NO_MIDI)
        errors = []

        # the front page and its links
        page = ctx.new_page()
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.goto(base)
        links = [a.get_attribute("href") for a in page.locator("main a").all()]
        local = [h for h in links if h and not h.startswith("http")]
        bad = [h for h in local if page.request.get(base + h).status != 200]
        check(len(local) >= 5 and not bad, f"the front page's {len(local)} links on the site lead somewhere"
              + (f" (not: {bad})" if bad else ""))
        if shots:
            page.screenshot(path=os.path.join(shots, "site_front.png"), full_page=True)

        # the manual's pictures
        page.goto(base + "manual/")
        imgs = page.locator("main img")
        n = imgs.count()
        for i in range(n):                                   # (lazy pictures load as they come into view)
            imgs.nth(i).scroll_into_view_if_needed()
            page.wait_for_timeout(50)
        page.wait_for_load_state("networkidle")
        broken = [imgs.nth(i).get_attribute("src") for i in range(n)
                  if not page.evaluate("(e) => e.complete && e.naturalWidth > 0", imgs.nth(i).element_handle())]
        check(n >= 14 and not broken, f"the manual's {n} pictures load" + (f" (not: {broken})" if broken else ""))
        if shots:
            page.screenshot(path=os.path.join(shots, "site_manual.png"))

        # the install checklist
        page.goto(base + "install/")
        if page.locator("#try").count():
            def said(text):
                try:
                    page.wait_for_function(f"document.getElementById('appaskt').innerText.includes({text!r})",
                                           timeout=3000)
                    return True
                except Exception:
                    return False
            page.click("#try")
            page.click("#appask button[value=go]")
            check(said("not ticked"), "the checklist refuses with lines not ticked")
            for i in range(1, 6):
                page.check(f"#fzb-c{i}")
            page.fill("#fzb-chip", "0x123456")
            page.click("#appask button[value=go]")
            check(said("does not know the chip 123456"), "and a chip it does not know")
            if shots:
                page.screenshot(path=os.path.join(shots, "site_install.png"))
            page.fill("#fzb-chip", "0x856014")
            page.click("#appask button[value=go]")
            page.wait_for_timeout(200)
            check("complete (chip 856014)" in page.inner_text("#status"), "and goes on with 856014")
        else:
            check(True, "(a release's install page: its checklist needs a package to reach)")

        # the emulator in one tab, a project saved on its panel
        emu = ctx.new_page()
        emu.on("pageerror", lambda e: errors.append(str(e)))
        emu.goto(base + "emu/index.html")
        emu.click("#go")
        emu.wait_for_selector("#fzb-tools", timeout=15000)
        emu.wait_for_timeout(1200)
        emu.set_input_files("#fzb-file", groove)
        emu.wait_for_function("document.getElementById('fzb-said').textContent.startsWith('Opened')", timeout=10000)
        press(emu, "SAVE")
        emu.wait_for_timeout(1500)

        # the Projects page in another
        page.bring_to_front()
        page.goto(base + "companion/")
        page.click("#connect")
        page.wait_for_selector("#filesCard:not([hidden])", timeout=15000)
        page.wait_for_selector("#files td", timeout=10000)
        names = page.locator("#files tr td:first-child").all_inner_texts()
        check([s.split()[0] for s in names] == ["project1.fzb", "project2.fzb", "project3.fzb"],
              f"the Projects page finds the emulator and lists its files ({', '.join(names)})")
        if shots:
            page.screenshot(path=os.path.join(shots, "site_projects.png"), full_page=True)
        with page.expect_download(timeout=30000) as d:
            page.get_by_role("button", name="Download project1.fzb").click()
        got = open(d.value.path(), "rb").read()
        check(got == want, f"project1.fzb, saved on the emulator's panel, reads back the same ({len(got)} bytes)")
        page.set_input_files("label[aria-label='Replace project2.fzb'] input", other)
        page.wait_for_function("document.getElementById('status').textContent.includes('replaced')", timeout=30000)
        page.wait_for_timeout(800)                            # (another slot takes it a step a frame)
        page.click("#refreshFiles")
        page.wait_for_function("!document.querySelector(\"button[aria-label='Download project2.fzb']\").disabled",
                               timeout=10000)
        with page.expect_download(timeout=30000) as d:
            page.get_by_role("button", name="Download project2.fzb").click()
        check(open(d.value.path(), "rb").read() == want2, "project2.fzb replaced, and it reads back the same")
        check(not errors, "no errors on the pages" + ("" if not errors else ": " + "; ".join(errors[:3])))
        b.close()
    srv.shutdown()
    print(f"site tests: {checks} checks, {fails} failed")
    return fails != 0


if __name__ == "__main__":
    if len(sys.argv) not in (4, 5):
        raise SystemExit(__doc__)
    sys.exit(main(*sys.argv[1:]))
