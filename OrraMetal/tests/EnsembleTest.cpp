#include "Game/Enemies/Procession.hpp"
#include "tests/TissueSiteTest.hpp"
#include "Game/Enemies/AshSurface.hpp"
#include "Game/Enemies/VowSurface.hpp"
#include "Game/Enemies/PillarSurface.hpp"
#include "Game/Enemies/RookSurface.hpp"
#include "Game/Enemies/FerrySurface.hpp"
#include "Game/Enemies/FerryContact.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {
using namespace orra;
using Pose = std::array<M4, 4>;
constexpr int intervals = 240, reply = 156;
constexpr float epsilon = .001f; // centimetres

// Independent bind-space bearings in palette order. Parent 0 stays in actor space.
struct Joint {
	V3 anchor;
	int parent = 0;
	int slide = -1; // coordinate along a slide, if present
	float low = 0, high = 0;
};
constexpr Joint post( float height, int parent = 0 ) {
	return { { 0, 0, height }, parent };
}
constexpr Joint wave{ { -36.52f, 0, 93.72f } };
constexpr Joint deep[][4] = {
	{ { { 0, 0, 180 }, 0, 2, 0, 23 }, post( 228, 1 ), post( 172, 1 ), post( 172, 1 ) },
	{ post( 132 ), post( 140, 1 ), post( 140, 1 ), post( 140, 1 ) },
	{ { { 0, 0, 183 }, 0, 2, -9, 8 },
	  post( 218, 1 ),
	  { { 0, 0, 109 }, 0, 2, -1.5f, 1.7f },
	  { { 0, 0, 133 }, 0, 2, -3, 3.3f } },
	{ post( 79 ), { { 28, -12, 91 }, 1 }, { { 28, 12, 91 }, 1 }, post( 112, 1 ) },
	{ post( 167 ), post( 167 ), post( 167 ), { { 40, 0, 167 }, 0, 0, -6, 9 } },
	{ post( 124 ), post( 124 ), { { 0, -9, 190 } }, { { 0, 9, 190 } } },
	{}, // The skiff and the advancing water have separate local frames.
	{}, // Storm Rook has its own anatomical frame checks below.
	{ post( 124 ), post( 124 ), post( 124 ), post( 124 ) },
	{ post( 164 ), post( 160, 1 ), post( 160, 1 ), { { 24, 0, 145 }, 1 } },
	{ wave, wave, wave, wave },
	{ post( 160 ), post( 160 ), post( 160 ), post( 160 ) } };
constexpr Joint mourners[][4] = {
	{ { { 16, 0, 124 } }, post( 51 ), { { -9, -21, 66 } }, { { -9, 21, 66 } } },
	{ { { -8, -27, 132 } }, { { -8, 27, 132 } }, { { 36, 0, 137 } }, { { 25, 0, 90 }, 0, 2, -10, 4 } },
	{}, // #2 uses the thirty-link effigy palette, exercised below.
	{}, // Last Handclasp has its own glass and lead joints.
	{}, // Ashmouth uses its own flight centres.
	{ post( 127 ), { { 16, 0, 209 } }, { { -8, -48, 82 } }, { { -8, 48, 82 } } },
	{ post( 136 ), post( 136 ), post( 136 ), post( 136 ) },
	{ post( 124 ), post( 124 ), post( 124 ), post( 124 ) },
	{ { { 8, -16, 199 } }, { { 8, 16, 199 } }, post( 114 ), post( 58 ) },
	{ post( 70 ), { { 0, -58, 129 } }, { { 0, 58, 129 } }, { { 51, 0, 87 } } },
	{ post( 244 ), post( 151, 1 ), post( 151, 1 ), { { 53, 0, 76 }, 1 } },
	{ post( 171 ), post( 171 ), { { -12, -90, 151 }, 1 }, { { -12, 90, 151 }, 2 } } };
static_assert( std::size( deep ) == 12 && std::size( mourners ) == 12 );

struct Failure {};
struct Check {
	bool sea;
	int form;
	const char* name;
	int tick = -1, part = -1;
	[[noreturn]] void fail( const char* issue, float value = 0, int vertex = -1 ) const {
		std::fprintf( stderr, "%s[%d] %s tick=%d/%d part=%d vertex=%d %s (%.9g)\n", sea ? "Deep" : "Mourner",
					  form, name, tick, intervals, part, vertex, issue, value );
		throw Failure{};
	}
};

