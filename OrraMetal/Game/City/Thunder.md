# Thunder over the estuary

## Arrival

[SoundListener::Scene](Sound.hpp) reads the same acoustic arrival for live play and a take. It queries `city.thunder(ear)` 152 cm above the player, pans against camera right and uses `city.climate(ear).sheltered` for rain cover and underground passages. Weather owns propagation. The listener adds no second speed-of-sound delay. Zero ID, zero strength, pre-arrival time and expired rolls yield an empty cue. A repeated ID continues the active voice.

[ThunderRoll.json](Graph/ThunderRoll.json) supplies the native listener graph. The authored gain before panning is 0.26 × strength × 1050 / (1050 + distance in metres). A roof multiplies it by 0.40. Right-channel power covers 8–92% of the pair as the source crosses the listener. A vertical direction stays centered. The sharp component falls off faster with distance and cover. The duration grows from 64% to 100% of the storm resource window over 0–3.2 km. For a six-second window this gives 3.84–6 seconds.

## Source evidence

- [Environment and Climate Change Canada, channel diagrams and explanation](https://www.canada.ca/en/environment-climate-change/services/lightning/science/how-thunder-sounds.html) describes distinct claps and rumbles from differently oriented parts of a channel, delayed arrivals and greater loss at high frequencies. This informed a direct front, a second softer front and an extended low roll. The two-front timing is authored. No measured waveform was copied.
- [Lacroix et al., 2018, Fig. 10 and conclusions](https://agupubs.onlinelibrary.wiley.com/doi/full/10.1029/2018JD028814) examined 36 return-stroke signals from 27 flashes with analysis through 180 Hz. Their neighboring events had broad spectra. They report lower spectral center and energy at greater distances. The distance law in the graph is a bounded listening mix. It does not calibrate physical pressure or reproduce the paper's fitted energy law.
- [Johnson, section 4.3 and Fig. 4.17](https://www.nmt.edu/academics/ees/theses/2013t_johnson_rl.pdf) describes 20 Hz bands, with most observed cloud-to-ground energy below 200 Hz and most intracloud energy below 100 Hz. The synthesis emphasizes low bands and reserves faster changes for the onset. I read text and figure descriptions. I did not audition recordings or measure a synthesized spectrum.

## Sound and delivery

[ThunderSound.hpp](ThunderSound.hpp) generates original noise from strike ID and absolute sample index. Three difference signals use knot spacings of 343, 159 and 73 samples at 48 kHz. A slower envelope varies their level. Two finer bands use 17 and 5 samples between knots during the fronts, which end within 215 ms. The second front peaks 46–171 ms after onset. The pressure rise spans 1.5–19 ms before the common 2 ms entrance fade. The district reflections and existing limiter receive the thunder alongside the other sounds. The weather stream never consumes the wind or bell random state.

One voice is active at a time. No extra simulation tick, sample bank, file read, allocation, lock or city call occurs during rendering. A full six-second cue starting at sample zero has at most 288,000 active sample positions, 9,292 band-cell visits that need fresh knots and 27,877 knot hashes including the branch offset. Inactive input skips every sample addition. These bounds are calculated from the source.

The eight-byte room descriptor, 24-byte thunder cue and four-byte rain cue fill one 36-byte immutable snapshot. See [Rain and the street](RainAndStreet.md) for shelter and basin response. The view and the AVAudioSourceNode each own a separate slot. The third slot is exchanged with one lock-free atomic index and a pending bit. Each side releases its old slot and acquires its next one. Multiple view updates before a callback discard superseded images. Only the callback mutates the voice. The scheme requires the existing single writer and single serialized render callback. The owning view must finish the old endpoint before replacing it.

[Runtime.mm](Runtime.mm) retains 2,160 bytes of listener states per recorded second at 60 Hz. [Capture.hpp](Capture.hpp) compares every planned state with its picture pass, then uses the same `SoundDSP::Render` in 800-frame blocks. A take begun mid-roll starts from the rounded sample of the current arrival age, with a short entrance fade. It cannot restore room echoes or pan smoothing from before the take. A held cue runs on the audio sample cursor. A stalled view can miss the beginning of the front. Overlapping strikes, physical wall propagation and source motion within an audio block remain outside this implementation.

See [the verification record](WeatherField.md) for current coverage. A direct device listening session remains outstanding.
