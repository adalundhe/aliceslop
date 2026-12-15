# Slated roofs over the naves

## Confirmed failure

Two coincident quadrilaterals shared all four corners, but each was split on the opposite diagonal. Looking up through the eaves could reveal either side. Lighting isolated the failure on build 3bf53b4d at 3840 × 2160. In [the material pass](../Saved/OrraMetal/Lighting/L06h-Materials/) pixel (2150, 225) switched from wood to slate on frames 1, 3 and 7 of nine. [Depth](../Saved/OrraMetal/Lighting/L06h-Depth/) stayed at 189 in each byte. The controls with culling enabled and disabled matched. An independent intersection at (1303.25, 2844.92, 1367.31) hit both faces at 3759.219 cm. Triangle hashes alone can miss this overlap.

## Construction

[Cadw on traditional roof edges](https://cadw.gov.wales/roofs) distinguishes an open eave with exposed rafter ends from one closed by a horizontal soffit and a vertical fascia. It describes timber bargeboards on nineteenth-century gables. A single roof type will not fit every district. An open timber nave requires a ceiling lining. A solid house with a closed attic has different visible surfaces. The solution applies to the boarded pitches on both slopes of the nave, including the distant choir.

[BoardedNave](Resources/Roof.json) supplies a 22 cm vertical section representing the roof assembly. The slate top and its weather plane are unchanged. The lining is below it and has its own downward normal. A vertical timber fascia closes the lower edge. Each verge continues to the bottom of the lining, where the brick gable begins. Soffits run back 170 cm along the eaves and 90 or 120 cm on the two projecting ends to meet the existing walls. These are authored offsets derived from the building, with no claim about the thickness of a single slate. They have no new collisions or supports. The ridge joins share vertices geometrically, with no opposed internal caps.

[Section test](tests/MewsTest.cpp) uses both roof slopes at two levels of detail in Bell Street and the remote choir, checks the gable and the underside of each return, and verifies rain exclusion on the original outer plane only. Existing tests check the open courts and a closed neighbouring terrace.

## Period evidence

R. Scott Burn's 1877 [Building Construction, Vol. I, pp. 186–188, Figs. 427–429](https://upload.wikimedia.org/wikipedia/commons/d/d9/Building_construction%2C_showing_the_employment_of_timber%2C_lead%2C_and_iron_work%2C_in_the_practical_construction_of_buildings_%28IA_buildingconstruc00burnrich%29.pdf#page=192) distinguishes slates on boards from slates on battens. The text gives battens 2–3 inches wide and ¾ inch thick, or 50.8–76.2 × 19.05 mm. The tilting piece at the eaves is 6 inches wide and tapers from 1½ inches at the lower edge to ¾ inch at the upper one, or 152.4 mm wide with a taper from 38.1 to 19.05 mm. These are component dimensions from a period manual. They do not specify a complete chapel section. The geometric solution approximates the visible mass and leaves boards, laps and drainage detail for a separate pass.

[Notes on Building Construction, Part I, pp. 175–176, Fig. 352](https://upload.wikimedia.org/wikipedia/commons/b/b1/Notes_on_building_construction_arranged_to_meet_the_requirements_of_the_syllabus_of_the_Board_of_Education%2C_South_Kensington_%28IA_gri_33125000090916%29.pdf#page=199) describes extending rafters beyond the plate and attaching the gutter, with support for boarding under the covering. This scan is the 1904 edition of a manual first printed in 1875. It is supplementary evidence for the assembly, with no assumption that the figure is unchanged from the first edition.

Project rules carried forward. Root AGENTS.md `011c49279ecf`, OrraMetal/AGENTS.md `ff1d1f600e1b`, IdTech.md `ffdf6c03055b`, movement and anatomy references reviewed. Preserve single-owner contact and weather data. Keep geometry static and built by parcel, with ordered publication after worker completion. No global tick, dynamic roof entities or effect nodes. Lightweight interactive components continue to communicate via immutable typed effects outside the static mesh generator.
