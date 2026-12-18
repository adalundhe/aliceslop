---
name: virtual-production-multiplayer-and-platform
description: "Use when integrating virtual production (SMPTE 12M, LTC/VITC, Genlock, sACN E1.31, OSC #bundle, OCIO), multiplayer VoIP/AOI/lag-comp, GGPO rollback netcode and portal streaming, VideoToolbox BT.2100 PQ video/platform services, or accessibility, haptics, and diegetic UI through ProductionAndPlatformStudio."
---

# Virtual production, multiplayer, media, and platform services

`engine::api::ProductionAndPlatformStudio` (`OrraMetal/Engine/API/ProductionAndPlatformStudio.hpp`, config `OrraMetal/Engine/Config/API/production_and_platform_studio_config.json`) unifies OrraMetal's live production, build daemon, asset cooking, scene editor, multiplayer networking, hardware media encoding, platform services, and accessibility/UI stack. Every subsystem lives in a `std::unique_ptr<T>` and defaults to `false` (`0 B` until enabled).

## 1. LiveLink and Virtual Production

`OrraMetal/Engine/Cinematics/VirtualProduction/LiveLinkAndVirtualProduction.hpp` (namespace `engine::cinematics::vp`, also reachable through `CinemaAndAutomationStudio::enableLiveLink()`):

- **Timecode & Genlock**: SMPTE 12M timecode, LTC / VITC CRC-8 framing, and hardware Genlock phase tracking.
- **OSC 1.0 (`OscPacketCodec`)**: strict 4-byte-aligned OSC messages and `#bundle` packets over non-blocking POSIX loopback UDP (`LoopbackUdpSocket`).
- **Audio-to-FACS (`AudioToFacsDriver`)**: Hann-windowed Goertzel formant/sibilant + onset FACS facial driver for live performance capture.
- **OCIO color (`OcioColorPipeline`)**: `.ocio` YAML-subset loader, ASC CDL v1.2, and `.cube` 1D/3D LUTs with exact 6-tetrahedra barycentric interpolation.
- **Stage lighting DMX (`DmxStageProtocol`)**: Art-Net 4 (`OpDmx 0x5000`) and ANSI E1.31 sACN codecs bridged bidirectionally to `LightingTrackAndAutomation` and `StageCraftLedVolume`.

## 2. Multiplayer VoIP, AOI, and Lag Compensation

`OrraMetal/Engine/Network/Services/MultiplayerVoipAoiAndLagComp.hpp` (namespace `engine::network::services`, `MultiplayerLiveOpsEngine`, pure C++20, zero steady-state allocations):

- **Spatialized Proximity VoIP**: IMA-ADPCM 4-bit / G.711 mu-law codecs, VAD with hangover, adaptive jitter buffer + pitch-repeat/decay/crossfade PLC, routed through `HardwareRtAcoustics`.
- **Dynamic AOI & Server Meshing**: spatial-hash interest management with starvation-free priority accumulators and strict byte budgets, plus a 5-state hysteresis authority handoff guaranteeing `sum(isAuthoritative) == 1` on every tick.
- **Lag-Compensated Rewind & Anti-Cheat**: ring-buffered capsule/sphere hitbox history with linear pose interpolation wired to `BallisticsAndFirearms`, plus deterministic FIPS 180-4 SHA-256 chain digest kinematic validation.

## 3. GGPO Rollback Netcode, Cloud CRDTs, and Portal Streaming

`OrraMetal/Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.hpp` (namespace `engine::network::frontier`):

- **GGPO Rollback**: deterministic input-delay + rollback engine (`max_rollback_frames: 16`, `state_ring_capacity: 64`), redundant input bundling, FNV-1a/SHA-256 desync detection, and a seeded jitter/packet-loss loopback harness.
- **CRDT Cloud Saves & UGC**: convergent LWW-Element-Register, PN-Counter, and Add-Wins OR-Set cloud sync plus HMAC-SHA256 / SHA-256 mod-pack dependency & conflict verification.
- **Predictive Portal Streaming**: velocity-cone and portal-destination CDN prefetch planner, HTTP byte-range cache validation, and atomic zero-hitch double-buffered portal swaps.

## 4. VideoToolbox Media Codec and Platform Services

`OrraMetal/Engine/Platform/MediaCodecAndPlatformServices.hpp` (namespace `engine::platform`):

- **`VideoToolboxHardwareCodec`** (`#ifdef __OBJC__`): live Apple Silicon `VTCompressionSession` + `VTDecompressionSession` + `CVMetalTextureCache` zero-copy NV12 <-> Metal 3.1 compute round-trip supporting H.264, HEVC, and ProRes 422, exact 60 fps `CMTime` PTS, and SDR Rec.709 / HDR **BT.2100 PQ** (`pq_peak_nits: 10000.0`, `sdr_reference_nits: 100.0`) color matrices.
- **`ThermalAndProMotionGovernor`**: hysteresis-guarded state machine reacting to macOS `NSProcessInfo.processInfo.thermalState`, battery mode, and frame pressure to step ProMotion Hz (`120 -> 60 -> 40 -> 30`) without flapping.
- **`UnifiedGamepadRouter`, `CloudSaveConflictResolver`, `PlatformAchievementQueue`**: hot-plug controller routing with DualSense adaptive triggers & gyro fusion, 8-peer vector-clock cloud save conflict resolution (`PreferNewerCausal`, `KeepHigherProgress`, `ManualConflictFork`), and deduplicated achievement rings.

## 5. Accessibility, Adaptive Haptics, Input, and Diegetic UI

- `OrraMetal/Engine/UI/Frontier/AccessibilityHapticsInputAndDiegeticUi.hpp` (screen-reader/TTS hooks, high-contrast/CVD modes, reduced motion, scaled UI, world-space diegetic UI).
- `OrraMetal/Engine/UI/Frontier/VectorSdfAndBidiUi.hpp` (crisp GPU SDF vector UI + bidirectional text layout).
- `OrraMetal/Engine/Input/Frontier/AdaptiveHapticsAndSubframeInput.hpp` (8 kHz sub-frame input timestamps and haptic envelopes).

## Usage and verification

```cpp
#include "Engine/API/ProductionAndPlatformStudio.hpp"
using namespace engine::api;

ProductionAndPlatformStudio prod;
(void)prod.initialize(configs);
(void)prod.enableDiagnostics();
(void)prod.enableMultiplayerServices();
(void)prod.enableMediaAndPlatform();
(void)prod.enableAccessibilityAndUi();

ProductionStepSummary out = prod.step(engine::units::Seconds{ 1.0f / 60.0f }, ProductionStepInput{});
```

Tests: `ProductionAndPlatformStudioTest`, `LiveLinkAndVirtualProductionTest`, `MultiplayerVoipAoiAndLagCompTest`, `RollbackNetcodeAndStreamingTest`, `MediaCodecAndPlatformServicesTest`, `AccessibilityHapticsAndDiegeticUiTest`, `FrontierUiInputTest`, `SceneEditorAndPrefabCoreTest`.
