# Saint Orra on Metal · street atmosphere review

**13 December 2026. Hold for revision.** Bell Street has a clear direction of travel. A warm patch crosses the compass and Nell’s shadow turns away from it. Beyond her, lamps and windows appear suspended in dark space. There is little to tell a player which door matters, where the witness stands or how far the street continues. **StrideC clears a serious window flicker in the tested passage.** The street still needs depth, local illumination and evidence from actual encounters.

## 1. Preserve the window fix

Watch the right-hand amber arch in the [original live take](../Previews/Saint-Orra-Metal-Live-Take.mp4) at **3.500 s**. Most of its centre goes black for one frame after Nell has cleared it. The raw [StrideB](../Saved/OrraMetal/StrideB/0225.png) walk also loses pieces of the pane. The two takes follow different camera paths. Movie encoding alone cannot explain both.

Each triple gives consecutive frames. Rectangles are `x,y,width,height` from the upper left in the 1920 × 1080 image. Y′ is display luma on a scale of 0–255. The last column counts pixels below 20 within the rectangle.

| Capture and frame IDs | Rectangle | Median Y′ | Dark pixels |
|---|---|---|---|
| Live take 209–211 | `736,244,19,37` | 76.33 → 6.44 → 76.33 | 0 → 670 → 0 of 703 |
| StrideB 170–172 | `906,242,20,44` | 77.05 → 7.15 → 77.05 | 0 → 551 → 0 of 880 |
| [StrideC 170–172](../Saved/OrraMetal/StrideC/0171.png) | Same | 77.05 throughout | 0 throughout |
| StrideB 224–226 | `760,230,24,50` | 76.05 → 66.63 → 76.05 | 0 → 196 → 0 of 1,200 |
| [StrideC 224–226](../Saved/OrraMetal/StrideC/0225.png) | Same | 76.05 throughout | 0 throughout |

The median misses most of the damage at 225. For frames 176–229 inclusive, track a 26 × 50 interior at `x = round(905 − (frame − 176) × 143 / 53) − 13`, `y = 232`. This follows the unobstructed arch in both walks. StrideB lost **951 of 70,200 samples** in ten frames (186, 188–189, 198–199, 202, 207–208, 215, 225). StrideC lost **zero**. Its minimum was 66.63. The threshold of 20 separates the wall-like holes from this lit pane at this exposure. Keep StrideB as a failing control. For a different shot, track the projected pane and exclude genuine foreground occlusion.

[City.cpp](City.cpp) places the lancet panel 2 cm proud of its wall. At an illustrative 60 m, the original 2 cm near plane and conventional float depth put a head-on 2 cm gap about two representable depth steps apart. The retest follows reversed depth and origin changes. This supports a depth conflict as a hypothesis. Isolating the cause requires changing one variable at a time. Check the material ID before history, the depth and the final colour on the same frame. Repeat on the reverse pass and through a streaming boundary. The original live take still records the earlier defect.

## 2. Light the street the player sees first

The [lighting study](Bloodborne.md) proposes starting at the opera. Address the opening street as well. A well-lit ticket hatch elsewhere would leave this approach unchanged.

