#!/usr/bin/env python3
"""Make 32oz/32oz.svg.make: the instructions the unit puts 32oz's page together from (open-field's pictures of
the second kind: the head and the foot of the unit's own tempo.svg, and our own bytes between them).

    python3 -I tools/gen_32oz_face.py

The page holds nothing but places for text, in the unit's own letters (op1f_text_set), each a group with one upright
stroke 15 px tall whose colour is the text's. Everything else (the morph rail, the strip of 24 sounds, a sound's
outline on the advanced pages, the cursor of the name) is painted by 32oz.cpp on the frame's canvas, so the page has
no art of the unit's in it. 32oz.cpp names the places by their ids; where they stand is only here.
Standard library only.
"""

import os

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "32oz", "32oz.svg.make")
OUT_H = os.path.join(HERE, "..", "32oz", "32oz_face.h")

# The unit's palette (content/display/palette.svg): the knobs' colours, and the greys
BLUE, OCHRE, GREY, ORANGE = "#4C7DA8", "#AD8959", "#A2A4A6", "#FF3710"
LIGHT, DARK = "#CDD0C2", "#5B6670"

# id, colour, x, y of the letters' top. The alignment is 32oz.cpp's (left, centre or right of x).
PLACES = [
    # the play page: the four knobs in the corners (blue top left, grey top right, ochre bottom left, orange bottom
    # right), the sound's name and its side in the middle, the ends of the morph rail, the hint over T1
    ("pk0n", BLUE, 20, 12, "l"), ("pk0v", LIGHT, 20, 32, "l"),
    ("pk2n", GREY, 460, 12, "r"), ("pk2v", LIGHT, 460, 32, "r"),
    ("pk1n", OCHRE, 20, 150, "l"), ("pk1v", LIGHT, 20, 170, "l"),
    ("pk3n", ORANGE, 460, 150, "r"), ("pk3v", LIGHT, 460, 170, "r"),
    ("pnm", LIGHT, 240, 52, "c"), ("ped", BLUE, 240, 72, "c"),
    ("pa", GREY, 124, 100, "c"), ("pb", GREY, 356, 100, "c"),
    ("phint", DARK, 20, 196, "l"),
    # the advanced pages: the sound and its side, the page's name and the morph, the three knobs it edits, the keys
    ("anm", LIGHT, 20, 12, "l"), ("aed", BLUE, 20, 32, "l"),
    ("apg", GREY, 460, 12, "r"), ("amo", BLUE, 460, 32, "r"),
    ("a1n", OCHRE, 100, 136, "c"), ("a1v", LIGHT, 100, 156, "c"),
    ("a2n", GREY, 240, 136, "c"), ("a2v", LIGHT, 240, 156, "c"),
    ("a3n", ORANGE, 380, 136, "c"), ("a3v", LIGHT, 380, 156, "c"),
    ("t1", GREY, 60, 196, "c"), ("t2", GREY, 178, 196, "c"), ("tc", DARK, 240, 196, "c"), ("t3", GREY, 302, 196, "c"),
    ("t4", GREY, 420, 196, "c"),
    # load kit (page 9): what ochre picks, the kit's name, and what its click does
    ("kk", OCHRE, 240, 52, "c"), ("kv", LIGHT, 240, 76, "c"),
    ("kh", GREY, 240, 140, "c"), ("ki", DARK, 240, 164, "c"),
    # naming: its title, the name and two twins that only measure (hidden), what the knobs do
    ("ntl", GREY, 20, 12, "l"),
    ("nnm", LIGHT, 100, 84, "l"), ("nmz", LIGHT, 100, 84, "l"), ("nmy", LIGHT, 100, 84, "l"),
    ("nb", BLUE, 100, 150, "c"), ("no", OCHRE, 240, 150, "c"), ("nr", ORANGE, 380, 150, "c"),
]

HEAD = (b"from tempo.svg 43996 eb050950\n", 371)     # the unit's tempo.svg, its first 371 bytes: the svg's opening
FOOT = (43989, 7)                                    # and its last 7: </svg>


def placeholder(pid, colour, x, y, align):
    return '<g id="%s"><path fill="none" stroke="%s" stroke-width="1.3" stroke-linecap="square" d="M%d,%dV%d"/></g>\n' % (
        pid, colour, x, y + 15, y)


def main():
    ids = [p[0] for p in PLACES]
    assert len(ids) == len(set(ids)) and all(len(i) <= 5 and "_x" not in i for i in ids)
    literal = "".join(placeholder(*p) for p in PLACES).encode("ascii")
    header = ["// Made by tools/gen_32oz_face.py: never edit by hand. The places for text on 32oz's page, by id, and",
              "// each one's alignment (op1f_text_set's).", "#pragma once",
              "enum { %s, F_COUNT };" % ", ".join("F_" + p[0].upper() for p in PLACES),
              "static const char F_ID[F_COUNT][6] = {%s};" % ", ".join('"%s"' % p[0] for p in PLACES),
              "static const unsigned char F_ALIGN[F_COUNT] = {%s};" % ", ".join(str("lcr".index(p[4])) for p in PLACES)]
    with open(OUT_H, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(header) + "\n")
    size = HEAD[1] + len(literal) + FOOT[1]
    out = b"op1f picture 2\nsize %d\n" % size + HEAD[0] + b"c 0 0 %d\n" % HEAD[1]
    out += b"a %d\n" % len(literal) + literal + b"\n"
    out += b"c 0 %d %d\n" % FOOT
    with open(OUT, "wb") as f:
        f.write(out)
    print("wrote", os.path.relpath(OUT), "%d places, %d bytes made on the unit" % (len(PLACES), size))


if __name__ == "__main__":
    main()
