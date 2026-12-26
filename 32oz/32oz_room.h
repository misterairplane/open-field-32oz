// The main page's picture: a room where the gear plays itself, as a pocket game's LCD would have it. Every place a thing can
// be in is a segment; a hit makes its thing jump to another place, and back when the sound is gone.
#pragma once
#include "32oz_lcd.h"

enum { ROOM_W = 480, ROOM_H = 150, KNOB_X = 230, KNOB_Y = 70, KEYS_X = 170, KEYS_Y = 93, TUBE_X = 171, TUBE_Y = 69, TUBE_W = 52, TUBE_H = 19 };
static unsigned short room[ROOM_H][ROOM_W];
#define ROOM_RGB(r, g, b) (unsigned short)((((r) & 0xf8) << 8) | (((g) & 0xfc) << 3) | ((b) >> 3))
static const unsigned short ROOM_INK[7] = {ROOM_RGB(0xcd, 0xd0, 0xc2), ROOM_RGB(0x54, 0x5e, 0x69), ROOM_RGB(0x8a, 0x65, 0x3c), ROOM_RGB(0xcc, 0x1f, 0x00),
                                           ROOM_RGB(0x3c, 0x60, 0x87), 0, ROOM_RGB(0x0f, 0x49, 0x4c)};
// What a sound's hit puts up, and what it takes away meanwhile. R_PARTS: nothing (a low sound has the box's lines).
struct RoomHit { unsigned char up, up2, down; };
static const RoomHit ROOM_HIT[24] = {
    {R_PARTS, R_PARTS, R_PARTS}, {R_PARTS, R_PARTS, R_PARTS}, {R_LEFT_HIT, R_LEFT_HIT, R_PARTS}, {R_LEFT_HIT, R_LEFT_HIT, R_PARTS},
    {R_RIM, R_RIM, R_PARTS}, {R_CLAP, R_CLAP_LINES, R_PARTS}, {R_TAMB_HIT, R_TAMB_HIT, R_TAMB}, {R_CONGA_1_HIT, R_CONGA_1_HIT, R_PARTS},
    {R_HAT_HIT, R_HAT_HIT_LINES, R_HAT_SHUT}, {R_PARTS, R_PARTS, R_PARTS}, {R_HAT_OPEN, R_HAT_OPEN, R_HAT_SHUT}, {R_CONGA_2_HIT, R_CONGA_2_HIT, R_PARTS},
    {R_CONGA_1_HIT, R_CONGA_2_HIT, R_PARTS}, {R_HAT_RIDE, R_HAT_RIDE_LINES, R_HAT_SHUT}, {R_BELL_HIT, R_BELL_BUMP, R_BELL}, {R_HAT_CRASH, R_HAT_CRASH_LINES, R_HAT_SHUT},
    {R_CONGA_1_HIT, R_CONGA_1_HIT, R_PARTS}, {R_CONGA_2_HIT, R_CONGA_2_HIT, R_PARTS}, {R_CLAVE_HIT, R_CLAVE_HIT, R_CLAVE}, {R_TUBE_HIT, R_TUBE_HIT, R_PARTS},
    {R_PLUG_HIT, R_PLUG_HIT, R_PARTS}, {R_STAR_HIT, R_STAR_HIT, R_PARTS}, {R_SPRING_HIT, R_SPRING_HIT, R_SPRING}, {R_PARTS, R_PARTS, R_PARTS}};
static const unsigned char ROOM_REST[] = {R_ROOM, R_TABLE, R_BOX, R_DRINK, R_BELL, R_SNARE,
                                          R_HAT_STAND, R_HAT_SHUT, R_TAMB, R_CONGA_1, R_CONGA_2,
                                          R_CLAVE, R_PLUG, R_SPRING, R_STAR};
