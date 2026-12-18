#pragma once

#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/Audio/AcousticPropagation.hpp"
#include "Engine/Audio/AudioDspGraph.hpp"
#include "Engine/Audio/AudioStreamDecoder.hpp"
#include "Engine/Audio/DynamicMixAndMusic.hpp"
#include "Engine/Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio.hpp"
#include "Engine/Audio/Frontier/HardwareRtAcoustics.hpp"
#include "Engine/Audio/Frontier/PartitionedConvolutionAndVocalSynth.hpp"
#include "Engine/Audio/HrtfAmbisonics.hpp"
#include "Engine/Audio/ProceduralFoley.hpp"
#include "Engine/Audio/SpatialAudioEngine.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/Units.hpp"
#include "Engine/Materials/MaterialTraits.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::api {

// ============================================================================
// Strict Mirrored Config Schema (`Engine/Config/API/audio_studio_config.json`)
// ============================================================================
struct AudioStudioConfig {
	uint32_t schemaVersion = 1u;
	uint32_t sampleRateHz = 48000u;
	uint32_t maxRtBlockFrames = 512u;
	float defaultImpactRefDistanceM = 1.5f;
	float defaultImpactMaxDistanceM = 60.0f;
	float defaultImpactRolloff = 1.0f;
	float defaultImpactReverbSend = 0.28f;
	float defaultImpactCharacteristicDimM = 0.38f;
	float impactEnergyToVolumeScale = 0.012f;
	float impactMinVolume = 0.12f;
	float impactMaxVolume = 1.0f;
	float defaultVocalDurationSec = 0.40f;
	float defaultVocalGain = 0.85f;
	float defaultVocalSplDb = 74.0f;
	float defaultImpactSplDb = 92.0f;
	bool enableConvolutionReverb = true;
	bool enableVocalSynth = true;
	bool enableHrtfAmbisonics = true;
	bool enableDynamicMix = true;
	bool enableProceduralFoley = true;
	bool enableMusicDirector = false;
	bool enableGenerativeMusicAndLipSync = false;

	[[nodiscard]] static engine::core::ConfigResult<AudioStudioConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		const auto optionalBool = [&]( std::string_view key, bool fallback ) -> bool {
			return obj.contains( key ) ? r.requireBool( key ) : fallback;
		};
		AudioStudioConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.sampleRateHz = r.requireUint( "sample_rate_hz", 8000u, 192000u );
		cfg.maxRtBlockFrames = r.requireUint( "max_rt_block_frames", 32u, 4096u );
		cfg.defaultImpactRefDistanceM = r.requireFloat( "default_impact_ref_distance_m", 0.05f, 100.0f );
		cfg.defaultImpactMaxDistanceM = r.requireFloat( "default_impact_max_distance_m", 1.0f, 5000.0f );
		cfg.defaultImpactRolloff = r.requireFloat( "default_impact_rolloff", 0.0f, 10.0f );
		cfg.defaultImpactReverbSend = r.requireFloat( "default_impact_reverb_send", 0.0f, 1.0f );
		cfg.defaultImpactCharacteristicDimM =
			r.requireFloat( "default_impact_characteristic_dim_m", 0.02f, 20.0f );
		cfg.impactEnergyToVolumeScale = r.requireFloat( "impact_energy_to_volume_scale", 0.0001f, 10.0f );
		cfg.impactMinVolume = r.requireFloat( "impact_min_volume", 0.0f, 1.0f );
		cfg.impactMaxVolume = r.requireFloat( "impact_max_volume", 0.05f, 4.0f );
		cfg.defaultVocalDurationSec = r.requireFloat( "default_vocal_duration_sec", 0.05f, 10.0f );
		cfg.defaultVocalGain = r.requireFloat( "default_vocal_gain", 0.0f, 4.0f );
		cfg.defaultVocalSplDb = r.requireFloat( "default_vocal_spl_db", 20.0f, 140.0f );
		cfg.defaultImpactSplDb = r.requireFloat( "default_impact_spl_db", 20.0f, 150.0f );
		cfg.enableConvolutionReverb = r.requireBool( "enable_convolution_reverb" );
		cfg.enableVocalSynth = r.requireBool( "enable_vocal_synth" );
		cfg.enableHrtfAmbisonics = r.requireBool( "enable_hrtf_ambisonics" );
		cfg.enableDynamicMix = r.requireBool( "enable_dynamic_mix" );
		cfg.enableProceduralFoley = r.requireBool( "enable_procedural_foley" );
		cfg.enableMusicDirector = r.requireBool( "enable_music_director" );
		cfg.enableGenerativeMusicAndLipSync = optionalBool( "enable_generative_music_and_lip_sync", false );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<AudioStudioConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<AudioStudioConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AudioStudioConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AudioStudioConfig>( "API/AudioStudio" );
	}
};

// ============================================================================
// Declarative Unit-Safe Mix Snapshot (`Decibels` / `LinearGain`)
// ============================================================================
struct MixSnapshot {
	engine::units::Decibels masterDb{ 0.0f };
	engine::units::Decibels dialogueDb{ 0.0f };
	engine::units::Decibels combatDb{ 0.0f };
	engine::units::Decibels foleyDb{ 0.0f };
	engine::units::Decibels ambientDb{ 0.0f };
	engine::units::Decibels musicDb{ 0.0f };
	engine::units::Decibels weatherDb{ 0.0f };
	engine::units::Decibels reverbDb{ 0.0f };
	float musicIntensity01 = 0.0f;
	engine::audio::MusicSection musicSection = engine::audio::MusicSection::Exploration;
	bool bossMusicActive = false;
	bool updateMusicState = false;
	uint8_t muteMask = 0u; // bit i corresponds to MixBusId(i)

	[[nodiscard]] static constexpr MixSnapshot neutral() noexcept { return MixSnapshot{}; }

	[[nodiscard]] static constexpr MixSnapshot combatFocus() noexcept {
		MixSnapshot s{};
		s.combatDb = engine::units::Decibels( 1.5f );
		s.foleyDb = engine::units::Decibels( 0.5f );
		s.ambientDb = engine::units::Decibels( -4.5f );
		s.musicDb = engine::units::Decibels( -1.5f );
		s.musicIntensity01 = 0.85f;
		s.musicSection = engine::audio::MusicSection::Combat;
		s.updateMusicState = true;
		return s;
	}

	[[nodiscard]] static constexpr MixSnapshot dialogueFocus() noexcept {
		MixSnapshot s{};
		s.dialogueDb = engine::units::Decibels( 2.0f );
		s.combatDb = engine::units::Decibels( -4.0f );
		s.musicDb = engine::units::Decibels( -7.5f );
		s.ambientDb = engine::units::Decibels( -6.0f );
		return s;
	}

	[[nodiscard]] static constexpr MixSnapshot stealthFocus() noexcept {
		MixSnapshot s{};
		s.foleyDb = engine::units::Decibels( 2.5f );
		s.ambientDb = engine::units::Decibels( -2.0f );
		s.musicDb = engine::units::Decibels( -9.0f );
		s.musicIntensity01 = 0.25f;
		s.musicSection = engine::audio::MusicSection::Tension;
		s.updateMusicState = true;
		return s;
	}
};

struct AudioRtBlockReport {
	uint32_t framesRendered = 0u;
	float peakAbsSample = 0.0f;
	engine::audio::AudioRenderTelemetry spatial{};
	engine::audio::MixBusTelemetry mix{};
};

// Cross-system speech RMS + 15-viseme + FACS facial envelope export (0 allocs).
struct LipSyncEnvelopeSample {
	float rmsEnergy = 0.0f;
	float peakAmplitude = 0.0f;
	float speechConfidence01 = 0.0f;
	float voicedProbability01 = 0.0f;
	engine::audio::frontier::VisemeId dominantViseme = engine::audio::frontier::VisemeId::sil;
	engine::audio::frontier::VisemeWeights visemes{};
	engine::audio::frontier::FacsLipSyncWeights facs{};
	bool active = false;
};

// Wait-free single-producer (RT) / single-consumer (Game) atomic triple-buffer.
// Guarantees zero locks, zero spin-waits, zero TSan data races, and zero steady-state allocations.
template <class T>
class AudioTripleBuffer {
	static_assert( std::is_trivially_copyable_v<T>, "AudioTripleBuffer requires a trivially copyable type" );
	static constexpr uint32_t kDirtyBit = 4u;
	static constexpr uint32_t kIndexMask = 3u;

	std::array<T, 3u> slots_{};
	uint32_t writeIdx_ = 0u;
	mutable std::atomic<uint32_t> shared_{ 1u };
	mutable uint32_t readIdx_ = 2u;

public:
	AudioTripleBuffer() noexcept = default;

	void reset( const T& initial = T{} ) noexcept {
		slots_[0u] = initial;
		slots_[1u] = initial;
		slots_[2u] = initial;
		writeIdx_ = 0u;
		readIdx_ = 2u;
		shared_.store( 1u, std::memory_order_release );
	}

	void publish( const T& value ) noexcept {
		slots_[writeIdx_] = value;
		const uint32_t prev = shared_.exchange( writeIdx_ | kDirtyBit, std::memory_order_acq_rel );
		writeIdx_ = prev & kIndexMask;
	}

	[[nodiscard]] T load() const noexcept {
		if ( ( shared_.load( std::memory_order_acquire ) & kDirtyBit ) != 0u ) {
			const uint32_t prev = shared_.exchange( readIdx_, std::memory_order_acq_rel );
			readIdx_ = prev & kIndexMask;
		}
		return slots_[readIdx_];
	}
};

struct AudioRtTelemetrySnapshot {
	AudioRtBlockReport lastBlock{};
	engine::audio::frontier::MediumTransitionTelemetry mediumTelemetry{};
	engine::audio::frontier::MusicalClockState musicalClock{};
	bool hasMediumTelemetry = false;
	bool hasMusicalClock = false;
};

enum class AudioRtCommandKind : uint8_t {
	SetMediumTransition = 0u,
	SetMixSnapshot,
	NotifyHdrEvent,
	ConfigureScrapeMaterial,
	SetScrapeContact,
	SetAeroacousticWhoosh,
	TriggerRaindrop,
	BindDspGraph,
	UnbindDspGraph,
};

struct AudioRtCommand {
	AudioRtCommandKind kind = AudioRtCommandKind::SetMixSnapshot;
	uint64_t generation = 0ull;
	bool activeFlag = false;
	engine::audio::frontier::MediumTransitionParams mediumParams{};
	MixSnapshot mixSnapshot{};
	engine::audio::MixBusId hdrBus = engine::audio::MixBusId::Combat;
	float hdrSplDb = 0.0f;
	engine::materials::StockKind scrapeStock{};
	float floatA = 0.0f;
	float floatB = 0.0f;
	uint32_t u32A = 0u;
	engine::audio::ScrapeContactInput scrapeInput{};
	engine::audio::AeroacousticInput whooshInput{};
	engine::audio::RainSurfaceKind rainSurface = engine::audio::RainSurfaceKind::Puddle;
	engine::audio::AudioDspGraphInstance* dspGraphPtr = nullptr;
};

// Fixed-capacity lock-free SPSC command ring (power-of-two acquire/release indices, 0 heap allocs!).
class AudioRtCommandRing {
public:
	static constexpr uint32_t kCapacity = 256u;
	static constexpr uint32_t kMask = kCapacity - 1u;
	static_assert( ( kCapacity & kMask ) == 0u, "AudioRtCommandRing capacity must be a power of two" );

private:
	std::array<AudioRtCommand, kCapacity> slots_{};
	alignas( 64 ) std::atomic<uint32_t> writeIdx_{ 0u };
	alignas( 64 ) std::atomic<uint32_t> readIdx_{ 0u };

public:
	AudioRtCommandRing() noexcept = default;

	void reset() noexcept {
		writeIdx_.store( 0u, std::memory_order_release );
		readIdx_.store( 0u, std::memory_order_release );
	}

	[[nodiscard]] bool push( const AudioRtCommand& cmd ) noexcept {
		const uint32_t w = writeIdx_.load( std::memory_order_relaxed );
		const uint32_t r = readIdx_.load( std::memory_order_acquire );
		if ( static_cast<uint32_t>( w - r ) >= kCapacity ) {
			return false;
		}
		slots_[w & kMask] = cmd;
		writeIdx_.store( w + 1u, std::memory_order_release );
		return true;
	}

	[[nodiscard]] bool pop( AudioRtCommand& out ) noexcept {
		const uint32_t r = readIdx_.load( std::memory_order_relaxed );
		const uint32_t w = writeIdx_.load( std::memory_order_acquire );
		if ( r == w ) {
			return false;
		}
		out = slots_[r & kMask];
		readIdx_.store( r + 1u, std::memory_order_release );
		return true;
	}

	[[nodiscard]] uint32_t pendingCount() const noexcept {
		const uint32_t w = writeIdx_.load( std::memory_order_acquire );
		const uint32_t r = readIdx_.load( std::memory_order_acquire );
		return static_cast<uint32_t>( w - r );
	}
};

