// 32oz's voice: the PO-32 drum voice of Eric Lewis's libpo (MIT; core/src/po32_synth.c), in fixed point for the
// OP-1 Field's Blackfin, which has no floating point, and for a pack, which links no runtime: no division, no 64-bit
// product, no call. What needs either is a table of 32oz_tables.h (tools/gen_32oz_tables.py) or a 32-bit product
// built of 16-bit ones (mulhi).
//
// The voice runs at 44,100 frames a second, libpo's rate, and oz32_render() hands the unit 88,200 by a straight line
// between frames. A hit's settings are worked out once, at its start (oz32_start): what plays after that is fixed,
// so a hit that rings keeps the sound it started with.
//
// libpo's float voice and this one differ in three ways, each on purpose:
//   - the envelopes and the pitch sweep run in octaves (a straight line there is libpo's exponential), read through a
//     2^x table: no product that creeps, the same times;
//   - the noise filter and the EQ are state-variable filters (the trapezoidal form of Andy Simper's, Cytomic): the
//     same bilinear transform of the same analogue filters as libpo's biquads, so the same response, and steadier in
//     fixed point at libpo's Q of up to 10,000;
//   - a hit ends when both envelopes are 102 dB down (libpo renders as long as the caller asks).
// Compiled for a computer as it is (tests/), where it is held to libpo's own float voice.

#pragma once
#include "32oz_tables.h"

typedef unsigned int tu32;

// The 21 values of a PO-32 patch, in libpo's order (po32_patch_params_t), each 0 to 65535 (libpo's 0.0 to 1.0, and as
// a PO-32's transfer holds them).
enum {
    P_OSC_WAVE, P_OSC_FREQ, P_OSC_ATK, P_OSC_DCY,
    P_MOD_MODE, P_MOD_RATE, P_MOD_AMT,
    P_NFIL_MOD, P_NFIL_FRQ, P_NFIL_Q,
    P_NENV_MOD, P_NENV_ATK, P_NENV_DCY,
    P_MIX, P_DIST, P_EQ_FREQ, P_EQ_GAIN,
    P_LEVEL, P_OSC_VEL, P_N_VEL, P_MOD_VEL,
    P_COUNT
};
enum { P_MAX = 65535, P_THIRD = 21845, P_TWO_THIRDS = 43690 };

struct Oz32Patch { unsigned short p[P_COUNT]; };

enum { ENV_ATTACK = 0, ENV_DECAY = 1, ENV_DONE = 2 };
enum { MOD_DECAY = 0, MOD_SINE = 1, MOD_NOISE = 2 };
enum { NENV_EXP = 0, NENV_LIN = 1, NENV_RING = 2 };
enum { FILT_LP = 0, FILT_BP = 1, FILT_HP = 2 };



// ---- arithmetic -------------------------------------------------------------------------------------------------

// (a x b) >> 32, rounded down. On the unit: the Blackfin+'s 32 x 32 fractional product, cut off, in one instruction
// (the unit has no 64-bit product a pack may use); on a computer, three 16-bit products, within 2 of the exact.
// 32oz.cpp holds the first to the second at the start (its self-test, on the log). mulfr is (a x b) >> 31, the
// instruction itself.
static inline int mulhi_c(int a, int b) {
    int ah = a >> 16, bh = b >> 16;
    tu32 al = (tu32)a & 0xffffu, bl = (tu32)b & 0xffffu;
    return ah * bh + ((ah * (int)(bl >> 1) + 16384) >> 15) + (((int)(al >> 1) * bh + 16384) >> 15);
}
#if defined(__bfin__)
static inline int mulfr(int a, int b) { int r; __asm__("%0 = %1 * %2 (T);" : "=d"(r) : "d"(a), "d"(b)); return r; }
static inline int mulhi(int a, int b) { return mulfr(a, b) >> 1; }
static inline int least(int a, int b) { int r; __asm__("%0 = MIN (%1, %2);" : "=d"(r) : "d"(a), "d"(b) : "cc"); return r; }
static inline int most(int a, int b) { int r; __asm__("%0 = MAX (%1, %2);" : "=d"(r) : "d"(a), "d"(b) : "cc"); return r; }
// a x b of the low 16 bits of each, signed: one cycle
static inline int mul16(int a, int b) { int r; __asm__("%0 = %1.L * %2.L (IS);" : "=d"(r) : "d"(a), "d"(b)); return r; }
#else
#if defined(OZ32_EXACT)                                         // the unit's own product, for tests/same.cpp
static inline int mulhi(int a, int b) { return (int)(((long long)a * b) >> 32); }
static inline int mulfr(int a, int b) { return (int)(((long long)a * b) >> 31); }
#else
static inline int mulhi(int a, int b) { return mulhi_c(a, b); }
static inline int mulfr(int a, int b) { return mulhi_c(a, b) * 2; }
#endif
static inline int least(int a, int b) { return a < b ? a : b; }
static inline int most(int a, int b) { return a > b ? a : b; }
static inline int mul16(int a, int b) { return (int)(short)a * (int)(short)b; }
#endif
static inline int mul_q30(int a, int b) { return mulhi(a, b) << 2; }      // b Q30
static inline int mul_q24(int a, int b) { return mulhi(a, b) << 8; }      // b Q24 (|a x b| below 128 in Q24)
static inline int sat(int v, int lim) { return most(least(v, lim), -lim); }
static inline int iabs(int v) { return v < 0 ? -v : v; }

// A 257-entry table at a parameter (0..65535), with a straight line between two entries.
static inline int lerp(const int* t, tu32 p) {
    tu32 i = p >> 8, f = p & 255u;          // p / 65536 x 256, Q8
    int a = t[i], d = t[i + 1] - a;
    return a + (d >> 8) * (int)f + (((d & 255) * (int)f) >> 8);
}

// v x p / 65535, for |v| below 2^28.
static inline int mulp(int v, tu32 p) {
    return mulhi(v << 2, (int)((p + (p >> 15)) << 14));
}

// 2^(l / 65536) in Q30 for l up to 1 octave above 0 (0 far below).
static inline tu32 exp2_q30(int l) {
    int i = l >> 16;
    tu32 f = (tu32)l & 0xffffu, k = f >> 8, r = f & 255u;
    tu32 e = T_EXP2[k] + (tu32)mul16((int)((T_EXP2[k + 1] - T_EXP2[k]) >> 8), (int)r);
    if (i >= 0) return i >= 1 ? e << 1 : e;
    return i <= -31 ? 0u : e >> (tu32)(-i);
}

