// 32oz's PO-32 transfer handed to libpo's decoder: tests/transfer.sh <a checkout of libpo>
#include "../32oz_dsp.h"
#include "../32oz_po32.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <cmath>
extern "C" {
#include "po32.h"
}
static Layout want;
static int seen, wrong, knobs;
static int packet(const po32_packet_t* p, void*) {
    if (p->tag_code == PO32_TAG_KNOB) {                                 // a pad's knobs: the pitch in the middle, the morph on what was sent
        po32_knob_packet_t k;
        if (po32_packet_decode(p->tag_code, p->payload, p->payload_len, &k) != PO32_OK) { ++wrong; return 0; }
        const Layer* y = want.pad[k.instrument - 1];
        if (!y[0].used && !y[1].used) ++wrong;
        if (k.value != (k.kind == PO32_KNOB_PITCH ? 128 : y[0].used ? 1 : 255)) ++wrong;
        ++knobs;
        return 0;
    }
    po32_patch_packet_t q;
    if (p->tag_code != PO32_TAG_PATCH || po32_packet_decode(p->tag_code, p->payload, p->payload_len, &q) != PO32_OK) { ++wrong; return 0; }
    const Layer& y = want.pad[q.instrument - 1][q.side == PO32_PATCH_RIGHT];
    if (!y.used) ++wrong;
    const float* f = &q.params.OscWave;
    for (int i = 0; i < P_COUNT; ++i) if (std::lround(f[i] * 65535.0) != y.p[i]) ++wrong;
    ++seen;
    return 0;
}
int main() {
    int bad = 0;
    srand(5);
    // full, one layer, only A, only B, random; clean, quiet, noisy, and a clock 0.05 % off (crystals: 0.01)
    for (int kind = 0; kind < 5; ++kind)
        for (int fault = 0; fault < 5; ++fault) {
            std::memset(&want, 0, sizeof want);
            int layers = 0;
            for (int n = 0; n < PADS; ++n)
                for (int s = 0; s < 2; ++s) {
                    bool on = kind == 0 || (kind == 1 && n == 9 && s == 1) || (kind == 2 && s == 0) || (kind == 3 && s == 1) || (kind == 4 && rand() % 2);
                    if (!on) continue;
                    ++layers;
                    want.pad[n][s].used = 1;
                    for (int i = 0; i < P_COUNT; ++i) want.pad[n][s].p[i] = (unsigned short)(i == n % P_COUNT ? 65535 : i == s ? 0 : rand() & 65535);
                }
            static unsigned char bytes[PO32_FRAME_MOST];
            unsigned length = po32_frame(&want, bytes);
            Po32Tone t;
            po32_start(&t, bytes, length);
            std::vector<float> a(4000, 0.f);
            int block[64];
            unsigned more = 1;
            while (more) { more = po32_tone(&t, block, 64); for (int x : block) a.push_back(x / 2147483648.f); }
            a.resize(a.size() + 4000, 0.f);
            if (fault == 1) for (float& x : a) x *= .01f;
            if (fault == 2) for (float& x : a) x += .25f * (rand() / (float)RAND_MAX * 2 - 1);
            if (fault >= 3) {
                double r = fault == 3 ? 1.0005 : .9995;
                std::vector<float> b;
                for (double at = 0; at < a.size() - 2; at += r) { size_t i = (size_t)at; float f = at - i; b.push_back(a[i] + f * (a[i + 1] - a[i])); }
                a.swap(b);
            }
            po32_demodulator_t d;
            po32_demodulator_init(&d, 44100.f);
            seen = wrong = knobs = 0;
            int pads = 0;
            for (int n = 0; n < PADS; ++n) pads += want.pad[n][0].used || want.pad[n][1].used;
            po32_demodulator_push(&d, a.data(), a.size(), packet, nullptr);
            po32_demodulator_flush(&d, packet, nullptr);
            bool ok = po32_demodulator_done(&d) && seen == layers && knobs == 2 * pads && !wrong;
            if (!ok) ++bad;
            std::printf("kit %d fault %d: %2d layers, %5.1f s, read %2d and %2d knobs, wrong %d, end %d%s\n", kind, fault, layers, length * 8 / 1201.923, seen, knobs, wrong, po32_demodulator_done(&d), ok ? "" : "  FAULT");
        }
    // and byte for byte what libpo's own builder makes
    static unsigned char ours[PO32_FRAME_MOST], theirs[PO32_FRAME_MOST];
    unsigned n = po32_frame(&want, ours);
    po32_builder_t b;
    po32_builder_init(&b, theirs, sizeof theirs);
    for (int i = 0; i < PADS; ++i) for (int s = 0; s < 2; ++s) if (want.pad[i][s].used) {
        unsigned char q[43] = {(unsigned char)((s ? 0x20 : 0x10) | i)};
        for (int k = 0; k < P_COUNT; ++k) { q[1 + 2 * k] = want.pad[i][s].p[k] & 255; q[2 + 2 * k] = want.pad[i][s].p[k] >> 8; }
        po32_builder_append_packet(&b, PO32_TAG_PATCH, q, 43, nullptr);
    }
    for (int i = 0; i < PADS; ++i) if (want.pad[i][0].used || want.pad[i][1].used)
        for (int k = 0; k < 2; ++k) {
            po32_knob_packet_t knob = {(uint8_t)(i + 1), k ? PO32_KNOB_MORPH : PO32_KNOB_PITCH, (uint8_t)(!k ? 128 : want.pad[i][0].used ? 1 : 255)};
            po32_packet_t q;
            po32_packet_encode(PO32_TAG_KNOB, &knob, &q);
            po32_builder_append(&b, &q);
        }
    size_t m = 0;
    po32_builder_finish(&b, &m);
    bool same = m == n && !std::memcmp(ours, theirs, n);
    std::printf("the bytes of libpo's builder: %s\n%d fault(s)\n", same ? "the same" : "NOT THE SAME", bad + !same);
    return bad || !same;
}
