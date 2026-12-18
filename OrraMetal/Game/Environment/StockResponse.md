# Registered body colour and wetting evidence

Each placed material has a permanent stock UUID and a physical layer address. The body, a deposit, its liquid and the illumination can all change independently. A material response is available only where the solid at that address is known. Saved state belongs to the physical address and UUID. The array index of a resident texture is short lived.

## Dry surfaces

[The stock compiler](../../Art/Foundry/Press/index.py) checks the saved Maya shelf, including the mesh to shading group, the surface, pigment, roughness, relief or transmission and a registered physical extent. Woven samples carry the actual thread counts per centimetre, yarn sizes in tex and nap height in millimetres. Colour is linear before encoding. Surface height and path length are different physical quantities in centimetres. The wetting response must use linear reflectance after decoding. A dark dot in a colour chart cannot authorize a depression in the bed.

The stored optical parameters describe the artist's original dry stock. Presence flags retain a known zero. Coating roughness can take its input from the same field as the surface. The small catalogue proves identity and placement. Inspect a master and the final shaded surface before judging detail.

## Porous stone analogue

[Lu and colleagues, Synthesis of Material Drying History, figure 2 and the definition of fully wet](https://diglib.eg.org/server/api/core/bitstreams/042ea1c8-2da0-481b-8944-7b729ada303c/content#page=3) show a dry stone reflectance curve rising from roughly 0.32 to 0.42 across the visible range and a wet curve rising from roughly 0.10 to 0.20. Their fully wet reference excludes a standing film. The trial gain is (0.10 + 0.20) / (0.32 + 0.42), or about 0.405. This rough endpoint estimate preserves dry chroma. No integrated spectrum, wet hue calibration, exact quarry match or universal ratio is implied. A wet endpoint observed before additional visible changes also need not mean complete physical saturation.

[WetStock.hpp](WetStock.hpp) makes this trial available for the uncoated Pennant, York and cleft flag stocks. SplitFlag is a design analogue. The paper did not assay these three products. The direct Layer overload rejects closed or missing support and a mismatched stock. The lower level overload assumes the caller already established that the layer is the measured contact. A zero ID or unknown material gives neutral gain with validity clear. No registration is inherited from a shared collision parent.

The dry boundary is the original body colour. The film solver owns local pore occupancy, surface liquid and absorption. The shader may use this endpoint once, in place of its old body darkening, and keep the separately evaluated air to liquid interface. [Jensen and colleagues, Rendering of Wet Materials](https://graphics.ucsd.edu/~henrik/papers/rendering_wet_materials/rendering_wet_materials_egwr99.pdf) motivate this separation. The response itself does not change mass, phase, normals, illumination or the weather.

## Deliberately separate reference classes

* [Baar and colleagues, tables 1 and 3](https://wfs.swst.org/index.php/wfs/article/download/2721/2526/7428) distinguish moisture conditioning, short immersion and vacuum impregnation of small wood specimens. The wiped oblique surface after 20 seconds in water is useful in a workshop reference, but cannot set the saturated endpoint of a painted board, tarred plank or sealed end grain.
* [Nolet and colleagues, figure 9](https://doi.org/10.1371/journal.pone.0112151.g009) show a moisture-dependent spectrum for sand. Infrared contrast cannot set visible tint on a granite flag or in a joint.
* A glaze, metal face, deposited film, individual fibre and its backing retain distinct addresses. Missing body evidence leaves the measured material terms available and carries no inferred darkening.

## Recorded controls

The four 181 by 181 sampling grids centred on (0, 0), (10435, 2911.08), (−4200, 8300) and (37000, −7500) cm gave 72,487 eligible and 58,557 unchanged body samples, with every overlying deposit excluded on the reference build. A changed town may change the counts. The test checks the identity, each rejected class and the presence of both outcomes. These are selection checks only. Matched dry and wet captures at the same camera and illumination, actual water budgets and in-game visibility must be assessed separately.
