# 32oz

**A drum machine for the OP-1 Field that speaks PO-32.** 24 drums across the keys, each with two versions you can slide between, and every part of the sound open to change. It makes its sounds the way a PO-32 does, so it can send your drums to a real PO-32 and take a PO-32's drums in.

![The main screen: a kick and a clap playing](pictures/play.png)

32oz is a pack for [open-field](https://github.com/LaP0573/open-field), on an OP-1 Field running OS 1.7.3. Install it from open-field's install page.

- **[The manual](manual.md)** explains everything in plain words, step by step. It's on your OP-1 too, in the list of packs.
- **[What's new](CHANGELOG.md)** shows what versions 2 and 3 bring, with pictures.

> **Look after your ears.** Some drums can get very loud: level above 83, drive, eq gain and a high q all push the sound harder. Sending to a PO-32 makes a harsh screech, like an old fax machine. Turn your OP-1 down first, and take your headphones off before you send.

## Play it

Pick **32oz** in the engine list (`shift` + `T1` on a synth track), or pick one of the eight kits in the sound browser's **32oz** folder. The lowest F is the kick, and the rest of the drums go up from there.

On the main screen, the knobs change the drum you played last.

| Knob | Turn | With `shift` |
| --- | --- | --- |
| blue | slide between A and B | choke group |
| ochre | pitch | how much the pitch moves |
| grey | how long it rings | how long the noise lasts |
| orange | tone or noise | how bright the noise is |

Click blue to jump straight to A or B.

## Change a drum

`T1` opens the edit pages.

![The tone page, moving in tiny steps](pictures/fine-steps.png)

Click a knob to move in tiny steps of 0.01. The last two digits go in brackets while you do. Click it again when you're done, or hold `shift` as you turn for steps of 0.1. The pitch shows the closest note, so you can tune a drum.

![The pitch mod page with the rate lock on](pictures/rate-lock.png)

**Rate lock** is for bells, metal and other FM-style sounds. In sine mode, click ochre on the pitch mod page. From then on the speed of the wobble follows the pitch, so you can play the sound higher or lower and it keeps its character.

## Let the LFO move it

The OP-1's own LFO can change a drum from hit to hit. Pick the **value** LFO, choose what it changes (morph, pitch, decay, balance, drive, mod amount, noise decay or filter), and set DEST to **FREE**. Each hit keeps the setting it started with. Go easy on drive, because it can get loud.

## Copy and swap

| Copy | Swap |
| --- | --- |
| ![Lifted A](pictures/lift.png) | ![Swap with](pictures/swap-with.png) |
| Hold a key and press `lift`. Hold another and press `drop`. That copies the side you're on; add `shift` when you lift to take the whole drum. | Hold `lift`, press one key, then another. The two drums trade places. |

Drop replaces what was there, and you can't undo it.

## Send drums to a PO-32

![Page 9: the PO-32's 16 buttons](pictures/po-32.png)

Page 9 shows the PO-32's 16 buttons. The left half of a circle is A, the right half is B.

1. Turn grey to pick a half. Hold a key and press `T4` to put its drum there.
2. **Turn your OP-1 down and take your headphones off.**
3. Connect the two with a cable, or put the PO-32's microphone by the OP-1's speaker.
4. On the PO-32, hold `acc` and press `sound`. It says **rcv**.
5. Hold orange for about three seconds, until the bar is full.

![Sending](pictures/sending.png)

A full kit takes about 13 seconds. If the PO-32 doesn't catch it, turn orange up a little at a time. It starts at 15 out of 100, and 100 is far louder. Sending replaces the drums on the buttons you filled, so save them first if you want to keep them.

## Bring in a PO-32's drums

![Page 10: dumps](pictures/dumps.png)

A dump is a recording of a PO-32 sending its drums. Turn the OP-1 down, connect the PO-32 to its input, and click orange on page 10. Then hold `write` and press `sound` on the PO-32. Or copy a WAV recording into the **32oz** folder in disk mode.

You get up to 16 drums, each with its A and B. Load them onto the keys to play them, or onto the pads to send them on. Patterns are left out.

## Good to know

- Up to six drums ring at once. Drums in the same choke group cut each other off, like an open and a closed hat.
- Your changes are saved with each synth sound by themselves.
- Tried on an OP-1 Field, and a kit sent from it arrived on a real PO-32. Bringing drums in was tested with real PO-32 recordings, in an emulator. If something doesn't work for you, please open an issue.

What was measured and how to build it are in [NOTES.md](NOTES.md).

## Credit

- The voice and the PO-32 transfer, both ways: [libpo](https://github.com/ericlewis/libpo), Eric Lewis (MIT).
- open-field, its base and build tools: Faust ([LaP0573/open-field](https://github.com/LaP0573/open-field), MIT). `build.py` is adapted from it.
- The layout of the controls follows Hundekraft's Gin.

Not affiliated with Teenage Engineering. "OP-1", "OP-1 Field" and "PO-32" are Teenage Engineering's names. No firmware or unit files are in this repository or in `32oz.pack`.
