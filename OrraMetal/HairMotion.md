# Nell’s trailing locks on Metal

**Work in progress, 14 December.** The standalone rig advances two three-station guides at 120 Hz. The starting geometry now uses Blender’s gravity-settled positions. The tests examine a sampled dry lock, including its return to the moving Listening pose. Full garment contact, the silhouette and strand cost still need checks in play.

## Why the profile changed

In the [earlier Bell Street orbit](../Previews/Saint-Orra-Bell-Street-Orbit-O.mp4), the loose lengths slope far out behind Nell. At zero-based frames 142, 159–161, 179 and 211 the gap between the hair and the sleeve persists as the camera turns. In the [dry Strands reference](../AliceSlop/Saved/NellDry/Strands/take0155.png), frames 129, 155 and 180 show the hair falling across the back below the fastener. Their rear oblique camera crops the tips. The [dry Listening frame 161](../AliceSlop/Saved/NellDry/Listening/take0161.png) is frontal and hides the lengths. Neither view measures the profile directly.

The [NG03 export](../Art/export_yard_groom.py) fits the crown, temples and nape tie to the undeformed lock centres. The [ND01 export](../Art/export_yard_drape.py) supplies the separate result of [Blender’s still-air preroll](../Art/nell_drape.cpp), approximately 1.65 seconds under gravity with contact volumes. The earlier dynamic guides treated NG03 alone as equilibrium. The restoring force returned the locks to that offset shape at rest.

Across the 32 long ND01 back guides with 40 stations, the median distance between undeformed and settled tips is 16.10 cm. The median absolute angle between the last pin and tip in the head's XZ plane falls from 23.12° to 6.88° off vertical. At the default orbit camera and Listening sample 161, projecting those guide segments predicts a median 28.05° before and 10.56° after settling. The projection omits occlusion, jitter and live guide offsets. It is a geometric prediction for frame 160.

## What stays fixed

The [Night groom study](../Art/Anatomy/Hair.md) and [guide extractor](../Art/nell_lock_guides.py) separate the bound crown, side comb, nape, long locks and loose fibres. [Drape.hpp](Drape.hpp) maps each moving carrier by its exported vertex and station IDs. It adds the station displacement in centimetres and rotates the radial offset between the rest and settled tangents. Keeping the fitted coordinate retains the separate nape tie tension. The map leaves the pinned ends, facial vertices and feathered roots untouched. [Groom.cpp](Groom.cpp) then reconstructs [NL01 rings](../Art/export_lock_field.py) and weighted NG03 followers, including their original pigment assignments.

[HairMotion.hpp](HairMotion.hpp) uses the 32 long guides in 2 cm bands centred at Z = 149, 135, 121 and 107 cm. Split each band at its median Y and take the median X and Y on each side. Below the shoulders the settled hair lies substantially nearer the back. The median X in the lowest band is −14.94 cm. The side blend follows the smaller sweep toward positive Y. The field eases to full weight at Z = 99 cm so the longest locks keep a continuous tangent.

Z ≥ 149 cm, the first 8% by knot parameter and X ≥ 0 remain rigid in head space. The rear response tapers over the next 12 cm behind the face. A quartic Bézier field starts with two zero controls at the tie to keep its direction continuous. Each knot gets its own displacement and tangent change. The same field applies at each drawing distance.

[Rig.cpp](Rig.cpp) updates after the final skeletal pose. The six stations react to changes in head position and orientation, travel through still air, restoring forces and coupling. The integrator tracks root translation separately from the posed offsets. It projects contacts along the local surface normal of the shoulder, bodice and rib ellipsoids from [the Blender model](../Art/nell_drape.py), then limits bending and restores each guide segment length. All three volumes follow the rib matrix here. The Blender model drives the upper pair from the upper thorax. Drop, gains, smoothing, contact projection and excursion limits are choices for this dry style. They have no measured material calibration.

## Sprint contact

