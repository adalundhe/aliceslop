#pragma once
#include "Engine/Audio/SpatialAudioEngine.hpp"
#include "Engine/Audio/Frontier/HardwareRtAcoustics.hpp"
#include "Engine/Audio/Frontier/PartitionedConvolutionAndVocalSynth.hpp"
#include "Engine/Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio.hpp"
#include "Engine/Biomechanics/PhysiologyExertion.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.hpp"
#include "Game/Enemies/Procession.hpp"
#include "Game/Audio/AshSound.hpp"
#include "Game/Audio/ThunderSound.hpp"
#include "Game/Combat/ImpactAudio.hpp"
#include "Game/Audio/RainSound.hpp"
#include "Game/Audio/FilterSound.hpp"
#include "Game/Graphs/Generated/ReplyBell.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifdef __OBJC__
#import <AVFAudio/AVFAudio.h>
#include "Game/City/City.hpp"
#include "Resources/Generated/Storm.hpp"
#include <cstdio>
#endif

namespace orra {
// The play view publishes one complete listener state. Only the render
// callback touches oscillator phases, noise, filters and delay memory.
struct SoundMix {
	uint16_t stroke = 0;
	uint8_t room : 4 = 0, windMps : 4 = 0;
	uint8_t lampLeft = 0, lampRight = 0;
	int8_t bellPan = 0;
	// Two environment flags and four equal-power wing gains share
	// the final 16 bits of the original room descriptor.
	uint16_t sheltered : 1 = 0, live : 1 = 0, lowLeft : 4 = 0, lowRight : 4 = 0, highLeft : 3 = 0,
						 highRight : 3 = 0;
	ambience::ThunderCue thunder{};
	combat::ImpactMix impacts{};
	ambience::RainCue rain{};
	ambience::FilterMix filter{};
	// One metre per second per code. Keep calm at zero and smooth the
	// resulting gain in the existing two-band district wind filter.
	void air( V3 velocityMps ) {
		const float speed = simd_length( velocityMps );
		windMps = std::isfinite( speed ) ? uint8_t( std::min( 15.f, speed + .5f ) ) : 0;
	}
	void flight( AshLevels levels ) {
		lowLeft = levels[0];
		lowRight = levels[1];
		highLeft = levels[2];
		highRight = levels[3];
	}
	AshLevels flight() const {
		return { uint8_t( lowLeft ), uint8_t( lowRight ), uint8_t( highLeft ), uint8_t( highRight ) };
	}
	bool operator==( const SoundMix& ) const = default;
};
static_assert( sizeof( SoundMix ) == 40 + sizeof( combat::ImpactMix ) + sizeof( ambience::FilterMix ) &&
			   std::atomic<unsigned>::is_always_lock_free );

// One view writer, one source callback. Each owns a different slot. An
// exchange transfers ownership through the third slot, without a retry
// loop, a wide atomic load or a lock in the audio callback.
class ListenerSnapshots {
	static constexpr unsigned pending = 4;
	std::array<SoundMix, 3> slot{};
	unsigned writeSlot = 0, readSlot = 1;
	std::atomic<unsigned> spare{ 2 };

public:
	void publish( SoundMix value ) noexcept {
		slot[writeSlot] = value;
		writeSlot = spare.exchange( writeSlot | pending, std::memory_order_acq_rel ) & ~pending;
	}
	SoundMix read() noexcept {
		if ( spare.load( std::memory_order_acquire ) & pending )
			readSlot = spare.exchange( readSlot, std::memory_order_acq_rel ) & ~pending;
		return slot[readSlot];
	}
};

// Lock-free wait-free 3-slot side-channel for live player biomechanical vocal exertion
// (preserves exact SoundMix ABI while streaming breath/exertion drive to Frontier VocalTractSynthesizer).
static_assert( std::is_trivially_copyable_v<::engine::biomechanics::VocalExertionDrive> );
class VocalExertionSnapshots {
	static constexpr unsigned pending = 4;
	std::array<::engine::biomechanics::VocalExertionDrive, 3> slot{};
	unsigned writeSlot = 0, readSlot = 1;
	std::atomic<unsigned> spare{ 2 };

public:
	void publish( ::engine::biomechanics::VocalExertionDrive value ) noexcept {
		slot[writeSlot] = value;
		writeSlot = spare.exchange( writeSlot | pending, std::memory_order_acq_rel ) & ~pending;
	}
	::engine::biomechanics::VocalExertionDrive read() noexcept {
		if ( spare.load( std::memory_order_acquire ) & pending )
			readSlot = spare.exchange( readSlot, std::memory_order_acq_rel ) & ~pending;
		return slot[readSlot];
	}
};

namespace ambience {
// Stable district IDs in the four-bit listener payload. Acoustic values
// come exclusively from the project registry.
struct Room {
	std::string_view name;
};
inline constexpr Room rooms[] = {
	{ "Bell Street" }, { "Lily Quay" }, { "Winter Gardens" }, { "Vale's Mortuary" },
	{ "Flower Station" }, { "Vesper's Opera" }, { "The Provost's Carillon" },
	{ "Chapel of Lost Hours" }, { "Choir Gallery" }, { "Blind Cistern" }, { "The Black Conduit" }
};
constexpr float rate = 48000.f;
static_assert( rate == ThunderCue::sampleRate );
static_assert( rate == combat::ImpactMix::rate );
static_assert( std::size( rooms ) <= 16 );
constexpr float angular = 6.28318530718f / rate;
inline float smooth( float& x, float target, float amount ) {
	x += ( target - x ) * amount;
	return x;
}
// A damped oscillator. A stroke changes velocity, leaving displacement
// continuous even if the previous chime has not died away.
struct Mode {
	float velocity = 0, displacement = 0;
	float Next( float step, float decay, float impulse ) noexcept {
		velocity = ( velocity - step * displacement ) * decay + impulse;
		displacement = ( displacement + step * velocity ) * decay;
		return displacement;
	}
};
} // namespace ambience

// Tick state copied with the simulation. Latch the first eligible moment
// even when the reply closes or is accepted before the next frame.
class ReplyChime {
public:
	void Step( V3 player, float yaw, const Cast& cast, const Procession& procession ) {
		Observe( player, yaw, cast.replyCue(), procession.replyCue() );
		AshAcoustics image;
		for ( const auto& actor : procession.visible )
			image.gather( player, yaw, actor );
		if ( const auto* ghost = procession.afterimage() )
			image.gather( player, yaw, ghost->actor, ghost->elapsed );
		levels = image.levels();
	}
	void Observe( V3 player, float yaw, ReplyCue witness, ReplyCue apparition ) {
		if ( !witness.open || witness.instance != heardWitness )
			heardWitness = 0;
		if ( !apparition.open || apparition.instance != heardApparition )
			heardApparition = 0;
		// Engine::answer gives a selected apparition priority over a witness.
		const auto& owner = apparition.instance ? apparition : witness;
		auto& heard = apparition.instance ? heardApparition : heardWitness;
		if ( !owner.instance || !owner.open || heard )
			return;
		const V2 delta = owner.sourceCm - player.xy;
		const V2 right{ -sinf( yaw ), cosf( yaw ) };
		const auto cue =
			graph::ReplyBell::evaluate( { owner.instance != 0, owner.open, owner.eligible, heard != 0,
										  simd_dot( delta, right ), simd_length( delta ) } );
		if ( !cue.strike )
			return;
		heard = owner.instance;
		++serial;
		pan = int8_t( cue.panCode );
	}
	uint64_t digest() const {
		const auto owners = ( uint64_t( heardWitness ) << 32 ) | heardApparition;
		const auto bell = ( owners * 1099511628211ull ^ serial ) * 1099511628211ull ^ uint8_t( pan );
		const uint64_t flight = levels[0] | ( levels[1] << 4 ) | ( levels[2] << 8 ) | ( levels[3] << 11 );
		return bell ^ ( flight * 0xd6e8feb86659fd93ull );
	}

private:
	friend class SoundListener;
	AshLevels levels{};
	uint32_t heardWitness = 0, heardApparition = 0, serial = 0;
	int8_t pan = 0;
};

} // namespace orra

