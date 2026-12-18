#pragma once
#include "Game/Characters/Garments/LayerFit.hpp"
#include "Resources/Generated/Couching.hpp"
#include <map>

namespace orra::tailoring::couching {
using Pattern = resources::Couching::Data;

// A closed radial section of thread. Translate every point together.
// Rounds, facets, cap splits and authored thickness all survive.
struct Ring {
	V3 center{}, shift{};
	std::array<V3, 8> points{};
	unsigned count = 0;
	void push( V3 p ) {
		if ( count == points.size() || !std::isfinite( simd_length_squared( p ) ) )
			throw std::invalid_argument( "Invalid cord ring" );
		points[count++] = p;
		center += ( p - center ) / float( count );
	}
	V3 station() const { return center + shift; }
};
using Cord = std::vector<Ring>;

inline void validate( const Pattern& p ) {
	if ( !( p.rise > 0 && p.rise < 1 && p.chordShare > 0 && p.chordShare <= .5f && p.ease > 0 &&
			p.ease < .15f && p.loopEase > 0 && p.loopEase < .15f && p.overlap >= 0 && p.overlap < .5f &&
			p.shoulder > 0 && p.shoulder <= 1 && p.guardMm >= 0 && p.guardMm <= 1 && p.reserveMm >= 0 &&
			p.reserveMm <= 1 && p.passes && p.passes <= 16 && p.settle && p.settle <= 32 && p.fitted &&
			p.fitted <= 24 ) )
		throw std::invalid_argument( "Invalid couching allowance" );
}
inline void validate( const Cord& c ) {
	if ( c.size() < 2 || c.front().count < 3 )
		throw std::invalid_argument( "Incomplete thread" );
	for ( size_t k = 0; k < c.size(); ++k ) {
		if ( c[k].count != c.front().count || ( k && simd_distance( c[k].center, c[k - 1].center ) < .001f ) )
			throw std::invalid_argument( "Collapsed thread" );
	}
}

// A sample between two sections of a cord. Radius is measured separately
// on both sides in the actual normal of the facing or folded edge.
struct Seat {
	V3 axis{};
	float height{}, top{}, bottom{};
	Seat( const FacingBacking& base, const Ring& a, const Ring& b, float t ) {
		const V3 p = a.station() + t * ( b.station() - a.station() );
		const ClosestLayer hit( base, p, .65f, -1.f );
		if ( !hit.found )
			throw std::invalid_argument( "Unbacked cord" );
		axis = hit.normal;
		height = simd_dot( p - hit.point, axis );
		for ( unsigned i = 0; i < a.count; ++i ) {
			const V3 u = a.points[i] - a.center, v = b.points[i] - b.center;
			const float w = simd_dot( u + t * ( v - u ), axis );
			top = std::max( top, w );
			bottom = std::max( bottom, -w );
		}
	}
	V3 seat( float rise ) const { return ( rise * bottom - height ) * axis; }
	V3 limit( const Pattern& p, float marginMm ) const {
		const float h =
			std::clamp( height, -p.overlap * top - .1f * marginMm, p.shoulder * bottom + .1f * marginMm );
		return ( h - height ) * axis;
	}
};

// Correct chord stretch without privileging either end. A turned trim
// ring has distinct end caps. Keep their authored relative registration.
inline void length( Cord& cord, float ease, bool loop, unsigned offset = 0 ) {
	auto join = [&]() {
		if ( loop )
			cord.front().shift = cord.back().shift = .5f * ( cord.front().shift + cord.back().shift );
	};
	for ( unsigned pass = 0; pass < 4; ++pass ) {
		join();
		for ( size_t v = 1; v < cord.size(); ++v ) {
			const auto i = ( pass + offset ) % 2 ? cord.size() - v : v;
			auto& a = cord[i - 1];
			auto& b = cord[i];
			const float rest = simd_distance( a.center, b.center );
			const V3 d = b.station() - a.station();
			const float h = simd_length( d );
			if ( !( h > .0001f ) )
				throw std::invalid_argument( "Collapsed cord chord" );
			const V3 change =
				.5f * ( 1.f - std::clamp( h, ( 1.f - ease ) * rest, ( 1.f + ease ) * rest ) / h ) * d;
			a.shift += change;
			b.shift -= change;
		}
	}
	join();
}

inline void seat( Cord& cord, const FacingBacking& support, const Pattern& p, bool loop = false ) {
	validate( p );
	validate( cord );
	for ( auto& r : cord )
		r.shift = Seat( support, r, r, 0.f ).seat( p.rise );
	for ( unsigned pass = 0; pass < p.passes; ++pass ) {
		for ( auto& r : cord )
			r.shift += .6f * Seat( support, r, r, 0.f ).seat( p.rise );
		for ( size_t i = 1; i < cord.size(); ++i ) {
			auto& a = cord[i - 1];
			auto& b = cord[i];
			const V3 q = p.chordShare * Seat( support, a, b, .5f ).seat( p.rise );
			a.shift += q;
			b.shift += q;
		}
		length( cord, loop ? p.loopEase : p.ease, false );
	}
}

// Along folded bands, inspect the interior of every chord. The nearest
// triangle can switch at the fold. Project only the unsupported interval.
inline void conform( Cord& cord, const FacingBacking& support, const Pattern& p, unsigned passes,
					 unsigned divisions, float marginMm, float ease ) {
	for ( unsigned it = 0; it < passes; ++it ) {
		for ( size_t i = 1; i < cord.size(); ++i ) {
			unsigned j = it % 2 ? cord.size() - i : i;
			auto& a = cord[j - 1];
			auto& b = cord[j];
			for ( unsigned z = 0; z <= divisions; ++z ) {
				float t = float( z ) / float( divisions );
				if ( it % 2 )
					t = 1.f - t;
				const auto q = Seat( support, a, b, t ).limit( p, marginMm );
				const V3 shift = .76f * q / ( 1.f - 2.f * t * ( 1.f - t ) );
				a.shift += ( 1.f - t ) * shift;
				b.shift += t * shift;
			}
		}
		length( cord, ease, true, it );
	}
}

// A cord straddling a crease can still bridge the cloth after the last
// length projection. Constrain clearance at the nearest *outer* edge of
// each section, sharing the guard equally between fit and live movement.
// A section which intersects or grazes the backing has zero correction.
inline void closeGaps( Cord& cord, Cord& formed, const FacingBacking& rest, const FacingBacking& fitted,
					   const Pattern& p ) {
	const float limit = .05f * p.guardMm; // half the allowance, mm to cm
	const auto align = [&] {
		for ( size_t i = 0; i < cord.size(); ++i )
			formed[i].shift = cord[i].shift;
	};
	const auto constrain = [&]( const Cord& shape, const FacingBacking& backing ) {
		constexpr unsigned divisions = 24; // thirds of each fitted interval
		bool moved = false;
		for ( size_t i = 1; i < cord.size(); ++i ) {
			for ( unsigned j = 0; j <= divisions; ++j ) {
				const float t = float( j ) / divisions;
				const Seat s( backing, shape[i - 1], shape[i], t );
				const float h = std::clamp( s.height, -s.top - limit, s.bottom + limit );
				if ( h == s.height )
					continue;
				const V3 q = .65f * ( h - s.height ) * s.axis / ( 1.f - 2.f * t * ( 1.f - t ) );
				cord[i - 1].shift += ( 1.f - t ) * q;
				cord[i].shift += t * q;
				formed[i - 1].shift = cord[i - 1].shift;
				formed[i].shift = cord[i].shift;
				moved = true;
			}
		}
		return moved;
	};
	align();
	for ( unsigned pass = 0; pass < p.fitted; ++pass ) {
		const bool onForm = constrain( formed, fitted );
		if ( !constrain( cord, rest ) && !onForm )
			break;
		length( cord, p.loopEase, true, pass );
		align();
	}
}

// Fit a single binding which can be worn with or without the animated
// shape. Do this once at import. Actual samples are never rewritten.
inline void loop( Cord& cord, Cord& formed, const FacingBacking& rest, const FacingBacking& fitted,
				  const Pattern& p ) {
	if ( cord.size() != formed.size() )
		throw std::invalid_argument( "Incompatible band" );
	validate( formed );
	seat( cord, rest, p, true );
	conform( cord, rest, p, p.settle, 4, 0, p.loopEase );
	for ( unsigned i = 0; i < p.fitted; ++i ) {
		for ( size_t k = 0; k < cord.size(); ++k )
			formed[k].shift = cord[k].shift;
		conform( formed, fitted, p, 1, 8, p.guardMm, p.loopEase + .12f );
		for ( size_t k = 0; k < cord.size(); ++k )
			cord[k].shift = formed[k].shift;
		conform( cord, rest, p, 1, 8, p.reserveMm, p.loopEase );
	}
	closeGaps( cord, formed, rest, fitted, p );
}
} // namespace orra::tailoring::couching

