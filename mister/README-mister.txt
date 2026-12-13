Touhou 7: Perfect Cherry Blossom for MiSTer (Pinedra Collection) - TEST BUILD
===========================================================================

NEEDS: a MiSTer (DE10-Nano) with Pinedra Collection 20261213c or later installed.

1. UNZIP THIS ONTO THE SD CARD, at its top (where the games, _Ports and Scripts folders are).
   That puts in: games/th07 (the game), _Ports/Touhou 7.mgl (the menu entry) and Scripts/kimch_ports_setup.sh (the setup, the same file in each of these ports' zips).

2. ADD YOUR GAME FILES to games/th07/ (from your PC's Touhou 7 v1.00b folder):
       th07.dat  thbgm.dat
   Not needed: the .exe, custom.exe and the rest. No game files are included.

3. ONCE: in the MiSTer menu open Scripts and pick ports_setup. It shows "Touhou 7 is set up"
   (press a button to go back). It adds the game's line to the MiSTer ini you use (a copy of the
   ini is kept beside it) and makes the menu entry. It sets up every port of this series that you
   unzipped, in one go: one pick for all of them.

4. PLAY: pick _Ports > Touhou 7 in the MiSTer menu.

UPDATING: unzip the newer zip over it (your game files, settings and saves stay), then pick
Scripts > kimch_ports_setup once more. If you switch MiSTer to another ini, pick kimch_ports_setup once while that ini is in use.

CONTROLS: map your pad once with the MiSTer OSD's "Define buttons" (Shot, Bomb, Focus,
Skip, Pause and the directions); the OSD's "Button check" shows what the game sees.
Default pad: A shot, B bomb, L focus, R skip, Start pause, d-pad or left stick moves.
Keyboard: arrows, Z shot, X bomb, Shift focus, Esc pause, Ctrl skip.

SETTINGS: in the core's OSD (vsync, orientation, 240p/480i, 15 kHz refresh), saved in
games/th07/th07-mister.cfg. The game's own settings, scores and replays are saved in
games/th07 too.
TURNED SCREEN (tate): the OSD's Game settings "Orientation" row (normal / ccw / cw) turns the picture for a
monitor on its side (ccw: turned left, cw: turned right); it applies at Restart. On a CRT, set the core OSD's "CRT visible area" to
about 90% in turned mode, or the score strip and the bottom HUD rows can fall into the overscan.

PROBLEMS: send the log /tmp/pnd-launcher-*.log (right after it happened, before a reboot)
and say what you did.

Licences: th07 is the th07 decompilation's portable port (CC0, licenses/th07-CC0-1.0.txt;
its sound library miniaudio is public domain / MIT-0); MiSTer_TH07 is a modified MiSTer
Main (AGPLv3, licenses/MiSTer_TH07-AGPL-3.0.txt); libGL is the Pinedra driver (LGPL);
libSDL2 / libSDL2_image (zlib); the font is Noto Sans CJK (SIL OFL 1.1, fonts/LICENSE-NotoSansCJK.txt). Source on request.
Touhou Project is (c) Team Shanghai Alice; this build is not made or endorsed by them.
