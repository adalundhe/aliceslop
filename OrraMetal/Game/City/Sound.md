# Saint Orra · first environmental sound pass

[Sound.hpp](Sound.hpp) generates stereo samples at 48 kHz from seeded noise, filters and oscillators. Ordinary windowed play owns the AVAudioEngine endpoint. Review and scripted tests do not open an output device. R records inputs while live sound continues. Each export regenerates ambience using the same listener and mixer. MP4 uses stereo AAC at 192 kb/s, MOV uses stereo float PCM. The mix starts from the first recorded scene with fresh filter state. Echoes from before the take are absent, and a reply already visible at the start can sound again. The audio thread reads a 36-byte listener snapshot and never advances the game. See [Rain and the street](RainAndStreet.md) for the separate rain impact voice and shelter response. See [Thunder](Thunder.md) for the single-writer publication and shared 48 kHz waveform.

Wind moves in two bands. Each of the eleven district labels selects a wind level, a resonant frequency and the strength of two damped reflections. A ceiling less than 8 m above the player reduces the incoming wind to 24%. A nearby gas fixture adds a directional hiss. A short bell with six decaying partials marks the rising edge of the visible reply glow. Holding that glow keeps the same stroke. The cue signals a window, and the encounter rules still determine whether an answer succeeds.

These are artistic settings. Cover uses the collision ceiling. The strongest gas fixture within 10.5 m supplies the hiss, with a 3.9 m vertical cutoff from an ear height of 1.52 m. Walls do not block it. Stereo direction follows camera yaw. Controls are sampled per draw, so a stalled view can miss a brief cue. There are no recorded samples, footsteps, voices or soundtrack in this pass.

### Wind from the weather field

[Komatsu et al.](https://www.jstage.jst.go.jp/article/souonseigyo1977/24/4/24_4_268/_article/-char/en) measured sounds around six types of trees. Their abstract reports a close relationship between wind speed and level over ten-minute intervals. This motivates the direction of the response. It gives no calibration for the soundtrack of a stone quay.

The existing district ambience retains its own colour and fluctuation. A listener now samples local wind at ear height, including the wind shadow under a roof. One spare half byte in the room selector stores wind speed to the nearest m/s, capped at 15. A linear amplitude multiplier of 1 + 0.055 × speed drives the existing smoothed gain. This preserves the calm mix and adds at most 5.23 dB at the input. No absolute SPL or tree-specific acoustic measurement is implied. Thunder uses separate cover and distance terms.

## Movie synchronization

[Capture.hpp](Capture.hpp) adds 800 stereo frames for each 60 Hz picture. An isolated simulation pass derives the listener state for each frame. It has no save permission, render submission or GPU uploads. The subsequent render checks its own listener against those cues. The mixer supplies audio as soon as the writer accepts it. Requiring both streams to advance in lockstep stalled the first integrated H.264 test. See [Apple’s interleaving notes](https://developer.apple.com/documentation/avfoundation/avassetwriterinput/isreadyformoremediadata).

The historical eight-second `Saint-Orra-Listening-O.mp4` export, unavailable in this checkout, decoded with 480 video pictures and 384,000 stereo frames starting at zero. `python3 OrraMetal/tests/Movie.py Previews/Saint-Orra-Listening-O.mp4 480` checks every presentation time, track lengths, format and sample limits. The mixer is quiet. Checking samples cannot establish whether the mix is convincing.

## Offline checks

Run [SoundTest.cpp](tests/SoundTest.cpp) from the project root without opening an audio device.

```sh
python3 Tools/serial-unreal.py bash OrraMetal/build.sh Saved/OrraMetal/SoundTest
python3 Tools/serial-unreal.py Saved/OrraMetal/SoundTest
```

With Sound.hpp `a828493eb42a` and SoundTest.cpp `124ea493bbd9`, the fixture passed at both `-O2` and `-O3`. Values are linear sample amplitudes relative to full scale. Wind measurements use the left channel from 1 to 2 seconds, without a lamp or bell.

| Fixture | Result |
|---|---|
| Bell Street wind, open and covered RMS | 0.006434 and 0.001628 |
| Quay, chapel and covered conduit RMS | 0.007487, 0.002164 and 0.000360 |
| Left bell, first 250 ms RMS after subtracting the same wind bed | 0.035971 left and 0.013414 right |
| Left bell at 3–4 seconds RMS | 0.001530 |
| 48 rapid control changes, 4,093 frames each | Peak 0.082763, largest adjacent step 0.024242 and largest step at a control change 0.017960 |

The same commands produced exactly equal samples across uneven callback sizes. The Objective-C++ endpoint passed an ARC syntax check. Device output, turn direction in play, audio latency, interruptions, start and stop transients and listening quality still require live checks.
