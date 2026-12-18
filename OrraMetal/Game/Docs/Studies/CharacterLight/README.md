# Nell in profile

For the lighting and motion checks, see [the research and results](Process.md) and [Nell in rain](Rain/README.md).

[Download the offline viewer](https://github.com/adalundhe/aliceslop/raw/refs/heads/main/OrraMetal/Studies/CharacterLight/Nell-Skin.html). Save the HTML and open it in a browser. All nine pictures are inside. Choose a view, press A, B or C, or drag the divider. “Native pixels” shows the original crop at its exported dimensions.

![A and C in the same dry scene](Context.png)

## What to look for

A leaves the strip of skin between the loose hair and ear nearly blank. B adds pores, colour variation and faint freckles. C brings out the freckle centres, carries pigment into the turn of the jaw and warms the ear. The lower edge of the jaw in C still has a row of dark narrow marks. The inner ear has a sharp triangular edge. These are work in progress. The image below compares B and C.

![B and C at native resolution](Temple.png)

## How this was checked

These are dry native Metal portrait captures on the M5 Max. They use the original camera and character. The three variants use the same lens and exposure, software rays and 64 input files including the same complexion texture. A loads the additional texture without sampling it. Each take runs 13 pictures at 3840 × 2160 with the 60 Hz export clock. The viewer uses picture 11. [Receipts](Receipts.json) include the next picture, render build IDs, captured image hashes, crop bounds, camera arguments and the common state hash in each set. Source snapshot 17c6b49 with the trial eye and skin work and [the surface generator](../../DermalGrain.py).

The crops were decoded again and checked against the source RGB bytes. Both eye windows and the bridge matched byte for byte on the two three-quarter pictures between B and C. The temple region changed by up to 18 levels per channel. Rain, motion stability and live performance require separate tests.
