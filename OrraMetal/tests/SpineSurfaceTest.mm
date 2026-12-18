// Match stations in the original centre-back wool panel before skinning.
// Read the same sites on the submitted surface after all deformation.
// Hip-to-collar inclination alone cannot detect a rigidly tilted torso.
#define FVector CarbonFormattingVector
#include "tests/SurfaceProbe.hpp"
#undef FVector
#include "Game/Runtime/Observe.hpp"
#include "Game/Characters/Nell/AxialSurface.h"
#include <optional>
#include <vector>
#include <string_view>
#include "Game/Characters/Nell/PlayerRoute.hpp"
#include "Game/City/Tape.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Characters/Nell/Groom.hpp"
#include <array>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <limits>
#include <stdexcept>
using namespace orra;
namespace {
void require( bool pass, const char* reason ) {
	if ( !pass )
		throw std::runtime_error( reason );
}
constexpr int stations = 5;
using Picks = std::array<unsigned, stations>;
struct Meridian {
	Picks picks[2];
	DressPin pins[2][stations];
	explicit Meridian( const Nell& nell ) {
		constexpr float z[stations] = { 104.4f, 114.f, 119.f, 124.8f, 136.5f };
		const auto& v = nell.mesh.vertices;
		for ( int side = 0; side < 2; ++side ) {
			float best[stations]{};
			std::fill_n( best, stations, 1.f );
			for ( unsigned i = 0; i < v.size(); ++i ) {
				if ( v[i].uv.w != 3.f || v[i].p.w != 2.f )
					continue;
				const auto p = v[i].p;
				if ( ( side ? p.x : -p.x ) < 3.f || std::abs( p.y ) > 1.f )
					continue;
				for ( int j = 0; j < stations; ++j ) {
					const float distance = simd_length( p.yz - V2{ 0, z[j] } );
					if ( distance < best[j] ) {
						picks[side][j] = i;
						best[j] = distance;
					}
				}
			}
			for ( int j = 0; j < stations; ++j ) {
				require( best[j] < .8f, "Missing original wool meridian" );
				const auto site = picks[side][j];
				const auto& attachments = nell.dress->pins;
				const auto stop =
					std::lower_bound( attachments.begin(), attachments.end(), site,
									  []( const auto& pin, unsigned idx ) { return pin.site < idx; } );
				require( stop != attachments.end() && stop->site == site, "Missing original wool attachment" );
				pins[side][j] = *stop;
			}
		}
	}
};
// The cloth and ornament solvers use actor-space axes. In a fully
// dynamic pose the Metal skin has to land on those same coordinates.
struct SurfaceCheck {
	float differenceCm = 0, normalError = 0, bareErrorCm = 0;
	unsigned checked = 0;
	void read( const Meridian& m, const SurfaceProbe& gpu, const SurfaceProbe::Sample* pts, bool prior ) {
		const auto& pose = prior ? gpu.view.prev : gpu.view.now;
		const auto& cervical = prior ? gpu.neck.prev : gpu.neck.now;
		// Check the independent carrier and the actual sampled displacement
		// against the same point that cutCloth submits. The collar and
		// the belt are different rows on that panel.
		std::vector<V4> field;
		field.reserve( gpu.cloth.data.size() );
		for ( const auto& pair : gpu.cloth.data )
			field.push_back( prior ? pair.prior : pair.now );
		for ( const auto& side : m.pins )
			for ( const auto& pin : side ) {
				const auto i = pin.site;
				if ( !prior ) {
					const auto error = std::abs( 1.f - simd_length( pts[i].normal.xyz ) );
					require( std::isfinite( error ), "Invalid coat normal" );
					normalError = std::max( normalError, error );
				}
				if ( cervical.weights.x > 0.f )
					continue;
				const auto p = gpu.hero.mesh.vertices[i].p.xyz;
				const auto local = AxialSurface::local( p, pose.muscle, pose.frame.z );
				const auto frame = AxialSurface::frame( pose.bones, p );
				const auto drawn = ( prior ? pts[i].prior : pts[i].pos ).xyz;
				const auto base = simd_mul( frame, simd_make_float4( local, 1.f ) ).xyz;
				const auto delta = simd_distance( drawn, base + pin.read( field ).xyz );
				bareErrorCm = std::max( bareErrorCm, simd_distance( drawn, base ) );
				require( std::isfinite( delta ), "Invalid dynamic carrier" );
				differenceCm = std::max( differenceCm, delta );
				++checked;
			}
	}
};
struct Outline {
	V3 q[2][stations];
	float lower = 0, middle = 0, upper = 0, depth = 0, front = 0, minSpan = 1000, face = 0, chest = 0;
	static float pitch( V3 p ) { return 57.29578f * std::atan2( p.x, p.z ); }
	static float bowed( const V3 ( &p )[stations] ) {
		const auto v = p[4].xz - p[0].xz;
		return simd_dot( p[2].xz - p[0].xz, simd_normalize( V2{ -v.y, v.x } ) );
	}
	Outline( const Meridian& cut, const SurfaceProbe::Sample* pts, bool prior, const Pose& pose ) {
		for ( int s = 0; s < 2; s++ )
			for ( int j = 0; j < stations; j++ ) {
				const auto& point = pts[cut.picks[s][j]];
				const V3 p = ( prior ? point.prior : point.pos ).xyz;
				require( std::isfinite( simd_length( p ) ), "Non-finite submitted panel" );
				q[s][j] = p;
				if ( j )
					minSpan = std::min( minSpan, simd_distance( q[s][j - 1], p ) );
			}
		auto& b = q[0];
		lower = pitch( b[1] - b[0] );
		middle = pitch( b[3] - b[1] );
		upper = pitch( b[4] - b[3] );
		depth = bowed( b );
		front = bowed( q[1] );
		const V3 focus = pose.bones[2].columns[0].xyz;
		face = 57.29578f * std::atan2( focus.z, simd_length( focus.xy ) );
		chest = pitch( pose.bones[1].columns[2].xyz );
	}
	void trace( const char* label, int tick ) const {
		std::printf( "%s %d lower %.4f middle %.4f shoulder %.4f middleBackCm %.5f front %.5f span %.5f gaze "
					 "%.3f sternum %.3f\n",
					 label, tick, lower, middle, upper, depth, front, minSpan, face, chest );
	}
	bool curved() const { return middle > lower && upper > middle && depth > 0.f && face > 0.f; }
	float maxDelta( const Outline& other ) const {
		float shift = 0;
		for ( int i = 0; i < 2; i++ )
			for ( int j = 0; j < stations; j++ )
				shift = std::max( shift, simd_distance( q[i][j], other.q[i][j] ) );
		return shift;
	}
};
struct Camera {
	float yaw = 0, pitch = .128f, zoom = 1.f;
	bool portrait = false;
	void answer() { throw std::runtime_error( "Unexpected answer" ); }
	void setPortrait( bool ) { throw std::runtime_error( "Unexpected portrait" ); }
	void reviewMark( uint16_t ) { throw std::runtime_error( "Unexpected review mark" ); }
};
void examine( bool strict ) {
	SurfaceProbe gpu;
	Meridian cut( gpu.hero );
	SurfaceCheck surface;
	City city;
	city.stream( V3{} );
	Cast cast;
	cast.load();
	Procession game;
	game.load();
	Rig rig;
	rig.attachEyes( gpu.study );
	rig.attachDress( gpu.hero.dress );
	rig.attachSettings( gpu.hero.settings );
	{
		Groom groom;
		groom.load( gpu.hero.mesh );
		rig.attachStrands( groom.study );
	}
	gpu.attachContact( rig );
	game.review( -1 );
	game.step( 0, rig.position );
	cast.step( 0, rig.position, city );
	game.RegisterContact( cast );
	gpu.update( rig, 0, true );
	Camera camera;
	PlayerRoute route( "crouch" );
	Controls input;
	route.enqueue( input );
	constexpr int times[] = { 0,   52,	54,	 60,  66,  74,	85,	 96,  104, 115, 132, 161,
							  162, 197, 203, 237, 282, 315, 328, 350, 390, 419, 438, 511,
							  553, 565, 582, 605, 641, 653, 662, 671, 695, 718, 776, 959 };
	int inspected = 0, curved = 0, held = 0;
	float omission = 0, step = 0;
	std::optional<Outline> last;
	for ( int n = 0; n < route.frames() * 2; ++n ) {
		require( input.due( ( n + 1 ) / 120., n ) == uint64_t( n + 1 ), "Control time" );
		auto key = input.consume( n, camera );
		auto wish = worldWish( 0.f, key.forward, key.side );
		if ( simd_length_squared( wish ) > 1.f )
			wish = simd_normalize( wish );
		const auto sight = perceive( rig, city, cast, game );
		rig.stepTick( wish, key.sprint, city, cast, key.jump, key.dash, sight, key.parry, key.intent );
		game.step( SimulationTick, rig.position, receiver( rig, rig.parryTarget() ) );
		cast.step( SimulationTick, rig.position, city );
		game.RegisterContact( cast );
		gpu.update( rig, n + 1, false );
		if ( !std::binary_search( std::begin( times ), std::end( times ), n ) )
			continue;
		auto stamp = rig.digest();
		auto pts = gpu.read();
		Outline prior( cut, pts, true, gpu.view.prev ), now( cut, pts, false, gpu.view.now );
		surface.read( cut, gpu, pts, false );
		surface.read( cut, gpu, pts, true );
		now.trace( "wool", n );
		step = std::max( step, now.maxDelta( prior ) );
		if ( n == 161 )
			last = now;
		if ( n >= 132 && n < 202 ) {
			++held;
			curved += now.curved();
		}
		if ( n == 162 ) {
			require( last && last->maxDelta( prior ) < .001f, "Wrong previous submitted panel" );
			auto save = gpu.view.now;
			auto& b = gpu.view.now.bones;
			// Rigid counterexample on the test buffer only. The neck and sternum
			// still oppose one another, but both independent back frames are gone.
			b[16] = b[17] = b[1];
			b[0] = b[1];
			pts = gpu.read();
			Outline without( cut, pts, false, gpu.view.now ), untouched( cut, pts, true, gpu.view.prev );
			without.trace( "rigid", n );
			omission = without.maxDelta( now );
			require( untouched.maxDelta( prior ) < .001f && omission > .1f && !without.curved(),
					 "Lost sensitivity to rigid substitute" );
			gpu.view.now = save;
		}
		++inspected;
		require( stamp == rig.digest(), "Reading a panel changed the character" );
	}
	std::printf( "Back observations %d held %d of %d negative shift %.5f cm largest sampled interval %.5f cm\n",
				 inspected, curved, held, omission, step );
	std::printf( "Axial check %u points max position error %.8f cm, unit normal error %.7f\n", surface.checked,
				 surface.differenceCm, surface.normalError );
	std::printf( "Omitting the coat field gives %.6f cm error\n", surface.bareErrorCm );
	require( surface.bareErrorCm > .001f, "Coat field omission undetected" );
	require( surface.checked > 0 && surface.differenceCm < .001f && surface.normalError < .001f,
			 "Surface diverges from fitted carrier" );
	require( inspected == int( std::size( times ) ) && omission > 0, "Incomplete back trace" );
	if ( strict )
		require( held > 0 && held == curved, "Chest inclined with no progressive round across wool" );
}
} // namespace
int main( int argc, char** argv ) {
	@autoreleasepool {
		try {
			bool trace = argc == 2 && std::string_view( argv[1] ) == "--trace";
			require( trace || argc == 1, "Usage: SpineSurfaceTest [--trace]" );
			examine( !trace );
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "%s\n", ex.what() );
			return 1;
		}
	}
	return 0;
}
