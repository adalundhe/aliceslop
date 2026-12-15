# Nell · Choosing and animating a vault

Use the [rehearsal yard](Yard.md) to compare three passes at the same rail. In the front view, follow which side of each palm the knees pass. In profile, watch when the shoulder passes the hand and how long the chest keeps folding after foot contact.

## What the human references show

The [LAAS-CNRS parkour database](https://gepettoweb.laas.fr/parkour/) pairs footage of five experts with marker and contact data. The times below are approximate observations from the 25 fps [video archive](https://gepettoweb.laas.fr/parkour/videos.tar.gz). I sampled each clip across its duration, then inspected the transfer at 7–10 samples per second. The view can hide the far hand. These notes describe visible movement and do not estimate force from pixels.

| Clip inside the archive | Loading | Crossing | Receiving the weight |
| --- | --- | --- | --- |
| `kv03_PKLP.mp4` | 6.02–6.22 s. Both knees bend as the hips sit back. The hands go forward. At 6.52 the legs are almost straight and trailing as the shoulders come over the bar. | 6.62–6.82 s. The back approaches horizontal. Both knees come up under the ribcage and the heels fold close to the seat. From 6.92–7.12 the arms trail and the feet lower together. | Around 7.22 s the feet arrive. The arms swing forward as the knees bend. At 7.52 the head and chest are still folding. The torso rises through about 8.3 s. |
| `kv15_PKLT.mp4` | 4.20–4.34 s. The crouch deepens. At 4.63–4.77 the legs lengthen and trail while the arms support the moving trunk. | 4.91–5.06 s. Both legs draw under the body. At 5.20–5.34 they extend past the bar as the hands leave it. | The feet arrive around 5.49 s. The athlete remains low through 6.20 s. The recovery differs even between two examples of the same technique. |
| `sv06_PKLP.mp4` | 4.20–4.56 s. A short approach with staggered feet leads into a reach. | 4.68–5.06 s. The legs arrive at different times and the body turns. At 5.18 one leg has already reached well past the bar. | 5.43–5.81 s. The second leg follows and the trunk folds down into a compact crouch. |

In [interviews with parkour coaches](https://jmablog.com/research/mres/read/results-and-discussion), the defining features of the kong are a forward dive, both hands arriving together and a narrow path between the hands. A dash also uses two hands, but the feet lead. Giving a side vault a second palm target would leave the hips and knees on the wrong trajectory for a kong.

The [inverse dynamics study of the kong takeoff](https://doi.org/10.1080/10255842.2020.1714932) started from rest. This matters when adapting the recordings. For a running approach, some of the loading can happen during the last stride. Preserve the order of extension, tuck and release without inserting a full stop. In [Adams's landing-force experiment](https://jmablog.com/research/pkvs/read/results), both peak vertical force and peak braking force depended on the combination of vault and landing style. A continuing run and a stop merit separate exits. The experiment reports low reliability for some combinations, so its peaks are unsuitable as fixed game constants.

## Choices for Nell's rig

These are design and review criteria. The numbers in the clips describe those particular trials. Nell's speeds, thresholds, grip limits and timings are gameplay tuning.

| Candidate | Conditions to check | Motion to inspect |
| --- | --- | --- |
| Supported step | Low speed, a reachable hand contact and room on top for the other foot | The planted hand and opposite boot stay still on the obstacle while the free leg passes. The hips stay low until the receiving foot can carry weight. |
| One-hand side vault | One usable palm, forward drive, a load-bearing top and lateral space for the legs and hem | The shoulder tips over the palm. Both knees travel on the free side. The free arm counterbalances. Release into a bent receiving leg without a second impulse off the top. |
| Two-hand forward vault | Both palms available, room for two contacts and the tucked dress, an aligned approach and a clear exit | Plant both hands in the same beat. The hips rise behind the shoulders. Let the knees come forward together, then lower the feet beyond the far lip. Both arms recover after release. |
| Broad deck or high ledge | A usable platform on top, or a lip too high to pass in one movement | Transfer to a compact supported crouch on the deck. Use a catch and climb if the feet cannot reach it directly. |
| Reposition | Unstable support, blocked exit, insufficient reach or a recent turn with excessive sideways drift | Preserve the player's direction as the lead foot brakes. Leave a clear path to try again. |

### Reusable checks

1. **Resolve the approach in the obstacle's frame.** Measure the velocity and acceleration into the face and along it. A fast sideways pass can have little forward drive. Forecast the time to contact from the remaining distance. Account for residual sideways motion after a recent turn.
2. **Check each contact separately.** Confirm that each available palm can reach a stable patch, that a step has a boot-sized support, and that the far floor has room for the chosen exit. Use separate checks for obstacle depth along the path, width across it and free space on the side of the sweep. Anchor loaded contacts to the support, including any motion of the support itself.
3. **Separate moisture, load and support.** A [shoe–surface experiment](https://pubmed.ncbi.nlm.nih.gov/24267270/) measured a strong effect of tread on fluid pressure during slips. [Bare fingertip measurements](https://pubmed.ncbi.nlm.nih.gov/19428531/) found a curved relationship between moisture and friction that changed with normal force. Neither experiment measures Nell's leather gloves on soaked timber. Tune boot traction, palm grip, structural stability and [retained water in the dress](YardCloth.md) independently. A dry glove can still meet a loose rail.
4. **Check the whole envelope.** Follow both boot meshes, knees, elbows, head, carried objects and hem through the crossing. A folded skirt can brush the crown while the ankles clear it. On the far side, carry the same world-space heel target into the gait and check for a backward step in the first grounded frame.
5. **Review the recovery at real speed first.** Look for the ankle, knee and hip accepting the impact, followed by the trunk and arms. Replay at half speed with joint markers to locate a jump in angle, an early palm release or a frozen shoulder. Test a stop and continued travel against the same approach.

The LAAS dataset credits Galo Maldonado, François Bailly, Philippe Souères and Bruno Watier for their work on landing momentum, and Galo Maldonado for the [parkour motion thesis, figure 2.24](https://utheme.utoulouse.fr/files/original/f601388b15f9a867f2fc538bb3b04c642acf0023.pdf#page=84).
