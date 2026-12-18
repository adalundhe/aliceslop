# Nell · Arc

[Watch Arc](../Previews/Nell-Arc.mp4) · [Compare movement before and after](../Previews/Nell-Arc-Comparison.mp4) · [Side view](../Previews/Nell-Arc-Profile.mp4) · [Earlier control rig](Nell-Arc-Live.blend) · [Earlier scene](Nell-Arc.blend)

Arc introduced the support chain from chest to skull, staggered timing for the shoulder girdle, lip seam taper, surface measurement, revised iris reflections and fabric shading. It also tried blending a set of predefined creases. Its successor, [Quiet](Nell-Quiet.md), keeps the support chain and replaces the preset crease banks with a surface solver. The launcher opens Quiet.

For an A/B inspection, open Arc directly. In the Text Editor run the embedded `nell_controls.py` to show the Nell sidebar. Under Head and neck, combine a small Neck reach with a Chin dip. The Face turn slider moves through the torso as well. A fixed Gaze target lets the eyes compensate. Lip seam taper blends the movement of the two lip edges into the cheek. Lip softness controls how strongly the two lips narrow and push forward. Corner softness adjusts the response of each cheek.

[The Arc builder](nell_arc.py) reads the original Detail scenes. [The Arc checks](check_nell_arc.py) apply specifically to its sixteen temporary lid, cheek, brow and knit presets. For the current rig use the [Quiet checks](check_nell_quiet.py).
