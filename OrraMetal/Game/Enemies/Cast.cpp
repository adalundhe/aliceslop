#include "Game/Enemies/Cast.hpp"
#include "Engine/AI/Choreography/UniversalTriggerSystem.hpp"
#include "Game/Runtime/RecordingTime.hpp"
#include "Game/Physics/Obstruction.hpp"
#include "Game/Enemies/WidowFlesh.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Procession.hpp"
#include "Game/Characters/Locomotion/Guidance.hpp"
#include <algorithm>
#include <bit>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <numbers>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <unistd.h>
#include <utility>
#include <zlib.h>

namespace orra {
namespace {
using namespace std;

// FieldGuide.md and OrraCity.cpp supply the model names. Export order and
// linear colour are defined in Art/export_meshes.py. Only cast is ORR2.
constexpr const char* libraries[] = { "cast", "chorus", "lastcall", "vigil" };
constexpr string_view channels[] = { "body",  "head",  "armL",	"armR",	 "legL", "legR",
									 "skirt", "extra", "wingL", "wingR", "tail" };
constexpr unsigned upper = 15, limbs = 63, skirt = 64, extra = 128, wings = 768, tail = 1024;
struct Definition {
	string_view key;
	const char* name;
	unsigned library, parts;
};
constexpr Definition roster[] = {
	{ "watch", "Night Beadle", 0, limbs },
	{ "usher", "Usher", 0, limbs },
	{ "crawler", "Stitchling", 0, limbs },
	{ "shade", "Uninvited", 0, upper },
	{ "drowned", "Drowned", 0, limbs | extra },
	{ "caller", "Bell Widow", 1, limbs | skirt },
	{ "mimic", "False Coffin", 1, upper | extra },
	{ "warden", "Bearer", 1, limbs },
	{ "choir", "Choir of Wax", 1, upper | extra },
	{ "penitent", "Penitent", 1, limbs },
	{ "sweep", "Chimney Sweep", 2, limbs },
	{ "veil", "Bridal Veil", 2, upper | extra },
	{ "plate", "Photographer", 2, limbs | extra },
	{ "moth", "Lamplighter", 3, upper | wings },
	{ "knell", "Sexton", 3, upper },
	{ "gutter", "Eavesdropper", 3, upper | wings | tail },
	{ "vale", "Mrs. Vale", 0, upper | skirt },
	{ "widow", "Miss Bell", 0, limbs },
	{ "hearse", "The Late Hearse", 0, limbs },
	{ "vesper", "Edmund Vesper", 0, limbs },
	{ "paper", "The Understudy", 0, limbs | skirt },
};

void require( bool ok, const string& message ) {
	if ( !ok )
		throw runtime_error( "Saint Orra cast: " + message );
}

// Inflate directly into each part's input buffer. Nell's large section is
// already loaded by Nell.cpp. Skip it here without a second expanded copy.
class Stream {
	ifstream file;
	z_stream decoder{};
	array<unsigned char, 65536> block;
	bool compressed = false, ended = false;
	size_t left = 0;

