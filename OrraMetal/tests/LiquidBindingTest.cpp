#include "Game/Physics/District.hpp"
#include <cstdio>
#include <cmath>
#include <stdexcept>
#include <memory>
#include <algorithm>
#include <type_traits>
#include <tuple>

namespace {
using namespace orra;
using namespace orra::physics;
namespace L = resources::LiquidMaterial;
namespace F = resources::LiquidFill;
constexpr V3 low{ -300, -300, -200 }, high{ 300, 300, 0 };
void want( bool ok, const char* label ) {
	if ( !ok )
		throw std::runtime_error( label );
}
void check( double a, double b, double tolerance, const char* s ) {
	if ( !( std::abs( a - b ) <= tolerance ) ) {
		std::fprintf( stderr, "%s %.13g expected %.13g tolerance %.8g\n", s, a, b, tolerance );
		throw std::runtime_error( "Physical property path" );
	}
}
void install( FluidWorld& world, const FluidBox& b ) {
	want( world.setWater( { &b, 1 } ), "Fill failed" );
}
// A game placement must resolve to the same authored coefficients in the
// engine catalog. A comparison of two engine lookups would miss a bad import.
auto coefficients( const auto& p ) {
	return std::tuple{ p.law,
					   p.vaporLaw,
					   p.viscosityLaw,
					   p.salinityGkg,
					   p.minK,
					   p.maxK,
					   p.referenceK,
					   p.densityKgM3,
					   p.expansionPerK,
					   p.bulkPa,
					   p.viscosityPaS,
					   p.viscosityActivationK,
					   p.tensionNm,
					   p.tensionSlopeNmK,
					   p.cpJkgK,
					   p.cpSlope,
					   p.conductivityWmK,
					   p.conductivitySlope,
					   p.freezingK,
					   p.fusionJkg,
					   p.boilReferenceK,
					   p.latentJkg,
					   p.molarKg,
					   p.refractiveIndex };
}
void registrations() {
	for ( const auto& stock : L::all ) {
		const auto& p = liquids::fromAsset( stock );
		want( p.uuid == stock.uuid && L::find( p.uuid ) == &stock &&
				  coefficients( p.data ) == coefficients( stock.data ),
			  "Liquid catalog diverged from an authored stock" );
	}
	for ( const auto& assigned : F::all ) {
		const auto& f = liquids::Placement( assigned ).fromWater();
		want( f.uuid == assigned.uuid && F::find( f.uuid ) == &assigned &&
				  f.data.material == assigned.data.material && f.data.kelvin == assigned.data.kelvin &&
				  f.data.surfacePa == assigned.data.surfacePa && L::find( f.data.material ),
			  "Fill lost its composition or initial condition" );
	}
	decltype( L::FreshWater ) bad{ {}, L::FreshWater.data };
	want( !liquids::fromAsset( &bad ), "Missing liquid silently resolved" );
	bool rejected = false;
	try {
		(void)liquids::fromAsset( bad );
	} catch ( const std::invalid_argument& ) {
		rejected = true;
	}
	want( rejected, "Unknown liquid acquired a reference" );
	decltype( F::Temperate ) unplaced{ {}, F::Temperate.data };
	rejected = false;
	try {
		(void)liquids::Placement( unplaced );
	} catch ( const std::invalid_argument& ) {
		rejected = true;
	}
	want( rejected, "Missing fill selected the default liquid" );
	printf( "%zu material and %zu placed fill registrations match. Unknown lookups rejected.\n", L::all.size(),
			F::all.size() );
}
void fill() {
	static_assert( sizeof( City::Boundary ) == 64 && alignof( City::Boundary ) == 16 );
	static_assert( std::is_trivially_copyable_v<City::Boundary> );
	static_assert( sizeof( liquids::Placement ) == sizeof( void* ) );
	for ( const auto& p : F::all ) {
		FluidWorld world;
		City::Boundary boundary{};
		boundary.matter = City::Matter::Water;
		boundary.liquid = liquids::Placement( p );
		auto box = liquids::placed( 44, low, high, boundary.liquid );
		const auto* source = L::find( p.data.material );
		want( source, "Missing fill" );
		const auto state = liquids::evaluate( *source, box.condition.kelvin, box.condition.surfacePa );
		// Authored material is authoritative, including aged/stale advisory values.
		box.densityKgM3 = 12;
		install( world, box );
		const auto top = world.sample( V3{} ), mid = world.sample( V3{ 0, 0, -115 } ),
				   bed = world.sample( V3{ 0, 0, -200 } );
		const auto query = world.properties( V3{ 0, 0, -200 } );
		want( mid.material == source->uuid && mid.temperatureK == box.condition.kelvin, "Fill identity" );
		check( top.pressurePa, 101325, 1.e-7, "Atmospheric surface" );
		check( mid.mobileDepthM, 2., 1.e-7, "Column height" );
		check( bed.localDensityKgM3, query.densityKgM3, 2.e-10, "Local density" );
		check( bed.gaugePa, liquids::head( state, 2., -earth.z ).gaugePa, 1.e-8, "Column pressure" );
		want( bed.pressurePa > mid.pressurePa && mid.pressurePa > top.pressurePa && top.gaugePa == 0 &&
				  bed.localDensityKgM3 > mid.localDensityKgM3,
			  "Hydrostatic pressure order" );
		const auto dip = world.entry( V3{ 0, 0, 30 }, V3{ 0, 0, -15 }, 1.f );
		check( dip.densityKgM3, state.densityKgM3, .0001, "Entry liquid" );
		check( dip.fraction, 29. / 45., 2.e-7, "Pole crossing" );
		Body body{};
		body.id = 18;
		body.shape = { Geometry::Sphere, V3{ 2, 2, 2 } };
		body.positionCm = V3{ 0, 0, -115 };
		body.densityKgM3 = 1175.f;
		{
			FluidWorld neutral;
			install( neutral, box );
			Body floating = body;
			floating.densityKgM3 = float( mid.localDensityKgM3 );
			neutral.apply( floating, earth );
			check( floating.velocityMps.z,
				   -earth.z * SimulationTick * mid.localDensityKgM3 / floating.densityKgM3, 1.e-7,
				   "Neutral hydrostatic lift" );
		}
		world.apply( body, earth );
		const double expected = -earth.z * SimulationTick * mid.localDensityKgM3 / body.densityKgM3;
		// The net impulse includes the drag of the accelerating sphere.
		// Test the pressure result independently at neutral density above.
		const double r = .02, mu = state.viscosityPaS, rho = mid.localDensityKgM3;
		const double q = 4.5 * mu * SimulationTick / ( body.densityKgM3 * r * r );
		const double h = -earth.z * SimulationTick, drive = expected - h;
		double corrected = expected;
		if ( q > .01 ) {
			const double midSpeed = std::abs( drive ) * -std::expm1( -.5 * q ) / q;
			const double reynolds = 2. * r * rho * midSpeed / mu;
			const double resistance = q * ( 1. + .15 * std::pow( reynolds, .687 ) );
			const double s = std::clamp( ( q - .01 ) * 100., 0., 1. );
			corrected += s * s * ( 3. - 2. * s ) * drive * ( -std::expm1( -resistance ) / resistance - 1. );
			// Independently integrate the nonlinear force law through release.
			const auto rhs = [&]( double v ) {
				return drive - q * v * ( 1. + .15 * std::pow( 2. * r * rho * std::abs( v ) / mu, .687 ) );
			};
			double exact = 0.;
			for ( int l = 0; l < 512; ++l )
				exact += rhs( exact + rhs( exact ) / 1024. ) / 512.;
			check( body.velocityMps.z - h, exact, .001 * std::abs( exact ),
				   "Mixed resistance against small steps" );
			std::printf( "Lift-only %.10f velocity with drag %.10f refined %.10f m/s\n", expected,
						 body.velocityMps.z, h + exact );
		}
		check( body.velocityMps.z, corrected, 1.e-7, "Submerged sphere release" );
		const auto a = world.digest();
		install( world, box );
		want( a == world.digest(), "Restream mutated active contact" );
		auto unknown = box;
		unknown.condition.material.bytes[0] ^= 128;
		want( !world.setWater( { &unknown, 1 } ) && a == world.digest(), "Unknown material committed" );
		unknown = box;
		unknown.condition.kelvin = NAN;
		want( !world.setWater( { &unknown, 1 } ) && a == world.digest(), "Unknown temperature committed" );
		std::printf(
			"Fill %02x%02x surface %.5f kg/m3 bed %.6f Pa %.5f kg/m3 viscosity %.6g Pa s, lift %.8f m/s\n",
			source->uuid.bytes[0], source->uuid.bytes[1], top.densityKgM3, bed.gaugePa, bed.localDensityKgM3,
			query.viscosityPaS, body.velocityMps.z );
	}
}
struct Trial {
	double maxCm{}, sum{}, speed{}, lift{}, volume{}, period{};
};
Trial run( const liquids::Profile& p, const char* label, double k, float depth ) {
	FluidWorld world;
	const auto box = liquids::fill( 34, V3{ low.x, low.y, -100 * depth }, high, p, k );
	install( world, box );
	const auto rest = world.balance();
	const auto mode = world.responseAt( V3{}, .10f );
	const auto shortWave = world.responseAt( V3{}, .005f );
	const auto s = world.sample( V3{ 0, 0, -100 * depth } );
	want( world.disturb( V3{}, V3{ .001f, .0001f, -.0009f }, 5.f ), "Physical disturbance rejected" );
	Trial t{};
	for ( int i = 0; i < 180; ++i ) {
		world.step( earth );
		const auto q = world.sample( V3{ .05f, .1f, 0 } );
		want( q.valid && q.mobileDepthM >= 0 && std::isfinite( q.pressurePa ), "Invalid level" );
		t.maxCm = std::max( t.maxCm, double( std::abs( q.surfaceCm ) ) );
		t.sum += double( q.surfaceCm ) * q.surfaceCm;
		t.speed = std::max( t.speed, double( simd_length( q.currentMps ) ) );
	}
	const auto balance = world.balance();
	check( t.volume = balance.liquidM3 - rest.liquidM3, 0., 3.e-8, "Closed mass" );
	t.period = mode.omega > 0 ? 2. * std::numbers::pi / mode.omega : 0.;
	std::printf( "Fixed impulse %s %.2f K %.4g m %.7g Pa, 10cm omega %.6f group %.6f decay %.6g 5mm omega %.5f "
				 "decay %.5g head max %.8g cm flow max %.7g m/s defect %.6g m3\n",
				 label, k, depth, s.gaugePa, mode.omega, mode.groupMps, mode.decayPerS, shortWave.omega,
				 shortWave.decayPerS, t.maxCm, t.speed, t.volume );
	return t;
}
void split() {
	FluidWorld world;
	auto a = liquids::fill( 31, low, high, L::FreshWater, 293.15 ), b = a;
	a.highCm.x = 0;
	b.lowCm.x = 0;
	b.id = 91;
	FluidBox pair[] = { b, a };
	want( world.setWater( pair ), "Pair" );
	const auto proof = world.digest();
	std::swap( pair[0], pair[1] );
	want( world.setWater( pair ) && world.digest() == proof, "Traversal order" );
	auto alternate = pair[1];
	alternate.condition.material = L::Glycerol.uuid;
	alternate.densityKgM3 = a.densityKgM3;
	pair[1] = alternate;
	want( world.setWater( pair ) && world.digest() != proof, "Material replacement ignored" );
	want( world.disturb( V3{ -6, 4, 0 }, V3{ 1, 0, -1 }, 12 ), "Split disturbance" );
	const V3 right{ 6, 4, 0 };
	for ( int i = 0; i < 120; ++i ) {
		world.step( earth );
		auto other = world.sample( right );
		want( other.valid && other.surfaceCm == 0 && simd_all( other.currentMps == V3{} ),
			  "Crossed sealed material" );
	}
}
} // namespace
int main() {
	std::setvbuf( stdout, nullptr, _IONBF, 0 );
	registrations();
	fill();
	split();
	for ( float depth : { .001f, .20f, 2.f } ) {
		const auto cool = run( liquids::fromAsset( L::FreshWater ), "fresh", 278.15, depth );
		const auto warm = run( liquids::fromAsset( L::FreshWater ), "fresh", 343.15, depth );
		const auto gly = run( liquids::fromAsset( L::Glycerol ), "glycerol", 293.15, depth );
		const auto oil = run( liquids::fromAsset( L::Silicone100 ), "PDMS100", 298.15, depth );
		run( liquids::fromAsset( L::Silicone20 ), "PDMS20", 298.15, depth );
		run( liquids::fromAsset( L::Seawater ), "seawater", 293.15, depth );
		run( liquids::fromAsset( L::Ethanol ), "ethanol", 293.15, depth );
		want( cool.speed != warm.speed && oil.speed != gly.speed, "Transport paths indistinguishable" );
	}
	printf( "Authored liquid and pressure paths passed, City::Boundary %zu/%zu FluidBox %zu FluidSample %zu "
			"FluidWorld %zu\n",
			sizeof( City::Boundary ), alignof( City::Boundary ), sizeof( FluidBox ), sizeof( FluidSample ),
			sizeof( FluidWorld ) );
}
