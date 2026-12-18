---
name: performance-triage
description: "Use when Saint Orra or an OrraMetal scene is slow, stutters, leaks CPU/VRAM memory, or needs fair A/B regression testing. Covers GPU vs. CPU split, pass timing, CrashMemoryAndPerfettoDiagnostics, AsyncRenderGraphTbdrAndProfiling roofline and FLIP/SSIM gates, OrraBudgetedGpuAllocator, OrraGpuDiagnosticBuffer, and the wiring, repro, and dag MCP tools."
---

# Finding what makes a frame slow

At 60 pictures a second a frame has 16.7 ms. Start with what is already counted, then time only what it points at.

## 1. Which side is the limit

```js
async () => {
  const f = await orra.frame.stats();
  const scopes = (await orra.profiler.scopes({ limit: 16 })).scopes;
  const frame = scopes.find(s => s.name.endsWith('.DrawFrame'));
  const parts = scopes.filter(s => s.calls > 20).map(s => ({ name: s.name, timesAFrame: s.calls / frame.calls, msAFrame: s.totalMs / frame.calls }));
  return { gpu: f.gpu, processor: frame.medianMs, parts, shown: f.display, dropped: f.dropped, missingDrawable: f.missingDrawable };
}
```

Compare the two before blaming either. Both can be over 16.7, and then the larger one sets the frame rate.

| What you see | What it means |
|---|---|
| `gpu.medianMs` above 16.7, `processor` about the same or less | The GPU cannot draw a frame in time. Go to step 2. |
| `processor` above 16.7 and well above `gpu.medianMs` | Work on the processor holds the frame, whatever the GPU takes. Go to step 3. The processor can wait for the GPU inside its frame, but never for longer than the GPU takes. |
| Medians fine, `display.p95Ms` or `p99Ms` high | Hitches. Look for what happens now and then: streaming, a pipeline being compiled, a capture. |
| `missingDrawable` rising, or `drawing` false in `engine.status` | The window is hidden or the screen is locked. Nothing measured then counts. |

The figures run since launch. To measure a change of view or place, launch, go there, wait a few seconds, and compare two launches. `frame.stats` from a session that also built, captured or timed passes is not a clean measurement.

## 2. The GPU, pass by pass

```js
async () => (await orra.render.profile({ frames: 30 })).groups.map(g => `${g.group}: ${g.medianMs} ms, worst ${g.worstMs} (${g.covers})`)
```

It works in a review session and not while recording. The game waits for the GPU after each group, so the total is higher than a normal frame. Compare groups with each other, and the same group before and after a change. Do not compare the total with `frame.stats`.

Then look at the picture that group makes. `render.views` lists every view and what its colours mean; `render.set({ view })` shows one. `render.quality` has the sizes of the shadow maps and `render.pipelines` says how many pipelines had to be compiled.

## 3. The processor

```js
async () => (await orra.profiler.scopes({ limit: 12 })).scopes.map(s => [s.name, s.medianMs, s.p95Ms])
async () => orra.physics.stats()
async () => orra.world.streaming()
```

A scope's `medianMs` is for one run of it. The simulation ticks 120 times a second, so a frame that takes 42 ms has five ticks in it and a slow frame makes the next one slower: multiply by how often it runs in a frame, as step 1 does. `Steering and rig` and `Contacts and world` are inside `Tick`.

Ask for `profiler.scopes` when you need it and not on a timer: it sorts every sample it has kept. `worstStreamMs` in `world.streaming` is the longest the game stopped to load a district.

## 4. Memory and VRAM budgets

`render.targets({ limit: 1 })` and `render.textures({ limit: 1 })` give totals cheaply; a higher limit lists the records, textures largest first. `processPeakBytes` in `frame.stats` is the process at its largest.

For engine-level allocations and leaks outside Saint Orra's live counters:

- **`CrashMemoryAndPerfettoDiagnostics`** (`Engine/Telemetry/Frontier/CrashMemoryAndPerfettoDiagnostics.hpp`): record zero-alloc CPU/GPU spans with `UnifiedPerfettoTimeline` (exporting Chrome-Trace / Perfetto JSON), take snapshot marks -> exact CPU/MTLHeap leak diffs and fragmentation reports with `MemoryAndVramLeakProfiler`, and capture async-signal-safe crash bundles with `FlightRecorderAndCrashHandler`.
- **`OrraBudgetedGpuAllocator`**: enforces per-domain `MTLHeap`/VRAM ceilings loaded from mirrored JSON configs and reports live domain usage to `MemoryAndVramLeakProfiler`.
- **`OrraGpuDiagnosticBuffer`**: traps in-shader `NaN`/`Inf` and out-of-bounds indices on the exact GPU thread before silent corruption distorts timings or visuals (see `gpu-parity-and-metal-safety`).

## 5. Roofline, perceptual gates, wiring, repro, and A/B

- **`AsyncRenderGraphTbdrAndProfiling`** (`Engine/Render/Graph/AsyncRenderGraphTbdrAndProfiling.hpp`): verifies Apple Silicon TBDR subpass fusion, `MTLCounterSampleBuffer` pass timings, roofline/occupancy against hardware bandwidth (`546 GB/s`) and FP32 throughput (`18 TFLOPS`), and perceptual FLIP / SSIM / CIEDE2000 gates so optimizations never trade away visual fidelity.
- **`wiring` MCP tool** (`LiveWiringAuditor`): audits `PhysicalFieldBus`, `EventBus`, and render-stage connections for orphaned producers, starved consumers, or undamped feedback loops causing wasted simulation work.
- **`repro` and `dag` MCP tools**: capture deterministic `.orrarepro` bug/perf capsules for frame scrubbing and run interleaved `ABABAB` statistical regressions (`orra-dag ab`) or automated bisection (`OrraDagBisectEngine`) across tagged CAS builds. See `diagnostics-repro-and-bisect`.

## Say what you measured

Give the place, the time of day, the drawable size, the sample count and the build, all in `engine.info` and `engine.status`. Never run two heavy jobs at once on this machine: a build beside a measurement spoils it. `launch` takes the shared lock, which keeps builds out while the game runs.