	void pump() {
		if ( !decoder.avail_in ) {
			file.read( reinterpret_cast<char*>( block.data() ), block.size() );
			decoder.next_in = block.data();
			decoder.avail_in = unsigned( file.gcount() );
		}
		int rc = inflate( &decoder, Z_NO_FLUSH );
		ended = rc == Z_STREAM_END;
		require( ended || rc == Z_OK, "broken compressed stream" );
	}

public:
	explicit Stream( const string& path ) : file( path, ios::binary | ios::ate ) {
		auto total = file.tellg();
		require( total > 8 && total <= 500000000, "missing or invalid " + path );
		file.seekg( 0 );
		left = size_t( total );
		if ( read<uint32_t>() == 0x315a524f ) { // ORZ1
			left = read<uint32_t>();
			require( left > 8 && left <= 500000000, "unexpected expanded length" );
			require( inflateInit( &decoder ) == Z_OK, "cannot open " + path );
			compressed = true;
		} else {
			file.seekg( 0 );
			left = size_t( total );
		}
	}
	~Stream() {
		if ( compressed )
			inflateEnd( &decoder );
	}
	void take( void* target, size_t n ) {
		require( n <= left, "truncated archive" );
		left -= n;
		if ( !compressed ) {
			require( bool( file.read( static_cast<char*>( target ), n ) ), "short read" );
			return;
		}
		decoder.next_out = static_cast<Bytef*>( target );
		decoder.avail_out = unsigned( n );
		while ( decoder.avail_out ) {
			require( !ended, "short deflate stream" );
			pump();
		}
	}
	void skip( size_t n ) {
		array<unsigned char, 65536> scratch;
		while ( n ) {
			auto count = min( n, scratch.size() );
			take( scratch.data(), count );
			n -= count;
		}
	}
	template <class T> T read() {
		T x;
		take( &x, sizeof x );
		return x;
	}
	template <int N> string field() {
		char s[N];
		take( s, N );
		require( s[0] && s[N - 1] == 0, "invalid archive name" );
		return s;
	}
	void finish() {
		require( left == 0, "trailing data" );
		if ( !compressed )
			return;
		unsigned char spill;
		decoder.next_out = &spill;
		decoder.avail_out = 1;
		while ( !ended && decoder.avail_out )
			pump();
		require( ended && decoder.avail_out && !decoder.avail_in && file.peek() == EOF,
				 "trailing compressed data" );
	}
};

struct Corner {
	float x, y, z, nx, ny, nz, r, g, b, lamp;
};
static_assert( sizeof( Corner ) == 40 );
uint32_t hashCorner( const Corner& c ) {
	uint64_t bits[5];
	memcpy( bits, &c, sizeof c );
	uint64_t h = 0x85ebca77u;
	for ( auto b : bits )
		h = ( h ^ b ) * 0x9e3779b97f4a7c15ull;
	return uint32_t( h ^ ( h >> 32 ) );
}

// Art/cast.py paint() encodes lights, but the stream has no material IDs on
// witnesses. Recover its six known metal swatches when their linear colour
// ratios survive the scalar patina in Art/lastcall.py. Mixed dyes stay matte.
V3 swatch( int rgb ) {
	auto linear = []( int byte ) {
		float v = ( byte & 255 ) / 255.f;
		return v < .04045f ? v / 12.92f : powf( ( v + .055f ) / 1.055f, 2.4f );
	};
	return V3{ linear( rgb >> 16 ), linear( rgb >> 8 ), linear( rgb ) };
}
bool matchesPatina( V3 color, V3 dye ) {
	const float scale = simd_dot( color, dye ) / simd_length_squared( dye );
	return scale >= .63f && scale <= 1.2f && simd_length_squared( color - dye * scale ) < 1e-8f;
}

// ORR1 and the non-Nell batches of ORR2 have pigment, but no material IDs.
// Art/orra_horror.py::stain quantizes the original colour into up to seven
// swatches before export. These are the observed swatches, per model and
// channel. Art/lastcall.py::bake_tint instead multiplies each averaged
// ORR1 colour by a scalar. Require three intact sites. A mixed eye, tooth,
// hair or wound border stays in its original finish regardless of winding.
vector<uint8_t> archiveSkin( string_view model, string_view part, bool orr2, const vector<Corner>& src ) {
	struct Binding {
		string_view actor, channel;
		uint32_t triangles;
		array<int, 10> dyes;
	};
	static constexpr Binding bindings[] = {
		// Non-exclusive dyes. Match only within the validated components below.
		{ "hearse", "body", 13280, { 0x927B72, 0x947E74, 0x968076, 0x988378, 0x9B857A, 0x9D887C, 0x9F8A7E } },
		{ "caller", "armL", 672, { 0xCBB2A1 } },
		{ "caller", "armR", 1820, { 0xA58E76, 0xA28176, 0xCBB2A1 } },
		{ "mimic", "armL", 3136, { 0xA58E76, 0xA28176, 0xCBB2A1 } },
		{ "mimic", "armR", 2632, { 0xA58E76, 0xA28176, 0xCBB2A1 } },
		{ "mimic", "head", 4673, { 0xA58E76, 0xA28176, 0xE2C7A8 } },
		{ "penitent", "armL", 1820, { 0xA58E76, 0xA28176, 0xCBB2A1 } },
		{ "penitent", "armR", 1568, { 0xA58E76, 0xA28176, 0xCBB2A1 } },
		{ "warden", "armL", 8313, { 0xA58E76, 0xA28176, 0xCBB2A1, 0xE2C7A8 } },
		{ "warden", "armR", 1568, { 0xA58E76, 0xA28176, 0xCBB2A1 } },
		{ "warden", "head", 4673, { 0xA58E76, 0xA28176, 0xE2C7A8 } },
		// Art/orra_horror.py::face, and the hands pressed against the
		// glass or reaching out through the lower hoops of the crinoline.
		{ "watch", "head", 1140, { 0xA59388, 0xA39086, 0xA08E84, 0x9E8B82, 0x9C887F, 0x99867D } },
		{ "usher", "head", 1140, { 0xA7887A, 0xA58678, 0xA28376, 0xA08175, 0x9D7F73, 0x9B7C71, 0x987A6F } },
		{ "crawler", "head", 1140, { 0xAD796E, 0xAA776C, 0xA8756B, 0xA57369, 0xA37168, 0xA06F66, 0x9E6D65 } },
		{ "drowned", "head", 1140, { 0x81A49E, 0x7EA19C, 0x7C9E99, 0x799B97, 0x779894, 0x749592 } },
		{ "widow",
		  "head",
		  2228,
		  { 0xB6BAB4, 0xB2B6B1, 0xAEB3AE, 0xABAFAB, 0xA7ACA8, 0xBBA390, 0xB7A08E, 0xB39D8C, 0xAF9A8A,
			0xAB9787 } },
		{ "vale", "skirt", 2016, { 0xBBA390, 0xB8A08E, 0xB59D8B, 0xB29A89, 0xAF9787, 0xAD9484, 0xAA9182 } },
		{ "vesper", "body", 164, { 0xD8C4B8, 0xD6C2B6, 0xD4C0B4, 0xD2BEB3, 0xD0BCB1 } },
		{ "vesper", "head", 51756, { 0xD1ACA1, 0x94615A, 0xDCBBA7 } },
		// Art/lastcall.py::mask and reach, also called by Art/vigil.py.
		// Both Bridal Veil hands belong to the head in this archive.
		// The Photographer's right hand uses a dye shared with bones
		// in other channels. Never match that pigment globally.
		{ "sweep", "head", 13854, { 0x998273 } },
		{ "sweep", "armR", 3764, { 0x9F8171 } },
		{ "veil", "head", 26321, { 0xC9BBAD, 0xADAAA4 } },
		{ "plate", "head", 15542, { 0xCCA792 } },
		{ "plate", "armR", 3764, { 0xCEB699 } },
		{ "moth", "head", 18793, { 0x9C7964 } },
		{ "moth", "armL", 3764, { 0xB09579 } },
		{ "moth", "armR", 3764, { 0xB09579 } },
		{ "knell", "head", 16960, { 0xA28A7C } },
		{ "knell", "armL", 3764, { 0x9F8275 } },
		{ "knell", "armR", 3764, { 0x9F8275 } },
		{ "gutter", "head", 18793, { 0x99917D } },
		{ "gutter", "armL", 784, { 0xA48D79 } },
	};
	const auto match = find_if( begin( bindings ), end( bindings ),
								[&]( const Binding& b ) { return model == b.actor && part == b.channel; } );
	if ( match == end( bindings ) )
		return {};
	// Art/vesper.py::skin_tone bakes the orbit and cheek flush into
	// forty discrete skin colours. They are unique to the continuous
	// 167 x 148 face, disjoint from lips, eye inserts, vein tubes and hair.
	static constexpr int portrait[] = {
		0x724C51, 0x795559, 0x815E61, 0x876264, 0x896869, 0x8E6B6C, 0x917171, 0x957373, 0x997A79, 0x9D7C7A,
		0xA08481, 0xA38481, 0xA88D89, 0xAA8D88, 0xAC8C88, 0xB09691, 0xB19590, 0xB3938E, 0xB89D97, 0xB89F99,
		0xB99B94, 0xBFA39B, 0xC0A69E, 0xC0A9A1, 0xC6AAA1, 0xC7AEA5, 0xC8B2A9, 0xCBB1A8, 0xCDB6AC, 0xCEACA2,
		0xCFB3A8, 0xCFBBB1, 0xD1B2A8, 0xD2B9AE, 0xD4BFB4, 0xD5B9AE, 0xD7C5B9, 0xD8C0B4, 0xDCC7BB, 0xDFCEC1 };
	array<V3, Binding{}.dyes.size() + size( portrait )> palette;
	auto last = palette.begin();
	for ( int dye : match->dyes )
		if ( dye )
			*last++ = swatch( dye );
	if ( model == "vesper" && part == "head" )
		for ( int dye : portrait )
			*last++ = swatch( dye );
	auto skin = [&]( const Corner& site ) {
		const V3 color{ site.r, site.g, site.b };
		return site.lamp == 0 && any_of( palette.begin(), last, [&]( V3 dye ) {
				   return orr2 ? simd_length_squared( color - dye ) < 1.e-8f : matchesPatina( color, dye );
			   } );
	};
	// The Hearse's ash dye is also used on the eyeball. Each
	// sighted passenger has two intervals separated by the 72 triangles
	// of that globe. The four blind passengers have a single interval.
	// Art/chorus.py::remains and carrion_hand preserve the 5,848-face
	// skull and 3,852-face hand assemblies as contiguous triangle runs
	// after subdivision. The pigments above further exclude bare bone,
	// exposed tendon, scar knots, nail, orbit, nasal and oral surfaces.
	// Addresses and checksums refer to archive-order Corner triplets.
	struct Region {
		string_view actor, channel;
		uint32_t first, triangles, checksum;
	};
	static constexpr Region regions[] = {
		{ "hearse", "body", 24336, 2248, 0xb17ba61b },	{ "hearse", "body", 32660, 1874, 0x1e93c437 },
		{ "hearse", "body", 34606, 620, 0x2b31e5d7 },	{ "hearse", "body", 38790, 2248, 0xe4fc099f },
		{ "hearse", "body", 43728, 1874, 0x97034402 },	{ "hearse", "body", 45674, 620, 0x1bb3feca },
		{ "hearse", "body", 49858, 1874, 0x7455f81b },	{ "hearse", "body", 51804, 620, 0xfbe10c82 },
		{ "hearse", "body", 55114, 2248, 0xf58bc14b },	{ "hearse", "body", 63438, 1874, 0xebfdd3fc },
		{ "hearse", "body", 65384, 620, 0x45a59541 },	{ "hearse", "body", 69568, 2248, 0xad68689c },
		{ "hearse", "body", 74506, 1874, 0x4a036646 },	{ "hearse", "body", 76452, 620, 0xc5ec5f90 },
		{ "hearse", "body", 80636, 1874, 0xb0831656 },	{ "hearse", "body", 82582, 620, 0x8d227af9 },
		{ "caller", "armL", 9592, 672, 0x783a890a },	{ "caller", "armR", 6644, 3852, 0x5867b37e },
		{ "mimic", "armL", 6660, 3852, 0xd208979d },	{ "mimic", "armL", 13396, 3852, 0x278692ea },
		{ "mimic", "armR", 6660, 3852, 0x756c9512 },	{ "mimic", "armR", 13396, 3852, 0xce5da27c },
		{ "mimic", "head", 2312, 5848, 0x5c5ec620 },	{ "penitent", "armL", 6172, 3852, 0xa3c2a858 },
		{ "penitent", "armR", 7540, 3852, 0x8253e9c5 }, { "warden", "armL", 24268, 3852, 0x536b7b17 },
		{ "warden", "armL", 31088, 3852, 0x009f485b },	{ "warden", "armL", 35276, 5848, 0xd93b71e5 },
		{ "warden", "armR", 7292, 3852, 0x4dd0016b },	{ "warden", "head", 308, 5848, 0x478c8035 },

	};
	vector<uint8_t> mask( src.size() / 3 );
	uint32_t covered = 0;
	auto classify = [&]( size_t first, size_t end ) {
		for ( size_t i = first; i < end; ++i ) {
			auto v = src.data() + 3 * i;
			mask[i] = skin( v[0] ) && skin( v[1] ) && skin( v[2] );
			covered += mask[i];
		}
	};
	const string label = string( model ) + "/" + string( part );
	bool bounded = false;
	for ( auto r : regions ) {
		if ( model != r.actor || part != r.channel )
			continue;
		size_t end = size_t( r.first ) + r.triangles;
		require( end <= mask.size() && crc32( 0, reinterpret_cast<const Bytef*>( src.data() + 3 * r.first ),
											  r.triangles * 3 * sizeof( Corner ) ) == r.checksum,
				 "missing or changed skin component for " + label );
		classify( r.first, end );
		bounded = true;
	}
	if ( !bounded )
		classify( 0, mask.size() );
	require( covered == match->triangles, "missing or changed skin for " + label + " (" + to_string( covered ) +
											  " of " + to_string( match->triangles ) + " triangles)" );
	return mask;
}

// Art/chorus.py caller() and scalp() put the bell and its ribs on armL.
// ORR1 reflects Y, scales metres to centimetres and drops object names.
// The displaced flare extends to 21 cm from the bell axis. The gilded
// handle is higher. Exclude the clapper, fringe and cords by dye.
bool widowBell( const Vertex& v ) {
	const V2 axisCm{ 36.2f, -29.1f };
	if ( v.c.w != 0 || v.p.z < 88 || v.p.z > 125 || simd_length_squared( v.p.xy - axisCm ) > 22 * 22 )
		return false;
	// bake_tint() averages adjacent dyes before applying the scalar patina.
	static const V3 gold = swatch( 0xE4AE5D ), brass = swatch( 0xB5783F ), bronze = swatch( 0x70432C );
	static const V3 dyes[] = { gold, brass, bronze, .5f * ( gold + brass ), .5f * ( brass + bronze ) };
	for ( auto dye : dyes )
		if ( matchesPatina( v.c.xyz, dye ) )
			return true;
	return false;
}

struct Finish {
	V3 color;
	float id, roughness;
};
Vertex shade( const Corner& v, int channel ) {
	static const Finish palette[] = {
		{ swatch( 0xE4AE5D ), 33, .32f }, { swatch( 0xB5783F ), 33, .32f }, { swatch( 0x70432C ), 33, .32f },
		{ swatch( 0xC47746 ), 33, .32f }, { swatch( 0x9DA7B4 ), 33, .32f }, { swatch( 0x58667B ), 33, .32f },
		{ swatch( 0x492B32 ), 35, .41f }, { swatch( 0x251D2B ), 35, .41f }, { swatch( 0x37435B ), 36, .72f },
		{ swatch( 0x162037 ), 36, .63f }, { swatch( 0x79172D ), 36, .56f }, { swatch( 0x501C31 ), 36, .56f },
		{ swatch( 0x161625 ), 36, .68f }, { swatch( 0x27334B ), 36, .65f }, { swatch( 0x482142 ), 36, .71f },
		{ swatch( 0x4B2538 ), 36, .49f }, { swatch( 0x40384C ), 36, .63f }, { swatch( 0xBDAF9F ), 32, .38f },
		{ swatch( 0xE4DCCD ), 32, .29f }, { swatch( 0xE2C7A8 ), 32, .40f }, { swatch( 0xCBB2A1 ), 32, .46f },
	};
	V3 p{ v.x, v.y, v.z }, n{ v.nx, v.ny, v.nz }, c{ v.r, v.g, v.b };
	if ( !( simd_length_squared( p ) < 1e6f && abs( simd_length_squared( n ) - 1 ) < .005f &&
			simd_reduce_min( c ) >= 0 && simd_reduce_max( c ) <= 1 && isfinite( simd_dot( c, c ) ) &&
			( v.lamp == 0 || v.lamp == 1 ) ) )
		throw runtime_error( "Invalid cast corner" );
	float id = v.lamp ? 34 : 32;
	float rough = .5f;
	if ( !v.lamp ) {
		for ( const auto& s : palette ) {
			if ( matchesPatina( c, s.color ) ) {
				id = s.id;
				rough = s.roughness;
				break;
			}
		}
	}
	// The cast's non-Nell batches have no atlas. Bias the front projection
	// slightly across the sides and shoulders to keep the weave continuous.
	return { { v.x, v.y, v.z, id },
			 { v.nx, v.ny, v.nz, rough },
			 { v.r, v.g, v.b, v.lamp * 1.3f },
			 { .04f * ( v.y + .46f * v.x ), .04f * ( -v.z + .22f * v.x ), id == 33 ? .67f : 0.f,
			   float( channel + 1 ) } };
}
} // namespace

void Cast::archive( const std::string& path, unsigned library ) {
	using namespace std;
	Stream in( path );
	const bool tags = library == 0;
	require( in.read<uint32_t>() == ( tags ? 0x3252524fu : 0x3152524fu ), "wrong schema in " + path );
	uint32_t batches = in.read<uint32_t>();
	require( batches > 0 && batches <= 256, "batch count in " + path );
	size_t callerBase = 0;
	for ( unsigned k = 0; k < batches; ++k ) {
		auto name = in.field<32>(), part = in.field<16>();
		uint32_t n = in.read<uint32_t>(), flags = tags ? in.read<uint32_t>() : 0;
		require( n && n % 3 == 0 && n <= 6000000 && flags <= 3, "invalid batch " + name + "/" + part );
		if ( tags && name == "nell" ) {
			in.skip( n * sizeof( Corner ) + ( ( flags & 1 ) ? n / 3 * 2 : 0 ) + ( ( flags & 2 ) ? n * 8 : 0 ) );
			continue;
		}
		auto def = find_if( begin( roster ), end( roster ), [&]( auto& d ) { return d.key == name; } );
		auto channel = find( begin( channels ), end( channels ), part );
		require( !flags && def != end( roster ) && def->library == library && channel != end( channels ),
				 "unknown section in " + path + " " + name + "/" + part );
		auto& m = models[def - begin( roster )];
		const bool caller = def == &roster[bellWidow];
		if ( caller && !m.parts )
			callerBase = mesh.vertices.size();
		const bool bellArm = caller && part == "armL";
		int slot = int( channel - begin( channels ) );
		require( !( m.parts & ( 1u << slot ) ), "duplicate part " + name + "/" + part );
		if ( !m.parts )
			m.start = uint32_t( mesh.indices.size() );
		require( m.start + m.count == mesh.indices.size() && mesh.indices.size() + n <= 10000000,
				 "discontinuous or oversized cast " + name );
		m.parts |= uint16_t( 1u << slot );
		m.count += n;
		vector<Corner> src( n );
		in.take( src.data(), src.size() * sizeof( Corner ) );

		const auto skin = archiveSkin( name, part, tags, src );
		// The shader receives one flat material per triangle. A corner
		// on a mixed edge may be shared only within its own finish.
		// Deduplicate within a rigid channel only. Split normals and different
		// colours at a shared point must remain distinct for rim lighting.
		size_t capacity = 1;
		while ( capacity < 2 * n )
			capacity *= 2;
		vector<uint32_t> table( capacity, UINT32_MAX );
		const size_t first = mesh.indices.size();
		for ( uint32_t i = 0; i < n; ++i ) {
			const auto& v = src[i];
			auto slotIndex = hashCorner( v ) & ( capacity - 1 );
			while ( table[slotIndex] != UINT32_MAX &&
					( ( !skin.empty() && skin[table[slotIndex] / 3] != skin[i / 3] ) ||
					  memcmp( &src[table[slotIndex]], &v, sizeof v ) ) )
				slotIndex = ( slotIndex + 1 ) & ( capacity - 1 );
			auto& match = table[slotIndex];
			if ( match == UINT32_MAX ) {
				match = i;
				auto vertex = shade( v, slot );
				if ( !skin.empty() && skin[i / 3] ) {
					require( vertex.p.w == 32.f, "skin dye overlaps another finish" );
					vertex.p.w = 39.f;
					// Rigid channels have no deformation weight. Negative
					// codes seed each actor's anchored pore field. Reserve
					// -1 for Vesper's living portrait and matching neck.
					if ( !caller )
						vertex.uv.z = name == "vesper" ? -1.f : -float( 2 + ( def - begin( roster ) ) );
				}
				if ( caller ) {
					vertex.uv.z = bellArm && widowBell( vertex ) ? 1.f : 0.f;
					if ( vertex.uv.z == 1.f ) {
						vertex.p.w = 33;
						vertex.n.w = .33f;
					}
				}
				auto p = vertex.p.xyz;
				m.low = simd_min( m.low, p );
				m.high = simd_max( m.high, p );
				mesh.indices.push_back( uint32_t( mesh.vertices.size() ) );
				mesh.vertices.push_back( vertex );
			} else {
				uint32_t index = mesh.indices[first + match];
				mesh.indices.push_back( index );
			}
		}
		// export_meshes.py reflected Y. Match City's outward orientation.
		for ( size_t i = first; i < mesh.indices.size(); i += 3 )
			swap( mesh.indices[i], mesh.indices[i + 2] );
		if ( bellArm ) {
			auto mask = [&]( size_t i ) { return mesh.vertices[mesh.indices[i]].uv.z; };
			bool found = false;
			for ( size_t i = first; i < mesh.indices.size(); i += 3 ) {
				const float mark = mask( i );
				if ( mark != mask( i + 1 ) || mark != mask( i + 2 ) )
					throw runtime_error( "Saint Orra cast: split Bell Widow cue triangle" );
				found |= mark == 1.f;
			}
			require( found, "missing Bell Widow bell ornament" );
		}
		// Append once to the same contiguous draw as the final archive channel.
		if ( caller && m.parts == def->parts ) {
			const auto firstPin = mesh.vertices.size(), firstIndex = mesh.indices.size();
			dressWidow( mesh );
			fleshWidow( mesh, callerBase, firstPin );
			require( mesh.indices.size() <= 10000000, "oversized Widow dress" );
			m.count += uint32_t( mesh.indices.size() - firstIndex );
			for ( size_t i = firstPin; i < mesh.vertices.size(); ++i ) {
				auto p = mesh.vertices[i].p.xyz;
				m.low = simd_min( m.low, p );
				m.high = simd_max( m.high, p );
			}
		}
	}
	in.finish();
}

void Cast::load( const std::string& directory ) {
	// The renderer uploads one shared index/vertex pair for all districts.
	loaded = false;
	models = {};
	mesh = {};
	departure.reset();
	ringing = {};
	visible.clear();
	bodies.clear();
	invalidateFixtures();
	mesh.vertices.reserve( 1410000 );
	mesh.indices.reserve( 6620000 );
	for ( unsigned i = 0; i < std::size( libraries ); ++i )
		archive( directory + libraries[i] + ".orra", i );
	for ( size_t i = 0; i < models.size(); ++i )
		require( models[i].parts == roster[i].parts, "incomplete actor " + std::string( roster[i].name ) );
	call = {};
	silenced.reset();
	reviewed.reset();
	ledgerDigest = reviewDigest = 0;
	active = savedTime = 0;
	tracking = false;
	changed = false;
	event = {};
	feedback = 0;
	loaded = true;
	fprintf( stderr, "Saint Orra cast: %zu models, %zu distinct vertices, %zu triangles\n", models.size(),
			 mesh.vertices.size(), mesh.indices.size() / 3 );
}

namespace {
using namespace std;
constexpr float grid = City::block;
static_assert( City::width == grid * 400 && City::depth == grid * 300 );
constexpr int address( int x, int y ) {
	return x + 200 + ( y + 150 ) * 400;
}

// Crossings identify persistent victories. The encounter itself may be in
// the conduit or on a gallery in an adjoining parcel. Keep the approach
// and actor on the same level without changing a crossing's save bit.
struct Site {
	int x, y;
	float view;
	V3 offset{};
	V3 origin() const { return V3{ grid * x, grid * y, 0 } + offset; }
};
constexpr Site sites[] = { { 0, 0, 570, { 1440, 0, 0 } },
						   { 40, 0, 630 },
						   { 80, 0, 430 },
						   { 80, 40, 610 },
						   { 80, 70, 430, { 0, -2500, -1024 } },
						   // The Bell Widow faces the choir stair in parcel (39,69).
						   { 40, 70, 520, { -1500, -1630, 384 } },
						   { 0, 70, 385 },
						   { -40, 70, 760 },
						   { -85, 70, 700 },
						   { -85, 30, 840 },
						   { -85, -10, 640 },
						   { -85, -60, 510, { 0, 2500, -1024 } },
						   { -40, -60, 530 },
						   { 0, -60, 720 },
						   { 40, -60, 610 },
						   { 80, -60, 570 },
						   { -150, 110, 1320 },
						   { 150, 110, 965 },
						   { -150, -110, 1520 },
						   { 150, -110, 660 },
						   { 110, -60, 655 } };
static_assert( size( sites ) == Cast::encounters );
constexpr int progression[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 20, 16, 17, 18, 19 };
static_assert( size( progression ) == Cast::encounters );
uint32_t variation( int x, int y ) {
	uint32_t h = uint32_t( address( x, y ) ) ^ 0x19b4fd33u;
	h = ( h ^ ( h >> 16 ) ) * 0x7feb352du;
	h = ( h ^ ( h >> 15 ) ) * 0x846ca68bu;
	return h ^ ( h >> 16 );
}
int witness( int x, int y ) {
	for ( int k = 0; k < Cast::encounters; ++k )
		if ( x == sites[k].x && y == sites[k].y )
			return k;
	// Stable far districts. Keep aquatic witnesses and bosses at their own
	// locations. Some crossings are deliberately quiet.
	constexpr int choices[] = { 0, 1, 2, 3, 5, 6, 7, 8, 9, 10, 12, 13, 14, 15, -1, -1, -1, -1, -1, -1 };
	return choices[variation( x, y ) % size( choices )];
}
V3 streetPosition( int x, int y ) {
	uint32_t h = variation( x, y );
	// Stagger the ordinary appearances along either street while keeping
	// enough clearance for the player and the broadest of the witnesses.
	float across = float( ( h >> 19 ) % 241 ) - 120;
	auto offset = h & 32 ? V3{ float( ( h >> 7 ) % 1001 ) - 500, across, 0 }
						 : V3{ across, float( ( h >> 7 ) % 2201 ) - 1100, 0 };
	return V3{ grid * x, grid * y, 0 } + offset;
}
void checkIndex( int index ) {
	if ( index < 0 || index >= Cast::encounters )
		throw out_of_range( "Invalid Saint Orra encounter" );
}

// The first Metal encounter mechanic is a supernatural call and reply.
// Durations in simulation seconds are tuning choices. The player must break
// the repetition before a witness completes another call. Nobody gains or
// spends effort here. Nell's simulation remains the only owner of fatigue.
struct Pattern {
	float range, listen, reply;
	int answers;
};
constexpr Pattern patterns[] = {
	{ 1100, 1.2f, .84f, 1 }, { 950, 1.8f, .73f, 1 },  { 850, .81f, .56f, 1 },  { 1350, 1.35f, .76f, 1 },
	{ 770, 1.4f, .78f, 1 },	 { 1050, 1.1f, .68f, 2 }, { 410, .86f, .86f, 1 },  { 940, 1.5f, .72f, 2 },
	{ 910, 1.0f, .71f, 3 },	 { 1080, 1.3f, .66f, 2 }, { 820, 1.0f, .74f, 1 },  { 965, 1.6f, .86f, 1 },
	{ 1260, 1.9f, .68f, 1 }, { 1050, 1.2f, .84f, 1 }, { 1090, 1.1f, .74f, 2 }, { 1220, 1.0f, .82f, 1 },
	{ 1690, 1.6f, .82f, 3 }, { 1450, 1.8f, .88f, 3 }, { 1950, 2.1f, .93f, 3 }, { 1550, 1.2f, .78f, 4 },
	{ 1250, 1.9f, .85f, 3 }, // Bell Provost, alternating bells
};
static_assert( size( patterns ) == Cast::encounters );
float delay( int k, int answered ) {
	if ( k == 19 && ( answered & 1 ) )
		return .5f; // Vesper's double echoes a half-second later.
	if ( k == 16 && answered == 1 )
		return .95f;
	if ( k == Cast::provost && answered == 1 )
		return 1.5f;
	return patterns[k].listen;
}
const char* cue( int k, int answered, V3 mark, V3 player, V3 source ) {
	switch ( k ) {
		case 16: {
			const bool outer = simd_length( player.xy - source.xy ) > 1040;
			if ( answered == 1 && outer )
				return "Enter the hem";
			if ( answered != 1 && !outer )
				return "Leave the hem";
			break;
		}
		case 17:
			if ( simd_length( player.xy - mark.xy ) < 90 )
				return "Leave the marked stone";
			break;
		case 18:
			if ( abs( player.y - source.y ) < 145 )
				return "Step off the rails";
			break;
		case Cast::provost:
			if ( answered == 1 && player.y - source.y < 80 )
				return "Reach the right bell (+Y)";
			if ( answered != 1 && player.y - source.y > -80 )
				return "Reach the left bell (-Y)";
			break;
	}
	return nullptr;
}
} // namespace

V3 Cast::sight( int index ) {
	checkIndex( index );
	return sites[index].origin() - V3{ sites[index].view, 0, 0 };
}
int Cast::reviewFrames( int index ) {
	checkIndex( index );
	return int( ceilf( recording::fps * ( patterns[index].listen + patterns[index].reply ) ) ) + 1;
}
Cast::Framing Cast::framing( int index ) const {
	checkIndex( index );
	const Site& site = sites[index];
	const uint32_t first = 1u + 2u * uint32_t( address( site.x, site.y ) );
	V3 low{ 1e8f, 1e8f, 1e8f }, high = -low;
	for ( int i = 0; i < ( index == 19 ? 2 : 1 ); ++i ) {
		const auto& model = models[index == provost ? bellWidow : index + i];
		const auto subject = find_if( visible.begin(), visible.end(), [&]( const Actor& actor ) {
			return actor.instance == first + i && actor.start == model.start && actor.count == model.count;
		} );
		if ( subject == visible.end() )
			throw logic_error( "Missing study subject at " + string( title( index ) ) );
		// Street witnesses face down the negative X axis. Include the model's
		// authored pivot offset, in particular for suspended bodies and carriages.
		low = simd_min( low, subject->pos + V3{ -model.high.x, -model.high.y, model.low.z } );
		high = simd_max( high, subject->pos + V3{ -model.low.x, -model.low.y, model.high.z } );
	}
	return { ( low + high ) * .5f, high - low };
}
bool Cast::storyBlock( int x, int y ) {
	for ( auto& site : sites )
		if ( x >= site.x - 1 && x <= site.x + 1 && y >= site.y - 1 && y <= site.y + 1 )
			return true;
	return false;
}
const char* Cast::title( int index ) {
	checkIndex( index );
	if ( index == provost )
		return "The Bell Provost";
	return index == 19 ? "Edmund Vesper & the Understudy" : roster[index].name;
}
bool Cast::cleared( int index ) const {
	checkIndex( index );
	return ( review ? reviewed : silenced ).test( address( sites[index].x, sites[index].y ) );
}
int Cast::objective() const {
	for ( int index : progression )
		if ( !cleared( index ) )
			return index;
	return -1;
}
void Cast::setReview( bool enabled ) {
	if ( review == enabled )
		return;
	review = enabled;
	reviewed.reset();
	reviewDigest = 0;
	departure.reset();
	ringing = {};
	tracking = false;
	call = {};
	event = {};
	feedback = 0;
	visible.clear();
	bodies.clear();
	invalidateFixtures();
}

namespace {
// One SplitMix64 finalizer per won address. XOR is independent of the order
// in which the same set of crossings was cleared or restored.
uint64_t ledgerKey( uint64_t key ) {
	key += 0x9e3779b97f4a7c15ull;
	key = ( key ^ ( key >> 30 ) ) * 0xbf58476d1ce4e5b9ull;
	key = ( key ^ ( key >> 27 ) ) * 0x94d049bb133111ebull;
	return key ^ ( key >> 31 );
}

// ORCP 2 stores active microseconds followed by the witness grid. Version
// 3 adds street and sewer victories. Version 4 adds four binary32 values
// (X, Y, Z in cm and facing in radians). Version 5 adds exertion. Version
// 6 appends a nonempty injury record. Version 7 keeps the same injury slots
// (possibly empty) and appends nondefault vitality before the common CRC32.
// All fields are little endian, grids row-major and low bit first.
constexpr size_t bitsAt = 16, gridBytes = 400 * 300 / 8;
constexpr size_t victoriesAt = bitsAt + gridBytes;
constexpr size_t travelAt = victoriesAt + 2 * gridBytes;
constexpr size_t version2Size = victoriesAt + 4, version3Size = travelAt + 4, version4Size = version3Size + 16;
constexpr size_t recoveryAt = travelAt + 16;
// One field order for both directions, independent of C++ layout and padding.
constexpr array recoveryChannels{ &Recovery::burst,		 &Recovery::legs,		  &Recovery::form,
								  &Recovery::oxygen,	 &Recovery::lactate,	  &Recovery::warmth,
								  &Recovery::breath,	 &Recovery::burstDebt,	  &Recovery::localLeg,
								  &Recovery::localCore,	 &Recovery::localArm,	  &Recovery::legCue,
								  &Recovery::balanceCue, &Recovery::heartReserve, &Recovery::glycolytic,
								  &Recovery::pulse,		 &Recovery::refillDelay,  &Recovery::skinFlush };
constexpr array reservoirs{ &Recovery::fuelUsed, &Recovery::neuralLoad, &Recovery::thermalLoad,
							&Recovery::recoveryOxygen };
constexpr array cohortFields{ &Recovery::Path::rapidActive,	   &Recovery::Path::rapidFatigued,
							  &Recovery::Path::enduringActive, &Recovery::Path::enduringFatigued,
							  &Recovery::Path::loss,		   &Recovery::Path::restSeconds };
constexpr size_t version5Size = version4Size + 4 * recoveryChannels.size() +
								8 * ( reservoirs.size() + Recovery::pathCount * cohortFields.size() );
constexpr array conditionFields{ &impact::Condition::stain,		&impact::Condition::opening,
								 &impact::Condition::strain,	&impact::Condition::integrityLoss,
								 &impact::Condition::shock,		&impact::Condition::inhibition,
								 &impact::Condition::separation };
constexpr array markFields{ &impact::Mark::sizeCm, &impact::Mark::spanCm, &impact::Mark::severity,
							&impact::Mark::age, &impact::Mark::roll };
// Each part ends with one flag word. Each mark starts with four byte
// tags, then bind position and facing as XYZ triples, without SIMD padding.
constexpr size_t damageAt = version5Size - 4;
constexpr size_t version6Size = version5Size + impact::Location::capacity * 4 * ( conditionFields.size() + 1 ) +
								impact::Record::marks * 4 * ( 1 + 6 + markFields.size() );
constexpr size_t version7Size = version6Size + 4 * combat::Vitality::wordCount;
static_assert( version7Size == 51892, "Changing the vitality layout requires a new ORCP version" );
constexpr size_t version8Size = version7Size + 4;
constexpr array progressSizes{ version2Size, version3Size, version4Size, version5Size,
							   version6Size, version7Size, version8Size };
static_assert( version5Size == 50516 && version6Size == 51860 && sizeof( float ) == 4 &&
			   sizeof( double ) == 8 );
static_assert( Procession::crossings == gridBytes * 8 );
using Progress = std::vector<unsigned char>;
template <class T> using Word = conditional_t<sizeof( T ) == 4, uint32_t, uint64_t>;

template <class State, class Visit> void recoveryFields( State& state, Visit visit ) {
	for ( auto field : recoveryChannels )
		visit( state.*field );
	for ( auto field : reservoirs )
		visit( state.*field );
	for ( auto& path : state.paths )
		for ( auto field : cohortFields )
			visit( path.*field );
}

template <class T> void store( Progress& data, size_t start, T value ) {
	for ( size_t i = 0; i < sizeof( T ); ++i )
		data[start + i] = static_cast<unsigned char>( value >> ( 8 * i ) );
}
template <class T> T readValue( const Progress& data, size_t start ) {
	T value = 0;
	for ( size_t i = 0; i < sizeof( T ); ++i )
		value |= T( data[start + i] ) << ( 8 * i );
	return value;
}
template <class State, class Visit> void vitalityFields( State& vitals, Visit visit ) {
	size_t offset = version6Size - 4;
	vitals.visit( [&]( auto& word ) {
		if ( offset >= version7Size - 4 )
			throw logic_error( "Too many vitality fields" );
		visit( offset, word );
		offset += 4;
	} );
	if ( offset != version7Size - 4 )
		throw logic_error( "Missing vitality fields" );
}
void writeDamage( Progress& data, const impact::Record& damage ) {
	size_t offset = damageAt;
	auto scalar = [&]( float value ) {
		store( data, offset, bit_cast<uint32_t>( value ) );
		offset += 4;
	};
	for ( const auto& part : damage.parts ) {
		for ( auto field : conditionFields )
			scalar( part.*field );
		store( data, offset, uint32_t( part.disabled ) | ( uint32_t( part.detached ) << 1 ) );
		offset += 4;
	}
	// Keep empty slots. Repacking marks changes which slot the next hit replaces.
	for ( const auto& mark : damage.surface ) {
		data[offset++] = mark.site.part;
		data[offset++] = uint8_t( mark.change );
		data[offset++] = uint8_t( mark.material );
		data[offset++] = uint8_t( mark.debris );
		for ( auto point : { mark.site.bindCm, mark.site.facing } )
			for ( float x : { point.x, point.y, point.z } )
				scalar( x );
		for ( auto field : markFields )
			scalar( mark.*field );
	}
	if ( data.size() >= version7Size )
		vitalityFields( damage.vitals, [&]( size_t at, uint32_t word ) { store( data, at, word ); } );
	if ( data.size() == version8Size )
		store( data, version7Size - 4, damage.residual );
}

void readDamage( const Progress& data, impact::Record& damage, const string& path ) {
	size_t offset = damageAt;
	auto scalar = [&] {
		const auto bits = readValue<uint32_t>( data, offset );
		offset += 4;
		return bit_cast<float>( bits );
	};
	for ( auto& part : damage.parts ) {
		for ( auto field : conditionFields )
			part.*field = scalar();
		const auto flags = readValue<uint32_t>( data, offset );
		offset += 4;
		require( flags <= 3u, "unknown injury flags in " + path );
		part.disabled = flags & 1u;
		part.detached = flags & 2u;
	}
	for ( auto& mark : damage.surface ) {
		mark.site.part = data[offset++];
		mark.change = impact::Change( data[offset++] );
		mark.material = impact::Medium( data[offset++] );
		mark.debris = impact::Debris( data[offset++] );
		mark.site.bindCm = V3{ scalar(), scalar(), scalar() };
		mark.site.facing = V3{ scalar(), scalar(), scalar() };
		for ( auto field : markFields )
			mark.*field = scalar();
	}
	if ( data.size() >= version7Size ) {
		vitalityFields( damage.vitals,
						[&]( size_t at, uint32_t& word ) { word = readValue<uint32_t>( data, at ); } );
		require( damage.vitals != combat::Vitality{}, "empty vitality record in " + path );
		if ( data.size() == version8Size ) {
			damage.residual = readValue<uint32_t>( data, version7Size - 4 );
			require( damage.residual && damage.residual < combat::Vitality::subdivisions,
					 "invalid recovery phase in " + path );
		}
	} else
		require( damage != impact::Record{}, "empty injury record in " + path );
}
template <size_t N> void pack( Progress& data, size_t start, const std::bitset<N>& bits ) {
	for ( size_t i = 0; i < N; ++i )
		if ( bits.test( i ) )
			data[start + i / 8] |= static_cast<unsigned char>( 1u << ( i % 8 ) );
}
uint32_t checksum( const Progress& data ) {
	return uint32_t( crc32( 0, data.data(), data.size() - 4 ) );
}
uint64_t playMicros( double seconds, const string& path ) {
	// A v2 time of 1,000,001 us converts back to 1,000,000.9999999999
	// after a double round trip. Round before casting to an integer.
	// At large values binary64 skips microseconds. Only emit a timestamp
	// whose conversion through the live clock preserves the same integer.
	const double micros = std::round( seconds * 1e6 );
	require( seconds >= 0 && micros < 0x1p63 && std::round( micros / 1e6 * 1e6 ) == micros,
			 "invalid active play time in " + path );
	return uint64_t( micros );
}
Progress readProgress( const string& path ) {
	require( filesystem::is_regular_file( path ), "invalid progress file " + path );
	ifstream in( path, ios::binary | ios::ate );
	const auto size = static_cast<size_t>( in.tellg() );
	const auto format = find( progressSizes.begin(), progressSizes.end(), size );
	require( format != progressSizes.end(), "missing or wrong size progress file " + path );
	Progress data( size );
	in.seekg( 0 );
	require( bool( in.read( reinterpret_cast<char*>( data.data() ), data.size() ) ) && in.peek() == EOF &&
				 !in.bad(),
			 "incomplete progress file " + path );
	const uint32_t expected = 2u + uint32_t( format - progressSizes.begin() );
	require( !memcmp( data.data(), "ORCP", 4 ) && readValue<uint32_t>( data, 4 ) == expected,
			 "unknown progress format or version " + path );
	require( readValue<uint32_t>( data, data.size() - 4 ) == checksum( data ),
			 "corrupt progress checksum " + path );
	return data;
}
void requireCastOnly( const Progress& data ) {
	const auto end = data.begin() + min( data.size() - 4, travelAt );
	require( all_of( data.begin() + victoriesAt, end, []( unsigned char b ) { return b == 0; } ),
			 "progress contains apparition victories, attach the Procession" );
}
void validateTravel( const TravelState& travel, const string& path ) {
	// Rig::advance keeps the capsule inside the city and commits City::floor
	// after every move. The saved height distinguishes levels at the same XY.
	constexpr float radiusCm = 28.f;
	const auto p = travel.positionCm;
	require( abs( p.x ) <= City::width * .5f - radiusCm && abs( p.y ) <= City::depth * .5f - radiusCm &&
				 isfinite( p.z ) && City{}.floor( p ) == p.z,
			 "invalid player position in " + path );
	require( abs( travel.yawRadians ) <= numbers::pi_v<float>, "invalid player facing in " + path );
}
} // namespace

uint64_t Cast::digest() const {
	// Hash simulation fields explicitly. SIMD vector padding, pointers and
	// checkpoint bookkeeping can differ between live play and a replay.
	uint64_t h = 14695981039346656037ull;
	auto add = [&]( uint64_t word ) { h = ( h ^ word ) * 1099511628211ull; };
	auto scalar = [&]( float f ) { add( std::bit_cast<uint32_t>( f ) ); };
	auto point = [&]( V3 p ) {
		scalar( p.x );
		scalar( p.y );
		scalar( p.z );
	};
	add( review );
	add( review ? reviewDigest : ledgerDigest );
	add( std::bit_cast<uint64_t>( active ) );
	add( tracking );
	if ( tracking )
		point( previous );
	add( call.address );
	add( call.kind );
	add( call.answered );
	add( call.present );
	add( call.waiting );
	add( call.early );
	scalar( call.age );
	scalar( call.lost );
	add( std::bit_cast<uint64_t>( call.attending ) );
	point( call.source );
	point( call.mark );
	point( call.player );
	add( replyCue().eligible );
	scalar( feedback );
	if ( feedback > 0 ) {
		// Preserve the existing take digest byte for byte, without
		// hashing string pointers or allocating a temporary string.
		GuidanceText text;
		text.append( event );
		for ( unsigned char c : text.view() )
			add( c );
	}
	if ( ringing.instance )
		add( ringing.digest() );
	// Include the transient only while drawn. The ledger alone cannot
	// distinguish a fresh reply from stepping past an already cleared site.
	if ( departure ) {
		const auto& actor = departure->actor;
		add( actor.instance );
		add( actor.start );
		add( actor.count );
		point( actor.pos );
		scalar( actor.yaw );
		scalar( actor.glow );
		add( actor.bellCue );
		scalar( actor.phase );
		add( std::bit_cast<uint64_t>( departureSeconds ) );
		scalar( departure->elapsed );
	}
	return h;
}

std::vector<uint8_t> Cast::serializeProgress( const std::string& path, const Procession* procession,
											  std::optional<TravelState> travel,
											  const Recovery* recovery ) const {
	using namespace std;
	require( !review, "saving disabled in review mode" );
	require( loaded && !path.empty(), "load before saving to a named file" );
	static_assert( crossings == gridBytes * 8 );
	if ( travel )
		validateTravel( *travel, path );
	if ( recovery ) {
		require( procession && travel, "recovery requires the Procession and a supported location" );
		require( recovery->valid(), "invalid player recovery in " + path );
	} else if ( filesystem::is_regular_file( path ) ) {
		const auto prior = readProgress( path );
		require( prior.size() < version5Size, "progress contains player recovery, supply recovery state" );
		if ( !procession )
			requireCastOnly( prior );
		require( travel || prior.size() != version4Size,
				 "progress contains a player position, supply travel state" );
	}
	uint32_t version = travel ? 4u : 3u;
	if ( recovery ) {
		const auto& damage = recovery->damage;
		version = damage.residual						? 8u
				  : damage.vitals != combat::Vitality{} ? 7u
				  : damage != impact::Record{}			? 6u
														: 5u;
	}
	Progress data( progressSizes[version - 2] );
	memcpy( data.data(), "ORCP", 4 );
	store( data, 4, version );
	store( data, 8, playMicros( active, path ) );
	pack( data, bitsAt, silenced );
	if ( procession )
		pack( data, victoriesAt, procession->CampaignVictories() );
	if ( travel ) {
		const V3 p = travel->positionCm;
		size_t offset = travelAt;
		for ( float f : { p.x, p.y, p.z, travel->yawRadians } ) {
			store( data, offset, bit_cast<uint32_t>( f ) );
			offset += sizeof( f );
		}
	}
	if ( recovery ) {
		size_t offset = recoveryAt;
		recoveryFields( *recovery, [&]<class T>( T value ) {
			store( data, offset, bit_cast<Word<T>>( value ) );
			offset += sizeof( T );
		} );
		if ( version >= 6 )
			writeDamage( data, recovery->damage );
	}
	store( data, data.size() - 4, checksum( data ) );
	return data;
}

void Cast::save( const std::string& path, const Procession* procession, std::optional<TravelState> travel,
				 const Recovery* recovery,
				 const ::engine::persistence::frontier::AtomicSaveJournalConfig& io ) const {
	const auto data = serializeProgress( path, procession, travel, recovery );
	using namespace ::engine::persistence::frontier;
	publishAtomicFile( path, data, FileDisposition::Replace, io );
	markSaved();
}

std::optional<TravelState> Cast::restore( const std::string& path, Procession* procession,
										  std::optional<Recovery>* recovery ) {
	using namespace std;
	require( !review, "restoring disabled in review mode" );
	require( loaded && !path.empty(), "load before restoring a named file" );
	if ( !filesystem::exists( path ) ) {
		if ( recovery )
			recovery->reset();
		return nullopt;
	}
	const auto data = readProgress( path );
	optional<TravelState> travel;
	if ( data.size() >= version4Size ) {
		auto scalar = [&]( size_t i ) {
			return bit_cast<float>( readValue<uint32_t>( data, travelAt + i * 4 ) );
		};
		travel = TravelState{ { scalar( 0 ), scalar( 1 ), scalar( 2 ) }, scalar( 3 ) };
		validateTravel( *travel, path );
	}
	optional<Recovery> restoredRecovery;
	if ( data.size() >= version5Size ) {
		require( procession && recovery, "progress requires the Procession and player recovery" );
		size_t offset = recoveryAt;
		recoveryFields( restoredRecovery.emplace(), [&]<class T>( T& value ) {
			value = bit_cast<T>( readValue<Word<T>>( data, offset ) );
			offset += sizeof( T );
		} );
		if ( data.size() >= version6Size )
			readDamage( data, restoredRecovery->damage, path );
		require( restoredRecovery->valid(), "invalid player recovery in " + path );
	}
	const uint64_t micros = readValue<uint64_t>( data, 8 );
	const double elapsed = double( micros ) / 1e6;
	require( playMicros( elapsed, path ) == micros, "inexact active play time in " + path );
	decltype( silenced ) restored;
	uint64_t restoredDigest = 0;
	for ( size_t i = 0; i < crossings; ++i ) {
		if ( !( data[bitsAt + i / 8] & ( 1u << ( i % 8 ) ) ) )
			continue;
		int x = int( i % 400 ) - 200, y = int( i / 400 ) - 150;
		require( x > -200 && y > -150 && witness( x, y ) >= 0, "unknown encounter in " + path );
		restored.set( i );
		restoredDigest ^= ledgerKey( i );
	}
	// ORCP records answered witnesses, not the previous session’s gate. Validate
	// their order and earliest possible time. The current gate applies to new calls.
	bool gap = false;
	for ( int k : progression ) {
		if ( !restored.test( address( sites[k].x, sites[k].y ) ) )
			gap = true;
		else
			require( !gap && ( k < 16 || elapsed >= WitnessSettings::minimumSupportedSeconds ),
					 "invalid story order in " + path );
	}
	// RestoreCampaignVictories validates the entire set before changing
	// anything. All remaining Cast assignments and clears are nonthrowing.
	if ( procession ) {
		Procession::VictoryBits victories;
		if ( data.size() >= version3Size )
			for ( size_t i = 0; i < victories.size(); ++i )
				if ( data[victoriesAt + i / 8] & ( 1u << ( i % 8 ) ) )
					victories.set( i );
		try {
			procession->RestoreCampaignVictories( victories );
		} catch ( const invalid_argument& error ) {
			throw runtime_error( path + ": " + error.what() );
		}
	} else
		requireCastOnly( data );
	silenced = restored;
	ledgerDigest = restoredDigest;
	departure.reset();
	ringing = {};
	active = savedTime = elapsed;
	tracking = false;
	changed = false;
	event = {};
	feedback = 0;
	call = {};
	visible.clear();
	bodies.clear();
	invalidateFixtures();
	if ( recovery )
		*recovery = restoredRecovery;
	return travel;
}

void Cast::credit( double seconds ) {
	if ( review )
		return;
	if ( campaignLocked() && active + seconds >= campaignSeconds() )
		changed = true;
	active += seconds;
}

void Cast::step( float dt, V3 player, const City& city ) {
	using namespace std;
	if ( !loaded )
		throw logic_error( "Cast::load must succeed before step" );
	if ( !( dt >= 0 && dt <= 1 && isfinite( simd_dot( player, player ) ) &&
			abs( player.x ) <= City::width * .5f + 1 && abs( player.y ) <= City::depth * .5f + 1 ) )
		throw invalid_argument( "Invalid world position or cast timestep" );
	// Moving the root at a plausible speed accrues active play. Camera motion,
	// idling, pauses, warps and review sessions do not advance this clock.
	bool stationary = false;
	if ( !review && tracking && dt > 0 ) {
		float travel = simd_distance( previous.xy, player.xy );
		stationary = travel < dt * 5;
		if ( !stationary && travel <= dt * 1600 )
			credit( dt );
	}
	tracking = true;
	previous = player;
	visible.clear();
	bodies.clear();
	feedback = max( 0.f, feedback - dt );
	if ( departure ) {
		const double duration = double( settings.afterimageTicks ) / ::engine::core::SimulationHz;
		departureSeconds += dt;
		auto& phase = departure->actor.phase;
		phase =
			std::min( 2.f, phase + dt * float( 1. - settings.strokeAccentPhase ) / patterns[bellWidow].reply );
		// A review warp can leave the 38 m cast volume before expiry.
		if ( departureSeconds >= duration || simd_distance( player.xy, departure->actor.pos.xy ) > 3800 )
			departure.reset();
		else
			departure->elapsed = min( float( departureSeconds / duration ), nextafterf( 1.f, 0.f ) );
	}
	const int next = objective();
	int cellX = int( roundf( player.x / grid ) ), cellY = int( roundf( player.y / grid ) );
	int key = -1, kind = -1;
	size_t first = 0;
	V3 centre{};
	for ( int y = cellY - 1; y <= cellY + 1; ++y )
		for ( int x = cellX - 1; x <= cellX + 1; ++x ) {
			if ( x <= -200 || x >= 200 || y <= -150 || y >= 150 )
				continue;
			auto id = address( x, y );
			if ( ( review ? reviewed : silenced ).test( id ) )
				continue;
			int i = witness( x, y );
			if ( i < 0 )
				continue;
			bool named = x == sites[i].x && y == sites[i].y;
			// Dormant marks stay absent until their named prerequisite clears.
			// Ordinary witnesses never contribute to the story sequence.
			if ( named && !review && ( next != i || ( i == provost && campaignLocked() ) ) )
				continue;
			V3 source = named ? sites[i].origin() : streetPosition( x, y );
			float dist = simd_length( player.xy - source.xy );
			if ( dist > 3800 )
				continue;
			const float floor = city.floor( source );
			if ( named && floor != source.z )
				throw logic_error( "Missing story encounter floor at " + string( title( i ) ) );
			source.z = floor;
			auto start = visible.size();
			auto add = [&]( int type, V3 point ) {
				const auto& m = models[type];
				V3 pos = point;
				pos.z -= m.low.z;
				visible.push_back( { m.start, m.count, pos, 3.14159265f,
									 i == provost ? title( i ) : roster[type].name, 0,
									 1u + 2u * uint32_t( id ) + uint32_t( type == 20 ), i == bellWidow } );
				auto middle = ( m.high + m.low ) * .5f;
				auto extent = ( m.high - m.low ) * .5f;
				// A shallow ellipse leaves room under exposed cloth and lamps.
				bodies.push_back( { pos + middle * V3{ -1, -1, 1 }, extent * V3{ .87f, .87f, 1 },
									visible.back().instance, 1 } );
			};
			if ( i == 19 ) {
				add( 19, source + V3{ 0, -107, 0 } );
				add( 20, source + V3{ 0, 107, 0 } );
			} else
				add( i == provost ? bellWidow : i, source );
			const float range =
				named ? patterns[i].range : min( settings.incidentalRangeCapCm, patterns[i].range );
			const auto zone = ::engine::ai::choreography::SpatialVolume::makeCylinder(
				source, range, settings.witnessHalfHeightCm );
			if ( !zone.containsPoint( player ) )
				continue;
			// A jumping root in the nave can overlap the trigger for the
			// gallery. A vertical ray has no swept XY axis to hit its floor.
			if ( named && i == bellWidow && player.z < source.z )
				continue;
			// Approximate exposure with the City's 165 cm tall body sweep.
			// Sample in short sections to track diagonal sight lines.
			const V3 head = player + V3{ 0, 0, 14 }, target = source + V3{ 0, 0, 14 };
			const int taps = max( 1, int( ceilf( dist / settings.sightStepCm ) ) );
			V3 last = head;
			bool blocked = false;
			for ( int t = 1; t <= taps; ++t ) {
				V3 next = head + ( target - head ) * ( float( t ) / taps );
				if ( simd_length_squared( city.collide( last, next, 1 ) - next ) > 1 ) {
					blocked = true;
					break;
				}
				last = next;
			}
			if ( !blocked ) {
				key = id;
				kind = i;
				centre = source;
				first = start;
			}
		}
	const auto& gallery = sites[bellWidow];
	const auto galleryKey = address( gallery.x, gallery.y );
	if ( key != galleryKey && ringing.instance ) {
		// Permit a short occlusion without restarting the bell from bind.
		if ( call.address != galleryKey || call.lost + dt > .7f || key >= 0 )
			ringing.release( dt, patterns[bellWidow].reply, settings );
		for ( auto& actor : visible )
			if ( actor.instance == ringing.instance ) {
				actor.action = WidowAction;
				actor.phase = ringing.frame();
			}
	}
	if ( key < 0 ) {
		call.present = false;
		call.lost += dt;
		if ( call.lost > .7f )
			call = {};
		return;
	}
	if ( key != call.address ) {
		call = {};
		call.address = key;
		call.kind = kind;
		call.source = centre;
		call.mark = player;
		feedback = 0;
	}
	call.player = player;
	call.present = true;
	call.lost = 0;
	call.age += dt;
	const float hold = delay( kind, call.answered );
	if ( call.age >= hold + patterns[kind].reply ) {
		call.age -= hold + patterns[kind].reply;
		call.answered = 0;
		call.attending = 0;
		call.early = false;
		call.mark = player;
		event = { {}, "The call repeats" };
		feedback = .48f;
	}
	const float warmup = delay( kind, call.answered );
	call.waiting = call.age >= warmup;
	// Only a correctly answered beat converts this interval into active time.
	// Missed beats, unattended loops and repeated early presses give no credit.
	if ( stationary )
		call.attending += min( call.age, dt );
	auto& lead = visible[first + ( kind == 19 && ( call.answered & 1 ) )];
	if ( key == galleryKey ) {
		ringing.advance( lead.instance, call.age, warmup, patterns[kind].reply, call.answered != 0, dt,
						 settings );
		lead.action = WidowAction;
		lead.phase = ringing.frame();
	}
	lead.glow = call.waiting ? float( replyCue().eligible ) : .5f * ( call.age / warmup );
}

ReplyCue Cast::replyCue() const {
	if ( call.address < 0 )
		return {};
	// Keep the window's identity during the brief loss-of-sight grace.
	// Only the actor that can take the next reply may sound.
	const bool twin = call.kind == 19 && ( call.answered & 1 );
	const auto instance = 1u + 2u * uint32_t( call.address ) + uint32_t( twin );
	V2 source = call.source.xy;
	if ( call.kind == 19 )
		source.y += twin ? 107.f : -107.f;
	const bool ready =
		call.present && call.waiting && !cue( call.kind, call.answered, call.mark, call.player, call.source );
	return { instance, source, call.waiting, ready };
}

bool Cast::interact( V3 player ) {
	if ( !call.present )
		return false;
	int k = call.kind;
	if ( !call.waiting || !( simd_length_squared( player - call.player ) < 400 ) ||
		 cue( k, call.answered, call.mark, player, call.source ) ) {
		call.early = true;
		return false;
	}
	const auto& gallery = sites[bellWidow];
	if ( k == bellWidow && call.address == address( gallery.x, gallery.y ) &&
		 call.answered + 1 == patterns[k].answers ) {
		// The nearby street witness shares her model and name. Move only
		// this crossing's draw. Cast::step appends one body per visible
		// actor in order, then Procession appends its own contacts.
		const uint32_t instance = 1u + 2u * uint32_t( call.address );
		const auto actor = std::find_if( visible.begin(), visible.end(),
										 [=]( const Actor& a ) { return a.instance == instance; } );
		if ( actor == visible.end() || bodies.size() < visible.size() )
			throw std::logic_error( "Missing Bell Widow draw or contact at final reply" );
		ringing = {};
		departureSeconds = 0;
		departure.emplace( Afterimage{ std::move( *actor ), 0 } );
		departure->actor.glow = 0;
		// Rig::stepTick checks collision before Cast::step rebuilds the list.
		bodies.erase( bodies.begin() + ( actor - visible.begin() ) );
		visible.erase( actor );
	}
	if ( !call.early )
		credit( call.attending );
	call.early = false;
	call.attending = 0;
	++call.answered;
	if ( call.answered == patterns[k].answers ) {
		( review ? reviewed : silenced ).set( call.address );
		( review ? reviewDigest : ledgerDigest ) ^= ledgerKey( call.address );
		if ( !review )
			changed = true;
		call = {};
		event = { title( k ), "Silenced" };
		feedback = 1.8f;
	} else {
		call.age = 0;
		call.waiting = false;
		call.mark = player;
		feedback = 0;
	}
	return true;
}

EncounterCue Cast::prompt() const {
	if ( feedback > 0 )
		return event;
	if ( !call.present )
		return {};
	const int k = call.kind;
	const char* label = k == provost ? title( k ) : roster[k == 19 && ( call.answered & 1 ) ? 20 : k].name;
	const auto move = cue( k, call.answered, call.mark, call.player, call.source );
	const char* instruction = move ? move : call.waiting ? "E   Answer" : "Listen";
	return { label, instruction, call.answered, patterns[k].answers > 1 ? patterns[k].answers : 0 };
}

std::string EncounterCue::text() const {
	GuidanceText text;
	text.append( *this );
	return std::string( text.view() );
}

std::string Cast::status() const {
	return prompt().text();
}

void Cast::setFixtures( std::span<const physics::Collider> boxes, V3 origin, V3 focus ) {
	physics::obstruction::bind( fixtures, boxes, origin, focus );
	fixtureOrigin = origin;
	fixturesValid = true;
}
V3 Cast::collide( V3 from, V3 to, float radius ) const {
	using namespace std;
	if ( !( isfinite( radius ) && radius >= 0 ) )
		throw invalid_argument( "Invalid contact radius" );
	for ( const auto& body : bodies ) {
		if ( to.z >= body.centre.z + body.halfSize.z || to.z + 165 <= body.centre.z - body.halfSize.z )
			continue;
		V2 radii = body.halfSize.xy + radius;
		V2 a = ( from.xy - body.centre.xy ) / radii, b = ( to.xy - body.centre.xy ) / radii;
		V2 travel = b - a;
		// Sweep the foot circle against the expanded ellipse. The current
		// frame's remaining displacement is allowed to slide tangentially.
		float aa = simd_length_squared( travel ), dot = simd_dot( a, travel );
		float c = simd_length_squared( a ) - 1;
		if ( c < 0 ) {
			if ( simd_length_squared( b ) >= 1 )
				continue;
			if ( simd_length_squared( b ) < 1e-8f )
				b = V2{ -1, 0 };
			to.xy = body.centre.xy + simd_normalize( b ) * radii;
		} else if ( aa > 0 && dot < 0 && dot * dot >= aa * c ) {
			float t = c / ( -dot + sqrtf( max( 0.f, dot * dot - aa * c ) ) );
			if ( t > 1 )
				continue;
			V2 at = a + t * travel;
			V2 normal = simd_normalize( at / radii );
			V2 rest = ( 1 - t ) * ( to.xy - from.xy );
			to.xy = body.centre.xy + at * radii + rest + normal * ( .12f - simd_dot( rest, normal ) );
		}
	}
	return physics::obstruction::travel( from, to, radius, fixtures, fixtureOrigin );
}
} // namespace orra
