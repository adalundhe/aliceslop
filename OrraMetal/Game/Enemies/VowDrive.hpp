#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Graph/Spring.hpp"
#include "Game/Enemies/VowRig.hpp"
#include "Game/Enemies/ApplauseHunt.hpp"

namespace orra::vow {
// The source sites move in the frame of the ornament.
// The terminal vertex and six short sections can each
// enter first. Shape is shared by the two calls of the same ornament.
struct Probe {
	V3 local;
	float radiusCm;
};
inline constexpr Probe probes[]{ { pointLength * Z, .34f }, { 157.f * Z, .55f },  { 155.f * Z, .89f },
								 { 153.f * Z, 1.20f },		{ 151.f * Z, 1.56f }, { 149.f * Z, 1.83f },
								 { 147.f * Z, 2.08f } };
inline constexpr impact::Shape shape{
	impact::Object::Sword, impact::Action::Pierce, 5.1f, { 1.42f, .78f }, combat::Effect::Vampirism };
inline V3 contact( const Fingers& f, unsigned siteIndex ) {
	if ( siteIndex >= std::size( probes ) )
		throw std::out_of_range( "Unknown Handclasp probe" );
	return site( f, Needle, probes[siteIndex].local );
}

enum ArmStation : unsigned { Elbow = 0, Proximal, Distal, Wrist, Shoulder, Upper, Lower };
inline V3 turn( V3 v ) {
	return { -v.x, -v.y, v.z };
}
inline V4 armSite( const applause::Receipt& body, V3 playerLocal, ArmStation joint ) {
	constexpr int free = applause::Receipt::Free;
	const auto begin = body.start[free], end = body.start[free + 1];
	if ( begin != 0 || end > applause::Receipt::capacity || end > body.start[applause::Receipt::Count] ||
		 joint > Lower || joint >= end )
		throw std::invalid_argument( "Missing free arm" );
	auto spot = body.sites.at( begin + joint );
	if ( !std::isfinite( simd_length_squared( spot ) ) || !( spot.w > 0 ) )
		throw std::invalid_argument( "Invalid free arm" );
	return simd_make_float4( playerLocal + turn( spot.xyz ), spot.w );
}

// Only the simulation can sight, commit or spend the approach. Load
// carries the last aim, the signed reaction and the four loss channels.
// An open encounter without a rig is allowed to advance but cannot hit.
class Drive {
public:
	bool live() const { return active; }
	bool struck() const { return caught && !returned; }
	float stopPhase() const { return stop; }
	bool available() const { return armed && !caught; }
	BodyLoad load() const { return pose; }
	BodyLoad advance( float dt, float phase, V3 playerLocal, const applause::Receipt& body, bool release ) {
		Clock c( phase );
		if ( !( dt >= 0.f && dt <= 60.f ) || !std::isfinite( simd_length_squared( playerLocal ) ) )
			throw std::invalid_argument( "Invalid Handclasp step" );
		if ( dt == 0.f )
			return pose;
		if ( !active || ( c.t < last && !release ) || ( phase > 1.f ) != second )
			reset( c );
		const bool present = body.live();
		if ( present && c.t <= .466f && !release ) {
			const auto p = armSite( body, playerLocal, c.second ? Distal : Proximal );
			const auto q = armSite( body, playerLocal, c.second ? Proximal : Distal );
			auto spot = mix( p.xyz, q.xyz, .17f );
			if ( !locked )
				gaze = spot;
			gaze = V3{
				::engine::graph::expDecay( gaze.x, spot.x, 17.1f, dt ),
				::engine::graph::expDecay( gaze.y, spot.y, 17.1f, dt ),
				::engine::graph::expDecay( gaze.z, spot.z, 17.1f, dt ),
			};
			if ( !feet )
				pace = std::clamp( gaze.x - neutralMark.x, -85.f, 8.f );
			auto side = std::clamp( gaze.y - neutralMark.y, -38.f, 46.f );
			auto rise = std::clamp( gaze.z - neutralMark.z, -32.f, 37.f );
			pose.pressure.xyz = V3{ pace, side, rise };
			locked = true;
		}
		feet |= c.t >= .321f;
		begin = last;
		if ( caught ) {
			seconds += dt;
			pose.pressure.w = beat( seconds, -.013f, .119f, .138f, .582f ) * ( 1.f - step( c.t, .76f, .956f ) );
		} else {
			// A miss carries through the old mark before the arm can
			// be gathered. The interrupted state cannot acquire a hit.
			pose.pressure.w = -.414f * beat( c.t, .657f, .71f, .722f, .825f );
		}
		last = c.t;
		sample = dt;
		armed = present && locked && !release && threat( phase, pose );
		return pose;
	}
	// Called after the common resolver elects the earliest actual site.
	// No second owner of damage and no repeated contact on the release.
	bool accept( float fraction, bool turned = false ) {
		if ( !( fraction >= 0.f && fraction <= 1.f ) )
			throw std::invalid_argument( "Invalid Handclasp contact time" );
		if ( !available() )
			return false;
		seconds = ( 1.f - fraction ) * sample;
		stop = float( second ) + mix( begin, last, fraction );
		returned = turned;
		caught = true;
		return true;
	}
	uint64_t digest() const {
		if ( !active )
			return 0;
		uint64_t code = 0x12e8696d91cc46d1ull;
		auto add = [&]( uint32_t u ) { code = ( code ^ u ) * 1099511628211ull; };
		for ( auto s : { active, caught, armed, second, locked, feet } )
			add( s );
		if ( returned )
			add( 1 );
		for ( float v : { gaze.x, gaze.y, gaze.z, pace, last, begin, stop, sample, seconds, pose.pressure.x,
						  pose.pressure.y, pose.pressure.z, pose.pressure.w } )
			add( std::bit_cast<uint32_t>( v ) );
		return code;
	}

private:
	void reset( Clock c ) {
		*this = {};
		active = true;
		second = c.second;
	}
	bool active = false, caught = false, returned = false, armed = false, second = false, locked = false,
		 feet = false;
	V3 gaze{};
	float pace = 0, last = 0, begin = 0, stop = 0, sample = 0, seconds = 0;
	BodyLoad pose{};
};
} // namespace orra::vow

