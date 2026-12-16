# Nell in rain

[Download the offline viewer](https://github.com/adalundhe/aliceslop/raw/refs/heads/main/OrraMetal/Studies/CharacterLight/Rain/Nell-Rain.html) and open it locally. Select **Face**, **Lips** or **Temple**. Press **B** for the previous sheen and **C** for the revision. The slider compares two versions in place. A shows the earlier rain response before the additional water layer.

![Previous wet look on the left, revised look on the right](Face.png)

## What changed

The bright patch on the temple and the shine at the tip of the chin soften. Small glints remain on the cheek. The upturned lip ridges now reflect the same scene lights as the film on the skin. Nell’s existing moisture at the inner lip stays present under cover. The very dark line between the lips breaks at the corners in both views. That still needs attention.

![Same rain and exposure, close crop of the mouth](Lips.png)

## How to read the images

These are scripted native Metal captures, with software rays, from the same 180-picture run at 3840 × 2160 and a 60 Hz export clock. Each take uses the same 64 assets, camera and simulation. The viewer stores lossless crops of frame 179. The paired still on this page is reduced. The lip crop is at native scale. [Capture details](Receipts.json) include frame 178 as an adjacent check, original and crop bounds, build hashes, camera arguments and the simulation stamp. A changed camera failed the comparison. Each of the nine embedded crops was decoded back to the source RGB pixels.

This is a lighting study based on `6d7a601`. Builds `7fbc0af788ff` and `42b66a7d44af` show the last two material trials. The 214 and preceding 213 dry controls matched at both recorded frames. The 214 wet take cost a median 59.75 ms and a 95th percentile of 72.23 ms on the M5 Max GPU. This is an exported still comparison. Performance in play, the movement of individual drops and the changing shape of the lip highlights need separate checks.