namespace game::orra::audio {
struct RoomAcousticProfile {
	float wind{}, resonanceHz{}, reflection{};
};

struct SoundConfig {
	static constexpr size_t kRoomCount = std::size( ::orra::ambience::rooms );
	float earHeightCm{}, lampVerticalReachCm{}, lampPanRadiusCm{}, shelterClearanceCm{}, lampReachCm{};
	float lampGain{}, lampPanWidth{}, windGain{}, windResonanceGain{}, windSpreadGain{};
	float gustCentre{}, gustAmplitude{}, gustMinSeconds{}, gustSpanSeconds{};
	float shelteredWindScale{}, shelteredReflectionBoost{}, windMpsGainStep{};
	std::array<RoomAcousticProfile, kRoomCount> rooms{};
	::engine::audio::ModalProfile reply{};

	[[nodiscard]] static ::engine::core::ConfigResult<SoundConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		using namespace ::engine::core;
		SoundConfig cfg{};
		ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.earHeightCm = r.requireFloat( "ear_height_cm", 0.f, 500.f );
		cfg.lampVerticalReachCm = r.requireFloat( "lamp_vertical_reach_cm", 0.f, 10000.f );
		cfg.lampPanRadiusCm = r.requireFloat( "lamp_pan_radius_cm", 1.f, 10000.f );
		cfg.shelterClearanceCm = r.requireFloat( "shelter_clearance_cm", 0.f, 10000.f );
		cfg.lampReachCm = r.requireFloat( "lamp_reach_cm", 50.f, 10000.f );
		cfg.lampGain = r.requireFloat( "lamp_gain", 0.f, 1.f );
		cfg.lampPanWidth = r.requireFloat( "lamp_pan_width", 0.f, .5f );
		cfg.windGain = r.requireFloat( "wind_gain", 0.f, 1.f );
		cfg.windResonanceGain = r.requireFloat( "wind_resonance_gain", 0.f, 1.f );
		cfg.windSpreadGain = r.requireFloat( "wind_spread_gain", 0.f, 1.f );
		cfg.gustCentre = r.requireFloat( "gust_centre", 0.f, 4.f );
		cfg.gustAmplitude = r.requireFloat( "gust_amplitude", 0.f, cfg.gustCentre );
		cfg.gustMinSeconds = r.requireFloat( "gust_min_seconds", .001f, 120.f );
		cfg.gustSpanSeconds = r.requireFloat( "gust_span_seconds", 0.f, 120.f );
		cfg.shelteredWindScale = r.requireFloat( "sheltered_wind_scale", 0.f, 1.f );
		cfg.shelteredReflectionBoost = r.requireFloat( "sheltered_reflection_boost", 0.f, 0.5f );
		cfg.windMpsGainStep = r.requireFloat( "wind_mps_gain_step", 0.f, 1.f );
		// District names are stable keys. A sparse file can tune one room
		// without replacing its neighbours or renumbering listener IDs.
		r.requireObject( "rooms", [&]( ConfigReader& table ) {
			for ( size_t index = 0; index < kRoomCount; ++index ) {
				auto& room = cfg.rooms[index];
				table.requireObject( ::orra::ambience::rooms[index].name, [&]( ConfigReader& item ) {
					room.wind = item.requireFloat( "wind", 0.f, 4.f );
					room.resonanceHz = item.requireFloat( "resonance_hz", 20.f, 2000.f );
					room.reflection = item.requireFloat( "reflection", 0.f, 1.f );
					if ( room.reflection + cfg.shelteredReflectionBoost > 1.f )
						item.fail( ConfigErrorCode::RangeViolation, "reflection", "Covered reflection exceeds unity" );
				} );
			}
		} );
		// Preserve the authored pole of each partial in the native Q parameterization.
		r.requireObjectArray( "reply_partials", 1, cfg.reply.modes.size(), [&]( size_t index, ConfigReader& item ) {
			auto& mode = cfg.reply.modes[index];
			mode.freqHz = item.requireFloat( "frequency_hz", 25.f, ::orra::ambience::rate * .42f );
			const float pole = item.requireFloat( "decay_per_sample", .01f, std::nextafter( 1.f, 0.f ) );
			mode.amplitude = item.requireFloat( "amplitude", 0.f, 1.f );
			if ( item.ok() ) {
				mode.dampingQ = -::engine::audio::kAudioPi * mode.freqHz /
								( ::orra::ambience::rate * std::log( pole ) );
				if ( mode.dampingQ < 1.5f )
					item.fail( ConfigErrorCode::RangeViolation, "decay_per_sample", "Below modal Q range" );
			}
		} );
		cfg.reply.fundamentalHz = cfg.reply.modes[0].freqHz;
		cfg.reply.materialClass = ::engine::audio::ModalMaterialClass::Steel;
		if ( auto status = r.finishStrict(); !status )
			return configErr<SoundConfig>( std::move( status ).error() );
		return configOk<SoundConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const SoundConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<SoundConfig>( "Audio/Sound" );
	}
};

struct SoundProfile {
	SoundConfig game;
	RainSoundConfig rain;
	ThunderSoundConfig thunder;
	::engine::audio::SpatialAudioEngineConfig spatial;
	::engine::audio::frontier::HardwareRtAcousticsConfig rtAcoustics;
	::engine::audio::frontier::PartitionedConvolutionAndVocalSynthConfig convolutionVocal;
	::engine::audio::frontier::GenerativeMusicLipSyncAndMediumAudioConfig mediumMusic;

	explicit SoundProfile( ::engine::core::ConfigRegistry& registry )
		: game( *::engine::core::requireConfigOrThrow( SoundConfig::loadDefaultConfig( registry ) ) ),
		  rain( *::engine::core::requireConfigOrThrow( RainSoundConfig::loadDefaultConfig( registry ) ) ),
		  thunder( *::engine::core::requireConfigOrThrow( ThunderSoundConfig::loadDefaultConfig( registry ) ) ),
		  spatial( *::engine::core::requireConfigOrThrow(
			  ::engine::audio::SpatialAudioEngineConfig::loadDefaultConfig( registry ) ) ),
		  rtAcoustics( *::engine::core::requireConfigOrThrow(
			  ::engine::audio::frontier::HardwareRtAcousticsConfig::loadDefaultConfig( registry ) ) ),
		  convolutionVocal( *::engine::core::requireConfigOrThrow(
			  ::engine::audio::frontier::PartitionedConvolutionAndVocalSynthConfig::loadDefaultConfig( registry ) ) ),
		  mediumMusic( *::engine::core::requireConfigOrThrow(
			  ::engine::audio::frontier::GenerativeMusicLipSyncAndMediumAudioConfig::loadDefaultConfig(
				  registry ) ) ) {
		// Contact offsets, storm samples and the 800-sample picture track share one clock.
		if ( spatial.defaultSampleRateHz != ::orra::ambience::rate )
			throw std::invalid_argument( "Audio/SpatialAudioEngine default_sample_rate_hz must match the 48 kHz cue clock" );
		const uint32_t cueRate = static_cast<uint32_t>( ::orra::ambience::rate );
		if ( rtAcoustics.sampleRateHz != cueRate || convolutionVocal.sampleRateHz != cueRate ||
			 mediumMusic.sampleRateHz != cueRate )
			throw std::invalid_argument( "Frontier Audio sample_rate_hz must match the 48 kHz cue clock" );
	}
	static const SoundProfile& project() {
		static const SoundProfile profile( *::game::orra::runtime::projectRegistry() );
		return profile;
	}
};
} // namespace game::orra::audio

