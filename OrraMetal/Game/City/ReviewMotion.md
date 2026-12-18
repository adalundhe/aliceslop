# Nell on Metal · independent review of Walk B

**13 December 2026 · Hold for revision.** The right boot slides back as Nell stops. The same leg has a one-frame knee reversal beneath the dress. Both defects survive a plausible arm swing and a convincing final stance.

## What the camera shows

The [movie](../Previews/Saint-Orra-Metal-Walk-B.mp4) and [StrideB frames](../Saved/OrraMetal/StrideB/) cover 230 frames at 1920 × 1080 and 60 Hz. Frame numbers start at zero. The framing criticism in [Shadows](Shadows.md) applies to the earlier 165-frame take. B includes the heels and a useful floor marking. The camera still orbits after release.

| Frame · seconds | Read from behind |
|---|---|
| 16–48 · 0.27–0.80 | The heels start apart. The left boot recedes and disappears behind the hem as the right heel comes back. By [0048](../Saved/OrraMetal/StrideB/0048.png) their overlap makes the transfer hard to judge. |
| 76–115 · 1.27–1.92 | The exposed heel changes sides. The bow and flared hem tilt together. The dark pleats conceal the knees and give little sense of a knee passing under the cloth. [Glass.metal](Glass.metal) assigns the whole skirt to the pelvis. |
| 140–180 · 2.33–3.00 | Input ends at 140. The right heel emerges under the hem and retreats towards the viewer as the left gathers. Its lower edge moves from about (983,898) at [0155](../Saved/OrraMetal/StrideB/0155.png) through (1001,916) at [0164](../Saved/OrraMetal/StrideB/0164.png) to (1016,926) at [0180](../Saved/OrraMetal/StrideB/0180.png). The same trace is visible in the encode. Camera motion and perspective prevent inferring slip distance from those pixels. |
| 200–229 · 3.33–3.82 | The feet now look quiet as the street continues moving left. [0229](../Saved/OrraMetal/StrideB/0229.png) hides the earlier slide. This view cannot establish gaze, facial recovery or independent head tracking. |

Heel estimates use the median horizontal coordinate in the lowest five rows of pixels with all RGB channels below 13, in an 80 × 104 crop starting at (965,846). I inspected sequential boot crops from all 230 PNGs, sampled the figure every ten frames, and checked the movie at 3 Hz throughout and 60 Hz from 2.65–2.80 s. Full-speed viewing and live frame pacing still need verification. The earlier GPU timing belongs to a different take.

## What the rig exposes

`python3 -B OrraMetal/tests/boot_contact.py` exited 1. I also ran a temporary 230-frame version of [the same probe](tests/BootContact.cpp), changing the sample count and windows and reading the final pose matrices. Each boot has 1,039 unique points below 3 cm in bind space. The table uses median world XY displacement of the **same** points within 0.5 mm of the flat floor at every 60 Hz sample in each interval. Proximity alone cannot establish load.

| Frames | Region | Continuous points | Drift | Root travel |
|---|---|---:|---:|---:|
| 16–25 | Left forefoot | 5 | 1.46 cm | 1.42 cm |
| 43–48 | Right toe | 4 | 4.18 cm | 8.52 cm |
| 76–82 | Right heel | 3 | 1.29 cm | 11.80 cm |
| 82–93 | Right tread | 27 | 0.19 cm | 21.63 cm |
| 111–129 | Left heel | 3 | 1.74 cm | 35.40 cm |
| 155–164 | Right heel | 17 | 10.69 cm | 4.14 cm |
| 155–180 | Right heel | 17 | 19.10 cm | 4.59 cm |
| 155–229 | Right heel | 17 | **19.48 cm** | 4.59 cm |
| 173–229 | Right tread | 39 | 1.78 cm | 0.00 cm |
| 178–229 | Left forefoot | 4 | 1.15 cm | 0.00 cm |
| 200–229 | Left / right | 40 / 39 | 0.01 / <0.01 cm | 0.00 cm |