// Zero-cost opt-in container for Generative Adaptive Music, Real-Time Lip-Sync, and
// Physical Acoustic Medium-Transition DSP (pre-allocated scratch -> 0 RT heap allocs!).
struct GenerativeMusicLipSyncAndMediumAudioRuntime {
	engine::audio::frontier::GenerativeMusicLipSyncAndMediumAudioConfig config{};
	engine::audio::frontier::AdaptiveGenerativeMusicEngine music{};
	engine::audio::frontier::RealTimeLipSyncAnalyzer lipSync{};
	engine::audio::frontier::RealTimeLipSyncAnalyzer gameDialogueLipSync{};
	engine::audio::frontier::AcousticMediumTransitionDsp mediumDsp{};
	engine::audio::frontier::MediumTransitionParams mediumParams{};
	engine::audio::frontier::MediumTransitionTelemetry lastMediumTelemetry{};
	engine::audio::frontier::VisemeWeights lastVisemes{};
	engine::audio::frontier::FacsLipSyncWeights lastFacs{};
	engine::audio::frontier::VisemeWeights gameDialogueVisemes{};
	engine::audio::frontier::FacsLipSyncWeights gameDialogueFacs{};
	LipSyncEnvelopeSample gameDialogueSample{};
	uint64_t gameDialogueEpoch = 0ull;
	bool hasGameDialogueSample = false;
	std::vector<float> genMusicLScratch{};
	std::vector<float> genMusicRScratch{};
	std::vector<float> mediumInLScratch{};
	std::vector<float> mediumInRScratch{};
	bool renderGenerativeMusic = true;
	bool analyzeLiveVocals = true;
	bool mediumActive = false;

	void prepare( const engine::audio::frontier::GenerativeMusicLipSyncAndMediumAudioConfig& cfg,
				  uint32_t maxBlockFrames ) {
		config = cfg;
		const uint32_t scratchFrames = std::max( maxBlockFrames, config.maxBlockSize );
		music.prepare( config );
		lipSync.prepare( config );
		gameDialogueLipSync.prepare( config );
		mediumDsp.prepare( config );
		mediumParams = engine::audio::frontier::MediumTransitionParams{};
		mediumParams.sourceMedium = mediumDsp.makeDefaultAir();
		mediumParams.listenerMedium = mediumDsp.makeDefaultAir();
		mediumParams.bubbleRateHz = config.underwaterBubbleRateHz;
		mediumParams.bubbleResonanceHz = config.underwaterBubbleResonanceHz;
		lastMediumTelemetry = mediumDsp.evaluateTransition( mediumParams );
		lastVisemes = lipSync.lastVisemes();
		lastFacs = lipSync.lastFacs();
		gameDialogueVisemes = gameDialogueLipSync.lastVisemes();
		gameDialogueFacs = gameDialogueLipSync.lastFacs();
		gameDialogueSample = LipSyncEnvelopeSample{};
		gameDialogueEpoch = 0ull;
		hasGameDialogueSample = false;
		genMusicLScratch.assign( scratchFrames, 0.0f );
		genMusicRScratch.assign( scratchFrames, 0.0f );
		mediumInLScratch.assign( scratchFrames, 0.0f );
		mediumInRScratch.assign( scratchFrames, 0.0f );
		mediumActive = false;
	}
};

// ============================================================================
// AudioStudio: Unified Unit-Safe Facade Over All 9 Regular + Frontier Audio
// Subsystems with Strictly Zero Real-Time Audio-Thread Heap Allocations!
// ============================================================================
class AudioStudio {
	AudioStudioConfig studioCfg_{};
	engine::core::ConfigRegistry* configRegistry_ = nullptr;
	engine::audio::SpatialAudioEngineConfig spatialCfg_{};
	engine::audio::AcousticPropagationConfig propCfg_{};
	engine::audio::HrtfAmbisonicsConfig hrtfCfg_{};
	engine::audio::AudioDspGraphConfig dspCfg_{};
	engine::audio::ProceduralFoleyConfig foleyCfg_{};
	engine::audio::DynamicMixAndMusicConfig mixCfg_{};
	engine::audio::AudioStreamDecoderConfig streamCfg_{};
	engine::audio::AudioCodecsConfig codecsCfg_{};
	engine::audio::frontier::HardwareRtAcousticsConfig rtAcousticsCfg_{};
	engine::audio::frontier::PartitionedConvolutionAndVocalSynthConfig convVocalCfg_{};
	engine::audio::frontier::GenerativeMusicLipSyncAndMediumAudioConfig genAudioCfg_{};

	std::unique_ptr<engine::audio::SpatialAudioEngine> spatialEngine_{};
	engine::audio::AcousticPropagationEngine propagationEngine_{};
	engine::audio::HrtfAmbisonicsDecoder hrtfDecoder_{};
	engine::audio::DynamicHoaSoundfieldBus hoaBus_{};
	engine::audio::AudioDspGraphInstance emptyDspGraph_{};
	std::unique_ptr<engine::audio::AudioDspGraphInstance> liveDspGraphOwner_{};
	struct RetiredDspGraphSlot {
		std::unique_ptr<engine::audio::AudioDspGraphInstance> graph{};
		uint64_t retiredAtGen = 0ull;
	};
	static constexpr size_t kRetiredDspSlotCapacity = 16u;
	std::array<RetiredDspGraphSlot, kRetiredDspSlotCapacity> retiredDspSlots_{};
	std::vector<RetiredDspGraphSlot> retiredDspOverflow_{};
	engine::audio::AudioDspGraphInstance* rtActiveDspGraph_ = nullptr; // RT-thread owned pointer
	uint64_t nextDspGraphGen_ = 0ull;                                  // Game-thread owned counter
	std::atomic<uint64_t> rtAckedDspGen_{ 0ull };                      // RT-thread acked generation
	std::atomic<bool> desiredDspGraphBound_{ false };

	engine::audio::ScrapeRollSynthesizer scrapeSynth_{};
	engine::audio::AeroacousticWhooshSynth whooshSynth_{};
	engine::audio::RaindropSurfaceSynth rainSynth_{};
	engine::audio::DynamicMixGraph mixGraph_{};
	engine::audio::AdaptiveMusicDirector musicDirector_{};
	engine::audio::AudioStreamPool streamPool_{};
	engine::audio::DecodedVoicePool decodedVoices_{};
#ifdef __OBJC__
	engine::audio::frontier::HardwareRtAcousticsEngine hwRtAcoustics_{};
#endif
	engine::audio::frontier::PartitionedConvolutionEngine convReverb_{};
	engine::audio::frontier::VocalTractSynthesizer vocalSynth_{};
	std::unique_ptr<GenerativeMusicLipSyncAndMediumAudioRuntime> generativeAudio_{};
	std::atomic<GenerativeMusicLipSyncAndMediumAudioRuntime*> rtGenerativeAudio_{ nullptr };

	// Lock-free Game->RT SPSC command ring & wait-free RT->Game triple-buffered telemetry!
	AudioRtCommandRing rtCmdRing_{};
	AudioTripleBuffer<LipSyncEnvelopeSample> rtLipSyncPub_{};
	std::atomic<uint64_t> rtLipSyncEpoch_{ 0ull };
	AudioTripleBuffer<AudioRtTelemetrySnapshot> rtTelemetryPub_{};

	// Game-thread mirrored acoustic medium state & generation ack (prevents cross-thread races).
	engine::audio::frontier::MediumTransitionParams gameMediumParams_{};
	engine::audio::frontier::MediumTransitionTelemetry gameExpectedMediumTelemetry_{};
	engine::audio::frontier::MusicalClockState initialMusicalClock_{};
	LipSyncEnvelopeSample initialLipSyncSample_{};
	uint64_t rtLipSyncEpochAtEnable_ = 0ull;
	std::atomic<engine::audio::frontier::AcousticMediumKind> desiredMediumKind_{
		engine::audio::frontier::AcousticMediumKind::Air };
	std::atomic<bool> desiredMediumActive_{ false };
	uint64_t mediumCmdGen_ = 0ull;
	std::atomic<uint64_t> rtAckedMediumGen_{ 0ull };

	// Pre-allocated RT scratch buffers (allocated ONCE in initialize() -> 0 RT heap allocs!)
	uint32_t maxBlockFrames_ = 512u;
	std::vector<float> spatialInterleavedScratch_{};
	std::vector<float> busLScratch_{};
	std::vector<float> busRScratch_{};
	std::vector<float> vocalMonoScratch_{};
	std::vector<float> convMonoScratch_{};
	std::vector<float> foleyMonoScratch_{};
	std::vector<float> whooshMonoScratch_{};
	std::vector<float> rainMonoScratch_{};
	std::vector<float> musicLScratch_{};
	std::vector<float> musicRScratch_{};
	std::vector<float> dspLScratch_{};
	std::vector<float> dspRScratch_{};
	uint32_t maxDecodedChannels_ = 32u;
	std::vector<float> decodedVoiceInterleavedScratch_{};
	engine::audio::DynamicHoaSoundfieldBus decodedVoiceHoaBus_{};
	std::array<float*, engine::audio::kHoaMaxChannels> decodedVoicePlanarPtrs_{};
	std::vector<float> decodedVoiceLScratch_{};
	std::vector<float> decodedVoiceRScratch_{};

	// RT-thread owned active foley state (mutated ONLY when draining AudioRtCommandRing!)
	engine::audio::ScrapeContactInput activeScrape_{};
	engine::audio::AeroacousticInput activeWhoosh_{};
	bool scrapeActive_ = false;
	bool whooshActive_ = false;
	std::atomic<bool> convolutionLoaded_{ false };
	bool hwRtAcousticsReady_ = false;
	bool initialized_ = false;
	uint32_t nextImpactSeed_ = 1u;
	engine::units::Pos3Meters lastListenerPosM_{};
	engine::audio::ListenerState lastListenerState_{};

	[[nodiscard]] engine::audio::VoiceSpatialParams
	makeImpactSpatial( engine::units::Pos3Meters posM, engine::units::Joules energy,
					   engine::units::Vel3Mps velMps ) const noexcept {
		engine::audio::VoiceSpatialParams sp{};
		sp.posCm = posM.toCm().raw();
		sp.velMps = velMps.raw();
		const float eJ = std::max( 0.0f, energy.raw() );
		const float rawVol = studioCfg_.impactMinVolume + eJ * studioCfg_.impactEnergyToVolumeScale;
		sp.volume = std::clamp( rawVol, studioCfg_.impactMinVolume, studioCfg_.impactMaxVolume );
		sp.refDistanceM = studioCfg_.defaultImpactRefDistanceM;
		sp.maxDistanceM = studioCfg_.defaultImpactMaxDistanceM;
		sp.rolloff = studioCfg_.defaultImpactRolloff;
		sp.reverbSend = studioCfg_.defaultImpactReverbSend;
		sp.priority = 1.0f + std::min( 3.0f, eJ * 0.04f );
		return sp;
	}

	[[nodiscard]] static float impactImpulseNsFromEnergy( engine::units::Joules energy ) noexcept {
		// Map impact kinetic energy J -> representative contact impulse N*s (p = sqrt(2 * m_eff * E)).
		const float eJ = std::max( 0.05f, energy.raw() );
		return std::clamp( std::sqrt( 2.0f * 2.5f * eJ ), 1.0f, 500.0f );
	}

	[[nodiscard]] static constexpr engine::audio::frontier::GenerativeMusicSectionId
	mapMusicSectionToGenerative( engine::audio::MusicSection section, bool bossActive ) noexcept {
		if ( bossActive ) {
			return engine::audio::frontier::GenerativeMusicSectionId::Boss;
		}
		switch ( section ) {
			case engine::audio::MusicSection::Exploration:
				return engine::audio::frontier::GenerativeMusicSectionId::Exploration;
			case engine::audio::MusicSection::Tension:
				return engine::audio::frontier::GenerativeMusicSectionId::Tension;
			case engine::audio::MusicSection::Combat:
				return engine::audio::frontier::GenerativeMusicSectionId::Combat;
			case engine::audio::MusicSection::Boss:
				return engine::audio::frontier::GenerativeMusicSectionId::Boss;
			case engine::audio::MusicSection::Victory:
				return engine::audio::frontier::GenerativeMusicSectionId::Victory;
			case engine::audio::MusicSection::Bridge:
				return engine::audio::frontier::GenerativeMusicSectionId::Bridge;
		}
		return engine::audio::frontier::GenerativeMusicSectionId::Ambient;
	}

	[[nodiscard]] engine::core::ConfigRegistry*
	resolveRegistry( engine::core::ConfigRegistry* overrideReg ) const noexcept {
		return overrideReg != nullptr ? overrideReg : configRegistry_;
	}

	[[nodiscard]] static LipSyncEnvelopeSample
	buildLipSyncSample( const engine::audio::frontier::RealTimeLipSyncAnalyzer& analyzer ) noexcept {
		LipSyncEnvelopeSample out{};
		const auto& feat = analyzer.lastFeatures();
		const auto& vis = analyzer.lastVisemes();
		const auto& facs = analyzer.lastFacs();
		out.rmsEnergy = feat.rmsEnergy;
		out.peakAmplitude = feat.peakAmplitude;
		out.speechConfidence01 = vis.speechConfidence01;
		out.voicedProbability01 = feat.voicedProbability01;
		out.dominantViseme = vis.dominantViseme;
		out.visemes = vis;
		out.facs = facs;
		out.active = true;
		return out;
	}

