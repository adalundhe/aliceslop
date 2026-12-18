#include "Game/Physics/Fluid.hpp"
#include "Game/Physics/FluidFilter.h"
#include "Game/Physics/Particles.hpp"
#include "Game/Physics/Rigid.hpp"
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <thread>

namespace {
using namespace orra;
using namespace orra::physics;
constexpr FluidBox pool{ 1, { -450, -450, -200 }, { 450, 450, 0 } };
constexpr float viscosityPaS = .0010016f, tensionNm = .07274f;
constexpr float nanValue = std::numeric_limits<float>::quiet_NaN();
using Words = std::vector<V4>;

void require( bool ok, const char* problem ) {
	if ( !ok )
		throw std::runtime_error( problem );
}
void near( double got, double expected, double tolerance, const char* problem ) {
	if ( !( std::abs( got - expected ) <= tolerance ) ) {
		std::fprintf( stderr, "%s, got %.12g expected %.12g +/- %.3g\n", problem, got, expected, tolerance );
		throw std::runtime_error( problem );
	}
}
FluidWorld setup( const FluidBox& box = pool ) {
	FluidWorld world;
	require( world.setWater( { &box, 1 } ), "setup water" );
	return world;
}
Body sphere( V3 p = {}, float density = 1000.f, float radiusCm = 10.f ) {
	Body b;
	b.id = 80;
	b.shape = { Geometry::Sphere, { radiusCm, radiusCm, radiusCm } };
	b.positionCm = p;
	b.densityKgM3 = density;
	return b;
}
Words image( const FluidWorld& w, V3 offset = {} ) {
	Words words( FluidWorld::maxWords );
	const auto count = w.pack( words, offset );
	require( count >= 1 && count <= words.size(), "packed field out of range" );
	words.resize( count );
	for ( const V4 a : words )
		require( std::isfinite( simd_length_squared( a ) ), "packed non-finite data" );
	return words;
}
void identical( const Words& a, const Words& b, const char* why ) {
	require( a.size() == b.size(), why );
	for ( size_t i = 0; i < a.size(); ++i )
		require( simd_all( a[i] == b[i] ), why );
}
void stillAndInvalid() {
	FluidWorld w;
	require( !w.sample( {} ).valid && image( w ).size() == 1, "water fabricated on a dry map" );
	const std::array<FluidBox, 2> stacked{ pool, FluidBox{ 2, { -100, -100, -1024 }, { 100, 100, -1023.9f } } };
	require( w.setWater( stacked ), "stacked pools" );
	const auto first = w.digest();
	for ( int i = 0; i < 240; ++i )
		w.step( earth );
	require( w.digest() == first && image( w ).size() == 1, "water moved without an input" );
	near( w.sample( { 0, 0, 60 } ).depthCm, -60, 0, "dry point above pool" );
	near( w.sample( { 0, 0, -1024 } ).depthCm, .1, .00005, "collector column selected basin" );
	near( w.sample( { 0, 0, -1010 } ).depthCm, -13.9, .00005, "collector splash column" );
	require( !w.sample( { 0, 0, -1025 } ).valid && !w.sample( { 500, 0, 0 } ).valid &&
				 !w.sample( { nanValue, 0, 0 } ).valid,
			 "sample escaped water domain" );
	Body dry = sphere( V3{ 0, 0, 21 } );
	dry.velocityMps = { 1, 2, 3 };
	dry.angularRadS = { 3, 2, 1 };
	w.apply( dry, earth );
	require( dry.wetness == 0 && simd_all( dry.velocityMps == V3{ 1, 2, 3 } ) &&
				 simd_all( dry.angularRadS == V3{ 3, 2, 1 } ),
			 "dry body changed" );
	auto bad = pool;
	bad.densityKgM3 = nanValue;
	require( !w.setWater( { &bad, 1 } ), "accepted invalid density" );
	bad = pool;
	bad.highCm.x = bad.lowCm.x;
	require( !w.setWater( { &bad, 1 } ), "accepted empty shape" );
	bad = pool;
	bad.id = 0;
	require( !w.setWater( { &bad, 1 } ), "accepted anonymous reach" );
	std::array<FluidBox, 2> duplicates{ pool, pool };
	require( !w.setWater( duplicates ), "duplicate ID accepted" );
	duplicates.back().id = 2;
	require( !w.setWater( duplicates ), "overlapping liquid accepted" );
	std::array<FluidBox, FluidWorld::maxBoxes + 1> overflow{};
	require( !w.setWater( overflow ), "pool overflow accepted" );
	w.disturb( { 0, 0, 80 }, { 0, 0, -1 }, 5 );
	w.disturb( { 0, 0, nanValue }, { 0, 0, -1 }, 5 );
	w.disturb( {}, { 0, nanValue, -1 }, 5 );
	w.disturb( {}, { 0, 0, -1 }, 0 );
	w.step( V3{ nanValue, 0, 0 } );
	w.shift( { 0, nanValue, 0 } );
	w.drive( 1, V3{ 0, nanValue, 0 }, 5 );
	require( w.digest() == first, "invalid command or dry contact altered water state" );
}

void sections() {
	auto b = sphere();
	const auto half = water::section( b, 0, -200 );
	near( half.fraction, .5, 1.e-6, "sphere half volume" );
	near( half.momentM.z / half.fraction, -.0375, 1.e-6, "sphere centroid" );
	near( water::section( b, 10, -10 ).fraction, 1, 1.e-6, "sphere full volume" );
	near( water::section( b, -10, -11 ).fraction, 0, 1.e-6, "sphere tangent" );
	near( water::section( b, 1, -1 ).fraction, .1495, 1.e-6, "finite bed clip" );
	b.shape = { Geometry::Box, { 46, 10, 6 } };
	near( water::section( b, 1, -2 ).fraction, .25, 1.e-6, "box bed clip" );
	near( water::section( b, 1, -2 ).momentM.z / .25, -.005, 1.e-6, "box centre of lift" );
	// Independent midpoint quadrature for oblique slices through an
	// asymmetric box. All first moments must match, including sideways.
	for ( float angle : { .001f, .35f, 1.2f, 2.55f } ) {
		const auto q = simd_quaternion( angle, simd_normalize( V3{ 1, 2, 3 } ) );
		b.rotation = q.vector;
		const auto actual = water::section( b, 2, -7 );
		constexpr int n = 44;
		V3 first{};
		int submerged = 0;
		for ( int x = 0; x < n; ++x )
			for ( int y = 0; y < n; ++y )
				for ( int z = 0; z < n; ++z ) {
					const V3 s = ( V3{ float( x ), float( y ), float( z ) } + .5f ) * ( 2.f / n ) - 1.f;
					const V3 p = simd_act( q, s * b.shape.halfCm );
					if ( p.z >= -7 && p.z <= 2 ) {
						++submerged;
						first += p;
					}
				}
		const float samples = n * n * n;
		near( actual.fraction, submerged / samples, .014, "rotated clipped fraction" );
		require( simd_distance( actual.momentM, first * ( .01f / samples ) ) < .001f,
				 "rotated clipped moment" );
		near( water::section( b, 0, -200 ).fraction, .5, 1.e-5, "centre plane symmetry" );
	}
}

// Independent orthographic ray integration. Clip the ray against
// both the solid and the two planes. No cap or area formula is shared.
float projectedByRays( const Body& body, float low, float high, V3 dir ) {
	constexpr int samples = 160;
	const V3 h = body.shape.halfCm * .01f;
	const float range = simd_length( h ), pitch = 2.f * range / samples;
	const auto q = simd_conjugate( simd_quaternion( body.rotation ) );
	const V3 axis = simd_abs( dir ).z < .8f ? V3{ 0, 0, 1 } : V3{ 0, 1, 0 };
	const V3 u = simd_normalize( simd_cross( axis, dir ) ), v = simd_cross( dir, u );
	const V3 local = simd_act( q, dir );
	int count = 0;
	for ( int y = 0; y < samples; ++y )
		for ( int x = 0; x < samples; ++x ) {
			const V3 p = u * ( ( x + .5f ) * pitch - range ) + v * ( ( y + .5f ) * pitch - range );
			float t0 = -range, t1 = range;
			const auto slab = [&]( float p0, float d, float a, float b ) {
				if ( std::abs( d ) < 1.e-7f )
					return a <= p0 && p0 <= b;
				const float ta = ( a - p0 ) / d, tb = ( b - p0 ) / d;
				t0 = std::max( t0, std::min( ta, tb ) );
				t1 = std::min( t1, std::max( ta, tb ) );
				return t0 < t1;
			};
			if ( !slab( p.z, dir.z, low, high ) )
				continue;
			if ( body.shape.kind == Geometry::Sphere ) {
				const float rr = h.x * h.x - simd_length_squared( p );
				if ( rr > 0 && t0 < std::sqrt( rr ) && t1 > -std::sqrt( rr ) )
					++count;
			} else {
				const V3 a = simd_act( q, p );
				if ( slab( a.x, local.x, -h.x, h.x ) && slab( a.y, local.y, -h.y, h.y ) &&
					 slab( a.z, local.z, -h.z, h.z ) )
					++count;
			}
		}
	return count * pitch * pitch;
}
void silhouette() {
	constexpr float pi = std::numbers::pi_v<float>;
	near( water::sphereAreaM2( 1, -1, 0, 0 ), .5 * pi, 1.e-6, "hemisphere side area" );
	near( water::sphereAreaM2( 1, -1, 0, 1 ), pi, 1.e-6, "hemisphere plan area" );
	near( water::sphereAreaM2( 1, .5f, 1, -1 ), .75 * pi, 1.e-6, "cap plan area" );
	const auto q = simd_quaternion( identity );
	near( water::boxAreaM2( { 1, 2, 3 }, q, -1, 0, { 1, 0, 0 } ), 4, 1.e-6, "finite-bed box side" );
	near( water::boxAreaM2( { 1, 2, 3 }, q, -1, 0, { 0, 0, 1 } ), 8, 1.e-6, "finite-bed box plan" );
	near( water::boxAreaM2( { 1, 2, 3 }, q, 3, 4, { 0, 0, 1 } ), 0, 0, "box tangent drag" );
	Body b = sphere();
	for ( Geometry kind : { Geometry::Sphere, Geometry::Box } ) {
		b.shape.kind = kind;
		if ( kind == Geometry::Box )
			b.shape.halfCm = { 11, 8, 6 };
		b.rotation = simd_quaternion( .62f, simd_normalize( V3{ 2, -1, 1 } ) ).vector;
		for ( V3 dir : { V3{ 1, 0, 0 }, V3{ 0, 0, 1 }, simd_normalize( V3{ -1, 2, -3 } ),
						 simd_normalize( V3{ 2, -3, 1 } ) } ) {
			const float numeric = projectedByRays( b, -.055f, .035f, dir );
			const float exact = kind == Geometry::Sphere
									? water::sphereAreaM2( .1f, -.055f, .035f, dir.z )
									: water::boxAreaM2( .01f * b.shape.halfCm, simd_quaternion( b.rotation ),
														-.055f, .035f, dir );
			near( numeric, exact, .015f * exact + .0001f, "projected silhouette disagrees with rays" );
		}
	}
	constexpr float r = .004f, rho = 1000, area = pi * r * r;
	const auto coefficient = []( float re ) {
		const float speed = re * viscosityPaS / ( 2 * r * rho );
		return 2.f * water::sphereDragKgS( r, area, speed, rho ) / ( rho * speed * area );
	};
	near( water::sphereDragKgS( r, area, 0, rho ), 6.f * pi * viscosityPaS * r, 1.e-10, "Stokes limit" );
	near( coefficient( 1 ), 27.6, .0001, "low Reynolds drag" );
	near( coefficient( 100 ), 1.091731, .00001, "transitional drag" );
	near( coefficient( 10000 ), .44, .00001, "high Reynolds drag" );
}

// Independent logarithmic quadrature of the triaxial Stokes integrals.
// Integrate s from h_min² exp(-32) to h_max² exp(64), with ds=s dz.
// The implementation under test uses no quadrature or exponentials.
std::array<double, 3> triaxialReference( V3 h ) {
	const double left = 2. * std::log( double( simd_reduce_min( h ) ) ) - 32.;
	const double right = 2. * std::log( double( simd_reduce_max( h ) ) ) + 64.;
	constexpr int count = 768;
	const double dz = ( right - left ) / count;
	std::array<double, 3> u{}, squared{};
	for ( int i = 0; i < 3; ++i )
		squared[i] = double( h[i] ) * h[i];
	for ( int k = 0; k < count; ++k ) {
		const double s = std::exp( left + ( k + .5 ) * dz );
		const double factor =
			dz * s / std::sqrt( ( squared[0] + s ) * ( squared[1] + s ) * ( squared[2] + s ) );
		for ( int i = 0; i < 3; ++i )
			u[i] += squared[i] * factor / ( squared[i] + s );
	}
	return u;
}
void boxCreepingFlow() {
	constexpr double pi = std::numbers::pi;
	constexpr V3 along{ 1, 0, 0 };
	const V3 oblique = simd_normalize( V3{ -2, 5, 3 } );
	const auto rotation = simd_quaternion( .81f, simd_normalize( V3{ 3, -2, 7 } ) );
	auto profile = water::standard.data;
	const auto drag = [&]( const Body& b, V3 axis, float speed, float rho ) {
		return water::dragKgS( b, -2200.f, 2200.f, axis, speed, rho, profile );
	};
	// A cube has no preferred axis at vanishing speed. Density affects
	// neither resistance coefficient until the fluid has inertia.
	constexpr float edge = .01f;
	Body cube = sphere( V3{ 0, 0, -60 }, 1000, .5f );
	cube.shape.kind = Geometry::Box;
	const auto slow = 3. * pi * 1.384 * viscosityPaS * edge;
	const auto viscous = drag( cube, along, 0, 1000 );
	near( viscous, slow, slow * 2.e-6, "creeping cube resistance" );
	near( drag( cube, oblique, 0, 875 ), slow, slow * 3.e-6, "orientation changed creeping cube drag" );
	near( water::dragKgS( cube, -1.f, 0, along, 0, 1000, profile ), .5 * slow, slow * 2.e-6,
		  "half-wet low-Re cube" );
	near( water::dragKgS( cube, .005f, 1.f, along, 0, 1000, profile ), 0, 0, "dry low-Re cube" );
	const float speed = .0004f;
	const auto ordinary = drag( cube, along, speed, 1000 );
	// Full-area pressure alone formerly produced the same low-speed
	// response for the 1x and 4x profiles despite Re ≈4 and Re ≈1.
	const double pressure = .5 * 1.07 * 1000 * speed * edge * edge;
	require( ordinary > slow && ordinary > pressure, "cube converged to quadratic pressure at low Re" );
	profile.viscosityPaS *= 4;
	const auto thicker = drag( cube, along, speed, 1000 );
	require( thicker > ordinary && thicker < 4 * ordinary, "box drag did not cross the viscous transition" );
	near( drag( cube, along, 0, 1000 ), 4 * slow, slow * 8.e-6, "linear viscosity scaling" );
	// IAPWS SR6 Table 8 gives the 298.15 K sample at 0.1 MPa.
	// This is an independent supplied state, not a temperature fit.
	profile.viscosityPaS = .000889996774f;
	near( drag( cube, along, 0, 997.047013f ), slow * ( profile.viscosityPaS / viscosityPaS ), slow * 3.e-6,
		  "liquid-state resistance" );
	require( drag( cube, along, speed, 997.047013f ) < ordinary, "warmer water retained cold resistance" );
	profile = water::standard.data;
	for ( Material material : { Material::Wood, Material::Glass, Material::Iron } ) {
		auto b = cube;
		b.material = material;
		b.densityKgM3 = substance( material ).densityKgM3;
		b.rotation = rotation.vector;
		b.angularRadS = oblique * 1.e-5f;
		const double torque = 2.552 * pi * viscosityPaS * edge * edge * edge;
		const auto alpha = water::angularResistance( b, 1.e-5f, 1, 1000, profile );
		near( alpha * inertiaKgM2( b ).x, torque, torque * 5.e-6, "creeping cube angular resistance" );
		near( water::angularResistance( b, 1.e-5f, .2f, 1000, profile ), .2 * alpha, alpha * 1.e-6,
			  "partial angular resistance" );
		near( drag( b, oblique, 0, 1000 ), slow, slow * 4.e-6, "solid material entered resistance" );
		// FluidWorld must apply the force once, using the actual body
		// mass and moment, without introducing cross-axis momentum.
		b.velocityMps = { speed, 0, 0 };
		auto w = setup();
		w.apply( b, {} );
		const double after = speed * ( 1. - SimulationTick * drag( b, along, speed, 1000 ) / massKg( b ) );
		near( b.velocityMps.x, after, 1.e-10, "box mass or integrated drag" );
		near( simd_length( b.angularRadS ), 1.e-5 / ( 1. + SimulationTick * alpha ), 3.e-11,
			  "integrated cube spin" );
		near( std::hypot( b.velocityMps.y, b.velocityMps.z ), 0, 1.e-11, "fully wet cross-axis impulse" );
	}
	// Independent non-cube projection checks and extreme aspect ratios.
	double error = 0;
	for ( V3 h : { V3{ .005f, .005f, .005f }, V3{ .014f, .004f, .027f }, V3{ .12f, .04f, .00005f },
				   V3{ .00005f, 1000, .00005f }, V3{ 1000, .00005f, 900 } } ) {
		const auto expected = triaxialReference( h );
		const auto terms = water::boxStokesTerms( h );
		for ( int i = 0; i < 3; ++i ) {
			const double relative = std::abs( double( terms[i] ) / expected[i] - 1. );
			require( relative < 5.e-6, "box triaxial integral" );
			error = std::max( error, relative );
		}
	}
	Body plank = cube;
	plank.shape.halfCm = { 3.f, .45f, 1.5f };
	const V3 h = .01f * plank.shape.halfCm;
	const auto u = triaxialReference( h );
	plank.rotation = rotation.vector;
	plank.angularRadS = simd_act( rotation, oblique ) * 1.e-6f;
	double linear = 0, turn = 0, weight = 0;
	for ( int i = 0; i < 3; ++i ) {
		const int j = ( i + 1 ) % 3, k = ( i + 2 ) % 3;
		const double axis = double( oblique[i] ) * oblique[i];
		linear += axis / ( u[0] + u[1] + u[2] + u[i] );
		const double moment = axis * ( double( h[j] ) * h[j] + double( h[k] ) * h[k] );
		turn += moment / ( u[j] + u[k] );
		weight += moment;
	}
	linear *= 1.384 * 16. * pi * viscosityPaS;
	turn *= 2.552 * 16. * pi * viscosityPaS / ( massKg( plank ) * weight );
	near( drag( plank, simd_act( rotation, oblique ), 0, 975 ), linear, linear * 4.e-6,
		  "oblique power projection" );
	near( water::angularResistance( plank, 1.e-6f, 1, 975, profile ), turn, turn * 4.e-6,
		  "triaxial angular power" );
	// Check each asymptote under the same local state, even at a
	// sloping finite bed. The simple pressure law must be identical.
	for ( float mu : { viscosityPaS, 4 * viscosityPaS } ) {
		profile.viscosityPaS = mu;
		const auto area = water::boxAreaM2( h, rotation, -.006f, .012f, oblique );
		const float fast = .5f * 975.f * 1.07f * area * 8.f;
		near( water::dragKgS( plank, -.006f, .012f, oblique, 8.f, 975, profile ), fast, 0,
			  "rapid partial box pressure" );
		const float decay = ( profile.boxSpinDecayPerS + profile.boxSpinGain * 300.f ) * 975.f * .4f /
							( massKg( plank ) / volumeM3( plank.shape ) );
		near( water::angularResistance( plank, 300.f, .4f, 975, profile ), decay, 0, "rapid angular profile" );
	}
	// Force and torque must remain positive and monotone in slip,
	// including the first pressure crossing and a weak authored rate.
	for ( float gain : { water::standard.data.boxSpinGain, .0003f } ) {
		profile = water::standard.data;
		profile.boxSpinGain = gain;
		if ( gain < .001f )
			profile.boxSpinDecayPerS = 0;
		double lastForce = 0, lastTorque = 0;
		for ( int i = -80; i <= 40; ++i ) {
			const float rate = std::pow( 10.f, .1f * i );
			const double force = rate * drag( cube, along, rate, 1000 );
			const double moment = rate * water::angularResistance( cube, rate, 1, 1000, profile );
			require( std::isfinite( force ) && force >= lastForce && std::isfinite( moment ) &&
						 moment >= lastTorque,
					 "non-monotone box resistance" );
			lastForce = force;
			lastTorque = moment;
		}
	}
	std::printf(
		"Cube drag 1cm at %.6g m/s pressure %.9g reference %.9g fourfold %.9g kg/s, triaxial max %.5g\n", speed,
		pressure, ordinary, thicker, error );
}
void dragGeometry() {
	auto flow = pool;
	flow.currentMps = { .5f, 0, 0 };
	auto w = setup( flow );
	for ( Geometry kind : { Geometry::Sphere, Geometry::Box } ) {
		Body half = sphere(), full = sphere( V3{ 0, 0, -40 } );
		half.shape.kind = full.shape.kind = kind;
		w.apply( half, {} );
		w.apply( full, {} );
		near( half.velocityMps.x / full.velocityMps.x, .5, 1.e-5, "half-immersed broadside projected area" );
		require( half.angularRadS.y < 0.f && simd_all( full.angularRadS == V3{} ), "drag torque arm" );
	}
}
void coupling() {
	auto w = setup();
	Body neutral = sphere( V3{ 0, 0, -40 } );
	w.apply( neutral, earth );
	near( neutral.velocityMps.z, -earth.z * SimulationTick, 1.e-6, "neutrally buoyant sphere" );
	near( neutral.wetness, 1, 0, "immersed object stayed dry" );
	Body wood = sphere( V3{}, 500 );
	w.apply( wood, earth );
	near( wood.velocityMps.z, -earth.z * SimulationTick, 1.e-6, "half-submerged wood" );
	Body stone = sphere( V3{ 0, 0, -40 }, 2500 );
	w.apply( stone, earth );
	near( stone.velocityMps.z, -.4 * earth.z * SimulationTick, 1.e-6, "stone buoyancy" );
	Body capsize = sphere();
	capsize.shape = { Geometry::Box, { 28, 15, 8 } };
	capsize.rotation = simd_quaternion( .21f, V3{ 0, 1, 0 } ).vector;
	w.apply( capsize, earth );
	require( capsize.angularRadS.y < -.01f, "tilted floating slab lacks restoring torque" );
	w.step( earth );
	near( w.balance().displacedM3, 2.5 * volumeM3( wood.shape ) + .5 * volumeM3( capsize.shape ), 2.e-8,
		  "displaced volume lost at splat" );
	w.step( earth );
	near( w.balance().displacedM3, 0, 0, "removed body left residual exclusion" );
	near( w.balance().anomalyM3, 0, 2.e-8, "volume changed on lifting body" );
	auto flowing = pool;
	flowing.currentMps = { 1.2f, 0, 0 };
	flowing.densityKgM3 = 1200;
	w = setup( flowing );
	Body afloat = sphere( V3{ 0, 0, -40 } );
	w.apply( afloat, earth );
	require( afloat.velocityMps.x > 0 && afloat.velocityMps.x < 1.2f,
			 "current cannot start a stationary object" );
	near( afloat.velocityMps.z, -1.2 * earth.z * SimulationTick, 1.e-6, "liquid density ignored" );
	Body paper = sphere( V3{ 0, 0, -10 }, 5, .15f );
	paper.velocityMps = { -70, 0, 0 };
	w.apply( paper, {} );
	near( paper.velocityMps.x, 1.2, 1.e-5, "excess drag crossed current speed" );
	Body spin = sphere( V3{ 0, 0, -40 } );
	spin.velocityMps = flowing.currentMps;
	spin.angularRadS = { 0, 0, 6 };
	w.apply( spin, {} );
	require( simd_all( spin.velocityMps == flowing.currentMps ) && spin.angularRadS.z < 6 &&
				 spin.angularRadS.z > 0,
			 "angular drag accelerated or reversed spin" );
	w = setup();
	Body heavy = sphere( V3{ 0, 0, -190 }, 2300 );
	heavy.asleep = true;
	w.apply( heavy, earth );
	require( heavy.asleep && simd_all( heavy.velocityMps == V3{} ), "still water wakes sunken mass" );
	Body light = sphere( V3{ 0, 0, -190 }, 500 );
	light.asleep = true;
	w.apply( light, earth );
	require( !light.asleep && light.velocityMps.z > 0, "submerged light mass never wakes" );
}

void liquidResponseCases() {
	const std::array<FluidBox, 3> connected{ FluidBox{ 3, { 0, -60, -100 }, { 480, 60, 0 } },
											 FluidBox{ 5, { -480, -60, -100 }, { 0, 60, 0 } },
											 FluidBox{ 2, { 100, 100, -100 }, { 300, 300, 0 } } };
	FluidWorld w;
	require( w.setWater( connected ), "connected reaches" );
	const auto original = w.balance();
	w.disturb( { -105, 0, 0 }, { 0, 0, -12 }, 10 );
	w.step( earth );
	require( w.sample( { -105, 0, 0 } ).surfaceCm < 0, "downward impact created a mound" );
	float crest = 0.f, late = 0.f;
	int arrival = 0;
	for ( int i = 1; i <= 1200; ++i ) {
		w.step( earth );
		const auto b = w.balance();
		const float h = std::abs( w.sample( { 105, 0, 0 } ).surfaceCm );
		if ( h > .002f && !arrival )
			arrival = i;
		if ( i <= 300 )
			crest = std::max( crest, h );
		if ( i >= 960 )
			late = std::max( late, h );
		require( w.sample( { 150, 150, 0 } ).surfaceCm == 0, "wave escaped closed rim" );
		near( b.liquidM3, original.liquidM3, 1.e-6, "liquid volume drift at crossing" );
		require( b.minimumDepthM > 0, "negative depth in channel" );
	}
	require( crest > .01f && arrival > 30 && arrival < 115, "wave failed to reach next channel on time" );
	require( late < .2f * crest, "channel did not dissipate" );
	std::printf( "Channel crossing at tick %d, crest %.5f cm, late %.5f cm\n", arrival, crest, late );

	auto tank = setup();
	tank.step( V3{ 1, 0, -9.81f } );
	require( tank.sample( { 0, 0, 0 } ).currentMps.x > 0 && tank.sample( { 450, 0, 0 } ).surfaceCm > 0 &&
				 tank.sample( { -450, 0, 0 } ).surfaceCm < 0,
			 "horizontal acceleration did not load wall" );
	near( tank.balance().anomalyM3, 0, 1.e-8, "horizontal gravity created water" );

	auto noG = setup();
	noG.drive( 1, V3{ 0, 0, -5 }, 7 );
	noG.step( {} );
	require( noG.sample( {} ).surfaceCm > 0 && simd_all( noG.sample( {} ).currentMps == V3{} ),
			 "zero gravity generated a pressure gradient" );
}
void contactFilm() {
	constexpr float z = -1023.9f;
	const std::array<FluidBox, 5> drains{ FluidBox{ 4, { 0, 2439, -1024 }, { 3599, 2561, z } },
										  FluidBox{ 7, { 3599, 2439, -1024 }, { 3721, 2561, z } },
										  FluidBox{ 3, { 3721, 2439, -1024 }, { 5000, 2561, z } },
										  FluidBox{ 1, { 3599, 0, -1024 }, { 3721, 2439, z } },
										  FluidBox{ 9, { 3599, 2561, -1024 }, { 3721, 5000, z } } };
	FluidWorld w;
	require( w.setWater( drains ), "sewer cross" );
	const double initial = w.balance().liquidM3;
	const V3 hit{ 3650, 2500, z };
	w.drive( 8, hit + V3{ 0, 0, 10 }, 6 );
	w.step( earth );
	require( image( w ).size() == 1, "boot above film produced a ripple" );
	w.drive( 8, hit + V3{ 0, 0, 5 }, 6 );
	w.step( earth );
	auto packed = image( w );
	require( packed.size() > 6 && packed[0].x >= 1 && w.balance().displacedM3 > 0, "boot missed the film" );
	bool ring = false;
	for ( int i = 0; i < int( packed[0].x ); ++i ) {
		const V4 d = packed[3 + 3 * i];
		if ( d.x == 0 )
			continue;
		const V4 p = packed[int( d.y )];
		require( p.w > 0 && p.w < .05f && p.z > 0, "film capillary amplitude or group speed" );
		ring = true;
	}
	require( ring, "missing sub-cell contact packet" );
	w.disturb( { 3700, 2540, z }, { .03f, .18f, -.28f }, 1 );
	float east = 0, north = 0;
	for ( int tick = 0; tick < 360; ++tick ) {
		w.step( earth );
		auto b = w.balance();
		require( b.minimumDepthM > 0, "negative water on collector" );
		near( b.liquidM3, initial, 5.e-8, "collector lost volume" );
		east = std::max( east, std::abs( w.sample( { 3730, 2540, z } ).currentMps.x ) );
		north = std::max( north, std::abs( w.sample( { 3700, 2571, z } ).currentMps.y ) );
	}
	require( east > 0 && north > 0, "collector blocked flow at cross" );
	near( w.balance().displacedM3, 0, 0, "boot exit left displaced liquid" );
	std::printf( "Film cross response %.7f and %.7f m/s, volume error %.12g m3\n", east, north,
				 w.balance().liquidM3 - initial );
}
void replayAndFrame() {
	auto a = setup();
	auto b = setup();
	const V3 delta{ 5000, -10000, 0 }, renderOffset{ 2750, -3600, 0 };
	const auto command = []( FluidWorld& w, int i, V3 o ) {
		if ( i % 19 == 0 )
			w.disturb( o + V3{ -75, 100, -1 }, { .15f, 0, -.24f }, 1.5f );
		if ( i < 110 )
			w.drive( 7, o + V3{ -64.f + i, 26, -2 }, 8 );
		w.step( earth );
	};
	for ( int frame = 0; frame < 60; ++frame ) {
		for ( int j = 0; j < 4; ++j ) {
			command( a, frame * 4 + j, {} );
			if ( ( j & 1 ) )
				(void)image( a, renderOffset );
		}
		for ( int j = 0; j < 4; ++j )
			command( b, frame * 4 + j, {} );
		(void)image( b, renderOffset );
		require( a.digest() == b.digest(), "render cadence changed fixed-tick state" );
		if ( frame == 14 ) {
			auto copy = a;
			copy.shift( delta );
			identical( image( a, renderOffset ), image( copy, renderOffset - delta ),
					   "origin change moved shader field" );
			command( copy, frame * 4 + 4, delta );
			auto unshifted = a;
			command( unshifted, frame * 4 + 4, {} );
			copy.shift( -delta );
			require( copy.digest() == unshifted.digest(), "rebase injected contact velocity" );
			auto old = a.digest();
			copy.disturb( { 50, 0, 0 }, { 0, 0, -4 }, 20 );
			copy.step( earth );
			require( a.digest() == old, "replay copy shares mutable storage" );
		}
	}
	auto before = image( a );
	const auto hash = a.digest();
	require( a.setWater( { &pool, 1 } ) && a.digest() == hash, "restream reset water" );
	auto extra = pool;
	extra.id = 23;
	extra.lowCm.x += 1100;
	extra.highCm.x += 1100;
	std::array<FluidBox, 2> both{ extra, pool };
	require( a.setWater( both ), "additional volume" );
	identical( before, image( a ), "adding dry reach reset existing grid" );
	std::swap( both[0], both[1] );
	require( a.setWater( both ), "reverse input order" );
	identical( before, image( a ), "streaming order changed grid" );
	require( a.setWater( { &extra, 1 } ) && image( a ).size() == 1, "evicted water still drawn" );
	auto first = setup(), reset = setup();
	first.drive( 121, V3{ -400, 0, 100 }, 6 );
	first.step( earth );
	first.drive( 121, V3{ 0, 0, -2 }, 6, false );
	reset.drive( 121, V3{ 0, 0, -2 }, 6 );
	first.step( earth );
	reset.step( earth );
	require( first.digest() == reset.digest(), "discontinuous input created a swept impulse" );
}
void packed() {
	auto w = setup();
	w.disturb( { 15, 15, 0 }, { 0, 0, -3 }, 4 );
	w.step( earth );
	V4 shortBuffer{ 1, 2, 3, 4 };
	require( !w.pack( { &shortBuffer, 1 }, {} ) && simd_all( shortBuffer == V4{ 1, 2, 3, 4 } ),
			 "partial GPU field written" );
	const auto words = image( w );
	require( words[0].x == 1 && words[1].w == 4 && words[3].x == 1, "grid descriptor or packet count" );
	const int nx = int( words[2].z ), ny = int( words[2].w ), offset = int( words[1].w );
	const int centre = offset + nx * ( ny / 2 ) + nx / 2;
	const V4 sample = words[centre];
	near( sample.z, w.sample( { 15, 15, 0 } ).surfaceCm, 1.e-6, "shader level differs from sampled surface" );
	near( sample.x, ( words[centre + 1].z - words[centre - 1].z ) / 60., 1.e-6, "packed x slope" );
	near( sample.y, ( words[centre + nx].z - words[centre - nx].z ) / 60., 1.e-6, "packed y slope" );
	require( size_t( words[3].y ) + 2 == words.size(), "packet offset escaped payload" );
	std::array<FluidBox, FluidWorld::maxBoxes> maximum{};
	for ( size_t i = 0; i < maximum.size(); ++i ) {
		auto& b = maximum[i];
		b = pool;
		b.id = i + 1;
		b.lowCm.x += float( i ) * 1000;
		b.highCm.x += float( i ) * 1000;
	}
	require( w.setWater( maximum ), "maximum reach count" );
	for ( int i = 0; i < int( maximum.size() ); ++i )
		for ( int j = 0; j < 6; ++j )
			w.disturb( { float( i ) * 1000, float( j ) * 10, 0 }, { 0, 0, -.4f }, 1 );
	w.step( earth );
	const auto full = image( w );
	require( full[0].x == 64 && full.size() <= FluidWorld::maxWords, "maximum packet count" );
	near( w.balance().anomalyM3, 0, 1.e-6, "all active conservation" );
	require( full[3 + 3 * 63].w == 16777215.f, "six-bit side indices lost precision" );
}
void floatingEquilibrium() {
	auto w = setup();
	RigidWorld rigidWorld;
	Body& b = rigidWorld.add( sphere( V3{ 0, 0, 1 }, 500 ) );
	double mean = 0;
	float maximum = 0;
	for ( int tick = 0; tick < 1200; ++tick ) {
		int samples = 0;
		rigidWorld.step( {}, earth, [&]( Body& candidate ) {
			w.apply( candidate, earth );
			++samples;
		} );
		require( samples == 1, "rigid integration repeated displaced volume" );
		w.step( earth );
		require( std::abs( b.positionCm.z ) < 2, "floating object gained energy" );
		if ( tick >= 600 ) {
			mean += b.positionCm.z / 600.;
			maximum = std::max( maximum, std::abs( b.positionCm.z ) );
		}
	}
	near( mean, 0, .06, "floating equilibrium draft" );
	near( w.balance().anomalyM3, 0, 1.e-6, "floating object changed water mass" );
	require( maximum < 1.f, "heave did not damp" );
	std::printf( "Half-density heave mean %.5f cm, late amplitude %.5f cm\n", mean, maximum );

	w = setup();
	Body deep = sphere( V3{ 0, 0, -165 } );
	deep.velocityMps = { 1.5f, 0, 0 };
	w.apply( deep, earth );
	w.step( earth );
	const auto submerged = image( w );
	require( submerged.size() > 3 && submerged[3].x == 0, "deep object drew surface capillaries" );
}
void smallFloat() {
	// A smaller object has a shorter heave period. Sampling its buoyancy
	// at the old pose for both half-kicks can pump energy into it.
	auto w = setup( FluidBox{ 65, { -180, -180, -50 }, { 180, 180, 0 } } );
	RigidWorld rigidWorld;
	const Body& b = rigidWorld.add( sphere( V3{ 0, 0, .2f }, 500, 2 ) );
	float maximum = 0, late = 0;
	for ( int i = 0; i < 960; ++i ) {
		rigidWorld.step( {}, earth, [&]( Body& state ) { w.apply( state, earth ); } );
		w.step( earth );
		maximum = std::max( maximum, std::abs( b.positionCm.z ) );
		if ( i >= 600 )
			late = std::max( late, std::abs( b.positionCm.z ) );
	}
	std::printf( "Small float maximum %.6f cm, late %.6f cm\n", maximum, late );
	require( maximum <= .21f && late < .2f, "short-period heave gained energy" );
}
void crossing() {
	const std::array<FluidBox, 2> water{ FluidBox{ 101, { -3599, -61, -100 }, { 0, 61, 0 } },
										 FluidBox{ 102, { 0, -61, -100 }, { 122, 61, 0 } } };
	FluidWorld w;
	require( w.setWater( water ), "strip crossing" );
	const auto pristine = w.digest();
	const V3 edge{ 0, 12, 0 };
	w.drive( 1, edge, 9 );
	w.disturb( { -11, 12, 0 }, { 1.5f, 0, -1.3f }, 3 );
	w.step( earth );
	const auto payload = image( w );
	require( payload[0].x == 2 && payload[2].w == 4 && payload[5].w == 4, "long reach lost cross-section" );
	const int nx = int( payload[2].z ), sx = int( payload[1].w ), sy = int( payload[4].w );
	for ( int row = 0; row < 4; ++row )
		near( payload[sx + nx * ( row + 1 ) - 1].x, payload[sy + 4 * row].x, 1.e-7,
			  "two surface normals at seam" );
	near( w.balance().displacedM3, .5 * volumeM3( sphere( {}, 500, 9 ).shape ), 1.e-9,
		  "shared footprint lost volume" );
	const auto west = w.sample( { -.0005f, 12, 0 } ), east = w.sample( { .0005f, 12, 0 } );
	near( west.surfaceCm, east.surfaceCm, .0001, "seam discontinuity in surface" );
	require( simd_distance( west.currentMps, east.currentMps ) < .0001f, "seam discontinuity in velocity" );
	require( w.digest() != pristine, "contact omitted from digest" );
	auto closed = w;
	require( closed.setWater( { water.data(), 1 } ), "seal outlet" );
	auto retained = closed.balance().liquidM3;
	for ( int tick = 0; tick < 180; ++tick )
		closed.step( earth );
	near( closed.balance().liquidM3, retained, 1.e-6, "evicted outlet leaked" );
	auto copy = w;
	int firstDifference = -1;
	for ( int i = 0; i < 24; ++i ) {
		w.step( earth );
		if ( i == 8 )
			copy.disturb( { 60, 0, 0 }, { 0, 0, -.1f }, .5f );
		copy.step( earth );
		if ( firstDifference == -1 && copy.digest() != w.digest() )
			firstDifference = i;
	}
	require( firstDifference == 8, "replay failed to identify first divergent tick" );
	auto asleep = setup();
	const auto rest = asleep.digest();
	asleep.disturb( {}, { 0, 0, -1.e-7f }, 1.f );
	asleep.step( earth );
	require( image( asleep ).size() == 1 && asleep.digest() != rest, "dormant state missing from digest" );
	const auto quiet = asleep.digest();
	asleep.step( earth );
	require( asleep.digest() == quiet, "idle hash changed without simulation" );
}
void precipitation() {
	// Only rain that actually hits a surface is an external source.
	auto w = setup();
	const float r = .12f;
	const float drop = volumeM3( sphere( {}, 1000, r ).shape );
	const auto start = w.digest();
	require( !w.disturb( { 500, 0, 0 }, { 0, 0, -.01f }, r, drop ), "dry receiver accepted rain" );
	require( !w.disturb( { 0, 0, 8 }, { 0, 0, -.01f }, r, drop ), "high receiver accepted rain" );
	require( !w.disturb( { 0, 0, -8 }, { 0, 0, -.01f }, r, drop ), "deep receiver accepted rain" );
	w.disturb( {}, { 0, 0, -.01f }, r, nanValue );
	w.disturb( {}, { 0, 0, -.01f }, r, -drop );
	require( w.digest() == start, "missed or invalid precipitation changed volume" );
	for ( int tick = 0; tick < 240; ++tick ) {
		const V3 p{ float( tick % 31 ) - 15, 0, 0 };
		const V3 impact{ p.x, p.y, w.sample( p ).surfaceCm };
		const V3 momentum{ 0, 0, -drop * 1000.f * 6.f };
		require( w.disturb( impact, momentum, r, drop ), "valid rain transfer refused" );
		w.disturb( impact, momentum, r );
		w.step( earth );
	}
	auto b = w.balance();
	near( b.rainM3, 240. * drop, 1.e-11, "spray counted as rain" );
	near( b.anomalyM3, b.rainM3, 1.e-9, "rain did not reach water" );
	near( b.runoffM3, 0, 0, "rain leaked before saturation" );
	require( image( w ).size() > 4, "rain produced no wave" );
	const std::array<FluidBox, 2> film{ FluidBox{ 4, { -60, -30, -.1f }, { 0, 30, 0 } },
										FluidBox{ 5, { 0, -30, -.1f }, { 60, 30, 0 } } };
	require( w.setWater( film ), "film pair" );
	const double rest = w.balance().liquidM3;
	for ( int tick = 0; tick < 32; ++tick ) {
		require( w.disturb( { 0, 0, w.sample( {} ).surfaceCm }, {}, 1, .0001f ),
				 "saturated receiver refused overflow" );
		w.step( earth );
	}
	b = w.balance();
	near( b.rainM3, rest, 1.e-10, "retention limit" );
	near( b.rainM3 + b.runoffM3, .0032, 5.e-10, "unaccounted overflow" );
	near( b.liquidM3, 2. * rest, 1.e-9, "liquid escaped bounded store" );
	require( w.sample( { -2, 0, 0 } ).surfaceCm > 0 && w.sample( { 2, 0, 0 } ).surfaceCm > 0,
			 "rain failed to transfer across seam" );
	const auto before = w.digest();
	require( w.setWater( film ) && w.digest() == before, "streaming erased retained rain" );
	std::printf( "Retention %.6f L, runoff %.6f L\n", b.rainM3 * 1000, b.runoffM3 * 1000 );
}
void weatherContacts() {
	const FluidBox basin{ 33, { -800, -800, -200 }, { 800, 800, 0 } };
	weather::Exposure air;
	RigidIndex scene;
	scene.build( {} );
	const V3 centre{ 0, 0, -300 };
	const auto run = [&]( Material type, bool cover ) {
		auto w = setup( basin );
		Particles p;
		if ( type == Material::Spray )
			p.emit( { 31, type, { 0, 0, 8 }, { 0, 0, -1 }, { 0, 0, -1 }, .12f, .1f, 0 } );
		else
			p.weather( air, centre, 13, type == Material::Sleet, type == Material::Snow,
					   type == Material::Water );
		require( !p.active().empty(), "weather fixture did not emit" );
		const auto born = p.active().size();
		double expected = 0;
		for ( const auto& q : p.active() ) {
			require( q.material == type, "weather fixture emitted wrong phase" );
			if ( type == Material::Water && !cover )
				expected += q.liquidM3();
		}
		for ( int tick = 0; tick < 240 && !p.active().empty(); ++tick ) {
			p.step( scene, w, air, earth );
			w.step( earth );
		}
		require( p.active().empty(), "weather remained airborne" );
		require( p.immersed() == ( cover ? 0u : born ), "weather crossing count" );
		near( w.balance().rainM3, expected, 1.e-12, "source volume counted twice or omitted" );
		near( w.balance().anomalyM3, expected, 1.e-9, "contact volume missing from water field" );
		if ( cover )
			require( image( w ).size() == 1, "roof hit made a ripple" );
	};
	run( Material::Water, false );
	run( Material::Sleet, false );
	run( Material::Snow, false );
	run( Material::Spray, false );
	Collider roof;
	roof.id = 7;
	roof.positionCm = { 0, 0, 100 };
	roof.shape.halfCm = { 900, 900, 5 };
	scene.build( { &roof, 1 } );
	run( Material::Water, true );
	air.sheltered = true;
	Particles dry;
	dry.weather( air, centre, 13, 0, 0, 1 );
	require( dry.active().empty(), "shelter admitted rain" );
}
void events() {
	FluidWorld dry;
	require( !dry.active() && !dry.needsStep( earth ), "an empty world requested a step" );
	dry.drive( 5, V3{ 0, 0, 4 }, 5 );
	require( !dry.needsStep( earth ), "dry input scheduled water" );
	auto w = setup();
	const auto drain = []( FluidWorld& field, rigid::Bounds* bound = nullptr ) {
		int n = 0;
		field.drainWakeBounds( [&]( const rigid::Bounds& area ) {
			if ( bound )
				*bound = area;
			++n;
		} );
		return n;
	};
	require( !w.active() && !w.needsStep( earth ), "initial still field scheduled a solve" );
	const V3 d{ -5000, 10000, 0 };
	w.shift( d );
	rigid::Bounds area;
	require( drain( w, &area ) == 1 && area.meets( { pool.lowCm + d, pool.highCm + d } ),
			 "assigned water omitted or misplaced wake" );
	require( drain( w ) == 0, "region callback repeated" );
	w.shift( -d );
	const auto idle = w.revision();
	w.drive( 7, V3{ 0, 0, 1024 }, 7 );
	for ( int i = 0; i < 96; ++i )
		w.step( earth );
	require( w.revision() == idle && !w.needsStep( earth ) && drain( w ) == 0,
			 "unchanged water revised or woke a body" );
	require( w.setWater( { &pool, 1 } ) && w.revision() == idle && drain( w ) == 0,
			 "same stream marked dirty" );
	w.disturb( { 0, 0, 300 }, { 0, 0, -10 }, 1 );
	require( !w.active() && w.revision() == idle && drain( w ) == 0, "dry impact activated solver" );
	w.disturb( {}, { 0, 0, -1.e-7f }, 1 );
	require( w.active() && w.revision() != idle, "wet impact missing" );
	w.step( earth );
	require( !w.active() && drain( w ) == 0, "tiny impulse woke a sleeper" );
	w.disturb( {}, { 0, 0, -60 }, 4 );
	const auto before = w.revision();
	w.step( earth );
	require( w.active() && w.revision() != before && drain( w, &area ) == 1,
			 "impact did not publish one changed bound" );
	require( area.low.x > -225 && area.high.x < 225 && area.low.y > -225 && area.high.y < 225 &&
				 area.low.z <= 0 && area.high.z >= 0,
			 "impact woke a whole reach or missed waterline" );
	int ticks = 1;
	for ( ; ticks < 4800 && w.needsStep( earth ); ++ticks ) {
		w.step( earth );
		drain( w );
	}
	require( !w.active() && image( w ).size() == 1, "disturbed pool never slept" );
	auto settled = w.revision();
	for ( int i = 0; i < 8; ++i )
		w.step( earth );
	require( settled == w.revision(), "settled field repacked" );
	const V3 sideways{ .4f, 0, -9.81f };
	require( w.needsStep( sideways ), "gravity change ignored" );
	w.step( sideways );
	require( w.active() && w.sample( {} ).currentMps.x > 0, "gravity did not reactivate field" );
	auto flow = pool;
	flow.currentMps = { .4f, 0, 0 };
	require( w.setWater( { &flow, 1 } ) && drain( w ) > 0, "changed current failed to wake incumbents" );
	require( w.setWater( {} ) && drain( w ) > 0 && !w.active() && !w.needsStep( earth ),
			 "eviction omitted event" );
	std::printf( "Pool settled after %d ticks\n", ticks );
}
void heldBodies() {
	const std::array<FluidBox, 2> boxes{ FluidBox{ 52, { -120, -60, -40 }, { 0, 60, 0 } },
										 FluidBox{ 21, { 0, -60, -40 }, { 120, 60, 0 } } };
	FluidWorld w;
	require( w.setWater( boxes ), "sleeping seam setup" );
	w.drainWakeBounds( []( const rigid::Bounds& ) {} );
	Body b = sphere( V3{ -1, 0, -29 }, 2100 );
	w.apply( b, earth );
	b.asleep = true;
	b.velocityMps = {};
	w.sleep( b );
	const double occupied = volumeM3( b.shape );
	w.step( earth );
	near( w.balance().displacedM3, occupied, 2.e-9, "sleep transition counted displacement twice" );
	int steps = 0;
	for ( ; steps < 4800 && w.needsStep( earth ); ++steps ) {
		w.step( earth );
		near( w.balance().displacedM3, occupied, 2.e-9, "sleeping object lost its footprint" );
	}
	require( !w.active(), "resting mass held solver awake" );
	auto stable = w.digest(), rev = w.revision();
	w.sleep( b );
	w.step( earth );
	require( w.digest() == stable && w.revision() == rev, "duplicate sleep restarted solver" );
	auto stream = w;
	require( stream.setWater( { &boxes[1], 1 } ), "evict sleeping owner" );
	stream.step( earth );
	near( stream.balance().displacedM3, 0, 0, "evicted sleeping object retained a ghost across the seam" );
	const V3 shifted{ -5000, 0, 0 };
	w.shift( shifted );
	w.disturb( V3{ 90, 0, w.sample( shifted ).surfaceCm } + shifted, { 0, 0, -10 }, 4 );
	for ( int i = 0; i < 36; ++i ) {
		w.step( earth );
		near( w.balance().displacedM3, occupied, 2.e-9, "remote event disturbed held volume" );
	}
	w.removeBody( b.id );
	w.step( earth );
	near( w.balance().displacedM3, 0, 0, "released mass left an exclusion" );
	near( w.balance().anomalyM3, 0, 1.e-7, "held mass changed liquid volume" );
	std::printf( "Sleeping displacement %.6f L settled after %d ticks\n", 1000. * occupied, steps );
}
void river() {
	// Author the three reaches in city coordinates and stream them around
	// the last junction. Test the physical 50 m by 15.7 m parcels.
	const auto reach = []( int parcel, int origin ) {
		const float x = float( 5000 * parcel - 5000 * origin );
		return FluidBox{ uint64_t( parcel ), { x, 1750, -257 }, { x + 5000, 3320, -57 } };
	};
	FluidWorld w;
	const std::array<FluidBox, 3> boxes{ reach( 198, 196 ), reach( 196, 196 ), reach( 197, 196 ) };
	require( w.setWater( boxes ), "continuous river load" );
	const double volume = w.balance().liquidM3;
	near( volume, 4710., .001, "river dimensions" );
	w.disturb( { 4800, 2535, -57 }, { 0, 0, -100 }, 16 );
	const V3 station{ 5200, 2535, -57 }, edge{ 5000, 2535, -57 };
	int first = 0;
	float peak = 0;
	for ( int tick = 1; tick <= 360; ++tick ) {
		w.step( earth );
		const float h = std::abs( w.sample( station ).depthCm );
		if ( !first && h > .001f )
			first = tick;
		peak = std::max( peak, h );
		if ( tick == 66 ) {
			const V3 shift{ -5000, 0, 0 };
			auto copy = w;
			copy.shift( shift );
			auto kept = std::array<FluidBox, 3>{ reach( 197, 197 ), reach( 198, 197 ), reach( 196, 197 ) };
			require( copy.setWater( kept ), "river rebase" );
			identical( image( w ), image( copy, -shift ), "river restream changed visible field" );
			near( w.sample( edge ).depthCm, copy.sample( edge + shift ).depthCm, 1.e-5,
				  "seam changed on river rebase" );
			copy.step( earth );
			copy.shift( -shift );
			auto reference = w;
			reference.step( earth );
			require( copy.digest() == reference.digest(), "river changed state across rebase" );
			kept = { reach( 199, 197 ), reach( 198, 197 ), reach( 197, 197 ) };
			copy.shift( shift );
			require( copy.setWater( kept ), "frontier stream" );
			const auto loaded = copy.balance().liquidM3;
			for ( int i = 0; i < 24; ++i )
				copy.step( earth );
			near( copy.balance().liquidM3, loaded, 1.e-6, "closed streamed bank leaked" );
		}
	}
	near( w.balance().liquidM3, volume, 1.e-6, "river transfer leaked" );
	require( peak > .002f && first > 28 && first < 160, "river crossing outside wave envelope" );
	std::printf( "River crossing at tick %d, peak %.6f cm\n", first, peak );
}
void independentJobs() {
	const std::array<FluidBox, 4> boxes{
		FluidBox{ 7, { 0, 0, -200 }, { 360, 120, 0 } }, FluidBox{ 2, { 360, 0, -200 }, { 720, 120, 0 } },
		FluidBox{ 1, { 0, 120, -200 }, { 360, 240, 0 } }, FluidBox{ 9, { 360, 120, -200 }, { 720, 240, 0 } } };
	FluidWorld w;
	require( w.setWater( boxes ), "job water" );
	int calls = 0;
	const auto reversed = [&]( int count, auto fn ) {
		++calls;
		for ( int i = count; i-- > 0; )
			fn( i );
	};
	const auto concurrent = []( int count, auto fn ) {
		std::thread other( [&]() {
			for ( int i = 1; i < count; i += 2 )
				fn( i );
		} );
		for ( int i = 0; i < count; i += 2 )
			fn( i );
		other.join();
	};
	const auto bounds = []( FluidWorld& f ) {
		std::vector<V3> result;
		f.drainWakeBounds( [&]( const rigid::Bounds& b ) {
			result.push_back( b.low );
			result.push_back( b.high );
		} );
		return result;
	};
	w.step( earth, reversed );
	require( !calls, "idle grid submitted a batch" );
	w.disturb( { 180, 60, 0 }, { 1, 0, -2 }, 10 );
	w.step( earth, reversed );
	require( !calls, "single active reach dispatched jobs" );
	w.disturb( { 350, 110, 0 }, { 2, 3, -35 }, 13, .0001f );
	w.disturb( { 380, 135, 0 }, { -3, 2, -44 }, 25, .0002f );
	auto copy = w;
	for ( int tick = 0; tick < 64; ++tick ) {
		w.step( earth );
		if ( !tick )
			copy.step( earth, concurrent );
		else
			copy.step( earth, reversed );
		require( w.digest() == copy.digest() && w.revision() == copy.revision(), "job order changed water" );
		identical( image( w ), image( copy ), "job order changed packed surface" );
		const auto a = bounds( w ), b = bounds( copy );
		require( a.size() == b.size(), "job order changed wake count" );
		for ( size_t i = 0; i < a.size(); ++i )
			require( simd_all( a[i] == b[i] ), "job order changed wake ordering" );
	}
	near( w.balance().anomalyM3, .0003, 1.e-7, "parallel junction leaked" );
	require( calls > 0, "active grids failed to dispatch jobs" );
}
void activeBodies() {
	const FluidBox bath{ 3, { -120, -100, -100 }, { 120, 100, 0 } };
	Collider floor;
	floor.id = 130;
	floor.positionCm = { 0, 0, -105 };
	floor.shape.halfCm = { 500, 200, 5 };
	RigidWorld scene;
	scene.add( sphere( V3{ 0, 0, -90 }, 2100 ) );
	Body dry = sphere( V3{ 270, 0, -90 }, 2100 );
	dry.id = 81;
	scene.add( dry );
	FluidWorld w;
	int samples = 0, edges = 0;
	const auto drain = [&] { w.drainWakeBounds( [&]( const rigid::Bounds& area ) { scene.wake( area ); } ); };
	const auto advance = [&] {
		drain();
		if ( scene.needsStep() ) {
			scene.stepActive( { &floor, 1 }, earth, [&]( Body& b ) {
				++samples;
				w.apply( b, earth );
			} );
			for ( auto id : scene.newlySlept() ) {
				++edges;
				w.sleep( *scene.find( id ) );
			}
		} else
			scene.clearEvents();
		if ( w.needsStep( earth ) )
			w.step( earth );
		drain();
	};
	for ( int i = 0; i < 120; ++i )
		advance();
	require( !scene.needsStep() && edges == 2 && !w.active(), "dry body sleep baseline" );
	require( w.setWater( { &bath, 1 } ), "assign bath" );
	drain();
	require( !scene.find( 80 )->asleep && scene.find( 81 )->asleep, "stream wake escaped water" );
	for ( int i = 0; i < 3600 && ( w.needsStep( earth ) || scene.needsStep() ); ++i )
		advance();
	require( !w.active() && !scene.needsStep() && scene.find( 80 )->asleep && scene.find( 81 )->asleep,
			 "resting water and rigid body woke each other" );
	near( w.balance().displacedM3, volumeM3( dry.shape ), 2.e-9, "rigid sleep lost volume" );
	const int before = samples;
	for ( int i = 0; i < 24; ++i )
		advance();
	require( before == samples && edges == 3, "dormant region still sampling" );
	auto dense = bath;
	dense.densityKgM3 = 2500;
	require( w.setWater( { &dense, 1 } ), "material stream" );
	advance();
	require( !scene.find( 80 )->asleep && scene.find( 80 )->velocityMps.z > 0 && scene.find( 81 )->asleep &&
				 scene.find( 81 )->wetness == 0,
			 "density wake missed or affected dry island" );
	near( w.balance().displacedM3, volumeM3( dry.shape ), 2.e-9, "waking body retained stale footprint" );
}
void responseProfiles() {
	require( resources::FluidResponse::find( water::standard.uuid ) == &water::standard,
			 "water resource lookup" );
	auto d = water::standard.data;
	near( d.viscosityPaS, viscosityPaS, 1.e-10, "reference viscosity" );
	near( d.tensionNm, tensionNm, 1.e-8, "reference tension" );
	near( std::exp( -SimulationTick / d.foamLifetimeS ), .982, 1.e-7, "foam lifetime in seconds" );
	d.viscosityPaS *= 4;
	d.tensionNm *= .5f;
	d.boxSpinDecayPerS = 0;
	d.boxSpinGain = 0;
	d.retentionDepthM = .001f;
	auto key = water::standard.uuid;
	key.bytes[0] ^= 0x80;
	const water::Profile alternate{ key, d };
	FluidWorld w( alternate );
	require( &w.source() == &alternate && w.setWater( { &pool, 1 } ), "water profile binding" );
	auto dry = w;
	auto plain = setup();
	require( dry.digest() != plain.digest() && &dry.source() == &alternate, "fluid snapshot lost resource" );
	for ( auto form : { Geometry::Sphere, Geometry::Box } ) {
		Body b = sphere( V3{ 0, 0, -60 }, 1000, .5f );
		b.shape.kind = form;
		b.angularRadS = { 0, 0, .1f };
		b.velocityMps = { .0004f, 0, 0 };
		Body control = b;
		plain.apply( control, earth );
		w.apply( b, earth );
		if ( form == Geometry::Box ) {
			near( b.angularRadS.z, .1, 1.e-7, "zero box rotation loss" );
			require( control.angularRadS.z < b.angularRadS.z, "box spin response ignored" );
			require( b.velocityMps.x < control.velocityMps.x, "low-Re box ignored viscosity" );
			const auto pressure = [&]( const water::Response& material ) {
				return water::dragKgS( b, -1, 1, V3{ 1, 0, 0 }, 2, 1000, material );
			};
			near( pressure( d ), pressure( water::standard.data ), 0, "box pressure changed with viscosity" );
		} else {
			require( b.angularRadS.z < control.angularRadS.z && b.velocityMps.x < control.velocityMps.x,
					 "rotational or translational viscosity ignored" );
		}
		near( b.velocityMps.z, control.velocityMps.z, 1.e-7, "equal density buoyancy changed" );
		w.step( earth );
		plain.step( earth );
	}
	require( !dry.active() && image( dry ).size() == 1, "copied surface aliased mutable storage" );
	near( water::bedRate( .001f, 1000, d ), 4 * 3.0048, 1.e-5, "alternate bed shear" );
	dry.disturb( {}, { 0, 0, -2 }, 3 );
	dry.step( earth );
	const auto frame = image( dry );
	require( frame.size() > 4 && frame[3].x == 1, "missing alternate wave" );
	const auto carrier = frame[int( frame[3].y ) + 1];
	const float k = carrier.x * 100;
	const auto alternateMode = water::dispersion( k, 2.f, -earth.z, 1000.f, d );
	const float omega = alternateMode.omega;
	require( std::abs( omega - water::dispersion( k, 2.f, -earth.z, 1000.f ).omega ) > .05f,
			 "missing material response" );
	near( carrier.y, .5f * std::numbers::pi_v<float> + omega * SimulationTick, 1.e-6,
		  "resource tension bypassed in packed wave" );

	for ( const water::Profile* profile : { &water::standard, &alternate } ) {
		// A uniform top-up changes storage without current or air entrainment.
		FluidWorld quiet( *profile );
		const FluidBox tank{ 14, { -5, -5, -20 }, { 5, 5, 0 } };
		require( quiet.setWater( { &tank, 1 } ), "one-cell basin" );
		quiet.disturb( {}, {}, 1, .001f );
		quiet.step( earth );
		const auto volumes = quiet.balance();
		near( volumes.rainM3, .01 * profile->data.retentionDepthM, 1.e-10, "ponding limit" );
		near( volumes.rainM3 + volumes.runoffM3, .001, 1.e-10, "ponding ledger" );
		near( quiet.sample( {} ).surfaceCm, 100 * profile->data.retentionDepthM, 2.e-6, "quiet height" );
		require( !quiet.active() && image( quiet ).size() == 1,
				 "still supply entrained foam or prevented sleep" );
	}
	auto malformed = d;
	malformed.viscosityPaS = nanValue;
	require( !water::validResponse( malformed ), "invalid viscosity accepted" );
	malformed = d;
	malformed.minimumWavelengthCm = d.maximumWavelengthCm + 1;
	require( !water::validResponse( malformed ), "inverted wave band accepted" );
	malformed = d;
	malformed.foamLifetimeS = 0;
	const water::Profile broken{ key, malformed };
	try {
		FluidWorld invalid( broken );
		require( false, "zero foam time accepted" );
	} catch ( const std::invalid_argument& ) {
	}
}

void foamResponse() {
	auto d = water::standard.data;
	d.foamLifetimeS = .05f;
	auto key = water::standard.uuid;
	key.bytes[0] ^= 0x40;
	const water::Profile fading{ key, d };
	key.bytes[0] ^= 0x20;
	d.foamGain = 0;
	const water::Profile disabled{ key, d };
	const FluidBox channel{ 12, { -30, -15, -10 }, { 30, 15, 0 } };
	FluidWorld a, b( fading ), c( disabled );
	for ( auto* w : { &a, &b, &c } ) {
		require( w->setWater( { &channel, 1 } ), "foam channel" );
		w->disturb( { -15, 0, 0 }, { 12, 0, 0 }, 4 );
	}
	const auto level = []( const FluidWorld& w ) {
		const auto words = image( w );
		require( words.size() > 5 && words[1].w > 0, "missing water motion" );
		return words[int( words[1].w )].w;
	};
	for ( int step = 0; step < 2; ++step ) {
		for ( auto* w : { &a, &b, &c } )
			w->step( earth );
		near( level( c ), 0, 0, "disabled foam emitted" );
		near( c.sample( { -15, 0, 0 } ).surfaceCm, a.sample( { -15, 0, 0 } ).surfaceCm, 1.e-7,
			  "foam changed liquid mass" );
		if ( step == 0 ) {
			require( level( a ) > 0, "moving water failed to generate foam" );
			near( level( a ), level( b ), 1.e-6, "new foam already aged" );
		} else
			require( level( a ) > level( b ) && level( b ) > 0, "shorter foam life ignored" );
	}
}
void materialRates() {
	near( water::rotationFactor( 0 ), 1, 1.e-7, "creeping rotation" );
	near( water::rotationFactor( 10 ), 1.0692, 1.e-6, "rotation Reynolds 10" );
	near( water::rotationFactor( 100 ), 1.8781, 1.e-6, "rotation Reynolds 100" );
	near( water::rotationFactor( 1.e7f ) / std::sqrt( 1.e7f ), 2.06 / 16., 1.e-5, "boundary layer spin" );
	const Body small = sphere( V3{}, 1000, .5f ), large = sphere( V3{}, 1000, 1 );
	near( water::angularResistance( small, 0, 1, 1000 ) / water::angularResistance( large, 0, 1, 1000 ), 4,
		  1.e-5, "rotation lost radius scaling" );
	near( water::bedRate( .001f, 1000 ), 3.0048, 1.e-6, "millimetre film basal shear" );
	near( water::bedRate( .002f, 1000 ) / water::bedRate( .001f, 1000 ), .25, 1.e-6,
		  "depth averaged friction" );
	constexpr float k = 100, gravity = 9.81f, density = 1000;
	const auto deep = water::dispersion( k, 2, gravity, density );
	// Positive-frequency root of (q^2+1)^2 -4q + omega0^2/(nu k^2)^2 = 0,
	// computed separately with complex Newton, q^2=1+s/(nu k^2).
	near( deep.decayPerS, .01978314859, 1.e-7, "viscous half space attenuation" );
	near( deep.omega, 32.4611128727, 4.e-6, "viscous half space phase" );
	near( deep.groupMps, .184708232283, 2.e-7, "viscous half space derivative" );
	near( 2.e4 * viscosityPaS / density - deep.decayPerS, .00024885141, 1.e-7, "weak loss departure" );
	near( gravity * k + tensionNm * k * k * k / density - deep.omega * deep.omega, .0161510651, .0002,
		  "inviscid frequency departure" );
	const auto film = water::dispersion( k, .001f, gravity, density );
	require( film.decayPerS > deep.decayPerS && film.omega > 0 && film.omega < deep.omega,
			 "finite depth loss" );
	for ( float depth : { .001f, .01f, 2.f } ) {
		const auto centre = water::dispersion( k, depth, gravity, density );
		const auto l = water::dispersion( k - .25f, depth, gravity, density );
		const auto r = water::dispersion( k + .25f, depth, gravity, density );
		near( centre.groupMps, ( r.omega - l.omega ) / .5f, .0001, "packet envelope is not d omega/dk" );
	}
	const auto limit = water::dispersion( k, .0001f, gravity, density );
	require( !limit.omega && !limit.groupMps, "overdamped packet propagated" );
	auto basin = setup();
	basin.disturb( {}, { 0, 0, -2 }, 3 );
	basin.step( earth );
	const auto words = image( basin );
	const auto first = int( words[3].y );
	const auto marker = words[first], carrier = words[first + 1];
	const auto expected = water::dispersion( 100.f * carrier.x, 2.f, -earth.z, 1000.f );
	near( carrier.y, .5f * std::numbers::pi_v<float> + expected.omega * SimulationTick, 1.e-6,
		  "packet phase did not reach GPU field" );
	near( marker.z, 100.f * expected.groupMps * SimulationTick, 1.e-6,
		  "group velocity did not reach GPU field" );
}

namespace rings {
constexpr float dropRadius = .1f;
constexpr float arrival = -5.f * 1000.f * ( 4.f / 3.f ) * std::numbers::pi_v<float> * 1.e-9f;
struct Receipt {
	unsigned count{};
	V4 wave{}, carrier{};
};
Receipt lookup( const Words& words, V2 centre, float waveCm, float low = 0.f, unsigned axis = 0 ) {
	Receipt found{};
	for ( unsigned i = 0; i < unsigned( words[0].x ); ++i ) {
		const auto b = words[1 + 3 * i], d = words[3 + 3 * i];
		if ( b[axis] != low )
			continue;
		require( d.x <= 6, "ring publication exceeded its fixed budget" );
		for ( unsigned j = 0; j < unsigned( d.x ); ++j ) {
			const auto q = words[unsigned( d.y ) + 2 * j], r = words[unsigned( d.y ) + 2 * j + 1];
			if ( simd_distance( centre, b.xy + q.xy ) < .002f &&
				 std::abs( r.x * waveCm - 2.f * std::numbers::pi_v<float> ) < 2.e-5f ) {
				++found.count;
				found.wave = q;
				found.carrier = r;
			}
		}
	}
	return found;
}
uint64_t mix( uint64_t hash, float v ) {
	return ( hash ^ std::bit_cast<uint32_t>( v ) ) * 1099511628211ull;
}
uint64_t hydraulic( uint64_t digest, const Words& words ) {
	for ( unsigned i = 0; i < unsigned( words[0].x ); ++i ) {
		const auto b = words[1 + 3 * i], cells = words[2 + 3 * i];
		if ( !b.w )
			continue;
		for ( unsigned j = 0; j < unsigned( cells.z * cells.w ); ++j ) {
			const V4 c = words[unsigned( b.w ) + j];
			for ( int k = 0; k < 4; ++k )
				digest = mix( digest, c[k] );
		}
	}
	return digest;
}
void contact() {
	auto world = setup();
	const double liquid = world.balance().liquidM3;
	require( world.disturb( V3{}, V3{ 0, 0, arrival }, dropRadius ), "small precursor missed water" );
	world.step( earth );
	require( world.disturb( V3{ 3, 0, 0 }, V3{ 0, 0, -.5f }, 6 ), "body impact missed water" );
	world.step( earth );
	const auto first = image( world );
	const auto precursor = lookup( first, V2{}, 2.5f, -450 );
	const auto impulse = lookup( first, V2{ 3, 0 }, 11, -450 );
	require( precursor.count == 1, "precursor lost its independent support" );
	require( impulse.count == 1, "short precursor consumed longer pressure wave" );
	std::printf( "Pressure distinct %u before, %u at independent wavelength\n", precursor.count,
				 impulse.count );
	near( world.balance().liquidM3, liquid, 1.e-7, "impact changed liquid volume" );
	// Same sign, position and wavelength are one launch. Opposite
	// phase represents a return and must survive independently.
	auto repeated = setup();
	for ( int i = 0; i < 6; ++i )
		require( repeated.disturb( V3{}, V3{ 0, 0, -.1f }, 5 ), "repeated drive" );
	require( repeated.disturb( V3{}, V3{ 0, 0, .1f }, 5 ), "receding launch" );
	repeated.step( earth );
	require( image( repeated )[3].x == 2, "a repeated stroke filled the pressure bank" );
	FluidWorld dry;
	const auto idle = dry.digest();
	require( !dry.disturb( V3{}, V3{ 0, 0, -2 }, 5 ) && dry.digest() == idle && !dry.needsStep( earth ),
			 "dry impact booked a wave" );
}
void body() {
	uint64_t h = 0;
	unsigned count = 0, seen = 0;
	for ( float rho : { 750.f, 1030.f } ) {
		auto shape = pool;
		shape.densityKgM3 = rho;
		const V3 g = earth * ( rho < 800 ? .25f : 1.f );
		auto world = setup( shape );
		const double liquid = world.balance().liquidM3;
		require( world.disturb( V3{}, V3{ 0, 0, arrival }, dropRadius ), "no leading drop" );
		world.step( g );
		RigidWorld rig;
		auto falling = sphere( V3{ 3, 0, 5 }, .5f * rho, 6 );
		falling.velocityMps = V3{ .35f, 0, -3.4f };
		Body& object = rig.add( falling );
		float late = 0;
		for ( int i = 0; i < 2400; ++i ) {
			rig.step( {}, g, [&]( Body& b ) { world.apply( b, g ); } );
			world.step( g );
			const auto q = world.sample( object.positionCm );
			for ( int j = 0; j < 3; ++j ) {
				h = mix( h, q.currentMps[j] );
				h = mix( h, object.velocityMps[j] );
				h = mix( h, object.positionCm[j] );
			}
			h = mix( h, q.surfaceCm );
			if ( !i ) {
				require( object.velocityMps.z > falling.velocityMps.z, "real body had no liquid reaction" );
				const auto frame = image( world );
				const int at = int( frame[3].y );
				for ( int j = 0; j < int( frame[3].x ); ++j )
					seen +=
						std::abs( frame[at + 2 * j + 1].x * 11.f - 2.f * std::numbers::pi_v<float> ) < 2.e-5f;
				h = hydraulic( h, frame );
				++count;
			}
			if ( i >= 2100 )
				late = std::max( late, std::abs( object.positionCm.z - q.surfaceCm ) );
		}
		require( late < 1.5f, "moving contact did not settle" );
		near( world.balance().liquidM3, liquid, 2.e-6, "moving contact retained source mass" );
	}
	std::printf( "Pressure body %u/%u visible on real entry\n", seen, count );
	std::printf( "Pressure hydraulic body %016llx\n", (unsigned long long)h );
	require( seen == count, "wet reaction missing from pressure details" );
}
void crowded() {
	uint64_t h = 0;
	unsigned both = 0, asymmetric = 0, observations = 0;
	for ( int axis = 0; axis < 2; ++axis )
		for ( float sign : { -1.f, 1.f } )
			for ( float rho : { 750.f, 1000.f, 1375.f } ) {
				const auto point = [&]( float x, float y, float z = 0.f ) {
					return axis ? V3{ y, x, z } : V3{ x, y, z };
				};
				std::array<FluidBox, 2> bays{ FluidBox{ 401, point( -240, -150, -100 ), point( 0, 150 ), rho },
											  FluidBox{ 402, point( 0, -150, -100 ), point( 240, 150 ), rho } };
				if ( sign < 0 )
					std::swap( bays[0], bays[1] );
				FluidWorld w;
				require( w.setWater( bays ), "paired reaches rejected" );
				const auto initial = w.balance();
				for ( int i = 0; i < 6; ++i ) {
					const auto p = point( 130 * sign, 35.f * i - 90.f );
					require( w.disturb( p, V3{ 0, 0, -.002f }, dropRadius ), "remote ring" );
				}
				const auto pos = point( -2 * sign, 0 );
				require( w.disturb( pos, V3{ 0, 0, -.11f }, 6 ), "seam arrival" );
				w.step( earth );
				const auto before = w.digest();
				const auto words = image( w );
				require( w.digest() == before, "packing consumed a pressure vote" );
				require( words[0].x == 2, "missing liquid receiver" );
				const auto west = lookup( words, pos.xy, 11, -240, axis );
				const auto east = lookup( words, pos.xy, 11, 0, axis );
				both += west.count == 1 && east.count == 1;
				asymmetric += west.count != east.count;
				if ( west.count && east.count ) {
					require( simd_all( west.wave.zw == east.wave.zw ) &&
								 simd_all( west.carrier == east.carrier ),
							 "shared pressure clock split at outlet" );
				}
				++observations;
				h = hydraulic( h, words );
				const V3 shift{ 967500, -645000, 80 };
				w.shift( shift );
				identical( words, image( w, -shift ), "signed rebase changed pressure support" );
				w.shift( -shift );
				near( w.balance().liquidM3, initial.liquidM3, 1.e-7, "competition changed physical charge" );
			}
	std::printf( "Pressure hydraulic crowded %016llx\n", (unsigned long long)h );
	std::printf( "Pressure shared %u/%u, asymmetric %u\n", both, observations, asymmetric );
	require( asymmetric == 0 && both == observations, "pressure selection split the same wave at a mouth" );
}

void advection() {
	std::array<FluidBox, 6> links{};
	for ( unsigned i = 0; i < links.size(); ++i )
		links[i] = FluidBox{ uint64_t( 98 - i ), V3{ float( i ) * 25, -60, -120 },
							 V3{ float( i + 1 ) * 25, 60, 0 }, 998, V3{ 1.5f, 0, 0 } };
	FluidWorld w;
	require( w.setWater( links ), "drifting reach setup" );
	w.setWind( links[0].currentMps );
	require( w.disturb( V3{ 12.5f, 0, 0 }, V3{ 0, 0, -.6f }, 6 ), "drifting release" );
	for ( int i = 0; i < 60; ++i )
		w.step( earth );
	const auto captured = image( w );
	const auto centre = V2{ 87.5f, 0 };
	const auto found = lookup( captured, centre, 11, 75 );
	require( found.count == 1, "current outran first adjacent chart" );
	std::reverse( links.begin(), links.end() );
	require( w.setWater( links ), "stream reversal" );
	identical( captured, image( w ), "reordering changed advected wake" );
	links[3].densityKgM3 = 1025;
	FluidWorld split;
	require( split.setWater( links ), "density transition" );
	split.setWind( links[0].currentMps );
	require( split.disturb( V3{ 12.5f, 0, 0 }, V3{ 0, 0, -.6f }, 6 ), "density-bound release" );
	for ( int i = 0; i < 60; ++i )
		split.step( earth );
	require( !lookup( image( split ), centre, 11, 75 ).count,
			 "packet transported through density discontinuity" );
	std::printf( "Pressure carried %u from first into fourth chart, density boundary closed\n", found.count );
}

void energy() {
	double largest = 0;
	for ( float lambda : { 2.5f, 5.f, 11.f } )
		for ( float radius : { 0.f, .2f, 3.f, 11.f, 80.f } )
			for ( float height : { .006f, .22f } ) {
				const float k = 2 * std::numbers::pi_v<float> / lambda;
				const double width = 1. / ( .09 * k ), low = std::max( 0., radius - width ),
							 high = radius + width;
				double total = 0;
				constexpr int n = 1024;
				constexpr double tau = 2 * std::numbers::pi;
				const double step = ( high - low ) / n;
				for ( int j = 0; j < n; ++j ) {
					const double r = low + ( j + .5 ) * step, u = ( r - radius ) / width, e = 1 - u * u;
					for ( int s = 0; s < 4; ++s ) {
						const double phase = k * r - .25 * tau * s;
						const double slope =
							-height * k * e * ( e * std::sin( phase ) + .36 * u * std::cos( phase ) );
						total += .25 * step * tau * r * slope * slope;
					}
				}
				const auto exact = water::packetSlopeAreaCm2( k, radius, height );
				largest = std::max( largest, std::abs( exact - total ) / total );
			}
	require( largest < 2.e-6, "integral of annular slope energy disagrees with quadrature" );
	std::printf( "Pressure integral relative error %.9g across 30 phase quadratures\n", largest );
}
void full() {
	std::array<FluidBox, 64> chain{};
	for ( unsigned i = 0; i < chain.size(); ++i )
		chain[i] = FluidBox{ 500 + i, V3{ float( i ) * 24, -48, -120 }, V3{ float( i + 1 ) * 24, 48, 0 } };
	FluidWorld w;
	require( w.setWater( chain ), "full contention chain" );
	const auto volume = w.balance().liquidM3;
	const auto still = w.digest();
	w.step( earth );
	require( still == w.digest() && !w.needsStep( earth ), "stationary chain had visible work" );
	for ( const auto& chart : chain )
		for ( int j = 0; j < 6; ++j )
			require( w.disturb( V3{ chart.lowCm.x + 12, 15.f * j - 37.5f, 0 }, V3{ 0, 0, -.6f }, 6 ),
					 "full chain entry" );
	w.step( earth );
	const auto frame = image( w );
	require( frame[0].x == 64 && frame.size() <= FluidWorld::maxWords, "full pressure packet extent" );
	unsigned claims = 0;
	for ( unsigned i = 0; i < 64; ++i ) {
		const auto detail = frame[3 + 3 * i];
		require( detail.x <= 6, "worst-case pressure list overflow" );
		for ( int j = 0; j < int( detail.x ); ++j ) {
			const auto wave = frame[unsigned( detail.y ) + 2 * j];
			const auto centre = frame[1 + 3 * i].xy + wave.xy;
			const float x = std::floor( centre.x / 24 );
			for ( int n = std::max( 0, int( x ) - 1 ); n <= std::min( 63, int( x ) + 1 ); ++n ) {
				const auto q = lookup( frame, centre, 11, 24.f * n );
				require( q.count == 1, "a constrained packet lost a face or was published twice" );
				++claims;
			}
		}
	}
	require( claims >= 64, "underfilled packet allocation" );
	near( w.balance().liquidM3, volume, 1.e-6, "full contention drifted mass" );
	std::reverse( chain.begin(), chain.end() );
	require( w.setWater( chain ), "full chain owner reversal" );
	identical( frame, image( w ), "reordering owners changed the tie break" );
	std::printf( "Pressure 64 reaches 384 launches %u matched copies %zu words\n", claims, frame.size() );
}

} // namespace rings
void impulseResponse() {
	const auto wave = []( float j ) {
		auto w = setup();
		w.disturb( {}, { 0, 0, j }, .12f );
		w.step( earth );
		const auto words = image( w );
		require( words.size() > 4 && words[3].x == 1, "unsupported packet" );
		const int wave = int( words[3].y );
		return V2{ words[wave].w, words[wave + 1].y };
	};
	const auto a = wave( -.00004f ), b = wave( -.00008f ), c = wave( .00004f );
	near( b.x / a.x, 2, 1.e-5, "single-drop amplitude must scale with momentum" );
	near( a.x, c.x, 1.e-6, "momentum reversal changed packet amplitude" );
	near( a.y - c.y, std::numbers::pi, 1.e-6, "reversed impulse did not reverse first displacement" );
	require( std::cos( a.y ) < 0 && std::cos( c.y ) > 0, "initial packet movement opposes incident momentum" );
}
void travellingSurface() {
	for ( bool vertical : { false, true } ) {
		auto v = [&]( float x, float y, float z ) { return vertical ? V3{ y, x, z } : V3{ x, y, z }; };
		const std::array<FluidBox, 2> pair{ FluidBox{ 204, v( -3599, -61, -100 ), v( 0, 61, 0 ) },
											FluidBox{ 205, v( 0, -61, -100 ), v( 122, 61, 0 ) } };
		FluidWorld f;
		require( f.setWater( pair ), "travelling packet fields" );
		const V3 source = v( -46, 15.25f, 0 );
		f.disturb( source, { 0, 0, -6 }, 5.5f );
		f.step( earth );
		const auto start = image( f );
		require( start[3].x == 1 && ( start[0].x == 1 || start[6].x == 0 ), "ring jumped the seam early" );
		for ( int i = 1; i < 210; ++i )
			f.step( earth );
		const auto words = image( f );
		require( words[0].x == 2 && words[3].x == 1 && words[6].x == 1,
				 "packet was clipped on reaching a neighbouring field" );
		const int a = int( words[3].y ), b = int( words[6].y );
		require( simd_distance( words[1].xy + words[a].xy, words[4].xy + words[b].xy ) < 1.e-4f &&
					 simd_all( words[a].zw == words[b].zw ) && simd_all( words[a + 1] == words[b + 1] ),
				 "wave clock changed at seam" );
		const int axis = vertical ? 1 : 0;
		const auto side = [&]( int i, int edge ) {
			return ( unsigned( words[3 + 3 * i].w ) >> ( 6 * edge ) ) & 63u;
		};
		require( side( 0, axis * 2 + 1 ) == 1 && side( 1, axis * 2 ) == 0 && side( 0, axis * 2 ) == 0 &&
					 side( 1, axis * 2 + 1 ) == 1,
				 "water neighbour table points through a closed bank" );
		const int ga = int( words[1].w ), gb = int( words[4].w );
		require( ga > 0 && gb > 0, "no active long-wave seam" );
		const V4 first =
			words[ga + ( vertical ? ( int( words[2].w ) - 1 ) * 4 + 2 : 3 * int( words[2].z ) - 1 )];
		const V4 second = words[gb + ( vertical ? 2 : 2 * int( words[5].z ) )];
		const float ia = words[2][axis], ib = words[5][axis];
		const auto west = first + ( second - first ) * ( ib / ( ia + ib ) ),
				   east = second + ( first - second ) * ( ia / ( ia + ib ) );
		require( simd_distance( west, east ) < 1.e-6f, "render seam discontinuity" );
		near( west.z, f.sample( v( 0, 15.25f, 0 ) ).surfaceCm, .0001,
			  "render seam waterline disagrees with simulation" );
		auto closed = pair;
		closed[1].lowCm[axis] += 1;
		FluidWorld sealed;
		require( sealed.setWater( closed ), "closed aperture" );
		sealed.disturb( source, { 0, 0, -6 }, 5.5f );
		for ( int i = 0; i < 210; ++i )
			sealed.step( earth );
		require( image( sealed )[0].x == 1 && sealed.sample( v( 20, 0, 0 ) ).surfaceCm == 0,
				 "packet crossed a sealed bank" );
	}
}
void abuse() {
	const FluidBox film{ 4, { -180, -60, -.1f }, { 180, 60, 0 } };
	auto w = setup( film );
	const auto start = w.balance().liquidM3;
	for ( int tick = 0; tick < 240; ++tick ) {
		const float s = ( tick % 2 ) ? 1.f : -1.f;
		w.disturb( { 150 * s, 48 * s, 0 }, { 1.e5f, -1.e5f, -1.e6f }, .1f );
		w.step( V3{ s * 30, 4, -100 } );
		auto b = w.balance();
		require( b.minimumDepthM > 0, "donor overdraft" );
		near( b.liquidM3, start, 5.e-8, "shock changed mass" );
	}
	(void)image( w );
}
struct WaterScreen {
	float lowX{}, highX{};
	bool blocked( V3 p ) const { return p.x >= lowX && p.x <= highX; }
};
void ticks( FluidWorld& w, int n ) {
	for ( int i = 0; i < n; ++i )
		w.step( earth );
}
Words renderWater( const FluidWorld& w, WaterHistory& history, bool cut = false, V3 origin = {} ) {
	Words out( FluidWorld::maxWords );
	const auto used = w.pack( out, origin, &history, cut );
	require( used > 0 && used <= out.size(), "water history overflow" );
	out.resize( used );
	return out;
}
// Decode the public ABI without calling the CPU sampler. Match the
// physical slope left after temporal filtering, before pixel filtering.
water::WindSample sampledWind( const Words& words, int i, V2 p ) {
	const V2 delta = p - words[1 + 3 * i].xy;
	const V4 grid = words[2 + 3 * i], info = words[int( words[0].y ) + i];
	const V2 uv = delta * grid.xy;
	const int x = std::clamp( int( uv.x ), 0, int( grid.z ) - 1 ),
			  y = std::clamp( int( uv.y ), 0, int( grid.w ) - 1 );
	const int first = int( info.x ), n = int( info.y );
	require( first >= 2 + ( n + 1 ) / 2 && n > 0 && n <= water::windModes && first + n <= int( words.size() ),
			 "packed mode extent" );
	const V4 weights = words[first - 1];
	V4 paths{};
	for ( int b = 0; b <= 1; ++b )
		for ( int a = 0; a <= 1; ++a ) {
			const int index = ( y + b ) * ( int( grid.z ) + 1 ) + x + a;
			const uint32_t bits = uint32_t( words[int( info.z ) + index / 4][index % 4] );
			const float fraction = ( 1 - std::abs( uv.x - x - a ) ) * ( 1 - std::abs( uv.y - y - b ) );
			for ( int side = 0; side < 4; ++side )
				paths[side] += fraction * float( ( bits >> ( 6 * side ) ) & 63u );
		}
	water::WindSample signal;
	for ( int j = 0; j < n; ++j ) {
		const V4 m = words[first + j];
		const V4 anchors = words[first - 2 - j / 2];
		const V2 anchor = ( j & 1 ) ? anchors.zw : anchors.xy;
		const auto packet = fluid_filter::packet( m.xy, m.z, anchor, delta );
		const double c = std::cos( std::atan2( double( m.y ), double( m.x ) ) );
		const double angular = c * c * paths[m.x < 0 ? 1 : 0] + ( 1. - c * c ) * paths[m.y < 0 ? 3 : 2];
		const float amplitudeCm = float( std::sqrt( angular / 63. ) ) * m.w;
		signal.slope += packet.slope * amplitudeCm;
		signal.heightCm += amplitudeCm * packet.value;
		signal.variance += .5f * amplitudeCm * amplitudeCm * simd_length_squared( m.xy );
	}
	require( signal.variance <= simd_dot( paths, weights ) * info.w + 1.e-7f, "filter created energy" );
	return signal;
}

// Solve the original complex free-surface equation at a fixed
// viscosity. Independent from the production real-polynomial reduction
// and analytic derivative. Keep the weak-damping error in materialRates.
std::complex<double> deepRoot( double k, double g = gravitySI ) {
	using Z = std::complex<double>;
	const double v = .0010016 * k * k / 1000.;
	const double omega2 = k * ( g + .07274 * k * k / 1000. );
	const double p = omega2 / ( v * v );
	Z q = std::sqrt( Z( 1., std::sqrt( p ) ) );
	for ( int i = 0; i < 12; ++i ) {
		const auto a = q * q + 1.;
		q -= ( a * a - 4. * q + p ) / ( 4. * q * a - 4. );
	}
	const auto a = q * q + 1.;
	require( std::abs( a * a - 4. * q + p ) < 1.e-11 * p, "Reference pole did not converge" );
	return v * ( q * q - 1. );
}
double deepSpeed( double k, double g = gravitySI ) {
	const double delta = k * 1.e-5;
	return ( deepRoot( k + delta, g ).imag() - deepRoot( k - delta, g ).imag() ) / ( 2. * delta );
}
void windForcing() {
	const V3 gust{ 13.f, 3.f, 0.f };
	auto w = setup();
	const auto original = w.digest();
	const auto rev = w.revision();
	w.setWind( { nanValue, 0, 0 } );
	w.setWind( { 0, 0, 13 } );
	ticks( w, 150 );
	require( !w.active() && original == w.digest() && rev == w.revision(), "calm control changed" );
	w.setWind( { 1.25f, 0, 0 } );
	require( !w.needsStep( earth ), "sub-onset wind scheduled work" );
	w.setWind( gust );
	require( w.needsStep( earth ) && !w.active(), "unconsumed wind event missing" );
	int wakes = 0;
	w.drainWakeBounds( []( auto ) {} );
	const auto before = w.balance();
	w.step( earth );
	const auto first = w.windSample( {} );
	ticks( w, 599 );
	auto signal = w.windSample( {} );
	// Closed-form, deep-water check independent of directional splitting,
	// tick accumulation and the integration helper. All four corners of
	// this sample have equal fetch in every direction.
	const double fetchPower = std::round( -63. * std::expm1( -4.5 / 1.8 ) ) / 63.;
	double predictedEnergy = 0, predictedVariance = 0;
	// Enumerate unoriented axes in ascending angular order. A single
	// positive sign contributes per axis after a long steady gust.
	for ( int axis = 0; axis < 8; ++axis ) {
		const int band = axis % 4;
		const double offset = ( band + axis / 4 ) % 2 ? .25 : -.25;
		const double lambdaFraction = std::clamp( ( band + offset ) / 3., 0., 1. );
		const double wavelength = .027 * std::pow( .312 / .027, lambdaFraction );
		const double physicalAngle = std::numbers::pi * ( axis + .5 ) / 8.;
		const double along = 13. * std::cos( physicalAngle ) + 3. * std::sin( physicalAngle );
		const double projected = along * along / 178.;
		const double k = 2 * std::numbers::pi / wavelength;
		const double pressure = gravitySI + .07274 * k * k / 1000;
		const double omega = deepRoot( k ).imag();
		const double growth = .04 * ( .038 * .038 ) * ( 13. * 13. + 3. * 3. ) * k * k / omega;
		const double rate = growth + .16 - 2. * deepRoot( k ).real();
		const double variance = projected * fetchPower * .007 * growth / rate * ( 1. - std::exp( -5. * rate ) );
		predictedVariance += variance;
		predictedEnergy += 1000 * pressure * variance / ( k * k );
	}
	near( signal.energyJm2, predictedEnergy, 3.e-6, "deep-water energy response" );
	near( signal.variance, predictedVariance, 3.e-7, "deep-water slope variance" );

	require( first.energyJm2 > 0 && first.energyJm2 < signal.energyJm2 && signal.variance > 0 &&
				 signal.variance < water::standard.data.windSlopeLimit && simd_length( signal.slope ) < 1 &&
				 std::abs( signal.heightCm ) < 2,
			 "gust did not produce bounded slope energy" );
	w.drainWakeBounds( [&]( auto ) { ++wakes; } );
	require( wakes == 0 && w.sample( {} ).depthCm == 0 && w.balance().liquidM3 == before.liquidM3 &&
				 w.balance().anomalyM3 == 0 && w.balance().displacedM3 == 0,
			 "optical waves moved water mass or woke solid" );
	const auto draw = image( w );
	const auto check = sampledWind( draw, 0, V2{} );
	near( check.variance, signal.variance, 1.e-7, "pack variance" );
	near( check.heightCm, signal.heightCm, 1.e-6, "pack elevation" );
	near( simd_distance( check.slope, signal.slope ), 0, 1.e-6, "pack slope" );
	require( draw[1].w == 0 && draw[3].x == 0, "wind caused long-grid submission" );
	require( w.windSample( { 450, 20, 0 } ).variance == 0 && w.windSample( { 500, 20, 0 } ).variance == 0,
			 "wind leaked through bank" );
	WaterHistory dormant;
	(void)renderWater( w, dormant );
	const auto energy = signal.energyJm2;
	w.setWind( {} );
	int settled = 0;
	while ( w.needsStep( earth ) && settled < 16000 ) {
		const auto last = signal.energyJm2;
		w.step( earth );
		signal = w.windSample( {} );
		require( signal.energyJm2 <= last + 2.e-7f, "wind decay created energy" );
		++settled;
	}
	require( !w.active() && !w.needsStep( earth ) && image( w ).size() == 1 && w.digest() == original,
			 "decayed wind held solver or render buffer" );
	const auto idle = w.revision();
	ticks( w, 50 );
	require( w.revision() == idle, "wind generated steady idle revisions" );
	std::printf( "Wind gust %.6f J/m², %.6f RMS slope, %zu words, asleep after %d ticks\n", energy,
				 std::sqrt( check.variance ), draw.size(), settled );

	// No submission was made while this same reach became dormant.
	// Its old phase cannot be used to filter a newly generated wave.
	w.setWind( gust );
	ticks( w, 3 );
	identical( renderWater( w, dormant ), image( w ), "wind restart inherited stale phases" );
	identical( renderWater( w, dormant ), image( w ), "wind restart drifted on repeated draw" );
	w.setShelter( WaterScreen{ -500, 500 } );
	require( !w.needsStep( earth ), "blocked gust remained scheduled" );
	w.setShelter( WaterScreen{ 600, 610 } );
	ticks( w, 24 );
	identical( renderWater( w, dormant ), image( w ), "reopened water inherited earlier phases" );

	auto covered = setup();
	covered.setShelter( WaterScreen{ -500, 500 } );
	covered.setWind( gust );
	require( !covered.needsStep( earth ), "sheltered reach kept wind clock alive" );
	covered.setShelter( WaterScreen{ -125, 125 } );
	ticks( covered, 300 );
	const V3 west{ -290, 0, 0 }, east{ 290, 0, 0 };
	require( covered.windSample( {} ).variance == 0 && covered.windSample( west ).variance > 0 &&
				 covered.windSample( east ).variance > 0,
			 "bridge and exposed spans not separated" );
	const auto same = covered.revision();
	covered.setShelter( WaterScreen{ -125, 125 } );
	require( covered.revision() == same, "unchanged cover invalidated pack" );
	covered.disturb( {}, { 0, 0, -1 }, 7 );
	covered.step( earth );
	const auto combined = image( covered );
	require( combined[3].x > 0 && combined[1].w > 0 && combined[0].y > 0 &&
				 covered.windSample( {} ).variance == 0,
			 "shelter erased contact packets" );
	covered.setShelter( WaterScreen{ -500, 500 } );
	require( covered.windSample( east ).variance == 0 && image( covered )[0].y == 0 && covered.active(),
			 "shelter change retained wind or cleared physical activity" );

	auto collector = pool;
	collector.lowCm.z = -.1f;
	auto film = setup( collector ), control = film;
	film.setWind( gust );
	require( !film.needsStep( earth ), "collector scheduled wind" );
	film.disturb( {}, { 0, 0, -1 }, 7 );
	control.disturb( {}, { 0, 0, -1 }, 7 );
	ticks( film, 3 );
	ticks( control, 3 );
	identical( image( film ), image( control ), "wind altered a drainage-film impact" );
}

void windLoadBoundary() {
	const V3 gust{ 13, 3, 0 };
	auto calm = setup();
	const auto idle = calm.digest(), changed = calm.revision();
	calm.conditionWind( {}, earth );
	calm.conditionWind( { nanValue, 0, 0 }, earth );
	calm.conditionWind( gust, { 0, 0, nanValue } );
	require( !calm.needsStep( earth ) && calm.digest() == idle && calm.revision() == changed &&
				 image( calm ).size() == 1,
			 "calm or invalid preload changed water" );
	auto established = setup();
	established.drainWakeBounds( []( auto ) {} );
	const auto initial = established.balance();
	established.conditionWind( gust, earth );
	const auto before = established.windSample( {} );
	WaterHistory history;
	const auto packed = renderWater( established, history );
	const auto directory = packed[int( packed[0].y )];
	const auto first = int( directory.x ), n = int( directory.y );
	require( before.energyJm2 > 0 && before.variance > 0 && n > 0 && n <= 8 && packed[1].w == 0,
			 "preload scheduled long waves or had no wind energy" );
	// Derive equilibrium directly from submitted wavelengths and
	// authored physics. No elapsed interval enters this expression.
	double predicted = 0, variance = 0;
	for ( int i = 0; i < n; ++i ) {
		const auto mode = packed[first + i];
		const double k = 100. * simd_length( mode.xy );
		const double growth = .04 * .038 * .038 * 178. * k * k / deepRoot( k ).imag();
		const double rate = growth + .16 - 2. * deepRoot( k ).real();
		const double along = simd_dot( mode.xy, gust.xy ) * 100. / ( k * std::sqrt( 178. ) );
		const double v = .007 * growth / rate * along * along;
		near( .5 * mode.w * mode.w * simd_length_squared( mode.xy ), v, 2.e-8, "loaded directional variance" );
		variance += v;
		predicted += ( 1000. * gravitySI / ( k * k ) + .07274 ) * v;
	}
	near( before.energyJm2, predicted * 58. / 63., 2.e-6, "loaded energy" );
	near( before.variance, variance * 58. / 63., 2.e-7, "loaded variance" );
	near( established.windSample( { 450, 0, 0 } ).energyJm2, 0, 0, "loaded wind at closed bank" );
	near( established.balance().liquidM3, initial.liquidM3, 0, "preload invented liquid" );
	int events = 0;
	established.drainWakeBounds( [&]( auto ) { ++events; } );
	require( events == 0, "slope initialization woke sleepers" );
	// Independent Hessian of the continuously normalized cubic pair.
	// For p=(1-s,s)/|.|, p'=angle' p_perp, so |p''|²=angle''²+angle'⁴.
	// A square pixel sees |h_xx|² + 2|h_xy|² + |h_yy|² in carrier axes.
	const auto square = []( double x ) { return x * x; };
	double firstMoment = 0., secondMoment = 0.;
	constexpr int samples = 8192;
	for ( int i = 0; i < samples; ++i ) {
		const double t = ( i + .5 ) / samples, s = t * t * ( 3. - 2. * t ), ds = 6. * t * ( 1. - t );
		const double norm = square( 1. - s ) + square( s );
		const double theta = ds / norm, curve = ( 6. - 12. * t ) / norm - ( 4. * s - 2. ) * square( theta );
		firstMoment += square( theta ) / samples;
		secondMoment += ( square( curve ) + square( square( theta ) ) ) / samples;
	}
	const auto isotropic = [&]( double axial, double lateral ) {
		const double a = square( axial ), b = square( lateral );
		const double c = 1. - firstMoment * ( a + b );
		return V2{ float( square( c ) + ( 6. * a + 2. * b ) * c * firstMoment +
						  ( square( a ) + square( b ) ) * secondMoment + 2. * a * b * square( firstMoment ) ),
				   float( c + 3. * firstMoment * ( a + b ) ) };
	};
	constexpr double pi = std::numbers::pi;
	const auto sharp = isotropic( .25 / pi, .4 / pi ), broad = isotropic( .5 / pi, .375 );
	near( sharp.x, 1.0935709023, 1.e-7, "prior short-wave aperture" );
	near( broad.x, 2.1376651, 2.e-7, "decimetre aperture" );
	std::printf( "Gravity isotropic mean %.9f %.9f, stop %.9f %.9f\n", sharp.x, broad.x, sharp.y, broad.y );
	unsigned categories = 0;
	float previous = directory.w;
	for ( float sizeCm : { 0.f, .025f, .5f, 1.f, 3.f, 12.f, 50.f } ) {
		float visible = 0;
		for ( int j = 0; j < n; ++j ) {
			const auto m = packed[first + j];
			const auto k2 = simd_length_squared( m.xy );
			const V2 spread =
				fluid_filter::packetSpread( m.xy, V2{ sizeCm, 0 }, V2{ 0, sizeCm }, 2 * sizeCm * sizeCm );
			const bool decimetre = k2 <= square( 2. * pi / 10. );
			categories |= decimetre ? 2u : 1u;
			const auto reference = decimetre ? broad : sharp;
			near( spread.x, reference.x * double( k2 ) * sizeCm * sizeCm, 1.e-6 * ( 1. + spread.x ),
				  "isotropic packet footprint" );
			near( spread.y, reference.y * double( k2 ) * sizeCm * sizeCm, 1.e-6 * ( 1. + spread.y ),
				  "isotropic packet support" );
			const float gain = fluid_filter::packetGain( spread );
			visible += .5f * k2 * m.w * m.w * gain * gain;
		}
		const float missing = std::max( 0.f, directory.w - visible );
		require( visible <= previous + 1.e-7f, "coarser sampling increased slope power" );
		near( visible + missing, directory.w, 1.e-7, "LOD dropped power" );
		previous = visible;
	}
	require( categories == 3u, "loaded spectrum no longer covers both aperture classes" );
	near( previous, 0, 0, "coarsest footprint retained an aliased wave" );
	auto shifted = established;
	const V3 delta{ 960000, -640000, 0 };
	shifted.shift( delta );
	identical( packed, renderWater( shifted, history, false, -delta ), "loaded field changed on rebase" );
	ticks( established, 1 );
	const auto after = established.windSample( {} );
	near( after.energyJm2, before.energyJm2, 1.e-7, "first interval energy jump" );
	require( simd_distance( before.slope, after.slope ) > 1.e-6f, "stationary energy froze phases" );
	const auto live = established.digest();
	established.conditionWind( gust, earth );
	require( live == established.digest(), "repeated preload rewound ongoing wind" );
	auto cold = setup();
	cold.setWind( gust );
	ticks( cold, 1 );
	const double onset = cold.windSample( {} ).energyJm2;
	require( onset > 0 && onset < before.energyJm2, "live gust lost gradual onset" );
	auto body = sphere(), control = body;
	established.apply( body, earth );
	calm.apply( control, earth );
	const V3 received = body.velocityMps * massKg( body );
	require( received.z > 0 && simd_all( body.velocityMps == control.velocityMps ) &&
				 simd_all( body.angularRadS == control.angularRadS ),
			 "optical preload changed contact impulse" );
	const auto covered = [&]( FluidWorld& x, V3 air ) {
		x.conditionWind( air, earth );
		require( !x.needsStep( earth ) && image( x ).size() == 1,
				 "conditioned sheltered film or co-moving water" );
	};
	auto roof = setup();
	roof.setShelter( WaterScreen{ -500, 500 } );
	covered( roof, gust );
	auto box = pool;
	box.lowCm.z = -.1f;
	auto shallow = setup( box );
	covered( shallow, gust );
	box = pool;
	box.currentMps = gust;
	auto current = setup( box );
	covered( current, gust );
	auto lowG = setup();
	lowG.conditionWind( gust, {} );
	const auto tension = lowG.windSample( {} );
	near( tension.energyJm2, tension.variance * .07274, 1.e-8, "loaded gravity inherited stale owner" );
	std::printf( "Wind loaded %.9f J/m2, first %.9f, live onset %.9f, body %.9f Ns, %d LOD waves\n",
				 before.energyJm2, after.energyJm2, onset, received.z, n );
}

void windCrossingWaves() {
	const auto& d = water::standard.data;
	water::WindBasis basis;
	basis.init( d );
	constexpr double turn = 2. * std::numbers::pi;
	const auto omega = []( double k ) { return deepRoot( k ).imag(); };
	int frozenBefore = 0, frozenAfter = 0;
	double fastest = 1.e6, slowest = 0.;
	// In a stationary bath the two-phase cross term has temporal
	// frequency omega1 - omega2. Replaying the old log band in both
	// directions makes that term constant, regardless of phase seeds.
	for ( int b = 0; b < water::windBands; ++b ) {
		const int a = 4 * b, c = a + 1;
		const double oldK = turn / ( .027 * std::pow( .312 / .027, b / 3. ) );
		const auto axisPair = [&]( double p, double q ) { return std::abs( omega( p ) - omega( q ) ); };
		frozenBefore += axisPair( oldK, oldK ) == 0.;
		near( simd_dot( basis.direction[a], basis.direction[c] ), 0, 2.e-7, "axes not orthogonal" );
		const auto wind = ( basis.direction[a] + basis.direction[c] ) * ( 13.f / std::sqrt( 2.f ) );
		water::Wind waves;
		for ( int i = 0; i < SimulationHz; ++i )
			waves.advance( basis, pool, 2, gravitySI, wind, d );
		require( waves.modes <= 8 && waves.variance[a] > 0 && waves.variance[c] > 0,
				 "crossing receiver missing a mode" );
		const auto first = waves.wave( basis, a, 0, 0 ), second = waves.wave( basis, c, 0, 0 );
		const double k1 = 100. * simd_length( first.xy ), k2 = 100. * simd_length( second.xy );
		require( k1 >= turn / d.windLongestM - .0001 && k1 <= turn / d.windShortestM + .0001 &&
					 k2 >= turn / d.windLongestM - .0001 && k2 <= turn / d.windShortestM + .0001,
				 "axis escaped authored spectrum" );
		near( waves.phase[a], omega( k1 ), 2.e-5, "crossing first phase" );
		near( waves.phase[c], omega( k2 ), 2.e-5, "crossing second phase" );
		const double beat = std::abs( waves.phase[a] - waves.phase[c] );
		near( beat, axisPair( k1, k2 ), 3.e-5, "interference frequency" );
		frozenAfter += beat == 0;
		require( beat > 0, "locked diagonal carrier pair" );
		fastest = std::min( fastest, turn / beat );
		slowest = std::max( slowest, turn / beat );
		for ( int sign : { a, c } ) {
			const V2 k = basis.vectorPerCm( sign ), opposite = basis.vectorPerCm( sign + 2 );
			require( simd_all( k == -opposite ), "reverse propagation changed wavelength" );
		}
	}
	require( frozenBefore == 4 && frozenAfter == 0, "cross term remained static" );
	// For a fixed wind magnitude, summing squared directional
	// projections gives A+B cos(2a)+C sin(2a). Recover the harmonic
	// and bound its relative variation for *all* wind directions.
	const auto moments = [&]( double speed ) {
		double vc = 0, vs = 0, de = 0, ec = 0, es = 0, dv = 0;
		for ( int i = 0; i < water::windModes; i += 4 )
			for ( int j = i; j < i + 2; ++j ) {
				const auto k = basis.waveNumberRadM( j );
				const auto vec = basis.direction[j];
				const double growth = .04 * .038 * .038 * speed * speed * double( k ) * k / omega( k );
				const double rate = growth + .16 - 2. * deepRoot( k ).real();
				const double variance = growth / rate * ( 1. - std::exp( -5. * rate ) );
				const double energy = variance * ( 1000. * gravitySI / ( double( k ) * k ) + .07274 );
				const double c = vec.x * vec.x - vec.y * vec.y, s = 2. * vec.x * vec.y;
				dv += variance;
				vc += variance * c;
				vs += variance * s;
				de += energy;
				ec += energy * c;
				es += energy * s;
			}
		return std::array{ std::hypot( vc, vs ) / dv, std::hypot( ec, es ) / de };
	};
	const auto low = moments( 2 ), high = moments( 13. );
	for ( auto e : { low, high } )
		require( e[0] < .05 && e[1] < .15, "excessive directional modulation" );
	std::printf( "Wind coherence %d locked to %d, beat %.6f to %.6f s, relative slope %.6f and %.6f, energy "
				 "%.6f and %.6f\n",
				 frozenBefore, frozenAfter, fastest, slowest, low[0], high[0], low[1], high[1] );
}

void windEnvelope() {
	// Compute the interpolation moment independently. It sets the energy
	// normalization for both core and side bands.
	namespace ff = fluid_filter;
	double slopeMoment = 0., curvatureMoment = 0.;
	for ( int j = 0; j < 4096; ++j ) {
		const double t = ( j + .5 ) / 4096., s = t * t * ( 3. - 2. * t );
		const double rate = 6. * t * ( 1. - t ) / ( s * s + ( 1. - s ) * ( 1. - s ) );
		const double den = s * s + ( 1. - s ) * ( 1. - s );
		const double accel = ( 6. - 12. * t - rate * ( 4. * s - 2. ) * ( 6. * t * ( 1. - t ) ) ) / den;
		slopeMoment += rate * rate / 4096.;
		curvatureMoment += ( rate * rate * rate * rate + accel * accel ) / 4096.;
	}
	near( slopeMoment, ff::gradientPower(), 2.e-7, "wrong interpolation gradient" );
	near( curvatureMoment, ff::curvaturePower(), .00002, "wrong envelope curvature" );
	constexpr auto narrow = ff::shortBand();
	const double a = narrow.group, b = narrow.lateral, c = narrow.carrier;
	near( c * c + slopeMoment * ( a * a + b * b ), 1., 1.e-7, "sidebands changed wave energy" );
	const V2 k{ .8f, .6f };
	double elevation = 0, slope = 0, side = 0;
	float residual = 0;
	for ( int j = 0; j < 32768; ++j ) {
		const V2 anchor{ float( ( j * 911u ) % 1987u ), float( ( j * 167u ) % 1879u ) };
		const float phase = float( j % 4093u ) * .019f;
		const V2 p{ float( j % 229 ) * .461f, float( j % 277 ) * .319f };
		const auto m = ff::packet( k, phase, anchor, p );
		elevation += m.value * m.value;
		slope += simd_length_squared( m.slope );
		const double transverse = simd_dot( m.slope, ff::perpendicular( k ) );
		side += transverse * transverse;
		if ( j < 256 ) {
			const V2 fixed{ 3.25f, 1.125f };
			const auto centre = ff::packet( k, .57f, fixed, p );
			for ( V2 step : { V2{ .015625f, 0 }, V2{ 0, .015625f } } ) {
				const auto ahead = ff::packet( k, .57f, fixed, p + step );
				const auto back = ff::packet( k, .57f, fixed, p - step );
				residual = std::max(
					residual, std::abs( .5f * ( ahead.value - back.value ) - simd_dot( centre.slope, step ) ) /
								  .015625f );
			}
		}
	}
	elevation /= 16384.;
	slope /= 16384.;
	side /= 16384.;
	near( elevation, 1., .025, "biased packet heights" );
	near( slope, 1., .025, "biased packet slopes" );
	near( side, slopeMoment * b * b, .006, "missing directional spread" );
	require( residual < .003f, "inconsistent height and slope" );
	const auto m = ff::packet( k, .1f, V2{ -.25f, -.25f }, {} );
	const auto wrap = ff::packet( k, .1f, V2{ 2047.75f, 2047.75f }, {} );
	near( m.value, wrap.value, 0., "spatial wrap elevation" );
	near( simd_distance( m.slope, wrap.slope ), 0., 0., "spatial wrap gradient" );
	std::printf( "Wave envelope height %.6f, slope %.6f, transverse %.6f, derivative error %.6f\n", elevation,
				 slope, side, residual );
}
void gravityMoments() {
	namespace ff = fluid_filter;
	constexpr auto broad = ff::gravityBand(), narrow = ff::shortBand();
	const V2 k{ .4f, .3f };
	const auto along = simd_normalize( k ), across = ff::perpendicular( along );
	const double I = ff::gradientPower();
	const double share = I * broad.lateral * broad.lateral;
	near( double( broad.carrier ) * broad.carrier + I * broad.group * broad.group + share, 1., 1.e-7,
		  "gravity band changed slope variance" );
	require( ff::band( k ).lateral == broad.lateral && ff::band( V2{ 1, 0 } ).lateral == narrow.lateral,
			 "wavelength classification" );
	double height = 0., axial = 0., side = 0., cross = 0.;
	float derivative = 0;
	constexpr int n = 256;
	for ( int i = 0; i < n; ++i )
		for ( int j = 0; j < n; ++j ) {
			const V2 cell{ float( ( i * 13 + j * 113 ) % 257 ) + ( i + .5f ) / n,
						   float( ( j * 47 + i * 101 ) % 251 ) + ( j + .5f ) / n };
			// Orthogonal phases recover the local second moment directly.
			for ( float phase : { 0.f, .5f * std::numbers::pi_v<float> } ) {
				const auto p = ff::packet( k, phase, cell, {} );
				const double x = simd_dot( p.slope, along ) / simd_length( k );
				const double y = simd_dot( p.slope, across ) / simd_length( k );
				height += double( p.value ) * p.value;
				axial += x * x;
				side += y * y;
				cross += x * y;
			}
		}
	constexpr double scale = 1. / ( n * n );
	near( height * scale, 1, .01, "broad packet height variance" );
	near( ( axial + side ) * scale, 1., .01, "broad packet slope variance" );
	near( side * scale, share, .008, "transverse gravity moment" );
	near( cross * scale, 0., .008, "favoured handedness" );
	const double anisotropy = std::hypot( axial - side, 2 * cross ) / ( axial + side );
	require( anisotropy < .08 && 1. - 2. * I * narrow.lateral * narrow.lateral > .8,
			 "weak gravity directions or changed short control" );
	for ( int i = 0; i < n; ++i ) {
		const V2 anchor{ .25f, -.5f };
		const V2 p{ float( i ) * .125f, float( i % 37 ) * .33f };
		const auto f = ff::packet( k, .625f, anchor, p );
		for ( V2 step : { V2{ .015625f, 0 }, V2{ 0, .015625f } } ) {
			const float a = ff::packet( k, .625f, anchor, p + step ).value;
			const float b = ff::packet( k, .625f, anchor, p - step ).value;
			derivative =
				std::max( derivative, std::abs( .5f * ( a - b ) - simd_dot( f.slope, step ) ) / .015625f );
		}
	}
	require( derivative < .003f, "broad gravity normal does not match its height" );
	std::printf( "Gravity moments height %.6f, slope %.6f, transverse %.6f, anisotropy %.6f, derivative %.6f\n",
				 height * scale, ( axial + side ) * scale, side * scale, anisotropy, derivative );
}

void windPacketTravel() {
	namespace ff = fluid_filter;
	const auto& d = water::standard.data;
	water::WindBasis basis;
	basis.init( d );
	auto flow = pool;
	flow.currentMps = { .14f, -.27f, 0 };
	const V3 breeze{ 2.7f, 10.f, 0 };
	water::Wind still, moving;
	for ( int j = 0; j < 120; ++j ) {
		still.advance( basis, pool, 2, gravitySI, breeze.xy, d );
		moving.advance( basis, flow, 2, gravitySI, breeze.xy + flow.currentMps.xy, d );
	}
	int count = 0;
	float mismatch = 0;
	for ( int i = 0; i < water::windModes; ++i ) {
		if ( !still.variance[i] )
			continue;
		++count;
		const V2 k = basis.vectorPerCm( i );
		const auto mode = still.wave( basis, i, 0, 0 );
		const auto anchor = still.anchor( basis, i, 0, 0 );
		const auto carried = moving.wave( basis, i, 0, 0 );
		const auto offset = moving.anchor( basis, i, 0, 0 );
		const V2 p{ 171.f, -83.f };
		const auto f = ff::packet( mode.xy, mode.z, anchor, p );
		const auto g = ff::packet( carried.xy, carried.z, offset, p + 100.f * flow.currentMps.xy );
		mismatch = std::max( { mismatch, std::abs( f.value - g.value ), simd_distance( f.slope, g.slope ) } );
		// Deep-water d omega/d k at fixed depth.
		const double magnitude = simd_length( k ) * 100.;
		const double speed = deepSpeed( magnitude );
		near( still.group[i], ff::band( k ).group * magnitude * speed, 1.e-5,
			  "packet did not travel at group speed" );
		near( still.cross[i], 0., 0., "false cross current" );
	}
	require( count == 8 && mismatch < .0008f, "fluid transport failed Galilean test" );
	// A current opposing the carrier can leave its phase nearly fixed.
	// Group travel still enters the temporal filter, even at zero drift
	// of the sinusoid itself.
	for ( int i : { 0, 9 } ) {
		const V2 dir = basis.direction[i];
		const float k = basis.waveNumberRadM( i );
		const auto wave = water::dispersion( k, 2, gravitySI, pool.densityKgM3, d );
		const auto band = ff::band( basis.vectorPerCm( i ) );
		flow.currentMps = simd_make_float3( -dir * ( wave.omega / ( band.carrier * k ) ), 0.f );
		water::Wind stalled;
		for ( int j = 0; j < 120; ++j )
			stalled.advance( basis, flow, 2, gravitySI, 13.f * dir, d );
		require( std::abs( stalled.phase[i] ) < 2.e-5 && std::abs( stalled.group[i] ) > 1. &&
					 stalled.shutter[i] > std::numbers::pi,
				 "group aliases through current-cancelled carrier" );
	}
	std::printf( "Wave packet translated error %.8f over %d modes\n", mismatch, count );
}
// Fourier transform of the normalized one-node interpolant. Integrate
// separable slope power on either side of the square pixel's Nyquist
// boundary. Finite support in frequency is a quadrature approximation.
void packetBandLimit() {
	namespace ff = fluid_filter;
	// Broader envelopes have longer slope tails. Extend the integration
	// to ±8π, retaining the original frequency spacing.
	constexpr int count = 256;
	constexpr double radius = 8.;
	struct Bin {
		double omega, weight;
	};
	std::array<Bin, count> spectrum{};
	for ( int i = 0; i < count; ++i ) {
		const double omega = ( 2. * ( i + .5 ) / count - 1. ) * radius * std::numbers::pi;
		double sum = 0.;
		for ( int j = 0; j < count; ++j ) {
			const double t = ( j + .5 ) / count, s = t * t * ( 3. - 2. * t );
			sum += 2. * std::cos( t * omega ) * ( 1. - s ) / std::hypot( s, 1. - s ) / count;
		}
		spectrum[i] = { omega, sum * sum * radius / count };
	}
	const auto outside = [&]( V2 axial, V2 lateral, double a, double b ) {
		double c = std::sqrt( 1. - ff::gradientPower() * ( a * a + b * b ) );
		double all = 0., miss = 0.;
		for ( auto i : spectrum )
			for ( auto j : spectrum ) {
				const double u = c + a * i.omega, v = b * j.omega;
				const double q = i.weight * j.weight * ( u * u + v * v );
				all += q;
				if ( std::abs( u * axial.x + v * lateral.x ) > .5 ||
					 std::abs( u * axial.y + v * lateral.y ) > .5 )
					miss += q;
			}
		near( all, 1., .002, "missing spectral power" );
		return miss / all;
	};
	const auto spread = [&]( V2 axial, V2 lateral ) {
		const float scale = float( water::fullTurn );
		const auto dx = scale * V2{ axial.x, lateral.x }, dy = scale * V2{ axial.y, lateral.y };
		return ff::packetSpread( V2{ 1, 0 }, dx, dy, simd_length_squared( dx ) + simd_length_squared( dy ) );
	};
	// Two visibly coherent old directions seen under foreshortening.
	const V2 p1{ .1215f, .0745f }, q1{ -.0242f, .9397f };
	const V2 p3{ .0685f, .2850f }, q3{ -.0458f, .5585f };
	const auto old = [&]( V2 p, V2 q ) {
		return outside( p, q, 1. / ( 1.75 * water::fullTurn ), 1. / ( .95 * water::fullTurn ) );
	};
	constexpr auto sharp = ff::shortBand(), broad = ff::gravityBand();
	const auto selected = [&]( V2 p, V2 q ) { return outside( p, q, sharp.group, sharp.lateral ); };
	const double x = old( p1, q1 ), y = old( p3, q3 ), u = selected( p1, q1 ), v = selected( p3, q3 );
	require( u < x && v < y && u < .08 && v < .08, "excess unresolved packet sidebands" );
	require( ff::packetGain( spread( p1, q1 ) ) > 0 && ff::packetGain( spread( p3, q3 ) ) > 0,
			 "packet filtering removed visible modes" );
	// This grazing case resolves the central carrier. Its sidebands
	// move across more than the available footprint and must retire.
	const V2 slanted{ .17f, .245f }, perp{ -.035f, 1.07f };
	require( ff::gain( float( water::fullTurn * water::fullTurn ) * simd_length_squared( slanted ) ) > 0 &&
				 ff::packetGain( spread( slanted, perp ) ) == 0,
			 "ignored sideband stop band" );
	require( ff::packetGain( spread( {}, {} ) ) == 1, "point probe filtered" );
	const V2 p4{ .0302967f, -.17998445f }, q4{ .02024362f, .21097867f };
	const V2 p5{ .01346345f, .14031586f }, q5{ -.02014948f, .11970249f };
	const double r = outside( p4, q4, broad.group, broad.lateral );
	const double t = outside( p5, q5, broad.group, broad.lateral );
	require( r < .08 && t < .08, "excess unresolved gravity sidebands" );
	// Repeat the stop tests under yaw, scale and foreshortening. Compare
	// against the earlier narrow packets for physically identical apertures.
	int retired = 0;
	for ( float y : { .05f, .7f, 2.f, 4.f, 8.f } )
		for ( float x : { .13f, 3.f, 6.f } )
			for ( int j = 0; j < 16; ++j ) {
				const float angle = float( j * water::fullTurn / 16. );
				const V2 k{ .5f * std::cos( angle ), .5f * std::sin( angle ) };
				const V2 dx{ x, .1f * y }, dy{ -.5f * x, y };
				const float trace = simd_length_squared( dx ) + simd_length_squared( dy );
				const V2 q{ simd_dot( k, dx ), simd_dot( k, dy ) };
				const float axial = simd_length_squared( q ), all = trace * simd_length_squared( k );
				const auto old = ff::packetAperture( sharp, axial, all );
				const auto actual = ff::packetSpread( k, dx, dy, trace );
				require( std::max( actual.x, actual.y ) >= std::max( old.x, old.y ),
						 "broadened packet relaxed Nyquist" );
				if ( !ff::packetGain( old ) ) {
					++retired;
					require( !ff::packetGain( actual ), "unresolved wave returned at a grazing angle" );
				}
			}
	require( retired > 0, "missing oblique retirements" );
	std::printf( "Wave projected tail %.6f to %.6f, %.6f to %.6f\n", x, u, y, v );
	std::printf( "Gravity projected tail %.6f %.6f, %d previous retirements preserved\n", r, t, retired );
}

void windPacketProjection() {
	namespace ff = fluid_filter;
	// Local linearization on a horizontal plane. Two view footprints
	// from the quay and one independently pitched, rotated camera.
	struct View {
		double x, y, pitch, h, f, yaw;
	};
	constexpr View views[] = { { 2474, 1166, .128, 208.3364, 3840, 0. },
							   { 2376, 1098, .128, 208.3364, 3840, 0. },
							   { 1230, 1368, .255, 173., 3010, .57 } };
	water::WindBasis basis;
	basis.init( water::standard.data );
	// The directional imbalance of the slope tensor is independent of
	// yaw and of the magnitude of a mode. Compare the same normalized
	// aperture with its short-band envelope, before lighting.
	struct Moment {
		double xx{}, xy{}, yy{};
		void add( V2 v ) {
			xx += v.x * v.x;
			xy += v.x * v.y;
			yy += v.y * v.y;
		}
		double imbalance() const { return std::hypot( xx - yy, 2. * xy ) / ( xx + yy ); }
	};
	double oldTotal = 0., newTotal = 0., narrowTotal = 0., broadTotal = 0.;
	int samples = 0, angular = 0;
	for ( auto v : views ) {
		const double R = ( v.x - 1920 ) / v.f, T = ( 1080 - v.y ) / v.f, C = std::cos( v.pitch );
		const double D = std::sin( v.pitch ) - C * T, scale = v.h / v.f / D;
		const V2 forward{ float( std::cos( v.yaw ) ), float( std::sin( v.yaw ) ) };
		const V2 right = ff::perpendicular( forward );
		const V2 dx = right * float( scale ), dy = -float( scale / D ) * ( forward + float( R * C ) * right );
		const float trace = simd_length_squared( dx ) + simd_length_squared( dy );
		for ( int j = 0; j < 8; ++j ) {
			const int mode = ( j / 2 ) * 4 + j % 2;
			const V2 k = basis.vectorPerCm( mode );
			const double u = simd_dot( k, dx ), w = simd_dot( k, dy );
			const V2 spread = ff::packetSpread( k, dx, dy, trace );
			const auto gain = ff::packetGain( spread );
			const V2 origin{ float( j ) * 1.43f + .32f, float( j ) * 2.27f - .44f };
			if ( ff::band( k ).group == ff::gravityBand().group ) {
				Moment before{}, after{};
				for ( int iy = -64; iy < 64; ++iy )
					for ( int ix = -64; ix < 64; ++ix ) {
						const V2 p = dx * float( ix ) + dy * float( iy );
						// Scaling k and 1/p by the same power of two
						// leaves nominal phase unchanged. It selects the
						// original narrow support in the control.
						before.add( ff::packet( k * 8.f, .27f, origin, p * .125f ).slope );
						after.add( ff::packet( k, .27f, origin, p ).slope );
					}
				require( before.imbalance() > .75 && after.imbalance() < .4 && gain > 0,
						 "coherent gravity rows survived or were hidden by filtering" );
				narrowTotal += before.imbalance();
				broadTotal += after.imbalance();
				++angular;
			}
			if ( gain < .1f || u * u + w * w < .1 )
				continue;
			double a = 0, b = 0, x = 0, y = 0, ac = 0, bc = 0, total = 0.;
			const V2 direction = simd_normalize( k ) / simd_length( k );
			for ( int iy = -64; iy < 64; ++iy ) {
				const double wy = .5 + .5 * std::cos( water::fullTurn * iy / 128. );
				for ( int ix = -64; ix < 64; ++ix ) {
					const double weight = wy * ( .5 + .5 * std::cos( water::fullTurn * ix / 128. ) );
					const V2 p = dx * float( ix ) + dy * float( iy );
					const double phase = simd_dot( k, p );
					const double old = -std::sin( phase );
					const auto packet = ff::packet( k, .27f, origin, p );
					const double updated = simd_dot( direction, packet.slope );
					const double re = weight * std::cos( phase ), im = weight * std::sin( phase );
					a += old * re;
					b += old * im;
					x += updated * re;
					y += updated * im;
					ac += weight * updated * std::cos( phase * ff::band( k ).carrier );
					bc += weight * updated * std::sin( phase * ff::band( k ).carrier );
					total += weight;
				}
			}
			const double old = 2. * std::hypot( a, b ) / total;
			const double corrected = 2. * std::max( std::hypot( x, y ), std::hypot( ac, bc ) ) / total;
			near( old, 1., .01, "control lost plane coherence" );
			oldTotal += old * old;
			newTotal += corrected * corrected;
			++samples;
			if ( v.yaw == 0 && ( j == 1 || j == 3 || j == 5 ) )
				std::printf( "Wave footprint %.0f %.0f %d projected %.5f %.5f old %.5f packet %.5f gain %.5f\n",
							 v.x, v.y, j, u / water::fullTurn, w / water::fullTurn, old, corrected, gain );
		}
	}
	require( samples >= 8 && newTotal < .25 * oldTotal, "packet left a coherent lattice" );
	require( angular == 12 && broadTotal < .25 * narrowTotal, "gravity angular support" );
	std::printf( "Gravity projected imbalance %.6f to %.6f over %d windows\n", narrowTotal / angular,
				 broadTotal / angular, angular );
	std::printf( "Wave coherent amplitude %.6f over %d visible oblique modes\n",
				 std::sqrt( newTotal / oldTotal ), samples );
}

void windCurrentAndSeams() {
	auto flow = pool;
	flow.currentMps = { 3, 0, 0 };
	auto moving = setup( flow ), still = setup();
	moving.setWind( flow.currentMps );
	require( !moving.needsStep( earth ), "co-moving air generated waves" );
	moving.setWind( { -4, 1, 0 } );
	still.setWind( { -7, 1, 0 } );
	ticks( moving, 64 );
	ticks( still, 64 );
	near( moving.windSample( {} ).variance, still.windSample( {} ).variance, 1.e-8,
		  "shear variance changed under translation" );
	auto a = image( moving ), b = image( still );
	const int first = int( a[int( a[0].y )].x );
	require( a.size() == b.size(), "sheared water mode count" );
	for ( int i = first; i < int( a.size() ); ++i ) {
		const float doppler = fluid_filter::band( a[i].xy ).carrier * a[i].x * 300.f * 64.f * SimulationTick;
		near( std::remainder( double( a[i].z - b[i].z + doppler ), water::fullTurn ), 0, .00008,
			  "Doppler sign" );
	}

	const FluidBox l{ 101, { 0, 1750, -257 }, { 5000, 3320, -57 } },
		r{ 102, { 5000, 1750, -257 }, { 10000, 3320, -57 } };
	const std::array<FluidBox, 2> reaches{ r, l };
	auto stream = setup( l );
	stream.setWind( { 8, 3, 0 } );
	ticks( stream, 143 );
	require( stream.setWater( reaches ), "wind stream expansion" );
	ticks( stream, 10 );
	const V2 seam{ 5000, 2800 };
	const auto packed = image( stream );
	const auto left = sampledWind( packed, 0, seam ), right = sampledWind( packed, 1, seam );
	require( left.variance > 0 && right.variance > 0, "bank at an open mouth" );
	near( left.variance, right.variance, 1.e-6, "wind exposure jump" );
	near( simd_distance( left.slope, right.slope ), 0, .0003, "spatial phase jump" );
	auto shifted = stream;
	const V3 delta{ -960000, 5000, -1000 };
	shifted.shift( delta );
	identical( image( shifted, -delta ), packed, "render-origin discontinuity" );
	ticks( shifted, 6 );
	ticks( stream, 6 );
	shifted.shift( -delta );
	require( shifted.digest() == stream.digest(), "wind replay diverged on shift" );
	// Reverse stream order and add more than one new reach. A one-pass
	// neighbour copy would leave the first reach on a different clock.
	auto leftmost = l;
	leftmost.id = 99;
	leftmost.lowCm.x -= 5000;
	leftmost.highCm.x -= 5000;
	auto upstream = setup( r );
	upstream.setWind( { 8, 3, 0 } );
	ticks( upstream, 143 );
	std::array<FluidBox, 3> added{ r, l, leftmost };
	require( upstream.setWater( added ), "reverse wind stream" );
	ticks( upstream, 10 );
	const auto back = image( upstream );
	const auto firstReach = sampledWind( back, 0, V2{ 0, 2800 } ),
			   secondReach = sampledWind( back, 1, V2{ 0, 2800 } );
	require( firstReach.variance > 0, "uninitialized upstream carrier" );
	near( firstReach.variance, secondReach.variance, 1.e-7, "upstream energy jump" );
	near( simd_distance( firstReach.slope, secondReach.slope ), 0, .0003, "upstream carrier drift" );
	auto unresolved = setup();
	unresolved.setWind( { std::nextafter( water::standard.data.windOnsetMps, 3.f ), 0, 0 } );
	unresolved.step( earth );
	require( !unresolved.needsStep( earth ), "subthreshold energy held solver awake" );
	unresolved.setWind( { 4, 0, 0 } );
	unresolved.step( earth );
	require( unresolved.active(), "wind crossing failed to reactivate" );
	auto varied = stream;
	for ( int i = 0; i < 600; ++i ) {
		const V3 gust{ 13 * std::cos( .019f * i ), 13 * std::sin( .019f * i ), 0 };
		varied.setWind( gust );
		varied.step( earth );
		const auto s = varied.windSample( { 1400, 2535, -57 } );
		require( s.variance > 0 && s.variance <= water::standard.data.windSlopeLimit &&
					 simd_length( s.slope ) < 1.f,
				 "turning wind exceeded bounded projection" );
	}
	require( shifted.digest() == stream.digest(), "wind state shared across replay copy" );
	near( stream.balance().anomalyM3, 0, 0, "river wind displaced water" );
}

constexpr FluidBox gravityChannel{ 707, { -2500, -785, -200 }, { 2500, 785, 0 } };
constexpr V3 gravityAir{ 12, 0, 0 };
constexpr WaterScreen bridgeRoof{ -202.5f, 202.5f };
V4 gravityHeader( const Words& words, unsigned reach ) {
	require( words.size() > 1 && reach < unsigned( words[0].x ) && words[0].w < 0,
			 "missing gravity descriptor" );
	const auto extension = words.at( size_t( -words[0].w ) );
	require( extension.y > 0, "missing gravity directory" );
	const auto info = words.at( size_t( extension.y ) + reach );
	if ( info.y > 0 )
		require( info.x > info.z && info.z > extension.y && info.y <= water::gravityModes &&
					 size_t( info.x + 2 * info.y ) <= words.size(),
				 "gravity offset or count" );
	return info;
}
fluid_gravity::Sample packedGravity( const Words& words, unsigned reach, V2 p, bool geometry = false,
									 V2 dx = {}, V2 dy = {} ) {
	const auto info = gravityHeader( words, reach );
	return fluid_gravity::sample( words.data(), info, p - words.at( 1 + 3 * reach ).xy,
								  words.at( 2 + 3 * reach ), dx, dy, geometry );
}
void gravityStorage() {
	using namespace water;
	auto invalid = citySea.data;
	invalid.fetchLimitM = 64;
	require( !validSea( invalid ), "out of range fetch index" );
	invalid = citySea.data;
	invalid.upperM = invalid.lowerM;
	require( !validSea( invalid ), "collapsed gravity wavelengths" );
	const GravityBasis b;
	require( b.axis[0].mesh == 0 && b.axis[2].mesh > 0 && b.axis[3].mesh > 0,
			 "24 cm mesh admitted two-sample wave or retired resolved wave" );
	for ( unsigned idx = 0; idx < gravityModes; ++idx ) {
		const auto& a = b.axis[idx];
		const auto& reverse = b.axis[( idx + 4u ) % 8u];
		near( simd_length( a.direction ), 1, 1.e-6, "non-unit incident direction" );
		near( simd_length( a.direction + reverse.direction ), 0, 0, "reverse altered basis" );
		near( a.lengthM, reverse.lengthM, 0, "reverse retuned wavelength" );
		const double tau = 2. * std::numbers::pi;
		near( simd_length( a.kPerCm ) * a.lengthM * 100., tau, 2.e-6, "centimetre conversion" );
		const double U = 8., g = 9.81, F = 20.5;
		const double fit = 16. * std::pow( g * F / ( U * U ), -.35 );
		const double intrinsic = fit * g / U;
		const double length = tau * g / ( intrinsic * intrinsic );
		// Compare the fit with the measured 16.1 rad/m peak at W=8 m/s.
		// The fit spans experiments and need not pass through this point.
		require( std::abs( length - tau / 16.1 ) < .05, "peak left laboratory neighbourhood" );
		GravityWave q{};
		q.power = .0004f;
		q.shape = .625f * float( std::pow( a.lengthM * 256. / tau * std::pow( g / ( U * U ), .3 ), 2 ) );
		auto wave = dispersion( a.k, 2.f, 9.81f, 1000.f );
		q.loss = standard.data.windMixPerS + 2 * wave.decayPerS;
		q.groundMps = wave.groupMps;
		q.frontM = 20;
		const double ratio = std::sqrt( a.lengthM / length );
		near( q.incident( 41, b ), std::sqrt( std::exp( -1.25 * std::pow( ratio, 4 ) ) ), 2.e-6,
			  "frequency to slope shoulder" );
		near( q.incident( 20, b ), 0, 0, "under-supported local storm" );
		const double T = q.transmission( 16, a );
		near( q.transmission( 32, a ), T * T, 2.e-7, "split bridge amplitude" );
		near( T * T, std::exp( -2. * q.loss / wave.groupMps ), 2.e-7, "power to amplitude loss" );
		GravityLookup table;
		table.make( q, b, a );
		for ( unsigned k = 0; k < gravityBins; ++k ) {
			const unsigned shift = 8u * a.side;
			const GravityFetch f{ k << shift, ( ( 5 * k + 1 ) % gravityBins ) << shift };
			require( q.codeAt( f, b, a ) == table.codeAt( f ), "pack lookup changed node amplitude" );
		}
	}
	const auto noPage = fluid_gravity::sample( nullptr, V4{}, V2{}, V4{}, V2{}, V2{}, false );
	require( noPage.heightCm == 0 && noPage.variance == 0 && noPage.missing == 0 &&
				 simd_all( noPage.slope == V2{} ),
			 "absent gravity dereferenced page" );
	auto small = setup();
	small.conditionWind( gravityAir, earth );
	require( small.windSample( {} ).variance > 0 && small.gravitySample( {} ).variance == 0 &&
				 small.gravityEnvelopeCm() == 0,
			 "short basin invented a long wave" );
	auto thin = gravityChannel;
	thin.lowCm.z = -.1f;
	auto film = setup( thin );
	film.conditionWind( gravityAir, earth );
	require( !film.needsStep( earth ) && film.gravitySample( {} ).variance == 0,
			 "paving film admitted gravity mode" );
	auto scaled = setup( gravityChannel );
	scaled.conditionWind( { 4, 0, 0 }, earth );
	require( scaled.windSample( {} ).variance > 0 && scaled.gravitySample( {} ).variance == 0,
			 "substorm source" );
	std::printf( "Gravity mode bounds %u to %u words, fetch %zu bytes, wave history %zu bytes\n",
				 unsigned( FluidWorld::maxGravityWords ), unsigned( FluidWorld::maxWords ),
				 sizeof( GravityFetch ), sizeof( WaterHistory ) );
}

void gravityBridge() {
	const auto p = V3{ -540, 0, 0 };
	auto w = setup( gravityChannel );
	const auto balance = w.balance();
	w.setShelter( bridgeRoof );
	w.conditionWind( {}, earth );
	require( !w.needsStep( earth ) && !w.active() && w.gravitySample( {} ).variance == 0, "calm bridge moved" );
	w.conditionWind( gravityAir, earth );
	auto open = w.gravitySample( p ), under = w.gravitySample( {} );
	require( open.variance > 0 && under.variance > 0 && under.variance < open.variance &&
				 w.windSample( {} ).variance > 0 && w.windSample( {} ).variance < w.windSample( p ).variance,
			 "wave support did not attenuate into the shelter" );
	near( w.sample( {} ).surfaceCm, 0, 0, "subgrid waves displaced reservoir" );
	near( w.balance().liquidM3, balance.liquidM3, 0, "conditioned wave added water" );
	for ( int i = 0; i < 64; ++i ) {
		const float x = -2430.f + i * 76.f;
		const V3 site{ x, 18, 0 };
		const auto sample = w.gravitySample( site );
		require( sample.variance >= 0 && sample.variance + w.windSample( site ).variance <=
											 water::standard.data.windSlopeLimit + 1.e-7,
				 "double wind slope budget" );
	}
	auto opposing = gravityChannel;
	opposing.currentMps = { -.8f, 0, 0 };
	auto against = setup( opposing );
	against.setShelter( bridgeRoof );
	against.conditionWind( gravityAir + opposing.currentMps, earth );
	near( against.gravitySample( p ).variance, open.variance, 3.e-8, "matched shear changed exposed energy" );
	near( against.gravitySample( {} ).variance, 0, 0, "blocked train proceeded against current" );
	opposing.currentMps = { .5f, 0, 0 };
	auto following = setup( opposing );
	following.setShelter( bridgeRoof );
	following.conditionWind( gravityAir + opposing.currentMps, earth );
	require( following.gravitySample( {} ).variance > under.variance,
			 "positive transport did not shorten crossing" );
	auto cold = setup( gravityChannel );
	cold.setShelter( bridgeRoof );
	cold.setWind( gravityAir );
	ticks( cold, 2 );
	require( cold.gravitySample( p ).variance > 0 && cold.gravitySample( {} ).variance == 0,
			 "cold arrival teleported into shadow" );
	ticks( cold, 1200 );
	require( cold.gravitySample( {} ).variance > 0, "incoming signal never crossed shadow" );
	auto sheltered = setup( gravityChannel );
	sheltered.setShelter( WaterScreen{ -3000, 3000 } );
	sheltered.conditionWind( gravityAir, earth );
	sheltered.setRain( .01f );
	require( !sheltered.needsStep( earth ) && sheltered.gravitySample( {} ).variance == 0,
			 "isolated roof generated storm" );
	cold.setWind( {} );
	ticks( cold, 1 );
	require( cold.gravitySample( p ).variance > 0, "removed wave at wind stop" );
	ticks( cold, 14400 );
	require( !cold.needsStep( earth ) && !cold.active() && cold.gravityEnvelopeCm() == 0,
			 "dormant storm scheduled global work" );
	const auto stable = cold.digest();
	cold.step( earth );
	require( stable == cold.digest(), "idle water changed after storm" );
	std::printf( "Gravity bridge open %.9g under %.9g following %.9g opposed %.9g J/m2\n", open.energyJm2,
				 under.energyJm2, following.gravitySample( {} ).energyJm2,
				 against.gravitySample( {} ).energyJm2 );
}

void gravityPages() {
	auto w = setup( gravityChannel );
	w.setShelter( bridgeRoof );
	w.conditionWind( gravityAir, earth );
	w.setRain( .01f );
	ticks( w, 4 );
	const auto before = w.digest();
	const auto revision = w.revision();
	const auto raw = image( w );
	const auto d = gravityHeader( raw, 0 );
	const auto extra = raw.at( size_t( -raw[0].w ) );
	require( extra.x > 0 && extra.x < -raw[0].w && raw.at( size_t( extra.x ) ).z == water::rainIntervals,
			 "lost compact rain clock" );
	require( raw[0].z > 0 && raw.at( size_t( raw[0].z ) + 3 ).x > 0, "lost partial rain coverage" );
	require( w.rainSample( {} ).fluxKgM2s == 0 && w.rainSample( { -540, 0, 0 } ).fluxKgM2s > 0,
			 "bridge admitted direct rainfall" );
	const auto balance = w.balance();
	near( balance.incidentM3, .01 * balance.exposedM2 * SimulationTick * 4. / 1000., 1.e-9,
		  "gravity changed liquid supply" );
	WaterHistory history;
	identical( raw, renderWater( w, history ), "first long exposure filtered" );
	identical( raw, renderWater( w, history ), "zero-interval long exposure changed" );
	double maxDerivative = 0, peak = 0, total = 0;
	int n = 0;
	for ( int y = -8; y <= 8; ++y )
		for ( int x = -9; x <= 9; ++x ) {
			const auto p = V3{ 264.3f * x + 1.27f, 93.1f * y - 1.8f, 0 };
			for ( bool mesh : { true, false } ) {
				const auto q = packedGravity( raw, 0, p.xy, mesh );
				const auto local = w.gravitySample( p, mesh );
				near( q.heightCm, local.heightCm, 2.e-6, "gravity CPU height mismatch" );
				near( simd_distance( q.slope, local.slope ), 0, 1.e-6, "gravity CPU derivative mismatch" );
				near( q.variance, local.variance, 1.e-8, "gravity CPU power mismatch" );
				near( q.heightVarianceCm2 * .981 + q.variance * tensionNm, local.energyJm2, 3.e-7,
					  "gravity energy units" );
				require( q.missing >= 0 && q.missing <= q.variance, "invalid unresolved share" );
				if ( mesh ) {
					require( std::abs( q.heightCm ) <= d.w && d.w <= w.gravityEnvelopeCm(),
							 "gravity displaced beyond bounds" );
					peak = std::max( peak, std::abs( double( q.heightCm ) ) );
				} else {
					near( q.missing, 0, 0, "unfiltered sample rejected energy" );
					const auto far = packedGravity( raw, 0, p.xy, false, V2{ 400, 0 }, V2{ 0, 400 } );
					near( far.missing, q.variance, 1.e-8, "long-wave tail vanished" );
					require( far.heightCm == 0 && simd_all( far.slope == V2{} ),
							 "long mode leaked at coarse LOD" );
					total += q.heightVarianceCm2;
					++n;
				}
				for ( int axis = 0; axis < 2; ++axis ) {
					V2 step{};
					step[axis] = .12f;
					const V2 lo = p.xy - step, hi = p.xy + step;
					const double diff = ( packedGravity( raw, 0, hi, mesh ).heightCm -
										  packedGravity( raw, 0, lo, mesh ).heightCm ) /
										( hi[axis] - lo[axis] );
					maxDerivative = std::max( maxDerivative, std::abs( diff - q.slope[axis] ) );
				}
			}
		}
	require( peak > 0 && total > 0 && maxDerivative < .0005, "gravity phase or coverage derivative" );
	require( before == w.digest() && revision == w.revision(), "gravity GPU query changed state" );
	const auto offset = V3{ 960000, -640000, 0 };
	auto shifted = w;
	shifted.shift( offset );
	identical( raw, image( shifted, -offset ), "gravity origin jump" );
	ticks( w, 12 );
	auto other = history;
	auto tiny = raw;
	tiny.pop_back();
	require( !w.pack( tiny, {}, &history, true ), "short gravity page accepted" );
	const auto submitted = renderWater( w, history );
	identical( submitted, renderWater( w, other ), "short gravity page consumed history" );
	identical( submitted, renderWater( w, history ), "repeat changed gravity history" );
	const auto f = gravityHeader( submitted, 0 );
	bool softened = false;
	for ( unsigned j = 0; j < unsigned( f.y ); ++j ) {
		const auto gain = submitted.at( unsigned( f.x ) + 2 * j + 1 ).w;
		require( gain >= 0 && gain <= 1, "invalid long shutter" );
		softened |= gain > 0 && gain < 1;
	}
	require( softened, "skipped intervals absent from gravity filter" );
	ticks( w, 100 );
	const auto delayed = renderWater( w, history );
	const auto e = gravityHeader( delayed, 0 );
	for ( unsigned j = 0; j < unsigned( e.y ); ++j )
		near( delayed.at( unsigned( e.x ) + 2 * j + 1 ).w, 0, 0,
			  "under-sampled gravity returned across frame gap" );
	identical( renderWater( w, history, true ), image( w ), "gravity cut retained old shutter" );
	std::printf( "Gravity page %zu words, %u modes, peak geometry %.6g cm bound %.6g cm, height RMS %.6g mm, "
				 "slope error %.7g\n",
				 raw.size(), unsigned( d.y ), peak, d.w, 10. * std::sqrt( total / n ), maxDerivative );
}

void gravityConnections() {
	FluidBox west = gravityChannel, east = gravityChannel;
	west.highCm.x = 0;
	east.lowCm.x = 0;
	++east.id;
	auto w = setup( east );
	w.conditionWind( gravityAir, earth );
	ticks( w, 60 );
	const std::array<FluidBox, 2> pair{ east, west };
	require( w.setWater( pair ), "signed gravity reach expansion" );
	w.setShelter( bridgeRoof );
	for ( int frame = 0; frame < 2; ++frame ) {
		const auto page = image( w );
		for ( int j = -7; j <= 7; ++j )
			for ( bool mesh : { true, false } ) {
				const V2 p{ 0, 100.f * j };
				const auto a = packedGravity( page, 0, p, mesh );
				const auto b = packedGravity( page, 1, p, mesh );
				require( a.variance > 0, "signed mouth became a closed shore" );
				near( a.variance, b.variance, 3.e-7, "long energy seam" );
				near( a.heightCm, b.heightCm, .0001, "long height seam" );
				near( simd_distance( a.slope, b.slope ), 0, .0001, "long slope seam" );
			}
		ticks( w, 4 );
	}
	const auto conserved = w.balance();
	auto clone = w;
	for ( int i = 0; i < 480; ++i ) {
		const V3 wind{ 13.f * std::cos( .019f * i ), 13.f * std::sin( .019f * i ), 0 };
		w.setWind( wind );
		w.step( earth );
		clone.setWind( wind );
		clone.step( earth );
		const auto p = V3{ 1150, -100, 0 };
		const auto q = w.gravitySample( p );
		require( q.variance >= 0 &&
					 q.variance + w.windSample( p ).variance <= water::standard.data.windSlopeLimit + 1.e-7,
				 "turning gust exceeded common slope budget" );
	}
	require( w.digest() == clone.digest(), "gravity replay drifted" );
	identical( image( w ), image( clone ), "packed gust replay drifted" );
	near( w.balance().liquidM3, conserved.liquidM3, 0, "turning storm added water" );
	const auto page = image( w );
	const auto d = gravityHeader( page, 0 );
	require( d.y > 4, "no surviving reverse modes under turning wind" );
	east.currentMps = { 1, 0, 0 };
	const std::array<FluidBox, 2> split{ west, east };
	require( w.setWater( split ), "current discontinuity" );
	ticks( w, 1 );
	near( w.gravitySample( {} ).variance, 0, 1.e-8, "unresolved current step joined two spectra" );
	w.setShelter( WaterScreen{ -2600, 2600 } );
	require( !w.needsStep( earth ) && w.gravitySample( {} ).variance == 0,
			 "full cover retained detached modes" );
	std::printf( "Gravity seam 2 reaches, retained %u directions through gust, no volume change\n",
				 unsigned( d.y ) );
}

void incidentTheory() {
	using namespace water;
	WindBasis b;
	b.init( standard.data );
	Wind one;
	one.restoringGravity = 9.81f;
	one.total = one.variance[0] = .006f;
	const auto dir = b.direction[0];
	one.cardinal = V4{ dir.x * dir.x, 0, dir.y * dir.y, 0 };
	Incident clock;
	clock.advance<true>( one, b, pool, standard.data, 2.f );
	IncidentFetch fetch;
	fetch.init( standard.data, 6.3f );
	const IncidentSignal q{ clock, one, b, fetch };
	const double k = b.k[0];
	const double group = deepSpeed( k, 9.81 );
	const double beta = .16 - 2. * deepRoot( k, 9.81 ).real();
	const auto expected = [&]( double distance ) { return std::exp( -distance * beta / ( group * dir.x ) ); };
	near( q.power( 0, 8 ), expected( 1. ), 2.e-6, "advection loss must use power" );
	near( q.power( 0, 8 ), std::pow( q.power( 0, 4 ), 2 ), 2.e-7, "attenuation depended on path subdivision" );
	near( q.power( 1, 8 ), 0, 0, "reflection without material" );
	IncidentPage page;
	for ( unsigned side = 0; side < 4; ++side )
		for ( unsigned i = 0; i < gravityBins; ++i ) {
			const unsigned shift = 8u * side;
			const GravityFetch f{ ( ( 5 * i + 12 ) % gravityBins ) << shift, i << shift };
			require( page.code( q, f ) == q.code( f ) && page.code( q, f ) == q.code( f ),
					 "cached passive transmission mismatch" );
		}
	clock = {};
	const int below = int( .5 * SimulationHz / ( group * dir.x ) ) - 1;
	const int after = int( ( .5 + standard.data.windShortestM ) * SimulationHz / ( group * dir.x ) ) + 2;
	for ( int i = 0; i < after; ++i ) {
		if ( i == below )
			near( q.power( 0, 4 ), 0, 0, "incident carrier outran group front" );
		clock.advance<false>( one, b, pool, standard.data, 2.f );
	}
	near( q.power( 0, 4 ), expected( .5 ), 2.e-6, "elapsed-time incident gain" );
	auto blocked = pool;
	blocked.currentMps.x = -1;
	clock.advance<false>( one, b, blocked, standard.data, 2.f );
	near( q.power( 0, 4 ), 0, 0, "short wave advanced against blocking current" );
	one.variance[0] = one.total = 0;
	clock.advance<false>( one, b, pool, standard.data, 2.f );
	require( simd_all( clock.modes[0].frontM == V2{} ) && simd_all( clock.modes[0].lossPerM == V2{} ),
			 "retired short mode retained travel" );
	std::printf( "Incident analytic %.9g over 100 cm, cold front %d..%d intervals\n", expected( 1. ), below,
				 after );
}

constexpr std::array<FluidBox, 3> overpass{ { { 1181, { -1500, -90, -200 }, { -120, 90, 0 } },
											  { 1182, { -120, -90, -200 }, { 120, 90, 0 } },
											  { 1183, { 120, -90, -200 }, { 1500, 90, 0 } } } };
constexpr WaterScreen entireSpan{ -124, 124 };
FluidWorld overWater() {
	FluidWorld w;
	require( w.setWater( overpass ), "three incident charts" );
	w.setShelter( entireSpan );
	return w;
}

void incidentTravel() {
	for ( float side : { -1.f, 1.f } ) {
		auto w = overWater();
		const auto rest = w.balance();
		const auto wind = gravityAir * side;
		w.conditionWind( V3{}, earth );
		const auto asleep = w.digest();
		ticks( w, 20 );
		require( !w.needsStep( earth ) && asleep == w.digest() && w.windSample( V3{} ).variance == 0 &&
					 w.gravitySample( V3{} ).variance == 0,
				 "idle conduit acquired a source" );
		w.conditionWind( wind, earth, 1.2f );
		const auto incoming = w.windSample( V3{ -470 * side, 0, 0 } );
		const auto through = w.windSample( V3{} );
		require( incoming.variance > through.variance && through.variance > 0 &&
					 w.gravitySample( V3{} ).variance > 0,
				 "roof across whole chart broke support" );
		const auto words = image( w );
		require( words[0].x == 3 && words[0].y > 0, "missing fully covered wave chart" );
		for ( int i = 0; i < 2; ++i ) {
			const V2 split{ overpass[i].highCm.x, 0 };
			const auto left = sampledWind( words, i, split ), right = sampledWind( words, i + 1, split );
			require( left.variance > 0, "overpass chart became a shore" );
			near( left.variance, right.variance, 2.e-7, "incident energy seam" );
			near( simd_distance( left.slope, right.slope ), 0, 3.e-4, "incident phase seam" );
			const auto a = packedGravity( words, i, split ), b = packedGravity( words, i + 1, split );
			near( a.variance, b.variance, 2.e-7, "gravity energy across full-roof chart" );
		}
		w.step( earth );
		near( simd_length( w.sample( V3{} ).currentMps ), 0, 1.e-10,
			  "incoming waves contributed direct air traction" );
		require( side * w.sample( V3{ -470 * side, 0, 0 } ).currentMps.x > 0,
				 "open faces lost direct pressure" );
		near( w.balance().liquidM3, rest.liquidM3, 1.e-9, "coverage changed mass" );
		auto arriving = overWater();
		arriving.setWind( wind );
		ticks( arriving, 30 );
		near( arriving.windSample( V3{} ).variance, 0, 0, "cold short waves already in tunnel" );
		ticks( arriving, 1170 );
		require( arriving.windSample( V3{} ).variance > 0, "cold short waves never arrived" );
		const auto frozen = arriving.digest();
		auto clone = arriving;
		clone.setWind( -wind );
		ticks( clone, 600 );
		require( clone.windSample( V3{} ).variance > 0 && arriving.digest() == frozen,
				 "turning air erased support or altered replay" );
		const auto prior = image( clone );
		const auto offset = V3{ 960000, -640000, -1000 };
		clone.shift( offset );
		identical( image( clone, -offset ), prior, "support changed over signed rebase" );
		clone.shift( -offset );
		clone.setShelter( WaterScreen{ -1600, 1600 } );
		require( !clone.needsStep( earth ) && clone.windSample( V3{} ).variance == 0 &&
					 clone.gravitySample( V3{} ).variance == 0,
				 "completely enclosed system woke" );
		auto broad = setup( gravityChannel );
		broad.setShelter( bridgeRoof );
		broad.conditionWind( 8.f / 12.f * wind, earth );
		const auto before = broad.gravitySample( V3{ -540 * side, 0, 0 } );
		const auto middle = broad.gravitySample( V3{} );
		const auto beyond = broad.gravitySample( V3{ 540 * side, 0, 0 } );
		require( before.variance > middle.variance && middle.variance > beyond.variance && beyond.variance > 0,
				 "passive long wave disappeared after cover" );
		std::printf(
			"Incident direction %+.0f short in %.9g through %.9g, long in %.9g through %.9g beyond %.9g J/m2\n",
			side, incoming.energyJm2, through.energyJm2, before.energyJm2, middle.energyJm2, beyond.energyJm2 );
	}
}

water::Skin copperFace( uint64_t reach, uint64_t owner, V2 a, V2 b ) {
	return { reach,
			 owner,
			 simd_make_float3( a, -80.f ),
			 simd_make_float3( b, -80.f ),
			 simd_make_float3( a, 30.f ),
			 simd_make_float3( b, 30.f ),
			 &resources::Waterline::Metal };
}
void incidentBarrier() {
	for ( float side : { -1.f, 1.f } ) {
		auto w = overWater();
		w.conditionWind( side * gravityAir, earth );
		const auto full = w.windSample( V3{} );
		require( full.variance > 0 && w.gravitySample( V3{} ).variance > 0, "missing unblocked signal" );
		const float wall = -135 * side;
		const auto reach = overpass[side > 0 ? 0 : 2].id;
		const water::Skin screen = copperFace( reach, 851, V2{ wall, -90 }, V2{ wall, 90 } );
		w.setMargins( { &screen, 1 } );
		near( w.windSample( V3{} ).variance, 0, 0, "subcell sheet admitted incident short waves" );
		near( w.gravitySample( V3{} ).variance, 0, 0, "subcell sheet admitted long waves" );
		near( sampledWind( image( w ), 1, V2{} ).variance, 0, 0, "packed short wave crossed copper sheet" );
		const auto closed = w.revision();
		w.setMargins( { &screen, 1 } );
		require( w.revision() == closed, "same screen changed publication" );
		const std::array<water::Skin, 2> gap{ copperFace( reach, 851, V2{ wall, -90 }, V2{ wall, -20 } ),
											  copperFace( reach, 852, V2{ wall, 20 }, V2{ wall, 90 } ) };
		w.setMargins( gap );
		near( w.windSample( V3{} ).variance, full.variance, 1.e-7,
			  "copper opening failed to restore axial path" );
		require( w.gravitySample( V3{} ).variance > 0, "long-wave route not restored" );
		const V2 a{ -40, -40 }, b{ 40, -40 }, c{ 40, 40 }, d{ -40, 40 };
		const auto mid = overpass[1].id;
		const std::array<water::Skin, 4> hull{ copperFace( mid, 86, a, b ), copperFace( mid, 86, b, c ),
											   copperFace( mid, 86, c, d ), copperFace( mid, 86, d, a ) };
		w.setMargins( hull );
		near( w.windSample( V3{} ).variance, 0, 0, "closed hull admitted covered waves" );
		near( w.gravitySample( V3{} ).variance, 0, 0, "closed hull admitted gravity waves" );
		w.setMargins( {} );
		near( w.windSample( V3{} ).variance, full.variance, 1.e-7, "retired enclosure retained shadow" );
	}
	std::puts( "Incident barriers 2 directions, copper opening and submerged hull" );
}

struct SuspendedScreen {
	V2 low, high;
	bool blocked( V3 p ) const { return simd_all( p.xy >= low ) && simd_all( p.xy <= high ); }
};
void incidentSuspended() {
	// A suspended panel, its mirror and a smaller independent fetch.
	// No scene identifiers, lighting or camera state enter the solve.
	constexpr FluidBox channel{ 951, { 10805, 1750, -257 }, { 15000, 3320, -57 } };
	constexpr SuspendedScreen box{ { 11126, 2565 }, { 11294, 2735 } };
	constexpr V3 gust{ -2.4946f, 6.6754f, 0 };
	constexpr V3 sample{ 11227.7109f, 2657.5742f, -57 };
	auto w = setup( channel );
	w.setShelter( box );
	w.conditionWind( gust, earth );
	w.setRain( .010f );
	const auto fraction = w.balance().exposedM2;
	const auto same = w.revision();
	w.setShelter( box );
	require( same == w.revision(), "unchanged case invalidated atmosphere" );
	const auto rest = w.balance();
	ticks( w, 4 );
	const auto a = w.windSample( sample );
	require( a.variance > 0 && w.rainSample( sample ).fluxKgM2s == 0,
			 "overhead missed independent incoming wave or rain mask" );
	const auto visible = image( w );
	const auto b = sampledWind( visible, 0, sample.xy );
	near( a.variance, b.variance, 2.e-7, "suspended short wave readback" );
	near( simd_distance( a.slope, b.slope ), 0, 2.e-6, "suspended slope readback" );
	near( w.balance().incidentM3 - rest.incidentM3, .01 * fraction * SimulationTick * 4. / 1000., 1.e-9,
		  "incoming front changed direct rain charge" );
	const auto sky = w.rainSample( V3{ 11370, 2615, -57 } );
	require( sky.fluxKgM2s > 0, "direct area lost supply" );
	auto flipped = channel;
	flipped.lowCm.xy = -channel.highCm.xy;
	flipped.highCm.xy = -channel.lowCm.xy;
	auto r = setup( flipped );
	r.setShelter( SuspendedScreen{ -box.high, -box.low } );
	r.conditionWind( -gust, earth );
	r.setRain( .010f );
	ticks( r, 4 );
	const auto mirrored = r.windSample( V3{ -sample.x, -sample.y, -57 } );
	near( mirrored.variance, a.variance, 1.e-6, "signed receiver changed transported power" );
	auto isolated = setup();
	isolated.setShelter( SuspendedScreen{ { -80, -75 }, { 80, 75 } } );
	isolated.conditionWind( V3{ -4, 0, 0 }, earth );
	require( isolated.windSample( V3{} ).variance > 0 && isolated.gravitySample( V3{} ).variance == 0,
			 "small clear overhang failed" );
	std::printf( "Incident suspended %.9g variance %.9g J/m2 with %.9g direct kg/m2/s, %.6g m2 exposed\n",
				 a.variance, a.energyJm2, w.rainSample( sample ).fluxKgM2s, fraction );
}

void windSubmission() {
	auto w = setup();
	w.setWind( { 11, 5, 0 } );
	ticks( w, 60 );
	WaterHistory history;
	const auto a = renderWater( w, history );
	require( history.active(), "wind history missing" );
	identical( a, image( w ), "first submission filtered" );
	const auto old = w.digest();
	identical( a, renderWater( w, history ), "repeated static submission" );
	require( old == w.digest(), "draw changed physics" );
	ticks( w, 4 );
	WaterHistory other = history;
	V4 sentinel{ 1, 2, 3, 4 };
	require( !w.pack( { &sentinel, 1 }, {}, &history, true ) && simd_all( sentinel == V4{ 1, 2, 3, 4 } ),
			 "failed submission committed" );
	const auto first = renderWater( w, history );
	identical( first, renderWater( w, other ), "short pack mutated render history" );
	identical( first, renderWater( w, history ), "same tick changed angular exposure" );
	const auto filtered = sampledWind( first, 0, V2{} );
	require( filtered.variance > 0 && filtered.variance < w.windSample( {} ).variance,
			 "missing shutter filter" );
	ticks( w, 1 );
	const auto one = sampledWind( renderWater( w, history ), 0, V2{} );
	require( one.variance > filtered.variance, "last submission time ignored" );
	ticks( w, 45 );
	const auto many = sampledWind( renderWater( w, history ), 0, V2{} );
	near( many.variance, 0, 0, "temporally aliased carriers survived gap" );
	identical( renderWater( w, history, true ), image( w ), "cut retained pre-cut phase" );
	auto alternate = pool;
	alternate.id = 8;
	require( w.setWater( { &alternate, 1 } ), "new hydraulic ID" );
	ticks( w, 2 );
	identical( renderWater( w, history ), image( w ), "new hydraulic ID inherited temporal gain" );
	require( w.setWater( {} ), "retire wind" );
	require( renderWater( w, history ).size() == 1 && !history.active(),
			 "stale submission after stream eviction" );
	auto invalid = water::standard.data;
	invalid.windLongestM = invalid.windShortestM;
	require( !water::validResponse( invalid ), "collapsed wind band accepted" );
	invalid = water::standard.data;
	invalid.windSlopeLimit = .99f;
	require( !water::validResponse( invalid ), "unbounded wind slope accepted" );
}
constexpr FluidBox trough{ 701, { -12, -60, -20 }, { 12, 60, 0 } };
constexpr V3 leftBank{ -20, 0, -1 }, rightBank{ 20, 0, -1 };
void transitBetweenBanks() {
	using S = water::TransitState;
	auto w = setup( trough );
	const auto before = w.digest(), rev = w.revision();
	const double liquid = w.balance().liquidM3;
	const auto pass = w.transit( leftBank, rightBank, 2 );
	require( pass.state == S::Wet && pass.reach == trough.id && !pass.startsWet && !pass.endsWet,
			 "lost wet interior between dry driven samples" );
	near( pass.begin, .2, 1.e-7, "bank entry fraction" );
	near( pass.end, .8, 1.e-7, "bank exit fraction" );
	near( pass.fraction, 27. / 32., 1.e-6, "wet-only draft in trough" );
	near( simd_distance( pass.centreCm, V3{ 0, 0, -1 } ), 0, 2.e-6, "swept displacement centre" );
	require( w.digest() == before && w.revision() == rev && !w.needsStep( earth ),
			 "a transit query changed water state" );
	const auto admitted = w.drive( 77, leftBank, rightBank, 2 );
	require( admitted.state == S::Wet && admitted.begin == pass.begin && admitted.end == pass.end &&
				 admitted.reach == pass.reach && admitted.fraction == pass.fraction &&
				 simd_all( admitted.centreCm == pass.centreCm ) &&
				 simd_all( admitted.currentMps == pass.currentMps ) && !admitted.startsWet &&
				 !admitted.endsWet && w.active(),
			 "admission disagreed with pure query or missed the water reaction" );
	const auto once = w.digest();
	require( w.drive( 77, leftBank, rightBank, 2 ).state == S::Duplicate && w.digest() == once,
			 "duplicate probe charged a second reaction" );
	w.step( earth );
	near( w.balance().displacedM3, 0, 0, "transient crossing left an immersed body" );
	near( w.balance().liquidM3, liquid, 1.e-8, "transient crossing changed total liquid" );
	require( image( w ).size() > 1, "swept reaction produced no wake" );

	// Only the producer has a previous dry point outside the reach.
	// Independent placements cannot invent that trajectory.
	auto separate = setup( trough );
	require( separate.drive( 77, leftBank, 2 ).state == S::Dry, "dry left bank" );
	separate.step( earth );
	require( separate.drive( 77, rightBank, 2 ).state == S::Dry && !separate.needsStep( earth ),
			 "unrelated dry placements joined across the trough" );
	const V3 p{ 0, 0, -1 };
	const auto placed = separate.drive( 77, p, p, 2 );
	require( placed.state == S::Wet && placed.startsWet && placed.endsWet && placed.begin == 0 &&
				 placed.end == 1,
			 "placement fabricated a wet transition" );
	separate.step( earth );
	near( separate.balance().displacedM3, ( 27. / 32. ) * volumeM3( sphere( p, 1000, 2 ).shape ), 1.e-10,
		  "steady immersed displacement" );
	require( separate.balance().airborneKg == 0, "still placement produced an entry splash" );
}
void transitBoundary() {
	using S = water::TransitState;
	auto w = setup( trough );
	const V3 p{ 0, 0, -1 };
	for ( const V3 edge : { V3{ -12, 0, -1 }, V3{ 12, 0, -1 }, V3{ 0, 0, 2 }, V3{ 0, 0, -22 } } ) {
		const auto out = w.transit( p, edge, 2 ), in = w.transit( edge, p, 2 );
		require( in.state == S::Wet && out.state == S::Wet && in.begin == 0 && in.end == 1 && out.begin == 0 &&
					 out.end == 1 && out.startsWet && !out.endsWet && !in.startsWet && in.endsWet,
				 "strict endpoint membership at a tangent" );
		const auto beyond = edge + ( edge - p );
		require( w.transit( edge, beyond, 2 ).state == S::Dry && w.transit( beyond, edge, 2 ).state == S::Dry &&
					 w.transit( edge, edge + V3{ 0, 30, 0 }, 2 ).state == S::Dry,
				 "zero-volume skim was admitted" );
	}
	const auto through = w.transit( { 0, 0, 6 }, { 0, 0, -26 }, 2 );
	near( through.begin, .125, 1.e-7, "top tangent" );
	near( through.end, .875, 1.e-7, "bed tangent" );
	near( through.fraction, 20. / 24., 1.e-6, "vertical mean draft" );
	require( !through.startsWet && !through.endsWet && !w.needsStep( earth ), "vertical dry endpoints" );
	const auto before = w.digest();
	require( w.drive( 0, p, p, 2 ).state == S::Invalid && w.drive( 9, p, p, 0.f ).state == S::Invalid &&
				 w.drive( 9, p, p, nanValue ).state == S::Invalid &&
				 w.drive( 9, p, V3{ 0, nanValue, 0 }, 2 ).state == S::Invalid &&
				 w.transit( V3{ nanValue, 0, 0 }, p, 2 ).state == S::Invalid && before == w.digest(),
			 "invalid path changed state or reported a dry exit" );
}
void transitCapacity() {
	using S = water::TransitState;
	auto w = setup();
	const V3 at{ 0, 0, -1 };
	for ( int i = 0; i < FluidWorld::maxDrivers; ++i )
		require( w.drive( i + 1, at, at, 2 ).state == S::Wet, "premature rejection" );
	constexpr uint64_t extra = FluidWorld::maxDrivers + 1;
	const auto before = w.digest();
	for ( const auto dry : { V3{ 0, 0, 3 }, V3{ 1000, 1000, 0 } } )
		require( w.drive( extra, dry, dry, 2 ).state == S::Dry, "dry probe used a wet slot" );
	require( w.drive( extra, at, at, 2 ).state == S::Capacity &&
				 w.drive( 1, at, at, 2 ).state == S::Duplicate && w.digest() == before &&
				 w.transit( at, at, 2 ).state == S::Wet,
			 "overflow confused with a dry exit" );
	w.step( earth );
	require( w.drive( extra, at, at, 2 ).state == S::Wet, "driver capacity failed to reset" );
}

void transitSeams() {
	using S = water::TransitState;
	constexpr std::array<FluidBox, 4> corners{
		FluidBox{ 71, { -24, -24, -20 }, { 0, 0, 0 } }, FluidBox{ 72, { 0, -24, -20 }, { 24, 0, 0 } },
		FluidBox{ 73, { -24, 0, -20 }, { 0, 24, 0 } }, FluidBox{ 74, { 0, 0, -20 }, { 24, 24, 0 } } };
	FluidWorld w;
	require( w.setWater( { corners.data(), 3 } ), "L-shape water" );
	const V3 a{ -18, -18, -1 }, b{ 6, 6, -1 }, corner{ 0, 0, -1 };
	const auto turn = w.transit( a, b, 2 );
	require( turn.state == S::Wet && turn.startsWet && !turn.endsWet && turn.reach == 71,
			 "two mouths filled in a dry quadrant" );
	near( turn.end, .75, 1.e-7, "left an L-shaped channel at the wrong time" );
	near( w.transit( b, a, 2 ).begin, .25, 1.e-7, "reverse entry at reentrant corner" );
	require( w.transit( corner, corner, 2 ).state == S::Dry && !w.transit( a, corner, 2 ).endsWet &&
				 w.transit( { 0, 6, -1 }, b, 2 ).state == S::Dry,
			 "dry quadrant tangent was occupied" );
	const V3 along{ 0, -12, -1 };
	const auto across = w.transit( { -6, -12, -1 }, { 6, -12, -1 }, 2 );
	require( across.startsWet && across.endsWet && across.begin == 0 && across.end == 1 &&
				 w.transit( along, along, 2 ).state == S::Wet && w.transit( a, along, 2 ).endsWet &&
				 w.transit( along, { 0, -6, -1 }, 2 ).startsWet,
			 "connected edge generated a false exit" );
	auto body = sphere( a, 1250, 2 );
	body.velocityMps = ( b - a ) * ( .01f / SimulationTick );
	w.apply( body, earth, [&]( Body&, const water::Contact& c ) {
		near( c.wetTime, .75 * SimulationTick, 1.e-8, "rigid and driven channel dwell diverged" );
		return 0.;
	} );
	w.step( earth );
	FluidWorld complete;
	require( complete.setWater( corners ), "filled L-shaped channel" );
	const auto crossing = complete.transit( a, b, 2 );
	require( crossing.startsWet && crossing.endsWet && crossing.begin == 0 && crossing.end == 1 &&
				 complete.transit( corner, corner, 2 ).state == S::Wet,
			 "complete four-way junction was clipped" );
	const V3 delta{ 5000, -2500, 108 };
	complete.shift( delta );
	const auto moved = complete.transit( a + delta, b + delta, 2 );
	require( moved.state == crossing.state && moved.reach == crossing.reach && moved.begin == crossing.begin &&
				 moved.end == crossing.end && moved.startsWet && moved.endsWet &&
				 simd_all( moved.currentMps == crossing.currentMps ),
			 "junction rebase" );
	near( moved.fraction, crossing.fraction, 1.e-6, "rebase changed submerged fraction" );
	near( simd_distance( moved.centreCm, crossing.centreCm + delta ), 0, .001, "rebase shifted wet centre" );
}
void currentAtWetCentre() {
	// From z = 14 to -2 cm a radius 2 cm sphere is wet for the last
	// quarter. Its normalized cap fraction is u^2(3-2u), so the centre
	// of the swept submerged volume is at u=.7, t=.925, x=55 cm.
	std::array<FluidBox, 7> chain{};
	const V3 dry{ 18, 0, 14 }, submerged{ 58, 0, -2 };
	for ( bool uniform : { false, true } ) {
		for ( int i = 0; i < int( chain.size() ); ++i )
			chain[i] = { uint64_t( 81 + i ),
						 { 10.f * i, -60, -20 },
						 { 10.f * ( i + 1 ), 60, 0 },
						 1000,
						 { 0, uniform ? .125f : .25f * float( i - 4 ), 0 } };
		for ( bool reverse : { false, true } ) {
			FluidWorld w;
			require( w.setWater( chain ), "sheared strip" );
			const V3 from = reverse ? submerged : dry;
			const V3 to = reverse ? dry : submerged;
			const V3 midpoint = .5f * ( from + to );
			const auto full = w.sample( midpoint );
			const auto observed = w.transit( from, to, 2 );
			const auto local = w.sample( observed.centreCm );
			require( observed.reach == chain[5].id && observed.startsWet == reverse &&
						 observed.endsWet != reverse && full.valid && local.valid,
					 "missing oblique entry" );
			near( observed.end - observed.begin, .25, 1.e-6, "wrong wet duration" );
			near( observed.fraction, .5, 1.e-6, "wrong average cap" );
			near( observed.centreCm.x, 55, 2.e-5, "wrong centroid of submerged path" );
			near( local.currentMps.y, chain[5].currentMps.y, 1.e-6, "wrong local current" );
			if ( uniform )
				near( full.currentMps.y, observed.currentMps.y, 0., "uniform flow drifted" );
			else
				require( full.currentMps.y < 0 && local.currentMps.y > 0,
						 "dry midpoint failed to oppose entry" );
			near( observed.currentMps.y, local.currentMps.y, 1.e-6, "transit used dry midpoint flow" );
			const auto committed = w.drive( 17, from, to, 2 );
			near( committed.currentMps.y, observed.currentMps.y, 0.,
				  "observer and drive used different currents" );

			for ( bool box : { false, true } ) {
				FluidWorld forces;
				require( forces.setWater( chain ), "sheared body strip" );
				auto body = sphere( from, 1200, 2 );
				if ( box )
					body.shape = { Geometry::Box, { 2, 2, 2 } };
				body.velocityMps = ( to - from ) * ( .01f / SimulationTick );
				int calls = 0;
				forces.apply( body, earth, [&]( Body&, const water::Contact& c ) {
					++calls;
					near( c.centreCm.x, box ? 54.6666667 : 55., 3.e-5, "wrong weighted centre for primitive" );
					const auto at = forces.sample( c.centreCm );
					require( at.valid && c.reach == chain[5].id, "exchange paid the dry midpoint" );
					near( c.currentMps.y, at.currentMps.y, 1.e-6, "exchange used dry midpoint flow" );
					return 0.;
				} );
				require( calls == 1 && body.velocityMps.y > 0,
						 "body drag followed a current outside wet support" );
			}
			std::printf( "Submerged current %s %s horizontal %.6f wet %.6f m/s x %.6f cm\n",
						 uniform ? "uniform" : "opposed", reverse ? "out" : "in", full.currentMps.y,
						 observed.currentMps.y, observed.centreCm.x );
		}
	}
}
void transitSupport() {
	std::array<FluidBox, 7> chain{};
	for ( int i = 0; i < int( chain.size() ); ++i ) {
		auto& g = chain[i];
		g = { uint64_t( 81 + i ), { 10.f * i, -60, -20 }, { 10.f * ( i + 1 ), 60, 0 } };
		g.currentMps.y = float( i ) * .125f;
	}
	FluidWorld w;
	require( w.setWater( chain ), "narrow connected channel" );
	const V3 a{ -6, 0, -1 }, b{ 138, 0, -1 };
	const auto pass = w.transit( a, b, 2 );
	require( pass.reach == chain[3].id && !pass.startsWet && !pass.endsWet &&
				 simd_distance( pass.currentMps, chain[3].currentMps ) < 1.e-6f,
			 "reaction followed dry midpoint" );
	near( pass.begin, 6. / 144., 1.e-7, "chained entry" );
	near( pass.end, 76. / 144., 1.e-7, "chained exit" );
	near( pass.centreCm.x, 35, 2.e-5, "chained centre" );
	auto body = sphere( a, 1250, 2 );
	body.velocityMps = ( b - a ) * ( .01f / SimulationTick );
	int calls = 0;
	w.apply( body, earth, [&]( Body&, const water::Contact& c ) {
		++calls;
		require( c.reach == pass.reach && c.availableM3 > 0 &&
					 simd_distance( c.currentMps, pass.currentMps ) < 1.e-6f,
				 "force and displaced liquid lack common support" );
		return 0.;
	} );
	require( calls == 1, "per-box duplicate transfer" );
	w.step( earth );
	near( w.balance().displacedM3, volumeM3( body.shape ) * pass.fraction * ( pass.end - pass.begin ), 1.e-10,
		  "displaced water lost between short reaches" );
}

// Two dry endpoints enclose a complete pass through the liquid. For
// any shape, integrating immersed volume along z yields volume times
// the water thickness. The vertical silhouette is analytic here too.
void sweptContact() {
	constexpr FluidBox bath{ 601, { -120, -120, -2 }, { 120, 120, 0 } };
	constexpr float radius = 1, travel = 25, speed = 30;
	constexpr float wetSeconds = 4.f / ( 100.f * speed );
	for ( const auto kind : { Geometry::Sphere, Geometry::Box } )
		for ( float dir : { -1.f, 1.f } ) {
			auto w = setup( bath );
			const auto before = w.balance();
			auto b = sphere( V3{ 0, 0, dir < 0 ? 4.f : -21.f }, 2600, radius );
			b.shape.kind = kind;
			b.velocityMps.z = speed * dir;
			const auto saved = b;
			water::Contact contact;
			int calls = 0;
			w.apply( b, {}, [&]( Body&, const water::Contact& s ) {
				contact = s;
				++calls;
				return 0.;
			} );
			require( calls == 1 && contact.reach == bath.id && contact.availableM3 > 0,
					 "swept contact omitted or repeated" );
			near( contact.wetTime, wetSeconds, 1.e-8, "actual wet time" );
			near( contact.fraction, .5, 3.e-6, "time averaged submerged fraction" );
			near( contact.submergedM3, .5 * volumeM3( b.shape ), 3.e-11, "submerged volume" );
			near( contact.pointCm.z, -1, 1.e-4, "mean centre of buoyancy" );
			const double area = kind == Geometry::Sphere ? std::numbers::pi * .0001 * ( 5. / 6. ) : .0004;
			const double coefficient = kind == Geometry::Sphere ? .44 : 1.07;
			const double drag = .5 * coefficient * bath.densityKgM3 * area * speed * speed * wetSeconds;
			const double radiusM = kind == Geometry::Sphere ? .01 : std::sqrt( .0004 / std::numbers::pi );
			const double added =
				dir < 0 ? ( 2. / 3. ) * std::numbers::pi * std::pow( radiusM, 3. ) * bath.densityKgM3 : 0;
			const double impulse = drag + ( massKg( b ) * speed - drag ) * added / ( massKg( b ) + added );
			near( ( saved.velocityMps.z - b.velocityMps.z ) * massKg( b ) * dir, impulse, 3.e-6,
				  "entry/exit momentum" );
			require( b.wetness > 0 && dir * b.velocityMps.z > 0, "reversed trajectory" );
			w.step( {} );
			near( w.balance().displacedM3, volumeM3( b.shape ) * 2. / travel, 1.e-10,
				  "duration-weighted exclusion" );
			near( w.balance().liquidM3, before.liquidM3, 2.e-8, "swept body changed volume" );
			auto reduced = setup( bath );
			auto low = saved;
			reduced.apply( low, .25f * earth );
			const double lift = -.25 * earth.z * SimulationTick * ( 1000. / 2600. ) * ( 2. / travel );
			near( low.velocityMps.z - b.velocityMps.z, lift, 4.e-6, "reduced-gravity pressure" );
			w.step( {} );
			near( w.balance().displacedM3, 0, 0, "exited body still excluded water" );
		}
	auto drive = setup( bath ), cut = drive;
	for ( auto p : { &drive, &cut } ) {
		p->drive( 12, V3{ 0, 0, 4 }, 1 );
		p->step( earth );
		p->drive( 12, V3{ 0, 0, -21 }, 1, p == &drive );
		p->step( earth );
	}
	require( drive.active() && image( drive )[3].x > 0 && !cut.active(), "swept probe or discontinuity lost" );
	near( drive.balance().displacedM3, 0, 0, "dry driven endpoint remained submerged" );
	auto air = setup();
	auto b = sphere( V3{ 0, 0, 40 } );
	int count = 0;
	air.apply( b, earth, [&]( Body&, const water::Contact& c ) {
		require( !c.reach && !c.wetTime && !c.availableM3 && !c.submergedM3, "dry uptake permitted" );
		++count;
		return 0.;
	} );
	require( count == 1 && b.wetness == 0 && !air.active(), "dry callback absent or activated liquid" );
}

void poreReservations() {
	constexpr FluidBox puddle{ 311, { -10, -10, -.2f }, { 10, 10, 0 } };
	auto w = setup( puddle );
	const auto before = w.balance();
	auto a = sphere( V3{ 0, 0, -.1f }, 2300, .05f ), b = a;
	b.id = 123;
	double initial = 0, intake = 0, rest = 0;
	w.apply( a, {}, [&]( Body&, const water::Contact& c ) {
		initial = c.availableM3;
		intake = .6 * initial * c.densityKgM3;
		return intake;
	} );
	w.apply( b, {}, [&]( Body&, const water::Contact& c ) {
		rest = c.availableM3;
		return rest * c.densityKgM3;
	} );
	near( rest, .4 * initial, 1.e-14, "overlapping bodies double spent water" );
	near( w.balance().exchangeM3, initial, 2.e-14, "reservation net receipt" );
	w.step( {} );
	auto empty = w.balance();
	require( empty.minimumDepthM > 0 && empty.minimumDepthM < 1.e-7, "donor floor violated" );
	near( empty.liquidM3 + empty.exchangeM3, before.liquidM3, 2.e-13, "intake mass loss" );
	near( empty.rainM3 + empty.runoffM3, 0, 0, "pore exchange booked as rain" );
	auto fresh = setup( puddle );
	const auto digest = fresh.digest();
	bool failed = false;
	try {
		fresh.apply( a, {},
					 []( Body&, const water::Contact& c ) { return 1.01 * c.availableM3 * c.densityKgM3; } );
	} catch ( const std::domain_error& ) {
		failed = true;
	}
	require( failed && fresh.digest() == digest, "invalid pore intake silently clipped or mutated liquid" );
	auto dry = sphere( V3{ 0, 0, 100 } );
	failed = false;
	try {
		fresh.apply( dry, {}, []( Body&, const water::Contact& ) { return -.01; } );
	} catch ( const std::domain_error& ) {
		failed = true;
	}
	require( failed, "air return assigned to unrelated water" );
	double given = 0;
	for ( int i = 0; i < 20; ++i ) {
		fresh.apply( a, {}, [&]( Body&, const water::Contact& c ) {
			const double kg = 1.e-11 * c.densityKgM3;
			given += kg / c.densityKgM3;
			return kg;
		} );
		fresh.step( {} );
	}
	near( fresh.balance().exchangeM3, given, 1.e-16, "lost small intakes" );
	near( fresh.balance().liquidM3 + given, before.liquidM3, 1.e-14, "sub-float intake disappeared" );
	fresh.apply( a, {}, [&]( Body&, const water::Contact& c ) { return -given * c.densityKgM3; } );
	fresh.step( {} );
	near( fresh.balance().liquidM3, before.liquidM3, 1.e-14, "return changed sealed inventory" );

	const std::array<FluidBox, 2> pair{ FluidBox{ 34, { -150, -90, -50 }, { 0, 90, 0 } },
										FluidBox{ 56, { 0, -90, -50 }, { 180, 90, 0 } } };
	FluidWorld open;
	require( open.setWater( pair ), "pore seam" );
	const auto volume = open.balance().liquidM3;
	Body mass = sphere( V3{ 0, 0, -10 }, 1000, 4 );
	const double litres = volumeM3( mass.shape ) * 500.;
	open.apply( mass, earth, [&]( Body& current, const water::Contact& c ) {
		require( c.fraction == 1 && c.wetTime == SimulationTick && c.availableM3 * 1000 > litres,
				 "seam intake support" );
		current.densityKgM3 = 1500;
		return litres;
	} );
	near( mass.velocityMps.z, -earth.z * SimulationTick / 1.5, 1.e-6, "post-intake mass not used" );
	open.step( earth );
	const auto signedBalance = open.balance();
	near( signedBalance.displacedM3, volumeM3( mass.shape ), 1.e-10, "absorbed liquid displaced twice" );
	near( signedBalance.exchangeM3, litres / 1000, 1.e-12, "seam intake attribution" );
	near( signedBalance.liquidM3 + signedBalance.exchangeM3, volume, 1.e-9, "seam debit duplicated" );
	require( signedBalance.minimumDepthM > 0, "seam intake dried donor" );
}

void filmAndContact() {
	auto empty = FluidWorld{};
	Body body = sphere( V3{ 0, 0, 50 }, 1700, 10 );
	body.wetness = 1;
	auto low = body, zero = body, clean = body;
	clean.wetness = 0;
	for ( int i = 0; i < 120; ++i ) {
		empty.apply( body, earth );
		empty.apply( low, earth * .25f );
		empty.apply( zero, {} );
		empty.apply( clean, earth );
	}
	const double d = ( 4. / 3. ) * 1000 * gravitySI * .000092 * .000092 / ( .0010016 * .1 );
	near( body.wetness, 1. / std::sqrt( 1. + d ), 4.e-6, "film did not follow drainage law" );
	near( low.wetness, 1. / std::sqrt( 1. + .25 * d ), 4.e-6, "reduced gravity film" );
	require( zero.wetness == 1 && clean.wetness == 0 && !empty.needsStep( earth ),
			 "dry film required a water solve" );
	auto immersed = setup();
	body.positionCm.z = -70;
	immersed.apply( body, {} );
	require( body.wetness == 1, "re-entry did not rewet the moving surface" );

	const auto slide = []( bool submerged, bool ground, float friction ) {
		auto w = FluidWorld{};
		if ( submerged )
			require( w.setWater( { &pool, 1 } ), "sliding pool" );
		RigidWorld rig;
		auto slab = sphere( V3{}, 2200, 5 );
		slab.shape.kind = Geometry::Box;
		slab.friction = .45f;
		slab.velocityMps = { 1, 0, 0 };
		const Body& b = rig.add( slab );
		Collider floor;
		floor.id = 309;
		floor.positionCm = { 0, 0, -10 };
		floor.shape = { Geometry::Box, { 100, 100, 5 } };
		floor.friction = .45f;
		int sites = 0;
		auto scale = [&]( const rigid::CollisionSite& hit ) {
			++sites;
			require( ( hit.wetA > 0 ) == submerged, "friction provider missed immersion" );
			return friction;
		};
		rig.stepActive(
			{ &floor, ground ? 1u : 0u }, earth, [&]( Body& state ) { w.apply( state, earth ); },
			rigid::InlineBatch{}, scale );
		require( ( sites > 0 ) == ground, "contact provider activated away from solid surface" );
		return b.velocityMps.x;
	};
	const float air = slide( false, false, 1 ), liquid = slide( true, false, 1 ),
				smooth = slide( true, true, 0 ), coupled = slide( true, true, 1 ),
				dry = slide( false, true, 1 );
	near( air, 1, 1.e-6, "air lost momentum without forces" );
	require( liquid < air && coupled < liquid && dry < air && coupled > 0,
			 "hydrodynamic drag and solid friction not distinguished" );
	near( smooth, liquid, 2.e-5, "zero friction suppressed fluid drag" );
	std::printf( "Slide speeds dry %.6f, free film %.6f, smooth bed %.6f, gripped %.6f m/s\n", dry, liquid,
				 smooth, coupled );
}

void entryInertia() {
	auto sphereBody = sphere( V3{ 0, 0, 10 }, 900, 10 );
	const double pi = std::numbers::pi;
	const double radius = .1, depth = .05;
	const double footprint2 = 2. * radius * depth - depth * depth;
	const double hemisphere = ( 2. / 3. ) * pi * std::pow( footprint2, 1.5 );
	near( water::entrainedM3( sphereBody, -5, 200 ), hemisphere, 1.e-9, "sphere impact wetted radius" );
	near( water::entrainedM3( sphereBody, 0, 200 ), .5 * volumeM3( sphereBody.shape ), 1.e-9,
		  "full plan added mass" );
	near( water::entrainedM3( sphereBody, -5, .1f ), pi * footprint2 * .001, 1.e-10,
		  "shallow film supplied a deep hemisphere" );
	const auto mass = massKg( sphereBody );
	const float v0 = 2;
	water::Passage start, finish, whole, out;
	require( start.measure( sphereBody, V3{ 0, 0, 5 }, 0, -200, {} ) &&
				 whole.measure( sphereBody, V3{ 0, 0, 0 }, 0, -200, {} ),
			 "entry samples missing" );
	sphereBody.positionCm.z = 5;
	require( finish.measure( sphereBody, V3{ 0, 0, 0 }, 0, -200, {} ) &&
				 out.measure( sphereBody, V3{ 0, 0, 10 }, 0, -200, {} ),
			 "exit samples missing" );
	const float first = start.entryImpulse( v0, 1.f / mass, 1000 );
	const float second = finish.entryImpulse( v0 - first / mass, 1.f / mass, 1000 );
	const float all = whole.entryImpulse( v0, 1.f / mass, 1000 );
	near( first + second, all, 3.e-6, "split entry changed entrainment momentum" );
	require( all > 0 && all < mass * v0 && out.entryImpulse( v0, 1.f / mass, 1000 ) == 0 &&
				 whole.entryImpulse( -v0, 1.f / mass, 1000 ) == 0,
			 "entry pressure added kinetic energy" );
	// Zero inverse mass models a prescribed probe. Its support supplies
	// the full entrainment impulse so the trajectory remains unchanged.
	near( whole.entryImpulse( v0, 0, 1000 ), 1000. * .5 * volumeM3( sphereBody.shape ) * v0, 3.e-6,
		  "kinematic impulse charged to a dynamic mass" );
}

void returnImpulse() {
	auto w = setup();
	const auto tap = []( FluidWorld& w, float sign, V3 g ) {
		w.disturb( {}, { 0, 0, sign * .00004f }, .12f );
		w.step( g );
	};
	tap( w, -1, earth );
	auto repeat = w;
	tap( w, 1, earth );
	tap( repeat, -1, earth );
	const auto both = image( w );
	require( both[3].x == 2 && image( repeat )[3].x == 1, "exit coalesced with opposite entry pressure" );
	const int packets = int( both[3].y );
	require( std::cos( both[packets + 1].y ) < 0 && std::cos( both[packets + 3].y ) > 0,
			 "re-entry pressure sign" );
	for ( float scale : { 0.f, .25f, 1.f } ) {
		auto a = setup(), b = setup();
		V3 g = earth * scale;
		b.step( g );
		tap( a, -1, g );
		tap( b, -1, g );
		identical( image( a ), image( b ), "first packet used prior gravity" );
		auto falling = sphere( V3{ 0, 0, -60 }, 1500, 10 );
		const double v = std::sqrt( 2. * ( 1500. - 1000. ) * ( 4. / 3. ) * .1 * ( -g.z ) / ( 1000 * .44 ) );
		falling.velocityMps.z = -float( v );
		auto still = setup();
		still.apply( falling, g );
		near( falling.velocityMps.z + g.z * SimulationTick, -v, 3.e-6, "terminal force balance" );
	}
	auto w1 = setup(), w2 = setup();
	auto right = sphere( V3{ 0, 0, -32 } ), left = right;
	right.velocityMps.x = 1;
	left.velocityMps.x = -1;
	w1.apply( right, {} );
	w2.apply( left, {} );
	w1.step( {} );
	w2.step( {} );
	const float waterRight = w1.sample( { 0, 0, -32 } ).currentMps.x,
				waterLeft = w2.sample( { 0, 0, -32 } ).currentMps.x;
	require( right.velocityMps.x > 0 && right.velocityMps.x < 1 && waterRight > 0 && waterLeft < 0,
			 "moving body did not push water" );
	near( right.velocityMps.x, -left.velocityMps.x, 1.e-6, "mirror drag" );
	near( waterRight, -waterLeft, 1.e-6, "mirror momentum reaction" );
}

void fallAndResettle() {
	for ( float scale : { 1.f, .25f } ) {
		const V3 g = earth * scale;
		auto w = setup();
		RigidWorld rig;
		Body& b = rig.add( sphere( V3{ 0, 0, 45 }, 500, 5 ) );
		int calls = 0;
		bool wet = false, submerged = false, ascending = false, reentered = false, flight = false;
		float lowest = 0, highest = 0, late = 0;
		for ( int i = 0; i < 2400; ++i ) {
			if ( i == 600 ) {
				const float kick = 2.6f * std::sqrt( scale );
				impulse( b, V3{ 0, 0, massKg( b ) * kick }, b.positionCm );
			}
			rig.step( {}, g, [&]( Body& s ) {
				w.apply( s, g, [&]( Body&, const water::Contact& c ) {
					++calls;
					wet = c.wetTime > 0;
					return 0.;
				} );
			} );
			w.step( g );
			const float z = b.positionCm.z - w.sample( b.positionCm ).surfaceCm;
			if ( i < 600 ) {
				if ( wet && z < 0 )
					submerged = true;
				if ( submerged && b.velocityMps.z > 0 )
					ascending = true;
				lowest = std::min( lowest, z );
			}
			if ( i > 600 ) {
				if ( !wet && z > 5 )
					flight = true;
				if ( flight && wet && b.velocityMps.z < 0 )
					reentered = true;
				highest = std::max( highest, z );
			}
			if ( i >= 2100 )
				late = std::max( late, std::abs( z ) );
			require( z > -180 && z < 65 && std::isfinite( z ), "surface passage injected unbounded energy" );
		}
		std::printf( "Fall g=%.2f, low %.5f cm, airborne %.5f cm, late %.5f cm\n", -g.z, lowest, highest,
					 late );
		require( calls == 2400 && submerged && ascending && reentered && flight,
				 "fall, exit, airborne and re-entry sequence incomplete" );
		require( late < 1.5f && late < -.5f * lowest, "floating object failed to resettle" );
		near( w.balance().anomalyM3, 0, 1.e-6, "trajectory changed water mass" );
	}
}

// First contact belongs to the first crossed hydraulic patch, even when
// a solid sweep truncates the proposed end or both endpoints are dry.
void tracerEntry() {
	constexpr FluidBox film{ 711, { -200, -100, -.1f }, { 200, 100, 0 }, 1000, { .7f, -.3f, 0 } };
	auto w = setup( film );
	const V3 from{ -5, 0, 4 }, to{ 5, 0, -21 };
	constexpr float r = .1f;
	const auto hit = w.entry( from, to, r );
	require( hit.reach == film.id && simd_all( hit.currentMps == film.currentMps ) && hit.pointCm.z == 0,
			 "high-speed tracer lost the film or current" );
	near( hit.fraction, ( 4. - r ) / 25., 1.e-7, "thin-water crossing time" );
	near( hit.pointCm.x, -5. + 10. * hit.fraction, 1.e-6, "oblique crossing location" );
	require( !w.entry( to, from, r ).reach && !w.entry( from, from, r ).reach &&
				 !w.entry( V3{ 0, 0, -.08f }, V3{ 0, 0, 2 }, r ).reach &&
				 !w.entry( V3{ 0, 500, 3 }, V3{ 0, 500, -10 }, r ).reach &&
				 !w.entry( V3{ 0, 0, nanValue }, to, r ).reach && !w.entry( from, to, 0 ).reach,
			 "exit, tangency, invalid or dry tracer entered" );
	RigidIndex scene;
	Collider stone;
	stone.id = 803;
	stone.shape.halfCm = { 100, 100, 4 };
	const auto trace = [&]( float faceZ ) {
		stone.positionCm = { 0, 0, faceZ - 4 };
		scene.build( { &stone, 1 } );
		const auto solid = scene.sweepSphere( from, to, r );
		require( solid.b == stone.id, "solid time of impact missing" );
		return w.entry( from, from + ( to - from ) * solid.fraction, r );
	};
	require( !trace( .4f ).reach && trace( -.1f ).reach == film.id,
			 "wet film obscured by substrate or rain passed through raised rock" );
	const std::array<FluidBox, 2> stack{ film, FluidBox{ 9, { -100, -50, -60 }, { 100, 50, -8 } } };
	require( w.setWater( stack ), "stacked entry" );
	require( w.entry( from, to, r ).reach == film.id && w.entry( V3{ 0, 0, -.5f }, to, r ).reach == 9,
			 "lower reach stole first hit" );

	// A parabola crossing twice in one patch. Only the inward root
	// can be a receipt. An exact tangency is not an entry.
	near( water::firstEntry( .16, -.09, .16 ), .2, 1.e-12, "positive endpoints hid a crossing" );
	near( water::firstEntry( -.16, .09, -.16 ), .8, 1.e-12, "exit selected instead of return" );
	require( water::firstEntry( .25, 0, .25 ) > 1 && water::firstEntry( -2, 0, 2 ) > 1,
			 "non-entering root selected" );
	const std::array<FluidBox, 2> channel{ FluidBox{ 41, { -105, -15, -40 }, { 0, 15, 0 } },
										   FluidBox{ 3, { 0, -15, -40 }, { 165, 15, 0 } } };
	FluidWorld strip;
	require( strip.setWater( channel ), "tracer channel" );
	strip.disturb( {}, {}, 1, .0007 );
	strip.step( earth );
	const float crest = strip.sample( {} ).surfaceCm;
	require( crest > .09f, "no test crest" );
	const float height = .6f * crest + r;
	const V3 left{ -90, 0, height }, right{ 145, 0, height };
	const auto inward = strip.entry( left, right, r ), reverse = strip.entry( right, left, r );
	require( inward.reach == 41 && reverse.reach == 3, "seam crest missed by two dry endpoints" );
	near( inward.pointCm.z, height - r, .0001, "left interpolated waterline" );
	near( reverse.pointCm.z, height - r, .0001, "right interpolated waterline" );
	require( strip.entry( V3{ 0, 0, 2 }, V3{ 0, 0, -5 }, r ).reach == 3, "exact seam has no unique owner" );
	auto shifted = strip;
	const V3 delta{ 4200, -2700, 30 };
	shifted.shift( delta );
	const auto rebased = shifted.entry( left + delta, right + delta, r );
	require( rebased.reach == inward.reach, "rebased crossing selected wrong owner" );
	near( rebased.fraction, inward.fraction, .00005, "rebased crossing time" );
	auto flowing = strip;
	flowing.disturb( {}, V3{ 1, 0, -.2f }, 3 );
	flowing.step( earth );
	const auto moving = flowing.entry( V3{ -1, 0, 4 }, V3{ -1, 0, -10 }, r );
	require( moving.reach && simd_all( moving.currentMps == flowing.sample( moving.pointCm ).currentMps ) &&
				 simd_length( moving.currentMps ) > 0,
			 "tracer sampled stale flow" );
}

using Drops = std::vector<water::Splash>;
void strike( FluidWorld& w, float xCm = 0, float alongCm = 0, bool continuous = true, uint64_t id = 872 ) {
	w.drive( id, V3{ xCm, 0, 6 }, 5 );
	w.step( earth );
	w.drive( id, V3{ xCm + alongCm, 0, 3 }, 5, continuous );
}
Drops collect( FluidWorld& w ) {
	Drops v;
	const auto count = w.drainSplashes( earth, [&]( const water::Splash& s ) {
		v.push_back( s );
		return water::Admission::Accepted;
	} );
	require( count == v.size(), "admitted count differs from receipts" );
	return v;
}
void splashReceipts() {
	auto w = setup();
	const auto before = w.balance();
	strike( w );
	auto denied = w, ignored = w, again = w;
	Drops refused;
	const auto n = denied.drainSplashes( earth, [&]( const water::Splash& s ) {
		refused.push_back( s );
		return water::Admission::Denied;
	} );
	require( n == 0 && !refused.empty() && collect( denied ).empty() &&
				 !denied.settle( refused.front().cargo, {}, {} ),
			 "denied ticket escaped or replayed" );
	denied.step( earth );
	ignored.step( earth );
	identical( image( denied ), image( ignored ), "refund altered wave or foam pressure" );
	near( denied.balance().liquidM3, before.liquidM3, 1.e-11, "denial depleted source" );
	require( denied.balance().airborneKg == 0 && denied.balance().sprayWorkJ == 0 && collect( ignored ).empty(),
			 "denied or unconsumed splash spent work or escaped" );
	const auto v = collect( w ), repeated = collect( again );
	require( v.size() >= 2 && v.size() <= 16 && v.size() == repeated.size() && w.digest() == again.digest() &&
				 collect( w ).empty(),
			 "unstable or multiply delivered release" );
	double kg = 0, energy = 0;
	const auto& d = water::standard.data;
	for ( size_t i = 0; i < v.size(); ++i ) {
		const auto& s = v[i];
		require( s.reach == pool.id && s.cargo.id && s.cargo.kg > 0 && s.velocityMps.z > 0 &&
					 s.positionCm.z > s.radiusCm && s.radiusCm >= d.sprayMinRadiusCm &&
					 s.radiusCm <= d.sprayMaxRadiusCm,
				 "invalid launch geometry or budget" );
		require( s.seed == repeated[i].seed && s.cargo.id == repeated[i].cargo.id &&
					 simd_all( s.positionCm == repeated[i].positionCm ) &&
					 simd_all( s.velocityMps == repeated[i].velocityMps ),
				 "copy diverged on committed spray" );
		near( s.start, 1. / 3., 1.e-6, "launch before water entry" );
		const double r = .01 * s.radiusCm;
		const double m = pool.densityKgM3 * ( 4. / 3. ) * std::numbers::pi * r * r * r;
		near( s.cargo.kg, m, 1.e-16, "cargo differs from actual submitted radius" );
		energy += .5 * m * simd_length_squared( s.velocityMps ) + m * ( -earth.z ) * .01 * s.positionCm.z +
				  4. * std::numbers::pi * r * r * d.tensionNm;
		kg += m;
	}
	const double entrained = ( 2. / 3. ) * std::numbers::pi * .04 * .04 * .04 * 1000;
	const double work = entrained * 3.6 * 3.6;
	const auto inFlight = w.balance();
	require( energy <= inFlight.sprayWorkJ * ( 1. + 1.e-6 ) &&
				 inFlight.sprayWorkJ <= d.sprayWorkFraction * work && kg <= d.sprayMassFraction * entrained &&
				 inFlight.minimumDepthM > 0,
			 "spray exceeded work or entrained mass" );
	near( inFlight.airborneKg, kg, 1.e-15, "airborne inventory" );
	near( inFlight.sprayM3, kg / 1000, 1.e-15, "source debit" );
	near( inFlight.liquidM3 + kg / 1000, before.liquidM3, 1.e-11, "inflight water creation" );
	w.step( earth );
	const auto after = w.balance();
	near( after.liquidM3 + kg / 1000, before.liquidM3, 1.e-11, "flow erased debit" );
	for ( auto it = v.rbegin(); it != v.rend(); ++it ) {
		const auto& s = *it;
		const auto entry = w.entry( V3{ s.positionCm.x, s.positionCm.y, 60 },
									V3{ s.positionCm.x, s.positionCm.y, -210 }, s.radiusCm );
		require( entry.reach == pool.id, "return path missed" );
		const V3 back{ s.velocityMps.x, s.velocityMps.y, -s.velocityMps.z };
		auto altered = s.cargo;
		altered.kg = std::nextafter( altered.kg, 1. );
		const auto prior = w.digest();
		require( !w.settle( altered, entry, back ) && prior == w.digest(), "altered mass accepted" );
		require( w.settle( s.cargo, entry, back ), "valid in-flight return rejected" );
		const auto done = w.digest();
		require( !w.settle( s.cargo, entry, back ) && !w.settle( s.cargo, {}, {} ) && done == w.digest(),
				 "return duplicated or simultaneously exported" );
	}
	require( collect( w ).empty(), "return created secondary spray recursively" );
	w.step( earth );
	const auto returned = w.balance();
	near( returned.liquidM3, before.liquidM3, 1.e-11, "closed bath after return" );
	near( returned.sprayWorkJ, inFlight.sprayWorkJ, 0, "return spent launch work twice" );
	require( returned.airborneKg == 0 && returned.sprayM3 == 0 && returned.exportedKg == 0 &&
				 returned.exchangeM3 == 0 && returned.rainM3 == 0 && returned.runoffM3 == 0,
			 "spray touched unrelated reservoirs or left a ghost account" );
	std::printf( "Spray %zu drops, %.9f kg, %.9f J, sealed delta %.4g m3\n", v.size(), kg, inFlight.sprayWorkJ,
				 returned.liquidM3 - before.liquidM3 );
}

void splashMotion() {
	auto still = setup();
	strike( still );
	auto shifted = still;
	const V3 offset{ 960000, -4600, 0 };
	shifted.shift( offset );
	const auto upright = collect( still ), rebased = collect( shifted );
	require( !upright.empty() && upright.size() == rebased.size(), "pending entry dropped on rebase" );
	auto current = pool;
	current.currentMps = { 1.2f, 0, 0 };
	auto coflow = setup( current );
	strike( coflow, 0, 1 );
	const auto moving = collect( coflow );
	require( moving.size() == upright.size(), "comoving strike changed droplet count" );
	auto forward = setup(), backward = setup();
	strike( forward, 0, 4 );
	strike( backward, 0, -4 );
	const auto ahead = collect( forward ), behind = collect( backward );
	require( ahead.size() == behind.size() && ahead.size() == upright.size(),
			 "oblique strike lost normal budget" );
	double bias = 0;
	for ( size_t i = 0; i < upright.size(); ++i ) {
		const auto& a = upright[i];
		const auto& b = moving[i];
		const auto& c = rebased[i];
		require( c.seed == a.seed && c.cargo.id == a.cargo.id && c.cargo.kg == a.cargo.kg &&
					 simd_all( c.velocityMps == a.velocityMps ),
				 "shift changed receipt" );
		near( simd_distance( c.positionCm - offset, a.positionCm ), 0, .05, "world offset changed launch rim" );
		near( simd_distance( b.velocityMps - current.currentMps, a.velocityMps ), 0, 2.e-6,
			  "water frame velocity lost" );
		near( b.radiusCm, a.radiusCm, 1.e-6, "current changed support size" );
		bias += ahead[i].velocityMps.x - behind[i].velocityMps.x;
	}
	require( bias > 0, "oblique crown ignored direction" );
	auto film = pool;
	film.lowCm.z = -.1f;
	auto thin = setup( film );
	strike( thin );
	const auto sparse = collect( thin );
	require( !sparse.empty() &&
				 thin.balance().airborneKg <= std::numbers::pi * .04 * .04 * .001 * 1000 * .020001,
			 "film supplied deep liquid" );
	require( thin.balance().minimumDepthM > 0, "spray drained a film below bed" );
	thin.step( earth );
	near( thin.balance().anomalyM3 + thin.balance().sprayM3, 0, 2.e-12, "shallow spray inventory" );
	auto bodyField = setup();
	Body body = sphere( V3{ 0, 0, 6 }, 1300, 5 );
	body.velocityMps.z = -3.6f;
	const auto initial = body;
	bodyField.apply( body, {} );
	auto copy = bodyField;
	const double loss =
		.5 * massKg( body ) *
		( simd_length_squared( initial.velocityMps ) - simd_length_squared( body.velocityMps ) );
	const auto fromBody = collect( bodyField );
	require( !fromBody.empty() &&
				 bodyField.balance().sprayWorkJ <= loss * water::standard.data.sprayWorkFraction,
			 "rigid ejection exceeds dissipated work" );
	Drops partial;
	unsigned i = 0;
	const auto selected = copy.drainSplashes( earth, [&]( const water::Splash& s ) {
		if ( ++i % 2 )
			return water::Admission::Denied;
		partial.push_back( s );
		return water::Admission::Accepted;
	} );
	double accepted = 0;
	for ( const auto& drop : partial )
		accepted += drop.cargo.kg;
	require( selected == partial.size() && selected > 0 && selected < fromBody.size(),
			 "partial admission ignored" );
	near( copy.balance().airborneKg, accepted, 1.e-14, "partial acceptance lost denial" );
	near( copy.balance().anomalyM3 + accepted / 1000, 0, 1.e-14, "partial debit not exact" );
}

void splashStreaming() {
	constexpr FluidBox source{ 900, { -450, -450, -200 }, { 450, 450, 0 } };
	constexpr FluidBox receiver{ 2, { 460, -100, -100 }, { 600, 100, 0 }, 1250 };
	auto w = setup( source );
	strike( w );
	auto drops = collect( w );
	require( drops.size() >= 3, "no receipts for streaming" );
	const double kg = w.balance().airborneKg;
	auto clone = w;
	w.step( earth );
	clone.step( earth );
	require( w.setWater( {} ), "splash eviction" );
	w.step( earth );
	require( !w.needsStep( earth ) && w.balance().airborneKg == kg,
			 "airborne cargo scheduled solver or vanished" );
	require( w.setWater( { &source, 1 } ), "reload carried source" );
	near( w.balance().anomalyM3, -kg / 1000, 2.e-15, "eviction replenished ejected mass" );
	const auto landing = w.entry( V3{ 0, 0, 3 }, V3{ 0, 0, -5 }, .1f );
	double returned = 0;
	for ( const auto& s : drops ) {
		require( w.settle( s.cargo, landing, V3{ 0, 0, -1 } ), "cargo invalid after source eviction" );
		returned += s.cargo.kg;
	}
	near( returned, kg, 1.e-15, "returned total" );
	near( w.balance().anomalyM3, 0, 1.e-14, "reloaded source minted return mass" );
	require( w.setWater( {} ) && w.setWater( { &source, 1 } ) && !w.needsStep( earth ),
			 "closed ticket account reactivated water" );

	require( clone.setWater( { &receiver, 1 } ), "recipient stream" );
	const auto e = clone.entry( V3{ 500, 0, 2 }, V3{ 500, 0, -8 }, .1f );
	require( e.reach == receiver.id, "receiver entry" );
	const auto lost = drops.back().cargo;
	drops.pop_back();
	require( clone.settle( lost, {}, {} ) && !clone.settle( lost, e, {} ), "expired packet returned twice" );
	for ( const auto& s : drops )
		require( clone.settle( s.cargo, e, V3{ 0, 0, -1 } ), "cross-density return" );
	auto b = clone.balance();
	near( b.anomalyM3, ( kg - lost.kg ) / 1250, 1.e-14, "recipient used source density" );
	near( b.exportedKg, lost.kg, 1.e-15, "solid strike missing" );
	require( b.airborneKg == 0, "settled tickets retained" );
	const std::array<FluidBox, 2> both{ source, receiver };
	require( clone.setWater( {} ) && clone.setWater( both ), "reload paired accounts" );
	b = clone.balance();
	near( b.sprayM3, kg / 1000 - ( kg - lost.kg ) / 1250, 1.e-14, "cross-density net after eviction" );
	near( b.anomalyM3 + b.sprayM3, 0, 1.e-14, "recipient mass doubled" );
	// A second allocation reuses a slot. It must never revalidate
	// an earlier handle or emit a recursive splash on return.
	strike( clone );
	const auto second = collect( clone );
	require( !second.empty() && second.front().cargo.id != drops.front().cargo.id &&
				 !clone.settle( drops.front().cargo, {}, {} ),
			 "old ticket aliased reused slot" );
}

void splashBounds() {
	const auto d = water::standard.data;
	const double available = water::dropKg( .0924f, 1000 );
	const float radius = water::dropRadiusCm( .18f, std::nextafter( available, 0. ), 1000, d );
	require( radius < .0924f && radius >= d.sprayMinRadiusCm &&
				 water::dropKg( radius, 1000 ) <= std::nextafter( available, 0. ),
			 "rounded radius exceeded available mass" );
	require( water::dropRadiusCm( .2f, 0, 1000, d ) == 0 &&
				 water::dropRadiusCm( .2f, .999 * water::dropKg( d.sprayMinRadiusCm, 1000 ), 1000, d ) == 0,
			 "minimum visual radius minted water" );
	auto malformed = d;
	malformed.sprayWorkFraction = 1.01f;
	require( !water::validResponse( malformed ), "unbounded splash work" );
	malformed = d;
	malformed.sprayMaxRadiusCm = .1f * d.sprayMinRadiusCm;
	require( !water::validResponse( malformed ), "reversed drop interval" );
	const auto slow = water::sheet( 5, .001f, 1, 9.81f, 1000, d );
	const auto fast = water::sheet( 5, .001f, 3.6f, 9.81f, 1000, d );
	require( slow.count == 0 && fast.count && fast.count <= 16, "capillary onset" );
	near( fast.speedMps, std::sqrt( .9 * .9 - 2. * d.tensionNm ), 2.e-6, "sheet speed" );
	auto air = setup();
	strike( air, 0, 0, false );
	require( collect( air ).empty(), "discontinuous pose released liquid" );
	air.step( earth );
	air.drive( 872, V3{ 0, 0, 7 }, 5 );
	require( collect( air ).empty(), "receding contact emitted spray" );
	auto quiet = setup();
	quiet.disturb( {}, V3{ 0, 0, -20 }, 1, .00001 );
	require( collect( quiet ).empty(), "rain or replay pressure created secondary spray" );
	auto still = setup();
	for ( int i = 0; i < 50; ++i )
		require( collect( still ).empty() && !still.needsStep( earth ), "dry event scheduled work" );
	auto batch = setup();
	for ( int i = 0; i < 16; ++i )
		batch.drive( 100 + i, V3{ float( i * 20 - 150 ), 0, 6 }, 5 );
	batch.step( earth );
	for ( int i = 0; i < 16; ++i )
		batch.drive( 100 + i, V3{ float( i * 20 - 150 ), 0, 3 }, 5 );
	auto crowded = collect( batch );
	require( crowded.size() == 64 && collect( batch ).empty(), "per-interval event bound" );
	batch.step( earth );
	near( batch.balance().anomalyM3 + batch.balance().sprayM3, 0, 2.e-11, "bounded offer queue lost liquid" );

	// A uniform pore return carries no extra angular-to-linear
	// impulse. The same impulse acts on a larger liquid mass. Compare
	// velocities at equal received mass and momentum at unequal mass.
	auto spinning = setup(), noRelease = spinning;
	Body b = sphere( V3{ 0, 0, 0 }, 2000, 5 );
	b.angularRadS = { 12, 0, 0 };
	Body control = b;
	spinning.apply( b, {}, [&]( Body&, const water::Contact& c ) {
		require( c.surfaceCm == 0 && c.bedCm == -200 && simd_all( c.centreCm == V3{} ) && c.pointCm.z < 0,
				 "missing geometric contact data" );
		return -.01;
	} );
	noRelease.apply( control, {} );
	require( simd_all( b.velocityMps == control.velocityMps ) &&
				 simd_all( b.angularRadS == control.angularRadS ),
			 "return changed the rigid reaction" );
	auto equalMass = noRelease;
	require( equalMass.disturb( {}, {}, 5.f, .00001 ), "equal delivery rejected" );
	spinning.step( {} );
	noRelease.step( {} );
	equalMass.step( {} );
	require( simd_all( spinning.sample( {} ).currentMps == equalMass.sample( {} ).currentMps ),
			 "uniform pore water injected spin as bulk translation" );
	near( spinning.balance().exchangeM3, -.00001, 1.e-13, "uniform return mass" );
	near( equalMass.balance().rainM3, .00001, 1.e-13, "independent control mass" );
	// The 9 m square pool has 30 cm pitch. Symmetry places one
	// quarter of the return in each central cell. Summing the two
	// half-face velocities with *pre-flux* mass recovers the dual
	// momentum on the staggered grid, including the four neighbouring
	// cells. The rest of the field is initially stationary.
	constexpr double mass = 1000. * .3 * .3 * 2.;
	double baselineY = 0, returnedY = 0;
	for ( int x = -75; x <= 75; x += 30 )
		for ( int y = -75; y <= 75; y += 30 ) {
			V3 p{ float( x ), float( y ), 0 };
			const V3 u = spinning.sample( p ).currentMps;
			require( simd_all( u == equalMass.sample( p ).currentMps ), "spin return changed a wet face" );
			baselineY += mass * noRelease.sample( p ).currentMps.y;
			const bool donor = std::abs( x ) == 15 && std::abs( y ) == 15;
			returnedY += ( mass + ( donor ? .0025 : 0. ) ) * u.y;
		}
	const double expectedY = -double( massKg( b ) ) * b.velocityMps.y *
							 std::exp( -double( SimulationTick ) * water::standard.data.bulkDecayPerS );
	require( std::abs( expectedY ) > 0 && std::abs( spinning.sample( {} ).currentMps.y ) <
											  std::abs( noRelease.sample( {} ).currentMps.y ),
			 "different liquid masses did not change velocity" );
	near( baselineY, expectedY, 5.e-6 * std::abs( expectedY ), "spin control momentum" );
	near( returnedY, baselineY, 1.e-6 * std::abs( expectedY ), "pore spin changed bulk impulse" );
	std::printf( "Spin momentum %.10g and %.10g N s against %.10g, exact matched delivery\n", baselineY,
				 returnedY, expectedY );
}

constexpr float peakRain = FOrraPrecipitation::LiquidKgM2S( 1.f );
void arealRain() {
	auto w = setup();
	require( !w.ownsRain(), "isolated tracers lost ownership before binding a field" );
	w.setRain( 0 );
	require( w.ownsRain() && !w.needsStep( earth ), "zero weather kept hydraulic owner ticking" );
	const auto dry = w.digest(), revision = w.revision();
	for ( float bad : { -1.f, nanValue, std::numeric_limits<float>::infinity() } ) {
		bool rejected = false;
		try {
			w.setRain( bad );
		} catch ( const std::invalid_argument& ) {
			rejected = true;
		}
		require( rejected, "bad rain flux accepted" );
	}
	w.setRain( 0 );
	ticks( w, 10 );
	require( dry == w.digest() && revision == w.revision(), "dry owner changed state" );
	near( peakRain, .007, 1.e-9, "liquid flux conversion" );
	w.setRain( peakRain );
	require( w.needsStep( earth ) && !w.active(), "weather dirtied the surface before delivery" );
	ticks( w, SimulationHz );
	const auto b = w.balance();
	near( b.exposedM2, 81., 2.e-5, "full catchment" );
	const double expected = b.exposedM2 * peakRain / 1000.;
	near( b.incidentM3, expected, 1.e-13, "physical precipitation clock" );
	near( b.rainM3, expected, 1.e-13, "full rain store" );
	near( b.anomalyM3, expected, 1.e-13, "uniform depositor changed volume" );
	near( b.runoffM3, 0., 0., "unfilled basin overflow" );
	near( w.sample( {} ).surfaceCm, .0007, 1.e-9, "thermal or visual clock accelerated rain" );
	require( simd_all( w.sample( {} ).currentMps == V3{} ) && w.rainSample( {} ).variance > 0,
			 "level rainfall manufactured current or missed short waves" );
	const auto words = image( w );
	require( words.size() == 4 + water::rainWords + 1 + water::rainHistoryWords && words[0].x == 1 &&
				 words[0].y == 0 && words[0].z == 4 && words[1].w == 0 && words[3].x == 0,
			 "uniform field shipped pressure or explicit packet words" );
	auto copy = w;
	w.setRain( 0 );
	copy.setRain( 0 );
	const auto surface = w.sample( {} ).surfaceCm;
	const auto crossing = w.entry( { 0, 0, surface + .0001f }, { 0, 0, surface - .0001f }, .00001f );
	require( crossing.reach == pool.id && crossing.fraction > 0 && crossing.fraction < 1,
			 "uniform mode absent from swept water bound" );
	// A detached drop has already left its first receiver. It is still
	// delivered on the ordinary explicit path after the sky turns dry.
	constexpr double detached = 2.7e-8;
	w.disturb( {}, V3{ 0, 0, -.0001f }, .12f, detached );
	copy.disturb( {}, V3{ 0, 0, -.0001f }, .12f );
	ticks( w, 1 );
	ticks( copy, 1 );
	require( w.ownsRain(), "cessation returned authority to tracers" );
	near( w.balance().incidentM3, expected, 1.e-13, "detached water became weather" );
	near( w.balance().rainM3, expected + detached, 1.e-13, "detached drop lost" );
	near( w.balance().anomalyM3 - copy.balance().anomalyM3, detached, 2.e-13,
		  "deferred foreground impact duplicated level" );
	for ( V3 gravity : { V3{}, V3{ 0, 0, 9.81f }, V3{ 9.81f, 0, 0 }, V3{ 3, 0, -4 }, earth * .25f } ) {
		auto dense = pool;
		dense.densityKgM3 = 1250;
		auto receiver = setup( dense );
		receiver.setRain( peakRain );
		receiver.step( gravity );
		const auto state = receiver.balance();
		const double projected = gravity.z < 0 ? -gravity.z / simd_length( gravity ) : 0;
		near( state.incidentM3, state.exposedM2 * peakRain * projected / ( 1250. * SimulationHz ), 2.e-13,
			  "rain orientation or density" );
		near( receiver.rainSample( {} ).fluxKgM2s, peakRain * projected, 1.e-9,
			  "point flux differs from delivered" );
		if ( !projected )
			require( !receiver.rainSample( {} ).variance, "ascending rain excited rings" );
	}
	std::printf( "Rain %.6f m2, %.9f L/s, %.9f cm, %zu submitted words\n", b.exposedM2, expected * 1000,
				 surface, words.size() );
}
struct Panel {
	static constexpr float shelterFloorCm = -200.f;
	float low{}, high{};
	template <class Horizontal, class Pitched> void forEachShelter( Horizontal flat, Pitched ) const {
		flat( V2{ low, -100 }, V2{ high, 100 }, 60.f, 0.f );
	}
};
void rainShelter() {
	const FluidBox basin{ 2, { -10, -10, -10 }, { 10, 10, 0 } };
	auto w = setup( basin );
	Shelter roof;
	roof.load( Panel{ -12, 0 }, {} );
	w.setShelter( roof );
	w.setRain( peakRain );
	ticks( w, SimulationHz );
	auto check = [&]( float x, float expected ) {
		const auto site = w.rainSample( { x, 0, 0 } );
		require( site.exposure == expected && site.fluxKgM2s == peakRain * expected &&
					 ( site.variance > 0 ) == bool( expected ),
				 "shelter sample disagrees with rainfall" );
	};
	check( -2, 0 );
	check( 2, 1 );
	check( 12, 0 );
	near( w.balance().exposedM2, .02, 1.e-8, "partial area" );
	const double half = w.balance().incidentM3;
	near( half, .02 * peakRain / 1000, 3.e-14, "single-cell cover" );
	auto words = image( w );
	const unsigned at = unsigned( words[0].z );
	auto coverage = [&]( const Words& packed ) {
		unsigned address = unsigned( packed[at + 3].x ) >> 7;
		require( address > 0 && address < packed.size(), "missing rain visibility words" );
		return unsigned( packed[address].x );
	};
	require( coverage( words ) == 0xccccu, "receiver and render masks differ" );
	const auto before = w.revision();
	w.setShelter( roof );
	require( w.revision() == before, "unchanged shelter dirtied packing" );
	roof.load( Panel{ 0, 12 }, {} );
	w.setShelter( roof );
	check( -2, 1 );
	check( 2, 0 );
	require( coverage( image( w ) ) == 0x13333u && w.revision() > before, "moving shelter left stale mask" );
	ticks( w, SimulationHz );
	near( w.balance().incidentM3, 2 * half, 1.e-14, "mirror changed rainfall" );
	roof.load( Panel{ -12, 12 }, {} );
	w.setShelter( roof );
	require( !w.needsStep( earth ) && !w.active() && image( w ).size() == 1,
			 "shelter left optical or hydraulic work" );
	const auto closed = w.digest();
	ticks( w, 20 );
	require( closed == w.digest(), "fully shielded rain did work" );
	near( w.balance().rainM3, 2 * half, 1.e-14, "closed roof added water" );
	roof.load( Panel{ 13, 25 }, {} );
	w.setShelter( roof );
	ticks( w, 1 );
	const auto reopened = image( w );
	require( ( unsigned( reopened[int( reopened[0].z ) + 3].x ) & 127u ) == 1,
			 "old births replayed under lifted roof" );
	const std::array<FluidBox, 2> layers{ basin, FluidBox{ 3, { -10, -10, -100 }, { 10, 10, -99.9f } } };
	require( w.setWater( layers ), "stacked rain reaches" );
	near( w.balance().exposedM2, .04, 1.e-8, "top rain leaked to lower layer" );
	require( !w.rainSample( { 0, 0, -99.9f } ).exposure && w.rainSample( {} ).exposure == 1,
			 "vertical rain layer confusion" );
	require( w.setWater( { layers.data() + 1, 1 } ), "retire upper layer" );
	require( w.rainSample( { 0, 0, -99.9f } ).exposure == 1, "evicted top layer still caught water" );
	const double original = w.balance().liquidM3;
	w.setRain( 1.25f );
	ticks( w, SimulationHz );
	const auto overflow = w.balance();
	near( overflow.rainM3, original, 1.e-13, "millimetre film retention limit" );
	near( overflow.rainM3 + overflow.runoffM3, overflow.incidentM3, 1.e-13, "film overflow disappeared" );
	near( overflow.liquidM3, 2 * original, 1.e-13, "uniform mode lost mass at threshold" );
	require( overflow.runoffM3 > 0 && overflow.minimumDepthM > 0, "film runoff missing" );
	const FluidBox dryFilm{ 4, { -10, -10, -.01f }, { 10, 10, 0 } };
	auto nearDry = setup( dryFilm );
	nearDry.setRain( peakRain );
	ticks( nearDry, 8 );
	require( nearDry.balance().rainM3 > 0 && !nearDry.rainSample( {} ).variance && image( nearDry ).size() == 1,
			 "overdamped layer fabricated travelling rings" );
	auto underground = setup( FluidBox{ 5, { -10, -10, -1024 }, { 10, 10, -1023.9f } } );
	underground.setShelter( roof );
	underground.setRain( peakRain );
	require( !underground.needsStep( earth ) && !underground.balance().exposedM2,
			 "sewer ignored environment shelter floor" );
}

void rainEnergy() {
	const auto& d = water::standard.data;
	const auto band = water::RainBand::make( 2.f, 9.81f, 1000.f, d );
	const auto film = water::RainBand::make( .001f, 9.81f, 1000.f, d );
	near( band.speedCmS * .8, 14.7007733958, 1.e-4, "deep ring group velocity" );
	near( band.omega, 50.4356915542, 1.e-4, "deep ring frequency" );
	near( band.heightCm( .8f ) * 10, .10, .01, "single impact packet height at 0.8 s" );
	near( band.dropJ, 6.868641e-6, 2.e-11, "single drop available wave energy" );
	near( band.pitchCm * .5, band.widthCm + band.speedCmS, 1.e-5, "bounded four-cell support" );
	require( film.dropJ > 0 && film.dropJ < band.dropJ && film.heightCm( .8f ) < band.heightCm( .8f ) &&
				 film.damping > band.damping && !water::RainBand::make( 2.f, 0, 1000, d ).omega,
			 "rain omitted film depth or gravity" );
	// Integrate the flux-weighted diameter range independently using
	// the terminal speed law at reference acceleration and density.
	double power = 0, mass = 0;
	for ( int i = 0; i < 2048; ++i ) {
		double diameter = 2. * std::lerp( double( fall::sample.minimumRadiusMm ),
										  double( fall::sample.maximumRadiusMm ), ( i + .5 ) / 2048. );
		const double speed = 9.65 - 10.3 * std::exp( -.6 * diameter );
		const double volume = diameter * diameter * diameter;
		power += volume * .5 * speed * speed * .02 * std::pow( std::min( diameter / 2.8, 1. ), 3 );
		mass += volume;
	}
	near( band.powerPerFlux, power / mass, .00015, "energy quadrature or drop mass weighting" );
	auto w = setup();
	w.setRain( peakRain );
	ticks( w, SimulationHz );
	const auto site = w.rainSample( {} );
	const double incident = peakRain * power / mass;
	const double energy = incident * ( -std::expm1( -2. * band.damping ) ) / ( 2. * band.damping );
	near( site.energyJm2, energy, 2.e-6, "energy injection and amplitude decay" );
	require( site.energyJm2 < incident && site.resolvedVariance > 0 && site.resolvedVariance < site.variance,
			 "coherent samples duplicated rain energy" );
	const double area = std::pow( .01 * band.pitchCm, 2 );
	near( site.resolvedVariance,
		  band.probability( peakRain ) * band.dropJ * ( 1. - band.tail ) /
			  ( area * 2. * band.damping * band.varianceDenominator ),
		  1.e-9, "resolved one-second reserve" );
	ticks( w, SimulationHz );
	near( w.rainSample( {} ).resolvedVariance, site.resolvedVariance, 2.e-9, "history energy double counted" );
	const double level = w.balance().rainM3;
	w.setRain( 0 );
	ticks( w, SimulationHz );
	near( w.rainSample( {} ).resolvedVariance, 0, 2.e-9, "expired annuli remained coherent" );
	require( w.rainSample( {} ).variance > 0 && w.rainSample( {} ).variance < site.variance,
			 "cessation froze or abruptly removed unresolved slope" );
	ticks( w, 12 * SimulationHz );
	require( !w.needsStep( earth ) && image( w ).size() == 1, "residual rain never settled" );
	near( w.balance().rainM3, level, 1.e-14, "optical decay drained storage" );
	const auto revision = w.revision(), before = w.digest();
	ticks( w, 20 );
	require( w.revision() == revision && w.digest() == before, "sleeping field consumed time" );
	w.setRain( peakRain );
	ticks( w, 1 );
	require( w.revision() != revision && w.rainSample( {} ).variance > 0, "rain failed to restart" );
	auto bad = d;
	bad.rainHalfWidthCm = 0;
	require( !water::validResponse( bad ), "zero ring width accepted" );
	bad = d;
	bad.rainTrackedShare = nanValue;
	require( !water::validResponse( bad ), "invalid tracked share" );
	bad = d;
	bad.rainTrackedShare = 0;
	const water::Profile coarse{ water::standard.uuid, bad };
	FluidWorld unresolved( coarse );
	require( unresolved.setWater( { &pool, 1 } ), "alternate rain profile" );
	unresolved.setRain( peakRain );
	ticks( unresolved, SimulationHz );
	require( unresolved.rainSample( {} ).resolvedVariance == 0 &&
				 unresolved.rainSample( {} ).variance == site.variance,
			 "turning off individual rings changed physical variance" );
	std::printf( "Rain band %.6f cm/s, %.6f mm at 0.8s, %.9f J/m2, slope %.9f incl %.9f coherent\n",
				 band.speedCmS, band.heightCm( .8f ) * 10, site.energyJm2, site.variance,
				 site.resolvedVariance );
}

void rainSeams() {
	std::array<FluidBox, 2> reaches{ FluidBox{ 1, { -5000, -785, -257 }, { 0, 785, -57 } },
									 FluidBox{ 2, { 0, -785, -257 }, { 5000, 785, -57 } } };
	FluidWorld w;
	require( w.setWater( reaches ), "paired rain reaches" );
	w.setRain( peakRain );
	w.drainWakeBounds( []( rigid::Bounds ) {} );
	int batches = 0;
	for ( int i = 0; i < 12; ++i )
		w.step( earth, [&]( int n, auto work ) {
			++batches;
			for ( int j = n - 1; j >= 0; --j )
				work( j );
		} );
	const auto a = w.balance();
	near( a.exposedM2, 1570, .0006, "river parcel area" );
	near( a.anomalyM3, a.incidentM3, 1.e-12, "common rise seam loss" );
	require( !batches, "steady uniform rain dispatched idle hydraulic jobs" );
	int wakes = 0;
	w.drainWakeBounds( [&]( rigid::Bounds ) { ++wakes; } );
	require( !wakes, "micrometre rise woke sleeping bodies" );
	const auto initial = w.digest();
	const auto pack = image( w );
	std::swap( reaches[0], reaches[1] );
	require( w.setWater( reaches ) && w.digest() == initial, "order reset rainfall" );
	const unsigned d = unsigned( pack[0].z );
	require( d && pack[0].x == 2 && ( ( unsigned( pack[3].w ) >> 6 ) & 63u ) == 1 &&
				 !( unsigned( pack[6].w ) & 63u ),
			 "rain-only seam omitted side links" );
	const auto base = [&]( int i ) {
		V4 origin = pack[d + i * water::rainWords], band = pack[d + i * water::rainWords + 1];
		return origin.xy + ( origin.zw - pack[1 + 3 * i].xy / band.x );
	};
	near( simd_length( base( 0 ) - base( 1 ) ), 0, 2.e-5, "parcel seams changed rain addresses" );
	const V3 shift{ -960000, 8000, 0 };
	w.shift( shift );
	identical( image( w, -shift ), pack, "rebase changed world ring addresses" );
	w.shift( -shift );
	auto copy = w;
	w.setShelter( WaterScreen{ -5500, 0 } );
	copy.setShelter( WaterScreen{ -5500, 0 } );
	for ( int i = 0; i < 12; ++i ) {
		w.step( earth, [&]( int n, auto work ) {
			for ( int j = n - 1; j >= 0; --j )
				work( j );
		} );
		copy.step( earth );
	}
	require( w.digest() == copy.digest(), "worker order changed covered rain" );
	near( w.balance().incidentM3, 1.5 * a.incidentM3, 1.e-11, "moving cover did not halve intake" );
	near( w.balance().anomalyM3, w.balance().incidentM3, 1.e-11, "mixed-mode seam mass" );
	require( !w.rainSample( { -25, 0, -57 } ).variance && w.rainSample( { 25, 0, -57 } ).variance > 0,
			 "shelter crossed river parcel seam" );
	w.disturb( { 1, 0, -57 }, { 0, 0, -1 }, 4 );
	ticks( w, 4 );
	near( w.balance().anomalyM3, w.balance().incidentM3, 1.e-10, "impact changed atmospheric supply" );
	const FluidBox small{ 8, { -10, -10, -40 }, { 10, 10, 0 } };
	auto quiet = setup( small );
	quiet.setRain( .625f );
	quiet.drainWakeBounds( []( rigid::Bounds ) {} );
	ticks( quiet, SimulationHz );
	quiet.drainWakeBounds( [&]( rigid::Bounds ) { ++wakes; } );
	require( wakes == 1, "accumulating rain failed to wake at a meaningful change" );
	near( quiet.sample( {} ).surfaceCm, .0625, 2.e-7, "deferred rise lost at sleeper wake" );
	// Reconnect an initially isolated, elevated water column.
	std::array<FluidBox, 2> ext{ small, FluidBox{ 9, { 10, -10, -40 }, { 30, 10, 0 } } };
	quiet.setRain( 0 );
	require( quiet.setWater( ext ), "linking new parcel" );
	ticks( quiet, 5 );
	require( quiet.sample( { 20, 0, 0 } ).surfaceCm > 0, "stored rain failed to flow across a new seam" );
	near( quiet.balance().anomalyM3, quiet.balance().incidentM3, 2.e-12, "extending stream lost intake" );
}

// Independently decode one candidate per world-space cell. No test stores
// an image-derived time, camera or event address.
V3 rainKey( int x, int y, unsigned second ) {
	unsigned u[3] = { unsigned( x ), unsigned( y ), second };
	for ( auto& a : u )
		a = 1664525u * a + 1013904223u;
	for ( int j = 0; j < 2; ++j ) {
		for ( int i = 0; i < 3; ++i )
			u[i] += u[( i + 1 ) % 3] * u[( i + 2 ) % 3];
		if ( !j )
			for ( auto& a : u )
				a ^= a >> 16;
	}
	return V3{ float( u[0] >> 8 ), float( u[1] >> 8 ), float( u[2] >> 8 ) } / 16777216.f;
}
void rainSubmission() {
	auto w = setup();
	w.setRain( peakRain );
	ticks( w, SimulationHz );
	WaterHistory history;
	auto a = renderWater( w, history );
	require( history.active(), "rain submission omitted history" );
	identical( a, image( w ), "first draw lost coherent rain" );
	const auto digest = w.digest();
	const int at = int( a[0].z ), clock = int( a[0].w );
	const V4 band = a[at + 1], shape = a[at + 2], info = a[at + 3], time = a[clock];
	require( time.x == 0 && time.y == 1 && time.z == SimulationHz && time.w == 1 && time.z == info.x &&
				 info.z > 0 && info.z < info.y,
			 "invalid ring directory" );
	const auto rain = water::RainBand::make( 2.f, 9.81f, 1000, water::standard.data );
	const auto visible = [&]( const Words& words ) {
		const auto stamp = words[clock];
		int live = 0;
		for ( int i = -3; i < 3; ++i ) {
			for ( int j = -3; j < 3; ++j ) {
				const float launch = rainKey( i, j, 0x9d366179u ).z * stamp.z;
				float age = stamp.x - launch;
				const unsigned epoch = ( unsigned( stamp.y ) - unsigned( age < 0 ) ) & 0xffffffu;
				if ( age < 0 )
					age += stamp.z;
				const V3 event = rainKey( i, j, epoch );
				const int slot = ( int( stamp.x + stamp.z ) - 1 - int( age ) ) % int( stamp.z );
				require( slot >= 0 && slot < SimulationHz, "history address escaped the stream" );
				const float rate = words[clock + 1 + slot / 4][slot % 4];
				if ( event.z >= rate * info.w )
					continue;
				++live;
				const float t = age * stamp.w / stamp.z;
				const float radius = t * band.w;
				const V2 p = ( V2{ float( i ), float( j ) } + event.xy ) * band.x + V2{ radius, 0 };
				const V2 xy = a[at].zw + ( p - a[1].xy ) / band.x;
				const V2 offset = ( xy - ( V2{ float( i ), float( j ) } - a[at].xy ) - event.xy ) * band.x;
				near( simd_length( offset ), radius, .00013, "camera-independent candidate misplaced" );
				const float amp =
					std::min( shape.y, shape.x / std::sqrt( std::max( .5f * shape.w, radius ) ) ) *
					std::exp( -shape.z * t );
				near( amp, rain.heightCm( t ), 1.e-7, "wrong radial falloff" );
				require( radius + shape.w <= .5f * band.x, "four-cell stencil dropped a live annulus" );
				const double r = radius + .2 * shape.w;
				const auto elevation = [&]( double d ) {
					const double u = ( d - radius ) / shape.w;
					return amp * std::pow( 1 - u * u, 2 ) *
						   std::cos( band.y * d - band.z * t + .5 * std::numbers::pi );
				};
				const double phase = band.y * r - band.z * t + .5 * std::numbers::pi;
				const double slope =
					-amp * .96 * ( band.y * .96 * std::sin( phase ) + .8 * std::cos( phase ) / shape.w );
				near( ( elevation( r + .0001 ) - elevation( r - .0001 ) ) / .0002, slope, 1.e-7,
					  "rain normal disagrees with packet envelope" );
			}
		}
		return live;
	};
	require( visible( a ) == 36, "peak flux did not fill bounded arrivals" );
	identical( a, renderWater( w, history ), "repeated rain draw changed the field" );
	require( digest == w.digest(), "renderer advanced physics" );
	ticks( w, 4 );
	WaterHistory previous = history;
	V4 shortWord{ 1, 2, 3, 4 };
	require( !w.pack( { &shortWord, 1 }, {}, &history, true ) && simd_all( shortWord == V4{ 1, 2, 3, 4 } ),
			 "failed rain pack committed" );
	const auto b = renderWater( w, history );
	identical( b, renderWater( w, previous ), "failed draw changed the following exposure" );
	identical( b, renderWater( w, history ), "same rain state changed exposure" );
	const int data = int( b[0].z );
	const float angular = 4.f * SimulationTick * band.z;
	const float gain = std::sin( .5f * angular ) / ( .5f * angular );
	near( b[data + 2].x, shape.x * gain, 1.e-7, "missing angular rain filter" );
	near( b[data + 3].z, w.rainSample( {} ).resolvedVariance * gain * gain, 1.e-9, "shutter lost variance" );
	ticks( w, 8 );
	const auto stale = renderWater( w, history );
	require( stale[data + 2].x == 0 && stale[data + 3].z == 0 && stale[data + 3].y > 0,
			 "low-rate shutter aliased rings or suppressed roughness" );
	identical( renderWater( w, history, true ), image( w ), "rain cut kept old exposure" );
	w.setRain( 0 );
	ticks( w, 60 );
	const auto tail = image( w );
	const int live = visible( tail );
	require( live > 0 && live < 36, "birth history failed to stop at last rain interval" );
	ticks( w, 60 );
	require( !visible( image( w ) ), "stale rain events survived an entire dry history" );
	w.setWind( { 13, 0, 0 } );
	w.setRain( peakRain );
	w.setShelter( WaterScreen{ -40, 20 } );
	w.disturb( { 105, 5, 0 }, { 0, 0, -1 }, 5 );
	ticks( w, 4 );
	const auto combined = image( w );
	require( combined[0].y == 4 && combined[0].z == 5 && combined[0].w == 9 && combined[1].w > combined[0].w &&
				 combined[3].x > 0 && combined[4].x > combined[3].y &&
				 ( unsigned( combined[8].x ) >> 7 ) > combined[3].y,
			 "wind and rain directories overlapped hydraulic data" );
	require( w.setWater( {} ) && !w.needsStep( earth ) && renderWater( w, history ).size() == 1 &&
				 !history.active(),
			 "streamed-out rain retained receiver or history" );
}

// A closed-face oracle independent of the runtime projection solver.
// Clip the six polygons. Apply divergence in X, for which flat water
// and bed caps have zero normal component. Triangle barycentric
// integrals give the x, x²/2, xy and xz surface moments in cm.
water::Section faceReference( const Body& body, float surface, float bed ) {
	using D = simd_double3;
	const V3 h = body.shape.halfCm;
	const auto rotation = simd_quaternion( body.rotation );
	D axis[3]{};
	for ( int i = 0; i < 3; ++i ) {
		V3 v{};
		v[i] = h[i];
		const auto rotated = simd_act( rotation, v );
		axis[i] = { rotated.x, rotated.y, rotated.z };
	}
	double volume = 0;
	D moment{};
	for ( int i = 0; i < 3; ++i )
		for ( double sign : { -1., 1. } ) {
			D p = sign * axis[i], u = axis[( i + 1 ) % 3], v = sign * axis[( i + 2 ) % 3];
			std::array<D, 8> polygon{ p - u - v, p + u - v, p + u + v, p - u + v };
			int n = 4;
			const auto trim = [&]( double plane, double direction ) {
				std::array<D, 8> clipped{};
				int out = 0;
				for ( int j = 0; j < n; ++j ) {
					auto a = polygon[j], b = polygon[( j + 1 ) % n];
					const bool wet = ( a.z - plane ) * direction <= 0;
					if ( wet )
						clipped[out++] = a;
					if ( wet != ( ( b.z - plane ) * direction <= 0 ) )
						clipped[out++] = a + ( ( plane - a.z ) / ( b.z - a.z ) ) * ( b - a );
				}
				n = out;
				polygon = clipped;
			};
			trim( double( surface ) - body.positionCm.z, 1. );
			trim( double( bed ) - body.positionCm.z, -1. );
			for ( int j = 2; j < n; ++j ) {
				const auto a = polygon[0], b = polygon[j - 1], c = polygon[j], sum = a + b + c;
				const double area = .5 * simd_cross( b - a, c - a ).x;
				volume += sum.x * area / 3.;
				moment += ( sum.x * sum + a.x * a + b.x * b + c.x * c ) * ( area / 12. );
			}
		}
	moment.x *= .5;
	const double whole = 8. * h.x * h.y * h.z;
	moment *= .01 / whole;
	return { float( volume / whole ), V3{ float( moment.x ), float( moment.y ), float( moment.z ) } };
}

void polyhedronControls() {
	// Jolt TestConvexHullShapeSubmergedVolume mapped from Y-up metres
	// to X, -Z, Y centimetres. A reflected complete box has equal support.
	auto b = sphere( V3{ 0, 0, 100 } );
	b.shape.kind = Geometry::Box;
	b.rotation = simd_quaternion( .1f * std::numbers::pi_v<float>, V3{ 0, -1, 0 } ).vector;
	double volumeError = 0, momentError = 0;
	const auto check = [&]( float surface, float bed ) {
		const auto clipped = faceReference( b, surface, bed ), s = water::section( b, surface, bed );
		const double dv = std::abs( double( clipped.fraction ) - s.fraction );
		const double dm = simd_distance( clipped.momentM, s.momentM );
		volumeError = std::max( volumeError, dv );
		momentError = std::max( momentError, dm );
		near( dv, 0, 1.e-6, "body-relative slab volume disagrees with clipped polyhedron" );
		near( dm, 0, 1.e-6, "body-relative slab moment disagrees with clipped polyhedron" );
		if ( s.fraction > .005f )
			near( simd_distance( s.momentM / s.fraction, clipped.momentM / clipped.fraction ), 0, 1.e-4,
				  "centre of buoyancy disagrees with clipped polyhedron" );
	};
	for ( V3 scale : { V3{ 1, 1, 1 }, V3{ 2, .5f, 3 }, V3{ -2, .5f, 3 } } ) {
		b.shape.halfCm = simd_abs( scale ) * V3{ 100, 300, 200 };
		for ( float top : { -1000.f, 0.f, 100.f, 200.f, 1000.f } )
			check( top, -2000 );
	}
	// Tetrahedral end cut, trapezoidal middle, oblique finite slab,
	// near-parallel face and the dry and full controls.
	b.shape.halfCm = { 19, 63, 12 };
	b.positionCm.z = 0;
	for ( float angle : { .000005f, .009f, .47f, 1.28f, 2.3f } ) {
		b.rotation = simd_quaternion( angle, simd_normalize( V3{ 1, 2, 3 } ) ).vector;
		for ( float top : { -130.f, -32.f, -8.f, 0.f, 5.f, 18.f, 120.f } ) {
			check( top, -130 );
			check( top, top - .1f );
			check( top, top - 9.f );
		}
	}
	std::printf( "Clipped hull maximum fraction error %.9g, first moment %.9g m\n", volumeError, momentError );
}
void thinLayerPrecision() {
	// An upper cap can survive between two cuts that round to one as
	// floats. The mirrored lower cap must have the opposite first moment.
	for ( float r : { 10.f, 100.f, 300.f } ) {
		const Body b = sphere( {}, 1000, r );
		const float bed = r - .01f;
		const double t = ( double( r ) - bed ) / r;
		const double expected = .25 * t * t * ( 3. - t );
		const double centroid = .0075 * r * ( 2. - t ) * ( 2. - t ) / ( 3. - t );
		const auto top = water::section( b, r, bed ), bottom = water::section( b, -bed, -r );
		near( top.fraction, expected, expected * 2.e-6, "thin upper spherical cap lost" );
		near( bottom.fraction, expected, expected * 2.e-6, "thin lower spherical cap lost" );
		near( top.momentM.z / top.fraction, centroid, 2.e-6, "thin upper cap centroid" );
		near( bottom.momentM.z / bottom.fraction, -centroid, 2.e-6, "thin lower cap centroid" );
		near( water::section( b, bed, bed ).fraction, 0, 0, "empty cut acquired mass" );
	}
	auto slab = sphere();
	slab.shape = { Geometry::Box, { 100, 50, 10 } };
	const auto sample = [&]( float angle ) {
		Body b = slab;
		const auto q = simd_quaternion( angle, V3{ 0, 1, 0 } );
		b.rotation = q.vector;
		const auto s = water::section( b, 0, -200 );
		const auto m = simd_act( simd_conjugate( q ), s.momentM );
		near( s.fraction, .5, 1.e-7, "central plane erased half volume" );
		near( m.x, std::tan( double( angle ) ) / .6, 4.e-11, "near-horizontal axis discarded" );
		auto w = setup();
		w.apply( b, earth );
		near( b.velocityMps.z, -.5 * earth.z * SimulationTick, 1.e-7, "small heel changed vertical impulse" );
		return b.angularRadS.y;
	};
	const float positive = sample( .000005f ), negative = sample( -.000005f );
	require( positive < 0 && negative > 0, "slight heel failed to right itself" );
	near( positive, -negative, 1.e-11, "mirrored heel changed restoring impulse" );
	near( sample( 0 ), 0, 0, "level slab gained torque" );
	auto ex = sphere();
	ex.shape = { Geometry::Box, { 120, 27, 30 } };
	ex.rotation = simd_quaternion( .000002f, simd_normalize( V3{ 1, 2, 0 } ) ).vector;
	auto partial = water::section( ex, 30, 29.99f ), oracle = faceReference( ex, 30, 29.99f );
	near( partial.fraction, oracle.fraction, 3.e-8, "very thin oblique cap volume" );
	near( simd_distance( partial.momentM, oracle.momentM ), 0, 5.e-8, "very thin oblique cap arm" );
	std::printf( "Thin slab restoring Δω %.9g rad/s, mirror %.9g rad/s\n", positive, negative );
}

// Compare the shader's local carrier coefficient with an actual integral
// over the pixel, including curvature of the front across the long axis.
void ringFootprint() {
	using namespace fluid_filter;
	const auto band = water::RainBand::make( 2.f, 9.81f, 1000.f, water::standard.data );
	const float k = band.k * .01f, k2 = k * k, maxRadius = .5f * band.pitchCm;
	const auto grazing = footprint( V2{ .5f, 0 }, V2{ 0, 4 } );
	double re = 0., im = 0.;
	constexpr int N = 48;
	for ( int i = 0; i < N; ++i )
		for ( int j = 0; j < N; ++j ) {
			const double x = 15. + .5 * ( ( i + .5 ) / N - .5 ), y = 4. * ( ( j + .5 ) / N - .5 );
			const double phase = k * ( std::hypot( x, y ) - 15. );
			re += std::cos( phase );
			im += std::sin( phase );
		}
	const double integral = std::hypot( re, im ) / ( N * N );
	const float value = radial( grazing, V2{ 1, 0 }, 15, k2 );
	require( k * 4.f > std::numbers::pi_v<float> && integral > .9,
			 "major-axis test no longer challenges grazing filter" );
	near( value, integral, .002, "resolvable grazing wave suppressed" );
	near( radial( grazing, V2{ 0, 1 }, 15, k2 ), 0, 0, "unresolved wave front aliased along long axis" );
	near( radial( grazing, V2{ 1, 0 }, 1, k2 ), 0, 0, "tightly curved front ignored tangential span" );
	near( radial( grazing, V2{ .6f, 0 }, .25f, k2 ), 0, 0, "regularized centre amplified grazing wave" );
	near( radial( footprint( V2{ 0, 4 }, V2{ -.5f, 0 } ), V2{ -1, 0 }, 15, k2 ), value, 1.e-7,
		  "mirrored aperture changed gain" );
	near( radial( footprint( V2{ .3f, .4f }, V2{ -3.2f, 2.4f } ), V2{ .6f, .8f }, 15, k2 ), value, 1.e-7,
		  "rotated aperture changed gain" );
	const auto point = footprint( V2{}, V2{} );
	near( radial( point, V2{ 1, 0 }, 0, k2 ), 1, 0, "point sample attenuated" );
	near( meanPower( point, k2 ), 1, 0, "point power attenuated" );
	require( !unresolved( point, k2, maxRadius ) && !unresolved( grazing, k2, maxRadius ),
			 "near rain rejected before sampling" );
	// Every rejected case must fail for all tested orientations and for
	// short, long and intermediate radii. Include sheared and rank-one pixels.
	const auto far = footprint( V2{ 3, 0 }, V2{ 0, 3 } );
	const auto edge = footprint( V2{ .3f, 0 }, V2{ 47, 0 } );
	require( unresolved( far, k2, maxRadius ) && unresolved( edge, k2, maxRadius ),
			 "far rain candidate hashes not skipped" );
	for ( const auto aperture : { far, edge, footprint( V2{ .1f, .5f }, V2{ .4f, 6.f } ),
								  footprint( V2{ 2, 1 }, V2{ -1, 4 } ), grazing } ) {
		if ( !unresolved( aperture, k2, maxRadius ) )
			continue;
		for ( int j = 0; j < 64; ++j ) {
			const float p = j * std::numbers::pi_v<float> / 64;
			for ( float r : { .12f, .35f, 1.f, 4.f, 12.f, maxRadius } )
				near( radial( aperture, V2{ std::cos( p ), std::sin( p ) }, r, k2 ), 0, 0,
					  "early rejection lost a resolved wave" );
		}
	}
	const auto angular = [&]( Pixel p ) {
		double sum = 0;
		for ( int i = 0; i < 512; ++i ) {
			const double a = ( i + .5 ) * std::numbers::pi / 512;
			const double x = std::cos( a ), y = std::sin( a );
			const double q2 =
				k2 * ( std::pow( p.dx.x * x + p.dx.y * y, 2 ) + std::pow( p.dy.x * x + p.dy.y * y, 2 ) );
			const double t =
				std::clamp( ( q2 - 4.84 ) / ( std::numbers::pi * std::numbers::pi - 4.84 ), 0., 1. );
			const double g = ( 1. - q2 / 24. ) * ( 1. - t * t * ( 3. - 2. * t ) );
			sum += g * g;
		}
		return sum / 512.;
	};
	const auto nearPixel = footprint( V2{ .16f, .2f }, V2{ -.1f, .5f } );
	near( meanPower( nearPixel, k2 ), angular( nearPixel ), 2.e-7, "resolved angular energy" );
	near( meanPower( far, k2 ), 0, 0, "far rain lost unresolved energy" );
	const double expected = angular( grazing );
	near( meanPower( grazing, k2 ), expected, .01, "grazing coherent power incorrectly assigned to roughness" );
	std::printf( "Ring aperture %.9f amplitude vs %.9f integral, power %.9f vs %.9f angular\n", value, integral,
				 meanPower( grazing, k2 ), expected );
}

// Launch sampled precipitation onto a removable cover above a basin.
// Once ejection is complete, remove the cover for the return.
// The areal field owns the rain even when the shower has just ended.
void splashOwnership() {
	const FluidBox basin{ 35, { -950, -950, -200 }, { 950, 950, 0 } };
	weather::Exposure air;
	RigidIndex scene;
	Collider deck;
	deck.id = ( 1ull << 60 ) | 1;
	deck.positionCm = V3{ 0, 0, 1.5f };
	deck.shape.halfCm = V3{ 900, 900, .5f };
	deck.group = sceneryGroup;
	deck.material = Material::Iron;
	deck.friction = .37f;
	deck.restitution = .21f;
	scene.build( { &deck, 1 } );
	auto p = std::make_unique<Particles>();
	for ( int i = 0; i < 25; ++i )
		p->weather( air, V3{ 0, 0, -530 }, 2, 0, 0, 1 );
	FluidWorld clear;
	for ( int step = 0; step < 75; ++step ) {
		p->step( scene, clear, air, earth );
		if ( std::none_of( p->active().begin(), p->active().end(),
				[]( const auto& q ) { return q.material == Material::Water; } ) )
			break;
	}
	require( !p->active().empty() && p->rainBalance().splashed > 0, "No airborne splash" );
	for ( const auto& q : p->active() )
		require( q.precipitation && q.material == Material::Spray && !q.cargo.id,
				 "Secondary field trial contains a different source" );
	scene.build( {} );
	// A secondary drop may be too small for a separate rendered ring.
	// Measure accepted momentum at the actual receiver instead.
	struct Collector : FluidWorld {
		double receivedNs = 0.;
		size_t accepted = 0;
		bool disturb( V3 point, V3 impulse, float r, double volume ) {
			if ( !FluidWorld::disturb( point, impulse, r, volume ) )
				return false;
			receivedNs += simd_length( impulse );
			++accepted;
			return true;
		}
	};
	double controlNs = 0.;
	for ( bool bound : { false, true } ) {
		auto active = std::make_unique<Particles>( *p );
		Collector w;
		require( w.setWater( { &basin, 1 } ), "No splash receiver" );
		if ( bound )
			w.setRain( 0.f );
		for ( int i = 0; i < 120 && !active->active().empty(); ++i ) {
			active->step( scene, w, air, earth );
			w.step( earth );
		}
		const auto& b = active->rainBalance();
		std::printf( "Splash active %zu immersed %llu accepted %zu Ns %.12g delivered %.12g\n",
					 size_t( active->active().size() ), static_cast<unsigned long long>( active->immersed() ), w.accepted, w.receivedNs, b.deliveredM3 );
		require( active->active().empty() && w.accepted && w.receivedNs > 0. && b.deliveredM3 > 0.,
				 "No splash crossed the free surface with momentum" );
		require( w.accepted == active->immersed(), "A real secondary impact went missing" );
		if ( !bound )
			controlNs = w.receivedNs;
		else
			near( w.receivedNs, controlNs, 2.e-4 * controlNs, "Lost or duplicated secondary impulse" );
		near( b.admittedM3, b.retainedM3 + b.deliveredM3 + b.lostM3, 1.e-12, "Splash trajectory budget" );
		const auto account = w.balance();
		std::printf("Secondary tracer owner %u delivered %.15g booked %.15g anomaly %.15g\n", unsigned(bound),
				b.deliveredM3, account.rainM3, account.anomalyM3 );
		near( account.incidentM3, 0., 0., "Splash invented a new shower" );
		near( account.rainM3, bound ? 0. : b.deliveredM3, 1.e-13, "Secondary tracer violated supply ownership" );
		near( account.anomalyM3, account.rainM3, 1.e-9, "Splash impulse produced volume" );
	}
}

void fieldOwnership() {
	const FluidBox basin{ 33, { -800, -800, -200 }, { 800, 800, 0 } };
	weather::Exposure air;
	RigidIndex scene;
	scene.build( {} );
	// Sample direct atmospheric crossings with steady rain and then a
	// shower that stops while the same airborne cohort is still in flight.
	for ( bool continuous : { true, false } ) {
		auto w = setup( basin );
		w.setRain( peakRain );
		Particles p;
		p.weather( air, V3{ 0, 0, -300 }, 13, 0, 0, 1 );
		const auto born = p.active().size();
		require( born && p.rainBalance().admittedM3 > 0, "missing atmospheric cohort" );
		bool pressure = false;
		for ( int i = 0; i < 240 && !p.active().empty(); ++i ) {
			if ( i == 1 && !continuous ) {
				require( !p.immersed(), "cohort arrived before shower stopped" );
				w.setRain( 0 );
			}
			const auto before = p.immersed();
			p.step( scene, w, air, earth );
			w.step( earth );
			if ( p.immersed() != before && !pressure ) {
				const auto packed = image( w );
				pressure = packed.size() > 3 && packed[3].x > 0;
			}
		}
		require( pressure && p.active().empty() && p.immersed() == born,
				 "bound trajectories lost real impact pressure" );
		near( p.rainBalance().deliveredM3, p.rainBalance().admittedM3, 1.e-12,
			  "representative crossing ledger" );
		const auto receipt = w.balance();
		require( receipt.incidentM3 > 0 && w.ownsRain(), "missing bound receipt" );
		near( receipt.rainM3, receipt.incidentM3, 1.e-13, "tracer delivered weather twice" );
		near( receipt.anomalyM3, receipt.incidentM3, 1.e-9, "crossing pressure changed volume" );
		w.setRain( 0 );
		// Detached liquid has already left another physical receiver.
		// Suppressing all material Water receipts would silently lose it.
		p.emit( { 31, Material::Water, { 0, 0, 8 }, { 0, 0, -1 }, { 0, 0, -1 }, .12f, .1f, 0 } );
		double detached = 0;
		for ( const auto& q : p.active() ) {
			require( !q.precipitation, "physical source recorded as atmosphere" );
			detached += q.liquidM3();
		}
		require( detached > 0, "missing physical drip" );
		for ( int i = 0; i < 240 && !p.active().empty(); ++i ) {
			p.step( scene, w, air, earth );
			w.step( earth );
		}
		near( w.balance().rainM3, receipt.incidentM3 + detached, 1.e-13,
			  "field owner suppressed physical drip" );
		near( w.balance().incidentM3, receipt.incidentM3, 0, "drip increased atmospheric supply" );
	}
}

} // namespace

