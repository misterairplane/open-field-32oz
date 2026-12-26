// A PO-32's sixteen sounds, each with its two layers, and their transfer: the bytes of a frame and the tone that carries
// them, after Eric Lewis's libpo (MIT; its docs/PROTOCOL.md). tests/transfer.cpp hands the tone to libpo's own decoder.
//
// A frame is 128 bytes to lock onto, a packet for each layer, and 5 bytes of end. A packet holds a sound's number and
// side and its 21 values as they are kept here, 16 bits each. A layer with nothing on it has no packet, so the PO-32's
// own sound stays there; patterns are not touched.
//
// A PO-32 also keeps a pitch and a morph knob for each sound, beside its values, and plays the sound moved by them. So
// after all the sounds each pad sent has its two knobs put back: the pitch to its middle, the morph to A (to B where only
// B was sent). They come last, as a PO-32's own dump has its knobs: a reader that wants sounds alone stops there.
#pragma once

enum { PADS = 16, LAYER_NAME = 24, PO32_MARK = 0x31323350, PO32_FRAME_MOST = 128 + PADS * 2 * (48 + 7) + 5 };
struct Layer { unsigned short p[P_COUNT], used; char name[LAYER_NAME]; };
struct Layout { tu32 mark; Layer pad[PADS][2]; };                       // also a file of the folder, as it is

struct Po32Writer { unsigned char* out; tu32 at, state; };
static void po32_state(Po32Writer* w, tu32 x) { w->state = ((w->state << 8 | x) ^ x << 12 ^ x << 5) & 0xffffu; }
static void po32_byte(Po32Writer* w, tu32 raw) {
    w->out[w->at++] = (unsigned char)(raw + w->state);
    tu32 x = (raw ^ w->state >> 8) & 255u;
    po32_state(w, x ^ x >> 4);
}
static void po32_close(Po32Writer* w) { tu32 s = w->state; po32_byte(w, s & 255u); po32_byte(w, s >> 8); }
enum { PO32_KNOB_PITCH_AT = 0x00, PO32_KNOB_MORPH_AT = 0x10, PO32_PITCH_MIDDLE = 0x80, PO32_MORPH_A = 1, PO32_MORPH_B = 255 };
static void po32_knob(Po32Writer* w, tu32 which, tu32 value) {
    po32_byte(w, 0x54);                                                 // a knob's tag, a354
    po32_byte(w, 0xa3);
    po32_byte(w, 2);
    po32_byte(w, which);
    po32_byte(w, value);
    po32_close(w);
}

// Writes a layout's frame, PO32_FRAME_MOST bytes at most; how long it is, 0 with nothing on the pads
static tu32 po32_frame(const Layout* l, unsigned char* out) {
    static const unsigned char SYNC[4] = {0x14, 0x19, 0x9d, 0xcf};
    Po32Writer w = {out, 0, 0x1d0fu};
    tu32 layers = 0;
    while (w.at < 124u) out[w.at++] = 0x55;
    for (tu32 i = 0; i < 4u; ++i) out[w.at++] = SYNC[i];
    for (tu32 n = 0; n < (tu32)PADS; ++n)
        for (tu32 side = 0; side < 2u; ++side) {
            const Layer* y = &l->pad[n][side];
            if (!y->used) continue;
            ++layers;
            po32_byte(&w, 0xb2);                                        // a sound's tag, 37b2
            po32_byte(&w, 0x37);
            po32_byte(&w, 1u + 2u * P_COUNT);
            po32_byte(&w, (side ? 0x20u : 0x10u) | n);
            for (tu32 i = 0; i < (tu32)P_COUNT; ++i) { po32_byte(&w, y->p[i] & 255u); po32_byte(&w, y->p[i] >> 8); }
            po32_close(&w);
        }
    for (tu32 n = 0; n < (tu32)PADS; ++n) {
        if (!l->pad[n][0].used && !l->pad[n][1].used) continue;
        po32_knob(&w, PO32_KNOB_PITCH_AT | n, PO32_PITCH_MIDDLE);
        po32_knob(&w, PO32_KNOB_MORPH_AT | n, l->pad[n][0].used ? PO32_MORPH_A : PO32_MORPH_B);
    }
    po32_byte(&w, 0xc3);
    po32_byte(&w, 0x71);
    out[w.at++] = (unsigned char)w.state;
    po32_state(&w, (w.state >> 12 ^ w.state >> 8) & 255u);
    po32_close(&w);
    return layers ? w.at : 0u;
}

// The tone: a sine of 3,605.8 Hz, three turns a bit (1,201.9 bits a second); a 0 turns it over, a 1 leaves it
enum { PO32_BIT_STEP = 117057150, PO32_LOUD = 23000 };                  // 14 MHz / 11,648 at 44,100, of 2^32; 0.7 of full at most
struct Po32Tone { const unsigned char* bytes; tu32 bits, bit, phase, turned; int loud; };
static void po32_start(Po32Tone* t, const unsigned char* bytes, tu32 length) {
    t->bytes = bytes;
    t->bits = length * 8u;
    t->bit = 0;
    t->phase = 0u - (tu32)PO32_BIT_STEP;                                 // the first frame begins the first bit
    t->turned = 0;
    t->loud = PO32_LOUD;
}
// Fills n frames, Q31; 0 once every bit is out (the rest silent)
static tu32 po32_tone(Po32Tone* t, int* out, tu32 n) {
    for (tu32 k = 0; k < n; ++k) {
        tu32 was = t->phase;
        t->phase = was + (tu32)PO32_BIT_STEP;
        if (t->phase < was) {
            if (t->bit >= t->bits) {
                t->phase = was;
                for (; k < n; ++k) out[k] = 0;
                return 0;
            }
            t->turned ^= 1u ^ ((tu32)t->bytes[t->bit >> 3] >> (t->bit & 7u) & 1u);
            ++t->bit;
        }
        int s = mul16(sine_q15(t->phase * 3u), t->loud) << 1;
        out[k] = t->turned ? s : -s;
    }
    return 1;
}
