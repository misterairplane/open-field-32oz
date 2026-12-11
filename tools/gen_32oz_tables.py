#!/usr/bin/env python3
"""Make 32oz/32oz_tables.h: the curves 32oz's voice reads instead of computing them.

    python3 -I tools/gen_32oz_tables.py

Every curve is the PO-32 voice's own mapping as libpo writes it (Eric Lewis's libpo, MIT: core/src/po32_synth.c and
core/src/po32_param_maps.h), evaluated here in double precision at the voice's own rate of 44,100 frames a second.
The voice on the unit has no floating point and no division, so what needs either is read from these tables, with a
straight line between two neighbouring entries.

A parameter is 12 bits, 0 to 4095 (libpo's 0.0 to 1.0). The parameter tables hold 257 entries, one every 1/256 of the
travel. Standard library only.
"""

import math
import os

SR = 44100.0
CELLS = 256
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "32oz", "32oz_tables.h")

Q16 = 65536.0
Q24 = float(1 << 24)
Q30 = float(1 << 30)
LOG2_FLOOR = math.log2(1000.0)          # the envelopes run from 0.001 to 1: 9.9658 octaves


def xs():
    return [k / CELLS for k in range(CELLS + 1)]


def clamp(v, lo, hi):
    return lo if v < lo else hi if v > hi else v


def attack_seconds(x):
    return 0.0 if x <= 0 else x * 0.03981071706 * 10 ** (2.4 * x)


def param_hz(x):
    return 20.0 * 1000.0 ** x


def mod_hz(rate, sine):
    return (2000.0 if sine else 20000.0) * rate * 10 ** ((3.5 if sine else 4.0) * (rate - 1.0))


# --- the curves --------------------------------------------------------------------------------------------------

def t_exp2():
    """2^(k/256) for k 0..256, unsigned Q30 (the octave's fraction)."""
    return [round(2 ** (k / 256.0) * Q30) for k in range(257)]


def t_log2():
    """log2(1 + k/256) for k 0..256, Q16."""
    return [round(math.log2(1 + k / 256.0) * Q16) for k in range(257)]


def t_sine():
    """sin(2 pi k / 1024), k 0..1024, Q15 (32767 at the top)."""
    return [round(clamp(math.sin(2 * math.pi * k / 1024.0) * 32767.0, -32767, 32767)) for k in range(1025)]


def t_attack_rate():
    """log2 of the attack's climb in octaves a frame (9.9658 octaves over the attack time), Q16. The first entry, an
    attack of nothing, is held at the second's; the voice skips an attack shorter than a frame anyway."""
    out = []
    for x in xs():
        x = max(x, 1.0 / CELLS)
        out.append(round(math.log2(LOG2_FLOOR / (attack_seconds(x) * SR)) * Q16))
    return out


def t_mod_decay_rate():
    """Pitch modulation, decay mode: log2 of the fall in octaves a frame of the source from 1 towards 0.001, Q16.
    libpo: coefficient 0.001^(3r / ((1.03 - r) sr)). Rate 0 holds (the voice checks for it)."""
    out = []
    for x in xs():
        x = max(x, 1.0 / CELLS)
        out.append(round(math.log2(LOG2_FLOOR * 3.0 * x / ((1.03 - x) * SR)) * Q16))
    return out


def t_mod_sine_step():
    """Pitch modulation, sine mode: log2 of the phase step (2^32 a turn), Q16. Rate 0 holds."""
    out = []
    for x in xs():
        x = max(x, 1.0 / CELLS)
        out.append(round(math.log2(mod_hz(x, True) / SR * 2 ** 32) * Q16))
    return out


def t_mod_noise_alpha():
    """Pitch modulation, noise mode: the one-pole's alpha, 1 - exp(-2 pi hz / sr), held to 0..1, Q24."""
    out = []
    for x in xs():
        a = 1.0 - math.exp(-2 * math.pi * mod_hz(x, False) / SR)
        out.append(round(clamp(a, 0.0, 1.0) * Q24))
    return out


def t_filter_g():
    """tan(pi f / sr) of the filters' frequency map (20 Hz to 20 kHz, held to 0.45 sr), Q24."""
    out = []
    for x in xs():
        f = min(param_hz(x), 0.45 * SR)
        out.append(round(math.tan(math.pi * f / SR) * Q24))
    return out


def t_mix():
    """The oscillator's and the noise's gain at a balance, Q24 each (libpo's synth_mix_osc_gain and _noise_gain)."""
    osc, noise = [], []
    for x in xs():
        pan = x * 2.0 - 1.0
        o = 1.0 if pan < 0 else (1.0 - pan) * 10 ** (-25.0 * pan / 20.0)
        n = 1.0 if pan >= 0 else (1.0 + pan) * 10 ** (25.0 * pan / 20.0)
        osc.append(round(o * Q24))
        noise.append(round(n * Q24))
    return osc, noise


def t_level():
    """log2 of the output level's gain (dB = 60x - 49 - 1/x), Q16; -40 octaves for silence."""
    out = []
    for x in xs():
        if x < 1e-4:
            out.append(-40 * 65536)
            continue
        db = 60.0 * x - 49.0 - 1.0 / x
        out.append(-40 * 65536 if db < -240.0 else round(db / 20.0 * math.log2(10.0) * Q16))
    return out


