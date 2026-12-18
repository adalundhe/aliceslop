#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Graph/Spring.hpp"
#include "Game/Enemies/KilnContact.hpp"
namespace orra::kiln {
struct Spring {
	float value = 0, speed = 0;
	void solve( float dt, float demand, float stiffness, float damping, float bound ) {
		speed = ( speed + dt * stiffness * ( demand - value ) ) / ( 1.f + dt * ( damping + dt * stiffness ) );
		value += dt * speed;
		if ( std::abs( value ) > bound ) {
			value = std::copysign( bound, value );
			if ( value * speed > 0 )
				speed = 0;
		}
	}
};
struct Jack {
	Spring plunger{};
	float oldHeight = 0, descent = 0;
	bool planted = true;
	void advance( float dt, const Shoe& pad, float stroke, bool fore, float work ) {
		const float fall = ( oldHeight - pad.liftCm ) / dt;
		descent = std::max( 0.f, std::max( fall, ::engine::graph::expAttenuate( descent, 23.f, dt ) ) );
		if ( !planted && pad.planted ) {
			// Closing the non-return valve traps the descending guide.
			const bool striking = stroke > 2.12f && stroke < 2.49f;
			plunger.speed -= std::min( 178.f, descent * ( fore ? .69f : .53f ) +
												  ( striking ? ( fore ? 103.f : 52.f ) : 6.5f ) );
		}
		if ( !pad.planted && planted )
			plunger.speed += fore ? 7.2f : 9.1f;
		plunger.solve( dt, pad.planted ? -work * ( fore ? 1.35f : 2.21f ) : .73f, fore ? 584.f : 456.f,
					   fore ? 25.f : 23.f, 6.4f );
		planted = pad.planted;
		oldHeight = pad.liftCm;
	}
};
struct Plume {
	// The empty case is a zero radius including the very first tick.
	// 4 short-lived parcels in the actor's inertial frame. A burst is
	// released from the moving casing and no longer follows the skeleton.
	static constexpr float lifetime = .294f;
	struct Drop {
		V3 centre{}, velocity{};
		float age = 0;
	};
	std::array<Drop, 4> drops{};
	float wait = 0;
	int next = 0;
	void release( V3 p, V3 v, float age ) {
		drops[next] = { p, v, age };
		next = ( next + 1 ) % int( drops.size() );
	}
	void step( float dt, float flow, const weather::Coating& coating, BodyLoad load, float phase, BodyLoad old,
			   float prior, bool leaving ) {
		for ( auto& p : drops ) {
			if ( p.age <= 0 )
				continue;
			p.age += dt;
			if ( p.age >= lifetime ) {
				p = {};
				continue;
			}
			const auto drift = V3{ -18.f, 11.f, 88.f } + halfTurn * coating.local.windMps * 100.f;
			p.velocity += ( drift - p.velocity ) * ( dt / ( .12f + dt ) );
			p.centre += p.velocity * dt;
		}
		wait = std::max( 0.f, wait - dt );
		if ( leaving || flow <= .198f || wait > 0 )
			return;
		const auto f = joints( load, phase );
		constexpr V3 tip{ 35.5f, -4.f, 14.55f };
		const V3 p = site( f, 7, tip );
		const V3 jet = site( f, 7, tip + V3{ .968f, -.143f, .206f } ) - p;
		const V3 localSpeed = ( p - site( joints( old, prior ), 7, tip ) ) / dt;
		const V3 v = jet * ( 143.f + 144.f * flow ) + .72f * localSpeed + Z * 36.f;
		release( p, v, dt * .5f );
		wait = .104f - .028f * flow;
	}
	KilnCloud field( V3 position, V3 eye ) const {
		KilnCloud packet{};
		int count = 0;
		V3 centre{};
		for ( auto& p : drops ) {
			if ( p.age <= 0 )
				continue;
			// The hound's campaign and study root holds a fixed half-turn.
			auto q = position + V3{ -p.centre.x, -p.centre.y, p.centre.z };
			centre += q;
			packet.steam[count++] = simd_make_float4( q, p.age / lifetime );
		}
		if ( !count )
			return packet;
		centre /= float( count );
		const float d2 = simd_length_squared( centre - eye );
		if ( d2 > 1900.f * 1900.f )
			return {};
		float extent = 0;
		for ( int i = 0; i < count; ++i ) {
			const auto q = packet.steam[i];
			extent = std::max( extent, simd_distance( centre, q.xyz ) + kilnRadius( q.w ) );
		}
		packet.bounds = simd_make_float4( centre, extent );
		return packet;
	}
};
struct Drive {
	Plume plume{};
	std::array<Jack, 4> legs{};
	Spring chest{}, seat{}, roll{}, recoil{}, tail{}, swing{};
	Approach approach{};
	Trace last{};
	BodyLoad load{};

