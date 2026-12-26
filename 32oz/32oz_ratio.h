// The ratio lock: the sine pitch modulation's rate goes with the pitch, so that the two keep their ratio, as an FM
// patch wants. It only moves the rate's own value, one of the 65,536 a PO-32 has for it: nothing here is sound of its own.
#pragma once
#include "32oz_dsp.h"

static int ratio_pitch(tu32 p) { return OZ32_FREQ_LOG0 + mulp(OZ32_FREQ_SPAN, p); }      // log2 of the step, Q16, as the voice has it
// The rate that is to pitch `p` what `r0` is to `p0`; 0 where a rate cannot go that far (r0 0, a sine that stands still, has no ratio)
static tu32 ratio_rate(tu32 p0, tu32 r0, tu32 p) {
    if (p == p0) return r0;
    int want = lerp(T_MOD_SINE, r0) + ratio_pitch(p) - ratio_pitch(p0);
    if (want < T_MOD_SINE[1] || want > lerp(T_MOD_SINE, 65535)) return 0;
    tu32 r = 256;                                 // the table is flat below its first cell
    for (tu32 b = 32768; b; b >>= 1) if (r + b <= 65535u && lerp(T_MOD_SINE, r + b) <= want) r += b;
    if (r < 65535u && lerp(T_MOD_SINE, r + 1u) - want < want - lerp(T_MOD_SINE, r)) ++r;
    return r;
}
