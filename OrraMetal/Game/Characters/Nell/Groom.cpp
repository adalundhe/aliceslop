#include "Game/Characters/Nell/Groom.hpp"
#include "Game/Characters/Nell/NellPart.hpp"
#include "Game/City/Filament.hpp"
#include "Game/Characters/Garments/Drape.hpp"
#include "Game/Characters/Nell/HairMotion.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <zlib.h>

namespace orra {
namespace {
using Bytes = std::vector<uint8_t>;

void require( bool ok, const char* msg ) {
	if ( !ok )
		throw std::runtime_error( std::string( "Nell groom: " ) + msg );
}

template <typename T> T readAt( const uint8_t* p ) {
	T value;
	std::memcpy( &value, p, sizeof value );
	return value;
}
struct Cursor {
	const uint8_t* p;
	size_t left;
	const uint8_t* take( size_t n ) {
		require( n <= left, "truncated packet" );
		const uint8_t* value = p;
		p += n;
		left -= n;
		return value;
	}
	void expect( const char* marker ) { require( !std::memcmp( take( 4 ), marker, 4 ), marker ); }
	uint32_t u32() { return readAt<uint32_t>( take( 4 ) ); }
};

Bytes unpack( const char* file, bool cast = false ) {
	const std::string path = std::string( "AliceSlop/Content/Orra/" ) + file;
	std::ifstream in( path, std::ios::ate | std::ios::binary );
	if ( !in )
		throw std::runtime_error( "Missing Nell asset " + path );
	const auto length = in.tellg();
	require( length > 8 && length < 500000000, "invalid packet size" );
	Bytes data( static_cast<size_t>( length ) );
	in.seekg( 0 );
	if ( !in.read( reinterpret_cast<char*>( data.data() ), length ) )
		throw std::runtime_error( "Unreadable Nell asset " + path );
	Cursor cur{ data.data(), data.size() };
	if ( cast ) {
		if ( !std::memcmp( cur.p, "ORR2", 4 ) )
			return data;
		cur.expect( "ORZ1" );
	}
	const uint32_t n = cur.u32();
	require( n > 8 && n <= ( cast ? 500000000u : 180000000u ), "invalid unpacked size" );
	Bytes raw( n );
	uLongf expected = n;
	uLong input = cur.left;
	if ( uncompress2( raw.data(), &expected, cur.p, &input ) != Z_OK || expected != n || input != cur.left )
		throw std::runtime_error( "Corrupt Nell asset " + path );
	return raw;
}

// Unaligned triples in NG03 and ORR2 are 12 bytes, simd_float3 is 16.
struct XYZ {
	float x, y, z;
	V3 vec() const { return V3{ x, y, z }; }
	bool operator==( const XYZ& a ) const { return x == a.x && y == a.y && z == a.z; }
};
struct Hash {
	size_t operator()( const XYZ& a ) const {
		const std::hash<float> hf;
		return hf( a.x ) ^ ( hf( a.y ) << 1 ) ^ ( hf( a.z ) >> 1 );
	}
};
struct Layer {
	const uint8_t* rest = nullptr;
	const uint8_t* visible = nullptr;
	std::vector<V3> fitted;
	std::vector<uint32_t> links;
};
struct Path {
	uint8_t count, r, g, b, tier, wide, close, loose;
};
struct Weight {
	uint32_t index[4];
	float w[4], radius;
};
static_assert( sizeof( XYZ ) == 12 && sizeof( Path ) == 8 && sizeof( Weight ) == 36 );

V3 unit( V3 d ) {
	float dd = simd_dot( d, d );
	require( dd > 1.e-14f && std::isfinite( dd ), "collapsed strand" );
	return d / std::sqrt( dd );
}

void ribbon( std::vector<uint32_t>& indices, uint32_t start, uint32_t end ) {
	const auto a = 2 * start, b = 2 * end;
	indices.insert( indices.end(), { a, b, a + 1, a + 1, b, b + 1 } );
}

void append( Groom& out, V3 centre, float radius, V3 tangent, float u, V4 colour, uint32_t link ) {
	out.links.push_back( link );
	out.knots.push_back(
		{ simd_make_float4( centre, radius ), simd_make_float4( unit( tangent ), u ), colour } );
}

// All intervals touching an articulated station are preserved separately.
// At focus the 3D error bounds every view's transverse component. Test all
// skipped knots, including inflections, in root-to-tip order. Keep sharp
// changes of ribbon direction, nonlinear tapers and varying NL01 pigments.
bool wideChord( const Knot* knots, uint32_t last ) {
	const auto& a = knots[0];
	const auto& b = knots[last];
	const V3 chord = b.p.xyz - a.p.xyz;
	const float length = simd_length( chord );
	if ( length <= 1.e-7f )
		return false;
	const V3 axis = chord / length;
	constexpr float minAlignment = .995f; // Within about 5.7 degrees of the chord.
	if ( simd_dot( a.t.xyz, axis ) < minAlignment || simd_dot( b.t.xyz, axis ) < minAlignment ||
		 simd_any( a.d != b.d ) )
		return false;
	constexpr float toleranceCm = Groom::wideErrorPixels / Groom::widePixelsPerCm;
	float previous = 0.f;
	for ( uint32_t j = 1; j < last; ++j ) {
		const auto& k = knots[j];
		const V3 offset = k.p.xyz - a.p.xyz;
		const float t = simd_dot( offset, axis ) / length;
		if ( t <= previous || t >= 1.f || simd_dot( k.t.xyz, axis ) < minAlignment || simd_any( k.d != a.d ) )
			return false;
		const float radius = a.p.w + t * ( b.p.w - a.p.w );
		if ( std::abs( radius - k.p.w ) > .02f * k.p.w )
			return false;
		const float errorCm = simd_length( offset - t * chord );
		if ( errorCm > toleranceCm )
			return false;
		previous = t;
	}
	return true;
}

V4 pigment( Path curve ) {
	// Match the connected Blender nodes verified by Art/export_yard_groom.py.
	// The first two bytes of a ramp strand are a single random coordinate.
	if ( curve.b == 254 )
		return { .045f, .013f, .006f, 1.f };
	if ( curve.b < 254 )
		return { curve.r / 255.f, curve.g / 255.f, curve.b / 255.f, 1.f };
	const float x = ( curve.r + 256 * curve.g ) / 65535.f;
	const V4 dark{ .006f, .002f, .001f, 0 }, mid{ .029f, .009f, .005f, 0 }, light{ .203f, .088f, .042f, 0 };
	return x <= .88f ? dark + ( mid - dark ) * ( x / .88f ) : mid + ( light - mid ) * ( ( x - .88f ) / .12f );
}

bool misses( V3 chord, V3 sample ) {
	const float t =
		std::clamp( simd_dot( sample, chord ) / std::max( 1.e-12f, simd_dot( chord, chord ) ), 0.f, 1.f );
	return simd_length_squared( sample - chord * t ) > .018f * .018f;
}

// Account for bends with inflections, even when the midpoint lies on the chord.
// The close and wide index buffers share these fitted knots.
void curve( Groom& out, int count, V4 dye, const V3* p, const float* radii, const uint32_t* links ) {
	const int last = count - 1;
	for ( int j = 0; j <= last; ++j ) {
		V3 a = p[std::max( 0, j - 1 )], b = p[j], c = p[std::min( j + 1, last )];
		V3 axis = c - a;
		append( out, b, radii[j], axis, float( j ) / last, dye, links[j] );
		if ( j == last )
			continue;
		const V3 d = p[std::min( j + 2, last )];
		const V3 u = .5f * axis, end = .5f * ( d - b ), delta = c - b;
		const V3 v = 3.f * delta - 2.f * u - end, w = u + end - 2.f * delta;
		auto offset = [&]( float t ) { return t * ( u + t * ( v + t * w ) ); };
		auto insert = [&]( float t ) {
			const float r = radii[j] + ( radii[j + 1] - radii[j] ) * t;
			append( out, b + offset( t ), r, u + t * ( 2.f * v + 3.f * t * w ), ( j + t ) / last, dye,
					interiorGuide( links[j], links[j + 1], unsigned( t * 4 ) ) );
			++out.extraKnots;
		};
		V3 q = offset( .25f ), m = offset( .5f ), s = offset( .75f );
		const bool bend = j && j + 1 < last && simd_length_squared( b + c - a - d ) > .288f * .288f;
		if ( !bend && !misses( delta, m ) && !misses( delta, q ) && !misses( delta, s ) )
			continue;
		if ( misses( m, q ) )
			insert( .25f );
		insert( .5f );
		if ( misses( delta - m, s - m ) )
			insert( .75f );
	}
}

void followers( Cursor& ng, Groom& out, const Layer& source, int layer, std::bitset<65536>& unique, FlyawayFit& additional ) {
	constexpr uint32_t curveCounts[] = { 41898, 50744, 1928 };
	constexpr uint32_t knotCounts[] = { 1573050, 1913092, 31830 };
	const uint32_t curves = ng.u32(), points = ng.u32();
	require( curves == curveCounts[layer] && points == knotCounts[layer], "NG03 path counts" );
	const uint8_t* paths = ng.take( sizeof( Path ) * curves );
	const bool poly = layer == 2;
	uint32_t read = 0;
	for ( uint32_t i = 0; i < curves; ++i ) {
		const Path path = readAt<Path>( paths + sizeof( Path ) * i );
		require( path.count >= 3 && path.count <= 96 && path.tier <= 2 && path.wide && path.close,
				 "invalid path header" );
		if ( poly ) {
			require( path.count == ( i < 762 ? 28 : 9 ) && !path.tier && path.b < 254 && path.loose == 1,
					 "incorrect free or temple hair" );
		} else {
			const bool flyaway = i < ( layer == 0 ? 5123u : 6104u );
			require( path.loose == flyaway && path.b == 255 - flyaway, "invalid dye encoding" );
			if ( flyaway )
				++out.flyaways;
			else
				unique.set( path.r + 256 * path.g );
		}
		read += path.count;
		require( read <= points, "path outside NG03 bank" );
		V3 p[96];
		float radii[96];
		uint32_t links[96]{};
		for ( int j = 0; j < path.count; ++j ) {
			const Weight knot = readAt<Weight>( ng.take( sizeof( Weight ) ) );
			V3 point{};
			float sum = 0;
			bool linked = false;
			for ( int k = 0; k < 4; ++k ) {
				require( knot.index[k] < source.fitted.size() && std::abs( knot.w[k] ) < 1.5f,
						 "invalid NG03 attachment" );
				// A negative coefficient can lift a flyaway off its parent lock.
				point += source.fitted[knot.index[k]] * knot.w[k];
				if ( knot.w[k] != 0 ) {
					// Even the negative weights on loose fibres share the carrier's
					// material station. Reject a mixed ring rather than averaging pins.
					const auto key = source.links[knot.index[k]];
					require( !linked || links[j] == key, "mixed NG03 guide ring" );
					links[j] = key;
					linked = true;
				}
				sum += knot.w[k];
			}
			require( std::abs( sum - 1.f ) < 1.e-5f && knot.radius >= 0.f && knot.radius < .012f,
					 "invalid NG03 weight or gauge" );
			p[j] = point;
			radii[j] = knot.radius;
		}
		// A stable nested selection per curve preserves the source dye.
		// Never re-roll visibility from frame to frame or average pigments.
		V4 dye = pigment( path );
		if ( !path.loose ) {
			const uint32_t rank = ( i + 1237 * layer ) * 2654435769u;
			dye.w = Groom::densityGroup( rank, path.tier == 2 );
		}
		const auto first = out.knots.size();
		FibreDetail::Point sourcePath[96];
		const auto stations = std::span<const FibreDetail::Point>( sourcePath, path.count );
		if ( poly || ( layer == 1 && path.loose ) )
			for ( unsigned j = 0; j < path.count; ++j )
				sourcePath[j] = { p[j], radii[j], links[j] };
		unsigned bank;
		if ( poly ) {
			// Classify on the imported stations. An extra quarter must
			// never change a guide key, root, hand or contact family.
			Knot original[96];
			for ( unsigned j = 0; j < path.count; ++j )
				original[j].p = simd_make_float4( p[j], radii[j] );
			bank = TempleRange::identify( original, path.count );
			const auto fit = FibreDetail::append( out, stations, dye, NellFlyaways::pitchCm );
			out.extraKnots += fit.count - path.count;
		} else {
			curve( out, path.count, dye, p, radii, links );
			bank = TempleRange::identify( out.knots.data() + first, unsigned( out.knots.size() - first ) );
		}
		if ( poly || ( layer == 1 && path.loose ) ) {
			using Region = FlyawayFit::Region;
			const auto region = poly ? ( path.count == 9 ? Region::Edge : Region::Length ) : Region::Crown;
			additional.follow<NellFlyaways>( region, i, stations, dye, bank );
		}
		const uint32_t randomCode = poly ? 0u : 1u + path.r + 256u * path.g;
		out.paths.push_back( { uint8_t( bank ), 0, randomCode } );
		if ( path.tier == 2 )
			++out.inner;
	}
	require( read == points, "unbound strand rows" );
	out.ngCurves += curves;
	out.originalKnots += points;
}

struct Head {
	const uint8_t *vertices, *tags;
	uint32_t count;
};

Head readHead( Cursor cast ) {
	cast.expect( "ORR2" );
	auto batches = cast.u32();
	require( batches <= 1024, "invalid cast" );
	for ( uint32_t i = 0; i < batches; ++i ) {
		const auto actor = cast.take( 32 ), part = cast.take( 16 );
		uint32_t n = cast.u32(), flags = cast.u32();
		require( n <= 6000000 && !( n % 3 ) && flags <= 3, "invalid cast part" );
		Head h{ cast.take( n * 40 ), cast.take( ( flags & 1 ) ? ( n / 3 ) * 2 : 0 ), n };
		cast.take( ( flags & 2 ) ? n * 8 : 0 );
		if ( !std::memcmp( actor, "nell", 5 ) && !std::memcmp( part, "head", 5 ) ) {
			require( flags == 3, "missing Nell head tags" );
			return h;
		}
	}
	throw std::runtime_error( "Missing Nell head in cast" );
}

struct Row {
	XYZ uvw;
	uint32_t id;
};

// NL01 stores a constant (u,v) for each visible filament, increasing w by
// arc length. Group corners by those exact values rather than measuring the
// nearest strand in pose space. The three end-cap splits share the same w.
void filaments( Cursor& nl, Groom& out, const Layer& source, Head head, int layer, Filament& refine ) {
	const uint32_t n = nl.u32();
	require( n == source.fitted.size(), "NL01 carrier count" );
	const uint8_t* coords = nl.take( n * 12 );
	require( crc32( 0, coords, n * 12 ) == ( layer ? 0xabc5c0a3u : 0x1c6f482fu ), "NL01 carrier hash" );
	std::vector<Row> rows;
	rows.reserve( n );
	uint32_t facial = 0;
	for ( uint32_t i = 0; i < n; ++i ) {
		if ( !source.visible[i] )
			continue;
		XYZ f = readAt<XYZ>( coords + i * 12 );
		if ( f == XYZ{} ) {
			++facial;
			continue;
		} // NP01 owns these separately.
		rows.push_back( { f, i } );
	}
	require( facial == ( layer ? 0u : 34234u ), "unexpected facial carrier count" );
	auto key = []( Row x ) { return std::array<float, 3>{ x.uvw.x, x.uvw.y, x.uvw.z }; };
	std::sort( rows.begin(), rows.end(), [&]( Row a, Row b ) { return key( a ) < key( b ); } );
	// Recover the unquantized cast pigment. Split caps reuse the wall positions.
	std::unordered_map<XYZ, V3, Hash> dye;
	dye.reserve( n );
	for ( uint32_t i = 0; i < head.count; i += 3 ) {
		const uint16_t tag = readAt<uint16_t>( head.tags + 2 * ( i / 3 ) );
		if ( ( tag & 255 ) != 10 || ( tag == 266 ) != ( layer == 1 ) )
			continue;
		for ( int k = 0; k < 3; ++k ) {
			const uint8_t* v = head.vertices + ( i + k ) * 40;
			dye.try_emplace( readAt<XYZ>( v ), readAt<XYZ>( v + 24 ).vec() );
		}
	}
	std::array<V3, 3> footprint;
	unsigned stations = 0;
	auto ring = [&]( size_t& j, bool root ) {
		const auto f = rows[j].uvw;
		const uint32_t link = source.links[rows[j].id];
		V3 wall[3], tint{};
		int sides = 0;
		do {
			const uint32_t i = rows[j++].id;
			require( link == source.links[i], "mixed NL01 guide ring" );
			const auto rest = readAt<XYZ>( source.rest + 12 * i );
			auto colour = dye.find( rest );
			require( colour != dye.end(), "NL01 and cast disagree" );
			const V3 p = source.fitted[i];
			bool repeated = false;
			for ( int k = 0; k < sides; ++k )
				repeated |= simd_length_squared( wall[k] - p ) == 0;
			if ( repeated )
				continue;
			require( sides < 3, "invalid NL01 split" );
			wall[sides++] = p;
			tint += colour->second;
		} while ( j < rows.size() && rows[j].uvw == f );
		require( sides == 3, "incomplete NL01 section" );
		// Mean projected width is perimeter / pi. Each ribbon expands by half.
		float radius = ( simd_length( wall[0] - wall[1] ) + simd_length( wall[1] - wall[2] ) +
						 simd_length( wall[2] - wall[0] ) ) /
					   6.28318530718f;
		require( radius > 0.f && radius < .1f && simd_length_squared( tint ) < 10.f, "NL01 width or dye" );
		if ( root )
			std::copy_n( wall, 3, footprint.begin() );
		++stations;
		return FibreSection{ link, ( wall[0] + wall[1] + wall[2] ) / 3.f, radius,
							 simd_make_float4( tint / 3.f, 0.f ) };
	};
	size_t j = 0;
	std::vector<FibreSection> path;
	while ( j < rows.size() ) {
		path.clear();
		const XYZ f = rows[j].uvw;
		do {
			path.push_back( ring( j, path.empty() ) );
		} while ( j < rows.size() && rows[j].uvw.x == f.x && rows[j].uvw.y == f.y );
		require( path.size() >= 3, "empty NL01 filament" );
		++out.nlCurves;
		out.companions +=
			refine.append( out, path, footprint, NellPart::filament, out.nlCurves * 2159267u ) - 1;
	}
	out.filamentStations += stations;
}
} // namespace

void Groom::load( const Mesh& fitted, const void* castBytes, size_t castSize ) {
	Groom result;
	Bytes raw = unpack( "nell_groom.orra" );
	Cursor ng{ raw.data(), raw.size() };
	ng.expect( "NG03" );
	require( ng.u32() == 6, "expected six fitted sections" );
	Layer layers[3];
	constexpr uint32_t sizes[] = { 95735, 4242, 4021, 2201, 180487, 416322 };
	for ( int section = 0; section < 6; ++section ) {
		const uint32_t n = ng.u32(), corners = ng.u32();
		require( n == sizes[section] && corners > 0 && !( corners % 3 ), "incompatible NG03 section" );
		const auto rest = ng.take( n * 12 ), delta = ng.take( n * 6 );
		ng.take( n * 12 ); // normal and transverse axes belong to the solid mesh
		if ( section < 4 )
			continue;
		auto& layer = layers[section - 4];
		layer.rest = rest;
		layer.fitted.reserve( n );
		for ( uint32_t i = 0; i < n; ++i ) {
			auto d = delta + 6 * i;
			V3 shift{ float( readAt<int16_t>( d ) ), float( readAt<int16_t>( d + 2 ) ),
					  float( readAt<int16_t>( d + 4 ) ) };
			V3 p = readAt<XYZ>( rest + i * 12 ).vec() + shift * .0001f;
			require( simd_length_squared( p ) < 40000.f, "NG03 carrier outside head bind" );
			layer.fitted.push_back( p );
		}
	}
	for ( int k = 0; k < 2; ++k )
		layers[k].visible = ng.take( layers[k].fitted.size() );
	const Drape drape;
	result.study = drape.study();
	drape.apply( 0, layers[0].fitted, &layers[0].links );
	drape.apply( 1, layers[1].fitted, &layers[1].links );
	result.links.reserve( 5900000 );
	result.knots.reserve( 5900000 );
	result.paths.reserve( 117000 );
	Filament refine;
	{
		Bytes nlPacket = unpack( "nell_lock_field.orra" );
		Cursor nl{ nlPacket.data(), nlPacket.size() };
		nl.expect( "NL01" );
		Bytes localCast;
		if ( !castBytes ) {
			localCast = unpack( "cast.orra", true );
			castBytes = localCast.data();
			castSize = localCast.size();
		}
		const Head head = readHead( { static_cast<const uint8_t*>( castBytes ), castSize } );
		for ( int i = 0; i < 2; ++i )
			filaments( nl, result, layers[i], head, i, refine );
		require( nl.left == 0 && result.nlCurves == 5192 && result.filamentStations == 134452,
				 "incomplete NL01" );
	}
	const auto firstDonor = unsigned( result.knots.size() );
	FlyawayFit additional;
	std::bitset<65536> codes;
	for ( int layer = 0; layer < 3; ++layer ) {
		if ( layer == 2 ) {
			require( ng.u32() == 31830, "missing loose and feathered roots" );
			auto& loose = layers[2].fitted;
			loose.reserve( 31830 );
			for ( int j = 0; j < 31830; ++j ) {
				V3 p = readAt<XYZ>( ng.take( 12 ) ).vec();
				require( simd_length_squared( p ) < 40000.f, "invalid free hair" );
				loose.push_back( p );
			}
			drape.apply( 2, loose, &layers[2].links );
		}
		followers( ng, result, layers[layer], layer, codes, additional );
	}
	result.rampCodes = static_cast<uint32_t>( codes.count() );
	require( !ng.left && result.rampCodes == 32311 && result.inner == 68791 && result.ngCurves == 94570 &&
				 result.flyaways == 11227,
			 "incomplete NG03" );
	const auto fill = appendRoots( result, fitted, firstDonor );
	for ( const auto& r : fill.roots ) {
		V3 anchor{};
		for ( unsigned j = 0; j < 3; ++j )
			anchor += fitted.vertices.at( fitted.indices.at( 3 * r.triangle + j ) ).p.xyz * r.barycentric[j];
		require( simd_distance_squared( anchor, result.knots.at( r.first ).p.xyz ) < 1.e-8f &&
					 !result.links.at( r.first ),
				 "misplaced follicle" );
	}
	for ( const auto& r : fill.bases ) {
		V3 anchor{};
		for ( unsigned j = 0; j < 3; ++j )
			anchor += fitted.vertices.at( fitted.indices.at( 3 * r.triangle + j ) ).p.xyz * r.barycentric[j];
		require( simd_distance_squared( anchor, result.knots.at( r.first ).p.xyz ) < 1.e-8f &&
					 !result.links.at( r.first ) && !result.links.at( r.joint ),
				 "Detached hair stem" );
	}
	result.rootCurves = unsigned( fill.roots.size() );
	// Original follicle seating and coverage are complete before
	// appending new growth. Keep every original index in order.
	const size_t before = result.knots.size();
	additional.attach( result, NellFlyaways::pitchCm );
	require( !additional.additions.empty(), "Missing fine hair" );
	std::fprintf( stderr, "Fine hair %zu shafts, %zu knots on fitted follicles\n",
				  additional.additions.size(), result.knots.size() - before );
	// Append only after all source, part and existing hairline paths.
	// Earlier owners remain stable even where knot counts increased.
	refine.attach( result );
	result.validateLinks();
	result.buildIndices();
	// Supported hair crosses the orbital surface even with no hand nearby.
	// Fit once in head space so the density grid and every density level
	// start from the same attachment. Free locks fit after their own bend.
	for ( const auto& r : result.temples ) {
		if ( r.bank != 8 )
			continue;
		V3 prior{};
		float arc = 0;
		for ( uint32_t j = r.first; j < r.end; ++j ) {
			Knot& k = result.knots[j];
			V3 p = k.p.xyz, t = k.t.xyz;
			if ( j != r.first )
				arc = std::min( 4.f, arc + simd_distance( p, prior ) );
			prior = p;
			faceSurface( p, t, arc );
			k.p.xyz = p;
			k.t.xyz = t;
		}
	}
	require( result.indices.size() == 6 * ( result.knots.size() - result.ngCurves - result.nlCurves -
											result.rootCurves - result.companions ),
			 "bad ribbon topology" );
	*this = std::move( result );
}

void Groom::validateLinks() const {
	require( study && links.size() == knots.size() && !links.empty(), "incomplete guide keys" );
	std::vector<unsigned> owner( study->samples.size() );
	std::vector<bool> driven( owner.size() ), seen( owner.size() );
	unsigned next = 0;
	for ( const auto& curve : study->curves ) {
		for ( unsigned j = 0; j < curve.count; ++j ) {
			owner[curve.first + j] = next;
			driven[curve.first + j] = j >= curve.pin && j < curve.count - curve.tip;
		}
		++next;
	}
	unsigned chain = next, prior = 0;
	size_t path = 0;
	float materialCm = 0;
	for ( size_t i = 0; i < links.size(); ++i ) {
		const auto key = links[i], word = guideStation( key );
		if ( knots[i].t.w == 0 ) {
			require( path < paths.size(), "Missing guide path" );
			materialCm = paths[path++].materialCm;
			require( !materialCm || !key, "Floating guide root" );
			chain = next;
			prior = 0;
		}
		if ( !key )
			continue;
		require( word >= 4 && ( !guideToPin( key ) || guideExtent( key ) ), "Invalid guide flags" );
		const auto station = ( word >> 2 ) - 1;
		const auto last = station + unsigned( bool( word & 3u ) );
		require( station < owner.size() && last < owner.size() && owner[station] == owner[last],
				 "guide key out of bounds" );
		const bool spliced = materialCm && driven[station] != driven[last];
		require( spliced == bool( guideExtent( key ) ), "Missing or spurious guide transition" );
		if ( spliced ) {
			const auto quarter = word & 3u;
			const auto first = i - quarter, final = first + 4;
			const auto base = word - quarter;
			const bool tail = driven[station];
			require( quarter && i >= quarter && final < links.size() && tail == guideToPin( key ) &&
						 links[first] == ( tail ? base : 0u ) && links[final] == ( tail ? 0u : base + 4u ) &&
						 links[first + 1] == key - quarter + 1 && links[first + 2] == key - quarter + 2 &&
						 links[first + 3] == key - quarter + 3,
					 "Discontinuous guide transition" );
			const auto width = ( knots[final].t.w - knots[first].t.w ) * materialCm;
			require( std::abs( 128.f * width - float( guideExtent( key ) ) ) < .501f &&
						 std::abs( ( knots[i].t.w - knots[first].t.w ) * materialCm - .25f * quarter * width ) <
							 .00001f,
					 "Invalid guide transition length" );
		}
		if ( chain == next )
			chain = owner[station];
		require( chain == owner[station] && ( !prior || ( word >= prior && word - prior <= 4 ) ),
				 "discontinuous ribbon binding" );
		prior = word;
		require( driven[station] || driven[last], "invalid attachment to a pinned station" );
		if ( !( word & 3u ) )
			seen[station] = true;
	}
	require( path == paths.size(), "Unbound guide path" );
	require( driven == seen, "guides have missing followers" );
}

std::vector<float> Groom::crownDensity( bool lengths ) const {
	require( ( links.empty() && !study ) || links.size() == knots.size(), "Missing hair attachment data" );
	// Deposit the same physical diameters at every camera distance. No
	// screen-space expansion, density transfer, or motion of the camera.
	constexpr int n = CrownSide;
	const float size = lengths ? LengthsCm : CrownCm;
	const float pitch = size / n;
	const V3 low{ -.5f * size, -.5f * size, float( lengths ? LengthsBaseCm : CrownBaseCm ) };
	std::vector<float> field( n * n * n, 0.f );
	auto mobile = temples.begin();
	for ( size_t i = 1; i < knots.size(); ++i ) {
		while ( mobile != temples.end() && mobile->end <= i )
			++mobile;
		// The live field owns these entire curves, including their pins.
		if ( mobile != temples.end() && mobile->first < i )
			continue;
		const auto& a = knots[i - 1];
		const auto& b = knots[i];
		if ( b.t.w <= a.t.w || ( !links.empty() && ( links[i] || links[i - 1] ) ) )
			continue;
		const V3 step = b.p.xyz - a.p.xyz;
		const float length = simd_length( step );
		require( std::isfinite( length ) && length <= 400.f, "bad crown span" );
		const int samples = std::max( 1, int( std::ceil( 2.f * length / pitch ) ) );
		const float scale = 2.f * length / ( samples * pitch * pitch * pitch );
		for ( int j = 0; j < samples; ++j ) {
			const float t = ( j + .5f ) / samples;
			const V3 p = ( a.p.xyz - low + t * step ) / pitch - .5f;
			if ( simd_reduce_min( p ) <= -1 || simd_reduce_max( p ) >= n )
				continue;
			const V3 base = V3{ std::floor( p.x ), std::floor( p.y ), std::floor( p.z ) }, f = p - base;
			const float rho = scale * ( a.p.w + t * ( b.p.w - a.p.w ) );
			for ( int k = 0; k < 8; ++k ) {
				const int x = int( base.x ) + ( k & 1 ), y = int( base.y ) + ( ( k >> 1 ) & 1 ),
						  z = int( base.z ) + ( k >> 2 );
				if ( x < 0 || y < 0 || z < 0 || x >= n || y >= n || z >= n )
					continue;
				field[x + n * ( y + n * z )] += rho * ( ( k & 1 ) ? f.x : 1.f - f.x ) *
												( ( k & 2 ) ? f.y : 1.f - f.y ) *
												( ( k & 4 ) ? f.z : 1.f - f.z );
			}
		}
	}
	return field;
}

std::vector<V4> Groom::pack( std::span<FibreKnot> buffer ) const {
	require( ( links.empty() && !study ) || links.size() == knots.size(), "Missing hair attachment data" );
	require( !knots.empty() && knots.size() == buffer.size() && knots.size() <= UINT32_MAX / 2,
			 "invalid GPU knot count" );
	std::vector<V4> dyes;
	dyes.reserve( paths.size() );
	size_t owner = 0;
	uint32_t sampled = 0, loose = 0;
	float coordinate = 0.f;
	for ( size_t i = 0; i < knots.size(); ++i ) {
		const Knot& k = knots[i];
		if ( !paths.empty() && k.t.w == 0.f ) {
			const auto code = paths.at( owner++ ).randomCode;
			require( code <= 65536u, "invalid Curves Info coordinate" );
			sampled += code != 0;
			loose += code && k.d.w == 1.f;
			coordinate = float( code ) / 131072.f;
		}
		// The integer part is still the density group. All 17 fractional
		// bits fit exactly up to group 7, even for flat-colour flyaways.
		V4 dye = k.d;
		dye.w += coordinate;
		if ( dyes.empty() || std::memcmp( &dye, &dyes.back(), sizeof( V4 ) ) != 0 )
			dyes.push_back( dye );
		const auto index = uint32_t( dyes.size() - 1 );
		buffer[i] = { k.p, { k.t.x, k.t.y, k.t.z }, 2 * index + unsigned( pinnedHairRoot( k.t.w ) ) };
	}
	require( paths.size() == owner, "unbound fibre coordinate" );
	require( !ngCurves || ( sampled == ngCurves - 1928u && loose == flyaways ),
			 "lost NG03 Curves Info samples" );
	require( dyes.size() <= 131072, "pigment run address overflow" );
	for ( const auto& range : temples ) {
		const float scale = range.arcFactor( knots );
		range.visit( knots, [&]( unsigned j, unsigned word ) {
			auto& k = buffer[j];
			if ( range.bank != 8 )
				k.dyeAndRoot &= ~1u; // visit supplied the exact typed attachment
			if ( range.bank == 7 ) {
				// Tangent is dP per unit of this arch's material chart.
				// Its direction stays identical in the unloaded groom.
				for ( unsigned d = 0; d < 3; ++d )
					k.tangent[d] /= scale;
			}
			k.dyeAndRoot |= word;
		} );
	}
	return dyes;
}

uint32_t Groom::densityGroup( uint32_t rank, bool inner ) {
	// The lowest quarter of outer and sixteenth of inner ranks are the
	// original wide representatives. Higher ranks fade out first.
	const auto bucket = rank >> 28;
	if ( bucket >= 8 )
		return 4;
	if ( bucket >= 4 )
		return 5;
	if ( !inner )
		return 2;
	if ( bucket >= 2 )
		return 6;
	return bucket == 1 ? 7 : 3;
}

void Groom::buildIndices() {
	require( ( links.empty() && !study ) || links.size() == knots.size(), "Missing hair attachment data" );
	require( !knots.empty() && knots.size() <= UINT32_MAX / 6, "invalid ribbon knot count" );
	// Bucket only the knot ranges. Preserve source order within each motion and density.
	// Write the full triangles just once, from permanent to first to fade.
	using Range = std::pair<uint32_t, uint32_t>;
	using Band = std::array<std::vector<Range>, RibbonModes>;
	std::array<Band, RibbonLayout::wideStage + 1> groups;
	uint32_t segments = 0;
	temples.clear();
	unsigned owner = 0;
	for ( uint32_t first = 0, end; first < knots.size(); first = end ) {
		const float code = knots[first].d.w;
		require( code >= 0.f && code <= 7.f && code == std::floor( code ), "invalid ribbon group" );
		end = first + 1;
		while ( end < knots.size() && knots[end].t.w > knots[end - 1].t.w ) {
			require( knots[end].d.w == code, "mixed ribbon groups" );
			++end;
		}
		require( knots[first].t.w == 0.f && knots[end - 1].t.w == 1.f, "missing ribbon endpoint" );
		const auto fixed = paths.empty() ? 0u : paths.at( owner ).fixed;
		require( fixed + 1 < end - first, "Invalid hair attachment prefix" );
		const auto root = first + fixed;
		const unsigned bank =
			paths.empty() ? TempleRange::identify( &knots[first], end - first ) : paths[owner].bank;
		require( bank <= 9, "Invalid hair motion bank" );
		const auto path = paths.empty() ? FibrePath{} : paths[owner];
		if ( path.materialCm != 0.f )
			require( bank >= 1 && bank <= 6 && !fixed && !path.randomCode && path.materialCm > 0.f &&
						 path.materialCm < 31.99f,
					 "invalid free-lock attachment" );
		if ( path.parent ) {
			require( path.parent <= owner && path.materialCm > 0.f, "missing free-lock parent" );
			const auto source = paths[path.parent - 1];
			require( source.materialCm == path.materialCm && source.bank == bank && !source.parent,
					 "detached free-lock companion" );
		}
		++owner;
		const RibbonMotion mode = !bank ? RibbonRear : bank == 8 ? RibbonSupport : RibbonFree;
		groups[code < 4.f ? 0u : 8u - uint32_t( code )][mode].emplace_back( first, end );
		segments += end - first - 1;
		if ( bank )
			temples.push_back( { root, end, bank, path.materialCm } );
	}
	require( paths.empty() || paths.size() == owner, "Unbound hair attachment" );
	indices.clear();
	indices.reserve( 6 * segments );
	distant.clear();
	for ( size_t group = 0; group < groups.size(); ++group ) {
		for ( unsigned mode = 0; mode < RibbonModes; ++mode ) {
			for ( const auto& [first, end] : groups[group][mode] )
				for ( uint32_t j = first; j + 1 < end; ++j )
					ribbon( indices, j, j + 1 );
			layout.full[group][mode] = uint32_t( indices.size() );
		}
	}
	distant.reserve( layout.full.front().back() );
	for ( unsigned mode = 0; mode < RibbonModes; ++mode ) {
		for ( const auto& [first, end] : groups.front()[mode] ) {
			// A straight rest chord can become curved around a fingertip.
			for ( uint32_t j = first; j + 1 < end; ) {
				uint32_t span = mode == RibbonRear ? std::min( 3u, end - 1 - j ) : 1u;
				// A straight rest chord can also bend between material stations.
				// Keep articulated links at every distance, including the quarters.
				while ( span > 1 &&
						( ( !links.empty() && std::any_of( links.begin() + j, links.begin() + j + span + 1,
														   []( auto key ) { return key != 0; } ) ) ||
						  !wideChord( &knots[j], span ) ) )
					--span;
				ribbon( distant, j, j + span );
				j += span;
			}
		}
		layout.wide[mode] = uint32_t( distant.size() );
	}
}
} // namespace orra
