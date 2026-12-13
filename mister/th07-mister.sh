#!/bin/sh
# mister/th07-mister.sh: starts th07 (beside this script, with the game's files) on the Pinedra core, through
# Pinedra's SDL2 runtime and driver in lib/ beside it. NAME=value lines in env.txt beside it are read last and win.
#   PND_MSAA=0          no multisampling (the game draws 2D sprites; edges stay as the PC draws them)
#   PND_FRAMES_AHEAD=1  the driver one frame ahead, not its default (as gibletto's ports and MBAACC run)
#   PND_CPU_MHZ=1000    the ARM at 1000 MHz while the game runs (the driver sets it and puts the clock back after;
#                       when the game ends at once on a core change the driver's put-back does not run, so this script
#                       puts the clock back itself after the program, however it ended)
#   PND_SPLASH=0        no start animation, when Pinedra Collection's settings say so
#   TH07_RENDERER=gl1   the fixed-function GL renderer: Pinedra's GL has no shaders (the MiSTer build has no other,
#                       set anyway so a PC build's GLES renderer is never tried)
#   TH07_END_ON_TERM=1  SIGTERM ends the game at once (status 75): the driver's ask when the core went away
#   TH07_SWAP=0         the swap does not wait for the display (vsync off); the game's own timer paces 60 frames a
#                       second. TH07_SWAP=1: vsync on
# The pad: the MiSTer's pad is the game's controller ("MiSTer gamepad"): A shot, B bomb, L focus, R skip, Start pause,
# the d-pad and the left stick move (the game's own Key Config page changes the buttons). Map the pad's buttons to
# A B X Y L R Select Start once with MiSTer's "Define buttons". Keyboard: arrows, Z shot, X bomb, Shift focus, Esc
# pause, Ctrl skip.
cd "$(dirname "$0")" || exit 1
grep -qx 'splash=0' /media/fat/pinedra/settings/all.cfg 2>/dev/null && export PND_SPLASH=0
export PND_MSAA=0
export PND_FRAMES_AHEAD=1
export PND_CPU_MHZ=1000
export TH07_SWAP=0
export TH07_END_ON_TERM=1
export TH07_RENDERER=gl1
export LD_LIBRARY_PATH="$PWD/lib"
export SDL_VIDEO_GL_DRIVER="$PWD/lib/libGL.so.1"
# th07-mister.cfg beside it: the settings MiSTer_TH07's OSD writes ("key = value"; a commented line counts for nothing)
#   vsync = on      TH07_SWAP=1
#   lines = 240p    PND_240P=1: 240 progressive lines on a 15 kHz display (480i otherwise)
#                   480i (lines not 240p, analog 15k60 or 15k50): drawn as 240 lines too (PND_240P=1), which the core,
#                   held at Interlaced by MiSTer_TH07, shows in both fields: half the pixels for the GPU (the 480-line
#                   frames of stage 1's glow took it over a field's time: 6 hitches -> 0), a slightly softer picture
#   analog = 15k60  PND_SCAN_HZ=59.94 for the analog output at 15 kHz, 60 Hz (an NTSC set's own rate)
#   screen = right  TH07_TATE=right: the game turned for a monitor on its side, clockwise (the OSD's Orientation cw; left: ccw
#                   turned the other way); the playfield fills the turned screen's width, the HUD in strips above and below it
cfg() { sed -n "s/^[[:blank:]]*$1[[:blank:]]*=[[:blank:]]*\([^[:space:]]*\).*/\1/p" th07-mister.cfg 2>/dev/null | tail -n 1; }
[ "$(cfg vsync)" = on ] && export TH07_SWAP=1
[ "$(cfg lines)" = 240p ] && export PND_240P=1
case "$(cfg analog)" in 15k*) export PND_240P=1 ;; esac
[ "$(cfg analog)" = 15k60 ] && export PND_SCAN_HZ=59.94
case "$(cfg screen)" in right | left) export TH07_TATE="$(cfg screen)" ;; esac
if [ -f env.txt ]; then
    set -a
    . ./env.txt
    set +a
fi
cf=/sys/devices/system/cpu/cpu0/cpufreq
# MiSTer's kernel has the clock driver but does not load it by itself; without it the game runs at 800 MHz
[ -d $cf ] || modprobe socfpga-cpufreq 2>/dev/null
khz=$(cat $cf/scaling_cur_freq 2>/dev/null)
# a stop sent to this script (the launcher's) goes on to the game, and the script stays to put the clock back
./th07 "$@" < /dev/null &
p=$!
trap 'kill -TERM $p 2>/dev/null' TERM INT HUP
wait $p
rc=$?
while kill -0 $p 2>/dev/null; do
    wait $p
    rc=$?
done
[ -n "$khz" ] && [ "$(cat $cf/scaling_cur_freq 2>/dev/null)" != "$khz" ] && echo "$khz" > $cf/scaling_setspeed 2>/dev/null
exit $rc
