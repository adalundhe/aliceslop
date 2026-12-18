#include "Engine/Physics/Thermo/Condensation.hpp"
#include "Game/Physics/AirHistory.hpp"
#include "Game/Lighting/Incandescence.h"
#include <algorithm>
#include <cstdio>
#include <stdexcept>

namespace {
using namespace engine::core;
using namespace engine::ecs;
using namespace engine::physics::thermo;
void require( bool ok, const char* message ) {
	if ( !ok )
		throw std::runtime_error( message );
}
void phase() {
	using namespace moist;
	require( std::abs( saturationPa( 0 ) - 611.2 ) < .01 && std::abs( saturationPa( 20 ) - 2339 ) < 10 &&
				 std::abs( saturationPa( 80 ) - 47414 ) < 30 && saturationPa( 220 ) == pressurePa,
			 "Saturation units or hot curve" );
	double peak = 0, worst = 0;
	unsigned wet = 0, dry = 0;
	for ( double warm : { 12., 26., 42., 85. } )
		for ( float temp : { -10.f, 0.f, 8.f, 17.f } ) {
			if ( temp >= warm )
				continue;
			const double water = maxVapourKg( 1., warm + liquidK );
			const double source = Exhaust::source( water, 1., warm + liquidK ).ratio;
			for ( float rh : { 0.f, .35f, .6f, .9f, .98f, 1.f } ) {
				const Environment ambient( temp, rh );
				for ( int i = 0; i <= 200; ++i ) {
					const double f = i / 200.;
					const double x = ambient.condensed( source, f, ( warm - temp ) * f );
					require( x >= 0 && x <= 1, "Invalid condensed fraction" );
					peak = std::max( x, peak );
					const double waterDry = f / ( 1. + source );
					const double airDry = ( 1. - f ) / ( 1. + ambient.q );
					const double da = waterDry + airDry;
					const double totalWater = 1. - da;
					const double retained = waterDry * source * x;
					const double K = latentJkg * retained / ( dryCp * da + vapourCp * totalWater );
					const double T = std::lerp( double( temp ), warm, f ) + K;
					const double ePa = pressurePa * ( totalWater - retained ) /
									   ( ( totalWater - retained ) + ( Rd / Rv ) * da );
					const double error = ePa - saturationPa( T );
					if ( x > 0. ) {
						++wet;
						worst = std::max( worst, std::abs( error ) );
					} else {
						++dry;
						require( error < .03, "Supersaturated plume counted as gas" );
					}
				}
			}
		}
	require( wet > 100 && dry > 100 && worst < 12., "Moist enthalpy balance" );
	const auto mix = waterPerDry( saturationPa( 26. ) );
	const double steam = Environment( 0, 1 ).condensed( mix, .5, 13. );
	const double steamAtm = Environment( AmbientAtmosphere{ 0.f, 1.f, 0.f, 0.f } ).condensed( mix, .5, 13. );
	require( steam == steamAtm, "AmbientAtmosphere overload mismatch" );
	require( steam > .01 && steam < .5 && Environment( 24, .45f ).condensed( mix, .5, 1. ) == 0,
			 "Wet, dry or mist transfer" );
	require( Environment( 0, 1 ).condensed( 0, .5, 0. ) == 1., "Liquid injection converted to gas" );
	std::printf( "Phase equilibrium %u wet, %u clear. Peak %.6f, max pressure residual %.6f Pa. 26C into 0C "
				 "saturated %.7f\n",
				 wet, dry, peak, worst, steam );
}
void aperture() {
	using namespace orra::physics::field;
	Registry w;
	Vents vents;
	Mouth mouth{ V3{ 120, 0, 320 }, 82, 2, orra::City::Source::Drain };
	vents.publish( w, { &mouth, 1 } );
	unsigned count = 0;
	AirCargo c;
	const auto take = [&]( const Release& r ) {
		++count;
		require( r.massKg[0] > 0 &&
					 r.massKg[0] <=
						 engine::physics::thermo::moist::maxVapourKg( r.gasVolumeM3, r.temperatureK ) &&
					 r.massKg[0] < .00002,
				 "Bore emitted unsupported vapour" );
		c.supply( r, {}, r.ambientK );
	};
	vents.advance( w, .25, []( const Mouth& ) { return Supply{ 5, .99f, .95f, false }; }, take );
	require( count == 3 && c.active().size() == 3, "Suppressed physical gas" );
	for ( const auto& q : c.active() ) {
		require( q.source == mouth.id && q.suspendedFraction( { 5, .99f } ) < 1.e-5, "Source already fogged" );
	}
	require( std::abs( c.balance().offered.kg - 3. * c.active().front().kg ) < 1.e-13, "Bore water ledger" );
	std::printf( "Open gas volume bounded release %.9g g/s versus requested %.3f g/s\n",
				 4000. * c.balance().offered.kg, orra::resources::FieldOutlet::Drain.data.vapourGS );
}
void path() {
	using namespace orra::physics::field;
	std::array<orra::FieldBatch, 4> rows{};
	Carrier c;
	c.kind = orra::physics::FieldKind::Soot;
	c.radiusM = 1.e-6f;
	c.widthM = c.releaseM = .078f;
	c.kg = .00000025;
	c.id = 57;
	c.seed = 259;
	c.source = 47;
	c.localCm = { 0, 0, 850 };
	const V3 velocity = { 1030.f, -40.f, 105.f };
	const V3 offset{ 2500, -5000, 0 };
	Observer o{ {}, {}, matrix_identity_float4x4, false };
	o.clip.columns[2] = V4{ 0, 0, 0, 1 };
	o.clip.columns[3] = V4{ 0, 0, 2, 0 };
	AirHistory tape;
	float maxGap = 0, minGap = 10.f;
	for ( int i = 0; i < 24; ++i ) {
		const auto shift = i >= 16 ? offset : V3{};
		c.age += SimulationTick;
		c.path.append( velocity * SimulationTick, c.excessK() );
		c.localCm += velocity * SimulationTick;
		if ( i == 16 )
			c.localCm -= offset;
		if ( i != 9 && i != 15 && i != 20 && i != 21 )
			continue;
		if ( i == 21 )
			o.cut = true;
		auto written = tape.write( { &c, 1 }, shift, 8.f, o, rows );
		require( written == 1, "Lost advected parcel" );
		auto b = rows[0];
		require( simd_length( b.limits.xyz + velocity / float( ventHz ) ) < .001, "Wrong parcel arclength" );
		if ( i == 20 )
			require( b.prior.w > 0 && simd_length( b.sweep.xyz - b.limits.xyz ) < .001 &&
						 simd_length( b.centre.xyz - b.prior.xyz - 5.f * velocity * SimulationTick ) < .001,
					 "History reset across origin or skip" );
		if ( i == 21 )
			require( b.prior.w < 0, "Cut retained previous" );
		require( b.lanes == 32 && std::abs( b.grain.y * b.lanes - c.areaCm2() ) < 1.e-4,
				 "Cross section changed" );
		float previous = 0;
		for ( unsigned j = 0; j < b.lanes; ++j ) {
			const float k =
				field_sample::longitudinal( field_sample::mixBits( b.seed + j * 0x9e3779b9u ), j, b.lanes );
			const float d = simd_length( b.limits.xyz ) * ( k - previous );
			maxGap = std::max( d, maxGap );
			minGap = std::min( d, minGap );
			previous = k;
		}
	}
	require( minGap > .1f && maxGap < 4.1f, "Carrier spacing became pulsed" );
	std::printf( "Carrier interval %.3f cm. Stratified centreline spacing %.3f–%.3f cm, area preserved across "
				 "skip and rebase.\n",
				 simd_length( velocity ) / ventHz, minGap, maxGap );
}
// Constant transport isolates the emitter service frequency. Compare the
// per-lane thermal integral against every solved age of one release.
void outletPulse( float radiusM, float mps, float portK, bool varying = false ) {
	using namespace orra::physics::field;
	using orra::physics::FieldKind;
	constexpr float airC = 12.f, ambient = 273.15f + airC;
	constexpr auto period = GasPath::steps;
	const auto& profile = orra::physics::grain( FieldKind::Soot );
	const auto& fuel = orra::resources::FieldOutlet::Brazier.data;
	const auto speedAt = [=]( float width ) {
		const float ratio = radiusM / width;
		return varying ? mps * ratio * ratio * ratio : mps;
	};
	const double mass = fuel.sootMgS * 1.e-6 / ventHz;
	const auto luminance = []( float k ) {
		return simd_dot( orra::field_light::incandescence( k ), V3{ .2126f, .7152f, .0722f } );
	};
	std::array<Carrier, 9> stack{};
	std::array<orra::FieldBatch, 9> rows{};
	std::array<float, 9 * ( period - 1 )> priorK{};
	Observer o{ {}, {}, matrix_identity_float4x4, false };
	o.clip.columns[2] = V4{ 0, 0, 0, 1 };
	o.clip.columns[3] = V4{ 0, 0, 2, 0 };
	AirHistory tape;
	double reference = 0., low = 1.e30, high = 0.;
	for ( unsigned i = 0; i < stack.size() * period; ++i ) {
		const unsigned live = i / period + 1;
		if ( i % period == 0 ) {
			auto& c = stack[live - 1];
			c.kind = FieldKind::Soot;
			c.kg = mass;
			c.widthM = c.releaseM = radiusM;
			c.radiusM = 1.e-6f;
			c.localCm = { 0, 0, 850 };
			c.id = live;
			c.seed = 259 + live;
			c.source = 47;
			c.heatJ = c.kg * profile.heatJkgK * ( portK - ambient );
		}
		for ( unsigned j = 0; j < live; ++j ) {
			auto& c = stack[j];
			const float priorWidth = c.widthM;
			const float speed = speedAt( priorWidth );
			c.widthM += profile.entrainment * std::hypot( .43f, speed ) * SimulationTick;
			const V3 step{ 0, 0, 100.f * speed * SimulationTick };
			c.localCm += step;
			c.age += SimulationTick;
			cool( c, speed, 1.2f, ambient, priorWidth, SimulationTick );
			c.path.append( step, c.excessK() );
		}
		if ( i < 8 * period )
			reference += stack[0].areaCm2() * luminance( ambient + stack[0].excessK() ) / period;
		o.cut = i == 8 * period + 2;
		if ( i == 1 && varying ) {
			AirHistory missing;
			bool refused = false;
			try {
				missing.write( { stack.data(), live }, {}, airC, o, rows );
			} catch ( const std::length_error& ) {
				refused = true;
			}
			require( refused, "Lost hot sample data was silently accepted" );
		}
		const auto count = tape.write( { stack.data(), live }, {}, airC, o, rows, 1.f, priorK );
		require( count == live, "Lost a gas packet" );
		if ( i < 8 * period )
			continue;
		double power = 0.;
		for ( unsigned j = 0; j < count; ++j ) {
			const auto& b = rows[j];
			for ( unsigned lane = 0; lane < b.lanes; ++lane ) {
				const auto age = ::engine::physics::thermo::cloudSample( lane, b.lanes, unsigned( b.sweep.w ),
														   b.grain.z, priorK.data(), unsigned( b.limits.w ) );
				power += b.grain.y * age.weight * luminance( age.kelvin );
			}
		}
		low = std::min( low, power );
		high = std::max( high, power );
	}
	std::printf( "Soot %.0f K %.2f m/s %s, simulated area x thermal luminance mean %.6f, packed phase "
				 "range %.6f .. %.6f\n",
				 portK, mps, varying ? "decelerating" : "steady", reference, low, high );
	std::fflush( stdout );
	const double tolerance = std::max( 1.e-6, .001 * reference );
	require( std::abs( low - reference ) < tolerance && std::abs( high - reference ) < tolerance,
			 "Continuous outlet thermal output pulses with the service period" );
}
} // namespace
int main() {
	phase();
	aperture();
	path();
	const auto& stove = orra::resources::FieldOutlet::Brazier.data;
	outletPulse( .17f, stove.gasMps, stove.portK );
	outletPulse( .12f, 3.6f, 1400.f );
	outletPulse( .17f, stove.gasMps, stove.portK, true );
	outletPulse( .17f, stove.gasMps, orra::resources::FieldOutlet::Hearth.data.portK );
}
