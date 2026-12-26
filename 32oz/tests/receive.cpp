// Every PO-32 recording given (WAV files) read by 32oz's receiver and by libpo's decoder: the same sounds, value for value.
// With none given, a frame of 32oz's own at several levels, rates and speeds, with noise.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
typedef unsigned int u32;
typedef unsigned short u16;
static u32 udiv(u32 a, u32 b) { return a / b; }
#include "../32oz_dsp.h"
#include "../32oz_po32.h"
#include "../32oz_ear.h"
extern "C" {
#include "po32.h"
}
static Heard theirs; static u32 their_got;
static int packet(const po32_packet_t* p, void*) {
    if (p->tag_code != 0x37b2) return 0;
    u32 k = (p->payload[0] & 15u) * 2u + (p->payload[0] >> 4) - 1u;
    for (int i = 0; i < P_COUNT; ++i) theirs.p[k][i] = (u16)(p->payload[1 + 2 * i] | p->payload[2 + 2 * i] << 8);
    their_got |= 1u << k;
    return 0;
}
static int same(const Heard& a, u32 ga, const Heard& b, u32 gb) {
    int bad = ga != gb;
    for (int k = 0; k < 32; ++k) if (ga >> k & 1) for (int i = 0; i < P_COUNT; ++i) bad += a.p[k][i] != b.p[k][i];
    return bad;
}
int main(int c, char** v) {
    int bad = 0;
    for (int f = 1; f < c; ++f) {
        std::vector<unsigned char> d; FILE* h = fopen(v[f], "rb"); int x; while ((x = fgetc(h)) != EOF) d.push_back((unsigned char)x); fclose(h);
        Wave w; u32 at = 0; int r = 0; d.resize(d.size() + 48);
        while (!r && at < d.size() - 48) r = wave_step(&w, &d[at], &at);
        if (r != 1) { printf("%s: no sound found\n", v[f]); ++bad; continue; }
        if (w.at + w.bytes > d.size() - 48) w.bytes = (u32)d.size() - 48 - w.at;
        static Po32Ear e; static Heard ours; ear_start(&e, w.rate);
        u32 step = w.size * w.sides, n = w.bytes / step, used = 0; std::vector<float> a(n);
        for (u32 i = 0; i < n; ++i) { int s = wave_value(&w, &d[w.at + i * step]); a[i] = s / 32768.f; if (!e.over) { ear_frame(&e, s, &ours); used = i; } }
        po32_demodulator_t dm; their_got = 0; po32_demodulator_init(&dm, (float)w.rate); po32_demodulator_push(&dm, a.data(), n, packet, nullptr);
        int b = same(ours, e.got, theirs, their_got) + (their_got != 0xffffffffu); bad += b;
        printf("%s: %u Hz, %u sides, %u bytes a value%s: heard %08x of libpo's %08x, %.1f of %.1f s needed, %d faults\n", v[f], w.rate, w.sides, w.size, w.real ? " (float)" : "", e.got, their_got, used / (double)w.rate, n / (double)w.rate, b);
    }
    static Layout l; srand(5);
    for (int n = 0; n < 16; ++n) for (int s = 0; s < 2; ++s) { l.pad[n][s].used = 1; for (int i = 0; i < P_COUNT; ++i) l.pad[n][s].p[i] = (u16)(rand() ^ rand() << 7); }
    static unsigned char bytes[PO32_FRAME_MOST]; u32 len = po32_frame(&l, bytes);
    Heard sent; for (int k = 0; k < 32; ++k) for (int i = 0; i < P_COUNT; ++i) sent.p[k][i] = l.pad[k >> 1][k & 1].p[i];
    const double RATES[] = {44100, 48000, 22050, 96000}, LOUD[] = {1, .1, .003}, FAST[] = {1, 1.0003, .9997}, NOISE[] = {0, .2};
    int runs = 0, faults = 0;
    for (double rate : RATES) for (double loud : LOUD) for (double fast : FAST) for (double noise : NOISE) {
        static Po32Ear e; static Heard ours; ear_start(&e, (u32)rate); double t = -0.31, baud = 14e6 / 11648 * fast; int turned = 0; long bit = -1;
        for (; bit < (long)len * 8 + 40;) {
            t += baud / rate; double s = 0;
            while ((long)floor(t) > bit) { ++bit; if (bit < (long)len * 8 && bit >= 0) turned ^= 1 ^ (bytes[bit >> 3] >> (bit & 7) & 1); }
            if (t >= 0 && bit < (long)len * 8) s = sin(2 * M_PI * 3 * t) * (turned ? -1 : 1);
            s += noise * (rand() / (double)RAND_MAX * 2 - 1);
            ear_frame(&e, (int)lrint(s * loud * 26000), &ours);
        }
        int b = same(ours, e.got, sent, 0xffffffffu); ++runs; if (b) { ++faults; printf("rate %.0f loud %.3f speed %.3f noise %.1f: heard %08x, %d faults\n", rate, loud, fast, noise, e.got, b); }
    }
    printf("%d made transfers, %d with faults\n", runs, faults);
    return bad || faults ? 1 : 0;
}
