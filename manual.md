# 32oz

A PO-32-style drum engine: 24 drum sounds across the keys, each with an A and a B side and a morph between them, choke groups and nine factory kits.

![32oz](thumbs/32oz.png)

## Pick it

On a drum track, hold `shift` and press `T1` for the drum engine list, and pick **32oz**, next to dbox. If the track plays dbox, pick any drum kit first. The kit stays underneath, unheard, and comes back if you pick it again. A new 32oz sound starts on sensible, a kit balanced by ear. The nine factory kits, sensible, deep, dust, metal, tight, boom, glass, noise and lo-fi, load from the ninth advanced page.

Each key plays its own sound, from the lowest F: kick, kick 2, snare, snare 2, rim, clap, tambo, toms, hats, ride, metal, crash, congas, clave, blip, zap, burst, sweep and bass. The key you play last is the one the page edits.

> Harder notes are louder. The drum track's level, effect (`T3`), LFO (`T4`) and sequencers work on 32oz as on any drum kit.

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

Your edits are saved with the drum sound half a second after you make them, so each slot keeps its own kit.
