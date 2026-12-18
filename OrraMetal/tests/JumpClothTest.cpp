// CPU study of --jump on Bell Street. Pass a JumpRoute name (default run).
// Tests ORR2 triangle crossings separately from boot occlusion by the skirt.
// No save, renderer, or assumptions about visibility through other objects.
#include "Game/City/City.hpp"
#include "Game/Enemies/Procession.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Characters/Garments/ClothSurface.h"
#include "Game/City/Tape.hpp"
#include "Game/Runtime/TestRoute.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <zlib.h>

using namespace orra;

namespace {
void require( bool ok, const char* message ) {
	if ( !ok )
		throw std::runtime_error( message );
}

// Like ClothTest, skip the unrelated parts without expanding the whole cast.
struct Archive {
	std::ifstream file{ "AliceSlop/Content/Orra/cast.orra", std::ios::binary };
	z_stream stream{};
	Bytef bytes[32768];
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
				file.read( reinterpret_cast<char*>( bytes ), sizeof bytes );
				require( file.gcount() > 0, "Unexpected end of cast" );
				stream.next_in = bytes;
				stream.avail_in = unsigned( file.gcount() );
			}
			int result = inflate( &stream, Z_NO_FLUSH );
			require( result == Z_OK || ( result == Z_STREAM_END && !stream.avail_out ), "Damaged cast" );
		}
	}
	void skip( unsigned n ) {
		Bytef scratch[32768];
		while ( n ) {
			auto block = std::min( n, unsigned( sizeof scratch ) );
			read( scratch, block );
			n -= block;
		}
	}
};

V3 transform( M4 m, V3 p ) {
	return simd_mul( m, simd_make_float4( p, 1 ) ).xyz;
}

// Glass.metal drape on the original pleat, above and below the movable rows.
struct Site {
	V3 bind;
	explicit Site( V3 p ) : bind( p ) {}
	V3 pose( const decltype( Rig::skirt )& guides, float& determinant ) const {
		auto surface = clothSurface( guides, bind );
		determinant = std::min( determinant, surface.determinant() );
		return surface.cm;
	}
};

struct Corner {
	V3 p, normal;
	V3 pose( const Rig& rig, int side ) const {
		auto ramp = [&]( float start, float end ) {
			float t = std::clamp( ( p.z - start ) / ( end - start ), 0.f, 1.f );
			return t * t * ( 3.f - 2.f * t );
		};
		V3 q = p;
		const float thigh = ramp( 49, 62 ) * ( 1.f - ramp( 71, 86 ) );
		q.xy += normal.xy * ( .33f * rig.muscles[2][p.y > 0] * thigh );
		const M4* bones = rig.bones + 9 + 3 * side;
		const auto boot = transform( bones[2], q ), shin = transform( bones[1], q );
		const auto below = boot + ramp( 8, 17 ) * ( shin - boot );
		const auto thighPoint = transform( bones[0], q );
		const auto above = thighPoint + ramp( 69, 86 ) * ( transform( rig.bones[0], q ) - thighPoint );
		return below + ramp( 40, 51 ) * ( above - below );
	}
};

struct Box {
	V3 lo{ 1e6f, 1e6f, 1e6f }, hi = -lo;
	void add( V3 p ) {
		lo = simd_min( lo, p );
		hi = simd_max( hi, p );
	}
	bool overlaps( const Box& b ) const { return simd_all( ( lo <= b.hi ) & ( b.lo <= hi ) ); }
};

