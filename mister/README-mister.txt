Touhou 7: Perfect Cherry Blossom for MiSTer (Pinedra Collection), version @VERSION@
=================================================================================

NEEDS: a MiSTer with Pinedra Collection 20261213c or later, and your own copy of Touhou 7
version 1.00b. No game files are included.

1. UNZIP THIS onto the top of the SD card.

2. ADD YOUR GAME FILES. From your game's folder on your PC, copy into games/th07:
     th07.dat     the game itself
     thbgm.dat    the music
   Nothing else is needed (not th07.exe or custom.exe).

3. ONCE: in the MiSTer menu, open Scripts and pick kimch_ports_setup. It checks your game
   files and adds the game to the menu.

4. PLAY: pick _Other > Touhou 7 (Pinedra).

UPDATING: unzip the newer zip over it (your game files, settings, scores and replays stay), then
pick Scripts > kimch_ports_setup once more. If you switch MiSTer to another ini, pick
kimch_ports_setup once while that ini is in use.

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
  SDL2_ttf are zlib; FreeType is under the FreeType License; the fonts are Noto Sans CJK and Noto Sans
  (SIL OFL 1.1). The translations are by the contributors of Touhou Patch Center (thpatch.net):
  games/th07/licenses/Translations-thpatch.txt.
