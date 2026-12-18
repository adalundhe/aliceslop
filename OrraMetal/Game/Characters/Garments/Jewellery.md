# Nell’s jewelry · AC71, 14 December 2026

**The AC71d support check passed. Visual review remains open.** The [AC71c brooch](../Saved/OrraMetal/Saint-Orra-Nell-Brooch-AC71c.mp4) and [turn](../Saved/OrraMetal/Saint-Orra-Nell-Turn-AC71c.mp4) predate the rim correction.

## From the model to the picture

The [bodice](../Art/nell_tailor.py) has two 28-link chains meeting the foil-backed crystal. The [right hip](../Art/nell_atelier.py) has 35 and 44 links sharing two sockets. The four fitted centre paths measure 15.237, 15.368, 35.596 and 46.260 cm. Each link keeps its opposing plane, 44 sites and 84 triangles. The [comb](../Art/nell_groom.py) retains all four prongs, plate, rings, beads and stones on the temple. The [earrings](../Art/nell_load.py) retain their independent hinges.

[SettingRead](SettingRead.inl) classifies ORR2 triangles before splitting corners. It binds 3,718 NY01 sites, 3,950 hip sites and 4,534 comb triangles. The NY01 interpolation limits each row’s slope before averaging the rigid centre. All 81 hip supports fall on tag 771. The upper supports fall on facing and lace.

[Jewellery](Jewellery.hpp) follows body and textile updates at 120 Hz. Acceleration, gravity relative to the fitted rest pose, bending, friction and air resistance act over four short steps. A simultaneous distance correction carries tension between the pinned ends. The crystal rocks around its backing. The two hip spans can separate. Each link’s angular velocity determines its orientation and all 44 sites participate in its support projection. Skirt displacement comes from the three corners of the actual supporting triangle. [Pendants](Pendants.hpp) checks each drop against 48 moving collar stations. The remaining pressure displaces the lace.

[LiveSurface](LiveSurface.hpp) uploads 8,960 bytes of current and prior transforms. [Glass](Glass.metal) uses these for both visible geometry and shadows. Brass, dielectric surface and tinted backing respond separately to moon, window and local lamps. The comb stays pinned as its reflection moves. The geometry is measured. The damping, friction, inertia, air response and optical constants are authored estimates. Contact uses local support planes and approximate separation between chains. Cloth drives the chains in one direction. The close earring has a corresponding lace response.

## Rejected and revised

| Measured quantity | [AC71b](../Saved/OrraMetal/Dressed-AC71b.log) | [AC71d](../Saved/OrraMetal/Rim-AC71d.log) |
| --- | --- | --- |
| Largest turn per tick | 76.261° | 12.414° |
| Least free rim clearance above bodice | −0.0310 cm | +0.0212 cm |
| Least free rim clearance above skirt | −0.3079 cm | +0.0380 cm |
| Largest adjacent spacing error | 0.05683 cm | 0.07596 cm |
| Largest attachment error | 0.000062 cm | 0.000076 cm |

The first test kept centres above the cloth while moving rims crossed it. AC71d adds angular inertia and inter-link friction, then checks the rotated geometry. Spacing error increased to 0.76 mm on the lower hip chain. The lowest hip site, link 129 at turn tick 239, originally entered the pleat by 0.1293 cm. Its revised clearance was 0.0380 cm. All 542 measured near contacts cleared their supporting planes. The eight eyelets intentionally entering mounts are checked separately.

[JewelleryTest](tests/JewelleryTest.mm) runs idle across ticks 959–960, a sprinting turn with jump and landing, and a live Last Applause encounter. Across 43 paired Metal poses, position error peaked at 0.000061 cm. History error rounded to zero at six decimals. Breaking a link or dropping a take prevented attachment. Independently disturbing the two histories produced 2 and 3 cm errors. The [AC71b collar test](../Saved/OrraMetal/Dressed-AC71b.log) found 0.3117 cm minimum stone clearance and no exposed neck area across 69 poses. Removing neck coupling exposed 8.7424 cm².

## What the camera established