struct Triangle {
	V3 p[3];
	Box box() const {
		Box b;
		for ( V3 v : p )
			b.add( v );
		return b;
	}
	// A strict transverse hit. Coplanar faces and tangencies are excluded.
	bool crosses( V3 a, V3 b ) const {
		const V3 u = p[1] - p[0], v = p[2] - p[0], d = b - a;
		const V3 h = simd_cross( d, v );
		const float det = simd_dot( u, h );
		if ( std::abs( det ) < 1.e-7f )
			return false;
		const V3 s = a - p[0], q = simd_cross( s, u );
		const float x = simd_dot( s, h ) / det, y = simd_dot( d, q ) / det, t = simd_dot( v, q ) / det;
		return x > 0 && y > 0 && x + y < 1 && t > 0 && t < 1;
	}
	bool crosses( const Triangle& b ) const {
		for ( int i = 0; i < 3; ++i ) {
			int j = ( i + 1 ) % 3;
			if ( crosses( b.p[i], b.p[j] ) || b.crosses( p[i], p[j] ) )
				return true;
		}
		return false;
	}
};

// Split once in the bind pose, then refit to the actual skirt each tick.
// Triangle adjacency, winding and the irregular train are preserved.
struct Skirt {
	using Face = std::array<unsigned, 3>;
	std::vector<Site> sites;
	std::vector<V3> positions;
	std::vector<Face> faces;
	struct Node {
		Box bounds;
		unsigned first, end, right;
	};
	std::vector<Node> nodes;
	unsigned build( unsigned first, unsigned end ) {
		const unsigned id = unsigned( nodes.size() );
		nodes.push_back( { {}, first, end, 0 } );
		if ( end - first <= 12 )
			return id;
		Box extent;
		for ( unsigned i = first; i < end; ++i )
			extent.add( sites[faces[i][0]].bind );
		const V3 span = extent.hi - extent.lo;
		const int axis = span.z > std::max( span.x, span.y ) ? 2 : int( span.y > span.x );
		const auto middle = ( first + end ) / 2;
		std::nth_element(
			faces.begin() + first, faces.begin() + middle, faces.begin() + end,
			[&]( const Face& a, const Face& b ) { return sites[a[0]].bind[axis] < sites[b[0]].bind[axis]; } );
		build( first, middle );
		nodes[id].right = build( middle, end );
		return id;
	}
	Triangle triangle( unsigned i ) const {
		const auto& f = faces[i];
		return { { positions[f[0]], positions[f[1]], positions[f[2]] } };
	}
	Box refit( unsigned id = 0 ) {
		auto& n = nodes[id];
		if ( n.right ) {
			n.bounds = refit( id + 1 );
			const auto b = refit( n.right );
			n.bounds.add( b.lo );
			n.bounds.add( b.hi );
		} else {
			n.bounds = {};
			for ( unsigned i = n.first; i < n.end; ++i )
				for ( unsigned index : faces[i] )
					n.bounds.add( positions[index] );
		}
		return n.bounds;
	}
	// Return the intersected face as a witness for the failed test.
	const Face* intersect( const auto& probe, unsigned id = 0 ) const {
		const Node& n = nodes[id];
		if ( !probe.overlaps( n.bounds ) )
			return nullptr;
		if ( n.right ) {
			if ( const auto* face = intersect( probe, id + 1 ) )
				return face;
			return intersect( probe, n.right );
		}
		for ( unsigned i = n.first; i < n.end; ++i )
			if ( probe.hit( triangle( i ) ) )
				return &faces[i];
		return nullptr;
	}
};

struct Surface {
	Triangle leg;
	Box bounds;
	bool overlaps( const Box& box ) const { return bounds.overlaps( box ); }
	bool hit( const Triangle& t ) const { return bounds.overlaps( t.box() ) && leg.crosses( t ); }
};

struct Sightline {
	V3 from, eye, inverse;
	Sightline( V3 p, V3 e ) : from( p ), eye( e ), inverse( 1.f / ( e - p ) ) {}
	bool overlaps( const Box& box ) const {
		const V3 lo = ( box.lo - from ) * inverse, hi = ( box.hi - from ) * inverse;
		return std::max( 0.f, simd_reduce_max( simd_min( lo, hi ) ) ) <=
			   std::min( 1.f, simd_reduce_min( simd_max( lo, hi ) ) );
	}
	bool hit( const Triangle& t ) const { return t.crosses( from, eye ); }
};

