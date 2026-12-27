# 32oz: technical notes

How 32oz works in detail, what was measured, and how to build it. To learn to play it, read [the manual](manual.md).

## Playing

Each key from the lowest F plays its own sound, after Teenage Engineering's drum layout: kick, kick 2, snare, snare 2, rim, clap, tambo, tom 1, closed hat, sub kick, open hat, tom 2, tom 3, ride, metal, crash, then conga 1, conga 2, clave, blip, zap, burst, sweep, bass on the keys that layout leaves open. The arrows transpose a kit by octaves; they don't move the sounds along the keys. The key you play last is the one the page edits.

Sequencers (endless, pattern, finger and the others) and MIDI play the sound of the note's pitch: the lowest F at octave 0 is the kick, and the 24 sounds repeat every two octaves. A hit sounds 4.4 ms after its note: the unit glides every note into its pitch, so 32oz waits two blocks and works out from the three where the pitch is going before it picks the sound.

**Level and distortion.** Level is libpo's curve: 0 dB at about 83, +10 dB at 100, and the output is held to full scale after it, as libpo's is. A long, loud sound at level 100 is driven into that limit: lower the level to about 83 for a clean one.

**Noise.** Each hit draws its noise from a seed of its own. libpo starts every hit from the same one, so two drums sounding together (a hat and a snare) carry copies of one noise a little apart and comb (a phasing): 32oz's hits do not. Everything else in the noise is libpo's, and the tests use libpo's seed.

**Portamento and glide packs.** Each block leaves the same part of the way still to go: next to nothing with portamento at 0, 0.62 of it at 4800, more with more. Three blocks tell which, so the sound is right at any setting (`32oz_note.h`, `tests/note.sh`). A first version took 0.62 as fixed, and with portamento at 0 or veffglide in, about one key in five played a neighbour. While the pitch is still far off or creeping, a key just pressed decides. Tested in the emulator with random keys, fast and overlapping: 609 hits with portamento at 0 and 16000, with and without veffglide, none wrong; the endless sequencer through all 24 sounds is the same with portamento at 0, 4800 and 14000. One limit: a sequence whose first note is exactly an octave from the key you hold plays that key's own drum once.

Up to six voices. A sound played again chokes its last hit, and so does any other sound of the same choke group (shift and blue on the play page: off, 1 to 4). A choked hit fades out over 5.8 ms, so it never clicks; when six are sounding, the oldest goes.

## The play page

| Knob | Does | With shift |
| --- | --- | --- |
| **morph** (blue) | From A to B. In the first third it picks A for editing, in the last third B | choke group: off, 1 to 4 |
| **pitch** (ochre) | The tone's pitch | mod amount |
| **decay** (grey) | The tone's decay | noise decay |
| **balance** (orange) | Tone to noise | noise filter freq |

A click of blue goes to the other side, on every page: the morph jumps all the way to A or to B, so the side being edited (the lighter letter of the rail under the number) is the one heard. An in-between morph is not kept. A click of another knob makes it turn by 0.01, as on the advanced pages. Playing a new sound picks the side its morph is nearer.

## The advanced pages

T1 opens them; T2 and T3 go back and forth, T1 goes back to play; what the four keys do stands on pills where the unit's own pages have them. Each page edits the side picked, with ochre, grey and orange; blue still turns the morph, a ball on a rail from A to B under the number. A drawing of what the page edits stands above the values, each part in the colour of the knob that moves it; it is worked out from the values, so it moves with the knob.

