// 32oz's drawings: one for each edit page, of what the page's knobs do, worked out from the values alone (no sound is
// rendered), so a drawing stands whole in the frame its value changed. In the look of the unit's own envelope and EQ
// screens: thin smooth curves, a dot where a knob holds something, dashed ground lines and ruler ticks, each part in the
// colour of the knob that moves it.
//
// A drawing is five layers of coverage, one a colour, kept until a value changes and laid on the canvas every frame.
#pragma once

enum { INK_LIGHT, INK_OCHRE, INK_GREY, INK_ORANGE, INK_DARK, INKS };
enum { ART_W = 440, ART_H = 100, ART_X = 20, ART_Y = 48 };      // where the drawing stands on the screen
struct alignas(4) Art { unsigned char ink[INKS][ART_H][ART_W]; short top[INKS], bottom[INKS]; };
static Art art;

static void art_clear() {
    for (tu32 c = 0; c < (tu32)INKS; ++c) {                      // only the rows that hold something
        for (int y = art.top[c]; y <= art.bottom[c]; ++y) {
            unsigned* w = (unsigned*)art.ink[c][y];
            for (tu32 i = 0; i < (tu32)ART_W / 4u; ++i) w[i] = 0;
        }
        art.top[c] = ART_H;
        art.bottom[c] = -1;
    }
}
static void dab(tu32 c, int x, int y, int cover) {              // the larger of two covers stands
    if (x < 0 || x >= ART_W || y < 0 || y >= ART_H || cover <= 0) return;
    if (cover > 255) cover = 255;
    unsigned char* p = &art.ink[c][y][x];
    if (*p < cover) *p = (unsigned char)cover;
    if (y < art.top[c]) art.top[c] = (short)y;
    if (y > art.bottom[c]) art.bottom[c] = (short)y;
}
// One column from y0 to y1, in 1/256 of a pixel
static void column(tu32 c, int x, int y0, int y1) {
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    if (y0 < 0) y0 = 0;
    if (y1 > ART_H * 256) y1 = ART_H * 256;
    for (int y = y0 >> 8; y << 8 < y1; ++y) {
        int a = y0 > y << 8 ? y0 : y << 8, b = y1 < (y + 1) << 8 ? y1 : (y + 1) << 8;
        dab(c, x, y, b - a);
    }
}
static void bar(tu32 c, int x, int y, int w, int h) {
    for (int i = 0; i < w; ++i) column(c, x + i, y << 8, (y + h) << 8);
}
static void dashes(tu32 c, int x0, int x1, int y, int on, int off) {
    for (int x = x0; x < x1; x += on + off) bar(c, x, y, x + on > x1 ? x1 - x : on, 1);
}
// A page's ground line: a dash every six pixels, and hatch stands its lines on the dashes' middles
static void ground_line(int y) { for (int x = 0; x < ART_W; x += 6) bar(INK_DARK, x, y, 3, 1); }
static int root(tu32 v) {                                       // the square root, whole
    tu32 r = 0;
    for (tu32 b = 1u << 15; b; b >>= 1) if ((r | b) * (r | b) <= v) r |= b;
    return (int)r;
}
// A disc of radius r (1/16 pixel) with a hole of radius `hole`, its middle at (x, y) in 1/16 pixel. `half`: 0 the whole,
// 1 left of the middle, 2 right of it
static void disc(tu32 c, int x, int y, int r, int hole, tu32 half) {
    int x0 = (x - r) >> 4, x1 = (x + r) >> 4, y0 = (y - r) >> 4, y1 = (y + r) >> 4;
    for (int j = y0 - 1; j <= y1 + 1; ++j)
        for (int i = x0 - 1; i <= x1 + 1; ++i) {
            int dx = i * 16 + 8 - x, dy = j * 16 + 8 - y;
            if ((half == 1u && dx > 0) || (half == 2u && dx < 0)) continue;
            int d = root((tu32)(dx * dx + dy * dy));
            int in = (r + 8 - d) * 16, out = hole ? (d - hole + 8) * 16 : 256;
            dab(c, i, j, in < out ? in : out);
        }
}
static void dot(tu32 c, int x, int y256) { disc(c, x * 16 + 8, y256 >> 4, 64, 0, 0); }

