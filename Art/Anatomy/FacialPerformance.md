# Nell’s face during play

## Performance sources

The [Listening scene](../Nell-Night-Listening.blend) contains the existing quiet performance at frames 97–288, sampled at 24 Hz. The [action library](../Nell-Face-Takes.blend) contains four original actions for the same face control object. Append an action to inspect or edit it on a copy of the rig. The exporter creates the actions from the keys in [export_nell_face_takes.py](../export_nell_face_takes.py), validates property limits on the actual control object and reads the evaluated Blender curves into [OrraExpressionData.h](../../AliceSlop/Source/AliceSlop/OrraExpressionData.h). The library contains actions only. Re-exporting replaces the generated library and header.

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b -t 2 --disable-autoexec Art/Nell-Night-Listening.blend --python-exit-code 1 -P Art/export_nell_face_takes.py
```

| Action | Blender frames | How to read it |
| --- | --- | --- |
| Exertion | 1–49 | The jaw opens before the nostrils reach their widest point. A little cheek tension remains on the exhale. |
| Alert | 1–35 | The lids lift before the brow settles. The expression holds without repeating the initial reaction. Ventilation retains priority at the mouth. |
| Landing | 1–17 | Lip pressure and a short lower-lid gather build after contact. The release opens the lips again. The eyes stay available for the next foothold. |
| Recovery | 1–61 | A softer opening, slower release and delayed lip contact carry the exhale back to rest. |

The two breathing actions follow the existing continuous respiratory phase. Their authored durations give relative timing within a cycle. Landing starts at the onset of the landing or dash roll state. The timings, asymmetry, strengths and thresholds are performance choices. The physiological model supplies the drive. No facial timing or amplitude here measures an individual athlete.

## What informed the keys

- I sampled the [women’s runway footage](https://www.youtube.com/watch?v=1y1q6S_aqyA&t=111s) at 111–113, 119–122 and 124–127.2 seconds. The close-up near 112 shows parted lips as the athlete turns. In the later frontal view the brow stays gathered while the swinging arms rise. The distant side view shows the trunk folding as the feet reach the sand. An edit separates the two views, so these frames cannot establish an uninterrupted facial response to landing.
- In an [incremental cycling experiment](https://journals.plos.org/plosone/article?id=10.1371/journal.pone.0228739), sections 2.1–2.2, the Figure 1 caption and Table 1 distinguish opening the mouth and dropping the jaw from wrinkling the nose. The study included 53 women among 132 sport and exercise science students. I used the separate mouth and jaw controls and kept the nose response small. The paper supplies no game-ready jaw angles. The [gymnastics landing study](https://pubmed.ncbi.nlm.nih.gov/41651765/) also cautions against treating one gaze direction as a universal balancing response.
- I sampled [Syndicate at 11.1–14.3 seconds](https://www.youtube.com/watch?v=AipoSjA0HwM&t=11s) and [Shadows at 64.5–66.1 seconds](https://www.youtube.com/watch?v=xsEZiv8DMfo&t=64s) again. In the first sequence the head and trunk face the roof crossing, the arms spread as the feet leave support, then the body folds at the next edge. The tree and overhead camera obscure the feet. In the second, the head and upper trunk lead away from the roof, one arm opens, then the legs and trunk gather into ground contact and a roll. The rear camera hides the eyes in both. These sequences informed the timing of the catch relative to load. Neither gives a usable face close-up.
- [Naughty Dog’s animation account](https://blog.playstation.com/2020/08/28/the-story-behind-the-last-of-us-part-iis-staggeringly-realistic-in-game-character-facial-animation/) describes layering targets, small eye movements, idle expressions and breathing. The [FACSHuman control examples](https://github.com/montybot/FACSHuman/blob/master/README.md) separate upper lid raise, lid tightening, lip parting and jaw drop. The [face anatomy notes](Face.md) cover tissue and muscle attachment. These are design and rig references. The takes are hand keyed.
- [Simultaneous upper eyelid recordings](https://pubmed.ncbi.nlm.nih.gov/7499091/) and [upper lid movement recordings](https://pubmed.ncbi.nlm.nih.gov/1748560/) support separating gaze-following and blink dynamics. Both eyes share the blink event. A slowly changing lead allows the sides to differ by up to 10.4 ms. The lower rim and cheek follow slightly later. The signed aperture term vanishes at seal.
- [Respiration and spontaneous swallowing](https://pubmed.ncbi.nlm.nih.gov/20618836/) informed scheduling during easy expiration and postponement under high demand. [Sonographic laryngeal elevation](https://pubmed.ncbi.nlm.nih.gov/12638025/) informed the direction of the cue. It combines a temporary lip seal, a small tongue-tip movement and the throat field defined in [nell_admission_fit.py](../nell_admission_fit.py). The timing, interval and skin excursion are artistic settings. This visual cue leaves the simulation breath clock continuous.

## Live handoff

The head samples the four action curves once per step in [OrraArt.cpp](../../AliceSlop/Source/AliceSlop/OrraArt.cpp). [OrraFace.h](../../AliceSlop/Source/AliceSlop/OrraFace.h) applies the relative lid aperture, orbital tension, brow, cheek and breathing drives. The jaw follows the [Blender hinge](../nell_performance.py) at 0.095 radians per control unit. The articulation field and lower-lip roll share lip-contact attenuation. These are control-driven deformations. A new full per-vertex cache was not generated for these four actions.

[OrraFlex.inl](../../AliceSlop/Source/AliceSlop/OrraFlex.inl) blends the existing evaluated NP01 quiet surface after the live membrane solve. The per-eye region uses the recorded frame 97 offset as its open baseline and follows each resolved gaze in pitch and yaw. Its blink falls back to the full fitted closure as the correction goes to zero. The globes stay under live control. The quiet surface can yield to a swallow around the lips without dropping the whole facial performance. The tongue follows the same jaw and mouth weights. Directed playback still has final priority. The new actions carry no gaze, blink, dialogue or phoneme tracks. The current gameplay path exposes no separate spoken-dialogue mixer, so no simultaneous game speech test has been established.

## Evidence and review

Blender 5.3.1 exported 16 channels per take. A separate source check read all 162 exported samples, matched all 30 keyed rows within 0.00001 control units, checked both breathing-cycle seams and confirmed bounded values. Exertion peaks at 0.69 jaw drive, recovery at 0.46. Alert reaches 0.35 left upper-lid aperture. These are control values, not measured lip gaps.

A read of the existing NP01 files compared frame 97 to the neutral mesh at the same vertex indices. The selected Chestnut rows were above the eye centre with X greater than 7 cm, lateral distance within 1.4 cm of each eye centre and Z between 155 and 155.55 cm. Median upward offsets were 0.505 mm on Nell’s left across 2,335 rows and 0.420 mm on her right across 2,219 rows. This box samples part of the orbital region. It does not isolate the wet margins. The throat field touched 3,948 complexion rows above its cutoff and its calculated peak superior displacement was 1.40 mm before neck warping.

Use the final live vertices to check wet-margin closure at peak alert, the first frame after a blink, each change of fixation, and the mouth seam through peak effort, landing, recovery and swallow. Inspect the lower lip, teeth and tongue from the side. Check the throat with the collar visible. These source and archive checks cannot establish final rendered parity.
