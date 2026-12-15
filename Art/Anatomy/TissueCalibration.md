# Nell’s muscle and tendon estimates

Each guide in the [muscle study](MuscleRig.md) represents one line of pull. Some combine multiple compartments. Its closed mesh gives the volume and its two attachments give the length at rest. The guides cover selected paths, sometimes through overlapping anatomical regions. Adding their masses will not give Nell’s body mass or her entire skeletal muscle mass.

The [exporter](../nell_muscle_tissue.py) assigns twelve runtime properties per muscle mesh and writes the same values to [OrraTissueData.h](../../AliceSlop/Source/AliceSlop/OrraTissueData.h). The axial rows include left multifidus slips 03–17 before the right slips. Paired limb rows contain left then right. Rebuild through [the rig generator](../nell_muscle_rig.py) to keep the Blender guides, span table and tissue table together. Changing just a custom property in the saved study will not update the game.

## Body mass and regional proportions

The [compartment generator](../nell_myology.py) estimates Nell’s unladen body mass **M** at **54 kg** and carried mass at **5 kg**. This preserves the [59 kg moving mass](YardCloth.md). Only the unladen mass enters the volume estimates. A dancer’s total muscle budget, a single muscle’s volume and its depth at one location answer different questions. The measurements below are independent comparisons. None is a scan of Nell.

