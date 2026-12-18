// AC61 lifted the broad cut flange of the NC01 neck through NY01.
// Exercise live idle, fast turns, weight transfer and real hits. Sample
// submitted triangles after both Metal kernels, including the prior pose.
#include "tests/SurfaceProbe.hpp"
#include "Game/Characters/Nell/Ornament.hpp"
#include "Game/Runtime/Observe.hpp"
#include "Game/Combat/ParryRoute.hpp"
#include "tests/SleeveFit.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>
namespace {
using namespace orra;
void require( bool ok, const char* what, int tick = -1 ) {
	if ( !ok )
		throw std::runtime_error( std::string( what ) + " at tick " + std::to_string( tick ) );
}
using Triangle = std::array<unsigned, 3>;
struct Visibility {
	// Square samples every .08 cm in the local frame of the chest.
	static constexpr int w = 352, h = 226;
	static constexpr float px = 12.5f;
	std::vector<float> depth = std::vector<float>( w * h );
	std::vector<V3> projection;
	std::vector<unsigned> upper;
	std::vector<Triangle> cloth, skin;
	explicit Visibility( const Mesh& m ) : projection( m.vertices.size() ) {
		for ( unsigned i = 0; i < m.vertices.size(); ++i ) {
			const auto& v = m.vertices[i];
			if ( ( v.uv.w == 3 && v.p.z > 127.f ) || v.uv.w < 0 )
				upper.push_back( i );
		}
		for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
			Triangle tri = { m.indices[i], m.indices[i + 1], m.indices[i + 2] };
			auto v = [&]( int k ) -> const Vertex& { return m.vertices[tri[k]]; };
			if ( v( 0 ).uv.w == 3 &&
				 std::min( { float( v( 0 ).p.z ), float( v( 1 ).p.z ), float( v( 2 ).p.z ) } ) > 127 )
				cloth.push_back( tri );
			if ( v( 0 ).uv.w < 0 && v( 1 ).uv.w < 0 && v( 2 ).uv.w < 0 &&
				 std::min( { float( v( 0 ).p.z ), float( v( 1 ).p.z ), float( v( 2 ).p.z ) } ) < 141.55f )
				skin.push_back( tri );
		}
		require( cloth.size() > 16000 && skin.size() > 10000, "Missing neck or cloth triangles" );
	}
	template <bool outer> unsigned draw( const Mesh& m, const Triangle& tri ) {
		V3 a = projection[tri[0]], b = projection[tri[1]], c = projection[tri[2]];
		int l = std::max( 0, int( std::ceil( std::min( { a.x, b.x, c.x } ) ) ) );
		int r = std::min( w - 1, int( std::floor( std::max( { a.x, b.x, c.x } ) ) ) );
		if ( r < l )
			return 0;
		int low = std::max( 0, int( std::ceil( std::min( { a.y, b.y, c.y } ) ) ) );
		int high = std::min( h - 1, int( std::floor( std::max( { a.y, b.y, c.y } ) ) ) );
		if ( high < low )
			return 0;
		V3 d = b - a, e = c - a;
		float determinant = d.x * e.y - d.y * e.x;
		if ( std::abs( determinant ) < 1.e-8f )
			return 0;
		unsigned n = 0;
		for ( int y = low; y <= high; ++y )
			for ( int x = l; x <= r; ++x ) {
				float u = ( ( x - a.x ) * e.y - ( y - a.y ) * e.x ) / determinant;
				float v = ( ( y - a.y ) * d.x - ( x - a.x ) * d.y ) / determinant;
				if ( u < 0 || v < 0 || u + v > 1.f )
					continue;
				auto& last = depth[y * w + x];
				float z = a.z + u * d.z + v * e.z;
				if constexpr ( outer )
					last = std::max( last, z );
				else {
					auto tag = [&]( int k ) { return float( m.vertices[tri[k]].p.z ); };
					float bind = tag( 0 ) * ( 1.f - u - v ) + tag( 1 ) * u + tag( 2 ) * v;
					if ( bind < 141.3f && z > last + .003f )
						++n;
				}
			}
		return n;
	}
	float visible( const Mesh& m, const SurfaceProbe::Sample* sites, const M4& frame ) {
		unsigned worst = 0;
		V3 origin = simd_mul( frame, V4{ -1.7f, 0, 142, 1 } ).xyz;
		// Front, three quarters, sides and back. A high oblique view
		// inspects the underside and the flange on the far shoulder.
		for ( int d = 0; d < 8; ++d ) {
			float angle = d * float( M_PI / 4 );
			float elevation = d & 1 ? .34f : .09f;
			auto turn = [&]( V4 p ) { return simd_mul( frame, p ).xyz; };
			V3 right = turn( V4{ -sinf( angle ), cosf( angle ), 0, 0 } );
			V3 toward = turn( V4{ cosf( angle ) * cosf( elevation ), sinf( angle ) * cosf( elevation ),
								  sinf( elevation ), 0 } );
			auto up = simd_cross( toward, right );
			for ( auto i : upper ) {
				V3 p = sites[i].pos.xyz - origin;
				projection[i] = V3{ w * .5f + px * simd_dot( p, right ), h * .5f + px * simd_dot( p, up ),
									simd_dot( p, toward ) };
			}
			std::fill( depth.begin(), depth.end(), -1.e6f );
			for ( auto& tri : cloth )
				draw<true>( m, tri );
			unsigned free = 0;
			for ( auto& tri : skin )
				free += draw<false>( m, tri );
			worst = std::max( worst, free );
		}
		// Multiple exposed triangles can overlap. Report an upper bound.
		return float( worst ) / ( px * px );
	}
};
// Closest point on a triangle, with explicit degenerate-edge handling.
// This also sees a contact in the middle of an unsampled lace face.
float distanceSquared( V3 p, V3 a, V3 b, V3 c ) {
	auto ab = b - a, ac = c - a, ap = p - a;
	auto n = simd_cross( ab, ac );
	float area = simd_length_squared( n );
	if ( area > 1.e-13f ) {
		float u = simd_dot( simd_cross( ap, ac ), n ), v = simd_dot( simd_cross( ab, ap ), n );
		if ( u >= 0 && v >= 0 && u + v <= area ) {
			float height = simd_dot( ap, n );
			return height * height / area;
		}
	}
	auto edge = [&]( V3 x, V3 y ) {
		V3 d = y - x;
		float k = std::clamp( simd_dot( p - x, d ) / std::max( 1.e-13f, simd_length_squared( d ) ), 0.f, 1.f );
		return simd_length_squared( p - ( x + d * k ) );
	};
	return std::min( { edge( a, b ), edge( b, c ), edge( c, a ) } );
}
#include "tests/OrnamentMonitor.inl"
struct Inspect {
	OrnamentMonitor fine;
	SurfaceProbe probe{ [this]( const Mesh& m ) { return fine.mount( m ); } };
	Visibility cover{ fine.dressed };
	std::vector<unsigned> readback, ear;
	std::vector<V3> past;
	float worst = 0, fault = 0, history = 0, solid = 0, rigid = 0, excursion = 0, pivotGap = 1.e4f,
		  stoneGap = 1.e4f;
	float collarMiss = 0, fastest = 0, minLength = 999, maxLength = 0;
	unsigned snaps = 0, normalRows = 0;
	explicit Inspect() {
		const auto& mesh = fine.dressed;
		for ( unsigned i = 0; i < mesh.vertices.size(); ++i ) {
			auto& v = mesh.vertices[i];
			bool jewellery = v.uv.w == 4 && v.p.z < 151.1f && ( v.p.w == 7 || v.p.w == 8 );
			if ( jewellery )
				ear.push_back( i );
			if ( v.uv.w < 0 || jewellery || ( v.uv.w == 3 && v.p.z > 136.f ) )
				readback.push_back( i );
		}
		require( ear.size() > 400 && readback.size() > 20000, "Missing necklaces or metal" );
		past.resize( readback.size() );
	}
	void take( const Rig& r, unsigned t, bool cut, bool negative ) {
		probe.update( r, t, cut );
		const auto* sites = probe.read();
		fine.take( probe, sites, t, cut );
		const auto& mesh = fine.dressed;
		auto news = cover.visible( mesh, sites, r.bones[1] );
		worst = std::max( worst, news );
		++snaps;
		for ( unsigned j = 0; j < readback.size(); ++j ) {
			auto id = readback[j];
			auto p = sites[id].pos.xyz, n = sites[id].normal.xyz;
			require( std::isfinite( simd_length_squared( p ) + simd_length_squared( n ) ),
					 "Invalid submitted site", t );
			float mismatch = simd_distance( sites[id].prior.xyz, cut ? p : past[j] );
			history = std::max( history, mismatch );
			past[j] = p;
			minLength = std::min( minLength, simd_length( n ) );
			maxLength = std::max( maxLength, simd_length( n ) );
			if ( mesh.vertices[id].uv.w < 0 && sites[id].normal.w > 0 )
				++normalRows;
		}
		float clearance = 1.e4f, extent = 0;
		for ( auto id : ear ) {
			const auto& v = mesh.vertices[id];
			float side = v.p.y > 0 ? 1.f : -1.f;
			auto& c = r.neckline;
			V3 p = v.p.xyz, pin = { .6f, 7.1f * side, 149.1f };
			bool moving = v.uv.z == -2.f;
			if ( moving )
				p = pin + simd_act( simd_quaternion( c.swing[side > 0] ), p - pin );
			V3 expected = simd_mul( r.bones[2], simd_make_float4( p, 1.f ) ).xyz;
			rigid = std::max( rigid, simd_distance( sites[id].pos.xyz, expected ) );
			if ( moving ) {
				excursion = std::max( excursion, simd_distance( p, v.p.xyz ) );
				if ( v.p.w == 8 )
					extent = std::max( extent, simd_distance( expected, c.stone[side > 0].xyz ) );
			}
		}
		float omit = 0;
		auto nearest = [&]( const SurfaceProbe::Sample* gpu ) {
			float gap = 1.e4f;
			for ( const auto& tri : cover.cloth ) {
				auto a = gpu[tri[0]].pos.xyz;
				auto b = gpu[tri[1]].pos.xyz;
				auto c = gpu[tri[2]].pos.xyz;
				for ( auto& centre : r.neckline.stone )
					if ( simd_length_squared( a - centre.xyz ) < 25.f )
						gap = std::min( gap, distanceSquared( centre.xyz, a, b, c ) );
			}
			return std::sqrt( gap ) - extent;
		};
		clearance = nearest( sites );
		stoneGap = std::min( stoneGap, clearance );
		if ( negative ) {
			auto copy = probe.neck.now.collar;
			probe.neck.now.collar.root = r.bones[2];
			probe.neck.now.collar.bend = r.bones[2];
			for ( auto& s : probe.neck.now.collar.stone )
				s = V4{ 0, 0, 999, 1 };
			auto defect = probe.read();
			omit = cover.visible( mesh, defect, r.bones[1] );
			fault = std::max( fault, omit );
			collarMiss = std::max( collarMiss, clearance - nearest( defect ) );
			probe.neck.now.collar = copy;
		}
		std::printf( "Tick %u open %.4f omitted %.4f cm², gem envelope %.4f gap %.4f cm, history %.6f cm\n", t,
					 news, omit, extent, clearance, history );
	}
	void route( City& street, Cast& cast, Procession& game, int run ) {
		constexpr float dt = 1.f / 120.f;
		Rig r;
		r.attachEyes( probe.study );
		r.attachDress( probe.hero.dress );
		r.attachSettings( probe.hero.settings );
		probe.attachContact( r );
		game.review( run == 0 ? -1 : 21 );
		game.step( 0, r.position );
		cast.step( 0, r.position, street );
		game.RegisterContact( cast );
		bool first = true;
		constexpr unsigned idle[] = { 0,   1,	130, 200, 236, 238, 240, 248, 276,	300,  536, 584,
									  586, 588, 685, 742, 847, 959, 960, 961, 1125, 1430, 1520 };
		constexpr unsigned contact[] = { 0,	  87,  102, 103, 104, 105, 114, 120, 227, 238, 240, 260,
										 445, 551, 555, 556, 566, 578, 580, 582, 601, 628, 667 };
		auto include = []( auto& list, unsigned id ) {
			return std::binary_search( std::begin( list ), std::end( list ), id );
		};
		V4 prior[2]{};
		std::printf( "Route %d (0 watch, 1 pressure, 2 parry)\n", run );
		for ( unsigned t = 0;
			  t <= ( run == 0 ? idle[std::size( idle ) - 1] : contact[std::size( contact ) - 1] ); ++t ) {
			if ( t ) {
				bool parry = run == 2 && include( ParryRoute::taps, t - 1 );
				auto cue = run == 0 ? Perception{} : perceive( r, street, cast, game );
				r.stepTick( V2{}, false, street, cast, false, false, cue, parry );
				game.step( dt, r.position, receiver( r, r.parryTarget() ) );
				cast.step( dt, r.position, street );
				game.RegisterContact( cast );
				for ( int i = 0; i < 2; ++i ) {
					auto q = r.neckline.swing[i];
					fastest = std::max( fastest,
										2.f * acosf( std::min( 1.f, std::abs( simd_dot( prior[i], q ) ) ) ) );
					auto local = simd_act( simd_quaternion( q ), V3{ 0, 0, -1 } );
					require( local.z < -.45f, "Swing passed the mobile stop", t );
					auto pin = V3{ .6f, i ? 7.1f : -7.1f, 149.1f };
					auto root = simd_mul( r.bones[2], simd_make_float4( pin, 1.f ) ).xyz;
					float distance = simd_distance( r.neckline.stone[i].xyz, root );
					pivotGap = std::min( pivotGap, distance );
					solid =
						std::max( solid, std::abs( distance - std::sqrt( .36f * .36f + .01f + 1.4f * 1.4f ) ) );
				}
			}
			for ( int i = 0; i < 2; ++i )
				prior[i] = r.neckline.swing[i];
			if ( run == 0 ? include( idle, t ) : include( contact, t ) ) {
				take( r, t, first,
					  run == 0 ? ( t == 238 || t == 248 || t == 536 || t == 586 || t == 1125 )
							   : ( t == 240 || t == 580 ) );
				first = false;
			}
		}
	}
	void review() {
		City street;
		street.stream( V3{} );
		Cast cast;
		cast.load();
		Procession game;
		game.load();
		for ( int pass = 0; pass < 3; ++pass )
			route( street, cast, game, pass );
		std::printf( "Metal %u paired poses, %zu neck and %zu cloth triangles, %zu readbacks, %zu ear sites, "
					 "%u cervical normals. Unit %.5f..%.5f. Open %.5f cm², omitted %.5f. Gem clearance %.4f, "
					 "omission %.4f, fixed length min %.5f drift %.6f, rigid error %.6f, swing %.4f cm "
					 "and %.3f deg/tick. History %.6f cm.\n",
					 snaps, cover.skin.size(), cover.cloth.size(), readback.size(), ear.size(), normalRows,
					 minLength, maxLength, worst, fault, stoneGap, collarMiss, pivotGap, solid, rigid,
					 excursion, fastest * float( 180. / M_PI ), history );
		std::fflush( stdout );
		require( fault > .12f && worst < .015f, "Cervical omission invisible or a visible neck breach" );
		require( normalRows > 10000 * snaps && minLength > .985f && maxLength < 1.015f, "Lost surface normal" );
		require( history < .0007f && rigid < .0005f && solid < .0004f,
				 "Incorrect current or prior metal position" );
		require( excursion > .13f && fastest < .28f && stoneGap > .01f,
				 "Missing swing, snap or lace intersection" );
		test::SleeveFit( probe.hero ).review( probe, street, cast );
		fine.finish();
	}
};
} // namespace
int main() {
	@autoreleasepool {
		try {
			Inspect check;
			check.review();
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "CollarTest failed %s\n", e.what() );
			return 1;
		}
	}
	return 0;
}
