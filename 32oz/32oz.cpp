// 32oz: a drum synthesizer for the OP-1 Field, an open-field pack of level 10: a synth engine of level 9 with a page
// of its own (level 10) and kits kept with each synth sound (level 7). It names no address of the unit's and changes
// no place of the firmware.
//
// The voice is the PO-32's, after Eric Lewis's libpo (MIT): an oscillator with a pitch modulation, a filtered noise,
// their two envelopes, a distortion, an EQ and a level, in fixed point (32oz_dsp.h, held to libpo's float voice on a
// computer by tests/check.sh).
//
// What the owner meets: `32oz` in the unit's engine list (shift and T1 on a synth sound) and a folder `32oz` of eight
// sounds, one a factory kit. A kit is 24 drum sounds, one a key: the keyboard's lowest F at the unit's own octave is
// the first, and the keys above and below wrap round every two octaves. Each sound has two sides of all 21 values, A
// and B, and a morph between them, its own. A hit plays the sound as it stands when it starts; a sound hit again cuts
// its last hit short (a choke), and when all six voices sound the unit takes the oldest.
//
// T1 shows the page. The play page: blue morphs the sound last played from A to B; ochre is the
// tone's pitch (shift: the pitch modulation's amount), grey the tone's decay (shift: the noise's decay), orange the
// balance of tone and noise (shift: the noise filter's frequency). They change the side being edited: a click of blue
// goes to the other one, the morph with it, and turning the morph to a third of its travel from an end picks that end's. T1 again opens the
// advanced pages, ten of them, T2 and T3 the one before and after: tone, tone envelope, pitch mod, noise filter,
// noise envelope, mix and level, eq, velocity, po-32. Ochre, grey and orange edit the values their colours label there;
// blue still morphs; T1 goes back to the play page. On po-32 (the ninth), sounds are laid on a PO-32's pads
// and sent to it. Dumps (the tenth) is the list of kept layouts and of a PO-32's dumps, read from WAV
// files or heard (32oz_list.h, 32oz_ear.h, README.md). With shift,
// blue on the play page is the sound's choke group (off, 1 to 4): a hit fades out (5.8 ms) the last hit of every
// other sound of its group. T4 names a dump as the unit names things: blue moves along the name, ochre changes the
// letter, T1 ok, T2 next, T3 cancel, T4 deletes a letter.
//
// A kit is kept with its synth sound under the keys 32oz_a, 32oz_b, 32oz_c (eight sounds each) and 32oz_x: saved
// with the sound when the unit saves it. A sound that keeps no kit plays the factory kit its one value
// `kit` names (the eight sounds of the folder set it).
#include "build_r6e_card.h"
#include "32oz_dsp.h"
#include "32oz_ratio.h"
#include "32oz_kits.h"
#include "32oz_face.h"
#include "32oz_po32.h"

typedef unsigned int u32;
typedef unsigned short u16;

extern "C" const Op1fCard op1f_card_32oz OP1F_NAMED("op1f_card_32oz");

enum { ASK_ENGINE = 0, FRAME_LEVEL_4 = 40, BLOCK_LEVEL_9 = 52, FRAMES = 128, SLOTS = 8, SOUNDS = 24, VOICES = 6,
       NAME_MOST = 15, VOICE_BYTES = 512, FIRST_NOTE = 53 };     // 53: the lowest F, at octave 0
enum { KEY_T1 = 6, KEY_LIFT = 10, KEY_DROP = 11, KEY_SHIFT = 38, KEY_CLICK0 = 54, KEY_PRESS0 = 61, KNOBS = 4 };
// The keyboard's keys by the firmware's numbers, from the lowest F to the highest E: the sound each one plays.
static const unsigned char PIANO[24] = {39, 13, 40, 14, 41, 15, 42, 28, 32, 29, 22, 30, 31, 23, 48, 24, 49, 25, 50, 51, 26, 52, 27, 53};
static const u32 PIANO_LO = 0xffc0e000u, PIANO_HI = 0x003f0781u;   // the keyboard's 24 keys, by the firmware's numbers
enum { MODE_PLAY = 0, MODE_ADVANCED = 1, MODE_NAME = 2, MODE_LIST = 3 };
enum { PAGES = 10, PAGE_PO32 = 8, PAGE_DUMPS = 9 };        // the last is the list's, MODE_LIST

// ---------------------------------------------------------------- the kits

enum { CHOKES = 4 };                             // choke groups 1 to 4; 0 is off
enum { PAN_MIDDLE = 32768 };                     // a pan: 0 left, 32768 the middle, 65535 right
struct Sound { u16 a[P_COUNT], b[P_COUNT]; u16 pan[2]; u16 morph, choke; };   // pan: A's and B's
static Sound kit[SLOTS][SOUNDS];                  // written by the frame function, read by `render` at a hit

// a / b for a divisor that is not 0, by shifts (the pack links no division)
static u32 udiv(u32 a, u32 b) {
    u32 q = 0, r = 0;
    for (int i = 31; i >= 0; --i) {
        r = (r << 1) | ((a >> i) & 1u);
        if (r >= b) { r -= b; q |= 1u << i; }
    }
    return q;
}

#include "32oz_ear.h"

// A value as the page counts it, and back: `range` counts over its travel (10000: 0.00 to 100.00 in hundredths; 20000:
// -100.00 to 100.00). A value is 0 .. 65535, libpo's 0.0 to 1.0, just as a PO-32's transfer holds it: three or six of
// its steps a hundredth, so every hundredth has a value of its own and comes back as itself.
static u32 count_of(u32 v, u32 range) {           // v * range / 65535, to the nearest
    u32 x = v * range + 32767u;
    return (x + (x >> 16) + 1u) >> 16;
}
static u16 value_at(u32 count, u32 range) { return (u16)udiv(count * 65535u + (range >> 1), range); }

// A kept kit's first form has 12 bits a value (0 .. 4095), enough for tenths. From it, and to it: a tenth is that same
// tenth in both.
static u16 from12(u32 x, u32 range) {
    u32 tenths = udiv(range, 10u), n = x * tenths + 2047u, c = (n + (n >> 12) + 1u) >> 12;
    if (udiv(c * 4095u + (tenths >> 1), tenths) == x) return value_at(c * 10u, range);
    return (u16)((x << 4) | (x >> 8));
}
static u32 to12(u32 v, u32 range) {
    u32 c = count_of(v, range), t = udiv(c, 10u), tenths = udiv(range, 10u);
    if (t * 10u == c && value_at(c, range) == v) return udiv(t * 4095u + (tenths >> 1), tenths);
    u32 n = v * 4095u + 32767u;
    return (n + (n >> 16) + 1u) >> 16;
}

static void factory(u32 slot, u32 which) {
    if (which >= (u32)OZ32_KITS) which = 0;
    for (u32 s = 0; s < (u32)SOUNDS; ++s) {
        Sound& d = kit[slot][s];
        for (u32 i = 0; i < (u32)P_COUNT; ++i) {
            u32 a = OZ32_KIT[which][s][0][i], b = OZ32_KIT[which][s][1][i];
            d.a[i] = value_at(a * 100u, 10000u);     // 0 .. 100, whole
            d.b[i] = value_at(b * 100u, 10000u);
        }
        d.pan[0] = d.pan[1] = PAN_MIDDLE;
        d.morph = 0;
        d.choke = OZ32_CHOKE[s];
    }
}

// The engine's eight values are what the unit's LFOs (and MIDI) move, in the places and colours of the play page's knobs:
// each -1000 to 1000, the whole way down or up from the sound's own. No knob of 32oz's sets them: they rest at 0, where
// the frame function puts them back. Until all of a slot's rest, nothing moves its sounds. The first of a factory sound
// not kept yet holds the kit instead (kit_of).
enum { VALUE_MORPH, VALUES = 8 };
static const unsigned char MOVES[VALUES] = {255, P_OSC_FREQ, P_OSC_DCY, P_MIX, P_DIST, P_MOD_AMT, P_NENV_DCY, P_NFIL_FRQ};
static volatile u32 rests[SLOTS];                 // frames they have rested, up to 3: from 3 on they count
static u16 moved_by(u32 value, int moved) {       // a value moved so far of its whole way
    int m = (int)value + moved * 66;
    return (u16)(m < 0 ? 0 : m > 65535 ? 65535 : m);
}
// The factory kit a sound's first value stands for: the kits' files hold 0 to 7 sevenths of the knob's way there. At
// rest, in the middle, or anywhere else, it is none of them: the first.
static u32 kit_of(int value) {
    for (u32 k = 0; k < 8u; ++k) {
        static const short AT[8] = {-1000, -714, -429, -143, 143, 429, 714, 1000};
        int off = value - AT[k];
        if (off >= -3 && off <= 3) return k;
    }
    return 0;
}
static volatile u32 morph_heard[SLOTS];           // the last hit's: moved by << 16 (signed), 1 << 8, sound

// A sound's values at a morph: A to B by a straight line. 65535 is B itself.
static void patch_of(const Sound* s, u32 morph, Oz32Patch* p) {
    int m = (int)((morph + (morph >> 15)) >> 1);  // 0 .. 32768
    for (u32 i = 0; i < (u32)P_COUNT; ++i) {
        int a = s->a[i], b = s->b[i];
        p->p[i] = (u16)(a + (((b - a) * m) >> 15));
    }
}

// A sound's pan at a morph, as the gains of left and right (Q31). In the middle both are full, so a sound there is as
// loud as with no pan; to a side, only the other side falls, in a straight line to silence.
static void pan_of(const Sound* s, u32 morph, int* left, int* right) {
    int m = (int)((morph + (morph >> 15)) >> 1);
    int a = s->pan[0], b = s->pan[1];
    int d = a + (((b - a) * m) >> 15) - PAN_MIDDLE;
    int off = d < 0 ? -d : d;
    int g = off == 0 ? 0x7fffffff : off >= 32767 ? 0 : (32768 - off) << 16;
    *left = d > 0 ? g : 0x7fffffff;
    *right = d < 0 ? g : 0x7fffffff;
}

#include "32oz_draw.h"
#include "32oz_room.h"

// ---------------------------------------------------------------- the engine: on the audio thread

#define OZ32_HITLOG 0                            // 1: every hit's pitch and sound on the log (for finding faults)

struct Voice {
    Oz32Voice t;
    u32 serial;                                   // this hit's number, to know a newer hit of the same sound
    u32 slot, sound;
    // The unit eases every note into its pitch, even with no portamento: a note's first block can be many semitones
    // short. A hit waits two blocks, and its sound is picked from where the three are going (note_ahead).
    u32 waiting;                                  // the blocks a begun note still waits for: 2, 1, then 0
    u32 first, second, wait_slot;                 // a waiting hit's: its first two blocks' steps
    int wait_velocity;
    u32 choke;                                    // the hit's choke group, 0 for none
    int left, right;                              // the hit's pan: the gains of the two sides, Q31
    int fade, fade_step;                          // fading out: the gain now (Q15) and its fall a frame; 0: not
#if OZ32_HITLOG
    u32 dbg_blocks;
#endif
};
static_assert(sizeof(Voice) <= VOICE_BYTES, "a voice's memory holds it");

static u32 serial_now;                            // the audio thread's alone
static u32 newest[SLOTS][SOUNDS];                 // the newest hit of each sound
static u32 newest_choke[SLOTS][CHOKES + 1];       // the newest hit of each choke group
// A choked hit fades out over FADE_FRAMES (5.8 ms): no step where the cut falls between zero crossings. A hit put
// aside for a fifth shaped one fades over a block, so as not to cost much longer.
enum { FADE_FRAMES = 512, FADE_STEP = 32767 / FADE_FRAMES + 1, FADE_STEP_FAST = 32767 / FRAMES + 1 };

// Fades a block out from the voice's fade gain; 1 when it reached silence.
static u32 fade_block(Voice* v, int* out) {
    int g = v->fade, d = v->fade_step;
    for (u32 k = 0; k < (u32)FRAMES; ++k) {
        g -= d;
        if (g < 0) g = 0;
        out[k] = (out[k] >> 15) * g;
    }
    v->fade = g;
    return g == 0;
}
// Lays a block of one channel out as left and right in turn, by the voice's pan, in place: from the last frame back,
// so that nothing is written over before it is read.
static void pan_block(const Voice* v, int* out) {
    const int l = v->left, r = v->right;
    if (l == r) {                                 // the middle
        for (int k = FRAMES - 1; k >= 0; --k) { int x = out[k]; out[2 * k] = x; out[2 * k + 1] = x; }
    } else if (r == 0x7fffffff) {
        for (int k = FRAMES - 1; k >= 0; --k) { int x = out[k]; out[2 * k] = mulhi(x, l) << 1; out[2 * k + 1] = x; }
    } else {
        for (int k = FRAMES - 1; k >= 0; --k) { int x = out[k]; out[2 * k] = x; out[2 * k + 1] = mulhi(x, r) << 1; }
    }
}
static void silence(int* out) { for (u32 k = 0; k < 2u * FRAMES; ++k) out[k] = 0; }
enum { PENDING = 8 };
static volatile u32 pending[PENDING];             // keys of the keyboard gone down, not played yet: 0x100 | the sound,
                                                  // and 0x200 once its octave's twin, down with it, has played
static volatile u32 pending_head;                 // the input function's
static u32 pending_seen[PENDING], pending_ms[PENDING];   // the frame's, to drop a press no note followed
static volatile u32 hit_word;                     // the last hit: count << 16, 0x8000 if a key was pressed, slot << 8, sound
static volatile int voice_level[VOICES];          // each voice's loudest at its last block, 0 .. 32767
static volatile u32 voice_key[VOICES];            // its slot << 8 | sound, 0x10000 while it sounds
static volatile int last_note;                    // for the log: the note of the last hit
static volatile u32 last_step;
#if OZ32_HITLOG
static volatile u32 hl_step[64], hl_what[64], hl_head;
static u32 hl_said;
#endif

#include "32oz_note.h"

static signed char key_octaves[SLOTS];            // what the arrows moved the last key's sound by. The audio thread's

