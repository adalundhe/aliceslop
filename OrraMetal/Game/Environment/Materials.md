# Built materials and loose deposits

Physical state belongs to the contact and flow systems. A material is a
typed resource. A placement gives it an owner, an axis, an as-laid thickness
and a service history. A joint may have different matter from its neighbour.
Loose material above it has a separate identity and mass. No temperature,
water charge, forced moisture or extra puddle is authored here.

## How to read the profiles

`Resources/Fabric.json` covers the first thirty-two stock and deposit records.
`BuildingSkin.hpp` resolves an immutable Section on the pavement. Integrate
over the measured receiver footprint. Multiply thickness by dry bulk
density and exposed area to obtain an initial loose mass in kg, once at first
registration. Do not grant the original mass again on sampling or reloading.
No elapsed play time is assigned to mobile debris on the first visit.
The age of the solid is an authored prior in seconds. A nominal thickness
is stock data, not blanket permission to create a deposit on another object.

| Input | Meaning |
| --- | --- |
| substance | Existing Matter family for contact. The specific layer retains its own UUID even where the collision parent is limestone. |
| stockId | Checked position of this plate within the pack. Identity and saved state use the UUID. |
| groupId | 1 quarried, 2 fired, 3 timber, 4 granular, 5 surface crust, 6 organic, 7 mortar, 8 bound or oily, 9 metal. |
| connectedFraction and capillaryFraction | Volume fractions of total bulk. Capillary storage is part of connected storage. Both exclude the visible joint void. |
| sorptivityKgM2RootS and conductivityMps | Initial water uptake coefficient in kg per square metre per square root second and saturated hydraulic conductivity in m/s. True zero on sealed surfaces. |
| advancingDeg and recedingDeg | Proposed water contact angles in degrees. Other liquids require their own contact law. |
| manningN | Effective flow roughness in seconds per cube root metre. |
| roughness and roughnessM | Dry optical microfacet parameter and separate effective unresolved physical roughness height in m. |
| retainedMm | Unresolved surface detention in mm. Any storage due to explicit grade, missing corners and fractures is paid separately by volume. |
| compliancePerPa | Small-strain normal compliance proxy in reciprocal pascals. It does not describe bending of a woven panel. |
| durabilityJm2 | Provisional specific work per area of finish removed. Independent from compression and bending strengths in Pa. |
| dryDensityKgM3, grainDensityKgM3 and grainDiameterM | Dry bulk density, effective grain density, nominal particle diameter. A metal plate with zero mobile particles has no characteristic released grain. |
| erosionThresholdPa, depositThresholdPa and erodibilityKgM2SPa | Optional loose-material response. Zero erodibility is immobile for this mechanism. Do not detach the whole structural stone as silt. |

The `tested` bit field identifies direct numbers from an analogous modern
product, never from gameplay footage. The low four bits correspond to
density, open porosity, flexural and compressive strengths respectively.
All other values are provisional choices for simulation. In particular the
analogue tests do not measure a specific street's capillary rate, historic
weathering, erosion or local contact angles. The capillary capacity estimates
for Yorkshire paving and Pennant use the reported water uptake by mass times
dry density divided by 1,000 kg/m³. This is a proxy for available volume.
The measured entries are reference values before per-feature variation.

