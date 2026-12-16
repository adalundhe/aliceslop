# Nell’s local muscle fatigue

Each actuator owns a separate state. All times below are simulated seconds at 1:1. The character's short burst reserve and the ability of a particular muscle to sustain force recover on different clocks.

## Evidence and calibration

[Xia and Frey Law’s three-compartment model as fitted by Frey Law, Looft and Heitsman](https://pmc.ncbi.nlm.nih.gov/articles/PMC3397684/) transfers motor units between resting, active and fatigued states. Their sustained isometric fits cover six joint regions. The [University of Iowa table 2-1, printed page 26](https://research-solution.com/uplode/books/book-3162.pdf#page=38) reproduces the fitted rates. The last column is a standalone simulation check of Nell's header at 120 Hz with a constant 50% fresh-capacity request, zero shortening and a fast fraction of 0.46. The first sample with insufficient peripheral force ends the hold.

| Region | Fatigue F /s | Recovery R /s | Simulated hold, s |
| --- | ---: | ---: | ---: |
| General | .00970 | .00091 | 109.25 |
| Shoulder | .01820 | .00168 | 58.28 |
| Elbow | .00912 | .00094 | 116.79 |
| Hand and grip | .00980 | .00064 | 106.47 |
| Trunk | .00755 | .00075 | 140.73 |
| Hip, general proxy | .00970 | .00091 | 109.25 |
| Knee | .01500 | .00149 | 70.94 |
| Ankle | .00589 | .00058 | 180.26 |

These population fits describe static efforts. Individual muscle assignments, dancer endurance and moving limb loads are extrapolations. The ankle and trunk predictions intentionally remain longer than two minutes. [Female dancers' sauté study](https://www.tandfonline.com/doi/abs/10.1080/02640414.2020.1854425) informs a softer, deeper landing under fatigue. It supplies no actuator rates.

## State and capacity

Each of two cohorts conserves resting + active + fatigued = 1. Resting is the residual. Recruitment and release approach the target at 10/s, limited by available units. The active fraction transfers to fatigued at F and the fatigued fraction returns to rest at R. Each transfer uses an exponential step. A cohort that runs out of units can pass its unmet demand to the other cohort. Fast and slow fractions use authored fatigue multipliers of 1.27 and 0.77, averaging 1 at the reference mix. Keep the mix constant for each actuator. [Motor-unit recruitment review](https://pubmed.ncbi.nlm.nih.gov/3297731/) provides qualitative context.

Pass the requested activation before peripheral limits to Step. Capacity is the residual force fraction (1 − fatigued) × (1 − damage). Load is the corresponding force loss. CanHold compares a normalized fresh-capacity request with this ceiling. Activation dynamics and mechanical leverage can still constrain actual output. Fast and Slow expose the fatigued fraction of each cohort.

[Intermittent shoulder work](https://pmc.ncbi.nlm.nih.gov/articles/PMC8848298/) supports accelerated recovery in brief unloaded intervals. The model uses 15× at rest, 30× for grip. Applying 15× to trunk and hip is an extrapolation. The gain fades between zero and 5% drive and between 30 and 120 seconds of continuous relief. These taper limits are animation calibration. The sustained R then leaves a long tail. In a general 60 s maximal isometric test, simulated force loss fell from 42.44% to 20.01% after 1 min unloaded, 9.53% after 10 min and 0.62% after 1 h.

## Loaded lengthening

[Human eccentric-exercise measurements](https://pmc.ncbi.nlm.nih.gov/articles/PMC11788311/) found prolonged force loss after damaging exercise. [Contraction-mode comparison](https://pubmed.ncbi.nlm.nih.gov/36878018/) motivates separating immediate fatigue from slower effects of lengthening. The following values are authored estimates. Signed fiber speed saturates at four optimal lengths/s. Shortening raises F by up to 35%, lengthening lowers F by up to 38%. Damage grows toward a 30% ceiling at .006/s times the square of active fraction × normalized force × normalized lengthening speed. It decays with a four-hour half-life. This is a reversible force penalty, with no tissue diagnosis or prediction of injury.

In the standalone 30 s check at 60% activation and force, simulated losses were 14.06% lengthening, 17.15% static and 20.15% shortening at ±2 optimal lengths/s. Only active lengthening produced persistent damage. A fresh passive stretch produced zero loss.
