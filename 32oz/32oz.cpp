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
// picks the other one, and turning the morph to a third of its travel from an end picks that end's. T1 again opens the
// advanced pages, nine of them, T2 and T3 the one before and after: tone, tone envelope, pitch mod, noise filter,
// noise envelope, mix and level, eq, velocity, load kit. Ochre, grey and orange edit the values their colours label there;
// blue still morphs; T1 goes back to the play page. On load kit (the ninth), ochre picks a factory kit and its click loads it into the synth sound, all 24 sounds. With shift,
// blue on the play page is the sound's choke group (off, 1 to 4): a hit fades out (5.8 ms) the last hit of every
// other sound of its group. T4 names the sound: blue moves the cursor, ochre picks the letter, orange makes room (up) or takes the
// letter away (down), T1 keeps the name, T4 leaves it as it was.
//
// A kit is kept with its synth sound under the keys 32oz_a, 32oz_b, 32oz_c (eight sounds each) and 32oz_n (the
// names): saved with the sound when the unit saves it. A sound that keeps no kit plays the factory kit its one value
// `kit` names (the eight sounds of the folder set it).
#include "build_r6e_card.h"
#include "32oz_dsp.h"
#include "32oz_kits.h"
#include "32oz_face.h"

typedef unsigned int u32;
typedef unsigned short u16;

extern "C" const Op1fCard op1f_card_32oz OP1F_NAMED("op1f_card_32oz");

enum { ASK_ENGINE = 0, FRAME_LEVEL_4 = 40, BLOCK_LEVEL_9 = 52, FRAMES = 128, SLOTS = 8, SOUNDS = 24, VOICES = 6,
       NAME_MOST = 23, MORPH_TOP = 4095, VOICE_BYTES = 512, FIRST_NOTE = 53 };     // 53: the lowest F, at octave 0
enum { KEY_T1 = 6, KEY_SHIFT = 38, KEY_CLICK0 = 54, KNOBS = 4 };
// The keyboard's keys by the firmware's numbers, from the lowest F to the highest E: the sound each one plays.
static const unsigned char PIANO[24] = {39, 13, 40, 14, 41, 15, 42, 28, 32, 29, 22, 30, 31, 23, 48, 24, 49, 25, 50, 51, 26, 52, 27, 53};
static const u32 PIANO_LO = 0xffc0e000u, PIANO_HI = 0x003f0781u;   // the keyboard's 24 keys, by the firmware's numbers
enum { MODE_PLAY = 0, MODE_ADVANCED = 1, MODE_NAME = 2 };
enum { PAGES = 9, PAGE_ABOUT = 8 };

// ---------------------------------------------------------------- the kits

enum { CHOKES = 4 };                             // choke groups 1 to 4; 0 is off
struct Sound { u16 a[P_COUNT], b[P_COUNT]; u16 morph, choke; char name[NAME_MOST + 1]; };
static Sound kit[SLOTS][SOUNDS];                  // written by the frame function, read by `render` at a hit

static void factory(u32 slot, u32 which) {
    if (which >= (u32)OZ32_KITS) which = 0;
    for (u32 s = 0; s < (u32)SOUNDS; ++s) {
        Sound& d = kit[slot][s];
        for (u32 i = 0; i < (u32)P_COUNT; ++i) {
            u32 a = OZ32_KIT[which][s][0][i], b = OZ32_KIT[which][s][1][i];
            d.a[i] = (u16)((a << 4) | (a >> 4));     // 0 .. 255 to 0 .. 4095
            d.b[i] = (u16)((b << 4) | (b >> 4));
        }
        d.morph = 0;
        d.choke = OZ32_CHOKE[s];
        u32 n = 0;
        while (OZ32_SOUND_NAMES[s][n] && n < (u32)NAME_MOST) { d.name[n] = OZ32_SOUND_NAMES[s][n]; ++n; }
        d.name[n] = 0;
    }
}

// A sound's values at its morph: A to B by a straight line. 4095 is B itself.
static void patch_of(const Sound* s, Oz32Patch* p) {
    int m = s->morph;
    m += m >> 11;                                 // 0 .. 4096
    for (u32 i = 0; i < (u32)P_COUNT; ++i) {
        int a = s->a[i], b = s->b[i];
        p->p[i] = (u16)(a + (((b - a) * m) >> 12));
    }
}

// ---------------------------------------------------------------- the engine: on the audio thread

#define OZ32_HITLOG 0                            // 1: every hit's pitch and sound on the log (for finding faults)

struct Voice {
    Oz32Voice t;
    u32 serial;                                   // this hit's number, to know a newer hit of the same sound
    u32 slot, sound;
    // The unit glides every note into its pitch, even with no portamento: a note's first block can be more than a
    // semitone short. A hit waits one block, and its sound is picked from where the glide goes.
    u32 waiting;                                  // 1 between a note's first block and its second
    u32 known;                                    // 1 once the voice has had a pitch
    int prev;                                     // the voice's pitch at its last block, Q16 semitones
    int from, first;                              // a waiting hit's: the pitch before the note, its first block's
    u32 from_known, wait_slot;
    int wait_velocity;
    u32 choke;                                    // the hit's choke group, 0 for none
    int fade, fade_step;                          // fading out: the gain now (Q15) and its fall a frame; 0: not
#if OZ32_HITLOG
    u32 dbg_blocks;
#endif
};
static_assert(sizeof(Voice) <= VOICE_BYTES, "a voice's memory holds it");