// 2^(l / 65536) in Q(q), as an unsigned word; held to 2^32 - 1.
static inline tu32 exp2_q(int l, int q) {
    int i = (l >> 16) + q - 30;
    tu32 f = (tu32)l & 0xffffu, k = f >> 8, r = f & 255u;
    tu32 e = T_EXP2[k] + (tu32)mul16((int)((T_EXP2[k + 1] - T_EXP2[k]) >> 8), (int)r);
    if (i >= 0) return i >= 2 ? 0xffffffffu : e << (tu32)i;
    return i <= -31 ? 0u : e >> (tu32)(-i);
}

// The sine of a phase (2^32 a turn), Q15, with a line between the table's 1024 steps.
static inline int sine_q15(tu32 phase) {
    tu32 i = phase >> 22, f = (phase >> 7) & 0x7fffu;
    int a = T_SINE[i], b = T_SINE[i + 1];
    return a + (mul16(b - a, (int)f) >> 15);
}

// floor(2^54 / d), the bits one by one (no division in a pack), for a quotient below 2^32. At a hit's start only.
static inline tu32 recip54(tu32 d) {
    tu32 q = 0, r = 0;
    for (int bit = 54; bit >= 0; --bit) {
        r = (r << 1) | (bit == 54 ? 1u : 0u);    // r < d < 2^31 before the shift, so it never loses a bit
        if (r >= d) { r -= d; if (bit < 32) q |= 1u << bit; }
    }
    return q;
}

// A number as a mantissa of 29 to 30 bits and a shift: x times it is mulhi(x, m) shifted left by `sh` (right when
// less than 0), so that a small number keeps its precision and a large one does not overflow.
struct Oz32Scale { int m, sh; };
static inline Oz32Scale scale_q24(int v) {               // from a Q24
    int neg = v < 0;
    Oz32Scale s = {neg ? -v : v, 8};
    if (v == 0) { s.m = 0; return s; }
    while (s.m < (1 << 29)) { s.m <<= 1; s.sh -= 1; }
    while (s.m >= (1 << 30)) { s.m >>= 1; s.sh += 1; }
    if (neg) s.m = -s.m;
    return s;
}
static inline Oz32Scale scale_exp2(int l) {              // 2^(l / 65536), l Q16
    int i = l >> 16;
    tu32 f = (tu32)l & 0xffffu, k = f >> 8, r = f & 255u;
    tu32 e = T_EXP2[k] + (((T_EXP2[k + 1] - T_EXP2[k]) * r) >> 8);   // 2^frac, Q30
    Oz32Scale s = {(int)(e >> 1), i + 1};                // e/2 in Q29.. : x 2^frac = mulhi(x, e/2) << 3, x 2^i
    s.sh += 2;
    return s;
}
// x times a scale, held to +-lim.
static inline int mul_scale(int x, Oz32Scale s, int lim) {
    int h = mulhi(x, s.m);
    if (s.sh <= 0) return sat(s.sh <= -31 ? 0 : h >> -s.sh, lim);
    int top = lim >> s.sh;
    return h > top ? lim : h < -top ? -lim : h << s.sh;
}

// A state-variable filter (Andy Simper's trapezoidal form) as two integrators:
//   ic1 += 2 (a2 v3 - d1 ic1),  ic2 += 2 (a2 ic1 + a3 v3),  v3 = x - ic2,  d1 = 1 - a1 = g (g + k) a1
// At a low frequency and a high Q (or a big EQ boost) d1 ic1 is far below the state's last bit: a plain fixed-point
// form rounds it away, and the filter rings on at a level of its own (a noise filter at 20 Hz ran to full scale).
// The two products that get that small (d1 ic1, the damping, and a3 v3, the low state's input) keep what falls below
// the last bit in an accumulator of their own and hand it on at the next frame (error feedback), so the integrators
// move as a float's would; the two of a2 stay large enough to round.
struct Oz32Svf {
    int ic1, ic2;               // Q20, held to +-1024
    int a2;                     // Q31
    int d1m, d1n, a3m, a3n;     // x d1 = mulhi(2 x, d1m) >> d1n, the same for a3
    int rd, ra;                 // what d1 ic1 and a3 v3 left below the last bit
};

// One hit.
struct Oz32Voice {
    tu32 on;                    // 1 while the hit sounds
    tu32 phase;                 // the oscillator's phase, 2^32 a turn
    tu32 rand;                  // libpo's generator
    int lbase;                  // log2 of the oscillator's step (2^32 a turn), Q16
    int mscale;                 // the pitch modulation's depth in octaves, Q16, signed; 0 for none
    tu32 wave, mod_kind, nenv_kind, filt_kind, use_eq, use_dist;
    // the oscillator's envelope: its level in octaves (Q26, 0 at the top) and its two rates (Q26 a frame)
    int osc_l, osc_up, osc_down; tu32 osc_stage;
    // the noise's envelope: as the oscillator's; for linear, `lin` (Q30) and its two steps; for the ring, a phase
    int n_l, n_up, n_down; tu32 n_stage;
    int lin, lin_up, lin_down;
    tu32 ring_phase, ring_step, ring_live; Oz32Scale ring_amp;
    // the pitch modulation: decay (level in octaves Q26 and rate), sine (a phase), noise (one-pole state and alpha)
    int mod_l, mod_rate; tu32 mod_phase, mod_step; int mod_state, mod_alpha;
    // the noise filter (Q20 states, held to +-1024: a Q of 10,000 rings 80 dB over its input) and its 1/Q
    Oz32Svf nf; Oz32Scale nf_k;
    // the EQ's bell, the same form (Q20 states), and its m1 = A - 1/A
    Oz32Svf eq; Oz32Scale eq_m1;
    int eq_in;                  // the EQ's last input, Q20: what its low state settles to
    // the distortion: drive (Q16), gain, clip and dc (Q24)
    int dist_drive, dist_gain, dist_clip, dist_dc;
    int osc_g, noise_g;         // the oscillator's and the noise's gain (mix and velocity), Q30
    int level;                  // the output's gain, Q28
    int floor_l;                // where the envelopes count as silent, octaves Q26
    int last;                   // the last frame made, Q24, for the line to the next one
    // the block form (oz32_block): the gains and the step where they stand now, each moved by a line to the next
    // control point, every CONTROL frames
    int og;                     // the oscillator's gain: envelope x mix x velocity (x level, without distortion), Q28
    int ng;                     // the noise's, the same (x the ring's correction), Q26
    int st;                     // the oscillator's step, 2^32 a turn (wraps, as libpo's phase)
    int post;                   // 1: the level is applied after the distortion (not in og and ng)
    // the noise filter's k (Q27) and the EQ's m1 (Q24) in fixed forms, for the frames
    int f_k, e_m1;
};

// ---- a state-variable filter's coefficients ---------------------------------------------------------------------

