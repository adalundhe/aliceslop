// Static screen for the left hand at a level landing, in centimetres.
// Read the same ORR2 armL as Nell.cpp, with the wrist blend from Glass.metal.
// No rig playback, image sampling, save, or alternate hand mesh.
#include "Engine/Core/Scene.hpp"
#include "OrraGloveData.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <zlib.h>

using namespace engine::core;

namespace {
void require( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}

// Like JumpClothTest, stream past unrelated sections without expanding the cast.
struct Archive {
	std::ifstream file{ "AliceSlop/Content/Orra/cast.orra", std::ios::binary };
	z_stream stream{};
	Bytef compressed[32768];
	Archive() {
		char header[8];
		require( file.read( header, 8 ) && !std::memcmp( header, "ORZ1", 4 ), "Expected compressed cast" );
		require( inflateInit( &stream ) == Z_OK, "Could not initialize zlib" );
	}
	~Archive() { inflateEnd( &stream ); }
	void read( void* p, unsigned size ) {
		stream.next_out = static_cast<Bytef*>( p );
		stream.avail_out = size;
		while ( stream.avail_out ) {
			if ( !stream.avail_in ) {
				file.read( reinterpret_cast<char*>( compressed ), sizeof compressed );
				require( file.gcount() > 0, "Truncated cast" );
				stream.next_in = compressed;
				stream.avail_in = unsigned( file.gcount() );
			}
			const int code = inflate( &stream, Z_NO_FLUSH );
			require( code == Z_OK || ( code == Z_STREAM_END && !stream.avail_out ), "Damaged cast" );
		}
	}
	void skip( unsigned n ) {
		Bytef discard[32768];
		while ( n ) {
			const auto size = std::min( n, unsigned( sizeof discard ) );
			read( discard, size );
			n -= size;
		}
	}
};

constexpr V3 shoulder{ -1, -15.75f, 135.6f }, elbow{ -3.88f, -21.915f, 107.7f },
	wrist{ 8.015f, -26.673f, 88.668f };
constexpr float deg = PI / 180.f;

V3 joint( int digit ) {
	const auto& p = OrraGlove::Bones[0][digit][1].Head;
	return { float( p.X ), float( p.Y ), float( p.Z ) };
}

// +X toward the middle knuckle, +Y toward the index, +Z out of the back
// of the hand. The plane normal points up in the bind coordinates.
struct Palm {
	V3 along = simd_normalize( joint( 2 ) - wrist );
	V3 dorsal = simd_normalize( simd_cross( along, joint( 1 ) - joint( 4 ) ) );
	V3 radial = simd_cross( dorsal, along );
	float reach = simd_length( joint( 2 ) - wrist );
};

struct Frame {
	V3 x, y, z;
	Frame( const Palm& p, int pitch, int tilt ) {
		const float a = pitch * deg, b = tilt * deg;
		x = p.along * cosf( a ) - p.dorsal * sinf( a );
		const V3 up = p.dorsal * cosf( a ) + p.along * sinf( a );
		y = p.radial * cosf( b ) - up * sinf( b );
		z = up * cosf( b ) + p.radial * sinf( b );
	}
};

enum Region { Heel, IndexSide, LittleSide, OtherPalm, Fingers, Nails, Cuff, Sleeve, Other, Count };
constexpr const char* names[] = { "heel",  "index side",  "little side", "other palm", "digits",
								  "nails", "cuff + trim", "sleeve",		 "other" };

// Art/nell_surfaces.py and Art/export_yard_hands.py. Match only unarticulated
// leather for the three patches. Exclude the dorsal surface, wrist blend and
// outermost edges. Regions are geometric candidates, not pressure measurements.
Region classify( const Palm& palm, V3 relative, uint16_t tag ) {
	const unsigned surface = tag & 255, motion = tag >> 8;
	if ( surface == 9 )
		return Nails;
	if ( motion >= 10 && motion <= 14 )
		return Fingers;
	if ( motion == 9 )
		return Cuff;
	if ( motion == 8 )
		return Sleeve;
	if ( surface != 6 || motion != 0 )
		return Other;
	const float u = simd_dot( relative, palm.along ) / palm.reach;
	const float side = simd_dot( relative, palm.radial );
	if ( simd_dot( relative, palm.dorsal ) < 0 && std::abs( side ) <= 3.f &&
		 simd_dot( relative, simd_normalize( elbow - wrist ) ) <= -2.f ) {
		if ( u >= .25f && u <= .5f )
			return Heel;
		if ( u >= .6f && u <= .95f && std::abs( side ) >= .85f )
			return side > 0 ? IndexSide : LittleSide;
	}
	return OtherPalm;
}

struct Corner {
	V3 hand, arm;
	unsigned index;
	uint16_t tag;
	Region region;
};

std::vector<Corner> load( const Palm& palm ) {
	Archive archive;
	char schema[4];
	unsigned count;
	archive.read( schema, 4 );
	archive.read( &count, 4 );
	require( !std::memcmp( schema, "ORR2", 4 ) && count > 0 && count < 4096, "Expected ORR2" );
	for ( unsigned i = 0; i < count; ++i ) {
		struct {
			char actor[32], name[16];
			unsigned corners, flags;
		} part;
		static_assert( sizeof part == 56 );
		archive.read( &part, sizeof part );
		const unsigned n = part.corners;
		require( n && n % 3 == 0 && n < 16000000 && part.flags <= 3, "Invalid part" );
		if ( std::strncmp( part.actor, "nell", 32 ) || std::strncmp( part.name, "armL", 16 ) ) {
			archive.skip( 40 * n + ( part.flags & 1 ? 2 * ( n / 3 ) : 0 ) + ( part.flags & 2 ? 8 * n : 0 ) );
			continue;
		}
		require( n <= 1000000 && ( part.flags & 1 ), "Missing left arm tags or arm exceeds study budget" );
		std::vector<std::array<float, 10>> rows( n );
		std::vector<uint16_t> tags( n / 3 );
		archive.read( rows.data(), 40 * n );
		archive.read( tags.data(), 2 * ( n / 3 ) );
		std::vector<Corner> samples;
		samples.reserve( n );
		const auto axis = simd_normalize( elbow - wrist );
		for ( unsigned j = 0; j < n; ++j ) {
			const uint16_t tag = tags[j / 3];
			const auto& p = rows[j];
			const V3 relative = V3{ p[0], p[1], p[2] } - wrist;
			require( ( tag & 255 ) > 0 && ( tag & 255 ) <= 14 &&
						 std::isfinite( simd_length_squared( relative ) ),
					 "Invalid arm sample" );
			// Keep upper arm and forearm at their bind angle. Their common
			// transform cancels the second mix in Glass.metal::bone.
			const float t = std::clamp( ( simd_dot( relative, axis ) + 2.f ) * .2f, 0.f, 1.f );
			const float w = t * t * ( 3.f - 2.f * t );
			samples.push_back(
				{ relative * ( 1.f - w ), relative * w, j, tag, classify( palm, relative, tag ) } );
		}
		return samples;
	}
	throw std::runtime_error( "Missing Nell armL" );
}

struct Low {
	float z = 1e6f;
	const Corner* site = nullptr;
};

// A triangle's distance to a plane is linear over the rendered face.
// All corners count for the first strike. The three local minima estimate
// the extra clearance required to place all pads on that same plane.
struct Trial {
	int pitch, tilt, extension;
	Frame hand, arm;
	Low low[Count], first;
	float spread, gap;
	Trial( const Palm& palm, const std::vector<Corner>& samples, int a, int b, int e )
		: pitch( a ), tilt( b ), extension( e ), hand( palm, a, b ), arm( palm, a - e, b ) {
		for ( const auto& c : samples ) {
			const float z = simd_dot( c.hand, hand.z ) + simd_dot( c.arm, arm.z );
			auto& hit = low[c.region];
			if ( z < hit.z )
				hit = { z, &c };
		}
		for ( const auto& hit : low )
			if ( hit.z < first.z )
				first = hit;
		const float top = std::max( { low[Heel].z, low[IndexSide].z, low[LittleSide].z } );
		spread = top - std::min( { low[Heel].z, low[IndexSide].z, low[LittleSide].z } );
		gap = top - first.z;
	}
	void report( const char* label ) const {
		std::printf( "%s: pitch %+d, tilt %+d, extension %d deg. Up in hand bind XYZ %.4f %.4f %.4f\n", label,
					 pitch, tilt, extension, hand.z.x, hand.z.y, hand.z.z );
		std::printf( "  first %s, wrist Z %.3f, elbow Z %.3f, shoulder Z %.3f, pad spread %.3f, "
					 "first-to-last-pad gap %.3f cm\n",
					 names[first.site->region], -first.z, simd_dot( elbow - wrist, arm.z ) - first.z,
					 simd_dot( shoulder - wrist, arm.z ) - first.z, spread, gap );
		std::printf(
			"  region           floor gap    XYZ relative to wrist (plane frame)   armL corner, tag\n" );
		for ( const auto& hit : low ) {
			if ( !hit.site )
				continue;
			const auto& c = *hit.site;
			const float x = simd_dot( c.hand, hand.x ) + simd_dot( c.arm, arm.x );
			const float y = simd_dot( c.hand, hand.y ) + simd_dot( c.arm, arm.y );
			std::printf( "  %-14s %9.3f   %8.3f %8.3f %8.3f         %u 0x%04x\n", names[c.region],
						 hit.z - first.z, x, y, hit.z, c.index, unsigned( c.tag ) );
		}
	}
};
} // namespace

