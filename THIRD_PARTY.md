# Third-party material

Each item FizzBang uses or ships that it did not write. FizzBang's own code is GPL-3.0-only; each item here keeps its own licence and notices.

| Name | Source | Licence | What it does | Status |
| --- | --- | --- | --- | --- |
| fm1-base | https://github.com/charlesvestal/fm1-base at `0dfcbf5` | MPL-2.0 (file by file) | Platform layer, host simulator, browser emulator, build, install and site tools | submodule `base/` |
| felucca-bsp | https://github.com/hugelton/felucca-bsp at `033f827` (fm1-base's submodule) | MPL-2.0 | Chip and board support, update loader, packaging | inside `base/bsp/` |
| fastmath.h (part of fm1-base) | `base/include/fastmath.h` | MPL-2.0 | Single-precision maths with no libm, identical on host and device | the engine's maths (approved in Phase 0, D10) |

fm1-base lists its own third-party parts (fonts under SIL OFL 1.1, JieLi SDK files fetched at build time under Apache-2.0, FatFs and others) in `base/LICENSING.md`. A FizzBang build that ships any of them carries those notices.

Tools the tests use, which FizzBang neither ships nor links: Emscripten (MIT and University of Illinois/NCSA), Node.js (MIT), Playwright for Python (Apache-2.0) and Chrome or Chromium. The emulator's WebAssembly is fm1-base's and FizzBang's own code; Emscripten adds only its runtime support, under its own licences.

Not used, by rule: M-VAVE's FM1 Open engine binary; Ableton Link; code, kits or presets from other FM-1 drum firmwares.