// The key pressed just before whose note is nearest, no further off than `near`: its place in `pending`, or -1. Two
// keys an octave apart go down together: either could give the note, with the arrows an octave apart, and it is the
// one the arrows as last known (`arrows`) give.
static int pending_near(int note, int near, int arrows, int* octaves) {
    int best = -1, best_d = 0;
    for (u32 i = 0; i < (u32)PENDING; ++i) {
        u32 p = pending[i];
        if (!(p & 0x100u)) continue;
        int d = note - ((FIRST_NOTE + (int)(p & 31u)) << 16), oct = 0;
        while (d > (6 << 16)) { d -= 12 << 16; ++oct; }
        while (d < -(6 << 16)) { d += 12 << 16; --oct; }
        int a = d < 0 ? -d : d;
        if (a > near) continue;                                         // another note than the key's
        int from = oct - arrows, best_from = *octaves - arrows;
        if (best < 0 || a < best_d || (a == best_d && (from < 0 ? -from : from) < (best_from < 0 ? -best_from : best_from))) { best = (int)i; best_d = a; *octaves = oct; }
    }
    return best;
}
// The sound a hit plays and the octaves it is moved by, from the note its pitch goes to. A key of the keyboard pressed
// just before plays its own sound when the note is that key's, give or take octaves (the arrows, which move the sound by
// octaves), or, while the pitch is on its way or says no note clearly, the nearest key's; any other note (a sequence, MIDI, a finger
// pattern) plays the sound of its pitch, the lowest F at the unit's octave 0 the first, two octaves round.
static u32 sound_of(const Ahead& to, u32 slot, int* octaves, u32* pressed) {
    const int NEAR = 22938;                                             // 0.35 of a semitone
    const int arrows = key_octaves[slot];
    int oct = 0, best = pending_near(to.note, NEAR, arrows, &oct);
    if (best < 0 && to.still) best = pending_near(to.now, NEAR, arrows, &oct);
    if (best < 0 && (to.far || to.how != AHEAD_SURE)) {
        best = pending_near(to.note, to.far || to.how == AHEAD_LOST ? 6 << 16 : 3 << 15, arrows, &oct);
        if (to.far || to.how == AHEAD_LOST) oct = key_octaves[slot];              // still far off: the octave is the last key's
    }
    if (best >= 0) {
        u32 p = pending[best];
        pending[best] = 0;
        // the arrows are learned from a key without a twin an octave off beside it: of two, the note does not tell which
        u32 twin = p & 0x200u;
        for (u32 i = 0; i < (u32)PENDING; ++i) {
            u32 q = pending[i];
            int off = (int)(q & 31u) - (int)(p & 31u);
            if ((q & 0x100u) && (off == 12 || off == -12)) { pending[i] = q | 0x200u; twin = 1; }
        }
        if (!twin) key_octaves[slot] = (signed char)oct;
        *octaves = oct;
        *pressed = 1;
        return p & 31u;
    }
    int n = ((to.note + 32768) >> 16) - FIRST_NOTE;
    while (n < 0) n += SOUNDS;
    while (n >= SOUNDS) n -= SOUNDS;
    *octaves = 0;
    *pressed = 0;
    return (u32)n;
}

extern "C" void oz32_voice_render(const Op1fVoiceBlock* now) OP1F_NAMED("oz32_voice_render");
extern "C" void oz32_voice_render(const Op1fVoiceBlock* now) {
    int* out = now->out;
    Voice* v = (Voice*)now->state;
    if (now->bytes < (u32)BLOCK_LEVEL_9 || v == 0 || now->frames != (u32)FRAMES) {
        for (u32 k = 0; k < 2u * now->frames && k < 2u * FRAMES; ++k) out[k] = 0;
        return;
    }
    u32 voice = now->voice < (u32)VOICES ? now->voice : 0u;
    if (now->events & (u32)OP1F_VOICE_FRESH) { v->t.on = 0; v->waiting = 0; v->fade = 0; }
    if (now->events & (u32)OP1F_VOICE_BEGINS) {                 // a note: its sound picked two blocks on
        // the last hit, if it still sounds, fades out over this block rather than stopping at once
        u32 tail = v->t.on;
        if (tail) {
            oz32_render(&v->t, out, FRAMES);
            if (!v->fade) v->fade = 32767;
            if (v->fade_step < FADE_STEP_FAST) v->fade_step = FADE_STEP_FAST;
            fade_block(v, out);
            pan_block(v, out);
        }
        v->t.on = 0;
        v->fade = 0;
        v->waiting = 2;
        v->first = now->step;
        v->wait_slot = now->slot & 7u;
        v->wait_velocity = (int)(now->velocity >> 24);
#if OZ32_HITLOG
        { u32 h = hl_head; hl_step[h & 63u] = now->step; hl_what[h & 63u] = 0x400000u | (voice << 24); hl_head = h + 1u; }
#endif
        if (!tail) silence(out);
        voice_level[voice] = 0;
        return;
    }
    if (v->waiting == 2u) {
        v->waiting = 1;
        v->second = now->step;
        silence(out);
        voice_level[voice] = 0;
        return;
    }
    if (v->waiting) {
        v->waiting = 0;
        u32 slot = v->wait_slot;
        int octaves = 0;
        const Ahead to = note_ahead(v->first, v->second, now->step);
        const int note = to.note;
        u32 pressed = 0, n = sound_of(to, slot, &octaves, &pressed);
        Oz32Patch p;
        // the values where the LFOs have them as the hit starts: the hit keeps them
        const u32 move = rests[slot] >= 3u;
        const u32 morph = moved_by(kit[slot][n].morph, move ? now->values[VALUE_MORPH] : 0);
        morph_heard[slot] = (u32)(move ? now->values[VALUE_MORPH] : 0) << 16 | 0x100u | n;
        patch_of(&kit[slot][n], morph, &p);
        for (u32 i = 1; i < (u32)VALUES && move; ++i)
            if (now->values[i]) p.p[MOVES[i]] = moved_by(p.p[MOVES[i]], now->values[i]);
        pan_of(&kit[slot][n], morph, &v->left, &v->right);
        // each hit its own noise: a seed from the hit's number, spread over the word (a hat and a snare together
        // would otherwise sum one noise twice, and phase)
        oz32_start_seeded(&v->t, &p, v->wait_velocity, (serial_now + 1u) * 2654435761u + (u32)OZ32_LIBPO_SEED);
        if (octaves) {                            // the arrows: the whole sound an octave up or down a step
            v->t.lbase += octaves << 16;
            if (v->t.lbase > 31 * 65536 - 1) v->t.lbase = 31 * 65536 - 1;
            if (v->t.lbase < 0) v->t.lbase = 0;
        }
        block_start(&v->t);
        v->serial = ++serial_now;
        v->slot = slot;
        v->sound = n;
        newest[slot][n] = v->serial;
        v->choke = kit[slot][n].choke <= (u32)CHOKES ? kit[slot][n].choke : 0u;
        if (v->choke) newest_choke[slot][v->choke] = v->serial;
        v->fade = 0;
        hit_word = ((((hit_word >> 16) + 1u) & 0xffffu) << 16) | (pressed ? 0x8000u : 0u) | (slot << 8) | n;
        last_note = (note + 32768) >> 16;
        last_step = now->step;
#if OZ32_HITLOG
        { u32 h = hl_head; hl_step[h & 63u] = (u32)note; hl_what[h & 63u] = (pressed << 16) | ((u32)(octaves & 0xff) << 8) | n | (voice << 24); hl_head = h + 1u; v->dbg_blocks = 1; }
#endif
        // the hit sounds from the next block (4.4 ms after the note): its setting up and a whole block together would pass
        // the cost declared
        silence(out);
        voice_level[voice] = 0;
        voice_key[voice] = 0x10000u | (slot << 8) | n;
        return;
    }
    if (!v->t.on) {
        silence(out);
        voice_level[voice] = 0;
        voice_key[voice] = 0;
        return;
    }
#if OZ32_HITLOG
    if (v->dbg_blocks && v->dbg_blocks < 8u) { u32 h = hl_head; hl_step[h & 63u] = now->step; hl_what[h & 63u] = 0x800000u | (v->dbg_blocks << 8) | (voice << 24); hl_head = h + 1u; ++v->dbg_blocks; }
#endif
    oz32_render(&v->t, out, FRAMES);
    {
        u32 sl = v->slot & 7u;
        u32 choked = newest[sl][v->sound < (u32)SOUNDS ? v->sound : 0u] != v->serial ||
                     (v->choke && newest_choke[sl][v->choke] != v->serial);
        if (choked && !v->fade) { v->fade = 32767; v->fade_step = FADE_STEP; }
        if (v->fade && fade_block(v, out)) {
            v->t.on = 0;
            v->fade = 0;
        }
    }
    int peak = 0;
    for (u32 k = 0; k < (u32)FRAMES; k += 4u) {
        int x = out[k] >> 16;
        if (x < 0) x = -x;
        if (x > peak) peak = x;
    }
    pan_block(v, out);
    voice_level[voice] = peak;
    voice_key[voice] = 0x10000u | (v->slot << 8) | v->sound;
}

// On the display thread when a voice is handed to the engine anew: nothing of the last hit's.
extern "C" void oz32_reset(unsigned slot, unsigned voice, void* state) OP1F_NAMED("oz32_reset");
extern "C" void oz32_reset(unsigned slot, unsigned voice, void* state) {
    (void)slot;
    (void)voice;
    if (state == 0) return;
    u32* w = (u32*)state;
    for (u32 i = 0; i < (u32)VOICE_BYTES / 4u; ++i) w[i] = 0;
}

// ---------------------------------------------------------------- keys and knobs: on the key thread (or the audio's)

// Only single words are shared: the input function counts, the frame function takes what it has not taken yet.
static volatile u32 shown_where, shown_how;
static volatile u32 mode_now;                     // the frame's, for the input function to know what T2 to T4 are
static volatile int turned[2][KNOBS];             // [shift][knob], 1024 a step
static volatile u32 clicked[KNOBS], shift_clicked[KNOBS], tkey[4];      // counts
static volatile u32 held_keys, held_last;         // the keyboard's keys held down, a bit a sound, and the last one struck
static volatile u32 lifts, drops;                 // lift and drop with a key held: count << 8 | 0x80 with shift | the sound
// Lift held down with no key under it: the first key struck then is one of two to swap, the second the other, and the
// next one begins another two.
static volatile u32 lift_held, swap_first;        // swap_first: its sound + 1, 0 for none
enum { SWAPS = 4 };
static volatile u32 swaps[SWAPS], swaps_head;     // two sounds that change places: the one << 8 | the other
static volatile u32 stores, clears;               // T4: on the PO-32 page with a key held, count << 8 | its sound; on the list with shift
static volatile u32 wipes;                        // the PO-32 page's shift and T4 pressed down and let go: odd while it is down
static volatile u32 pads_up;                      // the frame's: the PO-32 page is up
static volatile u32 presses[KNOBS];               // on it, each knob pressed down and let go: odd while it is down

// The sound whose key is held: the last one struck, else the lowest still down. SOUNDS for none.
static u32 held_sound() {
    u32 h = held_keys, i = held_last;
    if (i < (u32)SOUNDS && ((h >> i) & 1u)) return i;
    for (i = 0; i < (u32)SOUNDS; ++i) if ((h >> i) & 1u) return i;
    return SOUNDS;
}

extern "C" int oz32_input(const Op1fInput* e) OP1F_NAMED("oz32_input");
extern "C" int oz32_input(const Op1fInput* e) {
    if (e->bytes < 36u) return 0;
    u32 key = e->key, what = e->what;
    if (what != (u32)OP1F_TURN && key < 64u && (((key < 32u ? PIANO_LO : PIANO_HI) >> (key & 31u)) & 1u)) {
        u32 i = 0;
        while (i < 23u && PIANO[i] != key) ++i;
        if (what == (u32)OP1F_UP) { held_keys = held_keys & ~(1u << i); return 1; }
        if (what == (u32)OP1F_DOWN || what == (u32)OP1F_DOWN_SHIFT) {   // the next hit of this pitch is this key's
            held_keys = held_keys | (1u << i);
            held_last = i;
            u32 h = pending_head;
            pending[h & (PENDING - 1u)] = 0x100u | i;
            pending_head = h + 1u;
            if (lift_held) {
                u32 f = swap_first;
                if (!f) swap_first = i + 1u;
                else if (f != i + 1u) {
                    u32 w = swaps_head;
                    swaps[w & (SWAPS - 1u)] = (f - 1u) << 8 | i;
                    swaps_head = w + 1u;
                    swap_first = 0;
                }
            }
        }
        return OP1F_SEEN;                                                  // the note plays; the key's up comes here too
    }
    if (key >= (u32)KEY_PRESS0 && key < (u32)(KEY_PRESS0 + KNOBS) && what != (u32)OP1F_TURN) {
        u32 k = key - KEY_PRESS0, down = what != (u32)OP1F_UP;
        if (down && !(e->mine && pads_up)) return 0;
        if ((presses[k] & 1u) != down) presses[k] = presses[k] + 1u;
        return OP1F_SEEN;                                                  // the firmware still makes the click of it
    }
    if (what == (u32)OP1F_UP) {                                           // the up of a key whose down was taken
        if (key == (u32)KEY_T1 + 3u && (wipes & 1u)) wipes = wipes + 1u;
        if (key == (u32)KEY_LIFT) { lift_held = 0; swap_first = 0; }
        return 1;
    }
    if (!e->mine || !(shown_how & (u32)OP1F_SHOWN_UP)) return 0;
    if (what == (u32)OP1F_TURN) {
        if (key >= (u32)KNOBS) return 0;
        u32 s = e->shift ? 1u : 0u;
        turned[s][key] = turned[s][key] + e->turn;
        return 1;
    }
    if (what == (u32)OP1F_DOWN_SHIFT && key >= (u32)KEY_CLICK0 && key < (u32)(KEY_CLICK0 + KNOBS)) {
        shift_clicked[key - KEY_CLICK0] = shift_clicked[key - KEY_CLICK0] + 1u;
        return 1;
    }
    u32 with = what == (u32)OP1F_DOWN_SHIFT ? 0x80u : 0u;
    if (with && key == (u32)KEY_T1 + 3u && pads_up) { if (!(wipes & 1u)) wipes = wipes + 1u; return 1; }
    if (with && key == (u32)KEY_T1 + 3u && mode_now == (u32)MODE_LIST) { clears = clears + 1u; return 1; }
    if (with && key != (u32)KEY_LIFT && key != (u32)KEY_DROP) return 0;    // shift and T1 is the engine list's
    if (key >= (u32)KEY_CLICK0 && key < (u32)(KEY_CLICK0 + KNOBS)) { clicked[key - KEY_CLICK0] = clicked[key - KEY_CLICK0] + 1u; return 1; }
    if ((key == (u32)KEY_LIFT || key == (u32)KEY_DROP) && mode_now != (u32)MODE_NAME) {
        u32 n = held_sound();
        if (n >= (u32)SOUNDS) {                                            // no key held: the unit's own lift and drop
            if (key != (u32)KEY_LIFT) return 0;
            swap_first = 0;
            lift_held = 1;                                                 // two keys while it is down change places
            return OP1F_SEEN;
        }
        if (key == (u32)KEY_LIFT) lifts = (((lifts >> 8) + 1u) << 8) | with | n;
        else drops = (((drops >> 8) + 1u) << 8) | with | n;
        return 1;
    }
    if (key == (u32)KEY_T1 + 3u && pads_up) {                              // a key held: its sound onto the pad
        u32 n = held_sound();
        stores = (((stores >> 8) + 1u) << 8) | n;                          // SOUNDS for none
        return 1;
    }
    if (key == (u32)KEY_T1 || (key > (u32)KEY_T1 && key <= (u32)KEY_T1 + 3u && mode_now != (u32)MODE_PLAY)) {
        tkey[key - KEY_T1] = tkey[key - KEY_T1] + 1u;
        return 1;
    }
    return 0;
}

