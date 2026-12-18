#pragma once
#include "Game/Enemies/RookTips.hpp"
#include "Game/Enemies/RookAnatomy.hpp"
#include "Game/City/Exposure.hpp"
#include <bit>

namespace orra::rook {
// The vane is mounted at exactly pi, with Z up in both frames.
inline V3 turn( V3 world ) {
	return V3{ -world.x, -world.y, world.z };
}
struct Spring {
	float value = 0, rate = 0;
	void step( float dt, float target, float stiffness, float decay, float limit ) {
		// Backward Euler for a unit-inertia elastic coordinate. Explicit
		// forces change the target. Never advance from a render callback.
		rate = ( rate + dt * stiffness * ( target - value ) ) / ( 1 + dt * ( decay + dt * stiffness ) );
		value += dt * rate;
		if ( std::abs( value ) > limit ) {
			value = std::copysign( limit, value );
			if ( value * rate > 0 )
				rate = 0;
		}
	}
};
struct Side {
	Spring wrist, vane;
	float lastAngle = 0, lastRate = 0, down = 0, upstroke = 0, stretch = 0, fatigue = 0;
	float step( float dt, const Cycle& wing, float speed, float climb, float roll, int i, bool firstSample,
				V3 wind, float water, float weak, float wear ) {
		const float sign = i ? 1.f : -1.f;
		const float lesion = impact::unionOf( i ? .27f : 0.f, .72f * weak );
		const float inertia = 1.f + .19f * water;
		const float rate = firstSample ? 0.f : std::clamp( ( wing.dihedral - lastAngle ) / dt, -12.f, 12.f );
		const float acceleration = std::clamp( ( rate - lastRate ) / dt, -116.f, 116.f );
		auto recruit = [dt]( float old, float goal, float attack ) {
			const float k = goal > old ? attack : attack * .56f;
			return old + ( goal - old ) * ( dt * k ) / ( 1.f + dt * k );
		};
		const float lower = std::clamp( -.147f * rate + .24f * wing.fan - .22f * roll * sign, 0.f, 1.f );
		const float lift = std::clamp( .143f * rate + .3f * wing.retract + .2f * roll * sign, 0.f, 1.f );
		const float capacity = ( 1.f - weak ) * ( 1.f - lesion ) * ( 1 - .21f * fatigue ) / inertia;
		down = recruit( down, capacity * lower, 21.f - 6.f * i );
		upstroke = recruit( upstroke, capacity * lift, 17.f - 4.f * i );
		fatigue += dt * ( .46f * ( down + upstroke ) * ( 1 - fatigue ) - .41f * fatigue );
		stretch = recruit(
			stretch, std::clamp( wing.spread * ( .21f + .58f * down + .32f * upstroke ), 0.f, 1.f ), 29.f );
		// Flight velocity and local angular velocity at a 1.07 m sample
		// projected onto the wing normal. Differential drag yields a
		// bending load. The ruptured side has less area and stiffness.
		// Project the measured world wind into the current body frame.
		// Positive flow lifts the vane. Crosswind loads opposing wings
		// differently even while the body origin is fixed on the vane.
		const float flow = ( speed - wind.x ) * sinf( .14f + wing.incidence ) -
						   ( climb - wind.z ) * cosf( wing.dihedral ) - sign * wind.y * sinf( wing.dihedral ) -
						   1.07f * rate;
		const float area =
			wing.spread * ( 1 - .53f * wing.retract ) * ( 1 - .48f * lesion ) * ( 1.f - .14f * wear );
		const float load = std::clamp( flow * std::abs( flow ) * .00126f * area, -.136f, .136f );
		const float slack = 1.f - .23f * stretch + lesion;
		wrist.step( dt, slack * ( -.00104f * acceleration + .076f * load + .042f * ( down - upstroke ) ),
					226.f * ( 1 - .85f * lesion ) / inertia, 18.f - 2.f * i + 2.8f * water, .153f );
		vane.step( dt, slack * ( load - .0052f * rate + .31f * wrist.value - .024f * water * wing.spread ),
				   331.f * ( 1 - .9f * lesion ) / inertia, 22.f - 3.5f * i + 4.f * water, .201f );
		lastAngle = wing.dihedral;
		lastRate = rate;
		return ( down - .53f * upstroke ) * area;
	}
};

// The aimed mark is a line of sight, never a source of contact. The
// encounter owns sweeps against the moving rig and committed events.
struct Drive {
	Side sides[2]{};
	Spring buoyancy{}, shock{}, impact{};
	Spring withdrawal[5]{}; // wing pair, leg pair, bill
	V3 sight{}, previousHead{}, lastRoot{};
	bool sampled = false;
	float previous = 0, elevation = 0, tailTime = 0;
	BodyLoad frame{};
	bool active = false, fixed = false, landed = false, missed = false, second = false;
	bool struck() const { return tailTime > 0; }
	void fixAim() {
		// The stage is a street. A turn across a full block or underneath
		// the mounting iron is a real miss. Sight is frozen before takeoff.
		const float lateral = std::clamp( sight.y, -93.f, 93.f );
		const V2 ray{ sight.x + 8.f, lateral };
		const float angle = simd_length( ray ) > 1 ? atan2f( ray.y, ray.x ) : 0.f;
		frame.pressure.x = -.72f + std::remainder( angle + .72f, 2 * pi );
		frame.pressure.y = std::clamp( simd_length( ray ) - 8.f, 265.f, 856.f );
		elevation = std::clamp( sight.z - 164.f, -6.f, 8.f );
		fixed = true;
	}
	void react( Part contact, const impact::Transfer& transfer, bool returned ) {
		// Hit the loaded side first. The spring from breast to neck is
		// integrated on the next tick, never during the contact query.
		landed = true;
		tailTime = returned ? 0.f : .091f;
		const float reaction = std::clamp( .114f * transfer.normalNs + .046f * transfer.slideNs, .09f, 1.27f );
		const int side = sideOf( contact );
		const int loaded = side >= 0 ? side : int( second );
		const int channel = side < 0 ? 4 : contact >= SecondL ? 2 + side : side;
		withdrawal[channel].rate += ( side < 0 ? 2.81f : 3.78f ) * reaction;
		shock.rate += reaction * ( contact >= SecondL ? 24.f : side < 0 ? 16.7f : 11.4f );
		buoyancy.rate += 12.7f * reaction;
		sides[loaded].wrist.rate -= reaction * ( contact >= ShoulderL && contact <= PrimaryR ? 2.13f : .52f );
		sides[1 - loaded].vane.rate += .53f * reaction;
	}
	void tick( float dt, float t, bool reverse, V3 head, bool retreat, const impact::Injuries& wounds,
			   const weather::Coating& coat ) {
		const bool reset = !active || reverse != second || ( !retreat && t + .03f < previous );
		if ( reset )
			*this = {};
		innervate( frame, wounds );
		// Mechanical withdrawal lags motor loss. A torn attachment
		// inhibits contact immediately without moving the foot 15 cm
		// in the very next tick. Preserve pre-existing loss on entry.
		for ( int k = 0; k < 5; ++k ) {
			const float target = k < 4 ? frame.impairment[k] : frame.loss.x;
			auto& q = withdrawal[k];
			if ( !active )
				q.value = target;
			else if ( q.value != target || q.rate != 0.f )
				q.step( dt, target, k == 4 ? 468.f : 354.f, k == 4 ? 43.f : 37.6f, 1.f );
			if ( k < 4 )
				frame.impairment[k] = impact::unit( q.value );
			else
				frame.loss.x = impact::unit( q.value );
		}
		// Decide before the feet unlock. Loss in flight forces a low
		// return and only prevents the following takeoff.
		if ( !active || previous < .19f )
			frame.loss.w = float( cannotLaunch( wounds ) );
		tailTime = std::max( 0.f, tailTime - dt );
		second = reverse;
		if ( !fixed ) {
			sight = head;
			if ( t >= .237f )
				fixAim();
		}
		const auto root = carriage( frame, t, second );
		const auto velocity = active ? ( root.origin - lastRoot ) * ( .01f / dt ) : V3{};
		const float speed = std::min( 17.f, simd_length( velocity.xy ) );
		const float climb = std::clamp( velocity.z, -8.f, 8.f );
		const auto wind = move( simd_conjugate( root.body ), turn( coat.local.windMps ) );
		float press = 0;
		const float moving = 1.f - ease( t, .92f, 1.f );
		for ( int i = 0; i < 2; ++i ) {
			press += sides[i].step( dt, operatingWing( t, i, frame ), speed, climb, root.bank, i, !active, wind,
									coat.water, frame.impairment[i], frame.loss[1 + i] );
			frame.strain[i] = moving * sides[i].vane.value;
			frame.strain[i + 2] = moving * sides[i].wrist.value;
		}
		const float arc = ( 1.f - frame.loss.w ) * pulse( t, .28f, .365f, .793f, .927f );
		const float dive = ( 1.f - frame.loss.w ) * pulse( t, .453f, .582f, .68f, .819f );
		buoyancy.step(
			dt, arc * ( 1.8f * press - .28f * ( climb - wind.z ) - 2.39f * coat.water ) * ( 1 - .85f * dive ),
			112.f, 11.7f, 5.6f );
		// The first deflection arrests the descending claws. The trunk
		// and neck receive this impulse through a second elastic stage.
		shock.step( dt, 0, 692.f, 30.f, 1.f );
		const float hit = std::max( 0.f, shock.value );
		impact.step( dt, 1.11f * hit, 702.f, 41.f, 1.f );
		frame.pressure.z = arc * buoyancy.value + elevation * dive + 9.2f * hit;
		frame.pressure.w = std::max( 0.f, impact.value );
		if ( !landed && t > .747f )
			missed = true;
		previousHead = head;
		previous = t;
		lastRoot = root.origin;
		active = true;
	}
	BodyLoad advance( float dt, float t, bool reverse, V3 head, bool retreat, const impact::Injuries& wounds,
					  const weather::Coating& coat ) {
		if ( !( coat.local.valid() && coat.water >= 0.f && coat.water <= 1.f && dt >= 0 && dt <= 60.f &&
				t >= 0 && t <= 1 && std::isfinite( simd_length_squared( head ) ) ) )
			throw std::invalid_argument( "Storm Rook flight outside simulation domain" );
		if ( dt == 0 )
			return frame;
		constexpr float quantum = 1.f / 120.f;
		if ( dt <= quantum ) {
			tick( dt, t, reverse, head, retreat, wounds, coat );
			return frame;
		}
		// Ordinary play arrives at the fixed rate. For an explicit larger
		// step, resolve the flight springs in substeps. The encounter
		// evaluates the end pose once against its own receiver interval.
		const bool carry = active && reverse == second && ( retreat || t >= previous );
		const int count = int( ceilf( dt * 120.f ) );
		const float from = carry ? previous : 0.f;
		const V3 start = carry ? previousHead : head;
		for ( int k = 1; k <= count; ++k ) {
			const float u = float( k ) / count;
			tick( dt / count, mix( from, t, u ), reverse, blend( start, head, u ), retreat, wounds, coat );
		}
		return frame;
	}
	uint64_t digest() const {
		if ( !active )
			return 0;
		uint64_t value = 0xba84aaeb56bb0fafull;
		auto add = [&]( float v ) { value = ( value ^ std::bit_cast<uint32_t>( v ) ) * 1099511628211ull; };
		for ( const auto& side : sides )
			for ( float v :
				  { side.lastAngle, side.lastRate, side.down, side.upstroke, side.stretch, side.fatigue,
					side.wrist.value, side.wrist.rate, side.vane.value, side.vane.rate } )
				add( v );
		for ( const auto& q : withdrawal ) {
			add( q.value );
			add( q.rate );
		}
		for ( const auto& p : { sight, previousHead, lastRoot } )
			for ( float f : { p.x, p.y, p.z } )
				add( f );
		for ( const auto& p : { frame.pressure, frame.strain, frame.impairment, frame.loss } )
			for ( float f : { p.x, p.y, p.z, p.w } )
				add( f );
		for ( float v : { previous, elevation, tailTime, buoyancy.value, buoyancy.rate, shock.value, shock.rate,
						  impact.value, impact.rate } )
			add( v );
		return value ^ uint64_t( fixed ) ^ ( uint64_t( landed ) << 1 ) ^ ( uint64_t( missed ) << 2 ) ^
			   ( uint64_t( sampled ) << 3 ) ^ ( uint64_t( second ) << 4 );
	}
};
} // namespace orra::rook
