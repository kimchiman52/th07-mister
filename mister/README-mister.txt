Touhou 7: Perfect Cherry Blossom for MiSTer (Pinedra Collection), version @VERSION@
=================================================================================

NEEDS: a MiSTer (DE10-Nano) with Pinedra Collection 20261213c or later installed
(github.com/pinedra-collection/collection), and your own copy of Touhou 7 v1.00b.
No game files are included: the port runs on the files of the game you own.

1. UNZIP THIS ONTO THE SD CARD, at its top (where the games, _Ports and Scripts folders are).
   That puts in: games/th07 (the game), _Ports/Touhou 7.mgl (the menu entry) and
   Scripts/kimch_ports_setup.sh (the setup, the same file in each of kimchiman52's port zips).

2. ADD YOUR GAME FILES to games/th07/, from your PC's Touhou 7 v1.00b folder. Copy the files as
   they are; there is no folder to make by hand.
   required:  th07.dat    the game itself
              thbgm.dat   the music
   Not needed: th07.exe, custom.exe and the rest.

3. ONCE: in the MiSTer menu open Scripts and pick kimch_ports_setup. It shows "Touhou 7 is set up"
   (press a button to go back). It adds the game's line to the MiSTer ini you use (a copy of the
   ini is kept beside it) and makes the menu entry. It also checks your game files: a missing
   file, or one that is not v1.00b's, is named there. It sets up all of kimchiman52's ports on the
   card at once.

4. PLAY: pick _Ports > Touhou 7 in the MiSTer menu.

UPDATING: unzip the newer zip over it (your game files, settings, scores and replays stay), then
pick Scripts > kimch_ports_setup once more. If you switch MiSTer to another ini, pick
kimch_ports_setup once while that ini is in use.

CONTROLS: map your pad once with the MiSTer OSD's "Define buttons" (Shot, Bomb, Focus,
Skip, Pause and the directions); the OSD's "Button check" shows what the game sees.
Default pad: A shot, B bomb, L focus, R skip, Start pause, d-pad or left stick moves.
Keyboard: arrows, Z shot, X bomb, Shift focus, Esc pause, Ctrl skip.

SETTINGS: in the core's OSD (vsync, orientation, 240p/480i, 15 kHz refresh), saved in
games/th07/th07-mister.cfg. The game's own settings, scores and replays are saved in
games/th07 too.
TURNED SCREEN (tate): the OSD's "Orientation" line (normal / ccw / cw) turns the picture for a
monitor on its side (ccw: turned left, cw: turned right); it applies at Restart. On a CRT, set the
core OSD's "CRT visible area" to about 90% in turned mode, or the score strip and the bottom HUD
rows can fall into the overscan.

PROBLEMS: when the game fails to start or stops with an error, its log is kept as
games/th07/last-problem.log on the card: send it and say what you did. RELEASE_NOTES.md in
games/th07 lists what works and what is known not to.

CREDITS AND LICENCES (games/th07/licenses/THIRD-PARTY.txt names each part, its licence and source):
  The game program is the portable port of the Touhou 7 decompilation by some100 and its
  contributors (github.com/some100/th07, CC0), with kimchiman52's MiSTer changes; CC0. It holds
  miniaudio (public domain / MIT-0) and Mark Nelson's LZSS code (MIT). Its source is
  th07-mister-@VERSION@-source.zip, published beside this zip.
  MiSTer_TH07 is a modified MiSTer Main (MiSTer-devel/Main_MiSTer), AGPL 3.0; its source is in
  games/th07/licenses/agpl. libGL.so.1 is the Pinedra GPU driver (LGPL 3.0); SDL2, SDL2_image and
  SDL2_ttf are zlib; FreeType is under the FreeType License; the font is Noto Sans CJK (SIL OFL 1.1).
Touhou Project is (c) Team Shanghai Alice; this port is not made or endorsed by them.