- **Window.** I reproduced the study’s three measurements on [reference A](https://www.youtube.com/watch?v=Tvi51MDOZTQ&t=439s) frame 270 and the earlier Stride 164. Smaller A rectangles between grille bars, `695,152,10,17` and `687,311,10,17`, still give 147.64 above and 72.83 below. In [StrideC 229](../Saved/OrraMetal/StrideC/0229.png), the lamp at `606,206,16,24` reaches 189.87 while the arch interiors at `748,242,28,26` and `748,270,28,26` give 76.05 and 77.05. StrideB gives the same values. The distant, smaller opening and different grade preclude a target brightness ratio. A’s hood overlaps the lower window. The separate sconce remains well to its right, so this frame cannot prove a shadow cast by the hood.
- **Paving.** After scaling the Metal frame to 1280 × 720, the bright paving is about 1.51 times the median of the dim paving in **both** A frame 0 and StrideC 229. That ratio alone would pass a visibly flat street. Within each patch I measured the 90th percentile of absolute luma differences four rows apart, divided by the patch median. A gives **0.454 and 0.360**. StrideB and C give **0.069 and 0.068**. Each patch is 160 × 100. The bright patch begins at `284,506` in both views. The dim patch begins at `764,396` in A and `325,330` in Metal. The cameras, projected stone sizes and compression differ. Noise would raise this statistic too. Inspect individual joints and highlights through travel before accepting an increase.
- **Witness.** In C 229 the boots are dark enough to see against the street. The two 8-row strips immediately below them at `405,479,18,8` and `436,479,14,8` both measure 22.30. Flanking strips at `394,479,10,8` and `449,479,10,8` measure 22.37 and 22.30. There is no persuasive local contact cue here. These pixels cannot establish a physical gap. Check sole heights, the receiver and the shadow footprint at matching simulation ticks. Inspect the crown too, as flagged in the [portrait review](ReviewFace.md).

Give Bell Street a recognizable working entrance. Carry a local light across a recessed jamb, one raised lip and the nearest worn paving. Keep the walking line open. Walk across and back at fixed exposure. Shuttering the source should remove its reflection and spill from identified receivers while preserving unrelated light. Track the same stone through the move. Reject detail that crawls over it or a change visible only in a diagnostic view.

## 3. Make the proposed checks discriminating

1. **Block the light.** [Runtime.mm](Runtime.mm) ranks six lights around the camera target. [Glass.metal](Glass.metal) gives the first light 8.2% visibility even in full shadow, and each other light 17% regardless of blockers. The moon term checks height. Compare the direct contribution on both sides of an opaque wall with one lamp toggled, holding the other IDs and ranks fixed. Require the exposed side to respond and the blocked side to remain within repeat-capture noise. Then force a rank exchange with both lights present. Track the same wall and Nell’s hair across it. The lighting diagnostic retains emission and specular response. It cannot isolate direct light by itself.
2. **Prove depth before tuning haze.** The current mist function retains about 10.4% of scene colour at 100 m before tone mapping. Its tint varies with eye height below street level. The extinction coefficient is constant. A canal fog comparison needs independently varied weather and matched camera positions. Save depth, unfogged colour and final output for the same near rail, landing and distant roof. Verify each surface exists before measuring contrast. The current source diagnostic already includes mist.
3. **Test an encounter in place.** The [36-view roster](../Saved/OrraMetal/roster-b.png) shows distinct silhouettes and bright eyes against one repeated street. [Procession.cpp](Procession.cpp) places isolated subjects at the same review mark. In ordinary play, check a street encounter and a sewer encounter from both directions, including an occlusion and the approach from beyond visibility range. Check body separation and contact with the eye glow muted in a diagnostic pass.

## Inspection record

I sampled [A](https://www.youtube.com/watch?v=Tvi51MDOZTQ&t=430s) at local frames 0, 45, 75, 90, 134–135, 165, 180, 210, 225, 240, 250, 270, 330 and 405. Exclude the modal interval. In [B](https://www.youtube.com/watch?v=f3Lu4-gWswY&t=155s), frames 360 and 750 show light breaking over stacked forms, while 570 hides the floor. I checked 0, 90, 180, 270, 360, 420, 480, 540, 570, 630, 690 and 750. The edits and overlays prevent a controlled light comparison. Source offsets of 07:10 and 02:35 are supplied estimates.

FFmpeg 9.0.2, zero-based decoded frame IDs, RGB24, `Y′ = 0.2126 R′ + 0.7152 G′ + 0.0722 B′`. Only the paving test resizes Metal, with `format=rgb24,scale=1280:720:flags=area`. SHA-256 prefixes identify A `c980bd61216e`, B `5809ea26212f`, original live take `fbf9a43ac53f`, StrideB 225 `34ca3d4e6836`, StrideC 225 `f75cbfc7b622`, City `13ec3afcd922`, and the revised Runtime and Glass sources `29fdcfc070f5` and `2a9b3b4e9cd2`. These source hashes identify inspection versions only.

I sampled the 359-frame take at 2 Hz and inspected denser windows including every frame from 207 through 215. The game exports a 60 Hz replay of recorded input. Full-speed play, presented frame times, matched light toggles, weather, final vertex contact and the full city remain unverified here. This review used existing files and ran no GPU jobs.
