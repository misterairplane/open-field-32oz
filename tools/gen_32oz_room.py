#!/usr/bin/env python3
"""Makes 32oz_lcd.h: the main page's picture, a room where the gear plays itself, drawn as a pocket game's LCD is: every
thing has a few fixed places, each a segment, and jumps from one to another.

    python3 -I tools/gen_32oz_room.py
"""
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "32oz", "32oz_lcd.h")
W, H, Q = 480, 224, 4


def oval(x, y, rx, ry=None, a0=0, a1=360, n=40):
    ry = rx if ry is None else ry
    return [(x + rx * math.cos(math.radians(a0 + (a1 - a0) * i / n)), y + ry * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]


def turn(pts, cx, cy, deg):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return [(cx + (x - cx) * c - (y - cy) * s, cy + (x - cx) * s + (y - cy) * c) for x, y in pts]


def box(x0, y0, x1, y1, r=3):
    out = []
    for cx, cy, a in ((x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180), (x1 - r, y0 + r, 270)):
        out += oval(cx, cy, r, r, a, a + 90, 6)
    return out + [out[0]]


def raster(ops):
    """ops: (fill or cut, polygon) or (line, points, width). Answers x, y, w, h and the mask."""
    pts = [p for o in ops for p in o[1]]
    x0, x1 = max(0, int(min(p[0] for p in pts)) - 3), min(W, int(max(p[0] for p in pts)) + 4)
    y0, y1 = max(0, int(min(p[1] for p in pts)) - 3), min(H, int(max(p[1] for p in pts)) + 4)
    w, h = (x1 - x0) * Q, (y1 - y0) * Q
    g = bytearray(w * h)
    for o in ops:
        v = 0 if o[0] in ("cut", "cutline") else 1
        pp = [((x - x0) * Q, (y - y0) * Q) for x, y in o[1]]
        if o[0] in ("fill", "cut"):
            for j in range(h):
                y, xs = j + .5, []
                for (ax, ay), (bx, by) in zip(pp, pp[1:] + pp[:1]):
                    if (ay <= y) != (by <= y):
                        xs.append(ax + (y - ay) * (bx - ax) / (by - ay))
                xs.sort()
                for a, b in zip(xs[::2], xs[1::2]):
                    for i in range(max(0, round(a)), min(w, round(b))):
                        g[j * w + i] = v
        else:
            r = o[2] * Q / 2
            for (ax, ay), (bx, by) in zip(pp, pp[1:]):
                dx, dy = bx - ax, by - ay
                d2 = dx * dx + dy * dy or 1e-9
                for j in range(max(0, int(min(ay, by) - r)), min(h, int(max(ay, by) + r) + 2)):
                    for i in range(max(0, int(min(ax, bx) - r)), min(w, int(max(ax, bx) + r) + 2)):
                        t = min(1, max(0, ((i + .5 - ax) * dx + (j + .5 - ay) * dy) / d2))
                        if (i + .5 - ax - t * dx) ** 2 + (j + .5 - ay - t * dy) ** 2 <= r * r:
                            g[j * w + i] = v
    out = bytes(min(255, 16 * sum(g[(y * Q + j) * w + x * Q + i] for j in range(Q) for i in range(Q))) for y in range(y1 - y0) for x in range(x1 - x0))
    return x0, y0, x1 - x0, y1 - y0, out


PEN = 2.0
SEGS = []            # name, colour, ops


# The rules of the unit's own cwo, grid and punch pictures: what stands still is a line, two pixels, a small detail 1.3; what is
# struck is solid and red; the ground is dark teal.
FINE = 1.3


def L(pts, w=PEN):
    return ("line", pts, w)


def F(pts):
    return ("fill", pts)


def C(pts):
    return ("cut", pts)


def CL(pts, w=PEN):
    return ("cutline", pts, w)


def seg(name, colour, *ops):
    SEGS.append((name, colour, list(ops)))


def turned(ops, cx, cy, deg, dx=0, dy=0):
    return [(o[0], [(x + dx, y + dy) for x, y in turn(o[1], cx, cy, deg)]) + tuple(o[2:]) for o in ops]


def rays(x, y, r0, r1, angles, w=PEN):
    return [L([(x + r0 * math.cos(math.radians(a)), y + r0 * math.sin(math.radians(a))), (x + r1 * math.cos(math.radians(a)), y + r1 * math.sin(math.radians(a)))], w) for a in angles]


def drum(x, y0, y1, w, zig=0):
    ops = [L(box(x - w, y0, x + w, y1, 3)), L([(x - w, y0 + 4.5), (x + w, y0 + 4.5)], FINE), L([(x - w, y1 - 4.5), (x + w, y1 - 4.5)], FINE)]
    if zig:
        ops.append(L([(x - w + 2 + (2 * w - 4) * i / zig, y0 + 5 if i % 2 else y1 - 5) for i in range(zig + 1)], FINE))
    return ops


FLOOR, TABLE = 146, 112
SN, HT = 108, 372            # the snare's and the hats' middle: room between them and the box for the sound's lines
# ---- the furniture
seg("ROOM", "TEAL", L([(4, FLOOR + 1.5), (476, FLOOR + 1.5)]))
seg("TABLE", "OCHRE", L([(78, TABLE), (402, TABLE)]), L([(90, TABLE), (86, FLOOR)]), L([(390, TABLE), (394, FLOOR)]))
# ---- the lamp: a solid shade, its bulb a line
lamp = [L([(240, 0), (240, 19)], FINE), F([(234, 18), (246, 18), (263, 36), (217, 36)]), L(oval(240, 35, 7, 6, 0, 180))]
for i, a in enumerate((20, 0, -20)):
    seg("LAMP_%d" % i, "OCHRE", *turned(lamp, 240, 0, a))
# ---- the groovebox: its keys are the 24 sounds, its knobs the page's four
seg("BOX", "GREY", L(box(162, 61, 318, TABLE - 3, 5)), L(box(170, 68, 224, 89, 2.5), FINE))
# a low sound's lines, out of its two sides
seg("WAVE", "ORANGE", *rays(168, 85, 16, 25, (145, 180, 215), 2))
seg("WAVE_R", "ORANGE", *rays(312, 85, 16, 25, (-35, 0, 35), 2))
seg("TUBE_HIT", "ORANGE", L(box(170, 68, 224, 89, 2.5), 2.2))
# ---- on it: the cowbell, stood on its head it is a glass, the drink in it blue. A hit's stick bumps it and red drops fly; a
# low sound makes it hop, one blue drop out of the side it leans to, or straight up
def drop(x, y, deg, r=1.8):
    """A drop flying off to `deg`, its tail behind it."""
    a = math.radians(deg)
    return F(oval(x, y, r, r, deg - 125, deg + 125, 18) + [(x - 3 * r * math.cos(a), y - 3 * r * math.sin(a))])


def glass(deg=0, up=0, px=186):
    """Its outline, leant by `deg` on its foot at `px`, `up` over the box."""
    return [(x, y - up) for x, y in turn([(177, 43), (181, 59), (191, 59), (195, 43)], px, 59, deg)]


def drink(g, slope=0, waves=0, high=0):
    """What is in it: solid, its top `slope`d and in `waves` waves of `high`."""
    top, foot, foot2, top2 = g
    cx, cy = (top[0] + foot[0] + foot2[0] + top2[0]) / 4, (top[1] + top2[1]) * .28 + (foot[1] + foot2[1]) * .22
    ends = []
    for (ax, ay), (bx, by) in ((top, foot), (top2, foot2)):
        t = (cy + slope * (ax - cx) - ay) / ((by - ay) - slope * (bx - ax))
        ends.append((ax + (bx - ax) * t, ay + (by - ay) * t))
    (x0, y0), (x1, y1) = ends
    n = 40 if waves else 1
    return F([(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n - high * math.sin(2 * math.pi * waves * i / n)) for i in range(n + 1)] + [foot2, foot])


def outline(g):
    return L(g + g[:1])


seg("DRINK", "BLUE", drink(glass()))
seg("BELL", "GREY", outline(glass()))
bumped = glass(9, 0, 191)
seg("BUMP_DRINK", "BLUE", drink(bumped, .1, 2, 1.7))
seg("BELL_BUMP", "GREY", outline(bumped))
seg("BELL_HIT", "ORANGE", *turned([L([(173, 48), (153, 48)], 2.2), F(oval(174, 48, 3))], 174, 48, 8), drop(186, 33, -110), drop(194, 30, -80), drop(201.5, 35, -45))
# left, straight up, right
HOPS = [(-9, 4, -1), (0, 6, 0), (9, 4, 1)]
for i, (deg, up, side) in enumerate(HOPS):
    g = glass(deg, up)
    if side:
        tip = g[3] if side > 0 else g[0]
        ops = drink(g, -.16 * side, 1.5, .9 * side), drop(tip[0] + 5.5 * side, tip[1] - 7, -90 + 40 * side, 2)
    else:
        ops = drink(g, 0, 1.5, -1.3), drop(186, g[0][1] - 7, -90, 2)
    seg("HOP_DRINK_%d" % i, "BLUE", *ops)
for i, (deg, up, side) in enumerate(HOPS):
    seg("HOP_%d" % i, "GREY", outline(glass(deg, up)))
# ---- two hands over the hats, there for a clap alone: three fingers and a thumb each, one line, open at the wrist; the
# front one hides what it covers of the other. Measured in half a finger's width, `u`.
def hand(x, y, deg, u, pen, front):
    first = [(-3, 0), (-3, -9)] + oval(-2, -9, 1, 1, 180, 298, 10)
    middle = [(-1, -5.2), (-1, -9.8)] + oval(0, -9.8, 1, 1, 180, 360, 14) + [(1, -5.2)]
    last = oval(2, -9, 1, 1, 242, 360, 10) + [(3, -3.5), (4.53, -5.03)] + oval(5.2, -4.35, .95, .95, 225, 405, 14) + [(3, -.8), (3, 0)]
    at = lambda q: [(x + a, y + b) for a, b in turn([(c * u, (d + 4.5) * u) for c, d in q], 0, 0, deg)]
    if not front:
        return [L(at(q), pen) for q in (middle, last)]
    whole = at(first + oval(0, -9.8, 1, 1, 180, 360, 14) + last)
    wrist = at([(-3, -1), (3, -1), (4.2, 1.6), (4.2, 3.5), (-3, 3.5)])
    return [CL(whole + whole[:1], pen + 2.6), C(whole), C(wrist)] + [L(at(q), pen) for q in (first, middle, last)]


CLAP_X, CLAP_Y, CLAP_U = 374, 42, 2.6
seg("CLAP", "GREY", *hand(CLAP_X + 2.15 * CLAP_U, CLAP_Y - 1.5 * CLAP_U, -40, CLAP_U, 2, 0), *hand(CLAP_X - 2.15 * CLAP_U, CLAP_Y + 1.5 * CLAP_U, -40, CLAP_U, 2, 1))
seg("CLAP_LINES", "ORANGE", *rays(CLAP_X, CLAP_Y, 7.4 * CLAP_U + 3, 9.2 * CLAP_U + 3, (-172, -158, -144, -92, -78, -64), 1.8))


# ---- the snare; its stick is there for a hit alone
seg("SNARE", "GREY", *drum(SN, 91, 109, 22, 8))
stick = lambda x, d: [L([(x, 88), (x - d * 26, 88)], 2.4), F(oval(x, 88, 2.8, 2.2))]
seg("LEFT_HIT", "ORANGE", *turned(stick(SN - 6, 1), SN - 6, 88, 14, 0, -2), *rays(SN - 6, 86, 7, 12, (-110, -80, -50), 1.8))
# the rim: the stick's side on the drum's edge, its tip over the head, the lines above where they meet
RIM_X, RIM_Y, RIM_A = SN - 21, 89.2, -17
seg("RIM", "ORANGE", *turned([L([(RIM_X - 13, RIM_Y), (RIM_X + 13, RIM_Y)], 2.4), F(oval(RIM_X + 13, RIM_Y, 2.8, 2.2))], RIM_X, RIM_Y, RIM_A), *rays(RIM_X, RIM_Y, 6, 12, (-125, -95, -65), 1.8))
# ---- the hats, which play the cymbals too: seen from the side, flat, a gap between the two
def cymbal(y, up, bell=3.4):
    """Its rim at y, bowed up (1) or down (-1). One shape for both, at rest and struck."""
    n, pts = 60, []
    for i in range(n + 1):
        t = -25 + 50 * i / n
        pts.append((HT + t, y - up * (1.4 + 2.2 * (1 - (t / 25) ** 2) + (bell * math.sqrt(1 - (t / 7) ** 2) if abs(t) < 7 else 0))))
    return F([(HT - 25, y)] + pts + [(HT + 25, y)])


seg("HAT_STAND", "GREY", cymbal(91.5, -1), L([(HT, 98), (HT, TABLE - 1)]), L([(HT - 8, TABLE - 2), (HT + 8, TABLE - 2)]))
seg("HAT_SHUT", "GREY", cymbal(88, 1))
seg("HAT_HIT", "ORANGE", cymbal(89.5, 1))
seg("HAT_HIT_LINES", "ORANGE", *rays(HT, 84, 9, 14, (-125, -55), 1.8))
seg("HAT_OPEN", "ORANGE", *turned([cymbal(83.5, 1)], HT, 83.5, -11))     # open on one side
seg("HAT_RIDE", "ORANGE", cymbal(86, 1))
seg("HAT_RIDE_LINES", "ORANGE", *rays(HT, 82, 13, 19, (-130, -90, -50), 1.8))
seg("HAT_CRASH", "ORANGE", cymbal(77, 1))
seg("HAT_CRASH_LINES", "ORANGE", *rays(HT, 74, 15, 23, (-150, -120, -90, -60, -30), 2))
# ---- under the table: tambourine, two congas, claves, a plug, a spring, a star
tamb = [L(oval(134, 131, 10))] + [F(oval(134 + 10 * math.cos(math.radians(a)), 131 + 10 * math.sin(math.radians(a)), 2.7)) for a in range(18, 378, 72)]
seg("TAMB", "GREY", *turned(tamb, 134, 131, 0, 0, 1))
seg("TAMB_HIT", "ORANGE", *turned(tamb, 134, 131, 36, 7, -3))
for i, x in enumerate((172, 198)):
    seg("CONGA_%d" % (i + 1), "GREY", L([(x - 9, 123), (x - 10, 132), (x - 6, FLOOR - 1), (x + 6, FLOOR - 1), (x + 10, 132), (x + 9, 123), (x - 9, 123)]), L([(x - 9.5, 127), (x + 9.5, 127)], FINE))
    seg("CONGA_%d_HIT" % (i + 1), "ORANGE", *rays(x, 126, 7, 11, (-135, -90, -45), 1.8), F(oval(x, 135, 4)))
clave = lambda x, y, a: turned([L([(x - 11, y), (x + 11, y)], 4)], x, y, a)
seg("CLAVE", "GREY", *clave(230, 142, 0), *clave(232, 135, 0))
seg("CLAVE_HIT", "ORANGE", *clave(231, 131, 28), *clave(231, 131, -28))
seg("PLUG", "GREY", L([(262, TABLE + 1), (262, 122), (258, 127), (258, 130)], FINE), L(box(254, 130, 262, 139, 1.5), FINE), L([(258, 139), (258, 144)]))
seg("PLUG_HIT", "ORANGE", F([(274, 118), (266, 131), (271, 131), (267, 143), (279, 127), (273, 127), (279, 118)]))
spring = lambda x, y0, y1, w=7: [L([(x + (w if i % 2 else -w), y0 + (y1 - y0) * i / 7) for i in range(8)], 1.8), L([(x - w - 2, y0 - 2), (x + w + 2, y0 - 2)], 2.4)]
seg("SPRING", "GREY", *spring(300, 133, 145))
seg("SPRING_HIT", "ORANGE", *spring(300, 120, 145))
seg("STAR", "GREY", L(oval(338, 132, 4)))
seg("STAR_HIT", "ORANGE", *rays(338, 132, 7, 13, range(0, 360, 45), 2.4))
# ---- the page's knobs: a pointer in eleven places
for i in range(11):
    a = math.radians(135 + 27 * i)
    seg("POINT_%d" % i, "BLACK", L([(8 + 2 * math.cos(a), 8 + 2 * math.sin(a)), (8 + 6 * math.cos(a), 8 + 6 * math.sin(a))], 2))
seg("KNOB", "LIGHT", F(oval(8, 8, 7.4)))


def main():
    masks, rows = bytearray(), []
    for name, colour, ops in SEGS:
        x, y, w, h, m = raster(ops)
        rows.append("{%d,%d,%d,%d,%d}" % (x, y, w, h, len(masks)))
        masks.extend(m)
    text = ["// Made by tools/gen_32oz_room.py: never edit by hand. The main page's room: a mask for each place a thing can be in.", "#pragma once",
            "enum { %s, R_PARTS };" % ", ".join("R_" + n for n, _, _ in SEGS), "struct LcdPart { unsigned short x, y, w, h; unsigned at; };",
            "static const LcdPart LCD_PART[R_PARTS] = {%s};" % ",".join(rows), "enum { SEG_LIGHT, SEG_GREY, SEG_OCHRE, SEG_ORANGE, SEG_BLUE, SEG_BLACK, SEG_TEAL };",
            "static const unsigned char LCD_INK[R_PARTS] = {%s};" % ",".join("SEG_" + c for _, c, _ in SEGS), "static const unsigned char LCD_MASK[%d] = {" % len(masks)]
    text += [",".join(map(str, masks[i:i + 40])) + "," for i in range(0, len(masks), 40)] + ["};"]
    with open(OUT, "w", encoding="ascii", newline="\n") as f:
        f.write("\n".join(text) + "\n")
    print("wrote", os.path.relpath(OUT), "%d parts, %d bytes" % (len(SEGS), len(masks)))


if __name__ == "__main__":
    main()
