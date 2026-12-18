#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Graph/Spring.hpp"
#include "Engine/Physics/Rigid/Gravity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Resources/Generated/ContactPattern.hpp"
#include "Game/Enemies/FerryCurrent.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <stdexcept>

namespace orra::quay {
inline constexpr float callSeconds = 5.2f, replySeconds = 1.70f, passageSeconds = 2.2f;
inline constexpr int surfaceBands = 80;
inline float ramp( float t, float a, float b ) {
	return ferryArc( ( t - a ) / ( b - a ) );
}
inline float hold( float t, float a, float b, float c, float d ) {
	return ramp( t, a, b ) * ( 1.f - ramp( t, c, d ) );
}
inline float paid( BodyLoad l ) {
	return std::max( 0.f, -l.strain.y - .001f );
}
// After the fare is seated the entire apparition passes below the
// river. It crosses the basin plane with its own attachments intact.
inline float passageDepth( BodyLoad load ) {
	const float t = std::clamp( ( paid( load ) - .44f ) / .548f, 0.f, 1.f );
	return 467.f * t * t * t * ( 10.f + t * ( 6.f * t - 15.f ) );
}
struct Breaker {
	V4 front, spill;
};
// Local z = 0 is water. Rail tops are at 155 cm and the bridge at 57.
// The plume strikes the near rail before the dense body spills down.
// Lateral curvature causes each end to arrive after the centre.
inline Breaker wave( BodyLoad load ) {
	const float t = std::max( 0.f, load.strain.y );
	const float x = 107.f + 853.f * t;
	const float roll = hold( x, 159, 435, 472, 670 );
	const float crest = hold( x, 109, 331, 795, 955 );
	const float foam = hold( x, 348, 431, 483, 626 );
	const float reach = ramp( x, 100, 485 );
	const float breadth = .86f + .38f * ramp( x, 185, 836 );
	const float y = -54.f + reach * ( load.strain.z + 54.f );
	const float wet = 58.5f * hold( x, 361, 476, 847, 953 );
	const float level = wet - 4.5f - 14.f * ( 1.f - crest );
	const float high = .011f + crest * ( .467f + .54f * roll + .091f * foam );
	const float curl = crest * ( -.18f + .41f * ramp( x, 292, 631 ) );
	return { V4{ x, y, high, level }, V4{ breadth, curl, t, foam } };
}
inline V3 surfaceMark( int i ) {
	const float y = 216.f * ( float( i ) / surfaceBands - .5f );
	return V3{ 0, y, 143 };
}
} // namespace orra::quay

namespace orra {
// This skiff solves its own fore/aft translation, heave, heel and
// trim. Three pairs of waterplane stations respond to local draft.
// The two arms recruit separately. Foot pressure follows the push
// through the knees, then unloads as the ferrule comes out of silt.
class FerryDrive {
	V4 place{}, speed{}, effort{}, strainMemory{};
	V3 observed{}, payment{};
	float clock = 0, pull = 0, wash = 0, progress = 0, aim = 0, handed = -1;
	quay::Current current;
	bool marked = false, released = false, caught = false, active = false, returned = false;

