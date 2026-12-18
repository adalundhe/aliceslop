#include "Game/City/City.hpp"
#include "Game/Characters/Garments/Fittings.hpp"
#include "Game/City/WorldAddress.hpp"
#include "Game/Environment/Bench.hpp"
#include "Game/Environment/LocalSections.hpp"
#include "Game/City/Wharf.hpp"
#include "Game/City/Berth.hpp"
#include "Game/Environment/StormRelief.hpp"
#include "Game/City/WorldVariation.hpp"
#include "Game/City/Rhizome.hpp"
#include "Game/City/Wash.hpp"
#include "Game/City/Joiner.h"
#include "Game/City/TideMark.h"
#include "Game/City/Backwater.hpp"
#include "Game/City/StreetIron.hpp"
#include "Game/Environment/GasPlant.hpp"
#include "Game/Lighting/Fixture.h"
#include "Game/Lighting/LightRoles.hpp"
#include "Game/Lighting/Casement.h"
#include "Game/City/Yew.hpp"
#include "Game/City/Sward.hpp"
#include "Resources/Generated/Monument.hpp"
#include "Resources/Generated/Roof.hpp"
#include "Resources/Generated/Quarry.hpp"
#include "Resources/Generated/Cabinet.hpp"
#include "Resources/Generated/Came.hpp"
#include "Resources/Generated/Factors.hpp"
#include "Resources/Generated/Lighter.hpp"
#include "Resources/Generated/OpticalMedia.hpp"
#include "Resources/Generated/Awning.hpp"
#include "Resources/Generated/ChoirAccess.hpp"
#include "Game/Runtime/Shared.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include "Engine/Core/Jobs.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <fstream>
#include <stdexcept>
#include <unordered_map>

// Saint Orra. Each parcel is anchored to the southwest street crossing.
// Coordinates are centimetres throughout, including underground galleries.
// The three walkable levels can occupy the same XY location.
namespace orra {
namespace {
constexpr float pi = 3.141592654f, span = City::block;
constexpr float xLimit = City::width * .5f, yLimit = City::depth * .5f;
constexpr int tread = 32, rise = City::stairRiseCm;
constexpr float runoff = .1f, basinDepth = 200.f;
constexpr float sewer = -32 * rise, lower = 2 * sewer, loft = 24 * rise;
// Top of the choir music press, with a full-height door behind it.
struct ChoirCase {
	float front = 2900, back = 3120, top = 202, start = 1880, end = 2350, ladder = 2720;
	bool contains( V2 p ) const { return p.x >= front && p.x < back && p.y >= start && p.y <= end; }
};
constexpr ChoirCase choirCase;
constexpr const auto& choirHardware = resources::ChoirAccess::OrganCase.data;
static_assert( choirHardware.ladderRungs >= 5 && loft / choirHardware.ladderRungs >= 24 &&
				   loft / choirHardware.ladderRungs <= 34 && choirHardware.ladderStandOffCm >= 10 &&
				   choirHardware.ladderStandOffCm <= 25 && choirHardware.ladderPostOffsetCm >= 33 &&
				   choirHardware.ladderPostOffsetCm <= 60,
			   "Invalid choir service ladder" );
static_assert( choirHardware.kickProjectionCm > 0 && choirHardware.kickProjectionCm <= 9 &&
				   choirHardware.upperRailDropCm >= 110 && choirHardware.upperRailDropCm <= 140 &&
				   choirHardware.lowerRailDropCm >= choirHardware.upperRailDropCm + 10 &&
				   choirHardware.lowerRailDropCm <= 164,
			   "Invalid choir kick rail geometry" );
struct Stair {
	V3 start;
	bool alongX;
	int count;
	bool up;

	float distance( V2 p ) const { return alongX ? p.x - start.x : p.y - start.y; }
	bool contains( V2 p ) const {
		float side = alongX ? p.y - start.y : p.x - start.x;
		return distance( p ) >= 0 && distance( p ) < count * tread && side >= -160 &&
			   ( side < 160 || ( up && side == 160 ) );
	}
	// Extend the first and last landings to identify the approach level.
	float height( V2 p ) const {
		float step = std::clamp( std::floor( distance( p ) / tread ) + 1.f, 0.f, float( count ) );
		return start.z + step * ( up ? rise : -rise );
	}
};
const Stair streetSteps{ { 500, 720, 0 }, true, 32, false };
const Stair sewerSteps{ { 2300, 880, sewer }, false, 32, false };
const Stair gallerySteps{ { 1560, 3370, 0 }, true, 24, true };

enum Material { District = 40, Paving, Brick, Stone, Metal, Glass, Slate, Wood, Water, Marquetry };
const V3 ash = { .166f, .153f, .145f }, soot = { .05f, .049f, .054f }, limestone = { .31f, .265f, .225f },
		 iron = { .048f, .057f, .061f }, copper = { .31f, .138f, .05f }, zinc = { .052f, .111f, .096f },
		 oak = { .124f, .062f, .038f }, gold = { .93f, .442f, .114f }, teal = { .058f, .24f, .279f },
		 slate = { .061f, .073f, .092f };

uint32_t hash( int x, int y ) {
	uint32_t t = 0x9e3779b9u * uint32_t( x ) ^ 0x85ebca77u * uint32_t( y ) ^ City::source.data.seed;
	t = ( t ^ ( t >> 16 ) ) * 0x7feb352du;
	t = ( t ^ ( t >> 15 ) ) * 0x846ca68bu;
	return t ^ ( t >> 16 );
}
bool terraceTower( uint32_t seed ) {
	return seed % 7 < 2;
}
int region( int x, int y ) {
	if ( x >= -1 && x <= 1 && y >= -1 && y <= 0 )
		return 0;
	if ( x < 0 )
		return y >= 0 ? 3 : 4;
	if ( x >= 2 && std::abs( y ) <= 2 && ( x > 2 || y == 0 ) )
		return 1;
	return y >= 1 ? 2 : y < 0 ? 5 : 1;
}
// These are district coordinates, not actor offsets. The encounter is at
// the crossing and the landmark occupies its northeast block. Each of the
// five also has a stair-accessible gallery west across the street.
constexpr int landmarkAt( int x, int y ) {
	if ( x == -150 && y == 110 )
		return 3; // Vale
	if ( x == 150 && y == 110 )
		return 2; // Bell
	if ( x == -150 && y == -110 )
		return 4; // Hearse
	if ( x == 150 && y == -110 )
		return 5; // Vesper
	if ( x == 110 && y == -60 )
		return 6; // Bell Provost
	return 0;
}
bool ordinaryFrontage( int x, int y ) {
	return !( ( x == -1 && ( y == -1 || y == 0 ) ) || ( x == 0 && y == -1 ) );
}
bool tidal( int x, int y ) {
	return region( x, y ) == 1 && ( y == 0 || ( hash( x, y ) & 3 ) == 0 );
}
bool hasChoir( int x, int y ) {
	return ( x == 0 && y == 0 ) || landmarkAt( x, y ) == 3 || landmarkAt( x + 1, y ) != 0 ||
		   ( std::abs( x ) + std::abs( y ) > 3 && !tidal( x, y ) && !landmarkAt( x, y ) &&
			 hash( x, y ) % City::source.data.chapelPeriod == 0 );
}
Vertex vertex( V3 p, V3 n, V3 c, int mat, float emission = 0 ) {
	float rough = mat == Glass		? .23f
				  : mat == Metal	? .34f
				  : mat == Water	? .16f
				  : mat == Slate	? .5f
				  : mat == Paving	? .64f
				  : mat == District ? .58f
									: .76f;
	// World projection keeps adjoining pieces on the same masonry courses.
	V2 st = std::abs( n.z ) > .65f ? p.xy : std::abs( n.x ) > .65f ? p.yz : p.xz;
	return { { p.x, p.y, p.z, float( mat ) },
			 { n.x, n.y, n.z, rough },
			 { c.x, c.y, c.z, emission },
			 { .01f * st.x, .01f * st.y, 0, 0 } };
}

// Read the evaluated, AO-baked pieces from Art/district.blend once. ORR1
// reverses Blender's Y axis, leaving triangle order opposite the normals.
struct Sample {
	float x, y, z, nx, ny, nz, r, g, b, lit;
	bool operator==( const Sample& ) const = default;
};
static_assert( sizeof( Sample ) == 40 );
struct Key {
	size_t operator()( const Sample& s ) const {
		return std::hash<float>{}( s.x ) * 6991u + std::hash<float>{}( s.y ) * 79u + std::hash<float>{}( s.z );
	}
};
using Kit = std::unordered_map<std::string, Mesh>;
// The exporter writes linear colours multiplied by a scalar ambient term.
// Identify only exact palette directions and preserve the full baked tint.
int surface( V3 colour ) {
	struct Finish {
		unsigned hex;
		int id;
	};
	static constexpr Finish source[] = {
		{ 0x373D49, Slate }, { 0x4A5059, Slate }, { 0x252A30, Metal }, { 0x354657, Metal }, { 0x869095, Metal },
		{ 0x16212A, Glass }, { 0x3B535D, Glass }, { 0x58727B, Glass }, { 0x72989D, Glass }, { 0x696563, Stone },
		{ 0x464442, Stone }, { 0x938677, Stone }, { 0x79756F, Stone }, { 0x6A4543, Brick }, { 0x885950, Brick },
		{ 0x573B3D, Brick }, { 0x9C6553, Brick }, { 0x462C2B, Brick }, { 0x604234, Wood },	{ 0x976747, Wood },
		{ 0xBC9673, Wood },	 { 0x432B28, Wood },  { 0x362029, Wood },  { 0x251D21, Wood },	{ 0x9F6146, Metal },
		{ 0x417269, Metal }, { 0x2F514D, Metal }, { 0xDAA251, Metal }, { 0xF9D881, Metal }, { 0xB57935, Metal },
		{ 0x755031, Metal } };
	struct Paint {
		V3 rgb;
		float inv;
		int id;
	};
	static const auto palette = []() {
		std::vector<Paint> result;
		auto decode = []( unsigned v ) {
			float a = ( v & 255u ) / 255.f;
			return a < .04045f ? a / 12.92f : powf( ( a + .055f ) / 1.055f, 2.4f );
		};
		for ( auto f : source ) {
			V3 rgb = { decode( f.hex >> 16 ), decode( f.hex >> 8 ), decode( f.hex ) };
			result.push_back( Paint{ rgb, 1.f / simd_length_squared( rgb ), f.id } );
		}
		return result;
	}();
	for ( auto& f : palette ) {
		float k = simd_dot( f.rgb, colour ) * f.inv;
		if ( k > .28f && k < 1.05f && simd_length_squared( colour - f.rgb * k ) < 1.e-10f )
			return f.id;
	}
	return District;
}
Kit readKit() {
	std::ifstream input( "AliceSlop/Content/Orra/district.orra", std::ios::binary );
	auto require = []( bool test, const char* why ) {
		if ( !test )
			throw std::runtime_error( std::string( "district.orra: " ) + why );
	};
	require( input.good(), "missing. Launch from the Saint Orra project root" );
	auto read = [&]( void* out, size_t bytes ) {
		require( bool( input.read( static_cast<char*>( out ), bytes ) ), "truncated asset" );
	};
	char magic[4];
	uint32_t entries;
	read( magic, 4 );
	read( &entries, 4 );
	require( !memcmp( magic, "ORR1", 4 ) && entries == 10, "unexpected district library" );
	Kit kit;
	for ( uint32_t i = 0; i < entries; ++i ) {
		char name[32]{}, part[16]{};
		uint32_t size;
		read( name, 32 );
		read( part, 16 );
		read( &size, 4 );
		require( !name[31] && !part[15] && !strcmp( part, "body" ) && !kit.count( name ) && size &&
					 size % 3 == 0 && size <= 200000,
				 "invalid piece header" );
		auto& asset = kit[name];
		std::vector<Sample> samples( size );
		read( samples.data(), size * sizeof( Sample ) );
		std::unordered_map<Sample, uint32_t, Key> points;
		for ( uint32_t j = 0; j < size; j++ ) {
			auto& s = samples[j / 3 * 3 + 2 - j % 3];
			auto [it, created] = points.emplace( s, uint32_t( points.size() ) );
			if ( created ) {
				V3 p = { s.x, s.y, s.z }, n = { s.nx, s.ny, s.nz }, c = { s.r, s.g, s.b };
				require( simd_length_squared( p ) < 2e7f && simd_length_squared( n ) < 1.1f &&
							 simd_length_squared( c ) < 4.f && ( s.lit == 0 || s.lit == 1 ),
						 "invalid vertex" );
				if ( simd_length_squared( n ) < .01f )
					n = V3{ 0, 0, 1 };
				asset.vertices.push_back( vertex( p, n, c, s.lit ? Glass : surface( c ), s.lit * 3 ) );
			}
			asset.indices.push_back( it->second );
		}
	}
	for ( auto name :
		  { "arch", "station", "house", "ruin", "garden", "workshop", "lamp", "palm", "stall", "opera" } )
		require( kit.count( name ), "incomplete district library" );
	require( input.peek() == std::char_traits<char>::eof(), "unexpected trailer" );
	return kit;
}
const Kit& districtKit() {
	static const Kit kit = readKit();
	return kit;
}
} // namespace

bool City::opaqueForGas( const Vertex& vertex ) {
	return vertex.p.w != float( Glass ) && vertex.p.w != float( Water );
}

namespace designs = resources::Fittings;
struct Mason {
	City::Record& record;
	const Kit& kit;
	Mesh& mesh;
	V3 origin{};
	int detail = 0;
	environment::LocalSections surveyed{};
	// One immutable evaluated mesh per resource. Vertices are placed only
	// on a page miss. No fixture transform or materials run per frame.

#include "Game/City/FoundryPlacement.inl"
#include "Game/City/Standpipe.inl"
	void oriel( V3 sill, int side ) {
		const size_t first = mesh.indices.size();
		const V3 out{ float( side ), 0, 0 };
		fitting( designs::MasonbayNear, designs::MasonbayStreet, sill, -.5f * pi * side );
		for ( size_t i = first; i < mesh.indices.size(); i += 3 ) {
			const auto& vertex = mesh.vertices[mesh.indices[i]];
			if ( vertex.p.w != float( Slate ) )
				continue;
			const V3 a = vertex.p.xyz;
			const V3 u = mesh.vertices[mesh.indices[i + 1]].p.xyz - a;
			const V3 v = mesh.vertices[mesh.indices[i + 2]].p.xyz - a;
			if ( simd_cross( u, v ).z > .01f )
				canopy( a - origin, u, v, true );
		}

		// Two steps inside the canted cheek, each 32 cm deep. The first
		// contact binds the entire optical mesh once. The narrow supports
		// stop on either side of the pointed window in the storey below.
		meshSolid( first, sill + out * 16.f + V3{ 0, 0, 138 }, { 32, 174, 308 } );
		solid( sill + out * 48.f + V3{ 0, 0, 135 }, { 32, 130, 302 } );
		for ( float sign : { -1.f, 1.f } ) {
			solid( sill + out * 5.5f + V3{ 0, sign * 90, -65.5f }, { 11, 16, 29 } );
			solid( sill + out * 12.f + V3{ 0, sign * 76, -33.5f }, { 24, 14, 35 } );
		}
	}
	void warmingBasket( V3 foot, float yaw ) {
		const size_t first = mesh.indices.size();
		fitting( designs::BrazierNear, designs::BrazierStreet, foot, yaw );
		meshSolid( first, foot + V3{ 0, 0, 35 }, { 51, 51, 70 }, 0.f, Metal );
		outlet( foot + V3{ 0, 0, 73 }, 17.f, City::Source::Brazier );
	}