namespace orra {
using ::game::orra::audio::SoundProfile;
class SoundListener {
public:
	explicit SoundListener( const SoundProfile& profile = SoundProfile::project() ) : settings( profile ) {}
	// A fresh take must not re-strike a note that preceded its first tick.
	explicit SoundListener( const ReplyChime& opening )
		: settings( SoundProfile::project() ), firstStroke( opening.serial ) {}
	SoundListener( const ReplyChime& opening, const combat::ImpactTrack& track,
				   const ambience::FilterTrack& filter, const SoundProfile& profile )
		: settings( profile ), firstStroke( opening.serial ), reader( track.opening() ), firstDrop( filter.opening() ) {}
	static float LampGain( float distanceCm, float energy, const SoundProfile& profile = SoundProfile::project() ) noexcept {
		if ( !std::isfinite( distanceCm ) || !std::isfinite( energy ) || distanceCm < 0 )
			return 0;
		float reach = std::max( 0.f, 1 - distanceCm / profile.game.lampReachCm );
		return std::clamp( energy * reach * reach, 0.f, 1.f );
	}
	SoundMix Listen( std::string_view district, bool covered, float gas, float lampPan,
					 const ReplyChime& chime ) const {
		auto pan = []( float x ) { return std::isfinite( x ) ? std::clamp( x, -1.f, 1.f ) : 0.f; };
		SoundMix mix;
		mix.live = true;
		mix.sheltered = covered;
		const auto it = std::find_if( std::begin( ambience::rooms ), std::end( ambience::rooms ),
									  [&]( const auto& room ) { return room.name == district; } );
		if ( it == std::end( ambience::rooms ) )
			throw std::invalid_argument( "Unknown audio district " + std::string( district ) );
		mix.room = uint8_t( it - std::begin( ambience::rooms ) );
		float amount = std::max( 0.f, pan( gas ) ) * 255.f;
		mix.lampLeft = uint8_t( amount * std::sqrt( .5f - settings.game.lampPanWidth * pan( lampPan ) ) );
		mix.lampRight = uint8_t( amount * std::sqrt( .5f + settings.game.lampPanWidth * pan( lampPan ) ) );
		mix.stroke = uint16_t( chime.serial - firstStroke );
		mix.bellPan = chime.serial == firstStroke ? 0 : chime.pan;
		mix.flight( chime.levels );
		return mix;
	}

#ifdef __OBJC__
	SoundMix Scene( const City& city, V3 player, float yaw, const ReplyChime& chime,
					const combat::ImpactTrack& track, const ambience::FilterTrack& filter ) {
		V3 ear = player + V3{ 0, 0, settings.game.earHeightCm };
		V2 side = { -sinf( yaw ), cosf( yaw ) };
		auto pan = [&]( V3 delta ) {
			return simd_dot( delta.xy, side ) / std::max( settings.game.lampPanRadiusCm, simd_length( delta.xy ) );
		};
		float level = 0, lampPan = 0;
		for ( auto l : city.lights ) {
			auto delta = l.xyz - ear;
			if ( std::abs( delta.z ) > settings.game.lampVerticalReachCm )
				continue;
			float gain = SoundListener::LampGain( simd_length( delta ), l.w, settings );
			if ( gain > level ) {
				level = gain;
				lampPan = pan( delta );
			}
		}
		bool covered = city.ceiling( player ) - player.z < settings.game.shelterClearanceCm;
		auto mix = Listen( City::district( player ), covered, level, lampPan, chime );
		mix.impacts = track.snapshot( reader );
		mix.filter = filter.snapshot( firstDrop, reader.origin, mix.impacts.origin() );
		const auto air = city.climate( ear );
		mix.air( air.windMps );
		if ( player.z >= City::shelterFloorCm ) {
			const auto exterior = air.sheltered ? city.climate( ear, false ) : air;
			mix.rain = ambience::RainRoom::hear( city, ear, side, exterior, air.sheltered, settings.rain );
		}
		const auto thunder = city.thunder( ear );
		if ( thunder.id )
			mix.thunder =
				ambience::ThunderCue::project( thunder.id, thunder.ageSeconds, thunder.distanceM,
											   thunder.strength, simd_dot( thunder.direction.xy, side ),
											   air.sheltered, resources::Storm::Estuary.data.rumbleSeconds, settings.thunder );
		return mix;
	}
#endif

	void setVocalExertion( const ::engine::biomechanics::VocalExertionDrive& drive ) noexcept {
		auto unit = []( float x ) noexcept { return std::isfinite( x ) ? std::clamp( x, 0.f, 1.f ) : 0.f; };
		vocalExertion_.exertion01 = unit( drive.exertion01 );
		vocalExertion_.fatigue01 = unit( drive.fatigue01 );
		vocalExertion_.breathPhase01 = unit( drive.breathPhase01 );
		vocalExertion_.subglottalPressure01 = unit( drive.subglottalPressure01 );
		vocalExertion_.vocalJitter01 = unit( drive.vocalJitter01 );
		vocalExertion_.aspirationGain01 = unit( drive.aspirationGain01 );
		vocalExertion_.inhaling = drive.inhaling;
	}
	void setVocalExertion( float exertion01, float fatigue01 = 0.f, float breathPhase01 = 0.f,
						   bool inhaling = true ) noexcept {
		::engine::biomechanics::VocalExertionDrive drive{};
		drive.exertion01 = exertion01;
		drive.fatigue01 = fatigue01;
		drive.breathPhase01 = breathPhase01;
		drive.subglottalPressure01 = exertion01;
		drive.vocalJitter01 = fatigue01;
		drive.aspirationGain01 = exertion01;
		drive.inhaling = inhaling;
		setVocalExertion( drive );
	}
	[[nodiscard]] const ::engine::biomechanics::VocalExertionDrive& vocalExertion() const noexcept {
		return vocalExertion_;
	}

private:
	SoundProfile settings;
	uint32_t firstStroke = 0;
	combat::ImpactTrack::Reader reader{};
	uint64_t firstDrop = 0;
	::engine::biomechanics::VocalExertionDrive vocalExertion_{};
};

class SoundDSP {
	struct FrontierAudioPipeline {
		static constexpr size_t kRoomCount = ::game::orra::audio::SoundConfig::kRoomCount;
		static constexpr size_t kChunkCapacity = 256u;
		static constexpr uint32_t kMaxPreDelaySamples = 4801u;

		struct DistrictAcoustics {
			float volumeM3 = 220.f;
			float absorption01 = 0.35f;
			float broadbandRt60Sec = 0.65f;
			float outdoorOpenness01 = 0.25f;
		};

		::engine::audio::frontier::HardwareRtAcousticsConfig rtCfg;
		::engine::audio::frontier::PartitionedConvolutionAndVocalSynthConfig convVocalCfg;
		::engine::audio::frontier::GenerativeMusicLipSyncAndMediumAudioConfig mediumMusicCfg;
		::engine::audio::frontier::AcousticMaterialTable materials;
		::engine::audio::frontier::AcousticDoubleBuffer rtSnapshots;
		std::array<DistrictAcoustics, 2u * kRoomCount> districts{};
		::engine::audio::frontier::PartitionedConvolutionEngine convolver;
		::engine::audio::frontier::VocalTractSynthesizer vocalSynth;
		::engine::audio::frontier::AcousticMediumTransitionDsp mediumDsp;
		::engine::audio::frontier::AdaptiveGenerativeMusicEngine musicEngine;

		// Pre-allocated RT convolution staging & scratch buffers (0 heap allocations in Render()).
		std::vector<float> preDelayRing;
		uint32_t preDelayWrite = 0u;
		uint32_t preDelayFrames = 0u;
		std::vector<float> convInBuf;
		std::vector<float> convOutBuf;
		uint32_t convBlockSize = 256u;
		uint32_t convPos = 0u;
		uint32_t convZeroLeadSamples = 2048u;
		float convWetSmooth = 0.f;
		float convApState = 0.f;
		uint32_t breathVoiceHandle = 0u;
		bool prevInhaling = true;
		std::atomic<float> musicGain{ 0.f };

		std::array<float, kChunkCapacity> extInL{};
		std::array<float, kChunkCapacity> extInR{};
		std::array<float, kChunkCapacity> extOutL{};
		std::array<float, kChunkCapacity> extOutR{};
		std::array<float, kChunkCapacity> vocalBuf{};
		std::array<float, kChunkCapacity> musicL{};
		std::array<float, kChunkCapacity> musicR{};

