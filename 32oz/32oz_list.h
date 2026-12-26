// The list of layouts and of a PO-32's dumps: every one a file of the pack's folder by the name the list shows, 32 sounds
// at most. A WAV file of a transfer put in the folder is in the list too; picked, it is read (a piece a frame) and kept as
// a file of its own, which stands in the list in its place. A transfer that the unit plays (its input, the tape) is heard
// by the stage and kept the same way.
#pragma once

enum { GRID = 0, PEEK = 1, HOLD_MS = 2500, ENTRIES = 40, ENTRY_NAME = 40, ENTRY_TYPED = 12 };
struct Kept { Layout l; u32 from; };              // a file: a layout, and the WAV file it came from (a sum of its name; 0 none)
static Kept kept_layout[2];                       // the one being made on the pads, and the one picked in the list
static Layout& grid_layout() { return kept_layout[GRID].l; }
static Layout& peek_layout() { return kept_layout[PEEK].l; }

static struct {
    char name[ENTRIES][ENTRY_NAME];               // the files' names, sorted
    u32 from[ENTRIES];
    unsigned char bad[ENTRIES];                   // a WAV file with no transfer in it
    u32 count, pick;                              // `pick` may be one past the last: a new one
    u32 read;                                     // how far the reading is: see `files`
    u32 loaded;                                   // 1 when kept_layout[PEEK] is the picked one's
    u32 left, left_ms;                            // to write, a bit each: 1 the pads, 2 the transfer's level
    char want[ENTRY_NAME];                        // the file to have picked after the next reading
} list;
enum { READ_LEVEL = 0, READ_RATIO = 1, READ_GRID = 2, READ_NAMES = 3, READ_FROM = 4, READ_DONE = READ_FROM + ENTRIES };

