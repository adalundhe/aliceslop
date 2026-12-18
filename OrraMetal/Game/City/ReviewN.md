# Bell Street N · independent engine review

**14 December 2026. Check shutdown with unconsumed input.** Ordinary R presses now reach the fixed clock. Exiting between draws can still shorten a take.

I traced the source, checked arithmetic and compared existing files. I ran no build, renderer, profiler or play session. The priorities and acceptance tests below are local recommendations. They apply the [frame ordering, separate render timing and conservative visibility principles](IdTech.md#what-the-sources-establish) and follow up on [the earlier review](ReviewEngine.md).

## P1 · A queued stop can lose the release on exit

[The R-key test](tests/ControlsTest.cpp#L223-L254) now covers two presses at 78 and 156 ms. [The draw loop](Runtime.mm#L1097-L1114) applies them after commands 9 and 18. With regular input delivery the resulting take covers commands 10 through 18, nine commands and five movie samples. [Escape](Runtime.mm#L1027-L1045) and [window shutdown](Runtime.mm#L974-L1012) still bypass the queued controls.

Reproduce with draws at 0, 100 and 200 ms. Hold W from 20 to 139 ms. Press R at 78 ms, release R at 83 ms and press it again at 156 ms. Press Escape at 180 ms. The first nonzero draw ends at tick 12. Exit exports commands 10 and 11, just one sample. W release and R stop are pending. Without Escape the 200 ms draw would have included the release and stopped at tick 19. Repeat via window close and Command-Q.

Use the same tick consumer to finish due input through the requested stop before finalizing. Keep the operation bounded if the view has been unavailable for a long time. Report an incomplete take if it cannot be drained. Check first and last absolute ticks, command count, W release, sample count and final saved position together.

## P1 · A late pre-export press can override its release

[Controls::push](Controls.hpp#L255-L277) clamps every timestamp older than the last export end to that end. This erases the original ordering used by [the stale-event check](Controls.hpp#L135-L145).

A CPU fixture can start at zero, deliver W up at 70 ms and consume through 100 ms. Exclude an export from 0.1 to 2.1 s. Now deliver a delayed W down stamped 20 ms and consume the next tick at 2.11 s. Its timestamp becomes 2.1 s, so it beats the newer 70 ms release and holds W. Repeat with a 70 ms blur. Preserve original event times for supersession and use adjusted times only for tick scheduling. Require zero motion in both cases.

## P2 · Count the work on a warm return

[City selection](City.cpp#L1367-L1454) pins active slots and reuses matches from the previous window. [The seam test](Runtime.mm#L1341-L1358) checks mesh bytes only. [Streaming](Runtime.mm#L229-L263) still builds a [light grid](LightGrid.hpp#L14-L37), uploads both light buffers and resets history on every cell change. The 19 crossings after warming therefore request 38 light buffers. The offsets alone account for `19 × (128² + 1) × 4 = 1,245,260` uploaded bytes. CPU scratch, lamps and allocation overhead are additional. Every one of the 21 renders begins with a cut, including the initial view.

Report mesh uploads, light uploads, builds, retirements and history resets separately. Attach each change to a tick and submission. Check the feasibility of caching the previous grid by cell and light set. Before preserving history across an origin change, verify prior projection for static streets and moving objects. Repeat with a real crossing, because the seam diagnostic sets root X directly and never advances contacts or the cast.

I compared all 12 matching names in [CullN](../Saved/OrraMetal/CullN) and [FullN](../Saved/OrraMetal/FullN). Each pair was byte-identical. PNG headers give **1280 × 720**. First and last file SHA-256 prefixes were `8cd1633174` and `9e29bbf345`. The [tour writer](Runtime.mm#L775-L809) saves the sixth frame of each stop in this sequence. This leaves the first frames, moving boundaries and native 1080p untested. Compare a moving passage through a stair mouth and a doorway at matching ticks with and without culling. Include key and moon depth as well as final colour. The [plane fixture](tests/EngineTest.cpp) exercises an identity matrix.

## P2 · Separate costs and make the counts reconcile

- **Manual export contaminates play intervals.** [Finishing a take](Runtime.mm#L929-L967) resets the title timer but keeps both the prior displayed count and [the monitor's previous timestamp](FrameStats.hpp#L189-L203). Stop R halfway through a reporting interval, block export for several seconds and resume. The next presentation interval spans the export. The next title includes pre-export presentations divided by only post-export time. End the measurement segment at the pause and start both baselines together on resume.
- **One missing callback can hide the tail.** In [FrameStats](FrameStats.hpp#L39-L117), submit 25 frames, complete all, omit presentation 1 and deliver 2–25 in order. After timeout the summary has one pending, 24 buffered, zero presented and zero intervals. The 32-slot expiry never runs. In the final report, process contiguous runs of received stamps in a copy, breaking across holes. Expect 23 usable intervals and one unresolved receipt. Keep the live queue available for late callbacks.
- **Observation can accept an invalid receipt.** With three completed commands and positive durations, deliver presentation stamps 1, NaN and 1.0333 s. Give the final receipt tick 480. [Summary::observed](FrameStats.hpp#L35-L39) accepts the run because the terminal frame arrived and there is one interval. Test a decreasing middle timestamp too. Treat damaged timestamps separately from a reported drop.
- **Offline and windowed percentiles differ.** With sorted synthetic costs of 1 through 60 ms, [offline indexing](Runtime.mm#L812-L831) reports median 31 and p95 58. [Windowed nearest rank](FrameStats.hpp#L153-L166) reports 30 and 57. Use one estimator and reject invalid GPU timestamps in both paths. A split run's first-start to last-end span also includes host waits between commands.
- **Scripted timing omits campaign work.** [Campaign saves](Cast.cpp) synchronously pack the ledger, write and call `fsync` from [the simulation path](Runtime.mm#L137-L150). Review mode disables these writes and the live audio update. Test with a disposable progress destination at the 60-second active-time boundary and on an accepted victory. Capture checkpoint duration alongside the affected frame. Keep save isolation for the ordinary route tests.
- **Startup ends before the district is ready.** [Load](Runtime.mm#L322-L331) prints a city triangle count of zero. [The first stream](Runtime.mm#L418-L438) occurs later, after any campaign restore. Report asset loading separately from the first district, initial targets and first presentation.

## P3 · Remove the second fractional clock

[Engine](Runtime.mm#L469-L491) supplies exactly one 120 Hz quantum to [Rig::step](Rig.cpp#L824-L834), where the float argument is expanded to double and accumulated again. Rounding `1/120` to binary32 then multiplying by 120 gives `1.0000000521540642`. The accumulated excess is 0.04506 ticks at two hours. The first extra internal step would occur on call 19,173,962, about 44.38 hours. This is an arithmetic prediction beyond the campaign target. A single-step entry point for the fixed scheduler would keep effort, garment phase and the engine tick aligned by construction.

### Reviewed source

Independent reviewer. Root and standalone instruction SHA-256 prefixes were `f77900a41002` and `fe9be5912db1`. Line references use Runtime.mm `898cd147e2ca`. Other prefixes were City.cpp `74b6a5aa85f9`, City.hpp `44ffc5272fc4`, Visibility.hpp `b797b93a5126`, LightGrid.hpp `f7280187cc2a`, Shared.h `fc8ea9455a9b`, Controls.hpp `f3f6917770e0`, TestRoute.hpp `9447299d091b`, FrameStats.hpp `7298d43e9025`, Capture.hpp `13decb3a1c60`, Rig.cpp `52066f29aafe`. The working tree changed during inspection. The file comparison does not establish the build that produced the PNGs.
