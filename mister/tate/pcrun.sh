#!/bin/sh
# pcrun.sh TAG TURN SECS SHOTS [VAR=val...]: the host build (BIN) in the run folder PCDIR (th07.dat, thbgm.dat linked
# in), seeded stage 6 Lunatic unless other TH07_ vars given, GL1 renderer, shots into PCDIR/TAG/, turned upright as
# the turned monitor shows them (TURN right|left|off)
P=${PCDIR:?the run folder: th07.dat and thbgm.dat linked in}
TAG=$1; TURN=$2; SECS=$3; SHOTS=$4; shift 4
mkdir -p $P/$TAG
cd $P || exit 1
rm -f $P/$TAG/*.bmp $P/$TAG/*.png
env SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy TH07_RENDERER=gl1 TH07_TATE=$TURN TH07_SEED=1234 \
  TH07_STAGE=6 TH07_DIFFICULTY=3 ${INV:-TH07_INVINCIBLE=1} TH07_POWER=128 TH07_BOMBS=1 \
  TH07_KEYS="${KEYS:-120:400:1:20:2,520:20000:1:6:5,1200:20000:2:600:2}" TH07_SHOT=$SHOTS TH07_SHOT_DIR=$P/$TAG "$@" \
  timeout $SECS ${BIN:?the host build} > $P/$TAG/run.out 2>&1
[ "$TURN" = off ] || python3 "$(dirname "$0")/upright.py" $TURN $P/$TAG/*.bmp
ls $P/$TAG