struct Outfit {
	Skirt skirt;
	std::vector<Corner> leg[2];
	Outfit() {
		Archive source;
		char tag[4];
		unsigned count;
		source.read( tag, 4 );
		source.read( &count, 4 );
		require( !std::memcmp( tag, "ORR2", 4 ) && count < 4096, "Expected ORR2" );
		for ( unsigned i = 0; i < count; ++i ) {
			struct Part {
				char actor[32], name[16];
				unsigned n, flags;
			} part;
			static_assert( sizeof part == 56 );
			source.read( &part, sizeof part );
			require( part.n && !( part.n % 3 ) && part.n < 16000000 && part.flags <= 3, "Invalid geometry" );
			int side = !std::strncmp( part.name, "legL", 16 )	? 0
					   : !std::strncmp( part.name, "legR", 16 ) ? 1
																: 2;
			if ( !std::strncmp( part.actor, "nell", 32 ) &&
				 ( side < 2 || !std::strncmp( part.name, "skirt", 16 ) ) ) {
				std::map<std::array<float, 3>, unsigned> index;
				Skirt::Face face{};
				for ( unsigned k = 0; k < part.n; ++k ) {
					float v[10];
					source.read( v, sizeof v );
					const V3 p{ v[0], v[1], v[2] }, n{ v[3], v[4], v[5] };
					require( std::isfinite( simd_dot( p, p ) + simd_dot( n, n ) ), "Nonfinite ORR2 site" );
					if ( side < 2 ) {
						leg[side].push_back( { p, n } );
						continue;
					}
					auto [it, added] =
						index.emplace( std::array{ p.x, p.y, p.z }, unsigned( skirt.sites.size() ) );
					if ( added )
						skirt.sites.emplace_back( p );
					face[k % 3] = it->second;
					if ( k % 3 == 2 )
						skirt.faces.push_back( face );
				}
			} else
				source.skip( 40 * part.n );
			source.skip( ( part.flags & 1 ? 2 * ( part.n / 3 ) : 0 ) + ( part.flags & 2 ? 8 * part.n : 0 ) );
			if ( !skirt.faces.empty() && !leg[0].empty() && !leg[1].empty() )
				break;
		}
		require( skirt.sites.size() == 111785 && skirt.faces.size() == 216266 && leg[0].size() == 55656 &&
					 leg[1].size() == 55656,
				 "Incomplete Nell skirt or legs" );
		skirt.positions.resize( skirt.sites.size() );
		skirt.build( 0, unsigned( skirt.faces.size() ) );
	}
};

struct Reading {
	float floor = 1e5f, knee = 1e5f, determinant = 1;
	V3 low{}, closest{};
	int crossing[2][3]{};
	struct Hit {
		V3 legBind, skirtBind, seat;
	} first[2][3]{};
	V3 kneeCentre[2];
	float exposed[2]{}, front = 1.e5f, tail = 1.e5f;
	float maxStep = 0, longestRatio = 0, areaRatio = 0;
	V3 extreme{};
};

// Transform an orthonormal basis in the bind triangle to the posed triangle.
// The larger singular value comes from the largest eigenvalue of F^T F.
// Their product is the area ratio, also reliable near a collapsed triangle.
struct Stretch {
	float major, minor;
};
Stretch principal( V3 u, V3 v, V3 x, V3 y, float length, float area, float areaRatio ) {
	const V3 a = x / length;
	const V3 b = ( length * y - simd_dot( u, v ) * a ) / area;
	const float aa = simd_dot( a, a ), bb = simd_dot( b, b ), ab = simd_dot( a, b );
	const float major = std::sqrt( .5f * ( aa + bb + std::sqrt( ( aa - bb ) * ( aa - bb ) + 4.f * ab * ab ) ) );
	const float minor = major > 0 ? areaRatio / major : 0;
	require( std::isfinite( major ) && std::isfinite( minor ), "Nonfinite principal stretch" );
	return { major, minor };
}