		struct DistrictSpec {
			float primaryDistM;
			float chordM;
			float openEnclosedFrac;
			float shelteredEnclosedFrac;
			float wStone;
			float wWood;
			float wCloth;
			float wWater;
			float wMetal;
		};

		static constexpr std::array<DistrictSpec, kRoomCount> kDistrictSpecs{ {
			{ 4.2f, 7.5f, 0.72f, 0.92f, 0.75f, 0.25f, 0.00f, 0.00f, 0.00f }, // Bell Street
			{ 6.5f, 12.0f, 0.48f, 0.80f, 0.45f, 0.00f, 0.00f, 0.55f, 0.00f }, // Lily Quay
			{ 5.0f, 9.0f, 0.84f, 0.95f, 0.40f, 0.00f, 0.60f, 0.00f, 0.00f }, // Winter Gardens
			{ 3.6f, 6.4f, 0.92f, 0.98f, 0.70f, 0.30f, 0.00f, 0.00f, 0.00f }, // Vale's Mortuary
			{ 5.5f, 10.0f, 0.78f, 0.94f, 0.50f, 0.00f, 0.00f, 0.00f, 0.50f }, // Flower Station
			{ 6.8f, 12.8f, 0.95f, 0.99f, 0.15f, 0.50f, 0.35f, 0.00f, 0.00f }, // Vesper's Opera
			{ 5.2f, 9.6f, 0.76f, 0.93f, 0.65f, 0.00f, 0.00f, 0.00f, 0.35f }, // The Provost's Carillon
			{ 6.4f, 12.2f, 0.96f, 0.99f, 0.90f, 0.10f, 0.00f, 0.00f, 0.00f }, // Chapel of Lost Hours
			{ 5.5f, 10.0f, 0.94f, 0.98f, 0.75f, 0.25f, 0.00f, 0.00f, 0.00f }, // Choir Gallery
			{ 4.5f, 8.4f, 0.96f, 0.99f, 0.65f, 0.00f, 0.00f, 0.35f, 0.00f }, // Blind Cistern
			{ 2.8f, 4.8f, 0.97f, 0.99f, 0.60f, 0.00f, 0.00f, 0.25f, 0.15f }, // The Black Conduit
		} };

		void synthesizeDistrictSnapshot( size_t roomIndex, bool sheltered, float rirDurationSec,
										 ::engine::audio::frontier::AcousticSnapshot& outSnap,
										 std::vector<uint32_t>& scratchIndices ) const {
			using namespace ::engine::audio::frontier;
			const auto& spec = kDistrictSpecs[roomIndex < kRoomCount ? roomIndex : 0u];
			const auto& mStone = materials.at( kDefaultAcousticMaterialStone );
			const auto& mWood = materials.at( kDefaultAcousticMaterialWood );
			const auto& mCloth = materials.at( kDefaultAcousticMaterialCloth );
			const auto& mWater = materials.at( kDefaultAcousticMaterialWater );
			const auto& mMetal = materials.at( kDefaultAcousticMaterialMetal );

			const float enclosed = sheltered ? spec.shelteredEnclosedFrac : spec.openEnclosedFrac;
			const uint32_t totalRays = std::max<uint32_t>( 64u, std::min<uint32_t>( rtCfg.rayCount, 512u ) );
			const uint32_t primaryHits =
				std::max<uint32_t>( 1u, static_cast<uint32_t>( std::lround( float( totalRays ) * enclosed ) ) );
			const uint32_t primaryMisses = ( totalRays > primaryHits ) ? ( totalRays - primaryHits ) : 0u;
			const uint32_t bounceHits = primaryHits * 2u;
			const uint32_t totalHits = primaryHits + bounceHits;
			const uint32_t escapedRays =
				primaryMisses + static_cast<uint32_t>( float( bounceHits ) * ( 1.f - enclosed ) * 0.35f );
			const uint32_t upwardRays = std::max<uint32_t>( 1u, totalRays / 4u );
			const uint32_t ceilingHits = static_cast<uint32_t>(
				float( upwardRays ) * ( sheltered ? 0.92f : std::min( 0.85f, enclosed * 0.65f ) ) );

			AcousticGroupStatsGpu grp{};
			grp.primaryDistSumM = spec.primaryDistM * float( primaryHits );
			grp.primaryDistCubeSumM3 =
				( spec.primaryDistM * spec.primaryDistM * spec.primaryDistM ) * float( primaryHits );
			grp.bounceChordSumM = spec.chordM * float( bounceHits );
			grp.bounceHitWeightSum = float( bounceHits );
			grp.totalHitCount = totalHits;
			grp.bounceHitCount = bounceHits;
			grp.primaryHitCount = primaryHits;
			grp.primaryMissCount = primaryMisses;
			grp.upwardPrimaryCount = upwardRays;
			grp.ceilingHitCount = ceilingHits;
			grp.escapedRayCount = escapedRays;
			grp.totalInteractionCount = totalHits + escapedRays;

			std::array<float, kAcousticBandCount> blendedAbs{};
			for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
				blendedAbs[b] = spec.wStone * mStone.absorption[b] + spec.wWood * mWood.absorption[b] +
								spec.wCloth * mCloth.absorption[b] + spec.wWater * mWater.absorption[b] +
								spec.wMetal * mMetal.absorption[b];
				grp.hitAbsorptionSum[b] = blendedAbs[b] * float( totalHits );
				grp.bounceEnergySum[b] = ( 1.f - blendedAbs[b] ) * float( bounceHits );
			}

			// Synthesize 4 directional early reflections with ISO 9613-1 air absorption.
			static constexpr std::array<simd_float3, 4> kEarlyDirs{ {
				{ 1.f, 0.f, 0.f },
				{ -1.f, 0.f, 0.f },
				{ 0.f, 1.f, 0.f },
				{ 0.f, -1.f, 0.f },
			} };
			std::array<AcousticEarlyTapGpu, 4> earlyTaps{};
			const float cSound = std::max( 100.f, rtCfg.speedOfSoundMps );
			for ( uint32_t t = 0u; t < 4u; ++t ) {
				const float distM = std::max( 1.5f, spec.primaryDistM * ( 1.6f + 0.35f * float( t ) ) );
				const float delaySec = distM / cSound;
				auto& tap = earlyTaps[t];
				tap.arrivalDirAndDelaySec =
					simd_make_float4( kEarlyDirs[t].x, kEarlyDirs[t].y, kEarlyDirs[t].z, delaySec );
				const float invDist2 = 1.f / ( distM * distM );
				for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
					const float airAtt = rt_detail::airEnergyAttenuation( distM, b, rtCfg.airHumidity01 );
					tap.bandEnergy[b] = std::max( 0.f, ( 1.f - blendedAbs[b] ) * airAtt * invDist2 * enclosed );
				}
				tap.distanceM = distM;
				tap.emitterIndex = kAcousticInvalidOffset;
				tap.bounceOrder = 1u;
				tap.valid = 1u;
			}

			HardwareRtAcousticsConfig localCfg = rtCfg;
			localCfg.rirDurationSec = std::clamp( rirDurationSec, 0.04f, rtCfg.rirDurationSec );
			localCfg.directInRir = false;
			const AcousticListenerFrame listener{};
			const std::array<AcousticGroupStatsGpu, 1> grpArr{ grp };
			::engine::audio::frontier::detail::reduceGpuAcousticsToSnapshot(
				localCfg, listener, grpArr, earlyTaps, 4u, {}, outSnap, &scratchIndices, 0u );
		}