	float pressure = 0, valve = 0, heat = 0, prior = 0, receipt = 0, headingSpeed = 0;
	bool running = false, locked = false, launched = false, landed = false, missed = false;
	bool struck() const { return receipt > 0; }

private:
	// React to one shared transfer. A toe traps its own jack. A crown or
	// jaw drives the sleeve and its off-axis torque first turns the throat,
	// then opposes the delayed load in the tail. All springs are bounded.
	void arrest( const Arrest& hit, const Fingers& f, const Lane& lane, const weather::Coating& coating ) {
		const V3 p = hit.impulseNs;
		const float push = -simd_dot( p, lane.forward );
		const float side = simd_dot( p, lane.right );
		const float intensity = impact::rise( simd_length( p ) / 18.f );
		const float surge = std::clamp( push * .35f, 0.f, 15.f );
		const bool foot = hit.slot >= ForeL;
		const auto arm = ( hit.pointCm - site( f, 1 ) ) * .01f;
		const auto moment = simd_cross( arm, p );
		const float twist = std::clamp( moment.z * .21f, -7.6f, 7.6f );
		if ( foot ) {
			const int index = hit.slot - ForeL;
			legs[index].plunger.speed -= 107.f * intensity;
			legs[1 - index].plunger.speed += 39.f * intensity;
		} else {
			recoil.speed += surge;
			swing.speed += twist;
		}
		chest.speed += std::clamp( 2.2f * p.z - 1.37f * push, -96.f, 88.f );
		seat.speed += std::clamp( .51f * push - .16f * p.z, -34.f, 43.f );
		roll.speed += std::clamp( simd_dot( moment, lane.forward ) * .21f, -3.7f, 3.7f );
		tail.speed -= std::clamp( .27f * twist + .051f * side, -3.3f, 3.3f );
		landed = true;
		receipt = hit.delivered ? .085f + .057f * intensity : 0.f;
		pressure *= 1.f - .62f * intensity;
		// Water flashes off hot stock on a physical return. Dry air,
		// porcelain and an empty closure never start this parcel.
		if ( hit.answered && hit.iron && coating.water > .12f && heat > .069f && intensity > .12f ) {
			const auto v = impact::unitOr( p, Z ) * ( 51.f * intensity ) + Z * ( 81.f + 47.f * coating.water );
			plume.release( hit.pointCm, v, .001f );
		}
	}
	void tick( float dt, float phase, const Trace& prey, bool leaving, const Bite& bite,
			   const impact::Injuries& damage, const weather::Coating& coating, const Encounter* fight ) {
		if ( !leaving && running && phase < prior )
			*this = {};
		const BodyLoad old = load;
		const auto damagePose = parked( damage );
		load.impairment = damagePose.impairment;
		load.loss = damagePose.loss;
		const float spill = load.loss.w;
		const float t = seconds( phase );
		if ( !locked ) {
			const auto look = prey.aim;
			const float yaw = simd_length( look.xy ) > 1 ? atan2f( look.y, look.x ) : rest;
			load.pressure.y = rest + std::remainder( yaw - rest, 2 * pi );
			locked = t >= gather;
		}
		if ( !launched ) {
			load.pressure.x = std::clamp( simd_dot( prey.aim, along( load.pressure.y ) ) - reach, 0.f, limit ) *
								  ( 1.f - .263f * spill ) -
							  normalTravel;
			launched = t >= fix;
		}
		const Lane lane( load );
		const float change = running ? ( lane.yaw( t ) - lane.yaw( seconds( prior ) ) ) / dt : 0.f;
		// The pilot opens before the drive valve. Steam, trapped load in
		// each jack and heat have distinct time constants. Pressure is a
		// normalized animation coordinate, not an estimate of vessel stress.
		const float inlet = envelope( t, .011f, .466f, 1.431f, 1.684f );
		const float pilot = envelope( t, .396f, .593f, .646f, .892f );
		const float discharge = envelope( t, 1.408f, 1.607f, 1.783f, 2.111f );
		valve += ( pilot * .71f + discharge - valve ) * dt / ( .061f + dt );
		pressure +=
			dt * ( 2.52f * inlet * ( 1 - pressure ) - pressure * ( .377f + 4.31f * valve + 1.86f * spill ) );
		heat += ( ( pressure + .46f * valve ) * ( 1.f - .317f * coating.water ) - heat ) * dt / ( .192f + dt );
		const float compression = envelope( t, .983f, 1.409f, 1.515f, 1.777f ) * pressure;
		for ( int i = 0; i < 4; i++ )
			legs[i].advance( dt, step( lane, i, t ), t, i < 2,
							 compression * ( 1.f + ( i < 2 ? .91f * load.impairment[i + 2] : 0.f ) ) );
		const float fore = ( legs[0].plunger.value + legs[1].plunger.value ) * .54f;
		const float aft = ( legs[2].plunger.value + legs[3].plunger.value ) * .53f;
		const float twist = ( legs[1].plunger.value - legs[0].plunger.value ) -
							.46f * ( legs[3].plunger.value - legs[2].plunger.value );
		receipt = std::max( 0.f, receipt - dt );
		chest.solve( dt, fore + .182f * ( aft - seat.value ) - .84f * pressure + 3.4f * recoil.value, 625.f,
					 28.f, 7.5f );
		seat.solve( dt, aft + .122f * ( fore - chest.value ), 558.f, 26.f, 6.f );
		roll.solve( dt, .024f * twist + .12f * recoil.value, 340.f, 19.f, .129f );
		recoil.solve( dt, receipt > 0 ? .28f : 0.f, 504.f, 24.f, 1.f );
		const float angular = std::clamp( ( change - headingSpeed ) / dt, -60.f, 60.f );
		tail.solve( dt, -.036f * change - .00318f * angular + .086f * recoil.value, 133.f, 9.7f, .426f );
		const float life = envelope( t, 0, .112f, 3.832f, period );
		swing.solve( dt, 0.f, 253.f, 16.f, .234f );
		load.loss.z = life * swing.value;
		load.pressure.z =
			life * std::clamp( .57f * heat + .68f * valve * ( 1.f - .38f * coating.water ), 0.f, 1.f );
		load.pressure.w = life * recoil.value;
		load.strain = life * V4{ chest.value, seat.value, roll.value, tail.value };
		plume.step( dt, valve * ( 1.f - .53f * spill ), coating, load, phase, old, prior, leaving );
		const bool continuous = running && phase > prior && t - seconds( prior ) < 1.6f * dt;
		if ( fight && !landed && !missed && !leaving && continuous && t > 1.66f && t <= first ) {
			const auto now = joints( load, phase );
			if ( const auto hit = approach.visit( dt, phase, now, bite, *fight ) ) {
				arrest( hit, now, lane, coating );
				const auto& state = fight->exchange.injuries( fight->actor );
				// The fracture becomes visible in the same pose as its chip
				// event. Inhibition blends on subsequent simulation steps.
				load.loss.x = float( state.disabled() & 0xffff );
				load.loss.y = float( state.detached() & 0xfff );
				approach.clear();
			}
		} else
			approach.clear();
		if ( !leaving && t > 2.035f && t < 2.84f && prey.legs.present ) {
			// Only Exchange can start the return. Constrain
			// the hard castings even on a brush outside the bite.
			// Updating the one sleeve coordinate also turns the hinge,
			// so re-evaluate the guards at the changed orientation.
			for ( int iter = 0; iter < 4; ++iter ) {
				const float stop = bite.stop( joints( load, phase ), prey.legs, lane.forward );
				if ( stop < .008f || recoil.value >= 1 )
					break;
				recoil.value = std::min( 1.f, std::max( 0.f, recoil.value ) + stop / sleeve );
				recoil.speed = std::max( 0.f, recoil.speed );
				load.pressure.w = recoil.value;
			}
		}
		if ( !landed && !missed && t >= first ) {
			// Empty closure jars the jaw down. There is no hit or push event.
			missed = true;
			recoil.speed -= 12.8f;
			chest.speed -= 85.f;
			roll.speed -= 1.79f;
		}
		prior = phase;
		headingSpeed = change;
		running = true;
		last = prey;
	}

public:
	BodyLoad advance( float dt, float phase, V3 player, bool leaving, const Bite& bite,
					  const Encounter& fight ) {
		if ( !fight.actor || !bite.ready )
			throw std::invalid_argument( "Unbound Kiln Maw encounter" );
		const auto prey = local( player - fight.root, pivots( fight.recipient.gloves.body ) );
		return stepDrive( dt, phase, prey, leaving, bite, fight.exchange.injuries( fight.actor ), fight.coating,
						  &fight );
	}
	BodyLoad retire( float dt, float phase, const Bite& bite, const impact::Injuries& damage,
					 const weather::Coating& coating ) {
		const auto prey = last;
		return stepDrive( dt, phase, prey, true, bite, damage, coating, nullptr );
	}

private:
	BodyLoad stepDrive( float dt, float phase, const Trace& prey, bool leaving, const Bite& bite,
						const impact::Injuries& damage, const weather::Coating& coating,
						const Encounter* fight ) {
		if ( !( phase >= 0 && phase <= 1 && dt >= 0 && dt <= 60 &&
				std::isfinite( simd_length_squared( prey.aim ) ) && coating.local.valid() &&
				coating.water >= 0 && coating.water <= 1 && coating.bootWater >= 0 && coating.bootWater <= 1 ) )
			throw std::invalid_argument( "Invalid Kiln Maw step" );
		prey.legs.check();
		if ( dt == 0 )
			return running ? load : parked( damage );
		if ( dt <= 1.f / 120 ) {
			tick( dt, phase, prey, leaving, bite, damage, coating, fight );
			return load;
		}
		// A diagnostic skip lacks intermediate receiver samples. Preserve
		// pneumatic evolution and mechanical stops, never synthesize hits.
		const bool keep = running && ( leaving || phase >= prior );
		const int n = int( ceilf( dt * 120 ) );
		const float start = keep ? prior : 0.f;
		const Trace trace = keep ? last : prey;
		for ( int j = 1; j <= n; ++j ) {
			const float u = float( j ) / n;
			tick( dt / n, start + ( phase - start ) * u, mixTrace( trace, prey, u ), leaving, bite, damage,
				  coating, nullptr );
		}
		return load;
	}

public:
	uint64_t digest() const {
		if ( !running )
			return 0;
		uint64_t key = 0x2d1d3498243fd218ull;
		auto add = [&]( float v ) { key = ( key ^ std::bit_cast<uint32_t>( v ) ) * 1099511628211ull; };
		auto point = [&]( V3 p ) {
			add( p.x );
			add( p.y );
			add( p.z );
		};
		auto mass = [&]( Spring m ) {
			add( m.value );
			add( m.speed );
		};
		for ( auto s : { chest, seat, roll, recoil, tail, swing } )
			mass( s );
		for ( const auto& j : legs ) {
			mass( j.plunger );
			add( j.oldHeight );
			add( j.descent );
			add( float( j.planted ) );
		}
		for ( float v : { pressure,
						  valve,
						  heat,
						  prior,
						  receipt,
						  headingSpeed,
						  load.loss.x,
						  load.loss.y,
						  load.loss.z,
						  load.loss.w,
						  load.impairment.x,
						  load.impairment.y,
						  load.impairment.z,
						  load.impairment.w,
						  load.pressure.x,
						  load.pressure.y,
						  load.pressure.z,
						  load.pressure.w,
						  load.strain.x,
						  load.strain.y,
						  load.strain.z,
						  load.strain.w } )
			add( v );
		add( plume.wait );
		add( float( plume.next ) );
		for ( const auto& p : plume.drops ) {
			point( p.centre );
			point( p.velocity );
			add( p.age );
		}
		point( last.aim );
		for ( auto p : last.legs.sites )
			point( p );
		return key ^ approach.digest() ^ uint64_t( locked ) ^ ( uint64_t( launched ) << 1 ) ^
			   ( uint64_t( landed ) << 2 ) ^ ( uint64_t( missed ) << 3 ) ^
			   ( uint64_t( last.legs.present ) << 4 );
	}
};
} // namespace orra::kiln

