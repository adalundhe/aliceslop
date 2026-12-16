# Nell in rain

[Save the six matched lip pairs](https://github.com/adalundhe/aliceslop/raw/refs/heads/main/OrraMetal/Studies/CharacterLight/Rain/Lip-Frames.html) for a frame-by-frame comparison of C and D. D is the softer reflection study. The full film below shows C.

[Play or save the five-second portrait](https://github.com/adalundhe/aliceslop/raw/refs/heads/main/OrraMetal/Studies/CharacterLight/Rain/Portrait.mp4). It shows C as the rain builds. Watch the lower lip as the head starts to turn and the two upper peaks as she blinks at about 3.7 seconds.

[Download the offline viewer](https://github.com/adalundhe/aliceslop/raw/refs/heads/main/OrraMetal/Studies/CharacterLight/Rain/Nell-Rain.html) and open it locally. Select **Face**, **Lips** or **Temple**. Press **B** for the previous sheen and **C** for the revision. The slider compares two versions in place. A shows the earlier rain response before the additional water layer.

![Previous wet look on the left, revised look on the right](Face.png)

## What changed

The bright patch on the temple and the shine at the tip of the chin soften. Small glints remain on the cheek. The upturned lip ridges now reflect the same scene lights as the film on the skin. Nell’s existing moisture at the inner lip stays present under cover. The very dark line between the lips breaks at the corners in both views. That still needs attention.

![Same rain and exposure, close crop of the mouth](Lips.png)

## How to read the images

These are scripted native Metal captures, with software rays, from the same 180-picture run at 3840 × 2160 and a 60 Hz export clock. Each take uses the same 64 assets, camera and simulation. The viewer stores lossless crops of frame 179. The paired still on this page is reduced. The lip crop is at native scale. [Capture details](Receipts.json) include frame 178 as an adjacent check, original and crop bounds, build hashes, camera arguments and the simulation stamp. A changed camera failed the comparison. Each of the nine embedded crops was decoded back to the source RGB pixels.

This is a lighting study based on `6d7a601`. Builds `7fbc0af788ff` and `42b66a7d44af` show the last two material trials. The 214 and preceding 213 dry controls matched at both recorded frames. The 214 wet take cost a median 59.75 ms and a 95th percentile of 72.23 ms on the M5 Max GPU.

## Motion check

The portrait is a native-scale crop of the 300-frame version of C, starting at x 946 and y 12. It preserves all 300 frames at 60 Hz and the source audio. The 1880 × 2056 H.264 copy has no additional grading or temporal filtering. Structural similarity against the same crop of the 4K movie averaged 0.9892 with a minimum of 0.9873. The 4K render used `--rain-test --yaw .065 --ev .17 --rays software --width 3840 --frames 300`. Median GPU time was 62.95 ms and the 95th percentile was 72.94 ms. The export clock does not measure live frame rate.

The glints travel with the small turn, but the top two can resemble paired points. Two very short cheek flashes at frames 68 and 222 warrant a closer look. At ordinary viewing size an individual drop is difficult to follow. The movie alone cannot distinguish a fine surface reflection from a moving drop.