extern "C" void oz32_shown(unsigned where, unsigned how) OP1F_NAMED("oz32_shown");
extern "C" void oz32_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
    if (!(how & (u32)OP1F_SHOWN_UP)) { lift_held = 0; swap_first = 0; }
}

// ---------------------------------------------------------------- keeping the kits with the sounds (level 7)

// 32oz_a to 32oz_c: libpo's 21 values of A and B and the morph, eight sounds each; 32oz_n the names, up to
// the version that dropped them (it is taken away when a kit is kept); 32oz_x the
// choke groups of all 24 sounds, then their pans, A and B in turn ("v":3; a "v":2 held no pans; a "v":1 held three
// values a sound, the choke the third). What a kept kit does not hold reads as no choke and the pan in the middle. A
// 32oz from before the pans reads a "v":3 too, and leaves the pans.
// All of these hold 12 bits a value, which keeps tenths. A kit with a finer value anywhere has a "v":2 in 32oz_a to
// 32oz_c and "v":4 in 32oz_x: the values there are the top 12 bits of 16, and 32oz_f holds the low 4 of every one, in
// the order of 32oz_a to 32oz_c and then the pans, three values to two characters. It is kept only for such a kit, since
// the unit has 4 KB a sound for all packs together; with no room for it, the kit is kept to the 12 bits.
enum { KEY_NAMED = 3, KEY_EXTRA = 4, KEY_FINE = 5 };
static const char* const KEY_NAMES[6] = {"32oz_a", "32oz_b", "32oz_c", "32oz_n", "32oz_x", "32oz_f"};
static const char CODE[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
enum { PER_KEY = 8, VALUES_A_SOUND = 2 * P_COUNT + 1, CHARS = PER_KEY * VALUES_A_SOUND * 2,
       ALL_VALUES = SOUNDS * VALUES_A_SOUND + 2 * SOUNDS };
static volatile u32 load_mask;                    // slots to read (`changed` and the start set them)
static u32 save_mask, save_ms[SLOTS], said;
static char text[2100];

extern "C" void oz32_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("oz32_changed");
extern "C" void oz32_changed(unsigned where, unsigned which, unsigned how) {
    if (where != (unsigned)OP1F_KEEP_SYNTH || which >= (unsigned)SLOTS || how == (unsigned)OP1F_KEPT_SAVED) return;
    load_mask = load_mask | (1u << which);
}

static int decode(char c) {
    for (int i = 0; i < 64; ++i) if (CODE[i] == c) return i;
    return -1;
}
static u32 range_of(u32 p) { return p == P_MOD_AMT || p == P_EQ_GAIN ? 20000u : 10000u; }
static u16* value_at(Sound& s, u32 i) { return i < (u32)P_COUNT ? &s.a[i] : i < 2u * P_COUNT ? &s.b[i - P_COUNT] : &s.morph; }
static u32 range_at(u32 i) { return range_of(i < (u32)P_COUNT ? i : i - P_COUNT); }      // the morph's falls to 10000
// The values of a kit in the order 32oz_f holds them
static u16* kept_value(Sound* k, u32 n, u32* range) {
    if (n >= (u32)(SOUNDS * VALUES_A_SOUND)) {
        n -= SOUNDS * VALUES_A_SOUND;
        *range = 10000u;
        return &k[n >> 1].pan[n & 1u];
    }
    u32 s = udiv(n, VALUES_A_SOUND), i = n - s * VALUES_A_SOUND;
    *range = range_at(i);
    return value_at(k[s], i);
}

static void copy_sound(Sound& d, const Sound& s) {
    for (u32 i = 0; i < (u32)P_COUNT; ++i) { d.a[i] = s.a[i]; d.b[i] = s.b[i]; }
    d.pan[0] = s.pan[0];
    d.pan[1] = s.pan[1];
    d.morph = s.morph;
    d.choke = s.choke;
}

static const char* find(const char* t, const char* what) {
    for (; *t; ++t) {
        const char* a = t;
        const char* b = what;
        while (*b && *a == *b) { ++a; ++b; }
        if (!*b) return a;
    }
    return 0;
}

// Reads a slot's kit: 0 when it is in place, OP1F_NOT_NOW to try again, else no kit there (a factory kit then).
static int read_slot(u32 slot) {
    static Sound got[SOUNDS];
    u32 fine = 0;                                 // a bit for each key whose values are the top 12 bits of 16
    for (u32 k = 0; k < 3u; ++k) {
        int n = op1f_value_get(&op1f_card_32oz, OP1F_KEEP_SYNTH, slot, KEY_NAMES[k], text, sizeof text);
        if (n == OP1F_NOT_NOW) return n;
        if (n < 0) return -1;
        const char* d = find(text, "\"d\":\"");
        if (d == 0) return -1;
        if (find(text, "\"v\":2")) fine |= 1u << k;
        for (u32 s = 0; s < (u32)PER_KEY; ++s) {
            Sound& o = got[k * PER_KEY + s];
            for (u32 i = 0; i < (u32)VALUES_A_SOUND; ++i) {
                int hi = decode(d[0]), lo = hi < 0 ? -1 : decode(d[1]);
                if (lo < 0) return -1;
                *value_at(o, i) = (u16)((hi << 6) | lo);
                d += 2;
            }
        }
    }
    for (u32 s = 0; s < (u32)SOUNDS; ++s) { got[s].choke = 0; got[s].pan[0] = got[s].pan[1] = 2048; }   // 12 bits still
    int n = op1f_value_get(&op1f_card_32oz, OP1F_KEEP_SYNTH, slot, KEY_NAMES[4], text, sizeof text);
    if (n == OP1F_NOT_NOW) return n;
    const char* d = n >= 0 ? find(text, "\"d\":\"") : 0;
    // (the base hands a value back with its members in an order of its own: no comma after the 1 or the 3)
    u32 per = n >= 0 && find(text, "\"v\":1") ? 3u : 1u;      // the first form: v. sens of A and B, then the choke
    for (u32 s = 0; d && s < (u32)SOUNDS; ++s) {
        for (u32 i = 0; i < per; ++i) {
            int hi = decode(d[0]), lo = hi < 0 ? -1 : decode(d[1]);
            if (lo < 0) { d = 0; break; }
            u32 x = (u32)((hi << 6) | lo);
            if (i + 1u == per) got[s].choke = (u16)(x > (u32)CHOKES ? 0u : x);
            d += 2;
        }
    }
    u32 pans = 0;
    if (d && find(text, "\"v\":4")) { fine |= 8u; pans = 1; }
    else if (d && find(text, "\"v\":3")) pans = 1;
    if (!pans) for (u32 i = 0; i < 2u * SOUNDS; ++i) got[i >> 1].pan[i & 1u] = 2048;
    for (u32 i = 0; pans && i < 2u * SOUNDS; ++i) {
        int hi = decode(d[0]), lo = hi < 0 ? -1 : decode(d[1]);
        if (lo < 0) break;
        got[i >> 1].pan[i & 1u] = (u16)((hi << 6) | lo);
        d += 2;
    }
    // the values to 16 bits: with 32oz_f's low 4, or out of the 12
    d = 0;
    if (fine == 15u) {
        n = op1f_value_get(&op1f_card_32oz, OP1F_KEEP_SYNTH, slot, KEY_NAMES[KEY_FINE], text, sizeof text);
        if (n == OP1F_NOT_NOW) return n;
        d = n >= 0 ? find(text, "\"d\":\"") : 0;
    }
    u32 low = 0;
    for (u32 i = 0, in3 = 0; i < (u32)ALL_VALUES; ++i, in3 = in3 == 2u ? 0u : in3 + 1u) {
        u32 range = 0;
        u16* v = kept_value(got, i, &range);
        if (d && in3 == 0u) {
            int hi = decode(d[0]), lo = hi < 0 ? -1 : decode(d[1]);
            if (lo < 0) d = 0;
            else { low = (u32)((hi << 6) | lo); d += 2; }
        }
        *v = d ? (u16)((*v << 4) | ((low >> (8u - 4u * in3)) & 15u)) : from12(*v, range);
    }
    for (u32 s = 0; s < (u32)SOUNDS; ++s) copy_sound(kit[slot][s], got[s]);
    return 0;
}

static u32 put12(u32 at, u32 x) {
    text[at++] = CODE[(x >> 6) & 63u];
    text[at++] = CODE[x & 63u];
    return at;
}
// Writes a slot's kit, in 12 bits a value or in 16 (`fine`). 0, OP1F_NOT_NOW, or what the base said of a value it did
// not take.
static int write_form(u32 slot, u32 fine) {
    Sound* sounds = kit[slot];
    u32 range = 0;
    int bad = 0;
    if (!fine) op1f_value_set(&op1f_card_32oz, OP1F_KEEP_SYNTH, slot, KEY_NAMES[KEY_FINE], 0);
    op1f_value_set(&op1f_card_32oz, OP1F_KEEP_SYNTH, slot, KEY_NAMES[KEY_NAMED], 0);
    for (u32 k = 0; k < 5u; ++k) {
        if (k == (u32)KEY_NAMED) continue;        // the sounds' names, in the versions that had them
        u32 at = 0;
        const char* head = k == (u32)KEY_EXTRA ? (fine ? "{\"v\":4,\"d\":\"" : "{\"v\":3,\"d\":\"") : fine ? "{\"v\":2,\"d\":\"" : "{\"v\":1,\"d\":\"";
        while (*head) text[at++] = *head++;
        if (k < 3u) {
            for (u32 s = 0; s < (u32)PER_KEY; ++s)
                for (u32 i = 0; i < (u32)VALUES_A_SOUND; ++i) {
                    u32 v = *value_at(sounds[k * PER_KEY + s], i);
                    at = put12(at, fine ? v >> 4 : to12(v, range_at(i)));
                }
        } else {
            for (u32 s = 0; s < (u32)SOUNDS; ++s) {
                at = put12(at, sounds[s].choke);
            }
            for (u32 i = 0; i < 2u * SOUNDS; ++i) {
                u32 v = sounds[i >> 1].pan[i & 1u];
                at = put12(at, fine ? v >> 4 : to12(v, 10000u));
            }
        }
        text[at++] = '"';
        text[at++] = '}';
        text[at] = 0;
        int answer = op1f_value_set(&op1f_card_32oz, OP1F_KEEP_SYNTH, slot, KEY_NAMES[k], text);
        if (answer == OP1F_NOT_NOW) return answer;
        if (answer != 0) bad = answer;
    }
    if (fine && !bad) {                           // the low bits last: the rest comes before them when room is short
        const char* head = "{\"v\":1,\"d\":\"";
        u32 at = 0, low = 0, in3 = 0;
        while (*head) text[at++] = *head++;
        for (u32 i = 0; i < (u32)ALL_VALUES; ++i) {   // 1,080 of them: whole threes
            low = (low << 4) | (*kept_value(sounds, i, &range) & 15u);
            if (++in3 == 3u) { at = put12(at, low); low = in3 = 0; }
        }
        text[at++] = '"';
        text[at++] = '}';
        text[at] = 0;
        bad = op1f_value_set(&op1f_card_32oz, OP1F_KEEP_SYNTH, slot, KEY_NAMES[KEY_FINE], text);
    }
    return bad;
}
static int write_slot(u32 slot) {
    u32 fine = 0, range = 0;                      // 1: a value the 12 bits do not hold
    for (u32 i = 0; i < (u32)ALL_VALUES && !fine; ++i) {
        u32 v = *kept_value(kit[slot], i, &range);
        fine = from12(to12(v, range), range) != v;
    }
    int answer = write_form(slot, fine);
    if (fine && answer != 0 && answer != OP1F_NOT_NOW) {
        static u32 told;                          // a bit a slot: said once
        if (!((told >> slot) & 1u)) op1f_log(2, "../src/main/32oz.cpp", 1, "32oz: synth %u has no room for hundredths (%d): its kit is kept in tenths", slot + 1u, answer);
        told |= 1u << slot;
        answer = write_form(slot, 0);
    }
    if (answer == OP1F_NOT_NOW) return answer;
    if (answer != 0 && !said) {
        said = 1;
        op1f_log(2, "../src/main/32oz.cpp", 1, "32oz: synth %u's kit could not be kept with the sound (%d)", slot + 1u, answer);
    }
    return 0;
}

static void keep(u32 ms) {
    u32 mask = load_mask;
    for (u32 slot = 0; slot < (u32)SLOTS; ++slot) {
        u32 bit = 1u << slot;
        if (mask & bit) {
            int got = read_slot(slot);
            if (got == OP1F_NOT_NOW) continue;
            load_mask = load_mask & ~bit;
            save_mask &= ~bit;
            if (got != 0) {
                int which = 0;
                // read before the values are put to rest; from then on the kit is kept with the sound itself
                if (op1f_param_get(&op1f_card_32oz, ASK_ENGINE, slot, VALUE_MORPH, &which) == 0) { save_mask |= bit; save_ms[slot] = ms + 500u; }
                else which = 0;
                factory(slot, kit_of(which));
            }
            continue;
        }
        if ((save_mask & bit) && (int)(ms - save_ms[slot]) >= 0) {
            if (write_slot(slot) == OP1F_NOT_NOW) continue;
            save_mask &= ~bit;
        }
    }
}
static void edited(u32 slot, u32 ms) {
    save_mask |= 1u << slot;
    save_ms[slot] = ms + 500u;                    // half a second after the last change
}

// ---------------------------------------------------------------- the page

static const u16 COL_BLUE = OP1F_COLOUR(0x3c, 0x60, 0x87), COL_OCHRE = OP1F_COLOUR(0x8a, 0x65, 0x3c),
                 COL_GREY = OP1F_COLOUR(0x54, 0x5e, 0x69), COL_ORANGE = OP1F_COLOUR(0xcc, 0x1f, 0x00),
                 COL_LIGHT = OP1F_COLOUR(0xa2, 0xa4, 0xa6), COL_DARK = OP1F_COLOUR(0x54, 0x5e, 0x69),
                 COL_DARK2 = OP1F_COLOUR(0x0f, 0x49, 0x4c), COL_BLUE_OFF = OP1F_COLOUR(0x2b, 0x42, 0x61);

enum { NONE = 255, P_PAN = 100 };                 // P_PAN: 32oz's own, beside libpo's 21 values
struct PageDef { char name[14]; unsigned char p[3]; char label[3][8]; };
static const PageDef PAGE[PAGE_DUMPS] = {
    {"tone", {P_OSC_WAVE, P_OSC_FREQ, P_PAN}, {"wave", "pitch", "pan"}},
    {"tone env", {P_OSC_ATK, P_OSC_DCY, NONE}, {"attack", "decay", ""}},
    {"pitch mod", {P_MOD_MODE, P_MOD_RATE, P_MOD_AMT}, {"mode", "rate", "amount"}},
    {"noise filter", {P_NFIL_MOD, P_NFIL_FRQ, P_NFIL_Q}, {"mode", "freq", "q"}},
    {"noise env", {P_NENV_MOD, P_NENV_ATK, P_NENV_DCY}, {"mode", "attack", "decay"}},
    {"mix and level", {P_MIX, P_DIST, P_LEVEL}, {"balance", "drive", "level"}},
    {"eq", {P_EQ_FREQ, P_EQ_GAIN, NONE}, {"freq", "gain", ""}},
    {"velocity", {P_OSC_VEL, P_N_VEL, P_MOD_VEL}, {"tone", "noise", "mod"}},
    {"po-32", {NONE, NONE, NONE}, {"", "", ""}},
};
// The play page: ochre, grey and orange, without and with shift
static const unsigned char PLAY_P[2][3] = {{P_OSC_FREQ, P_OSC_DCY, P_MIX}, {P_MOD_AMT, P_NENV_DCY, P_NFIL_FRQ}};
static const char PLAY_LABEL[2][3][12] = {{"pitch", "decay", "balance"}, {"mod amt", "noise decay", "filter"}};
static const char WORDS[4][3][10] = {
    {"sine", "triangle", "saw"}, {"decay", "sine", "noise"}, {"low pass", "band pass", "high pass"}, {"exp", "linear", "mod"}};
static int words_of(u32 p) { return p == P_OSC_WAVE ? 0 : p == P_MOD_MODE ? 1 : p == P_NFIL_MOD ? 2 : p == P_NENV_MOD ? 3 : -1; }
static int third(u32 v) { return v < (u32)P_THIRD ? 0 : v < (u32)P_TWO_THIRDS ? 1 : 2; }
// A value turned: a whole step, which keeps its decimals, a tenth (fine 1) or a hundredth (fine 2)
static void turn_count(u16* v, u32 range, int steps, u32 fine) {
    int c = (int)count_of(*v, range) + steps * (fine == 2u ? 1 : fine ? 10 : range == 20000u ? 200 : 100);
    *v = value_at((u32)(c < 0 ? 0 : c > (int)range ? (int)range : c), range);
}
static void whole(u16* v, u32 range) { *v = value_at(udiv(count_of(*v, range) + 50u, 100u) * 100u, range); }   // its decimals away
// The side a morph is near: A in its first third, B in its last, else the one there is
static u32 side_of(u32 morph, u32 side) { u32 c = count_of(morph, 10000u); return c <= 3300u ? 0u : c >= 6700u ? 1u : side; }

static u32 put_num(char* out, u32 at, int n) {   // by subtraction: nothing is divided
    if (n < 0) { out[at++] = '-'; n = -n; }
    static const int TEN[] = {1000, 100, 10, 1};
    int started = 0;
    for (u32 i = 0; i < 4u; ++i) {
        char c = '0';
        while (n >= TEN[i]) { n -= TEN[i]; ++c; }
        if (c != '0' || started || i == 3u) { out[at++] = c; started = 1; }
    }
    out[at] = 0;
    return at;
}
// 5893 as 58.93, 5890 as 58.9, 5900 as 59; as 58.(93) while the knob turns hundredths, as the stock sampler's tune
static u32 put_dec(char* out, u32 at, int t, u32 hundredths) {
    if (t < 0) { out[at++] = '-'; t = -t; }
    u32 w = udiv((u32)t, 100u), d = (u32)t - w * 100u, d1 = udiv(d, 10u), d2 = d - d1 * 10u;
    at = put_num(out, at, (int)w);
    if (d || hundredths) {
        out[at++] = '.';
        if (hundredths) out[at++] = '(';
        out[at++] = (char)('0' + d1);
        if (d2 || hundredths) out[at++] = (char)('0' + d2);
        if (hundredths) out[at++] = ')';
        out[at] = 0;
    }
    return at;
}
// The note of the tone's pitch, as " (c#4+)": the nearest, and + or - when the pitch is over 1 cent off it. A
// hundredth is 1.2 cents, so each note has a hundredth that reads without a sign. c4 is the unit's middle c. Without the arrows' octaves.
static void put_note(char* out, u32 at, u32 v) {
    static const char NAMES[] = "c c#d d#e f f#g g#a a#b ";    // two letters a note
    int n16 = (69 << 16) + (OZ32_FREQ_LOG0 + mulp(OZ32_FREQ_SPAN, (int)v) - 1661526) * 12;   // log2 of a4's step at 44,100, Q16
    int n = (n16 + 32768) >> 16, off = n16 - (n << 16);
    u32 o = udiv((u32)n, 12u);
    out[at++] = ' ';
    out[at++] = '(';
    const char* c = NAMES + ((u32)n - o * 12u) * 2u;
    out[at++] = c[0];
    if (c[1] != ' ') out[at++] = c[1];
    at = put_num(out, at, (int)o - 1);
    if (off > 655) out[at++] = '+';
    else if (off < -655) out[at++] = '-';
    out[at++] = ')';
    out[at] = 0;
}
static void copy(char* d, const char* s, u32 room) {
    u32 i = 0;
    while (s[i] && i + 1u < room) { d[i] = s[i]; ++i; }
    d[i] = 0;
}

// A value as the page says it; `h`: its knob turns hundredths
static void say(char* out, u32 p, u32 v, u32 h) {
    int w = words_of(p);
    if (w >= 0) { copy(out, WORDS[w][third(v)], 12); return; }
    int c = (int)count_of(v, range_of(p));
    if (p == (u32)P_PAN) {                        // 50 left to 50 right, c the middle
        c -= 5000;
        if (c == 0 && !h) { copy(out, "c", 12); return; }
        out[0] = c == 0 ? 'c' : c < 0 ? 'l' : 'r';
        out[1] = ' ';
        put_dec(out, 2, (c < 0 ? -c : c), h);
        return;
    }
    if (range_of(p) == 20000u) {                  // about the middle
        c -= 10000;
        u32 at = 0;
        if (c > 0) out[at++] = '+';
        put_dec(out, at, c, h);
        return;
    }
    u32 at = put_dec(out, 0, c, h);
    if (p == P_OSC_FREQ) put_note(out, at, v);
}

enum { SH_PL1, SH_PL2, SH_PL3, SH_PL4, SH_AR2, SH_AR3, SH_LHB, SH_LRB, SH_CUR, SH_NL1, SH_NL2, SH_NL4, SHAPES };
enum { HOLD_T4 = KNOBS };
static struct {
    void* doc;
    u32 stood, said_stand, mode, page, side, shift, now_ms;
    u32 sel[SLOTS];
    int taken[2][KNOBS];
    u32 hundredths, clicked_once;                 // knobs, a bit each: turning hundredths; clicked with no turn since
    u32 clicks_taken[KNOBS], shift_clicks_taken[KNOBS], tkeys_taken[4], hit_taken;
    char name[NAME_MOST + 1];
    u32 cursor;
    int shown_level[SOUNDS];
    char want[F_COUNT][28];
    void* measure[3];
    void* shape[SHAPES];
    u32 shape_on;
    u32 half;                                     // the PO-32 page: the half pad picked (twice the pad, and 1 for its B)
    u32 onto, asked;                              // loads go on the pads; a delete is asked
    u32 stores_taken, clears_taken, wipes_taken, presses_taken[KNOBS], press_ms[KNOBS + 1];
    u32 hold;                                     // the knob held down for what takes HOLD_MS (HOLD_T4: shift and T4), 0 for none
    u32 fresh, fresh_ms;                          // an empty layout is asked for while the pads hold sounds: a second click makes it
    u32 lifts_taken, drops_taken, swaps_taken, note_ms;        // note: what a key did, said for a second
    const char* note;
} ui;

// The sound lifted: one side of it, its values and pan, or all of it with shift. It stays until another is lifted, so it can
// be dropped on many keys, on either side, and on another synth sound's kit.
static Sound clip, aside;                         // aside: one of two that change places
static u32 clip_full, clip_side, clip_whole;      // the side lifted (0 A, 1 B), or with shift the whole sound

enum { LEVEL_FIRST = 15 };
static volatile u32 send_level = LEVEL_FIRST;     // the transfer's level, 1 to 100, a file of its own
static u32 ratio_lock;                            // 1: a pitch turned takes the sine pitch mod's rate with it, for every sound; a file of its own
#include "32oz_list.h"
#include "32oz_renew.h"

// ---- the transfer: the bytes made here, played by the stage in place of all the unit's sound, after every effect
enum { SEND_IDLE = 0, SEND_GO = 1, SEND_STOP = 2, SEND_QUIET = 64 };     // the frames function sets GO and STOP, the stage IDLE
static volatile u32 send_state, send_blocks;      // blocks played so far
static u32 send_all, send_seen;                   // blocks in all
static unsigned char send_bytes[PO32_FRAME_MOST];
static u32 send_length;
extern "C" void oz32_send(const Op1fBlock* now) OP1F_NAMED("oz32_send");
// A pad's sound tried on its page: one voice of the stage's own, over what is playing. The frame function makes it
// ready, which costs too much for a stage, and counts `try_asked` up; the stage takes it and says so with `try_begun`.
static Oz32Voice try_voice[2];                    // one plays while the next is made ready
static volatile u32 try_asked, try_begun;
static void try_block(const Op1fBlock* now) {
    static int out[64];
    u32 n = try_asked;
    if (n != try_begun) {                         // it sounds from the next block
        try_begun = n;
        return;
    }
    Oz32Voice& voice = try_voice[n & 1u];
    if (!voice.on) return;
    oz32_block(&voice, out, 64);
    for (int k = 0; k < 64; ++k) {
        int s = sat(out[k], 0xffffff) << 5;       // a quarter of full: about a played one's level
        int l = (now->left[k] >> 1) + s, r = (now->right[k] >> 1) + s;
        now->left[k] = sat(l, 0x3fffffff) << 1;
        now->right[k] = sat(r, 0x3fffffff) << 1;
    }
}
extern "C" void oz32_send(const Op1fBlock* now) {
    static Po32Tone tone;
    static u32 at;                                // 0 not playing; else 1 + the blocks since GO
    static u32 tail;
    u32 state = send_state;
    if (now->frames != 64u) return;
    if (listening && !live.over)                  // a PO-32's transfer among what the unit plays: the input, the tape
        for (int k = 0; k < 64; ++k) ear_frame(&live, (now->left[k] >> 17) + (now->right[k] >> 17), &live_heard);
    if (state == (u32)SEND_IDLE) { try_block(now); return; }
    if (at == 0u) {                               // the sound fades out over one block, then a tenth of a second still
        po32_start(&tone, send_bytes, send_length);
        tail = 0;
        for (int k = 0; k < 64; ++k) {
            int g = (63 - k) << 9;
            now->left[k] = (now->left[k] >> 15) * g;
            now->right[k] = (now->right[k] >> 15) * g;
        }
        at = 1;
        return;
    }
    if (tail > (u32)SEND_QUIET || (state == (u32)SEND_STOP && tail == 0u && at <= (u32)SEND_QUIET)) {
        for (int k = 0; k < 64; ++k) {            // and back in
            int g = (k + 1) << 9;
            now->left[k] = (now->left[k] >> 15) * (g > 32767 ? 32767 : g);
            now->right[k] = (now->right[k] >> 15) * (g > 32767 ? 32767 : g);
        }
        at = 0;
        send_state = SEND_IDLE;
        return;
    }
    ++at;
    send_blocks = at;
    if (at <= (u32)SEND_QUIET || tail || state == (u32)SEND_STOP) {
        for (int k = 0; k < 64; ++k) now->left[k] = now->right[k] = 0;
        if (tail || state == (u32)SEND_STOP) ++tail;
        return;
    }
    tone.loud = (int)(send_level * (u32)(PO32_LOUD / 100));
    if (!po32_tone(&tone, now->left, 64)) tail = 1;
    for (int k = 0; k < 64; ++k) now->right[k] = now->left[k];
}

static void set(u32 f, const char* t) { copy(ui.want[f], t, sizeof ui.want[f]); }

enum { NOTE_MS = 1000, WORD_MS = 2100, FADE_MS = 400 };       // how long a message stands, on page 10 and elsewhere, then fades
static void say_note(const char* t, u32 ms) { ui.note = t; ui.note_ms = ms; }
// The value a knob (1 to 3) turns on the page that is up, NONE for none
static u32 knob_value(u32 k, u32 shift) { return ui.mode == MODE_PLAY ? PLAY_P[shift][k - 1u] : PAGE[ui.page].p[k - 1u]; }
static u16* edited_value(Sound& s, u32 p) { return p == (u32)P_PAN ? &s.pan[ui.side] : ui.side ? &s.b[p] : &s.a[p]; }
// The pitch at another count, and with the lock on a sine's rate with it. The ratio is that of the values before the first
// of a run of turns, so that no rounding adds up; 0 where the rate has no such value, with nothing changed.
static u32 pitch_to(Sound& s, u32 count) {
    static u16 from_p, from_r, last_p, last_r;
    u16 &p = *edited_value(s, P_OSC_FREQ), &r = *edited_value(s, P_MOD_RATE), to = value_at(count, 10000u);
    if (!ratio_lock || third(*edited_value(s, P_MOD_MODE)) != 1 || !r) { p = to; return 1; }
    if (p != last_p || r != last_r) { from_p = p; from_r = r; }
    u32 rate = ratio_rate(from_p, from_r, to);
    last_p = p;
    last_r = r;
    if (!rate) return 0;
    last_p = p = to;
    last_r = r = (u16)rate;
    return 1;
}
// The pitch turned: with the lock on, as far as the rate can follow
static void turn_pitch(Sound& s, int steps, u32 fine, u32 ms) {
    int each = fine == 2u ? 1 : fine ? 10 : 100, was = (int)count_of(*edited_value(s, P_OSC_FREQ), 10000u);
    for (; steps; steps += steps > 0 ? -1 : 1) {
        int c = was + steps * each;
        if (pitch_to(s, (u32)(c < 0 ? 0 : c > 10000 ? 10000 : c))) return;
        say_note("rate limit", ms);
    }
}
// One knob's turn on a value of the sound: whole steps, tenths or hundredths (turn_count's fine), or one word for a value of words
static void turn_value(Sound& s, u32 p, int steps, u32 fine) {
    u16* v = edited_value(s, p);
    if (words_of(p) >= 0) {
        int t = third(*v) + (steps > 0 ? 1 : -1);
        t = t < 0 ? 0 : t > 2 ? 2 : t;
        *v = (u16)(t == 0 ? 0 : t == 1 ? 32768 : 65535);
        return;
    }
    turn_count(v, range_of(p), steps, fine);
}

static const char CHARS_OF_NAMES[] = " abcdefghijklmnopqrstuvwxyz#-0123456789";   // the unit's own order

static int name_char(char c) {
    for (int i = 0; CHARS_OF_NAMES[i]; ++i) if (CHARS_OF_NAMES[i] == c) return i;
    return 0;
}
// What a sound goes by: its key's number, 1 to 24, the lowest F the first
static u32 put_key(char* out, u32 n) { u32 at = put_num(out, 0, (int)n + 1); out[at] = 0; return at; }
static u32 len_of(const char* s) { u32 n = 0; while (s[n]) ++n; return n; }

// The side of a held key's sound: the one edited where it is the sound on the page, else the one its morph is nearer
static u32 held_side(u32 slot, u32 n) { return n == ui.sel[slot] ? ui.side : side_of(kit[slot][n].morph, ui.side); }
static void try_pad(u32 ms) {                      // the half pad's sound, heard
    const Layer& y = grid_layout().pad[ui.half >> 1][ui.half & 1u];
    if (!y.used) { say_note("empty", ms); return; }
    if (send_state != (u32)SEND_IDLE || try_asked != try_begun) return;
    Oz32Patch patch;
    for (u32 i = 0; i < (u32)P_COUNT; ++i) patch.p[i] = y.p[i];
    u32 n = try_asked + 1u;
    oz32_start_seeded(&try_voice[n & 1u], &patch, 127, n * 2654435761u + (u32)OZ32_LIBPO_SEED);
    block_start(&try_voice[n & 1u]);
    try_asked = n;
}
// The entry the pads were loaded from or kept in, none for a new layout: picked again whenever their page comes up, so that
// looking through the dumps never changes where the pads are kept
static char grid_name[ENTRY_NAME];
static u32 grid_due;
static void pick_grids() {
    if (!grid_due || list.read != (u32)READ_DONE) return;
    grid_due = 0;
    u32 to = list.count;
    for (u32 i = 0; grid_name[0] && i < list.count; ++i) if (same(list.name[i], grid_name)) to = i;
    if (to != list.pick) { list.pick = to; list_word[0] = 0; pick_changed(); }
}
// The entry picked in the list put on the pads
static u32 load_pads(u32 ms) {
    if (!list.loaded || !layers_of(PEEK)) { say_note(list.loaded ? "empty" : "reading", ms); return 0; }
    copy_layout(GRID, PEEK);
    copy(grid_name, list.name[list.pick], sizeof grid_name);
    write_soon(1, ms);
    say_note("loaded", ms);
    return 1;
}
// Or on the keyboard, its sixteen sounds on the sixteen lowest keys in turn; the other eight keys keep theirs. A pad with
// one side only has it on both.
static u32 load_keys(u32 slot, u32 ms) {
    if (!list.loaded || !layers_of(PEEK)) return 0;
    for (u32 n = 0; n < (u32)PADS; ++n) {
        const Layer* a = &peek_layout().pad[n][0];
        const Layer* b = &peek_layout().pad[n][1];
        if (!a->used && !b->used) continue;
        if (!a->used) a = b;
        if (!b->used) b = a;
        Sound& s = kit[slot][n];
        for (u32 i = 0; i < (u32)P_COUNT; ++i) { s.a[i] = a->p[i]; s.b[i] = b->p[i]; }
        s.pan[0] = s.pan[1] = PAN_MIDDLE;
        s.morph = 0;
        s.choke = 0;
    }
    ui.side = 0;
    edited(slot, ms);
    return 1;
}
// The pads emptied: a new layout, kept as a new entry unless one is picked again
static void clear_pads(u32 ms, const char* said) {
    clear_kept(GRID);
    ui.half = 0;
    ui.fresh = 0;
    grid_name[0] = 0;
    grid_due = 1;
    write_soon(1, ms);
    say_note(said, ms);
}
// + new clicked on the PO-32 page: at once when nothing is lost by it, else at a second click
static void new_pads(u32 ms) {
    if (!layers_of(GRID) || ui.fresh) { clear_pads(ms, "new"); return; }
    ui.fresh = 1;
    ui.fresh_ms = ms;
}
// The list offers + new only while there is a layout to keep: how many entries can be picked there
static u32 rows_of_list() { return list.count + (layers_of(GRID) ? 1u : 0u); }
// The pads kept: in the entry picked, or as a new one
static void store_pads(u32 ms) {
    if (!layers_of(GRID)) { say_note("no sounds", ms); return; }
    if (list.read != (u32)READ_DONE || tape.on || listening) { say_note("reading", ms); return; }
    char to[ENTRY_NAME];
    u32 from = 0;
    if (is_new() || is_wave(list.pick)) free_name(to);
    else { copy(to, list.name[list.pick], sizeof to); from = kept_layout[PEEK].from; }
    copy_layout(PEEK, GRID);
    kept_layout[PEEK].from = from;
    list.loaded = 0;
    if (!write_kept(to, PEEK)) { say_note("no room", ms); return; }
    say_note("stored", ms);
    copy(grid_name, to, sizeof grid_name);
    read_again(to);
}
static void rename_entry(u32 ms) {
    char to[ENTRY_NAME];
    if (is_new() || is_wave(list.pick) || !list.loaded || !ui.name[0]) return;
    with_end(to, ui.name);
    if (same(to, list.name[list.pick])) return;
    if (taken(to) || same(to, "grid.po32") || same(to, "level.po32")) { list_say("name is taken", ms); return; }
    if (!write_kept(to, PEEK)) { list_say("no room", ms); return; }
    op1f_remove(&op1f_card_32oz, 0, list.name[list.pick]);
    if (same(grid_name, list.name[list.pick])) copy(grid_name, to, sizeof grid_name);
    read_again(to);
}
static void delete_entry(u32 ms) {
    if (is_new()) return;
    int r = op1f_remove(&op1f_card_32oz, 0, list.name[list.pick]);
    list_say(r == 0 ? "deleted" : "not deleted", ms);
    if (r == 0 && same(grid_name, list.name[list.pick])) grid_name[0] = 0;
    u32 near = list.pick + 1u < list.count ? list.pick + 1u : list.pick ? list.pick - 1u : 0u;
    char to[ENTRY_NAME];
    copy(to, list.name[near], sizeof to);
    read_again(to);
}
// The PO-32 page: T4 puts the held key's side on the pad picked, with shift takes the pad's away, held all of them;
// ochre held keeps the pads in the entry picked, orange held sends it, and orange pressed while it is sent stops it.
static void pads_input(u32 slot, u32 ms) {
    if (list.read <= (u32)READ_GRID) return;      // the pads are not read yet
    pick_grids();
    u32 w = stores;
    if (w != ui.stores_taken) {
        ui.stores_taken = w;
        u32 n = w & 255u;
        if (n >= (u32)SOUNDS) say_note("no key", ms);
        else {
            const Sound& s = kit[slot][n];
            u32 side = held_side(slot, n);
            const u16* v = side ? s.b : s.a;
            Layer& y = grid_layout().pad[ui.half >> 1][ui.half & 1u];
            for (u32 i = 0; i < (u32)P_COUNT; ++i) y.p[i] = v[i];
            for (u32 i = 0; i < (u32)LAYER_NAME; ++i) y.name[i] = 0;
            u32 at = put_key(y.name, n);
            y.name[at] = ' '; y.name[at + 1u] = side ? 'b' : 'a'; y.name[at + 2u] = 0;
            y.used = 1;
            write_soon(1, ms);
            say_note("stored", ms);
        }
    }
    if (wipes != ui.wipes_taken) {                // shift and T4: let go soon the pad picked, held all of them
        ui.wipes_taken = wipes;
        if (wipes & 1u) {
            ui.press_ms[HOLD_T4] = ms;
            ui.hold = send_state == (u32)SEND_IDLE ? (u32)HOLD_T4 : 0u;
        } else if (ui.hold == (u32)HOLD_T4) {
            ui.hold = 0;
            if (ms - ui.press_ms[HOLD_T4] < 500u) {
                grid_layout().pad[ui.half >> 1][ui.half & 1u].used = 0;
                write_soon(1, ms);
                say_note("cleared", ms);
            }
        }
    }
    for (u32 k = 1; k < (u32)KNOBS; k += 2u) {    // ochre and orange
        u32 n = presses[k];
        if (n == ui.presses_taken[k]) continue;
        ui.presses_taken[k] = n;
        if (!(n & 1u)) { if (ui.hold == k) ui.hold = 0; continue; }
        ui.press_ms[k] = ms;
        if (send_state != (u32)SEND_IDLE) { if (k == 3u) send_state = SEND_STOP; continue; }
        if (!layers_of(GRID)) { if (k == 3u) say_note("no sounds", ms); continue; }
        ui.hold = k;
    }
    if (ui.hold && ms - ui.press_ms[ui.hold] >= (u32)HOLD_MS) {
        if (ui.hold == 1u) {
            store_pads(ms);
        } else if (ui.hold == (u32)HOLD_T4) {
            clear_pads(ms, "cleared");
        } else {
            send_length = po32_frame(&grid_layout(), send_bytes);
            send_all = 2u * SEND_QUIET + udiv(send_length * 8u * 2349u, 4096u);     // 0.5733 of a block a bit
            send_blocks = 0;
            send_seen = 1;
            send_state = SEND_GO;
        }
        ui.hold = 0;
    }
}

// An edit page, the last of them the list
static void go(u32 page) {
    ui.page = page;
    ui.mode = page == (u32)PAGE_DUMPS ? MODE_LIST : MODE_ADVANCED;
    ui.asked = 0;
    grid_due = page == (u32)PAGE_PO32;
}
static void step_page(u32 back) { go(back ? (ui.page == 0u ? PAGES - 1u : ui.page - 1u) : ui.page + 1u >= (u32)PAGES ? 0u : ui.page + 1u); }

// A name's keys, as the unit's own are made: ok, next, cancel, delete a letter. T1 to T4 and the four knobs' clicks alike
static void name_key(u32 t, u32 ms) {
    u32 len = len_of(ui.name), most = ENTRY_TYPED;
    if (t == 0u) {
        while (len > 0u && ui.name[len - 1u] == ' ') ui.name[--len] = 0;
        u32 lead = 0;
        while (ui.name[lead] == ' ') ++lead;
        for (u32 i = 0; lead && i + lead <= len; ++i) ui.name[i] = ui.name[i + lead];
        rename_entry(ms);
    } else if (t == 1u) { if (ui.cursor + 1u < (len < most ? len + 1u : len)) ++ui.cursor; }
    else if (t == 3u && len) {
        if (ui.cursor >= len) ui.cursor = len - 1u;
        for (u32 i = ui.cursor; i < len; ++i) ui.name[i] = ui.name[i + 1u];
        if (ui.cursor + 1u >= len && ui.cursor) --ui.cursor;
    }
    if (t == 0u || t == 2u) ui.mode = MODE_LIST;
}
static void take_input(u32 slot, u32 ms, u32 shift) {
    Sound& s = kit[slot][ui.sel[slot] < (u32)SOUNDS ? ui.sel[slot] : 0u];
    int changed = 0;
    u32 on_pads = ui.mode == MODE_ADVANCED && ui.page == (u32)PAGE_PO32;
    // T1 to T4
    for (u32 t = 0; t < 4u; ++t) {
        u32 n = tkey[t];
        if (n == ui.tkeys_taken[t]) continue;
        ui.tkeys_taken[t] = n;
        ui.hundredths = 0;                        // another page: its knobs turn whole steps
        if (ui.mode == MODE_PLAY) { if (t == 0u) go(ui.page); }
        else if (ui.mode == MODE_ADVANCED) {
            if (t == 0u) ui.mode = MODE_PLAY;
            else if (t < 3u) step_page(t == 1u);
        } else if (ui.mode == MODE_LIST) {
            if (ui.asked) {                       // delete: T4 again takes it off, T3 leaves it
                if (t == 3u) delete_entry(ms);
                if (t >= 2u) ui.asked = 0;
            } else if (t == 0u) ui.mode = MODE_PLAY;
            else if (t < 3u) step_page(t == 1u);
            else if (!is_new() && list.loaded && !is_wave(list.pick)) { bare(ui.name, list.name[list.pick], ENTRY_TYPED); ui.cursor = 0; ui.mode = MODE_NAME; }
        } else name_key(t, ms);
    }
    for (u32 k = 0; k < (u32)KNOBS && ui.mode == MODE_NAME; ++k)       // shift or not, as on the unit's own
        while (ui.mode == MODE_NAME && (clicked[k] != ui.clicks_taken[k] || shift_clicked[k] != ui.shift_clicks_taken[k])) {
            if (clicked[k] != ui.clicks_taken[k]) ++ui.clicks_taken[k];
            else ++ui.shift_clicks_taken[k];
            name_key(k, ms);
        }
    if (ui.mode == MODE_LIST && clears != ui.clears_taken && !is_new() && list.loaded) ui.asked = 1;     // shift and T4: delete, asked first
    mode_now = ui.mode;
    on_pads = ui.mode == MODE_ADVANCED && ui.page == (u32)PAGE_PO32;
    pads_up = on_pads;
    if (!on_pads) {                               // nothing pressed there counts later
        ui.hold = 0;
        ui.stores_taken = stores;
        ui.clears_taken = clears;
        ui.wipes_taken = wipes;
        ui.fresh = 0;
        for (u32 k = 0; k < (u32)KNOBS; ++k) ui.presses_taken[k] = presses[k];
    }
    // a key held and lift: its sound copied; and drop: the copy put on that key
    u32 l = lifts, d = drops;
    if (l != ui.lifts_taken) {
        ui.lifts_taken = l;
        copy_sound(clip, kit[slot][l & 31u]);
        clip_full = 1;
        clip_side = held_side(slot, l & 31u);
        clip_whole = l & 0x80u;
        say_note(clip_whole ? "lift a+b" : clip_side ? "lifted b" : "lifted a", ms);
    }
    if (d != ui.drops_taken) {
        ui.drops_taken = d;
        u32 side = held_side(slot, d & 31u);
        if (clip_full) {
            Sound& to = kit[slot][d & 31u];
            if (clip_whole || (d & 0x80u)) copy_sound(to, clip);
            else {
                const u16* from = clip_side ? clip.b : clip.a;
                u16* v = side ? to.b : to.a;
                for (u32 i = 0; i < (u32)P_COUNT; ++i) v[i] = from[i];
                to.pan[side] = clip.pan[clip_side];
            }
            edited(slot, ms);
        }
        say_note(!clip_full ? "not lifted" : clip_whole || (d & 0x80u) ? "drop a+b" : side ? "dropped b" : "dropped a", ms);
    }
    // lift held and two keys: their sounds change places, whole
    if (swaps_head - ui.swaps_taken > (u32)SWAPS) ui.swaps_taken = swaps_head - SWAPS;
    while (ui.swaps_taken != swaps_head) {
        u32 w = swaps[ui.swaps_taken & (SWAPS - 1u)];
        ++ui.swaps_taken;
        Sound &x = kit[slot][w >> 8 & 31u], &y = kit[slot][w & 31u];
        copy_sound(aside, x);
        copy_sound(x, y);
        copy_sound(y, aside);
        edited(slot, ms);
        say_note("swapped", ms);
    }
    if (swap_first) say_note("swap with", ms);
    if (ui.fresh && ms - ui.fresh_ms > 2500u) ui.fresh = 0;
    if (ui.fresh) say_note("clear?", ms);
    if (ui.note && ms - ui.note_ms >= (u32)NOTE_MS + FADE_MS) ui.note = 0;
    if (on_pads) { pads_input(slot, ms); on_pads = ui.mode == MODE_ADVANCED; }
    const u32 on_list = ui.mode == MODE_LIST;
    if (on_list && list.read == (u32)READ_DONE && is_new() && list.count && !layers_of(GRID)) { list.pick = list.count - 1u; pick_changed(); }
    // the knobs' clicks: a click makes a number's knob turn hundredths, shift or not, and the next one ends it; blue goes
    // to the other side, the morph with it, so that what is edited is what is heard (its hundredths begin with shift)
    for (u32 k = 0; k < (u32)KNOBS; ++k) {
        u32 n = clicked[k];
        if (n == ui.clicks_taken[k]) continue;
        ui.clicks_taken[k] = n;
        if (on_list) {                            // ochre: load, or keep the pads as a new one; grey: where a load goes; orange: listen, or stop
            if (k == 1u) {
                ui.asked = 0;
                if (is_new()) { if (layers_of(GRID)) store_pads(ms); }
                else if (!list.loaded) list_say("reading", ms);
                else if (is_wave(list.pick)) list_say("no po-32 data", ms);
                else if (!ui.onto) list_say(load_keys(slot, ms) ? "on the keys" : "empty", ms);
                else if (load_pads(ms)) { go(PAGE_PO32); mode_now = ui.mode; break; }
            }
            else if (k == 2u) ui.onto ^= 1u;
            else if (k == 3u) { u32 on = !listening; listen(on, ms); if (!on) list.loaded = 0; ui.asked = 0; }
            continue;
        }
        if (k == 0u && !(ui.hundredths & 1u)) {
            ui.side ^= 1u;
            s.morph = ui.side ? 65535 : 0;
            changed = 1;
        } else if (k == 0u) ui.hundredths &= ~1u;
        else if (on_pads) { if (k == 1u && ms - ui.press_ms[1] < 500u) { if (is_new() && list.read == (u32)READ_DONE) new_pads(ms); else load_pads(ms); } else if (k == 2u) try_pad(ms); }
        else {
            u32 p = knob_value(k, 0);
            if (p == (u32)P_MOD_MODE) {           // its words need no hundredths: the click is the ratio lock's, where there is a ratio
                if (third(*edited_value(s, p)) != 1) say_note("sine only", ms);
                else { ratio_lock ^= 1u; write_soon(4, ms); say_note(ratio_lock ? "ratio lock" : "lock off", ms); }
            }
            else if (p != (u32)NONE && words_of(p) < 0) ui.hundredths ^= 1u << k;
        }
    }
    // clicks with shift: the knob turns hundredths too, and goes on when shift is let go. A second one
    // with no turn between takes the decimals away, to the nearest whole.
    for (u32 k = 0; k < (u32)KNOBS; ++k) {
        u32 n = shift_clicked[k];
        u32 clicks = n - ui.shift_clicks_taken[k], bit = 1u << k;
        if (!clicks) continue;
        ui.shift_clicks_taken[k] = n;
        if (ui.mode == MODE_NAME || on_list || (ui.mode == MODE_PLAY && k == 0u) || (on_pads && k)) continue;
        u32 p = k ? knob_value(k, 1) : (u32)NONE;
        if (k && (p == (u32)NONE || words_of(p) >= 0)) continue;
        if (clicks == 1u && !(ui.clicked_once & bit)) { ui.hundredths |= bit; ui.clicked_once |= bit; continue; }
        ui.hundredths &= ~bit;
        ui.clicked_once &= ~bit;
        if (k && p == (u32)P_OSC_FREQ) { if (!pitch_to(s, udiv(count_of(*edited_value(s, p), 10000u) + 50u, 100u) * 100u)) say_note("rate limit", ms); }
        else if (k) whole(edited_value(s, p), range_of(p));
        else whole(&s.morph, 10000u);
        changed = 1;
    }
    // the turns, whole steps; the rest waits
    for (u32 sh = 0; sh < 2u; ++sh)
        for (u32 k = 0; k < (u32)KNOBS; ++k) {
            int pending = turned[sh][k] - ui.taken[sh][k];
            int steps = pending >= 0 ? pending >> 10 : -((-pending) >> 10);
            if (!steps) continue;
            ui.taken[sh][k] += steps * 1024;
            ui.clicked_once &= ~(1u << k);
            u32 fine = (ui.hundredths >> k) & 1u ? 2u : ui.mode == MODE_ADVANCED ? sh : 0u;   // with shift the play page has other values
            if (ui.mode == MODE_NAME) {           // blue the letter, ochre what it is; past the end, a new one after the last
                u32 len = len_of(ui.name), most = ENTRY_TYPED;
                if (k == 0u) {
                    int c = (int)ui.cursor + steps, top = (int)(len < most ? len : len - 1u);
                    ui.cursor = (u32)(c < 0 ? 0 : c > top ? top : c);
                } else if (k == 1u) {
                    if (ui.cursor >= len) { ui.name[len] = len ? ui.name[len - 1u] : ' '; ui.name[len + 1u] = 0; ui.cursor = len; }
                    int c = name_char(ui.name[ui.cursor]) + steps, count = (int)sizeof CHARS_OF_NAMES - 1;
                    while (c < 0) c += count;
                    while (c >= count) c -= count;
                    ui.name[ui.cursor] = CHARS_OF_NAMES[c];
                }
                continue;
            }
            if (on_list || (on_pads && k == 1u)) {                   // ochre: an entry of the list, a new one past the last
                if (on_list && k == 2u) ui.onto = steps > 0;
                if (k != 1u || list.read != (u32)READ_DONE || listening) continue;
                int c = (int)list.pick + steps, top = (int)(on_list && rows_of_list() ? rows_of_list() - 1u : list.count);
                u32 to = (u32)(c < 0 ? 0 : c > top ? top : c);
                if (to != list.pick) { list.pick = to; list_word[0] = 0; pick_changed(); }
                ui.asked = 0;
                ui.fresh = 0;
                if (ui.hold == k) ui.hold = 0;
                continue;
            }
            if (k == 0u && sh == 1u && ui.mode == MODE_PLAY) {    // the choke group: off, 1 to 4
                int c = (int)s.choke + steps;
                s.choke = (u16)(c < 0 ? 0 : c > CHOKES ? CHOKES : c);
                changed = 1;
                continue;
            }
            if (k == 0u) {                        // the morph; an end's third picks that end's side
                turn_count(&s.morph, 10000u, steps, fine);
                ui.side = side_of(s.morph, ui.side);
                changed = 1;
                continue;
            }
            if (on_pads) {                        // grey half a pad, orange the transfer's level
                int most = k == 2u ? 2 * PADS - 1 : 100, c = (int)(k == 2u ? ui.half : send_level) + steps;
                c = c < 0 ? 0 : c > most ? most : c;
                if (k == 2u) ui.half = (u32)c;
                else { send_level = c ? (u32)c : 1u; write_soon(2, ms); }
                if (ui.hold == k) ui.hold = 0;
                continue;
            }
            u32 p = knob_value(k, sh);
            if (p == (u32)NONE) continue;
            if (p == (u32)P_OSC_FREQ) turn_pitch(s, steps, fine, ms);
            else turn_value(s, p, steps, fine);
            changed = 1;
        }
    if (!shift) ui.clicked_once = 0;
    if (changed) edited(slot, ms);
}

static const u16 INK_COLOUR[INKS] = {COL_LIGHT, COL_OCHRE, COL_GREY, COL_ORANGE, COL_DARK2};
// An edit page's drawing, made again only when a value it shows changed
static void paint_art(void* c, u32 page, const u16* p, u16 pan) {
    static struct { u16 p[P_COUNT], pan; u32 page; } shown = {{0}, 0, PAGES};
    u32 same = shown.page == page && shown.pan == pan;
    for (u32 i = 0; i < (u32)P_COUNT && same; ++i) same = shown.p[i] == p[i];
    if (!same) {
        for (u32 i = 0; i < (u32)P_COUNT; ++i) shown.p[i] = p[i];
        shown.pan = pan;
        shown.page = page;
        draw_page(page, p, pan);
    }
    static const unsigned char ORDER[INKS] = {INK_DARK, INK_LIGHT, INK_GREY, INK_OCHRE, INK_ORANGE};
    for (u32 i = 0; i < (u32)INKS; ++i) {
        u32 k = ORDER[i];
        int top = art.top[k], tall = art.bottom[k] - top + 1;
        if (tall > 0) op1f_paint_mask(c, ART_X, ART_Y + top, ART_W, tall, art.ink[k][top], ART_W, INK_COLOUR[k]);
    }
}

// The morph: a ball on its way from A to B, where the last hit had it
static void paint_morph(void* c, u32 morph) {
    enum { X0 = 46, X1 = 109, Y = 20, BALL = 11 };
    static unsigned char ball[BALL][BALL];
    if (!ball[BALL / 2][BALL / 2])
        for (int y = 0; y < BALL; ++y)
            for (int x = 0; x < BALL; ++x) {
                int dx = x * 16 - 80, dy = y * 16 - 80, k = (80 + 8 - root((u32)(dx * dx + dy * dy))) * 16;
                ball[y][x] = (unsigned char)(k < 0 ? 0 : k > 255 ? 255 : k);
            }
    int x = X0 + (((int)morph * (X1 - X0) + 32768) >> 16);
    op1f_paint_box(c, X0, Y, X1 - X0 + 1, 1, COL_DARK);
    op1f_paint_box(c, X0, Y - 2, 1, 5, COL_DARK);
    op1f_paint_box(c, X1, Y - 2, 1, 5, COL_DARK);
    op1f_paint_mask(c, x - BALL / 2, Y - BALL / 2, BALL, BALL, ball[0], BALL, COL_BLUE);
}

// The wave in the box's tube: a sign of the sound, not its picture. Everything in it is made of a few sines, so that it
// has no corner anywhere, and it is drawn with a round pen in sixteenths of a pixel.
alignas(4) static unsigned char tube[TUBE_H][TUBE_W];
static void draw_tube(u32 phase, u32 wave, u32 pitch, u32 mix, u32 decay) {
    make_pen();
    for (u32 y = 0; y < (u32)TUBE_H; ++y) { u32* w = (u32*)tube[y]; for (u32 i = 0; i < (u32)TUBE_W / 4u; ++i) w[i] = 0; }
    const u32 step = 26843546u + pitch * 820u;    // a quarter of a pixel's: 1.2 turns across, 3.6 for the highest
    const int fall = (65535 - (int)decay) >> 11, m = (int)(mix >> 2);
    int high = 65536, px = 0, py = 0;
    for (u32 i = 0; i <= (u32)(TUBE_W - 4) * 4u; ++i) {
        u32 a = phase + i * step;
        int s1 = sine_q15(a), v;
        if (wave == 0u) v = s1;
        else if (wave == 1u) v = s1 - ((sine_q15(3u * a) * 7) >> 6);                  // leans to a triangle, its tips round
        else v = ((s1 + (sine_q15(2u * a) >> 1) + ((sine_q15(3u * a) * 5) >> 4)) * 11) >> 4;    // and to a saw
        int n = (sine_q15(phase + i * 64900000u) + sine_q15(0x31000000u - 2u * phase + i * 96200000u) + sine_q15(0x9b000000u + 3u * phase + i * 150000000u)) >> 1;
        v = ((v >> 2) * (16384 - m) + (n >> 2) * m) >> 14;                            // Q13
        v = (v * (high >> 6)) >> 10;
        if (i < 24u) v = (v * (int)i * 2731) >> 16;                                   // it begins on the middle line
        if ((i & 3u) == 3u) high -= (high >> 5) * fall >> 5;
        int x = 32 + (int)i * 4, y = TUBE_H * 8 - ((v * 104) >> 13);
        if (!i) { px = x; py = y; }
        int dy = y - py, far = dy < 0 ? -dy : dy, sh = far > 32 ? 3 : far > 16 ? 2 : far > 8 ? 1 : 0;
        for (int k = 1; k <= 1 << sh; ++k) {
            int qx = px + (((x - px) * k) >> sh), qy = py + ((dy * k) >> sh);
            for (int j = (qy >> 4) - 1; j <= (qy >> 4) + 1; ++j) {
                if (j < 0 || j >= TUBE_H) continue;
                for (int l = (qx >> 4) - 1; l <= (qx >> 4) + 1; ++l) {
                    if (l < 0 || l >= TUBE_W) continue;
                    int ex = l * 16 + 8 - qx, ey = j * 16 + 8 - qy;
                    u32 d = (u32)(ex * ex + ey * ey) >> 2;
                    if (d < 128u && pen[d] > tube[j][l]) tube[j][l] = pen[d];
                }
            }
        }
        px = x;
        py = y;
    }
}

static void paint_play(void* c, u32 slot, const Sound& s) {
    u16 p[P_COUNT];                               // as it is heard: between A and B
    for (u32 i = 0; i < (u32)P_COUNT; ++i) p[i] = (u16)((int)s.a[i] + ((((int)s.b[i] - (int)s.a[i]) * (int)(s.morph >> 2)) >> 14));
    for (u32 i = 0; i < (u32)P_COUNT && s.morph == 65535; ++i) p[i] = s.b[i];
    // how loud each of the 24 sounds is, falling off softly
    for (u32 v = 0; v < (u32)VOICES; ++v) {
        u32 k = voice_key[v];
        if (!(k & 0x10000u) || ((k >> 8) & 255u) != slot) continue;
        u32 n = k & 255u;
        int l = voice_level[v];
        if (n < (u32)SOUNDS && l > ui.shown_level[n]) ui.shown_level[n] = l;
    }
    u32 sel = ui.sel[slot] < (u32)SOUNDS ? ui.sel[slot] : 0u;
    // a hit: its thing jumps, for a tenth of a second at least, and stays while the sound is heard; hit again while it is
    // there, it goes back for two frames first. Once back it waits for the next hit: a low sound's level swings as it rings.
    static struct { u32 seen[SOUNDS], slot, lit, wave, out, beat, still, quiet, any, phase, pose, chance; unsigned char held[SOUNDS], back[SOUNDS], apart[SOUNDS], low[SOUNDS]; } r;
    u32 lit = 0, keys = 0, hits = 0;                // the things up, the box's keys lit
    r.chance = r.chance * 1664525u + 1013904223u;   // goes on every frame, so when a hit comes decides
    for (u32 n = 0; n < (u32)SOUNDS; ++n) {
        u32 serial = newest[slot][n];
        if (serial != r.seen[n]) {
            r.seen[n] = serial;
            if (r.any && r.slot == slot) {
                ++hits;
                r.back[n] = (r.lit >> n) & 1u ? 2 : 0;
                r.held[n] = 8;
                r.low[n] = 1;
                if ((ROOM_LOW >> n) & 1u) {
                    r.out = r.out ? WAVE_LONG + 2 : WAVE_LONG;      // struck again while they stand: gone for two frames first
                    r.pose = next_pose(r.pose, r.chance);
                }
                // another sound that has the same thing up lets it go back too
                for (u32 m = 0; m < (u32)SOUNDS; ++m) if (m != n && ((r.lit >> m) & 1u) && ROOM_HIT[m].up < R_PARTS && ROOM_HIT[m].up == ROOM_HIT[n].up) { r.apart[m] = m < n ? 1 : 2; r.back[n] = 2; }
            }
        }
        if (r.back[n]) { --r.back[n]; continue; }
        if (r.held[n]) --r.held[n];
        if (r.low[n]) r.low[n] = ui.shown_level[n] > 2000 ? 1 : r.low[n] < 6u ? (unsigned char)(r.low[n] + 1u) : 0;
        if (r.held[n] || r.low[n]) { keys |= 1u << n; if (!r.apart[n]) lit |= 1u << n; }
        if (r.apart[n]) --r.apart[n];
    }
    u32 lines = r.out && r.out <= (u32)WAVE_LONG;
    if (r.out) --r.out;
    u32 beat = r.beat + (hits ? 1u : 0u);
    r.quiet = hits || keys ? 0u : r.quiet < 40u ? r.quiet + 1u : 40u;
    u32 still = r.quiet >= 40u || !beat;
    if (!r.any || lit != r.lit || lines != r.wave || beat != r.beat || still != r.still) draw_room(lit, lines, beat, still, r.pose);
    r.any = 1; r.slot = slot; r.lit = lit; r.wave = lines; r.beat = beat; r.still = still;
    op1f_paint_block(c, 0, 0, ROOM_W, ROOM_H, room[0], ROOM_W, 0);
    // the box's four knobs stand as the page's do
    for (int k = 0; k < 4; ++k) {
        static const u16 KNOB[4] = {COL_BLUE, COL_OCHRE, COL_GREY, COL_ORANGE};
        u32 q = k ? PLAY_P[0][k - 1] : 0u, v = k ? q < (u32)P_COUNT ? p[q] : (u32)s.pan[ui.side] : (u32)s.morph;
        const LcdPart& a = LCD_PART[R_KNOB];
        const LcdPart& b = LCD_PART[R_POINT_0 + ((v * 10u + 32767u) >> 16)];
        op1f_paint_mask(c, KNOB_X + k * 21 + a.x, KNOB_Y + a.y, a.w, a.h, LCD_MASK + a.at, a.w, KNOB[k]);
        op1f_paint_mask(c, KNOB_X + k * 21 + b.x, KNOB_Y + b.y, b.w, b.h, LCD_MASK + b.at, b.w, (u16)0);
    }
    // its keys: a sound each
    for (int n = 0; n < SOUNDS; ++n)
        op1f_paint_box(c, KEYS_X + (n < 12 ? n : n - 12) * 12, KEYS_Y + (n < 12 ? 0 : 7), 8, 5, (keys >> n) & 1u ? COL_ORANGE : (u32)n == sel ? COL_BLUE : COL_DARK);
    // its tube: the sound's wave with its noise, falling off as the sound does; it runs while the sound does
    u32 on = (keys >> sel) & 1u;
    if (on) r.phase += 1u << 27;
    draw_tube(r.phase, third(p[P_OSC_WAVE]), p[P_OSC_FREQ], p[P_MIX], p[P_OSC_DCY]);
    op1f_paint_mask(c, TUBE_X, TUBE_Y, TUBE_W, TUBE_H, tube[0], TUBE_W, on ? COL_ORANGE : COL_LIGHT);
    for (u32 n = 0; n < (u32)SOUNDS; ++n) { int l = ui.shown_level[n]; l -= (l >> 3) + 64; ui.shown_level[n] = l > 0 ? l : 0; }
}

// The PO-32 page's sixteen pads in its own four by four, a line between the columns that cut each other off there. A
// pad's left half is its A, its right half its B; the half picked has an arc beside it.
enum { PAD = 40, PAD_X = 171, PAD_Y = 31, PAD_DX = 46, PAD_DY = 43 };
static void paint_pads(void* c, int left_x, u32 on, u32 picked) {
    static unsigned char left[PAD][PAD], right[PAD][PAD], rim[PAD][PAD], ring[2][PAD][PAD];
    static u32 made;
    if (!made) {
        made = 1;
        for (int y = 0; y < PAD; ++y)
            for (int x = 0; x < PAD; ++x) {
                int dx = x * 16 + 8 - PAD * 8, dy = y * 16 + 8 - PAD * 8, d = root((u32)(dx * dx + dy * dy));
                #define COVER(v) (unsigned char)((v) < 0 ? 0 : (v) > 255 ? 255 : (v))
                int in = (15 * 16 + 8 - d) * 16, half = (dx < 0 ? -dx : dx) * 16 - 128;
                int full = in < half ? in : half;
                left[y][x] = dx < 0 ? COVER(full) : 0;
                right[y][x] = dx > 0 ? COVER(full) : 0;
                int r = d - 14 * 16 - 4; r = r < 0 ? -r : r;
                rim[y][x] = COVER((18 - r) * 16);
                r = d - 18 * 16 - 8; r = r < 0 ? -r : r;
                r = (24 - r) * 16;
                int apart = (dx < 0 ? -dx : dx) * 16 - 256;    // the two halves stand a little apart
                if (apart < r) r = apart;
                ring[0][y][x] = dx < 0 ? COVER(r) : 0;
                ring[1][y][x] = dx > 0 ? COVER(r) : 0;
            }
    }
    for (int i = 0; i < 3; ++i) op1f_paint_box(c, left_x + PAD_DX / 2 + i * PAD_DX, 12, 1, PAD_DY * 3 + 38, COL_DARK);
    for (u32 n = 0; n < (u32)PADS; ++n) {
        int x = left_x + (int)(n & 3u) * PAD_DX - PAD / 2, y = PAD_Y + (int)(n >> 2) * PAD_DY - PAD / 2;
        u32 a = (on >> n) & 1u, b = (on >> (n + 16u)) & 1u;
        if (!a || !b) op1f_paint_mask(c, x, y, PAD, PAD, rim[0], PAD, COL_DARK);
        if (a) op1f_paint_mask(c, x, y, PAD, PAD, left[0], PAD, COL_LIGHT);
        if (b) op1f_paint_mask(c, x, y, PAD, PAD, right[0], PAD, COL_LIGHT);
        if (picked && n == ui.half >> 1) {
            u32 h = ui.half & 1u;
            if (!(h ? b : a)) op1f_paint_mask(c, x, y, PAD, PAD, h ? right[0] : left[0], PAD, COL_DARK2);
            op1f_paint_mask(c, x, y, PAD, PAD, ring[h][0], PAD, COL_BLUE);
        }
    }
}
// A bar along the foot of the PO-32 page: a hold on its way, or the transfer
static u32 bar_now(u32* done, u32* colour) {      // 0 none, 1 store, 2 send, 3 sending; `done` of 256
    if (send_state != (u32)SEND_IDLE) {
        u32 b = send_blocks;
        *colour = COL_ORANGE;
        *done = b >= send_all ? 256u : udiv(b * 256u, send_all);
        return 3;
    }
    u32 held = ui.hold ? ui.now_ms - ui.press_ms[ui.hold] : 0u;
    if (held < 250u || ui.hold == (u32)HOLD_T4) return 0;      // a click shows none, and T4's is on its pill
    *colour = ui.hold == 1u ? COL_OCHRE : COL_ORANGE;
    *done = udiv(held * 256u, HOLD_MS);
    if (*done > 256u) *done = 256u;
    return ui.hold == 1u ? 1u : 2u;
}

// What T1 to T4 do, on the unit's own pills: a word, or an arrow (T2 to the page before, T3 to the one after)
static u32 shapes_up;
static void pill(u32 t, const char* word) {
    shapes_up |= 1u << (SH_PL1 + t);
    if (word) set(t == 0u ? F_T1 : t == 1u ? F_T2 : t == 2u ? F_T3 : F_T4, word);
    else shapes_up |= 1u << (t == 1u ? SH_AR2 : SH_AR3);
}
// T4 held down for what takes HOLD_MS: its pill turns red from the left, the word on it stays
static void fill_pill(void* c, u32 held) {
    enum { X = 404, Y = 199, W = 76, H = 22, WHITE = 41 };                 // the pill's grey, its green of 63
    static u16 px[W * H], red[WHITE + 1];
    if (!red[WHITE]) for (u32 i = 0; i <= (u32)WHITE; ++i)
        red[i] = (u16)(udiv((COL_ORANGE >> 11) * i, WHITE) << 11 | udiv((COL_ORANGE >> 5 & 63u) * i, WHITE) << 5 | udiv((COL_ORANGE & 31u) * i, WHITE));
    int w = (int)udiv((held > (u32)HOLD_MS ? (u32)HOLD_MS : held) * W, HOLD_MS);
    if (w <= 0 || !op1f_paint_copy(c, X, Y, w, H, px, W)) return;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < w; ++x) { u32 g = px[y * W + x] >> 5 & 63u; px[y * W + x] = red[g > (u32)WHITE ? (u32)WHITE : g]; }
    op1f_paint_block(c, X, Y, w, H, px, W, -1);
}
// A message going: what the page's picture holds there made darker, `level` 256 as it is, 0 black
static void fade_box(void* c, int x, int y, int w, int h, u32 level) {
    enum { WIDE = 210, ROWS_AT_ONCE = 6 };
    static u16 px[WIDE * ROWS_AT_ONCE];
    if (level >= 256u) return;
    for (int from = 0; from < h; from += ROWS_AT_ONCE) {
        int tall = h - from < ROWS_AT_ONCE ? h - from : (int)ROWS_AT_ONCE;
        if (!op1f_paint_copy(c, x, y + from, w, tall, px, WIDE)) return;
        for (int r = 0; r < tall; ++r)
            for (int i = 0; i < w; ++i) {
                u32 v = px[r * WIDE + i];
                if (v) px[r * WIDE + i] = (u16)(((v >> 11) * level >> 8) << 11 | ((v >> 5 & 63u) * level >> 8) << 5 | ((v & 31u) * level >> 8));
            }
        op1f_paint_block(c, x, y + from, w, tall, px, WIDE, -1);
    }
}
static u32 fade_level(u32 since, u32 stands) {
    u32 age = ui.now_ms - since;
    if (age >> 31 || age <= stands) return 256u;
    return age >= stands + FADE_MS ? 0u : 256u - udiv((age - stands) * 256u, FADE_MS);
}
static void put_part(void* part, int x, int y, int wide) {   // a part of the page's moved, one of a pixel stretched
    static int m[9] = {1024, 0, 0, 0, 1024, 0, 0, 0, 1024};
    m[0] = 1024 * wide; m[6] = 1024 * x; m[7] = 1024 * y;
    if (part) op1f_move(part, m);
}
enum { ROWS = 7, ROW_TALL = 22 };

