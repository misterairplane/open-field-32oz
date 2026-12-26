// The note a voice is on its way to, from its first three blocks. The unit eases every note's frequency into its place:
// each block leaves the same part of the way still to go, next to nothing with portamento at its least, 0.62 of it at
// 4800, more with more. So the part is not known beforehand, and three blocks tell it: with the steps d1 and d2 between
// them, what is still to go is d2 x d2 / (d1 - d2).
#pragma once

// The note of a step, in semitones, Q16: 69 + 12 log2(step / A4's step). log2 by the T_LOG2 table, no division.
static int note_q16(u32 step) {
    if (step == 0) return 0;
    int e = 31;
    u32 n = step;
    while (!(n & 0x80000000u)) { n <<= 1; --e; }
    u32 i = (n >> 23) & 255u, part = (n >> 7) & 0xffffu;
    int l = (e << 16) + T_LOG2[i] + (int)(((u32)(T_LOG2[i + 1] - T_LOG2[i]) * part) >> 16);
    return (69 << 16) + (l - 1595990) * 12;       // log2(21,426,141), Q16
}

// AHEAD_SURE: the note is one, within a tenth of a semitone. AHEAD_BENT: it is known, and lies between two (bent, or
// tuned away). AHEAD_LOST: the blocks do not say where it goes. `now`: where the pitch is; `still`: it hardly moves;
// `far`: it has more than a quarter of a semitone to go yet, or creeps so slowly that it may.
enum { AHEAD_SURE, AHEAD_BENT, AHEAD_LOST };
struct Ahead { int note, now; u32 how, still, far; };

static int off_note(int note) {                   // from the nearest note, without a sign
    int off = ((note + 32768) & 0xffff) - 32768;
    return off < 0 ? -off : off;
}

// n x n / den for n < 2^31, or 0xffffffff past 2^31. No division and no 64 bits: the unit's packs have neither.
static u32 square_over(u32 n, u32 den) {
    if (den == 0 || (n >> 12) >= den) return 0xffffffffu;
    u32 q = 0, rem = 0;                           // n / den, Q16
    for (int i = 47; i >= 0; --i) {
        rem = rem << 1 | (i >= 16 ? (n >> (i - 16)) & 1u : 0u);
        q <<= 1;
        if (rem >= den) { rem -= den; q |= 1u; }
    }
    u32 whole = q >> 16, part = q & 0xffffu;
    if ((n >> 12) * whole >= 0x7ffffu) return 0xffffffffu;
    return n * whole + (n >> 16) * part + (((n & 0xffffu) * part) >> 16);
}

static Ahead note_ahead(u32 first, u32 second, u32 third) {
    Ahead to;
    int d1 = (int)(second - first), d2 = (int)(third - second);
    u32 a1 = (u32)(d1 < 0 ? -d1 : d1), a2 = (u32)(d2 < 0 ? -d2 : d2);
    to.now = to.note = note_q16(third);
    to.still = a1 <= (third >> 9) && a2 <= (third >> 9);
    to.how = to.still ? AHEAD_BENT : AHEAD_LOST;
    to.far = !to.still && a2 > (third >> 9);
    if (a2 <= 2u) to.how = AHEAD_BENT;            // there already
    else if ((d1 < 0) == (d2 < 0) && a2 <= a1) {
        if (to.still && a2 > a1 - (a1 >> 2)) to.far = 1;
        u32 go = square_over(a2, a1 - a2), end = d2 < 0 ? third - go : third + go;
        if (go < 0x40000000u && (d2 < 0 ? go < third : end < 0x7fffffffu)) {
            int note = note_q16(end);
            // hardly moving, it may be a slow wobble of the pitch rather than a glide: only a clear note counts then
            if (!to.still || off_note(note) < 6554) { to.note = note; to.how = AHEAD_BENT; if (!to.still) to.far = go > (third >> 6); }
        }
    } else if (a2 <= (third >> 9)) to.how = AHEAD_BENT;      // it was put there: another pack's glide, or a fresh voice
    if (to.how == AHEAD_BENT && off_note(to.note) < 6554) to.how = AHEAD_SURE;
    return to;
}
