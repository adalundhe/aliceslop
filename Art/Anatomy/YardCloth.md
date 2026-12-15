# Nell’s skirt in the rehearsal yard

In `-Yard`, sprint, turn sharply and stop. Repeat after crossing the shallow apron at Y below −1360 cm, between X −800 and 300 cm. The hem should stay heavy while the waist stays nearly dry. Hold **U** or **D-pad down** to soak the whole outfit. Release it and watch the bodice dry before the skirt.

## What drives movement

[Skirt movement studies](https://www.jstage.jst.go.jp/article/jhej1987/41/1/41_1_43/_article/-char/en) informed the stride and raised-knee checks. [Dynamic drape research](https://www.jstage.jst.go.jp/article/clothingresearch/34/1/34_24/_article/-char/en) informed the turn and stop checks. The response values below are authored for Nell.

At 120 Hz, [traversal](../../AliceSlop/Source/AliceSlop/OrraTraversal.cpp) measures actual travel and yaw after collision. The hanging mass keeps its velocity through a reversal. `HemOpen` follows leg spread, `HemTwist` carries the front fold toward Nell’s right when positive, and `HemGather` lifts cloth for climbing, vaulting and rolling. Once the slack runs out, `HemTension` reduces acceleration, turning and step length by up to 22%, 16% and 8%. Open dry folds allow full running speed.

Retained water adds to the estimated 59 kg moving mass. Takeoff uses the same work with that added mass. Ladder ascent slows, and climbing onto a deck adds effort for lifting the water. Evasive moves sample load at commitment so drying cannot change a planted step mid-move.

## Water, air and contact

[OrraMoisture.h](../../AliceSlop/Source/AliceSlop/OrraMoisture.h) transfers kilograms between bodice, waist, middle and hem. Water above 74% saturation drains downward. Wicking redistributes the remainder. This simplifies [liquid transport in fabric](https://www.cs.columbia.edu/cg/wetcloth/) into four zones. The estimated full capacity is 1.72 kg. [Fabric drying measurements](https://pmc.ncbi.nlm.nih.gov/articles/PMC12155929/) inform the rates for warm, covered and freely hanging areas. `EvaporationScale` defaults to 120 for rehearsal. Set it to 1 for the baseline rates.

The [visible skirt](../../AliceSlop/Source/AliceSlop/OrraDrape.h) uses 16 columns and six rows pinned at the waist. [Quadratic drag](https://www1.grc.nasa.gov/beginners-guide-to-aeronautics/drag-equation/) uses each moving patch’s orientation, area and air velocity relative to the patch. Apply `AirScale` once to acceleration and preserve restoring stiffness. Wet folds sag, draw inward and resist sliding. [Contact](../../AliceSlop/Source/AliceSlop/OrraFlex.inl) limits slip against calves and scenery using a [friction bound](https://www.cs.ubc.ca/~rbridson/docs/cloth2002.pdf).

## Reuse and checks

Refit the waist, hem heights, leg guides, dry mass per area and absorption capacities for each costume. The coarse guides approximate contact. They omit full cloth self-collision. Color varies with local water, while roughness shares the upper garment’s film.

Run `-OrraTest -nullrhi -NoSound`. Compare dry and saturated gallery jumps. In `OrraWetRigTests.inl`, compare travel against each skirt’s own resting silhouette at 30, 60 and 120 fps. A pose reset should clear guide velocities and preserve retained water. A yard reset starts dry.
