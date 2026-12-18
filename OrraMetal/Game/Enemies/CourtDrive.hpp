#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Graph/Spring.hpp"
#include "Game/Enemies/CourtAnatomy.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace orra::court {
inline float fraction( float v, float lo, float hi ) {
	return std::clamp( ( v - lo ) / ( hi - lo ), 0.f, 1.f );
}
inline float ease( float phase, float start, float stop ) {
	const float t = fraction( phase, start, stop );
	return t * t * ( 3.f - 2.f * t );
}
inline float crest( float phase, float a, float b, float c, float d ) {
	return ease( phase, a, b ) * ( 1.f - ease( phase, c, d ) );
}
inline float rackCam( float phase ) {
	return ( ease( phase, .029f, .132f ) + ease( phase, .164f, .231f ) + ease( phase, .267f, .381f ) ) / 3.f;
}
inline float noseLift( float compression ) {
	// A 9.5 cm pitch has a long ramp and a short, steep return.
	const float travel = 28.5f * std::clamp( compression, 0.f, 1.f );
	const float station = travel - 9.5f * std::floor( travel / 9.5f );
	return std::clamp( station < 8.65f ? station / 8.65f : ( 9.23f - station ) / .58f, 0.f, 1.f );
}
// Bearing opening is a consequence of cam position, compression and
// lost drive. Stored pressure.y is the disconnected fraction of travel.
inline float catchLift( float phase, float rack, float lost ) {
	const float retract = crest( phase, .441f, .469f, .558f, .591f );
	const float free = ease( rackCam( phase ) - rack, .015f, .09f ) * ( 1.f - ease( phase, .558f, .591f ) );
	return std::max( { retract, noseLift( rack ), free, .68f * lost } );
}
inline float arrest( float phase ) {
	// The plate reaches the stop with finite angular speed. Recovery
	// starts once, from the held pose, ahead of the returning wheel.
	const float t = fraction( phase, .501f, .650f );
	return t * t * ( 2.13f - 1.13f * t ) * ( 1.f - ease( phase, .752f, .969f ) );
}
inline float acceleration( float phase, float begin, float stop ) {
	if ( phase <= begin || phase >= stop )
		return 0.f;
	const float u = fraction( phase, begin, stop );
	return 60.f * u * ( 1.f - u ) * ( 1.f - 2.f * u );
}
inline float driveArc( float phase, float begin, float end ) {
	const float t = fraction( phase, begin, end );
	return t * t * t * ( 10.f + t * ( 6.f * t - 15.f ) );
}
} // namespace orra::court

namespace orra {
// Spring-driven court automaton. The prescribed winding stroke bears on
// three asymmetric teeth. Releasing the catch lets a damped spring expend
// its stored energy against the carriage. The knuckle, key and two pieces
// of hanging uniform respond on their own bearings. No render clock.
class CourtDrive {
	struct Bearing {
		float displacement = 0.f, speed = 0.f;
		void step( float dt, float demand, float frequency, float damping, float bound ) {
			const float spring = frequency * frequency * ( demand - displacement );
			speed = ( speed + dt * spring ) / ( 1.f + 2.f * damping * frequency * dt );
			displacement += speed * dt;
			if ( std::abs( displacement ) >= bound ) {
				displacement = std::copysign( bound, displacement );
				if ( displacement * speed > 0.f )
					speed = 0.f;
			}
		}
	};
	Bearing tail, fringe, slip, ocular, temple;
	float rack = 0.f, velocity = 0.f, clutch = 0.f, stop = 0.f, previous = 0.f;
	court::Loss wear{};
	bool spent = false;
	bool tripped = false;

	float braidRest() const { return .17f * wear.braid; }
	float eyeRest() const { return .277f * wear.socket; }
	float plateRest() const { return .92f * wear.split; }

public:
	// Off duty the courtier is still visible. Read the same mechanical
	// damage at rest and on re-entry so the hinge cannot snap shut at
	// the boundary of an encounter.
	static CourtDrive parked( const impact::Injuries& injury ) {
		CourtDrive drive;
		drive.bind( injury );
		drive.clutch = drive.wear.clutch;
		drive.fringe.displacement = drive.braidRest();
		drive.ocular.displacement = drive.eyeRest();
		drive.temple.displacement = drive.plateRest();
		return drive;
	}
	void bind( const impact::Injuries& injury ) { wear = court::loss( injury ); }
	bool available() const { return !spent && clutch < .82f; }
	bool committed() const { return previous >= .414f && previous < 1.f; }
	bool contacted() const { return spent; }