The intervals overlap. At 155–229 every retained heel point moved 19.28–19.54 cm, mostly backwards in world X. The root stopped at 173. The other boot first returned to the contact band at 176. [Rig.cpp](Rig.cpp#L400) blends each target into its body-relative resting ankle and corrects height without retaining a stationary world contact. The CPU model is a useful proxy here. [Nell.cpp](Nell.cpp#L139) applies the recorded offsets only to the head. [Glass.metal](Glass.metal#L53) uses boot matrices 11 and 14 alone below 8 cm, and its thigh displacement begins at 49 cm. Future toe articulation will require sampling the deformed tread directly.

**Right knee at 162–164, 2.70–2.73 s.** Transform the right knee bind point (1.2,8.8,49.3) cm through matrix 13 and the model transform. It moves 6.51 cm then 5.85 cm, reversing its forward motion. Flexion stays at 10.38°, 10.51° and 10.83°. Project the hip-to-knee vector perpendicular to the hip-to-ankle axis and normalize it. Its facing-relative forward component goes +0.70, −0.99, +0.54. Inspect the [bend direction blend](../AliceSlop/Source/AliceSlop/OrraLeg.h#L222) as the resting hint takes over. The skirt hides this reversal in the pixels.

Keep the opposing arm motion. Across 60–139 the facing-relative wrist and same-side ankle forward coordinates correlate at −0.89 on both sides. Pelvis, collar and skull travel 12.65, 3.34 and 4.05 cm laterally. The head position follows the moving neck while its local orientation still comes from Listening.

## What the reference clips establish

I rechecked local source frames with FFmpeg. The references support the order of visible events. They supply no absolute slip tolerance or walking speed.

- [Shadows, 30.00–31.87](https://www.youtube.com/watch?v=kGpSWJfX7is&t=30s) at 7.5 Hz shows a low trunk and tucked legs over the stack, then alternating arms. The post and lumber obscure the grip. At [208.0–211.8](https://www.youtube.com/watch?v=kGpSWJfX7is&t=208s) and [686.0–692.8](https://www.youtube.com/watch?v=kGpSWJfX7is&t=686s), 5 Hz, the roof turn runs into a drop and the later landing falls below frame. Camera rotation continues around the standing figure. Neither sequence resolves a planted level stop.
- [Shadows, 10.8–13.0](https://www.youtube.com/watch?v=xsEZiv8DMfo&t=10s), [58.4–61.2](https://www.youtube.com/watch?v=xsEZiv8DMfo&t=58s) and [63.8–66.6](https://www.youtube.com/watch?v=xsEZiv8DMfo&t=63s), 5 Hz. The head and trunk dip before the boots invert, then the arms extend into a hang. A fast pan obscures the catch. Dissolves separate the wall reach and truncate the later roll. Arms spread before the fold. No precise head lead can be timed.
- [Syndicate, 11.1–14.4](https://www.youtube.com/watch?v=AipoSjA0HwM&t=11s) every 0.3 s and [200.8–202.63](https://www.youtube.com/watch?v=AipoSjA0HwM&t=200s) at 6 Hz. The coat obscures the ridge transfer. At the cornice the hands reach high, then the head and chest clear before the hips. The rising camera complicates vertical estimates.
- For the actual stop, compare the [filmed profile, 5.1–6.2](https://www.youtube.com/watch?v=KLk22vSIdR4&t=5s) and [Gamma, 33.6–35.0](https://www.youtube.com/watch?v=Xbtbt5t_NUU&t=33s), both at 10 Hz. The rear foot gathers while the forward foot receives the body, then the hands settle. Gamma keeps the figures in place. The [hip reel, 6.20–7.08](https://www.youtube.com/watch?v=wTZbx6bJP18&t=6s), 12.5 Hz, shows toe-up arrival and trailing heel rise. The [crouch, 10.0–11.6](https://www.youtube.com/watch?v=72i8u83MAmA&t=10s), 5 Hz, maintains a low trunk through the transfer and is a separate gait.

## Acceptance checks in priority order

1. **Block release on the knee reversal and foot slide.** Track each knee direction and position every simulation tick and delivered frame. Fail a forward–backward–forward bend reversal like 162–164. Track each stationary heel, ball and toe patch from acquisition to release. Record peak excursion, cumulative travel, gaps and penetration separately. Fail drift over the current 1 cm limit and report departures from the [1 mm rigid-floor target](../Art/Anatomy/LowerBody.md). Exclude intentional rolling only while support demonstrably transfers.
2. **Challenge the checker.** In a temporary test I shifted the right boot matrix 3 cm horizontally at frame 160 only. The entire original report was unchanged. The test compares endpoints, pools support across sides and ends at 219. Require detection of that excursion, a missing side in double support and a dropped final frame. Allow changing contact points through a valid heel-to-toe roll.
3. **Verify the delivered motion.** Repeat starts, interrupted steps, both braking leads, turns and a full second after both boots settle. Pair a fixed low profile with the player camera using identical inputs. Compare the final GPU tread, knee and hem vertices with city geometry after collision and all deformation. The CPU test stubs city and cast collisions and omits the procession. Inspect the skirt, hands, hair and face through the stop at speed and frame by frame. Measure play separately.

SHA-256 prefixes at inspection were `180a9224cd28` (movie), `b3b469bd69c6` (PNG 0164), `cd0cc00c145e` (rig), `f272da57e53a` (shader source) and `0657141b82f3` (CPU test). The shader source changed during review. The findings concern B only.
