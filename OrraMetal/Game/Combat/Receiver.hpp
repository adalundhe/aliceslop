#pragma once
#include "Game/Enemies/ApplauseHunt.hpp"
#include "Game/Characters/Nell/NellParts.hpp"
#include "Game/Combat/CombatSample.hpp"
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
namespace orra {
// The same evaluated joints that place each receiving station return
// its hit to bind space. Only the accepted contact pays for the inverse.
struct Receiver {
	V3 crown{};
	applause::GloveSites gloves{};
	uint32_t parryTarget = 0;
	M4 frame[anatomy::joints]{};
	float yaw = 0;
	combat::Sample action{};
	M4 carried{};
	static constexpr unsigned equipment = applause::Witness::equipment;
	V3 centre( unsigned k ) const {
		if ( k < equipment )
			return gloves.body.sites.at( k ).xyz;
		if ( k > equipment + 1 )
			throw std::out_of_range( "Unknown receiving surface" );
		return ( k == equipment ? gloves.near : gloves.far ).origin;
	}
	uint8_t part( unsigned k ) const { return gloves.body.part( k ); }
	bool intercepts( uint32_t source, unsigned station ) const {
		return gloves.body.intercepts( parryTarget, source, station );
	}
	struct Anchor {
		impact::Location surface;
		V3 slide;
	};
	Anchor anchor( unsigned k, V3 offset, V3 outward, V3 slide ) const {
		uint8_t slot = part( k );
		const auto& m = slot == anatomy::Carried ? carried : frame[anatomy::bone( slot )];
		const V3 p = applause::local( centre( k ) + offset, yaw );
		const V3 n = applause::local( outward, yaw );
		if ( m.columns[3].w != 1.f )
			throw std::logic_error( "Unbound receiving joint" );
		const auto inverse = simd_inverse( m );
		return { { simd_mul( inverse, simd_make_float4( p, 1.f ) ).xyz,
				   simd_normalize( simd_mul( simd_transpose( m ), simd_make_float4( n, 0.f ) ).xyz ), slot },
				 simd_mul( inverse, simd_make_float4( applause::local( slide, yaw ), 0.f ) ).xyz };
	}
};

namespace impact {
// History is simulation data. A source site is kept at both endpoints
// and, if available, one tick earlier. Poses after contact correction
// must never be differentiated across the arrest.
struct Trace {
	V3 before{}, now{}, earlier{};
	bool continuous = false;
};
struct Crossing {
	float time = 2.f;
	unsigned station = 0;
	unsigned probe = 0;
	Trace track{};
	float radius = 0.f;
	unsigned end = 0;
	float along = 0;
	// A candidate belongs to one contact sample and emitting channel.
	uint64_t sample = 0;
	uint32_t emitter = 0;
	uint8_t channel = 0;
	Entity source{};
	bool arrived() const { return time >= 0.f && time <= 1.f; }
};
struct Stations {
	// Only positions are retained. Rigid transforms are needed just
	// on the current tick, when converting a surviving mark.
	static constexpr unsigned size = Receiver::equipment + 2;
	std::array<V4, size> points{};
	applause::Mount mounts[2]{};
	unsigned count = 0;
	void sample( const Receiver& r, V3 root ) {
		count = r.gloves.body.start[applause::Receipt::Count];
		if ( count > Receiver::equipment )
			throw std::logic_error( "Invalid receiving surface count" );
		for ( unsigned i = 0; i < count; i++ ) {
			auto v = r.gloves.body.sites[i];
			v.xyz += root;
			points[i] = v;
		}
		for ( unsigned i = Receiver::equipment; i < size; ++i ) {
			points[i] = simd_make_float4( root + r.centre( i ), 0 );
			auto& m = mounts[i - Receiver::equipment];
			m = i == Receiver::equipment ? r.gloves.near : r.gloves.far;
			m.origin = points[i].xyz;
		}
	}
};
// Swing follows the exact normalized axis used by the sweep. Recover
// the remaining roll from a second direction on the same rigid member.
// Abstract axis-only sites have no authored spin.
struct MountMotion {
	V3 start, finish;
	float roll = 0;
	MountMotion( const applause::Mount& a, const applause::Mount& b ) : start( a.axis ), finish( b.axis ) {
		if ( !a.present() || !b.present() )
			throw std::logic_error( "Missing mount history" );
		const auto n = simd_normalize( start ), m = simd_normalize( finish );
		if ( simd_length_squared( n + m ) < 1.e-10f )
			throw std::logic_error( "Ambiguous mount rotation" );
		const auto u = unitOr( a.seam - n * simd_dot( a.seam, n ), V3{} );
		const auto v = unitOr( b.seam - m * simd_dot( b.seam, m ), V3{} );
		if ( !simd_length_squared( u ) || !simd_length_squared( v ) )
			return;
		const auto transported = simd_act( simd_quaternion( n, m ), u );
		roll = atan2f( simd_dot( m, simd_cross( transported, v ) ), simd_dot( transported, v ) );
	}
	V3 axis( float t ) const { return simd_normalize( applause::lerp( start, finish, t ) ); }
	simd_quatf rotation( float t ) const {
		const auto n = axis( t );
		const auto swing = simd_quaternion( simd_normalize( start ), n );
		return simd_mul( simd_quaternion( t * roll, n ), swing );
	}
	// Angular displacement per unit of the contact interval, in radians.
	V3 angular( float t ) const {
		const auto d = applause::lerp( start, finish, t );
		return simd_cross( d, finish - start ) / simd_length_squared( d ) + simd_normalize( d ) * roll;
	}
};
class Targets {
public:
	void disconnect() { depth = 0; }
	bool sampled() const { return depth > 0; }
	void sample( const Receiver& r, V3 p, float dt ) {
		if ( !( dt > 0.f ) )
			return;
		index = ( index + 1 ) % 3;
		Stations& s = history[index];
		s.sample( r, p );
		if ( !s.count || dt != seconds || s.count != prior().count || simd_distance( root, p ) > 120.f )
			depth = 0;
		if ( s.count )
			depth = std::min( 3, depth + 1 );
		root = p;
		seconds = dt;
	}
	bool ready() const { return depth >= 2; }
	V3 rootCm() const noexcept { return root; }
	// Correct only the end of the current interval. Never advance the
	// ring or change the preceding sample, duration or root.
	bool settle( const Receiver& r ) {
		if ( !ready() || !r.gloves.complete() ||
			 r.gloves.body.start[applause::Receipt::Count] != current().count )
			return false;
		Stations latest{};
		latest.sample( r, root );
		for ( size_t k = 0; k < latest.count; ++k )
			if ( !( latest.points[k].w > 0.f ) || !std::isfinite( simd_length_squared( latest.points[k] ) ) )
				return false;
		history[index] = latest;
		return true;
	}
	applause::CatchZone::Bounds spanBounds( unsigned first, unsigned last ) const {
		if ( !ready() || first >= last || last >= current().count )
			throw std::logic_error( "Invalid carried span" );
		const V3 a = prior().points[first].xyz, b = prior().points[last].xyz;
		const V3 c = current().points[first].xyz, d = current().points[last].xyz;
		return { simd_min( simd_min( a, b ), simd_min( c, d ) ),
				 simd_max( simd_max( a, b ), simd_max( c, d ) ) };
	}
	void gather( Crossing& best, const Trace& track, float radius, unsigned probe ) const {
		if ( !ready() )
			return;
		const V3 delta = track.now - track.before;
		const auto& a = prior();
		const auto& b = current();
		for ( unsigned j = 0; j < b.count; ++j ) {
			V4 p = a.points[j], q = b.points[j];
			const float t =
				closingEntry( track.before - p.xyz, delta - ( q.xyz - p.xyz ), radius + p.w, q.w - p.w );
			if ( t >= 0 && t <= 1 && t < best.time )
				best = { t, j, probe, track, radius };
		}
		for ( unsigned i = 0; i < 2; ++i ) {
			const float t = applause::ContactSkin::mountEntry( a.mounts[i], b.mounts[i], i, track.before,
															   track.now, radius, best.time );
			if ( t < best.time )
				best = { t, Receiver::equipment + i, probe, track, radius };
		}
	}
	// Use the same continuous span as a species' clearance constraint.
	// Keep its material coordinate fixed for both motion derivatives.
	void gatherSpan( Crossing& best, const Trace& track, float radius, unsigned probe, unsigned from,
					 unsigned to, float girth ) const {
		if ( !ready() )
			return;
		if ( from >= current().count || to >= current().count || from == to || !( radius > 0 && girth > 0 ) )
			throw std::logic_error( "Invalid receiving span" );
		const V3 a = track.before - prior().points[from].xyz;
		const V3 b = track.before - prior().points[to].xyz;
		const V3 da = ( track.now - current().points[from].xyz ) - a;
		const V3 db = ( track.now - current().points[to].xyz ) - b;
		const auto hit = closingSpan( a, b, da, db, radius + girth, best.time );
		if ( hit.time < best.time )
			best = { hit.time, from, probe, track, radius, to, hit.along };
	}
	// Construct the contact once after the earliest crossing wins.
	Hit incoming( uint64_t id, uint32_t actor, const Receiver& r, Shape shape, const Crossing& w,
				  const combat::MaterialCrossing* material = nullptr ) const {
		if ( !ready() || !w.arrived() || w.station >= Stations::size )
			throw std::logic_error( "Impact without a crossing" );
		const auto& s = w.track;
		const unsigned k = w.station;
		auto centre = [&]( const Stations& pose ) -> V3 {
			V3 v = pose.points[k].xyz;
			return w.along > 0 ? applause::lerp( v, pose.points.at( w.end ).xyz, w.along ) : v;
		};
		const V3 a = s.before - centre( prior() );
		const V3 b = s.now - centre( current() );
		const bool available = depth == 3 && s.continuous;
		const V3 old = available ? s.earlier - centre( history[( index + 1 ) % 3] ) : V3{};
		const V3 offset = applause::lerp( a, b, w.time );
		auto normal = unitOr( -offset, unitOr( b - a, V3{ 0, 0, -1 } ) );
		Contact c;
		Receiver::Anchor anchor;
		if ( material ) {
			if ( !material->valid() || material->site != r.part( k ) || !r.gloves.surface )
				throw std::logic_error( "Unbound indexed receiver" );
			const auto& pair = material->relative;
			const V3 miss = applause::lerp( pair.from, pair.to, w.time );
			// Float endpoints on two separately posed meshes can differ
			// by a few ulps. They must name one point, not a skin radius.
			if ( !( simd_length_squared( miss ) < 1.e-6f ) )
				throw std::logic_error( "Separated indexed receipt" );
			const auto point = applause::lerp( s.before, s.now, w.time ) - .5f * miss;
			normal = material->inward;
			c = movingPair( point, normal, pair.from, pair.to, w.time, seconds,
							available ? &material->earlier : nullptr );
			const V3 slide = c.velocityMps - normal * simd_dot( normal, c.velocityMps );
			anchor = r.anchor( k, V3{}, -normal, slide );
			anchor.surface.bindCm = material->bindCm;
		} else if ( k >= Receiver::equipment ) {
			const int side = int( k - Receiver::equipment );
			const auto& last = prior().mounts[side];
			const MountMotion motion( last, current().mounts[side] );
			const auto [arm, outward] = applause::Mount::surface( offset, motion.axis( w.time ), side );
			const auto unwind = simd_conjugate( motion.rotation( w.time ) );
			const auto previousArm = simd_act( unwind, arm );
			const auto end = motion.rotation( 1.f );
			const auto currentArm = simd_act( end, previousArm );
			V3 earlier{};
			const auto& earlierMount = history[( index + 1 ) % 3].mounts[side];
			const bool past = available && earlierMount.present();
			if ( past ) {
				const MountMotion earlierMotion( earlierMount, last );
				earlier = old - simd_act( simd_conjugate( earlierMotion.rotation( 1.f ) ), previousArm );
			}
			// One material point for the pre-contact finite differences.
			// Translation is affine. Evaluate angular velocity at entry,
			// including closing when neither centre translates.
			const auto point = applause::lerp( centre( prior() ), centre( current() ), w.time ) + arm;
			normal = -outward;
			c = movingPair( point, normal, a - previousArm, b - currentArm, w.time, seconds,
							past ? &earlier : nullptr );
			c.velocityMps = ( b - a - simd_cross( motion.angular( w.time ), arm ) ) * ( .01f / seconds );
			const V3 slide = c.velocityMps - normal * simd_dot( normal, c.velocityMps );
			const auto follow = simd_mul( end, unwind );
			anchor = r.anchor( k, currentArm, simd_act( follow, outward ), simd_act( follow, slide ) );
		} else {
			const auto point = applause::lerp( s.before, s.now, w.time ) + normal * w.radius;
			c = movingPair( point, normal, a, b, w.time, seconds, available ? &old : nullptr );
			const V3 slide = c.velocityMps - normal * simd_dot( normal, c.velocityMps );
			const V3 shift = w.along > 0.f ? w.along * ( r.centre( w.end ) - r.centre( k ) ) : V3{};
			anchor = r.anchor( k, shift + offset + normal * w.radius, -normal, slide );
		}
		const auto& [site, path] = anchor;
		if ( !site.valid() )
			throw std::logic_error( "Invalid posed impact anchor" );
		return { id, actor, nell, shape, c, site, path };
	}
	uint64_t digest() const {
		if ( !depth )
			return 0;
		uint64_t value = uint64_t( depth );
		for ( int i = 0; i < depth; i++ ) {
			const auto& s = history[( index + 3 - i ) % 3];
			// Only the two latest samples survive to the next sweep.
			if ( i == 2 )
				break;
			const auto sample = [&]( V4 v ) {
				for ( float f : { v.x, v.y, v.z, v.w } )
					value = ( value ^ std::bit_cast<uint32_t>( f ) ) * 1099511628211ull;
			};
			for ( unsigned j = 0; j < s.count; j++ )
				sample( s.points[j] );
			sample( s.points[Receiver::equipment] );
			sample( s.points[Receiver::equipment + 1] );
			for ( auto& m : s.mounts ) {
				sample( simd_make_float4( m.axis, 0.f ) );
				if ( m.present() )
					sample( simd_make_float4( m.seam, 0.f ) );
			}
		}
		return value;
	}

private:
	const Stations& current() const { return history[index]; }
	const Stations& prior() const { return history[( index + 2 ) % 3]; }
	std::array<Stations, 3> history{};
	int index = 0, depth = 0;
	float seconds = 0;
	V3 root{};
};
} // namespace impact
} // namespace orra
