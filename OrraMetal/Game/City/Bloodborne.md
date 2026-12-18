# Bloodborne street lighting study for Saint Orra

**Start at the opera entrance.** Give the eye a small, bright point at the ticket hatch, a larger patch of warm silk behind it, then a dark recess under the canopy. Let the light pick out the nearest brass handrail and a few worn stair edges. Nell should pass through that light and leave it behind. The existing Metal street already has amber lamps against blue stone. Its weakest feature is how little the light changes **within** a surface.

## What is visible

**A.** [Street and window, 07:10–07:24](https://www.youtube.com/watch?v=Tvi51MDOZTQ&t=430s). I inspected the local video in Video Understanding and sampled every 15th decoded frame in FFmpeg, with full-size checks at 0, 180 and 270. Times below add the supplied 07:10 offset to local presentation timestamps. The host page did not load, so the offset is approximate. IDs are zero-based display order within the trimmed file. Use the local frame IDs for pixel checks.

| Source time | Frame | Visible evidence |
|---|---:|---|
| 07:10.00–07:12.50 | 0, 45, 75 | A cool pool picks out individual paving stones underfoot. At the right, two recessed door leaves stay dark, with the front edges of their stone surround catching light. Debris and thin plants collect by the edges and between stones. A smaller warm light is visible around the corner. |
| 07:13.00–07:14.50 | 90, 126, 134, 135 | A modal overlay dims the whole picture. It is still visible in 134 and gone at 135. Exclude this interval when judging exposure or a light transition. |
| 07:15.51–07:17.01 | 165, 180, 210 | As the view shifts left, cool glints on the gate line up with broken reflections on the left paving. The pale pool stays behind, sliding to frame right. The lit window reveals more of its face as the stone corner moves aside. No obvious hard cut in these samples. |
| 07:17.51–07:18.34 | 225, 240, 250 | A conversation prompt appears at the lower edge. The character has approached the window. An iron barrier crosses the foreground, with the sill, projecting grille and pane behind it. The glow is concentrated above the head. The alley at frame right stays legible beyond a dark pier. |
| 07:19.01–07:23.51 | 270, 330, 405 | During the hold the small sconce reads brighter than the window. The hood interrupts its lower-left glow. Cool pinpoints along the left rail give way to warm, narrow scroll edges across the front. The brightest and darkest areas occupy little of the masonry. |

**B.** [The Anatomy of Bloodborne, 02:35–02:48](https://www.youtube.com/watch?v=f3Lu4-gWswY&t=155s). I inspected every 30th decoded frame of this separate 60 Hz video essay, including these full-size frames.

| Source time | Frame | Visible evidence |
|---|---:|---|
| 02:41.00 | 360 | Two warm patches rake a worn wall. Thin cool reflections on curved barrel hoops separate the stacked forms below. A dark opening interrupts the light. The editorial title covers part of the wall. |
| 02:44.50 | 570 | A different view has one tiny amber point and a dim glint on a shelf. Most of the floor disappears. A useful warning for an interactive route where the player needs to see steps. |
| 02:47.50 | 750 | Back in the first corner, a dark figure crosses the open floor. The brighter wall and lit hoops still separate the upper and lower groups. Clutter forms a bank on the raised edge and leaves the foreground open. |

This is an edited sequence. The cuts, split screen, overlays and different framing rule out using B as a continuous lighting change or a controlled lights-on/lights-off experiment. The essay's label cannot establish the existence of an invisible light. [Japan Studio's account of the art direction](https://blog.playstation.com/2014/08/13/bloodborne-on-ps4-new-combat-details/) identifies moonlight and local firelight as motifs. Neither source establishes the shadow algorithm, fog implementation, physical light levels, weather state or a target grade. Both excerpts are silent video streams. No sound or movement timing conclusions were drawn.

## Where the current Metal image differs

I inspected raw 960 × 540 frames 0, 92 and 164 in `Saved/OrraMetal/Stride`. Two straight lines in the paving and regularly spaced lamps converge on a broad, nearly featureless blue opening. The warm patch on the left does little to reveal individual paving edges. The nearest right-hand amber arch reads as a flat shape. In 92 and 164 it is hard to tell where the distant figure's boots meet the street.

For a repeatable check, decode A to RGB24 with FFmpeg, then use the same RGB24 output for the PNG. Each value below is median display luma `0.2126 R + 0.7152 G + 0.0722 B` in 8-bit code values. Rectangles are `x,y,width,height` from the top left at native resolution.

| Frame | Bright point | Upper pane | Lower pane |
|---|---|---|---|
| A 270 | 217.0 at `838,274,9,24` | 150.8 at `695,145,40,36` | 74.3 at `695,303,40,36` |
| Stride 164 | 224.0 at `386,106,8,10` | 134.7 at `461,121,16,13` | 134.7 at `461,136,16,13` |

The street lamps and rooms differ in size, distance and construction. The reference patches include grille edges and the Metal window is much farther away. Compression and different display transforms also affect these values. This is evidence of a flat region in this capture. It cannot tell us how much to dim any light. Compare Saint Orra against itself from the same camera before tuning exposure.

### Code to inspect first

- [City.cpp](City.cpp), `lancet`, uses one lit pane colour and one emission multiplier. Carved trim depends on the detail tier. Check the visible building's tier and pane geometry before changing the shader. The screenshot alone cannot identify the mesh that drew that arch.
- [Runtime.mm](Runtime.mm) picks six lights by distance to the camera target and source strength, subject to a height gate. [Glass.metal](Glass.metal), `material`, samples a shadow map for the first one and uses fixed visibility for the other five. The moon term uses elevation in the world to scale its light. A roof above street level can therefore leave the surface looking exposed. Check for light through walls and sudden shadow changes when the nearest source changes.
- `mist` mixes towards a common haze colour by distance and camera height. In the inspected version the original colour's weight at 100 m is about 10% before tone mapping. Check the view along the viaduct before adding fog. A missing skyline and a skyline lost to haze need different fixes.
- [Apple's Metal deferred lighting sample](https://developer.apple.com/documentation/metal/rendering-a-scene-with-deferred-lighting-in-objective-c) separates shadow, normal, depth, specular and light coverage views. Borrow those diagnostics first. A covered pixel can still be behind a wall. A stencil light volume answers a different question from a shadow map. Compare a bounded set of local shadow casters against the current pass before committing to a renderer change.

## Acceptance checks for Saint Orra

These are proposed tests, still pending. Use [Saint Orra's routes and weather](../FieldGuide.md), original architecture and the live character. Start dry with fixed time, lens and exposure. Save raw frames with transforms, active light IDs, weather and performance data. Repeat on the playable camera at normal speed and step through adjacent frames from a 60 Hz recording.

1. **Opera, from the viaduct to the ticket hatch.** Read the entrance from the far approach, then move sideways at the threshold. The ticket lamp, lit textile and dark return should remain distinct in grayscale. At close range identify a moving overlap between rail, curtain and frame. Compare upper and lower pane interiors while excluding ironwork. Shutter the room. Its local light and pane glow should both disappear, leaving the street lamps unchanged.
2. **Workshop corner.** Place worn pulley casings, a folded apron and a stack of paper patterns by the wall. Leave a clear route to the workbench. Inspect the same corner from both directions. A narrow highlight should travel on cast metal while the apron remains diffuse. Turn off the local source and verify that a solid partition already blocks its direct contribution on the far side. Check Nell's face, hair and dress as she crosses the edge of the light.
3. **Street and covered stair.** Walk between adjacent lamps, pause at their rank change, turn and return. Compare the first-light ID, shadow view and final pixels across the handoff. Reject any single-frame shadow jump, sudden whole-wall brightening, bright ghost at the hair edge or detached boot shadow. Verify that street-facing stair noses remain visible from above and below. A uniform fill under the canopy fails the occlusion check.
4. **Quay to upper walk.** Keep the camera poses and change only weather. In dry air distinguish the near rail, opposite landing and far roofline. Under canal fog the far bank should lose contrast earlier at water level than on the high walk. Toggle haze off and inspect the depth buffer if the skyline vanishes. Check a streaming boundary in both directions. Reject an empty vista concealed by fog or a roof that appears abruptly.
5. **Dry and damp paving.** Repeat the same pass with dampness enabled separately. Broken highlights should follow worn stone and collect at drains. Joints and dry sheltered patches should remain distinct. Inspect motion for flicker without a cleanup pass. Record live frame times separately from export rate before accepting more lights or geometry.

**Reproduction.** SHA-256 prefixes at inspection were `c980bd61216e` for A (`Saved/OrraMetal/Research/City-Tvi51MDOZTQ.mp4`, 1280 × 720, 30000/1001 Hz), `5809ea26212f` for B (temporary 1280 × 720 AVC video-only excerpt, format 298), and `5cd2f52b4faa` for Stride 164. FFmpeg `select=eq(n\,270)` selects A's window frame. Count from the start of the trimmed presentation, excluding decoder preroll. The A container reports 480 samples but FFprobe returns 420 displayed frames. The inspected [City.cpp](City.cpp), [Runtime.mm](Runtime.mm) and [Glass.metal](Glass.metal) had prefixes `13ec3afcd922`, `a111774a6361` and `a3fb5f18245b`. These identify the source review independently of the earlier capture. No Metal or Unreal job ran for this study.
