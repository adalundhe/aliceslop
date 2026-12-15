# Reading rain through a shutter

## What went wrong on Bell Street

Inspect [BellStorm06](../../../Previews/Reviews/Environment/BellStorm06.mp4) and [the matched walker after discharge](../../../Saved/OrraMetal/Lighting/L10b-Storm-software/0069.png). There is wet paving and a flash. Airborne rain is nearly invisible. Build aac3fbc5 had 649 births in the 70 frames of that walker and a peak of 482 active particles. Those counts include the whole physics submission. They say nothing about a drop being lit or covering a pixel.

Trace the units from the precipitation field through the flight solver, uploaded packet, clipped silhouette, receiver irradiance, optical depth, weighted mixture, motion history and display. The old optical model treated a drop as a straight chord to a slightly displaced opaque sample. At normal incidence a 1.333 exterior interface reflects just over two percent. A 2 mm chord attenuates green by roughly 0.0113 percent. The old direct-light contribution was proportional to this tiny absorption. A clear lens should redirect a much wider range of lamp and sky directions. Separately, the simulated tracers represented only a fraction of the outdoor water mass, and the instantaneous silhouette missed shutter travel.

Environment owns rain supply and shelter. Physics owns trajectories, represented population, aperture, sweep and geometric clipping. Lighting owns angular transport, extinction and the temporal mixture. All three apply to the world as it is played.

## Optical basis

* [Garg and Nayar, Photorealistic Rendering of Rain Streaks, pp. 1–5](https://www1.cs.columbia.edu/CAVE/publications/pdfs/Garg_TOG06.pdf#page=3) examine illumination, drop shape, exposure and view. They use time-dependent shape changes and observed streak structure. Their figures show how much directional lighting matters. A spherical average is a deliberately narrower model for unresolved projected drops. Its integrated response cannot give their resolved close-up caustics.
* [Laven, Time domain analysis of scattering by a water droplet](https://www.philiplaven.com/Publications/AO-50-28-F29.pdf#page=1) separates contributions by path order. The renderer below uses geometrical optics for a sphere in air. It omits coherent interference, diffraction, polarization memory and spectral rainbows. The result is useful for paths over millimetres at visible wavelengths when the sensor integrates over the drop. It cannot predict a measured Mie pattern.
* [Pope and Fry, Table 3](https://doi.org/10.1364/AO.36.008710) supply the pure-water absorption samples already shared with the rest of the water path. See [Transport](Transport.md). The project uses centimetres, the tabulated measurements use metres.

## Derivation used in the shared header

Let i be incidence, t the refracted angle, η the exterior over interior index, μ the dot product of the propagation directions and F unpolarized interface reflectance. The shader's V and L point from the drop to the eye and source, giving μ = −V·L. Uniform projected disc area is uniform in a = sin² i. A ring then contributes |da/dμ|/(2π) per steradian. The renderer stores direct light in units of irradiance divided by π, so the multiplier is |da/dμ|/2.

External reflection has a = (1 + μ)/2 and contributes F/4. For two transmissions, the angle θ = 2(i − t). With u = cos(θ/2), D = (1 − η)² + 2η(1 − u), we obtain cos i = (u − η)/√D. For u > η the projected response is

    (1 − F)² (u − η)(1 − ηu) / (4 u D²).

At the grazing boundary u = η it reaches zero. There is no singular division by sin θ on axis. For a path with p interior traversals the angle is (p − 1)π + 2i − 2pt and the weight is (1 − F)² F^(p−1). Summing p ≥ 2 gives integrated power F(1 − F) at each incidence. The complex ratio of successive first moments is −F exp(−2it). [Transport.h](../Transport.h) evaluates the real sum and integrates over 1,024 disc areas when the immutable material table is published. A normalized Henyey–Greenstein lobe carries this residual with its first moment. The approximation broadens fine internal-reflection structure. The total first moment weights the existing sky gradient. Roof access attenuates the sky, and oblique lights retain their own depth tests.

[ParticleTable.hpp](../ParticleTable.hpp) selects water and spray by Matter UUID and fills three previously unused floats. The GPU stride stays at 64 bytes per material. Slots 15 and 10 respectively represent drops in this path. Surface type 48 in the district remains a continuous medium. Glass, blood, oil, snow and smoke keep separate responses. [ParticleLight.metal](../ParticleLight.metal) uses the supplied projected population as scalar optical depth. The empty-area probability for independently located droplets is exp(−population). The chord in cm affects only the single-drop Beer approximation. Deflections and glints can cross the pixel without being proportional to absorption. Fog applies to the returned light once. The approximation applies one chord length to the integrated paths, including external reflection, and treats overlapping drops as an averaged return. Dense resolved sheets would require separate transport.

## Falsification

[DropTransportTest.cpp](../../tests/DropTransportTest.cpp) integrates 65,536 directions and independently sums optically significant internal orders using Snell angles. It also checks non-water slots, the cutoff, both axial limits and roundoff outside ±1. Pre-publication results for n = 1.333 gave power 1.00000940, cosine 0.76453272 versus 0.76453362, with 0.05215686 of the power on internally reflected paths. Additional indices 1.31, 1.42 and 1.8 passed the same bounds. No numerical result establishes streak visibility. The production [graph probe](../../tests/LightGraphTest.mm) reads the same table layout and samples the response.

Compare before, peak and release in the ordinary Bell walk at climate 104. Check an open second site and a camera under a roof looking into rain. A deep covered site and a wholly dry control should have no local fall. Look for false foreground penetration, streaks locked to the camera, persistent trails and missing energy near the lamp, then inspect the raw motion and coverage layers. Compare GPU timings with and without active precipitation, separate from export or presentation cadence.