	void place( const char* model, V3 offset, float scale = 1, int turn = 0 ) {
		const auto& piece = kit.at( model );
		const uint32_t base = uint32_t( mesh.vertices.size() );
		auto rotate = [&]( V3 a ) {
			switch ( turn ) {
				case 1:
					return V3{ -a.y, a.x, a.z };
				case 2:
					return V3{ -a.x, -a.y, a.z };
				case 3:
					return V3{ a.y, -a.x, a.z };
				default:
					return a;
			}
		};
		for ( Vertex v : piece.vertices ) {
			v.p.xyz = origin + offset + scale * rotate( v.p.xyz );
			v.n.xyz = rotate( v.n.xyz );
			mesh.vertices.push_back( v );
		}
		// Read the evaluated triangles after the placement transform. Keep
		// broad overhead panels (>= 0.5 m² projected) including broken
		// glasshouse panes. Thin ribs and leaves are permeable. Select the
		// upward winding once, so double-sided sheets do not count twice.
		for ( size_t i = 0; i < piece.indices.size(); i += 3 ) {
			auto at = [&]( size_t k ) { return V3( mesh.vertices[base + piece.indices[i + k]].p.xyz ); };
			const V3 a = at( 0 ), b = at( 1 ), c = at( 2 );
			if ( std::min( { a.z, b.z, c.z } ) >= 220.f && simd_cross( b - a, c - a ).z >= 10000.f )
				canopy( a - origin, b - a, c - a, true );
		}
		for ( uint32_t i : piece.indices )
			mesh.indices.push_back( i + base );
	}
	void boundary( V3 c, V3 size, int mat, float lampZ = 0.f ) {
		using M = City::Matter;
		M matter = mat == Wood	  ? M::Wood
				   : mat == Metal ? M::Iron
				   : mat == Glass ? M::Glass
				   : mat == Water ? M::Water
								  : M::Stone;
		record.bounds.push_back( { c, size * .5f, matter, lampZ } );
	}
	// Keep invisible restrictions on movement separate from actual construction.
	// A walk exclusion admits rain, wind, light, camera and free bodies.
	void walkExclusion( V3 c, V3 size ) {
		record.exclusions.push_back(
			{ origin + c - size * .5f, simd_make_float4( origin + c + size * .5f, 0 ) } );
	}
	// Visual framing gets a separate copy of solid cap bounds. This
	// adds no collision, shelter, ray or visibility occluder.
	void guard( V3 c, V3 size ) {
		record.guards.push_back( { origin + c - size * .5f, simd_make_float4( origin + c + size * .5f, 0 ) } );
	}
	void railCap( V3 c, V3 size, V3 colour ) {
		contactBox( c, size, colour, Metal );
		guard( c, size );
	}
	void wall( V3 c, V3 size, float lampZ = 0.f ) {
		record.wallSurface.push_back( UINT32_MAX );
		record.walls.push_back(
			{ origin + c - size * .5f, simd_make_float4( origin + c + size * .5f, lampZ ) } );
	}
	void solid( V3 c, V3 size, float lampZ = 0.f, int mat = Stone ) {
		boundary( c, size, mat, lampZ );
		wall( c, size, lampZ );
		record.wallSurface.back() = uint32_t( record.bounds.size() - 1 );
	}
	// A tapered post or open rail can have a wider collision envelope
	// than its visible surface. Bind the triangles of that construction.
	void meshSolid( size_t first, V3 c, V3 size, float lampZ = 0.f, int mat = Stone ) {
		const size_t end = mesh.indices.size();
		if ( first >= end || first % 3 || end % 3 || end > UINT32_MAX )
			throw std::logic_error( "Invalid optical surface" );
		solid( c, size, lampZ, mat );
		auto& bound = record.bounds.back();
		bound.opticalFirst = uint32_t( first );
		bound.opticalCount = uint32_t( end - first );
	}
	void face( V3 a, V3 b, V3 c, V3 d, V3 colour, int mat, float emit = 0 ) {
		uint32_t i = uint32_t( mesh.vertices.size() );
		V3 cross = simd_cross( b - a, c - a );
		if ( simd_length_squared( cross ) < 1e-5f )
			return;
		V3 n = simd_normalize( cross );
		for ( auto p : { a, b, c, d } )
			mesh.vertices.push_back( vertex( origin + p, n, colour, mat, emit ) );
		if ( mat == Stone || mat == Wood )
			stock( i, a, b, c, d, n, mat );
		mesh.indices.insert( mesh.indices.end(), { i, i + 1, i + 2 } );
		if ( simd_length_squared( simd_cross( c - a, d - a ) ) > 1.e-5f )
			mesh.indices.insert( mesh.indices.end(), { i, i + 2, i + 3 } );
	}
#include "Game/City/Stock.inl"
	// Pass the same two edges as the emitted parallelogram. Vertical
	// projection avoids filling the open court between neighbouring ridges.
	void canopy( V3 start, V3 along, V3 across, bool triangle = false ) {
		const float det = along.x * across.y - along.y * across.x;
		if ( !( std::abs( det ) > .01f ) )
			throw std::logic_error( "Invalid shelter plane" );
		record.roofs.push_back( { origin + start,
								  V2{ across.y, -across.x } / det,
								  V2{ -along.y, along.x } / det,
								  { along.z, across.z },
								  triangle } );
	}
	// Register only constructed spill edges. A canopy can also be a
	// bridge, an internal shield, or one of two coplanar optical faces.
	void catchment( V3 low, V3 high, V3 run, unsigned key ) { catchment( low, high, run, key, low, high ); }
	void catchment( V3 low, V3 high, V3 run, unsigned key, V3 lipA, V3 lipB ) {
		const auto unit = high - low;
		const auto span2 = simd_length_squared( unit );
		if ( !std::isfinite( simd_reduce_add( simd_abs( lipA ) + simd_abs( lipB ) ) ) || lipA.z != lipB.z ||
			 lipA.z > low.z || simd_length_squared( lipB - lipA ) < 1.f ||
			 simd_dot( lipA - low, unit ) < -.01f || simd_dot( lipB - low, unit ) > span2 + .01f ||
			 simd_dot( lipB - lipA, unit ) <= 0.f )
			throw std::logic_error( "Invalid runoff lip" );
		constexpr int halfX = StaticTile::halfWidth / StaticTile::source.data.parcelMetres;
		constexpr int halfY = StaticTile::halfDepth / StaticTile::source.data.parcelMetres;
		static_assert( 4ull * halfX * halfY * 256 < UINT32_MAX );
		const uint32_t page =
			uint32_t( ( int( origin.y / span ) + halfY ) * ( 2 * halfX ) + int( origin.x / span ) + halfX );
		if ( key >= 256 || high.z != low.z || run.z <= 0 || simd_length_squared( ( high - low ).xy ) < 1 )
			throw std::logic_error( "Invalid runoff pitch" );
		record.catchments.push_back(
			{ origin + low, high - low, run, 1u + page * 256u + key, origin + lipA, origin + lipB } );
	}
	void weatherCap( V3 c, V3 size ) {
		// The sky hits the upper surface first. A point on that surface
		// is exposed, while any point strictly below it is sheltered.
		V3 start = c - .5f * size;
		start.z = c.z + .5f * size.z;
		canopy( start, { size.x, 0, 0 }, { 0, size.y, 0 } );
	}
	void rainPanel( V3 c, V3 size, V3 colour, int mat ) {
		contactBox( c, size, colour, mat );
		weatherCap( c, size );
	}
	// Thin cladding on an existing solid. Avoid adding a second contact
	// volume or charging this plan area to two catchments.
	void cladding( V3 c, V3 size, V3 colour, int mat, bool receives = true ) {
		box( c, size, colour, mat );
		if ( receives )
			weatherCap( c, size );
	}
	void cuboid( V3 c, V3 u, V3 v, V3 w, V3 colour, int mat, float emit = 0 ) {
		for ( int j = 0; j < 3; j++ ) {
			face( c - u - v + w, c + u - v + w, c + u + v + w, c - u + v + w, colour, mat, emit );
			face( c - u + v - w, c + u + v - w, c + u - v - w, c - u - v - w, colour, mat, emit );
			V3 swap = w;
			w = v;
			v = u;
			u = swap;
		}
	}
	void box( V3 c, V3 size, V3 colour, int mat = Stone, bool block = false, float emit = 0 ) {
		cuboid( c, { size.x * .5f, 0, 0 }, { 0, size.y * .5f, 0 }, { 0, 0, size.z * .5f }, colour, mat, emit );
		if ( block )
			solid( c, size, 0, mat );
		else if ( mat == Paving )
			boundary( c, size, mat );
	}
	void contactBox( V3 c, V3 size, V3 colour, int mat = Stone ) {
		box( c, size, colour, mat );
		boundary( c, size, mat );
	}
	void beam( V3 a, V3 b, float width, V3 colour = iron, int mat = Metal ) {
		V3 w = ( b - a ) * .5f;
		V3 u = simd_normalize(
			simd_cross( w, std::abs( w.z ) > .95f * simd_length( w ) ? V3{ 1, 0, 0 } : V3{ 0, 0, 1 } ) );
		V3 v = simd_normalize( simd_cross( w, u ) );
		cuboid( ( a + b ) * .5f, u * ( width * .5f ), v * ( width * .5f ), w, colour, mat );
	}
	// Tapered octagonal columns also form the ribs of roof lanterns.
	void spindle( V3 c, float r, float r2, float height, V3 colour, int mat = Stone, int sides = 8 ) {
		for ( int j = 0; j < sides; j++ ) {
			float u = 2 * pi * j / sides, v = 2 * pi * ( j + 1 ) / sides;
			V3 l = { cosf( u ), sinf( u ), 0 }, h = { cosf( v ), sinf( v ), 0 }, up = { 0, 0, height };
			face( c + l * r, c + h * r, c + h * r2 + up, c + l * r2 + up, colour, mat );
		}
	}
	// 32 ports per family per cadastral parcel. Slot reuse, streaming order
	// and the presence of a different family cannot alter an existing ID.
	void outlet( V3 local, float radiusCm, City::Source source, street_grate::Face inlet = {} ) {
		constexpr auto halfX = StaticTile::halfWidth / City::source.data.parcelMetres;
		constexpr auto halfY = StaticTile::halfDepth / City::source.data.parcelMetres;
		static_assert( uint64_t( halfX ) * halfY * 4 * 128 < UINT32_MAX );
		const int x = int( origin.x / span ), y = int( origin.y / span );
		const uint32_t page = uint32_t( ( y + halfY ) * ( 2 * halfX ) + x + halfX );
		unsigned ordinal = 0;
		for ( const auto& port : record.outlets )
			ordinal += port.source == source;
		if ( ordinal >= 32 || !( radiusCm > 0 ) )
			throw std::logic_error( "Invalid atmospheric outlet" );
		const uint32_t id = 1 + page * 128 + uint32_t( source ) * 32 + ordinal;
		// Match the quantisation of the actual rendered mouth.
		record.outlets.push_back( { origin + local, id, radiusCm, source, inlet } );
	}
	void gas( V3 c, float energy, const City::Fixture& fixture, orra::fixture::Role role,
			  size_t first = SIZE_MAX, V3 axis = V3{ 0, 0, -1 } ) {
		const auto addr = environment::Address::local( origin, c );
		orra::fixture::Placement receiver{ addr.owner, addr.key, axis, role, orra::fixture::Transfer::Static };
		if ( first != SIZE_MAX && orra::gas::serviceable( fixture, receiver ) )
			receiver.transfer = orra::fixture::Transfer::Dynamic;
		record.placement.push_back( receiver );
		if ( first != SIZE_MAX ) {
			const float tag = -float( record.lights.size() + 1 );
			for ( size_t j = first; j < mesh.vertices.size(); ++j ) {
				auto& v = mesh.vertices[j];
				if ( v.p.w == float( Glass ) && v.c.w >= 2 )
					v.uv.w = tag;
			}
		}
		record.fixtures.push_back( &fixture );
		V3 p = c + origin;
		record.lights.push_back( V4{ p.x, p.y, p.z, energy } );
	}
	void streetLamp( V3 c ) {
		const size_t shape = mesh.indices.size();
		const V3 lamp = c + V3{ 0, 0, 291 };
		fitting( designs::StandardNear, designs::StandardStreet, c );
		meshSolid( shape, c + V3{ 0, 0, 136 }, { 35, 35, 272 }, lamp.z, Metal );
		const auto firstGlow = mesh.vertices.size();
		fitting( designs::LampNear, designs::LampStreet, lamp );
		gas( lamp, 1, resources::Fixture::WindsorMantle, fixture::Role::Street, firstGlow );
	}
	void sconce( V3 c, float power = .6f ) {
		const auto firstGlow = mesh.vertices.size();
		// Four glass faces share narrow corner seams. A full metal
		// side plate would eclipse the source down a straight street.
		const V3 up{ 0, 0, 1 };
		const V3 corners[] = { { 1, 1, 0 }, { -1, 1, 0 }, { -1, -1, 0 }, { 1, -1, 0 } };
		for ( int i = 0; i < 4; i++ ) {
			V3 a = corners[i], b = corners[( i + 1 ) % 4];
			V3 lo = c + 8.f * a - up * 18, hi = c + 13.f * a + up * 18;
			face( lo, c + 8.f * b - up * 18, c + 13.f * b + up * 18, hi,
				  fixture::response( fixture::optics( resources::Fixture::WallSconce ).xyz, gold ), Glass, 3 );
			beam( lo, hi, 2.2f, iron );
			face( c + 16.f * a + up * 20, c + 16.f * b + up * 20, c + 4.f * b + up * 29, c + 4.f * a + up * 29,
				  zinc, Metal );
		}
		box( c - up * 19, { 21, 21, 4 }, iron, Metal );
		box( c + up * 19, { 33, 33, 3 }, copper, Metal );
		spindle( c + up * 29, 6, 2, 7, copper, Metal, 6 );
		gas( c, power, resources::Fixture::WallSconce,
			 c.z < 0 ? fixture::Role::Passage : fixture::Role::Threshold, firstGlow );
	}
	// Two flights and a landing. Each foot samples the tread it actually sees.
	void stairs( const Stair& flight ) {
		const auto& [start, alongX, count, up] = flight;
		V3 direction = alongX ? V3{ 1, 0, 0 } : V3{ 0, 1, 0 };
		V3 side = alongX ? V3{ 0, 1, 0 } : V3{ 1, 0, 0 };
		record.flights.push_back( { origin + start, direction.xy, count, tread, float( up ? rise : -rise ) } );
		for ( int i = 0; i < count; ++i ) {
			float z = float( rise * ( i + 1 ) ) * ( up ? 1 : -1 );
			V3 p = start + direction * ( tread * ( i + .5f ) ) + V3{ 0, 0, z };
			const V3 footprint = direction * tread + side * 320.f;
			box( p - V3{ 0, 0, 14 }, footprint + V3{ 0, 0, 28 }, i % 3 ? ash : ash * .8f, Stone );
			// Only the gallery is accessible underneath. Block the soffit
			// up to the preceding tread height. The upper riser belongs to
			// the floor probe, or a capsule hits the next step too early.
			if ( up )
				wall( p - V3{ 0, 0, ( 28 + rise ) * .5f }, footprint + V3{ 0, 0, 28 - rise } );
			boundary( p - V3{ 0, 0, 14 }, footprint + V3{ 0, 0, 28 }, Stone );
			// The camera and eye rays see the full stone. The movement
			// capsule still needs to step over the riser.
			record.treads.push_back( { origin + p - .5f * footprint - V3{ 0, 0, 28 },
									   simd_make_float4( origin + p + .5f * footprint, 0 ) } );
			box( p + direction * ( up ? -14.f : 14.f ) + V3{ 0, 0, .35f },
				 direction * 3.f + side * 319.f + V3{ 0, 0, .7f }, copper, Metal );
		}
		for ( float sign : { -1.f, 1.f } ) {
			auto at = [&]( int i ) {
				return start + direction * float( tread * i ) + side * ( sign * 153 ) +
					   V3{ 0, 0, float( rise * i * ( up ? 1 : -1 ) ) };
			};
			for ( int i = 0; i <= count; i += 4 )
				box( at( i ) + V3{ 0, 0, 45 }, { 5, 5, 90 }, iron, Metal );
			beam( at( 0 ) + V3{ 0, 0, 90 }, at( count ) + V3{ 0, 0, 90 }, 6, copper );
		}
	}
	void slabFace( float xa, float xb, float ya, float yb, float z, V3 c, int mat = Paving ) {
		auto first = mesh.vertices.size();
		face( { xa, ya, z }, { xb, ya, z }, { xb, yb, z }, { xa, yb, z }, c, mat );
		if ( mat == Paving && z == 0 )
			for ( auto i = first; i < mesh.vertices.size(); ++i )
				mesh.vertices[i].uv.w = -3;
	}
	// Keep a single physical slab and a single film receiver for each
	// continuous supporting bed. The quartered paving ends at the actual
	// surround. Never layer competing coplanar triangles in the opening.
	void slab( float xa, float xb, float ya, float yb, float z, V3 c, int mat = Paving,
			   const std::optional<environment::StreetIron>& socket = {} ) {
		if ( socket ) {
			const auto p = socket->centre;
			const float s = socket->scale;
			const float h = s * environment::StreetIron::surround;
			if ( z != 0 || mat != Paving || p.z != z ||
				 !( p.x - h > xa && p.x + h < xb && p.y - h > ya && p.y + h < yb ) )
				throw std::logic_error( "A service frame must sit inside one street bed" );
			slabFace( xa, p.x - h, ya, yb, z, c );
			slabFace( p.x + h, xb, ya, yb, z, c );
			slabFace( p.x - h, p.x + h, ya, p.y - h, z, c );
			slabFace( p.x - h, p.x + h, p.y + h, yb, z, c );
			fitting( designs::OperculumNear, designs::OperculumStreet, p, 0, s );
		} else
			slabFace( xa, xb, ya, yb, z, c, mat );
		if ( mat == Paving ) {
			boundary( { ( xa + xb ) * .5f, ( ya + yb ) * .5f, z - 12 }, { xb - xa, yb - ya, 24 }, mat );
			record.bounds.back().streetReceiver = z == 0;
		}
	}
#include "Game/City/Crevices.inl"
#include "Game/City/River.inl"
#include "Game/City/Relief.inl"
#include "Game/City/Collector.inl"
#include "Game/City/Crossing.inl"
#include "Game/City/Staith.inl"
#include "Game/City/Dockworks.inl"
#include "Game/Characters/Locomotion/Handling.inl"
#include "Game/City/Goods.inl"
#include "Game/City/Waterworks.inl"
#include "Game/City/Interceptor.inl"
#include "Game/City/Garden.inl"
#include "Game/City/Bank.inl"
#include "Game/City/Avenue.inl"
#include "Game/City/Litter.inl"
#include "Game/City/Wrack.inl"
	void street( bool shaft, const City::Reach& reach, bool graves, uint32_t seed ) {
		const V3 paving = { .147f, .144f, .137f };
		if ( !shaft ) {
			if ( reach.right > 0 ) {
				slab( 0, span, 0, 1750, 0, paving );
				slab( 0, span, 3320, span, 0, paving );
				riverDeck( reach );
				watercourse( reach );
				crossing( false );
			} else
				slab( 0, span, 0, span, 0, paving );
		} else {
			slab( 0, span, 0, 560, 0, paving, Paving,
				  environment::StreetIron::seat( int( origin.x / span ), int( origin.y / span ) ) );
			if ( reach.right > 0 ) {
				slab( 0, span, 880, 1750, 0, paving );
				riverDeck( reach );
				warehousePaving( paving );
			} else if ( graves ) {
				burialGround( seed, paving );
			} else
				slab( 0, span, 880, span, 0, paving );
			slab( 0, 500, 560, 880, 0, paving );
			slab( 1524, span, 560, 880, 0, paving );
		}
	}
	// Brick barrel vaults spring from the masonry. Main channels form a
	// continuous grid beneath every block. Each local stair joins this grid.
	void drain( bool alongX, float a, float b, float mid, bool near ) {
		auto at = [&]( float t, float s, float z ) -> V3 {
			return alongX ? V3{ t, mid + s, lower + z } : V3{ mid + s, t, lower + z };
		};
		auto extent = [&]( float length, float width, float height ) -> V3 {
			return alongX ? V3{ length, width, height } : V3{ width, length, height };
		};
		// The two short walls have one complete bay. Longer
		// uninterrupted reaches can use one of the next two as well.
		const float firstRib = a + 138;
		const float innerRib = a > 0 ? firstRib : firstRib + std::floor( ( b - firstRib ) / 525 ) * 525;
		const auto reach = placement( StaticTile::source.uuid, at( innerRib, -240, 0 ) );
		const unsigned bay = alongX ? 0u : reach.part( 0x744u ).pick( 1, 3 );
		const float inlet = innerRib + ( a > 0 ? 1.f : -1.f ) * ( 262.5f + 525.f * bay );
		auto wall = [&]( float start, float end, float side ) {
			if ( end <= start )
				return;
			const V3 centre = at( ( start + end ) * .5f, side, 82 );
			const V3 size = extent( end - start, 20, 164 );
			if ( side < 0 && inlet - 82 > start && inlet + 82 < end ) {
				inletWall( alongX, start, end, inlet, near, at );
				solid( centre, size, 0, Brick );
			} else
				box( centre, size, soot, Brick, true );
		};
		wall( a, b, 250 );
		if ( alongX && a == 0 ) {
			wall( a, 2140, -250 );
			wall( 2460, b, -250 );
		} else
			wall( a, b, -250 );
		interceptor( alongX, a, b, mid, near, at );
		boundary( at( ( a + b ) * .5f, 0, -16 ), extent( b - a, 480, 32 ), Paving );
		record.bounds.back().liquidBed = true;
		// Continue the four reaches inside the masonry crossing.
		// A full-width mouth meets each face of the square junction.
		constexpr float extension = 240.f - 61.f;
		const float head = a > 0 ? a - extension : a, tail = b < span ? b + extension : b;
		channel( at( ( head + tail ) * .5f, 0, runoff ), extent( tail - head, 122, runoff ).xy, runoff,
				 { .029f, .061f, .07f } );
		auto curve = [&]( float x, int j, float r ) {
			float t = j * pi / 12;
			return at( x, cosf( t ) * r, 164 + sinf( t ) * r * .74f );
		};
		for ( int j = 0; j < 12; j++ ) {
			V3 pa = curve( a, j, 240 ), pb = curve( b, j, 240 ), pc = curve( b, j + 1, 240 ),
			   pd = curve( a, j + 1, 240 );
			// Face into the barrel. Both distances share the same
			// spring line, tessellation and junction spandrels.
			if ( alongX )
				face( pa, pb, pc, pd, soot, Brick );
			else if ( !cutDrop( alongX, j, pa, pb, pc, pd ) )
				face( pa, pd, pc, pb, soot, Brick );
			const bool start = a > 0;
			V3 p = start ? pa : pb, q = start ? pd : pc;
			V3 r = p, s = q;
			r.z = s.z = lower + 346;
			if ( start == alongX )
				face( p, r, s, q, soot, Brick );
			else
				face( p, q, s, r, soot, Brick );
		}
		if ( !near ) {
			collectorRib( alongX, innerRib, false, false, curve );
			return;
		}
		for ( float x = firstRib; x < b; x += 525 ) {
			const bool door = alongX && x > 2125 && x < 2475;
			collectorRib( alongX, x, true, door, curve );
			for ( float s : { -1.f, 1.f } ) {
				if ( door && s < 0 )
					continue;
				collectorPier( alongX, x, s, at );
				solid( at( x, s * 229, 82 ), extent( 26, 20, 164 ), 0, Stone );
			}
			if ( x + 175 < b ) {
				float k = x + 175;
				V3 light = at( k, 193, 168 );
				// Pocket under the gas pipe and its pair of cast straps.
				box( at( k, 215, 147 ), extent( 21, 21, 22 ), iron, Metal );
				beam( at( k, 215, 131 ), at( k, 193, 131 ), 6, zinc );
				beam( at( k, 193, 131 ), light - V3{ 0, 0, 19 }, 6, zinc );
				beam( at( k, 232, 101 ), at( k, 196, 129 ), 5, copper );
				sconce( light );
			}
		}
	}
	void underground( bool detailed, bool quay ) {
		stairs( streetSteps );
		for ( float y : { 550.f, 890.f } ) {
			box( { 1012, y, -209 }, { 1024, 20, 606 }, soot, Brick, true );
			box( { 1012, y, 97 }, { 1024, 28, 6 }, limestone );
		}
		// Open arch over the bottom six feet of the flight.
		box( { 1534, 720, -75 }, { 20, 320, 338 }, soot, Brick, true );
		box( { 1534, 720, 97 }, { 30, 344, 6 }, limestone );
		box( { 2472, 720, -524 }, { 1896, 320, 24 }, slate, Paving );
		box( { 2472, 720, -146 }, { 1896, 320, 26 }, slate, Stone, true );
		box( { 2472, 550, -328 }, { 1896, 20, 368 }, soot, Brick, true );
		box( { 1832, 890, -328 }, { 616, 20, 368 }, soot, Brick, true );
		box( { 2940, 890, -328 }, { 960, 20, 368 }, soot, Brick, true );
		box( { 3430, 720, -328 }, { 20, 320, 368 }, soot, Brick, true );
		stairs( sewerSteps );
		// Drop the vault under the river bed. The flight is already
		// more than eight metres down where the soffit steps down.
		const float top = quay ? -281.f : -131.f;
		for ( float x : { 2130.f, 2470.f } ) {
			if ( quay )
				box( { x, 1225, -586 }, { 20, 690, 876 }, soot, Brick, true );
			const float h = 1024.f + top - 17.f;
			box( { x, quay ? 1915.f : 1570.f, -1024.f + .5f * h }, { 20, quay ? 690.f : 1380.f, h }, soot,
				 Brick, true );
		}
		box( { 2300, 2082, -1036 }, { 320, 356, 24 }, slate, Paving );
		if ( quay ) {
			box( { 2300, 1225, -144 }, { 320, 690, 26 }, soot, Brick, true );
			box( { 2300, 1583, -219 }, { 320, 26, 124 }, soot, Brick, true );
		}
		box( { 2300, quay ? 1915.f : 1570.f, top - 13 }, { 320, quay ? 690.f : 1380.f, 26 }, slate, Stone,
			 true );
		if ( detailed ) {
			sconce( { 1460, 849, -262 } );
			sconce( { 1890, 596, -305 } );
			sconce( { 3070, 596, -305 } );
			sconce( { 2430, 1520, -615 } );
			sconce( { 2170, 2110, -788 } );
			for ( int i = 0; i < 5; i++ ) {
				box( { 1640.f + i * 405, 720, -174 }, { 24, 320, 30 }, ash );
				box( { 1640.f + i * 405, 575, -347 }, { 26, 26, 328 }, ash );
			}
		}
		static_assert( lower == environment::Bench::floorCm && span == environment::Bench::extent );
		for ( const auto& reach : environment::Bench::runs )
			drain( reach.alongX, reach.startCm, reach.endCm, reach.midCm, detailed );
		box( { 3660, 2500, lower - 12 }, { 480, 480, 24 }, slate, Paving );
		record.bounds.back().liquidBed = true;
		contactBox( { 3660, 2500, lower + 346 }, { 480, 480, 24 }, slate, Brick );
		channel( { 3660, 2500, lower + runoff }, { 122, 122 }, runoff, { .029f, .061f, .07f } );
		if ( detailed ) {
			// Ribbed crossing and central gas pendant. A continuous arch
			// meets the four barrels without obstructing an exit.
			for ( float side : { -1.f, 1.f } ) {
				V3 last{};
				for ( int j = 0; j <= 16; j++ ) {
					float t = j * pi / 16;
					V3 p = { 3660 + 235 * cosf( t ), 2500 + side * 235 * cosf( t ),
							 lower + 164 + 168 * sinf( t ) };
					if ( j )
						beam( last, p, 18, ash, Stone );
					last = p;
				}
				for ( float end : { -1.f, 1.f } ) {
					V3 foot = { 3660 + side * 226, 2500 + end * 226, lower };
					const size_t shape = mesh.indices.size();
					spindle( foot, 24, 16, 174, ash );
					meshSolid( shape, foot + V3{ 0, 0, 87 }, { 35, 35, 174 } );
				}
			}
			box( { 3660, 2500, lower + 310 }, { 8, 8, 64 }, iron, Metal );
			sconce( { 3660, 2500, lower + 264 }, .64f );
		}
		for ( int i : { 0, 1 } ) {
			if ( origin.x == ( i ? xLimit - span : -xLimit ) )
				box( { i ? span : 0, 2500, lower + 160 }, { 12, 480, 320 }, soot, Brick, true );
			if ( origin.y == ( i ? yLimit - span : -yLimit ) )
				box( { 3660, i ? span : 0, lower + 160 }, { 480, 12, 320 }, soot, Brick, true );
		}
	}
	// A lancet on a vertical wall, with a pair of trefoils and a projecting
	// sill. The panes are separate from the mullions in the light pass.
	void lancet( V3 c, bool xWall, int side, float r, float h, bool lit, bool carved, V3 glowTint = gold ) {
		V3 across = xWall ? V3{ 0, 1, 0 } : V3{ 1, 0, 0 };
		V3 out = ( xWall ? V3{ 1, 0, 0 } : V3{ 0, 1, 0 } ) * float( side );
		auto point = [&]( float a, float z, float d ) { return c + across * a + V3{ 0, 0, z } + out * d; };
		V3 glass = lit ? glowTint : teal * .34f;
		float glow = lit ? .96f : 0;
		auto panel = [&]( V3 a, V3 b, V3 d, V3 e ) {
			if ( ( xWall && side > 0 ) || ( !xWall && side < 0 ) )
				face( a, b, d, e, glass, Glass, glow );
			else
				face( e, d, b, a, glass, Glass, glow );
		};
		panel( point( -r, 0, 2 ), point( r, 0, 2 ), point( r, h, 2 ), point( -r, h, 2 ) );
		for ( float k : { -1.f, 1.f } ) {
			V3 left = point( k * r, h, 2 ), peak = point( 0, h + r * 1.5f, 2 );
			V3 arc = point( k * .73f * r, h + r * .95f, 2 );
			if ( k < 0 )
				panel( left, point( 0, h, 2 ), peak, arc );
			else
				panel( point( 0, h, 2 ), left, arc, peak );
			if ( carved ) {
				beam( point( k * r, 0, 6 ), point( k * r, h, 6 ), 9, ash, Stone );
				beam( left + out * 4.f, arc + out * 4.f, 8, ash, Stone );
				beam( arc + out * 4.f, peak + out * 4.f, 8, ash, Stone );
				beam( point( 0, h * .81f, 6 ), point( k * r, h, 6 ), 4, iron );
			}
		}
		if ( carved ) {
			beam( point( 0, 0, 5 ), point( 0, h + 1.5f * r, 5 ), 6, zinc );
			for ( float f : { .36f, .77f } )
				beam( point( -r, f * h, 5 ), point( r, f * h, 5 ), 4, zinc );
			beam( point( -r - 12, 0, 3 ), point( r + 12, 0, 3 ), 17, limestone, Stone );
		}
	}
	void belfry( V3 base, float h, V3 colour, bool close, unsigned order = 0 ) {
		float s = h * .095f;
		box( base + V3{ 0, 0, h * .5f }, { s * 2, s * 2, h }, colour, Brick );
		for ( float f : { .72f, .96f, 1.f } )
			box( base + V3{ 0, 0, h * f }, { s * 2.18f, s * 2.18f, 32 }, ash );
		if ( order )
			stairHead( base + V3{ 0, 0, h + 16 }, s, order, close );
		else {
			spindle( base + V3{ 0, 0, h }, s * 1.5f, 4, s * 4.6f, zinc, Metal );
			box( base + V3{ 0, 0, h + s * 4.68f }, { 5, 5, 113 }, copper, Metal );
		}
		if ( close ) {
			for ( float x : { -s, s } )
				for ( float y : { -s, s } ) {
					const float height = order ? h : h * 1.04f;
					box( base + V3{ x, y, height * .5f }, { 48, 48, height }, ash );
					if ( !order )
						spindle( base + V3{ x, y, height }, 37, 2, 172, zinc, Metal );
				}
			for ( int i : { -1, 1 } )
				for ( int j : { -1, 1 } ) {
					lancet( base + V3{ i * s, j * s * .44f, h * .75f }, true, i, s * .29f, h * .12f, true,
							true );
					lancet( base + V3{ j * s * .44f, i * s, h * .75f }, false, i, s * .29f, h * .12f, true,
							true );
				}
		}
	}
	// Only the Widow's chapel has this case. The blind bays behind her
	// sit on the east wall, outside the turn from the stair to the organ.
	void mourningScreen() {
		const V3 ebony{ .043f, .022f, .026f }, wine{ .123f, .026f, .029f };
		const V3 reed{ .31f, .19f, .071f }, pewter{ .14f, .17f, .185f };
		const V3 across{ 0, -1, 0 };
		box( { 3873, 3364, 645 }, { 14, 766, 522 }, ebony, Wood, false );
		for ( float z : { 400.f, 425.f, 502.f, 518.f, 883.f, 894.f } ) {
			box( { 3858, 3364, z }, { 24, 768, 11 }, oak, Wood );
			box( { 3845, 3364, z + 2 }, { 4, 766, 2 }, reed, Metal );
		}
		// A continuous plinth, then quatrefoil tracery over paired openings.
		for ( int bay = 0; bay < 4; ++bay ) {
			const float y = 3076.f + 192 * bay;
			box( { 3862, y, 460 }, { 9, 162, 58 }, wine, Wood );
			for ( float side : { -1.f, 1.f } ) {
				const float mid = y + side * 40.f;
				box( { 3860, mid, 628 }, { 10, 71, 200 }, bay % 2 ? wine * .58f : ebony, Wood );
				archRib( { 3850, mid, 721 }, across, 34, 67, 6, 13, oak, Wood, 6 );
				archRib( { 3849, mid, 721 }, across, 32, 65, 2, 5, reed, Metal, 6 );
				// Graduated flues recessed in each side of the case.
				for ( int j = -2; j <= 2; ++j ) {
					const float h = 171.f - 9.f * std::abs( j ) + side * j * 6.f;
					const V3 foot{ 3850, mid + 12 * j, 527 };
					const V3 pipe = bay == 1 || bay == 2 ? pewter * .5f : reed;
					spindle( foot, 2, 5, 20, pipe, Metal );
					spindle( foot + V3{ 0, 0, 20 }, 5, 5, h, pipe, Metal );
					spindle( foot + V3{ 0, 0, h + 20 }, 6, 6, 3, copper, Metal );
					box( foot + V3{ -5, 0, 28 }, { 1, 7, 5 }, soot, Wood );
				}
			}
			archRib( { 3840, y, 721 }, across, 80, 137, 9, 20, oak, Wood, 10 );
			archRib( { 3839, y, 721 }, across, 79, 135, 2, 5, reed, Metal, 10 );
			for ( int j = -1; j <= 1; ++j ) {
				V3 foot{ 3846, y + 80 * j, 524 };
				spindle( foot, 5, 4, 200, oak, Wood );
				spindle( foot + V3{ 0, 0, 192 }, 6, 10, 8, copper, Metal );
			}
			for ( int j = 0; j < 4; ++j ) {
				const float a = j * pi * .5f;
				const V3 centre{ 3847, y + 15 * cosf( a ), 800 + 15 * sinf( a ) };
				for ( int k = 0; k < 12; ++k ) {
					auto petal = [&]( int n, float r ) {
						return centre + V3{ 0, r * cosf( n * pi / 6 ), r * sinf( n * pi / 6 ) };
					};
					face( petal( k, 10 ), petal( k + 1, 10 ), petal( k + 1, 13 ), petal( k, 13 ), reed, Metal );
				}
			}
		}
		for ( int j = 0; j <= 4; ++j ) {
			V3 foot{ 3849, 2980.f + 192 * j, loft };
			spindle( foot, 13, 10, 491, oak, Wood );
			for ( float z : { 18.f, 119.f, 327.f, 483.f } )
				spindle( foot + V3{ 0, 0, z }, 15, 16, 9, reed, Metal );
			spindle( foot + V3{ 0, 0, 488 }, 17, 1, 75, oak, Wood );
		}
		solid( { 3856, 3364, 636 }, { 48, 768, 504 } );
		// Keep the practical above the shoulder. Chain and triangular brace
		// run back into the woodwork instead of hovering by the actor.
		box( { 3838, 3660, 806 }, { 22, 22, 182 }, iron, Metal );
		beam( { 3835, 3660, 783 }, { 3729, 3660, 783 }, 8, zinc );
		beam( { 3835, 3660, 861 }, { 3734, 3660, 783 }, 6, copper );
		beam( { 3730, 3660, 703 }, { 3730, 3660, 783 }, 3, copper );
		bellLantern( { 3730, 3660, 660 }, .60f );
		// A gallery pendant lights the bound paper and silk from the aisle.
		beam( { 3235, 3140, 917 }, { 3235, 3140, 701 }, 3, iron );
		spindle( { 3235, 3140, 703 }, 10, 4, 15, copper, Metal );
		bellLantern( { 3235, 3140, 658 }, .88f );
		// An amber reading lamp on the gallery rail grazes the same floor
		// as the actor. The access opening remains entirely clear.
		spindle( { 2710, 2990, loft + 96 }, 9, 5, 103, zinc, Metal );
		for ( float z : { 97.f, 115.f, 190.f } )
			spindle( { 2710, 2990, loft + z }, 12, 12, 5, copper, Metal );
		bellLantern( { 2710, 2990, loft + 229 }, .86f );
	}
#include "Game/City/ChoirDetail.inl"
#include "Game/City/Joinery.inl"
	// Both linings meet beneath the same ridge. The outer slate alone
	// receives rain. Close the eaves and both projecting gable ends
	// back to the wall plates, leaving the underside visible inside.
	void boardedPitch( V3 a, V3 b, V3 c, V3 d, V3 tint ) {
		constexpr auto section = resources::Roof::BoardedNave.data;
		static_assert( section.assemblyDepthCm > 0 && section.assemblyDepthCm < 30 &&
					   section.bearingCm >= 130 && section.bearingCm <= 210 && section.westReturnCm >= 50 &&
					   section.westReturnCm <= 130 && section.eastReturnCm >= 80 &&
					   section.eastReturnCm <= 160 );
		if ( detail < 2 ) {
			canopy( a, b - a, d - a );
			catchment( a, b, d - a, a.y > d.y ? 1u : 0u );
		}
		const bool north = a.y > d.y;
		const V3 down{ 0, 0, section.assemblyDepthCm };
		if ( north )
			std::swap( b, d );
		slateFace( a, b, c, d, slate );
		face( a - down, d - down, c - down, b - down, oak, Wood );
		if ( north )
			std::swap( b, d );
		auto trim = [&]( V3 u, V3 v ) {
			if ( north )
				std::swap( u, v );
			face( v, u, u - down, v - down, oak, Wood );
			if ( u.z != v.z ) {
				const V3 foot{ u.x, c.y, a.z - down.z };
				face( v - down, u - down, foot, foot, tint, Brick );
			}
		};
		trim( a, b );
		trim( d, a );
		trim( b, c );
		const float y = a.y + ( north ? -section.bearingCm : section.bearingCm );
		const float z = a.z - down.z;
		auto soffit = [&]( float x0, float x1, float y0, float y1 ) {
			if ( north )
				std::swap( y0, y1 );
			face( { x0, y0, z }, { x0, y1, z }, { x1, y1, z }, { x1, y0, z }, oak, Wood );
		};
		soffit( a.x, b.x, a.y, y );
		soffit( a.x, a.x + section.westReturnCm, y, d.y );
		soffit( b.x - section.eastReturnCm, b.x, y, d.y );
	}
	// The nave still has a west opening and six bays when its furniture
	// retires. Use the same plate, slate, lining and tower seat at every range.
	void naveRoof( V3 tint ) {
		for ( float side : { -1.f, 1.f } ) {
			V3 a = { 990, 2500 + side * 1460, 1100 }, b = { 4040, 2500 + side * 1460, 1100 };
			V3 c = { 4040, 2500, 1450 }, d = { 990, 2500, 1450 };
			boardedPitch( a, b, c, d, tint );
		}
		belfry( { 1640, 2500, 1150 }, 1340, tint, detail < 2 );
	}

