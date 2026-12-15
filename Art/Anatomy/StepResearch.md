# Nell’s short sidestep and backstep

The short bound now has a physical takeoff and landing. This replaces the 98 cm, 560 ms short step described in the earlier [evasion study](EvasionReferences.md). The roll and sustained dash retain their separate timing. The same world displacement and gravity apply during play and filming.

## Measured evidence and limits

* [Female collegiate athletes performing rebound jumps, Tables 1–3](https://pmc.ncbi.nlm.nih.gov/articles/PMC5534146/). Seventeen basketball and handball players performed repeated single-leg hops across a 30 cm interval. The fifth lateral contact averaged 231 ± 31 ms. Over the eccentric phase the mean ankle excursion was 21.90° in the sagittal plane and 14.20° in the frontal plane. This supports allowing time for both propulsion and braking, and including lateral foot articulation. Each of Nell’s two support intervals uses 231.2 ms as a design scale. The experiment measured one repeated contact. It did not measure an isolated two-foot transfer, the duration of each half of that contact or a boot rotation.
* [Mikkelsen and colleagues, Figure 4 and Table 2](https://journals.sagepub.com/doi/full/10.1177/1089313X261443136). In 14 women with dance training, the change in ankle stiffness that marked the end of the initial landing phase fell 30–40% into ground contact. Mean knee excursion during absorption increased from 52.1° to 55.5° after exertion. The ankle was plantarflexed at first contact. For Nell the ball receives first and the ankle gives way into a knee and hip bend. The authored low point comes 35% into her recovery interval. That choice uses the study’s phase distinction as a guide. The measured stiffness transition does not tell us the exact instant of maximum knee flexion on a sideways landing in boots.
* [Unilateral lateral jumps in elite youth team sports, Table 2](https://pmc.ncbi.nlm.nih.gov/articles/PMC8336540/). In 33 female basketball and handball players, mean maximum lateral distances were 1.42 m on the right and 1.43 m on the left. The Yard’s 1.20 m dry transfer leaves room below those maximum single-leg distances. The tests measured a different population, a same-leg landing and foot displacement. Nell transfers between feet and the Yard measures movement of the character root. The backwards range is a gameplay choice with less direct evidence.

I used the [lateral skater example](https://www.youtube.com/watch?v=usZgF8TBWcA&t=20s) at 20.15–21.8 s and the [side view](https://www.youtube.com/watch?v=tgHmaZ8IjWE&t=4s) at 4–5 s for movement order only. The leading boot receives the body while the other leg folds in the first example. In the second the heel lifts before the toe releases, and the foot rolls down again under load. The [directional gameplay observations](../../DirectionalReferences.md) and [prior demonstration notes](EvasionReferences.md) inform the separate leg and shoulder follow-through. No durations, forces or distances were taken from the videos.

## What the player controls

Input commits the travel direction and facing together. A neutral tap moves backwards. The lead boot opens toward the new lane while the opposite leg loads. The pose turns against the moving pelvis and follows through with the far elbow. At first contact the lead side accepts the load, then the other boot joins and pressure returns to both soles.

| Event | Fraction of action | Time from input |
| --- | ---: | ---: |
| Lead foot releases | 0.106 | 72 ms |
| Lowest preparation | 0.174 | 118 ms |
| Driving toe leaves the deck | 0.340 | 231 ms |
| Leading forefoot receives on level ground | 0.660 | 449 ms |
| Deepest receiving bend | 0.779 | 530 ms |
| Gathering boot settles | 0.888 | 604 ms |
| Pose returns to rest | 1.000 | 680 ms |

[The shared step curves](../../AliceSlop/Source/AliceSlop/OrraEvasionTransfer.h) integrate a smooth increase in horizontal speed during support, constant speed during flight and braking after the catch. Dry speed in the air is 313.45 cm/s. The root has moved 27.28 cm by release and 95.49 cm by the first contact. The final 24.51 cm take place under the lead foot. Wet clothing shortens range by up to 6%, increases flexion and lengthens the existing input recovery. Keeping flight time constant avoids adding vertical energy as the dress gets heavier.

[The simulation](../../AliceSlop/Source/AliceSlop/OrraTraversal.cpp) splits the release tick and launches at 147.97 cm/s under the Yard’s 1,360 cm/s² gravity. On a clear level deck that gives 217.6 ms in flight and 8.05 cm of root clearance at the apex. The flight duration is the interval left in the authored 680 ms action after both supports. This is a game trajectory. Collision with the level can change it. Leg extension reaches the launch speed at release. On landing, the receiving leg takes over the downward velocity and arrests it over 80.9 ms. This models compression and recoil kinematically, without estimating tendon forces or integrating muscle torques.

[The action pose](../../AliceSlop/Source/AliceSlop/OrraActionPose.inl) advances each boot in world space toward the remaining travel. The bound uses the [fitted leg and tread](../../AliceSlop/Source/AliceSlop/OrraNellMotion.inl) for reach, pins the attained footprint through support and rolls around the loaded contact strip. Rotation limits act before the final contact check. Each boot has its own clearance relative to the travelling root. Neither foot supplies extra body elevation during flight.

## Checks to repeat after integration

The earlier Course log showed final boot clearances of 3.994 cm and 3.720 cm at frames 1189 and 1235 while the root stayed on the deck. The leading shin reached 11° per frame on those frames and their successors. A low point measured relative to the root alone cannot establish world flight.

The current station 5 inputs are left at frame 168, right at 215 and neutral retreat at 262. Inspect world root height, both boot tread heights and the heel and toe pressures through takeoff and reception. Add the root height above the deck to the logged relative sole height. Check the support pin residual on each loaded side, ankle speed, trunk reversal, skirt clearance and the first return to Listening. Repeat near a wall and with wet clothing. The [standalone checks](../../Tools/check-nell-direction.cpp) cover the analytical curves and both transfer windows. The [gameplay checks](../../AliceSlop/Source/AliceSlop/OrraDirectionTests.inl) sample the simulated root, velocity and contact status across headings and controls. Neither establishes the quality of a new capture.
