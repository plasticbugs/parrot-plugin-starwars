#!/usr/bin/env python3
"""swnv.py -- the switches' copies in Star Wars' X2212, for the tests (the
layout and the checksum are src/swopts.h's).

    swnv.py show FILE     the copies in a starwars.nv (the plugin's file:
                          "NSW1", the X2212's 256 nibbles, its own 4 bytes)
                          or in MAME's 256-byte nvram/starwars/x2212, on one
                          line: "dsw0 9b dsw1 02 both copies, sums ok"
    swnv.py make FILE DSW0 DSW1 [--bad 00|90]
                          a new starwars.nv: both copies DSW0 DSW1 (hex)
                          with their sums (--bad: that copy's sum one off),
                          the rest of the X2212 blank ($F), as a new X2212
    swnv.py x2212 FILE OUT
                          a starwars.nv's X2212 as MAME's nvram/starwars/x2212
"""
import sys

MAGIC = b"NSW1"
COPIES = (0x00, 0x90)


def check(b):
    s, c = 0, 1
    for n in b[:6]:
        s += (n & 15) + c
        c, s = s >> 8, s & 255
    return (s + c) & 255


def good(b):
    return check(b) == ((b[6] & 15) << 4 | (b[7] & 15))


def x2212(path):
    d = open(path, "rb").read()
    if len(d) == 256:
        return bytearray(d)
    if len(d) >= 512 and d[:4] == MAGIC:
        return bytearray(d[4:260])
    sys.exit("%s: neither a starwars.nv nor MAME's x2212" % path)


def copy(nv, at):
    b = nv[at:at + 8]
    return ((b[2] & 15) << 4 | (b[3] & 15)), ((b[0] & 15) << 4 | (b[1] & 15)), good(b)


def show(nv):
    (a0, a1, ag), (b0, b1, bg) = copy(nv, 0x00), copy(nv, 0x90)
    if (a0, a1, ag) == (b0, b1, bg):
        return "dsw0 %02x dsw1 %02x both copies, sums %s" % (a0, a1, "ok" if ag else "BAD")
    return "copy $00: dsw0 %02x dsw1 %02x sum %s, copy $90: dsw0 %02x dsw1 %02x sum %s" % (
        a0, a1, "ok" if ag else "BAD", b0, b1, "ok" if bg else "BAD")


def main():
    a = sys.argv[1:]
    if len(a) == 2 and a[0] == "show":
        print(show(x2212(a[1])))
    elif len(a) in (4, 6) and a[0] == "make":
        dsw0, dsw1 = int(a[2], 16), int(a[3], 16)
        nv = bytearray(b"\x0f" * 256)
        for at in COPIES:
            b = [dsw1 >> 4, dsw1 & 15, dsw0 >> 4, dsw0 & 15, 0, 0]
            s = check(b)
            if a[4:] == ["--bad", "%02x" % at]:
                s = (s + 1) & 255
            nv[at:at + 8] = bytes(b + [s >> 4, s & 15])
        open(a[1], "wb").write(MAGIC + bytes(nv) + bytes([1, 1, 2, 0]) + bytes(512 - 264))
    elif len(a) == 3 and a[0] == "x2212":
        open(a[2], "wb").write(bytes(x2212(a[1])))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
