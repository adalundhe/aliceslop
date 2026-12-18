#pragma once
#include "Engine/Physics/Rigid/Gravity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Enemies/PillarRig.hpp"
#include "Game/Enemies/PillarDamage.hpp"
#include "Game/City/Exposure.hpp"
#include "Game/City/Loom.hpp"
#include <bit>
#include <cstdint>

namespace orra::pillar {
struct Mode {
	float value = 0, velocity = 0;
	// A bounded hinge, integrated implicitly in seconds. Impact is a
	// velocity increment, separate from the slower moving equilibrium.
	void step( float dt, float target, float rate, float damping, float impulse ) {
		const float k = rate * rate;
		velocity = ( velocity + impulse + dt * k * ( target - value ) ) / ( 1.f + dt * ( damping + dt * k ) );
		value += velocity * dt;
		if ( std::abs( value ) > 1.f ) {
			value = std::copysign( 1.f, value );
			velocity = 0;
		}
	}
};
// Two material strips at the same moving eyelets. Each has a pinned
// end, a free midpoint and a pinned end. A bundle of saddle stitches
// connects their inner edges. The slip coordinate is normal to the chest.
struct Saddle {
	struct Strip {
		float x = 0, v = 0;
	};
	Strip strip[2]{};
	V3 mount{}, speed{};
	float tensionN = 0;
	bool ready = false;
	void advance( const Suspension& web, float dt, const weather::Coating& coating, const Damage& wear ) {
		using namespace weave;
		const float wet = coating.water;
		const float density = physics::airDensityKgM3( coating.local.airC, coating.local.relativeHumidity );
		const V3 wind = world( coating.local.windMps );
		const V3 centre = .005f * ( web.a + web.b );
		const V3 now = ready ? ( centre - mount ) / dt : V3{};
		const V3 change = limited( now - speed, 1.8f );
		ready = true;
		mount = centre;
		speed = now;
		constexpr auto thread = sewing[Fell];
		// The visible braid contains three side-by-side falls of thread
		// and 79 actual bridges. A centre bow of 4 t(1-t) on [0,1]
		// contributes the integral of its square (8/15) to modal mass
		// and tangent stiffness. Do not drive all stitches at full load.
		constexpr float bridge = .02f, amount = 8.f / 15.f;
		constexpr float loops = 3.f * 79.f * amount;
		constexpr float threadKg =
			thread.kgM * loops * ( 2.f * ( bridge + thread.allowanceM ) + thread.metresPerStitch );
		constexpr Fabric material[2] = { goods[Hide], goods[SilkTape] };
		constexpr float areaM2[2] = { .067f * .694f * amount, .024f * .694f * amount };
		constexpr Uptake water[2] = { uptake[Hide], uptake[SilkTape] };
		const float half = .005f * web.span;
		const float stitchRatio = 1.f - .91f * wear.thread;
		const float stiffness[2] = { ( 1.f - wet * water[0].soften ) * ( 1.f - .7f * wear.web ),
									 ( 1.f - wet * water[1].soften ) * ( 1.f - .89f * wear.web ) };
		const float rest = .347f;
		float x[2], inv[2], lambda[2]{}, stitch = 0;
		for ( int i = 0; i < 2; i++ ) {
			const auto& fabric = material[i];
			auto& s = strip[i];
			inv[i] = 1.f / ( areaM2[i] * fabric.kgM2 * ( 1.f + wet * water[i].load ) +
							 .5f * threadKg * ( 1.f + wet * water[1].load ) );
			const auto air = wind - now - web.out * s.v;
			const auto drag =
				panelDrag( air, web.out, areaM2[i], fabric.drag * ( 1.f + wet * water[i].drag ),
						   fabric.friction, density ) +
				cordDrag( air, web.tangent, .5f * thread.diameterM * loops * bridge, 1.f, density );
			const float bias = .022f + .29f * std::max( 0.f, rest - half );
			const float k = fabric.bend * .21f * stiffness[i];
			const float dragStep = std::clamp( dt * simd_dot( drag, web.out ) * inv[i], -1.4f, 1.4f );
			float v = ( s.v + dragStep - .25f * simd_dot( change, web.out ) +
						dt * ( k * ( bias - s.x ) * inv[i] - physics::gravityMps2 * web.out.z ) ) /
					  ( 1.f + dt * ( fabric.damping * ( 1.f + wet * water[i].damping ) + dt * k * inv[i] ) );
			x[i] = s.x + dt * v;
		}
		for ( int pass = 0; pass < 5; pass++ ) {
			for ( int i = 0; i < 2; i++ ) {
				const float span = std::sqrt( half * half + x[i] * x[i] );
				const float grad = x[i] / span;
				const auto& f = material[i];
				const float k = 2.f * ( span > rest ? f.warp : f.folded ) * .05f * stiffness[i] / rest;
				const float delta = project( span - rest, grad * grad * inv[i], k, dt, lambda[i] );
				x[i] += inv[i] * grad * delta;
			}
			const float gap = x[0] - x[1], len = std::sqrt( bridge * bridge + gap * gap );
			const float slack = ( thread.reserve + .14f * wear.thread ) * ( bridge + 2.f * thread.allowanceM );
			const float grad = gap / len;
			const float delta = project( len - bridge - slack, ( inv[0] + inv[1] ) * grad * grad,
										 loops * thread.tensile * stitchRatio, dt, stitch, true );
			x[0] += delta * grad * inv[0];
			x[1] -= delta * grad * inv[1];
			for ( auto& pos : x )
				pos = std::clamp( pos, .001f, .135f );
		}
		tensionN = tension( stitch, dt );
		for ( int i = 0; i < 2; i++ ) {
			auto& s = strip[i];
			s.v = std::clamp( ( x[i] - s.x ) / dt, -2.5f, 2.5f );
			s.x = x[i];
		}
	}
};
inline BodyLoad parked( const impact::Injuries& wounds, V4 loose ) {
	const Damage wear( wounds );
	if ( wounds.part( PillarArch ).detached != ( loose.x > 0 ) )
		throw std::logic_error( "Missing Broken Pillar arch state" );
	BodyLoad b{};
	b.impairment = wear.support;
	b.loss = loose.x > 0 ? loose : V4{ -wear.arch, 0, 0, 0 };
	return b;
}

class Drive {
	Mode cup, helm, wing, knee;
	Saddle strap;
	V3 lastCap{}, capSpeed{}, lastArch{}, archSpeed{}, archY{};
	float spin = 0;
	float caught = 0, prior = 0, pending = 0, pull = 0;
	bool contact = false, loaded = false, floor = false, turned = false, arrested = false;
	BodyLoad state{};

