---
name: animation-blocking
description: Use when creating, revising or reviewing a character pose, performance or animation. Start with a proportionate wireframe, synchronized multi-angle motion and numbered poses, then verify the same action on the dressed rig. Use for locomotion, gestures, hand and face work, transitions and contact reactions.
---

# Animation blocking

Show motion early enough for feedback to change it. Preserve the parts the user liked. Track approvals by action and phase. An approved idle establishes a starting pose. The step out, travelling cycle, stop and return still need review.

## Read the movement

- Read the project's authoring and source rules. Inspect the user's references in order at normal speed, including the approach, action and recovery. Revisit the specified moments and adjacent frames. Identify the footage actually visible, edits, occlusion and missing coverage. Use a different example when it reveals another mechanism. Do not infer measured forces or physiology from video.
- Translate feedback into visible relationships. Identify the supporting foot, where the ribcage travels relative to the pelvis, which spine segments curve, what leads and what follows. If the request concerns the shoulder blades, preserve the approved waist and change the thoracic arc. Carry joint lengths and pivots from the current character.
- For hands, face, hair or other close action, include the relevant joint chains and contact surface in the study. Show which fingertips touch and which strands yield. For other subjects choose landmarks that reveal the intended interaction.

## Show and challenge the block

1. Draw a true orthographic side view first. Keep a common ground line, scale and orientation. Show the spine and leg chains over a simple volumetric wireframe. Assign stable colors to anatomical sides. Reveal the body under obstructing costume, hair or equipment. Identify any simplified proportions or contacts.
2. Show a numbered sequence covering anticipation, transfer, passing, contact, follow-through and recovery. Include both leads for cyclic actions, plus the transitions into and out of the cycle. Use synchronized front and three-quarter views of the **same samples**. Check the opposite side, rear or top when depth is ambiguous.
3. Play the whole action at its intended pace. Inspect neighbouring frames in slow motion. Compare tracking and fixed cameras. Look for foot slide, sudden height changes, hinged waists, limb stretch, shoulder shimmy, hand intersections, stiff fingers, mirrored timing and a jump across the loop. Check the silhouette without lines. For a static pose, let the user rotate it.
4. Send the early study in chat. Give a playable loop, a still sheet and a way to stop and rotate the view. Point to the weakest numbered pose and explain what the extra angle exposed. Keep review images and proposed timing distinct from runtime evidence. If the user requested a sign-off, wait for that decision before adopting the pose. Otherwise continue the requested work and show meaningful revisions as they land.
5. Address the cause and rerun matched views. Preserve intentional contacts and arcs. Distinguish body penetration from loose cloth, hair or straps that should deflect and settle. Tests catch defects. Use visual judgment to decide whether the performance works.

## Carry it into the game

Use the same character and inputs. Compare the posed joints with the approved drawing before adding costume detail. Recheck final skin, hands, cloth, gear and feet through complete transitions at normal distance and in close-up. Include actual interactive playback and the end after input stops. A working preview proves the proposal only. Keep actual captures identifiable and record remaining issues.

## Make it portable

Use the [review exporter](scripts/review.mjs) and [input format](references/frames.md) when a suitable review tool is missing. It accepts sampled world positions. Run from this skill's directory.

```sh
node scripts/review.mjs motion.json new-review-directory
```

Embed the looping GIF or frames directly in chat and provide the H.264 MP4 and self-contained HTML. Include an accessible alternative to local paths for remote users. Use an already authorized destination when available. Never rely on localhost, publish externally without permission or open a network tunnel. Test the exported files, controls and links, including a cold open with the development server unavailable.
