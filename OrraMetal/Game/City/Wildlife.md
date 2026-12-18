# Rock doves on Bell Street

This supplement to [the movement and reference log](RockDoves.md) reviews the first staged geometry and approach behavior. It records a baseline for later changes. The SHA-256 prefixes are [RockDoves.hpp](RockDoves.hpp) `6c3d5b66a1e5`, [DovePlumage.hpp](DovePlumage.hpp) `0ca0e0b5c8d9` and [DovePose.hpp](DovePose.hpp) `c6990f1917eb`. Measurements of the game here are calculations from those files at zero render origin. They do not establish actual contact, rendered appearance or performance. The sources below were inspected as published text, tables, abstracts and figure descriptions. No continuous pigeon film or rendered playthrough was reviewed for this supplement.

## What the player should see

A bird interrupts a peck, keeps its head steady as it takes a few steps, then lifts if the approach persists. Its feet push before the wings carry it away. On return the bird pitches up, opens its tail, places its feet, yields through the legs and finally closes the wings. The present version skips the walking retreat and has an abrupt landing. Resolve these before increasing flock density.

## Proportions and plumage

[Cornell's identification account](https://www.allaboutbirds.org/guide/Rock_Pigeon/id) gives 30–36 cm length and 50–67 cm span. The blue-grey form has paired dark wing bars and a dark terminal tail band. [Aouissi et al., Table 1](https://www.sciopen.com/article_pdf/1503285666913980418.pdf) report these means and standard deviations for northeastern Algerian feral birds. Their mean mass was 294 ± 27 g. The game has no mass or force solver for these birds.

| Landmark | Reference in cm | Authored geometry in cm | Consequence |
| --- | ---: | ---: | --- |
| Total length | 31.33 ± 1.74 | 33.62 from bill tip to central tail tip | Plausible overall. A resting pose and a measured specimen use different postures. |
| Central tail | 13.17 ± 0.79 | 14.14 along the central vane | Check the part visible below the coverts. The root is inside the body. |
| Folded wing | 22.24 ± 2.14 | 19.42 from wrist to outer primary tip | The outer feathers may read short even with a broad span. Check the folded tip against the tail. |
| Tarsometatarsus | 2.74 ± 0.34 | 4.93 between hock and toe junction | About 80% longer than this sample mean and beyond its recorded 3.50 cm maximum. Lower the hock and recheck belly clearance and ankle flexion. |
| Bill and culmen | 2.22 ± 0.16 and 1.38 ± 0.15 | 5.12 internal axis, 1.81 from cere endpoint to tip | The inner bill overlaps the skull. Mark the actual exposed ridge and nostril before changing length. |

The shoulder offset, arm and projected hand give a straight lateral span of 2 × (3.15 + 10 + 19.4) = 65.1 cm. The posed span depends on sweep and elevation. The rear skull to bill tip measures 9.86 cm, nearly 29% of total neutral length. Verify with matched landmarks from [Table 1 in the eastern US study](https://journals.library.cornell.edu/index.php/CURJ/article/download/668/648/304). The [domestic flyer abstract](https://dergipark.org.tr/en/pub/auvfd/article/531957) lists a head longer than the whole bird in its printed units. I excluded that figure.

[Haag-Wackernagel and Geigenfeind, morphological results](https://doc.rero.ch/record/318079/files/10344_2008_Article_201.pdf) measured 20 adults at 6.13 ± 0.41 cm across the chest without wings and 8.60 ± 0.53 cm with wings closed. The body loft alone has a nominal 9.70 cm diameter. Feathers and measurement pressure affect that comparison. Measure the posed folded silhouette before narrowing the chest. Retain the pale cere, warm iris and pink feet as close-range landmarks.

[Hieronymus, Figs. 4, 8–10 and 17–18](https://onlinelibrary.wiley.com/doi/full/10.1111/joa.12511) describes how coverts, ligaments and muscle link the main flight feathers. The account identifies P10 and secondaries through S15. Our ten primary and nine secondary vanes per wing move in two rigid groups. The bars are two dark rows across the secondary vanes. There is no overlapping covert layer to carry the bars in a fold. [The review of pigeon variants, “Number of Rectrices”](https://scielo.org.mx/pdf/azm/v25n3/v25n3a23.pdf) gives twelve ordinary tail feathers. We use nine, all on one link. Preserve overlapping edges as the hand folds and allow the outer tail feathers to rotate apart during braking.

### Light and rain

[Huang et al., Figs. 3–4](https://light.informatik.uni-bonn.de/papers/HuangEtAl-RockDoveNeckFeathers-SIGGRAPH2022.pdf) describe mean keratin layers of 595 nm high on the neck and 530 nm lower down. At near-normal incidence the upper patch appears green and the lower patch purple. At oblique angles the colors can exchange. These numbers are film thicknesses. Chart 34 currently paints two fixed colors, with zero emission and vane roughness inputs of 0.64 above and 0.71 below. A low-cost approximation could use a small, filtered table addressed by feather orientation, illumination and view. Evaluate a stationary bird under a moving lamp and a turning bird in fixed light. A constant bright rim would fail both comparisons.

[Muzio et al., review of contact angles](https://onlinelibrary.wiley.com/doi/10.1111/jav.03259) contrast a 70° water contact angle on a smooth pigeon shaft with roughly 100–160° across vanes of several species. Those angles describe wetting. They cannot be converted directly into shader roughness. Prefer sparse highlights on exposed vanes and a slower, localized change along the shaft. No moisture state, drying or feather shake exists yet.

## Feeding, watching and retreat

- **Peck.** [LaMon and Zeigler, introduction](https://link.springer.com/content/pdf/10.3758/BF03213146.pdf) summarize bill opening about 25–30 ms before seed contact, accompanied by eye closure. That is about 3–4 simulation ticks at 120 Hz. Here the target takes 180 ms to descend, holds 29 ms and rises over 231 ms before filtering. The fixed bill and open eyes never grasp a seed. Add jaw and eyelid timing around actual tip contact. Keep fixation, retrieval and swallowing distinct.
- **Look up.** [The Melbourne field study, Figs. 1–4](https://d-nb.info/1198143797/34) reports 6.0 ± 0.9% vigilance in 87 ground-foraging rock doves. Our continuous glance follows the peck oscillator. Separate brief scans from sustained orientation toward a visitor. Do not apply a population average as an exact timer.
- **Retreat.** Melbourne observers approached at 0.5–1 m/s. Rock doves moved away at 5.3 ± 0.4 m on average, frequently walking and stopping within 5 m. [Carlen et al., New York results](https://www.elizabethcarlen.com/uploads/9/0/5/2/90521981/1-s2.0-s0003347221002013-main.pdf) report terrestrial retreats in 76.23% and 83.44% of trials grouped by absence or presence of Cooper's hawks. In game, at those Melbourne walking speeds the departure threshold spans 2.59–2.95 m. It uses speed magnitude even while withdrawing. Every departure is airborne. Use closing speed and an available nearby patch of pavement to choose a short retreat before a flush. Keep a clear path to shelter.
- **Walk.** [Kroker, Table 3.2 and Fig. 3.4](https://qspace.library.queensu.ca/bitstreams/53ab7511-c521-4a47-8bc6-46f1e37660c3/download) found a 132.8 ± 18.1 ms head thrust across six pigeons. The hold shortened as walking speed increased. As a design example, the reported mean fit at 300 mm/s gives 3.2 steps/s, about 94 mm per step and 180 ms of hold. Anchor the head in world space through the hold, then advance one step length. Both feet currently share a rigid transform, so each will need its own planted interval.

## Launch, flight and arrival

[Berg and Biewener, methods and Figs. 2–7](https://scispace.com/pdf/wing-and-body-kinematics-of-takeoff-and-landing-flight-in-5dukqeachg.pdf) used 250 Hz recordings of seven trained pigeons averaging 431 ± 67 g on 6–8 m flights between perches. Only the shortest street route has comparable length. The study tracked back landmarks and stroke reversals. The game values below describe the route origin alone.

| Route in either direction | Distance | Time aloft | Peak horizontal speed | Downward speed just before contact | Beats |
| --- | ---: | ---: | ---: | ---: | ---: |
| Grain to east | 7.26 m | 1.25–1.30 s | 8.38–8.71 m/s | 6.40–7.30 m/s | 9 |
| Grain to west | 13.43 m | 1.68–1.73 s | 11.62–11.97 m/s | 4.80–5.42 m/s | 12 |
| West to east | 20.69 m | 2.19–2.24 s | 13.84–14.16 m/s | 3.71–4.16 m/s | 16 |

For flight fraction u, distance D, duration T and height H of 2.08–2.28 m, horizontal displacement is D(3u² − 2u³) and height is 4Hu(1 − u). The derivatives give a peak of 1.5D/T and an arrival descent of 4H/T. Vertical speed changes abruptly at both ends. This is a mathematical defect independent of any analogy with perch flight.

1. **Push.** Preparation lasts 19 ticks or 158 ms. Horizontal root speed starts at zero. Study birds already had about 74% of their next stroke-reversal speed at release. Carry the chest forward while planted toes extend. [The companion muscle study, abstract](https://pubmed.ncbi.nlm.nih.gov/22972885/) found higher pectoral and biceps strain rates during takeoff. Our wings have neither muscle state nor an independent elbow.
2. **Beat.** The study reports 8.88 Hz on the first beat, 6.57 Hz in midflight and 7.78 Hz on the penultimate landing beat. We round a 7.1 Hz count and modulate phase symmetrically with a 0.48 rad hand lag. Arm amplitude starts at 41% for clearance. Check the resulting tip path against the observed strong first strokes, especially on sloping support.
3. **Brake.** The observed wing-root to rump line reached about 72° in the final beat. Our controller adds at most 41° and loses braking pitch over the last 52 cm of height. Using the paper's three-point circular arc method on our outer and central tail tips gives about 83° of fixed spread versus 151 ± 18° reported in flight. Keep the chest up through foot placement, ease descent earlier and let tail closure follow load transfer. Current wing closure takes 26 ticks after contact.

## Shelter and occupancy

The western arch is a ground refuge. [Basel ledge trials, Fig. 10](https://doc.rero.ch/record/318079/files/10344_2008_Article_201.pdf) found ordinary sitting on 6–10 cm ledges and few successes at 5 cm. Start with a level 12 cm deep cornice as an authored margin, then check full toe support, body clearance and a clear approach. [Lim et al., Tables 1–2](https://besjournals.onlinelibrary.wiley.com/doi/full/10.1002/2688-8319.12234) observed singles in 15.77% and pairs in 5.30% of 12,086 railway gaps. Feeding activity helped explain occupancy. Give provision markets and grain spills more weight than bare crossings. Avoid a universal pair and distinguish day shelter, nesting and sleeping.

[The Argentine nocturnal feeding study, Fig. 1 and methods](https://www.mdpi.com/2076-2615/10/4/554) associated brighter streets with night feeding. Its highest predicted occurrence was above 100 lux, but the researchers used an uncalibrated phone sensor. Use the trend and avoid a hard light cutoff. Our daylight control merely changes peck intervals from 1.49–2.09 s to 2.94–3.54 s everywhere. Favor elevated rest after dusk with occasional feeding under lit stalls. The 0.54 shelter trigger and 0.12 dry return threshold are authored normalized precipitation values. Rain, snow and sleet currently act alike. Lateral wind displacement saturates at 10 cm. Neither snow burial of food nor fog visibility enters the decision.

## Verification still required

Run [DoveTest](tests/DoveTest.cpp) and inspect native gameplay and a separate 60 Hz take. At Bell Street sprint from (270, 90, 0) cm toward the eastern landing at (1142, 108, 0) cm. A committed bird can cross the visitor, land and wait 27 ticks before reacting. Test a late diversion, a stationary observer below street level, paired wing clearance under the arch, loss of cover, reversal at territory eviction and a large origin shift in midflight. Compare the same relative positions before and after translating both sites and origin. Track the two feet, bill, wrists, outer primary tips and tail tips through adjacent frames, including shadow and first visible frame after culling. Report observed frame times separately from recording cadence.
