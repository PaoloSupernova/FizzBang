/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday
 * FizzBang's own steps around an install (fm1.toml install_app; fm1-base's tools/make_site.py puts this expression into
 * the install page as its APP, web/installer.html). before() runs after the page's own confirmation and before anything
 * is written: the checklist below, every box ticked, and the flash chip's ID as the person's backup tool showed it,
 * which must be one of the two parts FizzBang knows (docs/PHASE0_REPORT.md, gap G3: nothing on the FM-1 reads the chip
 * before a first install writes). It returns false to stop there. after() says where the manual is. */
({
  chips: { "856014": "the Puya part", "B36014": "the UC25HQ80 part" },

  body(st, why) {
    const box = (id, text) => `<li><label><input type="checkbox" id="${id}"${st[id] ? " checked" : ""}> ${text}</label></li>`;
    return (why ? `<p role="alert" style="color: var(--bad, #a3271b); font-weight: 600">${why}</p>` : "") +
      `<p>FizzBang is free software, made by one person and given with no warranty. You install it at your own risk.
       An install that fails can leave the FM-1 unable to boot until you recover it with the tools named on the FM-1
       wiki's <a href="https://fm1-dev.github.io/wiki/Recovery.html" target="_blank" rel="noopener">Recovery</a> page,
       and the FM-1's maker may not help with a unit running other firmware. Tick each line once it is true.</p>
      <ul style="list-style: none; padding-left: 0">` +
      box("fzb-c1", "The FM-1 is charged, and it and the computer stay on until this page says Done.") +
      box("fzb-c2", "The USB cable carries data, not only power, and goes straight into the computer.") +
      box("fzb-c3", "The FM-1 runs M-VAVE's stock firmware V15 or V16, or a firmware built on fm1-base (FizzBang too).") +
      box("fzb-c4", `I have a full backup of this FM-1's flash: I read the whole 1 MiB twice, both files are 1,048,576
        bytes with the same SHA-256, and I keep them off this computer too. (M-Flasher, MvaveFM1Unbricker's
        <code>backup</code> or jl-uboot-tool's <code>read</code>: the Recovery page explains each.)`) +
      box("fzb-c5", "I know how to go back: the stock firmware section below on this page, or the Recovery page.") +
      `</ul>
      <p><label for="fzb-chip"><strong>The flash chip's ID</strong>, as your backup tool showed it:</label>
       <input id="fzb-chip" size="10" autocomplete="off" spellcheck="false" value="${st.chip || ""}"
        aria-describedby="fzb-chip-why"></p>
      <p id="fzb-chip-why" class="small">jl-uboot-tool, and tools built on it, print it as they connect, on the line
       <code>ID: 0x…</code> under <code>Online device</code>: the six characters after <code>0x</code>. FizzBang knows two
       chips, <code>856014</code> and <code>B36014</code>, and installs on no other. If your tool shows no ID, stop here
       and ask on <a href="https://github.com/PaoloSupernova/fizzbang/issues" target="_blank" rel="noopener">FizzBang's issue page</a> first.</p>`;
  },

  async before(midi, ui) {
    const st = {};
    let why = "";
    for (;;) {
      const go = await ui.ask("Before FizzBang is written", this.body(st, why),
                              [["go", "Install FizzBang"], ["stop", "Not now"]]);
      for (const id of ["fzb-c1", "fzb-c2", "fzb-c3", "fzb-c4", "fzb-c5"])
        st[id] = !!(document.getElementById(id) || {}).checked;
      st.chip = ((document.getElementById("fzb-chip") || {}).value || "").trim();
      if (go !== "go") {
        ui.say("Nothing was written.");
        return false;
      }
      const chip = st.chip.replace(/^0x/i, "").replace(/[\s:-]/g, "").toUpperCase();
      const left = ["fzb-c1", "fzb-c2", "fzb-c3", "fzb-c4", "fzb-c5"].filter((id) => !st[id]).length;
      if (left) why = `${left === 1 ? "One line is" : left + " lines are"} not ticked yet.`;
      else if (!chip) why = "Type the flash chip's ID from your backup tool.";
      else if (!this.chips[chip]) why = `FizzBang does not know the chip ${chip.replace(/[<>&"]/g, "")}, so it will not install on it.`;
      else {
        ui.log(`FizzBang: checklist done, flash chip ${chip} (${this.chips[chip]})`);
        return { chip };
      }
    }
  },

  async after(midi, ui, state) {
    ui.log("FizzBang: installed on a unit with the flash chip " + (state && state.chip));
    ui.say("Done. FizzBang is running. Its manual is on this site's Manual page.");
  },
})
