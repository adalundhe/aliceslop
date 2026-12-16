# Hides, paper, market stock and soft furnishings

These are editable surface studies for native Saint Orra. Maya 2027 and Arnold own the originals. The stock files are reconstruction instructions. The .ma files hold assigned, editable shader networks. BLT1 is a catalogue preview. Read the detailed surface directly from the reopened Maya networks for use at 2048 samples per side or higher.

## Inventory

| Book | Existing survey gaps | Further constructions | Total |
| --- | ---: | ---: | ---: |
| Haberdashery | 7 | 9 | 16 |
| Tannery | 28 | 6 | 34 |
| Bindery | 27 | 9 | 36 |
| Market | 28 | 8 | 36 |
| Workshop | 0 | 24 | 24 |
| **Total** | **90** | **56** | **146** |

See [Workshop](Workshop.md) for the additional decorated paper, fibre composite, cane, straw, coating and abrasive studies.

The original brief had 189 textile names over seven groups. Exact first-field comparisons against 230 loom declarations covered 182. Flock wallpaper, Printed wallpaper, Embossed paper, Lincrusta, Painted floorcloth, Kamptulicon and Linoleum were the gaps. The other survey names here concern hides, paper, bookbinding and market goods. In each UTF-8 .stock file a leading + identifies a further study. Such entries carry an empty source field. Every other source matches its survey term.

## Construction and registration

Each row specifies a forming process, the final detail, bench section, chart width, height and peak relief in centimetres, feature repeats, angle in degrees, four sRGB design colours, roughness range, coat, sheen and coverage. Sizes, colours and optical values are authored working estimates. For instance the 5.6 by 4.2 cm laid sheet has two chain repeats and 39 laid ones. This gives 28 mm chain spacing and about 1.08 mm between fine impressions. The 3.1 by 3.2 cm wheat study fits eight by five main kernels before local disturbance. Its 3.88 by 6.4 mm pitch describes interval, not the true grain axes. The 2.7 by 3 cm lemon study places 22 by 25 groups of oil pits, with smaller punctures layered inside the skin.

* Broad variation comes from formation, long fibres, binder spread, pressing or growth. Distinct process graphs describe the intermediate relief. Short hair tips, follicle depressions, fibre ends, clumps, finer leaf structure or crossing threads are additional native operations. Their frequencies follow the physical chart size, bounded to keep the leading features visible at 2K. Excessively small detail remains a grouped approximation. No bitmap or learned image input supplies these scales.
* Inspect the grain at the same physical magnification across specimens. Alternate embossing cuts, wire marks, raised deposits and polishing pressures have separate effects on colour and gloss. The broad pattern, ground surface and fine texture all contribute to colour, depth and roughness. The same plugs feed the assigned Arnold surface and its parameter reading. Their correlation varies by process. Universal dirt, simulated weather, torn edges, traffic wear and random fading are excluded.
* The apple pair distinguishes a local impact specimen from a sound skin. An authored depression and discolouration affect the bruised entry alone. The two stocks have independent fields. This is a comparison of surface conditions, not a time sequence or a controlled one-variable damage test. Glossy hide, wax, oiled paper, toasted crust and compressed feedstock describe preparation.
* For repeat designs the workbench uses integral placements, even stagger cycles and separately offset mirrored pairs for irregular fields. The design includes repeated motifs and cloth crossings, so opposite edge pixels need not be identical. Inspect a three-by-three repeat on the actual material, including normal direction. Finite sections such as a seal, leaf, crease or shell have a local orientation and should be placed on a registered face. Do not tile those across a large plane.
* Adjustable coarse bends remain in the construction history. A 12 by 12 quad chart represents the outer face. Fine relief comes from the surface graph. This does not supply loose grain geometry, flying fibres, full solid baskets or individual hairs. Thin-film coverage is an approximation. Metallic reflection, spectral interference, subsurface scattering and true transmission are outside BLT1. A gilt or foil study still needs the correct engine optical response.
* The standard physical palette is stored in each component's JSON record. Width and height are connected to the chart generator, and the live bump depth supplies relief scale. Keep the stock record and scene tag synchronized. Changing a source recipe requires rebuilding the appropriate starting scene. Preserve artist changes before doing so.

