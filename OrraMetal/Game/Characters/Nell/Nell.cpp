#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Characters/Garments/PadSite.hpp"
#include "Resources/Generated/LipRelief.hpp"
#include "Game/Characters/Nell/SurfaceRelief.hpp"
#include "Resources/Generated/LipStriae.hpp"
#include "Game/Characters/Garments/StockFit.hpp"
#include "Game/Combat/ReceivingSkin.hpp"
#include "Game/Characters/Nell/NellFacing.hpp"
#include "Game/Characters/Nell/NellFold.hpp"
#include "Game/Characters/Garments/CouchingKey.hpp"
#include "Game/Characters/Garments/ThreadBinding.hpp"
#include "Game/Characters/Garments/ClothFinish.hpp"
#include "Game/Characters/Nell/RigComponents.hpp"
#include "OrraNightCervical.h"
#include "OrraNightLace.h"
#include <zlib.h>
#include <algorithm>
#include <fstream>
#include <unordered_map>
#include <array>
#include <cmath>
#include <cstring>
#include <stdexcept>
namespace orra {
namespace {
using namespace std;
using B = unsigned char;
void check( bool ok, const string& what ) {
	if ( !ok )
		throw runtime_error( "Nell import: " + what );
}
struct File {
	vector<B> data;
	size_t cursor = 0;
	string name;
	File( string path, bool cast = false, bool tissue = false, const char* raw = nullptr ) : name( path ) {
		ifstream f( path, ios::binary | ios::ate );
		check( f.good() && f.tellg() > 8 && f.tellg() < 1ll << 30, path );
		vector<B> b( size_t( f.tellg() ) );
		f.seekg( 0 );
		check( bool( f.read( (char*)b.data(), b.size() ) ), path );
		if ( raw ) {
			check( !memcmp( b.data(), raw, 4 ), path + " raw schema" );
			data = std::move( b );
			return;
		}
		if ( tissue ) {
			check( !memcmp( b.data(), "NTF5", 4 ), "facial chart schema" );
			data = std::move( b );
			return;
		}
		if ( cast && !memcmp( b.data(), "ORR2", 4 ) ) {
			data = std::move( b );
			return;
		}
		if ( cast )
			check( !memcmp( b.data(), "ORZ1", 4 ), "cast container" );
		uint32_t size = 0;
		memcpy( &size, b.data() + ( cast ? 4 : 0 ), 4 );
		check( size > 12 && size < 850000000, path + " expanded length" );
		data.resize( size );
		uLongf got = size;
		int skip = cast ? 8 : 4;
		check( uncompress( data.data(), &got, b.data() + skip, b.size() - skip ) == Z_OK && got == size,
			   path + " corrupt archive" );
	}
	const B* take( size_t n ) {
		check( n <= data.size() - cursor, name + " truncated" );
		cursor += n;
		return data.data() + cursor - n;
	}
	template <class T> T read() {
		T t;
		memcpy( &t, take( sizeof( T ) ), sizeof( T ) );
		return t;
	}
	void tag( const char* t ) { check( !memcmp( take( 4 ), t, 4 ), name + " wrong schema" ); }
	string field( int n ) {
		auto s = (const char*)take( n );
		return string( s, strnlen( s, n ) );
	}
	void end() { check( cursor == data.size(), name + " trailing bytes" ); }
};
struct Point {
	float x, y, z;
	bool operator==( const Point& ) const = default;
};
struct Key {
	size_t operator()( Point v ) const {
		size_t h = hash<float>{}( v.x );
		return ( h * 1000003 + hash<float>{}( v.y ) ) * 1000003 + hash<float>{}( v.z );
	}
};
struct Track {
	uint32_t row;
	Delta fixed;
	Point bind{};
	int neck = -1;
	uint32_t correction = 0;
	int oral = -1;
};
constexpr uint32_t YokeCount = 40653;
constexpr uint32_t LowerCount = 10904, SleeveCount = 7663;
constexpr uint32_t FittedCount = YokeCount + LowerCount + 2 * SleeveCount;
void LoadNeck( const string& dir, Nell& out, vector<Point>& reference ) {
	File weights( dir + "nell_neck.orra" ), offsets( dir + "nell_cervical.orra" );
	weights.tag( "NC01" );
	offsets.tag( "NC02" );
	const int n = weights.read<int>();
	check( n == 95735 && weights.read<int>() == 8 && weights.read<int>() == 512 && offsets.read<int>() == n,
		   "neck chart" );
	reference.resize( n );
	memcpy( reference.data(), weights.take( n * 12 ), n * 12 );
	out.neck.resize( n );
	int flexible = 0;
	for ( auto& site : out.neck ) {
		const auto p = offsets.read<Point>();
		check( isfinite( p.x ) && isfinite( p.y ) && isfinite( p.z ), "NC02 offsets" );
		site.restore = { p.x, p.y, p.z, 0 };
		int sum = 0;
		for ( int i = 0; i < 8; i++ ) {
			int w = weights.read<uint16_t>();
			sum += w;
			if ( i < 4 )
				site.lower[i] = float( w ) / 512.f;
			else
				site.upper[i - 4] = float( w ) / 512.f;
		}
		check( sum == 512, "NC01 weights" );
		flexible += site.upper.w < 1.f;
	}
	check( flexible == 18817, "NC01 flexible rows" );
	offsets.end();
	weights.end();
}
using Lookup = unordered_map<Point, Track, Key>;
constexpr uint32_t Fixed = UINT32_MAX;
using Charts = array<Lookup, 15>;
#include "Game/Characters/Nell/FaceBind.inl"
#include "Game/Characters/Nell/FaceNormals.inl"
#include "Game/Characters/Nell/StriaeRead.inl"
#include "Game/Characters/Nell/LabialFit.inl"
void readFace( File& f, Charts& maps, Nell& out, const string& dir, StriaeRead& creases ) {
	// NP01 stores a fitted bind. Recover the corresponding ORR2 corner
	// from NG03 by mesh index, not nearest neighbour (lid and lash overlap).
	array<vector<Point>, 15> base;
	{
		File g( dir + "nell_groom.orra" );
		g.tag( "NG03" );
		check( g.read<int>() == 6, "groom count" );
		for ( int mat : { 11, 5, 7, 8, 14, 10 } ) {
			uint32_t m = g.read<uint32_t>();
			g.read<int>();
			check( m > 0 && m < 500000, "NG03 mesh count" );
			base[mat].resize( m );
			memcpy( base[mat].data(), g.take( 12 * m ), 12 * m );
			g.take( 18 * m );
		}
	}
	f.tag( "NP01" );
	FaceBind binding( dir );
	out.fields.clear();
	out.fields.reserve( 1750000 );
	check( f.read<int>() == 97 && f.read<int>() == 192 && f.read<int>() == 5, "Listening take" );
	struct Part {
		int kind, count, active, fixed;
	};
	constexpr Part layout[] = { { 11, 95735, 67187, 28548 },
								{ 13, 68793, 68793, 0 },
								{ 14, 180487, 34202, 32 },
								{ 5, 4242, 0, 4242 },
								{ 12, 23647, 23647, 0 } };
	vector<Point> neck;
	LoadNeck( dir, out, neck );
	out.stride = FittedCount;
	for ( auto s : layout )
		out.stride += s.active;
	out.samples.resize( out.stride * 192 );
	uint32_t off = 0;
	for ( auto s : layout ) {
		check( f.read<int>() == s.count && f.read<int>() == s.active && f.read<int>() == s.fixed,
			   "mismatched facial channels" );
		const int n = s.active + s.fixed;
		vector<bool> used( s.count, false );
		vector<unsigned> ids( n );
		for ( int i = 0; i < n; i++ ) {
			auto j = f.read<uint32_t>();
			check( j < used.size() && !used[j], "row index" );
			used[j] = true;
			ids[i] = j;
		}
		vector<Point> rest( n );
		memcpy( rest.data(), f.take( n * 12 ), n * 12 );
		if ( s.kind == 13 )
			creases.bind( dir, off, ids, rest );
		auto& map = maps[s.kind];
		binding.section( s.kind, base[s.kind].empty() ? rest : base[s.kind] );
		map.reserve( n );
		for ( int i = 0; i < n; i++ ) {
			Track t = i < s.active ? Track{ off + uint32_t( i ), {} } : Track{ Fixed, f.read<Delta>() };
			t.bind = rest[i];
			if ( s.kind == 5 )
				t.oral = int( ids[i] );
			if ( s.kind == 11 ) {
				const auto index = ids[i];
				check( t.bind == neck[index], "NC01 and NP01 mismatch" );
				if ( out.neck[index].upper.w < 1.f )
					t.neck = int( index );
			}
			if ( !base[s.kind].empty() )
				check( int( base[s.kind].size() ) == s.count, "NG03 / NP01" );
			const auto p = base[s.kind].empty() ? rest[i] : base[s.kind][ids[i]];
			auto [where, added] = map.emplace( p, t );
			if ( s.kind == 5 && !added ) {
				const auto island = []( int i ) { return i < 810 ? 0 : i < 3402 ? 1 : i < 3886 ? 2 : 3; };
				check( island( t.oral ) == island( where->second.oral ) &&
						   memcmp( &t.fixed, &where->second.fixed, sizeof( Delta ) ) == 0,
					   "shared oral point disagrees" );
			}
			auto& index = where->second.correction;
			index = binding.attach( out.fields, p, s.kind, ids[i], added, index );
		}
		for ( int frame = 0; frame < 192; frame++ ) {
			size_t len = s.active * sizeof( Delta );
			memcpy( out.samples.data() + frame * out.stride + off, f.take( len ), len );
		}
		off += s.active;
	}
	f.end();
	binding.finish();
	File yoke( dir + "nell_yoke.orra" );
	yoke.tag( "NY01" );
	check( yoke.read<uint32_t>() == YokeCount && yoke.read<int>() == 97 && yoke.read<int>() == 192,
		   "yoke take" );
	auto& sites = maps[0];
	for ( unsigned i = 0; i < YokeCount; i++ ) {
		auto p = yoke.read<Point>();
		check( p.z >= 117.f && sites.emplace( p, Track{ off + i, {}, p } ).second, "NY01 bind" );
	}
	for ( int i = 0; i < 192; ++i ) {
		constexpr size_t bytes = YokeCount * sizeof( Delta );
		memcpy( out.samples.data() + i * out.stride + off, yoke.take( bytes ), bytes );
	}
	yoke.end();
	off += YokeCount;
	File coat( "OrraMetal/Game/Characters/Garments/ListeningCloth.orra" );
	coat.tag( "OF01" );
	check( coat.read<int>() == 97 && coat.read<int>() == 192 && coat.read<uint32_t>() == LowerCount &&
			   coat.read<uint32_t>() == SleeveCount && coat.read<uint32_t>() == SleeveCount,
		   "Listening coat take" );
	for ( unsigned i = 0; i < FittedCount - YokeCount; ++i ) {
		auto p = coat.read<Point>();
		const int group = i < LowerCount ? 0 : i < LowerCount + SleeveCount ? 1 : 2;
		check( ( group == 0 ? p.z < 117.f : p.z > 115.f ) &&
				   maps[group].emplace( p, Track{ off + i, {}, p } ).second,
			   "OF01 bind" );
	}
	for ( unsigned i = 0; i < 192; ++i ) {
		constexpr size_t bytes = ( FittedCount - YokeCount ) * sizeof( Delta );
		memcpy( out.samples.data() + i * out.stride + off, coat.take( bytes ), bytes );
	}
	coat.end();
}
struct Row {
	Point p, n;
	float r, g, b, a;
};
static_assert( sizeof( Row ) == 40 );
struct Bits {
	bool operator()( const Vertex& a, const Vertex& b ) const { return !memcmp( &a, &b, sizeof( Vertex ) ); }
	size_t operator()( const Vertex& v ) const {
		uint64_t k[8];
		memcpy( k, &v, sizeof v );
		uint64_t h = 0;
		for ( auto t : k )
			h = ( h ^ t ) * 0x9e3779b97f4a7c15ull;
		return h ^ ( h >> 32 );
	}
};
#include "Game/Characters/Garments/GloveBind.inl"
#include "Game/Characters/Garments/SettingRead.inl"
#include "Game/Characters/Garments/SashRead.inl"
#include "Game/Characters/Locomotion/BiasRead.inl"
#include "Game/Characters/Garments/SeamRead.inl"
} // namespace
#include "Game/Characters/Garments/DressRead.inl"
#include "Game/Combat/ReceivingSkin.inl"
NeckPose Nell::Cervical( float key, float influence ) {
	const auto pose = OrraNightCervical::AtFrame( 97. + key, false );
	const auto& start = OrraNightCervical::Listening[0];
	const double end = FMath::SmoothStep( 186., 192., double( key ) );
	NeckPose result{};
	for ( int i = 0; i < 7; ++i ) {
		auto r = FQuat::Slerp( pose.Spin[i], start.Spin[i], end );
		auto t = FMath::Lerp( pose.Shift[i], start.Shift[i], end );
		V3 shift = { float( t.X ), float( t.Y ), float( t.Z ) };
		V4 spin = { float( r.X ), float( r.Y ), float( r.Z ), float( r.W ) };
		result.spin[i] = spin;
		result.dual[i] =
			simd_make_float4( shift * spin.w + simd_cross( shift, spin.xyz ), -simd_dot( shift, spin.xyz ) );
	}
	result.weights.x = influence;
	return result;
}
void Nell::load( const std::string& dir ) {
	Registry standalone;
	const auto dancer = standalone.create();
	attachPerformance( standalone, dancer );
	load( standalone, dancer, dir );
}
void Nell::load( const Registry& world, Entity owner, const std::string& dir ) {
	using namespace std;
	SeamRead seams( world, owner, dir );
	Charts maps;
	StriaeRead creases;
	{
		File f( dir + "nell_performance.orra" );
		readFace( f, maps, *this, dir, creases );
	}
	File f( dir + "cast.orra", true );
	f.tag( "ORR2" );
	int parts = f.read<int>();
	check( parts > 0 && parts < 4096, "part count" );
	mesh = {};
	mesh.vertices.reserve( 1300000 );
	faceMap.clear();
	faceMap.reserve( 1300000 );
	mesh.indices.reserve( 3200000 );
	int found = 0;
	int cotton = 0, lace = 0;
	array<bool, 4242> oral{};
	unsigned metals = 0, stones = 0;
	unsigned rods[2]{}, gems[2]{};
	std::array<std::array<V3, 5>, 2> enamel{};
	SettingRead jewels;
	vector<uint16_t> tagsBySite;
	tagsBySite.reserve( 750000 );
	vector<bool> yoke( FittedCount, false );
	array<int, 15> corners{}, matched{};
	array<bool, 8> seen{};
	array<unsigned, 2> armCorners{};
	const array<string, 8> names = { "armL", "armR", "body", "head", "legL", "legR", "skirt", "sword" };
	for ( int j = 0; j < parts; j++ ) {
		auto actor = f.field( 32 ), part = f.field( 16 );
		uint32_t n = f.read<uint32_t>(), flags = f.read<uint32_t>();
		check( n && n < 16000000 && n % 3 == 0 && flags <= 3, "mesh layout" );
		auto rows = f.take( 40ull * n );
		auto tags = ( flags & 1 ) ? f.take( 2ull * ( n / 3 ) ) : nullptr;
		auto atlas = ( flags & 2 ) ? f.take( 8ull * n ) : nullptr;
		if ( actor != "nell" )
			continue;
		auto id = find( names.begin(), names.end(), part ) - names.begin();
		check( id < 8 && !seen[id] && tags, "missing or repeated part " + part );
		seen[id] = true;
		if ( id < 7 && id != 3 )
			seams.start( unsigned( id + 1 ), rows, f.data.data() + f.cursor - rows, n );
		if ( id < 2 ) {
			check( !atlas, "unexpected ORR2 arm atlas" );
			armCorners[id] = n;
		}
		found++;
		const size_t firstSite = mesh.vertices.size(), firstCorner = mesh.indices.size();
		const bool head = part == "head";
		if ( head )
			check( atlas, "missing portrait chart" );
		unordered_map<Vertex, uint32_t, Bits, Bits> cache;
		cache.reserve( n / 4 );
		// In the current ORR2 source the retained mount follows the replaced
		// finger runs. The leather return and studs form a single stiff piece.
		bool pastFingers = false;
		uint32_t hardCorners = 0;
		for ( uint32_t i = 0; i < n; i += 3 ) {
			uint16_t tag;
			memcpy( &tag, tags + 2 * ( i / 3 ), 2 );
			if ( id < 2 && ( tag >> 8 ) >= 10 && ( tag >> 8 ) <= 14 )
				pastFingers = true;
			// Keep the original sleeve heads, cuffs, lace and cuff trim.
			if ( id < 2 && ( tag >> 8 ) != 8 && ( tag >> 8 ) != 9 )
				continue;
			int mat = tag & 255;
			if ( mat <= 0 || mat > 14 )
				throw runtime_error( "unbound surface in " + part );
			Row r[3];
			memcpy( r, rows + 40ull * i, sizeof r );
			const int mount = jewels.triangle( int( id ) + 1, tag, r[0].p );
			// ORR2 stores two pinned hoops of 226 triangles followed by
			// each 20-triangle stem, then the cabochons. Tag the entire
			// stem including its upper cap which overlaps the hoop at rest.
			// Tags 263/264 are the temple setting and stay on the head.
			bool swinging = false;
			float setting = 0.f;
			if ( head && tag == 7 ) {
				auto section = metals++ % 246u;
				swinging = section >= 226u;
				if ( swinging ) {
					auto sign = r[0].p.y > 0;
					for ( const auto& v : r )
						check( ( v.p.y > 0 ) == sign && std::abs( std::abs( v.p.y ) - 7.15f ) < .19f &&
								   v.p.x > .47f && v.p.x < .93f && v.p.z > 147.84f && v.p.z < 149.15f,
							   "ear stem binding" );
					++rods[sign];
				}
			}
			if ( head && tag == 8 ) {
				auto sign = r[0].p.y > 0;
				for ( const auto& v : r )
					check( ( v.p.y > 0 ) == sign && std::abs( std::abs( v.p.y ) - 7.2f ) < .65f &&
							   v.p.z > 146.88f && v.p.z < 148.54f,
						   "ear stone binding" );
				// nell.pendant writes one tagged swinging assembly. The closed
				// bronze back (12 x 7), the gold hoop (20 x 5), and the
				// three cabochon layers keep a common motor and distinct BRDFs.
				const unsigned order = gems[sign];
				const unsigned layer = order < 144	 ? 0
									   : order < 350 ? 1
									   : order < 590 ? 2
									   : order < 722 ? 3
													 : 4;
				auto& layers = enamel[sign];
				if ( !order || order == 144 || order == 350 || order == 590 || order == 722 ) {
					layers[layer] = V3{ r[0].r, r[0].g, r[0].b };
					check( !layer || simd_distance( layers[layer], layers[layer - 1] ) > .0001f,
						   "missing pendant finish boundary" );
				}
				for ( const auto& v : r ) {
					const V3 dye = { v.r, v.g, v.b };
					check( simd_distance( dye, layers[layer] ) < .0001f && ( layer >= 2 || v.a == 0.f ),
						   "unknown swinging setting layup" );
				}
				if ( layer < 2 )
					setting = layer == 0 ? -1.f : -2.f;
				++stones;
				++gems[sign];
				swinging = true;
			}
			Track tr[3] = { { Fixed, {} }, { Fixed, {} }, { Fixed, {} } };
			int hit = 0;
			if ( head && !maps[mat].empty() ) {
				auto& m = maps[mat];
				for ( int k = 0; k < 3; k++ ) {
					auto it = m.find( r[k].p );
					if ( it != m.end() ) {
						tr[k] = it->second;
						r[k].p = tr[k].bind;
						hit++;
					}
				}
			}
			// Only the NP01 subset is real lash/brow geometry. NG03
			// owns the scalp and long hair, including the pinned bank.
			if ( head && mat == 10 )
				continue;
			if ( head ) {
				corners[mat] += 3;
				matched[mat] += hit;
			}
			// Read the saved Night chart. Sleeves and pleats are unwrapped.
			// Cuffs, lace and bodice retain their own plane splits.
			const bool textile = !head && mat >= 2 && mat <= 4;
			if ( textile )
				seams.select( tag );
			const float ground = part == "body" && mat == 4 ? OrraNightLace::At( cotton++ ) : 0.f;
			lace += int( ground );
			float rough[] = { .5f,	.65f, .54f, .31f, .66f,	 .49f, .41f, .255f,
							  .13f, .3f,  .48f, .46f, .102f, .38f, .41f };
			for ( int k = 0; k < 3; k++ ) {
				auto& a = r[k];
				auto& p = a.p;
				auto& q = a.n;
				auto d = tr[k].fixed;
				V2 uv = { p.y * .04f, -p.z * .04f };
				if ( head )
					memcpy( &uv, atlas + 8ull * ( i + k ), 8 );
				const float finish = textile ? seams.next( ground != 0, uv, a ) : head ? a.a : ground;
				const auto tooth = tr[k].oral;
				if ( head && mat == 5 ) {
					check( tooth >= 0 && tooth < int( oral.size() ), "unbound NP01 oral insert" );
					oral[tooth] = true;
					if ( tooth < 810 )
						uv = { .25f + p.y * .09f, .75f + ( 149.f - p.z ) * .21f };
					else if ( tooth < 3402 )
						uv = { .5f + p.y * .24f, .25f + ( 149.5f - p.z ) * .39f };
					else if ( tooth < 3886 )
						uv = { ( p.y < 0 ? .625f : .875f ) + ( abs( p.y ) - 1.79f ) * .55f,
							   .75f + ( 154.7f - p.z ) * 1.6f };
					else
						uv = V2{};
					if ( tooth < 3886 )
						check( uv.x > .01f && uv.x < .99f && uv.y > .01f && uv.y < .99f &&
								   ( uv.y < .5f ) == ( tooth >= 810 && tooth < 3402 ) &&
								   abs( uv.y - .5f ) > .01f,
							   "NP01 oral chart crossed islands" );
				}
				auto row = tr[k].row;
				if ( id == 2 || ( id < 2 && p.z > 115.f ) ) {
					const auto& fitted = maps[id == 2 ? 0 : id + 1];
					auto it = fitted.find( p );
					check( it != fitted.end(), "missing fitted bodice or sleeve site" );
					row = it->second.row;
					yoke[row - ( stride - FittedCount )] = true;
				}
				Vertex v = { { p.x + d.x * .0005f, p.y + d.y * .0005f, p.z + d.z * .0005f, float( mat ) },
							 { q.x, q.y, q.z, rough[mat] },
							 { a.r, a.g, a.b, finish },
							 { uv.x, uv.y, row == Fixed ? float( -1 - ( tooth + 1 ) ) : float( row ),
							   tr[k].neck < 0 ? float( id + 1 ) : -1.f - float( tr[k].neck ) } };
				if ( id < 2 && pastFingers ) {
					check( ( tag == 2310 || tag == 2311 ) && row == Fixed && v.uv.z == -1.f,
						   "incorrect arm mount in ORR2" );
					++hardCorners;
					v.uv.z = mountRow();
				}
				if ( mount >= 0 ) {
					check( v.c.w == 0.f && a.a == 0.f, "setting overwrote a finish" );
					v.c.w = -1.f - float( mount );
				}
				if ( head && ( tag == 263 || tag == 264 ) ) {
					check( row == Fixed && v.uv.z == -1.f && v.uv.w == 4.f, "comb replaced a live row" );
					v.uv.z = -3.f;
				}
				if ( swinging ) {
					check( row == Fixed && v.uv.z == -1.f && v.uv.w == 4.f, "pendant replaced a live row" );
					v.uv.z = -2.f;
					if ( setting < 0.f )
						v.c.w = setting;
				}
				if ( !isfinite( simd_dot( v.p, v.p ) + simd_dot( v.n, v.n ) + simd_dot( v.c, v.c ) +
								simd_dot( v.uv, v.uv ) ) )
					throw runtime_error( "invalid vertex in " + part );
				auto [it, inserted] = cache.emplace( v, uint32_t( mesh.vertices.size() ) );
				if ( inserted ) {
					mesh.vertices.push_back( v );
					faceMap.push_back( tr[k].correction );
					tagsBySite.push_back( tag );
				} else if ( faceMap[it->second] != tr[k].correction )
					throw runtime_error( "Nell import: collapsed face range" );

				mesh.indices.push_back( it->second );
			}
		}
		if ( head )
			fitLabialSurface( mesh, firstSite, firstCorner, creases, labial );
		if ( id < 2 )
			check( hardCorners == ( id == 0 ? 42408u : 54720u ), "incomplete mounted forearm trim" );
	}
	check( metals == 492 && stones == 1528 && rods[0] == 20 && rods[1] == 20 && gems[0] == 764 &&
			   gems[1] == 764,
		   "missing pendant triangles" );
	check( count( yoke.begin(), yoke.end(), true ) == FittedCount, "incomplete yoke or sleeve" );
	fprintf( stderr, "NY01 %u + OF01 %u sites, NC01/NC02 %zu rows\n", YokeCount, FittedCount - YokeCount,
			 neck.size() );
	f.end();
	seams.finish();
	check( cotton == OrraNightLace::Count && lace == OrraNightLace::LaceCount, "incomplete Rest lace" );
	// NP01 repeats the same point along a seam. Require every distinct
	// point to be reached by ORR2 on its own material island.
	for ( const auto& entry : maps[5] )
		check( entry.second.oral >= 0 && oral[entry.second.oral], "omitted oral insert" );
	check( maps[5].size() == 3221, "oral topology changed" );
	check( found == 8, "missing body part" );
	dress = DressStudy::fit( mesh, tagsBySite, samples, stride );
	seams.checkSeat( mesh );
	threadSurface::bind( mesh, tagsBySite );
	settings = jewels.finish( *this );
	fprintf( stderr,
			 "Jewelry: 135 links, 5 mounts, %u NY01 sites, %zu contact tracks, %u pinned comb triangles\n",
			 settings->rows, settings->takes.size(), settings->comb[0] + settings->comb[1] );
	finishFace( *this );
	readSash( *this, dir, tagsBySite );
	readHands( *this, dir, armCorners );
	for ( int k : { 11, 13, 14, 5, 12 } ) {
		fprintf( stderr, "NP01 material %d: %d / %d corners\n", k, matched[k], corners[k] );
		check( matched[k] > 0 && matched[k] == corners[k], "unmatched portrait material " + to_string( k ) );
	}
	fprintf( stderr, "Nell: %zu vertices %zu triangles, %u active rows x 192\n", mesh.vertices.size(),
			 mesh.indices.size() / 3, stride );
}
} // namespace orra