// g = tan(pi f / sr) and k = 1/Q, both Q24: a1 = 1 / (1 + g (g + k)) (Q30), a2 = g a1 and a3 = g a2 as scales: at
// 20 Hz g is 0.0014 and a3 two millionths, which a Q30 word would hold to three figures.
static inline Oz32Scale scale_mul(Oz32Scale a, Oz32Scale b) {     // a x b, as a scale
    Oz32Scale s = {mulhi(a.m, b.m), a.sh + b.sh};
    if (s.m == 0) return s;
    while (iabs(s.m) < (1 << 29)) { s.m <<= 1; s.sh -= 1; }
    while (iabs(s.m) >= (1 << 30)) { s.m >>= 1; s.sh += 1; }
    return s;
}
static inline void svf_coefficients(int g, int k, int* a1, Oz32Scale* a2, Oz32Scale* a3) {
    int gk = g + k;
    tu32 d = (tu32)(1 << 24) + (tu32)mul_q24(g, gk);
    int r = (int)recip54(d);                         // a1, Q30
    *a1 = r;
    // a2 = g a1: g (Q24) as a scale, times a1, kept as a Q30 scale of its own
    Oz32Scale gs = scale_q24(g);
    int a2q = mulhi(r, gs.m);                        // r x g's mantissa, with g's shift still to apply
    Oz32Scale s2 = {a2q, gs.sh + 2};                // x a2 = mulhi(x, a2q) << (sh + 2): a1 is Q30
    while (s2.m != 0 && iabs(s2.m) < (1 << 29)) { s2.m <<= 1; s2.sh -= 1; }
    *a2 = s2;                                        // x a2 = mulhi(x, m) shifted by sh, x in any Q: as mul_scale
    int a3q = mulhi(s2.m, gs.m);
    Oz32Scale s3 = {a3q, s2.sh + gs.sh};
    while (s3.m != 0 && iabs(s3.m) < (1 << 29)) { s3.m <<= 1; s3.sh -= 1; }
    *a3 = s3;
}
// A coefficient below 1 as the pair of svf_fine: m in [2^30, 2^31), n in [0, 30].
static inline void fine_of(Oz32Scale c, int* m, int* n) {
    if (c.m <= 0) { *m = 0; *n = 0; return; }
    while (c.m < (1 << 29)) { c.m <<= 1; c.sh -= 1; }
    while (c.m >= (1 << 30)) { c.m >>= 1; c.sh += 1; }
    int k = 2 - c.sh;                                // c = m 2^(sh - 32) = (2 m) 2^(-31 - k)
    if (k < 0) { *m = 0x7fffffff; *n = 0; return; }  // never: the coefficients are below 1
    if (k > 30) { *m = (c.m << 1) >> (k - 30 > 30 ? 30 : k - 30); *n = 30; return; }
    *m = c.m << 1;
    *n = k;
}
// A filter of frequency g = tan(pi f / sr) and damping k (both Q24), its states at rest.
static inline void svf_set(Oz32Svf* f, int g, int k) {
    int a1;
    Oz32Scale a2, a3;
    svf_coefficients(g, k, &a1, &a2, &a3);
    Oz32Scale a1s = {a1, 2};                        // Q30
    while (a1s.m >= (1 << 30)) { a1s.m >>= 1; a1s.sh += 1; }
    while (a1s.m != 0 && a1s.m < (1 << 29)) { a1s.m <<= 1; a1s.sh -= 1; }
    fine_of(scale_mul(scale_mul(scale_q24(g), scale_q24(g + k)), a1s), &f->d1m, &f->d1n);
    fine_of(a3, &f->a3m, &f->a3n);
    int sh = a2.sh + 31 - 32;                        // a2 as Q31
    f->a2 = sh >= 0 ? a2.m << sh : sh <= -31 ? 0 : a2.m >> -sh;
    f->ic1 = f->ic2 = 0;
    f->rd = f->ra = 0;
}
// x times a coefficient of fine_of, what falls below the last bit kept in *acc and handed on
static inline int svf_fine(int x, int m, int n, int* acc) {
    int a = *acc + mulhi(x << 1, m);
    int r = a >> n;
    *acc = a - (r << n);
    return r;
}
// One frame of a filter: x Q20 in; v1 (band, before k) and v2 (low) out, Q20.
static inline void svf_step(Oz32Svf* f, int x, int* v1o, int* v2o) {
    const int big = 0x3fffffff;
    int ic1 = f->ic1, ic2 = f->ic2;
    int v3 = sat(x - ic2, big);
    int t1 = mulhi(v3, f->a2) << 1, t3 = mulhi(ic1, f->a2) << 1;
    int t2 = svf_fine(ic1, f->d1m, f->d1n, &f->rd), t4 = svf_fine(v3, f->a3m, f->a3n, &f->ra);
    int v1 = sat(ic1 + sat(t1 - t2, big), big);
    int v2 = sat(ic2 + sat(t3 + t4, big), big);
    f->ic1 = sat(v1 + sat(v1 - ic1, big), big);
    f->ic2 = sat(v2 + sat(v2 - ic2, big), big);
    *v1o = v1;
    *v2o = v2;
}

// The oscillator's step (2^32 a turn) for its log2, Q16: libpo wraps the phase whatever the step, so a pitch above
// half the rate folds back (aliases) as libpo's does, rather than stopping at half the rate.
static inline tu32 step_of(int l) {
    if (l < 0) l = 0;
    if (l > 40 * 65536) l = 40 * 65536;
    int i = (l >> 16) - 30;
    tu32 f = (tu32)l & 0xffffu, k = f >> 8, r = f & 255u;
    tu32 e = T_EXP2[k] + (tu32)mul16((int)((T_EXP2[k + 1] - T_EXP2[k]) >> 8), (int)r);
    if (i >= 0) return i >= 32 ? 0u : e << (tu32)i;
    return i <= -31 ? 0u : e >> (tu32)(-i);
}

// ---- a hit ------------------------------------------------------------------------------------------------------

// A velocity's gain for a sensitivity (0..65535: 0 to 200 %), libpo's synth_velocity_gain, Q30.
static inline int velocity_gain(int velocity, tu32 sens) {
    int s = (int)sens;                                      // the sensitivity, Q16: libpo's x
    int t = (((127 - velocity) * s) >> 6) * 1040 >> 10;   // (127 - v) / 63 x s, Q16
    int x = 65536 - t;
    if (x <= 0) return 0;
    if (x > 65536) x = 65536;
    tu32 g = exp2_q30((int)(((x - 65536) >> 2) * (OZ32_VEL_OCT >> 2) >> 12));
    return (int)((g >> 15) * (tu32)(x >> 1));
}