## Maya workflow

Use the coordinator's serialized job slot with a separate Maya preferences directory. Work from Art/Foundry/Mercery. Set MAYAPY to the Maya 2027 interpreter. WORK, FIRST, SECOND and REOPEN should refer to fresh private directories. ORRA_FOUNDRY may override the parent containing Courses and Weaving if this directory is being staged separately.

```bash
books=(Haberdashery Tannery Bindery Market Workshop)
"$MAYAPY" -B mercery.py "$WORK" model 128 "${books[@]}"
"$MAYAPY" -B ../Weaving/roll.py "$WORK" "$FIRST" 1 "${books[@]}"
python3 -B verify.py "$FIRST" "$WORK" "${books[@]}"
mkdir -p "$REOPEN"
for book in "${books[@]}"; do cp "$WORK/$book.ma" "$REOPEN/"; done
"$MAYAPY" -B mercery.py "$REOPEN" open 128 "${books[@]}"
"$MAYAPY" -B ../Weaving/roll.py "$REOPEN" "$SECOND" 1 "${books[@]}"
python3 -B verify.py "$SECOND" "$REOPEN" "${books[@]}"
for book in "${books[@]}"; do
    cmp "$FIRST/$book.orra" "$SECOND/$book.orra"
    cmp "$FIRST/$book.json" "$SECOND/$book.json"
done
```

For a partial batch give the same book names to the verifier after the directories. The authoring command saves a .ma then clears the current scene before reopening. The second command set reopens in a separate process. It requires the real scene and never synthesizes a replacement. The negative control disconnects the reading height from a live material in an unsaved copy. The scene is discarded before the next book. Only the requested books' .ma, packed .json and .orra belong with the sources. Keep temporary .npz intermediates and preferences outside the library.

### Detailed reads

For a row in an already opened scene let N be Stock followed by its exact key. The scene contains these plugs.

| Maya plug | Meaning |
| --- | --- |
| N + Pigment.outColor | Linear RGB, same source as Arnold baseColor |
| N + Reading.output | Height, roughness, opacity in RGB order |
| N + Strike.bumpDepth | Centimetres per normalized height unit |
| N + .widthCm and N + .heightCm | Width and height of one chart |
| N + .maker | Original construction as JSON |

The .json maya object also names the surface, shape, pigment and parameters. Use Maya's MRenderUtil.sampleShadingNetwork at texel centres with camera-independent UV and filter footprint 1 divided by the final dimension. Sample in strips for memory control, retaining the whole-chart UV coordinates. Compute derivatives from the full field or overlapping strips and their real dimensions. At periodic boundaries take derivative support from the adjacent repeat. BLT1 uses the existing Weaving roll helper unchanged, including one-sided outer samples. Never enlarge a preview to claim a high-resolution extraction.

The serializer shares Weaving/check.py's UUID namespace and uses UUID5 of the book stem, slash and stable key. It writes BLT1, kind 1, dimension 128 and a 40-byte registration followed by two 65,536-byte planes per article. Plane one contains linear RGB and height. Plane two contains tangent normal XY, roughness and opacity. verify.py checks the source rows, Arnold assignment, detail graph reachability, dimensions, mean finish, registration order, unique heights, distinct relief maps, UUIDs, SHA-256 and CRCs. Per book it also rejects a truncated file, two altered payload or registration cases, reversed rows, a missing height connection and a missing mesh assignment.

## Evidence and design limits

References are published descriptions, catalogues and indexed figure or paper text I examined. Artwork and graph values are original. No reference images were imported.

