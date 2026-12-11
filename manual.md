# 32oz

A PO-32-style drum synth engine: 24 drum sounds across the keys, each with an A and a B side and a morph between them, choke groups and eight factory kits.

![32oz](thumbs/32oz.png)

## Pick it

On a synth track, hold `shift` and press `T1` for the engine list, and pick **32oz**. Or open the sound browser: the **32oz** folder holds the eight kits, deep, dust, metal, tight, boom, glass, noise and lo-fi.

Each key plays its own sound, from the lowest F: kick, kick 2, snare, snare 2, rim, clap, tambo, toms, hats, ride, metal, crash, congas, clave, blip, zap, burst, sweep and bass. The key you play last is the one the page edits.

> Keep portamento at 0, so notes from a sequencer land on their own sound.

## The play page

- `blue`: morph from A to B. Press it to swap the side you edit.
- `ochre`: the tone's pitch
- `grey`: the tone's decay
- `orange`: tone to noise balance

With `shift` held:

- `blue`: choke group, off or 1 to 4
- `ochre`: pitch mod amount
- `grey`: noise decay
- `orange`: noise filter frequency

> A sound played again chokes its last hit, and so does any sound in the same choke group: put the closed and the open hat in one group.

## The advanced pages

`T1` opens them, `T2` and `T3` step back and forth, `T1` goes back to play. Each page edits the side picked; `blue` still turns the morph.

1. tone: wave (sine, triangle, saw), pitch
2. tone env: attack, decay
3. pitch mod: mode, rate, amount
4. noise filter: mode (low, band, high pass), freq, q
5. noise env: mode, attack, decay
6. mix and level: balance, drive, level
7. eq: freq, gain
8. velocity: how much velocity moves the tone, the noise and the pitch mod
9. load kit: turn `ochre` to pick a factory kit, press `ochre` to load it over all 24 sounds

> Level 83 is clean; above it a long, loud sound is driven into the limiter.

## Name a kit

Press `T4`. `blue` moves the cursor, `ochre` picks the letter, `orange` makes room or takes a letter away. `T1` keeps the name, `T4` cancels.

## Kits are kept

Your edits are saved with the synth sound half a second after you make them, so each slot keeps its own kit.
