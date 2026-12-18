#pragma once
#include "Game/Physics/FractureStreet.hpp"
#include <array>
#include <initializer_list>
#include <stdexcept>

namespace orra::physics::marker {
// The fixed draw already issues 132 corners per opaque piece. Slot zero
// belongs to the existing renderer, including the two analytic glass panes.
inline constexpr unsigned stride = 132;
inline constexpr unsigned slots = 1 + fracture::pieceLimit * fracture::variants.size();
struct Corner {
	V4 p, n, tint;
};
static_assert( sizeof( Corner ) == 48 && slots == 25 );
struct Table {
	std::array<Corner, slots * stride> corners{};
	std::array<unsigned, slots> count{};
};
inline constexpr auto members = [] {
	std::array<const fracture::Member*, slots> result{};
	for ( const auto& part : resources::BreakablePart::all ) {
		const auto& d = part.data;
		const auto* assembly = resources::Breakable::find( d.assembly );
		if ( !assembly || d.ordinal >= assembly->data.memberCount )
			throw std::invalid_argument( "Invalid marker ordinal" );
		const unsigned index = 1 + assembly->data.variant * fracture::pieceLimit + d.ordinal;
		if ( index >= slots || result[index] )
			throw std::invalid_argument( "Duplicate marker slot" );
		result[index] = &part;
	}
	return result;
}();

inline constexpr unsigned slot( unsigned variant, unsigned ordinal ) {
	if ( variant >= fracture::variants.size() || ordinal >= fracture::pieceLimit )
		return 0;
	const unsigned index = 1 + variant * fracture::pieceLimit + ordinal;
	const auto* member = members[index];
	return member && member->data.substance != resources::Matter::Glass.uuid ? index : 0;
}
inline unsigned slot( uint64_t id ) {
	// The permanent fracture address follows a detached body after streaming.
	// Never reselect a pattern from its current tile or its pose.
	if ( id >> 60 != 4 )
		return 0;
	const uint64_t address = ( id & ( ( 1ull << 60 ) - 1 ) ) >> 4;
	if ( address >= fracture::Street::addresses )
		return 0;
	return slot( fracture::Street::place( unsigned( address ) ).pattern, unsigned( id & 15 ) );
}

namespace carving {
// Rows are heights above the lower joint and fractions of the member's
// half widths. Colour is a linear multiplier on the original substance.
struct Row {
	float height, x, y;
	V3 colour;
};
using Loop = std::array<V3, 4>;
inline constexpr V3 mud{ .35f, .39f, .34f }, ash{ .82f, .8f, .76f }, cut{ 1.35f, 1.36f, 1.32f };
inline constexpr V3 stain{ .48f, .38f, .32f }, shellac{ 1.12f, .89f, .68f }, gold{ 2.85f, 3.87f, 3.43f };
inline constexpr V3 bole{ .64f, .21f, .21f }, bottle{ .27f, 1.25f, 2.17f };
inline constexpr V3 scale{ .18f, .22f, .21f }, oxide{ .69f, .31f, .15f }, iron{ .91f, .91f, .88f };
inline constexpr V3 milk{ 1.21f, 1.19f, 1.16f }, cobalt{ .033f, .124f, .31f }, ochre{ 1.14f, .62f, .19f };

struct Tool {
	Corner* begin;
	unsigned& size;
	V3 h;
	void triangle( V3 a, V3 b, V3 c, V3 tint ) {
		if ( size + 3 > stride )
			throw std::length_error( "Marker member exceeds draw stride" );
		const V3 n = simd_cross( b - a, c - a );
		if ( !( simd_length_squared( n ) > 1.e-8f ) )
			throw std::logic_error( "Collapsed marker face" );
		const V4 normal = simd_make_float4( simd_normalize( n ), 0 );
		for ( auto point : { a, b, c } )
			begin[size++] = { simd_make_float4( point, 1 ), normal, simd_make_float4( tint, 1 ) };
	}
	void quad( const Loop& v, V3 tint ) {
		triangle( v[0], v[1], v[2], tint );
		triangle( v[2], v[3], v[0], tint );
	}
	// An integral diamond boss on the newel and on both sides of the tablet.
	// Corners run around the face. Tips stop short of the surrounding frame.
	void seal( const Loop& v, V3 shift, bool fired ) {
		const V3 centre = .25f * ( v[0] + v[1] + v[2] + v[3] );
		Loop tips{}, heart{};
		for ( unsigned i = 0; i < 4; ++i ) {
			const V3 ray = .5f * ( v[i] + v[( i + 1 ) % 4] ) - centre;
			tips[i] = centre + shift + .89f * ray;
			heart[i] = centre + .67f * ray;
		}
		for ( unsigned i = 0; i < 4; ++i ) {
			const unsigned j = ( i + 1 ) % 4;
			triangle( v[i], v[j], tips[i], fired ? cobalt : bole );
			triangle( v[j], tips[j], tips[i], fired ? milk : bottle );
			if ( fired )
				quad( { tips[i], tips[j], heart[j], heart[i] }, i % 2 ? ochre : .7f * ochre );
		}
		const auto& face = fired ? heart : tips;
		triangle( face[0], face[1], face[2], fired ? cobalt : gold );
		triangle( face[2], face[3], face[0], fired ? .51f * cobalt : .71f * gold );
	}
	void enamel() {
		// The rim is proud of the blue recess. The smaller central lozenge
		// returns to the rim plane. No overlay or open reverse face.
		Loop front{ V3{ -h.x, -h.y, -h.z }, V3{ h.x, -h.y, -h.z }, V3{ h.x, -h.y, h.z },
					V3{ -h.x, -h.y, h.z } };
		Loop back{};
		for ( unsigned i = 0; i < 4; ++i ) {
			back[3 - i] = front[i];
			back[3 - i].y = h.y;
		}
		seal( front, V3{ 0, .23f * h.y, 0 }, true );
		seal( back, V3{ 0, -.23f * h.y, 0 }, true );
		for ( unsigned i = 0; i < 4; ++i ) {
			const unsigned j = ( i + 1 ) % 4;
			quad( { front[j], front[i], back[3 - i], back[3 - j] }, i == 0 ? .41f * milk : .79f * milk );
		}
	}
	void turn( std::initializer_list<Row> profile, unsigned sides = 4, bool carved = false ) {
		// Hard arrises give the hipped cap, clipped stone and forged bud
		// separate planes under a moving light. Emit each closed shell once.
		constexpr V2 square[]{ { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
		constexpr V2 hex[]{ { -.56f, -1 }, { .56f, -1 }, { 1, 0 }, { .56f, 1 }, { -.56f, 1 }, { -1, 0 } };
		constexpr V2 clip[]{ { -.85f, -1 }, { .85f, -1 }, { 1, -.77f }, { 1, .77f },
							 { .85f, 1 },	{ -.85f, 1 }, { -1, .77f }, { -1, -.77f } };
		const V2* section = sides == 8 ? clip : sides == 6 ? hex : square;
		if ( ( sides != 4 && sides != 6 && sides != 8 ) || profile.size() < 2 || profile.begin()->height != 0 ||
			 ( profile.end() - 1 )->height != 1 )
			throw std::invalid_argument( "Invalid marker profile" );
		std::array<V3, 8> last{}, next{};
		float previous = -1;
		unsigned band = 0;
		for ( const auto& row : profile ) {
			if ( !( row.height > previous && row.x > 0 && row.x <= 1 && row.y > 0 && row.y <= 1 ) )
				throw std::invalid_argument( "Marker outside member" );
			for ( unsigned i = 0; i < sides; ++i )
				next[i] = h * V3{ section[i].x * row.x, section[i].y * row.y, 2 * row.height - 1 };
			if ( !band ) {
				for ( unsigned i = 1; i + 1 < sides; ++i )
					triangle( next[0], next[i + 1], next[i], row.colour * .56f );
			} else {
				for ( unsigned i = 0; i < sides; ++i ) {
					const unsigned j = ( i + 1 ) % sides;
					const Loop panel{ last[i], last[j], next[j], next[i] };
					if ( carved && band == 2 && ( i == 0 || i == 2 ) )
						seal( panel, V3{ 0, ( i == 0 ? -.16f : .16f ) * h.y, 0 }, false );
					else
						quad( panel, row.colour * ( i % 2 ? .89f : 1.f ) );
				}
			}
			if ( row.height == 1 )
				for ( unsigned i = 1; i + 1 < sides; ++i )
					triangle( next[0], next[i], next[i + 1], row.colour );
			last = next;
			previous = row.height;
			++band;
		}
	}
};

inline void cutPart( Tool tool, const fracture::Member& part ) {
	using namespace resources::BreakablePart;
	const auto id = part.uuid;
	if ( id == GlassMarkerLimestone0.uuid || id == PorcelainMarkerLimestone0.uuid )
		tool.turn( { { 0, 1, 1, mud }, { .55f, 1, 1, mud }, { 1, .91f, .88f, cut } }, 8 );
	else if ( id == GlassMarkerLimestone1.uuid || id == GlassMarkerLimestone2.uuid )
		tool.turn( { { 0, 1, .86f, mud },
					 { .15f, 1, 1, mud },
					 { 1, 1, .92f, id == GlassMarkerLimestone1.uuid ? ash : .84f * ash } } );
	else if ( id == GlassMarkerLimestone3.uuid || id == PorcelainMarkerLimestone1.uuid )
		tool.turn(
			{ { 0, 1, 1, ash }, { .28f, 1, 1, ash }, { .79f, .83f, .84f, cut }, { 1, .83f, .84f, mud } } );
	else if ( id == GlassMarkerWood4.uuid )
		tool.turn( { { 0, 1, 1, stain },
					 { .19f, .78f, .79f, gold },
					 { .83f, .78f, .79f, bole },
					 { 1, 1, 1, shellac } },
				   4, true );
	else if ( id == GlassMarkerWood5.uuid )
		tool.turn( { { 0, .68f, .59f, stain },
					 { .39f, .95f, .79f, bole },
					 { .52f, .95f, .79f, gold },
					 { .77f, 1, 1, shellac },
					 { 1, .99f, .87f, bottle } } );
	else if ( id == GlassMarkerWood8.uuid )
		tool.turn( { { 0, .99f, .83f, bole },
					 { .27f, 1, 1, stain },
					 { .51f, 1, 1, gold },
					 { .83f, .62f, .74f, bottle },
					 { 1, .24f, .51f, shellac } } );
	else if ( id == GlassMarkerWood10.uuid || id == GlassMarkerWood11.uuid )
		tool.turn( { { 0, 1, 1, bole },
					 { .16f, .85f, .67f, gold },
					 { .79f, .85f, .67f, bottle },
					 { 1, 1, 1, shellac } } );
	else if ( id == GlassMarkerIron9.uuid || id == PorcelainMarkerIron10.uuid )
		tool.turn( { { 0, .73f, .73f, scale },
					 { .17f, .61f, .61f, oxide },
					 { .56f, 1, 1, scale },
					 { 1, .13f, .13f, iron } },
				   6 );
	else if ( id == PorcelainMarkerWood2.uuid || id == PorcelainMarkerWood3.uuid )
		tool.turn( { { 0, 1, 1, stain },
					 { .12f, 1, 1, stain },
					 { .16f, .75f, .7f, gold },
					 { .87f, .75f, .7f, bottle },
					 { 1, 1, 1, shellac } } );
	else if ( id == PorcelainMarkerIron4.uuid )
		tool.turn( { { 0, .93f, .69f, scale },
					 { .42f, 1, 1, oxide },
					 { .69f, 1, 1, iron },
					 { 1, .98f, .82f, scale } } );
	else if ( id == PorcelainMarkerWood5.uuid || id == PorcelainMarkerWood6.uuid )
		tool.turn( { { 0, 1, 1, bole }, { .82f, 1, .69f, bole }, { 1, 1, 1, gold } } );
	else if ( id == PorcelainMarkerChip7.uuid )
		tool.enamel();
	else if ( id == PorcelainMarkerWood8.uuid )
		tool.turn( { { 0, .93f, .77f, bole },
					 { .45f, 1, 1, bole },
					 { .64f, 1, 1, gold },
					 { 1, .86f, .83f, bottle } } );
	else if ( id == PorcelainMarkerLimestone9.uuid )
		tool.turn( { { 0, 1, 1, ash }, { .19f, 1, 1, mud }, { 1, .39f, .69f, cut } } );
	else
		throw std::invalid_argument( "Missing authored marker member" );
}
} // namespace carving

inline const Table& table() {
	static const Table data = [] {
		Table result{};
		for ( unsigned index = 1; index < slots; ++index ) {
			const auto* member = members[index];
			if ( !member || member->data.substance == resources::Matter::Glass.uuid )
				continue;
			auto* base = result.corners.data() + index * stride;
			auto& count = result.count[index];
			carving::cutPart( { base, count, .5f * member->data.sizeCm }, *member );
			if ( !count || count % 3 )
				throw std::logic_error( "Incomplete marker" );
			// Keep even unused vertices finite during the fixed-stride draw.
			for ( unsigned i = count; i < stride; ++i )
				base[i] = base[count - 1];
		}
		return result;
	}();
	return data;
}
} // namespace orra::physics::marker