[Brooch AC71c](../Saved/OrraMetal/Nell-Brooch-AC71c.log), build `a1a4201f3e80`, is a dry scripted portrait at 1920 × 1080, yaw −0.57, zoom 0.245 and EV 0.04. Frames 8, 68, 120 and 203 resolve links and the turning earring. I checked adjacent frames 85–92 and 112–119. Relative to the visible turquoise region, the brightest 5% of the earring moved from (+3.20, −0.42) px at frame 0 to (−1.34, −3.18) at 112 and (+3.24, −0.14) at 234. Compression and occlusion affect the estimate. The brooch highlight moved about one pixel and the comb was largely hidden. [Turn AC71c](../Saved/OrraMetal/Nell-Turn-AC71c.log) cut back to game distance before the first reply.

On M5 Max the brooch take used 2,029.4 MiB of Metal memory. The overlapping process peak sample was 4,843.5 MiB. Median GPU duration was 25.495 ms and p95 was 29.080 ms. All 235 frames exceeded 16.67 ms. The 60 Hz movie does not establish presented intervals. Check a new positive-Y close view of the comb, a hip-level direction change and both sides of the release at full speed and in live play. AC71d has numeric evidence only here.

## Evidence and implementation choices

I revisited the [sampled source table](FaceReview.md#movement-observations), including Syndicate 12.65–14.85 s and Shadows 64.48–66.48 s. Arms and coat separate around loss of support. The tree and high camera hide parts of the transfer. Royal Ballet 9.75–11.4 s and Révérence 11–12.5 s separate receiving leg, trunk and arm timing. The overlap demonstration at 172–183.5 s shows the paper lagging the hand. These observations motivated separate mount acceleration. No individual jewelry trajectory was resolved there.

[Lueken et al., Figure 4](https://publications.rwth-aachen.de/record/837792/files/837792.pdf?version=1#page=7) describe a loose pendant tracking an underlying walking rhythm. [Markou et al., Figures 6–9](https://acris.aalto.fi/ws/portalfiles/portal/91554916/1_s2.0_S002074622200227X_main.pdf#page=6) describe local compression in a much larger released chain. I read the text and captions. Neither establishes Nell’s mass or timing. [Macklin et al., Figure 3 and §4](https://diglib.eg.org/bitstream/handle/10.1145/3309486-3340247/02-14-macklin.pdf#page=4) inform short steps and explicit damping. [Conductor](https://www.pbr-book.org/4ed/Reflection_Models/Conductor_BRDF), [dielectric](https://www.pbr-book.org/4ed/Reflection_Models/Rough_Dielectric_BSDF) and [geometric filtering](https://yusuketokuyoshi.com/papers/2019/ImprovedGeometricSpecularAA.pdf#page=2) inform the layered reflection.

The released [id session loop](https://github.com/id-Software/DOOM-3/blob/master/neo/framework/Session.cpp#L2570-L2623) checks replay consistency after a shared game update. Saint Orra keeps motion in the simulation digest and submitted transforms in the pose stamp. The fixed rate, constraint equations and palette are local choices.

## AC72a · opposite cheek 

[The comb side](../Previews/Reviews/Apparitions/Saint-Orra-Nell-Setting-AC72a.mp4) uses the revised AC71d contact and rendering code at +0.67 rad. See the [normal-speed export record](../Saved/OrraMetal/Nell-Setting-AC72a.log) and [detail at 0, 78, 134, 240](../Saved/OrraMetal/study-Nell-Setting-AC72a-0-437.jpg). The rim catch travels while the comb stays seated. The lower drop changes its pitch against the scallops. The ornamental chain keeps its two low points and the centre setting above the return. The temple locks look far too fixed through the turn, and dark shapes in the hair still conceal the setting teeth at the forward extreme. The [other angle in the encounter](../Saved/OrraMetal/study-Nell-Hip-AC72a-0-362.jpg) is backlit and cuts off much of the lower chain. It cannot establish that the links are visible against the pleats. A high angle on the right hip is still needed.

This dry scripted 1920 × 1080 export used build 7ef4a4a622a0 and contains 276 pictures at 60 Hz and 220,800 stereo samples. GPU median and p95 were 23.88 and 27.93 ms. There are no display interval measurements in this run.
