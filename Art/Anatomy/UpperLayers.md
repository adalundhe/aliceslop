# Nell’s shoulder, arm and forearm layers

[Riem et al., Table 3, p. 8](https://waltersport.com/wp-content/uploads/2026/01/Big-bones-mean-big-muscles-Riem-et-al.-2025.pdf#page=8) gives one-side MRI volumes for active adult women. [Nell’s volume model](../nell_myology.py) scales these by the working estimate of 54 kg divided by the study mean of 66.22 kg. This is a population estimate. Nell’s actual bone positions set the paths. The deltoid and triceps inputs are rounded to whole mL.

| Region | Women, mean mL | Nell, target mL per side |
| --- | ---: | ---: |
| Deltoid | 287.97 | 234.85 |
| Biceps brachii | 106.72 | 87.03 |
| Brachialis | 97.21 | 79.27 |
| Coracobrachialis | 22.52 | 18.36 |
| Triceps brachii | 286.40 | 233.22 |
| Fourteen elbow and forearm regions combined | 412.35 | 336.26 |

**Athlete comparison.** [Chapelle et al., Table 1](https://biblio.vub.ac.be/vubirfiles/76351315/Chapelle_et_al._JSS_2021_Accepted_version.pdf#page=16) reported mean upper arm, lower arm and wrist circumferences of 28.2, 24.7 and 15.6 cm on the dominant side of high-level female tennis players and 27.6, 23.5 and 15.1 cm on the other. The forearm has a substantial proximal belly and a narrow wrist. These external measurements include skin and other tissues. They provide a check on proportions only. The model keeps Nell’s own asymmetric joint positions and gives the two sides equal tissue budgets. No tennis-specific loading asymmetry is assumed.

**Routing in [nell_upper_layers.py](../nell_upper_layers.py).** The [deltoid attachment description](https://www.ncbi.nlm.nih.gov/books/NBK537056/) informed three curved sheets around the humeral head. The lateral clavicle, acromion and scapular spine lead to the deltoid tuberosity. The [upper arm anatomy](https://teachmeanatomy.info/upper-limb/muscles/upper-arm/) places the brachialis beneath the two biceps heads and the coracobrachialis against the medial humerus. The medial triceps lies under the other heads toward the olecranon. The head-level volume shares, profile radii, taper, twist and tendon boundaries are modeling estimates.

The [anterior forearm](https://teachmeanatomy.info/upper-limb/muscles/anterior-forearm/) has deep, intermediate and superficial layers. Pronator teres crosses to the mid-radius and pronator quadratus spans the distal bones. The [posterior forearm](https://teachmeanatomy.info/upper-limb/muscles/posterior-forearm/) separates the extensor sheet from the brachioradialis and radial wrist extensors. The elbow flexion plane sets the proximal orientation. The thumb and little finger bases determine the distal radial direction. The fourteen regions retain the MRI study’s grouping and share a forearm actuator. The digit tendons terminate as grouped wrist and palm approaches. This study omits individual finger insertions, the rotator cuff and a contact solve between neighbouring muscles. Closed mesh volumes count each compartment independently, including any overlap.