	void drainRtCommands( GenerativeMusicLipSyncAndMediumAudioRuntime* genAudio ) noexcept {
		AudioRtCommand cmd{};
		while ( rtCmdRing_.pop( cmd ) ) {
			switch ( cmd.kind ) {
				case AudioRtCommandKind::SetMediumTransition: {
					if ( genAudio != nullptr && genAudio->mediumDsp.isPrepared() ) {
						genAudio->mediumParams = cmd.mediumParams;
						genAudio->mediumActive = cmd.activeFlag;
						genAudio->lastMediumTelemetry =
							genAudio->mediumDsp.evaluateTransition( genAudio->mediumParams );
					}
					rtAckedMediumGen_.store( cmd.generation, std::memory_order_release );
					break;
				}
				case AudioRtCommandKind::SetMixSnapshot: {
					const MixSnapshot& snap = cmd.mixSnapshot;
					mixGraph_.setBusTrim( engine::audio::MixBusId::Master, snap.masterDb.toLinearGain().raw() );
					mixGraph_.setBusTrim( engine::audio::MixBusId::Dialogue,
										  snap.dialogueDb.toLinearGain().raw() );
					mixGraph_.setBusTrim( engine::audio::MixBusId::Combat, snap.combatDb.toLinearGain().raw() );
					mixGraph_.setBusTrim( engine::audio::MixBusId::Foley, snap.foleyDb.toLinearGain().raw() );
					mixGraph_.setBusTrim( engine::audio::MixBusId::Ambient,
										  snap.ambientDb.toLinearGain().raw() );
					mixGraph_.setBusTrim( engine::audio::MixBusId::Music, snap.musicDb.toLinearGain().raw() );
					mixGraph_.setBusTrim( engine::audio::MixBusId::Weather,
										  snap.weatherDb.toLinearGain().raw() );
					mixGraph_.setBusTrim( engine::audio::MixBusId::Reverb, snap.reverbDb.toLinearGain().raw() );
					for ( uint8_t i = 0u; i < uint8_t( engine::audio::kMixBusCount ); ++i ) {
						mixGraph_.setBusMuted( engine::audio::MixBusId( i ),
											   ( snap.muteMask & ( 1u << i ) ) != 0u );
					}
					if ( snap.updateMusicState ) {
						musicDirector_.setIntensity( snap.musicIntensity01, snap.bossMusicActive );
						musicDirector_.requestSectionTransition( snap.musicSection,
																 engine::audio::MusicQuantize::NextBar );
						if ( genAudio != nullptr && genAudio->music.isPrepared() ) {
							(void)genAudio->music.enqueueIntensity( snap.musicIntensity01 );
							(void)genAudio->music.enqueueSectionTransition(
								mapMusicSectionToGenerative( snap.musicSection, snap.bossMusicActive ),
								engine::audio::frontier::MusicalQuantizeGrid::NextBar, false );
						}
					}
					break;
				}
				case AudioRtCommandKind::NotifyHdrEvent: {
					mixGraph_.notifyHdrEvent( cmd.hdrBus, cmd.hdrSplDb );
					break;
				}
				case AudioRtCommandKind::ConfigureScrapeMaterial: {
					scrapeSynth_.configureFromStock( cmd.scrapeStock, cmd.floatA, cmd.floatB );
					break;
				}
				case AudioRtCommandKind::SetScrapeContact: {
					activeScrape_ = cmd.scrapeInput;
					scrapeActive_ = cmd.activeFlag;
					break;
				}
				case AudioRtCommandKind::SetAeroacousticWhoosh: {
					activeWhoosh_ = cmd.whooshInput;
					whooshActive_ = cmd.activeFlag;
					break;
				}
				case AudioRtCommandKind::TriggerRaindrop: {
					rainSynth_.triggerDrop( cmd.rainSurface, cmd.floatA, cmd.floatB, cmd.u32A );
					break;
				}
				case AudioRtCommandKind::BindDspGraph: {
					rtActiveDspGraph_ = cmd.dspGraphPtr;
					rtAckedDspGen_.store( cmd.generation, std::memory_order_release );
					break;
				}
				case AudioRtCommandKind::UnbindDspGraph: {
					rtActiveDspGraph_ = nullptr;
					rtAckedDspGen_.store( cmd.generation, std::memory_order_release );
					break;
				}
			}
		}
	}

public:
	AudioStudio() = default;

	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( engine::core::ConfigRegistry& registry ) {
		initialized_ = false;
		configRegistry_ = &registry;
		rtGenerativeAudio_.store( nullptr, std::memory_order_release );
		generativeAudio_.reset();
		rtCmdRing_.reset();
		rtActiveDspGraph_ = nullptr;
		liveDspGraphOwner_.reset();
		for ( auto& slot : retiredDspSlots_ ) {
			slot.graph.reset();
			slot.retiredAtGen = 0ull;
		}
		retiredDspOverflow_.clear();
		nextDspGraphGen_ = 0ull;
		rtAckedDspGen_.store( 0ull, std::memory_order_release );
		desiredDspGraphBound_.store( false, std::memory_order_release );
		rtLipSyncPub_.reset();
		rtLipSyncEpoch_.store( 0ull, std::memory_order_release );
		rtTelemetryPub_.reset();
		gameMediumParams_ = engine::audio::frontier::MediumTransitionParams{};
		gameExpectedMediumTelemetry_ = engine::audio::frontier::MediumTransitionTelemetry{};
		initialMusicalClock_ = engine::audio::frontier::MusicalClockState{};
		initialLipSyncSample_ = LipSyncEnvelopeSample{};
		rtLipSyncEpochAtEnable_ = 0ull;
		desiredMediumKind_.store( engine::audio::frontier::AcousticMediumKind::Air,
								  std::memory_order_release );
		desiredMediumActive_.store( false, std::memory_order_release );
		mediumCmdGen_ = 0ull;
		rtAckedMediumGen_.store( 0ull, std::memory_order_release );

		auto sCfg = engine::core::loadConfig<AudioStudioConfig>( registry );
		if ( !sCfg ) {
			return studioConfigErr<engine::fx::Unit>( "AudioStudio", std::move( sCfg ).error() );
		}
		studioCfg_ = std::move( sCfg ).value();

		auto spRes = engine::core::loadConfig<engine::audio::SpatialAudioEngineConfig>( registry );
		if ( !spRes ) {
			return studioConfigErr<engine::fx::Unit>( "AudioStudio", std::move( spRes ).error() );
		}
		spatialCfg_ = std::move( spRes ).value();

		auto prRes = engine::core::loadConfig<engine::audio::AcousticPropagationConfig>( registry );
		if ( !prRes ) {
			return studioConfigErr<engine::fx::Unit>( "AudioStudio", std::move( prRes ).error() );
		}
		propCfg_ = std::move( prRes ).value();

		auto hrRes = engine::core::loadConfig<engine::audio::HrtfAmbisonicsConfig>( registry );
		if ( !hrRes ) {
			return studioConfigErr<engine::fx::Unit>( "AudioStudio", std::move( hrRes ).error() );
		}
		hrtfCfg_ = std::move( hrRes ).value();

		auto dspRes = engine::core::loadConfig<engine::audio::AudioDspGraphConfig>( registry );
		if ( !dspRes ) {
			return studioConfigErr<engine::fx::Unit>( "AudioStudio", std::move( dspRes ).error() );
		}
		dspCfg_ = std::move( dspRes ).value();

		auto folRes = engine::core::loadConfig<engine::audio::ProceduralFoleyConfig>( registry );
		if ( !folRes ) {
			return studioConfigErr<engine::fx::Unit>( "AudioStudio", std::move( folRes ).error() );
		}
		foleyCfg_ = std::move( folRes ).value();

		auto mixRes = engine::core::loadConfig<engine::audio::DynamicMixAndMusicConfig>( registry );
		if ( !mixRes ) {
			return studioConfigErr<engine::fx::Unit>( "AudioStudio", std::move( mixRes ).error() );
		}
		mixCfg_ = std::move( mixRes ).value();

		auto stmRes = engine::core::loadConfig<engine::audio::AudioStreamDecoderConfig>( registry );
		if ( !stmRes ) {
			return studioConfigErr<engine::fx::Unit>( "AudioStudio", std::move( stmRes ).error() );
		}
		streamCfg_ = std::move( stmRes ).value();

		auto cdRes = engine::audio::AudioCodecsConfig::loadDefaultConfig( registry );
		if ( cdRes ) {
			codecsCfg_ = *cdRes.value();
		} else if ( cdRes.error().code == engine::core::ConfigErrorCode::FileNotFound ) {
			codecsCfg_ = engine::audio::AudioCodecsConfig{};
		} else {
			return studioConfigErr<engine::fx::Unit>( "AudioStudio.AudioCodecs", std::move( cdRes ).error() );
		}

		auto rtRes = engine::core::loadConfig<engine::audio::frontier::HardwareRtAcousticsConfig>( registry );
		if ( !rtRes ) {
			return studioConfigErr<engine::fx::Unit>( "AudioStudio", std::move( rtRes ).error() );
		}
		rtAcousticsCfg_ = std::move( rtRes ).value();

		auto cvRes =
			engine::core::loadConfig<engine::audio::frontier::PartitionedConvolutionAndVocalSynthConfig>(
				registry );
		if ( !cvRes ) {
			return studioConfigErr<engine::fx::Unit>( "AudioStudio", std::move( cvRes ).error() );
		}
		convVocalCfg_ = std::move( cvRes ).value();

		maxBlockFrames_ = std::clamp( studioCfg_.maxRtBlockFrames, 32u, 4096u );
		mixCfg_.maxBlockSize = std::max( mixCfg_.maxBlockSize, maxBlockFrames_ );
		hrtfCfg_.maxBlockSize = std::max( hrtfCfg_.maxBlockSize, maxBlockFrames_ );
		spatialCfg_.defaultSampleRateHz = studioCfg_.sampleRateHz;
		mixCfg_.sampleRateHz = studioCfg_.sampleRateHz;
		foleyCfg_.sampleRateHz = studioCfg_.sampleRateHz;
		convVocalCfg_.sampleRateHz = studioCfg_.sampleRateHz;

		spatialEngine_ = std::make_unique<engine::audio::SpatialAudioEngine>( spatialCfg_ );
		propagationEngine_.init( propCfg_ );
		hrtfDecoder_.init( hrtfCfg_ );
		hoaBus_.init( maxBlockFrames_ );
		scrapeSynth_.setConfig( foleyCfg_ );
		whooshSynth_.setConfig( foleyCfg_ );
		rainSynth_.setConfig( foleyCfg_ );
		mixGraph_.init( mixCfg_ );
		musicDirector_.init( mixCfg_ );
		streamPool_.init( streamCfg_ );
		decodedVoices_.init( streamCfg_, codecsCfg_ );
		if ( studioCfg_.enableConvolutionReverb ) {
			convReverb_.init( convVocalCfg_ );
		}
		vocalSynth_.init( convVocalCfg_ );

		// Pre-allocate ALL RT audio scratch buffers once up front (strictly 0 allocs in processRtBlock!).
		spatialInterleavedScratch_.assign( size_t( maxBlockFrames_ ) * 2u, 0.0f );
		busLScratch_.assign( maxBlockFrames_, 0.0f );
		busRScratch_.assign( maxBlockFrames_, 0.0f );
		vocalMonoScratch_.assign( maxBlockFrames_, 0.0f );
		convMonoScratch_.assign( maxBlockFrames_, 0.0f );
		foleyMonoScratch_.assign( maxBlockFrames_, 0.0f );
		whooshMonoScratch_.assign( maxBlockFrames_, 0.0f );
		rainMonoScratch_.assign( maxBlockFrames_, 0.0f );
		musicLScratch_.assign( maxBlockFrames_, 0.0f );
		musicRScratch_.assign( maxBlockFrames_, 0.0f );
		dspLScratch_.assign( maxBlockFrames_, 0.0f );
		dspRScratch_.assign( maxBlockFrames_, 0.0f );
		maxDecodedChannels_ = std::max<uint32_t>( 32u, codecsCfg_.maxChannels );
		decodedVoiceInterleavedScratch_.assign( size_t( maxBlockFrames_ ) * maxDecodedChannels_, 0.0f );
		decodedVoiceHoaBus_.init( maxBlockFrames_ );
		for ( uint32_t c = 0u; c < engine::audio::kHoaMaxChannels; ++c ) {
			decodedVoicePlanarPtrs_[c] = decodedVoiceHoaBus_.channelPtr( c );
		}
		decodedVoiceLScratch_.assign( maxBlockFrames_, 0.0f );
		decodedVoiceRScratch_.assign( maxBlockFrames_, 0.0f );
		lastListenerState_ = engine::audio::ListenerState{};
		lastListenerState_.forward = simd_make_float3( 1.0f, 0.0f, 0.0f );
		lastListenerState_.up = simd_make_float3( 0.0f, 0.0f, 1.0f );
		lastListenerState_.right = simd_make_float3( 0.0f, -1.0f, 0.0f );

		scrapeActive_ = false;
		whooshActive_ = false;
		convolutionLoaded_.store( false, std::memory_order_release );
		hwRtAcousticsReady_ = false;
		initialized_ = true;

		if ( studioCfg_.enableGenerativeMusicAndLipSync ) {
			if ( auto res = enableGenerativeMusicAndLipSync( &registry ); !res ) {
				initialized_ = false;
				return studioErr<engine::fx::Unit>( std::move( res ).error() );
			}
		}

		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( CoreStudio& core ) {
		return initialize( core.configs() );
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] const AudioStudioConfig& config() const noexcept { return studioCfg_; }
	[[nodiscard]] uint32_t maxBlockFrames() const noexcept { return maxBlockFrames_; }

	// ---- Zero-Cost Opt-In Generative Music, Live Lip-Sync & Acoustic Medium DSP ----
	[[nodiscard]] StudioResult<GenerativeMusicLipSyncAndMediumAudioRuntime*>
	enableGenerativeMusicAndLipSync( engine::core::ConfigRegistry* registryOverride = nullptr ) {
		if ( !initialized_ ) {
			return studioErr<GenerativeMusicLipSyncAndMediumAudioRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "AudioStudio.GenerativeAudio",
				"AudioStudio is not initialized" } );
		}
		if ( generativeAudio_ != nullptr ) {
			return studioOk<GenerativeMusicLipSyncAndMediumAudioRuntime*>( generativeAudio_.get() );
		}
		auto* reg = resolveRegistry( registryOverride );
		if ( reg == nullptr ) {
			return studioErr<GenerativeMusicLipSyncAndMediumAudioRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "AudioStudio.GenerativeAudio",
				"No ConfigRegistry available" } );
		}
		auto cfg = engine::core::loadConfig<
			engine::audio::frontier::GenerativeMusicLipSyncAndMediumAudioConfig>( *reg );
		if ( !cfg ) {
			return studioConfigErr<GenerativeMusicLipSyncAndMediumAudioRuntime*>(
				"AudioStudio.GenerativeAudio", std::move( cfg ).error() );
		}
		genAudioCfg_ = cfg.value();
		genAudioCfg_.sampleRateHz = studioCfg_.sampleRateHz;
		genAudioCfg_.maxBlockSize = std::max( genAudioCfg_.maxBlockSize, maxBlockFrames_ );
		auto rt = std::make_unique<GenerativeMusicLipSyncAndMediumAudioRuntime>();
		rt->prepare( genAudioCfg_, maxBlockFrames_ );
		gameMediumParams_ = rt->mediumParams;
		gameExpectedMediumTelemetry_ = rt->lastMediumTelemetry;
		initialMusicalClock_ = rt->music.clockState();
		initialLipSyncSample_ = buildLipSyncSample( rt->lipSync );
		rtLipSyncEpochAtEnable_ = rtLipSyncEpoch_.load( std::memory_order_acquire );
		desiredMediumKind_.store( gameMediumParams_.listenerMedium.kind, std::memory_order_release );
		desiredMediumActive_.store( false, std::memory_order_release );
		generativeAudio_ = std::move( rt );
		rtGenerativeAudio_.store( generativeAudio_.get(), std::memory_order_release );
		return studioOk<GenerativeMusicLipSyncAndMediumAudioRuntime*>( generativeAudio_.get() );
	}

	[[nodiscard]] bool hasGenerativeMusicAndLipSync() const noexcept { return generativeAudio_ != nullptr; }

	// Returns live BPM / beat / bar / normalized beat phase ready for CinemaAndAutomationStudio
	// and UniversalAutomationDirector (strictly lock-free via atomic triple-buffer, 0 heap allocations).
	[[nodiscard]] engine::audio::frontier::MusicalClockState sampleMusicalClock() const noexcept {
		if ( generativeAudio_ != nullptr && generativeAudio_->music.isPrepared() ) {
			const auto snap = rtTelemetryPub_.load();
			if ( snap.hasMusicalClock ) {
				return snap.musicalClock;
			}
			return initialMusicalClock_;
		}
		engine::audio::frontier::MusicalClockState fallback{};
		fallback.sampleRateHz = std::max( 8000u, studioCfg_.sampleRateHz );
		fallback.bpm = 120.0f;
		fallback.beatsPerBar = 4u;
		fallback.beatUnit = 4u;
		fallback.subdivisionsPerBeat = 4u;
		fallback.samplesPerBeatExact = ( 60.0 * double( fallback.sampleRateHz ) ) / double( fallback.bpm );
		fallback.samplesPerBarExact = fallback.samplesPerBeatExact * double( fallback.beatsPerBar );
		fallback.nextSubdivisionSample = static_cast<uint64_t>( fallback.samplesPerBeatExact / 4.0 );
		fallback.nextBeatSample = static_cast<uint64_t>( fallback.samplesPerBeatExact );
		fallback.nextBarSample = static_cast<uint64_t>( fallback.samplesPerBarExact );
		return fallback;
	}

	// Returns live speech RMS / 15 Oculus viseme weights / FACS weights ready for dialogue
	// sidechain ducking and facial animation (strictly lock-free via atomic triple-buffer, 0 allocs).
	[[nodiscard]] LipSyncEnvelopeSample sampleLipSyncEnvelope() const noexcept {
		LipSyncEnvelopeSample out{};
		if ( generativeAudio_ == nullptr || !generativeAudio_->lipSync.isPrepared() ) {
			return out;
		}
		const uint64_t curRtEpoch = rtLipSyncEpoch_.load( std::memory_order_acquire );
		if ( generativeAudio_->hasGameDialogueSample && generativeAudio_->gameDialogueEpoch == curRtEpoch ) {
			return generativeAudio_->gameDialogueSample;
		}
		if ( curRtEpoch <= rtLipSyncEpochAtEnable_ ) {
			return initialLipSyncSample_;
		}
		out = rtLipSyncPub_.load();
		out.active = true;
		return out;
	}

	// Zero-allocation live dialogue PCM analysis on dedicated game-thread analyzer (never races with RT!).
	[[nodiscard]] LipSyncEnvelopeSample analyzeDialogueBlock( std::span<const float> monoPcm ) noexcept {
		if ( generativeAudio_ == nullptr || !generativeAudio_->gameDialogueLipSync.isPrepared() ) {
			return LipSyncEnvelopeSample{};
		}
		generativeAudio_->gameDialogueLipSync.analyzeFrame( monoPcm, generativeAudio_->gameDialogueVisemes,
															generativeAudio_->gameDialogueFacs );
		generativeAudio_->gameDialogueSample = buildLipSyncSample( generativeAudio_->gameDialogueLipSync );
		generativeAudio_->gameDialogueEpoch = rtLipSyncEpoch_.load( std::memory_order_acquire );
		generativeAudio_->hasGameDialogueSample = true;
		return generativeAudio_->gameDialogueSample;
	}

	// Switches Air / Water / Seawater / SolidWall (wall-occluded) / Vacuum listener acoustic medium
	// cleanly via lock-free AudioRtCommandRing when driven by hydrology or room occlusion (0 heap allocs).
	bool setListenerMedium( engine::audio::frontier::AcousticMediumKind kind, float submersionDepth01 = -1.0f,
							float interveningWallSurfaceMassKgM2 = 0.0f, float propagationDistanceM = 5.0f,
							float boneConductionMix01 = 0.0f, float bubbleModDepth01 = -1.0f ) noexcept {
		if ( generativeAudio_ == nullptr || !generativeAudio_->mediumDsp.isPrepared() ) {
			return false;
		}
		const auto& rt = *generativeAudio_;
		auto p = gameMediumParams_;
		const float safeDist =
			( std::isfinite( propagationDistanceM ) && propagationDistanceM >= 0.0f ) ? propagationDistanceM : 5.0f;
		const float safeWall =
			( std::isfinite( interveningWallSurfaceMassKgM2 ) && interveningWallSurfaceMassKgM2 > 0.0f )
				? interveningWallSurfaceMassKgM2
				: 0.0f;
		const float safeBone =
			std::isfinite( boneConductionMix01 ) ? std::clamp( boneConductionMix01, 0.0f, 1.0f ) : 0.0f;
		p.propagationDistanceM = safeDist;
		p.boneConductionMix01 = safeBone;
		bool active = false;

		switch ( kind ) {
			case engine::audio::frontier::AcousticMediumKind::Air: {
				p.listenerMedium = rt.mediumDsp.makeDefaultAir();
				p.submersionDepth01 = ( submersionDepth01 >= 0.0f && std::isfinite( submersionDepth01 ) )
										  ? std::clamp( submersionDepth01, 0.0f, 1.0f )
										  : 0.0f;
				p.interveningWallSurfaceMassKgM2 = safeWall;
				p.bubbleModDepth01 = ( bubbleModDepth01 >= 0.0f && std::isfinite( bubbleModDepth01 ) )
										 ? std::clamp( bubbleModDepth01, 0.0f, 1.0f )
										 : 0.0f;
				active = ( p.interveningWallSurfaceMassKgM2 > 0.0f ) || ( p.submersionDepth01 > 0.001f ) ||
						 ( p.sourceMedium.kind != engine::audio::frontier::AcousticMediumKind::Air ) ||
						 ( p.boneConductionMix01 > 0.001f );
				break;
			}
			case engine::audio::frontier::AcousticMediumKind::Water:
			case engine::audio::frontier::AcousticMediumKind::Seawater: {
				p.listenerMedium =
					( kind == engine::audio::frontier::AcousticMediumKind::Seawater )
						? engine::audio::frontier::AcousticMediumProperties::seawater( rt.config.airTemperatureC )
						: rt.mediumDsp.makeDefaultWater();
				p.submersionDepth01 = ( submersionDepth01 >= 0.0f && std::isfinite( submersionDepth01 ) )
										  ? std::clamp( submersionDepth01, 0.0f, 1.0f )
										  : 1.0f;
				p.interveningWallSurfaceMassKgM2 = safeWall;
				p.bubbleModDepth01 = ( bubbleModDepth01 >= 0.0f && std::isfinite( bubbleModDepth01 ) )
										 ? std::clamp( bubbleModDepth01, 0.0f, 1.0f )
										 : ( 0.35f * p.submersionDepth01 );
				active = true;
				break;
			}
			case engine::audio::frontier::AcousticMediumKind::SolidWall: {
				const float wallMass = ( safeWall > 0.0f ) ? safeWall : rt.config.defaultWallSurfaceMassKgM2;
				p.listenerMedium = engine::audio::frontier::AcousticMediumProperties::solidWall( wallMass );
				p.interveningWallSurfaceMassKgM2 = wallMass;
				p.submersionDepth01 = ( submersionDepth01 >= 0.0f && std::isfinite( submersionDepth01 ) )
										  ? std::clamp( submersionDepth01, 0.0f, 1.0f )
										  : 0.0f;
				p.bubbleModDepth01 = 0.0f;
				active = true;
				break;
			}
			case engine::audio::frontier::AcousticMediumKind::Vacuum: {
				p.listenerMedium = engine::audio::frontier::AcousticMediumProperties::vacuum();
				p.interveningWallSurfaceMassKgM2 = 0.0f;
				p.submersionDepth01 = 0.0f;
				p.bubbleModDepth01 = 0.0f;
				active = true;
				break;
			}
			case engine::audio::frontier::AcousticMediumKind::Custom: {
				p.listenerMedium.kind = engine::audio::frontier::AcousticMediumKind::Custom;
				p.interveningWallSurfaceMassKgM2 = safeWall;
				if ( submersionDepth01 >= 0.0f && std::isfinite( submersionDepth01 ) ) {
					p.submersionDepth01 = std::clamp( submersionDepth01, 0.0f, 1.0f );
				}
				if ( bubbleModDepth01 >= 0.0f && std::isfinite( bubbleModDepth01 ) ) {
					p.bubbleModDepth01 = std::clamp( bubbleModDepth01, 0.0f, 1.0f );
				}
				active = true;
				break;
			}
		}

		AudioRtCommand cmd{};
		cmd.kind = AudioRtCommandKind::SetMediumTransition;
		cmd.generation = mediumCmdGen_ + 1ull;
		cmd.activeFlag = active;
		cmd.mediumParams = p;
		if ( !rtCmdRing_.push( cmd ) ) {
			return false;
		}
		mediumCmdGen_ = cmd.generation;
		gameMediumParams_ = p;
		gameExpectedMediumTelemetry_ = rt.mediumDsp.evaluateTransition( p );
		desiredMediumKind_.store( p.listenerMedium.kind, std::memory_order_release );
		desiredMediumActive_.store( active, std::memory_order_release );
		return true;
	}

	bool setListenerMedium( const engine::audio::frontier::AcousticMediumProperties& listenerProps,
							float submersionDepth01 = -1.0f, float interveningWallSurfaceMassKgM2 = 0.0f,
							float propagationDistanceM = 5.0f, float boneConductionMix01 = 0.0f ) noexcept {
		if ( generativeAudio_ == nullptr || !generativeAudio_->mediumDsp.isPrepared() ) {
			return false;
		}
		const auto& rt = *generativeAudio_;
		auto p = gameMediumParams_;
		p.listenerMedium = listenerProps;
		p.propagationDistanceM =
			( std::isfinite( propagationDistanceM ) && propagationDistanceM >= 0.0f ) ? propagationDistanceM : 5.0f;
		p.interveningWallSurfaceMassKgM2 =
			( std::isfinite( interveningWallSurfaceMassKgM2 ) && interveningWallSurfaceMassKgM2 > 0.0f )
				? interveningWallSurfaceMassKgM2
				: listenerProps.surfaceMassKgM2;
		p.boneConductionMix01 =
			std::isfinite( boneConductionMix01 ) ? std::clamp( boneConductionMix01, 0.0f, 1.0f ) : 0.0f;
		const bool isWater = ( listenerProps.kind == engine::audio::frontier::AcousticMediumKind::Water ||
							   listenerProps.kind == engine::audio::frontier::AcousticMediumKind::Seawater );
		if ( submersionDepth01 >= 0.0f && std::isfinite( submersionDepth01 ) ) {
			p.submersionDepth01 = std::clamp( submersionDepth01, 0.0f, 1.0f );
		} else {
			p.submersionDepth01 = isWater ? 1.0f : 0.0f;
		}
		p.bubbleModDepth01 = isWater ? ( 0.35f * p.submersionDepth01 ) : 0.0f;
		const bool active = ( listenerProps.kind != engine::audio::frontier::AcousticMediumKind::Air ) ||
							( p.interveningWallSurfaceMassKgM2 > 0.0f ) || ( p.submersionDepth01 > 0.001f ) ||
							( p.sourceMedium.kind != engine::audio::frontier::AcousticMediumKind::Air ) ||
							( p.boneConductionMix01 > 0.001f );

		AudioRtCommand cmd{};
		cmd.kind = AudioRtCommandKind::SetMediumTransition;
		cmd.generation = mediumCmdGen_ + 1ull;
		cmd.activeFlag = active;
		cmd.mediumParams = p;
		if ( !rtCmdRing_.push( cmd ) ) {
			return false;
		}
		mediumCmdGen_ = cmd.generation;
		gameMediumParams_ = p;
		gameExpectedMediumTelemetry_ = rt.mediumDsp.evaluateTransition( p );
		desiredMediumKind_.store( p.listenerMedium.kind, std::memory_order_release );
		desiredMediumActive_.store( active, std::memory_order_release );
		return true;
	}

	bool setMediumTransitionParams( const engine::audio::frontier::MediumTransitionParams& params,
									bool active = true ) noexcept {
		if ( generativeAudio_ == nullptr || !generativeAudio_->mediumDsp.isPrepared() ) {
			return false;
		}
		AudioRtCommand cmd{};
		cmd.kind = AudioRtCommandKind::SetMediumTransition;
		cmd.generation = mediumCmdGen_ + 1ull;
		cmd.activeFlag = active;
		cmd.mediumParams = params;
		if ( !rtCmdRing_.push( cmd ) ) {
			return false;
		}
		mediumCmdGen_ = cmd.generation;
		gameMediumParams_ = params;
		gameExpectedMediumTelemetry_ = generativeAudio_->mediumDsp.evaluateTransition( params );
		desiredMediumKind_.store( params.listenerMedium.kind, std::memory_order_release );
		desiredMediumActive_.store( active, std::memory_order_release );
		return true;
	}

	[[nodiscard]] engine::audio::frontier::AcousticMediumKind listenerMediumKind() const noexcept {
		return generativeAudio_ != nullptr ? desiredMediumKind_.load( std::memory_order_acquire )
										   : engine::audio::frontier::AcousticMediumKind::Air;
	}
	[[nodiscard]] bool isListenerMediumActive() const noexcept {
		return generativeAudio_ != nullptr && desiredMediumActive_.load( std::memory_order_acquire );
	}
	[[nodiscard]] engine::audio::frontier::MediumTransitionTelemetry lastMediumTelemetry() const noexcept {
		if ( generativeAudio_ == nullptr ) {
			return engine::audio::frontier::MediumTransitionTelemetry{};
		}
		if ( rtAckedMediumGen_.load( std::memory_order_acquire ) >= mediumCmdGen_ ) {
			const auto snap = rtTelemetryPub_.load();
			if ( snap.hasMediumTelemetry ) {
				return snap.mediumTelemetry;
			}
		}
		return gameExpectedMediumTelemetry_;
	}
	[[nodiscard]] AudioRtBlockReport lastRtBlockReport() const noexcept { return rtTelemetryPub_.load().lastBlock; }

	// ---- Unit-Safe Spatial Listener & Modal Impacts ----

	[[nodiscard]] StudioResult<engine::fx::Unit>
	setListener( engine::units::Pos3Meters posM, simd_float3 forward, simd_float3 up,
				 engine::units::Vel3Mps velMps = engine::units::Vel3Mps::zero() ) noexcept {
		if ( !initialized_ || !spatialEngine_ ) {
			return studioErr<engine::fx::Unit>( StudioError{ StudioErrorCode::NotInitialized, "AudioStudio",
															 "AudioStudio is not initialized" } );
		}
		lastListenerPosM_ = posM;
		engine::audio::ListenerState l{};
		l.posCm = posM.toCm().raw();
		l.velMps = velMps.raw();
		l.forward = forward;
		l.up = up;
		const float fwdLen = simd_length( forward );
		const simd_float3 fwdNorm = ( fwdLen > 1e-6f ) ? ( forward / fwdLen ) : simd_make_float3( 1.0f, 0.0f, 0.0f );
		const float upLen = simd_length( up );
		const simd_float3 upNorm = ( upLen > 1e-6f ) ? ( up / upLen ) : simd_make_float3( 0.0f, 0.0f, 1.0f );
		const simd_float3 rawRight = simd_cross( fwdNorm, upNorm );
		const float rightLen = simd_length( rawRight );
		l.right = ( rightLen > 1e-6f ) ? ( rawRight / rightLen ) : simd_make_float3( 0.0f, -1.0f, 0.0f );
		lastListenerState_ = l;
		auto res = spatialEngine_->setListener( l );
		if ( !res ) {
			return studioErr<engine::fx::Unit>( StudioError{
				StudioErrorCode::AudioFailure, "AudioStudio.Spatial", "failed to enqueue listener state" } );
		}
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] StudioResult<engine::audio::VoiceHandle>
	playImpact( engine::units::Pos3Meters posM, engine::materials::StockKind materialArchetype,
				engine::units::Joules energy,
				engine::units::Meters characteristicDim = engine::units::Meters( 0.0f ), float wetness01 = 0.0f,
				engine::units::Vel3Mps velMps = engine::units::Vel3Mps::zero() ) noexcept {
		if ( !initialized_ || !spatialEngine_ ) {
			return studioErr<engine::audio::VoiceHandle>( StudioError{
				StudioErrorCode::NotInitialized, "AudioStudio", "AudioStudio is not initialized" } );
		}
		const float dimM = ( characteristicDim.raw() > 0.0f ) ? characteristicDim.raw()
															  : studioCfg_.defaultImpactCharacteristicDimM;
		const float impulseNs = impactImpulseNsFromEnergy( energy );
		const auto profile =
			engine::audio::modalProfileFromStock( materialArchetype, dimM, impulseNs, 0.29f, wetness01 );
		const auto spatial = makeImpactSpatial( posM, energy, velMps );
		const uint32_t seed = nextImpactSeed_++;
		auto res = spatialEngine_->playModalImpact( profile, spatial, seed );
		if ( !res ) {
			return studioErr<engine::audio::VoiceHandle>( StudioError{
				StudioErrorCode::AudioFailure, "AudioStudio.Impact", "failed to enqueue modal impact voice" } );
		}
		if ( energy.raw() > 25.0f ) {
			const float spl =
				std::min( 135.0f, studioCfg_.defaultImpactSplDb + std::log2( energy.raw() ) * 4.0f );
			AudioRtCommand cmd{};
			cmd.kind = AudioRtCommandKind::NotifyHdrEvent;
			cmd.hdrBus = engine::audio::MixBusId::Combat;
			cmd.hdrSplDb = spl;
			(void)rtCmdRing_.push( cmd );
		}
		return studioOk<engine::audio::VoiceHandle>( res.value() );
	}

	[[nodiscard]] StudioResult<engine::audio::VoiceHandle>
	playImpact( engine::units::Pos3Meters posM, engine::audio::ModalMaterialClass materialClass,
				engine::units::Joules energy,
				engine::units::Meters characteristicDim = engine::units::Meters( 0.0f ), float wetness01 = 0.0f,
				engine::units::Vel3Mps velMps = engine::units::Vel3Mps::zero() ) noexcept {
		if ( !initialized_ || !spatialEngine_ ) {
			return studioErr<engine::audio::VoiceHandle>( StudioError{
				StudioErrorCode::NotInitialized, "AudioStudio", "AudioStudio is not initialized" } );
		}
		const float dimM = ( characteristicDim.raw() > 0.0f ) ? characteristicDim.raw()
															  : studioCfg_.defaultImpactCharacteristicDimM;
		const float impulseNs = impactImpulseNsFromEnergy( energy );
		const auto profile =
			engine::audio::modalProfileFromClass( materialClass, dimM, impulseNs, 0.29f, wetness01 );
		const auto spatial = makeImpactSpatial( posM, energy, velMps );
		const uint32_t seed = nextImpactSeed_++;
		auto res = spatialEngine_->playModalImpact( profile, spatial, seed );
		if ( !res ) {
			return studioErr<engine::audio::VoiceHandle>( StudioError{
				StudioErrorCode::AudioFailure, "AudioStudio.Impact", "failed to enqueue modal impact voice" } );
		}
		return studioOk<engine::audio::VoiceHandle>( res.value() );
	}

	// ---- Frontier Biomechanical Vocal Tract Synthesis (0 WAV Bytes, 0 RT Allocs) ----

	// Smoothly updates an active vocal handle or triggers a fresh ExertionBreath voice if inactive/0.
	uint32_t triggerExertionBreath( uint32_t voiceId, float exertion01, float fatigue01, float breathPhase01,
									float tractLengthScale = 1.0f ) noexcept {
		if ( !initialized_ || !studioCfg_.enableVocalSynth ) {
			return 0u;
		}
		engine::audio::frontier::VocalBiomechanicalState bio{};
		bio.exertion01 = std::clamp( exertion01, 0.0f, 1.0f );
		bio.fatigue01 = std::clamp( fatigue01, 0.0f, 1.0f );
		bio.breathPhase01 = std::clamp( breathPhase01, 0.0f, 1.0f );
		bio.tractLengthScale = std::clamp( tractLengthScale, 0.45f, 3.5f );

		if ( voiceId != 0u && vocalSynth_.updateVoiceBiomechanicalState( voiceId, bio ) ) {
			return voiceId;
		}

		engine::audio::frontier::VocalVoiceParams params{};
		params.kind = engine::audio::frontier::VocalGestureKind::ExertionBreath;
		params.bio = bio;
		params.durationSec = studioCfg_.defaultVocalDurationSec;
		params.gain = studioCfg_.defaultVocalGain;
		return vocalSynth_.triggerVoice( params );
	}

	uint32_t
	triggerVocalGesture( engine::audio::frontier::VocalGestureKind kind, float exertion01, float fatigue01,
						 float breathPhase01, engine::units::Seconds duration = engine::units::Seconds( 0.0f ),
						 engine::units::LinearGain gain = engine::units::LinearGain( 0.0f ) ) noexcept {
		if ( !initialized_ || !studioCfg_.enableVocalSynth ) {
			return 0u;
		}
		engine::audio::frontier::VocalVoiceParams params{};
		params.kind = kind;
		params.bio.exertion01 = std::clamp( exertion01, 0.0f, 1.0f );
		params.bio.fatigue01 = std::clamp( fatigue01, 0.0f, 1.0f );
		params.bio.breathPhase01 = std::clamp( breathPhase01, 0.0f, 1.0f );
		params.durationSec = ( duration.raw() > 0.0f ) ? duration.raw() : studioCfg_.defaultVocalDurationSec;
		params.gain = ( gain.raw() > 0.0f ) ? gain.raw() : studioCfg_.defaultVocalGain;
		return vocalSynth_.triggerVoice( params );
	}

	// ---- Procedural Foley, Convolution IR & Mix Snapshots (Lock-Free SPSC -> RT Thread!) ----

	void configureScrapeMaterial( engine::materials::StockKind stock,
								  engine::units::Meters characteristicDim = engine::units::Meters( 0.4f ),
								  float wetness01 = 0.0f ) noexcept {
		if ( !initialized_ ) {
			return;
		}
		AudioRtCommand cmd{};
		cmd.kind = AudioRtCommandKind::ConfigureScrapeMaterial;
		cmd.scrapeStock = stock;
		cmd.floatA = characteristicDim.raw();
		cmd.floatB = wetness01;
		(void)rtCmdRing_.push( cmd );
	}

	void setScrapeContact( engine::units::Newtons normalForce, engine::units::MetersPerSecond slipVel,
						   engine::units::MetersPerSecond rollVel = engine::units::MetersPerSecond( 0.0f ),
						   float roughness01 = 0.55f, float wetness01 = 0.0f,
						   bool stickSlipCreak = false ) noexcept {
		if ( !initialized_ ) {
			return;
		}
		engine::audio::ScrapeContactInput inp{};
		inp.normalForceN = std::max( 0.0f, normalForce.raw() );
		inp.slipVelocityMps = slipVel.raw();
		inp.rollVelocityMps = rollVel.raw();
		inp.roughness01 = roughness01;
		inp.wetness01 = wetness01;
		inp.enableStickSlipCreak = stickSlipCreak;
		const bool active = ( inp.normalForceN > 0.0f ) && ( std::fabs( inp.slipVelocityMps ) > 0.001f ||
															 std::fabs( inp.rollVelocityMps ) > 0.001f );
		AudioRtCommand cmd{};
		cmd.kind = AudioRtCommandKind::SetScrapeContact;
		cmd.scrapeInput = inp;
		cmd.activeFlag = active;
		(void)rtCmdRing_.push( cmd );
	}

	void setAeroacousticWhoosh( engine::units::MetersPerSecond relativeSpeed,
								engine::units::Millimeters characteristicDimMm,
								float vortexIntensity01 = 0.85f ) noexcept {
		if ( !initialized_ ) {
			return;
		}
		engine::audio::AeroacousticInput inp{};
		inp.relativeSpeedMps = std::max( 0.0f, relativeSpeed.raw() );
		inp.characteristicDimM = characteristicDimMm.toMeters().raw();
		inp.vortexIntensity01 = vortexIntensity01;
		const bool active = ( inp.relativeSpeedMps > 0.25f );
		AudioRtCommand cmd{};
		cmd.kind = AudioRtCommandKind::SetAeroacousticWhoosh;
		cmd.whooshInput = inp;
		cmd.activeFlag = active;
		(void)rtCmdRing_.push( cmd );
	}

	bool triggerRaindrop( engine::audio::RainSurfaceKind surface, float dropDiameterMm = 2.4f,
						  float impactVelMps = 6.5f, uint32_t seed = 0u ) noexcept {
		if ( !initialized_ || !studioCfg_.enableProceduralFoley ||
			 surface == engine::audio::RainSurfaceKind::Count ) {
			return false;
		}
		AudioRtCommand cmd{};
		cmd.kind = AudioRtCommandKind::TriggerRaindrop;
		cmd.rainSurface = surface;
		cmd.floatA = dropDiameterMm;
		cmd.floatB = impactVelMps;
		cmd.u32A = seed;
		return rtCmdRing_.push( cmd );
	}

	void loadRoomImpulseResponse( std::span<const float> irMono, bool immediate = false ) noexcept {
		if ( !initialized_ || !studioCfg_.enableConvolutionReverb || irMono.empty() ) {
			return;
		}
		if ( convReverb_.loadImpulseResponse( irMono, immediate ) ) {
			convolutionLoaded_.store( true, std::memory_order_release );
		}
	}

	// Reclaims retired DSP graph instances whose replacement generation has been acked by RT.
	uint32_t reclaimRetiredDspGraphs() noexcept {
		const uint64_t acked = rtAckedDspGen_.load( std::memory_order_acquire );
		uint32_t reclaimed = 0u;
		for ( auto& slot : retiredDspSlots_ ) {
			if ( slot.graph != nullptr && slot.retiredAtGen <= acked ) {
				slot.graph.reset();
				slot.retiredAtGen = 0ull;
				++reclaimed;
			}
		}
		for ( size_t i = 0u; i < retiredDspOverflow_.size(); ) {
			if ( retiredDspOverflow_[i].retiredAtGen <= acked ) {
				retiredDspOverflow_[i] = std::move( retiredDspOverflow_.back() );
				retiredDspOverflow_.pop_back();
				++reclaimed;
			} else {
				++i;
			}
		}
		return reclaimed;
	}

	void bindDspGraph( const engine::audio::CompiledAudioDspGraph& graph ) {
		(void)reclaimRetiredDspGraphs();
		auto nextGraph = std::make_unique<engine::audio::AudioDspGraphInstance>();
		nextGraph->bind( graph, dspCfg_.denormalFlushThreshold,
						 std::max( dspCfg_.defaultBlockSize, maxBlockFrames_ ) );
		const uint64_t gen = nextDspGraphGen_ + 1ull;
		AudioRtCommand cmd{};
		cmd.kind = AudioRtCommandKind::BindDspGraph;
		cmd.generation = gen;
		cmd.dspGraphPtr = nextGraph.get();
		if ( !rtCmdRing_.push( cmd ) ) {
			// Command ring full; drop unused nextGraph safely without perturbing RT's live graph.
			return;
		}
		nextDspGraphGen_ = gen;
		if ( liveDspGraphOwner_ != nullptr ) {
			bool placed = false;
			for ( auto& slot : retiredDspSlots_ ) {
				if ( slot.graph == nullptr ) {
					slot.graph = std::move( liveDspGraphOwner_ );
					slot.retiredAtGen = gen;
					placed = true;
					break;
				}
			}
			if ( !placed ) {
				retiredDspOverflow_.push_back( RetiredDspGraphSlot{ std::move( liveDspGraphOwner_ ), gen } );
			}
		}
		liveDspGraphOwner_ = std::move( nextGraph );
		desiredDspGraphBound_.store( true, std::memory_order_release );
	}

	void unbindDspGraph() noexcept {
		(void)reclaimRetiredDspGraphs();
		const uint64_t gen = nextDspGraphGen_ + 1ull;
		AudioRtCommand cmd{};
		cmd.kind = AudioRtCommandKind::UnbindDspGraph;
		cmd.generation = gen;
		cmd.dspGraphPtr = nullptr;
		const bool pushed = rtCmdRing_.push( cmd );
		if ( pushed ) {
			nextDspGraphGen_ = gen;
		}
		if ( liveDspGraphOwner_ != nullptr ) {
			// Hold retired graph until RT acks `gen` (or until destruction if ring was full).
			const uint64_t retireGen = pushed ? gen : std::numeric_limits<uint64_t>::max();
			for ( auto& slot : retiredDspSlots_ ) {
				if ( slot.graph == nullptr ) {
					slot.graph = std::move( liveDspGraphOwner_ );
					slot.retiredAtGen = retireGen;
					break;
				}
			}
			// If all fixed slots are full, keep liveDspGraphOwner_ alive so RT never sees a dangling ptr.
		}
		if ( pushed ) {
			desiredDspGraphBound_.store( false, std::memory_order_release );
		}
	}

	[[nodiscard]] bool isDspGraphBound() const noexcept {
		return desiredDspGraphBound_.load( std::memory_order_acquire );
	}

	[[nodiscard]] uint64_t rtAckedDspGeneration() const noexcept {
		return rtAckedDspGen_.load( std::memory_order_acquire );
	}

	[[nodiscard]] size_t pendingRetiredDspGraphCount() const noexcept {
		size_t count = retiredDspOverflow_.size();
		for ( const auto& slot : retiredDspSlots_ ) {
			if ( slot.graph != nullptr ) {
				++count;
			}
		}
		return count;
	}

	void setMixSnapshot( const MixSnapshot& snap ) noexcept {
		if ( !initialized_ ) {
			return;
		}
		AudioRtCommand cmd{};
		cmd.kind = AudioRtCommandKind::SetMixSnapshot;
		cmd.mixSnapshot = snap;
		(void)rtCmdRing_.push( cmd );
	}

	// ---- Decoded Multi-Format File / Memory Voices (WAV, FLAC, Ogg/Vorbis, AAC/M4A, ALAC, CAF, AIFF) ----
	// Wires AudioCodecs -> DecodedVoicePool -> AcousticPropagationEngine / HrtfAmbisonicsDecoder
	// -> DynamicMixGraph (and direct N-channel processMultichannelDecodedRtBlock) with bit-verified
	// multichannel unity PCM parity, exact seek/loop boundaries, bounded voice scaling,
	// and strictly 0 audio-callback heap allocations!

	[[nodiscard]] engine::audio::AudioCodecResult<engine::audio::DecodedVoiceHandle>
	playDecodedFile( const std::filesystem::path& filePath,
					 engine::audio::MixBusId bus = engine::audio::MixBusId::Ambient, float gain = 1.0f,
					 bool looping = false, uint64_t loopStartFrame = 0ull, uint64_t loopEndFrame = 0ull,
					 bool primeRing = true, engine::events::EventBus* wakeBus = nullptr,
					 engine::events::SimTimeNs wakeAtNs = 0u,
					 engine::audio::AudioChannelLayout layoutOverride =
						 engine::audio::AudioChannelLayout::Unknown ) {
		if ( !initialized_ ) {
			return engine::audio::audioCodecErr<engine::audio::DecodedVoiceHandle>(
				engine::audio::AudioCodecErrorCode::CorruptHeader,
				engine::audio::AudioContainerFormat::Unknown, 0u, "AudioStudio is not initialized" );
		}
		engine::audio::DecodedVoiceParams p{};
		p.mixBusIndex = static_cast<uint8_t>( bus );
		p.gain = gain;
		p.splDb = 76.0f;
		p.spatialized = false;
		p.looping = looping;
		p.loopStartFrame = loopStartFrame;
		p.loopEndFrame = loopEndFrame;
		p.primeRing = primeRing;
		p.layoutOverride = layoutOverride;
		return decodedVoices_.openVoiceFile( filePath, p, wakeBus, wakeAtNs );
	}

	[[nodiscard]] engine::audio::AudioCodecResult<engine::audio::DecodedVoiceHandle>
	playDecodedBytes( std::vector<uint8_t> encodedBytes, std::string_view hint = {},
					  engine::audio::MixBusId bus = engine::audio::MixBusId::Ambient, float gain = 1.0f,
					  bool looping = false, uint64_t loopStartFrame = 0ull, uint64_t loopEndFrame = 0ull,
					  bool primeRing = true, engine::events::EventBus* wakeBus = nullptr,
					  engine::events::SimTimeNs wakeAtNs = 0u,
					  engine::audio::AudioChannelLayout layoutOverride =
						  engine::audio::AudioChannelLayout::Unknown ) {
		if ( !initialized_ ) {
			return engine::audio::audioCodecErr<engine::audio::DecodedVoiceHandle>(
				engine::audio::AudioCodecErrorCode::CorruptHeader,
				engine::audio::AudioContainerFormat::Unknown, 0u, "AudioStudio is not initialized" );
		}
		engine::audio::DecodedVoiceParams p{};
		p.mixBusIndex = static_cast<uint8_t>( bus );
		p.gain = gain;
		p.splDb = 76.0f;
		p.spatialized = false;
		p.looping = looping;
		p.loopStartFrame = loopStartFrame;
		p.loopEndFrame = loopEndFrame;
		p.primeRing = primeRing;
		p.layoutOverride = layoutOverride;
		return decodedVoices_.openVoiceBytes( std::move( encodedBytes ), hint, p, wakeBus, wakeAtNs );
	}

	[[nodiscard]] engine::audio::AudioCodecResult<engine::audio::DecodedVoiceHandle>
	playSpatialDecodedFile( const std::filesystem::path& filePath, engine::units::Pos3Meters posM,
							engine::audio::MixBusId bus = engine::audio::MixBusId::Ambient,
							float gain = 1.0f, float refDistanceM = 1.5f, float maxDistanceM = 60.0f,
							float rolloff = 1.0f, bool looping = false, bool primeRing = true,
							engine::events::EventBus* wakeBus = nullptr,
							engine::events::SimTimeNs wakeAtNs = 0u,
							const engine::audio::DynamicRoomEstimate* roomOpt = nullptr ) {
		if ( !initialized_ ) {
			return engine::audio::audioCodecErr<engine::audio::DecodedVoiceHandle>(
				engine::audio::AudioCodecErrorCode::CorruptHeader,
				engine::audio::AudioContainerFormat::Unknown, 0u, "AudioStudio is not initialized" );
		}
		const simd_float3 posCm = posM.toCm().raw();
		engine::audio::DecodedVoiceParams p{};
		p.mixBusIndex = static_cast<uint8_t>( bus );
		p.gain = gain;
		p.splDb = 80.0f;
		p.spatialized = true;
		p.posCm = { posCm.x, posCm.y, posCm.z };
		p.refDistanceM = refDistanceM;
		p.maxDistanceM = maxDistanceM;
		p.rolloff = rolloff;
		p.looping = looping;
		p.primeRing = primeRing;
		auto res = decodedVoices_.openVoiceFile( filePath, p, wakeBus, wakeAtNs );
		if ( res ) {
			(void)updateDecodedVoiceSpatial( res.value(), posM, roomOpt );
		}
		return res;
	}

	[[nodiscard]] engine::audio::AudioCodecResult<engine::audio::DecodedVoiceHandle>
	playSpatialDecodedBytes( std::vector<uint8_t> encodedBytes, std::string_view hint,
							 engine::units::Pos3Meters posM,
							 engine::audio::MixBusId bus = engine::audio::MixBusId::Ambient,
							 float gain = 1.0f, float refDistanceM = 1.5f, float maxDistanceM = 60.0f,
							 float rolloff = 1.0f, bool looping = false, bool primeRing = true,
							 engine::events::EventBus* wakeBus = nullptr,
							 engine::events::SimTimeNs wakeAtNs = 0u,
							 const engine::audio::DynamicRoomEstimate* roomOpt = nullptr ) {
		if ( !initialized_ ) {
			return engine::audio::audioCodecErr<engine::audio::DecodedVoiceHandle>(
				engine::audio::AudioCodecErrorCode::CorruptHeader,
				engine::audio::AudioContainerFormat::Unknown, 0u, "AudioStudio is not initialized" );
		}
		const simd_float3 posCm = posM.toCm().raw();
		engine::audio::DecodedVoiceParams p{};
		p.mixBusIndex = static_cast<uint8_t>( bus );
		p.gain = gain;
		p.splDb = 80.0f;
		p.spatialized = true;
		p.posCm = { posCm.x, posCm.y, posCm.z };
		p.refDistanceM = refDistanceM;
		p.maxDistanceM = maxDistanceM;
		p.rolloff = rolloff;
		p.looping = looping;
		p.primeRing = primeRing;
		auto res = decodedVoices_.openVoiceBytes( std::move( encodedBytes ), hint, p, wakeBus, wakeAtNs );
		if ( res ) {
			(void)updateDecodedVoiceSpatial( res.value(), posM, roomOpt );
		}
		return res;
	}

	// Evaluates AcousticPropagationEngine (raytraced occlusion + portal diffraction + arrival direction)
	// and updates the decoded voice's lock-free stereo panning, attenuation & occlusion LPF!
	engine::audio::AcousticPropagationResult
	updateDecodedVoiceSpatial( const engine::audio::DecodedVoiceHandle& handle,
							   engine::units::Pos3Meters posM,
							   const engine::audio::DynamicRoomEstimate* roomOpt = nullptr ) noexcept {
		engine::audio::AcousticPropagationResult prop{};
		if ( !initialized_ || !handle.valid() ) {
			return prop;
		}
		engine::audio::AcousticSourceQuery q{};
		q.sourceId = handle.slot;
		q.posCm = posM.toCm().raw();
		q.sourcePowerDbSpl = decodedVoices_.voiceSplDb( handle.slot );
		prop = propagationEngine_.evaluateSource( q, lastListenerState_.posCm, roomOpt );

		const simd_float3 arrivalRaw =
			( simd_length( prop.diffractedDir ) > 1e-4f ) ? prop.diffractedDir : prop.directDir;
		const float arrivalLen = simd_length( arrivalRaw );
		const simd_float3 arrivalDir =
			( arrivalLen > 1e-6f ) ? ( arrivalRaw / arrivalLen ) : simd_make_float3( 1.0f, 0.0f, 0.0f );

		engine::audio::DecodedVoiceSpatialUpdate sp{};
		sp.distanceM = prop.apparentDistanceM;
		sp.panMinus1To1 = std::clamp( simd_dot( arrivalDir, lastListenerState_.right ), -1.0f, 1.0f );
		sp.directTransmission01 = prop.directTransmission01;
		sp.diffractionGain01 = prop.diffractionGain01;
		sp.occlusion01 = prop.occlusion01;
		sp.sampleRateHz = studioCfg_.sampleRateHz;
		decodedVoices_.updateVoiceSpatial( handle, sp );
		return prop;
	}

	bool seekDecodedVoice( const engine::audio::DecodedVoiceHandle& handle, uint64_t targetFrame,
						   bool immediatePump = true, engine::events::EventBus* wakeBus = nullptr,
						   engine::events::SimTimeNs wakeAtNs = 0u ) noexcept {
		return initialized_ &&
			   decodedVoices_.seekVoice( handle, targetFrame, immediatePump, wakeBus, wakeAtNs );
	}

	void stopDecodedVoice( const engine::audio::DecodedVoiceHandle& handle ) noexcept {
		if ( initialized_ ) {
			decodedVoices_.stopVoice( handle );
		}
	}

	engine::audio::DecodedVoicePumpReport
	pumpDecodedStreams( uint32_t maxFramesPerVoice = 0u,
						const engine::events::EventRuntime* evRt = nullptr ) noexcept {
		return initialized_ ? decodedVoices_.pumpIo( maxFramesPerVoice, evRt )
							: engine::audio::DecodedVoicePumpReport{};
	}

	void registerStreamWorkerWithScheduler(
		engine::audio::AudioStreamSchedulerWorker& worker, engine::tick::SystemScheduler& scheduler,
		engine::events::EventBus& bus,
		engine::tick::DomainId domainId = engine::events::kGlobalDomain,
		uint32_t pumpHz = 60u ) {
		worker.bindPools( &decodedVoices_, &streamPool_ );
		worker.registerWithScheduler( scheduler, bus, domainId, pumpHz );
	}

	// ---- Hard Real-Time Audio Block Render (STRICTLY 0 HEAP ALLOCATIONS!) ----
	// Drains SPSC game-thread commands and chunks arbitrary frame counts (e.g. 512/1024 CoreAudio
	// callbacks) cleanly across pre-allocated scratch slices with zero silence dropouts!
	AudioRtBlockReport processRtBlock( float* outL, float* outR, uint32_t frames ) noexcept {
		AudioRtBlockReport report{};
		if ( !initialized_ || !spatialEngine_ || outL == nullptr || outR == nullptr || frames == 0u ) {
			return report;
		}

		GenerativeMusicLipSyncAndMediumAudioRuntime* genAudio =
			rtGenerativeAudio_.load( std::memory_order_acquire );
		drainRtCommands( genAudio );

		const uint32_t mixCap = studioCfg_.enableDynamicMix ? mixGraph_.maxBlockSize() : maxBlockFrames_;
		const uint32_t maxChunk = std::max( 1u, std::min( maxBlockFrames_, mixCap ) );

		uint32_t offset = 0u;
		bool firstChunk = true;
		bool analyzedLiveVocals = false;
		float peak = 0.0f;

		while ( offset < frames ) {
			const uint32_t n = std::min( frames - offset, maxChunk );
			float* dstL = outL + offset;
			float* dstR = outR + offset;

			if ( studioCfg_.enableDynamicMix ) {
				mixGraph_.beginBlock( n );
			} else {
				std::memset( dstL, 0, size_t( n ) * sizeof( float ) );
				std::memset( dstR, 0, size_t( n ) * sizeof( float ) );
			}

			// 1. Render SpatialAudioEngine (modal impacts, ITD/ILD, FDN room reverb) into pre-allocated scratch.
			const auto chunkSpatial =
				spatialEngine_->renderBlock( spatialInterleavedScratch_.data(), n, studioCfg_.sampleRateHz );
			report.spatial.activePhysicalVoices = chunkSpatial.activePhysicalVoices;
			report.spatial.activeVirtualVoices = chunkSpatial.activeVirtualVoices;
			report.spatial.commandsProcessed += chunkSpatial.commandsProcessed;
			report.spatial.virtualizations += chunkSpatial.virtualizations;
			report.spatial.promotions += chunkSpatial.promotions;
			report.spatial.peakAbsSample = std::max( report.spatial.peakAbsSample, chunkSpatial.peakAbsSample );

			for ( uint32_t i = 0u; i < n; ++i ) {
				busLScratch_[i] = spatialInterleavedScratch_[size_t( i ) * 2u];
				busRScratch_[i] = spatialInterleavedScratch_[size_t( i ) * 2u + 1u];
			}

			if ( studioCfg_.enableDynamicMix ) {
				mixGraph_.submitBusAudio( engine::audio::MixBusId::Combat, busLScratch_.data(),
										  busRScratch_.data(), n, studioCfg_.defaultImpactSplDb );
			} else {
				for ( uint32_t i = 0u; i < n; ++i ) {
					dstL[i] += busLScratch_[i];
					dstR[i] += busRScratch_[i];
				}
			}

			// 2. Render Frontier VocalTractSynthesizer (+ optional PartitionedConvolutionEngine room tail
			//    + optional real-time 15-viseme / FACS lip-sync envelope extraction).
			if ( studioCfg_.enableVocalSynth ) {
				vocalSynth_.renderBlock( vocalMonoScratch_.data(), n, true );
				if ( genAudio != nullptr && genAudio->analyzeLiveVocals && genAudio->lipSync.isPrepared() ) {
					genAudio->lipSync.analyzeFrame( std::span<const float>( vocalMonoScratch_.data(), n ),
													genAudio->lastVisemes, genAudio->lastFacs );
					analyzedLiveVocals = true;
				}
				const float* vocalToMix = vocalMonoScratch_.data();
				if ( studioCfg_.enableConvolutionReverb &&
					 convolutionLoaded_.load( std::memory_order_acquire ) && convReverb_.isInitialized() ) {
					convReverb_.processBlock( vocalMonoScratch_.data(), convMonoScratch_.data(), n );
					vocalToMix = convMonoScratch_.data();
				}
				if ( studioCfg_.enableDynamicMix ) {
					mixGraph_.submitBusAudio( engine::audio::MixBusId::Dialogue, vocalToMix, vocalToMix, n,
											  studioCfg_.defaultVocalSplDb );
				} else {
					for ( uint32_t i = 0u; i < n; ++i ) {
						dstL[i] += vocalToMix[i];
						dstR[i] += vocalToMix[i];
					}
				}
			}

			// 3. Render active ProceduralFoley (scrape/roll + aeroacoustic whoosh + physical raindrops).
			const bool hasRain = ( rainSynth_.activeDropCount() > 0u );
			if ( studioCfg_.enableProceduralFoley && ( scrapeActive_ || whooshActive_ || hasRain ) ) {
				std::memset( foleyMonoScratch_.data(), 0, size_t( n ) * sizeof( float ) );
				if ( scrapeActive_ ) {
					scrapeSynth_.renderBlock( activeScrape_, foleyMonoScratch_.data(), n );
				}
				if ( whooshActive_ ) {
					whooshSynth_.renderBlock( activeWhoosh_, whooshMonoScratch_.data(), n );
					for ( uint32_t i = 0u; i < n; ++i ) {
						foleyMonoScratch_[i] += whooshMonoScratch_[i];
					}
				}
				if ( hasRain ) {
					rainSynth_.renderBlock( rainMonoScratch_.data(), n );
					for ( uint32_t i = 0u; i < n; ++i ) {
						foleyMonoScratch_[i] += rainMonoScratch_[i];
					}
				}
				if ( studioCfg_.enableDynamicMix ) {
					mixGraph_.submitBusAudio( engine::audio::MixBusId::Foley, foleyMonoScratch_.data(),
											  foleyMonoScratch_.data(), n, 76.0f );
				} else {
					for ( uint32_t i = 0u; i < n; ++i ) {
						dstL[i] += foleyMonoScratch_[i];
						dstR[i] += foleyMonoScratch_[i];
					}
				}
			}

			// 4. Optional AdaptiveMusicDirector stems & Frontier AdaptiveGenerativeMusicEngine.
			if ( studioCfg_.enableMusicDirector ) {
				(void)musicDirector_.renderBlock( musicLScratch_.data(), musicRScratch_.data(), n );
				if ( studioCfg_.enableDynamicMix ) {
					mixGraph_.submitBusAudio( engine::audio::MixBusId::Music, musicLScratch_.data(),
											  musicRScratch_.data(), n, 72.0f );
				} else {
					for ( uint32_t i = 0u; i < n; ++i ) {
						dstL[i] += musicLScratch_[i];
						dstR[i] += musicRScratch_[i];
					}
				}
			}
			if ( genAudio != nullptr && genAudio->renderGenerativeMusic && genAudio->music.isPrepared() ) {
				genAudio->music.processBlock( genAudio->genMusicLScratch.data(),
											  genAudio->genMusicRScratch.data(), n );
				if ( studioCfg_.enableDynamicMix ) {
					mixGraph_.submitBusAudio( engine::audio::MixBusId::Music, genAudio->genMusicLScratch.data(),
											  genAudio->genMusicRScratch.data(), n, 72.0f );
				} else {
					for ( uint32_t i = 0u; i < n; ++i ) {
						dstL[i] += genAudio->genMusicLScratch[i];
						dstR[i] += genAudio->genMusicRScratch[i];
					}
				}
			}

			// 5. Optional compiled AudioDspGraphInstance insert (uses RT-owned pointer + dedicated scratch).
			if ( rtActiveDspGraph_ != nullptr ) {
				std::memset( dspLScratch_.data(), 0, size_t( n ) * sizeof( float ) );
				std::memset( dspRScratch_.data(), 0, size_t( n ) * sizeof( float ) );
				rtActiveDspGraph_->processBlock( dspLScratch_.data(), dspRScratch_.data(), n,
												 float( studioCfg_.sampleRateHz ) );
				if ( studioCfg_.enableDynamicMix ) {
					mixGraph_.submitBusAudio( engine::audio::MixBusId::Ambient, dspLScratch_.data(),
											  dspRScratch_.data(), n, 68.0f );
				} else {
					for ( uint32_t i = 0u; i < n; ++i ) {
						dstL[i] += dspLScratch_[i];
						dstR[i] += dspRScratch_[i];
					}
				}
			}

			// 5b. Render active file/memory decoded streaming voices (WAV/FLAC/Ogg-Vorbis/AAC/ALAC/CAF/AIFF)
			//     into pre-allocated scratch (strictly 0 locks & 0 heap allocs!):
			//     - Ambisonics (1st/2nd/3rd-order ACN/SN3D) decodes full planar HOA -> HrtfAmbisonicsDecoder
			//       binaural stereo when studioCfg_.enableHrtfAmbisonics is enabled.
			//     - Mono/Stereo preserves bit-exact unity PCM; Quad/5.1/7.1 uses ITU-R BS.775-3 fold-down
			//       into DynamicMixGraph (or full N-channel output via processMultichannelDecodedRtBlock).
			if ( decodedVoices_.hasActiveVoices() ) {
				const uint32_t maxV = decodedVoices_.maxVoices();
				for ( uint32_t slot = 0u; slot < maxV; ++slot ) {
					bool rendered = false;
					if ( studioCfg_.enableHrtfAmbisonics && decodedVoices_.isVoiceAmbisonics( slot ) ) {
						uint32_t vCh = 0u;
						engine::audio::AudioChannelLayout vLayout =
							engine::audio::AudioChannelLayout::Unknown;
						const uint32_t got = decodedVoices_.renderVoicePlanarRt(
							slot, decodedVoicePlanarPtrs_.data(), engine::audio::kHoaMaxChannels, n,
							decodedVoiceInterleavedScratch_.data(), decodedVoiceInterleavedScratch_.size(),
							&vCh, &vLayout, studioCfg_.sampleRateHz );
						if ( got > 0u && vCh >= 4u ) {
							engine::audio::HoaOrder hoaOrder = engine::audio::HoaOrder::First;
							if ( vLayout == engine::audio::AudioChannelLayout::Ambisonics3rdOrder &&
								 vCh >= 16u ) {
								hoaOrder = engine::audio::HoaOrder::Third;
							} else if ( vLayout == engine::audio::AudioChannelLayout::Ambisonics2ndOrder &&
										vCh >= 9u ) {
								hoaOrder = engine::audio::HoaOrder::Second;
							}
							hrtfDecoder_.decodeBinauralBlock( decodedVoiceHoaBus_,
															  decodedVoiceLScratch_.data(),
															  decodedVoiceRScratch_.data(), n, hoaOrder );
							rendered = true;
						}
					} else {
						rendered = decodedVoices_.renderVoiceStereoRt(
							slot, decodedVoiceLScratch_.data(), decodedVoiceRScratch_.data(), n,
							decodedVoiceInterleavedScratch_.data(),
							decodedVoiceInterleavedScratch_.size(), studioCfg_.sampleRateHz );
					}
					if ( !rendered ) {
						continue;
					}
					if ( studioCfg_.enableDynamicMix ) {
						const uint8_t busIdx = std::min<uint8_t>(
							decodedVoices_.voiceMixBusIndex( slot ),
							static_cast<uint8_t>( engine::audio::kMixBusCount - 1u ) );
						mixGraph_.submitBusAudio( static_cast<engine::audio::MixBusId>( busIdx ),
												  decodedVoiceLScratch_.data(),
												  decodedVoiceRScratch_.data(), n,
												  decodedVoices_.voiceSplDb( slot ) );
					} else {
						for ( uint32_t i = 0u; i < n; ++i ) {
							dstL[i] += decodedVoiceLScratch_[i];
							dstR[i] += decodedVoiceRScratch_[i];
						}
					}
				}
			}

			// 6. Final HDR DynamicMixGraph master mix + ITU-R BS.1770-4 LUFS + -1.0 dBTP limiter.
			if ( studioCfg_.enableDynamicMix ) {
				const auto chunkMix = mixGraph_.processMixBlock( dstL, dstR, n );
				if ( firstChunk ) {
					report.mix = chunkMix;
				} else {
					report.mix.hdrWindowTopDb = chunkMix.hdrWindowTopDb;
					report.mix.momentaryLufs = chunkMix.momentaryLufs;
					report.mix.shortTermLufs = chunkMix.shortTermLufs;
					report.mix.integratedLufs = chunkMix.integratedLufs;
					report.mix.masterPeakLinear =
						std::max( report.mix.masterPeakLinear, chunkMix.masterPeakLinear );
					report.mix.busEffectiveGain = chunkMix.busEffectiveGain;
				}
			}

			// 7. Optional physical acoustic medium-transition master insert (Water / Wall-Occluded / Vacuum).
			if ( genAudio != nullptr && genAudio->mediumActive && genAudio->mediumDsp.isPrepared() ) {
				std::memcpy( genAudio->mediumInLScratch.data(), dstL, size_t( n ) * sizeof( float ) );
				std::memcpy( genAudio->mediumInRScratch.data(), dstR, size_t( n ) * sizeof( float ) );
				genAudio->mediumDsp.processBlockStereo( genAudio->mediumInLScratch.data(),
														genAudio->mediumInRScratch.data(), dstL, dstR, n,
														genAudio->mediumParams );
				genAudio->lastMediumTelemetry = genAudio->mediumDsp.lastTelemetry();
			}

			for ( uint32_t i = 0u; i < n; ++i ) {
				peak = std::max( peak, std::max( std::fabs( dstL[i] ), std::fabs( dstR[i] ) ) );
			}
			report.framesRendered += n;
			offset += n;
			firstChunk = false;
		}

		report.peakAbsSample = peak;

		// Publish lip-sync envelope & RT telemetry back to game thread wait-free via atomic triple-buffers!
		if ( analyzedLiveVocals && genAudio != nullptr ) {
			rtLipSyncPub_.publish( buildLipSyncSample( genAudio->lipSync ) );
			rtLipSyncEpoch_.fetch_add( 1ull, std::memory_order_release );
		}
		AudioRtTelemetrySnapshot snap{};
		snap.lastBlock = report;
		if ( genAudio != nullptr ) {
			if ( genAudio->mediumDsp.isPrepared() ) {
				snap.mediumTelemetry = genAudio->lastMediumTelemetry;
				snap.hasMediumTelemetry = true;
			}
			if ( genAudio->music.isPrepared() ) {
				snap.musicalClock = genAudio->music.clockState();
				snap.hasMusicalClock = true;
			}
		}
		rtTelemetryPub_.publish( snap );
		return report;
	}

	// ---- Hard Real-Time Full-Fidelity Multichannel Audio Block Render (0 HEAP ALLOCATIONS!) ----
	// Renders active decoded file/memory voices (WAV/PCM, FLAC, Ogg/Vorbis, AAC/M4A, ALAC, CAF, AIFF)
	// directly into an N-channel interleaved float32 output buffer (Mono, Stereo, Quad, 5.1, 7.1,
	// Ambisonics, or arbitrary authored channel count) — NEVER collapsing through mono ADPCM!
	// When a single voice matches `outChannels` at unity gain, output is BIT-EXACT float32 PCM.
	// Returns the peak count of active decoded voices mixed into the block.
	[[nodiscard]] uint32_t processMultichannelDecodedRtBlock( float* outInterleaved, uint32_t outChannels,
															  uint32_t frames,
															  uint32_t targetSampleRateHz = 0u ) noexcept {
		if ( !initialized_ || outInterleaved == nullptr || outChannels == 0u || frames == 0u ) {
			return 0u;
		}
		std::memset( outInterleaved, 0, size_t( frames ) * size_t( outChannels ) * sizeof( float ) );
		if ( !decodedVoices_.hasActiveVoices() ) {
			return 0u;
		}
		const uint32_t maxV = decodedVoices_.maxVoices();
		uint32_t mixedVoices = 0u;
		uint32_t offset = 0u;
		while ( offset < frames ) {
			const uint32_t n = std::min( frames - offset, maxBlockFrames_ );
			float* chunkDst = outInterleaved + size_t( offset ) * size_t( outChannels );
			uint32_t chunkVoices = 0u;
			for ( uint32_t slot = 0u; slot < maxV; ++slot ) {
				uint32_t vCh = 0u;
				engine::audio::AudioChannelLayout vLayout = engine::audio::AudioChannelLayout::Unknown;
				const uint32_t got = decodedVoices_.renderVoiceMultichannelRt(
					slot, decodedVoiceInterleavedScratch_.data(), n, decodedVoiceInterleavedScratch_.size(),
					&vCh, &vLayout, nullptr, targetSampleRateHz );
				if ( vCh == 0u || got == 0u ) {
					continue;
				}
				const float* src = decodedVoiceInterleavedScratch_.data();
				if ( vCh == outChannels ) {
					const size_t total = size_t( n ) * size_t( outChannels );
					if ( chunkVoices == 0u ) {
						std::memcpy( chunkDst, src, total * sizeof( float ) );
					} else {
						for ( size_t i = 0u; i < total; ++i ) {
							chunkDst[i] += src[i];
						}
					}
				} else if ( outChannels == 2u ) {
					for ( uint32_t f = 0u; f < n; ++f ) {
						float l = 0.0f;
						float r = 0.0f;
						engine::audio::DecodedVoicePool::foldMultichannelFrameToStereo(
							src + size_t( f ) * vCh, vCh, vLayout, l, r );
						chunkDst[size_t( f ) * 2u] += l;
						chunkDst[size_t( f ) * 2u + 1u] += r;
					}
				} else if ( vCh == 1u ) {
					constexpr float kInvSqrt2 = 0.7071067811865475244f;
					for ( uint32_t f = 0u; f < n; ++f ) {
						const float m = src[f];
						if ( outChannels == 6u || outChannels == 8u ) {
							chunkDst[size_t( f ) * outChannels + 2u] += m;
						} else {
							chunkDst[size_t( f ) * outChannels] += m * kInvSqrt2;
							if ( outChannels >= 2u ) {
								chunkDst[size_t( f ) * outChannels + 1u] += m * kInvSqrt2;
							}
						}
					}
				} else {
					const uint32_t copyCh = std::min( vCh, outChannels );
					for ( uint32_t f = 0u; f < n; ++f ) {
						for ( uint32_t c = 0u; c < copyCh; ++c ) {
							chunkDst[size_t( f ) * outChannels + c] += src[size_t( f ) * vCh + c];
						}
					}
				}
				++chunkVoices;
			}
			mixedVoices = std::max( mixedVoices, chunkVoices );
			offset += n;
		}
		return mixedVoices;
	}

	// ---- Direct Access to All 9 Underlying Audio Subsystems ----
	[[nodiscard]] engine::audio::SpatialAudioEngine& spatial() noexcept { return *spatialEngine_; }
	[[nodiscard]] engine::audio::AcousticPropagationEngine& propagation() noexcept {
		return propagationEngine_;
	}
	[[nodiscard]] engine::audio::HrtfAmbisonicsDecoder& hrtf() noexcept { return hrtfDecoder_; }
	[[nodiscard]] engine::audio::DynamicHoaSoundfieldBus& hoaBus() noexcept { return hoaBus_; }
	[[nodiscard]] engine::audio::AudioDspGraphInstance& dspGraph() noexcept {
		return liveDspGraphOwner_ != nullptr ? *liveDspGraphOwner_ : emptyDspGraph_;
	}
	[[nodiscard]] engine::audio::ScrapeRollSynthesizer& scrapeFoley() noexcept { return scrapeSynth_; }
	[[nodiscard]] engine::audio::AeroacousticWhooshSynth& whooshFoley() noexcept { return whooshSynth_; }
	[[nodiscard]] engine::audio::RaindropSurfaceSynth& rainFoley() noexcept { return rainSynth_; }
	[[nodiscard]] engine::audio::DynamicMixGraph& mixGraph() noexcept { return mixGraph_; }
	[[nodiscard]] engine::audio::AdaptiveMusicDirector& musicDirector() noexcept { return musicDirector_; }
	[[nodiscard]] engine::audio::AudioStreamPool& streamPool() noexcept { return streamPool_; }
	[[nodiscard]] engine::audio::DecodedVoicePool& decodedVoices() noexcept { return decodedVoices_; }
	[[nodiscard]] const engine::audio::AudioCodecsConfig& codecsConfig() const noexcept { return codecsCfg_; }
	[[nodiscard]] engine::audio::frontier::PartitionedConvolutionEngine& convolutionReverb() noexcept {
		return convReverb_;
	}
	[[nodiscard]] engine::audio::frontier::VocalTractSynthesizer& vocalSynth() noexcept { return vocalSynth_; }
	[[nodiscard]] const engine::audio::frontier::GenerativeMusicLipSyncAndMediumAudioConfig&
	generativeAudioConfig() const noexcept {
		return genAudioCfg_;
	}
	[[nodiscard]] GenerativeMusicLipSyncAndMediumAudioRuntime* generativeAudio() noexcept {
		return generativeAudio_.get();
	}
	[[nodiscard]] const GenerativeMusicLipSyncAndMediumAudioRuntime* generativeAudio() const noexcept {
		return generativeAudio_.get();
	}
	[[nodiscard]] engine::audio::frontier::AdaptiveGenerativeMusicEngine* generativeMusic() noexcept {
		return generativeAudio_ != nullptr ? &generativeAudio_->music : nullptr;
	}
	[[nodiscard]] const engine::audio::frontier::AdaptiveGenerativeMusicEngine*
	generativeMusic() const noexcept {
		return generativeAudio_ != nullptr ? &generativeAudio_->music : nullptr;
	}
	[[nodiscard]] engine::audio::frontier::RealTimeLipSyncAnalyzer* lipSyncAnalyzer() noexcept {
		return generativeAudio_ != nullptr ? &generativeAudio_->lipSync : nullptr;
	}
	[[nodiscard]] const engine::audio::frontier::RealTimeLipSyncAnalyzer* lipSyncAnalyzer() const noexcept {
		return generativeAudio_ != nullptr ? &generativeAudio_->lipSync : nullptr;
	}
	[[nodiscard]] engine::audio::frontier::AcousticMediumTransitionDsp* acousticMediumDsp() noexcept {
		return generativeAudio_ != nullptr ? &generativeAudio_->mediumDsp : nullptr;
	}
	[[nodiscard]] const engine::audio::frontier::AcousticMediumTransitionDsp*
	acousticMediumDsp() const noexcept {
		return generativeAudio_ != nullptr ? &generativeAudio_->mediumDsp : nullptr;
	}
#ifdef __OBJC__
	[[nodiscard]] engine::audio::frontier::HardwareRtAcousticsEngine& hardwareRtAcoustics() noexcept {
		return hwRtAcoustics_;
	}
	[[nodiscard]] StudioResult<engine::fx::Unit>
	initializeHardwareRtAcoustics( id<MTLDevice> dev, id<MTLCommandQueue> queue,
								   id<MTLLibrary> precompiledLib = nil ) {
		if ( !initialized_ ) {
			return studioErr<engine::fx::Unit>( StudioError{ StudioErrorCode::NotInitialized,
															 "AudioStudio.HwRtAcoustics",
															 "AudioStudio is not initialized" } );
		}
		try {
			hwRtAcoustics_.init( dev, queue, rtAcousticsCfg_, precompiledLib );
			hwRtAcousticsReady_ = true;
			return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
		} catch ( const std::exception& ex ) {
			return studioErr<engine::fx::Unit>(
				StudioError{ StudioErrorCode::AudioFailure, "AudioStudio.HwRtAcoustics", ex.what() } );
		}
	}
#endif
	[[nodiscard]] bool isHardwareRtAcousticsReady() const noexcept { return hwRtAcousticsReady_; }
};

} // namespace engine::api