int main() {
	const V4 ways{ 0, 63, 63, 21 };
	near( fluid_filter::exposure( ways, { 2, 0 } ), 0, 0, "lee shadow" );
	near( fluid_filter::exposure( ways, { -2, 0 } ), 1, 0, "wrong upstream side" );
	near( fluid_filter::exposure( ways, { 3, 4 } ), .64, 1.e-6, "oblique" );
	near( fluid_filter::exposure( ways, { 0, -4 } ), 1. / 3., 1.e-6, "partial cross" );
	near( fluid_filter::exposure( { 63, 63, 63, 63 }, { 4, -7 } ), 1, 1.e-6, "open power" );
	// Keep each scene in its own stack frame. A direct sequence of
	// calls lets the optimizer inline multiple independent worlds into
	// main, exhausting the process stack under AddressSanitizer.
	struct Case {
		const char* name;
		void ( *run )();
	};
	static constexpr Case cases[] = {
		{ "stillAndInvalid", stillAndInvalid },
		{ "sections", sections },
		{ "silhouette", silhouette },
		{ "dragGeometry", dragGeometry },
		{ "boxCreepingFlow", boxCreepingFlow },
		{ "coupling", coupling },
		{ "liquids", liquidResponseCases },
		{ "contactFilm", contactFilm },
		{ "replayAndFrame", replayAndFrame },
		{ "packed", packed },
		{ "floatingEquilibrium", floatingEquilibrium },
		{ "smallFloat", smallFloat },
		{ "crossing", crossing },
		{ "precipitation", precipitation },
		{ "weatherContacts", weatherContacts },
		{ "events", events },
		{ "heldBodies", heldBodies },
		{ "river", river },
		{ "independentJobs", independentJobs },
		{ "activeBodies", activeBodies },
		{ "responseProfiles", responseProfiles },
		{ "foamResponse", foamResponse },
		{ "materialRates", materialRates },
		{ "pressureContact", rings::contact },
		{ "pressureBody", rings::body },
		{ "pressureCrowded", rings::crowded },
		{ "pressureAdvection", rings::advection },
		{ "pressureEnergy", rings::energy },
		{ "pressureFull", rings::full },
		{ "impulseResponse", impulseResponse },
		{ "travellingSurface", travellingSurface },
		{ "windForcing", windForcing },
		{ "windCrossingWaves", windCrossingWaves },
		{ "windLoadBoundary", windLoadBoundary },
		{ "windEnvelope", windEnvelope },
		{ "gravityMoments", gravityMoments },
		{ "windPacketTravel", windPacketTravel },
		{ "windPacketProjection", windPacketProjection },
		{ "packetBandLimit", packetBandLimit },
		{ "windCurrentAndSeams", windCurrentAndSeams },
		{ "windSubmission", windSubmission },
		{ "incidentTheory", incidentTheory },
		{ "incidentTravel", incidentTravel },
		{ "incidentBarrier", incidentBarrier },
		{ "incidentSuspended", incidentSuspended },
		{ "gravityStorage", gravityStorage },
		{ "gravityBridge", gravityBridge },
		{ "gravityPages", gravityPages },
		{ "gravityConnections", gravityConnections },
		{ "abuse", abuse },
		{ "transitBetweenBanks", transitBetweenBanks },
		{ "transitBoundary", transitBoundary },
		{ "transitCapacity", transitCapacity },
		{ "transitSeams", transitSeams },
		{ "transitSupport", transitSupport },
		{ "currentAtWetCentre", currentAtWetCentre },
		{ "sweptContact", sweptContact },
		{ "poreReservations", poreReservations },
		{ "filmAndContact", filmAndContact },
		{ "entryInertia", entryInertia },
		{ "returnImpulse", returnImpulse },
		{ "fallAndResettle", fallAndResettle },
		{ "tracerEntry", tracerEntry },
		{ "splashReceipts", splashReceipts },
		{ "splashMotion", splashMotion },
		{ "splashStreaming", splashStreaming },
		{ "splashBounds", splashBounds },
		{ "arealRain", arealRain },
		{ "rainShelter", rainShelter },
		{ "rainEnergy", rainEnergy },
		{ "rainSeams", rainSeams },
		{ "rainSubmission", rainSubmission },
		{ "polyhedronControls", polyhedronControls },
		{ "thinLayerPrecision", thinLayerPrecision },
		{ "ringFootprint", ringFootprint },
		{ "fieldOwnership", fieldOwnership },
		{ "splashOwnership", splashOwnership },
	};
	int failures = 0;
	for ( const auto& test : cases ) {
		try {
			test.run();
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "FluidTest %s: %s\n", test.name, e.what() );
			++failures;
		}
	}
	if ( failures )
		return 1;
	std::puts( "Fluid tests passed" );
}