* [De Lank Quarry](https://www.delankquarry.co.uk/technical) gives Cornish granite density, porosity and bending and compression reference values.
* [Grey Yorkstone product entry](https://www.externalworksindex.co.uk/Docs/1737993753924/preview/Classic-Blue-Buff-Yorkstone-Paving-Product-Data-Sheet.pdf#page=1) gives the mean mechanical results used here.
* [Tradstocks Scottish whinstone, page 4](https://static1.squarespace.com/static/5603a4afe4b0966953225b58/t/678be8f5bddb65782c22024a/1737222400928/Tradstocks%2BScottish%2BWhinstone%2BEPD.pdf#page=4) gives the dolerite data.
* [Pennant sandstone](https://www.stoneworld.co.uk/wp-content/uploads/2021/06/TECHNICAL-DATA-SHEET-Tevershall-Pennant-Stone-1.pdf#page=1) gives the pre-weathering flexure and density.
* [Road wash-off experiments](https://pubmed.ncbi.nlm.nih.gov/36450683/) motivate separating grain size and grading from the remaining mass. The coefficients in this collection have not been fitted to those experiments.
* [Charterhouse Square](https://historicengland.org.uk/listing/the-list/list-entry/1393770) and [period accounts of London pavement changes](https://victorianlondon.org/transport/typesofpavement.htm) inform the distinction between roadway, channel, granite kerb, relaid setts, timber blocks and flags. District choices and combinations are original.

## Limits and controls

`Paviors.hpp` has a half-metre index. It emits many small CCW faces in
local centimetres inside each such square and stitches the surveyed
boundaries between them. `bed` queries the actual triangles in signed world
centimetres. The analytic cutting function supplies the vertices. Between
vertices it can differ, especially at a crack, so contact uses interpolation.
The paired tests keep all three Metal arithmetic modes including a
far-offset half-tick and one-sided probes. `PaviorTest` uses a separated
lattice of more than two million samples for identity and variation. Its
coarsely rounded physical tuples exclude IDs. Neither count is proof that
a player can distinguish materials, or that these samples are occupied,
exposed roads. The full sample includes ground underneath buildings.

This first integration provides the common profiles and geometric query.
The displayed surface, support changes, mobile water, wear, deposition and
hysteresis require separate consumer and gameplay verification. Preserve
existing character materials and the raw paving datum until the new
contacts are verified. Further textile and timber constitutive data use
independent resources linked by material UUID.

## Material and surface measurements for the engine trial

Use [EngineTrials](../EngineTrials.md) to repeat the kerb workload. Report the
simulation, pack, prior copy, Metal draw and display intervals separately.
A sheltered or dry control needs its own rain history and the same camera.
For each submitted picture keep the signed origin, revision, address range
and amount of data valid on this draw and on the preceding draw.

The Quay order-eight case in Physics' Paving44 study has 14,101 active
parents and 902,464 physical sites. The page is 1,853,602 float4 words
including the header and directory. A full pack writes 29,657,632 bytes.
With the same extent in the previous submission a separate history copy
moves another 29,657,632 bytes. These are payloads. A hot page can skip
the pack. Allocation rounds up to 16,384 words and a page can retain a
larger previous capacity. The isolated median copy of 0.451 ms in the
Paving49 trial gives no timing for an in-flight page, GPU completion or
presentation. The previous page is identified by actual submission even
when the camera changes parcels. A cut starts both samples from the new
surface. Check a changed origin, a changed domain size, a repeated draw
and a cut before reducing transfers in [Render.inl](../Physics/Render.inl).

Preserve the actual exposed triangle in [Paviors](Paviors.hpp) when
comparing a simpler bed. In the early private Kerb trial Physics sampled
a patch between x 10,383 and 10,440 cm. An analytic estimate counted
41,974 wet samples and the triangle bed counted 957. Only 603 coincided.
Depth is head minus the interpolated bed. Applying a second statistical
distribution of the same relief in the appearance pass moves the edge.
Check both wet and dry pixels at joints and account for all volume,
including water that entered the material.

For a shop detail control the Tea board from the editable Maya trial
measured 104 by 50 cm, 31 solids and 2,388 triangles. Its 4,096 by 2,048
sample chart uses 8,388,608 addresses. The seven bytes of colour, height,
roughness and coverage per address in the uncompressed print are 56 MiB
before levels of detail. Metal masks and the separate casting surface cost
extra. This is an authoring measurement. Report the actual number of
resident charts, their mip levels, upload costs, coverage across a street
turn and any lost legibility at the same camera. Keep the building,
tenant and exposure address fixed when testing resolution changes.

## Directional heat and water transport

A stock entry, its coating, a second material in contact and the state
of the particular object answer different questions. A dry tile owns an
intrinsic permeability. A liquid supplies viscosity, density and surface
tension. The pressure gradient, wetting branch and amount already taken
up belong to this contact. A sealed topcoat and a wet stone beneath it
keep separate layer IDs, thicknesses and charges.

[LayerTransport.json](../Resources/LayerTransport.json) extends the first
32 construction materials without changing the hot layer or the original
Fabric records. [MaterialTransport.hpp](MaterialTransport.hpp) resolves
a placed layer by its material UUID. It checks the matching parent and
passes through the owner, actual in-plane axis and material identity.
The extension has its own calibration UUID. A missing record or mismatched
owner does not borrow the nearest stock or an entry at the same ordinal.
The query makes no allocation and does not change stored liquid or heat.

| Quantity available on a layer | Definition and scope |
| --- | --- |
| `permeabilityM2` | Intrinsic principal values along the local axis, across it and through the layer, m². The authored gains multiply the intrinsic value recovered from the placed reference hydraulic conductivity. |
| `roughnessM` | Two directional amplitudes in m. Project the variance and then take its square root. These effective heights exclude resolved channel geometry. |
| `volumetricHeatJm3K` | Specific heat of the dry material multiplied by its placed dry bulk density. Multiply by physical thickness for J/(m² K). Liquid, gas and latent heat belong to their respective stores. |
| `thermalWmK` | Three independent principal dry thermal conductivities, W/(m K). A contact resistance or an air gap between parts is a separate interface. |
| `sorptionKgKg(rh)` | Equilibrium moisture in kilograms per kilogram of dry solid at 30, 50, 65, 80, 90 and 95 percent RH. Pass RH as a fraction. Within that interval intermediate values are piecewise linear. The curve never creates a second pore reservoir. |
| `vapourKgMsPa(T,P)` | Directional water vapour permeability in kg/(m s Pa) at absolute temperature in K and total gas pressure in Pa. Apply a vapour **partial** pressure gradient to this result. Divide by physical thickness for a face permeance. |
| `evidence` | Bit 1 designates a masonry analogue for dry specific heat, thermal conductivity and vapour resistance. Bit 2 designates the generic wood sorption analogue. All other new inputs, including principal gains and grain orientation assumptions, are provisional. A derived quantity also depends on its inputs. |

Use `inPlane(axis,direction)` for the scalar projection on a face.
Use `transform(axis,gradient)` for the vector response before applying
the sign of the transport law. The second preserves transverse flux
under an oblique gradient. Reversing a grain axis alone leaves these
symmetric tensors unchanged. End-grain paving uses its own through value.
A coating and a backing in series require their actual path lengths.
Liquid viscosity is a property of the current fluid. Converting a dry
material property to a speed requires the liquid and a driving gradient.

Zero and absence have different meanings. Cast iron supplies explicit
zero bulk sorption and zero permeation in this intact model. Its exposed
surface can still carry liquid. A broken seam is separate geometry.
Wheel grease has no registered vapour or sorption curve. No value is
returned for an unmeasured curve, or for a porous stock outside the
measured or proposed interval. Ice, direct immersion and hysteresis
require the phase and history owners.

### Sources and limits of the extension

* [USGS Appendix G, equation G-1](https://pubs.usgs.gov/of/1993/0085/report.pdf#page=83) relates hydraulic conductivity and intrinsic permeability. The conversion uses fixed reference water at approximately 20 °C with 998.2 kg/m³, 0.001002 Pa s and 9.80665 m/s². These are reference choices for inversion. The active fluid retains its own measured or evaluated state.
* [Fraunhofer IBP, WUFI help, water vapour diffusion resistance](https://www.wufi.de/download/WUFI41_help_e.pdf#page=50) supplies the dependency of still-air permeability on pressure and temperature. The stored ratio is the fraction of the still-air coefficient admitted by the matrix.
* [DTU, DELPHIN simulation properties, Table 1](https://backend.orbit.dtu.dk/ws/portalfiles/portal/142728471/Manuscript_revised1.pdf#page=9) provides the dry heat, conductivity and vapour factors used for the RedKiln and LimePoint analogues. Their local density still comes from Fabric.
* [USDA Forest Products Laboratory, Wood Handbook, Table 4–2](https://research.fs.usda.gov/download/treesearch/37428.pdf#page=4) supplies six humidity ordinates at 21.1 °C for untreated wood. The table is based mainly on spruce and an intermediate moisture path. It is a reference for oak, pine and end-grain blocks here. It cannot distinguish sorption and desorption in an individual piece. The tar-treated block has a separate provisional curve.

[MaterialTransportTest](../tests/MaterialTransportTest.cpp) checks the
registered axes, placed roughness changes, reversible turns, rejected
inputs, signed locations, closed and unknown responses. Test pass counts
describe the material queries only. The study of wet joints uses the
actual receiver with the simulation's water budget. Visual results require
the placed surface and corresponding native film.
