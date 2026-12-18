# Temporal projection regression

The coordinator runs this probe from the AliceSlop root through the shared lock.

```sh
python3 -B Tools/serial-unreal.py bash Saved/OrraMetal/Integration/Shimmer/StudioJoin/Walk/Ramp/check.sh
```

The default source is FeatherTrial/OrraMetal. A final argument selects a replacement OrraMetal root or a sparse overlay containing Game/Characters/Nell/Glass.metal. The assembler records the SHA-256 of each source and reads all eight offsets directly from Runtime.mm. Each run gets a separate directory. Its files include the drawn shader, sampling schedule, missing-input result and measurement log.

The GPU draws the production fullscreen and temporal entry points against a frontoparallel plane at 300 cm, with a focal scale of 100 pixels. Pure X and Y translations advance 2.33203125 pixels per submitted picture, or 6.99609375 cm on this plane. Both signs and both UV scales have exact half-float representations. If the projected scene moves by d pixels per picture and j is the current projection displacement in top-left raster pixels, current radiance at pixel centre p is L(p − d·k − j). Stable history is L(p − d·(k − 1)). After cancellation of the projection delta, history lookup is at p − d. The target at p is L(p − d·k). The test uploads absolute j at fragment buffer 19, independently of the inter-frame UV difference in strandLod.zw. An unmodified pass does not consume buffer 19.

The position test starts each picture with the analytic previous image to isolate single-step registration. The slope is 0.125 linear radiance units per pixel. One output half-float ULP near 0.5 corresponds to 1/256 pixel. Engineering thresholds are 1/16 pixel RMS and 1/8 pixel peak for each moving axis. The zero-jitter limit is 0.01 pixel. A wrong prior tests cuts, missing flow and depth rejection separately. A change of incident light must reach the output. Signed history depth is checked at each measurement.

A held four-pixel sinusoid feeds the actual GPU result back for sixteen frames. Compare the second cycle's adjacent-picture RMS and retained spatial contrast together. A lower phase error accompanied by lost detail needs further review. The held ratio is diagnostic. This fixture isolates opaque temporal reconstruction and does not assess street geometry, physical reflection, camera response or the actual moving shot.

An exit status of 1 with the explicit moving-ramp failure identifies the registration regression. A control failure or a setup problem is separate. Build failures can also return 1, so inspect the reported reason.
