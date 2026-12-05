"""cut_cmp.py - camera cuts against the characters, frame by frame, against the original at 30 fps.

Reads the [rob] lines (REFINE_ROB_TRACE=<from>-<to>, src/rob_interp.cpp: song time, character, the middle of its
skeleton in the world, the camera's view point) of a reference run at 30 fps and of a test run, both on the song's
clock. A cut is where the reference's camera jumps (over --jump m between two frames). For every test frame within
--win s of a cut it asks which shot the drawn camera belongs to (nearer the reference's last camera before the cut or its first after) and
which side the character is on (nearer the reference's character before or after). A frame whose camera and character
are on different sides of the cut is a wrong frame: the new shot with the character still where the old one had it, or
the old shot with the character already gone to the new place. Cuts where the character does not move (under --still
m) or keeps moving as before (a jump in the dance) cannot show it and are counted apart.

Usage:  python tools/cut_cmp.py work/run/<ref30>.err.log work/run/<test>.err.log [--who 0] [--list]
"""
import argparse
import math


def load(path, who):
    """The trace as a sorted list of rows (song time, character, camera)."""
    rows = []
    with open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            if not line.startswith('[rob] '):
                continue
            p = line.split()
            if int(p[2]) != who:
                continue
            rows.append((float(p[1]), tuple(map(float, p[3:6])), tuple(map(float, p[7:10]))))
    return sorted(rows)


def dist(a, b):
    return math.sqrt(sum((x - y) ** 2 for x, y in zip(a, b)))


ap = argparse.ArgumentParser()
ap.add_argument('ref'); ap.add_argument('test')
ap.add_argument('--who', type=int, default=0)
ap.add_argument('--jump', type=float, default=0.3)
ap.add_argument('--still', type=float, default=0.05)
ap.add_argument('--win', type=float, default=0.1)
ap.add_argument('--list', action='store_true')
a = ap.parse_args()
ref, tst = load(a.ref, a.who), load(a.test, a.who)
lo, hi = max(ref[0][0], tst[0][0]), min(ref[-1][0], tst[-1][0])
cuts = [(ref[i - 2], ref[i - 1], ref[i], tst) for i in range(2, len(ref))
        if dist(ref[i][2], ref[i - 1][2]) > a.jump and ref[i][0] - ref[i - 1][0] < 0.05 and lo + a.win < ref[i][0] < hi - a.win]
moved = still = bad_frames = bad_cuts = frames = 0
worst = []
for before, pre, post, tst in cuts:
    # A character that keeps moving through the cut (a jump in the dance) is not placed elsewhere by it: it counts as
    # staying. Placed elsewhere = its middle moves over --still and over twice (+2 cm) the frame before, the rule of
    # pose::is_break (src/pose_math.h).
    move = dist(pre[1], post[1])
    if move < a.still or move <= 2 * dist(before[1], pre[1]) + 0.02:
        still += 1
        continue
    moved += 1
    bad = []
    for t, ch, cam in tst:
        if not (pre[0] - a.win <= t <= post[0] + a.win):
            continue
        frames += 1
        cam_new = dist(cam, post[2]) < dist(cam, pre[2])
        ch_new = dist(ch, post[1]) < dist(ch, pre[1])
        if cam_new != ch_new:
            bad.append((t, 'new shot, old place' if cam_new else 'old shot, new place'))
    if bad:
        bad_cuts += 1
        bad_frames += len(bad)
        worst.append((len(bad), post[0], dist(pre[1], post[1]), bad))
print('%d cuts (%d where the character is placed elsewhere, %d where it stays or keeps moving); %d of them with wrong frames, %d wrong frames of %d'
      % (moved + still, moved, still, bad_cuts, bad_frames, frames))
for n, t, d, bad in sorted(worst, reverse=True)[: (len(worst) if a.list else 8)]:
    print('  cut at %.3f s (character moves %.2f m): %d frames, %s at %.4f-%.4f' % (t, d, n, bad[0][1], bad[0][0], bad[-1][0]))
