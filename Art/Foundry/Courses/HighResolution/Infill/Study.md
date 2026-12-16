# Unbound joint material

A broken sett reveals a mixture of sand, gravel and stone chips. The [British Geological Survey account of traditional sett work](https://nora.nerc.ac.uk/id/eprint/535695/1/BGS_report_Edinburgh_setts_CR18008.pdf#page=14) lists loose material used between setts. [Boulnois, 1883, pp. 77–79](https://www.readingroo.ms/5/5/9/3/55935/55935-h/55935-h.htm) describes the distinction between London bedding, fine gravel pressed into the spaces and grout brushed in afterwards. These sources support separate loose and bound materials. The sizes, proportions and appearance of the individual fragments here are art choices.

Slot 17 keeps the 320 mm square JointSand chart and the 1.19 mm positive section range. The receipt retains UUID 0c90e1b9-7c42-5f1d-a28c-ec2209543f8c. At 2048 pixels, the 0.49 mm grains span about 3.14 pixels. The 1.83 mm accessory size spans 11.7 pixels. A broad 18 mm placement interval leaves room for short, uneven packed tongues. Their shoulders carry pale broken chips on one side and dark powder on the other. Rounded gravel and flat shards cluster in small groups. Individual cuts taper into the background and wrap at the two physical chart edges. There are no authored joint boundaries, wheel tracks, water or highlights in the chart.

WheelClay and DockSilt remain separate [deposits](../Sediment/Study.md) at slots 14 and 19. Keep their original physical position, charge and layer identity. A covered joint can hide the new sand altogether. Check the exposed stock first, followed by partial and full cover. Continuous chart coordinates across a shared joint are independent of the two stones' distinct identifiers. Use the actual placed margin and wheel position for larger scale wear and shelter.

## Reading a comparison

Read both the earlier and replacement press at the same physical pitch. Survey.py follows 24 orthogonal strips about 63 mm long. Four cross a chart edge. It reports the lengths of runs in the bright and dark tails of each chart, the spread of section values at four physical averaging widths and the slope of the measured section across two taps. Plate-wide thresholds would respond to overall colour shifts. The strip percentiles measure pattern size independently for each edition. The linear section comes from both stored bytes before differencing. The displayed dry pigment code uses one part red, two green, one blue. It is a comparison of stored colour codes, separate from optical luminance.

The comparison uses each edition's own Check/Plate reader. Repeat the verification with Measure.py to generate the per-chart raw and digest files. Keep Inspect linked against the same press. The example assumes the four stages and Maya prints in the parent guide, plus a prepared native Inspect reader and a fresh destination for each command.

~~~sh
python3 Tools/serial-unreal.py python3 -B "$src/Infill/Continuity.py" "$work/Base" "$work/Infill"
for name in Base Infill
do
    host="$work/$name"
    python3 Tools/serial-unreal.py python3 -B "$src/checks/Measure.py" \
        "$host" "$host/Output" "$host/Check/Plate" "$inspect" "$host/Read" JointSand
done
python3 -B "$src/Infill/Survey.py" "$work/Base/Read" "$work/Base/Output" \
    "$work/Before.json" JointSand
python3 -B "$src/Infill/Survey.py" "$work/Infill/Read" "$work/Infill/Output" \
    "$work/After.json" JointSand --prior "$work/Before.json"
~~~

The baseline reader requires 22 unmodified materials across two pitches and 509 centre samples per pitch. All three issued fields at slot 17 must differ from the baseline on more than half the sampled centres. Compare the native street at a fixed camera, weather, layer state and chart scale. Preserve the earlier plate for the removable comparison. The strip statistics and source identities alone cannot establish visibility.
