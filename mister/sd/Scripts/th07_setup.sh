#!/bin/bash
# Touhou 7 for MiSTer (Pinedra Collection's core): run once from MiSTer's menu, Scripts > th07_setup. Sets the game up:
# MiSTer's ini gets its section, _Ports gets "Touhou 7". The work is done by the game folder's own setup script.
S=/media/fat/games/th07/th07_setup.sh
[ -f "$S" ] || { echo "No $S: copy the zip's games/th07 folder onto the SD card first."; exit 1; }
bash "$S"
