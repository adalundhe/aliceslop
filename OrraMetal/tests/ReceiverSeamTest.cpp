// CPU-only migration check. Pass a second native directory to compare with a
// preserved baseline. The two large prepared takes never coexist in memory.
#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Combat/ReceivingSkin.hpp"
#include "Game/Characters/Nell/MarkSite.h"
#include <CommonCrypto/CommonDigest.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace {
using namespace orra;
using namespace orra::combat;

void need( bool ok, const char* reason ) {
	if ( !ok )
		throw std::runtime_error( reason );
}

using Digest = std::array<unsigned char, CC_SHA256_DIGEST_LENGTH>;
template <class T> Digest digest( const std::vector<T>& data ) {
	need( !data.empty() && data.size() <= UINT32_MAX / sizeof( T ), "Missing or oversized native stream" );
	Digest result{};
	CC_SHA256( data.data(), CC_LONG( data.size() * sizeof( T ) ), result.data() );
	return result;
}

// The receiver retains the original submitted corner offset even after
// spatial partitioning. Check its order against the actual draw index buffer.
bool ordered( const Mesh& mesh, const ReceivingSkin& skin, const ReceivingSkin::Face& f ) {
	for ( unsigned k = 0; k < 3; ++k )
		if ( mesh.indices.at( size_t( f.first ) + k ) != skin.source( f.v[k] ) )
			return false;
	return true;
}

std::vector<uint8_t> charts( const Nell& hero, const ReceivingSkin& skin ) {
	const auto& mesh = hero.mesh;
	std::vector<uint8_t> site( mesh.indices.size() / 3, anatomy::Count );
	need( skin.activeSpan && !skin.activeSpan->faces.empty(), "Missing connected active subset" );
	for ( const auto& f : skin.faces ) {
		auto& row = site.at( f.first / 3 );
		need( !( f.first % 3 ) && row == anatomy::Count && ordered( mesh, skin, f ),
			  "Duplicate, shifted or reversed receiver triangle" );
		row = f.site;
		for ( auto id : f.v ) {
			const auto& v = mesh.vertices.at( skin.source( id ) );
			need( skin.site( id ) == row && simd_all( v.p.xyz == skin.bind( id ) ), "Lost source or bind" );
			// The ocular surfaces receive geometry but deliberately exclude some marks.
			if ( row == anatomy::Head )
				need( v.uv.w == 4 || v.uv.w < 0, "Unrelated surface entered portrait" );
			else
				need( nellSites( v.p, v.uv ) == markBit( row ), "Wrong receiver material chart" );
		}
	}
	for ( const auto& a : skin.activeSpan->faces ) {
		const auto& f = skin.faces.at( a.original );
		auto& row = site.at( a.first / 3 );
		need( row == anatomy::Carried && a.first == f.first && skin.activeSpan->contains( f.first ),
			  "Active subset lost its original face" );
		for ( unsigned k = 0; k < 3; ++k )
			need( simd_all( skin.activeSpan->bind( a.v[k] ) == skin.bind( f.v[k] ) ),
				  "Active winding changed" );
		row |= 0x80;
	}
	for ( size_t i = 0; i < mesh.indices.size(); ++i ) {
		const auto id = mesh.indices[i];
		const auto& v = mesh.vertices[id];
		if ( id >= hero.hands.first || mountChart( v.uv ) || v.uv.w == 8 )
			need( markBit( site[i / 3] & 0x7f ) == nellSites( v.p, v.uv ), "Missing receiver triangle" );
		if ( v.uv.w == 4.f && ( v.p.w == 11 || v.p.w == 12 || v.p.w == 13 || v.p.w == 5 || v.p.w == 15 ||
								( v.p.w == 14 && v.c.w == -1 ) ) )
			need( site[i / 3] == anatomy::Head, "Missing head triangle" );
	}
	return site;
}