	void step( float dt, float phase, const Damage& wear, const weather::Coating& coating, V4 loose,
			   bool retreat ) {
		if ( phase < .08f && prior > .92f )
			*this = {};
		if ( phase < .44f ) {
			caught = 0;
			floor = false;
			turned = false;
			arrested = false;
		}
		const float stride = loaded && phase > .47f && phase < .81f ? state.impairment.x : wear.support.x;
		state.impairment = wear.support;
		state.impairment.x = stride;
		state.loss = loose.x > 0 ? loose : V4{ -wear.arch, 0, 0, 0 };
		if ( dt == 0 )
			return;

		const auto body = carriage( phase, state );
		const auto cap = shoulder( body, state, 0 );
		const auto velocity = loaded ? ( cap.at - lastCap ) * ( .01f / dt ) : V3{};
		const auto change = weave::limited( velocity - capSpeed, 2.f );
		contact = caught > 0 && !turned && !retreat && phase < caught + .038f;
		const bool down = !floor && !arrested && body.catchWeight >= .99999f;
		floor |= down;
		// The contact sample stays exactly where it was swept. The reaction
		// changes the suspension and its load path on the following step.
		const float impulse = pending + ( down ? .52f : 0.f );
		pending = 0;
		cup.step( dt, .15f * body.catchWeight, 39.f, 28.f, 52.f * impulse );
		helm.step( dt, -.022f * velocity.z - .69f * wear.helm, 12.4f, 7.8f, 10.f * impulse - 2.f * change.x );
		wing.step( dt, .105f * velocity.x, 22.6f, 8.9f, pull + 2.2f * change.z );
		pull = 0;
		const auto near = orra::pillar::step( phase, 0, stride ).weight;
		const auto far = orra::pillar::step( phase, 1, stride ).weight;
		const float bias = far * ( 1.f - wear.support.w ) - near * ( 1.f - wear.support.z );
		knee.step( dt, .49f * bias, 31.f, 13.f, 7.4f * impulse );
		prior = phase;
		lastCap = cap.at;
		capSpeed = velocity;
		const float live = pulse( phase, 0, .052f, .955f, 1 );
		state.pressure = { arrested && phase < .8f ? caught : 0.f, live * cup.value, live * helm.value,
						   live * wing.value };
		const auto next = carriage( phase, state );
		strap.advance( suspend( next, state ), dt, coating, wear );
		state.strain = { live * 100.f * strap.strip[0].x, live * 100.f * strap.strip[1].x,
						 live * saturate( strap.tensionN / 1.5f ), live * knee.value };
		if ( loose.x <= 0 ) {
			const auto casting = arch( next, state );
			const V3 centre = casting.point( pillarCrush( archCentre, wear.arch, false ) );
			spin = loaded ? simd_dot( casting.frame.z, casting.frame.y - archY ) / dt : 0.f;
			archY = casting.frame.y;
			archSpeed = loaded ? ( centre - lastArch ) * ( .01f / dt ) : V3{};
			lastArch = centre;
		}
		loaded = true;
	}

public:
	BodyLoad advance( float dt, float phase, const impact::Injuries& wounds, const weather::Coating& coating,
					  V4 loose, bool retreat ) {
		if ( !( dt >= 0 && dt <= 60.f && phase >= 0 && phase <= 1 && coating.water >= 0.f &&
				coating.water <= 1.f && coating.local.valid() ) )
			throw std::invalid_argument( "Invalid effigy advance" );
		if ( wounds.part( PillarArch ).detached != ( loose.x > 0 ) )
			throw std::logic_error( "Lost Broken Pillar support" );
		const Damage wear( wounds );
		constexpr float quantum = 1.f / 120.f;
		while ( dt > quantum ) {
			step( quantum, phase, wear, coating, loose, retreat );
			dt -= quantum;
		}
		step( dt, phase, wear, coating, loose, retreat );
		return state;
	}
	BodyLoad receive( float phase, float normalNs, bool redirected, unsigned location ) {
		if ( !loaded || caught || phase < .57f || phase > .66f || !( normalNs > 0 ) )
			throw std::logic_error( "Invalid Broken Pillar contact" );
		// A brush rings the sleeve without throwing the entire body back.
		// Redirecting the drive deliberately seats its shoulder stop.
		caught = phase;
		arrested = redirected || normalNs >= 4.5f;
		state.pressure.x = arrested ? phase : 0.f;
		turned = redirected;
		contact = !turned;
		pending = saturate( normalNs / 25.f );
		pull = ( location == PillarArch ? -22.f : -12.f ) * pending;
		return state;
	}
	V3 centre() const { return lastArch; }
	V3 velocity() const { return archSpeed; }
	float rollRate() const { return spin; }
	bool live() const { return loaded; }
	bool touching() const { return contact; }
	bool struck() const { return caught > 0; }
	uint64_t digest() const {
		uint64_t key = 1469598103934665603ull;
		const auto add = [&]( float f ) { key = ( key ^ std::bit_cast<uint32_t>( f ) ) * 1099511628211ull; };
		for ( const auto& m : { cup, helm, wing, knee } ) {
			add( m.value );
			add( m.velocity );
		}
		for ( auto m : strap.strip ) {
			add( m.x );
			add( m.v );
		}
		for ( auto v : { lastCap, capSpeed, lastArch, archSpeed, archY, strap.mount, strap.speed } ) {
			add( v.x );
			add( v.y );
			add( v.z );
		}
		for ( float a : { strap.tensionN, caught, prior, pending, pull, spin } )
			add( a );
		for ( int i = 0; i < 4; i++ ) {
			add( state.pressure[i] );
			add( state.strain[i] );
			add( state.loss[i] );
			add( state.impairment[i] );
		}
		return key ^
			   uint64_t( int( loaded ) | ( int( contact ) << 1 ) | ( int( floor ) << 2 ) |
						 ( int( strap.ready ) << 3 ) | ( int( turned ) << 4 ) | ( int( arrested ) << 5 ) );
	}
};
} // namespace orra::pillar
