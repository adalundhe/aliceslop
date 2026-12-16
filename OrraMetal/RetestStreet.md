# Bell Street after the lighting change

**Hold for revision.** [G](../Saved/OrraMetal/Bell-G.mp4) reveals the brickwork and separates the railing from the chapel. In [F](../Previews/Saint-Orra-Bell-Street-F.mp4) both recede into black. G also fills the street with almost even blue light. Preserve the arch light and restore contrast across the paving.

## Where the light falls

Matched walk, zero-based frames. Rectangles are native `x,y,width,height` from top left unless stated. Values are median 8-bit luma Y′ from FFmpeg RGB24 with weights 0.2126, 0.7152 and 0.0722.

| Sample | F | G |
|---|---:|---:|
| Brick pier beneath the sign, frame 0, `580,300,48,40` | 10.0 | 57.1 |
| Street nearer the camera / nearer the Beadle, frame 239 | 43.1 / 28.7 | 52.0 / 48.7 |
| Local paving variation in the same two areas | 0.065 / 0.060 | 0.093 / 0.053 |
| Beneath the Beadle’s two boots, frame 239 | 26.7 / 26.7 | 48.7 / 48.7 |
| Just outside those two boots | 26.7 / 26.7 | 50.0 / 50.3 |

Repeat [the paving check](ReviewCity.md) at 1280 × 720 with area filtering, sampling 160 × 100 at `284,506` and `325,330`. Variation is the 90th percentile of absolute differences four rows apart divided by the median. I rechecked [Bloodborne A](Bloodborne.md) frames 0, 180 and 270. At 0 the light breaks over individual stones, scoring 0.454 / 0.360 in the review’s reference areas. Projected size, compression and noise limit comparisons.

The Night Beadle appears to float at 105, 168 and 239. The four ground strips are 13 × 8 at y = 478 and x = 611, 637, 596 and 652. Check the shadow receiver and both soles. Pixels cannot establish a physical gap.

The right lamp at `1224,197,10,31` in G239 stays almost solid yellow. The central 80% spans 0.71 Y′. In one clear chapel pane patch at `1583,215,9,40`, zero of 25,920 samples fell below 20 in either take across frames 168–239.

## The final step

Input ends at frame 168 (2.80 s), later than in [the earlier test](Plant.md). In G the left heel settles near (941,917) at 190. The right heel moves from (985,947) at 190 through (987,934) at 196 to (1014,928) at 208. Both hold within two pixels through 239. Use the median x on the lowest row with ten or more pixels below 17 in all channels, in 65-pixel strips at x = 888 and 971, y = 870–965.

The lift reads in adjacent boot crops. At reduced size it resembles a slide because the toe disappears and the heel merges into shadow. The skirt sweeps with the bow. Its right edge at y = 780–784 moves from x ≈ 1226 at 174 to 1177 at 190 and 1193 at 208 with little visible settling afterward.

Inspect bright specks on the bow at frames 6–8 and beside the right cuff at 20–22. At (1069,532) G gives 20 → 179 → 34 Y′. Check raw frames before attributing this to the renderer.

I resampled [Shadows](Shadows.md) at 30.0–31.6 s every 0.2 s and 208.0–211.2 s every 0.4 s. The trailing coat, separate leg silhouettes and shadow over roof courses clarify travel. In the supplied [drop](https://www.youtube.com/watch?v=xsEZiv8DMfo&t=63s) at 63.9–66.3 s every 0.3 s, arms open before the head and torso fold, with contact partly below frame. In [Syndicate](https://www.youtube.com/watch?v=AipoSjA0HwM&t=200s) at 200.75–202.75 s every 0.25 s, hands reach high before head and chest clear the ledge and feet resume support. The rising camera hides the exact transfer. None establishes level walking cadence.

**Scope.** Offline H.264, 240 frames each at 1920 × 1080 and 60 Hz, zero-based. SHA-256 prefixes F `eabb9478391c`, G `86f9e374d7b9`, reference A `c980bd61216e`. I sampled the films and inspected consecutive G boot crops across frames 165–206. Live pacing, full-speed playback, facial recovery, physical cloth contact and final GPU positions remain unverified here.

## L retest on the same walk

[L](../Saved/OrraMetal/Bell-L.mp4) (`93892d42f305`) clears the repeated lamps and the trail behind the Beadle’s head in frames 130–138. At 134, `804,239,60,14` beside the lamp contains 650 pixels above Y′ 70 in [K](../Saved/OrraMetal/k-streak.png) and zero in [L](../Saved/OrraMetal/l-streak.png), measured in the full movies. A soft shadow now extends left from the Beadle’s boots.

**Ghosting persists on Nell.** In `798,485,25,60` the left arm leaves parallel amber traces. Peak Y′ at 201, 208, 215 and 222 falls from 117 to 98, 81 and 72 in L. G stays near 52. Fading copies of the right heel overlap its shadow during the closing step at 201–208.

The lower left skirt opens over the moving leg at 168–174. At 174 its edge reaches x ≈ 827 against 897 in G, using the median leftmost pixel below 25 in every channel across rows 780–784. In L the edge returns to x ≈ 847 by 190 and stays near 849 from 208 to 239. This shows changed drape. Contact beneath the folds remains hidden.

## M retest

[M](../Previews/Saint-Orra-Bell-Street-M.mp4) (`bc0633a92783`) clears L’s visible arm and heel trails on this walk. The same arm patch peaks at 61 Y′ rounded on all four frames. The heel crosses its shadow once at 197–208. The Beadle and distant lamps stay distinct at 130–138, with zero pixels above 70 Y′ in the sky patch at 134.

In `952,378,164,120` at 98–109, 162–173 and 186–197, the moving hair tips separate against the street without a repeated silhouette. They merge into the dark right sleeve. The outer lock forms an angular loop with a grainy edge, most visible at 188–194. Check those frames in lossless output before assigning a cause.

## O retest

**The portrait starts with speckled brows and lashes.** In [Listening O](../Previews/Saint-Orra-Listening-O.mp4) (`9d3ab629b5f4`), count horizontal neighbours differing by more than 30 Y′ within the screen-right brow at `984,365,160,40`. Frames 0, 12 and 479 give 396, 183 and 62 pairs. [Listening M](../Previews/Saint-Orra-Listening-M.mp4) gives 373, 171 and 66. Inspect the restart at 479 → 0, including the lashes. Compare the same pose with fresh and settled rendering history to separate startup from actual motion.

Both eyes retain small reflections at 188–194. In 34 × 21 patches at `850,433` and `1058,420`, O’s peak Y′ spans 170–174 and 198–204 against M’s 161–172 and 204–209. In both movies the glints disappear under the lids at 220 and 440 and return by 235 and 456. The lamp grazes the screen-left crown at 190 and 275. The [earlier eye and hair review](ReviewFace.md) still warrants a controlled light crossing.

In [Bell Street O](../Previews/Saint-Orra-Bell-Street-O.mp4) (`fd775762e337`), the same arm patch still peaks at 61 on all four samples. The angular loop and grain remain over the right sleeve. At 188–194 the rightmost pixel below 40 Y′ in `1066,426,60,25` moves from x = 1095 to 1105 in O and 1096 to 1106 in M. The paths differ by at most two pixels here. A [turn and stop](../Art/Anatomy/Hair.md) with tracked roots, tips and shoulder would better expose independent hair movement.