		// Non-RT helper: aligns an HW-RT synthesized mono RIR past FDN first-return latency
		// (preserving exact pre-delay onset) and normalizes diffuse tail L2 energy.
		bool loadNormalizedRoomIrNonRt( std::span<const float> rawRir, bool immediate ) {
			if ( rawRir.empty() || !convolver.isInitialized() )
				return false;
			const uint32_t maxSamples = convolver.maxIrSamples();
			if ( convZeroLeadSamples >= maxSamples )
				return false;
			const uint32_t tailBudget = maxSamples - convZeroLeadSamples;
			const uint32_t tailCount =
				static_cast<uint32_t>( std::min<size_t>( rawRir.size(), size_t( tailBudget ) ) );
			double energy = 0.0;
			for ( uint32_t i = 0u; i < tailCount; ++i )
				energy += double( rawRir[i] ) * double( rawRir[i] );
			const float l2 = static_cast<float>( std::sqrt( energy ) );
			const float scale = ( l2 > 1.e-6f ) ? ( 0.45f / l2 ) : 0.f;
			std::vector<float> padded( size_t( convZeroLeadSamples ) + size_t( tailCount ), 0.f );
			for ( uint32_t i = 0u; i < tailCount; ++i )
				padded[size_t( convZeroLeadSamples ) + i] = rawRir[i] * scale;
			return convolver.loadImpulseResponseTruncated( padded, immediate );
		}

		explicit FrontierAudioPipeline( const SoundProfile& profile )
			: rtCfg( profile.rtAcoustics ),
			  convVocalCfg( profile.convolutionVocal ),
			  mediumMusicCfg( profile.mediumMusic ),
			  materials( profile.rtAcoustics.initialMaterialCapacity ),
			  convolver( profile.convolutionVocal ),
			  vocalSynth( profile.convolutionVocal ) {
			using namespace ::engine::audio::frontier;
			mediumDsp.prepare( mediumMusicCfg );
			musicEngine.prepare( mediumMusicCfg );

			convBlockSize = std::max( 32u, convolver.blockSize() );
			// Pad leading convolution partitions cleanly past HadamardFdnReverb's longest first return
			// (~1895 samples) so PartitionedConvolutionEngine enriches the diffuse tail without shifting
			// pre-delay first-return timing or introducing FFT quantization before FDN onset.
			convZeroLeadSamples = ( ( 2048u + convBlockSize - 1u ) / convBlockSize ) * convBlockSize;
			convInBuf.assign( convBlockSize, 0.f );
			convOutBuf.assign( convBlockSize, 0.f );
			preDelayRing.assign( kMaxPreDelaySamples, 0.f );
			const long pd = std::lround( double( profile.spatial.defaultReverbPredelayMs ) *
										 double( profile.spatial.defaultSampleRateHz ) * 0.001 );
			preDelayFrames = static_cast<uint32_t>( std::clamp<long>( pd, 0l, long( kMaxPreDelaySamples - 1u ) ) );

			const float primaryRirSec = std::min( rtCfg.rirDurationSec, 0.42f );
			const uint32_t primaryRirSamples =
				static_cast<uint32_t>( std::ceil( primaryRirSec * float( rtCfg.sampleRateHz ) ) );
			rtSnapshots.initializeCapacity( std::min( rtCfg.maxEarlyTaps, 16u ), 1u,
											std::max( 2048u, primaryRirSamples ) );

			std::vector<uint32_t> scratchIndices;
			scratchIndices.reserve( 16u );
			AcousticSnapshot workSnap{};
			for ( size_t roomIdx = 0u; roomIdx < kRoomCount; ++roomIdx ) {
				for ( size_t sh = 0u; sh < 2u; ++sh ) {
					const bool sheltered = ( sh != 0u );
					const bool isInitial = ( roomIdx == 0u && !sheltered );
					AcousticSnapshot& dst = isInitial ? rtSnapshots.writableBackBuffer() : workSnap;
					synthesizeDistrictSnapshot( roomIdx, sheltered, isInitial ? primaryRirSec : 0.05f, dst,
												scratchIndices );
					const float midAbs = 0.5f * ( dst.meanAbsorption[2] + dst.meanAbsorption[3] );
					districts[roomIdx + ( sheltered ? kRoomCount : 0u )] = DistrictAcoustics{
						std::clamp( dst.estimatedVolumeM3, 30.f, 4000.f ),
						std::clamp( midAbs, 0.05f, 0.95f ),
						dst.broadbandRt60Sec,
						dst.outdoorOpenness01,
					};
					if ( isInitial ) {
						(void)loadNormalizedRoomIrNonRt( dst.rirSpan(), /*immediate=*/true );
						rtSnapshots.publish();
					}
				}
			}
		}
	};

public:
	// A single render callback publishes its totals. The owner judges them
	// at shutdown, after stopping the endpoint, and may read them meanwhile.
	struct Output {
		static_assert( std::atomic<uint64_t>::is_always_lock_free && std::atomic<float>::is_always_lock_free &&
					   std::atomic<bool>::is_always_lock_free );
		std::atomic<uint64_t> frames{}, commands{};
		std::atomic<float> peak{};
		std::atomic<bool> failed{};
		bool hasSignal() const noexcept {
			return !failed.load() && frames.load() && commands.load() && peak.load() > 0.f;
		}
		void record( size_t count, uint64_t processed, float maximum ) noexcept {
			using std::memory_order_relaxed;
			frames.store( frames.load( memory_order_relaxed ) + count, memory_order_relaxed );
			commands.store( commands.load( memory_order_relaxed ) + processed, memory_order_relaxed );
			peak.store( std::max( peak.load( memory_order_relaxed ), maximum ), memory_order_relaxed );
		}
	};
	explicit SoundDSP( const SoundProfile& profile = SoundProfile::project() )
		: config( profile.game ), spatial( profile.spatial ),
		  engine( std::make_unique<::engine::audio::SpatialAudioEngine>( spatial ) ),
		  frontier( std::make_unique<FrontierAudioPipeline>( profile ) ),
		  resonance( config.rooms.front().resonanceHz * ambience::angular ),
		  thunder( profile.thunder ), rain( profile.rain ) {}

	// Lock-free, zero-alloc exertion breath drive feeding Frontier VocalTractSynthesizer.
	void setVocalExertion( const ::engine::biomechanics::VocalExertionDrive& drive ) noexcept {
		auto unit = []( float x ) noexcept { return std::isfinite( x ) ? std::clamp( x, 0.f, 1.f ) : 0.f; };
		vocalDrive_.exertion01 = unit( drive.exertion01 );
		vocalDrive_.fatigue01 = unit( drive.fatigue01 );
		vocalDrive_.breathPhase01 = unit( drive.breathPhase01 );
		vocalDrive_.subglottalPressure01 = unit( drive.subglottalPressure01 );
		vocalDrive_.vocalJitter01 = unit( drive.vocalJitter01 );
		vocalDrive_.aspirationGain01 = unit( drive.aspirationGain01 );
		vocalDrive_.inhaling = drive.inhaling;
	}
	void setVocalExertion( float exertion01, float fatigue01 = 0.f, float breathPhase01 = 0.f,
						   bool inhaling = true ) noexcept {
		::engine::biomechanics::VocalExertionDrive drive{};
		drive.exertion01 = exertion01;
		drive.fatigue01 = fatigue01;
		drive.breathPhase01 = breathPhase01;
		drive.subglottalPressure01 = exertion01;
		drive.vocalJitter01 = fatigue01;
		drive.aspirationGain01 = exertion01;
		drive.inhaling = inhaling;
		setVocalExertion( drive );
	}

	// Opt-in lock-free Frontier AdaptiveGenerativeMusicEngine controls (0 gain by default).
	void setMusicIntensity( float intensity01, float masterGain = 0.25f ) noexcept {
		if ( !frontier )
			return;
		const float clampedIntensity = std::isfinite( intensity01 ) ? std::clamp( intensity01, 0.f, 1.f ) : 0.f;
		const float clampedGain = std::isfinite( masterGain ) ? std::clamp( masterGain, 0.f, 1.f ) : 0.f;
		frontier->musicGain.store( clampedGain, std::memory_order_relaxed );
		(void)frontier->musicEngine.enqueueIntensity( clampedIntensity );
	}
	void scheduleMusicSection(
		::engine::audio::frontier::GenerativeMusicSectionId section,
		::engine::audio::frontier::MusicalQuantizeGrid quantize =
			::engine::audio::frontier::MusicalQuantizeGrid::NextBar,
		bool withStinger = true ) noexcept {
		if ( frontier )
			(void)frontier->musicEngine.enqueueSectionTransition( section, quantize, withStinger );
	}

	// Non-RT thread helper: crossfade a newly traced or district-baked RIR into PartitionedConvolutionEngine.
	bool updateRoomImpulseResponseNonRt( uint8_t roomIndex, bool sheltered, bool immediate = false ) {
		if ( !frontier || roomIndex >= config.rooms.size() )
			return false;
		std::vector<uint32_t> scratch;
		scratch.reserve( 16u );
		auto& snap = frontier->rtSnapshots.writableBackBuffer();
		const float rirSec = std::min( frontier->rtCfg.rirDurationSec, 0.42f );
		frontier->synthesizeDistrictSnapshot( roomIndex, sheltered, rirSec, snap, scratch );
		const bool ok = frontier->loadNormalizedRoomIrNonRt( snap.rirSpan(), immediate );
		frontier->rtSnapshots.publish();
		return ok;
	}
	bool loadHardwareRtImpulseResponseNonRt( std::span<const float> rirMono, bool immediate = false ) {
		return frontier ? frontier->loadNormalizedRoomIrNonRt( rirMono, immediate ) : false;
	}
