#pragma once
#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/Graphs/Generated/ThunderRoll.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace game::orra::audio {

struct ThunderSoundConfig {
	float maxWindowSeconds{};
	float controlSlew{};
	float entranceFrames{};
	float directDecayFrames{};
	float branchWidthFrames{};
	float branchMinFrames{};
	float branchSpanFrames{};
	float branchWeight{};
	float frontGain{};
	float deepGain{};
	float bodyGain{};
	float hollowGain{};
	float gritGain{};
	float snapGain{};

	[[nodiscard]] static ::engine::core::ConfigResult<ThunderSoundConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		ThunderSoundConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.maxWindowSeconds = r.requireFloat( "max_window_seconds", 1.f, 120.f );
		cfg.controlSlew = r.requireFloat( "control_slew", 1e-5f, 0.25f );
		cfg.entranceFrames = r.requireFloat( "entrance_frames", 1.f, 4800.f );
		cfg.directDecayFrames = r.requireFloat( "direct_decay_frames", 100.f, 48000.f );
		cfg.branchWidthFrames = r.requireFloat( "branch_width_frames", 100.f, 48000.f );
		cfg.branchMinFrames = r.requireFloat( "branch_min_frames", 0.f, 48000.f );
		cfg.branchSpanFrames = r.requireFloat( "branch_span_frames", 100.f, 48000.f );
		cfg.branchWeight = r.requireFloat( "branch_weight", 0.f, 2.f );
		cfg.frontGain = r.requireFloat( "front_gain", 0.f, 4.f );
		cfg.deepGain = r.requireFloat( "deep_gain", 0.f, 2.f );
		cfg.bodyGain = r.requireFloat( "body_gain", 0.f, 2.f );
		cfg.hollowGain = r.requireFloat( "hollow_gain", 0.f, 2.f );
		cfg.gritGain = r.requireFloat( "grit_gain", 0.f, 2.f );
		cfg.snapGain = r.requireFloat( "snap_gain", 0.f, 2.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<ThunderSoundConfig>( std::move( status ).error() );
		return ::engine::core::configOk<ThunderSoundConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const ThunderSoundConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<ThunderSoundConfig>( "Audio/ThunderSound" );
	}
	// Standalone clients also resolve project and session overrides before rendering.
	static const ThunderSoundConfig& project() {
		static const auto value = *::engine::core::requireConfigOrThrow(
			loadDefaultConfig( *::game::orra::runtime::projectRegistry() ) );
		return value;
	}
};

} // namespace game::orra::audio

namespace orra::ambience {
using ::game::orra::audio::ThunderSoundConfig;
// A projection of one arriving front. The weather field already accounted
// for propagation. Only listener-relative gains cross the device boundary.
struct ThunderCue {
	uint32_t id = 0, sample = 0, length = 0;
	float left = 0, right = 0, edge = 0;
	static constexpr unsigned sampleRate = 48000;
	bool operator==( const ThunderCue& ) const = default;

