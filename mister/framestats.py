#!/usr/bin/env python3
"""mister/framestats.py LOG [FROM_FRAME]: the frame numbers of a run with TH07_FRAMELOG=1 (lines "th07 frame N work-ms
bomb present-ms" on stderr): work per frame in ms (calc + draw + present: mean, p95, max), frames over a 60 Hz frame
(16.7 ms), the frame rate (presents over the time they took), bomb frames apart, and the worst 5 s stretch (the
fewest presents in any 5 s, as fps). FROM_FRAME skips the frames before it (the title and menus). SKIP=N,N,... (in
the environment): frames whose TH07_SHOT picture capture is not to count (its time beyond one 60 Hz frame is taken out
of the frame rate and the worst 5 s; the capture is made before the frame is shown, outside its work)."""
import os
import sys

rows = []
for line in open(sys.argv[1], errors="replace"):
    if line.startswith("th07 frame "):
        p = line.split()
        if len(p) >= 6:
            rows.append((int(p[2]), float(p[3]), p[4] == "1", float(p[5])))
skip = int(sys.argv[2]) if len(sys.argv) > 2 else 0
rows = [r for r in rows if r[0] >= skip]
shots = {int(n) for n in os.environ.get("SKIP", "").split(",") if n}
removed = 0.0
fixed = []
for i, r in enumerate(rows):
    if i and r[0] in shots:
        removed += max(0.0, r[3] - rows[i - 1][3] - 1000.0 / 60.0)
    fixed.append((r[0], r[1], r[2], r[3] - removed))
rows = fixed
if len(rows) < 2:
    print("no frames")
    sys.exit(1)


def summary(name, work):
    work = sorted(work)
    n = len(work)
    over = sum(1 for w in work if w > 1000.0 / 60.0)
    print("%s: %d frames, work mean %.2f ms, p95 %.2f, max %.2f, %d over 16.7 ms (%.2f%%)" % (
        name, n, sum(work) / n, work[min(n - 1, int(n * 0.95))], work[-1], over, 100.0 * over / n))


summary("all", [r[1] for r in rows])
bombs = [r[1] for r in rows if r[2]]
if bombs:
    summary("bomb frames", bombs)
t = [r[3] for r in rows]
span = (t[-1] - t[0]) / 1000.0
print("frame rate %.2f fps over %.1f s" % ((len(t) - 1) / span, span))
worst, at, j = None, 0.0, 0
for i in range(len(t)):
    while t[i] - t[j] > 5000.0:
        j += 1
    if t[i] - t[0] >= 5000.0:
        n = i - j
        if worst is None or n < worst:
            worst, at = n, (t[j] - t[0]) / 1000.0
if worst is not None:
    print("worst 5 s: %.1f fps (from %.1f s)" % (worst / 5.0, at))
