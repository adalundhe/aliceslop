# Raised lettering on a surveyed blank

## Ownership and contact

The board system owns its complete registered assembly. Its recover function counts child transforms, so attaching extra copies beneath that group invalidates the registration. The separate relief assembly is a sibling in Maya. A direct board world-matrix connection to its offset-parent matrix keeps the sign-local coordinates coincident. This is an authoring relationship. No gameplay actor, update, time source, renderer or physics handle is added here.

The earlier metal exercise made closed solids with a flat back at Z=0. Overlaying the same solid on a blank leaves a coplanar pair, while moving the type forward leaves a visible cavity with no fixing. This helper resolves both cases from the actual plate. X and Y are in the sign plane, with positive Z toward the reader. Board front faces are at Z=0. The lettering finish modifies normals rather than moving the board geometry, so the bump height must not be counted again as physical displacement.

* Valid mounting substrates come from the board's registered media and material. Timber accepts applied type on the six marked fascia and yard patterns. A cast plate carries a shallow integral root. A small point can bed directly into painted wood. A narrow letter can have a square lug or pair of lugs. Larger cut or cast letters on wood use opposing shouldered pins with a real air gap. There is no invisible plate behind the word.
* Resolve the ink union first. Each connected metal island has its own closed back and bevelled face. A support candidate is the midpoint of a filled interval of a horizontal or vertical section. Clearance is then evaluated in every direction against the original perimeter and all counters. A central stem cannot extend across a void in a B or 8. Opposing supports are separated, with a third on some broad forms.
* Build the actual front boundary from the blank's Z=0 mesh faces, cancelling shared triangulation edges. Its boundary includes the eased join and torn edge profile of each individual plank. Reject displaced or missing blanks. Reject pegs, registration outside the clear rectangle, or metal interfering with an existing fixture. Embed depths stop at 29% of a timber blank, ahead of the concealed joint section beginning near 33.8% and the rear auger ends near 43% of thickness.
* Pin radius is bounded by both the available letter web and timber margin. The shoulder has 1.48 times the pin radius. The shoulder physically enters the back of the letter. Each support is a single closed polygonal solid. Flush and integral seats are separate overlapping closed solids with an embedded root up to .029 cm. Their contact is not a Boolean cut into the registered board. There is no exposed bore after removal, no damage simulation and no additional collision.
* Automatic spacing prioritises a compact seat and a visible air gap only where support is real. Setting a positive requested gap rejects unsupported dots. Setting zero requests a flush applied fit. Setting gap=None allows local choices.

## Use

The caller supplies the recovered plate, the actual Face from the Maya outlines, and the board system's existing model module with Maya bound. Include the frozen Signwriter and Mount103 on the authoring path.

```python
import mount, mount_maya
work = mount.make(plate, face, medium="cut", depth=.60, bevel=.045, gap=None)
mount.verify(plate, face, work)
board = "Board_" + plate["id"]
root = mount_maya.author(board, plate, work, model)
# Save and open the same Maya scene, then recover the unchanged plate.
actual = mount_maya.recover(board, root, work)
mount.verify(plate, face, actual)
```

The returned work dictionary carries a deterministic drawing key, board reference, parts, and seat records with the actual support, penetration, gap and counter counts. It contains no scene placement. A caller can send the initial result straight to its geometry author or use the optional Maya bridge. Do not additionally call extrude for the same copy. The helper already uses the common signwriter's metal cutter. The optional bridge uses the board mapper and named Arnold stocks on all returns, side faces, fronts and supports. If a second inscription is required on the same board, supply a unique label to author. The caller remains responsible for avoiding overlapping separate inscriptions.

## Evidence and scale

[Historic England's Lowestoft High Street report](https://historicengland.org.uk/research/results/reports/8427/TheShopfrontsofLowestoftHighStreetSuffolk_ResearchandInvestigation#page=12) documents shadow lettering, gilded work and the alternative of timber or metal applied characters. It distinguishes late Victorian signs from later gilded incised and interwar treatments. The [historic shopfront survey](https://historicengland.org.uk/education/training-skills/training/webinars/recordings/webinar-on-talking-shop-an-introduction-to-historic-shopfronts/) supports the variety of fascia and glazing uses. These accounts justify selective applied metal on an otherwise varied street. They do not establish the mounting dimensions of any particular Victorian example.

The current British trade [bronze-letter shop](https://www.metalletters.co.uk/bronze-letters/) specifies 3 and 6 mm sheet and separate cast depths with rod fixings. [Applelec's illustrated trade brochure](https://www.applelec.co.uk/assets/products_documents/6/Applelec_Flat_Cut_Metal_Letter_Brochure_12052017.pdf#page=2) distinguishes applied studs, brass locators and directly bonded small work, with marked mounting positions. These contemporary analogues establish plausible orders of magnitude and a difference in fitting type. The square lug, shoulder shape and placement rules are original artwork. None of the above is a recovered historical fixing specification or an installation/load calculation.

## Proof boundary

Run `python3 -B seat_proof.py ../Writing ../Boards` to inspect the current input patterns. No Maya or renderer is loaded. The light check passed ten board designs, two seeds and fifteen damaged, incompatible or misplaced inputs. The Arcade case at seed −918 uses 20 cm Egyptian R8 on a 29 cm span. Two independent letters carry four shouldered studs over two separate planks. Each stud enters 1.276 cm of a 4.4 cm blank. The unsupported distance is .32 cm and the face stands .92 cm above Z=0. The example has 976 letter triangles and 560 fixing triangles. The same test rejects a point centred in the open seam, a raised dot with no safe lug and a missing leg. The registered TeaBoard, glazing and thin tag controls remain untouched.

This is near-view model geometry. The above count is a cost for the authoring example only. No GPU timing or street residency is implied. Actual Maya reopen, map assignment and lit view still require the coordinator's serial run.

The board solver's solid check is also applied to the actual letter and fixing meshes. At the rear serif of the R a first cap diagonal made one triangle with doubled area 1.04 × 10⁻⁹ cm². The internal diagonal now turns across the neighbouring triangle, retaining all points and requiring positive oriented area in double and float32 before accepting the replacement. The proof repeats the real backing, cut contours and four fixings at float32 position precision. This is a storage check and cannot reproduce a Maya session.

For a separate coordinator-run scene use `mayapy -B seat_maya.py /path/to/Signwriter /path/to/Boards /new/private/Seat.ma` from this directory. The scene uses a translated, rotated board. It saves, reopens and checks the letter positions, topology, UVs and Arnold stock assignments against that board. Three destructive controls run only on the reopened in-memory copy. [Autodesk's Maya 2027 MFnMesh reference](https://help.autodesk.com/cloudhelp/2027/ENU/MAYA-API-REF/py_ref/class_open_maya_1_1_m_fn_mesh.html) documents assigned UV arrays and shader slots. The [offset parent matrix guide](https://help.autodesk.com/cloudhelp/2026/ENU/Maya-Basics/files/GUID-8AE22982-B840-4E7B-A098-B4D15D01CCE4.htm) describes the hierarchy relationship used for the separate assembly.

