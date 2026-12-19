#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Paul Holliday
"""FizzBang's site (GitHub Pages): the front page (app/site/landing.md), the emulator (emu/), Projects (fm1-base's
companion page, companion/), Backup (backup/), Install (install/) and the Manual (app/docs/MANUAL.md).

    tools/site.py OUT PACKAGE VERSION     the release site: fm1-base's tools/make_site.py, from a release package
                                          (./build.sh --release VERSION; the release workflow, Phase 7)
    tools/site.py OUT                     a preview without a package: everything but the installer, whose page
                                          shows its checklist (app/web/install_app.js) and how to go back to stock

Both need the emulator built first (./build.sh --web). Serve OUT over HTTP to try it: python3 -m http.server -d OUT"""
import html
import json
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
APP = ROOT / "app"
sys.path.insert(0, str(ROOT / "base" / "tools"))
import make_site  # noqa: E402
from build import read_conf  # noqa: E402

PREVIEW_INSTALL = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Install {name} (preview)</title>
<style>
:root {{ --bg: #faf4e8; --fg: #48392f; --dim: #6e5c4b; --rule: #e6dccb; --card: #fffaf1; --accent: #b84a1e;
        --bad: #a3271b; --focus: #1f6fd1; }}
body {{ margin: 0; background: var(--bg); color: var(--fg); padding: 32px 16px 64px;
       font: 400 17px/1.6 "Barlow", "Helvetica Neue", Arial, sans-serif; }}
main {{ max-width: 44rem; margin: 0 auto; }}
h1 {{ font: 700 2rem/1.1 "Barlow Semi Condensed", "Barlow", sans-serif; }}
a {{ color: var(--accent); }}
.small {{ font-size: .92rem; color: var(--dim); }}
button {{ font: inherit; padding: .5em 1.1em; border-radius: 999px; border: 0; background: var(--accent); color: #fff;
         cursor: pointer; }}
button.plain {{ background: var(--card); color: var(--fg); border: 1px solid var(--dim); }}
dialog {{ max-width: 40rem; border: 1px solid var(--rule); border-radius: 14px; background: var(--card);
         color: var(--fg); }}
.row {{ display: flex; gap: .6rem; justify-content: flex-end; flex-wrap: wrap; }}
:focus-visible {{ outline: 3px solid var(--focus); outline-offset: 2px; }}
</style>
<link rel="stylesheet" href="../fonts/fonts.css">
</head>
<body>
<main>
<p><a href="../">{name}</a></p>
<h1>Install {name}</h1>
<p>This is a preview of the site. The installer comes with {name}'s first release, built and signed by the release
workflow. For now, try {name} in the <a href="../emu/">emulator</a>.</p>
<p>Before it writes anything, the installer asks you to confirm a checklist and to type the flash chip's ID. Try it
here: nothing connects to an FM-1 and nothing is written.</p>
<p><button type="button" id="try">Show the checklist</button></p>
<p id="status" role="status"></p>
<pre id="log" class="small" aria-label="What the checklist noted"></pre>
<h2>Back to the stock firmware</h2>
<p>The installer's last section writes M-VAVE's own FM-1 firmware back over the same USB cable, from {name} or from
the chip's download mode. If an FM-1 no longer starts, hold REC as you switch it on, and follow the FM-1 wiki's
<a href="https://fm1-dev.github.io/wiki/Recovery.html">Recovery</a> page.</p>
</main>
<dialog id="appask" aria-labelledby="appaskh"><form method="dialog">
<h2 id="appaskh"></h2><div id="appaskt"></div><div class="row" id="appaskrow"></div>
</form></dialog>
<script>
const $ = (id) => document.getElementById(id);
const APP = {app};
const ui = {{
  say: (t) => {{ $("status").textContent = t; }},
  log: (t) => {{ $("log").append(t + "\\n"); }},
  progress: () => {{}},
  ask: (title, body, choices) => new Promise((resolve) => {{
    const d = $("appask");
    $("appaskh").textContent = title;
    $("appaskt").innerHTML = body;
    $("appaskrow").textContent = "";
    choices.forEach(([value, label], i) => {{
      const b = document.createElement("button");
      b.type = "submit"; b.value = value; b.textContent = label;
      if (i) b.className = "plain";
      $("appaskrow").prepend(b);
    }});
    d.returnValue = "";
    d.showModal();
    d.addEventListener("close", () => resolve(d.returnValue || choices[choices.length - 1][0]), {{ once: true }});
  }}),
}};
$("try").addEventListener("click", async () => {{
  const st = await APP.before(null, ui);
  if (st) ui.say("The checklist is complete (chip " + st.chip + "). In a release, the install would go on from here.");
}});
</script>
</body>
</html>
"""


def preview(out):
    out = Path(out)
    conf = read_conf(APP / "fm1.toml")
    conf.setdefault("name", "FizzBang")
    emu = APP / "build" / "emu"
    if not (emu / "app.wasm").exists():
        raise SystemExit(f"no {emu}/app.wasm: run ./build.sh --web first (needs Emscripten)")
    if out.exists():
        shutil.rmtree(out)
    (out / "install").mkdir(parents=True)
    landing = (APP / "site" / "landing.md").read_text(encoding="utf-8")
    landing = landing.replace("This is version {{VERSION}}.", "This is a preview of the site: the firmware package "
                              "comes with the first release.")
    landing = "\n".join(ln for ln in landing.splitlines() if "{{PKG}}" not in ln) + "\n"
    filled = out / "_landing.md"
    filled.write_text(landing, encoding="utf-8")
    make_site.page(filled, out / "index.html", conf, True)
    filled.unlink()
    (out / "manual").mkdir()
    make_site.page(APP / "docs" / "MANUAL.md", out / "manual" / "index.html", conf, False)
    shutil.copytree(APP / "docs" / "img", out / "manual" / "img")
    shutil.copytree(emu, out / "emu", ignore=shutil.ignore_patterns("o2", "web"))
    shutil.copytree(ROOT / "base" / "web" / "fonts", out / "fonts")
    if (APP / "web" / "words").is_dir():
        shutil.copytree(APP / "web" / "words", out / "words")
    for p, h in make_site.tool_pages(APP, conf).items():
        (out / p).parent.mkdir(parents=True, exist_ok=True)
        (out / p).write_text(h, encoding="utf-8")
    app_js = (APP / conf["install_app"]).read_text(encoding="utf-8")
    (out / "install" / "index.html").write_text(PREVIEW_INSTALL.format(name=html.escape(conf["name"]), app=app_js),
                                                encoding="utf-8")
    (out / ".nojekyll").write_text("")
    print(f"site (preview): {out}: index.html, emu/, companion/, backup/, install/ (checklist only), manual/, words/")


if __name__ == "__main__":
    if len(sys.argv) == 2:
        preview(sys.argv[1])
    elif len(sys.argv) == 4:
        make_site.main(str(APP), sys.argv[2], sys.argv[3], sys.argv[1])
    else:
        raise SystemExit(__doc__)
