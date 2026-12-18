#pragma once
#include "Game/Enemies/Applause.hpp"
#include <map>
#include <stdexcept>

namespace orra::applause {
namespace section {
// Import only. Follow existing triangle edges so the skin and both
// returned lips agree after folding, pressure, rotation and release.
using Ring = std::vector<uint32_t>;
inline Ring takeRing( std::map<uint32_t, uint32_t>& next ) {
	if ( next.size() < 12 || next.size() > 2048 )
		throw std::invalid_argument( "Incomplete Last Applause section" );
	Ring ring;
	ring.reserve( next.size() );
	auto v = next.begin()->first;
	do {
		auto edge = next.find( v );
		if ( edge == next.end() )
			throw std::invalid_argument( "Open Last Applause section" );
		ring.push_back( v );
		v = edge->second;
		next.erase( edge );
	} while ( v != ring.front() );
	if ( ring.size() < 12 )
		throw std::invalid_argument( "Incomplete Last Applause ring" );
	return ring;
}

inline void close( Mesh& m, const Ring& ring, int digit, bool loose ) {
	const auto first = uint32_t( m.vertices.size() );
	const auto count = uint32_t( ring.size() );
	const int n = digit / 5;
	const auto& ray = hand[n][digit % 5];
	const auto axis = simd_normalize( placed( n, ray.c ) - placed( n, ray.a ) );
	const auto tangent = simd_normalize( simd_cross( axis, simd_act( orient( suspension( n ) ), X ) ) );
	const auto across = simd_cross( axis, tangent );
	const auto face = loose ? -axis : axis;
	const float radius = ray.width * scale;
	V3 centre{};
	for ( auto index : ring )
		centre += m.vertices[index].p.xyz / float( count );
	const float phase = 1.37f * digit + ( loose ? .37f : 0.f );
	const V3 offset = radius * ( .102f * sinf( phase ) * tangent + .082f * cosf( phase ) * across );
	// Radius, signed height, linear pigment and tissue. Folded outer lip,
	// fibre bed, recessed pocket and an off-centre pair of condyles.
	struct Course {
		float width, level;
		V4 colour;
	};
	static constexpr Course layer[] = {
		{ .939f, .091f, { .326f, .122f, .102f, -.42f } },  { .801f, .028f, { .243f, .045f, .039f, -.81f } },
		{ .715f, -.096f, { .110f, .019f, .017f, -.94f } }, { .548f, -.172f, { .187f, .052f, .037f, -.76f } },
		{ .426f, -.124f, { .095f, .019f, .016f, -.95f } }, { .357f, .007f, { .397f, .267f, .179f, .88f } },
		{ .275f, .065f, { .415f, .291f, .197f, .96f } } };
	const auto last = first + count * ( 1 + uint32_t( std::size( layer ) ) );
	const V4 chart{ 1.5f, float( 200 + digit ), loose ? 355.f : 354.f, float( n + 1 ) };
	for ( auto index : ring ) {
		auto edge = m.vertices[index];
		edge.c.w = edge.uv.z;
		edge.uv.z = chart.z;
		m.vertices.push_back( edge );
	}
	// Three exposed extensor slips on the opposite forefinger have
	// their own irregular cross sections, much smaller than the bone.
	// Carry their original slide channel through each closed end.
	if ( m.vertices[ring.front()].p.w == 40.f ) {
		const auto tip = uint32_t( m.vertices.size() );
		const auto& edge = m.vertices[ring.front()];
		const float radiusCm = simd_distance( edge.p.xyz, centre );
		auto tint = edge.c;
		tint.xyz *= V3{ .86f, .60f, .57f };
		tint.w = 336.f;
		m.vertices.push_back( { simd_make_float4( centre + .26f * radiusCm * face, 40.f ),
								simd_make_float4( face, .354f ), tint, chart } );
		for ( uint32_t k = 0; k < count; ++k ) {
			const uint32_t a = first + k, b = first + ( k + 1 ) % count;
			m.indices.insert( m.indices.end(), { loose ? b : a, loose ? a : b, tip } );
		}
		return;
	}
	for ( const auto& l : layer ) {
		for ( auto index : ring ) {
			const auto delta = m.vertices[index].p.xyz - centre;
			const float t = atan2f( simd_dot( delta, across ), simd_dot( delta, tangent ) );
			const float wave = sinf( 3.f * t + phase ) + .57f * sinf( 7.f * t - phase );
			const float grain = sinf( 17.f * t + phase ) * cosf( 8.f * t - phase );
			const float lobe = cosf( 2.f * t - phase * .29f );
			const bool hard = l.colour.w > 0.f;
			const float height =
				hard ? ( loose ? -.128f : .042f ) + .071f * lobe : .048f * wave + .061f * grain;
			const float width = l.width * ( 1.f + ( hard ? .132f * lobe : .027f * wave ) );
			const auto place =
				centre + width * delta + ( 1.f - width ) * offset + radius * ( l.level + height ) * face;
			V4 tint = l.colour;
			tint.xyz *= 1.f + .12f * wave + .18f * grain;
			m.vertices.push_back(
				{ simd_make_float4( place, 39.f ), { 0.f, 0.f, 0.f, hard ? .43f : .265f }, tint, chart } );
		}
	}
	const V3 core = centre + offset - face * ( radius * ( loose ? .259f : .032f ) );
	m.vertices.push_back(
		{ simd_make_float4( core, 39.f ), { 0, 0, 0, .319f }, { .235f, .094f, .053f, -.51f }, chart } );
	auto triangle = [&]( uint32_t a, uint32_t b, uint32_t c ) {
		if ( loose )
			std::swap( a, b );
		m.indices.insert( m.indices.end(), { a, b, c } );
		const V3 p = m.vertices[a].p.xyz;
		const auto area = simd_cross( m.vertices[b].p.xyz - p, m.vertices[c].p.xyz - p );
		for ( auto i : { a, b, c } )
			if ( i >= first + count )
				m.vertices[i].n.xyz += area;
	};
	for ( uint32_t k = 0; k < count; ++k ) {
		const uint32_t next = ( k + 1 ) % count;
		for ( uint32_t j = first; j + count < last; j += count ) {
			triangle( j + k, j + next, j + count + k );
			triangle( j + next, j + count + next, j + count + k );
		}
		triangle( last - count + k, last - count + next, last );
	}
	for ( uint32_t k = first + count; k <= last; ++k ) {
		auto& normal = m.vertices[k].n;
		if ( !( simd_length_squared( normal.xyz ) > 1.e-14f ) )
			throw std::invalid_argument( "Degenerate Last Applause section" );
		normal.xyz = simd_normalize( normal.xyz );
	}
}
} // namespace section

// Call once on the draw mesh after appending the two hands. Leave
// the original contact skin unchanged. Indices before firstIndex belong
// to other surfaces. No anatomical geometry is built during a hit.
inline void appendSections( Mesh& m, size_t firstIndex = 0 ) {
	const size_t begin = m.vertices.size(), end = m.indices.size();
	if ( firstIndex > end || firstIndex % 3 || end % 3 || begin > UINT32_MAX - 500000 )
		throw std::invalid_argument( "Invalid hand section range" );
	std::array<std::map<uint32_t, uint32_t>, 10> next;
	std::map<uint32_t, uint32_t> slips;
	std::vector<size_t> move;
	for ( size_t i = firstIndex; i < end; i += 3 ) {
		const Vertex& a = m.vertices.at( m.indices[i] );
		const bool cord = a.p.w == 40.f && a.uv.z == 336.f;
		if ( ( a.p.w != 39.f && !cord ) || ( a.uv.w != 1.f && a.uv.w != 2.f ) )
			continue;
		if ( sectionCap( a.uv ) )
			throw std::invalid_argument( "Repeated hand sections" );
		const auto site = [&]( size_t j ) { return m.indices[i + j % 3]; };
		const auto weight = [&]( size_t j ) { return m.vertices.at( site( j ) ).uv.x; };
		const int separate =
			int( weight( 0 ) >= 1.5f ) + int( weight( 1 ) >= 1.5f ) + int( weight( 2 ) >= 1.5f );
		if ( separate == 0 || separate == 3 )
			continue;
		if ( !( a.uv.y >= 200.f && a.uv.y <= 209.f ) || ( cord && a.uv.y != 205.f ) )
			throw std::invalid_argument( "Unknown Last Applause section chart" );
		const int digit = int( a.uv.y ) - 200;
		auto& edges = cord ? slips : next[digit];
		for ( size_t j = 0; j < 3; ++j ) {
			const auto v = m.vertices[site( j )];
			if ( v.uv.y != float( 200 + digit ) || v.uv.w != 1 + digit / 5 || v.p.w != a.p.w ||
				 weight( j ) <= 1.f || ( cord ? v.uv.z != 336.f : v.uv.z >= 324.f ) )
				throw std::invalid_argument( "Mixed digit across Last Applause section" );
			if ( weight( j ) < 1.5f ) {
				move.push_back( i + j );
				if ( weight( j + 1 ) < 1.5f && !edges.emplace( site( j ), site( j + 1 ) ).second )
					throw std::invalid_argument( "Branch in Last Applause section" );
			}
		}
	}
	try {
		std::map<uint32_t, uint32_t> copy;
		const auto seal = [&]( int d, const section::Ring& ring ) {
			for ( const auto index : ring ) {
				auto v = m.vertices[index];
				v.uv.x = -v.uv.x;
				copy.emplace( index, uint32_t( m.vertices.size() ) );
				m.vertices.push_back( v );
			}
			for ( bool loose : { false, true } )
				section::close( m, ring, d, loose );
		};
		for ( int d = 0; d < 10; ++d ) {
			seal( d, section::takeRing( next[d] ) );
			if ( !next[d].empty() )
				throw std::invalid_argument( "Split Last Applause section" );
		}
		for ( int j = 0; j < 3; ++j )
			seal( 5, section::takeRing( slips ) );
		if ( !slips.empty() )
			throw std::invalid_argument( "Extra Last Applause extensor section" );
		for ( auto i : move )
			if ( !copy.contains( m.indices[i] ) )
				throw std::invalid_argument( "Unbound Last Applause skin edge" );
		for ( auto i : move )
			m.indices[i] = copy.at( m.indices[i] );
	} catch ( ... ) {
		m.vertices.resize( begin );
		m.indices.resize( end );
		throw;
	}
}
} // namespace orra::applause
