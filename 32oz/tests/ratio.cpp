// The ratio lock, against the PO-32 voice's own formulas (libpo's): 20 x 1000^p Hz the pitch, 2000 r 10^(3.5 (r - 1)) the sine's rate
#include <cmath>
#include <cstdio>
#include "../32oz_ratio.h"
static double pitch_hz(double v) { return 20.0 * pow(1000.0, v / 65535.0); }
static double rate_hz(double v) { double r = v / 65535.0; return 2000.0 * r * pow(10.0, 3.5 * (r - 1.0)); }
int main() {
    double worst = 0, low = 0; long held = 0, stopped = 0, bad = 0;
    for (int r0 = 1; r0 <= 65535; r0 += 97) for (int p0 = 0; p0 <= 100; p0 += 5) for (int p1 = 0; p1 <= 100; ++p1) {
        unsigned a = (p0 * 65535u + 50) / 100, b = (p1 * 65535u + 50) / 100, r = ratio_rate(a, r0, b);
        double want = rate_hz(r0) * pitch_hz(b) / pitch_hz(a);
        if (!r) { ++stopped; if (want < rate_hz(65535) * 0.999 && want > rate_hz(300) * 1.1) ++bad; continue; }
        if (r > 65535u) ++bad;
        ++held;
        double cents = fabs(1200 * log2(rate_hz(r) / want));
        if (r0 >= 6554 && r >= 6554) { if (cents > worst) worst = cents; }
        else if (r0 >= 1311 && r >= 1311 && cents > low) low = cents;
    }
    printf("%ld held, %ld stopped at an end, %ld wrong; the most off: %.2f cents with both rates 10 or more, %.2f from 2\n", held, stopped, bad, worst, low);
    return bad || worst > 3;
}