// A curve of x: its height at each column (1/256 pixel) is put by the page into `path`, then drawn 2 pixels thick
static int path[ART_W + 1];
// An upright line as thick, its middle at `at` (1/256 pixel)
static void upright(tu32 c, int at, int y0, int y1) {
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    y0 = y0 < 240 ? 0 : y0 - 240;
    y1 = y1 > ART_H * 256 - 240 ? ART_H * 256 : y1 + 240;
    for (int x = (at - 240) >> 8; x << 8 < at + 240; ++x) {
        int l = at - 240 > x << 8 ? at - 240 : x << 8, r = at + 240 < (x + 1) << 8 ? at + 240 : (x + 1) << 8;
        for (int y = y0 >> 8; y << 8 < y1; ++y) {
            int a = y0 > y << 8 ? y0 : y << 8, b = y1 < (y + 1) << 8 ? y1 : (y + 1) << 8;
            dab(c, x, y, (b - a) * (r - l) >> 8);
        }
    }
}
// `jump`: a step higher than it from one column to the next is a jump, and drawn as an upright: where, `jump_at` says
// (a saw's between the columns), or halfway. 0: the curve has none.
static unsigned char jump_at[ART_W + 1];                         // how long before the column, 1/256 of a column
static void trace(tu32 c, int x0, int x1, int jump = 0) {
    for (int x = x0; x <= x1; ++x) {
        int y = path[x], before = x > x0 ? path[x - 1] - y : 0, after = x < x1 ? path[x + 1] - y : 0;
        if (jump && (before > jump || before < -jump)) { upright(c, x * 256 + 128 - jump_at[x], y + before, y); before = 0; }
        if (jump && (after > jump || after < -jump)) after = 0;
        int a = y + (before >> 1), b = y + (after >> 1);
        int lo = a < b ? a : b, hi = a < b ? b : a;
        if (y < lo) lo = y;
        if (y > hi) hi = y;
        column(c, x, lo - 240, hi + 240);
    }
}
// Between the curve and `ground`: a line down from the curve onto the middle of each dash
static void hatch(tu32 c, int x0, int x1, int ground) {
    for (int x = 1; x < x1 - 1; x += 6) if (x > x0 + 1) column(c, x, path[x], path[x] > ground ? ground + 256 : ground);
}
// Noise is a smooth wobbling line, as on the play page's little screen: three sines whose turns never meet. Drawn with a
// round pen, everything in sixteenths of a pixel.
static unsigned char pen[128];                                  // how much of a pixel the pen covers, by the square of how far it is, in fours
static void make_pen() {
    if (pen[0]) return;
    for (int i = 0; i < 128; ++i) { int k = (13 + 8 - root((tu32)i * 4u)) * 16; pen[i] = (unsigned char)(k < 0 ? 0 : k > 255 ? 255 : k); }
}
static int wobble(int x) {                                      // at x, Q15
    tu32 u = (tu32)x;
    return ((sine_q15(u * 22760000u + 205000000u) * 15 + sine_q15(u * 34760000u + 1367000000u) * 12 + sine_q15(u * 14460000u + 2734000000u) * 8) >> 5) * 15 >> 4;
}
static int pen_x, pen_y, pen_down;
static void pen_to(tu32 c, int x, int y, int bright) {          // a line there from where the pen stood
    if (!pen_down) { pen_x = x; pen_y = y; pen_down = 1; }
    int dx = x - pen_x, dy = y - pen_y, far = dy < 0 ? -dy : dy, sh = 0;
    while (far >> sh > 8) ++sh;
    for (int k = 1; k <= 1 << sh; ++k) {
        int qx = pen_x + ((dx * k) >> sh), qy = pen_y + ((dy * k) >> sh);
        int i0 = (qx >> 4) - 1, j0 = (qy >> 4) - 1;
        if (i0 < 0 || i0 + 2 >= ART_W || j0 < 0 || j0 + 2 >= ART_H) continue;
        if (j0 < art.top[c]) art.top[c] = (short)j0;
        if (j0 + 2 > art.bottom[c]) art.bottom[c] = (short)(j0 + 2);
        unsigned char* row = &art.ink[c][j0][i0];
        int ex = i0 * 16 + 8 - qx, ey = j0 * 16 + 8 - qy;
        for (int j = 0; j < 3; ++j, row += ART_W, ey += 16)
            for (int i = 0; i < 3; ++i) {
                int e = ex + i * 16;
                tu32 d = (tu32)(e * e + ey * ey) >> 2;
                if (d >= 128u) continue;
                int cover = pen[d] * bright >> 8;
                if (row[i] < cover) row[i] = (unsigned char)cover;
            }
    }
    pen_x = x;
    pen_y = y;
}
// A curve with steep parts: `path` drawn with the pen
static void trace_pen(tu32 c, int x0, int x1) {
    make_pen();
    pen_down = 0;
    for (int x = x0; x <= x1; ++x) pen_to(c, x * 16 + 8, path[x] >> 4, 256);
}
// Under the curve, between it and `ground`: it swings as far as there is room. `gap`: a column it leaves free
static void noise_under(tu32 c, int x0, int x1, int ground, int gap) {
    make_pen();
    pen_down = 0;
    int was = 0;
    for (int x = x0; x < x1; ++x) {
        int before = path[x > x0 ? x - 1 : x], after = path[x + 1 < x1 ? x + 1 : x], steep = after - before;
        int tall = (ground - path[x] - 640 - (steep < 0 ? -steep : steep)) >> 4;       // the room at this column
        if (tall < 56 || (x >= gap - 2 && x <= gap + 2)) { pen_down = 0; was = tall; continue; }
        if (!pen_down) was = tall;
        for (int k = 0; k < 2; ++k) {
            int room = was + (((tall - was) * (k + 1)) >> 1) - 48;
            pen_to(c, x * 16 + k * 8 + 4, (ground >> 4) - 24 - ((room * ((wobble(x * 16 + k * 8) + 32768) >> 4)) >> 12), 205);
        }
        was = tall;
    }
}
static int part(tu32 v, int most) { return (int)((v * (tu32)most + 32767u) >> 16); }    // v of 65535 as 0 .. most (< 65536)

