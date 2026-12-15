# Finite GGX lighting and streamed triangle queries

Research and local experiments from 15 December 2026 UTC. Distances in [Glass.metal](../../Glass.metal) and the [traversal interface](../Rays/StreetRays.metal) are centimetres. The lighting numbers below are scene-linear responses before the fixture's power, visibility, exposure or display transform. These notes track the equations, their approximations, the test evidence and what would invalidate each decision.

## Reading guide

| Question | Start here |
|---|---|
| Which finite light is installed and how is it tested? | [Integration boundary](#integration-boundary-and-a-slope-space-cross-check), [angle grid](#independent-angle-grid-and-controls) and [reproduction command](#optional-pixel-filtering-and-arithmetic-cost) |
| Why do the older tables use a different point model? | [Case history](#finite-light-checks-and-case-history) and [normalization](#normalize-once) |
| How do we avoid duplicate filtering? | [Material stack](#where-normal-variance-enters-the-material-stack) and [affine pixel](#centred-affine-pixel-integral) |
| What geometry can a ray see and when does it rebuild? | [Residency and invalidation](#streamed-triangles-and-invalidation) and [Metal traversal](#metal-traversal) |
| Which ray tests and memory counts are reproducible? | [Traversal evidence](#traversal-evidence-and-costs) and [test commands](../Rays/README.md#reproduce-from-the-project-root) |

The original angular and two-refinement solutions below are retained as experimental history. Results labelled private refer to standalone numerical experiments, even where the tested code subsequently entered the renderer. The installed integration is identified by source hash.

## Separate the direction of a highlight from its energy

[De Carpentier and Ishiyama, Decima, SIGGRAPH 2017, pp. 5–16](https://www.guerrilla-games.com/media/News/Files/DecimaSiggraph2017.pdf#page=5) compare a closest-reflection approach with maximizing the alignment between the halfway vector and the normal. Their water example illustrates the importance of elongated highlights at low angles. Their [spherical lighting appendix, p. 68](https://www.guerrilla-games.com/media/News/Files/DecimaSiggraph2017.pdf#page=68) explicitly describes approximate normalization, changing the distribution alone, and keeping the centre cosine for shadow stability. The presentation marks its example code as untested in that form. We use this as a set of questions to test. No presentation shader is embedded here.

[Karis, Real Shading in Unreal Engine 4, pp. 15–16, equations 11–14](https://cdn2.unrealengine.com/Resources/files/2013SiggraphPresentationsNotes-26915738.pdf#page=15) approximates the representative direction by a distance to a reflected ray and rescales the resulting broadened lobe. Our initial local helper moved toward the nearest rim, rotated once around that rim and evaluated the full point response there, multiplied by (α / (α + s/2))². This differs from Decima's distribution-only adjustment. Changing one representative direction cannot reproduce both the peak and the area under every lobe.

[Walter et al., EGSR 2007, equations 13–14 and 33–34](https://www.cs.cornell.edu/~srm/publications/EGSR07-btdf.pdf#page=4) give the reflection halfway vector, its solid-angle Jacobian and the GGX distribution with Smith masking. With N the outward normal, V toward the eye and L toward a point on the emitter, use H = unit(V+L). The solid angle changes by dωL = 4 |V·H| dωH. The [GGX expression on PDF p. 7](https://www.cs.cornell.edu/~srm/publications/EGSR07-btdf.pdf#page=7) simplifies for unit vectors to D = α² / (π [1 − (1−α²)(N·H)²]²). The project uses the roughness mapping and a Schlick-style visibility approximation related to [Karis, p. 3](https://cdn2.unrealengine.com/Resources/files/2013SiggraphPresentationsNotes-26915738.pdf#page=3). Its specific roughness floor, cosine floors and denominator guard belong to the [local point function](../../Glass.metal). A numerical comparison to that function measures fidelity to this material model.

The [independent reference](../../tests/RayAreaTest.mm) integrates point responses over the spherical cap around emitter centre C. The model uses sin θ = s = min(0.44, 14 cm / distance) and c = cos θ. A unit-radiance cap projects to πs² along C because ∫ cos θ sin θ dθ dφ = πs². We therefore compare ∫ BRDF(V,L) max(0,N·L) dωL / (πs²) with the finite term after multiplication by the caller's centre cosine. A front-facing Lambert receiver gives its point-light limit independent of radius. When C lies exactly on the geometric horizon, half the emitter cap can still illuminate the receiver. The centre gate deliberately suppresses that contribution. Keep such cases visible in the diagnostics.

The [same GPU test](../../tests/RayAreaTest.mm) separately compares [Transport.h](../Transport.h) against the angle form of the Fresnel equations across equal, entering and exiting indices including total internal reflection. See [PBRT 4 §§9.3.4–5](https://www.pbr-book.org/4ed/Reflection_Models/Specular_Reflection_and_Transmission) and the [interface notes](Transport.md). This checks the dielectric interface. The finite rough-surface light still uses a Schlick colour approximation.

## Local derivation of the mirror footprint

This calculation uses the reflection identity above. It is our derivation for this implementation, with no priority claim. Let P = unit(V+C), Q = unit(V−C), R perpendicular to P and Q. Set k = |V+C|²/4 and A = (1−c)/2 = s² / (2(1+c)). For unit V and C, the components along P and Q are √k and ±√(1−k). Write H = hP P + x Q + y R. Substituting L = 2(V·H)H−V into the cap condition C·L ≥ c gives

```text
C·L = 1 − 2(x² + k y²)
x² + k y² ≤ A
```

The projected squared radii are A and A/k. The chart with hP positive is regular when k > A. If the cap reaches −V, the map degenerates. The estimator continues the plane ellipse through that singular case, uses k ≥ 10⁻⁸ for division and reconstructs only its weighted centroid on the hemisphere. This continuation approximates energy in the singular region. When V = C the footprint is circular and its in-plane axes are interchangeable.

For the angular diagnostic, if the reflected ray falls inside the cap, H = N is optimal for a positive view cosine. Otherwise maximize nP √(1−x²−y²) + nQ x + nR y on the rim, where nP, nQ, nR are the corresponding components of N. Eliminating the multiplier from the two stationary equations and the rim constraint gives the local scalar form

```text
X = (1−A) nQ²
Y = (k−A) nR²
o = (1−k) √A nP
X/t² + Y/(kt+o)² = 1
x : y = (kt+o) nQ : t nR
```

The [test-only comparator](../../tests/RayAreaTest.mm) normalizes that direction back onto the ellipse after two fixed refinements. It is checked against a separate sweep over the cap circumference. It incurs no production shading work. At V exactly tangent and the cap centred at −V the halfway vector of the central ray is undefined. The interior limiting value of N·H is one.

## Local derivation of the planar area estimate

The geometric starting point is established. [Heitz and Hill, SIGGRAPH 2017, sphere/disk slides 64–73](https://blog.selfshadow.com/publications/s2017-shading-course/heitz/s2017_pbs_ltc_lines_disks.pdf#page=64) reduce an ellipse to a principal cone, discuss the cubic eigenproblem and use projected solid angle. The [LTC overview](https://eheitzresearch.wordpress.com/415-2/) explains fitting a cosine to a BRDF. Here the ellipse instead arises from reflecting a spherical light in halfway space. The following reduction to a **single positive scalar** and a weighted centroid is a local derivation.

Let w = α². Project N onto the ellipse plane and multiply coordinates by √(1−w). Write d = (d₁,d₂) for that target, D = d₁², E = d₂², and p, q for the scaled squared semiaxes. Locally approximate the GGX numerator and denominator, without 1/π, by K(z) = w/(w+|z−d|²)². The mean below is exact for this planar kernel before the renderer's peak clamp. Projection from a sphere, horizon clipping, geometry, Fresnel and visibility introduce separate errors.

View the ellipse from height √w above d. A patch dz on its plane subtends dω = √w dz / (w+|z−d|²)^(3/2). A second projected cosine contributes √w / √(w+|z−d|²), hence K dz. The cone of directions (z−d, √w) has dual matrix

```text
C = diag(p, q, 0) − b bᵀ,   b = (d₁, d₂, −√w)
```

For a direction m, the boundary mᵀ C⁻¹ m = 0 is obtained by substituting z = d + √w m_xy/m_z in the ellipse equation. The matrix has two positive eigenvalues λ₁, λ₂ and one negative eigenvalue −u. Expanding det(C+uI) gives

```text
1 = w/u + D/(u+p) + E/(u+q)
J = w + D [u/(u+p)]² + E [u/(u+q)]²
```

Every term on the right of the first equation decreases for u > 0, so there is exactly one positive root in [w, w+D+E]. The normalized eigenaxis pointing into the cap is proportional to (−d₁/(u+p), −d₂/(u+q), √w/u). Its vertical cosine is √(w/J). Reflection symmetry cancels both transverse components of the integrated direction. Orthographic projection along this axis gives an ellipse with squared radii λᵢ/(λᵢ+u). The vector integral thus has magnitude π√[λ₁λ₂/((λ₁+u)(λ₂+u))]. The determinant and its derivative imply λ₁λ₂ = wpq/u and (λ₁+u)(λ₂+u) = (u+p)(u+q)J/u. Projecting vertically and dividing by π√(pq) gives

```text
mean K = w / (√((u+p)(u+q)) J)
centroid = (d₁ p/(u+p), d₂ q/(u+q))
```

The centroid follows from z = d + √w m_xy/m_z and the ratio of the horizontal to vertical components of that same vector integral. At d = 0 the mean reduces to w/√((w+p)(w+q)). At zero radius it tends to the point kernel. The near-zero and axial limits give inexpensive negative controls.

## Choosing a bounded shader approximation

The [rank-one secular problem in LAPACK's DLAED4](https://netlib.org/lapack/explore-html/d7/dcd/group__laed4_ga8ecf391435afba887781b874d4acbf53.html) and [Jakovčević Stor et al., §§1–2](https://arxiv.org/pdf/1405.7537#page=2) provide context for seeking an individual eigenvalue. The code here solves a small exterior root with a fixed arithmetic budget. It makes no claim of the general-purpose solver's accuracy.

For our scalar equation, substitute M = w+D+E and a weighted disk radius r. With weights D/(M+p) and E/(M+q), set r to the weighted mean of p and q. Replacing p and q by r gives the quadratic root u₀ = (M−r+√((M−r)²+4wr))/2. The [shader](../../Glass.metal) starts at max(w,u₀). For sᵢ = u/(u+pᵢ), Newton's method on the original rational equation gives u ← u [1 + (w−u+Σ dᵢ² sᵢ)/J]. Folding the factor k through the second denominator avoids forming the unbounded semiaxis A/k explicitly.

The [finite light function](../../Glass.metal) reconstructs H from the planar centroid. For the local denominator d = 1−(1−w)(N·H)² it multiplies the planar mean by (J/d)² to restore the point response at that centroid. It uses (V·H)/√k to approximate the reflection Jacobian relative to the central direction and 2/(1+c) to convert mean cap radiance to projected normalization. The full spherical projection includes 1/hP. Dropping it offsets the broadening from the planar kernel in this approximation. Retaining that factor overestimated near-tangent groups in the first experiment. Geometry and Fresnel are sampled once. No light texture lookup, random history sample, extra geometry or auxiliary target is required by this helper.

Near the horizon the project uses a local circular-segment approximation. For a uniform unit disk cut by a line at signed offset t, direct integration of 2√(1−x²) gives the surviving fraction f = 1/2 + (asin t + t√(1−t²))/π. Its first moment divided by f is 2(1−t²)^(3/2)/(3π f). To avoid per-pixel inverse trig, the shader approximates f by 1/2 + t(5/8 − t²/8), which has the same endpoint and midpoint values. The effective width s√(w/(w+A)) and first-order shift of V·H approximate an aperture narrowed by gloss. Dividing by max(0.002,N·C) before the caller applies its cosine makes the response continuous at the centre gate. Physical clipping of a weighted ellipse would require a more complete calculation.

The [point function's](../../Glass.metal) safety floor on d² clips peaks when w < τ = 0.001. The excess of the planar kernel over the clamped value inside |z−d|² < τ−w integrates to π(1−w/τ)². This follows by integrating w/(w+r²)² − w/τ² in polar coordinates. Clamping only the final mean overestimates sharp highlights when the peak occupies a small part of the cap. Compensation for a partially covered clipped peak remains approximate.

For distant, smooth contributions, the shader tests A < 0.001 k M and (N·C)² > 4s². In the planar model, the Hessian of K divided by K is −4I/M + 24 ddᵀ/M² at the centre. The ellipse covariance is diag(p,q)/4. The second-order mean correction therefore scales with the ratio of the squared major radius to M. The two inequalities are local engineering thresholds. They are tested against the same integrated reference and keep the shortcut away from horizon crossings. They do not bound every higher-order visibility or Fresnel term.

### Alternatives and neighbouring systems

- [Dupuy, Heitz and Belcour, §§5.2–5.3 and fig. 7](https://onrendering.com/data/papers/pivot/pivot.pdf) transform spherical caps and fit GGX using a precomputed table. They also show where grazing highlights lose elongation. That failure motivates the oblique survey below.
- [Heitz and Hill, slides 71–73](https://blog.selfshadow.com/publications/s2017-shading-course/heitz/s2017_pbs_ltc_lines_disks.pdf#page=71) use a projected ellipse with an irradiance lookup. A fitted LTC and independent clipping table remain candidates if measurements show the arithmetic here costs too much or the horizon needs greater accuracy.
- [Heitz, JCGT 2018, §§1.2–2](https://jcgt.org/published/0007/04/01/paper.pdf#page=3) samples visible microfacet normals through projected ellipsoids. [Dupuy and Benyoub, 2023, §§2–3](https://arxiv.org/pdf/2306.05044#page=3) sample the visible normal distribution via a spherical cap. Such samplers can generate glossy continuation rays. A sampled continuation needs its matching probability density, visibility and convergence checks. The cap in that sampler is defined by the view and the microfacet distribution. The cap here is the physical emitter aperture.
- [Tokuyoshi and Kaplanyan, JCGT 2021, §4.2 and fig. 5](https://www.jcgt.org/published/0010/02/02/paper-lowres.pdf#page=5) address filtering due to the **pixel** footprint. Derivative estimates are sensitive near silhouettes and at grazing angles. The finite light must remain the same angular size at every output resolution. Separately inspect subpixel highlights through [settingWidth and the material passes](../../Glass.metal) with a moving camera. Counting the lamp aperture again in pixel-variance filtering would broaden the same feature twice.

## Finite-light checks and case history

Run from the project root under the [shared launcher](../../../Tools/serial-unreal.py). [RayAreaTest.mm](../../tests/RayAreaTest.mm) needs only Foundation and Metal. It extracts the actual point and finite functions from [Glass.metal](../../Glass.metal), concatenates [Transport.h](../Transport.h) and supplies a small diagnostic compute consumer. It uses safe math mode with fast FP32 functions, matching the [Metal build options](../../Makefile). This does not exercise fragment bindings, contact shadows, exposure or display.

```sh
python3 Tools/serial-unreal.py /bin/bash -ec '
  work=$(mktemp -d /private/tmp/OrraLight.XXXXXXXX)
  xcrun clang++ -std=c++20 -O3 -Wall -Wextra -Werror -fobjc-arc \
    -fmodules-cache-path="$work/cache" -framework Foundation -framework Metal \
    OrraMetal/tests/RayAreaTest.mm -o "$work/RayAreaTest"
  MTL_DEBUG_LAYER=1 "$work/RayAreaTest"
'
```

The [test](../../tests/RayAreaTest.mm) uses no world assets. There are 22 explicit cases and 1,120 combinations of view angle, light angle, azimuth and radius at roughness 0.27, including three permutations of the normal axis. The reference uses double precision, uniform azimuth and cos θ = 1−(1−c)r² with radial weight 2r. Explicit cases use 256 × 1,024 midpoint samples. Doubling both dimensions from 128 × 512 changed their RGB vectors by at most 0.0042% relative to the fine reference among positive centre cosines. The survey uses 80 × 256 and recomputes each group's largest absolute red outlier at the finer resolution. The radial substitution improves centre resolution for narrow highlights. No finite grid proves a worst-case bound.

The following values come from the two-refinement helper on Apple M5 Max with API validation on 15 December 2026 UTC. F₀ = (0.04, 0.19, 0.76). The table reports the first channel, after centre cosine multiplication. The initial column records the earlier single-rim-step approach. A dash denotes a later test case.

| Synthetic configuration | Initial | Integrated estimate | Reference |
|---|---:|---:|---:|
| Sharp, centred on the mirror | 1.451734 | 3.082232 | 3.082921 |
| Sharp rim | 1.062624 | 1.262127 | 1.339030 |
| Centred | 0.057346 | 0.116275 | 0.116199 |
| Off axis | 0.072786 | 0.031555 | 0.032174 |
| Broad | 0.000168 | 0.000536 | 0.000551 |
| Grazing | 0.005146 | 0.005374 | 0.005030 |
| Low horizon | 0.002219 | 0.004694 | 0.004111 |
| Roughness floor | — | 0.919839 | 0.920341 |
| Roughness floor, rim | — | 0.866328 | 1.007119 |
| 89° view and light, 176° azimuth, s = 0.23 | — | 0.812558 | 1.015867 |
| Exactly opposite on horizon | 0 | 0 | 1.023650 |

Group error is Σ |estimate − reference| / Σ reference within each channel. The [test](../../tests/RayAreaTest.mm) checks all three channels separately. These are normalized absolute errors of sampled configurations. They are neither per-pixel worst cases nor perceptual error metrics.

| Lower of N·V and N·C | Red | Green | Blue |
|---|---:|---:|---:|
| ≥ 0.70 | 0.130% | 0.129% | 0.129% |
| [0.45, 0.70) | 0.893% | 0.458% | 0.369% |
| [0.12, 0.45) | 1.449% | 1.070% | 0.652% |
| [0, 0.12) | 3.912% | 3.686% | 3.621% |

The worst absolute red outlier in the last group measured 2.919556 versus 3.315766 at 89° on both sides and s = 0.07. The near-tangent labelled configuration above reaches 30.28% relative error in its worst channel. In the explicit grazing case the earlier method was closer. One constant-size approximation does not resolve the full cap at all angles.

### What changed and why

1. With the original angular helper the direction length could be wrong by 0.06325 and the sampled maximum N·H fell short by up to 0.04120. Against 8,192 angular samples and the analytic interior maximum, the [test-only constrained solver](../../tests/RayAreaTest.mm) has a maximum deficit of 6.93 × 10⁻⁵, length error below 6.6 × 10⁻⁷ and cosine-cone violation below 1.4 × 10⁻⁷. Choosing the centre alone loses up to 0.86745. Improving this direction alone left the energy bias unresolved.
2. Independent bisection and physical-plane quadrature of six different ellipses gave a maximum relative mean error of 4.03 × 10⁻⁶ and centroid distance error of 2.21 × 10⁻⁷. The earliest planar-to-sphere mapping still produced about 21% grazing-group red error with a coarse 32 × 96 quadrature. The revised mapping removed the major-axis clamp, accounted for curvature at the centroid and estimated the visible segment. The final table uses the denser grid above.
3. Without the correction for d² clipping, the roughness-floor case produced 1.344452 against 0.920341. The shader estimates the fraction of the clipped peak covered by the aperture using the ratio of the current to centred planar mass. The correction is exact only in the full-coverage planar limit. The rim tests expose residual bias.
4. One refinement gave 4.040% grazing red error. Two gave 3.912%. The second adds one pair of component divisions, a scalar division and vector arithmetic per finite evaluation. The far-field branch avoids both. These are source-level operations, with compiler lowering and actual fragment timings still to measure.
5. The survey's sum of absolute red errors was 4.733 for the finite response and 487.49 for a point-only negative control. In the two point limits the returned float RGB vectors matched the point function exactly. The dielectric interface differed from the independent angle equations by at most 1.51 × 10⁻⁶ in reflected power or transmitted cosine, including probes on both sides of the critical angle.

The finite function is pure. It takes material and direction inputs per shading call. Neither lighting updates nor a global simulation step need to schedule its math. Verify the shared material path in motion at native resolution, especially the sharp rim, tiny grazing highlights, silhouette motion and mixed LODs. The current centre gate and single visibility value cannot integrate a partially occluded emitter.

## Horizon, normalization and the pixel footprint

**Status on 15 December 2026 UTC.** The preceding finite-source tables record the implementation with two root refinements and a centre cosine gate. The experiments below use private shader variants and a standalone test harness. [Glass](../../Glass.metal) at SHA-256 prefix `b7f2363b3391` and [RayAreaTest](../../tests/RayAreaTest.mm) at `ee5b25ebf6dc` still used the earlier centre gate. Treat later integrated revisions separately.

The replacement uses the same scene-linear units. It keeps the current material's Fresnel and visibility conventions. Normalizing the distribution does not make the complete BRDF energy conserving. Tests of the direct term, the projected distribution and the actual game answer separate questions.

### Normalize once

For t = sin²θ, w = α² and d = w + (1−w)t, the projected GGX mass element after azimuthal integration is w dt / d². Its cumulative distribution is x = t/d, which runs from zero to one. This is also the inverse of the sampling law in [Walter et al., EGSR 2007, eqs. 33–36, p. 7](https://www.graphics.cornell.edu/~bjw/microfacetbsdf.pdf#page=7). The following loss calculation is local. Replacing d² by max(ε²,d²) removes the integral from t = 0 to (ε−w)/(1−w) of the difference between the two kernels. For w < ε this is exactly (1−w/ε)²/(1−w). At α = 0.022, ε = 0.001, the removed projected mass is 26.64%. A light with a very small apparent diameter exposes the loss most clearly.

A single material floor on α bounds the distribution. Keep 0.022 ≤ α ≤ 1 and compute the nonnegative sine square from a saturated cosine, then d by fused multiply-add. At the smoothest setting d ≥ 0.000484 and the largest value of D is about 658 sr⁻¹. The squared denominator can be as small as 2.34 × 10⁻⁷. FP32 arithmetic throughout this path avoids reliance on FP16 subnormals. The [Filament material model, §4 on specular D, listings 1–2 and §4.8](https://google.github.io/filament/main/filament.html) explains why cancellation at N·H approaching one and reciprocal range deserve separate attention. The [Metal language specification, floating-point math and geometric functions](https://developer.apple.com/metal/Metal-Shading-Language-Specification.pdf?changes=_6) defines the language operations. The local numerical checks use the application's safe math mode and fast floating-point function selection.

### Let the emitter cross the horizon

[Lagarde and de Rousiers, Moving Frostbite to PBR v3.2, §4.7.2.2, figs. 34–35 and listing 7](https://media.contentapi.ea.com/content/dam/eacom/frostbite/files/course-notes-moving-frostbite-to-pbr-v32.pdf#page=45) distinguish a frontal sphere from a tilted sphere intersecting the receiving horizon. The independent reference here follows the projected area of the visible cap. For z = N·C and |z| < s define ρ = √(s²−z²) and ψ = acos(−cz/(s√(1−z²))). The projected boundary consists of an elliptical emitter arc and a circular horizon arc. The normalized area is

```text
E = [atan2(ρ,c) − cρ + z s² ψ] / (π s²).
```

Outside this interval E = max(0,z). In particular E(s,z) − E(s,−z) = z. For z = 0 the exact correction divided by s is (asin s − sc)/(π s³). It starts at 2/(3π) with terms s²/(5π) and 3s⁴/(28π). A shared approximation uses t = |z|/s and adds s(1−t)^(5/2) [a + t(2.5a−0.5 + tb)] to max(0,z). The leading coefficients follow the expansion. The remaining terms in a and b are approximations on 0 ≤ s ≤ 0.44. The exponent accounts for the small segment area times the vanishing cosine at the edge. The coupled coefficient in t enforces slope 1/2 through z = 0. A least-squares fit of the remaining quadratic coefficient b against the exact angular area used positive radii in steps of 0.0002, 161 equally spaced t samples and weighting by s². On a separate grid with s in steps of 0.001 and t in steps of 0.001 the double-precision maximum absolute error fell from 0.000639 to 0.0000423. Both grids refer to the same dimensionless quantity E.

For specular light, approximate the smaller segment fraction by a polynomial times (1−t)^(3/2). This follows the flat disk area [acos(t)−t√(1−t²)]/π and has the correct midpoint, slope and leading endpoint term. Let f denote the visible side's fraction. Reorient the source to centre cosine E/f and compress the aperture by f. Its vertical half-height relative to a full radius is h = (1+z/s)/2. Preserving both its height and area in an equivalent ellipse gives aspect h²/f. This is a moment approximation. The cap's exact visible solid angle fraction on the small side is [acos(t)−c acos(ct/√(1−z²))]/[π(1−c)], from spherical excess of the clipped lens plus its boundary curvature. A first-order estimate of this fraction in a prototype left the off-axis errors unresolved. Real occluders still come from the scene's shadow functions. Surface normal tilt and geometric visibility are separate issues, as illustrated by [Chiang et al., Taming the Shadow Terminator, pp. 1–2](https://www.yiningkarlli.com/projects/shadowterminator/shadow_terminator_v1_0.pdf).

### One scalar root and one frame

For one receiver and source, the offset coordinates need no explicit tangent vectors. Write nᵥ = N·V and nₗ = N·L after clipping. N·P = (nᵥ+nₗ)/(2√k), x² = (nᵥ−nₗ)²/[4(1−k)] and y² = 1−(N·P)²−x². Clamp x² to the available squared tangent length. The frame can be shared by several distinct material lobes. At each lobe, put X = (1−w)x², Y = (1−w)y², M = w+X+Y and use p and p/k for the adjusted squared semiaxes including the factor (1−w). In the earlier planar equation, replace X/(u+p) + Y/(u+p/k) by (X+Y)/(u+r), matching at u = M. Solving gives

```text
r = p + p(1−k)Y(M+p) / [p(X+kY) + kM(X+Y)]
b = M − r
u = max(0,b) + 2wr / [√(b²+4wr) + |b|].
```

The expression for u is algebraically the positive quadratic root. Using the conjugate avoids cancellation at large negative b, a general technique discussed in [PBRT 4, Mathematical Infrastructure, Quadratic](https://www.pbr-book.org/4ed/Utilities/Mathematical_Infrastructure). When X = Y = 0 the exact u is w for every radius. The first candidate uses no Newton iterations, reconstructs V·H and N·H by scalar products in that basis and reuses the inverse square root of the determinant for the centroid. It returns the integrated direct RGB contribution and E separately. Multiplying its return by max(0,z) again would recreate the old horizon defect. The direct term is pure. It takes the current squared aperture radius and squared receiver distance in matching units, without a per-light update, allocation or material state change.

The ellipse and the plane of incidence do not generally share their axes. An off-axis test exposed a 42.4% red error even with a correct diffuse cap. Interpolating the transverse variance toward the equivalent circle as the incidence plane rotates gives a bounded approximation. With the old aspect a, use a′ = a / [1−(1−a)y²]. This is harmonic interpolation between a and 1. The ratio of squared radii then uses k′ = k a′². It is cheaper than rotating and diagonalizing the full covariance. The low horizon case at 83° view, 89° source, 198° azimuth, s = 0.19 and roughness 0.42 fell to 13.0% red and 15.0% worst channel error. This still left a 28.2% worst channel error for a partially hidden source at 61° view, 94° source, 165° azimuth, s = 0.24 and roughness 0.4. Both cases remain in the staged test.

### Filtering the illuminated pixel

[Tokuyoshi and Kaplanyan, JCGT 10(2), §§4.2–5.1, eqs. 9, 13–14 and listing 5](https://www.jcgt.org/published/0010/02/02/paper.pdf#page=13) derive projected NDF filtering and discuss an isotropic approximation using screen derivatives of the normal, shared across lights. Their clamped kernel bounds overfiltering. Our geometric-mean approximation uses the Gram matrix G of the two derivatives of the final unit normal. For k = 1/π, the two eigenvalues of wI+kG are the broadened squared widths. Use W = √det(wI+kG) = √[w² + kw trace(G) + k² det(G)] before the same 0.18 additive cap and unit bound. This keeps the central height of the corresponding elongated GGX density even though its azimuth has been discarded. The approximation can lose directional detail. It assumes the normal varies linearly within a pixel and the viewer and emitter are locally constant. Keep the original material width in the masking term for this comparison. Applying the pixel variance twice, such as on an already broadened setting, would attenuate sharp highlights again.

Screen gradients cannot recover normal detail already removed by a mip chain. [Olano and Baker, LEAN Mapping, abstract and supplemental resources](https://userpages.cs.umbc.edu/olano/papers/lean/) describe linearly filterable moments in a common tangent space. [Toksvig, Mipmapping Normal Maps, pp. 1–5](https://download.nvidia.com/developer/SDK/Individual_Samples/MEDIA/docPix/docs/Mipmapping_Normal_Maps.pdf#page=3) uses the length of the mean normal as a dispersion estimate for a different lobe model. Renormalization and two-channel reconstruction can lose that length. [Han et al., Frequency Domain Normal Map Filtering, abstract](https://www.cs.columbia.edu/cg/normalmap/) give a convolution formulation, emphasizing the nonlinearity of averaging normals. A future texture solution should identify which subpixel variance is already prefiltered at asset compilation and which remains in the resolved surface gradients.

### Local shape correction for a filtered GGX peak

This is a derivation for the current experiment. Let W denote the filtered squared width, w the authored squared width, and x = t/[W + (1−W)t] the filtered projected CDF. Define C(x) = 2x − 3x² and multiply the filtered density by 1 + (1−w/W) C(x). Since ∫₀¹ C(x) dx = 0 the projected distribution retains unit mass. C(0) = 0 keeps the filtered peak. C(1) = −1 restores the authored far tail. The remaining shape has a second independent check. On the tangent plane, let r² be the squared radial coordinate and D = w/(w+r²)². An isotropic pixel kernel with small per-axis variance σ² adds (σ²/2) ΔD to first order in variance. For W = w+4σ², differentiating D shows that the difference from simply widening the lobe, divided by D, is (4σ²/w) C(r²/(w+r²)). The result is local to a small tangent-plane kernel. Strong anisotropy and the finite support of a pixel are still approximated.

Applying the centre value of this correction to the finite light is biased. For a source with fixed angular support, use the identity D C(x) = −W ∂D/∂W − ½W² ∂²D/∂W², obtained directly by differentiation. Scalar derivatives commute with integration at positive W. For the planar mean A from the ellipse derivation above, let λᵢ = u/(u+pᵢ), hᵢ = 1−λᵢ, and J = W + Σ Xᵢ λᵢ². Use the unscaled planar w/(w+|z|²)² law here, holding pᵢ and Xᵢ fixed. Implicit differentiation gives u′ = u/J. Define

```text
F = Σ Xᵢ λᵢ² hᵢ / J,    S = Σ Xᵢ λᵢ² hᵢ² / J
T = (λ₁+λ₂)/2,          H = (λ₁h₁+λ₂h₂)/2
K = W/J,                B = 1+T+2F
G = H + 6S − 4F(1+F) − B(B+1+2F)
⟨C⟩ = [−W A′ − ½W² A″]/A = K(2B + ½K G)−1
```

In a separate double-precision check with the exact secular root, 256 radial and 512 angular midpoint samples on each of the six physical ellipses in [the planar test](../../tests/RayAreaTest.mm) agreed to a maximum absolute 4.96 × 10⁻⁷. This does not establish the same accuracy on the sphere. In particular, the shader's changing projected scale (1−W), the approximate root, directional Fresnel, the cosine term, clipping and normalization of the reconstructed halfway vector introduce additional approximations. For a centred circular source of squared radius p, the expression reduces to T(1−T), with T = W/(W+p). At p = 0 it recovers the point correction.

### What can be inferred from the small kernels

An independent synthetic command buffer used 65,536 threads, 16 different light directions and distances per thread and 128 threads per threadgroup. The CPU read the [Metal GPU start time](https://developer.apple.com/documentation/metal/mtlcommandbuffer/gpustarttime) and [GPU end time](https://developer.apple.com/documentation/metal/mtlcommandbuffer/gpuendtime) after command completion. The installed macOS SDK's `MTLCommandBuffer.h`, lines 285–294, specifies seconds and when the timestamps are valid. It discarded three warmups per configuration and took the median of seven interleaved command buffers. Validation was on for numerical checks and off for timings. The external load and GPU clock varied substantially on this shared Mac. Compare formulas within a run. A synthetic command omits textures, shadow reads, overdraw, the hardware rasterizer, cache contention with the rest of the program and presentation. Apple's [M5 GPU architecture discussion, Dynamic Caching and occupancy](https://developer.apple.com/videos/play/tech-talks/111431/) describes how register lifetimes and cache residency affect throughput. [Apple's shader optimization guidance on function constants and precision](https://developer.apple.com/videos/play/tech-talks/111373/) motivates testing specialized paths. Only the renderer's 3840 × 2160 measurements can establish a frame cost.

### Private numerical evidence through 05:49 UTC

A small Objective-C++ test at SHA-256 prefix `6caaf65f0af0` used the new emitter functions in a minimal source assembled with the production normalization helper and the same point wrapper proposed for integration. The medium parameter in this fixture is 196 cm². The test included 26 dense labels, the 1,120-case positive survey above, 1,260 partial cases and 720 boundary triplets. The partial cases used views at 0°, 45°, 75°, 87° and 89°, roughnesses 0.14, 0.27, 0.44 and 0.81, azimuths 15°, 167° and 180°, s values 0.014, 0.105 and 0.39, and centre cosine divided by s in {−0.95, −0.6, −0.2, 0, 0.2, 0.6, 0.95}. For the harmonic aspect shader at `fcc38032e774`, maximum diffuse error was 2.14 × 10⁻⁵. Maximum RGB change across each boundary triplet was 0.136% relative to the greater neighbour or 0.01, whichever was larger. The new partially hidden label above **failed** the 18% bound. Group-average success alone would have concealed it.

A separate pixel integral at `efed0ae15038` used 4,716 cases. Normals were normalized affine fields over a unit square. The two slope vector lengths and correlation were (0,0,0), (0.037,0.037,0), (0.11,0.11,0), (0.08,0.005,0), (0.072,0.072,0.85) and (0.26,0.12,0). Each nonflat pixel moved in quarter-pixel steps from −1.5 to +1.5 at transverse offsets 0 and 0.42. Mirror axes were at 0°, 56° and 78°, roughness at 0.09, 0.165, 0.285 and 0.48, and s at 0, 0.026 and 0.116. The CPU used a 41 × 41 sample square for point light, or 11 × 11 square samples each with 11 radial and 32 azimuthal samples for a finite light. Every 149th row starting at index one received a higher-resolution check. Reference L1 changed by 0.24%, with 4.19% maximum individual change. Variants ran on Metal with analytically supplied normal derivatives. These are direct response tests. They omit temporal reconstruction and actual fragment quad derivatives.

| Approximation | Red L1 | Peak L1 | Change L1 |
|---|---:|---:|---:|
| Unfiltered | 41.74% | 157.39% | 167.35% |
| Local largest-eigenvalue width, coefficient 0.115 | 20.84% | 35.97% | 66.19% |
| Conservative trace from listing 5 | 33.49% | 37.06% | 47.81% |
| Mean trace | 19.78% | 10.60% | 36.81% |
| Geometric mean | 17.51% | 5.31% | 41.99% |
| Geometric mean with C at the representative angle | 12.98% | 5.31% | 34.80% |

These ratios divide the sum of absolute errors by the sum of reference values. Peaks use the centred positions. Change uses the magnitude of consecutive differences along a row. The reference varies smoothly, so a low error in motion requires matching its variation as well as the peak. The off-axis and fully visible limits still require independent checks.

The 05:49 UTC run on an Apple M5 Max gave the following within-run medians in microseconds per 1,048,576 evaluations. Random starting directions were rotated about N by approximately 0.01 rad each iteration and distance squared multiplied by 1.032. The initial random generator was MT19937 with seed 413. The mixed test varied view and source polar angles independently between 0° and 89°, azimuth between 0° and 180°, s between 0.009 and 0.189 and roughness between 0.08 and 0.84. The near-mirror group used matched polar angles and azimuth between 174° and 180°. The grazing group fixed the source near the horizon. The distant group used s between 0.008 and 0.032 with light polar angle below 70°.

| Isolated formula | Mirror | Mixed | Grazing | Distant |
|---|---:|---:|---:|---:|
| Point | 15.88 | 16.25 | 15.83 | 15.79 |
| Earlier two-refinement helper | 96.08 | 102.46 | 93.12 | 104.25 |
| Unclipped, fixed axes | 49.75 | 49.75 | 50.13 | 42.25 |
| Unclipped, harmonic aspect | 52.96 | 52.75 | 53.29 | 45.50 |

The fixed-axis and harmonic rows share the newly normalized GGX convention. Their comparison with the earlier row includes the change of physical model. Separate direct terms must be validated at the renderer call sites, especially diffuse wrap, tissue transmission, wet layers and emissive bulbs. The slope derivatives should be evaluated after all normal edits and outside the light loop, once per distinct surface normal. Frame timing and scene evidence belong to the renderer's measurements.

### Off-axis revision and numerical checks at 06:00 UTC

The clipped ellipse estimate for N·L uses two related values. Let z be the shifted centre cosine, nᵥ the viewer cosine and h₁ the first component of the centroid weight p/(u+p). The projected linear estimate is z + (nᵥ−z)h₁. The spherical estimate reconstructs N·L from the reflected halfway direction. Blend from the first to the second by the square of the corrected aspect. This keeps the spherical result for a fully visible source and reduces the excursion normal to the horizon when the cap is compressed. The weight is a geometric approximation to the compressed variance. It does not integrate a tilted nonelliptical segment exactly.

Private shader `f4f761530b57` passed the unchanged 4,566-case staged test `6caaf65f0af0` on Apple M5 Max with Metal validation. In that assembly, [the shared interface](../Transport.h) and the original unit-vector function surrounded the staged emitter source. A point wrapper delegated to the same unconvolved GGX implementation. The low horizon error fell to 7.66% worst RGB and the partly hidden error to 15.99%. The test budget remained 18% for these two geometries. The sharpest normal-incidence mirror gave 6.576650 against 6.576651 in the first channel. The point limit differed by at most 3.29 × 10⁻⁷ relative. Across the 720 boundary triplets the maximum change was 0.137% RGB and 0.000080 diffuse. Red L1 in the four earlier positive groups was 0.128%, 0.824%, 1.328% and 4.803%. Partial-source red errors grouped by negative, zero and positive centre cosine were 14.82%, 7.82% and 5.81%.

That isolated formula took 53.37, 53.42, 53.67 and 45.62 µs in the mirror, mixed, grazing and distant kernels respectively. The earlier two-refinement version took 96.37, 98.50, 91.79 and 104.29 µs in the same run. The emitter frame can be reused across multiple distinct lobes at one receiver. Evaluate one primary lobe per material path and preserve genuinely additional interfaces. A compiler may already eliminate unused writes. A baseline that computed a point result immediately before overwriting it and another using mutually exclusive branches took similar times in an earlier experiment. This isolated arithmetic difference does not explain an entire opaque-pass slowdown.

### Cross-check the filtering law

Under plane projection, the physical spherical denominator is W + (1−W)t. Put β = 1−W. The unscaled planar CDF above becomes X = βx where x = t/[W + βt]. To convert the integrated correction, compute ⟨X⟩ = 1−KB/2, then ⟨C(x)⟩ = [⟨C(X)⟩ − 2W⟨X⟩]/β². This version can lose precision near W = 1. The following local rearrangement eliminates that last division. For projected squared radii rᵢ and projected squared offsets dᵢ², use pᵢ = βrᵢ and Xᵢ = βdᵢ² in the secular solve. The symbols λᵢ, hᵢ, J and K have the earlier meanings.

```text
gᵢ = rᵢ/(u+pᵢ),    sᵢ = dᵢ² λᵢ²/J,    G = (g₁+g₂)/2,    U = Σsᵢhᵢ
μ = Σsᵢ + K(G/2−U)
3 Var(x) = K² [ (Σgᵢ² − G²)/4 + 3(Σsᵢgᵢλᵢ + U²) ]
⟨C(x)⟩ = μ(2−3μ) − 3 Var(x)
```

Here μ is the projected mean of x. The last line uses the fact that C is quadratic. Where a continued plane ellipse extends beyond the unit hemisphere, bound the approximate average by the physical range [−1, 1/3]. The formula is exact for the projected kernel with the exact root. A finite-light angular integral still carries the approximations above.

The spherical check uses a separate invariant. For fixed V, integrate the normalized emitter response over every centre direction C. Interchanging the C and incident-direction integrals shows that this equals the ordinary reflected directional albedo times 2/(1+c), since every incident direction is covered by 2π(1−c) of centre solid angle. The independent CPU estimate uses the projected CDF and the [reflection Jacobian in Walter et al., eqs. 13–14](https://www.graphics.cornell.edu/~bjw/microfacetbsdf.pdf#page=4). With V·H positive the measure after cancelling D carries (V·H)/(N·H), the positive light cosine, Fresnel and both project-specific visibility factors. Restrict azimuth to N·L > 0. This checks the **commutation of angular integration**, independent of whether the chosen visibility model matches a specific real material.

For this check the private `284cc651c7d6` fixture used 434,688 queries across 207 groups. The projected mass test used 512 inverse-CDF samples at nine roughnesses from 0.03 to 1 and seven gradient widths from 0 to 1. The source sweep used view angles of 0°, 65° and 86°, roughness 0.03, 0.1778, 0.27 and 0.67, isotropic gradients 0, 0.043 and 0.11, and s = 0, 0.015, 0.115 and 0.44. It used 1,024 radial samples at normal incidence and 92 radial by 40 azimuthal samples otherwise, concentrated around the mirror direction. The CPU used 1,280 CDF samples and 128 azimuths. The table reports the blue channel, F₀ = 0.76, for nonzero gradients and apertures. Each entry is a sum of absolute errors divided by the sum of expected responses for that view. Corrections are applied to the width-filtered distribution only.

| Private correction | 0° | 65° | 86° | Pixel red L1 | Pixel change L1 |
|---|---:|---:|---:|---:|---:|
| Width only | 0.62% | 2.11% | 2.84% | 17.49% | 41.99% |
| Centroid with a centred-source heuristic | 3.58% | 6.81% | 9.55% | 13.44% | 35.98% |
| Planar average of C(X) | 0.58% | 2.57% | 4.27% | 12.67% | 35.51% |
| Converted average of C(x) | 0.56% | 2.35% | 4.00% | 12.66% | 35.52% |

The maximum projected mass error was 2.42 × 10⁻⁶ and the integrated point reference differed by at most 0.92% across these variants. Using the centred-source correction unchanged in the renderer would add avoidable bias. These comparisons use the earlier harmonic footprint, with no correction to the matching point of the root. They are private mathematical tests. They do not establish the effect on the actual image, normal-map mip data or history reconstruction.

### Angular support and the positive root at 06:09 UTC

**Scope.** These results use the private standalone Metal assembly described above. The plain shader has SHA-256 prefix `6794211b3897`, the optional pixel-filtered shader `698796a66d08` and the expanded test `16dc25634658`. The test reads the unit normalizer, the emitter source and the point wrapper in that order. It includes the same [dielectric interface](../Transport.h). The transport inputs use centimetres and a squared source radius of 196 cm². The results do not include the game's material selection, shadow mask, fog, visibility, temporal passes or display transfer.

When Y is large and k is small, matching at M overstates how far the major-axis coordinate pulls the solution away from the peak. For the scalar root above, the exact relation is u = w + Xu/(u+p) + Yku/(ku+p). Set a = w+X. The first term w+Xu/(u+p) is at most a. Evaluate the major-axis contribution once at a. This gives an anchor a + Yka/(ka+p) in [a,M]. The exact u may lie on either side of that anchor. Substituting this anchor in place of M **only in the equation for r** gives

```text
A = a(kM+p),    B = ka+p
r = p + p(1−k)Y(A+pB) / [p(X+kY)B + kA(X+Y)]
```

The common denominator cancels, so this adds no division relative to matching at M. Keep M in b = M−r. The positive root still uses the conjugate. For a circular aperture or a single nonzero coordinate, the matching choice makes no difference. Underflow protection in the denominator covers the zero-offset case.

A very stretched half-vector footprint can concentrate the incident energy near a vertical chord of the source. In the unshifted frame, let z = N·C, v = N·V and a = (N×V)·C. The offset from the reflected azimuth plane is a/√(1−v²). The small-disk chord half-span is approximately √q where q = max(0, s²−a²/(1−v²)). For a partially visible disk, use m = max(0,z,(z+√q)/2) as the midpoint of its visible chord. With e the shifted centre cosine and the earlier hᵢ, λᵢ, the tested correction is

```text
δ = (m−e) (q/s²) λ₁⁵ h₂²
V·H ← saturate(V·H + (N·H)δ/2)
linear light cosine ← e + (v−e)h₁ + δ
```

The derivative of 2(N·H)(V·H)−v with respect to V·H motivates the first shift near N·H = 1. The blend is a local heuristic. It fades with the remaining chord support and with loss of elongation. Fully visible sources use δ = 0. The extra term gives neither an exact clipped ellipse nor an independent visibility sample. For comparison, [Lecocq et al., SIGGRAPH 2015 abstract, edge integral and extension](https://history.siggraph.org/wp-content/uploads/2022/10/2015-Talks-Lecocq_Accurate-Analytic-Approximations-For-Real-Time-Specular-Area-Lighting.pdf#page=1) handle the horizon explicitly through clipping and describe edge subdivision for distorted half-vector integrals. Their polygonal method and per-edge costs do not transfer directly to this spherical-cap model.

### Independent angle grid and controls

The new test adds 4,096 projected-density samples to the earlier 4,566 cases. It uses 512 inverse-CDF midpoints at roughnesses 0.03, 0.14, 0.17, 0.19, 0.27, 0.47, 0.7 and 1. The eye and light coincide at each H. Dividing the point result by the known Fresnel, visibility and sample Jacobian factors recovers the mass integral. Maximum absolute mass error was 9.16 × 10⁻⁷. The old denominator clamp removed 0.266385 in the negative control, consistent with the analytic loss above.

A separate 1,152-case set brings the total to 9,814. Use 32-bit state 1632577311 and the recurrence state = 1664525 × state + 1013904223 modulo 2³². Each draw returns (state+0.5)/2³² after advancing. Cycle through the six rows below. Each case uses five draws in order for log-uniform s from 0.0075 to 0.44, uniform roughness in the listed band, v = 0.008 + 0.892 U^2.3, light cosine and azimuth. For partial sources z = s(2U−1). For full sources z = clamp(v+s(2.4U−1.2),s,0.999). At zero-based indices divisible by seven use πU azimuth. Otherwise use π+asin(s)(3U−1.5). The CPU reference used 96 radial by 320 angular samples. Doubling both dimensions on the 40 indices congruent to 3 modulo 29 changed the sum of response vector lengths by a normalized absolute difference of 0.00622%. Use the sum of the norms of the differences in the numerator.

| Support and roughness | Revised root alone, red L1 | With chord, red L1 | With chord, green L1 | With chord, blue L1 |
|---|---:|---:|---:|---:|
| Partial 0.03–0.17 | 9.854% | 7.955% | 7.989% | 8.161% |
| Partial 0.18–0.41 | 7.747% | 5.899% | 5.807% | 5.594% |
| Partial 0.41–0.96 | 7.611% | 7.953% | 6.256% | 5.335% |
| Full 0.03–0.17 | 1.408% | 1.408% | 1.096% | 0.652% |
| Full 0.18–0.41 | 1.134% | 1.134% | 0.839% | 0.451% |
| Full 0.41–0.96 | 3.887% | 3.887% | 2.620% | 1.366% |

The chord slightly increased the partial broad-band red error. On the previous regular grid the revised root and chord gave positive-group red L1 errors 0.128%, 0.881%, 1.181% and 4.044%. For the partial set at negative, zero and positive centre cosines those errors were 8.514%, 1.869% and 4.095%. The low horizon and partially hidden labels gave 7.64% and 12.95% worst-channel error. A total of 720 boundary triplets gave a maximum RGB step of 0.0975% and a diffuse step of 0.000080. The point limit differed by at most 3.29 × 10⁻⁷ relative. The Fresnel discrepancy stayed below 1.51 × 10⁻⁶. A separate broader set of 73,710 boundary probes included views below the shading tangent. The largest unfiltered red change divided by max(0.01, both neighbours) was 2.375%, at a 96° view, centre z = s = 0.44, 176° azimuth and roughness 0.27. The two red values were 0.007612 and 0.007374, with z varied by ±0.0001s.

Individual directions remain challenging. A separate **development** sweep with a double-precision implementation, used to choose the approximation, included the following outliers. The radius parameter is s. These are red responses at F₀ = 0.04. Each last column uses fresh 768 × 2,304 spherical quadrature. Refinement from 384 × 1,536 changed each value by less than 0.00006. This is direct evidence that a group bound is insufficient for individual highlights.

| View | Source polar angle | Azimuth | s | Roughness | Approximation | Reference |
|---|---:|---:|---:|---:|---:|---:|
| 89.366370° | 90.033105° | 181.135397° | 0.02308895 | 0.073899 | 0.89577 | 4.06151 |
| 87.812546° | 82.969358° | 166.124914° | 0.25232819 | 0.194708 | 0.06333 | 1.38796 |
| 87.649513° | 84.865989° | 177.435576° | 0.05093671 | 0.051100 | 9.55030 | 17.50571 |

Using a converged scalar root alone changes the last row to about 17.15, the middle one to about 0.226 and the first to only 0.91. Rim support and the spherical mapping therefore need independent controls alongside the root approximation.

### Optional pixel filtering and arithmetic cost

The optional filtered shader used the stable mean and variance expression above. The earlier 4,716-pixel test gave red L1, peak L1 and change L1 of 12.67%, 5.37% and 35.53%. Signed total bias was −6.70% and peak bias +3.24%. On the 434,688-query angular test its maximum projected mass discrepancy was 2.42 × 10⁻⁶, with blue response L1 of 0.55%, 0.53% and 2.15% at the three view angles for nonzero apertures and gradients. Unfiltered responses for nonzero apertures gave 0.51%, 1.17% and 3.57%. These are comparisons against the corresponding point-model angular integrals. The optional implementation also passed the 9,814-case check without pixel gradients.

The following isolated medians use the earlier command-buffer protocol, in microseconds per 1,048,576 evaluations. The filtered timing row feeds synthetic varying width parameters to exercise the arithmetic. It excludes the fragment derivatives and the cost of computing the Gram matrix. No renderer frame cost follows from this table.

| Isolated formula | Mirror | Mixed | Grazing | Distant |
|---|---:|---:|---:|---:|
| Point | 16.33 | 15.92 | 15.96 | 16.17 |
| Earlier two refinements | 96.29 | 98.58 | 91.88 | 99.00 |
| Revised root | 49.54 | 49.46 | 50.00 | 42.08 |
| Revised root and chord | 55.08 | 56.00 | 56.00 | 43.46 |
| Revised root, chord and shape correction | 60.75 | 61.37 | 61.42 | 48.54 |

To rerun the [standalone production-source test](../../tests/RayAreaTest.mm) from the project root once the matching shader and test revisions are installed, use the existing target. Compare hashes first when attributing a result to a specific revision. The separate experimental variants, timing harness and gradient tests above are private numerical work. The target exercises the installed emitter and the numerical controls included in that test revision.

```sh
python3 Tools/serial-unreal.py /bin/bash -ec '
  /bin/bash OrraMetal/build.sh Saved/OrraMetal/RayAreaTest
  MTL_DEBUG_LAYER=1 Saved/OrraMetal/RayAreaTest
'
```

### Integration boundary and a slope-space cross-check

The installed [emitter](../Emitter.metal) at SHA-256 prefix `cb6ed4d7fa00` differs from the tested plain shader above only by a leading comment and the forward declaration of `unit`. The [test](../../tests/RayAreaTest.mm) has the same `16dc25634658` hash. At [Glass](../../Glass.metal) revision `7492024856f7` the direct town loop computes the lobe once per receiver, tests cap visibility before shadow fetches and uses the integrated diffuse and specular terms directly. Non-town materials retain separate point, skin, textile, setting, lens and other terms. The optional normal-footprint overload is absent from this revision. These are source observations. The preceding standalone results still refer to their stated assembly.

To separate root error from the choice of chart, we tested a different angular change of variables. [Heitz, JCGT 2014, appendix, eqs. 107–109](https://jcgt.org/published/0003/02/03/paper.pdf#page=51) relates normal density to slope density. [Loubet et al., §3.5, eq. 13 and fig. 5](https://rgl.s3.eu-central-1.amazonaws.com/media/papers/Loubet2020Slope.pdf#page=5) map GGX slope integrals over triangles to cosine-weighted projected areas. The following derivation instead concerns the reflected cone of a spherical cap. Use the **normal's** tangent components divided by its normal component for the 2D coordinate x, opposite in sign to a height gradient. Let H = unit((x,1)), V = (u,v), C = (a,z), c = √(1−s²), and D = c+V·C. With q = v+u·x, the reflected light is L = 2q(x,1)/(1+|x|²)−V. Multiplying the GGX distribution by the reflection Jacobian and the differential solid angle of H cancels every factor of 1+|x|². The remaining distribution and Jacobian after division by four are

```text
w q dx / [π(w+|x|²)²].
```

The cap condition C·L ≥ c becomes xᵀMx−2g·x−d ≤ 0, with M = D I−(u aᵀ+a uᵀ), g = v a+z u, d = 2vz−D. The receiver horizon independently requires v(1−|x|²)+2u·x > 0. For an entirely visible cap with s > 0, v > 0, z ≥ s, the cap is a bounded ellipse. Its 2D determinant Δ = v²+z²+2cvz−s² is positive. On the unit sphere of directions (x,√w), the symmetric cone matrix has blocks M, −g/√w and −d/w. The magnitude λ of its single negative eigenvalue is the positive root of

```text
P(λ) = w λ³ + [2w(c+vz) + D−2vz] λ²
     + [2cD − (1−w)Δ − s²] λ − s²D.
```

This follows by expanding the determinant after adding λI. Choose the sign of the negative eigenvector so its final component is positive. Write B = det(M+λI) = Δ + λ(2(c+vz)+λ), x̄ = (M+λI)⁻¹g and J = w+|x̄|². The derivative of that determinant gives P′(λ) = BJ. The orthographic projection argument used earlier then gives the cap integral of the distribution and Jacobian above, divided by πs²,

```text
λ w (v+u·x̄) / [πs² √B J],    v+u·x̄ = [z+(c+λ)v](D+λ)/B.
```

The linear q makes the centroid exact for this part. The actual Fresnel and foreshortening divided by the two visibility factors still vary over the cap. Replacing them with one value at x̄ is an approximation.

A private double-precision check used 70 bisections in [0,2/w] and an independent 768 × 2,048 incident-direction integral of the GGX distribution divided by four, with all remaining angular factors removed. Maximum relative discrepancy was 1.54 × 10⁻⁵ over these tuples of view angle, light polar angle, azimuth in degrees, s and roughness.

```text
(0, 0, 0, .44, .12)             (5, 34, 187, .032, .184)
(39, 46, 142, .15, .25)         (70, 69, 174, .33, .37)
(81, 73, 179, .21, .72)         (89.6, 75, 13, .19, .85)
(87.649513312, 84.8659892, 177.4355758, .05093671, .05110036)
(89.4297453, 87.8084732, 182.1427777, .038240033, .137098335)
```

Restoring the other terms at the centroid gives about 17.60 at the first of the two extreme grazing examples, compared with 17.51 from dense angular integration. The slope change alone cannot handle a cropped light. The conic can become unbounded as Δ approaches zero. Reducing the source area and shifting its centre to the clipped diffuse moment, then using a circle in this chart, left 50 directions outside its domain in the 1,152-case oblique grid. Even on its remaining partial directions, sharp-band red L1 exceeded 28%. This check motivates retaining the original angular support when approximating the visible segment. The slope method is a numerical diagnostic only.

### Where normal variance enters the material stack

[Kaplanyan et al., Filtering Distributions of Normals for Shading Antialiasing, §§5.4–5.5](https://research.nvidia.com/sites/default/files/pubs/2016-06_Filtering-Distributions-of/NDFFiltering.pdf#page=6) distinguish fitting the filtered GGX peak from combining a resolved shading frame with slope moments stored in the normal map. [Tokuyoshi and Kaplanyan, §§5.1 and 6, listing 5](https://www.jcgt.org/published/0010/02/02/paper.pdf#page=17) compare a conservative isotropic screen filter with a less conservative form. For the current [Glass](../../Glass.metal) revision `7492024856f7`, the following ownership rules follow from tracing the inputs to the emitted response.

| Source | Existing role | Consequence for a finite-source test |
|---|---|---|
| [Fluid finish](../../Physics/Fluid.metal) and [weather deposits](../Weather/Deposit.metal) | Damp subpixel waves, modify the normal and set physical roughness for foam, film, snow and the substrate. | Take the normal derivatives after these edits. Use the remaining material width once. Do not feed a derived width back into foam or wetness. |
| [Settings and jewellery](../../Glass.metal), [setting probe](../../tests/JewelleryTest.mm) | `settingWidth` already adds up to 0.18 to the squared GGX width, proportional to the largest eigenvalue of the normal Gram matrix. Gas lighting adds a second distance-dependent perceptual roughness increment. The coloured backing is another interface. | Replacing the setting filter requires starting from the original unbroadened material input and preserving both interfaces. A new finite sphere already supplies the source extent. Omit the distance increment in that comparison. |
| Skin, surface film, textile, [iris](../../IrisLight.metal), hair | Skin mixes two widths. [Film](../../SkinFilm.metal) changes material properties. Threads have two oriented widths. Corneal glints already integrate angular footprint. Strand shading carries its own directional spread. | Preserve these distinct laws. An isotropic geometry filter cannot describe all of them. The additive 0.064 in the general non-town gas path is absent from the new town loop. |
| [Surface maps](../../SurfaceMaps.hpp), [map test](../../tests/ChannelMapTest.mm) | Generate independent linear mip channels on supported maps. | Check the meaning of each channel. A filtered normal, a scalar roughness and an explicit second moment are different data. Count a measured unresolved variance only once. |

For a surface with a final perturbed normal, compute the derivative pair at the fragment and reuse it across lights. The derivatives measure variation in the resolved field. A uniform-area source changes incident directions over the receiver independently. Any replacement needs a separate check of sampling through a real fragment quad and through the scene's temporal history. At the receiver, preserve authored roughness as an input to indirect return, environment direction, reflection selection and the physical material response. The objective is to filter the unresolved angular variation in a lobe without changing those material properties.

A private CPU and Metal comparison at 06:25 UTC used test `861a7932b985` with Metal validation. It used the pixel fixture described above with roughnesses 0.145, 0.156, 0.192, 0.224, 0.24, 0.403, 0.47 and 0.84. The 9,432 queries used no assets. Increasing the quadrature density on the earlier subset changed normalized L1 by 0.320% and produced a worst difference of 2.59% relative to the greater of 0.01 and the denser estimate. All rows below use the same spherical source and a single dielectric lobe. The table isolates the local width decisions. It does not predict the complete multi-interface return of a specific gem.

| Filter inputs | Red L1 | Peak L1 | Change L1 | Total signed bias | Peak signed bias |
|---|---:|---:|---:|---:|---:|
| Existing largest-eigenvalue width only | 16.52% | 17.04% | 46.76% | −9.33% | +14.29% |
| Gram determinant and shape correction only | 11.16% | 4.72% | 31.81% | −5.81% | +2.82% |
| Both normal filters | 20.46% | 22.80% | 31.60% | −17.20% | −22.79% |
| Both plus the existing setting distance term | 27.38% | 31.68% | 39.45% | −23.66% | −31.68% |
| Gram filter with an extra 0.064 perceptual roughness | 44.60% | 50.55% | 59.08% | −40.42% | −50.53% |
| Half the Gram coefficient | 16.97% | 29.16% | 57.17% | −0.58% | +29.14% |

The small change error of the double filter comes with a large peak loss. At roughness 0.156 the doubled peak bias was −27.13% compared with +3.58% for the single Gram filter. At 0.24 these were −15.03% and +1.11%, at 0.84 they were +0.05% and +0.67%. With constant normal, the one- and two-filter controls agreed to 0.000012 absolute. Keeping a separate distance-dependent source width on top of the finite sphere changed even the constant-normal controls.

### Centred affine-pixel integral

The precedent for peak matching is [Kaplanyan et al., eqs. 16 and 18–20](https://research.nvidia.com/sites/default/files/pubs/2016-06_Filtering-Distributions-of/NDFFiltering.pdf#page=6). The following local derivation keeps a skew pixel instead of circumscribing an axis-aligned box. Let a and b be the two tangent vectors of the linearized normal field. The unit pixel maps to x = sa+tb with s,t ∈ [−1/2,1/2]. Use A = a·a, B = b·b, C = a·b, T = A+B and Δ = AB−C². Let W be the squared width of a circular GGX kernel whose peak equals the **plane** kernel w/(w+|x|²)² averaged over this pixel. For the vector field x/[2(w+|x|²)], the 2D divergence is that kernel. The boundary flux has constant normal numerator on each edge. Opposite edges give identical values, so

```text
1/W = [I(A,B) + I(B,A)]/2
I(A,B) = ∫ from −1/2 to 1/2 dt / (w+A/4+Ct+Bt²)
       = atan2(√P,w+(A−B)/4)/√P,   P = wB + Δ/4.
```

At B = 0 take the limit 1/(w+A/4). The formula remains valid by continuity for collinear a and b. An independent 1,024 × 1,024 midpoint average gave a maximum relative difference of 3.52 × 10⁻⁶ over the flat, orthogonal, skew and collinear examples below. Each tuple is roughness, |a|, |b| and correlation.

```text
(.145,0,0,0)       (.145,.11,.11,0)      (.156,.08,.005,0)
(.224,.26,.12,0)   (.403,.072,.072,.85)  (.145,.22,.22,.99)
(.145,.75,.75,1)   (.145,.52,.75,1)      (.84,.26,.12,.75)
```

The small-footprint expansion of W² through fourth order in derivative length is w²+wT/3+T²/120+Δ/15−C²/10. For a broad full-rank footprint the full plane integral approaches π, so W² approaches Δ/π². A rational interpolation between those limits is

```text
β = 1/π²
E = T²/120 − (β−1/15)Δ − C²/10
W² ≈ w² + wT/3 + βΔ + 8wE/(8w+T)
```

The factor eight is an approximation for rank-one support. With b = 0 and a long first edge it gives W² ≈ 0.4wA versus the limit 4wA/π² from the line integral. Only one square root and one division are required beyond forming the polynomial. This controls the peak, with no claim of reproducing the directional shape of a strongly skew footprint.

In double precision, use the eight roughnesses of the 9,432-query test, both derivative lengths independently from {0.001, 0.005, 0.01, 0.025, 0.05, 0.08, 0.11, 0.15, 0.22, 0.33, 0.52, 0.75}, and correlation in {0, 0.25, 0.5, 0.75, 0.9, 0.98, 0.999, 1}. Compare |W_exact/W_estimate−1| before any shader cap. Across 9,216 such peaks the Gram determinant gave 3.815% mean, 12.017% 95th percentile and 18.749% maximum error. The rational interpolation gave 0.586%, 3.402% and 10.162%. These are single-position peak errors in the tangent-plane model. A low value here does not imply correct total light, motion or sphere integration.

### A bounded anchor and an angular margin at 06:45 UTC

**Private experiment.** This revision keeps the installed interface and leaves the [renderer](../../Glass.metal) unchanged. These are local derivations. [Lecocq et al., SIGGRAPH 2015, horizon discussion](https://history.siggraph.org/wp-content/uploads/2022/10/2015-Talks-Lecocq_Accurate-Analytic-Approximations-For-Real-Time-Specular-Area-Lighting.pdf#page=1) and [Heitz et al., SIGGRAPH 2016, linear invariance](https://eheitzresearch.wordpress.com/415-2/) motivate checking the actual support of a transformed light. Neither gives the following margin or bounds.

On the front side with R = 2(N·V)N−V and d = |C−R|², expanding the unshifted tangent coordinates gives x²+k y² = k−(N·V)(N·C) = d/4. Shifting a partial cap to its visible mean changes this identity. Match the original angular gap near the rim, while retaining the existing diffuse moment. With visible fraction f, original aperture sine s, aspect a and shifted frame k, define

```text
S = s²f/2                   a′ = a(k+S)/[k(1−(1−a)y²)+S]
k′ = k a′²                  U = x²+k′y²               T = a′ f d/4
D = min(2,d/s²)             b = [D(2−D)]²             γ = 1+b(T−U)/(w+U).
```

Use b only for partial caps. It and its first derivative vanish at the two endpoints. Its maximum at d = s² approximates the exact rim d = 2(1−√(1−s²)). The nonnegative numerator of γ is w+(1−b)U+bT and w is strictly positive. At the full-visibility boundary U = T in exact arithmetic for the front-side frame. Multiply X and Y in the root equation by γ while retaining the unmodified geometric frame for the local cosines. The margin adjusts the apparent distance to the source. It does not change the physical width or clip the returned radiance. This is an approximation to partial support.

Let A = w+X, q = p/k′. For positive u the equation 1 = w/u + X/(u+p) + Y/(u+q) has a strictly decreasing right-hand side. Replacing X/(u+p) by the larger X/u bounds its root above by the solution u₀ of u₀ = A + Yu₀/(u₀+q). Put B = k′A and C₁ = k′Y. Write u₀ = A(1+C₁/D★). Substitution gives D★²−(B+p−C₁)D★−BC₁ = 0. The positive denominator is

```text
D★ = [B+p−C₁ + √((B+p−C₁)²+4BC₁)]/2.
```

The polynomial is nonpositive at B and nonnegative at B+p. Thus B ≤ D★ ≤ B+p. Use max(B,D★) against roundoff and interpolate from B+p to D★ with weight a′². The resulting anchor A(1+C₁/D) lies between the earlier one-step anchor and u₀. It still replaces M only in the matching equation for r. This removes the interior slope change of a preliminary bound using min(q,Y). **Only the anchor is bounded this way.** It gives no pointwise error guarantee on the reflected light.

The unfiltered body `2f318aa53281` and filtered body `c5c5b7112351` both passed the earlier 9,814-case fixture. For the unfiltered version the six oblique red errors in the earlier order became 5.709%, 5.617%, 7.514%, 1.025%, 1.057% and 3.850%. The 720 boundary triplets gave maximum RGB step 0.1002%. The wider 73,710-case check gave 2.538% on the same below-tangent 96° case, a slight regression from 2.375%. On the three development outliers the new estimates were 4.09739, 1.16627 and 17.7512. One adverse direction at view 89.325497°, source 88.971121°, azimuth 178.510256°, s = 0.02600270 and roughness 0.03199133 went **from 4.98234 to 9.38429 against 3.81231** by 512 × 1,792 integration. This is a remaining grazing-angle defect.

The independent rim test `9633202ea3ec` uses the same 32-bit recurrence as above starting at `0x8c2be119`. Draw five values per case. Use v = 0.001+0.4U^2.25, log-uniform s from 0.006 to 0.44, roughness cycled through the three previous uniform bands, β = s(0.7+0.6U), φ = 2πU. With t = √(1−v²), set V = (t,0,v) and C = √(1−β²)R + β[(v,0,t)cos φ + (0,1,0)sin φ]. Of 1,536 fresh cases 17 were hidden and returned zero. Every 37th case starting at zero-based index 32 was rechecked at 384 × 1,024 instead of 128 × 448 samples. The vector L1 change was 0.00402%. The largest individual change divided by max(0.01, dense length) was 16.12%, so the extreme tail remains sensitive to the reference itself. The last columns count red errors above 30% of max(0.01, reference).

| Support and roughness | Cases | Earlier red L1 | Revised red L1 | Earlier large errors | Revised large errors |
|---|---:|---:|---:|---:|---:|
| Partial sharp | 195 | 7.64% | 5.33% | 59 | 40 |
| Partial middle | 191 | 9.37% | 5.71% | 50 | 28 |
| Partial broad | 209 | 12.70% | 10.73% | 18 | 10 |
| Full sharp | 310 | 0.69% | 0.47% | 24 | 15 |
| Full middle | 314 | 0.51% | 0.49% | 0 | 0 |
| Full broad | 300 | 1.13% | 1.13% | 0 | 0 |

The angular test `14eea4c29c4f` extended the earlier 434,688 queries to 611,328 by adding the 89° view. At 0°, 65°, 86° and 89°, blue L1 against each corresponding point reference for nonzero sources was 0.51%, 1.13%, 2.03% and 2.59% without gradients, 0.55%, 0.57%, 2.10% and 3.16% with gradients. The earlier filtered 89° result was 2.82%. The maximum individual revised angular discrepancy was 13.28% at 89°, roughness 0.03, gradient 0.11 and s = 0.44. Maximum projected mass discrepancy was 2.42 × 10⁻⁶. The angular reference's point limit differed from the independent albedo integration by up to 1.914%. Correct projected mass does not guarantee correct angular distribution.

### A fragment quad as a filter control

The private test `0299a1bb49dc` evaluates real Metal `dfdx` and `dfdy` before branching, following the screen-space input model of [Tokuyoshi and Kaplanyan, §5.1 and listing 5](https://www.jcgt.org/published/0010/02/02/paper.pdf#page=17). Draw a full-screen triangle over two RGBA32Float attachments of 256 × 2,360 pixels. For each of the 9,432 pixel cases above, place its target in four separate 4 × 4 patches at local coordinates (1,1), (2,1), (1,2), (2,2). Offset the linear normal field before normalization so the centre normal is identical across phases. All 37,728 samples were finite, with zero change on the constant-normal controls. Variation is the sum of the four-phase ranges divided by the sum of reference values over nonflat cases. The peak uses x = y = 0. Change compares absolute differences between adjacent x positions against the same differences in the integrated reference.

| Width input | Red L1 | Peak L1 | Change L1 | Variation |
|---|---:|---:|---:|---:|
| Authored only | 36.145% | 134.979% | 147.122% | 0 |
| Gram from fragment derivatives | 11.164% | 4.789% | 31.992% | 0.178% |
| Rational peak from fragment derivatives | 11.141% | 3.805% | 31.261% | 0.184% |
| Gram from exact derivatives | 11.163% | 4.717% | 31.812% | 0 |
| Gram after projecting derivatives into the tangent | 11.169% | 4.845% | 32.067% | 0.171% |

The actual Gram width had 0.181% aggregate and 10.007% maximum discrepancy against the exact-derivative Gram width. The staged overload uses the simple Gram expression. Use `emitter::footprint(dfdx(n),dfdy(n))` once before divergent light selection, then `emitter::ggx(rough, footprint)` on an unbroadened material. The single-argument form retains the authored width. Roughness from a prefiltered setting or a material with its own directional distribution needs the separate treatment above. This test contains no triangle discontinuities, normal maps, moving highlights or temporal reprojection.

The same private arithmetic protocol gave mirror, mixed, grazing and distant medians of 136.88, 110.38, 81.12 and 72.71 microseconds for the earlier body, 153.00, 153.71, 110.38 and 77.37 for the revised margin, and 167.58, 168.46, 105.38 and 93.29 with synthetic filter inputs. Even the earlier mixed body ranged from 108.75 to 289.63 microseconds in this run. These short commands vary substantially with machine state. The extra root, margin and optional filter require scene validation before adoption.

## Streamed triangles and invalidation

The [city selector](../../City.cpp) chooses level of detail by the distance from the current half-block cell. In the two closest levels, the centres have integer indices satisfying `abs(2x+1−cx) ≤ 3` and the same bound in y. At most four odd integers lie in that span on either axis. This bounds the queried set at 16 nonempty parcels. [StreetTree](../Rays/StreetTree.hpp) also caps the district at 1,048,576 triangles. Exceeding either allocation budget is an error. Coverage omits farther LODs, the skyline, actors, hair and particles. A ray can miss visible objects in those categories, and can find a resident parcel behind the camera.

The [city event](../../City.hpp) returns false inside one cell. On true, the [renderer](../../Runtime.mm) finishes its mesh uploads before a new district can be published. [StreetRays](../Rays/StreetRays.hpp) consumes such publications. It has no timer, global tick, simulation update or camera-pose polling loop. Binding a resident snapshot performs no rebuild. These rules rely on immutable published mesh buffers.

| Changed input | Required action | Verification |
|---|---|---|
| Light intensity, camera rotation or sub-cell motion | Keep geometry and acceleration structures. Change shading or ray arguments only. | [RayTraceTest](../../tests/RayTraceTest.mm) traces 32 azimuths against one publication and checks that (1249, −1249, 47) cm leaves the cell unchanged. |
| Resident list, ordering, render origin or parcel transform | Publish a new immutable descriptor table and, for hardware, a new top-level structure. Reuse unchanged per-parcel structures. | Synthetic origin shift by (2500, −2500, 0) cm keeps the original replay valid. Reordering the list changes the upload counter with no geometry builds. |
| New vertex or index buffer, including reuse of an old slot, or a new index count | Build just the newly encountered parcel. Never use slot number alone as identity. | Removing the required vertices fails. A replacement panel in the same slot changes the returned material. Shrinking the index range in the same buffers exposes the panel behind it. |
| Return to the immediately previous exact publication | Swap the two snapshots. Compare ordered buffer identities, index counts, origin and offsets. | Crossing x = 1249 → 1251 → 1249 cm returns to the previous geometry with zero further builds or uploads on the return leg. |
| Mutable vertex data, runtime mode change, device change or queue replacement | The present static contract requires explicit invalidation. Publish fresh immutable buffers for changed meshes. Reconfigure for a mode or device change and republish even if the camera stayed put. | In-place edits are unsupported and invisible to pointer identity. Configuration clears snapshots. The owner rejects a different queue. |

A snapshot holds strong references to each source buffer. A copied replay retains its own current and previous snapshot pointers. That keeps earlier origins alive without a per-frame copy of the tree. Static tile geometry remains outside dynamic entity updates. Memory held by other replays and in-flight submissions sits outside the current pair. The [Metal command queue contract](https://developer.apple.com/documentation/metal/mtlcommandqueue/makecommandbuffer()) keeps encoded resources alive until execution completes. Unretained submissions require their own lifetime management. This is a correctness dependency of the [bindings and publication code](../Rays/StreetRays.hpp).

### Open defect in signed district coverage

The [near selector](../../City.cpp) and [ray packet](../Rays/StreetRays.hpp) do not guarantee containment of the full [query volume](../../Glass.metal). Consider one axis away from a map edge. [Runtime](../../Runtime.mm) streams around the rig. With cm coordinate x the half-cell c = round(x/2500) uses ties away from zero. The near parcel indices j satisfy |2j+1−c| ≤ 3. Their nominal union is [2500c−h,2500c+h] with h = 10000 for even c and 7500 for odd c. Signed clearances from x are h+x−2500c and h−x+2500c. The least clearance can be 6250 cm before any camera displacement.

A signed integer sweep from −5000 through +5000 cm, inclusive, gave 999 negative-side and 999 positive-side shortfalls below 6750 cm. Each direction had 1,001 shortfalls against 6750.018 cm. Repeat on y by symmetry. The exact one-axis check enumerated j from −9 through +9, retained all j satisfying the near test and took the minimum 5000j and maximum 5000(j+1). The values below are cm.

| Rig x | c | Clearance toward −x | Clearance toward +x |
|---:|---:|---:|---:|
| −3750 | −2 | 11250 | 8750 |
| −3749 | −1 | 6251 | 8749 |
| −3250 | −1 | 6750 | 8250 |
| −1750 | −1 | 8250 | 6750 |
| −1250 | −1 | 8750 | 6250 |
| −1249 | 0 | 8751 | 11249 |
| +1249 | 0 | 11249 | 8751 |
| +1250 | 1 | 6250 | 8750 |
| +1750 | 1 | 6750 | 8250 |
| +3250 | 1 | 8250 | 6750 |
| +3749 | 1 | 8749 | 6251 |
| +3750 | 2 | 8750 | 11250 |

For example with rig x = 1251, eye (1251,0,100) and horizontal surface point (−2096,0,0), the receiver distance is 3348.49. The normalized reflected direction is (−3347,0,100)/3348.49. With the current 0.018 cm bias, a 3000 cm hit would be at (−5094.66,0,89.61), outside the near interval [−5000,10000]. Both [receiver range](../Rays/Media.h) and [hit fade](../Rays/Radiance.metal) remain positive. This proves insufficient nominal coverage. It does not establish that a visible wall actually occupies that point.

**Proposed admission and cost.** An actual world AABB can cross its nominal parcel. Bound the *closest distance* from each published geometry AABB to the rig-cell envelope of possible eyes. Include offscreen geometry within the receiver limit plus the longest secondary path and the largest start offset. The present [pane resource](../../Resources/Generated/OpticalMedia.hpp) has thickness 0.52 cm and the shader divides by at least 0.02, giving 26 cm as a conservative additional allowance. The combined bound is 3600+3150+26 = 6776 cm. Include the actual camera envelope or invalidate admission when the eye leaves that envelope. A camera cut, a projected high-angle study, an altered material thickness and world limits need independent checks.

For a flat nominal 50 m grid, the x distance from a parcel to the half-cell envelope is max(0,2500|2j+1−c|−3750) in cm. Add the squared y distance and compare to the squared bound. This gives the following *candidate* counts before actual AABB or geometry checks. The extra 700 cm column is an illustrative radial camera allowance, not a guaranteed bound on all cameras.

| Cell parity | Existing | Envelope at 6776 cm | Envelope at 7476 cm |
|---|---:|---:|---:|
| Even, even | 16 | 16 | 16 |
| Odd, even or reversed | 12 | 16 | 20 |
| Odd, odd | 9 | 21 | 21 |

For a 21-slot example [StreetTree](../Rays/StreetTree.hpp), the [host table](../Rays/StreetRays.hpp), the [shader table](../Rays/StreetRays.metal) and the residency array must change together. The 80-byte packet would expand the constant table from 1,296 to 1,696 bytes per publication and add up to 15 indirect resource references. In an odd/odd cell a linear scan would test 12 more parcel roots per ray, or 99,532,800 additional root tests for a single UHD layer of rays. A coarse hierarchy or a strip index should precede that expansion. At the observed Bell densities below, 10,000 additional triangles would cost roughly 0.21 MB of software or 1.10 MB of hardware auxiliary storage before scratch, allocations in flight or any new geometry. These are planning estimates. No server cost or broad-phase build time was measured. The actual count must include authored extents, duplicated overhangs, LOD transitions and the existing 1,048,576-triangle cap.

### Proposed publication of moving geometry

The [cast](../../Cast.cpp) and [procession](../../Procession.cpp) select participants within their simulation neighbourhoods with 38 m and 47 m distance checks respectively, subject to additional conditions. [Runtime](../../Runtime.mm) submits their instances and departure draws separately from city meshes. [ActorHistory](../../ActorHistory.hpp) records prior transforms at camera submission and already uses the previous rendered origin. Do not extend the simulation by inventing additional characters for a reflected view. Determine which current instances can be struck by a ray, including resident participants outside the camera frustum. Validate the physical eligibility of departures, clip-distance cuts and transparent details separately.

Use immutable topology, vertex attributes and index ranges per UUID resource revision. Each rigid Instance points to the shared resource and carries a stable identity, generation and transform. A typed transform, topology or residency effect can publish changed rows. A repeated presentation of unchanged geometry needs no geometry rebuild. Apple's [instance descriptor](https://developer.apple.com/documentation/metal/mtlaccelerationstructureinstancedescriptor) and [two-level structure](https://developer.apple.com/documentation/metal/mtlinstanceaccelerationstructuredescriptor) support transformed instances that reference a common primitive structure. Use a bounded in-flight top-level publication. For software intersect the world bound, transform origin and direction to object space, and transform normals back. A yaw rotation preserves distances. For general transforms retain the ray parameter and use the inverse-transpose normal, as in [PBRT 4, §3.10, normals and rays](https://www.pbr-book.org/4ed/Geometry_and_Transformations/Applying_Transformations).

[Glass](../../Glass.metal) evaluates articulated, glove, face, garment and other local deformation. A rigid root alone cannot recover these surfaces. Share evaluated positions for the actual active topology and refit only changed geometry, with a rebuild when topology changes. [Apple's refit documentation](https://developer.apple.com/documentation/metal/mtlaccelerationstructureusage/refit) notes the potential traversal cost and the benefit of small updates. [WWDC22, acceleration structure builds and refits](https://developer.apple.com/videos/play/wwdc2022/10105/) distinguishes loading reusable geometry from revising animated geometry. Keep current and previous submissions alive until their users finish. Do not advance simulation during a ray submission.

For reflected velocity, recover the prior hit from the same instance, generation, triangle and barycentrics on the previous submitted pose. Reflect it about the prior receiver plane before projecting with the previous camera. The ordinary static-origin delta applies only to coordinates still in the current origin. Reject history on missing identity, topology replacement, visibility change or cut. Test a stationary object through positive and negative origin shifts, a rotating rigid prop, an articulated participant moving behind a sill and a recycled ID. This is a design constraint. The measured street backend still has no dynamic-object hits.

## Software traversal

[Karras, HPG 2012, pp. 1–2 and §4](https://research.nvidia.com/sites/default/files/pubs/2012-06_Maximizing-Parallelism-in/karras2012hpg_paper.pdf#page=2) connects sorted Morton prefixes to linear bounding volume hierarchies (BVHs) and addresses duplicate keys. Our [CPU builder](../Rays/StreetTree.hpp) quantizes the triangle centroid to ten bits per axis inside each parcel. Three stable 10-bit radix passes order the interleaved keys. A recursive split uses the highest differing bit, divides coincident keys at the median and terminates at six triangles per leaf. This is local CPU code. Karras derives a separate parallel GPU construction. Centroids omit spatial extent, so very long faces can straddle otherwise disjoint groups. [PBRT 4 §7.3.3](https://www.pbr-book.org/4ed/Primitives_and_Intersection_Acceleration/Bounding_Volume_Hierarchies#LinearBoundingVolumeHierarchies) discusses that trade and the hybrid surface-area construction worth testing if traversal dominates.

[Hapala et al., SCCG 2011, p. 2](https://dcgi.fel.cvut.cz/wp-content/wpallimport-dist/publications/pdf/publications-2011-hapala-sccg-esta-paper.pdf#page=2) contrast Smits' fixed skip links with parent-linked traversal. Our [shader](../Rays/StreetRays.metal) uses the fixed order. A 32-byte preorder node holds two bounds, the first index after the subtree and a packed leaf range. The separate permutation costs four bytes per primitive and leaves the source indices intact. A missed root stays in the constant table. Descents need no per-ray stack. A back-to-front path may test many extra boxes before reducing its closest distance. Worst-case work is linear in the traversed geometry. [Aila and Laine, HPG 2009, pp. 1–2](https://research.nvidia.com/sites/default/files/pubs/2009-08_Understanding-the-Efficiency/aila2009hpg_paper.pdf#page=2) also identify lane disagreement between node and primitive work. Their NVIDIA timings do not predict this Mac's performance.

[Woop, Benthin and Wald, JCGT 2013, pp. 4–8 and appendix](https://jcgt.org/published/0002/01/05/paper.pdf#page=4) project triangles into a common ray-aligned frame. Our [triangle test](../Rays/StreetRays.metal) chooses the largest absolute ray component, shears the projected coordinates and checks consistent edge signs on either side. The same signed areas yield the hit distance and interpolation weights. The paper's higher-precision fallback and conservative traversal analysis matter for edge cases. We use single precision and expand culling slabs by 0.01 cm in parcel coordinates. The fixed expansion has no general watertightness guarantee. [Ize, JCGT 2013, §§3.2, 4 and table 1](https://jcgt.org/published/0002/02/02/paper.pdf#page=8) shows the risk of reassociation, scale-dependent padding and extra intersections. For a wider operating range, compare conservative interval expansion against grazing, distant, sliver and shared-edge probes before changing the current bound.

## Metal traversal

[Apple's hardware feature guidance](https://developer.apple.com/documentation/metal/improving-your-games-graphics-performance-and-settings) associates hardware acceleration with the Apple9 GPU family. [StreetRays::supportsHardware](../Rays/StreetRays.hpp) requires that family, [ray-tracing capability](https://developer.apple.com/documentation/metal/mtldevice/supportsraytracing) and, for fragments, [render-stage support](https://developer.apple.com/documentation/metal/mtldevice/supportsraytracingfromrender). Off uses neither structure. Both enabled variants require tier 2 argument buffers. [Apple's argument-buffer guide, memory layout and resource residency](https://developer.apple.com/documentation/metal/improving-cpu-performance-by-using-argument-buffers) explains direct GPU addresses and declaring indirect resources. The CPU and shader assert an 80-byte parcel packet and a 1,296-byte district. Buffers 12 and 13 hold the district and the optional instance acceleration structure. Function constants 8 and 9 specialize away unused arguments.

The [hardware build](../Rays/StreetRays.hpp) submits one bottom-level acceleration structure per uncached parcel. The native vertex stride and index buffer match raster geometry. One encoder gets disjoint, 256-byte-rounded scratch ranges. A subsequent encoder builds the district instances and reuses the allocation. This reserves the larger of the combined bottom-level scratch and the top-level scratch. [Apple, WWDC22 at 15:43](https://developer.apple.com/videos/play/wwdc2022/10105/?time=943) discusses parallel builds and scratch contention. [Apple's acceleration build documentation](https://developer.apple.com/documentation/metal/mtlaccelerationstructurecommandencoder/build(accelerationstructure:descriptor:scratchbuffer:scratchbufferoffset:)) specifies size queries, resource references and automatic synchronization of the tracked dependencies. Keep this work on the same tracked Metal queue. Moving to untracked heaps or [Metal 4 queues](https://developer.apple.com/documentation/metal/resource-synchronization) requires another synchronization design. The renderer declares all referenced geometry and lower structures as reads using `useResources`, following [WWDC23, intersecting instance acceleration structures](https://developer.apple.com/videos/play/wwdc2023/10128/).

The [Metal Shading Language specification, 4 June 2026, §§2.17.2 and 2.17.6](https://developer.apple.com/metal/Metal-Shading-Language-Specification.pdf?changes=_6#page=67) defines the ray and result fields. [orraTrace](../Rays/StreetRays.metal) normalizes the direction, rejects invalid intervals and reconstructs the source face with weights (1−u−v, u, v). The nearest triangle returns position, range, authored and geometric normals, side, roughness, material, colour, emission and UV. Intersections are double-sided and opaque. The caller shades the interface and must start another query for further transport. Alpha masking and multiple scattering do not come from these triangle hits. See the separate [interface derivation](Transport.md).

The intended open interval is (nearCm, farCm). Software checks both inequalities. The Metal path passes nearCm into the intersector and filters hits at farCm. Our exact near endpoint skipped the first panel on this M5 Max. The custom **bounding-box** distance rule in [MSL §5.2.3](https://developer.apple.com/metal/Metal-Shading-Language-Specification.pdf?changes=_6#page=164) has a different scope. Keep the endpoint test on each target device. Coincident faces with differing materials have no guaranteed priority.

### Separating the costs of ray support and traversal

[Apple’s Family 9 shader talk, ray tracing and intersection tags](https://developer.apple.com/videos/play/tech-talks/111373/) explains how extra result tags, user payloads and pausing an intersection query can increase scratch use. The [hardware helper](../Rays/StreetRays.metal) requests only `triangle_data` and `instancing`, uses opaque triangles, and calls the intersector directly. It supplies no intersection function or user payload. The returned [surface record](../Rays/StreetRays.metal) is reconstructed after a confirmed hit. Its fields can still contribute to register pressure in the calling shader. The acceleration build scratch allocation above is a separate quantity from GPU traversal scratch.

A useful negative control is to render a static surface with no eligible rays, holding geometry, coverage, shader inputs and output attachments fixed. Compare the disabled pipeline with the enabled one using a **runtime** zero request count. A compile-time false branch could eliminate the very code being tested. Check the query count independently of hit count. A miss still traverses. Next vary eligible coverage, holding the receiver geometry and illumination fixed. Distinguish the costs of enabling the path, traversing geometry and shading hits. If cost rises before the first query, check pipeline statistics, live registers and occupancy before changing the hierarchy. If cost tracks the number of queries, inspect ray occupancy, L1 scratch residency and bandwidth, the active ray breakdown, instance traversals and the opaque triangle fraction. [Apple’s Metal profiling talk, ray tracing section](https://developer.apple.com/videos/play/tech-talks/111374/) shows how the active transform fraction and overlapping instances can be checked together. [Apple’s M5 talk, occupancy target influences](https://developer.apple.com/videos/play/tech-talks/111431/) distinguishes register pressure and other reasons to throttle. These are proposed diagnostics. Command durations and similar output pixels alone do not establish the responsible mechanism.

### A wide wet receiver can dominate the query count

[Runtime](../../Runtime.mm) samples [weather](../../Exposure.hpp) at the rig. [Daylight](../Daylight.hpp) places wetness and snow in the climate vector. The [GroundFilm graph](../../Graph/GroundFilm.json), its [generated shader](../../Graph/Generated/GroundFilm.metal), [deposit](../Weather/Deposit.metal) and the [town query](../../Glass.metal) expose a direct reason why an apparently faint surface can still cost a full intersection. The following is an analytical case, separate from the moving recording.

For a flat exposed horizontal [paving](../../City.cpp) material with initial roughness 0.64, no other coating and no snow, put g = 0.65 broad + 0.35 fine, P = smoothstep(0.44,0.90,g), w = weather wetness. The graph reduces to

```text
d = min(1,w(0.77+0.44g))                film = d(0.37+0.63P)
r = 0.64 − 0.495 d(0.6976+0.3024P)      weight = film [1−smoothstep(0.23,0.42,r)].
```

Within the nonzero distance range, a reflection query requires d(0.6976+0.3024P) > 4/9 in real arithmetic. The highest required w is 0.8274091 at g = 0. At the Bell origin and 104 seconds, the [smooth weather ramp](../../Storm.hpp) gives w = smoothstep(75,112,104) = 0.8799676 and zero snow cover. **Every grain qualifies** for exposed horizontal paving in this case. At g = 0, 0.5 and 1 the roughnesses are 0.40603, 0.33310 and 0.145. The reflection weights before range fade are 0.003869, 0.151765 and 1. Even the smallest nonzero weight still requests a closest hit. Dry w = 0 and covered surfaces with zero exposure are negative controls. Wetness is the graph input sampled by the view. Surface pitch changes both grain terms and cannot push them outside [0,1].

To isolate potential coverage, use the default [wide walk camera](../../Runtime.mm) with no obstruction or [paired framing](../../Framing.hpp) change. The target is 93 cm above an unbroken plane, pitch θ = 0.128 radians, boom 457 cm, lens 36 mm and H = 93+457 sin θ = 151.3364 cm. At 3840 × 2160 the pixel-centre camera slopes before jitter are X = (2(x+0.5)/3840−1)/2 and Y = (1−2(y+0.5)/2160)/(2×3840/2160). Intersect only where d = sin θ−Y cos θ > 0. For a range L the row interval is

```text
X² < (L d/H)² − 1 − Y².
```

Counting integer x in each open interval gives 4,979,480 hits within 2200 cm, 5,262,720 within 3000 cm and 5,392,812 within 3600 cm. The last value is 65.018% of UHD. For the eight projection phases subtract each jitter component from the corresponding numerator before dividing. The 3600 cm counts span 5,391,085 to 5,394,187. These counts assume a single continuous surface. Actual walls and people may cover the pavement. Multiple visible MSAA owners, other reflectors and transmission add requests. This calculation is neither an in-scene count nor a performance measurement.

There are 1,347,694 complete aligned 2 × 2 groups in the unjittered 3600 cm mask. Reusing a single incident result for each such group, with full-rate edges, would leave 1,349,730 requests **if every group were safe**. [Stachowiak, SIGGRAPH 2015, Stochastic Screen-Space Reflections](https://advances.realtimerendering.com/s2015/index.html) discusses spatial reuse and adapting ray count. [AMD, SSSR §Tile classification](https://gpuopen.com/manuals/fidelityfx_sdk/techniques/stochastic-screen-space-reflections/) varies sample rate with roughness and uses a fallback environment. [The sample controls](https://gpuopen.com/manuals/fidelityfx_sdk/samples/stochastic-screen-space-reflections/) include temporal variance. Our geometry is in world space. A nearby occluder can differ between two similar viewing directions. In particular a perfect mirror, a new disocclusion, a thin wet edge and a mixed-material pixel require independent checks before accepting any reuse.

### What separating the query changes in a controlled Metal command

Private headless experiment on Apple M5 Max, 15 December 2026 07:10 UTC. The comparison isolates queue placement on real [city geometry](../../City.cpp). It omits the actual opaque shader, maps, animated geometry, secondary lighting, transmission, temporal reconstruction, presentation and acceleration builds. This is a lower-complexity workload. It cannot furnish a frame-rate bound.

For reproducibility, the SHA-256 prefixes at this run were `bcf553da8303` for the existing City.o, `2b6616fb520c` and `ebdf8dd952fc` for [StreetRays.hpp](../Rays/StreetRays.hpp) and [StreetRays.metal](../Rays/StreetRays.metal), and `cb2f5c967983`, `8a3e937606b8` for the private ScheduleNext host and shader. The two private programs are disposable controls outside the game build. Recreate their comparison as follows.

1. Stream the same LOD 0 and 1 triangle buffers to both raster and [the published district](../Rays/StreetRays.hpp). Use the quay eye (10545,2470,165) and normalized (1,0.073,−0.34) axis, or Bell eye (35,−16,175) and normalized (1,0.26,−0.122) axis. The two scenes contain 234,636 and 283,710 triangles respectively. Use scale 1.27, pinhole rays, clip z = 4, clip w = axial depth, 4× MSAA and reversed depth with a max resolve. Store HDR RGBA16Float, motion RG16Float and a diagnostic RGBA16Float substituting for skin. Each starts in a [memoryless attachment](https://developer.apple.com/documentation/metal/mtlstoragemode/memoryless).
2. In the material case, admit 44, 45 and 48 inside 3600 cm. Split only the inline draws with [RayPrograms](../Rays/RayPrograms.hpp). In the pressure case, admit every visible surface. Also test zero requests at runtime, a scattered high-nibble hash equal to zero and a coherent left strip one sixteenth of the width. Store 32-bit reversed depth and an octahedral SNORM16 × 2 normal in RG32Uint, zeroing the key for a completed sample. Both inline and deferred variants reconstruct from the *same* bits. Trace one reflection with a 0.018 cm bias and open distance interval (0.018,3150) cm. A hit consumes position, range, normal, geometric normal, UV, material, roughness, tint and emission. A miss returns a fixed sky signal.
3. In the compute case, resolve the ordinary channels and keep all four private MSAA keys. The initial contribution of pending samples is zero in the channels that will receive the traced signal. Group only bit-identical nonzero keys in that pixel, add each result times its sample count divided by four and leave the diagnostic data unchanged. Equality of the keys implies identical shader inputs **only in this fixture**. A real surface with different material or direct light under the same key would need its own information. Resolving the base first is safe here up to rounding because the final operation is addition. Colour clamping and fog, motion selection and history rejection in [Glass](../../Glass.metal) do not generally commute with the resolve.
4. Verify at 480 × 270 with Metal API validation before comparing commands at 960 × 540 without that layer. Use safe math with fast floating-point functions in both. Rotate the order of seven variants each repetition. Ignore three warmups and take the median of nine executions per variant. Each [command interval](https://developer.apple.com/documentation/metal/mtlcommandbuffer/gpustarttime) includes raster, depth and colour resolve, any packet store and the additional kernels. Wait for each command to complete. The preparation, validation readbacks and separate coverage census are outside these timings.

| Input | Backend | No query code, ms | Inline, ms | Compute, ms | Compute with flow view, ms |
|---|---|---:|---:|---:|---:|
| Quay materials | Hardware | 0.112 | 0.664 | 0.329 | 0.327 |
| Quay all | Hardware | 0.066 | 0.499 | 0.210 | 0.212 |
| Bell materials | Hardware | 0.106 | 0.422 | 0.214 | 0.218 |
| Bell all | Hardware | 0.110 | 0.853 | 0.331 | 0.334 |
| Quay materials | Software | 0.062 | 0.697 | 1.220 | 1.202 |
| Quay all | Software | 0.068 | 1.225 | 1.808 | 1.871 |
| Bell materials | Software | 0.108 | 1.521 | 2.685 | 2.916 |
| Bell all | Software | 0.113 | 3.239 | 5.198 | 5.362 |

For hardware at Bell with all receivers, the GPU intervals ranged from 0.832–1.109 ms inline and 0.323–0.362 ms in compute. Median encoding through commit cost 0.016 and 0.025 ms respectively. Median wall time including the wait was 1.112 and 0.543 ms. The corresponding software GPU ranges were 3.120–4.536 and 4.877–6.383 ms. Within a row, the extra pass helped the hardware intersector and hurt the software walk. Across rows the clocks, material draw splitting, scene coverage and scene coherence varied. The zero-request quay control itself gave 0.254, 0.459 and 0.392 ms for the first three columns during the initial clock transition. Avoid extrapolating these ratios.

The scattered and coherent hardware quay controls changed a similar number of pixels, 7,742 and 8,100 in the smaller census. The 960 × 540 command medians were 0.345 and 0.184 ms inline and 0.165 and 0.113 ms in compute. Coherence is worth controlling independently of area. [Apple’s Family 9 GPU presentation, ray tracing section](https://developer.apple.com/videos/play/tech-talks/111375/?time=651) discusses regrouping intersection functions and scratch use. This shader calls an opaque triangle intersector with **no** custom intersection function. Its timings cannot identify an internal reorder stage or establish a particular occupancy problem.

**Coverage and precision controls.** At the quay 58,017 pixels had at least one material request, 5,067 had partial eligible coverage and 4,181 had multiple active keys. There were 62,930 distinct requests across 222,037 active samples. At Bell, 17,286 eligible pixels represented 28,705 distinct requests. Using only sample zero changed 6,486 quay pixels by more than 1/1024 in HDR, with peak difference 0.75. All-key compute and the flow view each stayed within 0.000488281 HDR and 0.0000610352 motion of packet-matched inline across both scenes. Skin controls were unchanged. Replacing the octahedral normal with the original interpolation in the inline control produced a maximum HDR discrepancy of 0.19873 across all cohorts. [Cigolle et al., JCGT 3(2), Fig. 3 and Table 1](https://jcgt.org/published/0003/02/01/paper.pdf#page=19) report small angular errors for this representation. Twice 0.00370° over 3150 cm is about 0.41 cm transverse displacement. A change of nearest triangle at a silhouette can cause arbitrarily larger radiometric error. Small angular error alone does not prove equivalence.

**Cost of preserving the extra data.** At 960 × 540 the private 4× RG32Uint texture reported 16,842,752 bytes and the extra motion output 2,244,608. At UHD raw sample payload alone is 265,420,800 bytes, before alignment, driver metadata or sending any additional material state. One write and one read at 30 Hz represent 15.93 GB/s of logical traffic, before compression or caching. A separate RG16Float output adds 33,177,600 raw bytes. [Tier 2](https://developer.apple.com/documentation/metal/mtlreadwritetexturetier/tier2) includes RGBA16Float for a read-write HDR target. RG16Float is absent. The alternative used a compatible [32-bit view](https://developer.apple.com/documentation/metal/mtltexture/maketextureview%28pixelformat%3A%29) of the motion target and [R32Uint read-write access](https://developer.apple.com/documentation/metal/mtlreadwritetexturetier/tier1), bit-casting two halves inside the owning thread. Check usage and device support. [Pixel-format views can affect compression on the named GPU families](https://developer.apple.com/documentation/metal/mtltextureusage/pixelformatview). Compression on this test device was not measured.

**Negative tile control.** Apple’s [MSAA sample, tile-based resolve](https://developer.apple.com/documentation/metal/improving-edge-rendering-quality-with-multisample-antialiasing-msaa) iterates represented colours, reads each at colour rate and counts its coverage mask. [Tile commands](https://developer.apple.com/documentation/metal/tile-shaders-resource-preparation-commands) include acceleration-structure binding. A first implementation using a 16 × 16 tile and implicit 28-byte colour layout produced unchanged output at zero requests but **failed** on the quay material case, with 45,305 HDR pixels beyond 1/1024. A bounded [indirect-dispatch queue](https://developer.apple.com/documentation/metal/specifying-drawing-and-dispatch-arguments-indirectly) for full owners capped at one eighth of the screen still relied on the same tile path at edges and overflow. It failed on 32,273 such pixels. Timings of both failed paths are excluded. A separate position probe returned the expected screen coordinates at (0,0), (16,0), (37,52), (221,175) and (479,269).

### A compact packet that preserves owner masks

**Follow-up to the negative control.** At 07:26 UTC a private instrumented tile kernel and a compute kernel wrote independent records for an active quay scene. The 49,651 comparable single-owner pixels had identical keys and integer coordinates, biased origins, directions, distances, material, normal, camera constants, offsets and output signals in the compared fields. This held for both ray backends and for inline tile bytes versus a bound camera buffer. The instrumented control used a different extent rule and a changed city object with 249,252 triangles, SHA-256 prefix `69a5940f5f72`. Its pass does not isolate the cause of the earlier failure. A separate exploratory 2 × 2 reuse pipeline was rejected by Metal for shader-declared threadgroup variables. For a tile implementation, reserve [persistent threadgroup memory](https://developer.apple.com/documentation/metal/mtlrenderpassdescriptor/threadgroupmemorylength) on the host and bind [offsets and lengths](https://developer.apple.com/documentation/metal/mtlrendercommandencoder/setthreadgroupmemorylength%28_%3Aoffset%3Aindex%3A%29) within the checked tile budget. No quartet reuse is credited below.

**Projection.** [The renderer’s camera](../../Runtime.mm) uses unit right R, up U and forward A, eye E, focal length f in pixels, viewport W × H, and jitter j in pixels with positive y upward. The clip matrix maps a world point p to axial depth D = dot(p−E,A) in clip w. Substitute the integer pixel position x,y into the camera transformation and solve for the world point.

```text
u = (x+½−W/2−jx) / f
v = (H/2−y−½−jy) / f
p = E + D(A + uR + vU)
```

These equations follow from the local projection and orthonormal basis. They are exact in real arithmetic for finite D at that centre. [MSL §5.5, pp. 176–177](https://developer.apple.com/metal/Metal-Shading-Language-Specification.pdf?changes=_6#page=176) distinguishes ordinary centre interpolation from inputs that execute at a particular sample, including a multisampled destination colour input. Compute D **in the first fragment** from the same interpolated world position. In particular the nearest sample of a resolved depth texture need not belong to that surface. Matching D and the pixel coordinates can still differ by a few floating-point operations from interpolating three independent world coordinates. This matters for grazing occluders.

The private test used a 32-byte colour layout with standard 4× depth as a separate attachment. The two new integer textures were memoryless and had zero reported backing. [MSL §§5.1.9, 5.6](https://developer.apple.com/metal/Metal-Shading-Language-Specification.pdf#page=132) and [Apple’s WWDC20 imageblock explanation](https://developer.apple.com/videos/play/wwdc2020/10602/) describe the ordering across a tile dispatch. [The API](https://developer.apple.com/documentation/metal/mtlrenderpipelinestate/imageblockmemorylength%28fordimensions%3A%29) exposes the device-specific imageblock allocation for a tile. The CPU struct stride is a separate quantity.

| Attachment | Ordinary completed sample | Pending street receiver |
|---|---|---|
| RGBA16Float | Final HDR and per-surface control | Direct light before mist, and a surface tag |
| RG16Float | Final velocity | Reflection weight including range, and moon visibility |
| RGBA16Float | Skin and scatter signal | Three material channels plus roughness |
| RG32Uint | Zero key | Unrounded axial depth bits and octahedral shading normal |
| R32Uint | Unused | Independently encoded geometric normal |

The tile copies all unique colour records and their coverage masks **before** writing any. For each pending record it shades once and writes the finished result to the original mask. It never replaces an unrelated skin, sky, cloth or other completed sample. The masks partition a pixel’s samples. Provided a given record maps to a deterministic calculation at the same pixel centre, each covered sample receives the same value as the packet-matched inline version. This is a coverage invariant. It says nothing about the precision of the record. The hardware still performs the final colour, motion and skin resolves and the max depth resolve.

The bounded alternative accepts only a full four-sample owner into a compact queue. Its ordinary resolve returns the pending data unchanged because the same owner occupies all samples. A 16-byte ticket carries the two centre words, plane and packed pixel address to an indirect compute dispatch. Mixed owners and overflow always finish on the tile, without dropping or borrowing a ray. [Laine, Karras and Aila, HPG 2013, §§4.3–4.4](https://research.nvidia.com/sites/default/files/pubs/2013-07_Megakernels-Considered-Harmful/laine2013hpg_paper.pdf#page=5) describe coherent queue reservation and the cost of persistent path state. Here a SIMD prefix sum reserves one contiguous interval per group, and aggregate capacity is one eighth of the viewport. Each admitted ticket writes a unique pixel. Resetting the queue and finishing the extra compute dispatch are inside the command interval.

### Wet command and numerical evidence at 07:35 UTC

These were private, headless tests on the M5 Max. SHA-256 prefixes were `248deead5a50` and `45c635bef9c1` for the ReceiverQueue host and shader, `932eba1c43d3` for the receiver helper and `69a5940f5f72` for the city object. The quay used the preceding camera. Bell used (−457 cos θ, 0, 93+457 sin θ), forward (cos θ,0,−sin θ), θ = 0.128 and scale 2. The [wet deposition curve](../../Graph/Generated/GroundFilm.metal), [grain](../Weather/Deposit.metal), [medium data](../../Resources/Generated/OpticalMedia.hpp), [interface and slab equations](../Transport.h), [street intersection](../Rays/StreetRays.metal) and real current LOD 0/1 triangles were shared. The shader used bounded synthetic direct, incoming light, motion and transmission signals that consume actual hits. It did not run the full light maps, dynamic triangle path, atmospheric integration, surface normal atlas, fibres or temporal passes. The fixture covered exposed dry surfaces, no requests, wetness 0.87996763, and additional normal perturbations across camera phases. Quay included 47,518 equivalent water pixels at the first wet phase. Bell included 89,477 active pixels of which 4,289 had partial active coverage.

At 480 × 270 with API validation, each comparison included 24 cases and 3,110,400 resolved pixel observations. Hardware exercised all eight [camera phases](../../Runtime.mm) in both scenes. Software exercised phases one and two. Bell also had a dry case and a zero-request case per backend. All used 4× MSAA.

| Relative to packet-matched inline | Changed HDR pixels | HDR pixels above 1/1024 | Peak HDR delta | Peak motion delta | Reflection / transmission hit-mask changes |
|---|---:|---:|---:|---:|---:|
| Memoryless tile | 27 | 0 | 0.000976562 | 0.000015259 | 0 / 0 |
| Bounded tickets | 27 | 0 | 0.000976562 | 0.000015259 | 0 / 0 |
| Original point and view, other values still packed | 11,014 | 1,857 | 0.058716 | 0.018433 | 91 / 16 |
| Original point, view and all material inputs | 729,534 | 3,743 | 0.113220 | 0.040283 | 188 / 16 |

All four retained the same resolved active-coverage and interface labels. The hit masks only count covered samples meeting the hit predicate at each pixel. They cannot establish primitive identity for every ray or detect equal-weight swaps within a pixel. The two scheduled variants each changed 77 motion pixels, kept the resolved diagnostic attachment unchanged and passed the zero-request control exactly. The original-input comparison deliberately exposed failures. Fast scheduling preserved packet semantics considerably better than the packet preserved all interpolated values.

Three short complete 3840 × 2160 commands per case, without API validation or readback, used wet Bell, 307,089 triangles and one frozen camera phase. The queue counted 5,368,756 full receivable pixels before its cap of 1,036,800. Mixed owners were additional. Hardware used 33,592,272 bytes of auxiliary acceleration storage and software 6,489,360 in this revision. The three ordinary resolve targets plus resolved depth reported 202,113,024 bytes combined. The queue added 16,596,992 bytes in tickets and two 16-byte buffers. Both scheduled and inline controls used identical writable resolve targets and motion view capability for this run.

| Backend | Path | Ordered GPU intervals, ms | Median encode through commit, ms | Median wall with wait, ms |
|---|---|---|---:|---:|
| Hardware | No ray code | 3.139 / 0.457 / 0.463 | 0.167 | 0.948 |
| Hardware | Inline | 11.756 / 8.091 / 8.045 | 0.067 | 8.438 |
| Hardware | Tile | 3.526 / 2.712 / 2.627 | 0.066 | 3.026 |
| Hardware | Bounded tickets | 8.534 / 2.749 / 2.825 | 0.113 | 3.087 |
| Software | No ray code | 0.455 / 0.458 / 0.453 | 0.061 | 0.868 |
| Software | Inline | 14.739 / 15.620 / 14.706 | 0.050 | 15.131 |
| Software | Tile | 18.233 / 18.122 / 17.541 | 0.069 | 18.462 |
| Software | Bounded tickets | 19.366 / 20.109 / 19.457 | 0.118 | 19.833 |

Three observations retain the cold cost and show a path worth investigating. They cannot establish tail latency, sustained performance, memory pressure, full-scene radiance cost or a presented frame rate. The no-ray shader omits work besides traversal, so its difference from another path is a net change in this consumer. The useful candidates for an independent full-light test are hardware tile and software inline. The capped queue showed no clear performance benefit and costs extra memory.

### Staging the complete street response

The following is an implementation plan derived by tracing [Glass](../../Glass.metal), [secondary light](../Rays/Radiance.metal) and [camera weather](../Atmosphere.metal), separate from the timing fixture.

1. Keep derivative-sensitive normal mapping, deposited material, direct illumination, surface shadows, static bounce, analytic lobe shaping and the lead-strip pixel footprint on the original fragment. Store direct sum before the reflected field, rim, pane glow or camera mist. For an ordinary wet or metal receiver carry the spectral Fresnel return. For water carry the albedo and positive water depth. For glass carry the analytic pre-transmittance emission, distinguishing lit and unlit panes. A lit pane still needs reflection. An unlit parallel slab exits along the original viewing direction.
2. Evaluate sky and discharge along the unclipped reflection, then project only the geometry query above the oriented geometric plane. Keep the independent shading normal for dielectric transport and the image plane. Apply the authored water depth, bounded underwater query, bed, scatter, absorption and emission, or the two-interface glass path. Keep the [same secondary](../Rays/Radiance.metal) maps and gas bin indices at a hit. The real atmospheric path to the hit differs from the camera path.
3. Compare the reflected luminance to the pre-glow direct sum plus transmission **before** adding the rim and pane emission. Reproject the dominant narrow image separately from surface velocity. Static previous coordinates use p + currentOrigin − previousOrigin. A prior position supplied by the animation in previous-origin coordinates already includes this change. Finish kiln steam, camera mist, clamp and motion on the owner. Restore street skin and control channels. Leave diagnostic colour overrides and nonstreet surfaces on their appropriate paths.

### Sharing the tile with ambient diffuse light

[Apple’s feature tables, 23 October 2026, pp. 7–8 and note 6 on p. 10](https://developer.apple.com/metal/Metal-Feature-Set-Tables.pdf#page=7) distinguish maximum threadgroup storage, explicit and implicit imageblocks, per-sample attachment sizes, and the joint allocation limit. The larger theoretical implicit allowance is insufficient by itself to select a pipeline. [MTLRenderPassDescriptor.tileWidth](https://developer.apple.com/documentation/metal/mtlrenderpassdescriptor/tilewidth) lists the smallest valid tile as 16×16. [The pipeline query](https://developer.apple.com/documentation/metal/mtlrenderpipelinestate/imageblockmemorylength%28fordimensions%3A%29) and a real validation dispatch together are useful device checks.

On Apple M5 Max the private `TileBudget.mm` control (eeef83bdab53) kept the existing three attachments, 16×16 tiles, 4× MSAA, one tile kernel and a separate reversed depth resolve. The 32-byte colour layout returned an 8,192 byte imageblock query, passed validation and verified 1,024 pixels. Adding a separate 8-byte ambient attachment returned 10,240. Adding a 4-byte packed RGB one instead returned 9,216. Both larger variants failed on setting the render pipeline state with the same reported 32,768 byte threadgroup bound. In this pass those three queries multiplied by the sample count give 32,768, 40,960 and 36,864 respectively. These observations apply to this kernel, driver and render pass. The feature tables do not by themselves imply such a limit on every implicit colour pass. Keep a tested inline alternative for incompatible sample counts or devices. An 8× tile under the same 32-byte layout would require 65,536 bytes by this calculation.

The next experiment reuses colour(3), a memoryless RGBA16Float resolving to the ambient pass, with one R32Uint axial-depth key in colour(4). A zero key means a completed owner. Store the exact axial float bits and reconstruct the same centre-ray position as before. Keep the direct RGB and an additional RGB of diffuse sky in half precision. Water or a pane instead carries its bed colour or luminous source and no removable diffuse contribution. Once the ray is resolved restore colour, velocity and zero skin light for that specific street sample. Keep the previous skin and ambient contributions on all nonreceivers. Apply the current atmospheric transmission and steam attenuation before deciding how much linear, clamped sky is removable. For the 2…100,000 cm camera, the ordinary ambient alpha stores 4096 × (200000 / D − 2) / 99998.

An original encoding fits the two 32-bit octahedral normal words without further angular loss. [MSL 4 June 2026, pp. 109–110](https://developer.apple.com/metal/Metal-Shading-Language-Specification.pdf#page=110) specifies same-size bit reinterpretation. Avoid sending arbitrary float patterns through a half channel. For an integer x up to 0x8001ffff compute hi = floor(x / 49152), lo = x − 49152 hi. Both are below 49152. Store each digit d as half bits d + 1024 for d < 30720 or d + 3072 otherwise. These two intervals contain only finite normal half values and map back exactly by subtracting the corresponding bias. Each pair carries 31 bits plus room for a short tagged alternative. Two pairs store the low 31 bits of the normals. Place the remaining bits above 30-bit unsigned-normalized triples representing (roughness, strength, opening) and square-root Fresnel RGB. For an optical interface use the spare high code to store a half tag and that extra normal bit, deriving the physical interface response again after decode. This confines the coefficient error to the 10-bit quantization. A normalized scalar changes by at most 1/2046 before arithmetic roundoff. Squaring the decoded root gives a response error at most 1/1023 + 1/2046² on the unit interval. It remains essential to test threshold crossings and image motion separately.

The initial bit-exact ambient control failed on the dry Bell view. Eight of 129,600 resolved pixels differed in one channel by 0.03125. The all-bypassed negative control was bit-identical. This is an important check on eventful mixed pixels even where the hit and owner masks agree.

### Current deformed geometry and verified prior samples

This is private validation work. A visible result from the game requires testing the actual submitted scene. A hit on a previous screen buffer cannot establish a current surface. Use the depth of the nearest static triangle to limit a second search through **current** deformed geometry. Choose the closest valid result, then shade it. An escaping actor should reveal whatever the next current search finds without requiring a history timeout.

Keep the current and prior sites from the owner of each deformation. [LiveSurface](../../LiveSurface.hpp) and [Glass](../../Glass.metal) already produce submitted character endpoints. A complete triangle range still includes the original eyelash shaft triangles masked from the primary camera. The motion fixture excludes those same duplicated shafts on normal camera paths. A dedicated strand path is still needed. Register residents and departing actors through [Residency](../../Residency.hpp) and reject a changed [entity generation](../../Entity.hpp) before carrying any prior across. [ActorHistory](../../ActorHistory.hpp) has 29 slots for 18 cast, nine procession and two departures in this revision. It compares key and draw range and stores a model relative to the previous render origin. It does not itself store the entity generation. Origins must be corrected exactly once.

[Wald and colleagues’ BVH study, §5.4 and Figure 6](https://www.sci.utah.edu/~wald/Publications/2007/DynBVH/togbvh.pdf#page=13) shows why the initial topology matters, including a pathological BART example. [Wald’s asynchronous rebuild results, §6, Figures 3–4](https://www.sci.utah.edu/~wald/Publications/2008/Async/AsyncBVHJournal.pdf#page=8) compare refit-only, synchronous and asynchronous rebuilding under materially different deformations. Neither paper predicts the cost on this Mac. Keep the immutable ordering per exact mesh and index range. Recompute only instance bounds for a newly submitted pose, prior palette, affected geometry range or origin. Large deformations can make this tree loose even with exact bounds. Measure visited nodes on strongly moving, detached and resting geometry before choosing a rebuild trigger. Static streets do not need an entity update.

[Karras, HPG 2012, pp. 2–4](https://research.nvidia.com/sites/default/files/publications/karras2012hpg_paper.pdf#page=4) describes ordering by interleaved coordinates and the special handling needed for duplicate keys in a radix tree. Our layout uses fixed contiguous groups and preserves every duplicate in original order. [Karras and Aila, HPG 2013, pp. 2–3](https://research.nvidia.com/sites/default/files/pubs/2013-07_Fast-Parallel-Construction/karras2013hpg_paper.pdf#page=2) give a concrete alternative for improving a fast initial tree by local surface-area optimization. Measure whether the avoided traversal justifies the additional work on actual motion.

The following layout is our own. Sort the original triangle centroids by the interleaving of ten normalized coordinate bits per axis, stably over three radix passes. Keep the primitive ordinal as a 32-bit word. Group eight triangles per leaf and four nodes per parent. Only the rightmost subtree can be incomplete. Let D be the height from root to leaves, h the height of the current level above the leaves, and i the zero-based node ordinal at that level. A full subtree has S(h) = (4^(h+1) − 1)/3 nodes. The preorder slot is

```text
slot(i,h) = i S(h) + (D−h) + sum over k≥1 of floor(i / 4^k)
          = i S(h) + (D−h) + (i−sum_of_base_4_digits(i))/3.
```

All earlier same-level subtrees are full. Count one open ancestor per level and all completed groups of 4, 16, 64 and so on. The final child’s exclusive end is also its parent’s exclusive end. A slab miss therefore skips the complete subtree without a traversal stack or a second table of node pointers.

For 1,205,480 triangles the layout needs 150,685 leaves, 200,918 total 32-byte nodes across ten levels, 6,429,376 instance bytes and 4,821,920 shared order bytes. The existing 48-byte submitted character sites are borrowed. Storing 890,986 more copies would cost a further 42,767,328 bytes. The cold CPU sort has two transient 8-byte records per triangle before the final order. In the draft each independently posed cast range additionally needs 48 bytes per vertex spanning its first through last referenced vertex. Check sparsity and actual resident counts before multiplying by source mesh totals.

Use eight active lanes for each leaf, including neutral high and low bounds for unused triangle slots. Require [threadExecutionWidth](https://developer.apple.com/documentation/metal/creating-threads-and-threadgroups) divisible by eight. Declare indirect buffers for each [compute](https://developer.apple.com/documentation/metal/mtlcomputecommandencoder/useresources%28_%3Ausage%3A%29) and [render](https://developer.apple.com/documentation/metal/mtlrendercommandencoder/useresources%28_%3Ausage%3Astages%3A%29) access, including writes to current bounds. Use [a buffer barrier](https://developer.apple.com/documentation/metal/mtlcomputecommandencoder/memorybarrier%28scope%3A%29) before reading each level into its parents. Serialize the producer, refit and consumer on their owning queue. Invalidate a discarded submission before matching changed inputs. A replay needs independent writable instances, even when it shares the immutable ordering.

[Schied et al., HPG 2017, SVGF §4.1](https://research.nvidia.com/sites/default/files/pubs/2017-07_Spatiotemporal-Variance-Guided-Filtering%3A/svgf_preprint.pdf#page=4) test individual taps against previous depth, normal and mesh identity. Our experiment has no separate prior mesh-ID texture. It projects the three actual prior vertices of a current hit, rejects a changed viewing side and tests each bilinear tap at its own pixel centre. Given screen-space barycentric weights b and positive clip denominators w, expected axial depth is 1/Σ(bᵢ/wᵢ). Reject taps outside the old triangle, negative fast-history depths, depths beyond max(0.025 cm, 0.00075 times expected depth), and unsupported camera states. Missing valid weight reduces the blend with current shading. A camera cut, defocus above 0.65 pixels or a substantial pulse change suppresses the borrowed colour. The projection and tolerance are local derivations and choices. Coplanar different objects and already filtered history remain ambiguous. Removing the previous eye-path atmosphere assumes a similar medium and needs validation under a changing storm. No use of that prior can replace the current hit test.

The standalone first pass, with Metal API validation enabled on M5 Max, tested 7, 8, 9, 32, 33, 127, 128, 129, 521, 1,739 and 48,001 triangles, then moved each set and checked the vertex bounds, one-copy leaf enumeration, subtree jumps and analytic query results. Distinct controls covered front/rear ordering, partial and complete clipping, a missing entity, recycled generation, signed depth, a cut, an offscreen prior, departure and return, an interval ending at the first hit and an empty set. Those checks passed. They do not measure the complete cast, character, fibres or frame. A subsequent private revision takes colour from the evaluated cast vertices and suppresses false emission from character mask alpha. That change, live cut handling and actual character costs require separate checks.

Private reproducer at this checkpoint was `dynamic.sh` with `DynamicTest.mm` (350371486519), `DynamicTest.metal` (24cee67ef8a), `DynamicRays.hpp` (ae21fb5da9df), `DynamicRays.metal` (34cc3f87cb36) and `DynamicHistory.metal` (52975d07759d). SHA-256 prefixes identify the tested sources. Use the shared project lock, compile Objective-C++20 with ARC, Foundation and Metal, and run with `MTL_DEBUG_LAYER=1` from the project root. The private files are not part of a checkout. Retain these as experiment evidence only until a production test lands.

### Secondary footprints and filament geometry

The single-hit [street response](../Rays/Radiance.metal) reduces the blend weight with 1/(1 + 0.006 × distanceCm × roughness²). That scalar is a local approximation. It cannot integrate the parts of a broad BRDF lobe hidden by a silhouette, evaluate variation over a textured surface or remove the aliasing of a narrow reflected lamp by itself.

[Akenine-Möller et al., JCGT 2021, §§4–5 and Figures 6, 10–12](https://d1qx31qr3h6wln.cloudfront.net/publications/Akenine-Moller2021LOD.pdf#page=11) treat roughness as an increase of ray-cone width and approximate the projected hit footprint with an ellipse. The paper describes both continuous-lobe approximation limits and texture-gradient evaluation. For a narrow cylindrical footprint of radius r and ray direction d, an incident planar triangle with unit geometric normal f sees principal radii r / |d·f| and r. Compute the longer in-plane axis in the projected direction of d and its perpendicular via f. Transform those offsets into texture coordinates with the **current triangle**’s inverse edge map, retaining explicit LOD for degenerate or near-tangent hits. This calculation is a candidate material filter. Visibility still requires sampling or integrating geometry over the distribution. A UV filter alone cannot remove a reflected silhouette that has already aliased.

[Apple’s WWDC23 section on curve geometry](https://developer.apple.com/videos/play/wwdc2023/10128/?time=1301) describes interpolated control point radii, contiguous control-point indices and flat and round alternatives. [The current groom](../../Groom.hpp) selects whole indexed segments, with a different set of endpoint indices in wide views. [The pose function](../../FibreMotion.h) applies guide, temple and crown dependencies. Reconstruct the selected posed endpoints, native radii, dyes and the current coverage model before attempting a separate curve structure. Do not silently replace the active wide endpoint index with the next stored knot. A fixed camera-facing triangle is also a poor proxy for another ray direction. The primary ribbon expands a subpixel shaft to a minimum camera width and separately compensates its opacity. Lifting that expanded width into an opaque secondary occluder would overstate both shadowing and visibility. The motion hierarchy test above provides no evidence of fibre correctness.

### Shared ambient packet and full secondary helper checks at 08:31 UTC

These measurements use the expanded Foundry city. Source signatures were `City.o` 6d39381147bf, `City.hpp` cca6168ef062 and `City.cpp` 7a1da6354d69, with the street intersector ebdf8dd952fc and host b0994be52afe. Link the existing object with `-lz` for its CRC dependency. Bell had 428,765 triangles and 138 lamps. Quay had 325,464 triangles and 100 lamps. Do not attribute differences from the older Bell and Quay windows solely to the packet.

**Control 1.** Repeat the independent owner/hit experiment using the shared ambient packet. Keep all four output resolves. Test a negative with no requests, a dry view and wet views across jitter phases in Bell and Quay, including both backends. There were 24 images at 480×270 with Metal API validation.

- Across 3,110,400 resolved pixels, moving the same decoded query from the fragment into the tile preserved every recorded owner, reflected hit flag, transmission hit flag and optical category. 31 HDR pixels and 74 flow pixels differed with maxima 0.000488281 and 0.0000152588. In the independent ambient stress attachment RGB was identical. Exactly 186 scaled-depth alphas differed by one binary16 step, all with mixed query coverage. The earlier 0.03125 difference is a single such step.
- The comparison against full, unquantized primary interpolants changed 213 reflected hit flags and 16 transmission hit flags, with 1,740 RGB channels differing by more than 0.005 and a maximum linear difference of 0.461914. A third comparison with the former packet of two integer attachments and half coefficients changed neither hit flag, but 36 RGB channels still differed by more than 0.005. A hit flag does not identify the primitive. This control also has an intentionally sharp threshold on reflected motion. It cannot establish the stability of real image velocity.
- The hardware command at 3840×2160 had median 10.088 ms for inline evaluation and 3.140 ms for a tile. Software medians were 8.922 and 9.559 ms respectively. Preserve a software inline option.

**Control 2.** Replace the diagnostic return with the actual [secondary shader](../Rays/Radiance.metal), air paths, steam logic, receiver equations for transmission and reflection, current lamp bins and matching shared geometry queries. Use the real weather deposition graph, with a reduced primary direct-light input. Supply an unblocked gas atlas, small neutral volume, disabled window and pulse, no prior image use and no shadowing in the depth maps. The shared ambient function used the planned visibility signature. This isolates scheduling and shader pressure from the game’s complete materials and real shadows. It predates the directional transfer buffer, varied fixture palette and live animated actor integration.

For each view compare zero rays, dry and wet static cases, a single 12,288-triangle synthetic surface and 29 such surfaces. Current positions include a sinusoidal depth change. Use the same current-ray software triangle test for the dynamic geometry, with hardware street queries. These test surfaces are independent diagnostics and are never substituted for game geometry. On Bell, removing the one and the 29 active surfaces changed 5,404 and 10,240 RGB channels respectively by more than 0.005. Neither control changed the distant Quay image, where the surfaces are beyond ray reach.

Across these ten 480×270 images, tile versus packet-matched fragment changed one resolved HDR pixel by 0.00012207, six flow pixels by at most 0.0000038147 and 483 ambient pixels by at most 0.0000152588. The synthetic nonreceiving skin channel was identical. **Against unquantized primary data** 464 colour channels differed by more than 0.005. The largest difference was 0.598389, and motion differed by up to 0.000189424 UV. Treat these edge errors as unresolved. In [Cigolle et al., JCGT 2014, Table 1 and Figure 8](https://jcgt.org/published/0003/02/01/paper.pdf#page=12), even 32-bit octahedral encoding shows finite angular error. Their reported 0.00370° maximum for oct32 illustrates the scale. A small normal tilt θ rotates a perfect reflection up to 2θ. At 31.5 m that example admits a transverse shift of about 4.1 mm. This calculation motivates higher shading-normal precision and separate position and material controls. It does not attribute every mismatch to normal encoding.

Single-command M5 Max GPU intervals in milliseconds, 3840×2160, 4× MSAA, one Bell view, validation disabled. Three interleaved submissions per method, displayed in chronological order for that method. The medians are descriptive only. The independently posed bounds were reused after the first command. No movement, capture overhead or complete gameplay performance can be inferred.

| Synthetic surfaces | Reduced primary alone | Inline, full primary interpolants | Shared ambient tile |
|---|---|---|---|
| 0 | 1.705 / 0.603 / 0.600 | 33.427 / 34.719 / 33.780 | 7.195 / 7.238 / 7.093 |
| 1 | 0.630 / 0.609 / 0.601 | 37.145 / 38.409 / 36.491 | 7.915 / 7.810 / 7.797 |

The diagnostic allocated 269,484,032 bytes across existing resolved targets including ambient. Both additional memoryless textures reported zero backing. An application using the already allocated pigment as ambient must consume it before the fibres replace it. Shader inputs remained within the tested inline byte limit with 4,080 bytes of View, 2,400 bytes of LocalShadows and a 3,592-byte moving-instance table.

Private reproducibility record, SHA-256 prefixes. The first control used `PacketProof.mm` 8d762ee00d0d, `ReflectPacketTest.metal` a49f37727827 and `ReflectPacket.metal` 684f239a2e2c. The second used `Signal.mm` 96691da78359, `SignalEnv.hpp` 34ba09f96e3f, `SignalTile.hpp` 65982f27a021, `SignalTest.metal` 7b445d0a94f9, `MotionBodies.hpp` 99b08308751e and `MotionBodies.metal` 097cb7dc4f96. Both used the private street host with a tile binder, 52051394a070. The grouped test was `combined.sh` under the project lock. A separate cast extraction in that command failed because the extraction omitted the shared wound-layer enumeration. The synthetic controls above did not exercise that cast path.

### Two different uses of a previous camera image

[Zeng et al., Temporally Reliable Motion Vectors for Real-time Ray Tracing, §4.2, Figure 4 and equation 5](https://diglib.eg.org/bitstream/handle/10.1111/cgf142616/v40i2pp079-090.pdf#page=6) transport a secondary hit and the reflecting plane to their previous locations before projecting the virtual image. For glossy surfaces they also sample a spatial distribution. [NVIDIA's RELAX temporal shader](https://github.com/NVIDIA-RTX/NRD/blob/master/Shaders/RELAX_TemporalAccumulation.cs.hlsl#L3185-L3300) explicitly compares virtual and surface reprojection evidence. It estimates curvature and tests facing and normal stability. Neither source implies that a history colour alone determines a new intersection.

Consider a static planar street point P, a unit shading normal N and an old position B of a moving reflected hit. In the coordinate system of the **previous** camera, let A = P + (currentOrigin − previousOrigin). The candidate virtual position is

```text
image = B − 2 N dot(B − A, N)
```

Recover B from the previous posed vertices with the **current hit's barycentric weights**. Those old vertices already use the old origin. A second translation of B would introduce motion on a still figure at a district crossing. In the private resolver, a narrow bright reflection may contribute its virtual motion to the primary pixel. The contribution fades with roughness, range, receiver strength and competing local radiance. This deterministic, locally planar approximation is weakest on time-varying rough normals, curved surfaces and newly exposed geometry. The resolver does not model a stochastic footprint or store previous reflector curvature. Real reflected disocclusions remain a required adversarial test.

A separate operation samples the **direct** previous projection of B to recover material detail for a current deformed hit. A tap under the virtual image would instead see an earlier reflection, allowing runaway feedback. The direct tap needs depth, triangle, facing, entity lifetime, coverage, cut, lens and illumination checks. Rejecting this colour still leaves a current hit, and its previous vertices may remain useful for motion. Missing or invalid previous vertices reject both operations. A changed generation or reused draw range can never confer a previous pose by itself. Translucent layers and coplanar objects cannot be fully disambiguated with a single resolved depth. The prior colour also contains view-dependent shading. Measure the contribution of that approximation separately from geometry.

### Grouping current surfaces and preserving original colour ownership

The second private fixture adds a hierarchy above the refitted mesh roots. It uses the same nearest-hit semantics as the direct root walk, with ties between residents broken by original draw slot. A publication of at least three roots assigns each root centre an 8-bit position per axis followed by a 6-bit draw index for deterministic coincident centres. One 64-lane workgroup ranks the resulting keys and builds up to four children per node. The upper bound is 64 + 16 + 4 + 1 = 85 records of 32 bytes. This is 2,720 bytes of raw GPU payload before allocator rounding. The inline table has a 16-byte header and up to 64 records of 56 bytes, totalling 3,600 bytes. Compare the larger-scale parallel radix-tree problem in [Karras, HPG 2012, §§3–4](https://research.nvidia.com/sites/default/files/publications/karras2012hpg_paper.pdf#page=4). Ranking with all pairs is intentionally bounded to the small resident table. The mesh itself uses a different construction.

A new candidate encodes the original colour coverage masks in four nibbles. It reads the first covered sample of each **original** nonempty mask only when it is ready to shade it. Its key property is that the original masks are disjoint. Earlier writes cannot change the value of a sample belonging to a later original mask. A device may reorder or merge its per-colour entries after a write, so looking up the next **colour index** after that write would be unsafe. The single sample reconstruction is for a pixel-rate fragment value broadcast to its covered samples. A separate sample-rate shader must treat each separately shaded sample as its own value. Do not reuse the four-nibble representation for a wider MSAA layout. See [Apple’s Metal Shading Language specification, §§5.6.5–6 and 5.8.1.6](https://developer.apple.com/metal/Metal-Shading-Language-Specification.pdf?changes=_6#page=185) for the distinction between imageblocks and optional structure return elements, and the toolchain’s `metal_imageblocks` overloads for sample and colour reads. The imageblock layout is fixed. Only the returned fragment colour key is optional.

The 08:47 UTC private run changed the underlying city again. Object `City.o` 86fb66180094, headers/source dafdb2b17526 and 4d136c678a3b. Bell 452,695 triangles and 138 lamps, Quay 341,108 and 100 lamps. Compare the three methods only within this run. The original single-bounce helper was frozen before ORB4. Metal API validation was enabled for ownership and correctness; the GPU intervals below used a different process with validation disabled.

- The independent motion fixture passed for 7 through 48,001 tested triangle counts, all eight combinations of clipped character shaft corners at three probe locations each, changed group counts from 1 to 64, ties, input reordering, retirement and reuse. A 45-publication test with 65 probes each required 27 top-level builds. It exercises synthetic data.
- With each of the three methods, ten Bell/Quay controls at 480×270 against the packed fragment reference found three changed HDR pixels with maximum 0.000488281, six motion pixels with maximum 0.0000038147, zero changed protected skin values and 486 ambient pixels with maximum 0.0000152588. The unquantized comparison still had 486 HDR channels differing by more than 0.005, with maximum 0.598389. The moving surfaces changed 5,404 and 10,240 channels in the two Bell controls. Neither changed the out-of-range Quay image.
- On this same run the first cast-palette test failed. A probe expected 137 cm after moving a torso joint. The actual [actor pose](../../Glass.metal) for that specialization exits through [pillarPoint](../../PillarSkin.h), selecting link 1 from the finger history at the supplied coordinate. The measured 135 cm was the original 100 plus the model translation of 35. The correct control moves the chosen palette link by 2 and independently perturbs the ignored torso joint.

| Bell, 3840×2160 4× MSAA | Linear roots, saved values | Grouped roots, saved values | Grouped, original masks |
|---|---|---|---|
| 1 synthetic surface | 47.436 / 7.817 / 7.872 | 7.910 / 7.893 / 7.847 | 7.315 / 7.201 / 7.038 |
| 29 synthetic surfaces | 10.381 / 10.212 / 10.162 | 8.758 / 8.730 / 8.470 | 7.858 / 7.837 / 7.755 |

Single-command GPU milliseconds, three interleaved visits per method in submission order within each column. The first linear submission also had 2.903 ms of host encoding and 54.318 ms elapsed. It is a real cold outlier. This arrangement cannot assign its cause or show how a different first path would behave. The test reuses stable posed bounds after first publication. It measures neither full live actor deformation nor the whole game. One resident deliberately bypasses the top tree, so the corresponding first two columns are controls for each other.

Private SHA-256 prefixes for the run under `Tools/serial-unreal.py` and `treeAll.sh`. `TreeSignal.mm` 9e94975a7118, `TreeSignal.metal` 8859085d7f59, `TreeEnv.hpp` d78739e32b6c, `TreeTile.hpp` 38b12c81e27d, `TreeStreet.hpp` 52051394a070, `ForestRays.hpp` c9a06e7c9815, `ForestRays.metal` 4aa242305ade. Earlier controls and current game captures must be labelled separately.

### Pose capture, scene lifetime and integration probes

The corrected 09:05 UTC control used `LeanProbe.mm` bd8de9225c4c and its extracted test shader fb19cbc04dab, `CaptureForest.hpp` 41b4407c1a3d, `LeanCache.hpp` 9b8963363bb5 and `CaptureActor.metal` 4af12af3135d. It compiled the actual [projectSurface, actorPoint and retainedCm](../../Glass.metal) at e4012e692a8b and selected the specialized and generic camera variants. Metal API validation passed on M5 Max. This was a three-vertex synthetic input to the real deformation functions. A test printout says “after rebase” but the exercised change is a translated model and palette, with no simultaneous nonzero camera-origin delta. It is not a live district crossing.

| Change | Hit distance in cm | Previous-site Z in cm | Direct prior weight |
|---|---:|---:|---:|
| New entity | 100 | absent | 0 |
| Unchanged submission | 100 | 100 | 1 |
| Model +35, palette link 1 +2, unrelated torso −23 | 137 | 100 | 1 |
| Model +53, same link | 155 | 137 | 0 |
| Same range with new entity generation | 155 | absent | 0 |
| Late clipped pose | miss | absent | 0 |

The prior depth texture was held at 100 cm. Each surviving sample returned an emission red component of 0.19913, within 0.0004 of the requested 0.625 × (0.25 + 0.5 × 0.137). The full surface shader adds several treatments beyond that vertex tint, including material maps and view-dependent replies. This result only establishes the vertex response, retained geometry and depth rejection shown.

The same executable made fourteen nonempty cache visits and one submitted empty visit. A joint palette change, Gallery history change, model change, generation change or solved-pose revision each dirtied exactly one member in the four-member case. A reorder without changed poses required a top-level rebuild alone. An engine copy reused immutable layouts and started with zero mutable residents. Two further unsubmitted cases rejected duplicate owners and an attempt to publish an uncommitted command. Abandonment invalidated the instances. In this design a changed final solve, including a changed prior, is a publication event. Unchanged cast members can reuse bounds. Do not infer from the cache-only idle test that a game issuing a complete new body solve every presentation avoids a body refit.

For MSAA integration compare [Apple’s custom tile resolve on Apple silicon](https://developer.apple.com/documentation/metal/improving-edge-rendering-quality-with-multisample-antialiasing-msaa) and [MSL §§5.8.1.2 and 5.8.1.6](https://developer.apple.com/metal/Metal-Shading-Language-Specification.pdf?changes=_6#page=196). The renderer needs a different operation from Apple’s sample. It replaces all samples of an eligible owner with the complete lit value and preserves neighbouring owners. The ordinary MSAA resolve follows. The layout key must be written as zero even by opaque draws that never request reflection. Otherwise a preceding street mask could replace a closer figure later in the same encoder.

A simultaneous attempt to repeat the packet precision probe against old private lighting source failed validation. The L22 host medium had shrunk to 64 bytes but that older shader still required 80 bytes at buffer 10. The old reduced extractor also assumed a removed gas-colour function. There is no numerical result from those failed runs. A coherent test requires matching media records, the fixture palette and beam array, the new light count and the visibility table for indirect transfer at buffer 14.

### Reusing equal-channel response bits for directional accuracy

The ordinary spectral branch needs separate RGB responses. When all three channels are identical, one binary16 value suffices. An optical interface already recovers its spectral dielectric response analytically from an interface tag, tint and path length. That frees ten extra directional bits in the dedicated response word for either case, without changing the colour attachment count. Keep both components of the geometric normal at 16 bits. Give each component of the **shading** normal 21 bits in this branch. Record the exceptional code separately from the ordinary 30-bit response and the high normal bit.

The following ideal quantization bound is our derivation, using the folded representation compared by [Cigolle et al., Table 1](https://jcgt.org/published/0003/02/01/paper.pdf#page=12). For decoded planar coordinates (u,v), the unnormalized unit-octahedron point has z = 1 − |u| − |v|. Below the fold its other two components are sign(u)(1−|v|) and sign(v)(1−|u|). Absolute changes in all three components are bounded by ε, ε and 2ε inside each region if the two decoded coordinates change by at most ε. The Euclidean operator norm of each piecewise linear map is √3. Subdividing a segment at crossings gives the same bound across folds. The reconstructed vector changes by at most √6 ε and has length at least 1/√3 since its one-norm is one.

With an ideal nearest coordinate at scale k, ε = 1/(2k). The angular error θ is therefore at most asin(√18 ε). Two plane reflections differ by a rotation of at most 2θ. At the 31.5 m cutoff two reflected endpoints can differ by up to 63 m × sin θ.

| Coordinate scale k | Maximum normal error | Maximum separation at 31.5 m |
|---|---:|---:|
| 32,767 | 0.00371° | 4.08 mm |
| 1,048,575 | 0.000116° | 0.128 mm |

This bound excludes binary32 construction, geometric clipping, finite interpolation, mixed depths, roughness changes and any change of primitive. It cannot bound image error at a surface discontinuity. Preserve direct comparisons that restore exact position and view, exact normals, all exact geometry or exact material independently. The separate material control is necessary because replacing a quantized square-root response with a binary16 scalar changes two sources of error in the same branch.

### A new reflected surface at an unchanged primary depth

[Yang, Liu and Salvi, §4.1 p. 612 and §6.3](https://diglib.eg.org/bitstream/handle/10.1111/cgf14018/v39i2pp607-621.pdf?sequence=1#page=6) distinguish stale shading from a change of primary geometry. [Schied, Peters and Dachsbacher, Figs. 1 and 3, §5.4](https://cg.ivd.kit.edu/publications/2018/adaptive_temporal_filtering/adaptive_temporal_filtering.pdf#page=11) use a sparse temporal gradient with matched samples to expose changes in illumination. Their GlossySponza comparison shows one consequence of mixing these histories. Their method would require additional matching and shading work. It was not run here.

An analytic counterexample to the L22 private integration follows. Assume a static, sharply focused opaque receiver at constant depth with valid camera history, zero camera and surface velocity, no fibre coverage, no skin, no flash and no cut. Take all prior HDR colours as zero. A newly resident actor with no previous pose contributes a narrow reflected signal of (1,1,1) at a single interior pixel. All neighbouring current colours are zero. Use the full-resolution current colours entering [the temporal pass](../../Glass.metal).

- The four diagonal taps have value (1 − 0.848528)² = 0.0229438 by bilinear interpolation. The axial taps have value zero. The prior colour lies inside the local interval [0,1].
- [lightingResponse](../../History.metal) has a tolerance of 0.00048 + 0.024 × 0.0229438 + 0.065 = 0.066031. The coherent change is below its onset of 0.7 × 0.066031 = 0.04622. With zero motion the resampling confidence is one. Primary depth agreement is also one.
- In this case the original staged resolver retains surface velocity because the current hit lacks its previous vertices. The [camera weight](../../Runtime.mm) is 0.81. The first image therefore receives 0.19 of the new signal before final binary16 rounding. History colour reuse at the secondary hit was already disabled. It is the separate primary history blend that causes the loss.

A candidate correction signals [unpairedSurface](../LayerHistory.h) when an unpaired reflection dominates a narrow lobe. Even one affected 4× sample mixed with three worst-case valid motion components of −1 leaves (24 − 3)/4 = 5.25 in both axes, above the rejection threshold of 1.5. This should preserve the first sample. Retaining a valid prior pose while rejecting only an unreliable colour, a dull reflection on a predominantly diffuse surface, a departing actor, mixed owners, and diagnostic previous images all need separate controls. This is a constructed failure and proposal. No playback defect or correction was measured by this calculation.

### L22 optical palette, transfer and scheduled resolve at 09:21 UTC

A private candidate combined visibility version E with hardware street receivers. The captured [runtime](../../Runtime.mm) and [glass shader](../../Glass.metal) began at SHA-256 prefixes `814cdb32ccca` and `e4012e692a8b`. The staged files reached `db98e0d8c524` and `1e9c1397846b`. At 09:21 UTC on 15 December 2026 the 94-source MSL concatenation `ffacd84557ee` passed syntax checking in safe math mode with fast FP32 functions. The Objective-C++ runtime passed its C++20 syntax check with ARC and warnings as errors. These checks do not create every pipeline or issue camera draws. An independent optional-output control **failed at shader compilation** because the test used the reserved MSL identifier `quad` for its vertex entry. The following dispatch checks used a different entry and fixed five-attachment layout.

For the real dispatch use the earlier Bell and Quay eyes, static LOD 0 and 1, reversed-Z, 4× MSAA, 16×16 tiles and the extended response encoding. Link [City](../../City.cpp) object `eebf6cd628ec` with source and header prefixes `dfad1fab62e5` and `dafdb2b17526`. Fixture host, environment and combined shader prefixes were `7a5f3360ac7c`, `1b436aaf0c5e` and `8221cb380fb3`. Both cameras used the 4,080-byte view, 2,592-byte local shadow record, [fixture palette and beams](../FixtureBuffer.hpp), [64-byte medium](../Rays/Media.h), [ground deposition](../../Graph/Generated/GroundFilm.metal), [secondary lighting](../Rays/Radiance.metal), atmospheric response and an ORB4 transfer test. Bell supplied 452,695 static triangles, 138 lights and 49,206,224 bytes of hardware acceleration. Quay supplied 341,108 triangles, 100 lights and 37,179,472 bytes.

Use an alternating two-colour X donor field and two 32-bit occupancy masks per donor row, with 32 and 31 active bits, with active entries set to 2047. Clear the table for a negative control. Use an unblocked gas visibility texture, zero shadow transforms and zero window strength. Pulse and previous-colour reuse are disabled. The primary still supplies synthetic bounded directional and diffuse terms. No articulated meshes, fibre integration, active lighting maps, temporal reconstruction or presentation ran in these commands.

The 29 optional instances share a 64 × 96 tessellated surface, or 12,288 triangles each. Vertices range from −45 to +45 cm across and 1 to 206 cm in height, with X displacement 8 sin(7v + u) cm for local coordinates u and v in [0,1]. The first is at the origin. For indices i = 1…28 add (200 + 730(i mod 5), 1250((i mod 7) − 3), 0) cm. The poses have a prior offset of −15 cm in Y and remain fixed during timing. The first blank pass publishes the hierarchy. The timing **excludes repeated live deformation and refitting**. No fixture surfaces enter the game.

Run three interleaved commands per case, rotating their order each iteration. Use Bell, wetness 0.87996763, jitter (0,−0.1667) px, 3840 × 2160, no validation and no readback. Keep the same five memoryless colour attachments for all three paths. Backing for the four resolved colours and resolved depth was 269,484,032 bytes. The timing uses [Metal command-buffer GPU times](https://developer.apple.com/documentation/metal/mtlcommandbuffer/gpuendtime) after completion. Encode includes commit. Wall time ends after the blocking completion wait. Each column uses its own median.

| Posed instances | Method | GPU median ms | GPU min–max ms | Encode ms | Wall ms |
|---:|---|---:|---:|---:|---:|
| 0 | No secondary | 0.604 | 0.604–1.685 | 0.081 | 0.924 |
| 0 | Inline original inputs | 43.864 | 42.775–55.632 | 0.072 | 44.787 |
| 0 | Tile | 8.101 | 8.043–8.175 | 0.138 | 8.634 |
| 29 | No secondary | 0.604 | 0.601–0.650 | 0.057 | 0.923 |
| 29 | Inline original inputs | 52.711 | 52.620–53.476 | 0.067 | 53.131 |
| 29 | Tile | 9.843 | 9.706–9.990 | 0.086 | 10.277 |

The cold zero-instance blank and inline walls reached 19.971 and 86.537 ms. Three commands cannot determine a frame-time tail or gameplay throughput. The no-secondary case bypasses most shading, so subtracting it cannot establish a ray-only cost.

With API validation, repeat both scenes at 480 × 270 for no requests, dry, wet, wet with one instance, and wet with 29 instances, jitter (−0.25, 0.1667) px and 0.18 perturbation amplitude in the final case. The dispatch against identical packed fragment inputs changed three resolved HDR pixels by at most 0.000488281, six motion pixels by at most 0.0000038147 and 486 ambient pixels by at most 0.0000152588. Skin was unchanged. Original inputs changed 449 HDR channels by more than 0.005 vs the packed inputs. Removing the synthetic instances changed 5,510 and 10,184 channels over 0.005 at Bell and none at Quay. Clearing the synthetic transfer table changed 23,019 channels over 0.00005 at Bell. The Quay count of one can be explained by the difference between execution stages. That camera alone cannot establish a transfer effect.

### Separating geometry and response quantization

In the four wet instance cases above restore one group of original inputs at a time to the decoded fragment. Keep the original unquantized fragment as the reference throughout. The independent host was `faec9971a5a5`. The ordinary and extended MSL controls were `1aa97ef14018` and `11f3b76d123d`. Sum channel counts across views. The last column is the mean across four images of Σ|difference| / Σ|reference| using linear RGBA. Alpha has no discrepancies.

| Input restored | Channels over 0.005 | Over 0.05 | Over 0.2 | Max error | Mean ratio |
|---|---:|---:|---:|---:|---:|
| None, ordinary encoding | 327 | 32 | 5 | 1.37036 | 0.0002198 |
| None, extended encoding | 269 | 26 | 5 | 1.34790 | 0.0001153 |
| Position and view | 73 | 1 | 0 | 0.170898 | 0.0000888 |
| Both normals | 245 | 24 | 3 | 0.572754 | 0.0001083 |
| Position, view and both normals | 44 | 1 | 0 | 0.170898 | 0.0000870 |
| Material and sky | 227 | 25 | 6 | 1.34595 | 0.0000304 |

All restorations use the extended encoding. The largest errors respond most strongly to position and view. Mean error responds most strongly to material and sky. The groups interact, especially at visibility discontinuities. These numbers do not uniquely identify erroneous primitive choices or self-intersections. Record the primitive, range, reflected direction and displacement from the receiver plane at each differing owner before attributing a cause.

A larger universal origin bias risks missing nearby geometry. [PBRT 4, Managing Rounding Error, Figs. 6.45–6.46](https://www.pbr-book.org/4ed/Shapes/Managing_Rounding_Error) projects a bounded position error onto the normal and rounds the result away from the surface. [Van Antwerpen, Listings 4–7 and discussion of grazing directions](https://developer.nvidia.com/blog/?p=68307) separates transform and intersection errors and specifically calibrates an intersection constant for RTX. That constant cannot serve as a bound for the M5 Max or our software traversal. Both procedures require a conservative estimate of the input error. Neither alone recovers a neighbouring primitive that a quantized view ray missed.

### Prior focus is part of the camera history

[Lehtinen et al., Temporal Light Field Reconstruction for Rendering Distribution Effects, equations 2–4](https://research.nvidia.com/sites/default/files/pubs/2011-08_Temporal-Light-Field/lehtinen2011siggraph_paper.pdf#page=4) describe a lens-time reprojection with a circle of confusion affine in reciprocal depth and lens constants specific to a frame. The L22 prototype only borrows an already developed camera colour. It tests the prior triangle in the correct previous view, but its blur guard still uses **current** focal depth and aperture.

For the [camera](../../Runtime.mm) and [defocus pass](../../Glass.metal), take a 36 mm lens on a 36 mm sensor at 3,840 px width and f/8. The local aperture factor is 3,840 × 3.6 / 16 = 864 px·cm. At prior axial depth 480 cm, prior focus 300 cm gives 864 |1/480 − 1/300| = 1.08 pixels. The local defocus blend at this radius is 0.66844. If the current focus is 480 cm the current-lens guard predicts zero blur and accepts the old colour. Reversing those focal distances rejects a previously focused value.

A proposed correction keeps the last **submitted** optical pair (aperture, focal depth) in two spare lens record components. Test these values only when harvesting previous colour. Previous positions remain useful for geometry-based motion even when their colour fails the test. Reject colour across camera or diagnostic transitions. A fixed lens, both focus orders, a cut, viewport changes, a defocused sample and a failed publication should all be checked. This counterexample is analytic. The private L22 timing had colour reuse disabled.

## Traversal evidence and costs

[RayTreeTest](../../tests/RayTreeTest.cpp) independently walks the hierarchy, checks ancestor containment and a complete primitive permutation for 1,027 triangles, repeats with coincident faces, and rejects empty, invalid-index, non-finite and incomplete geometry. [RayTraceTest](../../tests/RayTraceTest.mm) adds missing data, invalid rays, a non-unit direction, exact cutoffs, backfaces, a shared seam, full attribute interpolation, a deliberately nearer excluded LOD and disabled-mode controls. The compute path returns full records. A small fragment consumer separately checks the values it writes to a floating-point target. [Reproduction commands](../Rays/README.md) run these under the shared job lock.

Measured 15 December 2026 UTC on Apple M5 Max with Metal API validation. The initial Bell Street window in the [city test](../../tests/RayTraceTest.mm) held 266,046 triangles across 16 parcels. Both compute implementations agreed for 50 probes under Euclidean tolerances of 0.01 cm for the position-and-distance record, 0.001 for the normal, geometry and material records and 0.002 for the UV record. Hardware and software fragment probes passed. These are threshold checks, with no claim that the largest error reached the threshold.

| Initial district | Counted auxiliary bytes | Counted bytes per source triangle |
|---|---:|---:|
| Software | 5,588,240 | 21.00 |
| Hardware | 29,152,208 | 109.58 |

A later run at 04:53 UTC linked the shared City object then available while the city was under active development. It contained 283,590 triangles, 16 parcels and 50 probes. The [expanded invalidation test](../../tests/RayTraceTest.mm) (SHA-256 prefix `74f2df774c9e`) passed, including sub-cell motion, a distant-only change, a foreign queue, republished ordering and a changed active index count. Auxiliary allocations measured 5,948,688 and 31,101,904 bytes for software and hardware respectively. The geometry changed between runs. These totals describe different input datasets and cannot establish a regression in the acceleration layout. The [tree](../Rays/StreetTree.hpp), [host wrapper](../Rays/StreetRays.hpp) and [shader](../Rays/StreetRays.metal) had SHA-256 prefixes `112ea12f2061`, `2b6616fb520c` and `ebdf8dd952fc` at that run.

[StreetRays::bytes](../Rays/StreetRays.hpp) sums the allocated structures and descriptor buffers across the current and previous publications, counting shared parcels once. The table records a single publication. It excludes shared mesh buffers, scratch, in-flight references, additional replays and host allocations. A separate experiment with an earlier 512-byte-smaller table compared 29,151,696 bytes against 27,169,232 with the minimum-memory hint, a 6.80% saving. [Apple's minimizeMemory documentation](https://developer.apple.com/documentation/metal/mtlaccelerationstructureusage/minimizememory) warns of slower builds and intersections. The default remains in use. No throughput comparison was made for that flag.

A 3840 × 2160 frame has 8,294,400 pixels. One reflection and one transmission at every pixel would mean 16,588,800 closest-hit queries even before overdraw or extra bounces. This arithmetic is a coverage ceiling for a single layer. Actual coverage needs a pixel counter. Measure reflective coverage, command costs, cold crossings, revisit latency, transient memory, presented intervals and dropped frames independently. The synthetic results above do not establish 30 fps, scene completeness, a match to a reference game or equivalence of live and recorded pixels.

### Moving geometry in the quay control · 15 December

CostQ3, private build da9d2b379306, 40 pictures, 3840 × 2160, four samples, eight temporal phases, software static return, site 9, climate 104, traverse and isolated pass profile. All trials include posed submission and acceleration structure update. Only the moving intersection lookup changes. Output is a private experiment.

| Moving intersection | Opaque median ms | Frame sum median / p95 ms |
| --- | ---: | ---: |
| Initial software tree | 124.450 | 140.292 / 180.129 |
| Refitted hardware acceleration | 28.244 | 44.811 / 60.325 |
| Prepared but never queried | 26.409 | 43.063 / 56.904 |

Hardware consumes approximately 173 MiB more than the software tree. Across pictures 37, 38, 39, software vs hardware differs at 6, 5 and 27 pixels of 8294400 per image. Maximum channel differences 1, 1 and 3 in RGB8. At frame 37 the omission changes at least four levels in 101165 pixels, peak 40. The two traced paths still show apparent separation directly underneath the heels. The software and hardware agreement is evidence about traversal, with no evidence here that lighting or frame pacing passes. Pressure to improve both remains.


### Ordering the submitted poses · 15 December, 12:54 UTC

The scalar Morton traversal in the first wet test visited too many unrelated bounds per wave. Keep authored triangles, material and object identity. Retain the exact primary positions and deformed prior positions, sort across groups of nearby primitives in the shared topology, then use the rank of the link in the current parent. A change of scheduling must preserve ties and surface ownership. This is a private, instrumented experiment using the same submitted mesh as the previous control.

The direct site 9 capture in `/private/tmp/orra-lighting-ref/labRank38/Saved/OrraMetal/Lighting/` used build `b8fa66933b7b` with `--width 3840 --profile --rays software --traverse --site 9 --climate 104 --frames 40 --capture-from 37`. The backed-pane controls include a region with no dynamic overlaps, 14,833 occluded lit panes and 4,661 genuinely exposed lit panes. Removing each pose independently changed the expected 4,710 / 6,330 / 4,148 returns including unlit panes. Intact ordering preserved materials and returned radiance. The GPU compute experiment saw 14.648 to .479 ms on the recorded rays. This is a different quantity from the whole frame.

| Isolated variant | Opaque median / p95 ms | Sum of pass times median / p95 ms |
| --- | ---: | ---: |
| Initial software moving traversal | 124.450 / — | 140.292 / 180.129 |
| Ranked38 software moving traversal | 26.140 / 41.137 | 42.194 / 57.858 |
| Deployed38 hardware moving traversal | 28.046 / 42.360 | 44.221 / 59.826 |

All 40 frames were late in the two new complete versions. Every RGB sample in the three captured pictures of Ranked38 matched the earlier software control. The paired hardware pictures differed in 6, 5 and 27 pixels respectively, with largest absolute component differences of 1, 1 and 3. These are short offline intervals with profiling enabled. No live performance or production integration claim follows from these values.

Aperture38 shows an ambient contact edge at both heels. In Shadow38, sky and window stay at zero just below both heels. Gas visibility on the first pixel below each heel changes only a little. In Deployed38 the same positions dim appreciably as the discharge decays. Retain controls for moving reflection, source exposure and the fraction of ambient return actually shaded. Treat the linkage to the ground as unresolved. The CPU support test alone cannot explain what reaches the display.

