// A PO-32's transfer heard: its sounds out of a recording or out of what the unit plays, after Eric Lewis's libpo (MIT;
// its docs/PROTOCOL.md), in whole numbers. tests/receive.cpp holds it to libpo's own decoder.
//
// A bit is three turns of a 3,605.8 Hz sine; where it stands against the bit before says whether it is a 1 (the same way)
// or a 0 (turned over), so how loud it is does not matter. A PO-32 sends its sounds first, then its patterns: once a
// packet of another kind follows the sounds, they are all there.
#pragma once

struct Heard { unsigned short p[PADS * 2][P_COUNT]; };                   // 1a, 1b, 2a ..
struct alignas(4) Po32Ear {
    tu32 step, turn, at;                          // a frame's part of a bit, Q30; the sine's step and phase, of 2^32
    int bit;                                      // where in the bit, Q30
    int i, q, was_i, was_q;                       // the bit against the sine and the cosine, and the bit before
    tu32 begun, sync_low, sync_high, synced;
    tu32 state, byte, bits;                       // a packet's running sum, the byte coming in
    tu32 place, tag, length, sum;                 // the packet's byte, its tag, its bytes, the sum it should end with
    unsigned char load[1 + 2 * P_COUNT];
    volatile tu32 got, over;                      // a bit for each layer heard, A even; 1 once the sounds are over
};
static void ear_start(Po32Ear* e, tu32 rate) {
    volatile tu32* w = (volatile tu32*)e;         // (volatile: no memset is made of it, which a pack has not)
    for (tu32 k = 0; k < sizeof *e / 4u; ++k) w[k] = 0;
    e->step = udiv(2520615385u, rate) << 9;      // 1201.923 bits a second, Q21, over the rate
    e->turn = e->step * 12u;                      // three turns a bit, and of 2^32
}
static void ear_state(Po32Ear* e, tu32 raw) {
    tu32 x = (raw ^ e->state >> 8) & 255u;
    x ^= x >> 4;
    e->state = ((e->state << 8 | x) ^ x << 12 ^ x << 5) & 0xffffu;
}
static void ear_lost(Po32Ear* e) { e->synced = 0; e->sync_low = e->sync_high = 0; if (e->got) e->over = 1; }
static void ear_byte(Po32Ear* e, tu32 in, Heard* out) {
    tu32 raw = (in - e->state) & 255u, n = e->place++, sum = e->state;
    ear_state(e, raw);
    if (n == 0u) { e->tag = raw; return; }
    if (n == 1u) { e->tag |= raw << 8; return; }
    if (e->tag == 0x71c3u) { ear_lost(e); return; }                      // the end of all of it
    if (n == 2u) {
        e->length = raw;
        if (e->tag != 0x37b2u) { if (e->got) e->over = 1; }
        else if (raw != 1u + 2u * P_COUNT) ear_lost(e);
        return;
    }
    n -= 3u;
    if (n < e->length) { if (e->tag == 0x37b2u) e->load[n] = (unsigned char)raw; return; }
    if (n == e->length) { e->sum = sum; if (raw != (sum & 255u)) ear_lost(e); return; }
    if (raw != e->sum >> 8) { ear_lost(e); return; }
    e->place = 0;
    tu32 side = e->load[0] >> 4;
    if (e->tag != 0x37b2u || side < 1u || side > 2u) return;
    tu32 k = (e->load[0] & 15u) * 2u + side - 1u;
    for (tu32 i = 0; i < (tu32)P_COUNT; ++i) out->p[k][i] = (unsigned short)(e->load[1u + 2u * i] | e->load[2u + 2u * i] << 8);
    e->got = e->got | 1u << k;
}
enum { EAR_PULL = 655 };                      // a hundredth, Q30 of Q14: more follows a wrong speed and loses real recordings
static int ear_size(int x) { return x < 0 ? -x : x; }
static void ear_bit(Po32Ear* e, Heard* out) {
    int i = e->i, q = e->q, a = e->was_i, b = e->was_q;
    e->was_i = i; e->was_q = q; e->i = e->q = 0;
    if (!e->begun) { e->begun = 1; return; }
    tu32 most = (tu32)(ear_size(i) | ear_size(q) | ear_size(a) | ear_size(b)), down = 0;
    while (most >> down > 16383u) ++down;
    i >>= down; q >>= down; a >>= down; b >>= down;
    tu32 one = i * a + q * b >= 0;
    if ((a > 0) != (i > 0)) {                     // turned over: the shares of the two bits say how far off its edges are
        int now = ear_size(i), then = ear_size(a);
        tu32 all = (tu32)(now + then);
        if (all) {
            int off = now - then;
            int e14 = (int)udiv((tu32)ear_size(off) << 14, all);
            e->bit += (off < 0 ? -e14 : e14) * EAR_PULL;                  // a part of it, Q30
        }
    }
    if (!e->synced) {
        e->sync_low = e->sync_low >> 1 | e->sync_high << 31;
        e->sync_high = e->sync_high >> 1 | one << 31;
        if (e->sync_low != 0x55555555u || e->sync_high != 0xcf9d1914u) return;
        e->synced = 1;
        e->state = 0x1d0fu;
        e->byte = e->bits = e->place = 0;
        return;
    }
    e->byte |= one << e->bits;
    if (++e->bits < 8u) return;
    tu32 byte = e->byte;
    e->byte = e->bits = 0;
    ear_byte(e, byte, out);
}
// One frame of sound, 16 bits
static inline void ear_frame(Po32Ear* e, int s, Heard* out) {
    e->at += e->turn;
    e->i += mul16(s, sine_q15(e->at)) >> 8;
    e->q += mul16(s, sine_q15(e->at + 0x40000000u)) >> 8;
    e->bit += (int)e->step;
    if (e->bit >= 1 << 30) { e->bit -= 1 << 30; ear_bit(e, out); }
}

