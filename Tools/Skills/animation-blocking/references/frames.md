# Samples for the wireframe viewer

Run with Node 18 or later from the skill directory. The portable HTML needs no network connection or packages. For PNG, GIF and MP4 export, put `rsvg-convert`, `ffmpeg` with libx264 and `ffprobe` on PATH. The exporter creates a new directory. Keep earlier approved takes separate.

```sh
node scripts/review.mjs motion.json unused --check
node scripts/review.mjs motion.json review-a --html-only
node scripts/review.mjs motion.json review-b
```

Export JSON at the real sampling rate. All positions must be in the same world frame, with positive X forward, Y right and Z up. Keep root travel in the samples. The viewer subtracts just the horizontal position of `follow` in tracking mode. A fixed camera reveals actual travel. Use a meaningful `source` label such as “Proposed pose” or a verified build and route. Never label an analytical study as gameplay.

This minimal arm diagram is a format example. Replace it with the actual character's joint positions and radii.

```json
{
  "title": "Arm reach",
  "source": "Illustrative positions in cm",
  "fps": 60,
  "loop": false,
  "ground": false,
  "follow": "shoulder",
  "tracks": [
    {"group": "left", "joints": ["shoulder", "elbow", "wrist", "finger"], "radii": [5, 3, 2, 1]}
  ],
  "frames": [
    {"shoulder":[0,-15,134], "elbow":[-9,-18,111], "wrist":[7,-19,96], "finger":[15,-19,90]}
  ]
}
```

- Add a track per chain. Use groups `spine` for amber, `left` for mint, `right` for blue, `body` for other anatomy and `prop` for comparison surfaces. Reuse joint names where connected. `"line":false` hides the centerline of a volume.
- Supply each named point in every frame. Include the pelvis, several spinal levels through the shoulder blades, neck, head, both shoulders, elbows, wrists, hips, knees, ankles, heels and toes for full-body work. Add finger segments or multiple strand paths for close actions. Keep the units consistent and give each track a positive radius per joint. The drawn volumes are approximate. Confirm intersections on the evaluated surface.
- Set `floor` to ground height, default 0. Set `ground` false for a close-up. Optional `marks` is a list of increasing zero-based frame indices for the sheets and quick jump buttons. It defaults to up to eight distributed frames. Use event-based marks when possible. For loops omit a duplicate end sample. For a one-frame study the exporter creates the rotatable viewer and stills only.
- The four sheets and three-angle film use the same clock. The MP4 retains all source samples. The GIF is a smaller preview capped at 20 fps. The HTML can step, rotate, change playback rate, show joint lines and switch to fixed framing. Avoid relying on the GIF to judge subtle timing.