static void copy_layout(u32 to, u32 from) {
    const u32* a = (const u32*)&kept_layout[from].l;
    u32* b = (u32*)&kept_layout[to].l;
    for (u32 i = 0; i < sizeof(Layout) / 4u; ++i) b[i] = a[i];
}
static void clear_kept(u32 n) {
    u32* w = (u32*)&kept_layout[n];
    for (u32 i = 0; i < sizeof(Kept) / 4u; ++i) w[i] = 0;
}
static u32 layers_of(u32 n) {                     // a bit for each layer with a sound: A's 0 to 15, B's 16 to 31
    u32 m = 0;
    for (u32 i = 0; i < 2u * PADS; ++i) if (kept_layout[n].l.pad[i >> 1][i & 1u].used) m |= 1u << ((i >> 1) + (i & 1u) * 16u);
    return m;
}
static u32 low(char c) { return c >= 'A' && c <= 'Z' ? (u32)c + 32u : (u32)(unsigned char)c; }
static u32 ends(const char* s, const char* end) {
    u32 n = 0, m = 0;
    while (s[n]) ++n;
    while (end[m]) ++m;
    if (n <= m) return 0;
    for (u32 i = 0; i < m; ++i) if (low(s[n - m + i]) != (u32)end[i]) return 0;
    return 1;
}
static u32 same(const char* a, const char* b) { while (*a && low(*a) == low(*b)) { ++a; ++b; } return low(*a) == low(*b); }
static u32 sum_of(const char* s) { u32 h = 2166136261u; for (; *s; ++s) h = (h ^ low(*s)) * 16777619u; return h | 1u; }
static u32 is_wave(u32 n) { return n < list.count && ends(list.name[n], ".wav"); }
static u32 is_new() { return list.pick >= list.count; }
// An entry's name without its end, `most` letters at most
static void bare(char* out, const char* file, u32 most) {
    u32 n = 0;
    while (file[n]) ++n;
    while (n && file[n - 1u] != '.') --n;
    u32 i = 0;
    for (; i + 1u < n && i < most; ++i) out[i] = (char)low(file[i]);
    while (i && out[i - 1u] == ' ') --i;
    out[i] = 0;
}
static void with_end(char* out, const char* name) {
    u32 n = 0;
    while (name[n] && n < 24u) { out[n] = name[n]; ++n; }
    static const char END[] = ".po32";
    for (u32 i = 0; i < sizeof END; ++i) out[n + i] = END[i];
}
static u32 taken(const char* file) { for (u32 i = 0; i < list.count; ++i) if (same(list.name[i], file)) return 1; return 0; }
static u32 put2(char* out, u32 at, u32 n) { u32 t = udiv(n, 10u); out[at] = (char)('0' + t); out[at + 1u] = (char)('0' + n - t * 10u); out[at + 2u] = 0; return at + 2u; }
// A new entry's name is a number, the lowest nobody has
static void free_name(char* file) {
    char t[4];
    for (u32 k = 1; k < 100u; ++k) { put2(t, 0, k); with_end(file, t); if (!taken(file)) return; }
}
static void pick_changed();
static void read_again(const char* want) {        // the folder's names once more, with `want` picked after
    u32 i = 0;
    for (; want && want[i] && i + 1u < (u32)ENTRY_NAME; ++i) list.want[i] = want[i];
    list.want[i] = 0;
    if (list.read > (u32)READ_NAMES) list.read = READ_NAMES;
}
static void drop_entry(u32 n) {
    for (u32 i = n; i + 1u < list.count; ++i) {
        for (u32 k = 0; k < (u32)ENTRY_NAME; ++k) list.name[i][k] = list.name[i + 1u][k];
        list.from[i] = list.from[i + 1u];
        list.bad[i] = list.bad[i + 1u];
    }
    --list.count;
}
static u32 before(const char* a, const char* b) { while (*a && low(*a) == low(*b)) { ++a; ++b; } return low(*a) < low(*b); }
static void read_names() {
    static char names[ENTRIES * ENTRY_NAME];
    int n = op1f_list(&op1f_card_32oz, 0, names, sizeof names);
    if (n == OP1F_NOT_NOW) return;
    char was[ENTRY_NAME];
    u32 had = !is_new();
    for (u32 k = 0; k < (u32)ENTRY_NAME; ++k) was[k] = had ? list.name[list.pick][k] : 0;
    if (list.want[0]) for (u32 k = 0; k < (u32)ENTRY_NAME; ++k) was[k] = list.want[k];
    else for (u32 k = 0; k < (u32)ENTRY_NAME; ++k) list.want[k] = was[k];
    list.count = 0;
    const char* s = names;
    for (int i = 0; i < n && list.count < (u32)ENTRIES; ++i) {
        u32 length = 0;
        while (s[length]) ++length;
        if ((ends(s, ".po32") && !same(s, "grid.po32") && !same(s, "level.po32")) || ends(s, ".wav")) {
            u32 at = list.count++;                // to its place by the alphabet
            while (at && before(s, list.name[at - 1u])) {
                for (u32 k = 0; k < (u32)ENTRY_NAME; ++k) list.name[at][k] = list.name[at - 1u][k];
                --at;
            }
            for (u32 k = 0; k < (u32)ENTRY_NAME; ++k) list.name[at][k] = k <= length ? s[k] : 0;
        }
        s += length + 1u;
    }
    for (u32 i = 0; i < (u32)ENTRIES; ++i) { list.from[i] = 0; list.bad[i] = 0; }
    list.read = READ_FROM;
}
// One file a frame: read at the start and after the disk mode, written a second after the last change
static void files(u32 ms, u32 disk) {
    static u32 was_disk;
    if (disk) { was_disk = 1; return; }
    if (was_disk) { was_disk = 0; list.read = READ_LEVEL; }
    if (list.read == (u32)READ_LEVEL) {
        u32 n = 0;
        ++list.read;
        if (!(list.left & 2u) && op1f_read(&op1f_card_32oz, 0, "level.po32", &n, 4) == 4 && n >= 1u && n <= 100u) send_level = n;
        return;
    }
    if (list.read == (u32)READ_RATIO) {
        u32 n = 0;
        ++list.read;
        if (!(list.left & 4u) && op1f_read(&op1f_card_32oz, 0, "ratio.set", &n, 4) == 4 && n <= 1u) ratio_lock = n;
        return;
    }
    if (list.read == (u32)READ_GRID) {
        ++list.read;
        if (list.left & 1u) return;               // changed since: what is here is the newer
        int got = op1f_read(&op1f_card_32oz, 0, "grid.po32", &kept_layout[GRID], sizeof(Kept));
        if (got < (int)sizeof(Layout) || grid_layout().mark != (u32)PO32_MARK) clear_kept(GRID);
        return;
    }
    if (list.read == (u32)READ_NAMES) { read_names(); return; }
    if (list.read < (u32)READ_DONE) {             // which WAV file each came from, one a frame, if there is a WAV file at all
        u32 waves = 0, n = list.read - READ_FROM;
        for (u32 i = 0; i < list.count; ++i) waves |= is_wave(i);
        while (waves && n < list.count && is_wave(n)) ++n;
        if (waves && n < list.count) {
            if (op1f_read_part(&op1f_card_32oz, 0, list.name[n], sizeof(Layout), &list.from[n], 4) != 4) list.from[n] = 0;
            list.read = READ_FROM + n + 1u;
            return;
        }
        for (u32 i = 0; i < list.count;) {        // a WAV file already read is not shown
            u32 gone = 0;
            if (is_wave(i)) { u32 h = sum_of(list.name[i]); for (u32 k = 0; k < list.count; ++k) if (list.from[k] == h) gone = 1; }
            if (gone) drop_entry(i); else ++i;
        }
        list.read = READ_DONE;
        list.pick = list.want[0] ? list.count : list.pick;
        for (u32 i = 0; i < list.count; ++i) if (same(list.name[i], list.want)) list.pick = i;
        if (list.pick > list.count || (list.pick == list.count && list.want[0])) list.pick = 0;
        list.want[0] = 0;
        pick_changed();
        return;
    }
    if (!list.left || ms - list.left_ms < 1000u) return;
    if (list.left & 2u) {
        u32 n = send_level;
        if (op1f_write(&op1f_card_32oz, 0, "level.po32", &n, 4) != OP1F_NOT_NOW) list.left &= ~2u;
        return;
    }
    if (list.left & 4u) {
        u32 n = ratio_lock;
        if (op1f_write(&op1f_card_32oz, 0, "ratio.set", &n, 4) != OP1F_NOT_NOW) list.left &= ~4u;
        return;
    }
    grid_layout().mark = PO32_MARK;
    int put = op1f_write(&op1f_card_32oz, 0, "grid.po32", &kept_layout[GRID], sizeof(Kept));
    if (put == OP1F_NOT_NOW) return;
    list.left &= ~1u;
    if (put != (int)sizeof(Kept)) op1f_log(2, "../src/main/32oz.cpp", 1, "32oz: grid.po32 could not be written (%d)", put);
}
static void write_soon(u32 bit, u32 ms) { list.left |= bit; list.left_ms = ms; }
static u32 write_kept(const char* file, u32 n) {
    kept_layout[n].l.mark = PO32_MARK;
    int put = op1f_write(&op1f_card_32oz, 0, file, &kept_layout[n], sizeof(Kept));
    if (put != (int)sizeof(Kept)) op1f_log(2, "../src/main/32oz.cpp", 1, "32oz: %s could not be written (%d)", file, put);
    return put == (int)sizeof(Kept);
}

