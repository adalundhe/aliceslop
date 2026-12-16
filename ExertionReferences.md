# Nell’s exertion and recovery

[Movement record](Nell-Movement.md) · [Actuator data](AliceSlop/Source/AliceSlop/OrraTissueData.h) · [Motor dynamics](AliceSlop/Source/AliceSlop/OrraMotor.h) · [Work estimates](AliceSlop/Source/AliceSlop/OrraWork.inl) · [Exertion model](AliceSlop/Source/AliceSlop/OrraExertion.h)

Nell can get another burst back while her legs are still heavy. A long hold can tax her arms and balance while leaving her legs comparatively fresh. Watch the difference in her breathing, heel lift, trunk and arm carriage. The three gameplay channels and each muscle’s history live in the simulation shared by the city and the Yard, so advancing a camera or posing the mesh cannot replenish them.

## What the studies support

The studies below inform the direction of each response. Only the uptake onset time constant and the roll impact factor use a study value directly. All recruitment weights, thresholds, penalties and other timing values are gameplay estimates. No lab measurement is available for Nell. This research covers exertion and recovery, with motion reference reviews tracked separately in the movement record.

### Visible recovery

[Facial blood flow during cycling](https://pubmed.ncbi.nlm.nih.gov/32947640/) varied with exercise intensity and region. Nell’s face uses the painted vascular mask. The skin tint responds to exertion, slower oxygen uptake and warmth, with cold attenuating the response. Its 3.2 s rise and 17 s fall are artistic time constants. Clothing, the mouth material, rain and water film have separate controls. The current costume covers the chest. The face is the visible flush cue. Rib movement conveys breathing through the fabric.

[Chest wall measurements in trained and untrained women and men](https://pubmed.ncbi.nlm.nih.gov/21708294/) distinguish rib and abdominal movement during exertion. Nell uses a continuous respiratory phase. The collar follows the ribs with a lag and the wall tightens on expiration. Individual contributions, frequency and excursion were adapted for the costume and camera. A long exhale, a softer carriage and postponed idle gestures communicate effort after a stop.

### Recruitment and repeated efforts

- In a [tibialis anterior motor unit study](https://pubmed.ncbi.nlm.nih.gov/845820/), stronger contractions recruited more units and rapid ballistic contractions concentrated discharges near onset. [Greenhaff and colleagues](https://pmc.ncbi.nlm.nih.gov/articles/PMC1155653/) sampled six participants’ thigh muscles around a 30-second treadmill sprint. Both fibre types consumed fuel, with larger phosphocreatine and glycogen losses in type II. Slow demand therefore persists through explosive work while the faster compartment ramps up disproportionately.
- [Sustained isometric endurance](https://pmc.ncbi.nlm.nih.gov/articles/PMC3397684/) varied across joints. [Intermittent contraction modelling](https://pmc.ncbi.nlm.nih.gov/articles/PMC6092960/) improved when recovery accelerated during rest. Each actuator in this implementation can fatigue while holding still, then recover faster when unloaded. See [local fatigue and recovery](LocalFatigueReferences.md) for the per-path compartments and joint-specific assumptions.
- In [eight men completing repeated cycle sprints](https://pubmed.ncbi.nlm.nih.gov/23284836/), six minutes of recovery restored phosphocreatine to about 85% of baseline while electrical activity and pH still lagged. The requested **2–3 seconds** restores only the action budget. One second of simulation advances every physiological state by one second. A pause, hit stop or skipped wall time does not advance recovery. Local fatigue persists beyond it. [Spencer and colleagues](https://pubmed.ncbi.nlm.nih.gov/16888464/) found a larger peak-power decrement with active recovery in a different cycling protocol. Both standing and smooth low-speed travel allow rapid recharge in the game.

### Uptake, breathing and lactate

- [Royal Swedish Ballet performers](https://pubmed.ncbi.nlm.nih.gov/6513765/) showed substantially different demands across class and choreography. Ten solo parts averaged about 80% of maximal oxygen uptake in their final minute. [Younger recreationally trained women](https://pubmed.ncbi.nlm.nih.gov/32360209/) had a mean oxygen uptake time constant of **16.2 s** during moderate walking. Applying this value to changing workloads and different actions is an extrapolation.
- In [18 professional women soccer players](https://pmc.ncbi.nlm.nih.gov/articles/PMC7706679/), oxygen uptake recovery kinetics were associated with repeated sprint performance. [Calf oxygenation measurements in women players](https://pmc.ncbi.nlm.nih.gov/articles/PMC8037739/) also varied during repeated efforts. A single global uptake signal assists local recovery here. It cannot resolve blood flow or oxygen delivery to each muscle.
- [Interval running in soccer players](https://pubmed.ncbi.nlm.nih.gov/31034294/) showed that breathing frequency responds rapidly to work and rest transitions. [Step exercise measurements](https://pubmed.ncbi.nlm.nih.gov/7289222/) showed both fast and gradual ventilation responses. Breath follows immediate work and slower metabolic recovery. The animation carries its respiratory phase continuously across actions.
- The requested “lactic acid” channel tracks excess **lactate**. [Tracer studies in trained and untrained men](https://pubmed.ncbi.nlm.nih.gov/23788576/) demonstrated that lactate can supply energy through oxidation. [Running recovery trials](https://pubmed.ncbi.nlm.nih.gov/20544484/) found clearance varied with recovery intensity. The pool rises during hard work, clears faster during easier activity, and sustains a breathing cue. Force loss comes from the local and regional loads. Lactate contributes no direct damage or strength penalty.

### Temperature, technique and poise

- [Local leg temperature experiments](https://pubmed.ncbi.nlm.nih.gov/3678224/) found lower peak power after cooling in four participants. [Professional rugby players](https://pubmed.ncbi.nlm.nih.gov/23246444/) were also tested after a warm-up followed by a 15-minute wait under different heat retention conditions. Air temperature, fabric wetness and muscle temperature are separate quantities. The game uses a slowly changing thermal readiness proxy with no claim to infer tissue temperature from weather.
- In [20 female ballet dancers performing relevé](https://pubmed.ncbi.nlm.nih.gov/26955753/), fatigue reduced ankle movement and increased lateral centre-of-mass excursion and hip and trunk motion. [Trunk fatigue in standing adults](https://pubmed.ncbi.nlm.nih.gov/17346866/) affected postural control. These support distinct leg heaviness and balance cues.
- [Professional dancers’ multidirectional landings](https://pubmed.ncbi.nlm.nih.gov/30363007/) varied with direction and showed controlled use of knee and ankle travel. In [ten men performing drop landings](https://pmc.ncbi.nlm.nih.gov/articles/PMC3761764/), the roll reduced peak vertical force by 43% and loading rate by 63% compared with the traditional landing. The game borrows the **0.57** peak ratio to scale a transient impact charge. The experiment did not measure a corresponding saving in metabolic energy. The extra timing discount is an explicit game reward.

### Long efforts and recovery

- [Running studies including women](https://pubmed.ncbi.nlm.nih.gov/32168106/) distinguish glycogen use by duration, intensity and muscle. [Twenty-four-hour recovery measurements](https://pmc.ncbi.nlm.nih.gov/articles/PMC9000791/) show that replenishment depends on carbohydrate intake. Nell has one whole-body fuel proxy. Replenishment assumes adequate nutrition at rest. No dietary or hydration simulation is present.
- After [two hours of treadmill running](https://pubmed.ncbi.nlm.nih.gov/18028283/), central fatigue contributed to diminished voluntary activation. In [hot and temperate cycling trials](https://pubmed.ncbi.nlm.nih.gov/11509498/), heat also reduced central activation. Nell’s central drive is an estimate of available output. The code does not reconstruct the neural pathway or calculate measured motor firing rates.
- [Muscle temperature during warm-up and cooling](https://pmc.ncbi.nlm.nih.gov/articles/PMC4717164/) changes over minutes, with an early rise over roughly 3–5 minutes and a plateau around 10–20 minutes. [Heart-rate kinetics](https://pubmed.ncbi.nlm.nih.gov/3404576/) vary with training and workload. The model separates muscle readiness, heat stress and cardiac response.
- [Post-exercise oxygen use in trained women](https://pubmed.ncbi.nlm.nih.gov/7934767/) was measured for three hours following 20, 40 and 60 minute bouts. [Sprint and endurance athletes’ lactate](https://pubmed.ncbi.nlm.nih.gov/8803508/) was sampled over an hour of recovery. [Phosphocreatine resynthesis following a maximal 30 s effort](https://pubmed.ncbi.nlm.nih.gov/7714837/) had a mean half-time near 57 seconds. These studies motivate separate recovery rates. Their protocols and participants differ from the Yard.

## One effort history

City play, Yard play and the film advance the same model. The camera, pose solver, audio and material updates only sample it. The breath sound follows the exhale. Live station changes preserve the body and cancel contact credit. A fresh take, deliberate reset or respawn starts rested. The city’s underwater air supply measures remaining submersion time separately.

Quiet postural tone is the work baseline. A stationary hold above baseline still recruits muscle. A roll spends 0.14 of the fresh burst budget before discounts. A short step loads legs and balance without needing a full burst. A linked takeoff spends the dash once. Carrying water adds effort without consuming the momentum credit a second time. Eligibility depends on both the immediate budget and cumulative debt. The diagnostic [effort study](Previews/Nell-Effort.html) shows those separately from input and contact restrictions.

## How the simulation works

Times are seconds, speeds are cm/s, ambient temperature is °C and signed fibre velocity is in optimal fibre lengths per second. Heart rate uses beats/min. Other physiological quantities are fractions clamped to [0, 1]. The 120 Hz movement update samples 240 Hz motor histories. The saturating pools follow `dx/dt = gain × (1 − x) − loss × x` with an exponential update for fixed rates. Fuel and the immediate burst budget instead use bounded linear transfers. Coupled body responses use substeps up to 1/120 s in normal play. Zero and negative elapsed time do nothing.

1. **Local work.** The current export has 66 limb and neck paths in 33 pairs, 40 axial paths and six abdominal wall paths, for 112 histories. Each owns a motor and two cohorts of resting, active and fatigued units. Within each cohort the three fractions sum to one. The available fraction and central drive limit the active force inside the muscle–tendon solve. A submaximal ground-force request recruits more of the remaining capacity before it saturates. Gross hand demand comes from supported mass and an assumed lever ratio. When either hand can no longer sustain its share, Nell loses the hold. The [local calibration](LocalFatigueReferences.md) lists joint rates and limitations. The mapping uses delayed activation, force relative to the exported peak, fibre shortening and active lengthening. Passive movement alone adds no fatigue. The body receives muscle-mass-weighted regional averages. Path lengths and activation outside solved stance are estimates from pose, support and motion demand. The fast shares are tuning values. These grouped paths do not resolve individual motor units, tendon damage or the full anatomical muscle inventory.
2. **Work and recovery.** Limb effort, trunk demand, movement, turning and action pulses contribute to demand. Oxygen uptake above rest has 16.2 s onset and 22 s offset constants. A slower excess uptake component accumulates on a 1100 s scale and decays at rest with a 680 s constant. A glycolytic source responds to intense effort and oxygen shortfall. The lactate index follows this source with a 45 s rise and a 1080 s resting decay, faster during easier activity. No blood concentration is inferred. The heart-rate proxy spans 60–190 beats/min with 18 s onset and 46 s release. Ventilation combines acute demand with these slower states, with 0.88 s rise and 7 s release. Leg and form cues smooth over 0.23 and 0.20 s.
3. **Temperature and endurance.** Dry muscle readiness relaxes toward 0.662 at 18 °C with a 600 s time constant. Full wetness reduces the target by 0.27 and halves the time constant. Work generates heat. A separate heat burden rises faster in hot air, with a loading scale of 790 s at high heat and work. Fuel declines with squared demand weighted by activity, reaching depletion after 4800 s at uninterrupted maximal input. Full replenishment from empty takes 24 h at rest. Central fatigue rises with hard work, low fuel and heat over a nominal 2800 s and decays over 1900 s at rest. Slow states retain double precision so long recovery increments survive 120 Hz integration. Fuel and central fatigue leave residual leg heaviness after long work. Sprint and launch output decline with exertion.
4. **Immediate channels.** `Burst` starts full. A fresh dash costs 0.25, rising to 0.288 in the cold. A launch normally costs 0.155. A launch linked to a paid dash keeps that payment and still incurs work and support strain. Depletion gates further bursts. Ordinary movement and step transfers remain available. No burst replenishment occurs in flight or during an all-out run. Aligned low-speed travel and rest restore about 0.55 units/s once the hold expires. Each paid action adds 84% of its price to a separate burst debt. This clears with a 32–133 s time constant depending on speed and effort. A further burst must also fit the remaining debt capacity. Forced all-out work beyond the first paid second drains 0.20 burst units/s and adds 0.19 debt units/s. `Legs` rises with sustained speed, impacts, loaded movement and repeated transfers. Higher values progressively lower takeoff speed and narrow the vault approach. `Form` starts full and falls with sustained core work, redirection, support demands and impacts.
5. **Rhythm.** Landing cost uses squared descent speed plus horizontal braking. Continued travel in the same direction earns up to 0.40 s of transfer credit or 1.08 s including the 0.70 s protected roll. An abrupt turn or stop cancels it. The next transfer consumes the credit once. At full credit it saves 96.5% of the next action’s direct leg charge and 30% of its burst charge. Eligibility uses that discounted price. Credit fades over the final 80 ms. Cost already incurred on the approach remains. Large drops lose eligibility even if aligned.

## Standalone checks

These samples use the header directly under Clang C++17 with warnings promoted to errors. They isolate the model from game inputs, scene geometry and presentation. Unless specified, use a fresh state, 120 Hz, dry default weather, alignment 1 and zero local fatigue. They establish numerical behavior only. Check the playable Yard and rendered motion separately.

[Yard checks](AliceSlop/Source/AliceSlop/OrraExertionTests.inl) exercise the actual input path. The following constant-speed probes hold speed externally so they can measure the response even after the controller would reduce speed. That distinction matters for the hour-long run.

| Constant input | Legs | Form | Fuel | Central fatigue | Heart rate | Sprint scale |
| --- | --- | --- | --- | --- | --- | --- |
| 540 cm/s for 2 s | 0.016 | 0.995 | 1.000 | 0.001 | 70 | 1.000 |
| Same for 2 min | 0.555 | 0.923 | 0.978 | 0.038 | 182 | 0.913 |
| Same for 10 min | 0.812 | 0.902 | 0.889 | 0.184 | 183 | 0.817 |
| Same for 60 min | 0.885 | 0.827 | 0.336 | 0.787 | 184 | 0.505 |

The table uses work 0.52 and core 0.25. After 150 s of rest the two-minute trial retained 0.121 leg load, 0.009 uptake and 0.050 breathing demand. The hour-long trial retained 0.514, 0.086 and 0.111 respectively.

- Four fresh dashes emptied the budget. At 210 cm/s with work 0.19 and core 0.075, it refilled in 2.525 s and one more dash was eligible. Debt was still 0.781 and breathing demand 0.287.
- At 300 cm/s with work 0.30 and core 0.15, attempts every 1.5 s succeeded on attempts 1–4 and 6 out of 12. Ten seconds of forced all-out input at 620 cm/s with work 0.80 and core 0.40 depleted the budget and saturated debt.
- Wet exposure at −5 °C for ten minutes reduced readiness to 0.169. Ten minutes of running at 490 cm/s with work 0.50 and core 0.18 in the same weather raised it to 0.589. Ten minutes of the 540 cm/s test in dry 40 °C air produced 0.471 heat stress versus 0.026 at 18 °C.

## Reproduce the checks

Run the [standalone probe](Tools/nell-exertion-probe.cpp) from the project root.

```sh
clang++ -std=c++20 -O2 -Wall -Wextra -Werror -I AliceSlop/Source/AliceSlop Tools/nell-exertion-probe.cpp -o /tmp/nell-exertion
/tmp/nell-exertion
```

The duration sweep forces 540 cm/s at fixed work even after the model can no longer sustain that speed in play. The test isolates history. After 120 seconds, fuel was 0.978 and the sprint multiplier was 0.913. At 3,600 seconds they were 0.336 and 0.505. Following a 60-second effort the leg load fell below 0.05 in 193 seconds. Following an hour of forced input it stayed above that threshold for the full two-hour observation. The final table reports the first time each simulated half-force hold fails.

Run the Unreal checks one at a time. The first covers simulation only. The second loads the city actor and drives a dash, jump and landing on the starting street. It exits after checking the return to ordinary locomotion with residual effort.

```sh
Tools/test-mac.sh
ORRA_LOG=NellCityEffort ./"Play Saint Orra.command" -OrraCityEffortCheck -RenderOffscreen -NoSound -unattended
```

For the Yard, use the dash take in [the movement record](Nell-Movement.md). Compare the independently recorded pose, breath and endurance samples with `python3 -B Tools/check-nell-jump-recordings.py --dash`. Build the local review with `python3 -B Tools/nell-effort-study.py`. The review shows the recorded motion and samples, including individual simulated muscle histories. The movie plays at 60 frames per second regardless of live rendering speed.
