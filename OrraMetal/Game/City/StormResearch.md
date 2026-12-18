# Thunder over Saint Orra

14 December 2026 · Environment research for a 20 × 15 km fictional city. The geographic analogues are London and southern England. The project establishes the industrial city, a quay and underground conduits. It does not establish a particular historical weather station. This note reports archival text, published observations, numerical conversions and proposed design separately. This is a pre-implementation study. For the adopted measurements, rates and differences including the 343 m/s acoustic convention see [Air over the estuary](WeatherField.md).

## A storm from the period

Charles Harding's [Thunderstorm in London, Nature 36, 397, 25 August 1887](https://www.nature.com/articles/036397a0) describes 17 August. The available article preview contains the sequence, station falls, timed measurements by Wallis and a pressure reading. Harding reported a shallow depression near 29.7 inHg at its centre, approximately 1006 hPa. A single central pressure cannot recover the shape or wind field of that depression.

| Local time as reported | Observation | Implication for a moving scene |
| --- | --- | --- |
| 17:30 to 18:00 | Distant thunder, then the storm reached the southern suburbs | An approaching source can be audible beyond the rain curtain. |
| About 18:10 to 18:30 | Heaviest rain at Brixton Hill. Heavy rain reached Camden Town at 18:30. | Even a severe event has different onset times. Brixton lacked an observer during the burst, so the station total cannot be divided by 20 minutes to obtain a measured rate. |
| 18:30 to 20:00 | The most intense electrical phase. Flashes sometimes only seconds apart. Thick cloud made the late afternoon dark. | First reduce ordinary sky fill under the moving cloud. Let some flashes illuminate cloud without drawing a ground channel. Distinguish flashes separated by seconds from individual strokes in one flash. |
| 21:30 to 22:00 | Thunder ceased before the last distant light was seen. | In the departing phase show occasional light beyond the local rain footprint. Listener distance and obscuration determine what is heard. |

The storm lasted about 4½ hours across London. At 20 story seconds per simulation second, that would be 810 s, spanning more than two of the current 360 s weather loops. The 90-minute intense phase alone would be 270 s. Use sections of the observed sequence when retaining the existing loop. Do not label a single loop a reconstruction of the whole event.

### Rainfall actually reported

| Site | Inches, whole storm | Converted mm |
| --- | ---: | ---: |
| Brixton Hill | 2.02 | 51.31 |
| Camden Town | 1.42 | 36.07 |
| Clapham | 0.97 | 24.64 |
| Greenwich | 0.54 | 13.72 |
| Westminster | 0.50 | 12.70 |
| East Finchley | 0.16 | 4.06 |

The wettest and driest of these six available reports differ by a factor of 12.6. These are sparse station totals. They establish strong spatial variation without uniquely determining a cell radius, propagation speed or map of rain intensity.

| Camden Town interval | Depth in mm | Mean rate in mm/h | At 20× in simulation s |
| --- | ---: | ---: | ---: |
| 19:00–20:00 | 31.496 | 31.496 | 180 |
| 19:00–19:30 | 11.430 | 22.860 | 90 |
| 19:30–20:00 | 20.066 | 40.132 | 90 |
| 19:42–20:04 | 16.764 | 45.720 | 66 |
| 19:45–19:55 | 12.700 | 76.200 | 30 |

Rate is depth divided by the measurement interval. The intervals overlap and the 22-minute series extends beyond the hour. The ten-minute burst alone accounts for 40.3% of the hour. Its rate is a ten-minute mean. Neither instantaneous maximum nor drop count was recorded.