void checkStretch() {
	// Rigid rotation of an oblique triangle must preserve both lengths.
	const V3 u{ 2, 0, 0 }, v{ 1, 2, 0 };
	const auto rigid = principal( u, v, V3{ 0, 0, 2 }, V3{ 2, 0, 1 }, 2, 4, 1 );
	require( std::abs( rigid.major - 1 ) < 1.e-5f && std::abs( rigid.minor - 1 ) < 1.e-5f,
			 "Rigid rotation changed stretch" );
	// A positive unit-determinant shear hides from the first edge and area checks.
	const V3 y = v + 2.f * u;
	const auto shear = principal( u, v, u, y, 2, 4, simd_cross( u, y ).z / 4.f );
	require( std::abs( shear.major - ( std::sqrt( 2.f ) + 1 ) ) < 1.e-5f &&
				 std::abs( shear.minor - ( std::sqrt( 2.f ) - 1 ) ) < 1.e-5f,
			 "Missed area-preserving skirt shear" );
}

struct Distribution {
	// Equal weight per valid triangle per tick. Only percentiles are rounded.
	std::array<unsigned, 8193> bins{};
	unsigned count = 0;
	float low = std::numeric_limits<float>::infinity(), high = 0;
	void add( float value ) {
		low = std::min( low, value );
		high = std::max( high, value );
		++bins[unsigned( std::min( 8192.f, value * 1000.f + .5f ) )];
		++count;
	}
	float percentile( unsigned p ) const {
		unsigned rank = ( count * p + 99 ) / 100;
		for ( size_t i = 0; i + 1 < bins.size(); ++i ) {
			if ( rank <= bins[i] )
				return float( i ) / 1000.f;
			rank -= bins[i];
		}
		return std::numeric_limits<float>::infinity();
	}
	void print( const char* which ) const {
		std::printf( "    %s min %.4f p01 %.3f p05 %.3f p50 %.3f p95 %.3f p99 %.3f max %.4f\n", which, low,
					 percentile( 1 ), percentile( 5 ), percentile( 50 ), percentile( 95 ), percentile( 99 ),
					 high );
	}
};

struct StretchStudy {
	Distribution major, minor;
	struct Location {
		int tick;
		size_t face;
		V3 bind;
		void print( const char* which ) const {
			std::printf( "    %s @%d BVH face %zu bind centroid cm (%.2f %.2f %.2f)\n", which, tick, face,
						 bind.x, bind.y, bind.z );
		}
	} longest{}, shortest{};

	void measure( const Skirt& skirt, Reading& sample, int tick, size_t stride ) {
		// Preserve the original edge and area checks, including their rest-face exclusions.
		for ( size_t j = 0; j < skirt.faces.size(); j += stride ) {
			const auto [a, b, c] = skirt.faces[j];
			const auto u = skirt.sites[b].bind - skirt.sites[a].bind;
			const auto v = skirt.sites[c].bind - skirt.sites[a].bind;
			const float area = simd_length( simd_cross( u, v ) ), length = simd_length( u );
			if ( area < .04f || length < .25f )
				continue;
			const auto x = skirt.positions[b] - skirt.positions[a];
			const auto y = skirt.positions[c] - skirt.positions[a];
			const float areaRatio = simd_length( simd_cross( x, y ) ) / area;
			sample.longestRatio = std::max( sample.longestRatio, simd_length( x ) / length );
			sample.areaRatio = std::max( sample.areaRatio, areaRatio );
			const auto s = principal( u, v, x, y, length, area, areaRatio );
			if ( !major.count || s.major > major.high )
				longest = { tick, j, skirt.sites[a].bind + ( u + v ) / 3.f };
			if ( s.minor < minor.low )
				shortest = { tick, j, skirt.sites[a].bind + ( u + v ) / 3.f };
			major.add( s.major );
			minor.add( s.minor );
		}
	}