static void say_page(char* t) { u32 at = put_num(t, 0, (int)ui.page + 1); t[at++] = '/'; put_num(t, at, PAGES); set(F_TC, t); }

static void dress(void* c, u32 slot, u32 how, u32 shift) {
    u32 sel = ui.sel[slot] < (u32)SOUNDS ? ui.sel[slot] : 0u;
    Sound& s = kit[slot][sel];
    for (u32 f = 0; f < (u32)F_COUNT; ++f) ui.want[f][0] = 0;
    shapes_up = 0;
    const u32 naming = ui.mode == MODE_NAME, view = naming ? (u32)MODE_LIST : ui.mode;
    const u32 choking = view == MODE_PLAY && shift;                 // blue turns the choke group, shown where the morph was
    char t[28];
    // top right: in red what a key just did, in blue the morph's number while its knob turns hundredths (the rail shows it otherwise)
    if (how & (u32)OP1F_SHOWN_OFF) copy(t, "switched off", 28);
    else if (ui.note) copy(t, ui.note, 28);
    else if ((ui.hundredths & 1u) && !choking) {
        copy(t, "morph ", 28);
        put_dec(t, 6, (int)count_of(s.morph, 10000u), ui.hundredths & 1u);
    } else t[0] = 0;
    if (view != (u32)MODE_LIST) {
        u32 red = ui.note && !(how & (u32)OP1F_SHOWN_OFF);
        set(view == MODE_PLAY ? red ? F_MNR : F_MNT : red ? F_AMR : F_AMO, t);
        if (choking) {
            copy(t, s.choke ? "choke " : "choke off", 28);
            if (s.choke) put_num(t, 6, (int)s.choke);
            set(F_MCK, t);
        } else {
            set(ui.side ? F_MAD : F_MA, "a");     // the side being edited is the light one
            set(ui.side ? F_MB : F_MBD, "b");
        }
    }
    const u16* vals = ui.side ? s.b : s.a;
    int name_x = 20, name_y = 12;                 // where a name being made stands
    if (view == MODE_PLAY) {
        static const u32 NF[3] = {F_A1N, F_A2N, F_A3N}, VF[3] = {F_A1V, F_A2V, F_A3V};
        for (u32 k = 0; k < 3u; ++k) {
            set(NF[k], PLAY_LABEL[shift][k]);
            say(t, PLAY_P[shift][k], vals[PLAY_P[shift][k]], (ui.hundredths >> (k + 1u)) & 1u);
            set(VF[k], t);
        }
        pill(0, "edit");
    } else if (view == MODE_ADVANCED) {
        const PageDef& pd = PAGE[ui.page];
        set(F_APG, pd.name);
        static const u32 NF[3] = {F_A1N, F_A2N, F_A3N}, VF[3] = {F_A1V, F_A2V, F_A3V};
        u32 what = 0;
        if (ui.page == (u32)PAGE_PO32) {
            u32 done = 0, colour = COL_ORANGE;
            what = bar_now(&done, &colour);
            set(F_G1N, "layout");
            if (is_new()) copy(t, list.read == (u32)READ_DONE ? "+ new" : "", 28);
            else bare(t, list.name[list.pick], ENTRY_TYPED);
            set(F_G1V, t);
            copy(t, "pad ", 28); u32 to = put_num(t, 4, (int)(ui.half >> 1) + 1); t[to] = ' '; t[to + 1u] = ui.half & 1u ? 'b' : 'a'; t[to + 2u] = 0;
            set(F_G2N, t);
            const Layer& y = grid_layout().pad[ui.half >> 1][ui.half & 1u];
            copy(t, !y.used ? "empty" : from_key(y) ? y.name : "filled", 16);
            set(F_G2A, t);
            set(F_G3N, "send");
            copy(t, "level ", 28); put_num(t, 6, (int)send_level);
            set(F_G3V, t);
            if (what) {
                set(F_GB, what == 1u ? "storing" : what == 2u ? "send" : "sending");
                op1f_paint_box(c, 180, 206, 280, 2, COL_DARK2);
                op1f_paint_box(c, 180, 204, (int)(done * 280u >> 8), 6, colour);
            }
        } else {
            for (u32 k = 0; k < 3u; ++k) {
                if (pd.p[k] == NONE) continue;
                set(NF[k], pd.p[k] == P_MOD_RATE && ratio_lock && third(vals[P_MOD_MODE]) == 1 ? "rate lock" : pd.label[k]);
                say(t, pd.p[k], pd.p[k] == P_PAN ? s.pan[ui.side] : vals[pd.p[k]], (ui.hundredths >> (k + 1u)) & 1u);
                set(VF[k], t);
            }
        }
        if (!what) {
            pill(0, "exit");
            pill(1, 0);
            say_page(t);
            pill(2, 0);
            if (ui.page == (u32)PAGE_PO32) pill(3, shift || ui.hold == (u32)HOLD_T4 ? "clear" : "store");
        }
    } else {                                      // the list, in the look of the unit's list of tapes
        shapes_up |= 1u << SH_LHB;
        set(F_LH, "dumps");
        const u32 keeps = is_new() && layers_of(GRID);     // + new: what is on the pads, to be kept
        if (keeps || (!is_new() && !is_wave(list.pick))) { set(F_L1N, keeps ? "store" : "load"); set(F_L1V, keeps ? "layout" : "click"); }
        if (!is_new()) { set(F_L2N, "onto"); set(F_L2V, ui.onto ? "the pads" : "the keys"); }
        set(F_L3N, "receive");
        if (listening && live.got) { copy(t, "heard ", 28); put_num(t, 6, (int)bits_of(live.got)); }
        else copy(t, listening ? "waiting" : "click", 28);
        set(F_L3V, t);
        u32 rows = rows_of_list(), first = 0;
        if (rows > (u32)ROWS && list.pick > 3u) first = list.pick - 3u > rows - ROWS ? rows - ROWS : list.pick - 3u;
        for (u32 i = 0; i < (u32)ROWS && first + i < rows && list.read == (u32)READ_DONE; ++i) {
            u32 n = first + i;
            if (n < list.count) bare(t, list.name[n], ENTRY_TYPED); else copy(t, "+ new", 28);
            if (n != list.pick) { set(F_R0 + i, t); continue; }
            set(F_RS, naming ? ui.name : t);
            name_x = 297;
            name_y = 42 + (int)i * ROW_TALL;
            if (!naming) { shapes_up |= 1u << SH_LRB; put_part(ui.shape[SH_LRB], 0, (int)i * ROW_TALL, 1); }
        }
        if (rows > (u32)ROWS) {                   // how far down it is
            int tall = (int)udiv(150u * ROWS, rows);
            op1f_paint_box(c, 284, 42, 1, 150, COL_DARK2);
            op1f_paint_box(c, 284, 42 + (int)udiv((u32)(150 - tall) * first, rows - ROWS), 1, tall, COL_BLUE);
        }
        if (ui.asked) set(F_LW, "delete it?");
        else if (ui.now_ms - list_word_ms < (u32)WORD_MS + FADE_MS || tape.on) set(F_LW, list_word);
        if (naming) {}
        else if (ui.asked) { pill(2, "cancel"); pill(3, "delete"); }
        else {
            pill(0, "exit");
            pill(1, 0);
            say_page(t);
            pill(2, 0);
            if (!is_new() && (shift || !is_wave(list.pick))) pill(3, shift ? "delete" : "name");
        }
    }
    if (naming) {
        shapes_up |= 1u << SH_NL1 | 1u << SH_NL2 | 1u << SH_NL4;      // in the knobs' colours, as the unit's own
        set(F_N1, "ok"); set(F_N2, "next"); pill(2, "cancel"); set(F_N4, "delete");
        copy(t, ui.name, 28);
        u32 end = ui.cursor >= len_of(ui.name);
        t[ui.cursor] = 'a';
        t[ui.cursor + 1u] = 0;
        set(F_NMZ, t);
        set(F_NMY, "a");
        t[0] = end || ui.name[ui.cursor] == ' ' ? 0 : ui.name[ui.cursor];
        t[1] = 0;
        set(F_NML, t);
    }
    for (u32 f = 0; f < (u32)F_COUNT; ++f)
        op1f_text_set(ui.doc, F_ID[f], ui.want[f], f == (u32)F_G1V ? 131 : f == (u32)F_G2A ? 126 : f >= (u32)F_R0 && f <= (u32)F_RS ? 176 : 0, F_ALIGN[f]);
    for (u32 i = 0; i < 3u; ++i) {                // the twins that only measure
        if (!ui.measure[i]) ui.measure[i] = op1f_text_node(ui.doc, F_ID[F_NMZ + i]);
        if (ui.measure[i]) op1f_show(ui.measure[i], 0);
    }
    if (view == (u32)MODE_LIST) {                 // the picked row's text goes to its row
        static void* row;
        if (!row) row = op1f_text_node(ui.doc, "rs");
        put_part(row, 0, name_x == 297 ? name_y - 42 : 0, 1);
    }
    if (naming && (ui.now_ms & 511u) < 340u) {    // the box behind the letter, on and off as the unit's
        int w = op1f_text_width(ui.doc, "nmz"), a = op1f_text_width(ui.doc, "nmy"), l = op1f_text_width(ui.doc, "nml");
        u32 end = ui.cursor >= len_of(ui.name);
        shapes_up |= 1u << SH_CUR;
        put_part(ui.shape[SH_CUR], name_x + (w > a ? w - a : 0) - 2, name_y - 3, end ? 4 : ui.name[ui.cursor] == ' ' ? 12 : (l > 0 ? l : 0) + 5);
    }
    static const char SHAPE_ID[SHAPES][4] = {"pl1", "pl2", "pl3", "pl4", "ar2", "ar3", "lhb", "lrb", "cur", "nl1", "nl2", "nl4"};
    for (u32 k = 0; k < (u32)SHAPES; ++k) {
        if (!ui.shape[k]) { ui.shape[k] = op1f_node(ui.doc, SHAPE_ID[k]); ui.shape_on |= 1u << k; }
        if (ui.shape[k] && ((shapes_up ^ ui.shape_on) >> k & 1u)) op1f_show(ui.shape[k], (int)(shapes_up >> k & 1u));
    }
    ui.shape_on = shapes_up;
    // A text set above is in the picture from the next frame on: one that has just gone or changed still stands in this
    // one, and is painted over
    static const char* note_drawn;
    static u32 word_drawn;
    if (view != (u32)MODE_LIST)
        fade_box(c, 254, view == MODE_PLAY ? 10 : 30, 208, 20, note_drawn && note_drawn != ui.note ? 0u : ui.note ? fade_level(ui.note_ms, NOTE_MS) : 256u);
    else {
        u32 word = ui.want[F_LW][0] != 0;
        fade_box(c, 10, 182, 200, 14, word_drawn && !word ? 0u : word && !ui.asked && !tape.on ? fade_level(list_word_ms, WORD_MS) : 256u);
        word_drawn = word;
    }
    note_drawn = view != (u32)MODE_LIST ? ui.note : 0;
    if (view != (u32)MODE_LIST && !choking) {
        // where the sound's last hit had it, while the value is being moved at all
        u32 last = morph_heard[slot];
        int heard = (last & 0x1ffu) == (0x100u | sel) ? (int)last >> 16 : 0;
        paint_morph(c, moved_by(s.morph, heard));
    }
    if (view == MODE_PLAY) paint_play(c, slot, s);
    else if (view == (u32)MODE_LIST) paint_pads(c, 32, is_new() && !listening ? layers_of(GRID) : list_layers(), 0);
    else if (ui.page == (u32)PAGE_PO32) {
        paint_pads(c, PAD_X, layers_of(GRID), 1);
        if (ui.hold == (u32)HOLD_T4) fill_pill(c, ui.now_ms - ui.press_ms[HOLD_T4]);
    }
    else paint_art(c, ui.page, vals, s.pan[ui.side]);
}

