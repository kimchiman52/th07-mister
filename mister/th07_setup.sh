#!/bin/bash
# mister/th07_setup.sh [--off]: on the MiSTer, the menu entry that starts th07 from MiSTer's own menu, the way
# Pinedra's SDK ships a standalone port (its docs/08-shipping.md, "A standalone port"; the MBAACC port's
# port/mister/play_setup.sh with our names; our Touhou 6 port's th06_setup.sh with th07's). The folder (this script's) holds:
#   th07, th07-mister.sh            the game and its start script
#   th07.dat, thbgm.dat             the game's 1.00b files (the player's own)
#   NotoSansCJK-Regular.ttc         the font (OFL, fonts/LICENSE-NotoSansCJK.txt)
#   lib/                            Pinedra's runtime: libGL.so.1 (the driver), libSDL2-2.0.so.0, libSDL2_image-2.0.so.0
#   core/TH07_<date>.rbf            optional: a copy of the Pinedra core the driver goes with, used only without Pinedra Collection
#   launcher.sh                     the SDK's daemon, standalone/launcher.sh, unchanged: at each core load
#                                   (/tmp/CORENAME) it starts the program launcher.txt names for that name; status 0 ->
#                                   MiSTer's menu, 75 -> nothing (another core was loaded); its log, with the game's
#                                   output: /tmp/pnd-launcher-<md5 of this folder>.log
#   launcher.txt                    written here: "TH07|th07-mister.sh"
#   MiSTer_TH07                     the MiSTer main program with th07's OSD pages (mister/agpl/build-main.sh)
#   th07-mister.cfg                 written by MiSTer_TH07's OSD (vsync, lines, analog), read by th07-mister.sh
# This script adds one line to /media/fat/linux/user-startup.sh that starts launcher.sh at every boot, starts it now,
# and writes the shortcut (.mgl) that loads core/TH07 under the name TH07 (its <setname>). MiSTer.ini is not changed
# here: for MiSTer_TH07's OSD pages it needs a section for that name, which the script prints ("[TH07]" and
# "main=<this folder below /media/fat>/MiSTer_TH07"); without it the entry runs with MiSTer's own main program.
# --off removes the boot line and the shortcut and stops the daemon.
#   TH07_MENU_DIR   the menu folder for the shortcut (default /media/fat/_Ports)
#   TH07_MENU_NAME  the entry's name (default "Touhou 7")
#   TH07_SETNAME    the core's name for MiSTer (default TH07; MiSTer keeps the pad's mapping and the core's settings
#                   under it)
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
FAT=/media/fat
MENU_DIR=${TH07_MENU_DIR:-$FAT/_Ports}
NAME=${TH07_MENU_NAME:-Touhou 7}
SET=${TH07_SETNAME:-TH07}
MGL=$MENU_DIR/$NAME.mgl
OWN=${HERE#$FAT/}/core/TH07
COLL="pinedra/config/Pinedra Collection"     # Pinedra Collection's core: the GPU clock its Settings choose
STARTUP=$FAT/linux/user-startup.sh
TAG="[pinedra-port $HERE]"              # the SDK setup's tag: its --off and this one find the same line

has_line() { grep -qF "$TAG" "$STARTUP" 2> /dev/null; }
if [ "${1:-}" = --off ]; then
    [ -x "$HERE/launcher.sh" ] && "$HERE/launcher.sh" --stop > /dev/null
    has_line && grep -vF -e "$TAG" "$STARTUP" > "$STARTUP.new" && mv "$STARTUP.new" "$STARTUP"
    rm -f "$MGL"
    echo "removed the boot line and $MGL"
    exit 0
fi
case $HERE in "$FAT"/*) ;; *) echo "$HERE is not below $FAT"; exit 1 ;; esac
case $HERE in *' '*) echo "$HERE has a space"; exit 1 ;; esac
# the core: Pinedra Collection's when it is installed (its daemon starts nothing for our name: not in its tables), else
# this folder's own copy of the SDK's core, core/TH07[_YYYYMMDD].rbf
if [ -f "$FAT/$COLL.rbf" ]; then CORE=$COLL
elif [ -f "$FAT/$OWN.rbf" ] || [ -n "$(ls "$FAT/$OWN"_*.rbf 2> /dev/null)" ]; then CORE=$OWN
else echo "no Pinedra core: install Pinedra Collection (github.com/pinedra-collection/collection), or put a copy of the SDK's core/Pinedra SDK.rbf at $FAT/$OWN.rbf"; exit 1; fi
[ -f "$HERE/launcher.sh" ] || { echo "no $HERE/launcher.sh (the SDK's standalone/launcher.sh)"; exit 1; }
[ -f "$HERE/th07-mister.sh" ] && [ -f "$HERE/th07" ] || { echo "no th07 / th07-mister.sh in $HERE"; exit 1; }
chmod +x "$HERE/launcher.sh" "$HERE/th07-mister.sh" "$HERE/th07"
printf '%s|th07-mister.sh\n' "$SET" > "$HERE/launcher.txt"
if ! has_line; then
    mkdir -p "$(dirname "$STARTUP")"
    [ -f "$STARTUP" ] || printf '#!/bin/sh\n' > "$STARTUP"
    [ -n "$(tail -c 1 "$STARTUP")" ] && echo >> "$STARTUP"
    printf '%s\n%s\n' "# $TAG: starts its programs on the Pinedra core (its setup script added this)" \
        "[ -x \"$HERE/launcher.sh\" ] && $HERE/launcher.sh # $TAG" >> "$STARTUP"
fi
mkdir -p "$MENU_DIR"
printf '%s\n' '<mistergamedescription>' "  <rbf>$CORE</rbf>" \
    "  <setname same_dir=\"1\">$SET</setname>" '</mistergamedescription>' > "$MGL"
"$HERE/launcher.sh"
echo "menu entry: $MGL (core $CORE, name $SET)"
echo "started by: $HERE/launcher.sh at boot ($STARTUP) and now"
if [ -x "$HERE/MiSTer_TH07" ] && ! grep -qx "\[$SET\]" $FAT/MiSTer.ini 2> /dev/null; then
    echo "for the OSD pages add to $FAT/MiSTer.ini:"
    printf '  [%s]\n  main=%s/MiSTer_TH07\n' "$SET" "${HERE#$FAT/}"
fi