	void report( size_t faces, size_t ticks, size_t stride ) const {
		require( major.count > 0, "No measurable skirt faces" );
		std::printf( "  Principal stretch, stride %zu, %zu ticks, %zu valid of %zu visited per tick "
					 "(%zu total faces). Percentiles rounded to .001x, inf above 8.191x\n",
					 stride, ticks, major.count / ticks, ( faces + stride - 1 ) / stride, faces );
		major.print( "major" );
		minor.print( "minor" );
		longest.print( "max major" );
		shortest.print( "min minor" );
	}
};

Reading measure( Outfit& outfit, const Rig& rig, V3 eye ) {
	Reading sample;
	for ( auto offset : rig.skirt )
		require( std::isfinite( simd_length_squared( offset ) ), "Invalid skirt" );
	auto& skirt = outfit.skirt;
	V3 knee[2];
	const auto seat = simd_inverse( rig.bones[0] );
	for ( int side = 0; side < 2; ++side ) {
		knee[side] = transform( rig.bones[10 + 3 * side], V3{ 1.2f, side ? 8.8f : -8.8f, 49.3f } );
		sample.kneeCentre[side] = transform( seat, knee[side] );
	}
	float closest = 1e6f;
	const float ground = rig.position.z - rig.supportZ();
	for ( size_t i = 0; i < skirt.sites.size(); ++i ) {
		const auto& site = skirt.sites[i];
		const V3 p = transform( rig.bones[0], site.pose( rig.skirt, sample.determinant ) );
		const float delta = simd_distance( skirt.positions[i], p );
		if ( delta > sample.maxStep ) {
			sample.maxStep = delta;
			sample.extreme = site.bind;
		}
		skirt.positions[i] = p;
		if ( site.bind.z < 30 ) {
			if ( site.bind.x > 10 )
				sample.front = std::min( sample.front, p.z );
			if ( site.bind.x < -20 )
				sample.tail = std::min( sample.tail, p.z );
		}
		const float floor = p.z + ground;
		if ( floor < sample.floor ) {
			sample.floor = floor;
			sample.low = site.bind;
		}
		const float d = std::min( simd_length_squared( p - knee[0] ), simd_length_squared( p - knee[1] ) );
		if ( d < closest ) {
			closest = d;
			sample.closest = site.bind;
		}
	}
	// Signed gap to the ClothTest inner knee sphere, not the leg surface.
	sample.knee = sqrtf( closest ) - 5.1f;
	skirt.refit();
	for ( int side = 0; side < 2; ++side ) {
		const auto& corners = outfit.leg[side];
		int total = 0, clear = 0;
		for ( size_t i = 0; i < corners.size(); i += 3 ) {
			Triangle tri;
			float height = 0;
			for ( int j = 0; j < 3; ++j ) {
				const auto& v = corners[i + j];
				tri.p[j] = v.pose( rig, side );
				height += v.p.z / 3.f;
			}
			// Label triangles by bind centroid. Tally each intersecting
			// triangle once, even when it crosses several layers.
			const int area = height < 36 ? 0 : height < 60 ? 1 : 2;
			if ( auto face = skirt.intersect( Surface{ tri, tri.box() } ) ) {
				if ( !sample.crossing[side][area]++ ) {
					auto& at = sample.first[side][area];
					at.legBind = ( corners[i].p + corners[i + 1].p + corners[i + 2].p ) / 3.f;
					const auto [a, b, c] = *face;
					at.skirtBind = ( skirt.sites[a].bind + skirt.sites[b].bind + skirt.sites[c].bind ) / 3.f;
					at.seat = transform(
						seat, ( skirt.positions[a] + skirt.positions[b] + skirt.positions[c] ) / 3.f );
				}
			}
			// Sample distributed ORR2 toe and heel corners. Exposure only
			// means an unobstructed line to the camera through this skirt.
			if ( corners[i].p.z < 8 && ( i / 3 ) % 32 == 0 ) {
				++total;
				clear += !skirt.intersect( Sightline( tri.p[0], eye ) );
			}
		}
		require( total > 0, "Missing shoe samples" );
		sample.exposed[side] = float( clear ) / total;
	}
	return sample;
}

