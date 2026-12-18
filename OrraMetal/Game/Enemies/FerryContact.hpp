#pragma once
#include "Game/Enemies/FerryDrive.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/Combat/SourceReceipt.hpp"

namespace orra::quay {
// Lily Quay. The bridge is a 405 × 1570 cm deck at street level.
// A quay must exist in this tile and its east berth must face west.
// The same check applies to a live call and a filmed encounter.
inline constexpr V3 berth{ 3140, 2535, -57 };
inline bool moored( const Actor& actor, bool basin ) {
	return basin && std::abs( std::remainder( actor.pos.x - berth.x, 5000.f ) ) < .01f &&
		   std::abs( std::remainder( actor.pos.y - berth.y, 5000.f ) ) < .01f &&
		   std::abs( actor.pos.z - berth.z ) < .01f &&
		   std::abs( std::remainder( actor.yaw - 3.14159265f, 6.2831853f ) ) < .00001f;
}
inline bool onDeck( V3 local ) {
	return std::abs( local.x - 640.f ) <= 202.5f && std::abs( local.y ) <= 785.f && local.z >= 55.f &&
		   local.z <= 240.f;
}

// A breaker uses the vertices of its rolling front, indexed from the
// turning lip down to the foot. The outer foam, ring at the ferrule and
// spray in the air never push the player. Each edge stays straight in
// both projections because its two endpoints have identical lateral y.
class Crest {
	static constexpr int upper = -9, lower = 9, rows = 1 + lower - upper;
	static constexpr unsigned divisions = 5;
	static constexpr float radius = 2.38f;

	struct Pin {
		V3 p{}, n{};
		uint32_t vertex = UINT32_MAX;
		bool next = false;
	};
	struct Bounds {
		V3 lo{}, hi{};
		void include( V3 p, float r ) {
			lo = simd_min( lo, p - r );
			hi = simd_max( hi, p + r );
		}
		bool excludes( V3 a, V3 b ) const {
			return simd_any( simd_max( a, b ) < lo - radius ) || simd_any( simd_min( a, b ) > hi + radius );
		}
	};
	struct Sample {
		Breaker wavefront{};
		Bounds bounds{};
		V4 fall{}, crossflow{};
		V3 source{}, root{};
		float seconds = 0.f;
		uint32_t instance = 0, disabled = 0;
		uint64_t layout = 0, key = 0;

		Sample() = default;
		Sample( const Actor& a, V3 player, const Receiver& receiver, float dt, uint32_t mask )
			: wavefront( wave( a.load ) ), fall( a.load.impairment ), crossflow( a.load.loss ), source( a.pos ),
			  root( player ), seconds( dt ), instance( a.instance ), disabled( mask ) {
			const auto add = []( uint64_t& h, uint32_t x ) { h = ( h ^ x ) * 1099511628211ull; };
			const auto& body = receiver.gloves.body;
			for ( auto i : body.start )
				add( layout, i );
			bounds = { root + body.sites[0].xyz, root + body.sites[0].xyz };
			for ( unsigned k = 0; k < body.start[applause::Receipt::Count]; ++k ) {
				add( layout, body.parts[k] );
				bounds.include( root + body.sites[k].xyz, body.sites[k].w );
			}
			for ( const auto& mount : { receiver.gloves.near, receiver.gloves.far } ) {
				add( layout, mount.present() );
				if ( mount.present() )
					bounds.include( root + mount.origin, 17.f );
			}
			key = layout;
			add( key, instance );
			add( key, disabled );
			for ( auto p : { wavefront.front, wavefront.spill, fall, crossflow,
							 simd_make_float4( source, seconds ), simd_make_float4( root, 0 ),
							 simd_make_float4( bounds.lo, 0 ), simd_make_float4( bounds.hi, 0 ) } ) {
				if ( !std::isfinite( simd_length_squared( p ) ) )
					throw std::invalid_argument( "Invalid Lost Ferry sample" );
				for ( auto u : { p.x, p.y, p.z, p.w } )
					add( key, std::bit_cast<uint32_t>( u ) );
			}
		}
		bool follows( const Sample& before ) const {
			const float elapsed = ( wavefront.spill.z - before.wavefront.spill.z ) * 1.56f;
			return before.instance == instance && layout == before.layout && seconds == before.seconds &&
				   std::abs( elapsed - seconds ) < .00001f && simd_distance( before.root, root ) <= 120.f &&
				   simd_distance( before.source, source ) < .01f;
		}
		float height( float y ) const { return 1.f - .947f * ferryFall( y, fall, crossflow ).x; }
		V3 relative( V3 p ) const {
			return world( ferryBreaker( p, V4{ p.y, p.z, 0, 1 }, wavefront.front, wavefront.spill, fall,
										crossflow, false ) );
		}
		V3 point( V3 p ) const { return source + relative( p ); }
		// Only a local slab couples to a receiving site. Density is in
		// kg/cm³. Patch axes, entrainment and depth are design estimates.
		impact::Shape patch( V3 p ) const {
			const float f = p.y / 129.f;
			const float gain = height( p.y ) * ( 1.f - .36f * f * f );
			const float depth = 18.5f * gain * ( .53f + .47f * wavefront.front.z );
			const V2 axes{ 36.f * wavefront.spill.x, 25.f * ( .51f + .49f * gain ) };
			const float mass = .00078539816f * axes.x * axes.y * depth;
			return { impact::Object::Water, impact::Action::Sweep, mass, axes, combat::Effect::Chill };
		}
	};
	std::vector<Pin> pins;
	Sample older{}, last{};
	int depth = 0;