// libpo starts every hit's noise generator from one number, so every hit's noise is the same sequence: two hits that
// sound together (a hat and a snare) sum copies of one noise a little apart, a comb that phases. The unit gives each
// hit a seed of its own (oz32_start_seeded); oz32_start keeps libpo's, for the tests against libpo.
enum { OZ32_LIBPO_SEED = 123456789 };

// Starts a hit of `patch` on `v`, struck at `velocity` (0..127), its noise from `seed`.
static inline void oz32_start_seeded(Oz32Voice* v, const Oz32Patch* patch, int velocity, tu32 seed) {
    const unsigned short* p = patch->p;
    if (velocity < 0) velocity = 0;
    if (velocity > 127) velocity = 127;

    v->on = 1;
    v->phase = 0;
    v->rand = seed;
    v->last = 0;
    v->wave = p[P_OSC_WAVE] < P_THIRD ? 0u : p[P_OSC_WAVE] < P_TWO_THIRDS ? 1u : 2u;

    // the oscillator: 20 Hz to 20 kHz, and its envelope (attack from 0.001 to 1, then decay from 1 by 60 dB)
    v->lbase = OZ32_FREQ_LOG0 + mulp(OZ32_FREQ_SPAN, p[P_OSC_FREQ]);
    int down = OZ32_DECAY_LOG0 - mulp(OZ32_DECAY_SPAN, p[P_OSC_DCY]);
    v->osc_down = (int)exp2_q(down, 26);
    if (p[P_OSC_ATK] > 0) {
        v->osc_up = (int)exp2_q(lerp(T_ATTACK, p[P_OSC_ATK]), 26);
        v->osc_l = -(OZ32_FLOOR_OCT << 10);
        v->osc_stage = ENV_ATTACK;
    } else {
        v->osc_l = 0;
        v->osc_stage = ENV_DECAY;
    }

    // the noise's envelope
    tu32 nmod = p[P_NENV_MOD];
    v->nenv_kind = nmod > P_TWO_THIRDS ? NENV_RING : nmod > P_THIRD ? NENV_LIN : NENV_EXP;
    int nup = p[P_NENV_ATK] > 0 ? lerp(T_ATTACK, p[P_NENV_ATK]) : 0;
    int ndown = OZ32_DECAY_LOG0 - mulp(OZ32_DECAY_SPAN, p[P_NENV_DCY]);
    v->n_down = (int)exp2_q(ndown, 26);
    if (p[P_NENV_ATK] > 0) {
        v->n_up = (int)exp2_q(nup, 26);
        v->n_l = -(OZ32_FLOOR_OCT << 10);
        v->n_stage = ENV_ATTACK;
    } else {
        v->n_up = 0;
        v->n_l = 0;
        v->n_stage = ENV_DECAY;
    }
    if (v->nenv_kind == NENV_LIN) {                     // libpo: 2/3 of the times, straight lines
        v->lin_up = p[P_NENV_ATK] > 0 ? (int)exp2_q(nup + OZ32_LIN_LOG, 30) : 0;
        v->lin_down = (int)exp2_q(ndown + OZ32_LIN_LOG, 30);
        v->lin = p[P_NENV_ATK] > 0 ? 0 : (1 << 30);
    }
    v->ring_phase = 0;
    v->ring_amp = scale_q24(1 << 24);
    v->ring_step = 0;
    v->ring_live = 0;
    if (v->nenv_kind == NENV_RING) {
        int rs = lerp(T_RING_STEP, p[P_NENV_DCY]);
        v->ring_step = rs < -30 * 65536 ? 0u : exp2_q(rs, 32);
        v->ring_amp = scale_q24(lerp(T_RING_AMP, p[P_NENV_DCY]));
    }

    // the noise filter
    tu32 fmod = p[P_NFIL_MOD];
    v->filt_kind = fmod < P_THIRD ? FILT_LP : fmod < P_TWO_THIRDS ? FILT_BP : FILT_HP;
    int g = lerp(T_FILTER_G, p[P_NFIL_FRQ]);
    int lk = OZ32_K_LOG0 - mulp(OZ32_K_SPAN, p[P_NFIL_Q]);
    int k = (int)exp2_q(lk, 24);
    if (k < 1) k = 1;
    svf_set(&v->nf, g, k);
    v->nf_k = scale_exp2(lk);

    // the mix, the velocities, the level
    int vel_osc = velocity_gain(velocity, p[P_OSC_VEL]);
    int vel_noise = velocity_gain(velocity, p[P_N_VEL]);
    int vel_mod = velocity_gain(velocity, p[P_MOD_VEL]);
    v->osc_g = mul_q30(lerp(T_MIX_OSC, p[P_MIX]) << 6, vel_osc);
    v->noise_g = mul_q30(lerp(T_MIX_NOISE, p[P_MIX]) << 6, vel_noise);
    int level_l = lerp(T_LEVEL, p[P_LEVEL]);

    // the EQ: a bell of Q 1, -40 to +40 dB; a boost takes half its dB off the whole
    int eq_db_q16 = (int)p[P_EQ_GAIN] * 80 - (40 << 16);      // (x - 0.5) x 80 dB, Q16
    v->use_eq = iabs(eq_db_q16) > (1 << 15) ? 1u : 0u;
    v->eq.ic1 = v->eq.ic2 = 0;
    v->eq_in = 0;
    if (v->use_eq) {
        int la = (int)((eq_db_q16 >> 4) * (OZ32_EQ_OCT_DB) >> 12);   // log2 A, Q16
        int a_q24 = (int)exp2_q(la, 24), inv_a = (int)exp2_q(-la, 24);
        int ge = lerp(T_FILTER_G, p[P_EQ_FREQ]);
        svf_set(&v->eq, ge, inv_a);
        v->eq_m1 = scale_q24(a_q24 - inv_a);                    // k (A^2 - 1) with k = 1/A
        if (eq_db_q16 > 0) level_l -= la;
    }
    v->level = level_l < -30 * 65536 ? 0 : (int)exp2_q(level_l, 28);
    // a hit ends 102 dB down; with a boost after the envelopes (EQ, distortion), deeper, as libpo's keeps going
    v->floor_l = -((17 + (v->use_eq && eq_db_q16 > 0 ? 6 : 0) + (p[P_DIST] > 655u ? 6 : 0)) << 26);

    // the distortion: drive 200 a^3
    tu32 a15 = p[P_DIST] >> 1;                                // Q15
    tu32 a3 = (((a15 * a15) >> 15) * a15) >> 15;
    v->dist_drive = (int)(a3 * 400u);                        // 200 a^3, Q16
    v->use_dist = p[P_DIST] > 655u ? 1u : 0u;                 // libpo bypasses at 0.01 and below
    v->dist_gain = lerp(T_DIST_GAIN, p[P_DIST]);
    v->dist_clip = lerp(T_DIST_CLIP, p[P_DIST]);
    v->dist_dc = lerp(T_DIST_DC, p[P_DIST]);
    if (v->dist_drive >= 65536) {                            // the strong curve: libpo's gain from the drive itself
        // 0.2 / (drive - 0.4827586) + 0.58, with the drive as worked out here (the table's line is off near 1)
        tu32 dd = (tu32)(v->dist_drive - 31637);            // drive - 0.4827586, Q16
        tu32 inv = recip54(dd << 8) >> 6;                    // 1 / dd, Q24
        v->dist_gain = (int)((inv >> 16) * 13107u + (((inv & 0xffffu) * 13107u) >> 16)) + 9730785;   // 0.2/dd + 0.58
    }

    // the pitch modulation
    tu32 mmode = p[P_MOD_MODE], rate = p[P_MOD_RATE];
    v->mod_kind = mmode < P_THIRD ? MOD_DECAY : mmode < P_TWO_THIRDS ? MOD_SINE : MOD_NOISE;
    int b = (int)p[P_MOD_AMT] - 32768;                           // -1..1, Q15
    int bb = (b * iabs(b)) >> 15;                                // b |b|, Q15
    int limit = v->mod_kind == MOD_DECAY ? 8 : 4;                // 96 or 48 semitones, in octaves
    v->mscale = (bb * limit) << 1;                               // octaves, Q16
    v->mscale = mul_q30(v->mscale, vel_mod);
    v->mod_l = 0;
    v->mod_rate = 0;
    v->mod_phase = 0;
    v->mod_step = 0;
    v->mod_state = 0;
    v->mod_alpha = 0;
    if (v->mod_kind == MOD_DECAY) {
        if (rate > 0) v->mod_rate = (int)exp2_q(lerp(T_MOD_DECAY, rate), 26);
    } else if (v->mod_kind == MOD_SINE) {
        v->mod_phase = 0x40000000u;                              // a cosine: the sweep starts at its top
        if (rate > 0) v->mod_step = exp2_q(lerp(T_MOD_SINE, rate), 0);
    } else {
        v->mod_alpha = lerp(T_MOD_ALPHA, rate) << 6;             // Q30
        v->rand = v->rand * 1103515245u + 12345u;                // libpo seeds the noise source from the generator
        v->mod_state = (int)(((v->rand & 0x7fffffffu) >> 1) - 0x40000000u);   // -1..1, Q30
    }
}

