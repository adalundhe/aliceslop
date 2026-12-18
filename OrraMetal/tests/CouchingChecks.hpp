#pragma once
#include "Game/Characters/Nell/NellCouching.hpp"
#include <cstdio>
namespace orra::cordCheck {
struct Result {
	unsigned samples = 0, above = 0, below = 0;
	float outer = 0, inner = 0;
	void add( float low, float high ) {
		++samples;
		above += low > .5f;
		below += high < -.5f;
		outer = std::max( outer, low );
		inner = std::max( inner, -high );
	}
	void merge( const Result& b ) {
		samples += b.samples;
		above += b.above;
		below += b.below;
		outer = std::max( outer, b.outer );
		inner = std::max( inner, b.inner );
	}
};

// Evaluate the actual rendered side, including midpoints and samples
// between the constraint probes. No correspondence assumption about
// the facing. Measure the full shell relative to the nearest triangle.
struct Report {
	Result part[6]{};
	Result total() const {
		Result all;
		for ( auto& r : part )
			all.merge( r );
		return all;
	}
	void merge( const Report& b ) {
		for ( unsigned i = 0; i < 6; ++i )
			part[i].merge( b.part[i] );
	}
	void print() const {
		constexpr const char* names[] = { "ridge", "tack", "piping", "stem", "sprig", "leaf" };
		for ( unsigned k = 0; k < 6; ++k ) {
			auto a = part[k];
			std::fprintf( stderr,
						  "Thread %s %u samples, %u high %u buried above 0.5 mm. Peaks %.4f / %.4f mm\n",
						  names[k], a.samples, a.above, a.below, a.outer, a.inner );
		}
	}
};
inline Report inspect( const Mesh& mesh, const auto& point, unsigned divisions = 6 ) {
	Report result;
	nellCouching::panels( mesh, [&]( nellCouching::Panel panel ) {
		if ( panel.onFoundation() )
			return; // independently measured in TrimChecks
		Mesh backing;
		backing.vertices.reserve( panel.cloth.size() );
		backing.indices.reserve( panel.cloth.size() );
		for ( auto id : panel.cloth ) {
			Vertex v{};
			v.p = simd_make_float4( point( id ), 1.f );
			backing.indices.push_back( unsigned( backing.vertices.size() ) );
			backing.vertices.push_back( v );
		}
		const tailoring::FacingBacking shell( backing, backing.indices );
		Mesh cord;
		std::optional<tailoring::FacingBacking> ridge;
		nellCouching::cords( panel, [&]( auto kind, auto sites, unsigned n, unsigned ) {
			if ( kind == nellCouching::Detail::Ridge ) {
				ridge.reset();
				cord.vertices.clear();
				cord.indices.clear();
				for ( auto id : sites ) {
					Vertex v{};
					v.p = simd_make_float4( point( id ), 1.f );
					cord.indices.push_back( unsigned( cord.vertices.size() ) );
					cord.vertices.push_back( v );
				}
				ridge.emplace( cord, cord.indices );
			}
			const auto steps = ( sites.size() + 12 ) / ( 6 * n ) - 1;
			for ( unsigned i = 0; i < steps; ++i ) {
				for ( unsigned s = i == 0 ? 0 : 1; s <= divisions; ++s ) {
					V3 ring[8], center{};
					for ( unsigned j = 0; j < n; ++j ) {
						const unsigned k = ( i * n + j ) * 6;
						V3 a = point( sites[k] ), b = point( sites[k + 5] );
						ring[j] = a + ( float( s ) / float( divisions ) ) * ( b - a );
						center += ring[j];
					}
					center /= float( n );
					const tailoring::ClosestLayer near( kind == nellCouching::Detail::Tack ? *ridge : shell,
														center, 1.5f, -1.f );
					if ( !near.found )
						throw std::invalid_argument( "Detached embroidery" );
					float low = 1000, high = -1000;
					for ( unsigned j = 0; j < n; ++j ) {
						const float d = 10.f * simd_dot( ring[j] - near.point, near.normal );
						low = std::min( low, d );
						high = std::max( high, d );
					}
					result.part[unsigned( kind )].add( low, high );
				}
			}
		} );
	} );
	return result;
}

// Unrelated three-sided thread on an inclined swatch. Neither the actor
// layout nor a 5-sided section may be assumed by the reusable projection.
inline void swatch() {
	namespace c = tailoring::couching;
	auto p = resources::Couching::Night.data;
	p.rise = .51f;
	p.ease = .09f;
	p.passes = 3;
	Mesh m;
	for ( auto q : { V3{ -2, -2, -.4f }, V3{ -2, 2, -.4f }, V3{ 2, 0, .4f } } ) {
		Vertex v{};
		v.p = simd_make_float4( q, 1.f );
		m.indices.push_back( unsigned( m.vertices.size() ) );
		m.vertices.push_back( v );
	}
	const tailoring::FacingBacking base( m, m.indices );
	c::Cord path( 4 );
	const auto axis = simd_normalize( V3{ -.2f, 0, 1 } );
	const auto side = simd_normalize( V3{ 1, 0, .2f } );
	for ( unsigned j = 0; j < 4; ++j ) {
		const V3 at = V3{ 0, .35f * j - .55f, 0 } + ( j % 2 ? .25f : -.09f ) * axis;
		path[j].push( at - .04f * axis );
		path[j].push( at + .02f * axis - .033f * side );
		path[j].push( at + .02f * axis + .033f * side );
	}
	c::seat( path, base, p );
	for ( const auto& r : path )
		if ( std::abs( simd_dot( r.station(), axis ) - .04f * p.rise ) > .0002f )
			throw std::invalid_argument( "Inconsistent seat on oblique cloth" );
	auto rejects = [&]( const auto& test ) {
		try {
			test();
		} catch ( const std::invalid_argument& ) {
			return;
		}
		throw std::runtime_error( "Invalid thread accepted" );
	};
	rejects( [&] {
		auto q = p;
		q.rise = 1.4f;
		c::validate( q );
	} );
	rejects( [&] {
		auto q = path;
		q[1].count = 2;
		c::seat( q, base, p );
	} );
	rejects( [&] {
		auto q = path;
		q[2].center += axis * 6.f;
		c::seat( q, base, p );
	} );
}
} // namespace orra::cordCheck