// ---- the pages

static void draw_tone(const u16* p, u16 pan) {
    enum { MID = 46 * 256, TALL = 26 * 256 };
    // more turns of the wave the higher the pitch: one and a half to twenty five
    tu32 turns = exp2_q((int)p[P_OSC_FREQ] * 4 + 38337, 16);     // Q16
    tu32 step = turns * 149u;                                    // a column's, of 2^32 (65536 / 440)
    tu32 at = 0u - step * (ART_W / 2);
    int kind = p[P_OSC_WAVE] < P_THIRD ? 0 : p[P_OSC_WAVE] < P_TWO_THIRDS ? 1 : 2;
    ground_line(MID >> 8);
    for (int x = 0; x <= ART_W; ++x, at += step) {
        int s;                                                   // Q15
        if (kind == 0) s = sine_q15(at);
        else if (kind == 1) { int t = (int)((at + 0x40000000u) >> 15) - 65536; s = 32767 - (t < 0 ? -t : t); }
        else { s = (int)(at >> 16) - 32768; jump_at[x] = (unsigned char)(at < step ? udiv(at, (step >> 8) + 1u) : 0u); }
        path[x] = MID - ((s * (TALL >> 5)) >> 10);
    }
    trace(INK_LIGHT, 0, ART_W - 1, kind == 2 ? 24 * 256 : 0);
    // the pan: a ruler under the wave with its middle marked, and a dot on it
    for (int i = 0; i <= 20; ++i) bar(INK_DARK, 60 + i * 16, i == 10 ? 84 : 88, 1, i == 10 ? 13 : 5);
    int px = 60 + part(pan, 320);
    bar(INK_ORANGE, px < 220 ? px : 220, 90, px < 220 ? 220 - px : px - 220, 1);
    disc(INK_ORANGE, px * 16 + 8, 90 * 16 + 8, 88, 0, 0);
}