static const tu32 ROOM_LOW = 1u << 0 | 1u << 1 | 1u << 9 | 1u << 23;   // kick, kick 2, sub, bass: lines out of the box's sides
enum { WAVE_LONG = 14 };                                      // how many frames they stand, once a hit however long the sound rings
struct RoomBox { int x, y, w, h; };
// A segment laid on, only what of it is inside `c`
static void room_put(tu32 part, int colour, const RoomBox& c) {
    const LcdPart& q = LCD_PART[part];
    int top = (int)q.y;
    int x0 = (int)q.x > c.x ? (int)q.x : c.x, x1 = (int)q.x + (int)q.w < c.x + c.w ? (int)q.x + (int)q.w : c.x + c.w;
    int y0 = top > c.y ? top : c.y, y1 = top + (int)q.h < c.y + c.h ? top + (int)q.h : c.y + c.h;
    if (y1 > ROOM_H) y1 = ROOM_H;
    if (x0 >= x1) return;
    int r = colour >> 11, g = (colour >> 5) & 63, b = colour & 31;
    for (int y = y0; y < y1; ++y) {
        const unsigned char* m = LCD_MASK + q.at + (y - top) * (int)q.w + (x0 - (int)q.x);
        for (int x = x0; x < x1; ++x) {
            int k = *m++;
            if (!k) continue;
            if (k == 255) { room[y][x] = (unsigned short)colour; continue; }
            int p = room[y][x], pr = p >> 11, pg = (p >> 5) & 63, pb = p & 31;
            room[y][x] = (unsigned short)((pr + ((r - pr) * k >> 8)) << 11 | (pg + ((g - pg) * k >> 8)) << 5 | (pb + ((b - pb) * k >> 8)));
        }
    }
}
// The glass's next pose after `was`: one of the other two, by `chance`'s top bit
static tu32 next_pose(tu32 was, tu32 chance) {
    tu32 p = was + 1u + (chance >> 31);
    return p > 2u ? p - 3u : p;
}
// lit: a bit for each sound; wave: 1 with the box's lines; beat: the hits so far, the lamp goes by it; still: nothing
// has sounded for a while; pose: 0 to 2, how the glass hops
static void draw_room(tu32 lit, tu32 wave, tu32 beat, tu32 still, tu32 pose) {
    unsigned char on[R_PARTS + 1];
    for (tu32 i = 0; i <= (tu32)R_PARTS; ++i) on[i] = 0;
    for (tu32 i = 0; i < sizeof ROOM_REST; ++i) on[ROOM_REST[i]] = 1;
    static const unsigned char SWING[4] = {2, 1, 0, 1};
    on[still ? (tu32)R_LAMP_1 : (tu32)R_LAMP_0 + SWING[beat & 3u]] = 1;
    for (tu32 n = 0; n < 24u; ++n) if ((lit >> n) & 1u) on[ROOM_HIT[n].down] = 0;
    // the hats show one thing at a time, and so does the one stick, below: a rim's hit goes before a snare that still rings
    tu32 hat = (lit >> 15) & 1u ? (tu32)R_HAT_CRASH : (lit >> 13) & 1u ? (tu32)R_HAT_RIDE : (lit >> 10) & 1u ? (tu32)R_HAT_OPEN : (tu32)R_HAT_HIT;
    for (tu32 n = 0; n < 24u; ++n) if ((lit >> n) & 1u) on[ROOM_HIT[n].up] = on[ROOM_HIT[n].up2] = 1;
    for (tu32 i = R_HAT_HIT; i <= (tu32)R_HAT_CRASH; ++i) if (i != hat && i != (tu32)R_HAT_HIT_LINES && i != (tu32)R_HAT_RIDE_LINES) on[i] = 0;
    if (on[R_RIM]) on[R_LEFT_HIT] = 0;
    // its lines go with it, and are left out under the clap's hands
    if (hat != (tu32)R_HAT_HIT || on[R_CLAP]) on[R_HAT_HIT_LINES] = 0;
    if (hat != (tu32)R_HAT_RIDE || on[R_CLAP]) on[R_HAT_RIDE_LINES] = 0;
    if (hat != (tu32)R_HAT_CRASH || on[R_CLAP]) on[R_HAT_CRASH_LINES] = 0;
    on[R_WAVE] = on[R_WAVE_R] = (unsigned char)(wave & 1u);
    // the glass on the box: bumped by its stick, else it hops while those lines stand
    if (on[R_BELL_HIT]) { on[R_DRINK] = 0; on[R_BUMP_DRINK] = 1; }
    else if (wave & 1u) { on[R_DRINK] = on[R_BELL] = 0; on[(tu32)R_HOP_DRINK_0 + pose] = on[(tu32)R_HOP_0 + pose] = 1; }
    // only where a segment has changed is the picture put together again
    static unsigned char was[R_POINT_0];          // 0 never drawn, 1 off, 2 on
    const tu32 first = was[0] == 0;
    for (tu32 i = 0; i < (tu32)R_POINT_0; ++i) {
        unsigned char now = (unsigned char)(on[i] + 1u);
        if (was[i] == now) continue;
        was[i] = now;
        const LcdPart& q = LCD_PART[i];
        RoomBox c = {q.x, q.y, q.w, q.h};
        if (first) {                             // all of it at once
            c = {0, 0, ROOM_W, ROOM_H};
            for (tu32 k = 0; k < (tu32)R_POINT_0; ++k) was[k] = (unsigned char)(on[k] + 1u);
        }
        for (int y = c.y; y < c.y + c.h && y < ROOM_H; ++y)
            for (int x = c.x; x < c.x + c.w; ++x) room[y][x] = 0;
        for (tu32 k = 0; k < (tu32)R_POINT_0; ++k) if (on[k]) room_put(k, ROOM_INK[LCD_INK[k]], c);
    }
}