The scripted run in `Saved/OrraMetal/CheckR2.log` exposed a failure. The minimum bodice radius was 0.2009 with rigid lengths. With dynamics it reached 0.2333 at tick 122. The skull follows the trunk at the neck, but its independent rotation keeps the head upright during forward lean. The falling hair crossed the back by much more than the upper station could bend. The walk sample stayed outside at 1.0320.

The revised solver transfers forward rib pitch about the tie at X = −11 cm and Z = 149 cm before computing inertia. It eases in up to a relative pitch sine of 0.125. The final knot evaluation applies the same rotation, tapering over the first 10 cm below the tie and behind the face. Turns and lateral motion still act on the two separate chains. The six spare fourth components carry the forward rib axis and the rib point (0, 1, 129) in head space. Only the fully released rear lengths receive full contact pressure.

Each knot uses one conservative surface behind all three posed volumes. In rib coordinates it follows X = −12.95 + 0.016 ((Y − 1)² + (Z − 129)²), in centimetres. For an ellipsoid of X radius R, its rear boundary is at least Xcentre − R + R s/2 where s is the sum of squared normalized Y and Z distances. Minimizing the difference between this lower bound and the support surface gives at least 0.498, 0.317 and 0.452 cm of rear clearance for volumes 6, 7 and 8. The clearance applies to a fully released knot centre. The 8 mm approach and release ramp has a continuous derivative. A depth allowance retains some separation between neighbouring layers under pressure. The shader differentiates pitch, weights, inertial displacement and pressure along the strand.

[Runtime.mm](Runtime.mm) transfers six vector controls per pose. [Glass.metal](Glass.metal) evaluates current and previous positions and tangents independently for the two camera-facing ribbon edges. Camera history can reset while the locks keep moving. Relocation clears the solver history. The [id Tech review](IdTech.md) motivated separate simulation and draw checks and a fixed amount of work per tick. The six-station design is local to Saint Orra.

## Visual references reviewed

