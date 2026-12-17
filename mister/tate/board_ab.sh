#!/bin/sh
# mister/tate/board_ab.sh: one short board session of tate runs in /media/fat/th07-test (made here, removed at the end),
# the data linked from games/th07 (the install is not changed). Each run is the same seeded stage 6 Lunatic play (shot
# held, a bomb every 10 s, invincible, full power) on the CRT path as the installed game runs at 480i: analog output at
# 59.94 Hz (PND_SCAN_HZ), drawn as 240 lines (PND_240P=1) shown in both fields, the core held at 15 kHz Interlaced,
# 60 Hz, VSync follows Analog video (control block 0x68, as Pinedra's daemon holds them), 1000 MHz, vsync off.
# Per run: TH07_FRAMELOG (framestats.py: ms per frame, late frames), mister/fieldwatch.c beside it on the second core
# (fieldstats.py: repeated fields, frames never shown), TH07_SHOT frames, and with PSHOT the screen as the core shows it
# (pinedra_shot.py) that many seconds in.
# Env: LANE, HERE (lane folder: log + outputs), BIN (the ARM build), FW (fieldwatch ARM build), RUN (output tag),
# RUNS (kinds: off = TH07_TATE unset, right / left = TH07_TATE), SECS (each run's length), SHOTS, PSHOT.
M=${MS:-$HOME/Developer/mbaacc-decomp/scratch/mister/ms.sh}
T=/media/fat/mbaacc-test; K=/media/fat/th07-test; G=/media/fat/games/th07; LANE=${LANE:-th07Tate}
HERE=${HERE:-$(git -C "$(dirname "$0")" rev-parse --path-format=absolute --git-common-dir)/../scratch/lane-$LANE}; LOG=$HERE/PROGRESS.log
BIN=${BIN:-$(cd "$(dirname "$0")/../.." && pwd)/build/mister/th07}; FW=${FW:-$HERE/tools/fieldwatch}
RUN=${RUN:-run}; RUNS=${RUNS:-off right}; SECS=${SECS:-100}; SHOTS=${SHOTS:-3000}
give() {
    timeout 90 sh $M "rm -f $T/BOARD_WANT_SHORT_$LANE; p=\$(pidof th07 fieldwatch); [ -n \"\$p\" ] && { kill -TERM \$p; sleep 2; kill -KILL \$p 2>/dev/null; }; rm -rf $K /tmp/th07tate-*; echo load_core /media/fat/menu.rbf > /dev/MiSTer_cmd; sleep 6; [ \"\$(cat $T/BOARD_LOCK/owner 2>/dev/null)\" = $LANE ] && rm -r $T/BOARD_LOCK && echo RELEASED; cat /tmp/CORENAME; echo; ls -d $K 2>&1" >> $LOG 2>&1
    echo "$(date '+%F %T') board give ($LANE)" >> $LOG
}
upload() { # local file, board name
    md5=$(md5sum < $1 | cut -c1-32)
    timeout 120 sh $M "cat > $K/$2" < $1
    got=$(timeout 30 sh $M "md5sum $K/$2 | cut -c1-32; chmod +x $K/$2")
    echo "$(date '+%F %T') upload $2 md5 local $md5 board $got" >> $LOG
    [ "$got" = "$md5" ]
}
n=0
while :; do
    r=$(timeout 60 sh $M "sh $T/board_take.sh $LANE short" 2>&1)
    case "$r" in *TAKEN*) break;; esac
    n=$((n+1)); [ $n -gt 120 ] && { echo "$(date '+%F %T') NO TAKE after 60 min: $r" >> $LOG; timeout 30 sh $M "rm -f $T/BOARD_WANT_SHORT_$LANE"; exit 1; }
    sleep 30
done
trap 'give; exit 1' INT TERM HUP
echo "$(date '+%F %T') board TAKEN ($LANE): $(echo $r | tr '\n' ' ')" >> $LOG
timeout 60 sh $M "mkdir -p $K && cd $K && for f in $G/th07.dat $G/thbgm.dat $G/lib $G/fonts $G/NotoSansCJK-Regular.ttc; do ln -s \"\$f\" .; done"
upload $BIN th07 || { give; exit 1; }
upload $FW fieldwatch || { give; exit 1; }
KEYS='120:400:1:20:2,520:20000:1:6:5,1200:20000:2:600:2'
H="devmem 0x31000068 32 $(( 0x7E << 16 | 1 << 6 | 0 << 5 | 1 << 3 | 2 << 1 )); devmem 0x3100006C 32 0x444C4F48; sleep 1;"
for E in $RUNS; do
    V=; [ $E = off ] || V=TH07_TATE=$E
    P=; [ -n "$PSHOT" ] && P="(sleep $PSHOT; python3 /media/fat/pinedra/pinedra_shot.py - $K/shots-$E/pinedra-shot.png) &"
    timeout $((SECS + 90)) sh $M "cd $K || exit 1; mkdir -p shots-$E; echo ==== $E; $H $P \
  (taskset 2 ./fieldwatch $((SECS + 5)) 500 /tmp/th07tate-fields-$E.txt &) ; \
  PND_MSAA=0 PND_SPLASH=0 PND_FRAMES_AHEAD=1 PND_CPU_MHZ=1000 PND_SCAN_HZ=59.94 PND_240P=1 TH07_SWAP=0 TH07_END_ON_TERM=1 \
  TH07_RENDERER=gl1 LD_LIBRARY_PATH=$K/lib SDL_VIDEO_GL_DRIVER=$K/lib/libGL.so.1 TH07_FRAMELOG=1 \
  $V TH07_SEED=1234 TH07_STAGE=6 TH07_DIFFICULTY=3 TH07_INVINCIBLE=1 TH07_POWER=128 TH07_BOMBS=1 \
  TH07_KEYS='$KEYS' TH07_SHOT=$SHOTS TH07_SHOT_DIR=$K/shots-$E \
  timeout -s TERM $SECS ./th07 < /dev/null > /tmp/th07tate-run-$E.txt 2>&1; echo rc=\$?; sleep 7; \
  cp /tmp/th07tate-run-$E.txt /tmp/th07tate-fields-$E.txt shots-$E/; grep -v '^th07 frame' shots-$E/th07tate-run-$E.txt | tail -20" > $HERE/board-$RUN-$E.out 2>&1
done
mkdir -p $HERE/board-shots-$RUN
timeout 180 sh $M "cd $K && tar cf - shots-*" | tar xf - -C $HERE/board-shots-$RUN
trap - INT TERM HUP
give
echo BOARD RUN DONE
