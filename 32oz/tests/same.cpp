// Built twice by tests/same.sh: with -DWAS around an earlier commit's voice, and around the voice as it is. Each patch
// is played by both, and every sample and the voice's whole state after every block are compared.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#if defined(WAS)
namespace was {
#include "32oz_dsp.h"
}
extern "C" void was_start(void* v, const unsigned short* p, int vel, unsigned seed) {
    was::Oz32Patch t; std::memcpy(t.p, p, sizeof t.p);
    was::oz32_start_seeded((was::Oz32Voice*)v, &t, vel, seed); was::block_start((was::Oz32Voice*)v);
}
extern "C" void was_render(void* v, int* o) { was::oz32_render((was::Oz32Voice*)v, o, 128, 32767); }
extern "C" unsigned was_size() { return sizeof(was::Oz32Voice); }
#else
#include "32oz_dsp.h"
extern "C" void was_start(void*, const unsigned short*, int, unsigned);
extern "C" void was_render(void*, int*);
extern "C" unsigned was_size();
static unsigned long long r;
static unsigned next() { r ^= r << 13; r ^= r >> 7; r ^= r << 17; return (unsigned)(r >> 16); }
int main(int c, char** a) {
    int patches = c > 1 ? atoi(a[1]) : 20000, wrong = 0; r = 88172645463325252ull * (unsigned)(c > 2 ? atoi(a[2]) : 1) | 1u;
    if (was_size() != sizeof(Oz32Voice)) { std::printf("the voice's state has another size\n"); return 1; }
    long long frames = 0, sounding = 0;
    int kinds[3][3][3][3] = {}, shaped[4] = {};
    for (int i = 0; i < patches; ++i) {
        Oz32Patch p; std::memset(&p, 0, sizeof p);
        for (int k = 0; k < P_COUNT; ++k) { unsigned x = next(); p.p[k] = (x & 7u) == 0 ? 0 : (x & 7u) == 1 ? 65535 : (unsigned short)(next()); }
        if (next() & 1u) p.p[P_DIST] = 0;
        if (next() & 1u) p.p[P_EQ_GAIN] = 32768;
        if (next() & 1u) { p.p[P_OSC_DCY] >>= 1; p.p[P_NENV_DCY] >>= 1; }
        int vel = (int)(next() & 127u); unsigned seed = next();
        static Oz32Voice n, w; std::memset(&n, 0, sizeof n); std::memset(&w, 0, sizeof w);
        oz32_start_seeded(&n, &p, vel, seed); block_start(&n); was_start(&w, p.p, vel, seed);
        ++kinds[n.wave][n.mod_kind][n.nenv_kind][n.filt_kind]; ++shaped[n.use_dist | n.use_eq << 1];
        int bad = std::memcmp(&n, &w, sizeof n) != 0;
        for (int b = 0; b < 400 && !bad; ++b) {
            int x[128], y[128];
            oz32_render(&n, x, 128); was_render(&w, y);
            frames += 128;
            if (n.on) ++sounding;
            bad = std::memcmp(x, y, sizeof x) || std::memcmp(&n, &w, sizeof n);
            if (bad) std::printf("patch %d block %d differs (wave %u mod %u env %u filter %u dist %u eq %u)\n", i, b, n.wave, n.mod_kind, n.nenv_kind, n.filt_kind, n.use_dist, n.use_eq);
            if (!n.on) break;
        }
        wrong += bad;
        if (wrong > 10) break;
    }
    int least_kind = 1 << 30;
    for (auto& a1 : kinds) for (auto& a2 : a1) for (auto& a3 : a2) for (int x : a3) if (x < least_kind) least_kind = x;
    std::printf("%d patches, %lld samples, %lld sounding blocks, each of 81 kinds at least %d times, plain/dist/eq/both %d/%d/%d/%d: %d differ\n",
                patches, frames, sounding, least_kind, shaped[0], shaped[1], shaped[2], shaped[3], wrong);
    return wrong != 0;
}
#endif
