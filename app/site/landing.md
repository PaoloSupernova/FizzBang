# FizzBang

FizzBang turns the M-VAVE FM-1 into an eight-track FM drum machine. Each track plays a four-operator voice with noise,
a filter and drive; the sequencer has 16 patterns of up to 64 steps with step locks, step conditions, chance,
ratchets and a song mode; a delay, a reverb, a compressor and a bitcrush finish the mix. It makes its sound from
synthesis alone, with no samples, and it is free software under the GPL-3.0.

![FizzBang's PATTERN page while it plays: eight tracks of 16 steps in their colours, the playhead framed in white](manual/img/pattern.png "FizzBang on the FM-1's screen")

This is version {{VERSION}}. You install it at your own risk, and the installer can put M-VAVE's own firmware back.

- [Try it in the browser](emu/). The emulator runs the same code as the FM-1, with sound: press PLAY for the first
  demo, play it with the mouse, a touch screen or the keyboard, save and open projects as `.fzb` files, export WAV
  files and use your MIDI gear.
- Eight kits come with it, each with a demo (electro, techno, house, hip hop, industrial, drum and bass, IDM and
  glitch, UK garage), and a plain Init kit to build from.
- [Projects](companion/) connects to an FM-1 running FizzBang over USB, in Chrome or Edge: keep its three projects on
  your computer, put them back, and move them between the FM-1 and the emulator.
- [Backup](backup/) saves all FizzBang keeps to one file, and restores it.
- [Install](install/) it from Chrome or Edge. The page takes you through a checklist first: a charged FM-1, a data
  cable, the stock firmware version, a checked full backup of the flash, and the flash chip's ID. Its last section
  puts the stock firmware back.
- The [Manual](manual/) covers the panel, each page, saving, MIDI and the emulator.
- [Download {{PKG}}](firmware/{{PKG}}) for the command-line installer.
- The [Source](https://github.com/PaoloSupernova/fizzbang) is under GPL-3.0. FizzBang is built on fm1-base and
  felucca-bsp (MPL-2.0), which come from Felucca by Leo Kuroshita, Hügelton Instruments.

M-VAVE and FM-1 are trademarks of their owners. FizzBang is not affiliated with M-VAVE.