extern "C" void oz32_page_frame(const Op1fFrame* now) OP1F_NAMED("oz32_page_frame");
extern "C" void oz32_page_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    static u32 started;
    if (!started) {                               // every slot a factory kit, until its own is read
        started = 1;
        for (u32 slot = 0; slot < (u32)SLOTS; ++slot) factory(slot, 0);
        // the self-test: the unit's fractional product (32oz_dsp.h's mulhi) held to the computer's form
        u32 r = 0x2545f491u;
        int worst = 0;
        for (u32 i = 0; i < 4000u; ++i) {
            r ^= r << 13; r ^= r >> 17; r ^= r << 5;
            int a = (int)r;
            r ^= r << 13; r ^= r >> 17; r ^= r << 5;
            int b = (int)r >> (i & 15u);
            int d = mulhi(a, b) - mulhi_c(a, b);
            if (d < 0) d = -d;
            if (d > worst) worst = d;
        }
        op1f_log(worst <= 2 ? 3 : 1, "../src/main/32oz.cpp", 1, "32oz: self-test of the product: 4000 pairs, the most apart %d (2 or less is right)", worst);
        load_mask = load_mask | 0xffu;
    }
    static u32 renewed;
    if (!renewed && !now->disk) { renewed = 1; renew::kits(); }
    for (u32 i = 0; i < (u32)SLOTS; ++i) {        // the values put back to rest, once keep has read what they stand for
        static u32 away[SLOTS];
        int at = 0;
        if (((load_mask >> i) & 1u) || op1f_param_get(&op1f_card_32oz, ASK_ENGINE, i, 0, &at) != 0) { rests[i] = away[i] = 0; continue; }
        u32 off = 0;
        for (u32 k = 0; k < (u32)VALUES; ++k)
            if (op1f_param_get(&op1f_card_32oz, ASK_ENGINE, i, k, &at) == 0 && (at > 1 || at < -1)) off |= 1u << k;
        if (!off) { away[i] = 0; if (rests[i] < 3u) rests[i] = rests[i] + 1u; continue; }
        rests[i] = 0;
        if (++away[i] < 8u) continue;             // a sound just loaded: its call to read it comes first
        for (u32 k = 0; k < (u32)VALUES; ++k) if ((off >> k) & 1u) op1f_param_set(&op1f_card_32oz, ASK_ENGINE, i, k, 0);
    }
    keep(now->ms);
    files(now->ms, now->disk);
    if (!now->disk) { take_heard(now->ms); if (ui.mode == MODE_LIST || ui.mode == MODE_NAME || ui.page == (u32)PAGE_PO32) peek(now->ms); }
    if (send_seen && send_state == (u32)SEND_IDLE) {
        send_seen = 0;
        say_note(send_blocks + 8u >= send_all ? "sent" : "stopped", now->ms);
        op1f_log(3, "../src/main/32oz.cpp", 1, "32oz: transfer of %u bytes, %u of %u blocks", send_length, send_blocks, send_all);
    }
    for (u32 i = 0; i < (u32)PENDING; ++i) {      // a press no note followed within 300 ms is dropped
        u32 p = pending[i];
        if (p != pending_seen[i]) { pending_seen[i] = p; pending_ms[i] = now->ms; }
        else if (p && now->ms - pending_ms[i] > 300u) { pending[i] = 0; pending_seen[i] = 0; }
    }
    if (!ui.doc) {
        ui.doc = op1f_picture(&op1f_card_32oz, "32oz-page.svg");
        if (!ui.doc && !ui.said_stand) { ui.said_stand = 1; op1f_log(2, "../src/main/32oz.cpp", 1, "32oz: its page's picture was not made"); }
    }
    if (ui.doc && !ui.stood) {
        if (op1f_page_stand_in(&op1f_card_32oz, ASK_ENGINE, ui.doc)) ui.stood = 1;
        else if (!ui.said_stand) {
            ui.said_stand = 1;
            op1f_log(2, "../src/main/32oz.cpp", 1, "32oz: the base did not take its page; T1 shows the base's blank page");
        }
    }
    u32 how = shown_how, slot = shown_where & 7u;
    // a key played picks its sound for editing (a sequence playing does not)
    u32 hit = hit_word;
    if ((hit >> 16) != ui.hit_taken) {
        ui.hit_taken = hit >> 16;
        static int logged;
        if (logged < 3) { ++logged; op1f_log(3, "../src/main/32oz.cpp", 1, "32oz: a hit of note %d (step %u), sound %u of synth %u", last_note, last_step, hit & 255u, ((hit >> 8) & 7u) + 1u); }
        if ((hit & 0x8000u) && ui.mode != MODE_NAME) {
            u32 old = ui.sel[(hit >> 8) & 7u];
            ui.sel[(hit >> 8) & 7u] = hit & 255u;
            if (old != (hit & 255u)) {            // the side edited follows the new sound's morph, as on gin
                ui.side = side_of(kit[(hit >> 8) & 7u][hit & 255u].morph, ui.side);
            }
        }
    }