**A design calibration if retaining existing water balance.** The current CoastalShower resource has peak 25.2 mm/h. The historic ten-minute mean is 3.02 times this ceiling. To preserve the shape of that hour within the current cap, divide each interval rate by 76.2. The first half hour averages 0.30. During the second half hour use one 30 s core at 1.00 and leave 60 s of shoulders averaging 0.29. That shoulder average follows from subtracting the measured ten-minute depth from the second half-hour total. Assigning uniform shoulders or easing their edges is an authoring choice. The resulting full hour supplies about 10.42 mm at the existing peak, far short of the recorded 31.50 mm. Preserve area when smoothing if using this as a fixture. The 22-minute interval is a separate constraint and cannot be reproduced exactly from those three averages.

The [Paddington Medical Officer of Health report, 1896, Table VII](https://wellcomelibrary.org/moh/report/b18245158/130) reproduces Greenwich observations from the Registrar-General. It gives 17 days with thunder and 16 with lightning in 1896, including seven and eleven respectively in the third quarter. The year had 163 days with some rainfall, seven days with snow and 43 with fog. Annual prevailing direction is marked southwest. The thunder counts for 1894 and 1895 were 19 and 15. These are station reports with separate phenomena and possible overlap. Avoid treating every rain event or foggy morning as electrically active. Some numerical fields in the digitized table have apparent lost decimal points. This note does not calibrate wind speed or temperature from those ambiguous entries.

## Storm translation, air temperature and rain extent

[Clark et al., The evolution of an MCS over southern England, Part 1, §§3–7, Table 1 and Figs. 11–15](https://eprints.whiterose.ac.uk/id/eprint/80119/1/The%20evolution%20of%20an%20MCS%20over%20southern%20England.%20Part%201%20Observations.pdf) follows an organized mesoscale convective system on 25 August 2005. The study combines radar, station observations, atmospheric profiles and satellite data. It describes the removal of a stable layer, a surface cold pool, multiple lines of convection and new cells forming ahead. A coherent moving envelope with growing and dying rain cells fits that observation. Repeating the same uniformly wet sheet everywhere only translates one signal.

- At the leading edge, the station regression gives 15.1 m/s from 276°. The temperature minimum propagated at 13.2 m/s from 278°. The minimum generally followed the fastest cooling by 20–40 minutes, equivalent to 60–120 s at 20×. The authors note spatial scatter and changing propagation. Their convention gives the direction of origin.
- Among the stations, Woodlands Farm registered 3.8 °C potential-temperature change and 0.5 hPa pressure change. Chilbolton had 6.5 °C and 0.9 hPa. Chilworth had 7.6 °C and 1.7 hPa. These are near-surface potential-temperature changes through one storm. The pressure and temperature extrema were not always simultaneous.
- The radar captions report peak rates above 32 mm/h. Observations of strong low-level flow near the leading edge refer to a jet hundreds of metres above the ground. Do not copy the 18 m/s radial radar velocity into a street-level actor's local wind.
- The current lag in `Sky::outside` uses −0.000011 and +0.000027 simulation seconds per world centimetre. Along the front normal this gives 343 m per simulation second, or 17.15 m/s on the 20× weather clock. The projected delays at opposite world corners are ±31.25 s. A plane crossing those corners therefore takes 62.5 simulation seconds. That order of speed is credible by comparison with Clark's case. The direction from the southeast is an independent choice. At 15.1 m/s and the same direction, the extreme lag would increase to about 35.5 s, beyond the old ±32 s clamp. A hard clamp would freeze arrival gradients in the corners.
- The 44–326 s outdoor support interval in the reviewed code leaves 34 s at the trailing edge. A ±35.5 s propagation delay could carry the tail over the 360 s seam. Preserve continuity with a neighboring event evaluation or equivalent bounded wrap treatment. Also preserve the first 12 s where the local Timeline can skip work. These constraints matter when changing speed. There is no need to retime the established day.

The [DYMECS project, Fig. 3 and discussion](https://centaur.reading.ac.uk/39369/1/bamstwocol.pdf#page=5) compares 20 April and 25 August 2012 UK radar data with simulations. Its life-cycle analysis retained features above 4 mm/h across at least 4 km² for at least 30 minutes. These are **study selection thresholds**, equivalent to a circular footprint of radius 1.13 km and a 90 s lifetime on this weather clock. They are neither median cell size nor a requirement to suppress smaller showers. The paper also shows how coarse models can lose short-lived structure.

**Candidate mapping.** For a distinguishable local core, test an authored 1.5–4 km radius of heavy precipitation within a broader cloud band, with variable intensity across the track. At 15.1 m/s and 20× the 3–8 km central chord passes in about 10–26.5 s. The cell can live much longer than a particular receiver's local rain. A full 30 s burst at this speed needs roughly 9.1 km along track or local intensification and regeneration. Offset the broader cloud shadow and gust edge from the rain core. The published case supports separating processes. It does not prescribe these radii or local offsets.

The nightly 18 to −3 °C swing, mixed sleet and snow and rapid thaw in the existing display loop are a deliberate compression across weather regimes. Clark's storm provides no evidence for 21 °C of summer storm cooling or inevitable snow. Keep the ordinary mixed-phase sequence and test an electrical episode on an earlier warm shoulder or later warm shower. A cold electrical storm needs its own evidence. A static sky trial must remain independent.

## Wind in the open and between buildings

The [Met Office Heathrow station, 1991–2020](https://www.metoffice.gov.uk/research/climate/maps-and-data/location-specific-long-term-averages/gcpsveqyg) gives an August mean wind at 10 m of 6.91 kn, about 3.55 m/s. January is 8.15 kn, about 4.19 m/s. August average daily maxima and minima are 23.40 and 14.06 °C, with 52.78 mm monthly precipitation and 8.43 days at or above 1 mm. These are modern long-term means at an exposed London site. They give scale and seasonality. A Victorian street is a different setting, and an ordinary August mean is no measure of a particular thunderstorm.

The [Met Office measurement method](https://weather.metoffice.gov.uk/guides/observations/how-we-measure-wind) samples every quarter second, uses the greatest three-second average to characterize a gust, and uses a ten-minute average for overall wind. These are reporting intervals. A gust need not last exactly three seconds. Meteorological directions specify where air comes from. In axes +X east, +Y north, a bearing θ clockwise from north maps to velocity `−speed × (sin θ, cos θ)`. Verify the engine's axis convention before using a reported direction.

[DAPPLE, field campaigns in Westminster, 2003–04, IAUC newsletter, Fig. 1 and results](https://urban-climate.org/wp-content/uploads/2023/02/IAUC007.pdf#page=4) reports measurements at the Marylebone Road and Gloucester Place intersection. Streets were about 38 and 20 m wide amid buildings 10–40 m tall. Up to eleven three-component instruments at 1.5–180 m sampled turbulence at 20 Hz. The investigators distinguish along-street flow from cross-street forcing of a recirculation. [University of Surrey field record](https://www.urbanfluidmechanics.org/data-portal/dapple-epsrc-pollution-hotspots-at-marylebone-road-intersection-in-lon/) identifies the site and campaign. I inspected the report and catalogue, without reprocessing sensor traces.

An authored exterior base of 2–4 m/s and a trial gust of 6–9 m/s would make a useful two-state comparison for exposed quays. These are test choices. The current fully developed horizontal wind before oscillations is about 2.78 m/s. Retain physical m/s for cloth, water, plant and particle response. If street geometry modifies flow, use along-street projections and sheltered sides, then compare quay, lane, court, arcade and nave at the same moment. Avoid cold-dependent wind as the sole driver of a warm storm. Use the existing local shelter and physics ownership. Three-second gust averaging does not justify a new update loop.

## Electrical and acoustic timing

[Hayward et al., A regional lightning climatology of the UK and Ireland](https://research-portal.uea.ac.uk/en/publications/a-regional-lightning-climatology-of-the-uk-and-ireland-and-sensit) combines three location networks for 2008–2019, including both cloud and ground flashes. Southeast England's summer activity extends from April to August. The southern coastal region has a shorter May–July season. Inland afternoons are pronounced, with stronger relative overnight or early-morning activity on the south coast and Channel. A dark quay episode is plausible as a design choice. The study's regional densities do not supply a per-second probability for one active cell.

| Data and timing scale | What a scene can use |
| --- | --- |
| [Saba et al., 2006, high-speed video](https://agupubs.onlinelibrary.wiley.com/doi/abs/10.1029/2005JD006415). 233 negative cloud-to-ground flashes in 27 Brazilian storms. 20% single stroke, 3.8 strokes per flash on average. The geometric mean of 608 intervals between strokes was 61 ms. | A flash may be solitary or have irregular returns. About 61 ms spans 7.3 samples at 120 Hz, 3.7 frames at 60 Hz or 1.8 at 30 Hz. Keep microtiming independent of the accelerated weather clock. |
| [Schulz et al., Austrian network, Fig. 15](https://agupubs.onlinelibrary.wiley.com/doi/10.1029/2004JD005332). Negative flashes with two strokes had a 68 ms geometric mean interval, compared with 34 ms for 15 strokes. Detection and grouping influence the estimates. | Independent European evidence for variation. Fixed pulse spacing and a repeated two-flash motif can make the entire city look synchronized. |
| [Poelman et al., 2021, Table 1 and Figs. 1–3](https://nhess.copernicus.org/articles/21/1909/2021/). Combined single-stroke share 32.1% and mean multiplicity 3.67. In the multiple-stroke duration analysis excluding US data, median duration was 313 ms and mean 371 ms, including a continuing current if present. | Retain both isolated and clustered flashes. Several tenths of a second is a possible full sequence, never a measured hold time for peak brightness. Differences from Saba show that one fraction cannot be universal. |
| [Lacroix et al., 2018, §§2–3 and Fig. 2](https://agupubs.onlinelibrary.wiley.com/doi/full/10.1029/2018JD028814). Twenty-seven natural flashes from three southern French storms. Acoustic reconstruction over 0.3–20 km and a 0.1–180 Hz analysis band used straight paths with 340 m/s sound speed. One event includes intracloud sources around 4–6 km altitude. | Use source height and distance. A low, nearby portion and a distant or higher portion can produce separated arrivals from one event. The analysis bandwidth is an instrument and study limit. It does not define a complete audio filter. |

**Design timing.** Keep the flash location and time independent of camera and listener. A bounded event can carry stable identity, world-centimetre source positions, pulse times and relative energy. The cloud front can move on while already emitted light and sound refer to those positions. Lighting should integrate the pulse over the presented interval, with authored brightness, cloud diffusion and exposure response. Do not make a short impulse depend on being sampled at precisely one frame. Modulate exterior irradiance independently of the solar direction and preserve cover. A nave window can receive exterior light while an underground bend stays dark.

For a stationary listener and the paper's constant-speed approximation, `delay_s = length(sourceCm − earCm) / 34000`. Values below are calculations using that convention. A moving listener may be approximated at emission or checked against the expanding wavefront. Record the chosen approximation. Freezing the listener for a long delay can misplace sounds after a sprint or travel.

| Slant distance | Arrival delay | Rounded sample offset at 48 kHz |
| ---: | ---: | ---: |
| 340 m | 1.000 s | 48,000 |
| 1 km | 2.941 s | 141,176 |
| 3 km | 8.824 s | 423,529 |
| 8 km | 23.529 s | 1,129,412 |

An event 1 km horizontally away with an additional luminous segment 4 km up has an upper-path distance of about 4.12 km. An authored second lobe there would arrive after 12.13 s, even though its ground-level counterpart arrived after 2.94 s. A diffuse cloud-only event should not automatically receive a ground-level crack. Path spread, room response and amplitude are separate decisions. These times are not a measured Saint Orra recording.
