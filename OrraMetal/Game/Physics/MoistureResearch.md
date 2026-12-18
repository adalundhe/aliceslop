# Water in layered clothing

Research, implementation and isolated verification on 2026-12-15 UTC. The shared [moisture model](../../AliceSlop/Source/AliceSlop/OrraMoisture.h) receives weather, immersion and committed impacts. Its [checks](../tests/MoistureTest.cpp) cover transfer, evaporation, gravity drainage, contact response, scheduling and replay. The numerical unit of storage is kg. Zone saturation, relative humidity and rain strength are fractions.

## Where the error came from

The old garment kept one float saturation per zone. Two samples with the same total water always gave the same friction against a leg and the same friction against the paving. A fresh splash on the exterior and a uniformly damp lining therefore felt identical. The splash path in [ImpactSpray](../ImpactSpray.hpp) independently wrote all four totals, bypassing any transport history. The timed path computed a flow past the last zone and then discarded the result. Disappearance by runoff and loss by evaporation were indistinguishable to the caller.

I exercised the old shared header by itself. One minute with all zones at 50%, evaporation scale 1, still air and no new water should lose 0.00815200 kg under the chamber assumptions below. The measured difference was 0.00816727 kg at 120 Hz, and 0.00815427 kg for a single 60 s request. At full saturation, disabling evaporation for 9 s left 0.40363181 kg unreported as it drained. The total decreased in both cases. The causal issues were repeated conversions from mass to float saturation and back, a single stored layer and an unreported boundary flux.

The replacement stores eight double-precision masses. Only one owner, `FOrraMoisture`, fills and drains the layers. `Advance` and `Deposit` each return an `FOrraWaterBalance`. For accepted input the receipt satisfies

    BeforeKg + IncomingKg = AfterKg + EvaporatedKg + RunoffKg

