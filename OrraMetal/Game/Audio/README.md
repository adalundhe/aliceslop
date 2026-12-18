# Sound in play and capture

The session constructs one `SoundProfile` from its `projectRegistry`. The AVAudioEngine listener, movie planning copy, image pass and movie mixer use that snapshot. The mixer never reads the registry during a callback.

| Source | Active consumer |
| --- | --- |
| [Sound](../Config/Audio/sound_config.json) | `SoundListener::Scene` samples the district, nearby lamps, cover and weather. `SoundDSP` applies the district gains and sends the reply spectrum to the native modal bank. |
| [Rain](../Config/Audio/rain_sound_config.json) | `RainRoom::hear` projects shelter and open water. `RainVoice` shapes both channels. |
| [Thunder](../Config/Audio/thunder_sound_config.json) | `ThunderCue::project` places the arriving front. `ThunderVoice` starts at its current source sample. |
| [Spatial audio](../../Engine/Config/Audio/spatial_audio_engine_config.json) | [SpatialAudioEngine](../../Engine/Audio/SpatialAudioEngine.hpp) owns voice allocation, directional delay, head shadow and the common room return. |

To change a project setting, mirror its source under `Game/Overrides`. For example, `Game/Overrides/Engine/Config/Audio/spatial_audio_engine_config.json` can contain only `{"default_reverb_wet_mix":0}`. A session override wins. The engine rate must match the 48,000 Hz impact and storm timeline. Each 60 Hz picture carries 800 stereo samples. A device converts the resulting stream to its hardware format.

The reply graph latches eligibility at simulation time. A first-frame strike plays once. A take ignores strikes predating its opening. The native bell uses the six authored frequencies, amplitudes and per-sample decays. Its direction comes from the graph's listener-relative pan. Weather, wing pairs, gas and material contacts already provide stereo samples. They enter the same room once, retaining contact offsets, surface IDs, stress and wet response. Drops on the camera filter enter after the room.

This replaces the unused bridge and its synthetic impact commands, the local bell bank and the cross-fed room delays. The native room response changes the sound of late returns. Frontier ray-traced acoustics would need a matching metre-space scene, material assignments and emitter histories during simulation-only movie planning. The game currently provides neither recorded room impulse responses nor a vocal performance track.

[SpatialAudioResponseTest](../../tests/SpatialAudioResponseTest.cpp) exercises the engine directly. [MigratedSoundTest](../../tests/MigratedSoundTest.cpp) compares samples across movie and device block sizes, changes session controls, checks unchanged cues and removes required files from a temporary project. Device listening and decoded movie checks remain separate from CPU evidence.

## Verification on 16 December 2026

The coordinator serialized the checks through `Tools/serial-unreal.py`. The saved engine preimage rounded the two longest reply decays to 0.99997002. A 100 ms pre-delay left the first return at sample 1,307 at 48 kHz and sample 4,092 at 192 kHz. A 37-frame device callback diverged from 800-frame movie blocks at sample 4,800. The engine now reserves the full stereo pre-delay outside the callback, preserves stable modal poles and retires quiet modes on fixed 256-sample boundaries.

Build `f9bf854c6e0a` ran a three-second scripted live window at 1280 × 720 on Apple M5 Max. The device callback produced 147,456 frames (3.072 s), peak 0.02513643 and zero errors. The take rendered 144,000 frames for the 360 simulation ticks, peak 0.02514734. Each path processed one room command. The [movie](../../../Saved/OrraMetal/Integration/Smoke.UZqKIt/live.mp4) decoded to 180 consecutive pictures and 144,000 stereo frames with an AAC peak of 0.02436. The [live log](../../../Saved/OrraMetal/Integration/Smoke.UZqKIt/live.log) records 65 presentations and missed display cadence. The callback counts reflect elapsed device time. They establish signal delivery, without comparing physical speaker output or measuring latency.