// The noise's envelope for this frame, Q30; moves it on. Says ENV_DONE in n_stage once it is silent.
static inline int noise_env(Oz32Voice* v) {
    if (v->nenv_kind == NENV_LIN) {
        int e = v->lin;
        if (v->n_stage == ENV_ATTACK) {
            v->lin += v->lin_up;
            if (v->lin >= (1 << 30)) { v->lin = 1 << 30; v->n_stage = ENV_DECAY; }
        } else if (v->n_stage == ENV_DECAY) {
            v->lin -= v->lin_down;
            if (v->lin <= 0) { v->lin = 0; v->n_stage = ENV_DONE; }
        }
        return e;
    }
    if (v->n_stage == ENV_ATTACK) {
        int l = v->n_l;
        v->n_l += v->n_up;
        if (v->n_l >= 0) { v->n_l = 0; v->n_stage = ENV_DECAY; }
        if (v->nenv_kind == NENV_RING) return 1 << 30;           // the ring holds 1 through its attack
        return (int)exp2_q30(l >> 10);
    }
    if (v->n_stage == ENV_DONE) return 0;
    int e = (int)exp2_q30(v->n_l >> 10);
    v->n_l -= v->n_down;
    if (v->n_l < v->floor_l) v->n_stage = ENV_DONE;
    if (v->nenv_kind == NENV_RING && v->ring_step) {
        tu32 s = v->ring_phase >> 16;                             // the saw, Q16
        int tri = 65535 - 2 * iabs((int)s - 32768);               // 1 - 2 |saw - 1/2|, Q16
        if (tri < 0) tri = 0;
        tu32 ph = ((tu32)tri << 15) + 0x40000000u;                // cos(pi tri) = sin(pi tri + pi/2)
        int c = sine_q15(ph);
        v->ring_phase += v->ring_step;
        e = mul_q30(e, c << 15);
        v->ring_live = 1;                                         // its amplitude correction applies (oz32_frame)
    }
    return e;
}

// A boosted EQ rings on after the envelopes end (libpo's goes on as long as it is asked): a hit ends once the EQ is
// still too (-84 dB), not at the envelopes' end, so its tail is not cut short.
static inline tu32 eq_quiet(const Oz32Voice* v) {
    return !v->use_eq || (iabs(v->eq.ic1) < 64 && iabs(v->eq.ic2 - v->eq_in) < 64);   // a DC in passes the bell
}

