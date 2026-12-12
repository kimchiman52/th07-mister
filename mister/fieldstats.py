#!/usr/bin/env python3
"""mister/fieldstats.py FIELDS LOG [FROM_FRAME [TO_FRAME]]: frame pacing as the CRT showed it (the MBAACC port's
runstats.py SCREEN count, cut down). FIELDS is mister/fieldwatch.c's record of every field of the screen the core's
"VSync follows" names (R lines: the framebuffer each field took, Pinedra control block 0x2008), LOG the game's stderr
with TH07_FRAMELOG=1 (its present times give the window: fields from FROM_FRAME's present to TO_FRAME's; SDL's
clock there, a few ms apart from fieldwatch's, which moves the window's ends only). Between two fields the framebuffer
ring (learnt from the fields) moved by k: k = 1 normal; k = 0
the field showed the picture before again (a REPEATED field); k > 1: k - 1 frames NEVER SHOWN. A hitch is a run of
fields that are not normal. Fields the poll missed are counted apart (unseen). Also: the screen followed (analog or
HDMI) and its field rate. S lines (injected stalls) are listed with the repeated fields seen in each."""
import collections
import sys

R, S = [], []
for line in open(sys.argv[1], errors="replace"):
    p = line.split()
    try:
        if p and p[0] == "R" and len(p) >= 5:
            R.append((int(p[1]), int(p[2]), int(p[3]), p[4]))
        elif p and p[0] == "S" and len(p) >= 3:
            S.append((int(p[1]), int(p[2])))
    except ValueError:  # a line cut by another's output
        pass
frames = {}
for line in open(sys.argv[2], errors="replace"):
    p = line.split()
    if line.startswith("th07 frame ") and len(p) >= 6:
        frames[int(p[2])] = float(p[5]) * 1000.0
lo = int(sys.argv[3]) if len(sys.argv) > 3 else min(frames)
hi = int(sys.argv[4]) if len(sys.argv) > 4 else max(frames)
t0 = frames[min(k for k in frames if k >= lo)]
t1 = frames[max(k for k in frames if k <= hi)]
W = [r for r in R if t0 <= r[0] <= t1]
succ = collections.defaultdict(collections.Counter)
for a, b in zip(R, R[1:]):
    if (b[1] - a[1]) & 0xFFFF == 1 and a[3] != b[3]:
        succ[a[3]][b[3]] += 1
start = max(succ, key=lambda k: sum(succ[k].values()))
order = [start]
while succ[order[-1]]:
    nx = succ[order[-1]].most_common(1)[0][0]
    if nx == start or nx in order:
        break
    order.append(nx)
ring = {b: i for i, b in enumerate(order)}
N = len(ring)
c = collections.Counter()
bad = False
reps = []
for a, b in zip(W, W[1:]):
    gap = (b[1] - a[1]) & 0xFFFF
    if gap != 1 or a[3] not in ring or b[3] not in ring:
        c["unseen"] += max(1, gap - 1)
        bad = False
        continue
    c["fields"] += 1
    c["span"] += b[0] - a[0]
    k = (ring[b[3]] - ring[a[3]]) % N
    c["pictures"] += k
    if k == 1:
        bad = False
        continue
    if k == 0:
        c["repeat"] += 1
        reps.append(b[0])
    else:
        c["skip"] += k - 1
    if not bad:
        c["hitch"] += 1
    bad = True
screens = collections.Counter("HDMI" if r[2] else "analog" for r in W)
rate = c["fields"] / (c["span"] / 1e6) if c["span"] else 0
print("frames %d-%d: %d fields (%s), %.3f fields/s, ring of %d framebuffers: %d hitches: %d repeated fields, %d frames "
      "never shown; %d new pictures (%.2f a second), %d fields unseen" % (
          lo, hi, c["fields"], ", ".join("%s %d" % kv for kv in screens.items()), rate, N, c["hitch"], c["repeat"],
          c["skip"], c["pictures"], c["pictures"] / (c["span"] / 1e6) if c["span"] else 0, c["unseen"]))
for s0, s1 in S:
    got = sum(1 for t in reps if s0 <= t <= s1 + 20000)
    print("stall %.0f ms at %.3f s: %d repeated fields in it" % ((s1 - s0) / 1000.0, s0 / 1e6, got))