// An attack and a decay. How the level moves: 0 the exponential of the tone and the noise, 1 straight lines, 2 claps
// No curve goes higher than row 20: the morph line stands over the drawing, and wants room under it
static void draw_env(u16 attack, u16 decay, int kind, tu32 noise, tu32 attack_ink, tu32 decay_ink) {
    enum { GROUND = 92 * 256, TOP = 20 * 256, TALL = GROUND - TOP };
    int a = 8 + part(attack, 150), b = a + 14 + part(decay, ART_W - 14 - 150 - 24);
    ground_line(GROUND >> 8);
    tu32 up = udiv(65536u, (tu32)(a - 8 > 0 ? a - 8 : 1)), down = udiv(65536u, (tu32)(b - a));
    for (int x = 8; x <= b; ++x) {
        int q;                                                   // the level, Q16
        if (x < a) {
            int t = (int)((tu32)(x - 8) * up);
            q = kind == 1 ? t : t + ((t >> 8) * ((65536 - t) >> 8) >> 1);      // bowed, as the unit draws one
        } else {
            int t = (int)((tu32)(x - a) * down);
            if (kind == 1) q = 65536 - t;
            else q = (int)(exp2_q30(-t * 5) >> 14) - (t >> 5);
            if (kind == 2 && t < 40000) {                        // four claps and a tail
                tu32 s = ((tu32)t * 4u * 26843u >> 14) & 65535u;
                int cut = 65536 - (int)s;
                q = (q >> 8) * ((cut >> 8) * (cut >> 8) >> 8);
            }
        }
        if (q < 0) q = 0;
        path[x] = GROUND - ((q >> 4) * (TALL >> 4) >> 8);
    }
    if (noise) noise_under(INK_LIGHT, 8, b, GROUND, -9);
    else hatch(INK_DARK, 8, b, GROUND);
    trace_pen(attack_ink, 8, a);
    trace_pen(decay_ink, a, b);
    dot(attack_ink, a, path[a]);
    dot(decay_ink, b, GROUND);
}

static void draw_pitch_mod(const u16* p) {
    enum { MID = 52 * 256, HALF = 32 };
    tu32 m = p[P_MOD_MODE], r = p[P_MOD_RATE];
    int amount = (int)p[P_MOD_AMT] - 32768, tall = amount * HALF >> 7;                      // Q8 pixels, up or down
    int kind = m < P_THIRD ? 0 : m < P_TWO_THIRDS ? 1 : 2;
    ground_line(MID >> 8);
    // faster: a shorter fall, more turns, or more steps
    int length = ART_W - 20 - part(r, ART_W - 60);
    tu32 fall = udiv(6u << 16, (tu32)length);
    tu32 step = exp2_q((int)r * 4 + 65536, 16) * 149u;                               // 2 to 32 turns
    tu32 at = 0x40000000u, seed = 0x9e3779b9u;
    int hold = 0, wide = 48 - 6 * (int)((r & 65535u) * 7u >> 16), next = 8;     // steps end on the hatch's lines
    for (int x = 0; x < 8; ++x) path[x] = MID;
    for (int x = 8; x <= ART_W; ++x) {
        int s;                                                   // Q15
        if (kind == 0) s = (int)(exp2_q30(-(int)((tu32)(x - 8) * fall)) >> 15);
        else if (kind == 1) { s = sine_q15(at); at += step; }
        else {
            if (x == next && x < ART_W - 1) { seed = seed * 1664525u + 1013904223u; hold = (int)(seed >> 16) - 32768; next = (x == 8 ? 7 : x) + wide; }
            s = hold;
        }
        path[x] = MID - ((tall >> 2) * (s >> 5) >> 8);
    }
    hatch(INK_DARK, 8, ART_W, MID);
    if (kind == 2) for (int x = 0; x <= ART_W; ++x) jump_at[x] = 0;
    trace(INK_GREY, 8, ART_W - 1, kind == 2 ? 1 : 0);
    // the amount: how far it starts from the note
    bar(INK_DARK, 8, 20, 1, 65);
    int y = MID - tall;
    disc(INK_ORANGE, 8 * 16 + 8, y >> 4, 88, 0, 0);
}

