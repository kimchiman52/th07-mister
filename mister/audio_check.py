#!/usr/bin/env python3
"""mister/audio_check.py RAW THBGM [START_S]: checks the game's sound output against the music file it plays.

RAW is what the game sent to SDL's "disk" audio driver (TH07_SDL_AUDIO=1 SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=RAW:
44.1 kHz stereo S16LE), THBGM the game's thbgm.dat (16-bit stereo PCM at 44.1 kHz, every piece one after another),
played alone (no sound effects after START_S). miniaudio's engine mixes the music at full volume in float and the SDL
path turns it back into 16 bits, so every output frame must equal a frame of THBGM, at a position that only moves on
by one each frame, except at a loop point: one jump back. Taken from our Touhou 6 port's mister/audio_check.py (which
checked WAV files at 1/8); THBGM is searched as a whole, so no piece table (thbgm.fmt) is needed.
Reported: where the music starts, each discontinuity (a gap: silence or a slip; a loop: a jump back, with both
positions as THBGM frames; another sound mixed over the music, which keeps its time).
Exit 0 when the music runs from its start without a gap (loops allowed), else 1."""
import sys
import functools

print = functools.partial(print, flush=True)

import numpy as np

raw = np.fromfile(sys.argv[1], dtype="<i2").reshape(-1, 2).astype(np.int32)
bgm = np.memmap(sys.argv[2], dtype="<i2", mode="r")
want = bgm[: len(bgm) // 2 * 2].reshape(-1, 2)
start = int(float(sys.argv[3]) * 44100) if len(sys.argv) > 3 else 0
W = 1024
CHUNK = 1 << 24
NEAR_FRAMES = 44100 * 600


def find(block, near=None):
    """frames of THBGM where block (W frames, not silent) matches exactly: candidates by its first loud frame; within
    NEAR_FRAMES of near first (a loop or a slip stays in its piece), then everywhere"""
    loud = np.nonzero(np.abs(block[:, 0]) + np.abs(block[:, 1]) > 64)[0]
    if not len(loud):
        return []
    j = int(loud[0])
    l, r = int(block[j, 0]), int(block[j, 1])
    if near is not None:
        lo = max(0, near - NEAR_FRAMES)
        part = want[lo:near + NEAR_FRAMES]
        hits = [lo + int(h) - j for h in np.nonzero((part[:, 0] == l) & (part[:, 1] == r))[0]]
        hits = [p for p in hits if p >= 0 and p + len(block) <= len(want) and
                np.array_equal(want[p:p + len(block)], block)]
        if hits:
            return hits
    hits = []
    for c in range(0, len(want), CHUNK):
        part = want[c:c + CHUNK]
        for h in np.nonzero((part[:, 0] == l) & (part[:, 1] == r))[0]:
            p = c + int(h) - j
            if p >= 0 and p + len(block) <= len(want) and np.array_equal(want[p:p + len(block)], block):
                hits.append(p)
    return hits


def quiet(a):
    """the share of frames of a that are silent (both channels under 64)"""
    return float(np.mean(np.abs(a).max(axis=1) < 64)) if len(a) else 0.0


loud = np.nonzero(np.abs(raw[start:, 0]) > 64)[0]
if not len(loud):
    print("no sound")
    sys.exit(1)
i = start + int(loud[0])
hits = find(raw[i:i + W])
if not hits:
    print("music not found at %.3f s" % (i / 44100))
    sys.exit(1)
pos = hits[0]
while i > start and pos > 0 and np.array_equal(raw[i - 1], want[pos - 1]):
    i -= 1
    pos -= 1
print("music from %.3f s of RAW = THBGM frame %d (byte %d)" % (i / 44100, pos, pos * 4))
gaps = loops = others = 0
while i + W <= len(raw):
    if pos + W <= len(want) and np.array_equal(raw[i:i + W], want[pos:pos + W]):
        i += W
        pos += W
        continue
    n = 0
    while pos + n < len(want) and i + n < len(raw) and np.array_equal(raw[i + n], want[pos + n]):
        n += 1
    i += n
    pos += n
    hits = []
    for skip in range(0, 44100 * 2, 64):
        if i + skip + W > len(raw):
            break
        hits = find(raw[i + skip:i + skip + W], pos)
        if hits:
            to = min(hits, key=lambda h: abs(h - (pos + skip)))
            if skip == 0 and to < pos:
                loops += 1
                print("loop at %.3f s: THBGM frame %d -> %d (byte %d -> %d)" % (i / 44100, pos, to, pos * 4, to * 4))
            elif to - pos == skip and quiet(raw[i:i + skip]) > 0.5 and quiet(want[pos:pos + skip]) < 0.5:
                gaps += 1
                print("GAP at %.3f s: %d frames of silence where the music goes on (a dropout)" % (i / 44100, skip))
            elif to - pos == skip:
                others += 1
                print("other sound over the music at %.3f s for %d frames (in time)" % (i / 44100, skip))
            else:
                gaps += 1
                print("GAP at %.3f s: %d frames of RAW match nowhere, the music goes on at THBGM frame %d (%+d)" % (
                    i / 44100, skip, to, to - pos))
            i += skip
            pos = to
            break
    else:
        print("music lost at %.3f s (THBGM frame %d)" % (i / 44100, pos))
        gaps += 1
        break
    if not hits:
        break
print("checked %.1f s of music: %d gaps, %d loops, %d other sounds" % ((i - start) / 44100, gaps, loops, others))
sys.exit(1 if gaps else 0)