static u32 serial_now;                            // the audio thread's alone
// At most SHAPED_MOST hits with the distortion or the EQ (the voice's dearest paths) ring at once: a fifth fades the
// oldest out, so that six voices together stay within six times the cost declared. The audio thread's alone.
enum { SHAPED_MOST = 4 };
static u32 shaped_serial[VOICES];                 // the serial of the shaped hit each voice plays, 0 for none
static u32 faded_serial[VOICES];                  // a voice's hit to fade out at its next block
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
enum { PENDING = 8 };
static volatile u32 pending[PENDING];             // keys of the keyboard gone down, not played yet: 0x100 | the sound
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

// The note of a step, in semitones, Q16: 69 + 12 log2(step / A4's step). log2 by the T_LOG2 table, no division.
static int note_q16(u32 step) {
    if (step == 0) return 0;
    int e = 31;
    u32 n = step;
    while (!(n & 0x80000000u)) { n <<= 1; --e; }
    u32 i = (n >> 23) & 255u, part = (n >> 7) & 0xffffu;
    int l = (e << 16) + T_LOG2[i] + (int)(((u32)(T_LOG2[i + 1] - T_LOG2[i]) * part) >> 16);
    return (69 << 16) + (l - 1595990) * 12;       // log2(21,426,141), Q16
}

// a / b for a divisor that is not 0, by shifts (the pack links no division)
static u32 udiv(u32 a, u32 b) {
    u32 q = 0, r = 0;
    for (int i = 31; i >= 0; --i) {
        r = (r << 1) | ((a >> i) & 1u);
        if (r >= b) { r -= b; q |= 1u << i; }
    }
    return q;
}

// Where a glide goes, from three of its pitches (Q16 semitones): the voice's before the note, the note's first block and
// its second. With no portamento the unit's glide still runs, and closes most of what is left each block, so the steps
// shrink by one ratio (Aitken's): the end is the last plus d2 * d2 / (d1 - d2). `sure` says whether the pitch can be
// trusted: 0 while it still moves much (portamento: a slow glide gives no sign of where it ends), and then a key
// pressed just before decides.
static int glide_end(u32 from_known, int from, int first, int second, u32* sure) {
    int d1 = (first - from) >> 8, d2 = (second - first) >> 8;      // Q8 semitones
    int a1 = d1 < 0 ? -d1 : d1, a2 = d2 < 0 ? -d2 : d2;
    if (!from_known) {                                                // a voice with no pitch before: the second block's
        *sure = a2 <= 2 * 256;
        return second;
    }
    *sure = a2 <= 64 || a2 * 4 <= a1;                                  // still or closing fast (no portamento)
    if (d2 == 0 || (d1 > 0) != (d2 > 0)) return second;
    if (a2 * 10 > a1 * 9 || a2 > 12 * 256) return second;              // not closing, or a jump
    u32 c = udiv((u32)(a2 * a2), (u32)(a1 - a2));                    // Q8
    if (c > 12u * 256u) c = 12u * 256u;
    return second + (d2 > 0 ? (int)(c << 8) : -(int)(c << 8));
}

