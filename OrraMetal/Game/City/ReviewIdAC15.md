# AC15 renderer review

Source inspection only. The tests below are proposals. No build, capture or timing run was made for this review.

## 1. A turning figure takes the static path

[Quake III selects the generic iterator first](https://github.com/id-Software/Quake-III-Arena/blob/master/code/renderer/tr_shader.c#L1538-L1599), permits a forced reference path and excludes deformations from two specializations. Apply that discipline to history.

[Procession.cpp](Procession.cpp#L156) turns figures toward Nell. [Runtime.mm](Runtime.mm#L738) submits only current transforms. [Glass.metal](Glass.metal#L148) reconstructs every previous non-Nell point by shifting today's world point between origins. This omits rotation. The [street check](Runtime.mm#L925) assumes a static surface, so cannot detect it.

Hold projection fixed and move Nell across a visible figure. Check an off-axis surface point against the independently projected previous transform. Keep the last **rendered** transform per stable instance key. Exercise reordering, reappearance, cuts and rebasing. Reject invalid history. Repeat with a stationary figure as control.

## 2. Test eye geometry separately from optics

[Nell.cpp](Nell.cpp#L134) marks all 23,647 material-12 rows active. The [vertex path](Glass.metal#L119) applies positional offsets but transports bind normals. The [analytic cap](Glass.metal#L371) uses the skull basis. A glint tracking the wrong direction during a glance is a risk requiring observation. Pupil changes also move pigment samples without moving the geometry.

Hold head, camera and source fixed through a glance, reversal and blink. Compare iris contour, pane reflection and lid occlusion in current and accumulated pictures. Compare signed RG16F vectors to independently projected corresponding surface points, excluding disocclusions. The [vector display](Glass.metal#L757) discards direction and saturates at one pixel. Repeat around the 191→0 loop. Require the same tests with any optimized path disabled. An unchanged root alone cannot justify skipping previous deformation.

## 3. Distinguish throughput from presentation

[BFG associates timings with the previous frame](https://github.com/id-Software/DOOM-3-BFG/blob/master/neo/renderer/RenderSystem.h#L237-L255). Keep [immutable submission receipts](Runtime.mm#L878). [FrameStats::observed](FrameStats.hpp#L46) accepts accounted drops and expensive frames. Inject a dropped middle presentation, a missing drawable and a 33 ms interval followed by the correct final tick. Complete evidence can still miss cadence. Report both outcomes.

[DOOM 3 fixes a view and varies one cost](https://github.com/id-Software/DOOM-3/blob/master/neo/renderer/RenderSystem_init.cpp#L991-L1049). Alternate baseline and candidate on identical takes, resolution and groom selection. Compare whole unsplit GPU p95, peak, longest overrun and separate live presentation intervals. [Isolated passes](Runtime.mm#L747) insert waits and serve attribution only.

## 4. Bind comparisons to the capture

[DOOM 3 stops on replay divergence](https://github.com/id-Software/DOOM-3/blob/master/neo/framework/Session.cpp#L2603-L2617). Keep that simulation gate. Add a separate current PNG fixture. [AC2](tests/FrameIdentity.py#L88) expects 31 assets while [Shot](Shot.hpp#L85) names 33. Require exact filenames and hashes, capture modes and a completion manifest binding each PNG digest and index to its take. Replace one file with an earlier launch's different frame. Require failure at its first affected index.