	static ThunderCue project( uint32_t id, float ageSeconds, float distanceM, float strength, float lateral,
							   bool covered, float windowSeconds,
							   const ThunderSoundConfig& cfg = ThunderSoundConfig::project() ) {
		if ( !id || ageSeconds < 0 || strength == 0 )
			return {};
		if ( !( std::isfinite( ageSeconds ) && std::isfinite( distanceM ) && distanceM >= 0 && strength > 0 &&
				strength <= 1 && std::isfinite( lateral ) && windowSeconds > 0 && windowSeconds <= cfg.maxWindowSeconds ) )
			throw std::invalid_argument( "Invalid thunder observation" );
		const auto roll =
			graph::ThunderRoll::evaluate( { distanceM, strength, lateral, covered, windowSeconds } );
		if ( ageSeconds >= roll.duration )
			return {};
		const auto first = uint32_t( ageSeconds * sampleRate + .5f );
		const auto frames = uint32_t( roll.duration * sampleRate + .5f );
		if ( first >= frames )
			return {};
		return { id, first, frames, roll.left, roll.right, roll.edge };
	}
};

// Independent, addressable noise bands keep a take that starts mid-roll
// on the original waveform. No warming up a filter or replaying a crack.
class ThunderVoice {
	ThunderSoundConfig cfg;
	struct Band {
		uint32_t cell = UINT32_MAX;
		float a = 0, b = 0;
		static float knot( uint32_t seed, uint32_t i ) noexcept {
			uint32_t n = seed ^ ( i * 0x9e3779b9u );
			n = ( n ^ ( n >> 16 ) ) * 0x7feb352du;
			n = ( n ^ ( n >> 15 ) ) * 0x846ca68bu;
			return float( ( n ^ ( n >> 16 ) ) >> 8 ) * ( 1.f / 16777216.f );
		}
		// Interpolate first differences to suppress DC in every band.
		template <unsigned span> float at( uint32_t seed, uint32_t sample ) noexcept {
			const uint32_t i = sample / span;
			if ( i != cell ) {
				cell = i;
				const float mid = knot( seed, i );
				a = mid - knot( seed, i - 1 );
				b = knot( seed, i + 1 ) - mid;
			}
			const float t = float( sample % span ) * ( 1.f / span );
			return a + ( b - a ) * ( t * t * ( 3 - 2 * t ) );
		}
	};
	Band deep, body, hollow, grit, snap, swell;
	uint32_t id = 0, cursor = 0, length = 0;
	float left = 0, right = 0, edge = 0, inverse = 0, rise = 0, branchAt = 0, entrance = 0;

public:
	explicit ThunderVoice( const ThunderSoundConfig& settings = ThunderSoundConfig::project() ) : cfg( settings ) {}
	bool begin( const ThunderCue& cue ) noexcept {
		if ( !cue.id ) {
			id = 0;
			return false;
		}
		if ( cue.id != id ) {
			id = cue.id;
			cursor = cue.sample;
			length = cue.length;
			left = cue.left;
			right = cue.right;
			edge = cue.edge;
			inverse = 1.f / std::max( 1u, length );
			rise = 1.f / ( 72.f + 840.f * ( 1 - edge ) );
			branchAt = cfg.branchMinFrames + cfg.branchSpanFrames * Band::knot( id, 317 );
			entrance = 0;
			deep = body = hollow = grit = snap = swell = {};
		}
		return cursor < length;
	}

	void add( const ThunderCue& cue, float& l, float& r ) noexcept {
		if ( cursor >= length )
			return;
		const auto n = cursor++;
		// Audio-rate smoothing on rotation and entering a covered passage.
		left += ( cue.left - left ) * cfg.controlSlew;
		right += ( cue.right - right ) * cfg.controlSlew;
		edge += ( cue.edge - edge ) * cfg.controlSlew;
		entrance = std::min( 1.f, entrance + 1.f / cfg.entranceFrames );
		const float t = float( n );
		const float tail = 1.f - t * inverse;
		const float attack = std::min( 1.f, t * rise );
		const float direct = std::max( 0.f, 1.f - t * ( 1.f / cfg.directDecayFrames ) );
		const float branch = std::max( 0.f, 1.f - std::abs( t - branchAt ) * ( 1.f / cfg.branchWidthFrames ) );
		const float front = direct * direct + cfg.branchWeight * branch * branch;
		const float movement = .70f + .51f * swell.at<10429>( id ^ 0xa787u, n );
		const float bass = cfg.deepGain * deep.at<343>( id ^ 0xc217u, n ) + cfg.bodyGain * body.at<159>( id ^ 0x5811u, n ) +
						   cfg.hollowGain * hollow.at<73>( id ^ 0xf393u, n );
		float wave = bass * ( movement + cfg.frontGain * front );
		if ( front > 0 )
			wave +=
				edge * front * ( cfg.gritGain * grit.at<17>( id ^ 0x4941u, n ) + cfg.snapGain * snap.at<5>( id ^ 0xd8abu, n ) );
		const float v = wave * entrance * attack * tail * tail;
		l += v * left;
		r += v * right;
	}
};
} // namespace orra::ambience