**Decimals.** On the edit pages a knob moves its number by 0.1 with shift held. A click makes it move by 0.01, with or without shift, its decimals in brackets, `58.(93)`, until the next click or another page (blue's click goes to A or B, so the morph's hundredths begin with shift and a click). Otherwise a plain turn moves a whole step and keeps the decimals. Two clicks with shift take them away, to the nearest whole (blue: the morph's). On the play page clicks work the same, for the values with shift too, but shift turns the other four values and has no tenths. The pitch shows its nearest note, `58.9 (d6-)`: + or - when it is over a cent off. A hundredth of pitch is 1.2 cents, so every note has a hundredth without a sign. The values are libpo's 0.0 to 1.0 in 65,536 steps, just as a PO-32 transfer holds them. A kit with hundredths takes about 740 more characters of the 4 KB the unit has a sound for all packs together; with no room for them the kit is kept in tenths.

1. **tone**: wave (sine, triangle, saw), pitch, pan (50 left to 50 right, `c` the middle; each side has its own, and the morph moves between them). A sound in the middle is as loud as it was before pan; to a side, only the other side falls. A hit keeps the pan it started with
2. **tone env**: attack, decay
3. **pitch mod**: mode (decay, sine, noise), rate, amount. In sine, ochre's click turns the ratio lock on or off: while it is on (`rate lock`), turning the pitch, here or on the play page, moves the rate with it, so an FM sound keeps its ratio. It is one switch for every sound, and is kept. The rate it sets is a PO-32's own value; where the PO-32 has none that fast, the pitch stops with `rate limit`
4. **noise filter**: mode (low, band, high pass), freq, q
5. **noise env**: mode (exp, linear, mod), attack, decay
6. **mix and level**: balance, drive, level
7. **eq**: freq, gain
8. **velocity**: how much velocity moves the tone's level, the noise's level and the pitch mod's depth (libpo's, as the PO-32's: tone and noise are loudness, mod is the pitch sweep; 0 in the factory kits). At 0, 32oz plays every hit at full level; the unit itself still scales each voice by its velocity after the engine, as it does for every engine, with the curve picked on the SYS page
9. **po-32**: see below
10. **dumps**: see below

**Copy and paste.** On 32oz's page, hold a key and press lift to copy the side it is on, its values and pan; hold a key and press drop to put the copy on the side that one is on. So A can go to B, of the same sound or of another. With shift, lift copies the whole sound (both sides, pan, morph and choke group) and drop puts all of it there; a whole copy always drops whole. The copy stays until the next lift, and can be dropped on another 32oz kit. A drop replaces what was there and has no undo. With no key held, lift and drop are the unit's.

**Swap.** Hold lift with no key held, then press two keys: their sounds change places, whole (both sides, pan, morph and choke group). Lift still held, the next two keys swap too; let go after one key and nothing changes. Swap them again to go back.

**Numbers.** A sound goes by its key's number, 1 to 24 from the lowest F; it is the key's and stays when sounds are copied or swapped. The factory kits' kinds (kick, snare and so on) are only in this text and in `tools/gen_32oz_kits.py`. Up to the version before, sounds had names, kept under `32oz_n`: they are no longer read, and are taken away when the kit is next kept.

**Naming** a dump (T4 on page 10) is the unit's own way: the name is made where it stands, blue moves along it, ochre changes the letter, T1 is ok, T2 next, T3 cancel, T4 deletes a letter. 12 letters at most.

## The PO-32 page

Page 9 has a PO-32's sixteen pads, four by four, with a line between its columns: the pads of a column cut each other off on a PO-32. A pad's left half is its A layer, its right half its B. One half is picked, with a blue arc beside it.

| Control | Does |
| --- | --- |
| **grey** | Turn: picks half a pad, 1 A, 1 B, 2 A and so on; on the right, the key and side its sound was stored from (`6 a`), or `filled` for a PO-32's. Click: plays it |
| hold a key + **T4** (store) | Puts that key's sound, from the side it is on, into the picked half. Any side goes into any half |
| **shift + T4** (clear) | Empties the picked half. Held for two and a half seconds, all the pads: the pill fills with red |
| **ochre** | Turn: picks a layout or a dump of page 10, or `+ new`. Click: loads it over the pads; on `+ new`, empties them, after a second click if they hold sounds. Hold for two and a half seconds: keeps the pads there. The page always comes up with the entry the pads are from, or `+ new` |
| **orange** | Turn: the level it sends at, 1 to 100. Hold for two and a half seconds: sends the pads to the PO-32. Press while it is sending: stops |
| **blue** | Morph, and its click A or B, as everywhere |

A bar fills while a knob is held; letting go before it is full does nothing. The pads as they stand are kept over a restart, and so is every layout, in the folder `32oz` of the disk mode (a `.po32` file by the name the list shows; `grid.po32` and `level.po32` hold the pads and the level).

**Sending.** Put the PO-32 into its receiving mode, then hold orange. The kit goes as sound, a modem's tone, out of everything the OP-1 plays through: a cable into the PO-32's line in, or the speaker beside its microphone. The level starts at 15; turn it up if the PO-32 does not hear it, down if it is too loud. All other sound is silent meanwhile. It takes about a third of a second a layer, 12.6 seconds for all 32. After the sounds, each pad sent has the PO-32's own two knobs put back, the pitch to its middle and the morph to A (to B where only a B was sent), since a PO-32 keeps both for each sound and plays it moved by them. Patterns hold a pitch and a morph for each step too, and those stay. Only layers with a sound are sent, so the PO-32 should keep its own sounds on the others. Patterns are not sent, nor pan, names, morph and choke groups, which a PO-32's sound does not have.

## The dumps page: a PO-32's sounds, taken in

Page 10 holds the kept layouts and the dumps, numbered `01` and up as they come, with the picked one's sounds shown on sixteen pads. T4 names the picked one, shift and T4 deletes it (it asks, and takes a second press of T4; T3 cancels).

| Knob | Does |
| --- | --- |
| **ochre** | Turn: picks an entry. Click: loads it; on the last one, `+ new`, there while the pads hold sounds, keeps the pads of page 9 as a new layout |
| **grey** | Where a load goes: the keys or the pads |
| **orange** | Click: receives a transfer, or stops |

**A WAV file** of a PO-32's transfer, copied into the folder `32oz` in the disk mode, stands in the list. Picked, it is read a piece a frame, in a few seconds, and kept as a `.po32` file, which takes its place in the list. 16, 24 or 32 bits or 32-bit floats, 16 to 192 kHz, one or more channels.

**By ear**, 32oz listens to all the OP-1 plays: its input when that is on, or a tape with the transfer on it, played at its normal speed. It goes on listening while you are on other pages, for up to five minutes. The dump is kept once its sounds are over.

**Onto the keys**, the sixteen sounds go on the sixteen lowest keys in order, A and B both, in the kit of the slot shown; the other eight keep theirs. A sound with one side only gets it on both. They start with the morph at A, the pan in the middle and no choke group. Patterns are left out.

## Kits

The unit's sound list gets eight 32oz sounds, one per kit: deep, dust, metal, tight, boom, glass, noise, lo-fi. A slot holds its own edited kit and keeps it (open-field's keeps, under `32oz_*`), saved half a second after an edit. A kit kept before pan existed reads with every sound in the middle. A kit kept before choke groups existed reads with no choke, and keeps its old key order: pick a factory kit from the sound browser to get the new layout.