// The sound a hit plays and the octaves it is moved by, from the note's pitch (Q16 semitones, the glide's end). A key of
// the keyboard pressed just before plays its own sound when the note is that key's, give or take octaves (the arrows,
// which move the sound by octaves), or, while the pitch still glides (`sure` 0), the nearest key's; any other note (a
// sequence, MIDI, a finger pattern) plays the sound of its pitch, the lowest F at the unit's octave 0 the first, two
// octaves round.
static u32 sound_of(int note, u32 sure, int* octaves, u32* pressed) {
    const int NEAR = sure ? 22938 : (6 << 16);                          // 0.35 of a semitone; a gliding pitch: any
    int best = -1, best_d = 0, best_oct = 0;
    for (u32 i = 0; i < (u32)PENDING; ++i) {
        u32 p = pending[i];
        if (!(p & 0x100u)) continue;
        int d = note - ((FIRST_NOTE + (int)(p & 31u)) << 16), oct = 0;
        while (d > (6 << 16)) { d -= 12 << 16; ++oct; }
        while (d < -(6 << 16)) { d += 12 << 16; --oct; }
        int a = d < 0 ? -d : d;
        if (a > NEAR) continue;                                         // another note than the key's
        if (best < 0 || a < best_d) { best = (int)i; best_d = a; best_oct = oct; }
    }
    if (best >= 0) {
        u32 p = pending[best];
        pending[best] = 0;
        *octaves = best_oct;
        *pressed = 1;
        return p & 31u;
    }
    int n = ((note + 32768) >> 16) - FIRST_NOTE;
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
        for (u32 k = 0; k < now->frames && k < (u32)FRAMES; ++k) out[k] = 0;
        return;
    }
    u32 voice = now->voice < (u32)VOICES ? now->voice : 0u;
    int pitch = note_q16(now->step);
    if (now->events & (u32)OP1F_VOICE_FRESH) { v->t.on = 0; v->waiting = 0; v->known = 0; v->fade = 0; }
    if (now->events & (u32)OP1F_VOICE_BEGINS) {                 // a note: its sound picked at the next block
        // the last hit, if it still sounds, fades out over this block rather than stopping at once
        u32 tail = v->t.on;
        if (tail) {
            oz32_render(&v->t, out, FRAMES, 32767);
            if (!v->fade) v->fade = 32767;
            if (v->fade_step < FADE_STEP_FAST) v->fade_step = FADE_STEP_FAST;
            fade_block(v, out);
        }
        v->t.on = 0;
        v->fade = 0;
        if (shaped_serial[voice] == v->serial) shaped_serial[voice] = 0;
        v->waiting = 1;
        v->from_known = v->known;
        v->from = v->prev;
        v->first = pitch;
        v->wait_slot = now->slot & 7u;
        v->wait_velocity = (int)(now->velocity >> 24);
        v->prev = pitch;
        v->known = 1;
#if OZ32_HITLOG
        { u32 h = hl_head; hl_step[h & 63u] = now->step; hl_what[h & 63u] = 0x400000u | (voice << 24); hl_head = h + 1u; }
#endif
        if (!tail) for (u32 k = 0; k < (u32)FRAMES; ++k) out[k] = 0;
        voice_level[voice] = 0;
        return;
    }
    v->prev = pitch;
    v->known = 1;
    if (v->waiting) {
        v->waiting = 0;
        u32 slot = v->wait_slot;
        int octaves = 0;
        u32 sure = 0;
        int note = glide_end(v->from_known, v->from, v->first, pitch, &sure);
        u32 pressed = 0, n = sound_of(note, sure, &octaves, &pressed);
        Oz32Patch p;
        patch_of(&kit[slot][n], &p);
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
        shaped_serial[voice] = 0;
        if (v->t.use_dist | v->t.use_eq) {
            for (;;) {
                u32 count = 0, oldest = VOICES;
                for (u32 i = 0; i < (u32)VOICES; ++i) {
                    if (!shaped_serial[i]) continue;
                    ++count;
                    if (oldest == (u32)VOICES || shaped_serial[i] < shaped_serial[oldest]) oldest = i;
                }
                if (count < (u32)SHAPED_MOST) break;
                faded_serial[oldest] = shaped_serial[oldest];
                shaped_serial[oldest] = 0;
            }
            shaped_serial[voice] = v->serial;
        }
        hit_word = ((((hit_word >> 16) + 1u) & 0xffffu) << 16) | (pressed ? 0x8000u : 0u) | (slot << 8) | n;
        last_note = (note + 32768) >> 16;
        last_step = now->step;
#if OZ32_HITLOG
        { u32 h = hl_head; hl_step[h & 63u] = (u32)note; hl_what[h & 63u] = (pressed << 16) | ((u32)(octaves & 0xff) << 8) | n | (voice << 24); hl_head = h + 1u; v->dbg_blocks = 1; }
#endif
        // the hit sounds from the next block (2.9 ms after the note): its setting up and a whole block together would pass
        // the cost declared
        for (u32 k = 0; k < (u32)FRAMES; ++k) out[k] = 0;
        voice_level[voice] = 0;
        voice_key[voice] = 0x10000u | (slot << 8) | n;
        return;
    }
    if (!v->t.on) {
        for (u32 k = 0; k < (u32)FRAMES; ++k) out[k] = 0;
        voice_level[voice] = 0;
        voice_key[voice] = 0;
        shaped_serial[voice] = 0;
        return;
    }
#if OZ32_HITLOG
    if (v->dbg_blocks && v->dbg_blocks < 8u) { u32 h = hl_head; hl_step[h & 63u] = now->step; hl_what[h & 63u] = 0x800000u | (v->dbg_blocks << 8) | (voice << 24); hl_head = h + 1u; ++v->dbg_blocks; }
#endif
    oz32_render(&v->t, out, FRAMES, 32767);
    {
        u32 sl = v->slot & 7u;
        u32 choked = newest[sl][v->sound < (u32)SOUNDS ? v->sound : 0u] != v->serial ||
                     (v->choke && newest_choke[sl][v->choke] != v->serial);
        if (choked && !v->fade) { v->fade = 32767; v->fade_step = FADE_STEP; }
        if (faded_serial[voice] == v->serial) {   // a fifth shaped hit came
            faded_serial[voice] = 0;
            if (!v->fade) v->fade = 32767;
            v->fade_step = FADE_STEP_FAST;
            if (shaped_serial[voice] == v->serial) shaped_serial[voice] = 0;
        }
        if (v->fade && fade_block(v, out)) {
            v->t.on = 0;
            v->fade = 0;
            if (shaped_serial[voice] == v->serial) shaped_serial[voice] = 0;
        }
    }
    int peak = 0;
    for (u32 k = 0; k < (u32)FRAMES; k += 4u) {
        int x = out[k] >> 16;
        if (x < 0) x = -x;
        if (x > peak) peak = x;
    }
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
static volatile u32 clicked[KNOBS], tkey[4];      // counts

extern "C" int oz32_input(const Op1fInput* e) OP1F_NAMED("oz32_input");
extern "C" int oz32_input(const Op1fInput* e) {
    if (e->bytes < 36u) return 0;
    u32 key = e->key, what = e->what;
    if (what == (u32)OP1F_UP) return 1;                                   // the up of a key whose down was taken
    if (what != (u32)OP1F_TURN && key < 64u && (((key < 32u ? PIANO_LO : PIANO_HI) >> (key & 31u)) & 1u)) {
        if (what == (u32)OP1F_DOWN || what == (u32)OP1F_DOWN_SHIFT) {   // the next hit of this pitch is this key's
            u32 i = 0;
            while (i < 24u && PIANO[i] != key) ++i;
            u32 h = pending_head;
            pending[h & (PENDING - 1u)] = 0x100u | i;
            pending_head = h + 1u;
        }
        return 0;
    }
    if (!e->mine || !(shown_how & (u32)OP1F_SHOWN_UP)) return 0;
    if (what == (u32)OP1F_TURN) {
        if (key >= (u32)KNOBS) return 0;
        u32 s = e->shift ? 1u : 0u;
        turned[s][key] = turned[s][key] + e->turn;
        return 1;
    }
    if (what != (u32)OP1F_DOWN) return 0;                                  // shift and T1 is the engine list's
    if (key >= (u32)KEY_CLICK0 && key < (u32)(KEY_CLICK0 + KNOBS)) { clicked[key - KEY_CLICK0] = clicked[key - KEY_CLICK0] + 1u; return 1; }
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
}