#if OZ32_HITLOG
    while (hl_said != hl_head) {
        u32 i = hl_said & 63u, w = hl_what[i];
        if (w & 0x800000u) op1f_log(3, "../src/main/32oz.cpp", 3, "32oz:   v%u block %u note_q16 %d", w >> 24, (w >> 8) & 255u, note_q16(hl_step[i]));
        else if (w & 0x400000u) op1f_log(3, "../src/main/32oz.cpp", 4, "32oz: begin v%u note_q16 %d", w >> 24, note_q16(hl_step[i]));
        else op1f_log(3, "../src/main/32oz.cpp", 2, "32oz: hit v%u end_q16 %d sound %u pressed %u oct %d", w >> 24, (int)hl_step[i], w & 255u, (w >> 16) & 1u, (int)(signed char)((w >> 8) & 255u));
        ++hl_said;
    }
#endif
    if (!(how & (u32)OP1F_SHOWN_UP)) { mode_now = ui.mode; pads_up = 0; ui.hold = 0; return; }
    ui.now_ms = now->ms;
    take_input(slot, now->ms, now->shift ? 1u : 0u);
    if (now->page != &op1f_card_32oz || now->canvas == 0 || !ui.doc) return;
    dress(now->canvas, slot, how, now->shift ? 1u : 0u);
}