namespace game::orra::enemies {

struct KilnDriveConfig {
	float descentDecayRatePerSec = 23.f;
	float plumeLifetimeSeconds = 0.294f;
	float plumeVisibleRangeCm = 1900.f;
	float plumeFlowThreshold = 0.198f;
	float foreJackStiffness = 584.f;
	float aftJackStiffness = 456.f;
	float foreJackDamping = 25.f;
	float aftJackDamping = 23.f;
	float jackBoundCm = 6.4f;
	float chestStiffness = 625.f;
	float seatStiffness = 558.f;
	float rollStiffness = 340.f;
	float recoilStiffness = 504.f;
	float tailStiffness = 133.f;
	float swingStiffness = 253.f;
	float arrestImpulseScaleNs = 18.f;

	[[nodiscard]] static ::engine::core::ConfigResult<KilnDriveConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		KilnDriveConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.descentDecayRatePerSec = r.requireFloat( "descent_decay_rate_per_sec", 0.5f, 200.f );
		cfg.plumeLifetimeSeconds = r.requireFloat( "plume_lifetime_seconds", 0.05f, 5.f );
		cfg.plumeVisibleRangeCm = r.requireFloat( "plume_visible_range_cm", 100.f, 10000.f );
		cfg.plumeFlowThreshold = r.requireFloat( "plume_flow_threshold", 0.f, 1.f );
		cfg.foreJackStiffness = r.requireFloat( "fore_jack_stiffness", 10.f, 5000.f );
		cfg.aftJackStiffness = r.requireFloat( "aft_jack_stiffness", 10.f, 5000.f );
		cfg.foreJackDamping = r.requireFloat( "fore_jack_damping", 0.5f, 200.f );
		cfg.aftJackDamping = r.requireFloat( "aft_jack_damping", 0.5f, 200.f );
		cfg.jackBoundCm = r.requireFloat( "jack_bound_cm", 0.5f, 50.f );
		cfg.chestStiffness = r.requireFloat( "chest_stiffness", 10.f, 5000.f );
		cfg.seatStiffness = r.requireFloat( "seat_stiffness", 10.f, 5000.f );
		cfg.rollStiffness = r.requireFloat( "roll_stiffness", 10.f, 5000.f );
		cfg.recoilStiffness = r.requireFloat( "recoil_stiffness", 10.f, 5000.f );
		cfg.tailStiffness = r.requireFloat( "tail_stiffness", 10.f, 5000.f );
		cfg.swingStiffness = r.requireFloat( "swing_stiffness", 10.f, 5000.f );
		cfg.arrestImpulseScaleNs = r.requireFloat( "arrest_impulse_scale_ns", 1.f, 500.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<KilnDriveConfig>( std::move( status ).error() );
		return ::engine::core::configOk<KilnDriveConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const KilnDriveConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<KilnDriveConfig>( "Enemies/KilnDrive" );
	}
};

} // namespace game::orra::enemies
