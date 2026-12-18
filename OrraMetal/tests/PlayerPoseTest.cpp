#include "Game/Enemies/Procession.hpp"
#include "Game/Enemies/KilnSurface.hpp"
#include "tests/TissueSiteTest.hpp"
#include "Game/Enemies/GalleryRig.hpp"
#include "Game/Enemies/CourtSurface.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>

#ifdef NDEBUG
#error PlayerPoseTest requires assertions.
#endif

namespace {
using namespace orra;
constexpr int parts[] = { 0, 3, 2, 2, 3, 4, 3, 4, 4, 3, 0, 0 };
constexpr float tolerance = .001f; // cm

V3 point( M4 pose, V3 p ) {
	return simd_mul( pose, simd_make_float4( p, 1 ) ).xyz;
}

bool same( M4 a, M4 b ) {
	for ( int k = 0; k < 4; ++k )
		if ( !simd_all( a.columns[k] == b.columns[k] ) )
			return false;
	return true;
}

// Check the draw indices. A detached, unreferenced vertex cannot establish coverage.
bool bound( const Mesh& mesh, int count, bool floating = false ) {
	if ( mesh.indices.size() % 3 )
		return false;
	unsigned used = 0;
	float triangle = 0;
	for ( size_t k = 0; k < mesh.indices.size(); ++k ) {
		auto index = mesh.indices[k];
		if ( index >= mesh.vertices.size() )
			return false;
		const float tag = mesh.vertices[index].uv.w;
		if ( !( tag >= 0 && tag <= count ) || std::floor( tag ) != tag )
			return false;
		if ( k % 3 == 0 )
			triangle = tag;
		if ( tag != triangle )
			return false;
		used |= 1u << unsigned( tag );
	}
	return used == ( 1u << ( count + 1 ) ) - ( floating ? 2u : 1u );
}

void rigid( M4 m ) {
	const V3 x = m.columns[0].xyz, y = m.columns[1].xyz, z = m.columns[2].xyz;
	for ( int k = 0; k < 4; ++k ) {
		const auto col = m.columns[k];
		assert( std::isfinite( simd_length( col ) ) );
		assert( col.w == ( k == 3 ? 1.f : 0.f ) );
		if ( k < 3 )
			assert( std::abs( simd_length( col.xyz ) - 1 ) < .00001f );
	}
	assert( std::abs( simd_dot( x, y ) ) < .00001f );
	assert( simd_distance( simd_cross( x, y ), z ) < .00001f );
}

V3 hook( float sign ) {
	return V3{ 0, sign * 102, 222 + sign * 14 };
}

void cycle( int form, bool second = false ) {
	const auto cue = playerPose( form, .65f, second );
	for ( int tick = 0; tick <= 240; ++tick ) {
		const auto m = playerPose( form, tick / 240.f, second );
		for ( int n = 0; n < 4; ++n ) {
			rigid( m[n] );
			if ( n >= parts[form] || tick == 0 || tick == 240 )
				assert( same( m[n], matrix_identity_float4x4 ) );
			if ( tick == 1 || tick == 239 ) {
				const V3 tip{ 70, -110, 260 };
				const float step = simd_distance( point( m[n], tip ), tip );
				if ( !( step < .02f ) )
					std::fprintf( stderr, "form %d call %d group %d tick %d endpoint step %.6f cm\n", form,
								  1 + int( second ), n + 1, tick, step );
				assert( step < .02f );
			}
		}
		for ( int n = 0; n < 2; ++n ) {
			float sign = n ? 1.f : -1.f;
			if ( form == 7 ) {
				V3 h = hook( sign );
				assert( simd_distance( point( m[0], h ), point( m[n + 1], h ) ) < tolerance );
				assert( m[n + 1].columns[2].z > .99948f ); // within 1.85 degrees of plumb
			}
			if ( form == 9 ) {
				const V3 eye{ 3.34124f, 13.34364f, 198.01116f };
				assert( point( m[2], eye ).z > 128 && point( m[2], eye ).z < 238 );
				const V3 heel = applause::palm( n );
				const auto p = point( m[n], heel );
				assert( p.z > 20 && p.z < 351 );
				if ( tick == 156 && n != int( second ) )
					assert( p.x > 545 && fabsf( p.y ) < 45 );
			}
		}
	}
	const auto replay = playerPose( form, .65f, second );
	if ( form == 7 ) {
		V3 head{ 15, 0, 159 };
		assert( simd_distance( point( cue[3], head ), head ) < tolerance );
		assert( point( cue[3], V3{ 40, 0, 159 } ).y * ( second ? 1 : -1 ) > 7.5f );
	}
	for ( int n = 0; n < 4; ++n )
		assert( same( replay[n], cue[n] ) );
}

// Independent landmarks on the drawn triangles, in local centimetres.
bool contains( const Mesh& mesh, int part, M4 m, V3 expected ) {
	for ( auto index : mesh.indices ) {
		const Vertex& v = mesh.vertices[index];
		if ( v.uv.w == part && simd_distance( point( m, v.p.xyz ), expected ) < tolerance )
			return true;
	}
	return false;
}

void fallenSpectator( const Mesh& mesh ) {
	using namespace orra;
	GalleryLoad a, b;
	Fingers previous{};
	float largestX = 0;
	GalleryLocks priorLocks{};
	bool settled = false, anchored = false, rolled = false;
	bool sawAir = false, sawStop = false;
	for ( int tick = 0; tick <= 402; ++tick ) {
		const float time = tick / 120.f;
		const float t =
			std::min( 1.f, time < 2.06f ? .65f * time / 2.06f : .65f + .35f * ( time - 2.06f ) / 1.29f );
		a.step( 1.f / 120.f, t, .81f, false );
		b.step( 1.f / 120.f, t, .81f, false );
		assert( a.digest() == b.digest() );
		const BodyLoad load = a.load();
		const auto pose = galleryJoints( load, t );
		const auto& locks = a.locks();
		for ( int g = 0; g < 13; ++g ) {
			const auto& p = locks.point[g];
			const auto& r = fall::fallRoot[g];
			const auto root = moveLink( r.xyz, pose.link[6], false );
			assert( simd_distance( root, p[0].xyz ) < .001f );
			for ( int k = 1; k < 9; k++ ) {
				assert( p[k].z >= fall::restHeight( k ) - .0001f );
				assert( std::abs( simd_distance( p[k].xyz, p[k - 1].xyz ) - r.w / 8.f ) < .003f );
				assert( p[k].w >= 0.f && p[k].w < 16777216.f );
			}
			if ( t > .267f && t < .337f && p[8].z < .4f ) {
				anchored = true;
				settled |= simd_distance( p[8].xyz, priorLocks.point[g][8].xyz ) > .001f;
			}
		}
		priorLocks = locks;
		int contacts = 0;
		for ( int i = 0; i < 2; ++i ) {
			const auto& p = pose.pad[i];
			const auto& prior = previous.pad[i];
			// Shortest quaternion interpolation must not switch sides at a bend.
			const int first = 7 + 4 * i, base = 15 + 3 * i;
			const auto seam = [&]( int parent, int child ) {
				const V4 x = pose.link[parent].rotation, y = pose.link[child].rotation;
				assert( std::abs( simd_dot( x, y ) ) > .12f );
				if ( !tick )
					return;
				const V4 x0 = previous.link[parent].rotation, y0 = previous.link[child].rotation;
				// This separate check measures motion over time of *the same*
				// bone, not the anatomical difference between two bones. Eight
				// degrees at 120 Hz leaves room above the fastest recovery.
				assert( std::abs( simd_dot( x, x0 ) ) > .997564f );
				assert( std::abs( simd_dot( y, y0 ) ) > .997564f );
				const float orientation =
					simd_dot( x, x0 ) * simd_dot( y, y0 ) * simd_dot( x, y ) * simd_dot( x0, y0 );
				assert( orientation > 0.f );
			};
			seam( 4, first );
			seam( first, first + 1 );
			seam( first + 1, first + 2 );
			seam( first + 2, first + 3 );
			seam( 0, base );
			seam( base, base + 1 );
			seam( base + 1, base + 2 );
			const auto planted = [&]( V4 now, V4 old ) {
				if ( now.w != 0.f )
					return;
				++contacts;
				if ( tick && old.w == 0.f )
					assert( simd_distance( now.xyz, old.xyz ) < .003f );
			};
			planted( p.centre, prior.centre );
			planted( p.front, prior.front );
			const float side = i ? -1.f : 1.f;
			const auto& arm = pose.link[7 + 4 * i];
			const auto& leg = pose.link[15 + 3 * i];
			const V3 cap = moveLink( V3{ 0, 39.f * side, 422 }, arm, false );
			const V3 hip = moveLink( V3{ 0, 23.f * side, 253 }, leg, false );
			const auto check = [&]( const char* part, V3 u, V3 v, float expected ) {
				const float dist = simd_distance( u, v );
				if ( std::abs( dist - expected ) > .012f ) {
					std::fprintf( stderr, "Spectator %s %d tick=%d phase=%.5f length %.4f wanted %.4f\n", part,
								  i, tick, t, dist, expected );
					assert( false );
				}
			};
			check( "arm", cap, p.side.xyz, 98 );
			check( "forearm", p.side.xyz, p.centre.xyz, 97 );
			check( "thigh", hip, p.up.xyz, 115 );
			const auto& foot = pose.link[17 + 3 * i];
			const auto ankle = moveLink( V3{ 0, 23.f * side, 18 }, foot, false );
			check( "shin", p.up.xyz, ankle, 120 );
			if ( !p.front.w && ankle.z > 22.f )
				rolled = true;
		}
		if ( contacts == 0 ) {
			assert( t > .497f && t < .607f );
			sawAir = true;
		}
		const bool detailed = tick == 0 || tick == 1 || tick == 401 || tick == 402 || tick % 19 == 0 ||
							  std::abs( t - .65f ) < .01f || std::abs( t - .607f ) < .006f;
		if ( detailed ) {
			float hard = 1000.f, soft = 1000.f;
			for ( size_t j = 0; j < mesh.vertices.size(); ++j ) {
				const auto& v = mesh.vertices[j];
				const auto p = galleryPoint( v.p.xyz, v.uv, pose, locks, false );
				const auto n = galleryPoint( v.n.xyz, v.uv, pose, locks, true );
				if ( !( std::isfinite( simd_length_squared( p ) ) && p.z >= -.09f &&
						std::abs( simd_length( n ) - 1 ) < .0001f ) ) {
					std::fprintf(
						stderr, "Spectator bad vertex %zu tick %d xyz %.4f %.4f %.4f links %.2f %.2f w %.2f\n",
						j, tick, p.x, p.y, p.z, v.uv.x, v.uv.y, v.uv.z );
					assert( false );
				}
				if ( v.uv.x == 17.f )
					hard = std::min( hard, p.z );
				if ( v.uv.x == 20.f )
					soft = std::min( soft, p.z );
				if ( t > .64f && t < .66f && v.uv.x == 14.f )
					largestX = std::max( largestX, p.x );
			}
			if ( pose.pad[0].front.w == 0.f )
				assert( std::abs( hard ) < .09f );
			if ( pose.pad[1].front.w == 0.f )
				assert( std::abs( soft ) < .09f );
		}
		if ( t > .285f && t < .34f )
			sawStop |= contacts == 4;
		previous = pose;
	}
	assert( sawAir && sawStop && largestX > 640.f && rolled && anchored && settled );
	const auto before = a.digest();
	a.step( 0, .75f, .7f, true );
	assert( before == a.digest() );
	const auto bad = []( auto operation ) {
		try {
			operation();
			assert( false );
		} catch ( const std::invalid_argument& ) {
		}
	};
	for ( float value :
		  { -.01f, 1.01f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() } ) {
		bad( [&] { galleryJoints( {}, value ); } );
		bad( [&] { a.step( value, .5f, .5f, false ); } );
		bad( [&] { a.step( .001f, value, .5f, false ); } );
		bad( [&] { a.step( .001f, .5f, value, false ); } );
	}
	bad( [&] { a.step( .0084f, .2f, .2f, false ); } );
	assert( a.digest() == before );
}

void geometry( int form, const Mesh& mesh ) {
	if ( form == 0 ) {
		kiln::validate( mesh.vertices, mesh.indices );
		const auto home = kiln::joints( {}, 0 );
		const auto accent = kiln::joints( {}, .65f );
		const auto end = kiln::joints( {}, 1 );
		std::array<float, kiln::charts> travel{};
		for ( const auto& v : mesh.vertices ) {
			const auto p = kilnPoint( v.p.xyz, v.uv, home, false );
			const auto q = kilnPoint( v.p.xyz, v.uv, accent, false );
			const auto n = kilnPoint( v.n.xyz, v.uv, accent, true );
			assert( q.z > -.001f && std::abs( simd_length( n ) - 1.f ) < .00002f );
			assert( simd_distance( p, kilnPoint( v.p.xyz, v.uv, end, false ) ) < .001f );
			auto& reach = travel[int( v.uv.z )];
			reach = std::max( reach, simd_distance( p, q ) );
		}
		for ( float v : travel )
			assert( v > 320 );
		return;
	}
	if ( form == 11 ) {
		// Vertex.uv.w now names the local tissue. This skin has its
		// own thirty links, independent of the rigid actor matrices.
		fallenSpectator( mesh );
		return;
	}
	if ( form == 10 ) {
		court::validateCourt( mesh.vertices.data(), mesh.vertices.size(), mesh.indices.data(),
							  mesh.indices.size() );
		return; // CourtTest exercises all 26 bearing, skin and contact paths.
	}
	if ( !bound( mesh, parts[form], form == 9 ) ) {
		std::fprintf( stderr, "Invalid articulation or draw indices on encounter %d\n", 12 + form );
		for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
			auto group = [&]( size_t j ) { return mesh.vertices.at( mesh.indices[i + j] ).uv.w; };
			if ( group( 0 ) != group( 1 ) || group( 0 ) != group( 2 ) ) {
				std::fprintf( stderr, "Mixed groups on triangle %zu: %.3f %.3f %.3f\n", i / 3, group( 0 ),
							  group( 1 ), group( 2 ) );
				break;
			}
		}
		assert( false );
	}
	const auto cue = playerPose( form, .65f );
	float travel[5]{};
	for ( auto index : mesh.indices ) {
		const auto& v = mesh.vertices[index];
		const int id = int( v.uv.w );
		const M4 m = id ? cue[id - 1] : matrix_identity_float4x4;
		// p.w and n.w carry finish data, never homogeneous coordinates.
		const V3 posed = point( m, v.p.xyz );
		const V3 normal = simd_mul( m, simd_make_float4( v.n.xyz, 0 ) ).xyz;
		if ( !std::isfinite( simd_length( posed ) ) || !std::isfinite( simd_length( normal ) ) ) {
			std::fprintf( stderr, "invalid form %d vertex %u position %.3f %.3f %.3f group %d material %.1f\n",
						  form, unsigned( index ), v.p.x, v.p.y, v.p.z, id, v.p.w );
		}
		assert( std::isfinite( simd_length( posed ) ) );
		assert( std::abs( simd_length( normal ) - 1 ) < .00002f );
		if ( id )
			assert( posed.z > 0 );
		travel[id] = std::max( travel[id], simd_distance( posed, v.p.xyz ) );
	}
	assert( travel[0] == 0 );
	for ( int n = 1; n <= parts[form]; ++n )
		assert( travel[n] > 1 );