	// Motion has already been sampled on both bodies. Change only
	// velocities here. The next substep transmits the accepted impulse
	// through the spring and to the four pieces with independent lag.
	void receive( float momentumNs, float side ) {
		if ( !( momentumNs >= 0.f && std::isfinite( momentumNs ) && side >= -1.f && side <= 1.f ) )
			throw std::invalid_argument( "Invalid courtier impulse" );
		if ( !available() )
			throw std::logic_error( "Courtier contact without drive" );
		const float weight = impact::rise( momentumNs / 82.f );
		velocity += 6.7f * weight;
		tail.speed -= 72.f * weight;
		fringe.speed += weight * ( 4.3f + side );
		ocular.speed -= 6.6f * side * weight;
		temple.speed += 8.8f * weight;
		spent = true;
	}

	void step( float dt, float phase, float effort, bool retreat ) {
		using namespace court;
		if ( !( dt >= 0.f && dt <= 1.f / 120.f + .0000001f && phase >= 0.f && phase <= 1.f && effort >= 0.f &&
				effort <= 1.f ) )
			throw std::invalid_argument( "Courtier drive input" );
		if ( !dt )
			return;
		if ( phase < .028f && previous > .8f && !retreat )
			tripped = false;
		// The current bow has already escaped the catch. Re-engage a
		// different gear only at the next winding, with the cart at home.
		if ( phase < .414f ) {
			spent = false;
			clutch = ::engine::graph::expDecay( clutch, wear.clutch, 24.f, dt );
			if ( std::abs( clutch - wear.clutch ) < .00001f )
				clutch = wear.clutch;
		}
		const float connected = 1.f - .92f * clutch;
		const bool release = phase >= .469f || retreat;
		const bool strike =
			( !retreat || committed() ) && !tripped && previous < .65f && phase >= .65f && phase < .754f;
		if ( strike ) {
			stop = connected;
			fringe.speed -= 2.43f * connected;
			tail.speed += 25.f * connected;
			ocular.speed += 3.9f * connected;
			tripped = true;
		} else {
			stop = ::engine::graph::expAttenuate( stop, 12.8f, dt );
		}
		if ( !release ) {
			// The winding cam can only pull as far as its stop. It
			// follows the encounter phase through an interrupted approach.
			const float desired = rackCam( phase ) * ( 1.f - .81f * clutch );
			const float old = rack;
			rack += std::clamp( desired - rack, -6.9f * dt, 7.8f * dt );
			velocity = 0.f;
			if ( int( rack * 3.f + .00001f ) > int( old * 3.f + .00001f ) ) {
				fringe.speed += .41f;
				ocular.speed -= .86f;
			}
			tripped = false;
		} else {
			const float rate = retreat ? 10.6f : 19.2f + 2.1f * effort;
			const float drag = retreat ? 1.14f : .45f;
			velocity = ( velocity - dt * rate * rate * rack ) / ( 1.f + 2.f * drag * rate * dt );
			rack = std::clamp( rack + velocity * dt, 0.f, 1.f );
			if ( rack <= 0.f )
				velocity = 0.f;
		}
		const float impulse = std::clamp( -velocity / 11.f, 0.f, 1.f );
		const float force =
			retreat ? 0.f : acceleration( phase, .414f, .641f ) - .938f * acceleration( phase, .767f, .996f );
		tail.step( dt, 4.1f * force * connected + 4.3f * impulse, 17.7f - 5.f * wear.tails,
				   .68f - .22f * wear.tails, 15.f );
		fringe.step( dt, -.116f * force * connected - .18f * impulse + braidRest(), 22.1f, .45f, .54f );
		slip.step( dt, retreat ? 0.f : impulse, 25.f, .75f, 1.f );
		const float slit = retreat ? 0.f
								   : .26f * rack + .73f * crest( phase, .216f, .392f, .438f, .506f ) +
										 .37f * crest( phase, .782f, .849f, .866f, .919f );
		temple.step( dt, std::max( slit, plateRest() ), 24.7f, .88f, 1.f );
		const float turn = retreat ? 0.f
								   : .285f * crest( phase, .194f, .243f, .45f, .512f ) -
										 .163f * crest( phase, .647f, .729f, .795f, .912f );
		ocular.step( dt, turn * ( 1.f - .83f * wear.split ) + eyeRest(), 37.f, .66f, .338f );
		previous = phase;
	}
	V4 pressure() const { return { rack, clutch, stop, std::max( 0.f, temple.displacement ) }; }
	V4 strain() const {
		return { tail.displacement, fringe.displacement, slip.displacement, ocular.displacement };
	}
	uint64_t digest() const {
		uint64_t key = 14695981039346656037ull;
		auto add = [&key]( float v ) { key = ( key ^ std::bit_cast<uint32_t>( v ) ) * 1099511628211ull; };
		for ( const auto& b : { tail, fringe, slip, ocular, temple } ) {
			add( b.displacement );
			add( b.speed );
		}
		for ( float v : { rack, velocity, clutch, stop, previous, float( tripped ), float( spent ), wear.clutch,
						  wear.socket, wear.split, wear.tails, wear.braid, float( wear.jammed ) } )
			add( v );
		return key;
	}
};
} // namespace orra