V3 point( M4 m, V3 p ) {
	return simd_mul( m, simd_make_float4( p, 1 ) ).xyz;
}
bool same( M4 a, M4 b ) {
	for ( int k = 0; k < 4; ++k )
		if ( !simd_all( a.columns[k] == b.columns[k] ) )
			return false;
	return true;
}
void rigid( const Check& c, M4 m ) {
	for ( int k = 0; k < 4; ++k ) {
		auto col = m.columns[k];
		if ( !std::isfinite( simd_length( col ) ) || col.w != ( k == 3 ? 1.f : 0.f ) )
			c.fail( "invalid affine column", float( k ) );
		if ( k < 3 && std::abs( simd_length( col.xyz ) - 1 ) > .00001f )
			c.fail( "rotation axis length", simd_length( col.xyz ) );
	}
	V3 x = m.columns[0].xyz, y = m.columns[1].xyz, z = m.columns[2].xyz;
	if ( std::abs( simd_dot( x, y ) ) > .00001f || simd_distance( simd_cross( x, y ), z ) > .00001f )
		c.fail( "rotation must be orthonormal and right handed", simd_dot( simd_cross( x, y ), z ) );
}

// Count only indexed corners. Return the first bad corner or the exact mask.
enum class Error { None, Count, Index, Tag, Mixed, Missing };
struct Binding {
	Error error;
	size_t corner = 0;
	unsigned mask = 0;
};
Binding inspect( const Mesh& mesh, unsigned expected ) {
	if ( mesh.indices.size() % 3 )
		return { Error::Count };
	unsigned mask = 0;
	float triangle = -1;
	for ( size_t k = 0; k < mesh.indices.size(); ++k ) {
		auto i = mesh.indices[k];
		if ( i >= mesh.vertices.size() )
			return { Error::Index, k };
		float id = mesh.vertices[i].uv.w;
		if ( !( id >= 0 && id <= 4 ) || std::floor( id ) != id )
			return { Error::Tag, k };
		if ( k % 3 == 0 )
			triangle = id;
		if ( triangle != id )
			return { Error::Mixed, k };
		mask |= 1u << unsigned( id );
	}
	return { mask == expected ? Error::None : Error::Missing, 0, mask };
}

void bindings( Check c, Mesh& mesh ) {
	const unsigned expected = c.sea && c.form == 0 ? 0x1eu : 0x1fu;
	auto result = inspect( mesh, expected );
	if ( result.error == Error::Missing )
		c.fail( "wrong group mask, differing bits", float( result.mask ^ expected ) );
	if ( result.error == Error::Count )
		c.fail( "incomplete triangle, index count", float( mesh.indices.size() ) );
	if ( result.error != Error::None ) {
		auto i = mesh.indices[result.corner];
		if ( result.error == Error::Index )
			c.fail( "out of range index at corner", float( result.corner ), int( i ) );
		if ( result.error == Error::Tag )
			c.fail( "nonintegral or invalid group", mesh.vertices[i].uv.w, int( i ) );
		c.fail( "mixed groups at corner", float( result.corner ), int( i ) );
	}
	auto& first = mesh.indices.front();
	const auto index = first;
	first = uint32_t( mesh.vertices.size() );
	if ( inspect( mesh, expected ).error != Error::Index )
		c.fail( "accepted out of range index" );
	first = index;
	auto& tag = mesh.vertices[index].uv;
	float saved = tag.w;
	for ( float bad : { -1.f, .5f, 5.f, std::numeric_limits<float>::quiet_NaN() } ) {
		tag.w = bad;
		if ( inspect( mesh, expected ).error != Error::Tag )
			c.fail( "accepted bad group", bad );
	}
	tag.w = saved == 1 ? 2 : 1;
	if ( inspect( mesh, expected ).error != Error::Mixed )
		c.fail( "accepted mixed triangle" );
	tag.w = saved;
	// Remove whole triangles from the group, retaining their original vertices
	// as unreachable data. A vertex census alone would accept this mutation.
	const auto indices = mesh.indices;
	for ( c.part = expected & 1 ? 0 : 1; c.part <= 4; ++c.part ) {
		mesh.indices.clear();
		for ( auto i : indices )
			if ( mesh.vertices[i].uv.w != c.part )
				mesh.indices.push_back( i );
		auto bad = inspect( mesh, expected );
		if ( bad.error != Error::Missing || ( bad.mask ^ expected ) != ( 1u << c.part ) )
			c.fail( "failed to isolate missing indexed group", float( bad.mask ) );
	}
	mesh.indices = indices;
}

