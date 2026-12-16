// The real held prop passes in front of both eyes twice in the listening
// performance. Check the two authored near points, convergence, both
// interruptions and the absence of pose writes on the simulation.
#include "Rig.hpp"
#include "SkeletonBind.hpp"
#include "Nell.hpp"
#include "City.hpp"
#include "Cast.hpp"
#include <memory>
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <stdexcept>
namespace {
using namespace orra;
V3 point( M4 m, V3 p ) {
	return simd_mul( m, simd_make_float4( p, 1.f ) ).xyz;
}

constexpr float rad = float( M_PI / 180 );
constexpr float deg = 1.f / rad;
V2 angles( V3 d ) {
	return { atan2f( d.y, d.x ) * deg, atan2f( d.z, simd_length( d.xy ) ) * deg };
}
void require( bool ok, const char* message, int tick ) {
	if ( !ok )
		throw std::runtime_error( std::string( message ) + " at tick " + std::to_string( tick ) );
}
void wrist( const Rig& r, const M4& last, int t, bool interrupted ) {
	const auto& bind = skeleton::side( 1 );
	const auto& forearm = r.bones[7];
	const auto& hand = r.bones[8];
	const auto elbow = point( forearm, bind.elbow );
	const auto centre = point( hand, bind.wrist );
	const auto direction = simd_mul( hand, simd_make_float4( bind.wrist - bind.elbow, 0.f ) ).xyz;
	const auto bend = deg * std::atan2( simd_length( simd_cross( centre - elbow, direction ) ),
										simd_dot( centre - elbow, direction ) );
	const auto a = simd_quaternion( last ).vector, b = simd_quaternion( hand ).vector;
	const auto change = 2.f * deg * std::acos( std::min( 1.f, std::abs( simd_dot( a, b ) ) ) );
	require( simd_distance( centre, point( forearm, bind.wrist ) ) < .01f, "Split inspection wrist", t );
	require( bend < 40.f, "Overextended inspection wrist", t );
	require( change < ( interrupted ? 8.f : 3.f ), "Snapped inspection wrist", t );
}
void interrupter( const Rig& snapshot, const City& city, const Cast& cast, int start, bool alert ) {
	Rig r = snapshot, duplicate = snapshot;
	float peak = 0, after = 0, turn = 0, peakSpeed = 0;
	for ( int k = 0; k < 292; k++ ) {
		Perception cue{};
		V2 wish{};
		if ( k < 64 ) {
			if ( alert ) {
				cue.target = 21;
				cue.markCm = { 310, -88, 160 };
				cue.fixed = true;
				cue.interest = 1;
			} else
				wish = { .84f, .16f };
		}
		const auto last = r.bones[8];
		V3 prev = r.eyes.axis[0].xyz;
		r.stepTick( wish, false, city, cast, false, false, cue );
		wrist( r, last, start + k, true );
		duplicate.stepTick( wish, false, city, cast, false, false, cue );
		if ( k % 2 == 0 )
			duplicate.pose( float( ( start + k ) % 960 ) / 120.f );
		require( r.digest() == duplicate.digest(), "recording divergence", start + k );
		float angular = atan2f( simd_length( simd_cross( prev, r.eyes.axis[0].xyz ) ),
								simd_dot( prev, r.eyes.axis[0].xyz ) ) *
						deg;
		require( std::isfinite( angular ) && angular < 10.f, "unbounded eye jump", start + k );
		turn = std::max( turn, angular );
		peak = std::max( peak, float( r.face.gate.w ) );
		peakSpeed = std::max( peakSpeed, float( r.speed ) );
		after = r.face.gate.w;
	}
	if ( alert )
		require( peak > .93f && after < .01f, "attention not released", start + 292 );
	else
		require( peakSpeed > 10.f && r.speed < .5f, "movement not released", start + 292 );
	printf( "interruption tick %d %s peak change %.3f deg/tick, orient %.4f to %.4f, speed %.2f to %.2f. Draw "
			"replay same at every tick.\n",
			start, alert ? "alert" : "walk", turn, peak, after, peakSpeed, r.speed );
}
} // namespace
int main() {
	using namespace orra;
	try {
		Nell n;
		n.load();
		auto e = std::make_shared<EyeStudy>();
		e->baseline = n.prepareEyes( e.get() );
		if ( !n.stride || n.samples.size() != 192 * n.stride )
			throw std::runtime_error( "mismatched NP01 packing" );
		Rig r;
		r.attachEyes( e );
		City city;
		city.stream( V3{} );
		Cast cast;
		float low = 1e4f, high = -1e4f, maxH = 0, maxV = 0, maxTurn = 0;
        V3 down{};
        V2 previousLook[2]{};
        float worstAim = 0.f;
        int checks = 0;
		for ( int t = 1; t <= 4190; ++t ) {
			const auto last = r.bones[8];
			V3 prev = r.eyes.axis[0].xyz;
			r.stepTick( V2{}, false, city, cast );
			V3 a = r.eyes.axis[0].xyz, b = r.eyes.axis[1].xyz;
			auto first = angles( a ), second = angles( b );
			// The brush changes head motion, so local globe angles alone
            // cannot say whether either eye stayed on the intended point.
            // Acquire once at 0.401 s into Brush, then hold a fixed target
            // in the Yard while the skull moves over the shoulders.
            constexpr V3 middle{ 6.15764f, 0.f, 154.921f };
            if ( t == 877 ) {
                const float az = -6.f*rad, el = -25.f*rad;
                auto from = point( r.bones[2], middle );
                down = city.camera( from, from + 186.f * V3{cosf(el)*cosf(az),cosf(el)*sinf(az),sinf(el)}, 0.f );
                require( simd_distance(from,down) > 60.f, "Lost first brush fixation", t );
            }
            for (int eye=0;eye<2;++eye) {
                const auto now = eye ? second : first;
                if ( t>=918 && t<=972 ) {
                    // Invert each eye's free pursuit response over the two
                    // measured samples. Both rays must converge on the cue.
                    V2 ray;
                    for(int k=0;k<2;++k) {
                        const double tau = (22.+1.7*eye+8.*k)*.001;
                        const double decay = exp(-1./(120.*tau));
                        ray[k] = (now[k] - decay * previousLook[eye][k])/(1.-decay);
                    }
                    const float h = rad*ray.x, v = rad*ray.y;
                    const auto view = simd_mul(r.bones[2],V4{cosf(h)*cosf(v),sinf(h)*cosf(v),sinf(v),0.f}).xyz;
                    const auto socket = point(r.bones[2],middle + (eye?-1.f:1.f)*V3{0,3.04519f,-.015f});
                    const auto direction = simd_normalize(down-socket);
                    const float error = deg*std::atan2(simd_length(simd_cross(direction,view)),simd_dot(direction,view));
                    worstAim = std::max(worstAim,error);
                    printf( "down %d %d %.6f %.6f %.6f\n", t,eye,error,now.x,now.y );
                    ++checks;
                }
                previousLook[eye] = now;
            }
            if ( t==972 ) {
                printf("Brush binocular pursuit %d samples, maximum %.6f degrees\n",checks,worstAim);
                require(checks==110 && worstAim < .01f,"first point lost during brush",t);
            }
            if ( t == 1442 ) {
                auto expected = V2{ 21.66f, -11.58f };
				require( simd_distance( first, expected ) < .01f, "first gaze altered", t );
				printf( "preserved %d eyeA %.4f %.4f eyeB %.4f %.4f\n", t, first.x, first.y, second.x,
						second.y );
			}
			int phase = t - ( t < 3000 ? 1328 : 3884 );
			if ( phase > 0 && phase <= 540 )
				wrist( r, last, t, false );
			if ( phase == 149 ) {
				low = 1e4f;
				high = -1e4f;
				maxH = maxV = maxTurn = 0;
			}
			if ( phase >= 149 && phase <= 281 ) {
				auto verg = second.x - first.x;
				low = std::min( low, verg );
				high = std::max( high, verg );
				require( std::isfinite( verg ) && verg > 1.8f && verg < 8.f, "lost near convergence", t );
				maxH = std::max( { maxH, float( std::abs( first.x ) ), float( std::abs( second.x ) ) } );
				maxV = std::max( { maxV, float( std::abs( first.y ) ), float( std::abs( second.y ) ) } );
				require( maxH < 22.7f && maxV < 18.f, "sustained stop", t );
				maxTurn = std::max( maxTurn,
									atan2f( simd_length( simd_cross( prev, a ) ), simd_dot( prev, a ) ) * deg );
			}
			if ( phase == 281 ) {
				V3 marker = t < 3000 ? V3{ 31.6137f, 23.4200f, 77.2600f } : V3{ 46.8762f, 23.7291f, 74.9290f };
				V3 target = point( simd_inverse( r.bones[2] ), point( r.bones[8], marker ) );
				float peak = 0.f;
				for ( int i = 0; i < 2; ++i ) {
					V3 d = target - V3{ 6.15764f, i ? -3.04519f : 3.04519f, 154.921f + ( i ? .015f : -.015f ) };
					V3 ax = r.eyes.axis[i].xyz;
					peak =
						std::max( peak, deg * atan2f( simd_length( simd_cross( d, ax ) ), simd_dot( d, ax ) ) );
				}
				require( peak < .05f, "missed visible detail", t );
				printf( "held through %d separation %.4f..%.4f peak h %.4f v %.4f change %.4f deg/tick "
						"terminal err %.4f\n",
						t, low, high, maxH, maxV, maxTurn, peak );
			}
			if ( phase == 300 ) {
				require( first.y > 2.f && second.y > 2.f && second.x - first.x < 3.f,
						 "failed to transfer attention", t );
				printf( "release %d h %.4f/%.4f v %.4f/%.4f\n", t, first.x, second.x, first.y, second.y );
			}
			if ( t == 1500 || t == 1580 || t == 4150 )
				interrupter( r, city, cast, t, t != 1500 );
		}
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "%s\n", e.what() );
		return 1;
	}
}
