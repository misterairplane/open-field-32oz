// The factory kits of earlier builds on the unit's disk, brought up to this version's: their release was short (2048),
// and the base never writes over a sound that is there. A kit is written anew only while its file is, byte for byte, the
// one those versions brought, which is this version's text with 2048 where its release is; one saved, renamed or
// changed in any way is left as it is. Done in the pack's first frame, before the base looks at the kits and records
// them (its record takes this version's text), and looked for at every start: once done, the sizes no longer fit.
// Written to a file of its own and renamed over the old one, so that a cut leaves one or the other whole.
#pragma once

extern "C" const Op1fSound op1f_card_32oz_ask_0_sounds[] OP1F_NAMED("op1f_card_32oz_ask_0_sounds");

namespace renew {
enum { KITS = 8, ROOM = 512 };
static const char FOLDER[] = "user/synth_presets/32oz/", SPARE[] = "tmp/32oz-kit.tmp";
static const char NOW[] = "32767, 64, 4000", WAS[] = "32767, 2048, 4000";       // sustain, release, play mode

typedef int (*SizeFn)(const char*);
typedef int (*OpenFn)(const char*, const char*);
typedef int (*MoveFn)(void*, int, unsigned, int);
typedef int (*WriteFn)(const void*, int, unsigned, int);
typedef int (*CloseFn)(int);
typedef int (*RenameFn)(const char*, const char*);
// The unit's own file functions (OS 1.7.3), those the base writes the kits with; the display thread, never in the disk mode
#define UNIT_FILE_SIZE ((renew::SizeFn)0x8c051f9cu)
#define UNIT_OPEN ((renew::OpenFn)0x8fcba988u)
#define UNIT_READ ((renew::MoveFn)0x8fcba954u)
#define UNIT_WRITE ((renew::WriteFn)0x8fcba8c0u)
#define UNIT_CLOSE ((renew::CloseFn)0x8fcba8acu)
#define UNIT_RENAME ((renew::RenameFn)0x8c051f88u)

static u32 put(char* to, u32 at, const char* t) { while (*t) to[at++] = *t++; to[at] = 0; return at; }

// Whether `had` is `text` with WAS where it holds NOW
static u32 is_old(const char* had, u32 bytes, const char* text, u32 n) {
    const u32 now = sizeof NOW - 1u, was = sizeof WAS - 1u;
    if (bytes != n + was - now) return 0;
    u32 at = 0;
    for (; at + now <= n; ++at) {
        u32 k = 0;
        while (k < now && text[at + k] == NOW[k]) ++k;
        if (k == now) break;
        if (had[at] != text[at]) return 0;
    }
    if (at + now > n) return 0;
    for (u32 k = 0; k < was; ++k) if (had[at + k] != WAS[k]) return 0;
    for (u32 k = at + now; k < n; ++k) if (had[k + was - now] != text[k]) return 0;
    return 1;
}

static void kits() {
    static char had[ROOM];
    u32 done = 0, failed = 0;
    for (u32 i = 0; i < (u32)KITS; ++i) {
        const Op1fSound& s = op1f_card_32oz_ask_0_sounds[i];
        char path[64];
        put(path, put(path, put(path, 0, FOLDER), s.name), ".json");
        u32 n = s.bytes;
        int size = UNIT_FILE_SIZE(path);
        if (size <= 0 || (u32)size > (u32)ROOM || (u32)size != n + sizeof WAS - sizeof NOW) continue;
        int h = UNIT_OPEN(path, "rb");
        if (h < 0) continue;
        int got = UNIT_READ(had, 1, (u32)size, h);
        UNIT_CLOSE(h);
        if (got != size || !is_old(had, (u32)size, s.text, n)) continue;
        h = UNIT_OPEN(SPARE, "w+b");
        if (h < 0) { ++failed; continue; }
        got = UNIT_WRITE(s.text, 1, n, h);
        UNIT_CLOSE(h);
        if (got != (int)n || UNIT_FILE_SIZE(SPARE) != (int)n || !UNIT_RENAME(SPARE, path) || UNIT_FILE_SIZE(path) != (int)n) { ++failed; continue; }
        ++done;
    }
    if (done | failed) op1f_log(failed ? 2 : 3, "../src/main/32oz.cpp", 1, "32oz: %u factory kit(s) of an earlier version brought up to this one's, %u not written", done, failed);
}
}