void bearing( const Check& c, M4 child, M4 parent, Joint joint ) {
	V3 gap = point( child, joint.anchor ) - point( parent, joint.anchor );
	if ( joint.slide >= 0 ) {
		float shift = gap[joint.slide];
		if ( shift < joint.low - epsilon || shift > joint.high + epsilon )
			c.fail( "slide outside travel (cm)", shift );
		gap[joint.slide] = 0;
	}
	if ( simd_length( gap ) > epsilon )
		c.fail( "separated bearing (cm)", simd_length( gap ) );
}

void landmarks( Check c, const Pose& pose ) {
	if ( c.sea && c.form == 6 )
		for ( float s : { -52.f, 52.f } ) {
			c.part = 2;
			const auto pin = deep[6][1].anchor + s * V3{ .28f, .96f, 0 };
			bearing( c, pose[1], pose[0], { pin, 1 } );
		}
	if ( c.sea && c.form == 10 )
		for ( int i = -12; i <= 12; ++i ) {
			c.part = 1 + ( i + 12 ) * 4 / 25;
			// The shared axis approximates 25 socket centres at t=.2 of
			// the original quadratics. Keep each centre within its sleeve.
			V3 pin = wave.anchor + V3{ 10.88f * cosf( i * .81f ), i * 8.f + .8f, 2.04f * cosf( i * .26f ) };
			float offset = simd_distance( point( pose[c.part - 1], pin ), pin );
			if ( offset > 3.5f )
				c.fail( "stem centre exceeds socket allowance (cm)", offset );
		}
	if ( c.tick != reply )
		return;
	const auto slide = [&]( int part, int axis, float expected ) {
		c.part = part;
		float value = pose[part - 1].columns[3][axis];
		if ( std::abs( value - expected ) > epsilon )
			c.fail( "wrong slide at reply (cm)", value );
	};
	if ( c.sea && c.form == 0 )
		slide( 1, 2, 19 );
	if ( c.sea && c.form == 2 )
		slide( 1, 2, 8 );
	if ( c.sea && c.form == 4 )
		slide( 4, 0, 9 );
	if ( !c.sea && c.form == 1 )
		slide( 4, 2, -10 );
}

