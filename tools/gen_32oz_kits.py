#!/usr/bin/env python3
"""Make 32oz's eight factory kits: 32oz/32oz_kits.h (what the engine loads into a drum sound when it holds no kit
of its own yet, and what its ninth page loads).

    python3 -I tools/gen_32oz_kits.py

A kit is 24 drum sounds, one a key from the keyboard's lowest F up. Each sound has an A and a B side of the PO-32
voice's 21 values (libpo's 0.0 to 1.0, kept as 0 to 255 here and opened to 0 to 4095 on the unit) and a morph between
them. The sounds are made from a few kinds of drum, each with its A and its B, and every kit bends them its own way.
Standard library only.
"""

import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_H = os.path.join(HERE, "..", "32oz", "32oz_kits.h")
OUT_DIR = os.path.join(HERE, "..", "32oz")

KEYS = ["wave", "freq", "atk", "dcy", "mmode", "mrate", "mamt", "fmode", "ffreq", "q", "nmode", "natk", "ndcy",
        "mix", "dist", "eqf", "eqg", "level", "ovel", "nvel", "mvel"]
BASE = dict(wave=0, freq=.3, atk=0, dcy=.4, mmode=0, mrate=.4, mamt=.5, fmode=.5, ffreq=.6, q=.25, nmode=0, natk=0,
            ndcy=.3, mix=.5, dist=0, eqf=.5, eqg=.5, level=.82, ovel=0, nvel=0, mvel=0)
SINE, TRI, SAW = 0.0, .5, 1.0                     # the thirds of wave and of each mode
DECAY_M, SINE_M, NOISE_M = 0.0, .5, 1.0
LP, BP, HP = 0.0, .5, 1.0
EXP, LIN, RING = 0.0, .5, 1.0


def sound(**kw):
    s = dict(BASE)
    s.update(kw)
    return s


# The kinds: name, A, B (B as changes to A)
KINDS = {
    "kick": (sound(freq=.14, dcy=.48, mrate=.38, mamt=.76, mix=.04, ffreq=.4, ndcy=.12, level=.86),
             dict(freq=.1, dcy=.6, mamt=.84, dist=.25)),
    "kick2": (sound(freq=.17, dcy=.34, mrate=.46, mamt=.82, mix=.1, fmode=LP, ffreq=.45, ndcy=.08, dist=.08, level=.86),
              dict(freq=.2, dcy=.28, mamt=.9, mrate=.52)),
    "snare2": (sound(wave=SINE, freq=.4, dcy=.2, mrate=.55, mamt=.55, fmode=HP, ffreq=.7, q=.2, nmode=LIN, ndcy=.36,
                     mix=.72),
               dict(freq=.44, ndcy=.3, ffreq=.76, q=.35)),
    "tambo": (sound(wave=SAW, freq=.78, dcy=.06, fmode=BP, ffreq=.84, q=.55, nmode=LIN, natk=.06, ndcy=.3, mix=.88),
              dict(ndcy=.38, ffreq=.88, q=.65)),
    "ride": (sound(wave=SAW, freq=.72, dcy=.62, mmode=SINE_M, mrate=.92, mamt=.58, fmode=HP, ffreq=.8, q=.45,
                   ndcy=.7, mix=.6, eqf=.82, eqg=.58),
             dict(ndcy=.76, mix=.5, ffreq=.84)),
    "sub": (sound(freq=.08, dcy=.7, mrate=.3, mamt=.66, mix=0, level=.86),
            dict(freq=.12, dcy=.55, mamt=.74, eqf=.25, eqg=.7)),
    "snare": (sound(wave=TRI, freq=.33, dcy=.3, mrate=.5, mamt=.62, fmode=BP, ffreq=.64, q=.3, ndcy=.42, mix=.62),
              dict(freq=.37, ndcy=.52, ffreq=.72, mix=.75)),
    "rim": (sound(wave=TRI, freq=.55, dcy=.12, mrate=.6, mamt=.58, fmode=HP, ffreq=.75, ndcy=.12, mix=.35),
            dict(freq=.62, dcy=.08, fmode=BP, q=.6)),
    "clap": (sound(freq=.5, dcy=.1, fmode=BP, ffreq=.6, q=.32, nmode=RING, natk=.04, ndcy=.47, mix=1),
             dict(ndcy=.55, ffreq=.66, q=.42)),
    "hat": (sound(wave=SAW, freq=.75, dcy=.1, fmode=HP, ffreq=.86, q=.22, ndcy=.24, mix=1),
            dict(ndcy=.18, ffreq=.9, q=.4)),
    "openhat": (sound(wave=SAW, freq=.75, dcy=.1, fmode=HP, ffreq=.84, q=.22, ndcy=.5, mix=1),
                dict(ndcy=.62, ffreq=.8, nmode=LIN)),
    "tom": (sound(freq=.24, dcy=.48, mmode=DECAY_M, mrate=.4, mamt=.6, ffreq=.5, ndcy=.2, mix=.15),
            dict(freq=.28, dcy=.55, mamt=.66)),
    "metal": (sound(wave=SAW, freq=.52, dcy=.32, mmode=SINE_M, mrate=.8, mamt=.7, fmode=BP, ffreq=.7, q=.7, ndcy=.3,
                    mix=.4, eqf=.7, eqg=.6),
              dict(mrate=.88, mamt=.78, q=.85)),
    "shaker": (sound(freq=.7, dcy=.05, fmode=HP, ffreq=.8, q=.3, nmode=LIN, natk=.12, ndcy=.24, mix=1),
               dict(natk=.18, ndcy=.3, ffreq=.86)),
    "cymbal": (sound(wave=SAW, freq=.68, dcy=.5, mmode=SINE_M, mrate=.9, mamt=.62, fmode=HP, ffreq=.76, q=.3,
                     ndcy=.66, mix=.82, eqf=.8, eqg=.6),
               dict(ndcy=.74, ffreq=.82, mamt=.66)),
    "blip": (sound(freq=.6, dcy=.18, mrate=.7, mamt=.7, mix=0),
             dict(freq=.7, mamt=.3, dcy=.14)),
    "zap": (sound(wave=TRI, freq=.55, dcy=.35, mrate=.3, mamt=.95, mix=.1, ndcy=.1),
            dict(mamt=.05, freq=.45, mrate=.45)),
    "burst": (sound(freq=.5, dcy=.1, fmode=LP, ffreq=.55, q=.5, nmode=LIN, ndcy=.4, mix=1),
              dict(fmode=HP, ffreq=.7, q=.6, ndcy=.32)),
    "conga": (sound(freq=.32, dcy=.32, mrate=.62, mamt=.6, ffreq=.5, ndcy=.12, mix=.1),
              dict(freq=.38, dcy=.26, mamt=.64)),
    "clave": (sound(freq=.62, dcy=.12, mmode=SINE_M, mrate=.5, mamt=.5, mix=0, eqf=.6, eqg=.6),
              dict(freq=.66, dcy=.09)),
    "sweep": (sound(wave=SAW, freq=.35, dcy=.6, mmode=SINE_M, mrate=.25, mamt=.82, fmode=BP, ffreq=.6, q=.7, ndcy=.55,
                    mix=.3),
              dict(mrate=.4, mamt=.2, ffreq=.4)),
    "bass": (sound(wave=SAW, freq=.18, dcy=.55, mrate=.5, mamt=.54, mix=0, eqf=.3, eqg=.6, level=.78),
             dict(wave=TRI, freq=.2, dcy=.62, dist=.2)),
    "crash": (sound(wave=SAW, freq=.6, dcy=.4, mmode=NOISE_M, mrate=.8, mamt=.6, fmode=HP, ffreq=.72, q=.25,
                    nmode=EXP, ndcy=.78, mix=.88),
              dict(ndcy=.84, ffreq=.66)),
}

