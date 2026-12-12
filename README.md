# 32oz

**A drum synth engine for the OP-1 Field, after the PO-32's drum voice.** 24 drum sounds across the keyboard, each with an A and a B side and a morph between them, and a choke group; eight factory kits; nine pages of every value the voice has.

32oz is a pack for [open-field](https://github.com/LaP0573/open-field), on an OP-1 Field running **OS 1.7.3**. A card of level 10 with a drum engine that sounds (base 63 or later): it stands in the drum's engine list (shift + T1 on a drum sound) as `32oz`, beside dbox and the drum sampler's kits. The voice is a fixed-point port of Eric Lewis's [libpo](https://github.com/ericlewis/libpo) synth, checked against it on a computer.

## Playing

Pick it on a drum sound that plays the drum sampler (any kit; on a dbox sound, pick a kit first): shift + T1, then `32oz`. The kit the drum sound held stays underneath, unheard: 32oz plays the drum's voices in its place, and the drum sound's level, effect (T3), LFO (T4), sequencers and MIDI work on it as on any drum sound.

Each key from the lowest F plays its own sound, after Teenage Engineering's drum layout: kick, kick 2, snare, snare 2, rim, clap, tambo, tom 1, closed hat, sub kick, open hat, tom 2, tom 3, ride, metal, crash, then conga 1, conga 2, clave, blip, zap, burst, sweep, bass on the keys that layout leaves open. The arrows transpose a kit by octaves; they don't move the sounds along the keys. The key you play last is the one the page edits.

Sequencers and MIDI play the drum's keys, as on any drum sound: each key is its own sound. A hit sounds 1.45 ms after its note (setting a hit up and playing a whole block at once would cost more than the engine declares). Harder notes are louder, as on the drum sampler. The drum sampler's own key settings (pitch, play mode, gain, pan) don't change 32oz's sounds, except that its play mode group can cut a hit.

**Level and distortion.** Level is libpo's curve: 0 dB at about 83, +10 dB at 100, and the output is held to full scale after it, as libpo's is. A long, loud sound at level 100 is driven into that limit: lower the level to about 83 for a clean one.

**Noise.** Each hit draws its noise from a seed of its own. libpo starts every hit from the same one, so two drums sounding together (a hat and a snare) carry copies of one noise a little apart and comb (a phasing): 32oz's hits do not. Everything else in the noise is libpo's, and the tests use libpo's seed.

**Level.** On the drum, 32oz plays about 4 dB louder than it did as a synth engine (the synth's trim no longer comes after it), at or above the drum sampler's kits and dbox. Measured in the emulator, all 24 keys of the deep kit (sensible before its levels were balanced) at full velocity: 32oz peaks at 0 to -6 dBFS a hit, -16.8 dB RMS (as a synth engine, -3 to -14 dBFS, -20.7 dB RMS); a stock kit -5 to -15 dBFS, -25 dB RMS; dbox -1 to -13 dBFS, -21.5 dB RMS.

Up to eight voices, the drum's own. A sound played again chokes its last hit, and so does any other sound of the same choke group (shift and blue on the play page: off, 1 to 4). A choked hit fades out over 5.8 ms, so it never clicks; when all eight are sounding, the unit takes one for the new note. At most four voices with drive or EQ on sound at once (the costliest ones): a fifth fades the oldest of them.

## The play page

| Knob | Corner | Does | With shift |
| --- | --- | --- | --- |
| **morph** (blue) | top left | From A to B. In the first third it picks A for editing, in the last third B | choke group: off, 1 to 4 |
| **pitch** (ochre) | bottom left | The tone's pitch | mod amount |
| **decay** (grey) | top right | The tone's decay | noise decay |
| **balance** (orange) | bottom right | Tone to noise | noise filter freq |

A click of blue swaps the side being edited (`edit a` / `edit b` under the name). Playing a new sound picks the side its morph is nearer. In the middle: the morph rail, and a strip of the 24 sounds that lights as they play, the edited one marked.

## The advanced pages

T1 opens them; T2 and T3 go back and forth, T1 goes back to play, T4 names the sound. Each page edits the side picked, with ochre, grey and orange; blue still turns the morph. A drawing of the edited sound runs across the top.

1. **tone**: wave (sine, triangle, saw), pitch
2. **tone env**: attack, decay
3. **pitch mod**: mode (decay, sine, noise), rate, amount
4. **noise filter**: mode (low, band, high pass), freq, q
5. **noise env**: mode (exp, linear, mod), attack, decay
6. **mix and level**: balance, drive, level
7. **eq**: freq, gain
8. **velocity**: how much velocity moves the tone's level, the noise's level and the pitch mod's depth (libpo's, as the PO-32's: tone and noise are loudness, mod is the pitch sweep; 0 in the factory kits). At 0, 32oz plays every hit at full level; the unit itself still scales each voice by its velocity after the engine, as it does for every engine, with the curve picked on the SYS page
9. **load kit**: ochre picks one of the eight factory kits; an ochre click loads it into this drum sound, replacing all 24 sounds

**Naming** (T4): blue moves the cursor, ochre picks the letter, orange makes room or takes a letter away. T1 keeps the name, T4 cancels. 23 letters at most.

## Kits

The eight factory kits, sensible, dust, metal, tight, boom, glass, noise and lo-fi, load from page 9 (a drum engine has no sounds of its own in the sound browser). A drum sound that holds no 32oz kit yet plays sensible. Sensible replaces version 1's deep kit: the same sounds, with each one's level balanced by ear on an OP-1 Field (the A sides; the B sides are deep's). A drum slot holds its own edited kit and keeps it (open-field's keeps, under `32oz_*`), saved half a second after an edit. A kit kept before choke groups existed reads with no choke, and keeps its old key order: load a factory kit from page 9 to get the new layout.

## What was tested

On misterairplane’s OP-1F:

- Version 2, on the drum (in the emulator, base 72; and on the OP-1F, base 0.49): the pack loads as entry 32 of the drum's engine list and its eight voices play; the page stands in on drum sounds 1 and 2; all 24 keys sound on two drum sounds riding it; an edit on the play page (pitch) held. The levels above. Cost: 41,061 cycles at most in a block, 32 blocks over the declared 40,000 in 17 s while all 24 keys were played, far under the switch-off line (twice the declared and 20,000 more).
- Version 1, as a synth engine: the pack loads, its page is made and stands in; 32oz picked from the engine list; the play page, all advanced pages, shift labels, morph, side picking and naming (edit, keep) driven by keys and knobs and looked at on screen.
- Load kit (page 9), page 8 at 0 in the factory kits, the new key layout (snare 2 on the G sharp, bass on the top E), and a choke group set with shift and blue, looked at on screen. A closed hat and an open hat in group 1: the open hat's tail is gone within 30 ms of the closed hat, by the fade.
- A factory kit loaded from page 9; all 24 keys hit the right sound; the endless sequencer (a walk through all 24 sounds, and a sequence of four-note chords) and finger hit the sound of each note (282 hits, none wrong); with portamento at 8192 the 24 keys still hit their own sounds. The pattern sequencer could not be started from the emulator's scripts, so it is untested; the recorded output has the hits at about -4 dBFS peak, no clipping, no DC, and silence after.
- Cost: declared 40,000 cycles a voice block. With the deep kit, then editing: 37,381 at most, 21,789 on average, 0 over. The boom kit (drive and EQ on every sound) has reached about 45,000 in a block, under the base's switch-off line (twice the declared). The four-shaped-voice limit bounds the total.
- On a computer, against libpo 2.1.0's float voice (`32oz/tests/check.sh`): the 15 designed patches at two velocities within 0.5 dB of libpo's loudness in every 10 ms, and a sweep of every value from 0 to 100 on each of them (6,090 hits) within 1 dB in all but 41. What is left is where no two voices can agree sample for sample: the noise pitch modulation, a pitch swept past half the rate (it folds back, as libpo's does), heavy distortion of a near-silent tail, and resonances at 20 Hz, where libpo's own float is unsure; 9 of the 25 random patches are of that kind. A double-precision filter decided the 20 Hz cases: 32oz and libpo both within a few dB of it.
- Fixed by that comparison: 32oz's filters (noise and EQ) at a low frequency with a high Q or a big boost rang on by themselves (a noise filter at 20 Hz ran to full scale; an EQ tail stalled at -33 dB and was then cut); strong distortion (above about 86) flipped a loud hit's sign; a pitch past half the rate went silent; the unit's noise was not libpo's. All four are libpo's now; it costs about a tenth more (the boom kit: 48,800 cycles at most, 26,300 on average, against 45,000 and 23,500).

## Building

With open-field cloned beside this repository:

```bash
python3 -I build.py --open-field ../open-field
```

`tools/gen_32oz_tables.py`, `gen_32oz_face.py` and `gen_32oz_kits.py` make the tables, the page's places and the kits. `32oz/tests/check.sh <libpo checkout>` runs the comparison.

## Credit

- The voice: [libpo](https://github.com/ericlewis/libpo), Eric Lewis (MIT).
- open-field, its base and build tools: Faust ([LaP0573/open-field](https://github.com/LaP0573/open-field), MIT). `build.py` is adapted from it.
- The layout of the controls follows Hundekraft's Gin.

Not affiliated with Teenage Engineering. "OP-1", "OP-1 Field" and "PO-32" are Teenage Engineering's names. No firmware or unit files are in this repository or in `32oz.pack`: the page is drawn by the unit in its own font.