	static float sat( float x ) { return std::clamp( x, 0.f, 1.f ); }
	static void valid( V3 p ) {
		if ( !std::isfinite( simd_length_squared( p ) ) )
			throw std::invalid_argument( "Invalid ferry local point" );
	}
	void floatHull( float dt, float t, float push, float plant, float departure ) {
		using namespace quay;
		// Buoyancy and moment per unit mass, in cm and seconds.
		// The rest displacement cancels weight. An added-mass factor
		// damps rapid changes in submerged volume at each station.
		const float bank = .5f * ( effort.x - effort.y );
		float lift = 0, heel = 0, trim = 0;
		constexpr float draft = 16.f;
		const auto& keel = resources::ContactPattern::Waterplane.data;
		for ( float s : { -keel.halfSpanCm, 0.f, keel.halfSpanCm } ) {
			const float width = s == 0.f ? keel.beamCm : keel.endBeamCm;
			const float area = ( s == 0.f ? .24f : .13f );
			for ( float n : { -width, width } ) {
				const float tide = 1.31f * sinf( 2.68780705f * clock + .007f * s + .017f * n ) +
								   .57f * sinf( 4.34586984f * clock + .023f * n - .003f * s );
				const float height = place.y + place.z * n - place.w * s;
				const float depth = std::clamp( draft + tide - height, 0.f, 2.4f * draft );
				const float reaction = area * ( depth - draft ) * ( physics::gravityCmS2 / draft ) * .74f;
				lift += reaction;
				heel += n * reaction;
				trim -= s * reaction;
			}
		}
		const float release = hold( t, .407f, .455f, .478f, .564f );
		const float reach = hold( t, .515f, .658f, .826f, .989f );
		const float rebound = current.backwash();
		const float reaction = 126.f * plant * pull - 68.f * release - 122.f * rebound;
		const float massShift = -.22f * push + .21f * release - .11f * reach;
		V4 accel{ 495.f * push - 1.12f * place.x - 1.79f * speed.x - .0031f * std::abs( speed.x ) * speed.x -
					  287.f * departure - 219.f * rebound,
				  lift - 4.85f * speed.y + reaction - 24.f * reach,
				  heel / 3150.f - 3.74f * speed.z + 1.42f * bank + 1.45f * plant - 1.68f * release +
					  .35f * reach + 2.62f * rebound - .026f * current.wind(),
				  trim / 27100.f - 4.5f * speed.w + massShift + .17f * plant };
		// The long warp comes taut if a late command holds the push.
		// It remains slack over a normal stroke.
		const float rope = std::max( 0.f, place.x - 119.f );
		accel.x -= 20.f * rope + 7.f * ramp( rope, 0.f, 11.f ) * std::max( 0.f, speed.x );
		speed += dt * accel;
		place += dt * speed;
		if ( !std::isfinite( simd_length_squared( place ) ) || place.x < -295 || place.x > 260 ||
			 std::abs( place.y ) > 20 || std::abs( place.z ) > .31f || std::abs( place.w ) > .135f )
			throw std::runtime_error( "Lost Ferry left its displacement domain" );
		const float washTarget = sat( .0072f * std::abs( speed.x ) + .39f * plant + .58f * release );
		wash = ::engine::graph::expDecay( wash, washTarget, washTarget > wash ? 12.f : 3.6f, dt );
	}

public:
	void sight( V3 local ) {
		valid( local );
		observed = local;
	}
	void accept( V3 local ) {
		valid( local );
		if ( handed >= 0 )
			throw std::logic_error( "Duplicate ferry payment" );
		payment = local;
		handed = 0;
		active = false;
		progress = 0;
	}
	void step( float dt, float phase, float pressure, bool retreat ) {
		using namespace quay;
		if ( !( dt >= 0.f && dt <= 1.f / 120.f && phase >= 0 && phase <= 1 && pressure >= 0 && pressure <= 1 ) )
			throw std::invalid_argument( "Invalid Lost Ferry step" );
		if ( dt == 0.f )
			return;
		current.step( dt );
		clock += dt;
		if ( clock >= 360.f )
			clock -= 360.f;
		const bool settled = handed >= 0;
		if ( settled )
			handed = sat( handed + dt / passageSeconds );
		const bool free = retreat || settled || phase <= 0 || phase >= 1;
		const float t = free ? 0.f : phase;
		const float plant = hold( t, .167f, .248f, .398f, .467f );
		const float demand = hold( t, .189f, .295f, .346f, .428f );
		const V4 target{ .47f * plant + .51f * demand, .86f * hold( t, .103f, .203f, .241f, .346f ),
						 .22f * plant + .78f * demand,
						 .61f * plant + .33f * hold( t, .121f, .198f, .284f, .346f ) };
		for ( int i = 0; i < 4; ++i ) {
			const float want = target[i] * ( .92f + .08f * pressure ) * ( 1.f - .21f * strainMemory[i] );
			const float gain = ( want > effort[i] ? 14.f + i * 2.f : 8.f + i ) *
							   ( 1.f - ( i < 2 ? .071f : .118f ) * current.wetness() );
			effort[i] = ::engine::graph::expDecay( effort[i], want, gain, dt );
			strainMemory[i] += dt * ( .64f * effort[i] * ( 1.f - strainMemory[i] ) - .29f * strainMemory[i] );
		}
		pull = sat( .54f * effort.z + .31f * effort.w + .15f * effort.x );
		floatHull( dt, t, pull * demand, plant, settled ? ramp( handed, .46f, .88f ) : 0.f );
		if ( !free && phase < .255f ) {
			marked = released = caught = returned = false;
			progress = 0;
		}
		if ( !free && !marked && phase >= .31f && phase < .63f ) {
			aim = std::clamp( observed.y + 3.7f * current.wind(), -582.f, 582.f );
			marked = true;
		}
		if ( marked && !free && !released && phase >= .354f && phase < .63f ) {
			released = true;
			progress = std::max( 0.f, ( phase - .354f ) * 5.3846154f / 1.56f );
		} else if ( released && !settled )
			progress = sat( progress + dt / 1.56f );
		active = !free && released && progress > .14f && progress < .976f;
		if ( retreat && ( !released || progress >= 1.f ) )
			marked = released = false;
	}
	V4 pressure() const { return place; }
	V4 strain() const {
		return handed >= 0 ? V4{ wash, -.001f - handed, payment.y, payment.x }
						   : V4{ wash, progress, aim, pull };
	}
	bool available() const { return active && !caught; }
	bool struck() const { return active && caught && !returned; }
	bool live() const { return handed < 0.f && ( released ? progress < 1.f : marked ); }
	void receive( int channel, const impact::Transfer& transfer, bool turned, float travelCm ) {
		if ( !available() || !transfer.moving() )
			throw std::logic_error( "Spurious ferry contact" );
		current.receive( channel, transfer, turned, travelCm );
		caught = true;
		returned = turned;
	}
	BodyLoad deformation() const {
		BodyLoad out{ pressure(), strain() };
		current.publish( out );
		return out;
	}
	BodyLoad advance( float dt, float phase, float pressure, bool retreat, const impact::Injuries& damage,
					  const weather::Coating& coat ) {
		if ( !( dt >= 0.f && dt <= 60.f ) )
			throw std::invalid_argument( "Invalid Lost Ferry interval" );
		if ( dt > 0.f )
			current.bind( damage, coat );
		while ( dt > quay::quantum ) {
			step( quay::quantum, phase, pressure, retreat );
			dt -= quay::quantum;
		}
		step( dt, phase, pressure, retreat );
		return deformation();
	}
	uint64_t digest() const {
		uint64_t d = 14695981039346656037ull;
		const auto add = [&]( float f ) { d = ( d ^ std::bit_cast<uint32_t>( f ) ) * 1099511628211ull; };
		for ( const V4 v : { place, speed, effort, strainMemory } )
			for ( int i = 0; i < 4; ++i )
				add( v[i] );
		for ( const V3 v : { observed, payment } )
			for ( int i = 0; i < 3; ++i )
				add( v[i] );
		for ( float x : { clock, pull, wash, progress, aim, handed, float( marked ), float( released ),
						  float( caught ), float( active ) } )
			add( x );
		add( float( returned ) );
		return d ^ std::rotl( current.digest(), 41 );
	}
};
} // namespace orra

