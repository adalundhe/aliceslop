#pragma once
#include "Engine/Physics/Rigid/Gravity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Enemies/PillarDrive.hpp"
#include "Game/Combat/Exchange.hpp"
#include "Game/Enemies/Cast.hpp"

namespace orra::pillar {
// A single rigid casting leaves the shoulder. All points are relative to
// the same centre as the pose, including the permanent dent. No probes
// from this piece may remain on the live shoulder after separation.
class Sole {
	std::vector<V3> surface;

public:
	void bind( const Mesh& mesh, size_t base, const std::vector<bool>& used ) {
		surface.clear();
		const auto centre = pillarCrush( archCentre, 1.f, false );
		for ( size_t i = 0; i < used.size(); ++i ) {
			const auto& v = mesh.vertices.at( base + i );
			if ( !used[i] || v.uv.w != 29 )
				continue;
			const auto r = pillarCrush( v.p.xyz, 1.f, false ) - centre;
			if ( !( simd_length_squared( r ) < 62.f * 62.f ) )
				throw std::runtime_error( "Broken Pillar support radius" );
			surface.push_back( r );
		}
		if ( surface.empty() || std::abs( height( 1.f ) - 14.894f ) > .025f )
			throw std::runtime_error( "Missing Broken Pillar resting plane" );
	}
	float height( float turn ) const {
		if ( surface.empty() )
			throw std::logic_error( "Missing Broken Pillar ground profile" );
		// Cover the brief interval still unwinding from the live hinge by its
		// bounding sphere. During the actual landing, project the full shell.
		if ( turn < release )
			return 62.f;
		const auto r = tumble( turn );
		const V3 vertical{ -r.x.z, -r.y.z, -r.z.z };
		float h = 0;
		for ( auto p : surface )
			h = std::max( h, simd_dot( p, vertical ) );
		return h;
	}
};

// One degree of freedom across the broken flange. Infer moment of
// inertia from the EFF1 second moment about the local X axis. The
// preloaded hinge opens outward and limits initial speed at its stop.
inline float openingSpeed( float inherited, V3 armM, V3 impulseNs, V3 axis ) {
	constexpr float inertiaKgM2 = archMassKg * ( .13278f * .13278f + .22197f * .22197f );
	const float kick = simd_dot( simd_cross( armM, impulseNs ), axis ) / inertiaKgM2;
	return std::clamp( 1.45f + inherited + kick, .74f, 2.91f );
}
class Ruins {
	struct Falling {
		uint32_t key;
		float turn, spin;
		V3 centre, speed;
		bool asleep;
		V4 pose() const { return simd_make_float4( asleep ? 1.f : turn, centre ); }
		void step( float dt, const Sole& stone ) {
			spin /= 1.f + .16f * dt;
			turn = std::min( .999f, turn + dt * spin / .902f );
			speed.z -= physics::gravityCmS2 * dt;
			centre += speed * dt;
			if ( centre.z > 62.f )
				return;
			const float top = stone.height( turn );
			if ( centre.z > top )
				return;
			centre.z = top;
			// Resolve momentum at the stone first. Bleed tangential speed with
			// the same normal impulse, then switch to sliding friction.
			const float incoming = std::max( 0.f, -speed.z );
			const float rebound = incoming > 67.f ? incoming * .16f : 0.f;
			speed.z = rebound;
			const float grip = .68f * ( incoming + rebound );
			speed.xy *= std::max( 0.f, 1.f - grip / std::max( .001f, simd_length( speed.xy ) ) );
			if ( turn == .999f && simd_length_squared( speed ) < .25f ) {
				spin = 0;
				speed = {};
				asleep = true;
			}
		}
	};
	std::array<Falling, 32> active{};
	unsigned count = 0;

public:
	V4 pose( uint32_t key ) const {
		for ( unsigned i = 0; i < count; ++i )
			if ( active[i].key == key )
				return active[i].pose();
		return {};
	}
	void releaseArch( const impact::Event& event, const Drive& drive, const Actor& source ) {
		if ( !event.separated || event.hit.site.part != PillarArch )
			return;
		const auto actor = event.hit.recipient;
		if ( !actor || source.instance != actor || !drive.live() || pose( actor ).x > 0 )
			throw std::logic_error( "Repeated or unbound Broken Pillar release" );
		if ( count == active.size() )
			throw std::length_error( "Broken Pillar support budget" );
		const V3 impulse = world( event.response.transfer.impulseNs );
		const auto velocity = drive.velocity() + impulse / archMassKg;
		const V3 lever = .01f * ( world( event.hit.contact.pointCm - source.pos ) - drive.centre() );
		const auto mount = arch( carriage( source.phase, source.load ), source.load );
		const float rate = openingSpeed( drive.rollRate(), lever, impulse, mount.frame.x );
		active[count++] = { actor, .000001f, rate, drive.centre(), 100.f * velocity, false };
	}
	void advance( float dt, const Sole& stone, const impact::Exchange& exchange ) {
		if ( !( dt >= 0 && dt <= 60.f ) )
			throw std::invalid_argument( "Invalid Broken Pillar gravity interval" );
		if ( dt == 0 )
			return;
		for ( unsigned i = 0; i < count; ) {
			auto& body = active[i];
			if ( !exchange.injuries( body.key ).part( PillarArch ).detached ) {
				body = active[--count];
				continue;
			}
			constexpr float quantum = 1.f / 120.f;
			for ( float t = dt; t > 0 && !body.asleep; t -= quantum )
				body.step( std::min( quantum, t ), stone );
			++i;
		}
	}
	uint64_t digest() const {
		uint64_t key = count;
		for ( unsigned i = 0; i < count; ++i ) {
			const auto& a = active[i];
			key = std::rotl( key, 19 ) ^ a.key ^ uint64_t( a.asleep );
			for ( float f :
				  { a.turn, a.spin, a.centre.x, a.centre.y, a.centre.z, a.speed.x, a.speed.y, a.speed.z } )
				key = ( key ^ std::bit_cast<uint32_t>( f ) ) * 1099511628211ull;
		}
		return key;
	}
};

inline void blockRuins( Cast& cast, const Actor& actor ) {
	const V4 loss = actor.load.loss;
	if ( loss.x < 1.f )
		return;
	const auto origin = actor.pos + world( V3{ loss.y, loss.z, 0 } );
	// Three low contacts inside the resting silhouette. They are traversable
	// above the slab and disappear with the owner.
	cast.AddApparition( origin + world( V3{ 12, -24, 0 } ), 21.f, 35.f, actor.instance, 1 );
	cast.AddApparition( origin + world( V3{ -11, 13, 0 } ), 20.f, 31.f, actor.instance, 2 );
	cast.AddApparition( origin + world( V3{ -4, 39, 0 } ), 11.f, 12.f, actor.instance, 3 );
}
} // namespace orra::pillar