namespace orra::tailoring::couching {
using Corners = std::span<const uint32_t>;

// Read the ring order from the authored strip. The caps are verified on
// transfer, including UV splits. No reliance on runtime vertex ranges.
inline Cord rings( Corners span, unsigned n, const auto& point ) {
	if ( n < 3 || n > 8 || span.size() < ( 4 * n - 4 ) * 3 || ( span.size() + 12 ) % ( n * 6 ) )
		throw std::invalid_argument( "Invalid thread topology" );
	const size_t count = ( span.size() + 12 ) / ( n * 6 );
	Cord cord( count );
	for ( size_t i = 0; i < count; ++i ) {
		const size_t start = i + 1 == count ? ( i - 1 ) * 6 * n + 5 : i * 6 * n;
		for ( unsigned j = 0; j < n; ++j )
			cord[i].push( point( span[start + 6 * j] ) );
	}
	return cord;
}

inline void bind( Mesh& mesh, Corners span, const Cord& cord, std::vector<unsigned>& ids ) {
	struct Station {
		unsigned ring = 0;
		V3 before{}, after{};
	};
	struct Copy {
		unsigned site;
		Station* station;
	};
	auto xyz = []( V3 p ) { return std::array<float, 3>{ p.x, p.y, p.z }; };
	std::map<std::array<float, 3>, Station> points;
	for ( unsigned k = 0; k < cord.size(); ++k ) {
		const auto& ring = cord[k];
		if ( !( simd_length( ring.shift ) < .7f ) )
			throw std::invalid_argument( "Displaced thread" );
		for ( unsigned j = 0; j < ring.count; ++j ) {
			auto r = points.emplace( xyz( ring.points[j] ), Station{ k } );
			if ( !r.second && !simd_equal( cord[r.first->second.ring].shift, ring.shift ) )
				throw std::invalid_argument( "Shared thread point moved twice" );
		}
	}
	std::vector<Copy> copies;
	copies.reserve( span.size() );
	for ( size_t k = 0; k < span.size(); k += 3 ) {
		V3 a[3], b[3];
		Station* at[3];
		for ( unsigned j = 0; j < 3; ++j ) {
			a[j] = mesh.vertices[span[k + j]].p.xyz;
			auto it = points.find( xyz( a[j] ) );
			if ( it == points.end() )
				throw std::invalid_argument( "Unseated thread cap or side" );
			at[j] = &it->second;
			b[j] = a[j] + cord[at[j]->ring].shift;
		}
		const V3 from = simd_cross( a[1] - a[0], a[2] - a[0] );
		const V3 to = simd_cross( b[1] - b[0], b[2] - b[0] );
		if ( !( simd_dot( from, to ) > 0 ) )
			throw std::invalid_argument( "Reversed thread" );
		for ( unsigned j = 0; j < 3; ++j ) {
			at[j]->before += from;
			at[j]->after += to;
			copies.push_back( { span[k + j], at[j] } );
		}
	}
	std::sort( copies.begin(), copies.end(), []( auto a, auto b ) { return a.site < b.site; } );
	uint32_t prior = UINT32_MAX;
	for ( auto [site, at] : copies ) {
		if ( site == prior )
			continue;
		prior = site;
		const V3 a = simd_normalize( at->before ), b = simd_normalize( at->after );
		if ( !( simd_dot( a, b ) > 0 ) )
			throw std::invalid_argument( "Folded thread normal" );
		auto& v = mesh.vertices[site];
		v.p.xyz += cord[at->ring].shift;
		v.n.xyz = simd_act( simd_quaternion( a, b ), v.n.xyz );
		ids.push_back( site );
	}
}
} // namespace orra::tailoring::couching