#ifdef __OBJC__
	// Attach an optional live Metal HardwareRtAcousticsEngine whose lock-free double-buffered
	// AcousticSnapshot overrides district room acoustics in real time.
	void attachHardwareRtAcoustics( const ::engine::audio::frontier::HardwareRtAcousticsEngine* hwRt ) noexcept {
		hwRtAcoustics_ = hwRt;
		lastHwRtGeneration_ = 0ull;
	}
#endif

	// Stereo planar floats at 48 kHz. All assets and voice storage are bound
	// before the first AVAudioSourceNode callback or movie sample.
	// 100% lock-free and zero-allocation on the real-time audio path.
	bool Render( const SoundMix& mix, float* left, float* right, size_t count, Output* stats = nullptr ) noexcept {
		using namespace ambience;
		if ( !count )
			return true;
		if ( !mix.live || mix.room >= config.rooms.size() || !publish( mix ) ) {
			std::fill_n( left, count, 0.f );
			std::fill_n( right, count, 0.f );
			if ( mix.live && stats )
				stats->failed.store( true, std::memory_order_relaxed );
			return !mix.live;
		}
		ORRA_MARK_MODULE_RAN( "Audio/SpatialAudioEngine" );
		ORRA_MARK_MODULE_RAN( "Audio/Frontier/HardwareRtAcoustics" );
		ORRA_MARK_MODULE_RAN( "Audio/Frontier/PartitionedConvolutionAndVocalSynth" );
		ORRA_MARK_MODULE_RAN( "Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio" );

		const auto& room = config.rooms[mix.room];
		const float exposure = room.wind * ( mix.sheltered ? config.shelteredWindScale : 1.f ) *
							   ( 1.f + config.windMpsGainStep * mix.windMps );
		const float reflection = room.reflection + ( mix.sheltered ? config.shelteredReflectionBoost : 0.f );
		const float targetConvWet = spatial.defaultReverbWetMix * reflection * 0.45f;
		const auto wings = mix.flight();
		const bool rolling = thunder.begin( mix.thunder );
		const bool sounding = impacts.begin( mix.impacts, count );
		const bool raining = rain.active( mix.rain );
		const bool tapping =
			filter.begin( mix.filter, mix.impacts.origin(), mix.impacts.from, mix.impacts.through, count );

		// Frontier AcousticMediumTransitionDsp filters exterior wind, rain and thunder through
		// physical ISO-Stokes air absorption and sheltered roof/masonry mass-law transmission.
		::engine::audio::frontier::MediumTransitionParams medParams{};
		medParams.sourceMedium = frontier->mediumDsp.makeDefaultAir();
		medParams.listenerMedium = frontier->mediumDsp.makeDefaultAir();
		const float airHum =
			std::clamp( frontier->mediumMusicCfg.airHumidity01 + ( raining ? 0.35f : 0.f ), 0.05f, 0.99f );
		medParams.sourceMedium.humidity01 = airHum;
		medParams.listenerMedium.humidity01 = airHum;
		medParams.propagationDistanceM = mix.sheltered ? 8.0f : 3.0f;
		medParams.interveningWallSurfaceMassKgM2 = mix.sheltered ? 0.32f : 0.01f;

		// Drive Frontier VocalTractSynthesizer from lock-free player VocalExertionDrive (0 output when resting).
		const bool vocalActiveDrive = ( vocalDrive_.exertion01 > 0.02f ) || ( vocalDrive_.fatigue01 > 0.05f ) ||
									  ( vocalDrive_.subglottalPressure01 > 0.02f ) ||
									  ( vocalDrive_.aspirationGain01 > 0.02f );
		if ( vocalActiveDrive ) {
			::engine::audio::frontier::VocalBiomechanicalState bio{};
			bio.exertion01 = vocalDrive_.exertion01;
			bio.fatigue01 = vocalDrive_.fatigue01;
			bio.breathPhase01 = vocalDrive_.breathPhase01;
			bio.tractLengthScale = 0.92f;
			const bool phaseFlipped = ( vocalDrive_.inhaling != frontier->prevInhaling );
			frontier->prevInhaling = vocalDrive_.inhaling;
			if ( !frontier->vocalSynth.isVoiceActive( frontier->breathVoiceHandle ) || phaseFlipped ) {
				::engine::audio::frontier::VocalVoiceParams vp{};
				vp.kind = ( vocalDrive_.subglottalPressure01 > 0.85f && vocalDrive_.inhaling )
							  ? ::engine::audio::frontier::VocalGestureKind::Gasp
							  : ::engine::audio::frontier::VocalGestureKind::ExertionBreath;
				vp.bio = bio;
				vp.durationSec = 0.55f;
				const float intensity = std::clamp(
					std::max( { vocalDrive_.exertion01, vocalDrive_.aspirationGain01,
								vocalDrive_.subglottalPressure01, vocalDrive_.fatigue01 * 0.5f } ),
					0.f, 1.f );
				vp.gain = 0.06f * intensity;
				vp.roughness01 = std::clamp( vocalDrive_.vocalJitter01, 0.f, 1.f );
				frontier->breathVoiceHandle = frontier->vocalSynth.triggerVoice( vp );
			} else {
				(void)frontier->vocalSynth.updateVoiceBiomechanicalState( frontier->breathVoiceHandle, bio );
			}
		}
		const bool vocalRendering = frontier->vocalSynth.isVoiceActive( frontier->breathVoiceHandle );
		const float musicMixGain = frontier->musicGain.load( std::memory_order_relaxed );
		const bool musicRendering = musicMixGain > 1.e-5f;

		// Weather, wings and material pairs encode their stereo projection and exact sample offsets.
		// Exterior weather passes through Frontier medium filtering before joining local sources in the room.
		constexpr size_t capacity = FrontierAudioPipeline::kChunkCapacity;
		std::array<float, 2 * capacity> stereo;
		uint64_t commands = 0;
		float peak = 0;
		const uint32_t pdSize = static_cast<uint32_t>( frontier->preDelayRing.size() );
		const uint32_t pdFrames = frontier->preDelayFrames;
		for ( size_t start = 0; start < count; start += capacity ) {
			const auto frames = std::min( capacity, count - start );
			for ( size_t i = 0; i < frames; ++i ) {
				smooth( wind, exposure, .00016f );
				smooth( resonance, room.resonanceHz * angular, .00008f );
				smooth( gasLeft, mix.lampLeft / 255.f, .00045f );
				smooth( gasRight, mix.lampRight / 255.f, .00045f );
				// Gusts move two bands of air together. The second, quieter
				// band wanders across the image on its own.
				if ( !untilGust ) {
					gustTarget = config.gustCentre + config.gustAmplitude * Noise();
					untilGust = int( config.gustMinSeconds * rate ) +
								int( ( Noise() + 1 ) * ( .5f * config.gustSpanSeconds * rate ) );
				}
				--untilGust;
				smooth( gust, gustTarget, .00004f );
				float air = Noise(), side = Noise(), gas = Noise();
				float draft = smooth( warm, air, .056f ) - smooth( rumble, air, .007f );
				float width = smooth( wide, side, .095f ) - smooth( edge, side, .034f );
				float tone = pipe.Next( resonance, .9988f, .009f * air );
				float centre = ( draft * config.windGain + tone * config.windResonanceGain ) * gust * wind;
				float spread = width * config.windSpreadGain * wind;
				float hiss = ( smooth( flame, gas, .49f ) - smooth( hum, gas, .12f ) ) * config.lampGain;

				float extL = centre - spread;
				float extR = centre + spread;
				if ( rolling )
					thunder.add( mix.thunder, extL, extR );
				if ( raining )
					rain.add( mix.rain, extL, extR );
				frontier->extInL[i] = extL;
				frontier->extInR[i] = extR;

				float locL = hiss * gasLeft;
				float locR = hiss * gasRight;
				buzz.mix( angular, wings, locL, locR );
				if ( sounding )
					impacts.add( locL, locR );
				stereo[2 * i] = locL;
				stereo[2 * i + 1] = locR;
			}
			frontier->mediumDsp.processBlockStereo( frontier->extInL.data(), frontier->extInR.data(),
													frontier->extOutL.data(), frontier->extOutR.data(),
													uint32_t( frames ), medParams );
			if ( vocalRendering )
				frontier->vocalSynth.renderBlock( frontier->vocalBuf.data(), uint32_t( frames ), true );
			if ( musicRendering )
				frontier->musicEngine.processBlock( frontier->musicL.data(), frontier->musicR.data(),
													uint32_t( frames ) );
			for ( size_t i = 0; i < frames; ++i ) {
				float a = stereo[2 * i] + frontier->extOutL[i];
				float b = stereo[2 * i + 1] + frontier->extOutR[i];
				if ( vocalRendering ) {
					a += frontier->vocalBuf[i];
					b += frontier->vocalBuf[i];
				}
				if ( musicRendering ) {
					a += frontier->musicL[i] * musicMixGain;
					b += frontier->musicR[i] * musicMixGain;
				}
				stereo[2 * i] = a;
				stereo[2 * i + 1] = b;
			}

			const auto telemetry = engine->renderBlock( stereo.data(), uint32_t( frames ),
														spatial.defaultSampleRateHz, stereo.data() );
			commands += telemetry.commandsProcessed;
			for ( size_t i = 0; i < frames; ++i ) {
				auto& a = stereo[2 * i];
				auto& b = stereo[2 * i + 1];

				// Fixed-cadence UPOLS Frontier PartitionedConvolutionEngine wet room tail:
				// strictly callback-size invariant, zero-lock, zero-alloc in Render().
				const float monoSend = 0.5f * ( a + b );
				float delayedSend = monoSend;
				if ( pdFrames > 0u ) {
					const uint32_t pdRead = ( frontier->preDelayWrite >= pdFrames )
												? ( frontier->preDelayWrite - pdFrames )
												: ( frontier->preDelayWrite + pdSize - pdFrames );
					delayedSend = frontier->preDelayRing[pdRead];
					frontier->preDelayRing[frontier->preDelayWrite] = monoSend;
					if ( ++frontier->preDelayWrite == pdSize )
						frontier->preDelayWrite = 0u;
				}
				const float convSample = frontier->convOutBuf[frontier->convPos];
				frontier->convInBuf[frontier->convPos] = delayedSend;
				if ( ++frontier->convPos == frontier->convBlockSize ) {
					frontier->convolver.processBlock( frontier->convInBuf.data(), frontier->convOutBuf.data(),
													  frontier->convBlockSize );
					frontier->convPos = 0u;
				}
				const float wetScale = smooth( frontier->convWetSmooth, targetConvWet, .0004f );
				if ( wetScale > 0.f && ( convSample != 0.f || frontier->convApState != 0.f ) ) {
					const float apOut = -0.5f * convSample + frontier->convApState;
					frontier->convApState = convSample + 0.5f * apOut;
					if ( std::abs( frontier->convApState ) < 1.e-24f )
						frontier->convApState = 0.f;
					a += convSample * wetScale;
					b += apOut * wetScale;
				}

				// The camera's own filter lives on the listener side of the room.
				if ( tapping )
					filter.add( a, b );
				left[start + i] = Limit( a );
				right[start + i] = Limit( b );
				if ( stats ) {
					const float l = std::abs( left[start + i] ), r = std::abs( right[start + i] );
					if ( !std::isfinite( l ) || !std::isfinite( r ) ) {
						stats->failed.store( true, std::memory_order_relaxed );
						return false;
					}
					peak = std::max( peak, std::max( l, r ) );
				}
			}
		}
		if ( stats )
			stats->record( count, commands, peak );
		return true;
	}