int main() try {
	const Palm palm;
	require( palm.dorsal.y < -.8f && palm.reach > 0, "Unexpected left hand convention" );
	const auto samples = load( palm );
	std::array<unsigned, Count> counts{};
	for ( const auto& c : samples )
		++counts[c.region];
	for ( Region r : { Heel, IndexSide, LittleSide, Fingers, Nails, Cuff } )
		require( counts[r] > 0, "Arm missing a support or clearance region" );
	std::printf( "ORR2 armL, %zu original corners, centimetres. Wrist %.3f %.3f %.3f, links %.3f + %.3f\n",
				 samples.size(), wrist.x, wrist.y, wrist.z, simd_distance( shoulder, elbow ),
				 simd_distance( elbow, wrist ) );
	for ( int i = 0; i < Count; ++i )
		std::printf( "  %-14s %u corners\n", names[i], counts[i] );
	Trial level( palm, samples, 0, 0, 60 );
	level.report( "Level palm, illustrative forearm" );
	Trial best = level, flat = level;
	int tried = 0, close = 0;
	for ( int tilt = -20; tilt <= 20; tilt += 5 )
		for ( int pitch = -30; pitch <= 35; pitch += 5 )
			for ( int extension = 0; extension <= 90; extension += 15 ) {
				const Frame arm( palm, pitch - extension, tilt );
				if ( simd_dot( elbow - wrist, arm.z ) <= 0 || simd_dot( shoulder - elbow, arm.z ) <= 0 )
					continue;
				const Trial probe( palm, samples, pitch, tilt, extension );
				++tried;
				close += probe.gap <= .1f;
				if ( probe.gap < best.gap )
					best = probe;
				if ( probe.spread < flat.spread || ( probe.spread == flat.spread && probe.gap < flat.gap ) )
					flat = probe;
			}
	require( tried > 0 && best.gap >= best.spread, "No valid support plane samples" );
	flat.report( "Flattest three leather patches" );
	best.report( "Smallest gap including all arm surfaces" );
	std::printf( "%d/%d sampled poses put all three pads within 1 mm of the first surface.\n"
				 "Grid in degrees: pitch -30..35 by 5, tilt -20..20 by 5, extension 0..90 by 15, rising arm.\n"
				 "Diagnostic only. No digit articulation, independent elbow bend, other body parts, "
				 "pressure, friction or dynamic transfer. Grid ranges are not joint limits.\n",
				 close, tried );
	return 0;
} catch ( const std::exception& error ) {
	std::fprintf( stderr, "Palm study failed: %s\n", error.what() );
	return 1;
}