// ---- a transfer read out of a WAV file, or heard
static struct { u32 on, at, seen; Wave w; Po32Ear ear; } tape;       // on: 1 the file's head, 2 its sound
static Heard tape_heard;
static Po32Ear live;                              // the stage's while `listening`
static Heard live_heard;
static volatile u32 listening;
static u32 live_got, live_ms, live_from;

static void pick_changed() { list.loaded = 0; tape.on = 0; }
static void heard_to_peek(const Heard& h, u32 got, u32 from) {
    clear_kept(PEEK);
    kept_layout[PEEK].from = from;
    for (u32 k = 0; k < 2u * PADS; ++k) {
        if (!((got >> k) & 1u)) continue;
        Layer& y = peek_layout().pad[k >> 1][k & 1u];
        for (u32 i = 0; i < (u32)P_COUNT; ++i) y.p[i] = h.p[k][i];
        y.used = 1;                               // no name: it goes by the entry's
    }
}
static u32 bits_of(u32 m) { u32 n = 0; for (; m; m &= m - 1u) ++n; return n; }
// The A bits and the B bits of what an ear has got, as layers_of has them
static u32 layers_got(u32 got) { u32 m = 0; for (u32 k = 0; k < 32u; ++k) if ((got >> k) & 1u) m |= 1u << ((k >> 1) + (k & 1u) * 16u); return m; }
static u32 list_layers() { return listening ? layers_got(live.got) : tape.on ? layers_got(tape.ear.got) : list.loaded ? layers_of(PEEK) : 0u; }
static char list_word[28];
static u32 list_word_ms;
static void list_say(const char* t, u32 ms) { u32 i = 0; for (; t[i] && i < 27u; ++i) list_word[i] = t[i]; list_word[i] = 0; list_word_ms = ms; }
static void say_heard(u32 got, u32 ms) { char t[28]; u32 at = put2(t, 0, bits_of(got)); static const char W[] = " sounds"; for (u32 i = 0; i < sizeof W; ++i) t[at + i] = W[i]; list_say(t, ms); }