private:
	bool publish( const SoundMix& mix ) noexcept {
		const auto roomCode = unsigned( mix.room ) | ( unsigned( mix.sheltered ) << 4 );
		bool needRoomUpdate = ( lastRoom != roomCode );
		float hwRtVolM3 = 0.f;
		float hwRtAbs01 = 0.f;
		bool useLiveHwRt = false;
#ifdef __OBJC__
		if ( hwRtAcoustics_ != nullptr ) {
			const auto& liveSnap = hwRtAcoustics_->acquireAudioSnapshot();
			if ( liveSnap.generation != 0ull && liveSnap.estimatedVolumeM3 > 1.f ) {
				hwRtVolM3 = liveSnap.estimatedVolumeM3;
				hwRtAbs01 = 0.5f * ( liveSnap.meanAbsorption[2] + liveSnap.meanAbsorption[3] );
				useLiveHwRt = true;
				if ( liveSnap.generation != lastHwRtGeneration_ ) {
					needRoomUpdate = true;
					lastHwRtGeneration_ = liveSnap.generation;
				}
			}
		}
#endif
		if ( needRoomUpdate ) {
			const auto& districtAc =
				frontier->districts[size_t( mix.room ) + ( mix.sheltered ? config.rooms.size() : 0u )];
			const float volScale = std::clamp( spatial.defaultRoomVolumeM3 / 220.f, 0.1f, 50.f );
			const float absBias = spatial.defaultRoomAbsorption - 0.35f;
			const float roomVolM3 =
				std::clamp( ( useLiveHwRt ? hwRtVolM3 : districtAc.volumeM3 ) * volScale, 15.f, 20000.f );
			const float roomAbs01 =
				std::clamp( ( useLiveHwRt ? hwRtAbs01 : districtAc.absorption01 ) + absBias, 0.05f, 0.95f );
			const auto reflection = config.rooms[mix.room].reflection +
									( mix.sheltered ? config.shelteredReflectionBoost : 0.f );
			if ( !engine->setRoomAcoustics( { roomVolM3, roomAbs01, spatial.defaultReverbWetMix * reflection,
											  spatial.defaultReverbPredelayMs } ) )
				return false;
			lastRoom = roomCode;
		}
		// A zero serial denotes the opening boundary, even before callback
		// one. A nonzero first publication already contains an eligible cue.
		if ( lastStroke != mix.stroke ) {
			// The graph stores listener-local rightward projection. Place the
			// direction on a unit sphere in the engine's +X forward, -Y right frame.
			const float pan = std::clamp( float( mix.bellPan ) / 127.f, -1.f, 1.f );
			::engine::audio::VoiceSpatialParams voice{};
			voice.posCm = V3{ std::sqrt( std::max( 0.f, 1.f - pan * pan ) ), -pan, 0.f } * 100.f;
			if ( !engine->playModalImpact( config.reply, voice, mix.stroke ) )
				return false;
			lastStroke = mix.stroke;
		}
		return true;
	}
	static float Limit( float x ) noexcept { return x / ( 1 + 4 * std::abs( x ) ); }
	float Noise() noexcept {
		seed ^= seed << 13;
		seed ^= seed >> 17;
		seed ^= seed << 5;
		return float( seed >> 8 ) * ( 1.f / 8388608 ) - 1;
	}
	::game::orra::audio::SoundConfig config;
	::engine::audio::SpatialAudioEngineConfig spatial;
	std::unique_ptr<::engine::audio::SpatialAudioEngine> engine;
	std::unique_ptr<FrontierAudioPipeline> frontier;
	::engine::biomechanics::VocalExertionDrive vocalDrive_{};
