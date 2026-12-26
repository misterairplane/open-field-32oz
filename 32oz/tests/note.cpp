// Where a note's pitch goes, from its first three blocks: every pair of notes, at every speed of glide.
#include <cmath>
#include <cstdio>
#include "../32oz_dsp.h"
typedef unsigned u32;
#include "../32oz_note.h"
int main() {
    const double part[] = {0, .0066, .05, .1, .2, .3, .4, .5, .6157, .7, .8, .9, .95, .98};
    int wrong = 0, all = 0;
    for (double r : part) {
        int bad = 0, n = 0, lost = 0;
        for (int from = 20; from <= 110; ++from)
            for (int to = 29; to <= 100; ++to)
                for (int k = 0; k < 3; ++k) {     // begun a block or two into the glide, or put there after the first block
                    double a = 21426141 * pow(2, (from - 69) / 12.), b = 21426141 * pow(2, (to - 69) / 12.), s[3];
                    for (int i = 0; i < 3; ++i) s[i] = b + (a - b) * pow(r, i + (k == 1 ? 1 : 0));
                    if (k == 2) s[1] = s[2] = b;
                    Ahead h = note_ahead((u32)s[0], (u32)s[1], (u32)s[2]);
                    ++n;
                    lost += h.how != AHEAD_SURE;
                    if (((h.note + 32768) >> 16) != to) ++bad;
                }
        printf("leaves %.4f a block: %d notes, %d wrong, %d not sure\n", r, n, bad, lost);
        wrong += bad; all += n;
    }
    printf("%d notes, %d wrong\n", all, wrong);
    return wrong != 0;
}