// ---- a WAV file's head: where its sound is and how it is kept
struct Wave { tu32 at, bytes, rate, sides, size, real; };                 // size: bytes a value; real: 1 for floats
static tu32 le(const unsigned char* b, tu32 n) { tu32 v = 0; for (tu32 i = 0; i < n; ++i) v |= (tu32)b[i] << (8u * i); return v; }
// One step along the file's chunks: `b` holds 48 bytes from `*at`. 1: the sound found; 0: go on at the new *at; -1: not one
static int wave_step(Wave* w, const unsigned char* b, tu32* at) {
    if (*at == 0u) {
        w->sides = 0;
        if (le(b, 4) != 0x46464952u || le(b + 8, 4) != 0x45564157u) return -1;
        *at = 12;
        return 0;
    }
    tu32 name = le(b, 4), size = le(b + 4, 4);
    if (name == 0x20746d66u) {                    // "fmt "
        tu32 kind = le(b + 8, 2), bits = le(b + 22, 2);
        if (kind == 0xfffeu) kind = le(b + 32, 2);
        w->sides = le(b + 10, 2);
        w->rate = le(b + 12, 4);
        w->size = bits >> 3;
        w->real = kind == 3u;
        if ((kind != 1u && kind != 3u) || w->sides < 1u || w->sides > 8u || w->rate < 16000u || w->rate > 192000u) return -1;
        if (kind == 3u ? bits != 32u : bits != 16u && bits != 24u && bits != 32u) return -1;
    } else if (name == 0x61746164u) {             // "data"
        if (!w->sides) return -1;
        w->at = *at + 8u;
        w->bytes = size;
        return 1;
    }
    if (size > 0x3fffffffu) return -1;
    *at += 8u + size + (size & 1u);
    return 0;
}
// A value as 16 bits
static int wave_value(const Wave* w, const unsigned char* b) {
    if (!w->real) return (int)(short)le(b + w->size - 2u, 2);
    tu32 v = le(b, 4), power = v >> 23 & 255u;
    if (power < 112u) return 0;
    int s = power >= 127u ? 32767 : (int)(((v & 0x7fffffu) | 0x800000u) >> (135u - power));
    return v >> 31 ? -s : s;
}
