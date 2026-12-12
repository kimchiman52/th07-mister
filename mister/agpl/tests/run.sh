#!/bin/sh
# mister/agpl/tests/run.sh: builds main_test.cpp for the PC and runs it against the host build of th07
# (make -f mister/Makefile first: build/host/th07) and mister/th07-mister.sh's reader.
# TH07_DATA=<a folder with th07.dat, thbgm.dat and a font (.ttc / .ttf)>: the game will not run without them.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
work=$root/build/agpl-test
mkdir -p "$work"
g++ -std=c++17 -O1 -Wall -I"$here/../main" -DWORK="\"$work\"" -DSCRIPT="\"$root/mister/th07-mister.sh\"" \
    -DTH07="\"$root/build/host/th07\"" -o "$work/main_test" "$here/main_test.cpp"
"$work/main_test"