void cycle( Check c, bool reverse = false ) {
	Mesh mesh;
	( c.sea ? makeDeep : makeMourner )( c.form, mesh );
	if ( !c.sea && !reverse ) {
		using enum TissueSite;
		switch ( c.form ) {
			case 5:
				tissue_test::check( mesh, 5, { Tendon, Bone } );
				break;
			case 6:
				tissue_test::check( mesh, 6, { Tendon, Vessel, Bone } );
				break;
			case 7:
				tissue_test::check( mesh, 7, { Tendon } );
				break;
			case 8:
				tissue_test::check( mesh, 8, { Marrow } );
				break;
			case 9:
				tissue_test::check( mesh, 9, { Tendon, Bone } );
				break;
			case 10:
				tissue_test::check( mesh, 10, { Vessel, Marrow } );
				break;
			case 11:
				tissue_test::check( mesh, 11, { Tendon, Vessel, Bone } );
				break;
		}
	}
	if ( !c.sea && c.form == 3 ) {
		vow::verify( mesh );
		const auto rest = vow::joints( {}, 0 );
		float reach = 0;
		for ( float t : { 0.f, .203f, .38f, .536f, .61f, .65f, .814f, .9f, 1.f } ) {
			const auto pose = vow::joints( {}, t + float( reverse ) );
			float floor = 1.e6f;
			for ( const auto& v : mesh.vertices ) {
				const auto here = vowPoint( v.p.xyz, v.uv, pose, false );
				const auto bind = vowPoint( v.p.xyz, v.uv, rest, false );
				const auto norm = vowPoint( v.n.xyz, v.uv, pose, true );
				if ( !( std::isfinite( simd_length_squared( here ) ) &&
						std::abs( simd_length( norm ) - 1.f ) < .00004f ) )
					c.fail( "Invalid knight surface" );
				floor = std::min( floor, here.z );
				auto d = simd_distance( here, bind );
				if ( ( t == 0 || t == 1 ) && d > .001f )
					c.fail( "Knight failed to return", d );
				reach = std::max( reach, d );
			}
			if ( std::abs( floor ) > .01f )
				c.fail( "Missing knight support", floor );
		}
		if ( reach < 520.f )
			c.fail( "Knight stayed behind the window", reach );
		return;
	}
	if ( !c.sea && c.form == 2 ) {
		// PillarTest also exercises active load, arrest and dismissal.
		pillar::verify( mesh.vertices, mesh.indices );
		std::array<V3, 30> first{};
		float far = 0;
		for ( int k = 0; k <= intervals; ++k ) {
			auto now = pillar::joints( {}, float( k ) / intervals );
			for ( int j = 0; j < 30; j++ ) {
				V3 p = now.link[j].shift.xyz;
				if ( k == 0 )
					first[j] = p;
				if ( k == intervals && simd_distance( p, first[j] ) > .01f )
					c.fail( "Effigy did not return to stone" );
				far = std::max( far, simd_distance( p, first[j] ) );
			}
			if ( k % 24 && k != reply )
				continue;
			float lowest = 1.e6f;
			for ( const auto& v : mesh.vertices ) {
				auto p = pillarPoint( v.p.xyz, v.uv, now, false );
				if ( !std::isfinite( simd_length_squared( p ) ) )
					c.fail( "Nonfinite effigy" );
				lowest = std::min( lowest, p.z );
			}
			if ( std::abs( lowest ) > .01f )
				c.fail( "No grounded boot", lowest );
		}
		if ( far < 460 )
			c.fail( "Missing effigy advance" );
		return;
	}
	if ( c.sea && c.form == 6 ) {
		quay::Crest crest;
		crest.bind( mesh, 0, mesh.indices.size() );
		// The feet belong on the deck. The pole shoe belongs below
		// water while loading. Only the dense wave crosses the rail.
		const auto rest = ferryJoints( {}, 0.f );
		FerryDrive ferry;
		ferry.sight( V3{ 640, 0, 57 } );
		float run = 0.f;
		for ( int tick = 1; tick <= 624; ++tick ) {
			const float time = tick / 120.f;
			const float phase =
				time < 3.5f ? .65f * time / 3.5f : std::min( 1.f, .65f + .35f * ( time - 3.5f ) / 1.7f );
			const auto load = ferry.advance( quay::quantum, phase, 0, false, {}, {} );
			if ( tick != 195 && tick != 275 && tick != 336 && tick != 475 && tick != 624 )
				continue;
			const auto pose = ferryJoints( load, phase );
			for ( int k = 0; k < 2; ++k ) {
				const auto foot = moveLink( V3{ 0, k ? -18.f : 18.f, 0 }, pose.link[8 + 3 * k], false );
				const auto deck = moveLink( k ? V3{ -164, -34, 33 } : V3{ -94, -7, 33 }, pose.link[0], false );
				if ( simd_distance( foot, deck ) > epsilon )
					c.fail( "Lost Ferry boot left the deck" );
			}
			for ( const auto& v : mesh.vertices ) {
				const auto p = ferryPoint( v.p.xyz, v.uv, pose, false );
				const auto n = ferryPoint( v.n.xyz, v.uv, pose, true );
				if ( !( std::isfinite( simd_length_squared( p ) ) &&
						std::abs( simd_length( n ) - 1.f ) < .001f ) )
					c.fail( "Invalid Lost Ferry surface" );
				if ( v.p.w == 42 && v.uv.w == 1 && v.uv.z == 0 )
					run = std::max( run, p.x - ferryPoint( v.p.xyz, v.uv, rest, false ).x );
				else if ( v.p.w != 42 && v.p.w != 43 && v.p.w != 45 && !( p.x < 438.f && p.z > -94.f ) )
					c.fail( "Parts outside the basin" );
			}
		}
		if ( run < 485.f )
			c.fail( "Breaker never reached the bridge", run );
		return;
	}
	bindings( c, mesh );
	if ( !c.sea && c.form == 4 ) {
		carrion::checkSurface( mesh, 0, 0 );
		const auto f = ashJoints( {}, 0 );
		auto h = ashJoints( { V4{ 640, 0, 0, 0 }, V4{ .76f, .12f, .01f, 1.36f } }, .55f );
		float launch = 0;
		for ( const auto& v : mesh.vertices ) {
			V3 n = v.n.xyz;
			const auto a = ashPoint( v.p.xyz, v.uv, v.c.w, f, false, n );
			const auto b = ashPoint( v.p.xyz, v.uv, v.c.w, h, true, n );
			if ( !( a.z > 0 && b.z > 0 && std::abs( simd_length( n ) - 1.f ) < .001f ) )
				c.fail( "Invalid flight surface" );
			launch = std::max( launch, simd_distance( a, b ) );
		}
		if ( launch < 500.f )
			c.fail( "No low crossing" );
		return;
	}
	if ( c.sea && c.form == 7 ) {
		// Bind positions here are local to the link. The four rigid slots
		// cannot express the folding scapular surface or the quill tracts.
		rook::validate( mesh.vertices, mesh.indices );
		const auto rest = rook::joints( {}, 0 );
		float full = 0;
		for ( float t : { 0.f, .242f, .365f, .621f, .832f, .934f, 1.f } ) {
			const auto pose = rook::joints( {}, t + float( reverse ) );
			for ( const auto& v : mesh.vertices ) {
				const auto p = rookPoint( v.p.xyz, v.n.xyz, v.uv, pose, false );
				const auto n = rookPoint( v.p.xyz, v.n.xyz, v.uv, pose, true );
				const auto bind = rookPoint( v.p.xyz, v.n.xyz, v.uv, rest, false );
				const float d = simd_distance( p, bind );
				if ( !( p.z >= -.001f && std::isfinite( d ) && std::abs( simd_length( n ) - 1.f ) < .00004f ) )
					c.fail( "Rook surface or unit normal", d );
				if ( ( t == 0 || t == 1 || v.uv.w == 0 ) && d > .001f )
					c.fail( "Rook displaced mounting site", d );
				full = std::max( full, d );
			}
		}
		if ( full < 590 )
			c.fail( "Flight never reaches the player", full );
		return;
	}
	auto sample = c.sea ? deepPose : mournerPose;
	const auto& joints = c.sea ? deep[c.form] : mourners[c.form];
	const Pose opening = sample( c.form, .65f, reverse );
	std::array<std::vector<uint32_t>, 5> groups;
	std::vector<bool> seen( mesh.vertices.size() );
	float ground = std::numeric_limits<float>::infinity();
	for ( auto i : mesh.indices ) {
		if ( seen[i] )
			continue;
		seen[i] = true;
		const Vertex& v = mesh.vertices[i];
		groups[int( v.uv.w )].push_back( i );
		ground = std::min( ground, v.p.z );
	}
	const bool floating = c.sea && c.form == 0;
	if ( std::abs( ground - ( floating ? 1.f : 0.f ) ) > epsilon )
		c.fail( "wrong bind ground (cm)", ground );
	// The book hangs from its spine and the censer swings beneath a fixed hook.
	const bool planted = c.sea ? !floating : c.form != 7 && c.form != 10;
	if ( planted && std::none_of( groups[0].begin(), groups[0].end(),
								  [&]( auto i ) { return mesh.vertices[i].p.z <= epsilon; } ) )
		c.fail( "no fixed floor support" );
	float localTravel[5]{}, cueTravel = 0;
	float lowest = ground;
	int lowTick = 0, lowVertex = -1;
	for ( c.tick = 0; c.tick <= intervals; ++c.tick ) {
		const Pose pose = sample( c.form, float( c.tick ) / intervals, reverse );
		landmarks( c, pose );
		for ( c.part = 0; c.part <= 4; ++c.part ) {
			M4 m = matrix_identity_float4x4, parent = m;
			if ( c.part ) {
				int j = c.part - 1;
				m = pose[j];
				rigid( c, m );
				if ( ( c.tick == 0 || c.tick == intervals ) && !same( m, matrix_identity_float4x4 ) )
					c.fail( "nonidentity endpoint" );
				if ( c.tick == reply && !same( m, opening[j] ) )
					c.fail( "nonrepeatable opening" );
				if ( joints[j].parent )
					parent = pose[joints[j].parent - 1];
				bearing( c, m, parent, joints[j] );
			}
			for ( auto i : groups[c.part] ) {
				const Vertex& v = mesh.vertices[i];
				// The fourth components store finish, never homogeneous weights.
				V3 p = point( m, v.p.xyz );
				V3 n = simd_mul( m, simd_make_float4( v.n.xyz, 0 ) ).xyz;
				float distance = simd_distance( p, v.p.xyz );
				if ( !std::isfinite( distance ) )
					c.fail( "nonfinite vertex", distance, int( i ) );
				if ( !( std::abs( simd_length( n ) - 1 ) < .00002f ) )
					c.fail( "invalid normal length", simd_length( n ), int( i ) );
				if ( c.part == 0 && distance != 0 )
					c.fail( "moving static vertex (cm)", distance, int( i ) );
				if ( ( c.tick == 1 || c.tick == intervals - 1 ) && distance > .04f )
					c.fail( "abrupt endpoint (cm)", distance, int( i ) );
				if ( p.z < lowest ) {
					lowest = p.z;
					lowTick = c.tick;
					lowVertex = int( i );
				}
				if ( c.tick == reply )
					cueTravel = std::max( cueTravel, distance );
				// Reject a rigidly carried child that never articulates.
				float shift = simd_distance( p, point( parent, v.p.xyz ) );
				localTravel[c.part] = std::max( localTravel[c.part], shift );
			}
		}
	}
	if ( lowest < -epsilon ) {
		c.tick = lowTick;
		c.part = int( mesh.vertices[lowVertex].uv.w );
		c.fail( "worst floor penetration, z (cm)", lowest, lowVertex );
	}
	c.tick = reply;
	c.part = -1;
	if ( cueTravel <= 1 )
		c.fail( "no visible reply displacement (cm)", cueTravel );
	c.tick = -1;
	for ( c.part = 1; c.part <= 4; ++c.part )
		if ( localTravel[c.part] <= .25f )
			c.fail( "insufficient independent link travel (cm)", localTravel[c.part] );
}