// How much of a tone gets through at each pitch, the pitches from left to right
static void draw_filter(const u16* p) {
    enum { GROUND = 94 * 256, FLAT = 46 * 256 };
    tu32 m = p[P_NFIL_MOD];
    int kind = m < P_THIRD ? 0 : m < P_TWO_THIRDS ? 1 : 2;
    int fx = 10 + part(p[P_NFIL_FRQ], ART_W - 20), peak = part(p[P_NFIL_Q], 26 * 256);
    int narrow = 2 + part(p[P_NFIL_Q], 10);                      // a sharper peak the higher q is
    ground_line(GROUND >> 8);
    for (int x = 0; x <= ART_W; ++x) {
        int d = x - fx, off = d < 0 ? -d : d, y = FLAT;
        int bump = (int)udiv((tu32)peak << 8, 256u + (tu32)(off * off * narrow >> 2));
        if (kind == 1) {                                         // band: down both sides
            y = FLAT + 3 * 256 - bump + off * (110 + narrow * 14);
        } else {
            int out = kind == 0 ? d : -d;                        // past the edge: a slope, eased in
            if (out > -24) { int e = out + 24; y += e < 48 ? e * e * 5 >> 1 : 5760 + (e - 48) * 240; }
            y -= bump;
        }
        path[x] = y > GROUND ? GROUND : y < 256 ? 256 : y;
    }
    noise_under(INK_LIGHT, 0, ART_W, GROUND, fx);
    int x0 = 0, x1 = ART_W - 1;                                  // the part above the ground
    while (x0 < fx && path[x0 + 1] >= GROUND) ++x0;
    while (x1 > fx && path[x1 - 1] >= GROUND) --x1;
    trace(INK_LIGHT, x0, x1);
    for (int y = (path[fx] >> 8) + 8; y < (GROUND >> 8) - 1; y += 5) bar(INK_GREY, fx, y, 1, 3);
    dot(INK_GREY, fx, GROUND);
    dot(INK_ORANGE, fx, path[fx]);
}

// Three small pictures, each over its knob: tone against noise, what the drive does to a wave, and the level
static void draw_mix(const u16* p) {
    enum { XA = 80, XB = 220, XC = 360, MID = 50 };
    int n = part(p[P_MIX], 256), rt = root((tu32)(256 - n) * 256u), rn = root((tu32)n * 256u);     // equal areas in all
    int r0 = 64 + (rt * 27 * 16 >> 8), r1 = 64 + (rn * 27 * 16 >> 8);
    int xt = XA - 30, xn = XA + 30;
    disc(INK_OCHRE, xt * 16, MID * 16, r0, r0 > 40 ? r0 - 30 : 0, 0);
    for (int x = -27; x <= 27; ++x) {                            // a sine in the tone's
        int lim = (r0 >> 4) - 5;
        if (x < -lim || x > lim || lim < 5) continue;
        int turn = (int)udiv(32768u, (tu32)lim);
        path[xt + x] = MID * 256 - ((sine_q15((tu32)(x * turn) << 16) * (lim / 2)) >> 7);
    }
    if ((r0 >> 4) - 5 >= 5) trace(INK_OCHRE, xt - (r0 >> 4) + 5, xt + (r0 >> 4) - 5);
    disc(INK_OCHRE, xn * 16, MID * 16, r1, r1 > 40 ? r1 - 30 : 0, 0);
    int lim = r1 - 80;                                           // the noise's line, a little inside its ring
    make_pen();
    pen_down = 0;
    for (int x = -lim; x <= lim && lim >= 80; x += 4) {
        int end = lim - (x < 0 ? -x : x), swing = lim >> 1;
        if (end < 80) swing = swing * end * 51 >> 12;          // from the middle line and back to it
        pen_to(INK_OCHRE, xn * 16 + 8 + x, MID * 16 + 8 - ((swing * (wobble(x + 512) >> 3)) >> 12), 255);
    }
    // the drive: a sine pressed against its ceiling
    int d = part(p[P_DIST], 256), drive = 256 + (d * d >> 6) + d;       // 1 to 6 times, Q8
    dashes(INK_DARK, XB - 50, XB + 50, MID, 6, 5);
    dashes(INK_DARK, XB - 50, XB + 50, MID - 32, 2, 5);
    dashes(INK_DARK, XB - 50, XB + 50, MID + 32, 2, 5);
    for (int x = XB - 50; x <= XB + 50; ++x) {
        int s = sine_q15((tu32)((x - XB) * 1311) << 16) >> 1;
        s = (s >> 3) * drive >> 5;
        s = s > 32000 ? 32000 : s < -32000 ? -32000 : s;
        path[x] = MID * 256 - (s >> 2);
    }
    trace(INK_GREY, XB - 50, XB + 50);
    // the level: a ladder of steps
    int lit = part(p[P_LEVEL], 16);
    for (int i = 0; i < 16; ++i) bar(i < lit ? INK_ORANGE : INK_DARK, XC - 26, 86 - i * 5, 52, i < lit ? 3 : 1);
}