	void naveBay( int i, float x, float side ) {
		const bool active = detail < 2;
		if ( i == 0 && side < 0 && origin.x == 0 && origin.y == 0 ) {
			const auto& w = City::bellWindow;
			lancet( w.sill, false, -1, w.radius, w.height, true, active, w.tint * 1.9f );
		} else
			lancet( { x, 2500 + side * 1330, 485 }, false, static_cast<int>( side ), 92, 343, i % 2, active );
		const V3 pier{ x - 195, 2500 + side * 1345, 535 };
		if ( active ) {
			box( pier, { 72, 134, 1070 }, ash );
			return;
		}
		// Six buttresses per flank in the adjoining blocks. The outer pair
		// delimit the nave on the skyline. Omit buried back and plinth faces.
		if ( detail == 3 && i != 0 && i != 5 )
			return;
		const V3 u{ 36 * side, 0, 0 }, v{ 0, 67 * side, 0 }, z{ 0, 0, 535 };
		const V3 a = pier + u - v, b = pier + u + v, c = pier - u + v, d = pier - u - v;
		face( a - z, b - z, b + z, a + z, ash, Stone );
		face( b - z, c - z, c + z, b + z, ash, Stone );
		face( c - z, d - z, d + z, c + z, ash, Stone );
		face( a + z, b + z, c + z, d + z, ash, Stone );
	}