// ---------------------------------------------------------------- keeping the kits with the sounds (level 7)

// 32oz_a to 32oz_c: libpo's 21 values of A and B and the morph, eight sounds each; 32oz_n the names; 32oz_x the
// choke groups of all 24 sounds ("v":2; a "v":1 held three values a sound, the choke the third). A kit kept before
// 32oz_x reads with no choke.
static const char* const KEY_NAMES[5] = {"32oz_a", "32oz_b", "32oz_c", "32oz_n", "32oz_x"};
static const char CODE[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
enum { PER_KEY = 8, VALUES_A_SOUND = 2 * P_COUNT + 1, CHARS = PER_KEY * VALUES_A_SOUND * 2 };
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
static u16* value_at(Sound& s, u32 i) { return i < (u32)P_COUNT ? &s.a[i] : i < 2u * P_COUNT ? &s.b[i - P_COUNT] : &s.morph; }

static void copy_sound(Sound& d, const Sound& s) {
    for (u32 i = 0; i < (u32)P_COUNT; ++i) { d.a[i] = s.a[i]; d.b[i] = s.b[i]; }
    d.morph = s.morph;
    d.choke = s.choke;
    for (u32 i = 0; i <= (u32)NAME_MOST; ++i) d.name[i] = s.name[i];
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
    for (u32 k = 0; k < 3u; ++k) {
        int n = op1f_value_get(&op1f_card_32oz, OP1F_KEEP_SYNTH, slot, KEY_NAMES[k], text, sizeof text);
        if (n == OP1F_NOT_NOW) return n;
        if (n < 0) return -1;
        const char* d = find(text, "\"d\":\"");
        if (d == 0) return -1;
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
    for (u32 s = 0; s < (u32)SOUNDS; ++s) got[s].name[0] = 0;
    int n = op1f_value_get(&op1f_card_32oz, OP1F_KEEP_SYNTH, slot, KEY_NAMES[3], text, sizeof text);
    if (n == OP1F_NOT_NOW) return n;
    const char* d = n >= 0 ? find(text, "\"n\":\"") : 0;
    for (u32 s = 0; d && s < (u32)SOUNDS; ++s) {
        u32 c = 0;
        while (*d && *d != '|' && *d != '"') { if (c < (u32)NAME_MOST) got[s].name[c++] = *d; ++d; }
        got[s].name[c] = 0;
        if (*d == '|') ++d;
    }
    for (u32 s = 0; s < (u32)SOUNDS; ++s) got[s].choke = 0;
    n = op1f_value_get(&op1f_card_32oz, OP1F_KEEP_SYNTH, slot, KEY_NAMES[4], text, sizeof text);
    if (n == OP1F_NOT_NOW) return n;
    d = n >= 0 ? find(text, "\"d\":\"") : 0;
    u32 per = n >= 0 && find(text, "\"v\":1,") ? 3u : 1u;      // the first form: v. sens of A and B, then the choke
    for (u32 s = 0; d && s < (u32)SOUNDS; ++s) {
        for (u32 i = 0; i < per; ++i) {
            int hi = decode(d[0]), lo = hi < 0 ? -1 : decode(d[1]);
            if (lo < 0) { d = 0; break; }
            u32 x = (u32)((hi << 6) | lo);
            if (i + 1u == per) got[s].choke = (u16)(x > (u32)CHOKES ? 0u : x);
            d += 2;
        }
    }
    for (u32 s = 0; s < (u32)SOUNDS; ++s) {
        if (!got[s].name[0]) { got[s].name[0] = '?'; got[s].name[1] = 0; }
        copy_sound(kit[slot][s], got[s]);
    }
    return 0;
}

static int write_slot(u32 slot) {
    for (u32 k = 0; k < 5u; ++k) {
        u32 at = 0;
        const char* head = k == 4u ? "{\"v\":2,\"d\":\"" : k != 3u ? "{\"v\":1,\"d\":\"" : "{\"v\":1,\"n\":\"";
        while (*head) text[at++] = *head++;
        if (k < 3u) {
            for (u32 s = 0; s < (u32)PER_KEY; ++s)
                for (u32 i = 0; i < (u32)VALUES_A_SOUND; ++i) {
                    u32 x = *value_at(kit[slot][k * PER_KEY + s], i) & 4095u;
                    text[at++] = CODE[x >> 6];
                    text[at++] = CODE[x & 63u];
                }
        } else if (k == 4u) {
            for (u32 s = 0; s < (u32)SOUNDS; ++s) {
                u32 x = kit[slot][s].choke & 4095u;
                text[at++] = CODE[x >> 6];
                text[at++] = CODE[x & 63u];
            }
        } else {
            for (u32 s = 0; s < (u32)SOUNDS; ++s) {
                for (const char* c = kit[slot][s].name; *c; ++c) text[at++] = (*c == '|' || *c == '"' || *c == '\\') ? ' ' : *c;
                if (s + 1u < (u32)SOUNDS) text[at++] = '|';
            }
        }
        text[at++] = '"';
        text[at++] = '}';
        text[at] = 0;
        int answer = op1f_value_set(&op1f_card_32oz, OP1F_KEEP_SYNTH, slot, KEY_NAMES[k], text);
        if (answer == OP1F_NOT_NOW) return answer;
        if (answer != 0 && !said) {
            said = 1;
            op1f_log(2, "../src/main/32oz.cpp", 1, "32oz: synth %u's kit could not be kept with the sound (%d)", slot + 1u, answer);
        }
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
                if (op1f_param_get(&op1f_card_32oz, ASK_ENGINE, slot, 0, &which) != 0) which = 0;
                factory(slot, (u32)which);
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

static const u16 COL_BLUE = OP1F_COLOUR(0x4c, 0x7d, 0xa8), COL_OCHRE = OP1F_COLOUR(0xad, 0x89, 0x59),
                 COL_GREY = OP1F_COLOUR(0xa2, 0xa4, 0xa6), COL_ORANGE = OP1F_COLOUR(0xff, 0x37, 0x10),
                 COL_LIGHT = OP1F_COLOUR(0xcd, 0xd0, 0xc2), COL_DARK = OP1F_COLOUR(0x5b, 0x66, 0x70),
                 COL_DARK2 = OP1F_COLOUR(0x37, 0x3d, 0x42), COL_BLUE_OFF = OP1F_COLOUR(0x2b, 0x42, 0x61);

enum { NONE = 255 };
struct PageDef { char name[14]; unsigned char p[3]; char label[3][8]; };
static const PageDef PAGE[PAGES] = {
    {"tone", {P_OSC_WAVE, P_OSC_FREQ, NONE}, {"wave", "pitch", ""}},
    {"tone env", {P_OSC_ATK, P_OSC_DCY, NONE}, {"attack", "decay", ""}},
    {"pitch mod", {P_MOD_MODE, P_MOD_RATE, P_MOD_AMT}, {"mode", "rate", "amount"}},
    {"noise filter", {P_NFIL_MOD, P_NFIL_FRQ, P_NFIL_Q}, {"mode", "freq", "q"}},
    {"noise env", {P_NENV_MOD, P_NENV_ATK, P_NENV_DCY}, {"mode", "attack", "decay"}},
    {"mix and level", {P_MIX, P_DIST, P_LEVEL}, {"balance", "drive", "level"}},
    {"eq", {P_EQ_FREQ, P_EQ_GAIN, NONE}, {"freq", "gain", ""}},
    {"velocity", {P_OSC_VEL, P_N_VEL, P_MOD_VEL}, {"tone", "noise", "mod"}},
    {"load kit", {NONE, NONE, NONE}, {"", "", ""}},
};
// The play page: ochre, grey and orange, without and with shift
static const unsigned char PLAY_P[2][3] = {{P_OSC_FREQ, P_OSC_DCY, P_MIX}, {P_MOD_AMT, P_NENV_DCY, P_NFIL_FRQ}};
static const char PLAY_LABEL[2][3][12] = {{"pitch", "decay", "balance"}, {"mod amt", "noise decay", "noise freq"}};
static const char WORDS[4][3][10] = {
    {"sine", "triangle", "saw"}, {"decay", "sine", "noise"}, {"low pass", "band pass", "high pass"}, {"exp", "linear", "mod"}};
static int words_of(u32 p) { return p == P_OSC_WAVE ? 0 : p == P_MOD_MODE ? 1 : p == P_NFIL_MOD ? 2 : p == P_NENV_MOD ? 3 : -1; }
static int third(u32 v) { return v < (u32)P_THIRD ? 0 : v < (u32)P_TWO_THIRDS ? 1 : 2; }
static int pct_of(u32 v) { return (int)((v * 1601u + 32768u) >> 16); }      // 0 .. 4095 to 0 .. 100
static u16 value_of(int pct) {                                               // and back
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    u32 v = ((u32)pct * 41933u + 512u) >> 10;
    return (u16)(v > 4095u ? 4095u : v);
}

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
static void copy(char* d, const char* s, u32 room) {
    u32 i = 0;
    while (s[i] && i + 1u < room) { d[i] = s[i]; ++i; }
    d[i] = 0;
}

// A value as the page says it
static void say(char* out, u32 p, u32 v) {
    int w = words_of(p);
    if (w >= 0) { copy(out, WORDS[w][third(v)], 12); return; }
    int pct = pct_of(v);
    if (p == P_MOD_AMT || p == P_EQ_GAIN) {      // about the middle
        int d = pct * 2 - 100;
        u32 at = 0;
        if (d > 0) out[at++] = '+';
        put_num(out, at, d);
        return;
    }
    put_num(out, 0, pct);
}

static struct {
    void* doc;
    u32 stood, said_stand, mode, page, side, shift, about_kit, loaded_ms, now_ms;
    u32 sel[SLOTS];
    int taken[2][KNOBS];
    u32 clicks_taken[KNOBS], tkeys_taken[4], hit_taken;
    char name[NAME_MOST + 1];
    u32 cursor;
    int shown_level[SOUNDS];
    char want[F_COUNT][28];
    void* measure[2];
} ui;

// The outline of the sound on the advanced pages: its loudness over the first half second, worked out a little at
// every frame on the display thread, by the same voice the engine plays.
enum { WAVE_COLS = 216, WAVE_FRAMES = 102, WAVE_X = 24, WAVE_Y = 90, WAVE_H = 30 };
static struct { Oz32Voice v; Oz32Patch p; u32 col, at; int peak; unsigned char h[WAVE_COLS]; u32 valid; } wave;
static void wave_again() { wave.valid = 0; wave.col = WAVE_COLS + 1u; }
static void wave_work(const Sound* s) {
    if (wave.col == WAVE_COLS + 1u) {
        patch_of(s, &wave.p);
        oz32_hit(&wave.v, &wave.p, 110);
        wave.col = 0;
        wave.at = 0;
        wave.peak = 0;
    }
    int buf[64];
    for (u32 b = 0; b < 12u && wave.col < (u32)WAVE_COLS; ++b) {
      oz32_block(&wave.v, buf, 64);
      for (u32 n = 0; n < 64u && wave.col < (u32)WAVE_COLS; ++n) {
        int x = buf[n];
        if (x < 0) x = -x;
        if (x > wave.peak) wave.peak = x;
        if (++wave.at == (u32)WAVE_FRAMES) {
            int h = (wave.peak >> 12) * WAVE_H >> 12;
            wave.h[wave.col++] = (unsigned char)(h > WAVE_H ? WAVE_H : h);
            wave.at = 0;
            wave.peak = 0;
        }
      }
    }
    if (wave.col == (u32)WAVE_COLS) wave.valid = 1;
}

static void set(u32 f, const char* t) { copy(ui.want[f], t, sizeof ui.want[f]); }

// One knob's turn on a value of the sound: steps of 1 %, or of one word for a value of words
static void turn_value(Sound& s, u32 p, int steps) {
    u16* v = ui.side ? &s.b[p] : &s.a[p];
    if (words_of(p) >= 0) {
        int t = third(*v) + (steps > 0 ? 1 : -1);
        t = t < 0 ? 0 : t > 2 ? 2 : t;
        *v = (u16)(t == 0 ? 0 : t == 1 ? 2048 : 4095);
        return;
    }
    *v = value_of(pct_of(*v) + steps);
}

static const char CHARS_OF_NAMES[] = " abcdefghijklmnopqrstuvwxyz0123456789-.#+!?";

static int name_char(char c) {
    for (int i = 0; CHARS_OF_NAMES[i]; ++i) if (CHARS_OF_NAMES[i] == c) return i;
    return 0;
}
static u32 len_of(const char* s) { u32 n = 0; while (s[n]) ++n; return n; }

static void take_input(u32 slot, u32 ms) {
    Sound& s = kit[slot][ui.sel[slot] < (u32)SOUNDS ? ui.sel[slot] : 0u];
    int changed = 0;
    // T1 to T4
    for (u32 t = 0; t < 4u; ++t) {
        u32 n = tkey[t];
        if (n == ui.tkeys_taken[t]) continue;
        ui.tkeys_taken[t] = n;
        if (ui.mode == MODE_PLAY) { if (t == 0u) ui.mode = MODE_ADVANCED; }
        else if (ui.mode == MODE_ADVANCED) {
            if (t == 0u) ui.mode = MODE_PLAY;
            else if (t == 1u) ui.page = ui.page == 0u ? PAGES - 1u : ui.page - 1u;
            else if (t == 2u) ui.page = ui.page + 1u >= (u32)PAGES ? 0u : ui.page + 1u;
            else { copy(ui.name, s.name, sizeof ui.name); ui.cursor = 0; ui.mode = MODE_NAME; }
        } else {
            if (t == 0u) {                        // keep the name
                u32 n2 = len_of(ui.name);
                while (n2 > 0u && ui.name[n2 - 1u] == ' ') ui.name[--n2] = 0;
                if (n2 == 0u) copy(ui.name, "?", sizeof ui.name);
                copy(s.name, ui.name, sizeof s.name);
                changed = 1;
                ui.mode = MODE_ADVANCED;
            } else if (t == 3u) ui.mode = MODE_ADVANCED;
        }
    }
    mode_now = ui.mode;
    // the knobs' clicks: blue picks the other side; ochre's on about loads the factory kit picked
    for (u32 k = 0; k < (u32)KNOBS; ++k) {
        u32 n = clicked[k];
        if (n == ui.clicks_taken[k]) continue;
        ui.clicks_taken[k] = n;
        if (ui.mode == MODE_NAME) continue;
        if (k == 0u) { ui.side ^= 1u; wave_again(); }
        if (k == 1u && ui.mode == MODE_ADVANCED && ui.page == (u32)PAGE_ABOUT) {
            factory(slot, ui.about_kit);
            ui.loaded_ms = ms | 1u;
            changed = 1;
        }
    }
    // the turns, whole steps; the rest waits
    for (u32 sh = 0; sh < 2u; ++sh)
        for (u32 k = 0; k < (u32)KNOBS; ++k) {
            int pending = turned[sh][k] - ui.taken[sh][k];
            int steps = pending >= 0 ? pending >> 10 : -((-pending) >> 10);
            if (!steps) continue;
            ui.taken[sh][k] += steps * 1024;
            if (ui.mode == MODE_NAME) {
                u32 len = len_of(ui.name);
                if (k == 0u) {
                    int c = (int)ui.cursor + steps;
                    int top = (int)(len < (u32)NAME_MOST ? len : len - 1u);
                    ui.cursor = (u32)(c < 0 ? 0 : c > top ? top : c);
                } else if (k == 1u) {
                    if (ui.cursor == len && len < (u32)NAME_MOST) { ui.name[len] = ' '; ui.name[len + 1u] = 0; }
                    int c = name_char(ui.name[ui.cursor]) + steps, count = (int)sizeof CHARS_OF_NAMES - 1;
                    while (c < 0) c += count;
                    while (c >= count) c -= count;
                    ui.name[ui.cursor] = CHARS_OF_NAMES[c];
                } else if (k == 3u) {
                    if (steps > 0 && len < (u32)NAME_MOST) {          // room for a letter at the cursor
                        for (u32 i = len + 1u; i > ui.cursor; --i) ui.name[i] = ui.name[i - 1u];
                        ui.name[ui.cursor] = ' ';
                    } else if (steps < 0 && ui.cursor < len) {         // the letter at the cursor away
                        for (u32 i = ui.cursor; i < len; ++i) ui.name[i] = ui.name[i + 1u];
                    }
                }
                continue;
            }
            if (k == 0u && sh == 1u && ui.mode == MODE_PLAY) {    // the choke group: off, 1 to 4
                int c = (int)s.choke + steps;
                s.choke = (u16)(c < 0 ? 0 : c > CHOKES ? CHOKES : c);
                changed = 1;
                continue;
            }
            if (k == 0u) {                        // the morph, 1 % a step; an end's third picks that end's side
                int pct = pct_of(s.morph) + steps;
                s.morph = value_of(pct);
                pct = pct_of(s.morph);
                if (pct <= 33) ui.side = 0;
                else if (pct >= 67) ui.side = 1;
                changed = 1;
                continue;
            }
            if (ui.mode == MODE_ADVANCED && ui.page == (u32)PAGE_ABOUT) {
                if (k == 1u) {
                    int c = (int)ui.about_kit + steps;
                    ui.about_kit = (u32)(c < 0 ? 0 : c >= OZ32_KITS ? OZ32_KITS - 1 : c);
                    ui.loaded_ms = 0;
                }
                continue;
            }
            u32 p = ui.mode == MODE_PLAY ? PLAY_P[sh][k - 1u] : PAGE[ui.page].p[k - 1u];
            if (p == (u32)NONE) continue;
            turn_value(s, p, steps);
            changed = 1;
        }
    if (changed) { edited(slot, ms); wave_again(); }
}

static void paint_play(void* c, u32 slot, const Sound& s) {
    // the morph: a rail from A to B, the sound's place on it, the side being edited lit
    const int X0 = 140, X1 = 340, Y = 107;
    op1f_paint_box(c, X0, Y, X1 - X0, 1, COL_DARK2);
    int m = (int)s.morph;
    int x = X0 + ((m * (X1 - X0)) >> 12);
    op1f_paint_box(c, x - 1, Y - 6, 3, 13, COL_BLUE);
    op1f_paint_box(c, ui.side ? X1 - 2 : X0 - 2, Y - 2, 5, 5, COL_BLUE);
    op1f_paint_box(c, ui.side ? X0 - 1 : X1 - 1, Y - 1, 3, 3, COL_DARK);
    // the 24 sounds: a bar each, lit as it sounds, the one being edited marked
    for (u32 v = 0; v < (u32)VOICES; ++v) {
        u32 k = voice_key[v];
        if (!(k & 0x10000u) || ((k >> 8) & 255u) != slot) continue;
        u32 n = k & 255u;
        int l = voice_level[v];
        if (n < (u32)SOUNDS && l > ui.shown_level[n]) ui.shown_level[n] = l;
    }
    const int BX = 132, BY = 126, BH = 20;
    for (u32 n = 0; n < (u32)SOUNDS; ++n) {
        int bx = BX + (int)n * 9;
        op1f_paint_box(c, bx, BY, 5, BH, COL_DARK2);
        int l = ui.shown_level[n];
        int h = (l >> 10) + (l > 0);
        if (h > BH) h = BH;
        if (h > 0) op1f_paint_box(c, bx, BY + BH - h, 5, h, n == ui.sel[slot] ? COL_LIGHT : COL_GREY);
        ui.shown_level[n] = l - (l >> 3) - 64 > 0 ? l - (l >> 3) - 64 : 0;
        if (n == ui.sel[slot]) op1f_paint_box(c, bx, BY + BH + 3, 5, 2, COL_BLUE);
    }
}

static void paint_advanced(void* c) {
    op1f_paint_box(c, WAVE_X, WAVE_Y, WAVE_COLS * 2, 1, COL_DARK2);
    u32 shown = wave.valid ? (u32)WAVE_COLS : wave.col <= (u32)WAVE_COLS ? wave.col : 0u;
    for (u32 i = 0; i < shown; ++i) {
        int h = wave.h[i];
        if (h > 0) op1f_paint_box(c, WAVE_X + (int)i * 2, WAVE_Y - h, 1, 2 * h + 1, wave.valid ? COL_GREY : COL_DARK);
    }
}

static void dress(void* c, u32 slot, u32 how, u32 shift) {
    u32 sel = ui.sel[slot] < (u32)SOUNDS ? ui.sel[slot] : 0u;
    Sound& s = kit[slot][sel];
    for (u32 f = 0; f < (u32)F_COUNT; ++f) ui.want[f][0] = 0;
    char t[28];
    const char* side = ui.side ? "edit b" : "edit a";
    const u16* vals = ui.side ? s.b : s.a;
    if (ui.mode == MODE_PLAY) {
        if (shift) {
            set(F_PK0N, "choke");
            if (s.choke) { copy(t, "group ", 28); put_num(t, 6, (int)s.choke); }
            else copy(t, "off", 28);
        } else {
            set(F_PK0N, "morph");
            t[0] = 'a'; t[1] = ' '; u32 at = put_num(t, 2, 100 - pct_of(s.morph)); t[at++] = ' '; t[at++] = 'b'; t[at++] = ' '; put_num(t, at, pct_of(s.morph));
        }
        set(F_PK0V, t);
        static const u32 NF[3] = {F_PK1N, F_PK2N, F_PK3N}, VF[3] = {F_PK1V, F_PK2V, F_PK3V};
        for (u32 k = 0; k < 3u; ++k) {
            set(NF[k], PLAY_LABEL[shift][k]);
            say(t, PLAY_P[shift][k], vals[PLAY_P[shift][k]]);
            set(VF[k], t);
        }
        set(F_PNM, s.name);
        set(F_PED, (how & (u32)OP1F_SHOWN_OFF) ? "switched off" : side);
        set(F_PA, "a");
        set(F_PB, "b");
        set(F_PHINT, "edit");
    } else if (ui.mode == MODE_ADVANCED) {
        const PageDef& pd = PAGE[ui.page];
        set(F_APG, pd.name);
        static const u32 NF[3] = {F_A1N, F_A2N, F_A3N}, VF[3] = {F_A1V, F_A2V, F_A3V};
        if (ui.page == (u32)PAGE_ABOUT) {         // one kit's name, picked by ochre, and what a click does
            set(F_KK, "factory kit");
            set(F_KV, OZ32_KIT_NAMES[ui.about_kit]);
            if (ui.loaded_ms && ui.now_ms - ui.loaded_ms < 2000u) {
                set(F_KH, "loaded");
                set(F_KI, "");
            } else {
                set(F_KH, "click ochre to load it");
                set(F_KI, "it replaces all 24 sounds");
            }
        } else {
            set(F_ANM, s.name);
            set(F_AED, side);
            copy(t, "morph ", 28); put_num(t, 6, pct_of(s.morph));
            set(F_AMO, t);
            for (u32 k = 0; k < 3u; ++k) {
                if (pd.p[k] == NONE) continue;
                set(NF[k], pd.label[k]);
                say(t, pd.p[k], vals[pd.p[k]]);
                set(VF[k], t);
            }
        }
        set(F_T1, "exit");
        set(F_T2, "prev");
        u32 at = put_num(t, 0, (int)ui.page + 1); t[at++] = '/'; put_num(t, at, PAGES);
        set(F_TC, t);
        set(F_T3, "next");
        set(F_T4, "name");
    } else {
        set(F_NTL, "name");
        set(F_NNM, ui.name);
        copy(t, ui.name, 28);
        t[ui.cursor] = 'a';
        t[ui.cursor + 1u] = 0;
        set(F_NMZ, t);
        set(F_NMY, "a");
        set(F_NB, "cursor");
        set(F_NO, "letter");
        set(F_NR, "room / away");
        set(F_T1, "keep");
        set(F_T4, "cancel");
    }
    for (u32 f = 0; f < (u32)F_COUNT; ++f) op1f_text_set(ui.doc, F_ID[f], ui.want[f], 0, F_ALIGN[f]);
    if (ui.mode == MODE_NAME) {
        for (u32 i = 0; i < 2u; ++i) {
            if (!ui.measure[i]) ui.measure[i] = op1f_text_node(ui.doc, F_ID[F_NMZ + i]);
            if (ui.measure[i]) op1f_show(ui.measure[i], 0);
        }
        int w = op1f_text_width(ui.doc, "nmz"), a = op1f_text_width(ui.doc, "nmy");
        int x = 100 + (w > a ? w - a : 0);
        op1f_paint_box(c, x - 1, 104, 9, 2, COL_OCHRE);
    } else {
        for (u32 i = 0; i < 2u; ++i) if (ui.measure[i]) op1f_show(ui.measure[i], 0);
    }
    if (ui.mode == MODE_PLAY) paint_play(c, slot, s);
    else if (ui.mode == MODE_ADVANCED) {
        if (ui.page != (u32)PAGE_ABOUT) { wave_work(&s); paint_advanced(c); }
        else {                                    // the eight kits, the one picked lit
            for (u32 i = 0; i < (u32)OZ32_KITS; ++i)
                op1f_paint_box(c, 240 - 4 * OZ32_KITS * 2 + (int)i * 16 + 4, 108, 8, 8, i == ui.about_kit ? COL_OCHRE : COL_DARK2);
        }
    }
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
        wave_again();
    }
    keep(now->ms);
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
                int pct = pct_of(kit[(hit >> 8) & 7u][hit & 255u].morph);
                if (pct <= 33) ui.side = 0;
                else if (pct >= 67) ui.side = 1;
                wave_again();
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
    if (!(how & (u32)OP1F_SHOWN_UP)) { mode_now = ui.mode; return; }
    ui.now_ms = now->ms;
    take_input(slot, now->ms);
    if (now->page != &op1f_card_32oz || now->canvas == 0 || !ui.doc) return;
    dress(now->canvas, slot, how, now->shift ? 1u : 0u);
}