* The [Canadian Conservation Institute's skin survey](https://www.canada.ca/en/conservation-institute/services/preventive-conservation/guidelines-collections/caring-leather-skin-fur.html), especially the magnified calf grain in Fig. 1, distinguishes the number, grouping and sizes of follicles. [Etherington and Roberts on morocco](https://cool.culturalheritage.org/don/dt/dt2275.html) distinguish wet boarding from simple impressed grain. The [tree calf entry](https://cool.culturalheritage.org/don/dt/dt3574.html) describes the branching pattern and limits of a printed imitation. These distinctions inform the two pore scales, cross boarding, die faces and branching stain. No chemical conservation model is implied.
* The [CCI feather account](https://www.canada.ca/en/conservation-institute/services/preventive-conservation/guidelines-collections/feathers-quills-horn-keratinous-materials.html) distinguishes connected vanes from plumulaceous material. Use separated radii and open areas in the plume and a less aligned structure in down. These describe loose stock. They do not change animal rigs.
* [Library of Congress paper observations](https://www.loc.gov/loc/lcib/9907/jeffpres.html) describe the orientation of the wires and thinner pulp above them. The [newspaper glossary](https://guides.loc.gov/noteworthy-newspaper-issues/glossary) distinguishes laid, wove and wood-pulp sheets. [Book cloth](https://cool.culturalheritage.org/don/dt/dt0414.html) describes filled, calendered and embossed coverings. [Nicholson's manual, catalogue entry](https://www.metmuseum.org/art/collection/search/892571) places edge treatment, marbling, gilding and finishing together. The combs here are graphic studies, with no simulated fluid bath.
* The [AIC adhesive survey, section on collagen](https://cool.culturalheritage.org/coolaic/sg/bpg/pcc/46_adhesives.pdf#page=109) distinguishes sturgeon isinglass from hide and bone adhesives. The [National Science and Media Museum's account](https://blog.scienceandmediamuseum.org.uk/a-brief-guide-to-photographs-on-glass/) traces albumen, wet collodion and gelatine processes. The stock represents deposited material, with no photographic likeness or developed subject.
* The [V&A history of wallpaper](https://www.vam.ac.uk/articles/a-brief-history-of-wallpaper) describes coloured wool flock, block printing and imitation finishes. [Lincrusta's history](https://lincrusta.com/about-us) dates the material to 1877. [Andrews, Cambridge thesis, p. 35](https://www.arct.cam.ac.uk/system/files/documents/wdandrewsphd-thesis-2017.pdf#page=35) describes the raised sheet and later cotton-pulp relief. The [Chiswick history of linoleum](https://brentfordandchiswicklhs.org.uk/local-history/industries-and-crafts/linoleum-a-chiswick-invention/) distinguishes resilient cement and the earlier floor coverings. The floor and wall patterns were designed here.
* [X-ray study of wheat morphology](https://pmc.ncbi.nlm.nih.gov/articles/PMC6668075/) describes the deep crease as a cross-sectional feature. [Citrus microscopy, Fig. 2](https://pmc.ncbi.nlm.nih.gov/articles/PMC7221518/) illustrates secretory cavities and concentric surrounding tissue. The apparent central cut and visible dimples are surface interpretations. The [Museum of English Rural Life basket collection](https://merl.reading.ac.uk/explore/online-exhibitions/stakeholders-baskets/) records the nineteenth-century fruit pottle and several willow techniques, with modern reconstructions among its examples.
* Maya's [placement node](https://help.autodesk.com/cloudhelp/2024/ENU/Maya-Tech-Docs/Nodes/place2dTexture.html) and [ramp types](https://help.autodesk.com/cloudhelp/2023/ENU/Maya-Tech-Docs/Nodes/ramp.html) inform the offset, mirror, stagger, and radial tools. See the actual Maya version in the reopened record.

Check first use in the native scene separately from library registration. Compare grazing light, normal incidence, intended physical size and a moving approach in both live play and recordings. Look for repeating seams, switched normals, excessive polish, unresolved fibre detail and inappropriate placement. The source and package checks alone cannot establish image quality, surface binding or frame rate.
