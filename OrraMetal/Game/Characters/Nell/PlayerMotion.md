# The twelve mechanical Players · 14 December 2026

The warning should read in silhouette, with the moving piece still connected to the frame. [Players.cpp](Players.cpp) uses the same twelve constructions as the street. No motion or geometry was imported from the references.

## Evidence before posing

I inspected these saved image sequences at 2 samples per second. Times use the file’s approximate starting second. They establish staging. Cuts, camera motion and the gaps between samples prevent precise timing or force estimates.

| Inspected sequence | What changes | Test in Saint Orra |
|---|---|---|
| [Bloodborne 00:25–00:31](https://www.youtube.com/watch?v=Vj1DJH20Xco&t=25s) · [sheet](../Saved/OrraMetal/study-Vj1DJH20Xco-25.jpg) | Dark limbs briefly separate against the brighter bridge. When the large body fills the frame, the lower figure disappears into it. | Walk up to the gloves. The face must remain legible as they part. |
| [Resident Evil Village 11:10–11:21](https://www.youtube.com/watch?v=zDwEQEFC30s&t=670s) · [sheet](../Saved/OrraMetal/study-zDwEQEFC30s-670.jpg) | A shallow drawer moves against a stationary lip. A small lit face at the side of a dark corridor comes back into view on the return. | Check whether the press travels visibly relative to its stationary rails. |
| [Resident Evil Requiem 02:33–02:44](https://www.youtube.com/watch?v=dRWvuTGzhyA&t=153s) · [sheet](../Saved/OrraMetal/study-dRWvuTGzhyA-153.jpg) | A figure repeats a small movement behind the counter. A pot conceals much of the action. The view cuts to a door. | An ordinary repeated task can feel disturbing. Test the cue above the foreground occluder too. |
| [Elden Ring 17:32–17:43](https://www.youtube.com/watch?v=JldMvQMO_5U&t=1052s) · [sheet](../Saved/OrraMetal/study-JldMvQMO_5U-1052.jpg) | The framing moves from the feet to a raised silhouette. A brief blurred descent gives way to a longer close view of the gold relief. This is a cinematic. | Let the press wind up and hold its low point. Check the gesture with a fixed gameplay camera. |

In the [human handbell demonstration](https://www.youtube.com/watch?v=xzVJJmkSRU0&t=125s) at about 125–131 s, the bells tip up together, then one hand rises near the face as the other stays by the torso. [The 2 Hz samples](../Saved/OrraMetal/study-xzVJJmkSRU0-120.jpg) informed the stagger between the gloves. Their fingers move with the ceramic palms. They do not use [Nell’s articulated finger rig](../Art/Anatomy/Hands.md).

I also revisited the 3 Hz [Syndicate](https://www.youtube.com/watch?v=AipoSjA0HwM&t=12s) and [Shadows](https://www.youtube.com/watch?v=xsEZiv8DMfo&t=59s) samples. At 12.65–13.98 s the upper body tips across the wall, arms open and the coat trails. The tree hides support. At 59.65–60.98 s the hands hold, a knee rises and the trunk follows the head above the roof. Feet stay obscured. In the [Royal Ballet](https://www.youtube.com/watch?v=Acc5akNgImA&t=9s) samples at 9.75–11.08 s, the arms gather and reopen over the receiving leg. These inform silhouette review only. See [the movement log](../Nell-Movement.md#gallery-ac2325--14-december-2026) for the other three reels.

**Written references.** [CMU, §6.4](https://www.cs.cmu.edu/~rapidproto/mechanisms/chpt6.html) separates lift, dwell and return. [Animation Mentor on anticipation](https://www.animationmentor.com/blog/anticipation-the-12-basic-principles-of-animation/) informed the short opposing stroke. Its [pendulum exercise](https://www.animationmentor.com/blog/follow-through-and-overlapping-action-the-12-basic-principles-of-animation/) informed the lag of the beads and scales. I read the texts without watching their embeds.

## What moves

The four-slot mechanisms described here use a fixed frame with vertex `uv.w = 0`. Values 1–4 select local rigid transforms in the order below. `playerPose` is a pure query on the local form and phase, with identity at 0 and 1. The intended reply cue is at phase 0.65. The simulation must map its actual opening to this point. All angles, delays and excursions are original staging choices. For the hound, `uv.z` indexes the casting frame, `uv.w` identifies a body region or fracture surface and the simulation supplies its own load history.

| Encounter | Moving assemblies in slot order |
|---|---|
| 12 · Kiln Maw | [A steam hound](Atelier/KilnMaw.md) folds its back, vents at one shoulder and springs low. The forefeet arrive separately as the jaw closes. Each planted foot, sliding cylinder and recoil follows its own support or load. |
| 13 · Ravel Mother | [Shuttle and Jacquard cards](https://collection.sciencemuseumgroup.org.uk/objects/co44888) move across and up respectively. Beads swing from the head rail after the throw. |
| 14 · Fifteen Tons | Die, eyes and upper teeth lift 4 cm and fall 10 cm. The wheel rocks about its shaft. [Brown’s beam and wheel](https://507movements.com/mm_145.html) inspired the coupling. No crank linkage is simulated. |
| 15 · Red Signal | Lower then upper arm move to horizontal. The [museum model](https://collection.sciencemuseumgroup.org.uk/objects/co27021/model-of-gregorys-semaphore-signal) uses discrete stops. The copper stays now return to the axle so their ends stay attached. |
| 16 · Census of One | Each leaf bank turns away from the spine. The eye and crown roll together. |
| 17 · Mute Exchange | Central horn and three successively wider pairs tilt on the row of sockets, outside first. Plugs remain in place. |
| 18 · Half-Fare | Three ribbons with their printed lines lift from the slot one after another. The ground wheel stays put. |
| 19 · Night Assize | The [beam](https://collection.sciencemuseumgroup.org.uk/objects/co58198) tilts. Two suspended pans counter-rotate around the travelling hooks with a small residual swing. This signals timing only. World east and west cannot be inferred from the local beam as the actor turns to face Nell. |
| 20 · Hollow Overture | Four groups of pipes sink into their sleeves. Fixed collars retain the original trim. |
| 21 · Last Applause | Two palms open around the wrist axles. Two wheels counter-rotate on those same axles. |
| 22 · Apology | The [fan](https://www.metmuseum.org/art/collection/search/461196) swings about the lower pin. Three masks nod in succession in that moving frame. |
| 23 · Third Balcony | The [paired glasses](https://collection.sciencemuseumgroup.org.uk/objects/co433918/pair-of-expanding-opera-glasses-in-imitation-leather-case) pan together. The upper wheel reverses against the scan. |

## Try to disprove the cue

The warnings-as-errors syntax check and local formatter passed on the isolated translation unit. A source-only negative control removed the moving assignment in the signal constructor in memory. A scan for any moving assignment per form rejected that copy and accepted the source. It cannot detect a missing individual cuff, swapped pan IDs or shader errors.

At phase 0.65 the hound must have closed its jaw and started its own loaded recovery. Use [KilnTest](tests/KilnTest.cpp) to compare the witness on the lower jaw after a hit and an empty bite. For Night Assize, transforming either bind hook (0, ±102, 222 ± 14) by its pan and by the beam must produce the same point. The positive-Y hook drops from 236 to about 208.59 cm. An identity transform substituted for its pan misses by over 27 cm. These are independent geometric predictions.

Following [the engine review](IdTech.md#5-verify-final-geometry-and-temporal-history), test the indexed vertices in both light and camera projections, including previous positions and rotated normals. Check pipe overlap, press clearance, moving pieces against Nell, early reply, cancellation, delayed input, both rounds and a second encounter in the same view. Recheck at game distance with emission hidden. This source pass has no live or GPU result.

## The Last Applause · new pursuit, December 14

The face and movement are original. The old attached glove pose, scarlet trim, pasted white eye and O-shaped mouth in the supplied screenshot were specific failures. The reach has to come at Nell with an independently suspended second hand still making a choice.

Visual evidence inspected as sampled video frames. The two supplied clips were first sampled at 1 Hz and the following spans at 8 Hz.

- [First hand encounter](https://www.youtube.com/watch?v=u8-tJveJNnY&t=50s), 50–54.875 s. One hand goes high beyond the upper edge, its shadow crosses the player and the palm reads flat at 53.125–53.75. A flash obscures contact. The second armature stays suspended. At 112.5–117.375 the closed hand grows rapidly toward camera (114.375–115.25) and opens in recoil against a bright ring. At 135–139.875 a dark crossing motion needs a broad readable leading edge. Take the stagger, separate anticipations and delayed opening on recovery. Do not rely on the contact flash.
- [Second encounter](https://www.youtube.com/watch?v=pCvbs3Xj8Ko&t=57s), 57.5–60 s low wrist against a high luminous edge, 60–60.875 wrist leads the fingers up, 63.5–64.875 descent and pause. At 75–77.5 the forearm dominates as the head leaves the frame. At 82.5–85 the bright edge sweeps through smoke. Exact contact is hidden. Preserve a readable edge, a held load and the change of finger attitude during withdrawal.
- Human movement. [Opening and curling](https://www.youtube.com/watch?v=1b6sc4VwFek) fingers begin closing before the thumb crosses. [Forehand](https://www.youtube.com/watch?v=qI-xzEAaSs0&t=7s), 7–11 s, leads across the support line. [Bag work](https://www.youtube.com/watch?v=y5WVTIy6sUQ&t=16s), 16–18.9 s, alternate reach and retraction in slow motion. [Wiping](https://www.youtube.com/watch?v=9CPLW4E1nDg&t=10s), 10–14 s, sustained palm contact during lateral motion.
- Demonstration. [Blender hand study](https://www.youtube.com/watch?v=pdMc4E4qLp0&t=12s), 12–23.5 and 39–45 s, follow the changing dorsal contour in curl and opening, then the rotating palm. [Overlapping motion](https://www.animationmentor.com/blog/follow-through-and-overlapping-action-the-12-basic-principles-of-animation/) is a text reference for separating the wrist and digits.
- Game comparisons. [Sekiro](https://www.youtube.com/watch?v=26B8VI-QNok&t=153s), 153–164.5, folded mass drops across a lateral streak. [Bloodborne](https://www.youtube.com/watch?v=v0ShSbZkkXY&t=340s), 340.6–342.9, shoulders fold over partly obscured steps. The small overlapping pieces must follow a clearly legible large movement.
- [Finger and thumb anatomy](https://pmc.ncbi.nlm.nih.gov/articles/PMC10296280/) and [variation in flexion](https://pubmed.ncbi.nlm.nih.gov/21452110/) constrain the distinction between flexion, thumb opposition and spreading. Timing and any compliance of these enlarged, severed hands are animation decisions. The clips supply no masses, neurological latency or forces.

Simulate contacts at 120 Hz, retain each locked target in camera history, and use the same joint palette to move the visible fingers, their shadows and the gameplay contact hull. The two calls pair a lateral strike and fist, then a slap and downward palm. A cinematic orbit alone cannot test the evasion window. See [the review](CharacterReview.md).