static void read_wave(u32 ms) {
    static unsigned char piece[32768];
    const char* file = list.name[list.pick];
    if (tape.on == 1u) {
        for (u32 k = 0; k < 16u; ++k) {
            int n = op1f_read_part(&op1f_card_32oz, 0, file, tape.at, piece, 48);
            if (n == OP1F_NOT_NOW) return;
            for (int i = n < 0 ? 0 : n; i < 48; ++i) piece[i] = 0;
            int r = n < 12 ? -1 : wave_step(&tape.w, piece, &tape.at);
            if (r < 0) { tape.on = 0; list.bad[list.pick] = 1; list_say("no po-32 data", ms); return; }
            if (r > 0) { tape.on = 2; tape.at = 0; ear_start(&tape.ear, tape.w.rate); return; }
        }
        return;
    }
    u32 step = 0, most = 0;                       // a frame of the file, and as many whole ones as fit: at most 6000 a turn
    for (u32 i = 0; i < tape.w.sides; ++i) step += tape.w.size;
    while (most + step <= sizeof piece) most += step;
    u32 left = tape.w.bytes - tape.at;
    int n = left ? op1f_read_part(&op1f_card_32oz, 0, file, tape.w.at + tape.at, piece, left < most ? left : most) : 0;
    if (n == OP1F_NOT_NOW) return;
    u32 used = 0;
    for (; n > 0 && used + step <= (u32)n && !tape.ear.over; used += step) {
        int s = wave_value(&tape.w, piece + used);
        if (tape.w.sides > 1u) s = (s + wave_value(&tape.w, piece + used + tape.w.size)) >> 1;
        ear_frame(&tape.ear, s, &tape_heard);
    }
    tape.at += used;
    if (!tape.ear.over && used) return;
    tape.on = 0;                                  // all its sounds, or its end
    if (!tape.ear.got) { list.bad[list.pick] = 1; list_say("no po-32 data", ms); return; }
    heard_to_peek(tape_heard, tape.ear.got, sum_of(file));
    char to[ENTRY_NAME];
    free_name(to);
    op1f_log(3, "../src/main/32oz.cpp", 1, "32oz: %s: %u sounds of a po-32, kept as %s", file, bits_of(tape.ear.got), to);
    if (!write_kept(to, PEEK)) { list.bad[list.pick] = 1; list_say("no room", ms); return; }
    say_heard(tape.ear.got, ms);
    read_again(to);
}
static void listen(u32 on, u32 ms) {
    if (on) { ear_start(&live, 44100u); live_got = 0; live_ms = live_from = ms; tape.on = 0; }
    listening = on;
}
// What the stage heard: kept when its sounds are over, or when nothing more came for three seconds; given up after five
// minutes of nothing
static void take_heard(u32 ms) {
    if (!listening) return;
    if (live.got != live_got) { live_got = live.got; live_ms = ms; }
    if (!live.over && !(live_got && ms - live_ms > 3000u)) {
        if (!live_got && ms - live_from > 300000u) { listen(0, ms); list_say("heard nothing", ms); list.loaded = 0; }
        return;
    }
    listening = 0;
    if (list.read != (u32)READ_DONE) return;
    heard_to_peek(live_heard, live.got, 0);
    char to[ENTRY_NAME];
    free_name(to);
    op1f_log(3, "../src/main/32oz.cpp", 1, "32oz: %u sounds of a po-32 heard, kept as %s", bits_of(live.got), to);
    if (!write_kept(to, PEEK)) { list_say("no room", ms); return; }
    say_heard(live.got, ms);
    read_again(to);
}
// The picked entry's sounds, read once it is picked
static void peek(u32 ms) {
    if (list.read != (u32)READ_DONE || list.loaded || listening) return;
    if (tape.on) { read_wave(ms); return; }
    if (is_new()) { clear_kept(PEEK); list.loaded = 1; return; }
    if (is_wave(list.pick)) {
        clear_kept(PEEK);
        if (list.bad[list.pick]) { list.loaded = 1; return; }
        tape.on = 1;
        tape.at = 0;
        tape.ear.got = 0;
        list_say("reading", ms);
        return;
    }
    clear_kept(PEEK);
    int got = op1f_read(&op1f_card_32oz, 0, list.name[list.pick], &kept_layout[PEEK], sizeof(Kept));
    if (got == OP1F_NOT_NOW) return;
    if (got < (int)sizeof(Layout) || peek_layout().mark != (u32)PO32_MARK) clear_kept(PEEK);
    for (u32 i = 0; i < 2u * PADS; ++i) peek_layout().pad[i >> 1][i & 1u].name[LAYER_NAME - 1] = 0;
    list.loaded = 1;
}
// Whether a pad's sound says the key and side it was stored from, as "6 a"; else it came from a PO-32, or from a layout
// of the versions that named the sounds
static u32 from_key(const Layer& y) {
    u32 n = 0;
    while (y.name[n] >= '0' && y.name[n] <= '9') ++n;
    return n && n < 3u && y.name[0] != '0' && y.name[n] == ' ' && (y.name[n + 1u] == 'a' || y.name[n + 1u] == 'b') && !y.name[n + 2u];
}