namespace game::orra::enemies {

struct CourtDriveConfig {
	float clutchEngageRatePerSec = 24.f;
	float stopDecayRatePerSec = 12.8f;
	float clutchAvailabilityLimit = 0.82f;
	float commitPhase = 0.414f;
	float releasePhase = 0.469f;
	float strikePhase = 0.65f;
	float strikeWindowEndPhase = 0.754f;
	float rackRetractRate = 6.9f;
	float rackAdvanceRate = 7.8f;
	float springRetreatRate = 10.6f;
	float springActiveBaseRate = 19.2f;
	float springEffortGain = 2.1f;
	float springRetreatDrag = 1.14f;
	float springActiveDrag = 0.45f;
	float impactMomentumScaleNs = 82.f;
	float rackToothPitchCm = 9.5f;

	[[nodiscard]] static ::engine::core::ConfigResult<CourtDriveConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		CourtDriveConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.clutchEngageRatePerSec = r.requireFloat( "clutch_engage_rate_per_sec", 0.5f, 200.f );
		cfg.stopDecayRatePerSec = r.requireFloat( "stop_decay_rate_per_sec", 0.5f, 200.f );
		cfg.clutchAvailabilityLimit = r.requireFloat( "clutch_availability_limit", 0.1f, 1.f );
		cfg.commitPhase = r.requireFloat( "commit_phase", 0.f, 1.f );
		cfg.releasePhase = r.requireFloat( "release_phase", 0.f, 1.f );
		cfg.strikePhase = r.requireFloat( "strike_phase", 0.f, 1.f );
		cfg.strikeWindowEndPhase = r.requireFloat( "strike_window_end_phase", 0.f, 1.f );
		cfg.rackRetractRate = r.requireFloat( "rack_retract_rate", 0.1f, 50.f );
		cfg.rackAdvanceRate = r.requireFloat( "rack_advance_rate", 0.1f, 50.f );
		cfg.springRetreatRate = r.requireFloat( "spring_retreat_rate", 0.5f, 100.f );
		cfg.springActiveBaseRate = r.requireFloat( "spring_active_base_rate", 0.5f, 100.f );
		cfg.springEffortGain = r.requireFloat( "spring_effort_gain", 0.f, 20.f );
		cfg.springRetreatDrag = r.requireFloat( "spring_retreat_drag", 0.05f, 10.f );
		cfg.springActiveDrag = r.requireFloat( "spring_active_drag", 0.05f, 10.f );
		cfg.impactMomentumScaleNs = r.requireFloat( "impact_momentum_scale_ns", 1.f, 1000.f );
		cfg.rackToothPitchCm = r.requireFloat( "rack_tooth_pitch_cm", 1.f, 50.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<CourtDriveConfig>( std::move( status ).error() );
		return ::engine::core::configOk<CourtDriveConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const CourtDriveConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<CourtDriveConfig>( "Enemies/CourtDrive" );
	}
};

} // namespace game::orra::enemies