void invalid( Check c ) {
	auto sample = c.sea ? deepPose : mournerPose;
	for ( int bad : { -1, 12 } ) {
		try {
			sample( bad, .5f, false );
			c.fail( "accepted invalid form", float( bad ) );
		} catch ( const std::out_of_range& ) {
		}
	}
	const float infinity = std::numeric_limits<float>::infinity();
	for ( float bad : { -.001f, 1.001f, infinity, -infinity, std::numeric_limits<float>::quiet_NaN() } ) {
		try {
			sample( 0, bad, false );
			c.fail( "accepted invalid phase", bad );
		} catch ( const std::invalid_argument& ) {
		}
	}
}
} // namespace

int main() {
	int failures = 0;
	for ( bool sea : { true, false } )
		for ( int i = -1; i < 12; ++i ) {
			try {
				if ( i < 0 )
					invalid( { sea, i, "input rejection" } );
				else
					cycle( { sea, i, ( sea ? deepName : mournerName )( i ) } );
				if ( i == ( sea ? 3 : 7 ) || ( sea && i == 7 ) || ( !sea && i == 3 ) )
					cycle( { sea, i, ( sea ? deepName : mournerName )( i ) }, true );
			} catch ( const Failure& ) {
				++failures;
			} catch ( const std::exception& e ) {
				std::fprintf( stderr, "%s[%d] unexpected exception: %s\n", sea ? "Deep" : "Mourner", i,
							  e.what() );
				++failures;
			}
		}
	return failures ? 1 : 0;
}