	if ( form == 2 ) {
		assert( contains( mesh, 1, playerPose( form, .4f )[0], V3{ 42.5f, 46.5f, 123.5f } ) );
		assert( contains( mesh, 1, cue[0], V3{ 42.5f, 46.5f, 113.5f } ) );
		assert( contains( mesh, 0, matrix_identity_float4x4, V3{ 42.5f, 46.5f, 65.5f } ) );
	}
	if ( form == 3 )
		for ( int j = 0; j < 2; ++j )
			for ( float x : { -3.f, 7.f } )
				for ( float dz : { -11.f, 11.f } )
					assert( contains( mesh, j + 1, cue[j],
									  V3{ x, j ? 124.f : -124.f, ( j ? 275.f : 217.f ) + dz } ) );
	if ( form == 6 )
		for ( int j = -1; j <= 1; ++j )
			for ( float dy : { -4.5f, 4.5f } )
				assert( contains( mesh, j + 2, cue[j + 1], V3{ 22, 11.f * j + dy, 106 } ) );
	if ( form == 7 ) {
		const V3 h = hook( 1 );
		assert( std::abs( point( cue[0], h ).z - 249.4024f ) < tolerance );
		assert( simd_distance( point( cue[0], h ), point( matrix_identity_float4x4, h ) ) > 13 );
		for ( int j = 0; j < 2; ++j ) {
			V3 chain = hook( j ? 1 : -1 ) - V3{ 0, 0, 6 };
			assert( contains( mesh, j + 2, cue[j + 1], point( cue[j + 1], chain ) ) );
		}
	}
	if ( form == 8 )
		for ( int j = -5; j <= 5; ++j ) {
			int n = std::abs( j ) % 4;
			assert( contains( mesh, n + 1, cue[n], V3{ -9, 11.6f * j, 131.f - 3.f * n } ) );
		}
}

