#pragma once
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Graphs/Generated/SharedView.hpp"
#include "Resources/Generated/Composition.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>

namespace orra::player {
// Separate acquisition from the lens. An observed world direction remains
// valid as the user orbits. The view must never write back into a command.
struct Pairing {
	V2 direction{};
	V3 room{}; // participation, height and breadth. All three are 0..1.
	bool same( const Pairing& b ) const {
		return simd_equal( direction, b.direction ) && simd_equal( room, b.room );
	}
};
enum class FrameFault { Direction, Size };
struct Viewfinder;
struct ObservePair {
	using Receivers = Components<Viewfinder>;
	using Services = fx::Unit;
	using Reply = Pairing;
	using Error = FrameFault;
	V3 offsetCm{};
	V2 facing{};
	float confidence = 0, breadth = 0, warning = 0, overhead = 0, closing = 0;
	bool fixed = false;
	Pairing initial() const { return {}; }
};

struct Framing {
	// The view lingers through a short occlusion of the point of contact.
	// It releases without being able to track a hidden subject.
	Pairing goal{}, current{}, velocity{};
	unsigned grace = 0;
	bool moving = false;
	bool active() const { return moving || grace || current.room.x != 0.f; }
	template <class Vector>
	static void advance( Vector& x, Vector& v, Vector target, float dt, float rate, float decay ) {
		const auto y = x - target;
		const auto step = ( v + rate * y ) * dt;
		x = target + ( y + step ) * decay;
		v = ( v - rate * step ) * decay;
	}
	void accept( Pairing request, const resources::Composition::Data& tuning ) {
		if ( request.room.x > 0 ) {
			grace = unsigned( tuning.holdSeconds * SimulationHz + .5f );
		} else if ( grace > 0 ) {
			--grace;
			request = goal;
		}
		if ( !request.same( goal ) ) {
			moving = true;
			goal = request;
		}
		if ( !moving )
			return;
		const float rate = goal.room.x > 0.f ? tuning.spring : tuning.release;
		const float decay = std::exp( -rate * SimulationTick );
		advance( current.room, velocity.room, goal.room, SimulationTick, rate, decay );
		advance( current.direction, velocity.direction, goal.direction, SimulationTick, rate, decay );
		if ( simd_distance_squared( current.room, goal.room ) +
					 simd_distance_squared( current.direction, goal.direction ) <
				 1.e-10f &&
			 simd_length_squared( velocity.direction ) + simd_length_squared( velocity.room ) < 1.e-8f ) {
			velocity = {};
			current = goal;
			moving = false;
		}
	}
};
struct Viewfinder {
	Instance<resources::Composition::Data, Framing> pair{ &resources::Composition::Shoulder };
	auto receive( const ObservePair& sample, Pairing ) const {
		return fx::defer<Pairing, FrameFault, fx::Unit>( [s = sample, source = pair.base]( const fx::Unit& ) {
			using R = fx::Result<Pairing, FrameFault>;
			const auto& p = source->data;
			const float distance = simd_length( s.offsetCm.xy );
			if ( !std::isfinite( distance + s.offsetCm.z ) ||
				 !std::isfinite( simd_length_squared( s.facing ) ) ||
				 std::abs( simd_length_squared( s.facing ) - 1.f ) > .0003f )
				return R::failure( FrameFault::Direction );
			for ( auto f : { s.confidence, s.breadth, s.warning, s.overhead, s.closing } )
				if ( !( f >= 0 && f <= 1.0001f ) )
					return R::failure( FrameFault::Size );
			const float top =
				std::clamp( ( s.offsetCm.z - p.shoulderCm ) / ( p.ceilingCm - p.shoulderCm ), 0.f, 1.f );
			const auto desired =
				graph::SharedView::evaluate( { s.confidence, distance, s.breadth, std::max( top, s.overhead ),
											   s.closing, s.warning, s.fixed } );
			if ( desired.presence <= 0 )
				return R::success( {} );
			// A near hand may pass across the face. Preserve the main
			// line of the exchange while following the changing height.
			V2 ray = s.facing + s.offsetCm.xy / std::max( 130.f, distance ) * .50f;
			return R::success( { simd_normalize( ray ) * desired.presence,
								 { desired.presence, desired.height, desired.open } } );
		} );
	}
	struct Lens {
		float yaw, pitch, millimetres, boomCm;
		V3 panCm;
	};
	Lens compose( float yaw, float pitch, float lens, float dist, float zoom ) const {
		const auto& s = pair.state.current;
		Lens view{ yaw, pitch, lens, dist, {} };
		if ( s.room.x <= 0.f || zoom <= .5f )
			return view;
		const auto& profile = pair.base->data;
		const auto ramp = []( float x, float a, float b ) {
			float u = std::clamp( ( x - a ) / ( b - a ), 0.f, 1.f );
			return u * u * ( 3.f - 2.f * u );
		};
		V2 forward{ cosf( yaw ), sinf( yaw ) }, right{ -forward.y, forward.x };
		const V2 to = s.direction / std::max( .0001f, s.room.x );
		const float front = simd_dot( forward, to );
		const float lateral = simd_dot( right, to );
		// Respect manual side views and steep downward inspection.
		const float blend = ramp( zoom, .5f, .97f ) * ramp( front, -.60f, .22f ) *
							( 1.f - ramp( std::abs( pitch ), .33f, .95f ) );
		const float amount = blend * s.room.x, high = blend * s.room.y, room = blend * s.room.z;
		const float nearAxis = ramp( front, .51f, .96f );
		view.yaw += nearAxis * amount * profile.orientRad;
		view.pitch += amount * profile.pitchRad;
		const auto across = V2{ -sinf( view.yaw ), cosf( view.yaw ) };
		view.panCm = simd_make_float3( across * ( amount * profile.crossCm * ( .86f * lateral - nearAxis ) ),
									   amount * 12.f + high * 22.f );
		view.millimetres -= room * profile.openMm;
		view.boomCm += room * profile.boomCm;
		return view;
	}
	static const Viewfinder& read( const Registry& w, Entity camera ) {
		const auto* v = w.get<Viewfinder>( camera );
		if ( !v )
			throw std::logic_error( "Missing camera composition" );
		return *v;
	}
	static void reset( Registry& w, Entity camera ) {
		auto v = read( w, camera );
		v.pair.state = {};
		if ( !w.replace( camera, v ) )
			throw std::logic_error( "Missing camera" );
	}
	static void observe( Registry& w, Entity camera, const ObservePair* sight ) {
		auto view = read( w, camera );
		auto& state = view.pair.state;
		if ( !sight && !state.active() )
			return;
		Pairing target{};
		if ( sight ) {
			auto reply = camera.send( *sight ).run( { w, {} } );
			if ( !reply )
				throw std::logic_error( "Invalid camera observation" );
			target = reply.value();
		}
		state.accept( target, view.pair.base->data );
		if ( !w.replace( camera, view ) )
			throw std::logic_error( "Stale camera" );
	}
	uint64_t digest() const {
		const auto& s = pair.state;
		if ( !s.active() )
			return 0;
		uint64_t h = 0x6cea10516be48eedull;
		auto mix = [&]( uint32_t v ) { h = ( h ^ v ) * 1099511628211ull; };
		for ( const auto* p : { &s.goal, &s.current, &s.velocity } ) {
			for ( float x : { p->direction.x, p->direction.y, p->room.x, p->room.y, p->room.z } )
				mix( std::bit_cast<uint32_t>( x ) );
		}
		mix( s.grace );
		mix( s.moving );
		return h;
	}
};
} // namespace orra::player