# The keyboard, from the lowest F, after Teenage Engineering's own drum layout (kick, kick alt, snare, snare alt, rim,
# clap, tambourine, ., closed hat, kick, open hat, ., ., ride, ., crash); the keys it leaves open hold the rest. A sound:
# its kind, how far its pitch is pushed, its name
LAYOUT = [
    ("kick", 0, "kick"), ("kick2", 0, "kick 2"), ("snare", 0, "snare"), ("snare2", 0, "snare 2"), ("rim", 0, "rim"),
    ("clap", 0, "clap"), ("tambo", 0, "tambo"), ("tom", -.04, "tom 1"), ("hat", 0, "closed hat"), ("sub", 0, "sub kick"),
    ("openhat", 0, "open hat"), ("tom", 0, "tom 2"), ("tom", .05, "tom 3"), ("ride", 0, "ride"), ("metal", 0, "metal"),
    ("crash", 0, "crash"), ("conga", 0, "conga 1"), ("conga", .06, "conga 2"), ("clave", 0, "clave"), ("blip", 0, "blip"),
    ("zap", 0, "zap"), ("burst", 0, "burst"), ("sweep", 0, "sweep"), ("bass", 0, "bass"),
]
# Each sound's choke group in the factory kits (0: off)
CHOKE = [0] * 24

# Each kit's character: a function on a sound's values
def deep(s):
    s["freq"] -= .04; s["dcy"] += .06; s["ndcy"] += .04; s["eqf"] = .3; s["eqg"] = max(s["eqg"], .58)


def dust(s):
    s["dist"] = max(s["dist"], .28); s["ffreq"] -= .06; s["mix"] = min(1, s["mix"] + .1); s["level"] -= .04


def metal(s):
    s["nmode"] = RING; s["fmode"] = BP; s["q"] = max(s["q"], .6); s["mmode"] = SINE_M; s["mrate"] = max(s["mrate"], .75)