namespace game::orra::enemies {

struct FerryDriveConfig {
	float callSeconds = 5.2f;
	float replySeconds = 1.70f;
	float passageSeconds = 2.2f;
	int32_t surfaceBands = 80;
	float draftCm = 16.f;
	float washRiseRatePerSec = 12.f;
	float washFallRatePerSec = 3.6f;
	float effortRiseBaseRate = 14.f;
	float effortFallBaseRate = 8.f;
	float pushAccelCmS2 = 495.f;
	float warpSlackCm = 119.f;
	float waveProgressSeconds = 1.56f;
	float passageDepthCm = 467.f;
	float aimLateralLimitCm = 582.f;

	[[nodiscard]] static ::engine::core::ConfigResult<FerryDriveConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		FerryDriveConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.callSeconds = r.requireFloat( "call_seconds", 0.5f, 30.f );
		cfg.replySeconds = r.requireFloat( "reply_seconds", 0.2f, 15.f );
		cfg.passageSeconds = r.requireFloat( "passage_seconds", 0.2f, 20.f );
		cfg.surfaceBands = r.requireInt( "surface_bands", 8, 512 );
		cfg.draftCm = r.requireFloat( "draft_cm", 2.f, 100.f );
		cfg.washRiseRatePerSec = r.requireFloat( "wash_rise_rate_per_sec", 0.5f, 100.f );
		cfg.washFallRatePerSec = r.requireFloat( "wash_fall_rate_per_sec", 0.1f, 100.f );
		cfg.effortRiseBaseRate = r.requireFloat( "effort_rise_base_rate", 0.5f, 100.f );
		cfg.effortFallBaseRate = r.requireFloat( "effort_fall_base_rate", 0.5f, 100.f );
		cfg.pushAccelCmS2 = r.requireFloat( "push_accel_cm_s2", 10.f, 5000.f );
		cfg.warpSlackCm = r.requireFloat( "warp_slack_cm", 10.f, 1000.f );
		cfg.waveProgressSeconds = r.requireFloat( "wave_progress_seconds", 0.2f, 10.f );
		cfg.passageDepthCm = r.requireFloat( "passage_depth_cm", 50.f, 2000.f );
		cfg.aimLateralLimitCm = r.requireFloat( "aim_lateral_limit_cm", 50.f, 3000.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<FerryDriveConfig>( std::move( status ).error() );
		return ::engine::core::configOk<FerryDriveConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const FerryDriveConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<FerryDriveConfig>( "Enemies/FerryDrive" );
	}
};

} // namespace game::orra::enemies
