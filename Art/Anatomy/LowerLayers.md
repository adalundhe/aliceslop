# Hip, thigh and shank layers

[Nell’s lower-limb generator](../nell_lower_layers.py) fits each side to its own hip, knee, ankle and foot. The right knee is more flexed in the bind pose. Dimensions are in millimetres, with X forward, Z up and Y reflected outward for each leg. Every curved path has 55 cross-sections. The path, twist, local offsets and transition to tendon are modelling choices.

## Measurements

- [Miller et al., Table 2](https://pmc.ncbi.nlm.nih.gov/articles/PMC9671592/) measured 17 subelite and five elite female sprinters by MRI. We use the subelite relative volumes at an assumed 54 kg. This gives each leg 137.16 mL for gluteus minimus, 49.68 mL for tensor fasciae latae and 109.62 mL for sartorius. The continuous guides include tendon within those budgets. [Tissue calibration](TissueCalibration.md) covers the separate tibialis anterior estimate.
- [Professional dancer ultrasound, Table 4](https://pmc.ncbi.nlm.nih.gov/articles/PMC13566605/) provides resting medians for ten women. The nominal middle sections retain 23.8 and 22.1 mm for left and right gluteus medius, and 17.4 and 16.7 mm for minimus. We vary breadth to meet volume. Ultrasound constrains one local depth. It cannot prescribe a whole fan.
- [Thigh MRI, figures 4–5](https://pubmed.ncbi.nlm.nih.gov/29360834/) found differences in the proportions of individual knee flexors and extensors between 34 untrained women and 32 untrained men. We shape the three vasti and four hamstring heads separately. The athlete data supply their volumes.
- [Riem et al., Table 3, p. 9](https://waltersport.com/wp-content/uploads/2026/01/Big-bones-mean-big-muscles-Riem-et-al.-2025.pdf#page=9) supplies the four additional guides. Multiplying the active women's mean volumes by 54/66.22 estimates each side at Nell's assumed mass. This linear scaling leaves uncertainty about individual proportions.

| Guide | Study mean, mL | Scaled target, mL |
| --- | ---: | ---: |
| Adductor brevis | 77.00 | 62.79 |
| Gracilis | 71.98 | 58.70 |
| Fibularis group | 100.28 | 81.77 |
| Tibialis posterior | 77.74 | 63.39 |

## Placement

Minimus runs deep to medius. Maximus sweeps over the upper hamstrings. The short tensor tapers into the [iliotibial tract](https://pubmed.ncbi.nlm.nih.gov/30725782/) outside vastus lateralis. This strip represents one contribution to the fascia. [Adductor brevis](https://www.ncbi.nlm.nih.gov/sites/books/NBK493166/) fans from the pubic ramus towards the upper femur, between gracilis and magnus. Gracilis continues along the inner thigh. It approaches sartorius and semitendinosus at the [medial tibial attachment](https://pubmed.ncbi.nlm.nih.gov/31361527/).

The [two gastrocnemius heads overlie soleus](https://openstax.org/books/anatomy-and-physiology-2e/pages/11-6-appendicular-muscles-of-the-pelvic-girdle-and-lower-limbs), tapering at different heights towards the heel. [Tibialis posterior](https://www.ncbi.nlm.nih.gov/books/NBK539913/) descends deep to soleus and turns behind the medial ankle into the arch. The [fibularis muscles](https://www.ncbi.nlm.nih.gov/books/NBK539705/) share one volume and one path behind the outer ankle to the lateral foot. That path approximates the brevis insertion. The separate longus tendon crossing the sole, deep toe flexors, adductor longus and several small hip rotators remain absent.

## Bind check

The earlier 38 compartments totalled 10.315 L. The four additional guides on each leg bring the total to 46 compartments and 10.848 L. Testing vertices against interpolated cross-sections in both directions found no sampled muscle penetration above 0.10 mm in bind. Moving left minimus 20 mm outward in memory raised the detected penetration to 13.79 mm. These checks can miss edge crossings and exclude torso, detailed bone surfaces and posed motion. The biceps femoris tendon tips enter the simplified fibular head at insertion. Inspect the pelvis, ankle turns and tendon contacts again under load.