// One frame at 44,100, Q24.
static inline int oz32_frame(Oz32Voice* v) {
    // the oscillator's envelope
    int osc_e = 0;
    if (v->osc_stage == ENV_ATTACK) {
        osc_e = (int)exp2_q30(v->osc_l >> 10);
        v->osc_l += v->osc_up;
        if (v->osc_l >= 0) { v->osc_l = 0; v->osc_stage = ENV_DECAY; }
    } else if (v->osc_stage == ENV_DECAY) {
        osc_e = (int)exp2_q30(v->osc_l >> 10);
        v->osc_l -= v->osc_down;
        if (v->osc_l < v->floor_l) v->osc_stage = ENV_DONE;
    }

    // the pitch modulation and the oscillator's step
    int lstep = v->lbase;
    if (v->mscale || v->mod_kind == MOD_NOISE) {           // libpo draws the noise source's number either way
        int sig;
        if (v->mod_kind == MOD_DECAY) {
            sig = (int)exp2_q30(v->mod_l >> 10);
            v->mod_l -= v->mod_rate;
            if (v->mod_l < -(28 << 26)) v->mod_l = -(28 << 26);
        } else if (v->mod_kind == MOD_SINE) {
            sig = sine_q15(v->mod_phase) << 15;
            v->mod_phase += v->mod_step;
        } else {
            v->rand = v->rand * 1103515245u + 12345u;
            int n = (int)(((v->rand & 0x7fffffffu) >> 1) - 0x40000000u);
            v->mod_state += mul_q30(n - v->mod_state, v->mod_alpha);   // libpo moves the one-pole, then reads it
            sig = v->mod_state;
        }
        lstep += mulhi(sig, v->mscale) << 2;
    }
    v->phase += step_of(lstep);

    // the oscillator
    int w;
    if (v->wave == 0) w = sine_q15(v->phase) << 9;                                   // Q24
    else if (v->wave == 1) w = iabs((int)(v->phase >> 6) - (1 << 25)) - (1 << 24);   // 2 |2 phase - 1| - 1
    else w = (int)(v->phase >> 7) - (1 << 24);                                         // 2 phase - 1
    int osc = mul_q30(w, mul_q30(osc_e, v->osc_g));

    // the noise, filtered
    v->rand = v->rand * 1103515245u + 12345u;
    int n = (int)((v->rand & 0x7fffffffu) >> 6) - (1 << 24);                         // -1..1, Q24
    int n20 = n >> 4;                                                                  // Q20 in the filter
    const int big = 0x3fffffff;
    int v1, v2;
    svf_step(&v->nf, n20, &v1, &v2);
    int nf;
    if (v->filt_kind == FILT_LP) nf = v2;
    else {
        int bp = mul_scale(v1, v->nf_k, big);                                          // k v1: libpo's 0 dB band
        nf = v->filt_kind == FILT_BP ? bp : sat(n20 - bp - v2, big);
    }
    nf = sat(nf, (1 << 27) - 1) << 4;                                                  // Q24, held to +-128
    int ne = noise_env(v);
    int noise = mul_q30(nf, mul_q30(ne, v->noise_g));
    if (v->ring_live) noise = mul_scale(noise, v->ring_amp, 8 << 24);              // up to 100 x: libpo's

    int x = sat(osc + noise, 8 << 24);

    // the distortion
    if (v->use_dist) {
        const int third = 5592405;                                 // 1/3, Q24
        if (v->dist_drive < 65536) {
            int xc = sat(x - third, v->dist_clip);
            xc = sat(xc, 8 << 24);
            int sq = mul_q24(xc, xc);
            int t = mulhi(iabs(xc) - sq, v->dist_drive << 8) << 8;    // drive (|xc| - xc^2)
            x = mul_q24(mul_q24(xc, t + (1 << 24)) - v->dist_dc, v->dist_gain);
        } else {
            int xs = sat(x, 4 << 24);
            int xd = mulhi(xs << 4, v->dist_drive << 7);               // x drive, Q19
            xd = sat(xd, 1 << 25) << 5;                                // Q24, held to +-64 (past 1, the same)
            int xp = sat(xd - third, 1 << 24);
            int xn = sat(-xd - third, 1 << 24);
            const int dc = 6835482;                                    // 11/27, Q24
            int pos = mul_q24(xp, iabs(xp) - mul_q24(xp, xp) + (1 << 24)) + dc;
            int neg = mul_q24(xn, iabs(xn) - mul_q24(xn, xn) + (1 << 24)) + dc;
            x = mul_q24((pos - neg) >> 1, v->dist_gain);
        }
    }

    // the EQ, Q20 inside
    if (v->use_eq) {
        const int big = 0x3fffffff;
        int x20 = x >> 4;
        int e1, e2;
        svf_step(&v->eq, x20, &e1, &e2);
        (void)e2;
        v->eq_in = x20;
        x20 = sat(x20 + mul_scale(e1, v->eq_m1, big), (1 << 26) - 1);                  // +-64
        x = x20 << 4;
    }

    x = sat(mulhi(sat(x, 0x3fffffff), v->level), 1 << 20) << 4;      // the level (Q28), then held to +-1

    if (v->osc_stage == ENV_DONE && v->n_stage == ENV_DONE && eq_quiet(v)) v->on = 0;
    return x;
}

// ---- the block form: what the unit runs --------------------------------------------------------------------------
// The envelopes, the pitch modulation and the gains are worked out every CONTROL frames (11 kHz) and moved by a
// straight line between; the oscillator, the noise and its filter, the ring, the distortion and the EQ run at every
// frame. About a third of oz32_frame's work.
enum { CONTROL = 8 };

// (x times a 16-bit y) >> 16, x any word: two products
static inline int mul_w16(int x, int y) { return mulhi(x, y << 16); }

static inline int osc_gain(const Oz32Voice* v) {
    if (v->osc_stage == ENV_DONE) return 0;
    int e = (int)exp2_q30(v->osc_l >> 10);
    int g = mul_q30(e, v->osc_g);                                    // Q30
    return v->post ? g >> 2 : mulhi(g, v->level) << 2;              // Q28 (x level Q28)
}
static inline int noise_gain(const Oz32Voice* v) {
    int e;
    if (v->nenv_kind == NENV_LIN) e = v->n_stage == ENV_DONE ? 0 : v->lin;
    else if (v->n_stage == ENV_DONE) e = 0;
    else if (v->n_stage == ENV_ATTACK && v->nenv_kind == NENV_RING) e = 1 << 30;
    else e = (int)exp2_q30(v->n_l >> 10);
    int g = mul_q30(e, v->noise_g);                                  // Q30
    g = v->post ? g >> 4 : mulhi(g, v->level);                      // Q26
    if (v->nenv_kind == NENV_RING && v->ring_step && v->n_stage == ENV_DECAY) g = mul_scale(g, v->ring_amp, 0x7fffffff);
    return g;
}
static inline int pitch_step(const Oz32Voice* v) {
    int lstep = v->lbase;
    if (v->mscale) {
        int sig;
        if (v->mod_kind == MOD_DECAY) sig = (int)exp2_q30(v->mod_l >> 10);
        else if (v->mod_kind == MOD_SINE) sig = sine_q15(v->mod_phase) << 15;
        else sig = v->mod_state;
        lstep += mulhi(sig, v->mscale) << 2;
    }
    return (int)step_of(lstep);
}
// The envelopes and the modulation moved on by CONTROL frames.
static inline void control_advance(Oz32Voice* v) {
    if (v->osc_stage == ENV_ATTACK) {
        v->osc_l += CONTROL * v->osc_up;
        if (v->osc_l >= 0) { v->osc_l = 0; v->osc_stage = ENV_DECAY; }
    } else if (v->osc_stage == ENV_DECAY) {
        v->osc_l -= CONTROL * v->osc_down;
        if (v->osc_l < v->floor_l) v->osc_stage = ENV_DONE;
    }
    if (v->nenv_kind == NENV_LIN) {
        if (v->n_stage == ENV_ATTACK) {
            v->lin += CONTROL * v->lin_up;
            if (v->lin >= (1 << 30) || v->lin < 0) { v->lin = 1 << 30; v->n_stage = ENV_DECAY; }
        } else if (v->n_stage == ENV_DECAY) {
            v->lin -= CONTROL * v->lin_down;
            if (v->lin <= 0) { v->lin = 0; v->n_stage = ENV_DONE; }
        }
    } else if (v->n_stage == ENV_ATTACK) {
        v->n_l += CONTROL * v->n_up;
        if (v->n_l >= 0) { v->n_l = 0; v->n_stage = ENV_DECAY; }
    } else if (v->n_stage == ENV_DECAY) {
        v->n_l -= CONTROL * v->n_down;
        if (v->n_l < v->floor_l) v->n_stage = ENV_DONE;
    }
    if (v->mod_kind == MOD_DECAY) {
        v->mod_l -= CONTROL * v->mod_rate;
        if (v->mod_l < -(28 << 26)) v->mod_l = -(28 << 26);
    } else if (v->mod_kind == MOD_SINE) {
        v->mod_phase += CONTROL * v->mod_step;
    }                                                              // the noise source moves in oz32_block, a frame at a time
}
// A scale as a fixed number of q fractional bits (the value held below 2^(31 - q)).
static inline int fixed_of(Oz32Scale c, int q) {
    int sh = c.sh + q - 32;
    if (sh >= 0) return sh > 1 ? c.m << sh : c.m << sh;
    return sh <= -31 ? 0 : c.m >> -sh;
}
// Starts a hit with libpo's seed: libpo's noise, number for number.
static inline void oz32_start(Oz32Voice* v, const Oz32Patch* patch, int velocity) {
    oz32_start_seeded(v, patch, velocity, (tu32)OZ32_LIBPO_SEED);
}

