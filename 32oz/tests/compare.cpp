// Holds 32oz's fixed-point voice (32oz_dsp.h) to libpo's own float voice (po32_synth.c), on a computer.
//
//   tests/check.sh <a checkout of libpo>
//
// For each patch: one second at 44,100 frames, both voices, the same velocity. Two measures:
//   snr   the float voice's power over the difference's, sample for sample, in dB
//   env   the largest difference of the two voices' loudness in 10 ms windows, in dB, over the windows where the float
//         voice is louder than -60 dBFS and within 40 dB of its loudest window: what an ear compares when phases
//         have drifted apart
// Prints one line a patch, and the worst of each at the end. Answers 1 when a patch is worse than the limits.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "../32oz_dsp.h"
extern "C" {
#include "po32_synth.h"
}

static const int SR = 44100;

static void to_float(const Oz32Patch& t, po32_patch_params_t* f) {
    float* d = &f->OscWave;
    for (int i = 0; i < P_COUNT; ++i) d[i] = t.p[i] / 65535.0f;
}

struct Result { double snr, env; };

static Result compare(const Oz32Patch& patch, int velocity, const char* name, FILE* wav_dir_marker) {
    (void)wav_dir_marker;
    po32_patch_params_t fp;
    std::memset(&fp, 0, sizeof fp);
    to_float(patch, &fp);
    po32_synth_t synth;
    po32_synth_init(&synth, SR);
    std::vector<float> ref(SR);
    size_t got = 0;
    po32_synth_render(&synth, &fp, velocity, 1.0f, ref.data(), ref.size(), &got);

    Oz32Voice v;
    std::memset(&v, 0, sizeof v);
    std::vector<double> fx(SR);
    if (getenv("OZ32_FRAME")) {                                   // the frame form, oz32_frame
        oz32_start(&v, &patch, velocity);
        for (int i = 0; i < SR; ++i) fx[i] = v.on ? oz32_frame(&v) / 16777216.0 : 0.0;
    } else {                                                       // the block form, what the unit runs
        oz32_hit(&v, &patch, velocity);
        int buf[64];
        for (int i = 0; i + 64 <= SR; i += 64) {
            oz32_block(&v, buf, 64);
            for (int k = 0; k < 64; ++k) fx[i + k] = buf[k] / 16777216.0;
        }
    }

    double ps = 0, pd = 0;
    for (int i = 0; i < SR; ++i) {
        ps += (double)ref[i] * ref[i];
        double d = ref[i] - fx[i];
        pd += d * d;
    }
    if (getenv("OZ32_DUMP") && std::strcmp(getenv("OZ32_DUMP"), name) == 0) {
        for (int w = 0; w + 441 <= SR; w += 441) {
            double a = 0, b = 0;
            for (int i = w; i < w + 441; ++i) { a += (double)ref[i] * ref[i]; b += fx[i] * fx[i]; }
            std::printf("  %4d ms  ref %8.5f  fx %8.5f   ref[%d]=%+.5f fx=%+.5f\n", w * 1000 / SR, std::sqrt(a / 441), std::sqrt(b / 441), w, ref[w], fx[w]);
        }
    }
    Result r;
    r.snr = ps <= 0 ? 999 : pd <= 0 ? 999 : 10 * std::log10(ps / pd);
    r.env = 0;
    const int W = SR / 100;
    double loudest = 0;
    for (int w = 0; w + W <= SR; w += W) {
        double a = 0;
        for (int i = w; i < w + W; ++i) a += (double)ref[i] * ref[i];
        loudest = std::fmax(loudest, std::sqrt(a / W));
    }
    for (int w = 0; w + W <= SR; w += W) {
        double a = 0, b = 0;
        for (int i = w; i < w + W; ++i) { a += (double)ref[i] * ref[i]; b += fx[i] * fx[i]; }
        a = std::sqrt(a / W);
        b = std::sqrt(b / W);
        if (a < 0.001 || a < loudest * 0.01) continue;           // within 40 dB of the hit's loudest window
        double db = 20 * std::log10((b + 1e-9) / a);
        if (std::fabs(db) > std::fabs(r.env)) r.env = db;
    }
    std::printf("%-22s vel %3d  snr %7.1f dB  env %+6.2f dB  peak %.3f\n", name, velocity, r.snr, r.env,
                [&] { double m = 0; for (float x : ref) m = std::fmax(m, std::fabs(x)); return m; }());
    return r;
}

// A patch from libpo-style values 0.0..1.0.
static Oz32Patch make(std::initializer_list<double> vals) {
    Oz32Patch t;
    int i = 0;
    for (double x : vals) t.p[i++] = (unsigned short)std::lround(x * 65535.0);
    while (i < P_COUNT) t.p[i++] = 0;
    return t;
}

