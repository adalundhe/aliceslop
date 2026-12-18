---
name: generative-audio-and-mediums
description: "Use when building adaptive generative music, live FACS/viseme lip-sync, physical acoustic medium transitions (Air/Water/Seawater/Solid/Vacuum), hardware ray-traced acoustics, or partitioned convolution reverb through AudioStudio. Covers sampleMusicalClock(), sampleLipSyncEnvelope(), setListenerMedium(), HardwareRtAcoustics, and PartitionedConvolution."
---

# Generative audio, lip-sync, and acoustic mediums

`engine::api::AudioStudio` (`OrraMetal/Engine/API/AudioStudio.hpp`, config `OrraMetal/Engine/Config/API/audio_studio_config.json`) pairs OrraMetal's spatial audio, procedural foley, HRTF ambisonics, dynamic mixing, and three lock-free Frontier audio engines. Every real-time DSP render and analysis callback is strictly zero-allocation and lock-free.

## Core audio modules

| Module | Header (`OrraMetal/Engine/Audio/`) | Capabilities |
|---|---|---|
| Generative Music, Lip-Sync & Mediums | `Frontier/GenerativeMusicLipSyncAndMediumAudio.hpp` | Beat/bar-quantized vertical remix & horizontal transitions, Karplus-Strong/subtractive synth, real-time 15-viseme + FACS speech envelope analyzer, physical `Air <-> Water <-> Seawater <-> Solid <-> Vacuum` acoustic medium transitions (impedance, submersion LPF, bubble resonance, bone conduction, wall surface mass, Doppler slew) |
| Hardware RT Acoustics | `Frontier/HardwareRtAcoustics.hpp` (+ `.metal`) | Metal 3.1 hardware ray-traced early reflections, diffraction, occlusion, and dynamic acoustic portal routing |
| Partitioned Convolution & Vocal Synth | `Frontier/PartitionedConvolutionAndVocalSynth.hpp` | Low-latency uniformly/non-uniformly partitioned FFT convolution reverb plus real-time formant vocal synthesis |
| Spatial, Mix, Foley & HRTF | `SpatialAudioEngine.hpp`, `DynamicMixAndMusic.hpp`, `ProceduralFoley.hpp`, `HrtfAmbisonics.hpp`, `AcousticPropagation.hpp`, `AudioDspGraph.hpp`, `AudioStreamDecoder.hpp` | Unit-safe `MixSnapshot` (`neutral()`, `combatFocus()`, `dialogueFocus()`, `stealthFocus()`), material-driven foley impacts, ambisonic HRTF decoding |

## Beat-locked music, lip-sync, and medium transitions

Enable `GenerativeMusicLipSyncAndMediumAudio` (either via `enable_generative_music_and_lip_sync: true` or `audio.enableGenerativeMusicAndLipSync()`), then read live cross-studio signals with zero allocations:

```cpp
#include "Engine/API/AudioStudio.hpp"
using namespace engine::api;

AudioStudio audio;
(void)audio.initialize(configs);
(void)audio.enableGenerativeMusicAndLipSync();

// 1. Beat / bar quantization clock (feeds Cinema beat-locked cuts & automation)
const auto clock = audio.sampleMusicalClock(); // bpm, beatPhase01, totalBeats, sampleRateHz

// 2. Real-time speech RMS, 15 visemes, and FACS Action Units (feeds FacialRig & Cinema)
const LipSyncEnvelopeSample lip = audio.sampleLipSyncEnvelope();
// lip.rmsEnergy, lip.speechConfidence01, lip.voicedProbability01,
// lip.dominantViseme, lip.visemes, lip.facs

// 3. Acoustic medium transitions (Air / Water / Seawater / Solid wall / Vacuum)
(void)audio.setListenerMedium(
    engine::audio::frontier::AcousticMediumKind::Water,
    /*submersionDepth01=*/ 0.65f);
```

Inside `OrraEngine::stepFrame()` (Phase 6), when `WorldAndWeatherStudio::hydrology()` is active and `ctx.enableAutoMediumSync` is true, `OrraEngine` samples `hydrology()->sampleFlowAtWorldXY(listenerPos)` and switches `setListenerMedium(...)` automatically between `Air`, `Water`, and `Seawater` (`kWaterOceanCoast` / `kCellFlagOceanTidal`), while forwarding live BPM, beat pulses, and `lip.rmsEnergy` straight into `CinemaAndAutomationStudio`.

## Physical medium transitions (Air, Underwater, Wall)

`GenerativeMusicLipSyncAndMediumAudioConfig` (`OrraMetal/Engine/Config/Audio/Frontier/generative_music_lip_sync_and_medium_audio_config.json`) models each medium from physical acoustics rather than ad-hoc EQ presets:

- **Air**: `air_speed_of_sound_mps` (`343.0`), density (`1.2041 kg/m^3`), humidity, temperature.
- **Underwater / Seawater**: `water_speed_of_sound_mps` (`1480.0`), density (`998.2 kg/m^3`), salinity/pH, `underwater_submersion_cutoff_hz` (`550 Hz`), bubble resonance, and bone-conduction resonance (`360 Hz`, bandwidth `650 Hz`).
- **Wall / solid transmission**: mass-law attenuation parameterized by `default_wall_surface_mass_kg_m2` (`60.0 kg/m^2`), slewed cleanly over `medium_param_slew_ms` (`15 ms`) to prevent clicks.

## Bench labs and verification

- Bench labs (no game launch): `bench { lab: "rooms", settings: true }`, `bench { lab: "foley", settings: true }`, plus audio labs listed by `bench {}`.
- Tests: `GenerativeAudioAndLipSyncTest`, `FrontierAudioNextGenTest`, `DecimaAudioUpgradeTest`, `SpatialAudioResponseTest`.
