# Saint Orra · The Drowned Opera

Nell told the coroner she heard nothing. Her teacher asked her to play the sound on his piano.

## Play Saint Orra on Metal

Open [Play Saint Orra Metal.command](Play%20Saint%20Orra%20Metal.command) on an Apple silicon Mac with Xcode and the Metal compiler installed. This launches the native engine. On a fresh checkout, run `git lfs install --local` and `git lfs pull` in the project first to restore the character data and the binary Maya scenes.

| Input | Standing | Crouched |
| --- | --- | --- |
| WASD | Walk | Creep |
| Hold Shift while moving | Run | Run low, with the chest rising as speed builds |
| Release Shift while moving | Return to a walk | Settle into the deeper crouch |
| X | Hold to crouch | Release to rise when there is clearance |
| G | Tap to dash forward from rest or while moving | Rise before dashing |
| Space | Jump | Rise before jumping |

G works independently of Shift. The dash needs footing, room ahead and available effort. Drag to orbit the camera, scroll to zoom and press Escape to close. See [movement and reference notes](Nell-Movement.md) and [native engine checks](OrraMetal/GOAL.md). The controls below belong to the earlier Unreal project.

![Bell Street in the Unreal build](Previews/BellStreet.png)

## Rehearsal yard · Unreal

**West arcade** · [Play Fanlight on Mac](Play%20Nell%20Fanlight.command) · [Watch the shot](Previews/Nell-Fanlight.mp4) · [Inspect the Lumen captures](Previews/Nell-Fanlight-Lumen.html) · [Lens and weather controls](Art/Anatomy/Nell-Fanlight.md)

[Play on Mac](Play%20Nell%20Yard.command) · [Project rules](AGENTS.md) · [Movement checklist and evidence](Nell-Movement.md) · [Course controls](Art/Anatomy/Yard.md) · [Arcade walk](Previews/Nell-Yard-Arcade.mp4)

Use **3–9** to start at the arcade, running lane, open floor, low rail, balcony, ladder or upper gap. Each key resets the Yard and leaves you in control. Hold **X** to jog, **Shift** to sprint, **Alt** to keep your facing or **Z** to crouch.

[Watch Nell listen, move and recover](Previews/Nell-Yard-Performance.mp4) · [Glove and finger motion](Previews/Nell-Yard-Hands.mp4) · [Four approaches to the rail](Previews/Nell-Yard-Context.mp4) · [Rig, sources and measurements](Art/Anatomy/YardPerformance.md)

Walk straight ahead to the vault and high ledge, turn left for the ladder and gap, or turn right for the practice ring. Press **H** for controls and **B** to inspect the joints under the costume. The [editable Blender pose study](Art/Nell-Yard.blend) uses the gameplay figure. The yard reads the Listening and Turn poses, face and hand deformations, neck weights and hair curves exported from Blender. The current Yard keeps all 94,570 curves active across camera distances.

[Idle](Previews/Nell-Yard-Listening.mp4) · [Walk and stop](Previews/Nell-Yard-Walk.mp4) · [Full shoulder turn](Previews/Nell-Yard-Strands.mp4)

Compare Blender on the left with Unreal on the right in [Listening](Previews/Nell-Listening-Comparison.mp4), [Turn](Previews/Nell-Strands-Comparison.mp4), [Glove](Previews/Nell-Glove-Comparison.mp4) and [Window](Previews/Nell-Window-Comparison.mp4). The full turn continues after the Blender close-up ends.

## Nell in the current build