// Where the block form starts: at the end of oz32_start.
static inline void block_start(Oz32Voice* v) {
    v->f_k = fixed_of(v->nf_k, 27);
    v->e_m1 = fixed_of(v->eq_m1, 24);
    v->post = v->use_dist;
    v->og = osc_gain(v);
    v->ng = noise_gain(v);
    v->st = pitch_step(v);
}

// A hit as the unit plays it: oz32_start, and the block form's starting point.
static inline void oz32_hit(Oz32Voice* v, const Oz32Patch* patch, int velocity) {
    oz32_start(v, patch, velocity);
    block_start(v);
}

// libpo's generator, one draw on, and CONTROL draws on at once.
static inline tu32 draw(tu32 r) { return r * 1103515245u + 12345u; }
template <int N> struct Draws {
    static const tu32 mul = Draws<N - 1>::mul * 1103515245u, add = Draws<N - 1>::add * 1103515245u + 12345u;
};
template <> struct Draws<0> { static const tu32 mul = 1u, add = 0u; };

// The noise's filter over frames k to CONTROL: svf_step with its states held in registers, the kind settled outside
// the loop. `t` the draws, and what the filter makes of them (Q20) in their place.
template <int KIND> static inline void filter_run(Oz32Voice* v, int* t, int k) {
    const int big = 0x3fffffff, low = -big;
    int ic1 = v->nf.ic1, ic2 = v->nf.ic2, rd = v->nf.rd, ra = v->nf.ra;
    const int a2 = v->nf.a2, d1m = v->nf.d1m, d1n = v->nf.d1n, a3m = v->nf.a3m, a3n = v->nf.a3n, kk = v->f_k;
    for (; k < CONTROL; ++k) {
        int n20 = ((int)(((tu32)t[k] & 0x7fffffffu) >> 6) - (1 << 24)) >> 4;  // -1..1, Q20 in the filter
        int v3 = most(least(n20 - ic2, big), low);
        int a = rd + mulfr(ic1, d1m), ar = a >> d1n;                          // svf_fine's two
        rd = a - (ar << d1n);
        int v1 = most(least(ic1 + most(least((mulfr(v3, a2) & ~1) - ar, big), low), big), low);
        int b = ra + mulfr(v3, a3m), br = b >> a3n;
        ra = b - (br << a3n);
        int v2 = most(least(ic2 + most(least((mulfr(ic1, a2) & ~1) + br, big), low), big), low);
        ic1 = most(least(v1 + most(least(v1 - ic1, big), low), big), low);
        ic2 = most(least(v2 + most(least(v2 - ic2, big), low), big), low);
        if (KIND == FILT_LP) t[k] = v2;
        else {
            int bp = sat(mulhi(v1, kk), big >> 5) << 5;
            t[k] = KIND == FILT_BP ? bp : sat(n20 - bp - v2, big);
        }
    }
    v->nf.ic1 = ic1; v->nf.ic2 = ic2; v->nf.rd = rd; v->nf.ra = ra;
}
// The filtered noise by the clap's ring (when it has one) and its gain, added to x.
static inline void noise_run(Oz32Voice* v, int* t, int* x, int from, int ng, int dng) {
    if (v->filt_kind == FILT_LP) filter_run<FILT_LP>(v, t, from);
    else if (v->filt_kind == FILT_BP) filter_run<FILT_BP>(v, t, from);
    else filter_run<FILT_HP>(v, t, from);
    if (v->nenv_kind == NENV_RING && v->ring_step && v->n_stage != ENV_ATTACK) {
        tu32 ph = v->ring_phase;
        for (int k = from; k < CONTROL; ++k) {
            int tri = 65535 - 2 * iabs((int)(ph >> 16) - 32768);
            if (tri < 0) tri = 0;
            int nf = mul_w16(sat(t[k], (1 << 27) - 1) << 4, sine_q15(((tu32)tri << 15) + 0x40000000u)) << 1;
            ph += v->ring_step;
            x[k] += sat(mulhi(nf, ng), 1 << 21) << 6;                         // Q24 x Q26 >> 32 = Q18, held to +-8, Q24
            ng += dng;
        }
        v->ring_phase = ph;
        return;
    }
    const int top = (1 << 27) - 1, top6 = 1 << 21;
    for (int k = from; k < CONTROL; ++k) {
        x[k] += sat(mulhi(sat(t[k], top) << 4, ng), top6) << 6;               // Q24, held to +-128, by the gain
        ng += dng;
    }
}

