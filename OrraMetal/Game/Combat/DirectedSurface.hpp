#pragma once
#include "Game/Combat/DirectedSpan.hpp"
#include "Game/Combat/FaceChart.hpp"
#include "Game/Combat/Receiver.hpp"

namespace orra::impact {
// Matrices have world axes in cm. Keep the two translations separate
// until we have a common origin, even for very distant districts.
// History is owned by the action. A settlement replaces its endpoint.
struct DirectedPose {
	M4 world[2]{};
	Fingers fingers{};
	BodyLoad load{};
	M4 carried{};
	V3 palmRoot{}, heldRoot{};
	V3 project( int n, V3 p, V3 origin = {} ) const {
		return ( palmRoot - origin ) + simd_mul( world[n], simd_make_float4( p, 1.f ) ).xyz;
	}
	V3 at( int n, const Vertex& v ) const {
		return palmRoot + applause::ContactSkin::Palm::project( world[n], fingers, load, v, n );
	}
};
struct DirectedWitness {
	// The pair and relative motion retain the ordering expected by
	// Targets::incoming. Exchange reverses ownership exactly once.
	combat::SurfacePair pair{};
	int side = -1;
	Trace track{};
	combat::MaterialCrossing material{};
	Location site{};
	simd_float3x3 worldToBind{};
	V3 contactFromPalmRoot{};
	bool arrived() const { return pair.arrived(); }
};

inline DirectedWitness directedSurface( combat::SurfaceSweep& sweep, const DirectedSpan& span,
										const applause::ContactSkin& skin, const DirectedPose& before,
										const DirectedPose& now, const DirectedPose* earlier, uint32_t detached,
										float since = 0.f, float through = 1.f ) {
	if ( !skin.surface || !skin.envelopes || span.faces.empty() )
		throw std::logic_error( "Missing directed skin" );
	const auto origin = before.heldRoot;
	const auto relative = [&]( M4 m, V3 root ) {
		m.columns[3].xyz += root - origin;
		return m;
	};
	const auto start = relative( before.carried, before.heldRoot ),
			   finish = relative( now.carried, now.heldRoot );
	const auto point = [&]( M4 m, uint32_t id ) {
		return simd_mul( m, simd_make_float4( span.bind( id ), 1.f ) ).xyz;
	};
	const auto motion = [&]( uint32_t id ) {
		return combat::VertexMotion{ point( start, id ), point( finish, id ) };
	};
	const auto bound = [&]( const combat::SurfaceIndex::Cluster& g ) {
		const auto* ids = span.index.keys.data() + g.first;
		combat::MovingBounds box( motion( ids[0] ) );
		for ( uint32_t i = 1; i < g.count; ++i )
			box.add( motion( ids[i] ) );
		return box;
	};
	DirectedWitness best;
	combat::FaceMotion winningPose{};
	detached |= before.fingers.detached | now.fingers.detached;
	for ( int n = 0; n < 2; ++n ) {
		const auto& hand = ( *skin.surface )[n];
		const auto& envelope = ( *skin.envelopes )[n];
		if ( hand.faces.empty() || envelope.size() != hand.index.clusters.size() )
			throw std::logic_error( "Incomplete directed hand" );
		const auto palm = [&]( const DirectedPose& p ) {
			return applause::ContactSkin::Palm{ relative( p.world[n], p.palmRoot ), p.fingers, p.load };
		};
		const auto a = palm( before ), b = palm( now );
		const auto present = [&]( const auto& f ) {
			// An impaired surface can still receive contact. An absent
			// one cannot. Avoid bridging a changed seam across samples.
			if ( detached )
				for ( auto id : f.v )
					if ( detached & ( 1u << applause::part( hand.points[id] ) ) )
						return false;
			return true;
		};
		const float limit = combat::face_sweep::tiedThrough( best.pair.hit.fraction, through );
		const auto pair = sweep.first(
			hand, span, since, limit, [&]( const auto& g ) { return envelope.bounds( g.ordinal, n, a, b ); },
			bound, [&]( const Vertex& v ) { return combat::VertexMotion{ a.at( v, n ), b.at( v, n ) }; },
			motion, present );
		if ( !pair.arrived() || !pair.earlier( best.pair ) )
			continue;
		const auto& source = hand.faces[pair.sending];
		const auto& target = span.faces[pair.receiving];
		const auto& h = pair.hit;
		const auto posed = sweep.sourcePose( source );
		const auto x = combat::weighted( posed, h.source );
		const auto y = combat::weighted( sweep.targetPose( target ), h.target );
		const combat::VertexMotion delta{ x.from - y.from, x.to - y.to };
		if ( !( simd_dot( h.normal, delta.to - delta.from ) > 0.f ) )
			continue;
		best = {};
		winningPose = posed;
		best.contactFromPalmRoot = ( origin - now.palmRoot ) + applause::lerp( x.from, x.to, h.fraction );
		best.pair = pair;
		best.pair.receiving = target.original;
		best.side = n;
		best.track = { origin + x.from, origin + x.to, {}, earlier != nullptr };
		best.material = { delta, {}, h.normal, {}, target.first, target.site };
		V3 rest[3], normals[3], back[3];
		for ( int j = 0; j < 3; ++j ) {
			const auto& v = hand.points[source.v[j]];
			rest[j] = v.p.xyz;
			normals[j] = v.n.xyz;
			back[j] = span.bind( target.v[j] );
		}
		best.material.bindCm = combat::combine( back, h.target );
		// The renderer selects one flat recipient per submitted triangle.
		// Its position and normal still vary continuously across the face.
		best.site = { combat::combine( rest, h.source ),
					  unitOr( combat::combine( normals, h.source ), normals[0] ),
					  applause::part( hand.points[source.v[0]] ) };
		if ( earlier ) {
			const auto old = palm( *earlier );
			const auto held = relative( earlier->carried, earlier->heldRoot );
			V3 p[3], q[3];
			for ( int j = 0; j < 3; ++j ) {
				p[j] = old.at( hand.points[source.v[j]], n );
				q[j] = point( held, target.v[j] );
			}
			const auto prior = combat::combine( p, h.source );
			best.track.earlier = origin + prior;
			best.material.earlier = prior - combat::combine( q, h.target );
		}
	}
	if ( best.arrived() ) {
		// Reuse the winning edges. Another palm can already own the
		// temporary pose cache by the time the closest pair is known.
		const int n = best.side;
		const auto& hand = ( *skin.surface )[n];
		const auto& face = hand.faces[best.pair.sending];
		const auto& hit = best.pair.hit;
		V3 rest[3];
		for ( int j = 0; j < 3; ++j )
			rest[j] = hand.points[face.v[j]].p.xyz;
		best.worldToBind = combat::faceChart( rest, winningPose, hit.fraction, [&] {
			const auto low = relative( before.world[n], before.palmRoot ),
					   high = relative( now.world[n], now.palmRoot );
			return inverseChart( best.site.bindCm, [&]( V3 p ) {
				V3 q[3];
				for ( int j = 0; j < 3; ++j ) {
					auto v = hand.points[face.v[j]];
					v.p.xyz += p - best.site.bindCm;
					const auto apply = [&]( const M4& m, const DirectedPose& pose ) {
						return applause::ContactSkin::Palm::project( m, pose.fingers, pose.load, v, n );
					};
					q[j] = applause::lerp( apply( low, before ), apply( high, now ), hit.fraction );
				}
				return combat::combine( q, hit.source );
			} );
		} );
	}
	return best;
}
} // namespace orra::impact
