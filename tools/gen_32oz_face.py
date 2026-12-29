#!/usr/bin/env python3
"""Make 32oz/32oz.svg.make: the instructions the unit puts 32oz's page together from (open-field's pictures of
the second kind: the head and the foot of the unit's own tempo.svg, and our own bytes between them).

    python3 -I tools/gen_32oz_face.py

The page holds nothing but places for text, in the unit's own letters (op1f_text_set), each a group with one upright
stroke 15 px tall whose colour is the text's. Under the texts lie the keys' four pills, their arrows, the list's head and
the boxes behind a list's row and a name's letter, shapes of our own. Everything else is painted by 32oz.cpp on the
frame's canvas, so the page has no art of the unit's in it. 32oz.cpp names the places by their ids; where they stand is only here.
Standard library only.
"""

import os

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "32oz", "32oz.svg.make")
OUT_H = os.path.join(HERE, "..", "32oz", "32oz_face.h")

# The unit's palette (content/display/palette.svg): the knobs' colours, and the greys
BLUE, OCHRE, GREY, ORANGE = "#3C6087", "#8A653C", "#545E69", "#CC1F00"
LIGHT, DARK = "#A2A4A6", "#545E69"
WHITE = "#CDD0C2"                                    # the picked row, a name being made, and the letters on its pills
NAME_PILLS = {1: "#2B4261", 2: "#8A653A", 4: "#E62910"}   # the unit's while a name is made: blue, ochre and red; its third is PILL
PILL = "#A2A4A6"                                     # all four the unit's grey one, black letters on them
BLACK = "#000005"

# id, colour, x, y of the letters' top. The alignment is 32oz.cpp's (left, centre or right of x).
PLACES = [
    # the main page has its texts where the advanced pages have them, but for the one at the top right
    ("mnt", BLUE, 460, 12, "r"), ("mck", BLUE, 20, 12, "l"),   # the morph's number; with shift the choke group, in the morph's place
    ("mnr", ORANGE, 460, 12, "r"), ("amr", ORANGE, 460, 32, "r"),   # a word on what happened, there and on the advanced pages
    # the advanced pages: the sound's two sides, the page's name and the morph, the three knobs it edits, the keys
    ("ma", LIGHT, 20, 12, "l"), ("mad", DARK, 20, 12, "l"), ("mb", LIGHT, 123, 12, "l"), ("mbd", DARK, 123, 12, "l"),
    ("apg", GREY, 460, 12, "r"), ("amo", BLUE, 460, 32, "r"),
    ("a1n", OCHRE, 100, 153, "c"), ("a1v", LIGHT, 100, 172, "c"),
    ("a2n", GREY, 240, 153, "c"), ("a2v", LIGHT, 240, 172, "c"),
    ("a3n", ORANGE, 380, 153, "c"), ("a3v", LIGHT, 380, 172, "c"),
    # what T1 to T4 do, small letters in the middle of their pills, and the page's number between them
    ("t1", BLACK, 37, 205, "c", 10), ("t2", BLACK, 173, 205, "c", 10), ("tc", DARK, 240, 205, "c", 10), ("t3", BLACK, 307, 205, "c", 10),
    ("t4", BLACK, 442, 205, "c", 10),
    # while a name is made: light letters on the coloured pills, as the unit's own
    ("n1", WHITE, 37, 205, "c", 10), ("n2", WHITE, 173, 205, "c", 10), ("n4", WHITE, 442, 205, "c", 10),
    # the PO-32 page: the entry of the list ochre picks, the half pad grey picks and its sound, orange's send, what a hold does
    ("g1n", OCHRE, 20, 130, "l"), ("g1v", LIGHT, 20, 151, "l", 10),
    ("g2n", GREY, 460, 66, "r"), ("g2a", LIGHT, 460, 87, "r", 10),
    ("g3n", ORANGE, 460, 130, "r"), ("g3v", LIGHT, 460, 151, "r", 10), ("gb", LIGHT, 20, 200, "l"),
    # the list: its head, what ochre, grey and orange do, a word on what happened, its rows and the row picked
    ("lh", BLACK, 384, 8, "c"), ("l1n", OCHRE, 194, 28, "l"), ("l1v", LIGHT, 194, 49, "l", 10),
    ("l2n", GREY, 194, 76, "l"), ("l2v", LIGHT, 194, 97, "l", 10), ("l3n", ORANGE, 194, 124, "l"), ("l3v", LIGHT, 194, 145, "l", 10),
    ("lw", ORANGE, 12, 184, "l", 10),
] + [("r%d" % i, OCHRE, 297, 42 + i * 22, "l") for i in range(7)] + [("rs", WHITE, 297, 42, "l"),
    # three twins of a name being made, that only measure
    ("nmz", WHITE, 20, 84, "l"), ("nmy", WHITE, 20, 84, "l"), ("nml", WHITE, 20, 84, "l"),
]

HEAD = (b"from tempo.svg 43996 eb050950\n", 371)     # the unit's tempo.svg, its first 371 bytes: the svg's opening
FOOT = (43989, 7)                                    # and its last 7: </svg>


def placeholder(pid, colour, x, y, align, tall=15):
    return '<g id="%s"><path fill="none" stroke="%s" stroke-width="1.3" stroke-linecap="square" d="M%d,%dV%d"/></g>\n' % (
        pid, colour, x, y + tall, y)


def shapes():
    """The pills where the unit's own stand, their arrows, and three boxes 32oz.cpp moves and stretches."""
    out = []
    for i, x in enumerate((9.3, 145.3, 279.6, 415)):
        out.append('<g id="pl%d"><line fill="none" stroke="%s" stroke-width="20" stroke-linecap="round" x1="%s" y1="210" x2="%s" y2="210"/></g>' % (i + 1, PILL, x, round(x + 55, 1)))
    for i, x in ((1, 9.3), (2, 145.3), (4, 415)):
        out.append('<g id="nl%d"><line fill="none" stroke="%s" stroke-width="20" stroke-linecap="round" x1="%s" y1="210" x2="%s" y2="210"/></g>' % (i, NAME_PILLS[i], x, round(x + 55, 1)))
    for name, colour, x, way in (("ar2", BLACK, 173, -1), ("ar3", BLACK, 307, 1)):
        out.append('<g id="%s"><path fill="none" stroke="%s" stroke-width="2" d="M%d,210H%dM%d,205L%d,210L%d,215"/></g>' % (
            name, colour, x - 6 * way, x + 6 * way, x + way, x + 6 * way, x + way))
    out.append('<g id="lhb"><path fill="%s" d="M294,3H474C476.5,3,478,4.5,478,7V23C478,25.5,476.5,27,474,27H294C291.5,27,290,25.5,290,23V7C290,4.5,291.5,3,294,3z"/></g>' % OCHRE)
    out.append('<g id="lrb"><path fill="#0E1C26" d="M292,38H474V60H292z"/></g>')
    out.append('<g id="cur"><path fill="%s" d="M0,0H1V21H0z"/></g>' % OCHRE)
    return "\n".join(out) + "\n"


def main():
    ids = [p[0] for p in PLACES]
    assert len(ids) == len(set(ids)) and all(len(i) <= 5 and "_x" not in i for i in ids)
    literal = (shapes() + "".join(placeholder(*p) for p in PLACES)).encode("ascii")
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