def distortion(a):
    """libpo's synth_distort constants for an amount: drive, gain, clip limit, dc bias (the last two for drive < 1)."""
    drive = 200.0 * a * a * a
    if drive <= 0:
        return 0.0, 1.0, 0.0, 0.0
    if drive < 1.0:
        gain = 1.0 - drive / 30.0
        clip = (1.0 + math.sqrt((drive + 3.0) / drive)) / 3.0
        dc = -2.0 / 27.0 * drive - 9.0 / 27.0
        return drive, gain, clip, dc
    gain = 0.2 / (drive - 0.4827586) + 0.58
    return drive, gain, 0.0, 0.0


def t_distortion():
    """Per amount: the gain (Q24) and, for drive < 1, the clip limit and dc bias (Q24). The drive itself is worked out
    on the unit (200 a^3), so the switch between the two curves falls where libpo's does."""
    gain, clip, dc = [], [], []
    for x in xs():
        _, g, c, d = distortion(x)
        gain.append(round(g * Q24))
        clip.append(round(min(c, 100.0) * Q24))
        dc.append(round(d * Q24))
    return gain, clip, dc


def t_ring():
    """Noise envelope, mod (ring) mode: log2 of the triangle's step a frame (Q16; -40 octaves when the period is
    nothing) and the amplitude correction (Q24) of libpo's mod_env_period."""
    step, amp = [], []
    for x in xs():
        if x <= 1e-4:
            step.append(-40 * 65536)
            amp.append(round(Q24))
            continue
        period = (x / SR) * 10000.0 ** x
        corr = 1.0
        if period < 1.5e-3:
            period *= 8.0
            corr = math.sqrt(0.5 / period)
        else:
            period *= 2.0
        step.append(round(math.log2(1.0 / (period * SR)) * Q16))
        amp.append(round(min(corr, 100.0) * Q24))
    return step, amp


# --- writing -----------------------------------------------------------------------------------------------------

def c_array(kind, name, values, per_line=12):
    lines = ["static const %s %s[%d] = {" % (kind, name, len(values))]
    for i in range(0, len(values), per_line):
        lines.append("    " + ", ".join(str(v) + ("u" if kind.startswith("unsigned") else "") for v in values[i:i + per_line]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    mix_osc, mix_noise = t_mix()
    dist_gain, dist_clip, dist_dc = t_distortion()
    ring_step, ring_amp = t_ring()
    consts = {
        # log2 of a phase step for 20 Hz at 44,100, Q16, and the octaves the frequency map spans (log2 1000), Q16
        "OZ32_FREQ_LOG0": round(math.log2(20.0 / SR * 2 ** 32) * Q16),
        "OZ32_FREQ_SPAN": round(math.log2(1000.0) * Q16),
        # decay: log2 of the fall in octaves a frame at x = 0 (10 ms), and how much it drops over the travel (3 decades)
        "OZ32_DECAY_LOG0": round(math.log2(LOG2_FLOOR / (0.01 * SR)) * Q16),
        "OZ32_DECAY_SPAN": round(math.log2(1000.0) * Q16),
        # the noise filter's 1/Q: 10 at x = 0, log2 falling 5 decades over the travel, Q16
        "OZ32_K_LOG0": round(math.log2(10.0) * Q16),
        "OZ32_K_SPAN": round(5 * math.log2(10.0) * Q16),
        # 9.9658 octaves, Q16: the envelopes' depth
        "OZ32_FLOOR_OCT": round(LOG2_FLOOR * Q16),
        # log2(1.5 / 9.9658), Q16: a linear envelope's step from the exponential's octave rate (2/3 of the time)
        "OZ32_LIN_LOG": round(math.log2(1.5 / LOG2_FLOOR) * Q16),
        # velocity: 37 dB a unit of the curve, in octaves, Q16
        "OZ32_VEL_OCT": round(37.0 / 20.0 * math.log2(10.0) * Q16),
        # EQ: 80 dB over the travel, 40 dB a unit in A's octaves (A = 10^(dB/40)), Q16 of octaves a dB
        "OZ32_EQ_OCT_DB": round(math.log2(10.0) / 40.0 * Q16),
    }
    parts = [
        "// Made by tools/gen_32oz_tables.py: never edit by hand. The PO-32 voice's curves (libpo, Eric Lewis, MIT) at",
        "// 44,100 frames a second, in fixed point. See the tool for each table's form.",
        "#pragma once",
        "",
    ]
    for k, v in consts.items():
        parts.append("enum { %s = %d };" % (k, v))
    parts.append("")
    parts.append(c_array("unsigned int", "T_EXP2", t_exp2()))
    parts.append(c_array("int", "T_LOG2", t_log2()))
    parts.append(c_array("short", "T_SINE", t_sine(), 16))
    parts.append(c_array("int", "T_ATTACK", t_attack_rate()))
    parts.append(c_array("int", "T_MOD_DECAY", t_mod_decay_rate()))
    parts.append(c_array("int", "T_MOD_SINE", t_mod_sine_step()))
    parts.append(c_array("int", "T_MOD_ALPHA", t_mod_noise_alpha()))
    parts.append(c_array("int", "T_FILTER_G", t_filter_g()))
    parts.append(c_array("int", "T_MIX_OSC", mix_osc))
    parts.append(c_array("int", "T_MIX_NOISE", mix_noise))
    parts.append(c_array("int", "T_LEVEL", t_level()))
    parts.append(c_array("int", "T_DIST_GAIN", dist_gain))
    parts.append(c_array("int", "T_DIST_CLIP", dist_clip))
    parts.append(c_array("int", "T_DIST_DC", dist_dc))
    parts.append(c_array("int", "T_RING_STEP", ring_step))
    parts.append(c_array("int", "T_RING_AMP", ring_amp))
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(parts) + "\n")
    print("wrote", os.path.relpath(OUT))


if __name__ == "__main__":
    main()
