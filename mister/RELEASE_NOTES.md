# Touhou 7 for MiSTer, version @VERSION@

The first public release of Touhou 7: Perfect Cherry Blossom on the MiSTer (DE10-Nano), drawn by the Pinedra GPU
core (Pinedra Collection). It is the Touhou 7 decompilation's portable port, with a fixed-function OpenGL renderer of
its own for Pinedra, built for the MiSTer's ARM.

## What works

- Two ways to install: the zip with Scripts > kimch_ports_setup, or the package th07-mister-@VERSION@.tar.gz that
  Pinedra Collection installs with its own setup (Scripts/th07_setup.sh, MiSTer_TH07 at the card's top). Either way
  kimch_ports_setup writes the [TH07] section into the ini MiSTer uses, and into MiSTer.ini as well when that is
  another file.
- The game from your own v1.00b files: its renderer draws all eight stages (1 to 6, Extra, Phantasm) as the
  upstream port's does; stage 6, Extra and Phantasm played and measured on the MiSTer.
- 60 fps nearly all the time in the heaviest play measured (stage 6 Lunatic, Extra, Phantasm; full power, shot held,
  bombing).
- Music from thbgm.dat, and the sound effects.
- Japanese text in the Noto Sans CJK font.
- OSD "Language": Japanese (the game as it is), English, Korean, Chinese, French or Spanish text from the thpatch
  community translations (dialogue, names, titles, endings, music room, and the translated pictures of the title,
  menus, character select, result screen, staff roll and HUD), switched while the game runs. The
  translations are the work of the Touhou Patch Center contributors (thpatch.net): licenses/Translations-thpatch.txt.
- The MiSTer pad as the game's controller ("Define buttons", "Button check" on the OSD), and a keyboard.
- CRT output: 480i and 240p at 15 kHz, run at the analog output's 59.94 Hz with frames paced to the CRT's fields.
- Turned screen (tate) for a monitor on its side: OSD "Orientation" normal / ccw / cw.

## Known issues

- Stage 6 Lunatic: about 1.5% of frames are late in the heaviest bombing; the worst stretch measured ran at about
  58 fps for a few seconds.
- At a 15 kHz output, 480i is drawn as 240 lines shown in both fields, so it is a little softer than a full 480-line
  picture (it keeps the frame rate in the heaviest glow effects).
- Turned (tate) mode on a CRT: a few frames a stage are shown twice, after the heaviest scenes.
- Only v1.00b's files work.

## Install

See README.txt (the same text as README-th07.txt at the zip's top): unzip onto the SD card, copy your th07.dat and
thbgm.dat into games/th07, run Scripts > kimch_ports_setup once, play from _Other > Touhou 7 (Pinedra).
