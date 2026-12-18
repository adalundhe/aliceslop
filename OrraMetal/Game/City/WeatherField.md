# Air over the estuary

Bell Street at 104 seconds is in the first crossing squall. The winds bend the yews by their world position. The water, clothing and precipitation systems have access to the same exterior air. Below the paving the surface stays damp after the last direct rain has stopped. Use the [field study](StormResearch.md) to check the origin and limitations of the measurements. See the [acoustic study](Thunder.md) for the separate emission and arrival paths.

## Evidence and the limits of the design

Harding's [London storm of August 1887](https://www.nature.com/articles/036397a0) was first audible at a distance and varied sharply between districts. At Camden Town 12.70 mm fell during one ten-minute interval. A rectangle with this area would average 76.2 mm/h for those ten minutes. The game's [existing rainfall resource](Resources/Precipitation.json) tops out at 25.2 mm/h. We preserve that limit and vary the phase, intensity, temperature and wind across the city. These are original conditions for Saint Orra. There is no assertion of a numerical recreation of the storm.

[JAWS field observations](https://repository.library.noaa.gov/view/noaa/32477/noaa_32477_DS1.pdf) describe a 2.8 °C drop in one case. [Outflow measurements in the Mediterranean](https://rmets.onlinelibrary.wiley.com/doi/10.1002/gdj3.247) show varied signatures, including initial peaks and subsidiary pulses. A [study in southern England](https://eprints.whiterose.ac.uk/id/eprint/80119/1/The%20evolution%20of%20an%20MCS%20over%20southern%20England.%20Part%201%20Observations.pdf) measured a 15.1 m/s leading cold pool. Here the outflow subtracts up to 2.8 °C from the warm side and fades into the already cold core. The 24 m/s cell motion, 3.4 km radius, 13 m/s gust budget and compressed 60 s local passage are authoring decisions. The cold core, a quick transition from snowfall to fair weather and the two regular tracks per six minutes are especially exaggerated. There is no seasonal calendar or pressure solver.

[WMO Guide No. 8, Annex 4.B, p. I.4–29](https://www.weather.gov/media/epz/mesonet/CWOP-WMO8.pdf#page=119) gives saturation vapour pressure over pure water as 6.112 exp(17.62 T / (243.12 + T)) hPa for −45 to 60 °C. Fair air starts at 18 °C and 65% RH. Keep its vapour pressure fixed while the dry air warms. Pressure factors cancel at constant pressure, and liquid water remains the reference through the frost. Approaching saturation, cap the fair value at the shower resource's 94.75% before mixing towards it by local precipitation. Fog brings the remaining gap towards saturation. This is a bounded moisture model. It has no conserved atmospheric water budget. The noon surplus of up to 10 °C is chosen for thermal contrast. [Heathrow's modern climate tables](https://www.metoffice.gov.uk/research/climate/maps-and-data/location-specific-long-term-averages/gcpsfhrgk) provide regional context only.

## Ownership and reproducibility

- [Sky and Timeline](Exposure.hpp) accept local elapsed time. A sample describes the start of the supplied interval. An explicit initial phase can resume an ongoing flash or delayed roll. A jump over a complete event reconstructs present conditions and skips the expired event. No per-tile timers or global entity scan run. The dry opening and isolated shower fixture are separate controls.
- [The active storm](Storm.hpp) has one entity with an Outflow component and an instance referring to [Estuary](Resources/Storm.json). A typed, immutable Forecast effect returns the current cell from the instance and the weather clock. The owner publishes one value for readers. Location queries do no entity dispatch. Retiring a track releases its handle. The analytical sampler and the component call the same track solver.
- Each 72-minute day uses two staggered passes over twelve spatial regions. A seed changes direction and epoch. The two strikes on each pass through a region are separated by 30.25 s. World positions use centimetres. Emission is fixed at the terrain datum at the moment of impact, independent of parcel streaming and later cell motion. The cloud base is 850 m. No intersection with a particular spire, object or victim is simulated.
- The [native Gust graph](Graph/Gust.json) takes projected passage time and local strength. It adds along-track and cross-track flow to the regional wind once. Its designed forward and lateral bounds are 0.97 and 0.18 of the gust budget. The resulting addition is below 12.84 m/s in the horizontal plane. There is no street canyon fluid model. Outdoor samples retain that wind while the receiver is under a roof. [City](City.cpp) removes direct precipitation, direct flash and wind only from sheltered observations. The collector retains at least 86% RH. Sheltered air tracks 30% of exterior temperature deviation about 18 °C. Shelter coefficients are authored.
- Surface drying is sensitive to wind, heat, humidity and exertion. The [USGS study on measuring evaporation](https://www.usgs.gov/publications/instructions-measuring-rate-evaporation-water-surfaces) identifies wind, air dryness and water temperature as inputs. [FAO 56, chapter 3](https://www.fao.org/4/X0490E/x0490e07.htm) explains vapour pressure deficit. We approximate the surface temperature by air temperature. Evaporation uses the deficit relative to 18 °C and 65% RH, capped at three times that baseline. The rate in inverse seconds is (0.013 + 0.021 × wind speed) times this ratio. Passive runoff and motion contribute 0.046 + 0.032 × exertion even in saturated air. The rate constants are artistic. They do not specify a human core temperature, physiological tolerance or injury. The weather field hands air temperature and RH to the material owner. Condensation on cold masonry, incident radiation, shade, wet-bulb cooling and long-term heat storage in buildings still need separate validation.
- One 160 ms optical envelope reaches peak 25 ms after release and then decays smoothly. [NOAA on the timing of dart leaders](https://www.noaa.gov/jetstream/lightning/how-lightning-is-created/jetstream-max-lightning-process-keeping-in-step) and [Poelman et al.](https://nhess.copernicus.org/articles/21/1909/2021/) describe multiple strokes. The single smoothed light pulse is an artistic simplification. The distance term is 1 / (1 + (d / 2000 m)²).
- Thunder uses current slant range to the frozen source and a [constant 343 m/s](https://www.grc.nasa.gov/www/k-12/WindTunnel/Activities/first2nd_lawsf_motion.html). The sound fades between 4.5 and 6 km, and the roll lasts at most six seconds. The 24-second identity window exceeds the longest modeled delay plus sustain. Temperature changes affect drying and precipitation phase. They do not vary acoustic speed within a wavefront. There is one active roll at a time.


## Runoff defect

An initial attempt multiplied both evaporation and passive runoff by humidity. At 94.75% RH the simulated boots then retained water beyond the 400 s limit of the existing [rig weather fixture](tests/WeatherTest.cpp). Separating free drainage from vapour transfer retains an evaporative response when unsaturated. Fully saturated tests compare cold still air with warm windy air and require continued drainage at the same rate. Neither the fixture duration nor its required ordering was changed.

## Weather in play

I read the official accounts and captions below. The Orra comparisons are checks to make in gameplay. No clips, screenshots or new builds were assessed here.

| Evidence | Orra comparison and limit |
|---|---|
| **Death Stranding 2** · [Sachie Kobari’s PlayStation hands-on, natural hazards](https://blog.playstation.com/?p=404503) describes heavy rain flooding river crossings. | At Lily Quay, compare the same approach before rain, at peak flow and after recession. A wet deck alone gives no reason to change routes. The report establishes a consequence and gives no water-level formula. |
| **Death Stranding 2** · [Kojima Productions](https://www.kojimaproductions.jp/index.php/en/deathstranding2_feb_announce) identifies sandstorms as travel hazards. [PlayStation’s storm example](https://www.playstation.com/en-us/games/death-stranding-2-on-the-beach/) places the traveller inside one. | Check that the approaching gust reaches rain streaks and yew tips together. YewWind reads Sky::outside on a weather revision. A push confined to City::climate would miss it. The sources give no gust speeds or branch physics. |
| **Bloodborne** · [Producer Masaaki Yamagiwa on Cainhurst](https://blog.playstation.com/archive/2014/11/20/new-bloodborne-environments-characters-weapons-unveiled) describes a frozen castle identifiable across a foggy lake. | During the rain–sleet–snow transition, keep the far chapel outline legible across the quay. Let snow cover persist during the thaw. Cainhurst supports the visual target only. |
| **Resident Evil Requiem** · [Capcom’s water gallery](https://news.capcomusa.com/2026/07/31/capcom-snapshots-water/) describes Grace standing in rain in the opening. | At an arcade threshold, check rain stops under cover while the surface stays wet. Compare subsequent drying in warm wind and cold still air through Coating::advance. The community image caption establishes no thermal model. |


## Verification

The first run of the full-day test caught an inconsistency at the origin. The regional rainfall curve supplied the mast before the storm enhanced local rainfall. The reference mast now reads the same outdoor field as the rest of the city. The [climate fixture](tests/ClimateTest.cpp) checks this identity across a full 518,400-step cycle. [SoundTest](tests/SoundTest.cpp) checks the listener projection, repeated publications and partitioned audio blocks.

Samples from the native test on this pass follow. Values from the four-station sweep are sampled maxima.

```text
518400 ticks, max light delta 0.00001586, phase delta 0.001478
Four stations, 48 flashes, wind 13.880 m/s peak, 0.0416 maximum change, RH 35.5 to 100.0%
 100 s day 0.00 fog 0.00 rain 1.00 sleet 0.00 snow 0.00 cover 0.00 wet 0.75 air 7.89 C
 144 s day 0.00 fog 0.46 rain 0.00 sleet 0.61 snow 0.39 cover 0.00 wet 1.00 air -0.57 C
 174 s day 0.00 fog 0.98 rain 0.00 sleet 0.00 snow 1.00 cover 0.57 wet 1.00 air -3.00 C
 215 s day 0.00 fog 0.71 rain 0.00 sleet 0.00 snow 0.00 cover 0.79 wet 1.00 air 1.13 C
 270 s day 0.00 fog 0.00 rain 1.00 sleet 0.00 snow 0.00 cover 0.00 wet 0.74 air 14.92 C
2180 s day 1.00 fog 0.00 rain 0.00 sleet 0.00 snow 0.00 cover 0.00 wet 0.00 air 27.98 C
Mast flash 0.900, wind 6.86 m/s. Fair 27.98 C RH 35.54%, snow -3.00 C RH 99.88%, thunder at 343 / 1029 m
```

The separate one-writer, one-reader ThreadSanitizer check finished with the following output.

Listener publications 200000, distinct observations 100526


## Visual and audio review

Review commands use native 3840 × 2160, software rays, the scripted input path and the same district sound mixer as the running application. The dates, shot IDs, end positions and timings remain in the linked records. Test films use the original takes. There is no post-production illumination, title or replacement sound.

[The first storm walk](../Previews/Reviews/Environment/BellStorm05.mp4) uses `--climate 104 --walk --frames 480`. In the first second the birds leave the street and the wind takes the hair to the right. The wet street reflects the wall lamps. Rain streaks are weak at normal review size. No visible discharge or peak brightness change occurs at frame 32. This build precedes the optical integration, local wind gain in the mixer and the revised runoff rate. Thunder is audible as a low onset and diminishing low roll, with limited sense of separate channel sections. The 2.4–2.5 s bin is the first obvious rise. The verified AAC peak is 0.07551. An audition of the first six seconds used a mono downmix. [Decoded measurements](../Saved/OrraMetal/Environment/BellStorm05-overtime.txt) use both channels of the untouched stereo file.

The exterior case had 4,256 particle births and at most 497 particles simultaneously. Physics CPU p95 was 0.10 ms. GPU p95 was 57.654 ms, peak 93.944 ms on frame zero, with **all 480 frames over 33.33 ms**. Metal held 2603.7 MiB, sampled process peak 3765.7 MiB. Total time including export was 35.422 s. Timing the export cannot establish presented frame rate. The separate [window attempt](../Saved/OrraMetal/Environment/Live-BellStorm05.log) recorded an unexposed view, zero submissions and zero presentations.

At the same weather phase and build, frames 28, 32 and 41 show a sealed amber-lit collector at −1024 cm. The sewer test counted zero particle births. Across the quay, building windows and lamps outline a dark player silhouette. More separation is needed between her coat and the water. These are different scenes and controls, so the difference in GPU cost cannot be attributed to one render feature.

| Take and receipt | Build | GPU median / p95 in ms | Frames over 33.33 ms |
|---|---|---|---|
| [BellStorm05](../Previews/Reviews/Environment/BellStorm05.mp4) · [proof](../Saved/OrraMetal/Environment/BellStorm05.proof) · [log](../Saved/OrraMetal/Environment/BellStorm05.log) | e2850ec2 | 45.157 / 57.654 | 480 of 480 |
| [Site3-BellStorm05](../Previews/Reviews/Environment/Site3-BellStorm05/0032.png) · [proof](../Saved/OrraMetal/Environment/Site3-BellStorm05.json) · [log](../Saved/OrraMetal/Environment/Site3-BellStorm05.log) | e2850ec2 | 20.900 / 25.999 | 1 of 42 |
| [Site9-BellStorm05](../Previews/Reviews/Environment/Site9-BellStorm05/0032.png) · [proof](../Saved/OrraMetal/Environment/Site9-BellStorm05.json) · [log](../Saved/OrraMetal/Environment/Site9-BellStorm05.log) | e2850ec2 | 24.141 / 25.660 | 1 of 42 |
| [QuayGust05](../Previews/Reviews/Environment/QuayGust05.mp4) · [proof](../Saved/OrraMetal/Environment/QuayGust05.proof) · [log](../Saved/OrraMetal/Environment/QuayGust05.log) | 9f1cdb28 | 19.612 / 22.097 | 1 of 180 |
| [ConduitStorm05](../Previews/Reviews/Environment/ConduitStorm05.mp4) · [proof](../Saved/OrraMetal/Environment/ConduitStorm05.proof) · [log](../Saved/OrraMetal/Environment/ConduitStorm05.log) | 33057c01 | 24.032 / 26.670 | 1 of 360 |

The new two-band wind response preserves the original still-air ambience. Level checks use the same district and filters. Lily Quay wind RMS calm 0.007487, 5 m/s 0.009428, capped 0.013169.

The six-second ConduitStorm05 walk at site 3 uses the same initial weather and the revised runoff model. Its decoded stereo RMS over 0–2, 2.4–3.4 and 5–6 seconds was 0.002808, 0.010019, 0.003147. Bell Street and the conduit have different ambience, ear positions and room reflections. The fixed-receiver sound test isolates the effect of cover.

The 30 Hz floor remains unproven in live play and was missed in the exterior GPU timings. Water, low-light material readability, the fine rain and the scale of repeated forms remain below the reference bar. The joint take below repeats the walk with the new optical implementation. No device, power or login settings were changed.


## Joint optical and sound pass

[Bell Street with lightning and thunder](../Previews/Reviews/Environment/BellStorm06.mp4) repeats the 480-frame 4K walk with the [channel generator](Lighting/Channel.hpp), [optical response](Lighting/Storm.metal), local wind gain and separate evaporation. The storm begins the take at 104 seconds. The first strike occurs 0.5 s later. Compare frames 29, 32 and 39. The first film and the second also differ in other engine changes, so differences between the two builds do not isolate the cost of the bolt.

[BellStorm06](../Previews/Reviews/Environment/BellStorm06.mp4) on f615293a recorded 94.458 ms median, 131.128 ms p95, 480 of 480 GPU durations over 33.33 ms. [Proof](../Saved/OrraMetal/Environment/BellStorm06.proof) and [timings](../Saved/OrraMetal/Environment/BellStorm06.log).

[Site3-BellStorm06](../Previews/Reviews/Environment/Site3-BellStorm06/0032.png) on f615293a recorded 32.960 ms median, 41.721 ms p95, 20 of 42 GPU durations over 33.33 ms. [Proof](../Saved/OrraMetal/Environment/Site3-BellStorm06.json) and [timings](../Saved/OrraMetal/Environment/Site3-BellStorm06.log).

[Site9-BellStorm06](../Previews/Reviews/Environment/Site9-BellStorm06/0032.png) on f615293a recorded 46.303 ms median, 57.685 ms p95, 40 of 42 GPU durations over 33.33 ms. [Proof](../Saved/OrraMetal/Environment/Site9-BellStorm06.json) and [timings](../Saved/OrraMetal/Environment/Site9-BellStorm06.log).

[Frame and audio measurements](../Saved/OrraMetal/Environment/BellStorm06-overtime.txt) from the original AAC and picture streams. Downsampled mean luma in code values is a timing diagnostic. The brightness measurement alone cannot show the channel, distinguish local cover or verify artistic quality.

```text
25=40.309 26=40.232 27=40.326 28=40.216 29=40.346 30=40.210 31=65.029 32=104.584 33=103.768 34=99.371 35=91.632 36=81.940 37=70.453 38=57.849 39=46.466 40=41.106 41=41.069 42=40.801 43=40.869 44=40.663 45=40.690
Peak abs 0.0752767026424408 RMS 0..2, 2.4..3.4, 7..8 s 0.008217906237455429 0.018735841285535456 0.00700603355067842
```

[Separate presentation attempt](../Saved/OrraMetal/Environment/Live-BellStorm06.log). See the window submission and presentation counts independently of the movie.
