#!/usr/bin/env python3
"""shields.py PICTURE.png KIT -- the shields left, read from a picture of
the console's screen (256 x 192, a snap of test/run.sh's model) during a
game: the digit above SHIELD at the top of the screen (6 to 9, what a game
starts with), "none" without one.

The digit is 5 x 5 pixels at x 124, y 6 there, drawn in strokes, read here
by which strokes are lit: the top, middle and bottom bars, and the left and
right sides' upper and lower halves.

KIT is the starter kit's folder, for its tools/png256.py, which reads the
picture.
"""
import os
import sys

sys.path.insert(0, os.path.join(sys.argv[2], "tools"))
import png256  # noqa: E402

X, Y = 124, 6
# the strokes: top, upper left, upper right, middle, lower left, lower right, bottom
AT = ((2, 0), (0, 1), (4, 1), (2, 2), (0, 3), (4, 3), (2, 4))
# the starting shields' digits, as the game draws them (6 has no top bar, 9 no bottom)
DIGITS = {"0101111": "6", "1010010": "7", "1111111": "8", "1111010": "9"}

w, h, rows = png256.read(sys.argv[1])
lit = "".join("1" if rows[Y + y][X + x] != (0, 0, 0) else "0" for x, y in AT)
print("none" if lit == "0000000" else DIGITS.get(lit, "? (%s)" % lit))