**Whole body.** [Betancourt León et al., Tables 1–2](https://www.researchgate.net/publication/350451545_Composicion_corporal_de_bailarines_elite_de_la_Compania_Ballet_Nacional_de_Cuba) studied ten elite women in the Cuban National Ballet. Average height was 161.89 ± 2.49 cm and body mass was 48.90 ± 2.38 kg. The Ross and Kerr anthropometric model estimated muscle mass at 17.52 ± 2.51 kg, or **35.70 ± 3.92%** of body mass. Use 0.357 M as a rough whole-body comparison and leave room for muscles outside the rig. The method depends on surface measurements. Its estimate differs from both an MRI segmentation and the paper’s much larger fat-free mass.

**Layer depth.** [Professional dancers, Methods §2.5 and Table 4](https://pmc.ncbi.nlm.nih.gov/articles/PMC13566605/) gives ultrasound medians for ten women. These are full local thicknesses in mm. The sex-specific table reports medians, without individual spread. The two sides describe one sample and do not prescribe which side of Nell should be larger.

| Site | Left / right at rest | Left / right during the study task |
| --- | ---: | ---: |
| External oblique | 3.4 / 3.6 | 4.85 / 3.70 |
| Internal oblique | 6.0 / 5.9 | 7.4 / 7.3 |
| Transversus abdominis | 2.7 / 2.6 | 3.8 / 3.1 |
| Rectus abdominis | 9.05 / 8.95 | 8.7 / 9.3 |
| Deep lumbar multifidus | 11.6 / 11.9 | 12.75 / 11.95 |
| Superficial lumbar multifidus | 9.05 / 9.25 | 9.4 / 10.1 |
| Gluteus medius | 23.8 / 22.1 | 27.35 / 25.55 |
| Gluteus minimus | 17.4 / 16.7 | 17.3 / 17.8 |

Preserve the wide, layered abdominal wall and let its sheets differ in depth. Compare multifidus thickness across the nested slips together. In the hip, the medius gains roughly 3.5 mm in the active measurements while minimus changes less. [McMillan et al., hip MRI](https://doi.org/10.1177/1089313X231177161) found greater weight-normalized gluteus maximus and medius cross-sections and minimus volume among 49 current or retired ballet professionals versus 49 matched athletes. That mixed-sex comparison supports a developed gluteal region. It provides no conversion from one measured slice to whole-muscle volume.

**Leg volume.** [Female sprint MRI, Table 2](https://pmc.ncbi.nlm.nih.gov/articles/PMC9671592/pdf/#page=5) reports mean ± SD for one side, averaging the two legs of each participant. Multiplying a cell by **M** gives cm³. Multiplying again by 0.00106 approximates kg. Each group is a separate athletic comparison. A dancer’s calf and hip proportions may differ from both.

| Muscle or region | Subelite women, 17, cm³/kg | Elite women, 5, cm³/kg |
| --- | ---: | ---: |
| Gluteus maximus | 14.17 ± 1.83 | 17.19 ± 1.05 |
| Gluteus medius | 4.94 ± 0.72 | 5.02 ± 0.62 |
| Gluteus minimus | 2.54 ± 0.40 | 2.20 ± 0.56 |
| Adductor magnus | 9.30 ± 1.02 | 10.82 ± 0.89 |
| Iliopsoas | 5.91 ± 0.71 | 6.55 ± 0.26 |
| Rectus femoris | 4.33 ± 0.56 | 5.23 ± 0.92 |
| Vastus lateralis | 9.84 ± 1.41 | 11.69 ± 1.63 |
| Vastus intermedius | 8.59 ± 1.34 | 9.03 ± 1.22 |
| Vastus medialis | 6.03 ± 0.91 | 6.52 ± 0.83 |
| Semimembranosus | 4.00 ± 0.51 | 3.99 ± 0.83 |
| Semitendinosus | 3.84 ± 0.44 | 4.29 ± 0.93 |
| Biceps femoris long head | 3.25 ± 0.55 | 3.14 ± 0.50 |
| Biceps femoris short head | 1.30 ± 0.21 | 1.49 ± 0.20 |
| Gastrocnemius medial head | 4.40 ± 0.99 | 3.34 ± 0.37 |
| Gastrocnemius lateral head | 2.62 ± 0.46 | 2.56 ± 0.47 |
| Soleus | 6.07 ± 0.91 | 5.33 ± 0.83 |
| All 23 measured muscles or compartments | 106.17 ± 7.80 | 113.78 ± 6.82 |

For a combined guide, sum the appropriate means once. Three vasti total 24.46 cm³/kg per side in the subelite sample. Their four hamstring heads total 12.39 and the three calf components total 13.09. The full set on both sides would amount to about 22.5 ± 1.7% of body mass at the assumed density. Functional groups in the paper overlap. Summing them would double-count several muscles. Never add SDs as though the compartments were independent.

**Calf architecture.** [Moltubakk et al.](https://onlinelibrary.wiley.com/doi/10.1111/sms.13207) measured medial gastrocnemius fascicles of 55 ± 5 mm, Achilles tendon length of 207 ± 33 mm and tendon stiffness of 230 ± 87 N/mm in [ten female professional ballet dancers](https://nih.brage.unit.no/nih-xmlui/bitstream/handle/11250/2581036/Moltubakk%202019.pdf?isAllowed=y&sequence=1#page=103). This supports a substantial medial belly with a long, narrow distal tendon. A fascicle occupies part of a pennate muscle. Adding its length to exposed Achilles length cannot reconstruct the path between knee and heel.

**Back and arm volumes.** [Riem et al., Tables 1 and 3](https://waltersport.com/wp-content/uploads/2026/01/Big-bones-mean-big-muscles-Riem-et-al.-2025.pdf#page=8) supply an additional MRI comparison for active adult women, with 53 women enrolled at 1.64 ± 0.07 m and 66.22 ± 9.87 kg. Coverage varies by muscle. This sample is broader than professional dancers. The authors found local skeletal size more informative than mass alone. Check the fitted widths against Nell’s own joint spacing.

| One side | Mean ± SD, cm³ |
| --- | ---: |
| Erector spinae | 370 ± 79 |
| Multifidus across all slips | 161 ± 26 |
| Quadratus lumborum | 42 ± 10 |
| Rectus abdominis | 208 ± 43 |
| External oblique | 146 ± 28 |
| Serratus anterior | 137 ± 22 |
| Latissimus dorsi | 291 ± 72 |
| Trapezius | 168 ± 37 |
| Pectoralis major | 212 ± 56 |
| Deltoid | 288 ± 59 |
| Triceps brachii | 286 ± 68 |
| Biceps brachii | 107 ± 24 |
| Brachialis | 97 ± 18 |
| Brachioradialis | 45 ± 11 |

The triceps occupies about 2.7 times the biceps volume in these averages. Keep the posterior arm substantial and reserve depth under the biceps for brachialis. The forearm and elbow entries from brachioradialis through pronator quadratus sum to about 412 cm³ per side. A single surface strip should only receive the fraction it represents.

### Additional paths

The [Riem MRI table, pp. 8–9](https://waltersport.com/wp-content/uploads/2026/01/Big-bones-mean-big-muscles-Riem-et-al.-2025.pdf#page=8) separates the anterior shin muscle from its neighbours and distinguishes the two chest muscles. Values below are mean ± SD for one side. For subelite sprinters, the entire anterior lower leg compartment was 3.46 ± 0.47 cm³/kg. Using that whole compartment for tibialis anterior alone would overstate its size.

| Muscle | Women in Riem et al., cm³ | Comparison at 54 kg using 54 / 66.22 |
| --- | ---: | ---: |
| Tibialis anterior | 94.39 ± 15.07 | 77 cm³ |
| Rectus femoris | 190.67 ± 45.23 | 155 cm³ |
| Trapezius | 168.14 ± 36.84 | 137 cm³ |
| Pectoralis major | 212.05 ± 55.51 | 173 cm³ |
| Pectoralis minor | 33.63 ± 8.61 | 27 cm³ |

The body-mass ratio is an inferred scaling rule. For the athletic thigh comparison, the subelite sprinter mean gives **234 cm³** of rectus femoris per side at 54 kg. Keep its path distinct from the three vasti. A split trapezius or pectoralis must share its muscle’s total.

[Zheng et al.](https://pubmed.ncbi.nlm.nih.gov/23351366/) measured neck muscles with MRI. [The published female proportions, Table 2](https://stacks.cdc.gov/view/cdc/221722/cdc_221722_DS1.pdf#page=8) give total neck volume of 510.4 ± 43.0 cm³ and a 17.3% bilateral sternocleidomastoid share. Assuming equal sides gives **44.15 cm³ per side**. The proportion is based on only three women. The SD describes total neck volume, so this calculation supplies no individual muscle SD. The women in the neck study are a separate cohort from Riem’s sample.

## Fitting the geometry

`DEPTH` in [nell_myology.py](../nell_myology.py) uses the resting medians for both obliques, rectus abdominis and gluteus medius. Each value anchors the nominal full thickness of the middle section. Where volume and depth are both available the generator scales breadth independently to fit the volume. Internal oblique keeps the measured depth and derives its volume from the resulting sheet. Relief and curvature can change a local caliper reading. These local measurements do not specify the full outline of an individual muscle.

For the separate [skeletal display](../nell_muscle_landmarks.py), joint centres and segment axes come from the Night armature. The contours between them are drawn estimates. Compare the [costal attachments](https://openstax.org/books/anatomy-and-physiology-2e/pages/7-4-the-thoracic-cage), [pectoral girdle](https://openstax.org/books/anatomy-and-physiology-2e/pages/8-1-the-pectoral-girdle), [pelvic ring](https://openstax.org/books/anatomy-and-physiology-2e/pages/8-3-the-pelvic-girdle-and-pelvis) and [leg landmarks](https://openstax.org/books/anatomy-and-physiology-2e/pages/8-4-bones-of-the-lower-limb). The toe rays use [Nell’s fitted ankle chart](../nell_yard_feet.py) within each boot. Visibility of a bone under a muscle does not demonstrate correct tissue clearance.

## From guide to force

The exporter sums signed tetrahedral volumes from the closed mesh in metres. It converts the bind length from millimetres once. The fibre fraction, rated tendon strain, timing, damping ratio and eccentric multiplier in the two profile tables are **estimates for animation**. The fractions approximate effective lengths along each path with zero pennation. Short calf fibres leave a long elastic path. Local spinal stabilisers use a larger contractile fraction. The two pale end regions in the study show attachment orientation and do not measure tendon length.

| Quantity | Derivation |
| --- | --- |
| `OptimalM`, `SlackM` | Effective fibre length **Lf** is the path length times the assigned fibre fraction. Series tendon length **Lt** is the remaining length. At bind the tendon is slack and fibres are at their estimated optimum. |
| `PeakN` | For volume **V**, specific tension **σ**, tendon modulus **E** and rated strain **ε**, solve **F = V / (Lf / σ + Lt / (E ε))**. At isometric force **F**, fibre area is **F / σ** and tendon area is **F / (E ε)**. This partitions the measured guide volume once. |
| `MuscleKg`, `TendonKg` | Multiply each area by its own length and density. The estimates use 1,060 kg/m³ for muscle and 1,120 kg/m³ for tendon. |
| `StiffNPerM` | Linear secant stiffness **k = F / (ε Lt)**. The calf uses the professional dancers’ Achilles stiffness of **230,000 N/m** once for the aggregate at 54 kg. For a different body mass the estimate scales by the cube root of **M / 54**. The effective strain for this stiffness is **F / (k Lt)**. This is an external tendon measurement applied to a longer series path. The model omits the curved region close to slack. |
| `DampingNsPerM` | **2 ζ √(k (MuscleKg + TendonKg / 3))**. The one-third factor follows from integrating squared velocity along a uniform tendon with one end fixed and velocity increasing linearly. The effective mass and damping ratios of 0.18–0.29 are modelling choices. |
| `Eccentric` | Dimensionless upper force multiplier during active lengthening, 1.30–1.46 across the guides. |

[Ward and Lieber, equation 1](https://muscle.ucsd.edu/pubs/pdf/Ward_JB_2005a.pdf#page=1) give the relationship between fibre length, density, pennation and physiological cross-sectional area. Their discussion cautions that the conventional 1.0597 g/cm³ density depends on specimen preparation. The [human specific tension review](https://doi.org/10.1152/japplphysiol.00296.2024) recommends 26.8 N/cm², equivalent to 268,000 Pa. These estimates use that value for every path. The [comparative tendon measurements](https://www.sonometrics.com/Papers/Biewener%284%29.pdf#page=4) use the two nominal densities above. Those data concern mallards and support a density convention only. A [human gastrocnemius jump study](https://doi.org/10.1152/jappl.2001.90.4.1349) used a 1.2 GPa external tendon modulus. Applying it across all guides, including the trunk, is an extrapolation.

## Timing and model limits

[Millard et al.](https://nmbl.stanford.edu/publications/pdf/Millard2013.pdf) distinguish activation dynamics, fibre mechanics and tendon compliance. The OpenSim defaults provide useful reference values of [10 and 40 ms for activation and deactivation](https://github.com/opensim-org/opensim-core/blob/main/OpenSim/Actuators/Millard2012EquilibriumMuscle.cpp), [4.9% strain at unit force](https://github.com/opensim-org/opensim-core/blob/main/OpenSim/Actuators/TendonForceLengthCurve.cpp) and [1.4 for the maximum eccentric multiplier](https://github.com/opensim-org/opensim-core/blob/main/OpenSim/Actuators/ForceVelocityCurve.cpp). These are reference points for a simpler linear approximation. No OpenSim simulation or subject-specific fitting was performed.

The profile tables use milliseconds. The generated values are seconds. `Delay` is estimated one-way motor latency of 9–23 ms. `Reflex` includes that motor path in a total feedback latency of 28–45 ms. Adding both would count the motor path twice. `Rise` and `Fall` are activation time constants of 19–36 and 47–80 ms respectively. They allow faster changes in the arms and longer persistence around the spine. Individual values are inferred. The [upper-limb stretch study](https://pmc.ncbi.nlm.nih.gov/articles/PMC4309033/) describes responses as early as 20 ms. The [walking soleus study, Figure 2](https://pmc.ncbi.nlm.nih.gov/articles/PMC2278750/) reports a short-latency onset of 39 ± 2 ms. Neither measures the delay from player input to a visibly completed movement. See also [whole-body response](Response.md).

## Checks and limits

The current 112-path study contains 226 compartments and 1,582 exported sections. The 54 kg body estimate gives 16.878 L of selected tissue. The series model assigns 17.753 kg to contractile tissue and 0.147 kg to tendon across those paths. See the generation checks in [the Blender exporter](../nell_muscle_tissue.py). These are model totals for a subset of muscles. Adjacent meshes can overlap. The 5 kg carried load does not change tissue volume.

The 78-path pass reconstructed from the generated bind coordinates gave **14.709 L** of combined guide volume. The runtime table recorded **15.465 kg of muscle** and **0.134 kg of tendon**. Dividing each mass by its assigned density and adding the two volumes recovered the reconstructed paths within 0.0003 mL per path. Both calf entries read 230,000 N/m. All eight nominal depth anchors agreed with the corresponding resting medians to 0.01 mm. These checks test numerical agreement between the exporter and the geometry formulas. They cannot detect mutual penetration or verify surface appearance.

At 54 kg the Cuban ballet comparison gives about 19.28 kg of total muscle with a between-person spread equivalent to 2.12 kg. Do not enlarge selected muscles until they fill that budget. Other muscles remain outside the measured set.

The earlier exporter check rejected a missing path, reversed side order and a thousandfold length error before writing. Repeat those checks when the set of paths changes. These checks do not exercise Blender’s saved properties, Unreal’s time integration or the rendered pose. Compare the saved guides to the header and inspect live activation, tension and surface motion through takeoff, reception and recovery separately.