#ifdef __OBJC__
	const ::engine::audio::frontier::HardwareRtAcousticsEngine* hwRtAcoustics_ = nullptr;
	uint64_t lastHwRtGeneration_ = 0ull;
#endif
	unsigned lastRoom = UINT32_MAX;
	uint32_t seed = 0x1f46b92du;
	uint16_t lastStroke = 0;
	int untilGust = 0;
	float wind = 0, resonance;
	float gasLeft = 0, gasRight = 0, gust = .9f, gustTarget = .9f;
	float warm = 0, rumble = 0, wide = 0, edge = 0, flame = 0, hum = 0;
	ambience::Mode pipe;
	AshBuzz buzz;
	ambience::ThunderVoice thunder;
	combat::ImpactVoices<ambience::Mode> impacts;
	ambience::RainVoice rain;
	ambience::FilterVoices<ambience::Mode> filter;
};

#ifdef __OBJC__
// The owning view starts this endpoint for live play only. No playback
// or device setup occurs when the view is constructed.
class Sound {
	struct Channel {
		explicit Channel( const SoundProfile& profile ) : dsp( profile ) {}
		ListenerSnapshots target;
		VocalExertionSnapshots vocalExertion;
		SoundDSP dsp;
		SoundDSP::Output stats;
	};

public:
	// An output that is open and silent until a listener is put to it.
	struct Opened {
		AVAudioEngine* engine = nil;
		std::shared_ptr<Channel> channel;
		explicit operator bool() const { return engine != nil; }
	};

	Sound() = default;
	Sound( const Sound& ) = delete;
	Sound& operator=( const Sound& ) = delete;
	~Sound() { Stop(); }
	bool Start( const SoundProfile& profile ) { return Start( profile, SoundListener( profile ) ); }
	// A start in the middle of play passes a listener opened at that moment, as a recorded take does. One
	// opened at the beginning would strike every note still kept since launch, all at once.
	bool Start( const SoundProfile& profile, SoundListener opening ) {
		return engine || Take( Open( profile ), std::move( opening ) );
	}
	// Opening takes as long as the device does. One that sleeps can need a minute or more to wake, so a caller
	// that must not wait opens it from a thread of its own, and then hands it to the owner's thread.
	static Opened Open( const SoundProfile& profile ) {
		@try {
			auto channel = std::make_shared<Channel>( profile );
			AVAudioEngine* candidate = [AVAudioEngine new];
			AVAudioFormat* device = [candidate.outputNode outputFormatForBus:0];
			if ( !device.channelCount || !( device.sampleRate > 0 ) ) {
				fprintf( stderr, "Saint Orra audio unavailable, no active output format\n" );
				return {};
			}
			AVAudioFormat* format =
				[[AVAudioFormat alloc] initStandardFormatWithSampleRate:ambience::rate channels:2];
			AVAudioSourceNodeRenderBlock render = ^OSStatus(
				BOOL* silent, const AudioTimeStamp*, AVAudioFrameCount frames, AudioBufferList* output ) {
			  if ( output->mNumberBuffers != 2 ) {
				  channel->stats.failed.store( true, std::memory_order_relaxed );
				  return kAudio_ParamError;
			  }
			  for ( int i = 0; i < 2; ++i ) {
				  const auto& b = output->mBuffers[i];
				  if ( !b.mData || b.mNumberChannels != 1 || b.mDataByteSize < frames * sizeof( float ) ) {
					  channel->stats.failed.store( true, std::memory_order_relaxed );
					  return kAudio_ParamError;
				  }
			  }
			  SoundMix mix = channel->target.read();
			  *silent = !mix.live;
			  channel->dsp.setVocalExertion( channel->vocalExertion.read() );
			  if ( !channel->dsp.Render( mix, static_cast<float*>( output->mBuffers[0].mData ),
										 static_cast<float*>( output->mBuffers[1].mData ), frames, &channel->stats ) )
				  return kAudio_ParamError;
			  return 0;
			};
			AVAudioSourceNode* source = [[AVAudioSourceNode alloc] initWithFormat:format renderBlock:render];
			if ( !source || !format ) {
				fprintf( stderr, "Saint Orra audio unavailable, could not create generator\n" );
				return {};
			}
			[candidate attachNode:source];
			[candidate connect:source to:candidate.mainMixerNode format:format];
			NSError* error = nil;
			if ( ![candidate startAndReturnError:&error] ) {
				fprintf( stderr, "Saint Orra audio could not start: %s\n",
						 error ? error.localizedDescription.UTF8String : "unknown error" );
				return {};
			}
			return { candidate, std::move( channel ) };
		} @catch ( NSException* exception ) {
			fprintf( stderr, "Saint Orra audio setup failed: %s\n", exception.description.UTF8String );
			return {};
		}
	}
	// Plays what the listener hears through an output already open. One that is not wanted after all is dropped.
	bool Take( Opened opened, SoundListener opening ) {
		if ( !opened )
			return false;
		if ( engine ) {
			[opened.engine stop];
			return true;
		}
		engine = opened.engine;
		output = std::move( opened.channel );
		listener.emplace( std::move( opening ) );
		return true;
	}
	void Update( const City& city, V3 player, float yaw, const ReplyChime& chime,
				 const combat::ImpactTrack& track, const ambience::FilterTrack& filter ) {
		if ( !output )
			return;
		auto mix = listener->Scene( city, player, yaw, chime, track, filter );
		output->vocalExertion.publish( listener->vocalExertion() );
		output->target.publish( mix );
	}
	void SetVocalExertion( const ::engine::biomechanics::VocalExertionDrive& drive ) noexcept {
		if ( listener )
			listener->setVocalExertion( drive );
		if ( output )
			output->vocalExertion.publish( listener ? listener->vocalExertion() : drive );
	}
	void SetVocalExertion( float exertion01, float fatigue01 = 0.f, float breathPhase01 = 0.f,
						   bool inhaling = true ) noexcept {
		::engine::biomechanics::VocalExertionDrive drive{};
		drive.exertion01 = exertion01;
		drive.fatigue01 = fatigue01;
		drive.breathPhase01 = breathPhase01;
		drive.subglottalPressure01 = exertion01;
		drive.vocalJitter01 = fatigue01;
		drive.aspirationGain01 = exertion01;
		drive.inhaling = inhaling;
		SetVocalExertion( drive );
	}
	void SetMusicIntensity( float intensity01, float masterGain = 0.25f ) noexcept {
		if ( output )
			output->dsp.setMusicIntensity( intensity01, masterGain );
	}
	void AttachHardwareRtAcoustics( const ::engine::audio::frontier::HardwareRtAcousticsEngine* hwRt ) noexcept {
		if ( output )
			output->dsp.attachHardwareRtAcoustics( hwRt );
	}
	bool Stop( bool requireSignal = false ) {
		[engine stop];
		engine = nil;
		bool valid = !requireSignal;
		if ( output ) {
			const auto& stats = output->stats;
			valid = !stats.failed.load() && ( !requireSignal || stats.hasSignal() );
			fprintf( stderr, "Live audio %llu stereo frames, %llu spatial commands, peak %.8f, errors %d\n",
					 static_cast<unsigned long long>( stats.frames.load() ),
					 static_cast<unsigned long long>( stats.commands.load() ),
					 stats.peak.load(), int( stats.failed.load() ) );
		}
		if ( !valid )
			fprintf( stderr, "Live audio missing or invalid at shutdown\n" );
		output.reset();
		listener.reset();
		return valid;
	}
	// Null while no sound is running. Each total is atomic, so it can be read while the endpoint plays.
	const SoundDSP::Output* Totals() const noexcept { return output ? &output->stats : nullptr; }

private:
	AVAudioEngine* engine = nil;
	std::optional<SoundListener> listener;
	std::shared_ptr<Channel> output;
};
#endif
} // namespace orra