def tight(s):
    s["dcy"] -= .08; s["ndcy"] -= .08; s["freq"] += .02


def boom(s):
    s["dcy"] += .12; s["ndcy"] += .1; s["dist"] = max(s["dist"], .12); s["eqf"] = .2; s["eqg"] = .66


def glass(s):
    s["wave"] = SINE; s["freq"] += .1; s["mmode"] = SINE_M; s["mix"] *= .5; s["dcy"] += .04; s["q"] = max(s["q"], .5)


def noise(s):
    s["mix"] = min(1, s["mix"] + .3); s["nmode"] = LIN if s["nmode"] == EXP else s["nmode"]; s["ndcy"] += .05


def lofi(s):
    s["dist"] = max(s["dist"], .2); s["eqf"] = .78; s["eqg"] = .3; s["fmode"] = LP if s["fmode"] == HP else s["fmode"]


KITS = [("deep", deep), ("dust", dust), ("metal", metal), ("tight", tight), ("boom", boom), ("glass", glass),
        ("noise", noise), ("lo-fi", lofi)]

# sensible, the first kit (the one a drum sound gets when it holds no 32oz kit), in deep's place: deep, with each
# sound's A-side level balanced by ear on an OP-1 Field, 0 to 4095 as the unit keeps them. Its B sides are deep's.
SENSIBLE_LEVEL_A = [3235, 3517, 3726, 3153, 3357, 3357, 3357, 3357, 3194, 3517, 3112, 3276, 3235, 2048, 2907, 2580,
                    2989, 3235, 3276, 3317, 2826, 3071, 2826, 3030]
LEVEL = KEYS.index("level")


def open12(v):
    return (v << 4) | (v >> 4)                    # 0 .. 255 to 0 .. 4095, as the unit opens a value

def clamp01(v):
    return 0.0 if v < 0 else 1.0 if v > 1 else v


def to_bytes(s):
    return [round(clamp01(s[k]) * 255) for k in KEYS]


def make_kit(character):
    sounds = []
    for kind, push, name in LAYOUT:
        a = dict(KINDS[kind][0])
        b = dict(a)
        b.update(KINDS[kind][1])
        for s in (a, b):
            s["freq"] += push
            character(s)
        sounds.append((name, to_bytes(a), to_bytes(b)))
    return sounds


def main():
    kits = [(n, make_kit(c)) for n, c in KITS]
    levels = [[(open12(a[LEVEL]), open12(b[LEVEL])) for _, a, b in sounds] for _, sounds in kits]
    deep_sounds = kits[0][1]
    kits[0] = ("sensible", [(n, a[:LEVEL] + [la >> 4] + a[LEVEL + 1:], b)
                            for (n, a, b), la in zip(deep_sounds, SENSIBLE_LEVEL_A)])
    levels[0] = [(la, levels[0][i][1]) for i, la in enumerate(SENSIBLE_LEVEL_A)]
    lines = ["// Made by tools/gen_32oz_kits.py: never edit by hand. 32oz's factory kits: 24 sounds each, A and B, the",
             "// PO-32 voice's 21 values in libpo's order, 0 to 255 (the unit opens them to 0 to 4095); each sound's level",
             "// of A and B at the unit's own 0 to 4095 (OZ32_LEVEL, in place of the level of OZ32_KIT); each sound's",
             "// choke group. The first kit is the one a drum sound gets when it holds no 32oz kit.",
             "#pragma once",
             "enum { OZ32_KITS = %d, OZ32_SOUNDS = 24 };" % len(kits),
             "static const char OZ32_KIT_NAMES[OZ32_KITS][12] = {%s};" % ", ".join('"%s"' % n for n, _ in kits),
             "static const char OZ32_SOUND_NAMES[OZ32_SOUNDS][12] = {%s};" % ", ".join('"%s"' % s[0] for s in kits[0][1]),
             "static const unsigned char OZ32_CHOKE[OZ32_SOUNDS] = {%s};" % ", ".join(map(str, CHOKE)),
             "static const unsigned char OZ32_KIT[OZ32_KITS][OZ32_SOUNDS][2][%d] = {" % len(KEYS)]
    for name, sounds in kits:
        lines.append("    {   // %s" % name)
        for sname, a, b in sounds:
            lines.append("        {{%s}, {%s}},   // %s" % (", ".join(map(str, a)), ", ".join(map(str, b)), sname))
        lines.append("    },")
    lines.append("};")
    lines.append("static const unsigned short OZ32_LEVEL[OZ32_KITS][OZ32_SOUNDS][2] = {")
    for (name, _), lv in zip(kits, levels):
        lines.append("    {%s},   // %s" % (", ".join("{%d, %d}" % p for p in lv), name))
    lines.append("};")
    lines.append("enum { OZ32_LEVEL_AT = %d };" % LEVEL)
    with open(OUT_H, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print("wrote", os.path.relpath(OUT_H))


if __name__ == "__main__":
    main()