void missingParts( Mesh& mesh ) {
	auto index = mesh.indices.front();
	auto& uv = mesh.vertices[index].uv;
	const float saved = uv.w;
	for ( float bad : { 1.f, .5f, 3.f, std::numeric_limits<float>::quiet_NaN() } ) {
		uv.w = bad;
		assert( !bound( mesh, 2 ) );
	}
	uv.w = saved;
	for ( auto& v : mesh.vertices )
		if ( v.uv.w == 1 )
			v.uv.w = 0;
	assert( !bound( mesh, 2 ) );
}
} // namespace

int main() {
	for ( int form = 0; form < int( std::size( parts ) ); ++form ) {
		Mesh mesh;
		makePlayer( form, mesh );
		using enum TissueSite;
		switch ( form ) {
			case 2:
				tissue_test::check( mesh, 14, { Tendon } );
				break;
			case 3:
				tissue_test::check( mesh, 15, { Tendon, Bone } );
				break;
			case 4:
				tissue_test::check( mesh, 16, { Muscle } );
				break;
			case 5:
				tissue_test::check( mesh, 17, { Tendon, Bone } );
				break;
			case 6:
				tissue_test::check( mesh, 18, { Muscle, Tendon, Protected } );
				break;
			case 7:
				tissue_test::check( mesh, 19, { Tendon } );
				break;
			case 8:
				tissue_test::check( mesh, 20, { Tendon, Vessel, Bone } );
				break;
		}
		cycle( form );
		if ( form == 7 || form == 9 )
			cycle( form, true );
		geometry( form, mesh );
		if ( form == 3 )
			missingParts( mesh );
	}
	for ( int form : { -1, 12 } )
		try {
			playerPose( form, .5f );
			assert( false );
		} catch ( const std::out_of_range& ) {
		}
	for ( float phase :
		  { -.001f, 1.001f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() } )
		try {
			playerPose( 0, phase );
			assert( false );
		} catch ( const std::invalid_argument& ) {
		}
}