int main(int argc, char** argv) {
    if (argc > 2 && std::strcmp(argv[1], "--patch") == 0) {          // one patch: 21 values 0..1, comma separated
        Oz32Patch t = {};
        const char* c = argv[2];
        for (int i = 0; i < P_COUNT; ++i) {
            t.p[i] = (unsigned short)std::lround(std::strtod(c, (char**)&c) * 65535.0);
            if (*c == ',') ++c;
        }
        setenv("OZ32_DUMP", "patch", 1);
        compare(t, argc > 3 ? std::atoi(argv[3]) : 127, "patch", nullptr);
        return 0;
    }
    struct Named { const char* name; Oz32Patch p; };
    // OscWave OscFreq OscAtk OscDcy ModMode ModRate ModAmt NFilMod NFilFrq NFilQ NEnvMod NEnvAtk NEnvDcy Mix Dist
    // EQFreq EQGain Level OscVel NVel ModVel
    std::vector<Named> set = {
        {"kick sine sweep", make({0, .18, 0, .45, 0, .35, .75, 0, .5, .2, 0, 0, .2, 0, 0, .5, .5, .84, .5, .5, .5})},
        {"snare bp noise", make({.5, .32, 0, .3, 0, .5, .6, .5, .62, .35, 0, 0, .42, .6, 0, .5, .5, .84, .5, .5, .5})},
        {"hat hp", make({1, .7, 0, .1, 0, .5, .5, 1, .85, .25, 0, 0, .3, 1, 0, .5, .5, .84, .5, .5, .5})},
        {"clap ring", make({0, .5, 0, .1, 0, .5, .5, .5, .58, .3, 1, .05, .45, 1, 0, .5, .5, .84, .5, .5, .5})},
        {"tom sine mod", make({0, .3, .02, .5, .5, .3, .6, 0, .5, .2, 0, 0, .2, .2, 0, .5, .5, .84, .5, .5, .5})},
        {"zap noise mod", make({2 / 3. + .01, .45, 0, .4, 1, .6, .7, 0, .4, .2, .5, .1, .3, .3, 0, .5, .5, .84, .5, .5, .5})},
        {"dist kick", make({0, .17, 0, .5, 0, .4, .8, 0, .5, .2, 0, 0, .2, 0, .5, .5, .5, .7, .5, .5, .5})},
        {"soft dist", make({1 / 3. + .01, .4, 0, .4, 0, .5, .5, 0, .5, .2, 0, 0, .2, .3, .15, .5, .5, .8, .5, .5, .5})},
        {"eq boost", make({0, .35, 0, .4, 0, .5, .5, .5, .5, .3, 0, 0, .3, .4, 0, .55, .9, .84, .5, .5, .5})},
        {"eq cut", make({1, .35, 0, .4, 0, .5, .5, .5, .5, .3, 0, 0, .3, .4, 0, .45, .1, .84, .5, .5, .5})},
        {"lin env", make({0, .4, 0, .3, 0, .5, .5, 0, .6, .25, .5, .2, .35, .5, 0, .5, .5, .84, .5, .5, .5})},
        {"high q lp", make({0, .4, 0, .3, 0, .5, .5, 0, .45, .85, 0, 0, .35, .7, 0, .5, .5, .75, .5, .5, .5})},
        {"high q bp", make({0, .4, 0, .3, 0, .5, .5, .5, .6, .9, 0, .0, .35, .7, 0, .5, .5, .84, .5, .5, .5})},
        {"slow attack", make({0, .4, .4, .5, 0, .5, .5, 0, .6, .25, 0, .4, .4, .5, 0, .5, .5, .84, .5, .5, .5})},
        {"long decay", make({0, .25, 0, .9, 0, .1, .6, 0, .6, .25, 0, 0, .8, .3, 0, .5, .5, .84, .5, .5, .5})},
    };
    srand(7);
    for (int r = 0; r < 25; ++r) {
        Oz32Patch t = {};
        for (int i = 0; i < P_COUNT; ++i) t.p[i] = (unsigned short)((rand() % 4096) * 65535 / 4095);
        t.p[P_LEVEL] = (unsigned short)((2800 + rand() % 900) * 65535 / 4095);
        static char names[25][16];
        std::snprintf(names[r], sizeof names[r], "random %d", r);
        set.push_back({names[r], t});
    }
    double worst_snr = 999, worst_env = 0;
    int bad = 0;
    for (auto& n : set) {
        for (int vel : {127, 64}) {
            Result r = compare(n.p, vel, n.name, nullptr);
            if (r.snr < worst_snr) worst_snr = r.snr;
            if (std::fabs(r.env) > std::fabs(worst_env)) worst_env = r.env;
            if (std::fabs(r.env) > 1.0) ++bad;
        }
    }
    std::printf("worst: snr %.1f dB, env %+.2f dB; %d run(s) with a loudness off by more than 1 dB\n", worst_snr, worst_env, bad);
    return bad ? 1 : 0;
}