`RetainedKg()` is the signed change in storage. A full garment can therefore receive a splash with zero retained mass. The [legacy Yard API](../../AliceSlop/Source/AliceSlop/OrraTraversal.cpp#L777-L836) still accepts five arguments and returns void. That caller discards the receipt. Neither a retained skin film nor an optical droplet count constitutes a second source of garment water.

## Resource and runtime boundary

- [Moisture.json](../Resources/Moisture.json) authors the lined garment. [Precipitation.json](../Resources/Precipitation.json) authors the weather rate and the humidity proxy. Each has its own UUID. The shared [compiler](../Resources/compile.py) emits ORR1 binary data, the [portable header](../../AliceSlop/Source/AliceSlop/OrraResources/Moisture.h) and a Metal-side C++ forwarding include. Run `python3 -B OrraMetal/Resources/compile.py Moisture Precipitation --check` to detect stale outputs. The shared C++ code has no dependency on a Metal runtime or renderer.
- Each garment owns an [Instance](../../AliceSlop/Source/AliceSlop/OrraResources/OrraResource.h). It points to immutable coefficients and contains mutable outer and lining masses, with a cached public saturation for each zone. Resource storage must outlive every instance. Snapshot copies share coefficients and copy the mass values. `Visit` reports the UUID bytes, evaporation scale and eight masses for deterministic replay. Do not serialize object bytes, addresses or padding. A content revision still belongs in the enclosing recording provenance.
- The float views `Upper`, `Waist`, `Middle` and `Hem` remain capacity-weighted averages. A legacy write changing a published value seeds both layers uniformly on that zone. Explicit `Saturate` resets every layer, even at the current average. New contacts should call `Deposit(firstZone,kg)`. A write of the identical rounded float cannot signal a reset. The static capacity constants describe the standard profile. Alternate resources use `CapacityKg(zone)` and their own normalized `Load()`.
- [NellInjury](../NellInjury.inl#L43-L57) accepts a committed contact effect and dispatches its water response once. [ImpactSpray](../ImpactSpray.hpp) keeps recipient validation, skin coating, site selection and its existing incident mass limit. It now passes the offered mass to the same storage owner and returns retained kg. The coating remains a visual and contact state with no independent mass balance. The [Effect v4 onboarding](https://effect.website/docs/v4/onboarding) motivates the separation of typed inputs, computation and commit. This is a numerical state update inside the existing recipient. It creates no second component bus, clock or job scheduler.
- [Rig](../Rig.cpp) supplies exposure and reads the additional supported kg. Its four-zone view feeds [dress motion](../DressMotion.hpp) and [runtime](../Runtime.mm). [OrraDrape](../../AliceSlop/Source/AliceSlop/OrraDrape.h#L478-L485) uses retained water to change wind response. [OrraFlex](../../AliceSlop/Source/AliceSlop/OrraFlex.inl#L220-L254) uses the contact-facing layer for grip, while [OrraSurface](../../AliceSlop/Source/AliceSlop/OrraSurface.inl) and dye still consume aggregate zone values. [Traversal](../../AliceSlop/Source/AliceSlop/OrraTraversal.cpp) and [effort](../../AliceSlop/Source/AliceSlop/OrraWork.inl) keep their existing consumers. No motion, look or effort controller is authored here.

## Liquid supply and clocks

[Exposure::Climate](../Exposure.hpp#L34-L49) already apportions liquid as rain + 0.63 × sleet + 0.18 × snow. Shelter is local. Use this normalized liquid once. With the same rounded water density of 1,000 kg/m³ as the [water solver](FluidResearch.md), 1 mm over 1 m² is 1 kg. The resulting authored calibration in [OrraPrecipitation](../../AliceSlop/Source/AliceSlop/OrraPrecipitation.h) is

| Quantity | Value and origin |
|---|---|
| `LiquidKgM2S(r)` | 25.2 × r / 3,600. Peak physical flux is 0.007 kg/m²/s. |
| `ReceivedKgM2S(r)` | Multiply physical flux by 20. [Sky](../Exposure.hpp#L45-L65) maps two story hours to 360 simulation seconds. At peak this preserves the original 0.14 kg/m² per simulation second on the upper garment. |
| `RelativeHumidity(r)` | 0.65 + 0.2975 × r. At peak the unheated reference deficit is 15% of dry, matching the prior 85% rain suppression at constant temperature. |
| `EvaporationScale` | 1 for laboratory seconds, 120 for the established rehearsal drying clock, 0 for a sealed comparison. Drainage, exchange and splash events use simulation time directly. |

The peak physical intensity is **back-calculated** from the existing capture rate and clock. No local rain gauge or hygrometer supplied those values. A sheltered location can remain humid after rain, and spray can wet a garment in dry air. A caller with an ambient humidity should pass it directly in `FOrraFabricExposure`. The five-argument compatibility wrapper derives humidity from its incoming rain fraction and uses the reference temperature. Physical droplet mass and the visual sample count remain separate. Applying the story clock to each already simulated droplet would multiply its momentum and its represented mass.

The first four catches multiply received flux in upper, waist, middle and hem order by 1, 0.56429, 0.67857 and 0.59286. They reproduce the earlier maximum supplies 0.14, 0.079, 0.095 and 0.083 kg/m²/s. Immersion adds an authored 1.45 kg/m²/s at the hem. Each source is multiplied by its receiving area and the integration interval exactly once. This is a prescribed surface supply. Withdrawal from a finite puddle and automatic return of runoff to a basin need an explicit world transfer. The receipt alone does not enact that coupling.

## Capture, redistribution and carried load

[Liquid Moisture Transport in Single and Layered Cotton Woven Fabrics, Figure 8 and accompanying results](https://www.mdpi.com/1996-1944/18/10/2326) reports wetting of the top surface for plain fabric at 3.72 s with one layer, 4.25 s with two and 5.71 s with three. [Moisture Redistribution in Multiple Layers on ‘Skin’, abstract and experimental setup](https://www.mdpi.com/2673-7248/6/3/113) separately weighs a skin surrogate and layers of differing composition over 1–3 h. Both support retaining a distinct lining state. The layer counts, skin surrogate, moisture levels and textiles differ from the costume. Wetting onset is a different measurement from a decay time constant.

[Fei et al., 2018, Figure 3 and equations 7–8, p. 5](https://www.cs.columbia.edu/cg/wetcloth/figs/wetcloth_reduced.pdf#page=5) derive saturation-dependent pore pressure and anisotropic suction. [Section 4.1.2 and Figure 9, p. 9](https://www.cs.columbia.edu/cg/wetcloth/figs/wetcloth_reduced.pdf#page=9) separates captured liquid from oversaturation released to particles. This implementation keeps capacity-limited uptake and an explicit release boundary. A full coupled yarn, fluid and pressure solve would require fiber geometry, porosity and permeability fields for the moving costume. The four vertical zones and two layers approximate that transport in a bounded amount of work.

| Region | Area m² | Capacity kg/m² | Maximum kg | Shell share |
|---|---:|---:|---:|---:|
| Upper | 0.68 | 0.500 | 0.3400 | 0.72 |
| Waist | 0.52 | 0.725 | 0.3770 | 0.66 |
| Middle | 0.80 | 0.725 | 0.5800 | 0.66 |
| Hem | 0.58 | 0.725 | 0.4205 | 0.66 |

These are costume estimates. Capacity sums to 1.7175 kg. The [existing fabric air model](../../AliceSlop/Source/AliceSlop/OrraFabricAir.h) estimates dry skirt mass per area at 0.62 kg/m². For a given force per area, acceleration scales as 0.62 / (0.62 + retained kg/m²). `alternate` changes capacity while keeping wet mass constant to distinguish saturation from inertia. No dry garment or body mass is added a second time.

A direct splash first offers the old 67% to the hit zone, then 52% of the remainder to each lower zone. The final zone receives the remaining offer. The outside fills first. A dose exceeding shell capacity can immediately penetrate the lining. Free liquid beyond both capacities reaches the next zone or exits at the hem. Small splashes leave the lining dry until the next physical exchange. The base impact path still limits available mass to the lesser of 6.3% of incident kg and its local film allowance.

For a pair with capacities Cₐ, Cᵦ and masses mₐ, mᵦ, the local approximation makes the saturation difference decay at rate k s⁻¹. Conservation sets the transfer from a to b to

    Δm = (mₐ Cᵦ − mᵦ Cₐ) / (Cₐ + Cᵦ) × [1 − exp(−k Δt)]

Subtracting Δm at one end and adding it at the other preserves mass. Each new saturation lies between the two original saturations. The saturation difference is multiplied by exp(−k Δt). These are consequences of solving the pair exactly under an authored linear relaxation law. The layer rates are 0.32 s⁻¹ on the upper and 0.24 s⁻¹ on the skirt. The seam transmits more slowly at 0.012 s⁻¹ than a continuous panel at 0.065 s⁻¹. These are simulation estimates. A symmetric half, half, full, half, half sequence across the three vertical connections avoids always visiting the upper boundary first. Rain, gravity and evaporation are still operator-split.

Gravity drains the positive excess over 74% of each zone capacity by a fraction 1 − exp[−(0.56 + 0.50 × effort) Δt]. Overflow and drainage move to lower zones during the same interval. Evaporation removes available exterior water first and can reach the lining through a dry shell. Exchange follows. No yarn-direction anisotropy, pressure from wringing, invertible gravity routing, fold-to-fold contact transfer, slow desorption tail or changing pore volume is resolved. A bodily inversion still drains toward the garment hem.

## Drying and airflow

[Jerković et al., Drying Performance of Fabrics on the Human Body, abstract, sections 2.3–2.4 and Figure 2](https://www.mdpi.com/1996-1944/18/11/2655) reports several gravimetric configurations. The chamber was 20 ± 1 °C at 65 ± 5% RH. Most samples were immersed in deionized water for one hour. The low-speed enclosure was used except for the heated cylinder. The latter maintained 35 °C, with a separate stretched state at a nominal 20%. The selected values are means across the study fabrics.

| Test configuration | Reported mean and spread in g/m²/min | Local use |
|---|---:|---|
| Both faces exposed | 1.6 ± 0.2 | Middle and hem |
| One face exposed | 1.1 ± 0.2 | Waist |
| Heated contact | 7.9 ± 2.1 | Upper at low activity |
| Heated and stretched | 10.6 ± 0.8 | Upper at high activity |

Effort is a bounded proxy for activity, with linear interpolation between the heated cases. The simulation does not infer textile strain from exertion. These rates do not measure the actual lined costume. The chamber check at half load uses the constant-rate assumption and computes (0.68 × 7.9 + 0.52 × 1.1 + 1.38 × 1.6) / 1,000 = 0.008152 kg in one laboratory minute.

[FAO-56, Chapter 3, equation 11 and worked example](https://www.fao.org/4/X0490e/x0490e07.htm) and [Annex 2, Table 2.3](https://www.fao.org/4/X0490e/x0490e0j.htm) give the saturation pressure e(T) = 0.6108 exp[17.27 T / (T + 237.3)] kPa for °C. The 15 and 20 °C checks target 1.705 and 2.338 kPa. For relative humidity h use p = h e(T). Normalize the unheated deficit e(T) − p by e(20) × 0.35. Normalize the positive heated deficit e(35) − p by e(35) − 0.65 e(20). A warm upper can still evaporate in saturated cooler air. The model omits condensation, freezing, sweat, heat exchange and the latent-heat budget. Cold wet fabric remains a liquid approximation.

[Yoda et al., four airflow conditions, abstract](https://www.jstage.jst.go.jp/article/aije/88/806/88_276/_article/-char/en) reports evaporative resistance falling with airflow over 0.15–2.0 m/s, with sensitivity to direction and turbulence. [Localized Evaporative Resistance, Table 1 and discussion, pp. 3–5](https://lup.lub.lu.se/search/files/6296530/1961580.pdf#page=3) reports different local effects of body movement and air movement. These support a relative-air input and limit confidence in a single universal coefficient. The inherited bounded gain is 1 + 0.95 √min(2, v / 540), where v is speed in cm/s relative to the fabric. Speeds above the reported study range and the gain function are extrapolations. Reference gain 1 represents chamber calibration. For each zone the final evaporation budget in kg is rate × vapor correction × air gain × area × elapsed seconds × evaporation scale / 60,000, limited by available water.

## Contact-facing moisture

[Gerhardt et al., 2008, abstract](https://pubmed.ncbi.nlm.nih.gov/18331977/) reports an increase in friction with hydration in 22 people rubbing a forearm against a hospital textile. Fully wet fabric gave more than twice the dry comparison coefficient. [Suzuki, Shinkai and Ohira, 1973, abstract](https://www.jstage.jst.go.jp/article/fiber1944/29/2/29_2_T50/_article/-char/en) and [Figure 4, p. T-52](https://www.jstage.jst.go.jp/article/fiber1944/29/2/29_2_T50/_pdf#page=3) report a maximum in sliding resistance of wet fabrics on polypropylene film and a dependence on fabric construction. [Suzuki and Ohira, drop experiment](https://www.jstage.jst.go.jp/article/transjtmsj1972/26/12/26_12_T217/_article/-char/en) separately measures interfacial resistance and absorption.

The original model increased grip linearly with total water on both surfaces. The revised leg response uses lining saturation and interpolates from 0.36 to 0.61. The rigid-surface response uses exterior saturation. It rises smoothly from 0.49 to a configurable 0.61 and returns to 0.58 at full coverage. The authored maximum starts at 74% of shell capacity, provisionally aligned with the mobile-water threshold. The peak location and all grip magnitudes are estimates. Forearm fabric, a boot, polypropylene and city paving differ in surface tension, texture and normal load. No laboratory friction coefficient was transferred directly. The [contact solve](../../AliceSlop/Source/AliceSlop/OrraFlex.inl#L220-L254) retains its displacement form of the [Bridson, Fedkiw and Anderson friction bound, section 7.3](https://www.cs.ubc.ca/~rbridson/docs/cloth2002.pdf#page=5). The tangential correction remains limited by available slip and the estimated normal reaction.

## Adversarial checks

All function names below refer to [MoistureTest.cpp](../tests/MoistureTest.cpp). These are single-translation-unit controls. The tests query the same state owners used by simulation. The trace of the consumers above is a code review.

| Test | Failure it detects |
|---|---|
| `forcing` | Wrong time and rain units, wrong humidity endpoints, incorrect pressure deficit, invalid exposures mutating state, invented flux on a dry actor. |
| `equilibrium` | Sealed water scheduling forever, missing reactivation by evaporation or a new splash, invalid zone indices, stale dry or saturated grip, discontinuous clinging peak. |
| `capture` | A 120 g local deposit instantly wetting the waist or lining, missing diffusion, aliasing after a copy, full capacity silently accepting more, unreported drainage. After 9 s, 1.31384591 kg remained and 0.40365412 kg left through the hem. |
| `chamber` | Cumulative float errors, frame-dependent constant-rate loss, insensitive airflow or humidity. A minute lost 0.00815200 kg, 0.01947660 kg with airflow and maximum activity, and 0.00430043 kg in saturated 20 °C air with the upper still heated. The same reference loss is checked with 30, 60 and 120 Hz calls and a single elapsed interval. |
| `legacy` | Broken five-argument path, direct hem seeding, wick, hold, drying, immersion, gradual shower uptake or typed exposure equivalence. It reproduces the material-side assertions from [Yard traversal](../../AliceSlop/Source/AliceSlop/OrraTraversalTests.inl#L229-L258). |
| `alternate` | Half-capacity skirt incorrectly changing drag response for the same retained mass, disabled exchange still transporting, invalid lining or drainage accepted, resource identity omitted from the replay stamp. |
| `contacts` | A committed boot versus torso hit reaching the wrong zone, separating or solid contacts supplying water, repeated wetting of a full garment. Compare [FerryTest](../tests/FerryTest.cpp#L507-L552). |
| `replay` | Presentation reads mutating transport, drift in the 1,800-interval balance, or a missing response to one deliberately altered input at interval 422. |

The time owner supplies elapsed seconds. `NeedsStep` returns false for a dry unforced instance and, with evaporation disabled, a held sample whose connected layers have equilibrated within 10⁻¹² saturation. New rain, immersion or a retained splash restarts work. Ordinary 30–120 Hz requests each need one pass. Longer requests split into steps of about 1/30 s or shorter up to 3,600 iterations. Requests beyond 120 s use coarser spacing. The exact-pair result and measured constant-rate test do not imply frame-independent collision or general split-step transport. Copies and reads are independent of elapsed time. Eight masses and temporary coefficients use fixed storage and require no solver heap allocations.

### Presentation checks still required

The reference material below was inspected as published text. It supplies quality criteria. No proprietary solver, inferred footage measurements or title-level equivalence is claimed.

- [Death Stranding 2 crossing report](https://blog.playstation.com/2025/05/08/death-stranding-2-on-the-beach-hands-on-report/) motivates checking that a dry bridge remains dry, a shallow crossing loads the hem first and a wet character stays heavier after leaving the water. A dry control should settle at the original air response.
- [Capcom's RE ENGINE report](https://www.capcom.co.jp/ir/english/data/oar/2025/re-engine.html) motivates inspecting the transition from dry textile to a wet highlight in motion and reflected light. Look for a boot splash flashing across the bodice, a stale rendered water gradient, a seam discontinuity, or dye flicker. A numerical receipt cannot prove this.
- [Remedy's Control Resonant description](https://www.remedygames.com/article/remedy-entertainment-unveils-new-gameplay-details-for-control-resonant) makes gravity changes a challenge case. This column follows the garment's material order. Its hemward drainage would be inaccurate through sustained inversion. Surface waves and buoyancy have their own [gravity limits](Fluid.md).

The full [wet rig checks](../../AliceSlop/Source/AliceSlop/OrraWetRigTests.inl), live movement, resulting vertices and contacts, recording pixels and end-to-end 4K frame floor belong to the coordinated engine pass. A pass here only establishes the local numerical and C++ contract.