// CONTROL frames of the voice through the distortion, and through the EQ.
static inline void distort_run(const Oz32Voice* v, int* o) {
    const int third = 5592405, drive = v->dist_drive, gain = v->dist_gain;
    if (drive < 65536) {
        const int clip = v->dist_clip, off = v->dist_dc, drive8 = drive << 8;
        for (int k = 0; k < CONTROL; ++k) {
            int xc = sat(sat(o[k] - third, clip), 8 << 24);
            int sq = mul_q24(xc, xc);
            int t = mulhi(iabs(xc) - sq, drive8) << 8;
            o[k] = mul_q24(mul_q24(xc, t + (1 << 24)) - off, gain);
        }
    } else {
        const int drive7 = drive << 7, dc = 6835482;
        for (int k = 0; k < CONTROL; ++k) {
            int xs = sat(o[k], 4 << 24);
            int xd = sat(mulhi(xs << 4, drive7), 1 << 25) << 5;
            int xp = sat(xd - third, 1 << 24), xn = sat(-xd - third, 1 << 24);
            int pos = mul_q24(xp, iabs(xp) - mul_q24(xp, xp) + (1 << 24)) + dc;
            int neg = mul_q24(xn, iabs(xn) - mul_q24(xn, xn) + (1 << 24)) + dc;
            o[k] = mul_q24((pos - neg) >> 1, gain);
        }
    }
}
static inline void eq_run(Oz32Voice* v, int* o) {
    const int big = 0x3fffffff, em1 = v->e_m1;
    Oz32Svf f = v->eq;
    int x20 = 0;
    for (int k = 0; k < CONTROL; ++k) {
        int e1, e2;
        x20 = o[k] >> 4;
        svf_step(&f, x20, &e1, &e2);
        o[k] = sat(x20 + (sat(mulhi(e1, em1), big >> 8) << 8), (1 << 26) - 1) << 4;
    }
    v->eq_in = x20;
    v->eq.ic1 = f.ic1; v->eq.ic2 = f.ic2; v->eq.rd = f.rd; v->eq.ra = f.ra;
}

// `n` frames at 44,100 (a multiple of CONTROL) into o, Q24, held to +-1; silence once the hit is over. Every CONTROL
// frames in stages, each a short loop with what it needs in registers: the draws, the oscillator, the noise, then the
// distortion, the EQ and the level where the hit has them. The numbers are those of one loop frame by frame
// (tests/same.sh holds it to the one before, bit for bit).
static inline void oz32_block(Oz32Voice* v, int* o, int n) {
    const int big = 0x3fffffff, one = 1 << 24;
    for (int* const end = o + n; o != end; o += CONTROL) {
        if (!v->on) { for (int k = 0; k < CONTROL; ++k) o[k] = 0; continue; }
        control_advance(v);
        int og_t = osc_gain(v), ng_t = noise_gain(v), st_t = pitch_step(v);
        // the step moves by a line between control points; it wraps (above half the rate), so the line is taken the
        // short way round
        int dog = (og_t - v->og) / CONTROL, dng = (ng_t - v->ng) / CONTROL, dst = (int)((tu32)st_t - (tu32)v->st) / CONTROL;

        // The oscillator. Its gain is 0 in all eight frames, or at most in the first (a line up from 0).
        int og = v->og;
        if (og | dog) {
            tu32 st = (tu32)v->st, phase = v->phase;
            if (v->wave == 0) {
                for (int k = 0; k < CONTROL; ++k) {
                    phase += st; st += (tu32)dst;
                    o[k] = mulfr(og, sine_q15(phase) << 16) >> 4;             // Q28 x Q15 >> 16 = Q27, to Q24
                    og += dog;
                }
            } else if (v->wave == 1) {
                for (int k = 0; k < CONTROL; ++k) {                           // the top is 32767, never 32768: a word
                    phase += st; st += (tu32)dst;                             // of 16 bits would flip its sign (a click)
                    int t = (int)(phase >> 15) - 65536;
                    o[k] = mulfr(og, ((t ^ (t >> 31)) - 32768) << 16) >> 4;
                    og += dog;
                }
            } else {
                for (int k = 0; k < CONTROL; ++k) {
                    phase += st; st += (tu32)dst;
                    o[k] = mulfr(og, ((int)(phase >> 16) - 32768) << 16) >> 4;
                    og += dog;
                }
            }
            v->phase = phase;
        } else {
            v->phase += (tu32)v->st * (tu32)CONTROL + (tu32)dst * (tu32)(CONTROL * (CONTROL - 1) / 2);
            for (int k = 0; k < CONTROL; ++k) o[k] = 0;
        }

        // The noise, its draws in libpo's order: the pitch's noise source first (when it has one), then the noise's;
        // both drawn at every frame, sounding or not.
        int ng = v->ng;
        if (ng | dng || v->mod_kind == MOD_NOISE) {
            int d[CONTROL];                                                    // the draws
            tu32 rnd = v->rand;
            if (v->mod_kind == MOD_NOISE) {
                int state = v->mod_state;
                const int alpha = v->mod_alpha;
                for (int k = 0; k < CONTROL; ++k) {
                    rnd = draw(rnd);
                    state += mul_q30((int)(((rnd & 0x7fffffffu) >> 1) - 0x40000000u) - state, alpha);
                    d[k] = (int)(rnd = draw(rnd));
                }
                v->mod_state = state;
            } else for (int k = 0; k < CONTROL; ++k) d[k] = (int)(rnd = draw(rnd));
            v->rand = rnd;
            if (ng | dng) {
                int from = 0;
                if (!ng) { from = 1; ng = dng; }                              // a line up from 0: its first frame is silent
                noise_run(v, d, o, from, ng, dng);
            }
        } else v->rand = v->rand * Draws<CONTROL>::mul + Draws<CONTROL>::add;

        if (v->use_dist | v->use_eq) {
            for (int k = 0; k < CONTROL; ++k) o[k] = sat(o[k], 8 << 24);
            if (v->use_dist) distort_run(v, o);
            if (v->use_eq) eq_run(v, o);
        }
        if (v->post) {
            const int level = v->level;
            for (int k = 0; k < CONTROL; ++k) o[k] = sat(mulhi(sat(o[k], big), level), 1 << 20) << 4;
        } else for (int k = 0; k < CONTROL; ++k) o[k] = sat(o[k], one);
        v->og = og_t; v->ng = ng_t; v->st = st_t;
        if (v->osc_stage == ENV_DONE && v->n_stage == ENV_DONE && eq_quiet(v)) v->on = 0;
    }
}

// `count` frames at 88,200 into `out` (Q1.31), from count/2 frames of the voice: a straight line between them.
// count is a multiple of 2 CONTROL. Silence once the hit is over. The voice is held to +-1, so x 32767 / 32768 fits.
static inline void oz32_render(Oz32Voice* v, int* out, int count) {
    int half[64];
    if (count > 128) count = 128;
    oz32_block(v, half, count >> 1);
    int last = v->last;
    for (int k = 0; k < count >> 1; ++k) {
        int s = half[k], a = ((last + s) >> 1) >> 9, b = s >> 9;
        last = s;
        *out++ = ((a << 15) - a) << 1;                                       // Q15 x 32767, to Q1.31
        *out++ = ((b << 15) - b) << 1;
    }
    v->last = last;
}
