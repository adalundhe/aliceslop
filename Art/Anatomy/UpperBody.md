# Breath, attention and arm support

Nell hears a latch during a sentence. Her eyes find the door. If she decides to face it, the sternum turns and carries the shoulder sockets. Her free elbow trails the turn. The hand touching her waist travels with the dress and the elbow changes angle to accommodate it. She can finish speaking through the whole action.

## Build the motion in layers

**Quiet breathing.** Animate the upper ribs, lower ribs and abdomen separately. [Chest wall measurements](https://pmc.ncbi.nlm.nih.gov/articles/PMC7253877/) show that posture changes their relative contributions. Start with expansion at the lower rib margins and a small change in sternum angle. Carry the collar and shoulder sockets with the chest. Reserve extra clavicle elevation for visible effort. [Neck muscle activity](https://pubmed.ncbi.nlm.nih.gov/28823081/) increases with inspiratory flow and volume. These electrical measurements give no prescribed shrug angle.

**Speaking.** Mark breaths on the recording. [Measured phonation](https://pubmed.ncbi.nlm.nih.gov/16497202/) involved shorter intakes and longer expirations than quiet breathing. Recover some volume before a phrase and spend it unevenly through the line. Leave room for silent pauses without an intake. [Conversational gestures](https://pubmed.ncbi.nlm.nih.gov/38279899/) can begin ahead of the words they convey. Try a reach that starts during the intake and settles as Nell names the door.

**Focus and turns.** A brief glance can end with the eyes and head. In [a standing and treadmill comparison](https://pubmed.ncbi.nlm.nih.gov/17342475/), shoulder and hip rotations were smaller during walking despite similar head rotation in space. For a committed turn, distribute rotation through the thoracic spine, then let the scapulae adjust independently around the ribs. Continue [arm swing](https://pubmed.ncbi.nlm.nih.gov/23489950/) through the glance with active control over its passive momentum. [Runners use several stride-to-breath ratios](https://pubmed.ncbi.nlm.nih.gov/6849136/). Allow that relationship to change during acceleration and recovery.

**Reach and support.** Pivot the clavicle at the sternum, allow the scapula to turn and tilt at its clavicular attachment, and seat the humerus in the moving socket. [Bone tracking during arm elevation](https://pubmed.ncbi.nlm.nih.gov/19181982/) found clavicular elevation, retraction and posterior rotation together with scapular upward rotation and posterior tilt. Those results describe raising the arm. Avoid applying the same excursion to every breath.

| Arm state | What to animate |
| --- | --- |
| Hanging | Move the socket with the ribs. Let gravity and inertia change the upper arm angle, with a restrained follow-through at elbow and wrist. |
| Resting on a surface | Track the contact in the surface’s local frame. Allow a light touch to slip. For a planted forearm, solve the elbow and shoulder around the contact. |
| Holding a load clear of the body | Stabilize the hand around its task and show sustained shoulder effort. [An arm support experiment](https://pubmed.ncbi.nlm.nih.gov/9648174/) found greater demand during unsupported work. Its participants repeatedly handled a load. A relaxed hanging arm is a separate case. |

## Check Nell

[Rest](../nell_rest.py) gives the two arms different poses. [Inhale](../nell_posture.py) already drives the clavicles and upper arms. Isolate that contribution before adding independent shoulder motion. Compare the same line in profile and from behind with each support state. Track sternum, shoulder tips, elbows and wrists in world space and relative to the chest. Check that the free arm settles, the contact stays believable and the collar follows the ribs without dragging the jaw.