	static int index( const Vertex& v ) {
		if ( v.p.w != 42 || v.uv.w != 1 || v.uv.z == 99 )
			return -1;
		if ( !( v.uv.z == floorf( v.uv.z ) && v.uv.z >= -25 && v.uv.z <= 26 && v.uv.x == v.p.y &&
				v.uv.y == v.p.z && std::abs( v.p.y ) < 109.f ) )
			throw std::invalid_argument( "Invalid Lost Ferry angular station" );
		if ( v.uv.z < upper || v.uv.z > lower )
			return -1;
		const int i = int( std::round( ( v.p.y / 216.f + .5f ) * surfaceBands ) );
		const V3 mark = surfaceMark( i );
		if ( !( std::abs( v.p.y - mark.y ) < .001f && std::abs( v.p.z ) < 290.f && std::abs( v.p.x ) < 72.f &&
				std::abs( simd_length_squared( v.n.xyz ) - 1.f ) < .0001f &&
				( v.uv.z || ( simd_distance( mark, v.p.xyz ) < .001f && v.n.x > .87f ) ) ) )
			throw std::invalid_argument( "Lost Ferry face absent or reversed" );
		return i * rows + int( v.uv.z ) - upper;
	}
	void history( unsigned i, impact::Trace& track ) const {
		const unsigned k = i / ( divisions + 1 );
		const float t = float( i % ( divisions + 1 ) ) / divisions;
		if ( depth == 2 ) {
			const V3 previous = older.point( pins[k].p );
			track.earlier = previous + t * ( older.point( pins[k + 1].p ) - previous );
			track.continuous = true;
		}
	}
	impact::Exchange::Surface surface( unsigned i, const Sample& now ) const {
		const unsigned k = i / ( divisions + 1 );
		const float t = float( i % ( divisions + 1 ) ) / divisions;
		const V3 p = pins[k].p + t * ( pins[k + 1].p - pins[k].p );
		const V3 n = simd_normalize( pins[k].n + t * ( pins[k + 1].n - pins[k].n ) );
		const uint8_t site = uint8_t( ferryChannel( p.y ) );
		const auto toBind = impact::inverseChart( p, [&]( V3 v ) { return now.relative( v ); } );
		return { { p, n, site }, anatomy( site ), toBind };
	}
	void sweep( const Sample& now, const auto& emit ) const {
		const Bounds bounds{ simd_min( last.bounds.lo, now.bounds.lo ),
							 simd_max( last.bounds.hi, now.bounds.hi ) };
		// A broad exclusion only. The full swept face fits within
		// 275 cm in X of the moving origin, including curl and loss.
		if ( std::min( last.source.x - last.wavefront.front.x, now.source.x - now.wavefront.front.x ) >
				 bounds.hi.x + 275.f ||
			 std::max( last.source.x - last.wavefront.front.x, now.source.x - now.wavefront.front.x ) <
				 bounds.lo.x - 275.f )
			return;
		for ( unsigned column = 0; column <= surfaceBands; ++column ) {
			const unsigned start = column * rows;
			const float y = pins[start].p.y;
			if ( ( last.disabled | now.disabled ) & ( 1u << ferryChannel( y ) ) )
				continue;
			const float a = last.source.y - last.wavefront.front.y - last.wavefront.spill.x * y;
			const float b = now.source.y - now.wavefront.front.y - now.wavefront.spill.x * y;
			if ( std::max( a, b ) < bounds.lo.y - radius || std::min( a, b ) > bounds.hi.y + radius ||
				 std::min( last.height( y ), now.height( y ) ) < .18f )
				continue;
			V3 v = last.point( pins[start].p ), w = now.point( pins[start].p );
			for ( unsigned k = start; k + 1 < start + rows; ++k ) {
				const V3 q = last.point( pins[k + 1].p ), r = now.point( pins[k + 1].p );
				if ( !bounds.excludes( simd_min( simd_min( v, w ), simd_min( q, r ) ),
									   simd_max( simd_max( v, w ), simd_max( q, r ) ) ) ) {
					for ( unsigned j = 0; j < divisions || ( j == divisions && k + 2 == start + rows ); ++j ) {
						const float t = float( j ) / divisions;
						impact::Trace trace{ v + t * ( q - v ), w + t * ( r - w ) };
						if ( bounds.excludes( trace.before, trace.now ) )
							continue;
						emit( trace, k * ( divisions + 1 ) + j );
					}
				}
				v = q;
				w = r;
			}
		}
	}

public:
	void bind( const Mesh& mesh, size_t start, size_t count ) {
		reset();
		pins.clear();
		if ( !count || count % 3 || start >= mesh.indices.size() || count > mesh.indices.size() - start )
			throw std::invalid_argument( "Invalid Lost Ferry index interval" );
		std::vector<Pin> next( ( surfaceBands + 1 ) * rows );
		for ( size_t k = start; k < start + count; k += 3 ) {
			int station[3]{};
			for ( int j = 0; j < 3; ++j ) {
				const auto n = mesh.indices[k + j];
				const auto& v = mesh.vertices.at( n );
				const int i = station[j] = index( v );
				if ( i < 0 )
					continue;
				Pin& pin = next.at( i );
				if ( pin.vertex != UINT32_MAX && pin.vertex != n )
					throw std::invalid_argument( "Duplicate Lost Ferry station" );
				pin.p = v.p.xyz;
				pin.n = v.n.xyz;
				pin.vertex = n;
			}
			for ( int j = 0; j < 3; ++j ) {
				const int a = station[j], b = station[( j + 1 ) % 3];
				if ( a < 0 || b < 0 || a / rows != b / rows || std::abs( a - b ) != 1 )
					continue;
				next[std::min( a, b )].next = true;
			}
		}
		for ( size_t k = 0; k < next.size(); ++k )
			if ( next[k].vertex == UINT32_MAX || ( ( k + 1 ) % rows && !next[k].next ) )
				throw std::invalid_argument( "Disconnected Lost Ferry face" );
		pins = std::move( next );
	}
	void reset() { depth = 0; }
	uint64_t digest() const {
		return depth ? last.key ^ uint64_t( depth ) ^ ( depth == 2 ? std::rotl( older.key, 39 ) : 0 ) : 0;
	}
	bool deliver( impact::Exchange& exchange, const Receiver& recipient, FerryDrive& drive, const Actor& actor,
				  V3 player, float dt, bool retreat, bool basin ) {
		if ( !std::isfinite( dt ) || dt < 0.f )
			throw std::invalid_argument( "Invalid ferry sweep interval" );
		if ( !dt )
			return false;
		if ( retreat || ( !drive.available() && !exchange.sampling() ) || dt > quantum || !exchange.ready() ||
			 !moored( actor, basin ) || !onDeck( world( player - actor.pos ) ) ) {
			reset();
			return false;
		}
		if ( actor.action != 30 || !actor.instance || pins.empty() )
			throw std::logic_error( "Missing Lost Ferry contact binding" );
		const auto& injuries = exchange.injuries( actor.instance );
		const Sample now( actor, player, recipient, dt, injuries.disabled() );
		if ( depth && !now.follows( last ) )
			reset();
		impact::Crossing first;
		const bool armed = depth && drive.available();
		auto gather = [&]( const impact::Trace& track, unsigned i ) {
			if ( armed )
				exchange.gather( first, track, radius, i );
		};
		if ( exchange.sampling() ) {
			exchange.direct(
				recipient, actor.instance,
				[&]( auto& scan ) {
					if ( depth && ( armed || scan.armed() ) ) {
						sweep( now, [&]( impact::Trace t, unsigned i ) {
							gather( t, i );
							if ( scan.armed() && scan.near( t.before, t.now, radius ) ) {
								history( i, t );
								scan.trace( i, t, radius );
							}
						} );
					}
				},
				[&]( unsigned i ) { return surface( i, now ); } );
		} else if ( armed )
			sweep( now, gather );
		if ( !first.arrived() ) {
			if ( depth )
				older = last;
			last = now;
			depth = std::min( depth + 1, 2 );
			return false;
		}
		const auto point = surface( first.probe, now );
		const auto site = point.site.part;
		history( first.probe, first.track );
		const auto result =
			impact::commitSource( exchange, recipient, actor.instance, now.patch( point.site.bindCm ), first,
								  point.site, point.material, point.worldToBind );
		if ( result )
			drive.receive( site, result.reaction(), result.turned(), now.wavefront.front.x );
		reset();
		return result.delivery != nullptr;
	}
};
} // namespace orra::quay