// Diagnostic basis, no motion or game state. Distinct poses expose a side
// swap or a lost translation. Work in facing cm with no world transform.
void local( const Nell& hero, const ReceivingSkin& skin, const LidFrame& eyes ) {
	M4 bones[anatomy::joints];
	for ( int i = 0; i < anatomy::joints; ++i ) {
		bones[i] = matrix_identity_float4x4;
		bones[i].columns[0] = { 0, 1, 0, 0 };
		bones[i].columns[1] = { -1, 0, 0, 0 };
		bones[i].columns[3] = { float( i ), -3.f, 2.f, 1.f };
	}
	HandPose hands{};
	for ( unsigned s = 0; s < 2; ++s ) {
		for ( unsigned j = 0; j < 21; ++j )
			hands.side[s].bone[j] = { { 0, 0, 0, 1 }, { float( s ), .01f * j, 0, 0 } };
		for ( unsigned j = 0; j < 26; ++j )
			hands.side[s].gain[j / 4][j % 4] = float( j + 1 ) / 128.f;
	}
	const auto pose = ReceivingPose::capture( bones, hands, {}, eyes, 0, 0.f, {} );
	const auto& h = hero.hands;
	std::vector<V3> raw( h.bind.size() ), normal( h.skin.size() );
	for ( unsigned i = 0; i < h.bind.size(); ++i ) {
		const auto& v = hero.mesh.vertices.at( h.first + i );
		const unsigned side = v.uv.w == 2.f;
		need( h.bind[i].source < h.sites[side] && v.uv.z == -2.f - float( i ), "Invalid original hand site" );
		V3 n = v.n.xyz;
		raw[i] = glovePoint( hands.side[side], h.bind[i], h.fields.data(), v.p.xyz, n );
		if ( i < normal.size() )
			normal[i] = simd_normalize( n );
	}
	for ( uint32_t id = 0; id < skin.size(); ++id ) {
		if ( skin.site( id ) == anatomy::Head )
			continue;
		const auto source = skin.source( id );
		const auto& v = hero.mesh.vertices.at( source );
		V3 expected{};
		if ( source < h.first ) {
			const auto bone = v.uv.w == 8	? anatomy::HandR
							  : v.uv.w == 1 ? anatomy::ForearmL
											: anatomy::ForearmR;
			expected = simd_mul( bones[bone], simd_make_float4( v.p.xyz, 1.f ) ).xyz;
		} else {
			const auto i = source - h.first;
			expected = raw.at( i );
			if ( i < h.skin.size() && h.skin[i].inverseLower > 0.f ) {
				const auto& line = h.skin[i];
				expected +=
					normal[i] * gloveGather( line, simd_distance( expected, raw.at( line.lower - h.first ) ),
											 simd_distance( expected, raw.at( line.upper - h.first ) ) )
									.shift;
			}
		}
		need( simd_distance( expected, skin.at( id, pose ) ) <= .0001f, "Facing-space transform changed" );
	}
}

using Record = std::vector<std::pair<std::string, Digest>>;
Record inspect( std::string directory ) {
	need( !directory.empty(), "Empty asset directory" );
	if ( directory.back() != '/' )
		directory += '/';
	auto hero = std::make_shared<Nell>();
	hero->load( directory );
	auto eyes = std::make_shared<EyeStudy>();
	eyes->baseline = hero->prepareEyes( eyes.get() );
	auto& h = hero->hands;
	need( !h.bind.empty(), "No glove bindings" );
	const auto last = h.bind.back();
	h.bind.pop_back();
	bool refused = false;
	try {
		(void)ReceivingSkin::fit( hero );
	} catch ( const std::invalid_argument& ) {
		refused = true;
	}
	h.bind.push_back( last );
	need( refused, "Missing source influence accepted" );
	const auto skin = ReceivingSkin::fit( hero );
	const auto it = std::find_if( skin->faces.begin(), skin->faces.end(), []( const auto& f ) {
		return f.site == anatomy::CuffL && f.v[1] != f.v[2];
	} );
	need( it != skin->faces.end(), "No indexed cuff control" );
	auto reversed = *it;
	std::swap( reversed.v[1], reversed.v[2] );
	need( !ordered( hero->mesh, *skin, reversed ), "Reversed winding went undetected" );
	auto detached = hero->mesh.vertices.at( skin->source( it->v[0] ) );
	detached.uv.z = -1.f;
	need( nellSites( detached.p, detached.uv ) != markBit( it->site ), "Lost mount chart went undetected" );
	const auto site = charts( *hero, *skin );
	local( *hero, *skin, eyes->baseline.at( 0 ) );
	// Strict preservation on one native ABI. Do not hash padded Face records,
	// addresses, resource handles, or an implementation's hierarchy order.
	Record result{ { "indices", digest( hero->mesh.indices ) },
				   { "vertices", digest( hero->mesh.vertices ) },
				   { "site and active subset", digest( site ) },
				   { "hand source and joints", digest( h.bind ) },
				   { "hand fields", digest( h.fields ) },
				   { "folds", digest( h.skin ) },
				   { "paint", digest( h.paint ) },
				   { "face rows", digest( hero->faceMap ) },
				   { "correctives", digest( hero->fields ) },
				   { "neck", digest( hero->neck ) },
				   { "take", digest( hero->samples ) } };
	for ( const auto& [name, hash] : result ) {
		std::printf( "%s ", name.c_str() );
		for ( auto b : hash )
			std::printf( "%02x", unsigned( b ) );
		std::puts( "" );
	}
	return result;
}
} // namespace

int main( int argc, char** argv ) {
	need( argc <= 3, "ReceiverSeamTest [preserved-native-directory [candidate-native-directory]]" );
	const auto baseline = inspect( argc > 1 ? argv[1] : "AliceSlop/Content/Orra/" );
	if ( argc == 3 ) {
		const auto next = inspect( argv[2] );
		for ( size_t i = 0; i < baseline.size(); ++i )
			if ( baseline[i] != next.at( i ) )
				throw std::runtime_error( "Native receiver stream changed in " + baseline[i].first );
		std::puts( "Both native directory signatures agree" );
	} else
		std::puts( "Native fit controls only. No second asset compared." );
}
