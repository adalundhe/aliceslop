# Interfaces, participating media and particles

This record follows changes to [the shared math](../Transport.h), [atmosphere](../Atmosphere.metal), [particle illumination](../ParticleLight.metal), [geometry and compositing inputs](../../Physics/Particles.metal) and [material and temporal passes](../../Glass.metal). Decisions below apply to every asset using the same physical model. The first review took place on 15 December 2026 UTC. Values in these notes are scene linear before exposure. All path lengths in the renderer are centimetres.

## Follow energy across a surface

[Pharr, Jakob and Humphreys, PBRT 4, §9.3](https://pbr-book.org/4ed/Reflection_Models/Specular_Reflection_and_Transmission) describes Snell refraction, the index ratio, and Fresnel power. In our convention the unit vector V points back toward the observer. Orient N toward V, use η = incident IOR / transmitted IOR, and use c = N·V. The transmitted cosine is the square root of 1 − η²(1 − c²). If this is negative there is no propagating transmitted ray. The reflected and refracted directions are reflect(−V,N) and −ηV + (ηc − cosT)N. Unpolarized reflection F is the mean of the squared s and p amplitudes. The equal-index case needs its own grazing limit. Water at index 1.333 reflects about 2.04% at normal incidence. A fixed 4% dielectric term would nearly double it.

[PBRT §9.5.1, figures 9.16 and 9.17](https://pbr-book.org/4ed/Reflection_Models/Dielectric_BSDF) treats a thin, lossless pane as two parallel interfaces. We extend the sum to a tinted sheet. For one-way attenuation A, the first transmitted path has weight (1 − F)²A and each internal round trip has ratio (FA)². Therefore

- T = (1 − F)² A / ((1 − FA)(1 + FA))
- R = F + FAT

At F = 1, R is one and T is zero. At A = 1, R = 2F/(1 + F), so a pane at index 1.51 has about 7.93% reflection at normal incidence. At A = 0, R = F. This omits coherent interference. The outgoing ray exits parallel with a lateral shift. Water with a bed has a different boundary condition. Applying the sheet response to a deep basin would add a fictitious back interface.

[LightingTest.cpp](../../tests/LightingTest.cpp) exercises front and reversed incidence, critical angles, angular phase normalization and level or sloped paths. Compare the parallel-sheet routine against the analytical limits and verify nonnegative absorption across incident angle and extinction. A single view of a bright window cannot distinguish an incorrect Fresnel term from an incorrect emitter value.

## What water and ice measurements actually constrain

[Pope and Fry, Applied Optics 36, table 3, p. 8718](https://indico.nikhef.nl/event/5120/contributions/20059/attachments/7839/10911/PopeFry_AppOpt_1997.pdf#page=9) measured pure-water absorption at wavelengths including 650, 550 and 450 nm. Their respective values are 0.340, 0.0565 and 0.00922 per metre. Dividing by 100 gives 0.0034, 0.000565 and 0.0000922 per cm. These are three wavelength samples. Integrating a particular illuminant, sensor response and a spectrum would be needed to predict tristimulus RGB. A 2 m path at 650 nm transmits about 51% under pure absorption, versus about 98% at 450 nm. A 1 mm sheet is nearly transparent. Additional extinction from sediment or dissolved material is a separate authored field. This distinction exposed a problem in the first pass, where dense basin-style extinction was also being applied to individual spray droplets.

[Warren and Brandt, 2008, sections 1–2 and figure 1](https://atmos.uw.edu/ice_optical_constants/Warren_and_Brandt_2008.pdf) separate absorption in bulk ice from scattering and discuss uncertainty in weak visible absorption. Neither aggregate snow opacity nor the size distribution of a sleet pellet follows directly from the bulk refractive index. The values in particleFinish for 17 and 18 are authored appearance parameters for porous aggregates and clouded ice. They do not establish a weather or precipitation rate. Physics owns the actual flux and trajectory.

## Why density, coverage and radiance are separate

[PBRT §11.2, figures 11.9–11.11](https://pbr-book.org/4ed/Volume_Scattering/Transmittance) gives beam transmittance as an exponential of integrated extinction. Consecutive unobstructed segments multiply. The clipped chord through each instance provides length x. Optical depth τ = σx is additive across homogeneous layers, T = exp(−τ), and the isolated fragment covers 1 − T of its background. Subpixel geometry inflation is compensated upstream in the submitted density. The material controls σ and the phase response. Treating density as an alpha and multiplying the already weighted radiance by alpha again would dim thin sprays.

[PBRT §11.3.1](https://pbr-book.org/4ed/Volume_Scattering/Phase_Functions) defines the asymmetry of the Henyey–Greenstein phase function and uses two outward vectors. Here both directions follow propagation. The cosine is −V·L for an outward light vector L. Positive g favours forward scattering, so a backlit flake should be brighter than a front-lit one with otherwise identical illumination. We use the ratio to isotropic scattering, (1 − g²)/(1 + g² − 2gμ)^(3/2). Its spherical mean must be one. The factor of 1/4 in particleResponse converts this ratio to the renderer's irradiance convention, which already includes the Lambert factor 1/π.

[McGuire and Bavoil, weighted blended transparency](https://jcgt.org/published/0002/02/09/) and [the lead author's implementation notes](https://casual-effects.blogspot.com/2015/03/implemented-weighted-blended-order.html) motivate a bounded color/weight estimate when an unbounded sorted fragment list is too expensive. We accumulate depth, velocity and straight radiance with a common weight, and accumulate optical depth separately. This preserves total scalar extinction, but translucent layer color, depth and velocity are approximations. A single weighted velocity cannot be correct for two crossing transparent objects. The opaque image cannot show a second refracted transparent surface. These are testable limitations.

The incoming opaque color already includes the atmosphere to its surface. For local radiance L, foreground transmittance t, foreground in-scattering I and per-channel particle transmission τc, single-layer compositing should approach tL + (1 − τc)I + τc B with B the observed opaque background. Reapplying the entire mist to B makes clear glass progressively brighter with distance. When only a common straight remainder s is left to the scalar compositor, place (τc − s)B inside the premultiplied term and avoid adding foreground light twice. This identity supplies a reference for the next particle test.

## Diagnostic history and follow-up

- At build db658e76 the CPU optics tests passed. Metal validation on the actual street failed because particleFinishSolid still received a color texture at index 9. [Physics/Render.inl](../../Physics/Render.inl) now binds the district R16Uint visibility atlas. The validation log is Saved/OrraMetal/Lighting/L04a-Road.log.
- At b27d9b6f validation progressed to an invalid nil depth state on the shared fibre and volume pass. The fix sets comparison to always and disables depth writes explicitly. Opaque surfaces retain reversed-Z. The smoke/spray shader still clips against scene depth. The second failure is retained in L04b-Road.log.
- Test solid chips, dust and transparent spray separately with API validation. Check that a near opaque surface terminates the chord. Include the no-particle control, one stationary particle with animated light, a crossing strand and two overlapping volumes with different velocities. Compare the live and recorded path before attributing any performance change to these optics.
- The numerical checks establish identities. A successful draw establishes bindings. Neither establishes a visual match or the 33.33 ms worst-frame target.

The [particle interface](../ParticleInterface.md) records texture and buffer slots. Physics maintains trajectory and coverage research separately.