struct Camera {
	float yaw, pitch = .128f, zoom = 1.13f, level = 0;
	bool portrait = false;
	void answer() { throw std::logic_error( "Unexpected answer" ); }
	void setPortrait( bool ) { throw std::logic_error( "Unexpected cut" ); }
	void reviewMark( uint16_t ) { throw std::logic_error( "Unexpected mark" ); }
	V3 eye( const Rig& rig, const City& city ) {
		level += ( .5f * ( rig.position.z + rig.supportZ() ) - level ) * .19f;
		const V3 forward{ cosf( pitch ) * cosf( yaw ), cosf( pitch ) * sinf( yaw ), -sinf( pitch ) };
		const V3 target{ rig.position.x, rig.position.y, level + 93.f };
		const V3 p = city.camera( target, target - forward * ( 152.f + 305.f * zoom ) ) - rig.position;
		const float c = cosf( rig.yaw ), s = sinf( rig.yaw );
		return { c * p.x + s * p.y, c * p.y - s * p.x, p.z };
	}
};

int run( const char* kind, const char* angle ) {
	checkStretch();
	Outfit outfit;
	const JumpRoute route( kind );
	Camera camera{ angle ? std::stof( angle ) : route.defaultYaw() };
	require( std::isfinite( camera.yaw ), "Invalid yaw" );
	std::printf( "Bell Street start X %.2f cm yaw %.4f rad\n", route.startX(), camera.yaw );
	Controls controls;
	controls.start( 0, 0 );
	route.queue( controls );
	City city;
	Rig rig;
	rig.position.x = route.startX();
	Cast cast;
	Procession procession;
	cast.load();
	procession.load();
	const auto update = [&]( float dt ) {
		procession.step( dt, rig.position );
		city.stream( rig.position );
		cast.step( dt, rig.position, city );
		procession.RegisterContact( cast );
	};
	update( 0 );
	std::vector<Reading> samples( route.defaultFrames() * 2 );
	constexpr size_t stride = 31;
	StretchStudy sampled;
	// Copy only the inputs to Site::pose. Retaining Rig would trigger copy-on-write at the next step.
	decltype( Rig::skirt ) worstSkirt{};
	M4 worstSeat{};
	int depart = -1, apex = -1, landing = -1, low = 0, knee = 0, determinant = 0;
	float peak = 0;
	const int cue = int( route.jumpTick() );
	for ( int tick = 0; tick < int( samples.size() ); ++tick ) {
		require( controls.due( double( tick + 1 ) / 120., tick ) == uint64_t( tick + 1 ), "Late controls" );
		const auto cmd = controls.consume( tick, camera );
		require( cmd.jump == ( tick == cue ), "Missing or repeated jump input" );
		rig.stepTick( worldWish( 0, cmd.forward, cmd.side ), cmd.sprint, city, cast, cmd.jump, cmd.dash );
		update( 1.f / 120 );
		const auto eye = camera.eye( rig, city );
		rig.pose( float( tick + 1 ) / 120.f );
		require( rig.supportZ() == 0 && city.floor( rig.position ) == 0, "Off level Bell Street" );
		auto& s = samples[tick] = measure( outfit, rig, eye );
		sampled.measure( outfit.skirt, s, tick, stride );
		// A moving sampled maximum can conceal a local regression. Check
		// the same complete surfaces on each revision, before reusing them.
		if ( tick == 64 || tick == 140 || tick == 195 ||
			 ( route.isDash() && ( tick == 240 || tick == 277 || tick == 300 ) ) ) {
			Reading fixed;
			StretchStudy all;
			all.measure( outfit.skirt, fixed, tick, 1 );
			std::printf( "  Fixed tick %d high %.4f low %.4f area %.4f\n", tick, all.major.high, all.minor.low,
						 fixed.areaRatio );
		}
		if ( sampled.longest.tick == tick ) {
			std::copy_n( rig.skirt, std::size( worstSkirt ), worstSkirt );
			worstSeat = rig.bones[0];
		}
		if ( route.isDash() && tick >= 217 && tick < 300 ) {
			const auto seat = simd_inverse( rig.bones[0] );
			const auto foot = transform( seat, transform( rig.bones[11], V3{ -.8f, -8.8f, 10 } ) );
			std::printf( "drift %d move %.2f rear %.1f/%.1f %.1f/%.1f %.1f/%.1f knee %.1f/%.1f foot %.1f/%.1f "
						 "hem %.1f/%.1f\n",
						 tick, s.maxStep, rig.skirt[8].x, rig.skirt[8].z, rig.skirt[24].x, rig.skirt[24].z,
						 rig.skirt[40].x, rig.skirt[40].z, s.kneeCentre[0].x, s.kneeCentre[0].z, foot.x, foot.z,
						 s.front, s.tail );
		}
		if ( s.floor < samples[low].floor )
			low = tick;
		if ( s.knee < samples[knee].knee )
			knee = tick;
		if ( s.determinant < samples[determinant].determinant )
			determinant = tick;
		if ( rig.airborne() ) {
			if ( depart < 0 )
				depart = tick;
			if ( rig.position.z > peak ) {
				peak = rig.position.z;
				apex = tick;
			}
		} else if ( depart >= 0 && landing < 0 )
			landing = tick;
	}
	require( depart > cue && apex > depart && landing > apex && !rig.airborne(), "Missing jump or recovery" );
	std::printf( "%s at 120 Hz, cm. Cue %d air %d apex %d landing %d. Minima and bind XYZ\n", kind, cue, depart,
				 apex, landing );
	const auto hem = samples[low].low, near = samples[knee].closest;
	std::printf(
		"  hem %.3f @%d (%.2f %.2f %.2f)  knee sphere %.3f @%d (%.2f %.2f %.2f)  determinant %.3f @%d\n",
		samples[low].floor, low, hem.x, hem.y, hem.z, samples[knee].knee, knee, near.x, near.y, near.z,
		samples[determinant].determinant, determinant );
	std::puts( "  tick | hem, knee sphere, determinant | crossing triangles (lower leg, knee, thigh) L/R | "
			   "unmasked shoe samples L/R" );
	int failures = 0, masked = 0, pictures = 0;
	int maxStep = 1, stretch = 0, area = 0;
	for ( int i = 0; i < int( samples.size() ); ++i ) {
		const auto& s = samples[i];
		const auto *l = s.crossing[0], *r = s.crossing[1];
		const bool error = s.floor < 0 || s.determinant <= 0 || l[0] || l[1] || l[2] || r[0] || r[1] || r[2];
		if ( i >= depart && i < landing && i % 2 ) {
			++pictures;
			masked += s.exposed[0] == 0 && s.exposed[1] == 0;
		}
		if ( i == 0 || i + 1 == int( samples.size() ) || i == low || i == knee || i == determinant ||
			 i == cue || i == depart - 1 || i == depart || i == apex || i == landing - 1 || i == landing ||
			 ( i >= cue - 12 && i <= landing + 36 && i % 6 == 3 ) || ( error && failures < 2 ) )
			std::printf( "  %3d | %6.2f %6.2f %.3f | %d %d %d / %d %d %d | %.1f%% %.1f%%\n", i, s.floor, s.knee,
						 s.determinant, l[0], l[1], l[2], r[0], r[1], r[2], 100 * s.exposed[0],
						 100 * s.exposed[1] );
		if ( i > 0 && samples[maxStep].maxStep < s.maxStep )
			maxStep = i;
		if ( samples[stretch].longestRatio < s.longestRatio )
			stretch = i;
		if ( samples[area].areaRatio < s.areaRatio )
			area = i;
		failures += error;
	}
	const auto& m = samples[maxStep];
	std::printf( "  max local step %.2f cm @%d (%.1f %.1f %.1f), sampled max length %.2fx @%d area %.2fx @%d\n",
				 m.maxStep, maxStep, m.extreme.x, m.extreme.y, m.extreme.z, samples[stretch].longestRatio,
				 stretch, samples[area].areaRatio, area );
	// Reuse the position buffer after the last step.
	auto& skirt = outfit.skirt;
	sampled.report( skirt.faces.size(), samples.size(), stride );
	Reading peakReading;
	StretchStudy full;
	for ( size_t i = 0; i < skirt.sites.size(); ++i ) {
		const auto local = skirt.sites[i].pose( worstSkirt, peakReading.determinant );
		skirt.positions[i] = transform( worstSeat, local );
	}
	full.measure( skirt, peakReading, sampled.longest.tick, 1 );
	std::printf( "  All faces at sampled max major tick %d only, max first edge %.3fx area %.3fx\n",
				 sampled.longest.tick, peakReading.longestRatio, peakReading.areaRatio );
	full.report( skirt.faces.size(), 1, 1 );
	for ( int k = 0; k < 5; ++k ) {
		const int i = depart + ( landing - depart ) * k / 4;
		std::printf( "  hem front/back relative to root %d %.1f %.1f cm\n", i, samples[i].front,
					 samples[i].tail );
	}
	// First crossing triangle centroids at peak contact. These locate the
	// affected fold in the original mesh and in the solver's seat space.
	for ( int side = 0; side < 2; ++side ) {
		for ( int area = 0; area < 3; ++area ) {
			int first = -1, last = -1, worst = 0, count = 0;
			for ( int i = 0; i < int( samples.size() ); ++i ) {
				const int n = samples[i].crossing[side][area];
				if ( !n )
					continue;
				if ( first < 0 )
					first = i;
				last = i;
				++count;
				if ( n > samples[worst].crossing[side][area] )
					worst = i;
			}
			if ( !count )
				continue;
			const auto& s = samples[worst];
			const auto [leg, cloth, seat] = s.first[side][area];
			const V3 joint = s.kneeCentre[side];
			std::printf( "  %c %s %d ticks first %d last %d peak %d @%d. Bind leg (%.1f %.1f %.1f) skirt "
						 "(%.1f %.1f %.1f) seat skirt (%.1f %.1f %.1f) knee (%.1f %.1f %.1f)\n",
						 side ? 'R' : 'L',
						 area == 0	 ? "lower"
						 : area == 1 ? "knee"
									 : "thigh",
						 count, first, last, s.crossing[side][area], worst, leg.x, leg.y, leg.z, cloth.x,
						 cloth.y, cloth.z, seat.x, seat.y, seat.z, joint.x, joint.y, joint.z );
		}
	}
	std::printf( "  fully masked sampled shoes %d/%d airborne movie frames, %d ticks with ground, inversion or "
				 "leg crossing\n",
				 masked, pictures, failures );
	// Negative controls on a discarded copy. Disable the drape, move the
	// right knee into the inner lining and then lower the train into stone.
	Rig bad = rig;
	for ( auto& offset : bad.skirt )
		offset = {};
	const V3 lining = transform( bad.bones[0], V3{ 11.42f, 8.77f, 54.40f } );
	const V3 kneeAtRest = transform( bad.bones[13], V3{ 1.2f, 8.8f, 49.3f } );
	for ( int i = 12; i <= 14; ++i )
		bad.bones[i].columns[3].xyz += lining - kneeAtRest;
	require( measure( outfit, bad, V3{ 0, -400, 140 } ).crossing[1][1] > 0, "Missed knee through lining" );
	bad.bones[0].columns[3].z -= 30;
	require( measure( outfit, bad, V3{ 0, -400, 140 } ).floor < 0, "Missed submerged hem" );
	return failures ? 1 : 0;
}
} // namespace

int main( int argc, char** argv ) {
	try {
		require( argc <= 3, "Pass a jump route and optional yaw in radians" );
		return run( argc >= 2 ? argv[1] : "run", argc == 3 ? argv[2] : nullptr );
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "Jump cloth failed, %s\n", e.what() );
		return 1;
	}
}
