#pragma once
#include "Couching.hpp"
#include "TrimTies.hpp"

namespace orra::tailoring::couching {

// Reduce an import-only search to blocks around one cord. Keep the
// original triangle order for exact ties at a fold or panel edge.
inline std::vector<unsigned> patch( const Cord& cord, const FacingBacking& shell ) {
	V3 low = cord.front().center, high = low;
	for ( auto& q : cord ) {
		low = simd_min( low, q.center );
		high = simd_max( high, q.center );
	}
	// 7 mm overtravel guard in bind and 6.5 mm query reach.
	low -= 1.4f;
	high += 1.4f;
	std::vector<unsigned> support;
	for ( size_t k = 0; k < shell.blocks.size(); ++k ) {
		const auto& box = shell.blocks[k];
		if ( simd_any( box.lo > high ) || simd_any( box.hi < low ) )
			continue;
		auto off = FacingBacking::blockSize * k;
		auto cut =
			shell.corners.subspan( off, std::min( FacingBacking::blockSize, shell.corners.size() - off ) );
		support.insert( support.end(), cut.begin(), cut.end() );
	}
	return support;
}

inline void stabilize( Cord& path, bool loop ) {
	// Keep local facing of every side. On a sharply turning stitch
	// the inner chord is much shorter than the centreline. Limit the
	// change along its initial normal before that ribbon can invert.
	for ( unsigned pass = 0; pass < 6; pass++ ) {
		bool changed = false;
		if ( loop )
			path.front().shift = path.back().shift = .5f * ( path.front().shift + path.back().shift );
		for ( unsigned it = 1; it < path.size(); ++it ) {
			unsigned i = pass % 2 ? path.size() - it : it;
			auto& a = path[i - 1];
			auto& b = path[i];
			auto limit = [&]( V3 span, V3 tangent ) {
				const V3 n = simd_cross( tangent, span );
				const V3 g = simd_cross( n, tangent );
				const float sq = simd_length_squared( n );
				float along = simd_dot( g, b.shift - a.shift );
				if ( along < -.55f * sq ) {
					auto move = ( .55f * sq + along ) / simd_length_squared( g ) * .5f * g;
					a.shift += move;
					b.shift -= move;
					changed = true;
				}
			};
			for ( unsigned k = 0; k < a.count; ++k ) {
				auto j = ( k + 1 ) % a.count;
				auto x = b.points[k] - a.points[k], y = b.points[j] - a.points[j];
				limit( x, a.points[k] - a.points[j] );
				limit( y, a.points[k] - a.points[j] );
				limit( x, b.points[k] - b.points[j] );
				limit( y, b.points[k] - b.points[j] );
			}
		}
		if ( !changed )
			break;
	}
	if ( loop )
		path.front().shift = path.back().shift = .5f * ( path.front().shift + path.back().shift );
}
inline void squeeze( Cord& path, const FacingBacking& shell, const Pattern& p, bool loop,
					 float exposed = -1.f ) {
	const auto minimum = [&]( const Seat& s, float margin ) {
		return exposed < 0.f ? -s.top - margin : std::min( .1f * exposed - s.top, s.bottom + margin );
	};
	auto use = [&]( Ring& a, Ring& b, float t ) {
		Seat seat( shell, a, b, t );
		const float margin = .05f * p.guardMm;
		float goal = std::clamp( seat.height, minimum( seat, margin ), seat.bottom + margin );
		if ( goal == seat.height )
			return false;
		V3 d = ( goal - seat.height ) * seat.axis * .75f / ( 1.f - 2.f * t * ( 1.f - t ) );
		a.shift += d * ( 1 - t );
		b.shift += d * t;
		return true;
	};
	for ( unsigned pass = 0; pass < p.settle + p.fitted; ++pass ) {
		bool changed = false;
		for ( unsigned it = 1; it < path.size(); ++it ) {
			unsigned i = pass % 2 ? path.size() - it : it;
			for ( unsigned k = 0; k < 7; ++k )
				changed |= use( path[i - 1], path[i], ( pass % 2 ? 6 - k : k ) / 6.f );
		}
		if ( !changed )
			break;
		for ( auto& q : path )
			if ( float m = simd_length( q.shift ); m > .4f )
				q.shift *= .4f / m;
		length( path, loop ? p.loopEase : p.ease, loop, pass );
		stabilize( path, loop );
	}
	// Finish on the stations themselves. A straight span can bridge
	// a sharp crease, but neither end of it may float or disappear.
	for ( unsigned j = 0; j < p.fitted; ++j ) {
		bool refined = false;
		for ( auto& r : path ) {
			const Seat seat( shell, r, r, 0.f );
			const float margin = .05f * p.guardMm;
			const float h = std::clamp( seat.height, minimum( seat, margin ), seat.bottom + margin );
			if ( h == seat.height )
				continue;
			r.shift += ( h - seat.height ) * seat.axis;
			refined = true;
		}
		if ( !refined )
			break;
		length( path, loop ? p.loopEase : p.ease, loop, j );
		stabilize( path, loop );
	}
	for ( unsigned j = 0; j < 6; ++j ) {
		length( path, loop ? p.loopEase : p.ease, loop, j );
		stabilize( path, loop );
	}
}

inline void stitch( Cord& path, const FacingBacking& shell, const Pattern& p, bool closed, bool freeEnd,
					float exposed = -1.f ) {
	validate( p );
	validate( path );
	if ( freeEnd ) {
		// Anchor only the mouth of the fray. Preserve all the swept
		// points, their original taper and the entire free length.
		const auto& root = path.front();
		const V3 shift = Seat( shell, root, root, 0 ).seat( p.rise );
		for ( auto& ring : path )
			ring.shift = shift;
		return;
	}
	seat( path, shell, p, closed );
	stabilize( path, closed );
	squeeze( path, shell, p, closed, exposed );
}

// Four real positions define a point that moves with this station.
// Even on a five-sided tape the same points are read in the shader.
// Fit that exact point on the panel, retaining the complete section.
inline void anchorGroup( TrimTies& out, const FacingBacking& shell, std::span<const unsigned> group, V3 p,
						 StitchProfile profile = LaidThread ) {
	if ( group.size() < 4 || group.size() > 65535 )
		throw std::invalid_argument( "Incomplete trim root" );
	const auto at = [&]( unsigned id ) -> V3 { return shell.mesh.vertices.at( id ).p.xyz; };
	const ClosestLayer hit( shell, p, .65f, -1.f );
	if ( !hit.found )
		throw std::invalid_argument( "Lost trim support" );
	const auto tri = shell.corners.subspan( hit.corner, 3 );
	const V3 a = at( tri[0] ), u = at( tri[1] ) - a, v = at( tri[2] ) - a;
	const V3 n = simd_cross( u, v );
	const float size = simd_length_squared( n );
	if ( !( size > 0.f ) )
		throw std::invalid_argument( "Collapsed trim support" );
	const float s = simd_dot( simd_cross( p - a, v ), n ) / size;
	const float t = simd_dot( simd_cross( u, p - a ), n ) / size;
	out.rows.push_back( { unsigned( out.copies.size() ), static_cast<unsigned short>( group.size() ), profile,
						  tri[0], tri[1], tri[2], s, t, simd_dot( p - a, simd_normalize( n ) ) } );
	out.copies.insert( out.copies.end(), group.begin(), group.end() );
}
inline void anchor( TrimTies& out, const FacingBacking& shell, Corners strip, bool freeEnd, unsigned sides = 4,
					StitchProfile profile = LaidThread ) {
	const auto at = [&]( unsigned id ) -> V3 { return shell.mesh.vertices.at( id ).p.xyz; };
	const auto path = rings( strip, sides, at );
	using Key = std::array<float, 3>;
	const auto key = []( V3 v ) { return Key{ v.x, v.y, v.z }; };
	std::map<Key, unsigned> index;
	const size_t stations = freeEnd ? 1 : path.size();
	std::vector<std::vector<unsigned>> copies( stations );
	for ( unsigned i = 0; i < path.size(); ++i ) {
		unsigned station = freeEnd ? 0 : i;
		for ( unsigned k = 0; k < sides; ++k ) {
			auto [it, inserted] = index.emplace( key( path[i].points[k] ), station );
			if ( !inserted && station != it->second )
				throw std::invalid_argument( "Welded station mismatch" );
		}
		if ( i >= stations )
			continue;
		size_t start = i + 1 == path.size() ? ( i - 1 ) * 6 * sides + 5 : i * 6 * sides;
		for ( unsigned k = 0; k < sides; ++k )
			copies[i].push_back( strip[start + 6 * k] );
	}
	for ( auto id : strip ) {
		auto& group = copies[index.at( key( at( id ) ) )];
		if ( std::find( group.begin(), group.end(), id ) == group.end() )
			group.push_back( id );
	}
	for ( unsigned i = 0; i < stations; ++i ) {
		const auto& g = copies[i];
		const auto p =
			sides == 4 ? path[i].center : .25f * ( at( g[0] ) + at( g[1] ) + at( g[2] ) + at( g[3] ) );
		anchorGroup( out, shell, g, p, profile );
	}
}
} // namespace orra::tailoring::couching