namespace game::orra::enemies {

struct VowDriveConfig {
	float gazeTrackRatePerSec = 17.1f;
	float sightCutoffPhase = 0.466f;
	float feetLockPhase = 0.321f;
	float jointMixWeight = 0.17f;
	float paceMinCm = -85.f;
	float paceMaxCm = 8.f;
	float sideMinCm = -38.f;
	float sideMaxCm = 46.f;
	float riseMinCm = -32.f;
	float riseMaxCm = 37.f;
	float missPressureScale = -0.414f;
	uint32_t probeCount = 7u;
	float shapeMassKg = 5.1f;

	[[nodiscard]] static ::engine::core::ConfigResult<VowDriveConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		VowDriveConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.gazeTrackRatePerSec = r.requireFloat( "gaze_track_rate_per_sec", 0.5f, 200.f );
		cfg.sightCutoffPhase = r.requireFloat( "sight_cutoff_phase", 0.f, 1.f );
		cfg.feetLockPhase = r.requireFloat( "feet_lock_phase", 0.f, 1.f );
		cfg.jointMixWeight = r.requireFloat( "joint_mix_weight", 0.f, 1.f );
		cfg.paceMinCm = r.requireFloat( "pace_min_cm", -300.f, 0.f );
		cfg.paceMaxCm = r.requireFloat( "pace_max_cm", 0.f, 300.f );
		cfg.sideMinCm = r.requireFloat( "side_min_cm", -300.f, 0.f );
		cfg.sideMaxCm = r.requireFloat( "side_max_cm", 0.f, 300.f );
		cfg.riseMinCm = r.requireFloat( "rise_min_cm", -300.f, 0.f );
		cfg.riseMaxCm = r.requireFloat( "rise_max_cm", 0.f, 300.f );
		cfg.missPressureScale = r.requireFloat( "miss_pressure_scale", -2.f, 0.f );
		cfg.probeCount = r.requireUint( "probe_count", 1u, 32u );
		cfg.shapeMassKg = r.requireFloat( "shape_mass_kg", 0.1f, 50.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<VowDriveConfig>( std::move( status ).error() );
		return ::engine::core::configOk<VowDriveConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const VowDriveConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<VowDriveConfig>( "Enemies/VowDrive" );
	}
};

} // namespace game::orra::enemies