| Source and sampling | Observation and limit |
|---|---|
| [Nell Night Strands](../Previews/Nell-Night-Strands.mp4), 0–1.75 s at 4 Hz | As the face comes into profile the tie travels with the skull while the length below sweeps across the shoulder and comes back. The bottom is cropped. Use this to check attachment and separate recovery. |
| [Grands battements et pirouettes](https://commons.wikimedia.org/wiki/File:Grands_battements_et_pirouettes.ogv), 7.5–9.83 s at 3 Hz | The dancer gathers the arms during rotation, lowers onto the receiving leg and reopens as the skirt continues to turn. A wide stage view gives an order for carried motion. It cannot supply hair stiffness. |
| [Dutch National Ballet rehearsal](https://commons.wikimedia.org/wiki/File:David_Dawson's_new_ballet_rehearsal_of_Timelapse_%28Mnemosyne%29_at_Dutch_National_Ballet.webm), 69.2–70.6 s at 5 Hz | The upper body tilts into an open arm sweep. A cut leads to a group moving laterally and gathering over bent legs. The hair is tied and the edit breaks continuity. |
| [Syndicate](https://www.youtube.com/watch?v=AipoSjA0HwM&t=11s), 11.10–13.77 s at 3 Hz | The head and trunk pitch forward over narrow roof support. One arm opens before the other and the coat fans out as support disappears. The tree and rising camera obscure the feet. Use the order of body and carried motion only. |
| [Shadows](https://www.youtube.com/watch?v=xsEZiv8DMfo&t=64s), 64.60–66.27 s at 3 Hz | Roof support gives way, the arms open around a folded trunk and the head and shoulders lower toward the roll as the legs gather. The tracking camera and blur obscure first contact. Neither game clip resolves fibre motion. |
| [SIGGRAPH 2025 strand course](https://advances.realtimerendering.com/s2025/content/Strand%20Hair%20in%20IJGC%20-%20Final%20Slides%20%28Post-Conference%29.pdf#page=20), slide text 19–21 | The course separates local simulation, skinning and subsequent frame data. It describes a per-particle solve and a different collision model. Only the separation informed this implementation. |

## Reproduce the CPU checks

Run from the project root. These checks need the Metal project's C++ headers and no editor or renderer.

```sh
xcrun clang++ -std=c++20 -O3 -Wall -Wextra -Werror -IOrraMetal OrraMetal/tests/DrapeTest.cpp \
    -lz -o /private/tmp/orra-drape-test && /private/tmp/orra-drape-test
xcrun clang++ -std=c++20 -O3 -Wall -Wextra -Werror -IOrraMetal -IOrraMetal/Compat \
    -IAliceSlop/Source/AliceSlop OrraMetal/Rig.cpp OrraMetal/tests/HairMotionTest.cpp \
    -o /private/tmp/orra-guide-test && /private/tmp/orra-guide-test
```

The [carrier check](tests/DrapeTest.cpp) passed with 101,368 and 26,017 moving carriers in the two Chestnut banks and 15,542 moving free points. It checks specific fitted points against an independent rotation calculation, including a corner that would be off by 3.84 cm under translation alone. Removing a carrier and attempting to apply the settle twice both failed before any rows were changed.

The [motion fixture](tests/HairMotionTest.cpp) uses NG03 Chestnut path 28723, indexed from zero, after settling and applying all four weights. In head bind centimetres, the root remains at (−9.356, 0.736, 161.365). The tip moves from (−29.209, 15.000, 109.840) to (−13.876, 8.340, 104.462). The synthetic turns, travel and contact checks cover root pins, the analytic tangent against finite differences, independent guide response, shoulder pressure and release, relocation, invalid input and an X-axis traverse at Y = 550000 cm.

The scripted rig checks start on an unobstructed level floor, with flat city and cast stubs. They request +X at tick 60, +Y at 210, −X at 400 and release at 520. The full 960 ticks also run as pairs with extra draw-time pose queries. The contact diagnostic samples the displaced knot at station 20 and the two upper guide landmarks, transformed into the live rib frame. A second check adds the two middle guide landmarks and the tip against all three volumes. The tests reject a normalized radius below one. They also compare the analytic tangent after contact with a centred difference of displaced positions.

The CPU motion tests passed in `Saved/OrraMetal/CheckS2.log` on 14 December. SHA-256 prefixes were `0ceee088665f` for HairMotion.hpp, `c5e93bd280c5` for HairMotionTest.cpp and `6f2990666b1a` for Rig.cpp. The tightest of the six samples across all volumes was also the tightest bodice sample in each test. The final two columns include trunk pitch and pressure in head space.

| Route | Rigid bodice minimum | Final minimum | Tick | Peak guide field at tip | Peak total tip displacement | Largest 120 Hz step |
|---|---|---|---|---|---|---|
| Walk | 1.0440 | 1.1000 | 151 | 3.3915 cm | 3.3915 cm | 0.2903 cm |
| Sprint | 0.2009 | 1.0755 | 118 | 4.9974 cm | 26.1119 cm | 1.1915 cm |

The isolated positive and negative head turns gave 0.863 and 1.034 cm of guide lag followed by 0.547 and 0.834 cm of recoil. At 540 cm/s the guide field trailed by 4.961 cm and released by 5.004 cm. In the live rig fixture the guide field differed from moving Listening by less than 0.00001 cm over the last 40 ticks of both routes.

**Open checks.** The Blender solver has 341 lock guides and 762 separate free paths. ND01 supplies their initial settle. The live Metal model shares six station offsets and has no separate flyaway solve, wet response, pair contacts or exact segment constraints on every follower. Held head tilts can still differ from a fresh world-gravity solve. The envelopes can miss the collar and sleeves, and the release taper allows partial contact near the tie and sides. Check the reported ticks with their neighbours against the actual cloth. Inspect the part, tie, backlight, collar crossings, both ribbon edges, tangents, motion vectors, cuts and first and last frames at portrait and travel distances. The distant chord test bounds the guide field alone. Check the extra curvature from pitch taper and pressure against the full groom at the same tick. CPU checks cannot establish GPU pixels, contact on the final cloth, temporal stability or frame rate.