static void draw_eq(const u16* p) {
    enum { MID = 54 * 256 };
    int fx = 10 + part(p[P_EQ_FREQ], ART_W - 20), gain = ((int)p[P_EQ_GAIN] - 32768) * 34 >> 7;    // Q8 pixels
    ground_line(MID >> 8);
    for (int x = 0; x <= ART_W; ++x) {
        int d = x - fx, a = gain < 0 ? -gain : gain;
        int g = (int)udiv((tu32)a << 10, 1024u + (tu32)(d * d));
        path[x] = MID - (gain < 0 ? -g : g);
    }
    // rulers, as on the unit's EQ: a step the curve covers or touches is left out, and the middle's are the ground's dashes
    for (int k = 0; k < 4; ++k)
        for (int i = 0; i <= 8; ++i) {
            int x0 = 50 + k * 110, at = (22 + i * 8) << 8, clear = i != 4;
            for (int x = x0 - 2; x < x0 + 11 && clear; ++x)
                clear = gain < 0 ? at + 256 <= MID || at >= path[x] + 4 * 256 : at >= MID || at + 256 <= path[x] - 3 * 256;
            if (clear) bar(INK_DARK, x0, at >> 8, 9, 1);
        }
    hatch(INK_DARK, 0, ART_W, MID);
    trace(INK_LIGHT, 0, ART_W - 1);
    int y = path[fx] >> 8, lo = y < (MID >> 8) ? y : MID >> 8, hi = y < (MID >> 8) ? MID >> 8 : y;
    for (int i = lo + 6; i < hi; i += 5) bar(INK_OCHRE, fx, i, 1, 3);
    dot(INK_OCHRE, fx, MID);
    disc(INK_GREY, fx * 16 + 8, path[fx] >> 4, 88, 0, 0);
}

// A soft hit to a hard one, left to right: flat where the velocity does nothing
static void draw_velocity(const u16* p) {
    static const unsigned char VALUE[3] = {P_OSC_VEL, P_N_VEL, P_MOD_VEL}, INK[3] = {INK_OCHRE, INK_GREY, INK_ORANGE};
    for (int k = 0; k < 3; ++k) {
        int x0 = 80 + k * 140 - 49, v = part(p[VALUE[k]], 256);
        for (int i = 0; i < 9; ++i) {
            int away = 8 - i, h = 80 - (away * v * 10 >> 7) ;    // 200 % at the top: the softest gone half way
            if (h < 2) h = 2;
            bar(INK[k], x0 + i * 12, 92 - h, 3, h);
        }
        dashes(INK_DARK, x0, x0 + 99, 94, 3, 3);                 // one under each line, as wide, and one between
    }
}

static void draw_page(tu32 page, const u16* p, u16 pan) {
    static tu32 made;
    if (!made) { made = 1; make_pen(); }
    art_clear();
    if (page == 0u) draw_tone(p, pan);
    else if (page == 1u) draw_env(p[P_OSC_ATK], p[P_OSC_DCY], 0, 0, INK_OCHRE, INK_GREY);
    else if (page == 2u) draw_pitch_mod(p);
    else if (page == 3u) draw_filter(p);
    else if (page == 4u) draw_env(p[P_NENV_ATK], p[P_NENV_DCY], p[P_NENV_MOD] > P_TWO_THIRDS ? 2 : p[P_NENV_MOD] > P_THIRD ? 1 : 0, 1, INK_GREY, INK_ORANGE);
    else if (page == 5u) draw_mix(p);
    else if (page == 6u) draw_eq(p);
    else if (page == 7u) draw_velocity(p);
}