## What was tested

On misterairplane’s OP-1F:

- The pack loads, its page is made and stands in; 32oz picked from the engine list; the play page, all advanced pages, shift labels, morph, side picking and naming (edit, keep) driven by keys and knobs and looked at on screen.
- Page 8 at 0 in the factory kits, the new key layout (snare 2 on the G sharp, bass on the top E), and a choke group set with shift and blue, looked at on screen. A closed hat and an open hat in group 1: the open hat's tail is gone within 30 ms of the closed hat, by the fade.
- Swap: two sounds, two pairs in one hold of lift, the same key twice, let go after one key, after a restart, and copy and paste beside it.
- 72 keys struck 25 to 300 ms apart, alone and beside 30 other packs, and an octave down: every one its own drum in its own octave.
- A factory kit; all 24 keys hit the right sound; the endless sequencer (a walk through all 24 sounds, and a sequence of four-note chords) and finger hit the sound of each note (282 hits, none wrong); with portamento at 8192 the 24 keys still hit their own sounds. The pattern sequencer could not be started from the emulator's scripts, so it is untested; the recorded output has the hits at about -4 dBFS peak, no clipping, no DC, and silence after.
- Cost: declared 40,000 cycles a voice block. With the deep kit, then editing: 37,381 at most, 21,789 on average, 0 over. The boom kit (drive and EQ on every sound) has reached about 45,000 in a block, under the base's switch-off line (twice the declared).
- On a computer, against libpo 2.1.0's float voice (`32oz/tests/check.sh`): the 15 designed patches at two velocities within 0.5 dB of libpo's loudness in every 10 ms, and a sweep of every value from 0 to 100 on each of them (6,090 hits) within 1 dB in all but 41. What is left is where no two voices can agree sample for sample: the noise pitch modulation, a pitch swept past half the rate (it folds back, as libpo's does), heavy distortion of a near-silent tail, and resonances at 20 Hz, where libpo's own float is unsure; 9 of the 25 random patches are of that kind. A double-precision filter decided the 20 Hz cases: 32oz and libpo both within a few dB of it.
- Fixed by that comparison: 32oz's filters (noise and EQ) at a low frequency with a high Q or a big boost rang on by themselves (a noise filter at 20 Hz ran to full scale; an EQ tail stalled at -33 dB and was then cut); strong distortion (above about 86) flipped a loud hit's sign; a pitch past half the rate went silent; the unit's noise was not libpo's. All four are libpo's now; it costs about a tenth more (the boom kit: 48,800 cycles at most, 26,300 on average, against 45,000 and 23,500).

Version 2, in the emulator on base 88 (open-field 0.58):

- Pan: 25 to the left puts the right side 6 dB down, 50 silences the other side; A at 50 left and B at 50 right are in the middle at morph 50; a sound in the middle is as loud as in version 1 (six sounds). Pans come back after a restart, and a kit kept by version 1 loads with every sound in the middle.
- Decimals: tenths, hundredths, plain turns that keep them, the double click, the notes, and factory kits in whole numbers, looked at on screen; hundredths kept over a restart, and a kit kept in tenths when the sound has no room. On a computer, every hundredth comes back as itself, through a PO-32 transfer's 16 bits too, and the values of kits kept by earlier versions stay as they were.
- Hard pan with the unit's effects off: nothing on the other side. The unit's fazer brings most of it back, and wagons 24, when installed, about -26 dB.
- The room on the play page: hits of all kinds, several at once and in quick succession, looked at on screen. Redrawing only what changes gives the same picture as drawing it all (3,000 random hits, on a computer). About 4.7 ms a frame, 10 ms at most. The edit pages' drawings, clicks on the play page and blue's click moving the morph, looked at on screen.
- The PO-32 page: picking halves, storing an A sound into a B half, clicking to hear a half, keeping a layout after two and a half seconds, the level, and sending, looked at on screen. Clearing, loading, stopping a transfer and the pads back after a restart were looked at in the build before.
- The transfer: libpo's decoder read every layer, with the right values, from the emulator's recorded output, with the unit's effects off and on. On a computer (`32oz/tests/transfer.sh`): the bytes are those of libpo's own builder, and full, half, single and random layouts decode clean, 40 dB down, in noise and with the clock 0.05 % off. A kit sent from an OP-1 Field arrived on a real PO-32, with some drums at another pitch: the PO-32 keeps a pitch and a morph knob for each drum, which are now sent back to their middle and to A. Whether the pitches match since then has not been checked on a PO-32. A transfer costs up to 10,400 cycles a block, a clicked half about 42,000 while it sounds, as one voice of the engine does (44,000 declared).
- Copy and paste by side, A to B of one sound, and whole with shift. Before that: a sound lifted from one key and dropped on another plays and shows the same there, the other keys keep theirs, and lift or drop with no key held changes nothing.
- The triangle's clicks: hits near pitch 26, mod rate 12, amount 34 on a computer, about half of the 1,875 triangle ones clicking before, none after.
- Cost, the boom kit played fast: 48,420 cycles at most, 22,550 on average (version 1 in the same run: 46,817 and 22,013).

Version 2's dumps, list and kits, in the emulator on the same base unless it says otherwise:

- Three real PO-32 dumps (44.1 kHz stereo, two of 16 bits and one of floats) and 72 made transfers (four rates, quiet, noisy, a clock 0.03 % off), on a computer (`32oz/tests/receive.sh`): every sound with the same values as libpo's decoder gives. A transfer 0.3 % off its speed is not read.
- The same dumps as WAV files in the folder, read and kept; a WAV file with no transfer in it says so.
- A dump recorded from the line input to the tape and played back with 32oz listening: all 32 sounds, the same values again.
- A whole dump played into the line input, with and without a master effect: all 32 sounds, the same values as from its file. **Not yet tried with a real PO-32 or on the unit's own jack.** Listening costs about 7,600 cycles a block.
- Layouts, step by step on screen: an empty one, `+ new` missing on page 10 until a pad is filled, kept from page 10 and from page 9, cleared by the long press and not by one let go early, the question before a filled one is emptied, and the pads' own entry coming back after the list was looked through, stored to, and deleted.
- The list: load onto the keys and the pads, a new layout, naming, delete; layouts kept by an earlier build. Naming a sound. The new pictures and pills, looked at on screen.
- Kits of an earlier version on the disk: all eight brought up to date at the first start, the same as a clean install's; two changed ones and an added one left alone, a deleted one written again; nothing done at the second start.
- The knobs' records: libpo's decoder and builder agree on them, and a send recorded in the emulator reads back with them.
- The ratio lock (`32oz/tests/ratio.sh`): within 0.54 cents of the voice's own formulas with both rates at 10 or more; its switch kept over a restart; a locked patch sent and decoded with its ratio.
- Cost, the boom kit played fast (40 hits, ten a second): 52,405 cycles at most, 23,905 on average.
- The lighter voice: 14,500 cycles on average in fast rolls (22,000 before), and 41,511 at most with six voices of the dearest kind, so the limit of four voices with drive or EQ is gone. Its samples are those of the voice before it, bit for bit, over 90,000 random patches (`32oz/tests/same.sh 04f6a69`).
- Two keys an octave apart pressed together (F A C E F A mashed, 726 hits): each its own drum at its own octave. The first such chord right after the octave keys move can still swap one pair.

## Building

With open-field cloned beside this repository:

```bash
python3 -I build.py --open-field ../open-field
```

`tools/gen_32oz_tables.py`, `gen_32oz_face.py`, `gen_32oz_kits.py` and `gen_32oz_room.py` make the tables, the page's places, the kits and the play page's picture. `32oz/tests/check.sh <libpo checkout>` runs the comparison, `32oz/tests/transfer.sh <libpo checkout>` the transfer's, `32oz/tests/receive.sh <libpo checkout> [WAV files]` the receiver's, and `32oz/tests/ratio.sh` the ratio lock's.
