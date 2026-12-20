#!/usr/bin/env python3
"""How even a steady movement is in a --picture-log (docs/M2_HIGHFPS.md section 11).

usage: even.py PICTURE_LOG --from VBLANK --to VBLANK [--hz N]

Over the pictures of those vblanks, in which the camera turns or walks at one speed: the mean step from picture to
picture, and the largest distance of a step from it in percent of it, for the view's turn (degrees) and the eye's
travel (units). 0 is perfectly even. --hz N: the pictures of a real time run (--realtime) are not evenly spaced, so each
step is measured per 1/N second of its own time.
"""
import math
import sys

from judder import load, signal


def even(rows, kind, hz=0):
    """(pictures, mean step, largest deviation in percent), or None when the signal does not move"""
    sig = signal(rows, kind)
    steps = []
    for i in range(1, len(rows)):
        if sig[i] is None or sig[i - 1] is None:
            continue
        step = math.sqrt(sum((a - b) ** 2 for a, b in zip(sig[i], sig[i - 1])))
        if hz:
            step *= 1e9 / hz / (rows[i]['ns'] - rows[i - 1]['ns'])
        steps.append(step)
    mean = sum(steps) / len(steps) if steps else 0.0
    if mean < 1e-4:
        return None
    return len(steps), mean, 100.0 * max(abs(s - mean) for s in steps) / mean


def main():
    args = sys.argv[1:]

    def option(name, default):
        return int(args[args.index(name) + 1]) if name in args else default
    rows = load(args[0], option('--from', 0), option('--to', 1 << 40))
    for kind, name in (('rot', 'turn'), ('eye', 'walk')):
        r = even(rows, kind, option('--hz', 0))
        print('%s: %s' % (name, 'not moving' if r is None else
                          '%d pictures, mean step %.4f, largest deviation %.2f%%' % r))
    return 0


if __name__ == '__main__':
    sys.exit(main())