**Skin in motion** · [Revised Window shot](Previews/Nell-Night-Window.mp4) · [Before and after in motion](Previews/Nell-Night-Skin.mp4) · [Same lighting and resolution](Previews/Nell-Night-Skin.png) · [Complexion controls](Art/Nell-Night.md#complexion)

**Window light** · [Compare the lighting](Previews/Nell-Night-Light.png) · [Full portrait](Previews/Nell-Night-Window.png) · [Face in motion](Previews/Nell-Night-Window.mp4) · [Tied hair in motion](Previews/Nell-Night-Strands.mp4) · [Individual strands](Previews/Nell-Night-Strands.png) · [Lighting setup](Art/Nell-Night.md) · [Hair controls and references](Art/Anatomy/Hair.md)

The [Listening](Art/Nell-Night-Listening.blend) and [Turn](Art/Nell-Night-Turn.blend) scenes contain the full strand groom. The earlier performance studies below use the previous lighting in their videos.

**Nell hears a footstep** · [Full-body idle](Previews/Nell-Night-Listening.mp4) · [Hair close-up](Previews/Nell-Night-Hair-Close.mp4) · [Hair comparison](Previews/Nell-Night-Hair.mp4) · [Eye and head timing](Previews/Nell-Night-Listening.png) · [Rear and side views](Previews/Nell-Night-Silhouette.png) · [Open in Blender](Open%20Nell%20Listening.command) · [Reference analysis](Art/Anatomy/Idle.md)

**Lip study** · [Speech in close-up](Previews/Nell-Night-Lips.mp4) · [Two angles](Previews/Nell-Night-Lips.png) · [Earlier and revised](Previews/Nell-Night-Lip-Fit.png) · [Anatomy and controls](Art/Anatomy/Lips.md)

**Nell on watch** · [12-second close-up](Previews/Nell-Night-Watch.mp4) · [Resting face comparison](Previews/Nell-Night-Intent.png) · [Three moments](Previews/Nell-Night-Attention.png) · [Direct another take on macOS](Open%20Nell%20Watch.command) · [How to control her attention](Art/Nell-Night.md)

**Night · Blender character study** · [Dialogue](Previews/Nell-Night.mp4) · [Portrait](Previews/Nell-Night.png) · [Expression comparison](Previews/Nell-Night-Expression.png) · [Lip and dust comparison](Previews/Nell-Night-Specks.png)

**Nell’s hands** · [Seven-second gesture study](Previews/Nell-Night-Glove.mp4) · [Nails and cuff fit](Previews/Nell-Night-Joints.png) · [Open](Previews/Nell-Night-Spread.png) · [Closed fist](Previews/Nell-Night-Bent.png) · [Two fingers free](Previews/Nell-Night-Independent.png) · [Open the take on macOS](Open%20Nell%20Hand.command) · [Pose the fingers](Art/Anatomy/Hands.md)

[Spine in two views](Previews/Nell-Night-Spine.mp4) · [Standing recovery](Previews/Nell-Night-Standing.mp4) · [Looping idle](Previews/Nell-Night-Idle.mp4)

[Open the unkeyed rig on macOS](Open%20Nell%20Rig.command) · [Controls, scenes, and tests](Art/Nell-Night.md) · [Anatomy and reference library](Art/Anatomy/README.md)

The Night studies use Blender. Listening, the lip close-up and the hand study show the latest revisions to those features. The older films preserve earlier performances. The [transfer notes](Art/Anatomy/YardPerformance.md) describe what the game samples directly and what it reconstructs at runtime.

**Quiet · earlier station take** · [Dialogue](Previews/Nell-Quiet.mp4) · [Waist-up motion and skin deformation](Previews/Nell-Quiet-Motion.mp4) · [Arc and Quiet side by side](Previews/Nell-Quiet-Comparison.mp4) · [Expression close-ups](Previews/Nell-Quiet-Comparison.png) · [Eye reflections](Previews/Nell-Quiet-Gaze.png)

[Unkeyed Quiet rig](Art/Nell-Quiet-Live.blend) · [Editable dialogue](Art/Nell-Quiet.blend) · [Portrait](Previews/Nell-Quiet-Portrait.png) · [Reference study, posing, physics and checks](Art/Nell-Quiet.md)

**Earlier stages** · [Arc and Detail compared](Previews/Nell-Arc-Comparison.mp4) · [Neck and shoulder profile](Previews/Nell-Arc-Profile.mp4) · [Detail dialogue](Previews/Nell-Detail.mp4) · [Earlier and revised, left to right](Previews/Nell-Detail-Comparison.mp4) · [Matched close-ups](Previews/Nell-Detail-Comparison.png) · [Watch the skin grid](Previews/Nell-Grid.mp4)

[Earlier Detail rig](Art/Nell-Detail-Live.blend) · [Editable scene](Art/Nell-Detail.blend) · [Dialogue research, controls and checks](Art/Nell-Detail.md)

**Nell’s gaze and posture in Blender** · [Watch the revised take](Previews/Nell-Admission.mp4) · [Compare both takes, revised on the right](Previews/Nell-Admission-Comparison.mp4) · [Eyes at half speed](Previews/Nell-Eyeline.mp4) · [Rig and study notes](Art/Nell-Live.md)

[Earlier unkeyed rig](Art/Nell-Live.blend) · [Earlier editable scene](Art/Nell-Admission.blend) · [Three poses with one target](Previews/Nell-Control-Focus.png) · [Posture through the hips](Previews/Nell-Control-Pose.png) · [Clay comparison](Previews/Nell-Oval.png)

**Earlier inquest study** · [Watch Nell speak under the station roof](Previews/Nell-Inquest.mp4) · [Full-size still](Previews/Nell-Inquest.png) · [Edit the shot in Blender](Art/Nell-Inquest.blend) · [Facial animation notes and checks](Art/Nell-Performance.md)

The eight-second dialogue study uses a temporary synthetic voice. [Compare the teeth at half speed](Previews/Nell-Teeth.mp4) in the original studio take, with the earlier rig on the left. The [silent performance](Previews/Nell-Acting.mp4) uses the [body and face rig](Art/Nell-Rig.blend). The [Unreal facial study](Previews/Nell-Expression.mp4) shows the live game controls separately.

[Arm proportions in clay](Previews/Nell-Arms-Front.png) · [Second angle](Previews/Nell-Arms.png) · [Compare walks](Previews/Nell-Walk-Comparison.mp4) · [Bell Street mantle](Previews/Nell-Climb.mp4) · [Both angles at one-third speed](Previews/Nell-Climb-Slow.mp4)

[Walk, stop and turn in Unreal](Previews/Nell-Walk.mp4) · [Both stops at one-third speed](Previews/Nell-Footwork.mp4) · [Earlier and revised idle](Previews/Nell-Idle-Comparison.mp4) · [Human movement studies](Art/Movement-Studies.md)

[Pose comparison](Previews/Nell-Pose.png) · [Pose from the side](Previews/Nell-Pose-Turn.png) · [Head and spine measurements](Art/Character-Studies.md#check-the-turn-in-the-actual-pose)

[Through the hips](Previews/Nell-Hip.png) · [Front](Previews/Nell-Hip-Front.png) · [Front clay](Previews/Nell-Hip-Front-Clay.png) · [Bodice comparison](Previews/Nell-Fit.png) · [Turned comparison](Previews/Nell-Fit-Turn.png)

[Waist portrait](Previews/Nell-Waist.png) · [Front of bodice](Previews/Nell-Waist-Front.png) · [Turned view](Previews/Nell-Waist-Turn.png) · [Matching clay](Previews/Nell-Waist-Clay.png) · [Five cameras in Blender](Art/Nell-Waist.blend)

[Character handbook](Art/Character-Studies.md) · [Camera orbit](Previews/Nell-Orbit.mp4) · [Shoulder study](Previews/Nell-Shoulders.usdz)

[Full-length render](Previews/Nell-Figure.png) · [Three-quarter view](Previews/Nell-Turn.png) · [Rear view](Previews/Nell-Rear.png) · [Anatomy and measurements](Art/Anatomy/README.md) · [Visual references](Art/Nell-References.md) · [Concept art](Art/Concepts/Nell-Full-Length.png)

[Profile with shoulders](Previews/Nell-Sculpt-Shoulder.png) · [Rear three-quarter clay](Previews/Nell-Sculpt-Collar.png) · [Neutral front](Previews/Nell-Sculpt-Front.png) · [Level portrait](Previews/Nell-Level.png) · [Level clay](Previews/Nell-Front.png) · [Matched clay portrait](Previews/Nell-Matched.png) · [Studio portrait](Previews/Nell-Studio-Portrait.png) · [Skin detail](Previews/Nell-Skin-Detail.png)

The [16-second Unreal study](Previews/Nell.mp4) starts with eight seconds on a stationary camera. Watch the inhale lift her collar after her ribs expand. The next shot moves around the whole figure. The last follows a sprint, guard and dodge in the station. All three use the playable mesh, fixed-step inputs and in-game sound. The two Bell Street shots add lights. The earlier ensemble films and lineup sheets show the previous Nell.

[Unreal portrait](Previews/Nell-Portrait.png) · [Second angle](Previews/Nell-ThreeQuarter.png) · [Standing in Bell Street](Previews/Nell-Full.png)

To judge how the skull meets the neck, select the [neutral bust with collar and shoulders](Previews/Nell-Bust.usdz) in Finder and press Space to rotate it. The [head alone](Previews/Nell-Head.usdz) is available in her idle pose. The [clay study](Art/Nell-Clay.blend) uses the same posed geometry, with a single material and the hair, lashes and head ornaments hidden. In Blender, frames 1 through 7 switch between the oblique, front, profile, bodice, standing, nape and matched portrait cameras. The [earlier likeness comparison](output/pdf/Nell-Likeness.pdf) documents the preceding sculpt.

The [full-length Blender scene](Art/Nell-Figure.blend) opens on the first of three angles. The [studio file](Art/Nell.blend) includes the portrait cameras. Frame 6 aligns the camera with both eyes for comparison with frame 2 of the clay study. These are frozen poses from the Unreal full-length shot, with packed textures and separate Cycles lighting. [Cast source](Art/cast.blend) contains the rest meshes. The Unreal module supplies animation at runtime, including exertion and recovery, facial expressions, finger curl, the movement of individual skirt layers, and spring guides shared by groups of hair strands.

## Play on this Mac

Double-click **Play Saint Orra.command** or run `./"Play Saint Orra.command"` here. The launcher uses the installed Unreal Engine 5.9 editor in standalone game mode. It builds the C++ module if missing or older than its source. Allow time for first-run shaders.

Press **Enter** or **A** at the title. **H** pauses for controls. **M** shows the moving roof, mechanisms, shelters and the active paths. **Tab** hides the directional hint. Use **R** if stranded. Progress lasts for this session. Quit with **Command–Q** in the game window.

In Finder, double-click **Open Saint Orra Gallery.command** to browse the gallery in Safari. The gallery works offline. Some editor panes display the HTML source when you click the gallery link.

[Watch five encounters](Previews/SaintOrra.mp4) · [Smaller video](Previews/SaintOrra-Preview.mp4) · [Silent GIF](Previews/SaintOrra-Preview.gif) · [Browse the gallery](Previews/index.html)

[Watch the 16-second close-ups](Previews/SaintOrra-Study.mp4) · [Compare the impact sounds](Previews/index.html#sound) · [Stereo WAV](Previews/ContactStudy.wav)

[Meet Nell and the bosses](Previews/Cast.png) · [See the sixteen regular enemies](Previews/Enemies.png) · [Read the field guide](FieldGuide.md)

[Cutting room](Previews/CuttingRoom.png) · [Winter Gardens](Previews/WinterGardens.png) · [Flooded market](Previews/Market.png) · [Necropolis Station](Previews/Station.png) · [Royal Opera](Previews/Opera.png)

The two lineup sheets are Blender renders. The district and portrait stills use staged views in the Unreal level with the HUD hidden. The film uses five four-second encounters with scripted player inputs at 30 frames per second. The attacks, reactions, lighting and audio cues come from the game. The close-ups use staged camera paths. Both clips use the game’s 48 kHz stereo mix, rendered offline. The frame rate of the movies does not measure live performance.

## Controls

| Action | Keyboard and pointing device | Gamepad |
|---|---|---|
| Walk, look | WASD, mouse, trackpad or arrows | Left and right sticks |
| Camera speed, zoom | Minus or equals, scroll | |
| Run | Hold Shift | Hold left stick click |
| Jump, vault or swim upwards | Space | A |
| Crouch or dive | Hold C or left Control | LT |
| Light, heavy | Left click or J, F or L | RB, RT |
| Raise guard, parry on impact | Right click or K | LB |
| Dodge in direction of travel | V or left Option | B |
| Focus, switch | Q or middle click, 1 or 2 | Right stick click, D-pad up or down |
| Interact, reel | E, G | X, Y |
| Throw a distraction away from a mechanism | B | LT + X |
| Heal | T | D-pad right |
| Wait until the next half hour at a shelter | C + E | LT + X |
| Map, controls | M, H | View, Menu |
| Toggle camera response | I | Y on the controls screen |
| Return to shelter or replay after victory | R | D-pad left |

The gold **PARRY** cue marks a blockable attack. Face the attacker and raise the guard in the last 0.21 seconds to stagger them. A held guard taxes poise. See [exertion and recovery](ExertionReferences.md). Evade **DODGE** attacks in red. The ring or lane on the ground tells you where an attack will land. Attack during recovery, or leap from a gantry and strike on the way down. A heavy attack commits Nell longer than a light hit.

## Weight and contact

Try a quick cut and a heavy swing on the same stretch of Bell Street. With no movement input and clear footing, Nell steps about 22 cm into the first cut and 58 cm into a heavy. A dodge or guard can interrupt recovery after a quick hit. A missed heavy leaves her committed. Tap a direction and dodge during a hit pause to carry the input into the next action.

A held shield yields under a blow. A timed parry sends force back through the attacker. The Hearse accelerates into its charge and resists displacement. The Understudy gives way much more readily. The strength of a landing follows Nell’s downward speed. The reel takes up slack, her feet seek the deck beneath them, and the water moves around swimmers. The Pall rocks as its winch brakes. **I** disables the brief camera movement without changing combat timing.

### Reading an attack

A tight gold glint on the attacker marks a parry opportunity. Three red streaks spread apart for an attack to evade. Press **O**, or press **X** on the gamepad while the help screen is open, for full attack outlines. Area effects keep a ground cue in both modes.

Watch the handoff from foot to hip when Nell pivots. The foot stays planted until the next step or until the turn exceeds her reach. The rig blends knees, elbows and wrists between the authored parts. Hair and hems have separate grids of spring guides. Saturation changes damping, surface colour and roughness. Water beads attach to the moving mesh and carry its velocity when they fall. This approximation can still clip through a shoulder during a tight turn.

### How the city sounds

The isolated [sound comparison](Previews/ContactStudy.wav) starts a new demonstration every two seconds. Listen for air at 0, wood at 2, flesh at 4, iron at 6, glass at 8, paper over wood at 10, water at 12 and a parry at 14. The room stays constant and the environmental tracks are muted. In play, a blow carries a motion, the receiving surface, force and position. Early reflections and the decay of the room vary across the districts. The game mixes 52 recorded and edited clips with generated air, resonance and weather layers.

See the source notes for [movement and contacts](Art/Foley/Contacts/CREDITS.md), [organic sounds](Art/Foley/Organic/CREDITS.md) and [the city](Art/Foley/City/CREDITS.md).

## Project and verification

The project is [AliceSlop.uproject](AliceSlop/AliceSlop.uproject). The startup map is `/Game/Orra/SaintOrra`. Play creates the city, characters, lighting and encounters from [the C++ module](AliceSlop/Source/AliceSlop). The map looks empty in edit mode. If an editor opened before the C++ module was added is still running, use the launcher for the updated build.

- `Tools/build-mac.sh` builds the Apple Silicon editor module. The scripts accept a custom `UE_ROOT`.
- `Tools/test-mac.sh` runs the simulation checks in Unreal and prints results. The route test drives Nell through the entire level with the normal movement, combat, AI, hazards and healing rules. Enemy move checks separately put each type in controlled encounters at nine starting distances. The suite exercises gameplay logic independently of input devices and rendering.
- `./"Play Saint Orra.command" -OrraView=0 -OrraTour -RenderOffscreen -NoSound -unattended` captures 23 views under `AliceSlop/Saved` and exits.
- `bash Tools/motion-mac.sh` captures the five takes under `AliceSlop/Saved/OrraMotion` and encodes the movie using FFmpeg. Allow about 1 GB for temporary frames. The `--encode` option reuses the captured frames.
- For the upstream Blender inputs, `bash Tools/motion-mac.sh --face` writes editable head samples. `bash Tools/motion-mac.sh --portrait` captures the three vertical stills and writes the live pose to `AliceSlop/Saved/OrraPortrait/Nell.pose`. Rebuild the standalone studio file from this pose with `/Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --python Art/nell_studio.py`.
- After the studio export, run `/Applications/Blender.app/Contents/MacOS/Blender -b Art/Nell.blend -P Art/nell_full.py` for the three full-length angles. Run `/Applications/Blender.app/Contents/MacOS/Blender -b Art/Nell-Clay.blend -P Art/nell_quicklook.py` for the USDZ head. Use `Art/nell_ortho.py` for unposed anatomical checks, `Art/nell_ortho.py -- --bust` for the Quick Look bust and `Art/nell_studio.py -- --close` for the detailed skin view.
- Record the current playable character with `Tools/nell-yard-course.sh`. The former city movement study and its timing mode are retired.
- `bash Tools/motion-mac.sh --study` renders the closer camera views. `--remix` reruns the input sequence to refresh sound while retaining existing frames.
- `python3 Tools/foley.py` repacks the edited mono WAV files into the project bank. After running the gameplay tests, `bash Tools/audition-mac.sh` encodes the isolated sound demonstration.
- [Art](Art) contains six editable Blender libraries and their generators. To regenerate a library, run `/Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --python Art/cast.py` with the chosen script. The generators replace the matching blend file and the exported mesh stream under `AliceSlop/Content/Orra`. Run `gallery.py` with the same Blender command to rebuild the sheets.
- `Tools/materials-mac.sh` regenerates the project materials using Unreal Python. Prebuilt assets are included. See the [surface credits and reproduction notes](Art/Surfaces.md) for the city, costume and skin maps.

This proof of concept uses stylized meshes with articulated parts, procedural motion and layered audio. Geometry and collision are authored separately. Climbing is limited to designed ledges, stairs and reel anchors. Weather and the inquest clock repeat during a single night. There is no persistent save or packaged release.