	void naveStreet( V3 tint ) {
		// The door leaves are open against the returns. The east wall
		// backs the view through the nave. Neither lights nor glass fill it.
		for ( float side : { -1.f, 1.f } ) {
			box( { 1210, 2500 + side * 190, 198 }, { 180, 20, 396 }, oak, Wood );
			for ( int i = 0; i < 6; ++i )
				naveBay( i, 1340.f + 462 * i, side );
			lancet( { 1040, 2500 + side * 736, 203 }, true, -1, 167, 560, true, false );
		}
		naveRoof( tint );
	}
	void chapel( bool mortuary, bool widow = false ) {
		// West door is open. The aisle connects a street-level chapel to a
		// choir balcony around the organ loft and an adjoining tailor's room.
		V3 tint = mortuary ? V3{ .118f, .051f, .054f } : V3{ .097f, .086f, .099f };
		for ( float y : { 1210.f, 3790.f } )
			box( { 2500, y, 560 }, { 2840, 80, 1120 }, tint, Brick, detail < 2 );
		box( { 3920, 2500, 560 }, { 80, 2500, 1120 }, tint, Brick, detail < 2 );
		for ( float y : { 1775.f, 3225.f } )
			box( { 1080, y, 560 }, { 80, 1050, 1120 }, tint, Brick, detail < 2 );
		box( { 1080, 2500, 770 }, { 80, 400, 700 }, tint, Brick, detail < 2 );
		if ( detail >= 2 ) {
			naveStreet( tint );
			return;
		}
		// Paired leaves pushed into the vestibule.
		for ( float side : { -1.f, 1.f } ) {
			box( { 1210, 2500 + side * 190, 198 }, { 180, 20, 396 }, oak, Wood, true );
			for ( float z : { 56.f, 321.f } )
				box( { 1210, 2500 + side * 190, z }, { 184, 25, 16 }, iron, Metal );
			sconce( { 989, 2500 + side * 284, 238 } );
			for ( float z : { 35.f, 95.f, 1086.f } ) {
				box( { 1060, 2500 + side * 759, z }, { 110, 1104, 27 }, ash );
				box( { 2500, 2500 + side * 1290, z }, { 2880, 100, 30 }, ash );
			}
			for ( int i = 0; i < 6; i++ ) {
				float x = 1340.f + 462 * i;
				if ( widow && side > 0 && i == 5 ) {
					const auto& w = City::choirWindow;
					lancet( w.sill - origin, false, -1, w.radius, w.height, true, true, w.tint * .72f );
				} else {
					lancet( { x, 2500 + side * 1250, 485 }, false, static_cast<int>( -side ), 92, 343, i % 2,
							true );
				}
				naveBay( i, x, side );
			}
			lancet( { 1040, 2500 + side * 736, 203 }, true, -1, 167, 560, true, true );
			for ( int i = 0; i < 4; i++ ) {
				float x = 1510.f + i * 344;
				float y = 2500 + side * 424;
				box( { x, y, 39 }, { 28, 310, 78 }, oak, Wood, true );
				box( { x + 37, y, 43 }, { 74, 308, 11 }, oak, Wood );
				contactBox( { x, y, 80 }, { 31, 314, 5 }, copper, Metal );
				for ( float sideIn : { -1.f, 1.f } )
					purchase( TravelSurface::Form::Cap, { x - sideIn * 15.5f, y, 82.5f }, { sideIn, 0 }, 314,
							  31, 0 );
			}
		}
		for ( int i = 0; i < 6; i++ ) {
			float x = 1310.f + 462 * i;
			for ( float side : { -1.f, 1.f } ) {
				beam( { x, 2500 + side * 1250, 952 }, { x, 2500 + side * 804, 1240 }, 34, oak, Wood );
				beam( { x, 2500 + side * 804, 1240 }, { x, 2500, 1380 }, 34, oak, Wood );
			}
			if ( i % 2 == 0 ) {
				box( { x, 2500, 1081 }, { 7, 7, 606 }, iron, Metal );
				spindle( { x, 2500, 775 }, 110, 5, 105, copper, Metal );
				const auto firstGlow = mesh.vertices.size();
				for ( float a = 0; a < 6.2f; a += pi / 5 )
					box( { x + 113 * cosf( a ), 2500 + 113 * sinf( a ), 802 }, { 12, 12, 40 },
						 fixture::response( fixture::optics( resources::Fixture::PendantRing ).xyz, gold ),
						 Glass, false, 3 );
				gas( { x, 2500, 766 }, 2.2f, resources::Fixture::PendantRing, fixture::Role::Work, firstGlow );
			}
		}
		naveRoof( tint );
		if ( mortuary ) {
			place( "workshop", { 3700, 1710, 0 }, .8f, 2 );
			solid( { 3700, 1710, 200 }, { 229, 815, 400 } );
		} else {
			for ( int k = -8; k <= 8; k++ ) {
				float h = 513.f - std::abs( k ) * 31;
				spindle( { 3748.f, 2450.f + 41 * k, loft + 42 }, 16, 16, h, copper, Metal );
				spindle( { 3748.f, 2450.f + 41 * k, loft + 42 + h }, 14, 4, 42, iron, Metal );
			}
			solid( { 3748, 2450, loft + 275 }, { 66, 709, 550 } );
		}
		stairs( gallerySteps );
		if ( widow ) {
			// One hooded rail lamp at the eighth upright. Its light skims
			// the copper nosings, leaving the opposite wall in shadow.
			const V3 post = gallerySteps.start + V3{ 8 * tread, -153, 8 * rise };
			spindle( post + V3{ 0, 0, 87 }, 7, 4, 47, zinc, Metal );
			for ( float h : { 90.f, 123.f, 130.f } )
				spindle( post + V3{ 0, 0, h }, 9, 9, 4, copper, Metal );
			beam( post + V3{ 0, 0, 126 }, post + V3{ 0, -78, 126 }, 5, copper );
			beam( post + V3{ 0, 0, 90 }, post + V3{ 0, -62, 126 }, 4, zinc );
			bellLantern( post + V3{ 0, -78, 164 }, .42f );
		}
		// Gallery is open below. A separate flight-access zone in floor()
		// ensures a character in the nave cannot teleport onto the balcony.
		const size_t deck = mesh.vertices.size();
		box( { 3104, 3370, loft - 14 }, { 1552, 760, 28 }, oak, Wood, true );
		if ( widow ) {
			for ( size_t i = deck; i < mesh.vertices.size(); ++i ) {
				auto& v = mesh.vertices[i];
				if ( v.n.z > .99f ) {
					v.p.w = Marquetry;
					v.uv.xy = ( v.p.xy - origin.xy ) - V2{ 2328, 3370 };
				}
			}
			mourningScreen();
			choirDetail();
			organProspect();
		}
		box( { 3500, 2270, loft - 14 }, { 760, 1440, 28 }, oak, Wood, true );
		auto rail = [&]( V3 a, V3 b ) {
			const size_t shape = mesh.indices.size();
			beam( a + V3{ 0, 0, 96 }, b + V3{ 0, 0, 96 }, 11, copper );
			int n = int( simd_distance( a, b ) / 36 );
			for ( int i = 0; i <= n; i++ )
				box( a + ( b - a ) * ( float( i ) / n ) + V3{ 0, 0, 48 }, { 6, 6, 96 }, zinc, Metal );
			meshSolid( shape, ( a + b ) * .5f + V3{ 0, 0, 48 }, simd_abs( a - b ) + V3{ 9, 9, 98 } );
		};
		rail( V3{ 2328, 2990, loft }, V3{ 3120, 2990, loft } );
		// Retain the rail except between the actual access posts.
		const auto& c = choirCase;
		constexpr float opening = choirHardware.ladderPostOffsetCm + 4;
		rail( V3{ c.back, 2990, loft }, V3{ c.back, c.ladder + opening, loft } );
		rail( V3{ c.back, c.ladder - opening, loft }, V3{ c.back, c.end, loft } );
		rail( V3{ c.back, c.start, loft }, V3{ c.back, 1550, loft } );
		choirAccess();
		rail( V3{ 3120, 1550, loft }, V3{ 3880, 1550, loft } );
		rail( V3{ 2328, 2990, loft }, V3{ 2328, 3210, loft } );
		rail( V3{ 2328, 3530, loft }, V3{ 2328, 3750, loft } );
		if ( !widow )
			sconce( { 3730, 3580, loft + 206 } );
		sconce( { 3750, 1860, loft + 206 } );
		sconce( { 3270, 1320, 200 } );
		sconce( { 2200, 1320, 200 } );
		for ( float y : { 1540.f, 2960.f } ) {
			const size_t shape = mesh.indices.size();
			spindle( { 3110, y, 0 }, 53, 35, 382, ash );
			meshSolid( shape, { 3110, y, 188 }, { 82, 82, 376 } );
		}
	}
	// District-specific glasshouse, colonnade and opera theatre. Their
	// envelopes, door openings and central paths match the ORR1 placements.
	void landmark( int kind ) {
		if ( kind == 3 ) {
			chapel( true );
			return;
		}
		if ( kind == 2 ) {
			place( "garden", { 2500, 2610, 0 }, .9f );
			for ( float s : { -1.f, 1.f } ) {
				solid( { 2500, 2610 + s * 1456, 261 }, { 3240, 48, 522 } );
				for ( float t : { -1.f, 1.f } ) {
					solid( { 2500 + s * 1620, 2610 + t * 963, 248 }, { 49, 936, 496 } );
					place( "palm", { 2500 + s * 760, 2610 + t * 951, 0 }, .86f );
					solid( { 2500 + s * 760, 2610 + t * 951, 93 }, { 225, 218, 186 } );
				}
			}
			for ( float x : { 1430.f, 3570.f } )
				streetLamp( { x, 2610 - 484, 0 } );
		}
		if ( kind == 4 ) {
			for ( int i = -1; i <= 1; i++ ) {
				float x = 2500.f + 1210 * i;
				place( "station", { x, 2410, 0 }, 1, 1 );
				for ( float side : { -1.f, 1.f } )
					for ( int j = -2; j <= 2; j++ )
						solid( { x + 291.5f * j, 2410 + side * 163, 211 }, { 46, 46, 422 } );
			}
			for ( float y : { 3220.f, 3364.f, 3780.f, 3924.f } )
				box( { 2500, y, 4 }, { 3900, 8, 8 }, iron, Metal );
			for ( float x = 655; x < 4330; x += 73 )
				for ( float y : { 3292.f, 3852.f } )
					box( { x, y, 2 }, { 16, 223, 4 }, oak, Wood );
			for ( float x : { 842.f, 4014.f } )
				streetLamp( { x, 1881, 0 } );
		}
		if ( kind == 5 ) {
			place( "opera", { 2500, 2610, 0 }, .76f );
			for ( float s : { -1.f, 1.f } ) {
				solid( { 2500, 2610 + s * 1391, 660 }, { 3175, 148, 1320 } );
				solid( { 941, 2610 + s * 844, 660 }, { 86, 1078, 1320 } );
				gas( { 1600, 2610 + s * 254, 877 }, 2, resources::Fixture::StagePendant,
					 fixture::Role::Beacon );
				sconce( { 1028, 2610 + s * 448, 196 } );
			}
			solid( { 4051, 2610, 662 }, { 127, 2855, 1324 } );
			for ( int k = -4; k <= 4; k++ )
				gas( { 3978.f, 2610.f + k * 194, 22 }, .34f, resources::Fixture::Footlight,
					 fixture::Role::Warning, SIZE_MAX, V3{ -.8f, 0, .6f } );
		}
		if ( kind == 6 ) {
			// The Provost's suspended bell hangs clear of the ground.
			// Travellers can walk under its yoke to reach the rear court.
			for ( float side : { -1.f, 1.f } ) {
				V3 pier = { 1300, 2040 + side * 618, 0 };
				belfry( pier, 1910, soot, true );
				solid( pier + V3{ 0, 0, 940 }, { 372, 372, 1880 } );
				sconce( pier + V3{ -192, 0, 254 } );
				beam( pier + V3{ 0, 0, 894 }, { 1300, 2040, 1460 }, 68, copper );
				box( pier + V3{ 0, 0, 76 }, { 423, 421, 152 }, ash, Stone, true );
			}
			box( { 1300, 2040, 1424 }, { 186, 1290, 89 }, oak, Wood );
			box( { 1300, 2040, 1283 }, { 139, 127, 261 }, zinc, Metal );
			// Project the casting to the polygon at its open mouth. This
			// blocks the sky beneath it without filling the walkable nave.
			const V3 bell{ 1300, 2040, 484 };
			constexpr int sectors = 24;
			constexpr float mouth = 322;
			auto rim = []( int k ) {
				const float a = 2 * pi * k / sectors;
				return V3{ mouth * cosf( a ), mouth * sinf( a ), 0 };
			};
			for ( int i = 0; i < sectors; ++i )
				canopy( bell, rim( i ), rim( i + 1 ), true );
			spindle( bell, mouth, 244, 115, copper, Metal, sectors );
			spindle( { 1300, 2040, 599 }, 244, 176, 462, zinc, Metal, 24 );
			spindle( { 1300, 2040, 1061 }, 176, 39, 106, copper, Metal, 24 );
			spindle( { 1300, 2040, 467 }, 339, 339, 41, limestone, Metal, 24 );
			spindle( { 1300, 2040, 306 }, 70, 24, 102, copper, Metal );
			box( { 1300, 2040, 759 }, { 32, 32, 752 }, iron, Metal );
			place( "arch", { 3230, 2450, 0 } );
			for ( float s : { -1.f, 1.f } )
				solid( { 3230, 2450 + s * 575, 332 }, { 400, 272, 664 } );
			for ( int i = -1; i <= 1; i++ )
				streetLamp( { 2410, 2390.f + 886 * i, 0 } );
		}
	}
#include "Game/City/Botany.inl"
	// Lily Quay. The old customs basins form a chain along the east quay.
	// The iron footbridge is at street level. The canal is fenced, and no
	// part of the open water serves as an invisible walking surface.
	void warehouse( uint32_t seed, int range ) {
		const bool near = range < 2, close = range == 0;
		float height = 813.f + seed % 327;
		const float pump = pumpBay( seed );
		pumpHouse( seed, height, range, pump );
		const int watch = ( seed >> 24 ) % 3 == 0 ? 0 : ( seed & ( 1u << 22 ) ) ? 1 : -1;
		const V3 eaves{ 2500, 3990, height }, roof{ 3400, 863, 49 };
		const V3 deck = eaves + V3{ 0, 0, .5f * roof.z };
		const auto plan = arrangeStore( deck, pump );
		warehouseWalls( height, pump, watch, range, plan );
		if ( near )
			rainPanel( eaves, roof, slate, Slate );
		else
			box( eaves, roof, slate, Slate );
		warehouseLoft( deck, pump, range, plan );
		goodsGallery( plan, range );
		if ( near && watch )
			oriel( { 2500.f + watch * 1675.f, 3990, 460 }, watch );
		for ( int j = -4; j <= 4; j++ ) {
			float x = deck.x + j * resources::Factors::Canal.data.yard;
			houseWindow( { x, 3583, 371 }, false, -1, 99, 218, j % 3 != 1, close, range );
			factorsBay( x, range, plan.bays[j + 4], unsigned( j + 4 ) );
			wharfSeat( x, j, plan, range );
		}
	}
	void quay( uint32_t seed, bool close, const City::Reach& reach, const environment::Berth& berth ) {
		const V3 water{ 2500, 2535, City::Reach::datumCm };
		constexpr float kerb = 31.f;
		wetFaces( reach, kerb, City::Reach::copingCm, water.z - basinDepth );
		watercourse( reach );
		for ( float s : { -1.f, 1.f } ) {
			float curb = s < 0 ? reach.west : reach.east;
			const V3 endWall{ curb, 2535, -31 };
			const V3 bank{ .5f * ( reach.left + reach.right ), 2535 + 785 * s, -31 };
			bool linked = s < 0 ? reach.left == 0 : reach.right == span;
			if ( linked )
				bridgeEnd( curb, s, close );
			else
				bankWall( endWall - V3{ 0, 0, 91 }, { kerb, 1570, 270 }, V3{ -s, 0, 0 } );
			retainingWall( reach, s, kerb, water.z - basinDepth, true );
			if ( s < 0 ) {
				// On linked reaches the western edge is an open underpass.
				// Carry the paired fans round onto the solid southern return.
				const float inset = .5f * kerb + 4.5f, z = water.z - 4;
				const V3 south{ water.x, bank.y + inset, z };
				for ( int i = 0; i < 8; ++i ) {
					uint32_t h = hash( int( seed & 65535 ), i );
					float shift = -624.f + 351 * ( i / 2 ) + 68 * ( i % 2 ) + h % 23;
					const int away = i % 2 ? 1 : -1;
					if ( linked )
						yellowFlags( south + V3{ shift - 1240, 0, 0 }, { 0, 1, 0 }, h, close, -away );
					else
						yellowFlags( { curb + inset, water.y + shift, z }, { 1, 0, 0 }, h, close, away );
				}
				for ( float x : { -481.f, -372.f, -309.f } )
					yellowFlags( south + V3{ x, 0, 0 }, { 0, 1, 0 }, hash( int( seed & 65535 ), int( x ) ),
								 close );
			}
			const QuaySpace space( curb, s );
			const float cx = space.cx, gap = space.gap;
			// The walking exclusion spans open water. Free objects
			// instead see the kerbs, railing and actual deck.
			walkExclusion( { cx, 2535, 21 }, { gap, 1570, 144 } );
			contactBox( { 2500 + 201 * s, 2535, 49 }, { 9, 1570, 8 }, iron, Metal );
			railCap( { 2500 + 201 * s, 2535, 98 }, { 12, 1570, 9 }, copper );
			for ( int j = 0; j < 15; j++ )
				contactBox( { 2500 + 201 * s, 1779.f + j * 108, 50 }, { 8, 9, 103 }, iron, Metal );
			for ( float t : { -1.f, 1.f } ) {
				float y = 2535 + 785 * t;
				quayRail( space, y, s, linked, close ? 0 : 1 );
				if ( close )
					streetLamp( { 2500 + 258 * s, 2535 + 854 * t, 0 } );
			}
		}
		crossing( true );
		warehouse( seed, close ? 0 : 1 );
		handling( berth, close );
		if ( ( seed & 1 ) || reach.left == 805 )
			warmingBasket( { 1505, 1500, 0 }, -pi * .5f );
		// Occasional western stages. Preserve open east moorings
		// and the full width of the crossing for street traffic.
		if ( ( seed & 3 ) != 0 || reach.left == 805 )
			lighterStage( seed, close );
		staith( reach );
		bankMargins( reach, kerb, water.z );
		if ( reliefServed( reach ) )
			stormService();
		if ( reach.left > 0 ) {
			const V3 west{ reach.west - kerb * .5f, water.y, 0 };
			const V3 out{ -1, 0, 0 };
			const auto pocket = streetPocket( west, out, 495 );
			// Never cross a prior foot deposit or the old wrack at y=2187.
			edgeWash( pocket + V3{ 0, 115, 0 }, out, true );
			edgeWash( pocket + V3{ 0, pocket.y > 2440 ? -115.f : 228.f, 0 }, out, true );
			edgeWash( west - V3{ 0, 561, 0 }, out, true );
			wrack( west - V3{ 0, 348, 0 }, { -1, 0, 0 }, 84, Trap::Kerb );
		} else {
			const V3 out{ 0, -1, 0 }, south{ 1770, 1750 - kerb * .5f, 0 };
			wrack( south, out, 91, Trap::Kerb );
			edgeWash( south + V3{ 156, 0, 0 }, out, true );
			edgeWash( south - V3{ 177, 0, 0 }, out, true );
		}
	}
#include "Game/City/Monuments.inl"
	// A walled grave garden leaves east-west sightlines through the yews.
	// Rows have separate gates and a clear path along the middle.
	void cemetery( uint32_t seed, bool close ) {
		for ( float side : { -1.f, 1.f } ) {
			box( { 2500, 2570 + side * 1320, 94 }, { 3190, 48, 188 }, soot, Brick, true );
			box( { 2500, 2570 + side * 1320, 190 }, { 3208, 75, 14 }, ash );
			gardenMargins( side, seed, close );
			churchyardClefts( side );
			for ( float t : { -1.f, 1.f } ) {
				const auto c = yew::Tree::foot( side, t );
				const auto tree = yew::Tree::at( origin + c );
				const size_t shape = mesh.indices.size();
				tree.append( mesh, close, [&]( V3 offset, V3 n, V3 rgb, bool wood ) {
					return vertex( tree.world + offset, n, rgb, wood ? Wood : District );
				} );
				meshSolid( shape, c + V3{ 0, 0, 240 }, { 114, 114, 480 }, 0, Wood );
				yewFoot( c, tree.tile.index(), close );
			}
			for ( int row = 0; row < 2; row++ ) {
				float y = 2570.f + side * ( 411 + 474 * row );
				const int offering = hash( int( seed & 65535 ), int( side ) * ( 1 + row ) ) % 8;
				for ( int i = 0; i < 8; i++ ) {
					float x = 1120.f + i * 387;
					uint32_t s = hash( int( seed % 791 ) + row * 41, i * int( side ) );
					float h = 66.f + s % 87;
					const bool offered = i == offering || ( i == ( offering + 1 ) % 8 && s % 3 == 0 );
					const int phase = int( ( seed >> 9 ) & 3 ) + row + ( side < 0 ? 2 : 0 );
					const bool planted = !offered && ( ( i + phase ) % 4 < 2 );
					const auto care = hash( int( seed >> 16 ) + 17 * row, int( side ) * ( i + 1 ) );
					memorial( { x, y, 0 }, side, h, s, planted, close );
					gravePlanting( { x, y, 0 }, { 0, -side, 0 }, care, planted, close );
					if ( offered )
						tribute( { x, y, 30 }, side, s, close );
				}
			}
			streetLamp( { 2500 + side * 1472, 2570 + side * 189, 0 } );
		}
	}
#include "Game/City/Arcade.inl"
#include "Game/City/Mews.inl"
#include "Game/City/Frontages.inl"
#include "Game/City/Wharf.inl"
#include "Game/City/Rank.inl"
#include "Game/City/Terrace.inl"
	// Massing and small windows stay resident for a ring beyond the active
	// play cells, keeping fixed rooflines as the player approaches.
	void housing( int x, int y, uint32_t seed, int district, int range ) {
		const V3 plaster[] = { { .137f, .069f, .061f }, { .104f, .102f, .087f }, { .158f, .108f, .08f },
							   { .124f, .065f, .071f }, { .094f, .083f, .089f }, { .173f, .063f, .048f } };
		V3 body = plaster[district] * ( .8f + .035f * ( seed % 11 ) );
		bool detailed = range == 0;
		bool west = x == -1 && ( y == -1 || y == 0 );
		bool arcade = x == 0 && y == -1;
		float right = west ? 3440.f : 4280.f;
		float bottom = arcade ? 3500.f : 4280.f;
		float left = 700;
		float top = 1080;
		if ( ( west || arcade ) && range < 2 ) {
			if ( west ) {
				for ( int i = 0; i < 3; i++ ) {
					float v = 1590.f + i * 978;
					if ( arcade || ( y == -1 && i == 2 ) || ( y == 0 && i == 0 ) )
						place( y == 0 ? "ruin" : "house", { 3834, v, 0 }, .975f );
					else
						box( { 3834, v, 657 }, { 793, 983, 1314 }, body, Brick );
				}
				solid( { 3834, 2568, 628 }, { 793, 2934, 1256 } );
			}
			if ( arcade ) {
				place( "house", { 1210, 3860, 0 }, .955f, 1 );
				place( "ruin", { 2180, 3860, 0 }, .955f, 1 );
				place( "house", { 3150, 3860, 0 }, .955f, 1 );
				solid( { 2180, 3860, 708 }, { 2918, 792, 1416 } );
			}
		}
		if ( range >= 2 ) {
			right = 4280;
			bottom = 4280;
		}
		const Mews mews( seed, City::landUse( x, y ) == City::Use::Court );
		const int houses = mews.open ? 4 : 3;
		const unsigned order = west || arcade || mews.open ? 0u : estateOrder( x, y );
		const bool tower = terraceTower( seed );
		const auto court = City::forecourt( x, y );
		avenueTree( court, range );
		auto storeys = []( uint32_t spec ) { return 3 + int( ( spec >> 9 ) % 4 ); };
		const int middleFloors = court.side ? storeys( hash( x * 3 + 1, y ) ) : 0;
		const int mainBay = tower ? -1 : int( ( seed >> 19 ) % houses );
		for ( int bay = 0; bay < houses; ++bay ) {
			const int k = mews.open && bay >= 2 ? bay - 1 : bay;
			uint32_t spec = hash( x * 3 + k, y );
			float w = ( right - left ) / 3, cx = left + w * ( k + .5f );
			int floors = storeys( spec );
			float height = 144.f + floors * 327;
			V3 facade = body * ( .95f + ( spec % 7 ) * .04f );
			float a = top + terraceOffset( spec, false );
			float b = bottom - terraceOffset( spec, true );
			// Move the complete elevation before building walls, roof,
			// chimneys, door, occluder, runoff and the distant skyline.
			const bool cut = court.side && court.side == k - 1;
			const bool goods = court.side < 0 && k == 2;
			if ( cut ) {
				if ( court.end < 0 )
					a += court.depth;
				else
					b -= court.depth;
			}
			if ( mews.open ) {
				if ( k == 1 ) {
					if ( bay == 1 )
						b = mews.crossing.y - mews.halfCourt;
					else
						a = mews.crossing.y + mews.halfCourt;
				}
				mewsPassage( mews, k, { cx, ( a + b ) * .5f, 0 }, { w, b - a, height }, facade, range );
			} else if ( goods ) {
				goodsPassage( cx, a, b, w, height, facade, range );
			} else
				box( { cx, ( a + b ) * .5f, height * .5f }, { w, b - a, height }, facade, Brick, range < 2 );
			float ridge = height + 271.f + 43 * ( spec % 3 );
			const HouseRoof roof{ cx, a, b, w, height, ridge, facade };
			for ( float s : { -1.f, 1.f } ) {
				float edge = cx + s * roof.run();
				V3 p = { edge, a - 32, height }, q = { edge, b + 32, height };
				V3 r = { cx, b + 32, ridge }, t = { cx, a - 32, ridge };
				if ( range < 2 ) {
					canopy( p, q - p, t - p );
					catchment( p, q, t - p, 64u + 2u * unsigned( bay ) + unsigned( s > 0 ) );
				}
				if ( s > 0 )
					slateFace( p, q, r, t, slate );
				else
					slateFace( p, t, r, q, slate );
			}
			const int accent = bay == mainBay ? ( seed & 4096 ? 1 : -1 ) : 0;
			houseEnds( roof, accent, spec, range );
			houseStacks( roof, k, spec, range );
			const int firstFloor = range == 3 ? floors - 2 : 0;
			if ( range < 3 )
				box( { cx, ( a + b ) * .5f, height - 2 }, { w + 4, b - a + 76, 34 }, ash );
			if ( range < 2 && !mews.open && !goods ) {
				// The raised plinth stops at both reveals. The closed wall
				// remains the shared collision and weather surface.
				const float half = ( w + 12.f ) * .5f;
				for ( float sign : { -1.f, 1.f } )
					box( { cx + sign * ( half + 85 ) * .5f, ( a + b ) * .5f, 58 },
						 { half - 85, b - a + 54, 116 }, soot );
			}
			for ( int side : { -1, 1 } ) {
				if ( arcade && side > 0 )
					continue;
				float ySide = side < 0 ? a : b;
				for ( int j = firstFloor; j < floors; j++ )
					for ( int i = -1; i <= 1; i++ ) {
						if ( ( ( mews.open && k == 1 ) || goods ) && j == 0 && i == 0 )
							continue;
						if ( !mews.open && !i && !j && range < 2 ) {
							doorcase( { cx, ySide, 0 }, { 0, float( side ), 0 },
									  hash( int( spec % 811 ), side ), detailed );
							continue;
						}
						bool on = ( hash( x * 37 + i * 7 + k, y * 103 + side * 13 + j ) % 11 ) < 3;
						V3 p = { cx + w * .296f * i, ySide, j * 327.f + 133 };
						houseWindow( p, false, side, 64, 153, on, detailed && j < 3, range );
					}
			}
			float orielY = 0;
			for ( int side : { -1, 1 } ) {
				if ( ( side == 1 && ( k != 2 || west ) ) || ( side == -1 && k != 0 ) )
					continue;
				float u = side < 0 ? left : right;
				for ( int j = firstFloor; j < floors; j++ )
					for ( int i = 0; i < 7; i++ ) {
						if ( ( mews.open || goods ) && j == 0 && i == 3 )
							continue;
						V3 p = { u, a + ( i + .5f ) * ( b - a ) / 7, 133 + j * 327.f };
						if ( cut ) {
							// Four openings stay along the shorter flank. Two
							// turn the corner onto the exposed middle house.
							// Keep both possible oriel columns on the flank.
							if ( i == 3 )
								continue;
							const int start = court.end < 0 ? 0 : 5;
							if ( i == start || i == start + 1 ) {
								if ( j >= middleFloors )
									continue;
								p.x -= side * w;
								p.y = ( court.end < 0 ? a : b ) +
									  court.end * court.depth * ( 1 + i - start ) / 3.f;
							} else {
								const int column = i - ( court.end < 0 ? 2 : 0 ) - ( i > 3 );
								p.y = a + ( column + .5f ) * ( b - a ) * .25f;
							}
						}
						bool on = hash( seed % 997 + i, y * 13 + j ) % 5 == 1;
						if ( range < 2 && !west && !arcade && !on && j == 1 &&
							 side == ( ( seed & ( 1u << 25 ) ) ? 1 : -1 ) &&
							 i == ( ( seed & ( 1u << 26 ) ) ? 4 : 2 ) ) {
							orielY = p.y;
							oriel( p, side );
						} else
							houseWindow( p, true, side, 71, 158, on, detailed && j < 2, range );
					}
			}
			if ( order && range < 3 )
				estateFront( roof, k, order, range, orielY );
		}
		if ( tower )
			belfry( { left + 500, top + 681, 986 }, 2010 + float( seed % 1270 ), body, detailed, order );
	}
	// Follow the intrados from the right spring to the crown and down to
	// the left spring. Both halves rise vertically from the impost.
	static V3 archPoint( V3 spring, V3 across, float radius, float rise, float t ) {
		float s = 1 - std::abs( t );
		return spring - across * ( radius * t * ( 1 + s ) ) + V3{ 0, 0, rise * s * ( 1.24f - .24f * s ) };
	}
	void archRib( V3 spring, V3 across, float radius, float rise, float breadth, float depth, V3 colour,
				  int mat, int cuts, float parapet = 0, Reveal reveal = Reveal::Plain ) {
		const V3 back = simd_cross( V3{ 0, 0, depth }, across );
		auto point = [&]( int j, float offset ) {
			return archPoint( spring, across, radius + offset, rise + offset, float( j ) / cuts );
		};
		for ( int j = -cuts; j < cuts; j++ ) {
			V3 a = point( j, 0 ), b = point( j, breadth ), c = point( j + 1, breadth ), d = point( j + 1, 0 );
			V3 tint = colour * ( .82f + .055f * ( ( j + cuts ) * 3 % 5 ) );
			face( a, b, c, d, tint, mat );
			face( d + back, c + back, b + back, a + back, tint, mat );
			if ( reveal == Reveal::Plain )
				face( a, d, d + back, a + back, colour * .58f, mat );
			if ( parapet > 0 ) {
				V3 e = b, f = c;
				e.z = f.z = parapet;
				face( b, e, f, c, soot, Brick );
				face( c + back, f + back, e + back, b + back, soot, Brick );
			} else
				face( b, b + back, c + back, c, tint, mat );
		}
		if ( reveal != Reveal::Plain )
			arcadeReveal( reveal, spring, across, radius, rise, depth, cuts );
	}
#include "Game/City/Oculus.inl"
	// A recessed two-light window. The opaque backing serves as drawn
	// silk. A softer lower half leaves the iron and flowers in silhouette.
	void pairWindow( V3 sill, V3 across, float radius, float height, float rise, V3 silk, float power,
					 bool solidSill = false ) {
		V3 out = simd_cross( across, V3{ 0, 0, 1 } );
		V3 spring = sill + V3{ 0, 0, height };
		auto pane = [&]( V3 a, V3 b, V3 c, V3 d ) {
			auto first = mesh.vertices.size();
			face( a, b, c, d, silk, Glass );
			for ( size_t i = first; i < mesh.vertices.size(); ++i ) {
				auto& v = mesh.vertices[i];
				float h = ( v.p.z - origin.z - sill.z ) / height;
				float falloff = h < .82f ? .07f + 1.13f * h : .72f + 1.54f * ( 1 - h );
				if ( h > 1 )
					falloff = .72f - .47f * ( h - 1 ) * height / rise;
				v.c.w = power * falloff;
			}
		};
		for ( int j = 0; j < 3; j++ ) {
			constexpr float y[] = { 0, .34f, .82f, 1 };
			V3 a = sill + V3{ 0, 0, y[j] * height }, b = sill + V3{ 0, 0, y[j + 1] * height },
			   w = across * radius;
			pane( a - w, a + w, b + w, b - w );
		}
		tracery( spring, across, radius, rise, silk, pane );
		V3 lip = out * 38.f;
		archRib( spring + lip, across, radius, rise, 16, 39, ash, Stone, 6 );
		archRib( spring + lip + out * 4.f, across, radius + 12, rise + 12, 6, 7, limestone, Stone, 6 );
		V3 axis = simd_abs( across ), forward = simd_abs( out );
		for ( float side : { -1.f, 1.f } ) {
			V3 jamb = sill + across * ( side * ( radius + 8 ) ) + out * 18.f;
			box( jamb + V3{ 0, 0, height * .5f }, axis * 16.f + forward * 40.f + V3{ 0, 0, height }, ash );
			box( jamb + V3{ 0, 0, height }, axis * 25.f + forward * 54.f + V3{ 0, 0, 11 }, limestone );
			V3 stem = sill + across * ( side * radius * .5f ) + out * 9.f;
			archRib( stem + V3{ 0, 0, height }, across, radius * .5f - 2, rise * .51f, 4, 7, zinc, Metal, 4 );
			beam( stem, stem + V3{ 0, 0, height + rise * .50f }, 3, iron );
		}
		beam( sill + out * 13.f, spring + out * 13.f, 8, zinc );
		for ( float h : { .42f, .92f } ) {
			V3 c = sill + out * 10.f + V3{ 0, 0, height * h };
			beam( c - across * radius, c + across * radius, 4, iron );
		}
		box( sill + out * 23.f, axis * ( radius * 2 + 56 ) + forward * 57.f + V3{ 0, 0, 12 }, limestone, Stone,
			 solidSill );
	}
	void bellLantern( V3 c, float power ) {
		const auto firstGlow = mesh.vertices.size();
		fitting( designs::LampNear, designs::LampStreet, c );
		gas( c, power, resources::Fixture::WindsorMantle, fixture::Role::Threshold, firstGlow );
	}
#include "Game/Characters/Locomotion/Blind.inl"
	void florist() {
		// The projecting case wraps the boarded frontage of the terrace.
		box( { 1280, -668, 143 }, { 700, 278, 286 }, oak, Wood, true );
		box( { 1280, -516, 35 }, { 736, 108, 70 }, soot, Brick, true );
		box( { 1280, -515, 66 }, { 746, 121, 9 }, zinc, Metal );
		pairWindow( { 928, -641, 68 }, { 0, -1, 0 }, 83, 118, 71, { .96f, .48f, .21f }, .72f );
		for ( int j = 0; j < 2; j++ ) {
			float x = 1104.f + j * 352;
			pairWindow( { x, -526, 71 }, { -1, 0, 0 }, 141, 111, 82,
						j ? V3{ .91f, .34f, .11f } : V3{ .98f, .54f, .24f }, j ? .49f : 1.07f );
			// Buckets of long-stemmed lilies on the outside ledge.
			for ( int i = 0; i < 3; i++ ) {
				V3 pot = { x - 92 + 84 * i, -492, 77 };
				fitting( designs::BouquetNear, designs::BouquetStreet, pot, ( i - 1 ) * pi / 30.f );
			}
		}
		for ( float x : { 921.f, 1280.f, 1639.f } ) {
			spindle( { x, -468, 0 }, 15, 10, 262, zinc, Metal );
			for ( float z : { 6.f, 62.f, 241.f } )
				spindle( { x, -468, z }, 18, 17, 12, copper, Metal );
			beam( { x, -469, 220 }, { x, -390, 264 }, 7, zinc );
		}
		box( { 1280, -489, 278 }, { 782, 166, 29 }, iron, Metal );
		box( { 1280, -405, 285 }, { 784, 13, 6 }, copper, Metal );
		for ( float x : { 889.f, 1671.f } )
			beam( { x, -774, 337 }, { x, -382, 273 }, 13, zinc );
		const V3 fold = { 0, -194, 32 };
		for ( int i = 0; i < 14; ++i )
			blind( { 918.f + i * 56, -579, 310 }, { 28, 0, 0 }, fold, 32 + i, i % 2 != 0 );
		beam( { 1280, -468, 205 }, { 1280, -412, 205 }, 6, copper );
		bellLantern( { 1280, -414, 207 }, .72f );
	}
	void lanternSteps() {
		// Set the grille into the actual stair cheek. Leave the landing
		// and the full opening between the cheeks clear.
		for ( float y : { 550.f, 890.f } ) {
			const size_t rails = mesh.indices.size();
			box( { 1012, y, 146 }, { 1024, 8, 7 }, copper, Metal );
			box( { 1012, y, 110 }, { 1024, 5, 5 }, iron, Metal );
			meshSolid( rails, { 1012, y, 124 }, { 1024, 9, 49 } );
			for ( int i = 0; i <= 16; i++ ) {
				float x = 508.f + i * 63;
				V3 base = { x, y, 100 };
				if ( i % 4 == 0 ) {
					const size_t upright = mesh.indices.size();
					spindle( base, 11, 6, 54, zinc, Metal );
					spindle( base + V3{ 0, 0, 50 }, 11, 8, 6, copper, Metal );
					if ( i == 16 && y == 550 ) {
						spindle( base + V3{ 0, 0, 56 }, 8, 5, 36, iron, Metal );
						const V3 lamp{ x, y, 222 };
						bellLantern( lamp, 1.18f );
						meshSolid( upright, { x, y, 192 }, { 26, 26, 141 }, lamp.z );
					} else
						spindle( base + V3{ 0, 0, 56 }, 9, 1, 20, copper, Metal );
				} else
					box( base + V3{ 0, 0, 25 }, { 5, 5, 50 }, zinc, Metal );
				if ( i == 16 )
					continue;
				// Cast iron oval between each pair of uprights.
				for ( int j = 0; j < 8; j++ ) {
					auto loop = [&]( int k, float r ) {
						float a = k * pi / 4;
						return V3{ x + 31.5f + ( 29 + r ) * cosf( a ), y - 1, 128 + ( 16 + r ) * sinf( a ) };
					};
					face( loop( j, -2 ), loop( j, 2 ), loop( j + 1, 2 ), loop( j + 1, -2 ), iron, Metal );
					V3 back = { 0, 2, 0 };
					face( loop( j, -2 ) + back, loop( j + 1, -2 ) + back, loop( j + 1, 2 ) + back,
						  loop( j, 2 ) + back, iron, Metal );
				}
			}
		}
		for ( int j = 0; j < 8; j++ ) {
			float x = 564.f + j * 128;
			box( { x, 534, 42 }, { 125, 13, 84 }, j % 2 ? limestone : ash );
			if ( j == 0 || j == 2 || j == 6 )
				streetPocket( { x, 527.5f, 0 }, { 0, -1, 0 }, 125 );
			box( { x, 525, 46 }, { 101, 8, 57 }, soot, Stone );
			box( { x, 519, 46 }, { 90, 6, 46 }, slate, Slate );
			for ( float s : { -1.f, 1.f } )
				beam( { x - 22, 515, 46 }, { x, 515, 46 + s * 17 }, 5, copper );
			for ( float s : { -1.f, 1.f } )
				beam( { x + 22, 515, 46 }, { x, 515, 46 + s * 17 }, 5, copper );
		}
		solid( { 1012, 525, 42 }, { 1024, 30, 84 } );
		// Fill the bays between the original chapel buttresses. The
		// reveal is deep enough for the jamb to eclipse the silk in profile.
		for ( int j = 0; j < 5; j++ ) {
			float x = 1376.f + 462 * j;
			constexpr float intensity[] = { .22f, .83f, .09f, .48f, .11f };
			pairWindow( { x, 1166, 117 }, { 1, 0, 0 }, 151, 149, 147, j % 2 ? V3{ .96f, .39f, .15f } : teal,
						intensity[j] );
			V3 foot = { x - 231, 1091, 0 };
			const size_t shape = mesh.indices.size();
			spindle( foot, 44, 32, 407, ash );
			for ( float z : { 12.f, 92.f, 256.f, 392.f } )
				spindle( foot + V3{ 0, 0, z }, 45, 43, 16, limestone );
			meshSolid( shape, foot + V3{ 0, 0, 205 }, { 85, 85, 410 } );
		}
	}
	void brokenGallery() {
		// A former passage to the choir. The arched masonry survives,
		// while the timber landing and its parapet have fallen through.
		constexpr float x = 2610, spring = 228, radius = 435;
		const V3 across = { 0, -1, 0 };
		archRib( { x, 0, spring }, across, radius, 243, 67, 208, ash, Stone, 12, 558, Reveal::Gallery );
		for ( float side : { -1.f, 1.f } ) {
			V3 foot = { x + 104, side * 551, 0 };
			box( foot + V3{ 0, 0, 279 }, { 216, 141, 558 }, ash, Brick, true );
			box( foot + V3{ 0, -side * 70, 114 }, { 208, 92, 228 }, ash, Stone, true );
			box( foot + V3{ 0, 0, 39 }, { 262, 254, 78 }, soot, Brick, true );
			for ( float z : { 75.f, 209.f, 228.f, 515.f } )
				box( foot + V3{ 0, 0, z }, { 244, 247, 14 }, limestone );
			for ( float offset : { -94.f, 94.f } ) {
				V3 column = foot + V3{ offset, -75 * side, 0 };
				spindle( column, 36, 28, 222, ash );
				spindle( column + V3{ 0, 0, 207 }, 32, 46, 23, limestone );
			}
			V3 frame = { side < 0 ? x - 13 : x + 221, 0, spring };
			archRib( frame, across * ( -side ), radius, 243, 16, 16, limestone, Stone, 12 );
			archRib( frame, across * ( -side ), radius + 52, 295, 16, 16, ash, Stone, 12 );
			// The spandrels retain a few panes of the choir's blue glass.
			V3 rose = { x - 20, side * 423, 469 };
			auto petal = [&]( int j, float r ) {
				return rose + V3{ 0, -r * cosf( j * pi / 8 ), r * sinf( j * pi / 8 ) };
			};
			for ( int j = 0; j < 16; j++ ) {
				V3 a = petal( j, 41 ), b = petal( j + 1, 41 ), c = petal( j + 1, 54 ), d = petal( j, 54 );
				face( a, d, c, b, j % 2 ? limestone : ash, Stone );
				face( d, d + V3{ 21, 0, 0 }, c + V3{ 21, 0, 0 }, c, ash, Stone );
				face( rose, a, b, rose, j % 2 ? teal : V3{ .28f, .43f, .44f }, Glass, j % 4 ? .63f : .23f );
				if ( j % 2 == 0 )
					beam( rose - V3{ 2, 0, 0 }, a - V3{ 2, 0, 0 }, 5, iron );
			}
			const size_t shape = mesh.indices.size();
			spindle( foot + V3{ -146, 0, 12 }, 33, 23, 180, limestone );
			box( foot + V3{ -146, 0, 13 }, { 80, 80, 26 }, ash, Stone, true );
			meshSolid( shape, foot + V3{ -146, 0, 96 }, { 60, 60, 192 } );
			if ( side < 0 ) {
				beam( foot + V3{ -146, 0, 169 }, foot + V3{ -215, 0, 203 }, 9, zinc );
				bellLantern( foot + V3{ -215, 0, 229 }, 1.07f );
			} else
				spindle( foot + V3{ -146, 0, 192 }, 32, 1, 92, zinc, Metal );
			box( foot + V3{ 0, 0, 585 }, { 182, 181, 146 }, ash, Stone );
			spindle( foot + V3{ 0, 0, 648 }, 109, 8, 313, zinc, Metal );
			box( foot + V3{ 0, 0, 960 }, { 9, 9, 92 }, copper, Metal );
			// Broken rail and weathered boards on the deck.
			float end = side < 0 ? 215.f : 95.f;
			for ( float y = 520; y > end; y -= 64 ) {
				box( { x, side * y, 606 }, { 12, 12, 79 }, iron, Metal );
				spindle( { x, side * y, 644 }, 11, 2, 34, copper, Metal );
			}
			beam( { x, side * 520, 645 }, { x, side * end, 645 }, 10, copper );
			beam( { x, side * end, 645 }, { x, side * ( end - 70 ), 601 }, 8, iron );
			for ( int k = 0; k < 3; k++ )
				beam( { x + 14, side * ( 489 + 33 * k ), 579 },
					  { x - 57 - k * 47, side * ( 473 + 37 * k ), 643 + k * 19.f }, 18, oak, Wood );
		}
		box( { x + 104, 0, 557 }, { 263, 1290, 31 }, ash, Stone, true );
		cladding( { x + 104, 0, 576 }, { 267, 1282, 9 }, zinc, Metal );
		// A keystone in relief and a chain with the original bell.
		box( { x - 10, 0, 516 }, { 64, 62, 77 }, limestone, Stone );
		beam( { x - 20, 0, 478 }, { x - 20, 0, 421 }, 5, copper );
		V3 bell = { x - 20, 0, 358 };
		spindle( bell, 49, 34, 18, copper, Metal, 12 );
		spindle( bell + V3{ 0, 0, 18 }, 34, 23, 37, zinc, Metal, 12 );
		spindle( bell + V3{ 0, 0, 55 }, 23, 6, 11, copper, Metal, 12 );
		spindle( bell - V3{ 0, 0, 12 }, 7, 12, 14, iron, Metal );
		// A stepped ceiling follows the soffit for the raised camera.
		for ( int j = 0; j < 8; j++ ) {
			V3 a = archPoint( { x, 0, spring }, across, radius, 243, float( j ) / 8 );
			V3 b = archPoint( { x, 0, spring }, across, radius, 243, float( j + 1 ) / 8 );
			for ( float s : { -1.f, 1.f } )
				solid( { x + 104, s * ( a.y + b.y ) * .5f, ( b.z + 555 ) * .5f },
					   { 208, b.y - a.y, 555 - b.z } );
		}
		solid( bell + V3{ 0, 0, 31 }, { 91, 96, 65 } );
	}
	void eastPassage( int range ) {
		const bool near = range < 2;
		// An enclosed upper crossing on the next stretch of Bell Street.
		// It spans the stairwell and sits within the two existing terraces.
		box( { 2270, 209, 708 }, { 296, 2140, 368 }, ash, Brick, near );
		auto bay = []( int j ) { return std::clamp( -673.f + j * 282, -620.f, 980.f ); };
		const V3 bed{ 2270, 209, 522 };
		crossingBed( bed, V3{ 366, 2140, 32 }, range, bay );
		crossingFrame( bed, range, bay );
		cladding( { 2270, 209, 896 }, { 382, 2140, 39 }, slate, Slate, near );
		for ( float side : { -1.f, 1.f } ) {
			float x = 2270 + 148 * side;
			// The receiving terraces can project to -720 and +1080 cm.
			// Keep a metre from each face for glass, dress and a joint.
			for ( int j = 0; j < 7; ++j ) {
				houseWindow( { x, bay( j ), 592 }, true, int( side ), 74, 164, j == 1 || j == 2 || j == 5,
							 false, range );
				if ( near && j )
					box( { x + side * 6, .5f * ( bay( j - 1 ) + bay( j ) ), 710 }, { 46, 31, 356 }, soot,
						 Stone );
			}
		}
	}
	void signAndChimney() {
		V3 foot = { 1850, -719, 0 };
		const V3 clay = { .229f, .074f, .044f };
		box( foot + V3{ 0, 0, 331 }, { 167, 156, 662 }, clay, Brick, true );
		for ( float z : { 41.f, 228.f, 559.f, 642.f } )
			box( foot + V3{ 0, 0, z }, { 186, 177, 27 }, soot, Brick );
		for ( int i = 0; i < 3; i++ ) {
			V3 base = foot + V3{ 51.f * ( i - 1 ), 0, 660 };
			float h = 89.f - i * 16;
			spindle( base, 23, 16, h, clay, Brick );
			spindle( base + V3{ 0, 0, h }, 20, 24, 12, soot, Brick );
			outlet( base + V3{ 0, 0, h + 12 }, 13, City::Source::Hearth );
		}
		// A hanging guild sign cut with an eight-petal lily. The two
		// faces have their own enamel inlay, visible from either approach.
		beam( { 1850, -665, 377 }, { 1850, -309, 377 }, 11, zinc );
		beam( { 1850, -465, 377 }, { 1850, -668, 478 }, 8, iron );
		const size_t shape = mesh.indices.size();
		V3 c = { 1850, -397, 286 };
		for ( float s : { -1.f, 1.f } ) {
			beam( c + V3{ 0, s * 33, 47 }, c + V3{ 0, s * 33, 91 }, 4, copper );
			auto at = [&]( float i, float r, float depth ) {
				return c + V3{ s * depth, s * r * cosf( i * pi / 8 ), r * sinf( i * pi / 8 ) };
			};
			for ( int i = 0; i < 16; i++ ) {
				face( at( i, 0, 5 ), at( i, 60, 5 ), at( i + 1, 60, 5 ), at( i, 0, 5 ), zinc, Metal );
				face( at( i, 52, 6 ), at( i, 59, 6 ), at( i + 1, 59, 6 ), at( i + 1, 52, 6 ), copper, Metal );
				if ( i % 2 == 0 )
					face( at( i, 4, 6 ), at( i - .87f, 21, 6 ), at( i, 45, 6 ), at( i + .87f, 21, 6 ), gold,
						  Metal, .36f );
				if ( s > 0 )
					face( at( i, 60, -5 ), at( i + 1, 60, -5 ), at( i + 1, 60, 5 ), at( i, 60, 5 ), iron,
						  Metal );
			}
		}
		meshSolid( shape, c, { 10, 120, 120 } );
	}
#include "Game/City/Gutter.inl"
#include "Game/City/Fanlight.inl"
	void bellStreet() {
		florist();
		lanternSteps();
		brokenGallery();
		signAndChimney();
		mourningFlorist();
		place( "arch", { -880, 0, 0 } );
		for ( float side : { -1.f, 1.f } )
			solid( { -880, side * 575, 332 }, { 400, 272, 664 } );
		streetLamp( { 385, -470, 0 } );
		warmingBasket( { 663, -489, 0 }, pi * .5f );
		streetLamp( { -475, 420, 0 } );
		streetLamp( { -1420, -490, 0 } );
		streetLamp( { -2650, 435, 0 } );
		streetLamp( { -4020, -447, 0 } );
		fanlight( { -881, 0, 472 } );
		gas( { -840, 0, 533 }, 1.65f, resources::Fixture::LeadedFan, fixture::Role::Beacon );
		place( "stall", { -1728, -494, 0 }, .9f, 1 );
		solid( { -1728, -494, 124 }, { 270, 188, 248 } );
		warmingBasket( { -1988, -479, 0 }, pi * .5f );
		// Iron channels guide the eye to the lamplit tunnel.
		for ( float y : { -361.f, 361.f } ) {
			box( { 370, y, .21f }, { 4720, 9, .42f }, iron, Metal );
			for ( int j = 0; j < 39; j++ )
				box( { -1940.f + j * 122, y, .51f }, { 26, 12, .3f }, copper, Metal );
			const float side = y < 0 ? -1.f : 1.f;
			gutterRun( 288, side, hash( 0, int( side ) ), true );
		}
	}
	void parcel( int x, int y, int range ) {
		origin = { x * span, y * span, 0 };
		detail = range;
		uint32_t seed = hash( x, y );
		int district = region( x, y );
		int special = landmarkAt( x, y );
		const auto use = City::landUse( x, y );
		bool hall = hasChoir( x, y );
		bool dock = use == City::Use::Quay;
		bool graves = use == City::Use::Cemetery;
		const auto reach = City::reach( x, y );
		const auto berth = dock ? environment::Berth::at( x, y, reach ) : environment::Berth{};
		// Carry the same pavement under the outer buildings. A thinner
		// atmosphere exposes the gap left by stopping the ground at LOD 2.
		street( range < 2, reach, graves, seed );
		subscribers( x, y, use, range );
		if ( range < 2 ) {
			underground( range == 0, dock );
			waterworks( range, dock && berth.use == environment::Berth::Use::Lift );
			if ( x == 0 && y == 0 )
				bellStreet();
			else if ( x != -1 || y != 0 ) {
				streetLamp( { 545, 452, 0 } );
				if ( !dock )
					streetPocket( { 1050, 540, 0 }, { 0, -1, 0 }, 750 );
			}
		}
		if ( x == 1 && y == 0 )
			eastPassage( range );
		if ( range < 2 ) {
			streetLamp( { 3470, 504, 0 } );
			if ( special ) {
				landmark( special );
				return;
			}
			if ( hall ) {
				parishWell();
				chapel( false, x == City::choirX && y == City::choirY );
				return;
			}
			if ( dock ) {
				countingHouses( reach, range );
				quay( seed, range == 0, reach, berth );
				return;
			}
			if ( graves ) {
				cemetery( seed, range == 0 );
				return;
			}
		}
		if ( range == 2 ) {
			// The section beyond the resident walkable grid is in
			// darkness. Terminate the four sightlines in the next
			// unloaded barrel. This occluder has no collision or lights.
			for ( float seam : { 0.f, span } ) {
				constexpr float low = lower - 16, high = lower + 370;
				face( { seam, 2230, low }, { seam, 2770, low }, { seam, 2770, high }, { seam, 2230, high },
					  V3{}, District );
				face( { 3390, seam, low }, { 3930, seam, low }, { 3930, seam, high }, { 3390, seam, high },
					  V3{}, District );
			}
		}
		if ( graves )
			return;
		if ( dock ) {
			countingHouses( reach, range );
			quayRailDistance( reach, range );
			staith( reach );
			warehouse( seed, range );
			handling( berth, false );
			return;
		}
		if ( hall ) {
			chapel( special == 3 );
			return;
		}
		if ( special ) {
			box( { 2500, 2500, 572 }, { 2840, 2620, 1144 }, ash, Brick );
			return;
		}
		// The western approach already carries the arch, market cart and lamps.
		if ( range < 2 && ( x != -1 || y != 0 ) )
			gutterRun( 874.f + seed % 2431, 1, seed, false );
		housing( x, y, seed, district, range );
		if ( City::cabRank( x, y ) )
			rankShelter( range );
	}
};

void City::appendSkyline( Mesh& mesh, int x, int y ) {
	// Scenery only. Never commit contacts or fixtures to the simulated district.
	Record isolated;
	Mason{ isolated, districtKit(), mesh }.parcel( x, y, 3 );
}

const char* City::district( V3 pos ) {
	if ( pos.z < -558 )
		return "The Black Conduit";
	if ( pos.z < -64 )
		return "Blind Cistern";
	if ( std::abs( pos.x - 550000 ) < 4100 && std::abs( pos.y + 300000 ) < 4100 )
		return "The Provost's Carillon";
	if ( pos.x >= 1080 && pos.x < 3920 && pos.y > 1210 && pos.y < 3790 )
		return pos.z > 250 ? "Choir Gallery" : "Chapel of Lost Hours";
	static constexpr const char* names[] = { "Bell Street",		"Lily Quay",	  "Winter Gardens",
											 "Vale's Mortuary", "Flower Station", "Vesper's Opera" };
	return names[region( int( std::floor( pos.x / span ) ), int( std::floor( pos.y / span ) ) )];
}

City::City( const ::game::orra::city::CityConfig& settings )
	: cameraClearanceCm( settings.cameraClearanceCm ), travelHeightCm( settings.standingTravelCm ),
	  bellStrength( settings.bellWindowStrength ), choirStrength( settings.choirWindowStrength ) {}

City::Cell City::locate( V3 centre ) {
	if ( !std::isfinite( centre.x ) || !std::isfinite( centre.y ) )
		throw std::invalid_argument( "Non-finite city streaming centre" );
	return { int( std::round( std::clamp( centre.x, -xLimit, xLimit ) / ( span * .5f ) ) ),
			 int( std::round( std::clamp( centre.y, -yLimit, yLimit ) / ( span * .5f ) ) ) };
}

void City::select( Cell cell ) {
	// Pin the active window, then find all hits in the previous one before
	// assigning any slots. A miss early in a row must not evict a later hit.
	constexpr int reach = 10; // half blocks from the centre to a parcel centre
	static_assert( capacity == 2 * ( reach + 1 ) * ( reach + 1 ) );
	cache.resize( capacity );
	pending.clear();
	pending.reserve( capacity / 2 );
	std::array<bool, capacity> keep{};
	for ( const auto& p : active )
		keep[p.slot] = true;
	auto [cx, cy] = cell;
	for ( int y = cy / 2 - 6; y <= cy / 2 + 6; y++ )
		for ( int x = cx / 2 - 6; x <= cx / 2 + 6; x++ ) {
			if ( x < -200 || x >= 200 || y < -150 || y >= 150 )
				continue;
			int dist = std::max( std::abs( 2 * x + 1 - cx ), std::abs( 2 * y + 1 - cy ) );
			if ( dist > reach )
				continue;
			int lod = dist <= 1 ? 0 : dist <= 3 ? 1 : dist <= 5 ? 2 : 3;
			// Use the corner nearest world zero. In western and southern
			// parcels the opposite corner loses low bits near the axes.
			V3 origin = { ( x + ( x < 0 ) ) * span, ( y + ( y < 0 ) ) * span, 0 };
			Parcel p{ x, y, lod, capacity, origin, {}, {} };
			for ( const auto& entry : cache ) {
				const auto& old = entry.parcel;
				if ( entry.valid && old.x == x && old.y == y && old.lod == lod ) {
					p = old;
					keep[p.slot] = true;
					break;
				}
			}
			pending.push_back( p );
		}
	for ( size_t i = 0; i < capacity; ++i )
		if ( !keep[i] )
			cache[i].valid = false;
	size_t slot = 0;
	for ( auto& p : pending ) {
		if ( p.slot != capacity )
			continue;
		while ( keep[slot] )
			++slot;
		p.slot = slot++;
	}
}

void City::generate( std::span<PageBuild> pages ) {
	// Distinct pending parcels and cache slots. Only publish after join.
	if ( !jobs::parallelFor( pages.size(), 1, [&]( size_t i ) {
			 auto& page = pages[i];
			 build( *page.parcel, page.mesh );
		 } ) )
		throw std::runtime_error( "Interrupted city generation" );
}

void City::build( Parcel& p, Mesh& scratch ) {
	const Kit& kit = districtKit();
	auto& entry = cache[p.slot];
	entry.walls.clear();
	entry.wallSurface.clear();
	entry.exclusions.clear();
	entry.guards.clear();
	entry.roofs.clear();
	entry.bounds.clear();
	entry.outlets.clear();
	entry.relief = {};
	entry.lifted.vertices.clear();
	entry.lifted.indices.clear();
	entry.hinges.clear();
	entry.waterEdges.clear();
	entry.catchments.clear();
	entry.drips.clear();
	entry.falls.clear();
	entry.treads.clear();
	entry.flights.clear();
	entry.sites.clear();
	entry.lights.clear();
	entry.fixtures.clear();
	entry.placement.clear();
	scratch.vertices.clear();
	scratch.indices.clear();
	Mason mason{ entry, kit, scratch };
	mason.parcel( p.x, p.y, p.lod );
	for ( auto& g : entry.guards ) {
		g.low -= p.origin;
		g.high.xyz -= p.origin;
	}
	for ( auto& e : entry.waterEdges ) {
		e.a -= p.origin;
		e.b -= p.origin;
		e.topA -= p.origin;
		e.topB -= p.origin;
	}
	for ( auto& h : entry.hinges ) {
		h.pivot -= p.origin;
		h.centre -= p.origin;
		h.grip -= p.origin;
	}
	for ( auto& outlet : entry.outlets )
		outlet.centre -= p.origin;
	// Surveyed edges stay in their centimetre frame. Existing city
	// courses and stamps retain the original projection arithmetic.
	if ( !scratch.vertices.empty() ) {
		mason.surveyed.rebase( scratch, mason.origin, p.origin, p.low, p.high );
		// Allow a centimetre for roundoff at the remote district boundaries.
		p.low -= 1.f;
		p.high += 1.f;
	}
}

namespace {
// World tiles wrap every 327.68 m, longer than the active 4 x 4 blocks.
// The distant Bell gate and queries outside the resident window can alias.
// Aliasing only adds candidates. Every test still uses world coordinates.
constexpr int shelterSide = 64, shelterBins = shelterSide * shelterSide;
int shelterTile( float cm ) {
	return int( std::floor( cm / 512.f ) );
}
unsigned shelterBin( int x, int y ) {
	return ( unsigned( y ) % shelterSide ) * shelterSide + unsigned( x ) % shelterSide;
}
} // namespace

void City::indexShelters() {
	// Count all overlaps, then fill backwards using the cumulative ends
	// as cursors. Each shape can occur at most once per wrapped tile.
	if ( roofs.size() + shelters.size() > UINT32_MAX / shelterBins )
		throw std::length_error( "City shelter index exceeds 32-bit storage" );
	shelterOffsets.assign( shelterBins + 1, 0 );
	auto visit = [&]( auto emit ) {
		uint32_t id = 0;
		auto add = [&]( V2 low, V2 high, float pad ) {
			const int x0 = shelterTile( low.x - pad ), y0 = shelterTile( low.y - pad );
			const int x1 = std::min( x0 + shelterSide - 1, shelterTile( high.x + pad ) );
			const int y1 = std::min( y0 + shelterSide - 1, shelterTile( high.y + pad ) );
			for ( int y = y0; y <= y1; ++y )
				for ( int x = x0; x <= x1; ++x )
					emit( shelterBin( x, y ), id );
			++id;
		};
		for ( const auto& r : roofs ) {
			// Invert the actual membership basis. The fourth corner only
			// exists for a parallelogram. Bound cancellation in the two
			// float dot products, with another cm for world rounding.
			const double det = double( r.u.x ) * r.v.y - double( r.u.y ) * r.v.x;
			if ( !std::isfinite( det ) || det == 0. )
				throw std::logic_error( "Invalid shelter basis" );
			const float scale = float( 1. / det );
			const V2 a = V2{ r.v.y, -r.v.x } * scale, b = V2{ -r.u.y, r.u.x } * scale;
			const float reach = simd_reduce_max( simd_abs( a ) + simd_abs( b ) );
			const float norm =
				std::max( simd_reduce_add( simd_abs( r.u ) ), simd_reduce_add( simd_abs( r.v ) ) );
			const float error = 1.e-6f * reach * norm;
			if ( !( error < .5f ) ) {
				// An ill-conditioned plane cannot safely reject a tile.
				for ( unsigned i = 0; i < shelterBins; ++i )
					emit( i, id );
				++id;
				continue;
			}
			const V2 corner = r.triangle ? V2{} : a + b;
			const V2 low = simd_min( simd_min( a, b ), simd_min( V2{}, corner ) );
			const V2 high = simd_max( simd_max( a, b ), simd_max( V2{}, corner ) );
			add( r.origin.xy + low, r.origin.xy + high, 1.f + error * reach );
		}
		for ( const auto& b : shelters )
			add( b.low, b.high, b.radius + 1.f );
	};
	visit( [&]( unsigned bin, uint32_t ) { ++shelterOffsets[bin]; } );
	for ( size_t i = 1; i < shelterOffsets.size(); ++i )
		shelterOffsets[i] += shelterOffsets[i - 1];
	shelterIds.resize( shelterOffsets.back() );
	visit( [&]( unsigned bin, uint32_t id ) { shelterIds[--shelterOffsets[bin]] = id; } );
}

bool City::covered( V3 p ) const {
	if ( shelterOffsets.empty() )
		return false;
	const unsigned bin = shelterBin( shelterTile( p.x ), shelterTile( p.y ) );
	for ( uint32_t i = shelterOffsets[bin]; i < shelterOffsets[bin + 1]; ++i ) {
		const auto id = shelterIds[i];
		if ( id < roofs.size() ? roofs[id].above( p ) : shelters[id - roofs.size()].above( p ) )
			return true;
	}
	return false;
}

// A continuous piece is counted once in plan, never once per material
// layer. The committed shelter index includes the neighbouring pages.
// Re-evaluate on publication only. No receiver lookup in idle frames.
void City::indexDrips() {
	for ( const auto& p : pending ) {
		auto& page = cache.at( p.slot );
		page.drips.clear();
		page.falls.clear();
		for ( const auto& pitch : page.catchments ) {
			const V3 a = pitch.bottom, e = pitch.edge, u = pitch.uphill;
			const int nx = std::clamp( int( std::ceil( simd_length( e.xy ) / 55.f ) ), 2, 48 );
			const int ny = std::clamp( int( std::ceil( simd_length( u.xy ) / 55.f ) ), 2, 32 );
			unsigned open = 0, sumX = 0, sumY = 0;
			for ( int i = 0; i < nx; ++i )
				for ( int j = 0; j < ny; ++j ) {
					auto sky = a + e * ( ( i + .5f ) / nx ) + u * ( ( j + .5f ) / ny );
					sky.z += .25f;
					if ( !covered( sky ) ) {
						++open;
						// Twice the sample index to retain exact cell centres.
						sumX += 2 * i + 1;
						sumY += 2 * j + 1;
					}
				}
			if ( !open )
				continue;
			const float area = std::abs( e.x * u.y - e.y * u.x ) * .0001f * ( float( open ) / ( nx * ny ) );
			// Leave a half centimetre clear of the physical edge. The
			// distribution of water across it belongs to the fluid solver.
			const V3 clear = simd_make_float3( simd_normalize( u.xy ) * .5f, .5f );
			const V3 first = pitch.lipA - p.origin - clear, last = pitch.lipB - p.origin - clear;
			const auto top = a - p.origin;
			const auto sample =
				top + e * ( float( sumX ) / ( 2 * nx * open ) ) + u * ( float( sumY ) / ( 2 * ny * open ) );
			page.drips.push_back( { first, last, area, pitch.id, u, top, e, sample } );
			if ( pitch.waterBoundary != UINT32_MAX ) {
				const V3 mouth = ( ( pitch.lipA - p.origin ) + ( pitch.lipB - p.origin ) ) * .5f;
				page.falls.push_back( { pitch.id, pitch.waterBoundary, mouth, pitch.tangent } );
			}
		}
	}
}
void City::indexBoundaries() {
	// Work in the same parcel-local centimetres as Physics/District. A
	// rendering origin can be the opposite corner in a negative parcel.
	constexpr int pitch = int( block ) / StaticTile::centimetres;
	static_assert( pitch * StaticTile::centimetres == block );
	constexpr int west = -StaticTile::halfWidth, east = StaticTile::halfWidth - 1;
	constexpr int south = -StaticTile::halfDepth, north = StaticTile::halfDepth - 1;
	struct Rect {
		int left, bottom, right, top;
	};
	auto walk = [&]( auto emit ) {
		// Fill from the back so each range ends up in source order, even
		// when a worker finished later or a cache slot was reassigned.
		for ( auto it = pending.rbegin(); it != pending.rend(); ++it ) {
			if ( it->lod > 1 )
				continue;
			const auto records = boundaries( *it );
			if ( records.size() > BoundaryPage::indexMask + 1u )
				throw std::length_error( "Too many physical boundaries in one parcel" );
			const int x = it->x * pitch, y = it->y * pitch;
			for ( size_t i = records.size(); i-- > 0; ) {
				const auto& b = records[i];
				// A minimum on the seam touches the tile below as well.
				// ceil(low / 100) - 1 = -floor(-low / 100) - 1.
				const auto neg = StaticTile::at( b.half.xy - b.centre.xy );
				const auto high = StaticTile::at( b.centre.xy + b.half.xy );
				const Rect r{ std::max( west, x - neg.x - 1 ), std::max( south, y - neg.y - 1 ),
							  std::min( east, x + high.x ), std::min( north, y + high.y ) };
				if ( r.left <= r.right && r.bottom <= r.top )
					emit( r, ( uint32_t( it->slot ) << BoundaryPage::indexBits ) | uint32_t( i ) );
			}
		}
	};
	Rect extent{ east, north, west, south };
	size_t refs = 0;
	walk( [&]( Rect r, uint32_t ) {
		extent.left = std::min( extent.left, r.left );
		extent.bottom = std::min( extent.bottom, r.bottom );
		extent.right = std::max( extent.right, r.right );
		extent.top = std::max( extent.top, r.top );
		refs += size_t( r.right - r.left + 1 ) * ( r.top - r.bottom + 1 );
	} );
	if ( !refs ) {
		boundaryPage.reset();
		return;
	}
	const int width = extent.right - extent.left + 1, height = extent.top - extent.bottom + 1;
	const size_t directory = size_t( width ) * height + 1;
	if ( directory + refs > UINT32_MAX )
		throw std::length_error( "Static boundary page exceeds 32-bit storage" );
	auto page = std::make_shared<BoundaryPage>();
	page->first = { extent.left, extent.bottom };
	page->width = width;
	page->height = height;
	auto& words = page->words;
	words.resize( directory + refs );
	auto tiles = [&]( auto emit ) {
		walk( [&]( Rect r, uint32_t ref ) {
			for ( int y = r.bottom; y <= r.top; ++y ) {
				int cell = ( y - extent.bottom ) * width + r.left - extent.left;
				for ( int x = r.left; x <= r.right; ++x )
					emit( cell++, ref );
			}
		} );
	};
	// Counts become exclusive ends, then starts. The untouched final
	// offset is the sentinel. Copies of a city share the published page.
	tiles( [&]( int cell, uint32_t ) { ++words[cell]; } );
	words[0] += uint32_t( directory );
	for ( size_t i = 1; i < directory; ++i )
		words[i] += words[i - 1];
	tiles( [&]( int cell, uint32_t ref ) { words[--words[cell]] = ref; } );
	boundaryPage = std::move( page );
}

void City::commit( Cell cell ) {
	// Contact and illumination follow the same row-major order even when
	// slot order changes after crossing a seam or travelling to a landmark.
	walls.clear();
	roofs.clear();
	treads.clear();
	flights.clear();
	sites.clear();
	lights.clear();
	fixtures.clear();
	placement.clear();
	windowLoaded.reset();
	bool residentGate = false;
	for ( const auto& p : pending ) {
		// The two chapels are farther apart than the entire resident set.
		if ( p.lod < 2 ) {
			if ( p.x == 0 && p.y == 0 ) {
				windowLoaded = bellWindow;
				windowLoaded->strength = bellStrength;
				residentGate = true;
			}
			if ( p.x == choirX && p.y == choirY ) {
				windowLoaded = choirWindow;
				windowLoaded->strength = choirStrength;
			}
		}
		auto& entry = cache[p.slot];
		entry.parcel = p;
		entry.valid = true;
		entry.wallBegin = uint32_t( walls.size() );
		walls.insert( walls.end(), entry.walls.begin(), entry.walls.end() );
		roofs.insert( roofs.end(), entry.roofs.begin(), entry.roofs.end() );
		treads.insert( treads.end(), entry.treads.begin(), entry.treads.end() );
		flights.insert( flights.end(), entry.flights.begin(), entry.flights.end() );
		sites.insert( sites.end(), entry.sites.begin(), entry.sites.end() );
		entry.lightBegin = uint32_t( lights.size() );
		placement.insert( placement.end(), entry.placement.begin(), entry.placement.end() );
		lights.insert( lights.end(), entry.lights.begin(), entry.lights.end() );
		fixtures.insert( fixtures.end(), entry.fixtures.begin(), entry.fixtures.end() );
	}

	// An open railing stops the capsule but admits light and camera
	// rays between posts. Match its height along the sloped stair so
	// the nave remains traversable immediately underneath the stone.
	// Drop bands used only by locomotion and any walls starting below
	// the underground cut. The renderer sees exactly this compact set.
	shelters.clear();
	if ( !residentGate )
		shelters.push_back( gate );
	for ( const auto& wall : walls )
		if ( wall.low.z - 1.f > shelterFloorCm )
			shelters.push_back( { wall.low.xy, wall.high.xy, wall.low.z - 1.f, 8.f } );
	indexShelters();
	indexDrips();
	opaqueWalls = walls.size();
	for ( const auto& p : pending ) {
		const auto& extra = cache[p.slot].exclusions;
		if ( !extra.empty() )
			walls.insert( walls.end(), extra.begin(), extra.end() );
	}
	for ( const auto& f : flights ) {
		const V3 along = { f.axis.x, f.axis.y, 0 };
		const V3 side = { f.axis.y, f.axis.x, 0 };
		const V3 half = .5f * f.run * along + 3.f * side;
		for ( int i = 0; i < f.count; ++i ) {
			V3 centre = f.start + along * ( f.run * ( i + .5f ) );
			centre.z = f.height( i );
			for ( float edge : { -153.f, 153.f } ) {
				const V3 at = centre + side * edge;
				walls.push_back( { at - half, simd_make_float4( at + half + V3{ 0, 0, 93 }, 0 ) } );
			}
		}
	}
	indexBoundaries();
	indexWalls();
	active.swap( pending );
	current = cell;
}

void City::indexWalls() {
	auto index = std::make_shared<WallIndex>();
	std::vector<physics::BroadphaseBody> items;
	auto buildTree = [&]( physics::StaticQBVH4& tree, std::span<const Solid> list ) {
		items.clear();
		items.reserve( list.size() );
		for ( uint32_t i = 0; i < uint32_t( list.size() ); ++i )
			items.push_back( { uint64_t( i ) + 1u, list[i].low, list[i].high.xyz, 1u, i } );
		tree.build( items );
	};
	buildTree( index->opaqueWalls, std::span<const Solid>( walls.data(), opaqueWalls ) );
	buildTree( index->treads, treads );
	buildTree( index->allWalls, walls );
	items.clear();
	for ( const auto& p : pending ) {
		for ( const auto& cap : cache[p.slot].guards ) {
			const uint32_t idx = uint32_t( index->guardList.size() );
			index->guardList.push_back( { cap.low, cap.high.xyz, p.origin } );
			items.push_back(
				{ uint64_t( idx ) + 1u, cap.low + p.origin - 1.f, cap.high.xyz + p.origin + 1.f, 1u, idx } );
		}
	}
	index->guards.build( items );
	wallIndex = std::move( index );
}

namespace {
float supportHeight( V3 p, const V2* previousXY ) {
	int x = int( std::floor( p.x / span ) ), y = int( std::floor( p.y / span ) );
	const V2 origin = { span * x, span * y };
	const V2 local = p.xy - origin;
	// There is a hole in the street above the first flight. The second
	// runs beneath intact paving, so only approach it from underground.
	if ( streetSteps.contains( local ) )
		return streetSteps.height( local );
	if ( p.z < -55 ) {
		if ( sewerSteps.contains( local ) )
			return sewerSteps.height( local );
		return p.z < sewer - 47 ? lower : sewer;
	}
	if ( !hasChoir( x, y ) )
		return 0;
	if ( p.z >= choirCase.top - rise && choirCase.contains( local ) )
		return choirCase.top;
	if ( gallerySteps.contains( local ) ) {
		// A westward approach from the nave is under the high end.
		// Follow the flight only from a matching tread or landing.
		float z = gallerySteps.height( local );
		bool onSteps = previousXY ? gallerySteps.height( *previousXY - origin ) == p.z : p.z + rise >= z;
		return onSteps ? z : 0.f;
	}
	float a = local.x, b = local.y;
	if ( p.z >= loft - 32 && ( ( a >= 2328 && a <= 3880 && b >= 2990 && b <= 3750 ) ||
							   ( a >= 3120 && a <= 3880 && b >= 1550 && b <= 2990 ) ) )
		return loft;
	return 0;
}
} // namespace

float City::floor( V3 p ) const {
	return supportHeight( p, nullptr );
}

float City::landingFloor( V3 previousSupport, V2 newXY ) const {
	if ( !std::isfinite( previousSupport.x ) || !std::isfinite( previousSupport.y ) ||
		 !std::isfinite( previousSupport.z ) ||
		 !( std::abs( newXY.x ) <= xLimit && std::abs( newXY.y ) <= yLimit ) )
		throw std::invalid_argument( "Invalid city support probe" );
	const V2 previousXY = previousSupport.xy;
	return supportHeight( V3{ newXY.x, newXY.y, previousSupport.z }, &previousXY );
}

bool City::opaqueForCamera( const Vertex& v ) {
	const float label = v.p.w;
	return label == float( District ) || label == float( Paving ) || label == float( Brick ) ||
		   label == float( Stone ) || label == float( Metal ) || label == float( Slate ) ||
		   label == float( Wood ) || label == float( Marquetry );
}
bool City::hasBasin( int x, int y ) {
	return landUse( x, y ) == Use::Quay;
}
City::Use City::landUse( int x, int y ) {
	if ( landmarkAt( x, y ) )
		return Use::Landmark;
	if ( hasChoir( x, y ) )
		return Use::Chapel;
	if ( tidal( x, y ) )
		return Use::Quay;
	const auto seed = hash( x, y );
	if ( region( x, y ) == 3 && seed % source.data.cemeteryPeriod == 2 )
		return Use::Cemetery;
	const bool frontage = ordinaryFrontage( x, y );
	return frontage && seed % source.data.courtPeriod == 2 ? Use::Court : Use::Terrace;
}
bool City::cabRank( int x, int y ) {
	constexpr int hx = StaticTile::halfWidth / source.data.parcelMetres,
				  hy = StaticTile::halfDepth / source.data.parcelMetres;
	if ( x < -hx || x >= hx || y < -hy || y >= hy - 1 || landUse( x, y ) != Use::Terrace )
		return false;
	// A through navigation ends at the landward customs gate. Isolated
	// basins lack the road traffic. Outlying stands serve the busiest
	// institutional frontages with room for a carriage to turn.
	const auto north = landUse( x, y + 1 );
	if ( north == Use::Quay ) {
		const auto water = reach( x, y + 1 );
		return ( water.left > 0 ) != ( water.right < block );
	}
	if ( north != Use::Chapel || hasChoir( x - 1, y + 1 ) || hasChoir( x + 1, y + 1 ) )
		return false;
	return ( hash( x, y ) >> 16 ) % 149 == 0;
}
V2 City::courtCentre( int x, int y ) {
	if ( landUse( x, y ) != Use::Court )
		throw std::invalid_argument( "Parcel has no rain court" );
	return Mason::Mews( hash( x, y ), true ).crossing;
}
City::Forecourt City::forecourt( int x, int y ) {
	constexpr int halfX = StaticTile::halfWidth / source.data.parcelMetres;
	constexpr int halfY = StaticTile::halfDepth / source.data.parcelMetres;
	if ( x < -halfX || x >= halfX || y < -halfY || y >= halfY || region( x, y ) == 0 ||
		 landUse( x, y ) != Use::Terrace )
		return {};
	// The four corners meeting at an intersection share one address,
	// independent of parcel residency, detail, generation order and time.
	// A parcel can cede only one corner. Keep the west tower's footing.
	const bool tower = terraceTower( hash( x, y ) );
	constexpr float depths[] = { 855, 975, 1220 };
	Forecourt plan;
	float strongest = .9f;
	for ( int side : { -1, 1 } )
		for ( int end : { -1, 1 } ) {
			const int u = x + ( side > 0 ), v = y + ( end > 0 );
			if ( u <= -halfX || u >= halfX || v <= -halfY || v >= halfY || ( side < 0 && end < 0 && tower ) )
				continue;
			const auto node = environment::Address::local( { u * block, v * block, 0 }, {} );
			const auto scheme =
				Variation::at( source.uuid, source.data.seed, node.owner, node.key ).part( 0x53515245u );
			const float priority = scheme.unit( 1 );
			if ( priority > strongest ) {
				strongest = priority;
				plan = { side, end, depths[scheme.pick( 2, 3 )] };
			}
		}
	return plan;
}
City::Reach City::reach( int x, int y ) {
	if ( !hasBasin( x, y ) )
		return {};
	// Bridge width belongs to the street on the shared edge.
	const auto half = []( int street ) { return 422.f + 48.f * ( hash( street, 0 ) % 4 ); };
	const bool west = y == 0 && x > 2;
	const bool east = y == 0 && x < int( width * .5f / block ) - 1;
	return { west ? 0.f : 805.f, east ? block : 4195.f, west ? half( x ) : 805.f,
			 east ? block - half( x + 1 ) : 4195.f };
}
weather::Thunder City::thunder( V3 earCm ) const {
	if ( !std::isfinite( simd_length_squared( earCm ) ) )
		throw std::invalid_argument( "Invalid acoustic receiver" );
	return sky.cell.thunder( earCm );
}
weather::Climate City::climate( V3 p, bool respectCover ) const {
	if ( !std::isfinite( simd_length_squared( p ) ) || std::abs( p.x ) > width || std::abs( p.y ) > depth )
		throw std::invalid_argument( "Invalid surface position" );
	auto c = sky.outside( p );
	if ( !respectCover )
		return c;
	if ( shelteredAt( p ) ) {
		c.sheltered = true;
		c.lightning = 0.f;
		c.rain = c.sleet = c.snow = c.snowCover = c.wetness = 0.f;
		c.windMps = {};
		c.airC = 18.f + .30f * ( c.airC - 18.f );
		// The damp collector exchanges moisture with the channel even in fair weather.
		if ( p.z < shelterFloorCm ) {
			c.relativeHumidity = std::max( c.relativeHumidity, .86f );
			c.fog = 0.f;
		}
	}
	return c;
}
weather::Exposure City::exposure( V3 p ) const {
	const auto c = climate( p );
	const int x = int( std::floor( p.x / block ) ), y = int( std::floor( p.y / block ) );
	const float a = p.x - x * block, b = p.y - y * block;
	weather::Exposure f;
	const bool underground = p.z < shelterFloorCm;
	f.dirt = underground ? .88f : region( x, y ) == 3 ? .58f : .34f;
	f.sheltered = c.sheltered;
	f.windMps = c.windMps;
	f.rain = c.liquid();
	f.airC = c.airC;
	f.relativeHumidity = c.relativeHumidity;
	const auto basin = reach( x, y );
	if ( p.z >= Reach::datumCm - basinDepth && basin.wet( { a, b } ) ) {
		f.surfaceCm = Reach::datumCm - p.z;
		// The bounding water volume also contains solid piles and decks.
		// Query only the receiving metre, including signed overhangs.
		// A deck above the sample still admits water underneath.
		bool occupied = false;
		if ( p.z <= Reach::datumCm + 122.f )
			forEachBoundary( StaticTile::at( p.xy ), [&]( const Parcel& lot, uint32_t, const Boundary& other ) {
				if ( other.matter == Matter::Water ||
					 other.centre.z + other.half.z <= Reach::datumCm - basinDepth )
					return;
				const V3 local = p - V3{ lot.x * block, lot.y * block, 0 } - other.centre;
				if ( simd_all( simd_abs( local.xy ) <= other.half.xy ) && local.z >= -other.half.z &&
					 ( local.z <= other.half.z ||
					   ( p.z > Reach::datumCm && other.centre.z + other.half.z >= Reach::datumCm ) ) )
					occupied = true;
			} );
		if ( !occupied && ( !basin.bridge( a ) || p.z < -30.f ) ) {
			f.spray = .79f * ( 1.f - weather::ramp( 5.f, 122.f, -f.surfaceCm ) );
			f.immersion = weather::ramp( -1.f, 95.f, f.surfaceCm );
		}
	}
	// Use the same cross and two feeder channels as underground().
	if ( underground && p.z <= lower + 96.f &&
		 ( std::abs( b - 2500.f ) <= 61.f || std::abs( a - 3660.f ) <= 61.f ) ) {
		f.surfaceCm = lower + runoff - p.z;
		f.spray = .178f * ( 1.f - weather::ramp( 2.f, 76.f, -f.surfaceCm ) );
		f.immersion = weather::ramp( -1.8f, 12.f, f.surfaceCm ) * .16f;
	}
	return f;
}

float City::ceiling( V3 feet, float radius ) const {
	// Broad caps at underground crossings and under the western gate. The
	// collision proxies provide the underside of the gallery and landings.
	float cap = 50000;
	float a = feet.x - span * std::floor( feet.x / span );
	float b = feet.y - span * std::floor( feet.y / span );
	if ( feet.z < shelterFloorCm && !streetSteps.contains( V2{ a, b } ) ) {
		bool conduit = ( b >= 2260 && b <= 2740 ) || ( a >= 3420 && a <= 3900 );
		cap = conduit && feet.z < sewer - 47 ? lower + 314 : -157;
	} else if ( gate.above( feet ) )
		cap = gate.threshold;
	if ( wallIndex ) {
		const float r = std::max( 0.f, radius );
		const V3 qLo{ feet.x - r, feet.y - r, feet.z + 1.f };
		const V3 qHi{ feet.x + r, feet.y + r, cap };
		wallIndex->opaqueWalls.queryBox( qLo, qHi, ~0u, [&]( const physics::BroadphaseBody& hit ) {
			const auto& wall = walls[hit.userIndex];
			if ( wall.low.z <= feet.z + 1 || wall.low.z >= cap )
				return;
			const V2 gap = feet.xy - simd_clamp( feet.xy, wall.low.xy, wall.high.xy );
			const float distance2 = simd_length_squared( gap );
			if ( distance2 == 0 || distance2 < radius * radius )
				cap = wall.low.z;
		} );
	}
	return cap;
}

float City::Solid::clip( V3 aim, V3 ray, float clearance, float far ) const {
	float enter = 0.f, leave = far;
	for ( int i = 0; i < 3; i++ ) {
		float lo = low[i] - clearance - aim[i], hi = high[i] + clearance - aim[i];
		if ( std::abs( ray[i] ) < 1.e-5f ) {
			if ( lo > 0 || hi < 0 )
				return far;
		} else {
			float u = lo / ray[i], v = hi / ray[i];
			enter = std::max( enter, std::min( u, v ) );
			leave = std::min( leave, std::max( u, v ) );
		}
	}
	return enter > 0 && enter <= leave ? enter : far;
}

V3 City::camera( V3 aim, V3 desired, float clearance ) const {
	// Clip the boom against the entire line, rather than only moving its end
	// outside the nearest wall. A clear end could still be behind a thin wall.
	V3 ray = desired - aim;
	float far = 1.f;
	if ( wallIndex ) {
		const float pad = std::max( 0.f, clearance ) + 1e-3f;
		wallIndex->opaqueWalls.queryRayOrSphere(
			aim, ray, far, pad, ~0u, [&]( const physics::BroadphaseRayHit& hit, float& ioMaxT ) {
				ioMaxT = walls[hit.userIndex].clip( aim, ray, clearance, ioMaxT );
			} );
		wallIndex->treads.queryRayOrSphere(
			aim, ray, far, pad, ~0u, [&]( const physics::BroadphaseRayHit& hit, float& ioMaxT ) {
				ioMaxT = treads[hit.userIndex].clip( aim, ray, clearance, ioMaxT );
			} );
	}
	// At each stair mouth the ground plane stops exactly at the opening.
	// Sample the tread height along the boom to catch grazing inclinations.
	int steps = std::clamp( int( std::ceil( far * simd_length( ray ) / 8 ) ), 1, 512 );
	for ( int j = 1; j <= steps; j++ ) {
		V3 point = aim + ray * ( far * j / steps );
		// Use an eye-to-boot reference height rather than reclassifying a
		// low camera as if the player had moved down to the next level.
		V3 probe = { point.x, point.y, aim.z - 112 };
		float ground = floor( probe );
		if ( point.z < ground + clearance || ( ground == lower && point.z > lower + 302 - clearance ) ) {
			far *= float( std::max( 1, j - 1 ) ) / steps;
			break;
		}
	}
	return aim + ray * far;
}

// A railing is not an opaque wall. It still has a physical cap. When
// the orbit nears a cap, admit the lowest elevation that clears it. Keep
// the original azimuth, focus, orbit radius and player input. The wall,
// stair and floor solver retains final authority. No remembered camera
// pose is needed between different rates, recordings or cuts.
V3 City::travelCamera( V3 pivot, V3 desired ) const {
	const V3 delta = desired - pivot;
	const float span = simd_length( delta.xy );
	const float boom = simd_length( delta );
	if ( span <= 1.f )
		return camera( pivot, desired );
	const auto direction = delta.xy / span;
	const float requested = std::atan2( delta.z, span );
	float elevation = requested;
	// Samples along the desired ray are no more than 8 cm apart. The flat
	// part of the clearance envelope is wider than a lens radius plus half
	// one interval. The soft outer shoulder begins before the edge enters
	// the frame, including when the camera swings past either end.
	// Limit the outer angle close to the shoulder. At long focal
	// distances the wider taper lets a yaw input clear a railing
	// progressively without changing the pose in a parallel lane.
	const float lensCm = cameraClearanceCm;
	const float nearCm = lensCm + 5.f;
	const float featherCm = std::max( nearCm + 2.f, std::clamp( .52f * boom, 55.f, 247.f ) );
	const int stops = std::clamp( int( std::ceil( boom / 8.f ) ), 1, 512 );
	const float step = boom / stops;
	if ( wallIndex && !wallIndex->guards.empty() ) {
		const V2 endXY = pivot.xy + boom * direction;
		const float xyPad = featherCm + 2.f;
		const V3 qLo{ std::min( pivot.x, endXY.x ) - xyPad, std::min( pivot.y, endXY.y ) - xyPad,
					  pivot.z - boom - lensCm - 2.f };
		const V3 qHi{ std::max( pivot.x, endXY.x ) + xyPad, std::max( pivot.y, endXY.y ) + xyPad,
					  pivot.z + 88.f + 2.f };
		wallIndex->guards.queryBox( qLo, qHi, ~0u, [&]( const physics::BroadphaseBody& hit ) {
			const auto& cap = wallIndex->guardList[hit.userIndex];
			const auto at = pivot - cap.origin;
			const V3 lo = cap.low - at, hi = cap.high - at;
			if ( lo.z > 88.f || hi.z < -boom - lensCm || hi.z > 120.f )
				return;
			auto gap = [&]( V2 p ) { return simd_length_squared( p - simd_clamp( p, lo.xy, hi.xy ) ); };
			const float reach = boom + featherCm;
			if ( gap( V2{ 0, 0 } ) > reach * reach )
				return;
			// A ray receding from a rail should have no response once the
			// pivot itself is clear. Limit the shoulder by that free radius.
			const float shoulder =
				std::min( featherCm, std::max( nearCm + 2.f, std::sqrt( gap( V2{ 0, 0 } ) ) ) );
			const float pad = hi.z + lensCm;
			for ( int i = 0; i <= stops; ++i ) {
				const float d = step * i;
				const float sq = gap( d * direction );
				if ( sq >= featherCm * featherCm )
					continue;
				const float distance = std::sqrt( sq );
				const float band = std::min( shoulder, nearCm + 2.f + .56f * d );
				const float fade = std::clamp( ( band - distance ) / ( band - nearCm ), 0.f, 1.f );
				const float member = std::max( d, nearCm );
				const float clear = std::min( 1.31f, std::atan2( pad + .105f * member, member ) );
				if ( clear <= requested )
					continue;
				elevation = std::max( elevation,
									  requested + ( clear - requested ) * fade * fade * ( 3.f - 2.f * fade ) );
			}
		} );
	}
	if ( elevation == requested )
		return camera( pivot, desired );
	return camera( pivot, pivot + simd_make_float3( direction * std::cos( elevation ), std::sin( elevation ) ) *
									  boom );
}

float City::windowAtEye( V3 eye, V3 forward ) const {
	if ( !hasWindow() )
		return 0.f;
	const auto& w = window();
	const V3 d = w.source() - eye;
	if ( d.y <= 0.f || simd_length_squared( d ) >= WindowReachCm * WindowReachCm )
		return 0.f;
	const V3 f = simd_normalize( w.aim() - w.source() );
	const float depth = -simd_dot( d, f );
	if ( depth <= w.nearPlane )
		return 0.f;
	const V3 side = simd_normalize( simd_cross( V3{ 0, 0, 1 }, f ) ), up = simd_cross( f, side );
	const float edge =
		w.scale * std::max( std::abs( simd_dot( d, side ) ), std::abs( simd_dot( d, up ) ) ) / depth;
	const float distance = simd_length( d );
	const float power = w.strength * windowPower( distance, d.y / distance, edge ) *
						std::max( 0.f, simd_dot( forward, d ) / distance );
	if ( power <= 0.f || simd_distance( camera( eye, w.source(), 0.f ), w.source() ) > .01f )
		return 0.f;
	return power;
}

float City::gasAtEye( V3 eye, V3 forward, const gas::View& service ) const {
	const float length2 = simd_length_squared( forward );
	if ( !std::isfinite( length2 ) || !std::isfinite( simd_length_squared( eye ) ) )
		throw std::invalid_argument( "Invalid gaslight probe" );
	if ( length2 == 0 )
		return 0;
	forward /= std::sqrt( length2 );
	// Keep the pupil model's 40 m range. Bound the work by the streamed
	// fixtures and solids, with a cheap segment box before any divisions.
	constexpr float reach2 = 4000.f * 4000.f;
	float power = 0;
	for ( const auto& lamp : lights ) {
		const V3 ray = lamp.xyz - eye;
		const float facing = simd_dot( ray, forward ), d2 = simd_length_squared( ray );
		const float gain = gasHeightGain( ray.z );
		if ( gain <= 0 || facing <= 0 || d2 <= 0 || d2 >= reach2 )
			continue;
		// Paving is a plane outside the stair opening, absent from the
		// wall list. Never shine up through it from the covered flight.
		if ( ( eye.z < 0 ) != ( lamp.z < 0 ) ) {
			const V2 crossing = eye.xy - ray.xy * ( eye.z / ray.z );
			const V2 cell{ std::floor( crossing.x / span ), std::floor( crossing.y / span ) };
			if ( !streetSteps.contains( crossing - span * cell ) )
				continue;
		}
		const V3 lo = simd_min( eye, lamp.xyz ), hi = simd_max( eye, lamp.xyz );
		const auto blocks = [&]( const Solid& wall ) {
			if ( simd_any( wall.low > hi ) || simd_any( wall.high.xyz < lo ) )
				return false;
			// The stair lantern is inside its collision post. Skip only
			// this lamp's support, even when another post is very close.
			return !wall.supports( lamp.xyz ) && wall.clip( eye, ray, 0.f, 1.f ) < 1.f;
		};
		const bool blocked =
			wallIndex && ( wallIndex->opaqueWalls.queryRayAny( eye, ray, 1.f, 1e-3f, ~0u,
															   [&]( const physics::BroadphaseRayHit& hit ) {
																   return blocks( walls[hit.userIndex] );
															   } ) ||
						   wallIndex->treads.queryRayAny( eye, ray, 1.f, 1e-3f, ~0u,
														  [&]( const physics::BroadphaseRayHit& hit ) {
															  return blocks( treads[hit.userIndex] );
														  } ) );
		if ( !blocked )
			power +=
				gain * lamp.w * service.gain( uint32_t( &lamp - lights.data() ) ) *
				fixture::outgoing( placement.at( size_t( &lamp - lights.data() ) ), -ray / std::sqrt( d2 ) ) *
				120000.f / ( d2 + 30000.f ) * ( 1.f - d2 / reach2 ) * ( facing / std::sqrt( d2 ) );
	}
	return power;
}

bool City::canStand( V3 feet ) const {
	constexpr float radius = 28.f, height = 169.f;
	if ( !( std::abs( feet.x ) <= xLimit - radius && std::abs( feet.y ) <= yLimit - radius ) ||
		 !std::isfinite( feet.z ) || current != locate( feet ) || floor( feet ) != feet.z )
		return false;
	// At a distant district, rounding one contact coordinate to float
	// can move the capsule up to half an ULP onto the wall.
	const float magnitude = std::max( std::abs( feet.x ), std::abs( feet.y ) );
	const float tolerance = std::max( .001f, std::nextafter( magnitude, INFINITY ) - magnitude );
	if ( wallIndex ) {
		const float effR = radius - tolerance;
		const float effR2 = effR * effR;
		const V3 qLo{ feet.x - radius, feet.y - radius, feet.z + rise };
		const V3 qHi{ feet.x + radius, feet.y + radius, feet.z + height };
		if ( wallIndex->allWalls.queryBoxAny( qLo, qHi, ~0u, [&]( const physics::BroadphaseBody& hit ) {
				 const auto& wall = walls[hit.userIndex];
				 if ( feet.z + height <= wall.low.z || feet.z + rise >= wall.high.z )
					 return false;
				 const auto distance = feet.xy - simd_clamp( feet.xy, wall.low.xy, wall.high.xy );
				 return simd_length_squared( distance ) < effR2;
			 } ) )
			return false;
	}
	return ceiling( feet, radius - tolerance ) >= feet.z + height;
}

V3 City::collide( V3 from, V3 to, float radius ) const {
	return travel( from, to, radius, travelHeightCm );
}
} // namespace orra
