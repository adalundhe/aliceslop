#include "Game/Combat/ImpactSpray.hpp"
#include "OrraMoisture.h"
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>

namespace {
using namespace orra;
void require( bool condition, const char* why ) {
	if ( !condition )
		throw std::runtime_error( why );
}
void near( double got, double want, double tol, const char* why ) {
	if ( !( std::abs( got - want ) <= tol ) ) {
		std::fprintf( stderr, "%s, got %.12g expected %.12g within %.3g\n", why, got, want, tol );
		throw std::runtime_error( why );
	}
}
uint64_t digest( const FOrraMoisture& m ) {
	uint64_t h = 14695981039346656037ull;
	m.Visit( [&]( double data ) { h = ( h ^ std::bit_cast<uint64_t>( data ) ) * 1099511628211ull; } );
	return h;
}
void conserve( const FOrraMoisture& m, const FOrraWaterBalance& b ) {
	require( b.Accepted, "rejected valid moisture interval" );
	require( b.BeforeKg >= 0 && b.IncomingKg >= 0 && b.EvaporatedKg >= 0 && b.RunoffKg >= 0 && b.AfterKg >= 0,
			 "negative mass" );
	near( b.BeforeKg + b.IncomingKg, b.AfterKg + b.EvaporatedKg + b.RunoffKg, 1.e-10, "unaccounted mass" );
	near( m.WaterKg(), b.AfterKg, 2.e-7, "wet mass query drift" );
	require( m.Load() >= 0 && m.Load() <= 1, "wet mass escaped bounds" );
	for ( int i = 0; i < 4; ++i ) {
		require( m.Layer( i, true ) >= 0 && m.Layer( i, true ) <= 1 && m.Layer( i, false ) >= 0 &&
					 m.Layer( i, false ) <= 1,
				 "layer escaped bounds" );
	}
}
void forcing() {
	using P = FOrraPrecipitation;
	near( P::LiquidKgM2S( 1 ), .007f, 1.e-8, "weather conversion" );
	near( P::ReceivedKgM2S( .5f ), .07f, 1.e-7, "weather clock" );
	near( P::ReceivedKgM2S( 0 ), 0, 0, "invented dry flux" );
	near( P::RelativeHumidity( 0 ), .65, 1.e-6, "lab humidity" );
	near( P::RelativeHumidity( 1 ), .9475, 1.e-6, "rain humidity" );
	near( FOrraMoisture::SaturationKPa( 20 ), 2.338, .001, "20 C saturation pressure" );
	near( FOrraMoisture::SaturationKPa( 15 ), 1.705, .001, "15 C saturation pressure" );
	FOrraMoisture dry;
	require( !dry.NeedsStep() && dry.NeedsStep( .1f ) && dry.NeedsStep( 0, 1 ), "dry scheduling" );
	auto original = digest( dry );
	conserve( dry, dry.Advance( { 60 } ) );
	require( digest( dry ) == original, "unforced exposure changed dry dress" );
	auto reject = [&]( FOrraFabricExposure e ) {
		require( !dry.Advance( e ).Accepted && digest( dry ) == original, "invalid exposure changed state" );
	};
	reject( { -1.f } );
	reject( { 1.f, 1.1f } );
	reject( { 1.f, 0, 0, 0, 0, 20, 1.1f } );
	reject( { 1.f, 0, 0, 0, 0, std::numeric_limits<float>::quiet_NaN() } );
	reject( { std::numeric_limits<float>::infinity() } );
	require( !dry.Deposit( 4, .45 ).Accepted && !dry.Deposit( 0, -.5 ).Accepted &&
				 !dry.Deposit( 0, std::numeric_limits<double>::quiet_NaN() ).Accepted &&
				 digest( dry ) == original,
			 "invalid splash changed state" );
}
void equilibrium() {
	FOrraMoisture m;
	m.Saturate( .45f );
	m.EvaporationScale = 0;
	const auto original = digest( m );
	require( !m.NeedsStep() && m.NeedsStep( 0, .2f ), "sealed held water scheduling" );
	conserve( m, m.Advance( { 60 } ) );
	require( digest( m ) == original, "stationary storage drift" );
	m.EvaporationScale = 1;
	require( m.NeedsStep(), "drying rate did not restart sample" );
	m.EvaporationScale = 0;
	conserve( m, m.Deposit( 3, .04 ) );
	require( m.NeedsStep(), "local splash did not restart diffusion" );
	auto grip = [&]( float fill, bool leg ) {
		m.Saturate( fill );
		return m.Friction( 1, leg );
	};
	const auto& d = m.Source().data;
	near( grip( 0, false ), .49, 1.e-6, "dry scenery grip" );
	near( grip( 1, false ), .58, 1.e-6, "saturated scenery grip" );
	near( grip( 1, true ), .61, 1.e-6, "saturated lining grip" );
	const float peak = grip( d.sceneryPeakFraction, false );
	require( peak > d.sceneryWetGrip && peak > d.sceneryDryGrip, "scenery grip failed to peak" );
	near( grip( d.sceneryPeakFraction - .001f, false ), peak, 2.e-5, "grip before cling peak" );
	near( grip( d.sceneryPeakFraction + .001f, false ), peak, 2.e-5, "grip after cling peak" );
	for ( int i : { -1, 4 } ) {
		try {
			(void)m.Layer( i, true );
			require( false, "invalid layer accepted" );
		} catch ( const std::invalid_argument& ) {
		}
		try {
			(void)m.CapacityKg( i );
			require( false, "invalid capacity accepted" );
		} catch ( const std::invalid_argument& ) {
		}
	}
}
void capture() {
	FOrraMoisture m;
	require( orra::resources::Moisture::find( m.Source().uuid ) == &m.Source(), "unbound moisture UUID" );
	const auto hit = m.Deposit( 3, .12 );
	conserve( m, hit );
	near( m.WaterKg(), .12, 1.e-7, "local contact" );
	require( m.Hem > 0 && !m.Waist && !m.Upper && !m.Middle, "boot contact crossed dry panels" );
	near( m.Layer( 3, true ), 0, 0, "liner saturated with shell" );
	near( m.Friction( 1, true ), .36, 1.e-6, "dry lining grip" );
	require( m.Friction( 1, false ) > .49f, "wet shell grip" );
	FOrraMoisture even;
	even.Hem = m.Hem;
	near( even.WaterKg(), m.WaterKg(), 1.e-7, "uniform seed changed mass" );
	require( digest( even ) != digest( m ) && even.Friction( 1, true ) > m.Friction( 1, true ),
			 "layer memory absent from state" );
	m.EvaporationScale = 0;
	auto old = m;
	const auto after = m.Advance( { 5 } );
	conserve( m, after );
	near( after.IncomingKg + after.RunoffKg + after.EvaporatedKg, 0, 0, "wicking created flux" );
	near( after.AfterKg, .12, 1.e-10, "wicking changed stored mass" );
	require( m.Middle > .01f && m.Layer( 3, true ) > 0 && m.Layer( 3, false ) < old.Layer( 3, false ) &&
				 m.Friction( 1, true ) > old.Friction( 1, true ),
			 "outer water never reached lining" );
	require( old.Layer( 3, true ) == 0 && &m.Source() == &old.Source(),
			 "copy lost immutable resource or aliased mutable state" );
	m.Saturate( 1 );
	require( m.WaterKg() == FOrraMoisture::FullKg && m.Load() == 1, "saturated capacity API" );
	const auto full = m.Deposit( 1, .45 );
	conserve( m, full );
	near( full.RunoffKg, .45, 1.e-12, "full splash runoff" );
	near( full.RetainedKg(), 0, 1.e-12, "overfilled dress retained incoming water" );
	const auto drain = m.Advance( { 9 } );
	conserve( m, drain );
	require( m.Load() > .70f && m.Load() < .80f && drain.RunoffKg > .35 && drain.RunoffKg < .5 &&
				 !drain.EvaporatedKg,
			 "free water failed to drain" );
	std::printf( "Stored %.8f kg after 9 s, accounted runoff %.8f kg\n", drain.AfterKg, drain.RunoffKg );
}
void chamber() {
	FOrraMoisture w;
	w.Saturate( .5f );
	w.EvaporationScale = 1;
	const double known = ( .68 * 7.9 + .52 * 1.1 + ( .80 + .58 ) * 1.6 ) / 1000.;
	auto once = w;
	const auto b = once.Advance( { 60 } );
	conserve( once, b );
	near( b.EvaporatedKg, known, 5.e-9, "chamber average loss" );
	for ( int f : { 30, 60, 120 } ) {
		auto timed = w;
		double sum = 0;
		for ( int i = 0; i < f * 60; ++i ) {
			const auto step = timed.Advance( { 1.f / f } );
			conserve( timed, step );
			sum += step.EvaporatedKg;
		}
		near( sum, known, 5.e-9, "cadence changed chamber loss" );
		near( timed.WaterKg(), once.WaterKg(), 1.e-7, "cadence changed carried water" );
	}
	auto moving = w, humid = w, cold = w;
	const auto air = moving.Advance( { 60, 0, 0, 540, 1 } );
	const auto damp = humid.Advance( { 60, 0, 0, 0, 0, 20, 1 } );
	const auto cool = cold.Advance( { 60, 0, 0, 0, 0, 5, .65f } );
	conserve( moving, air );
	conserve( humid, damp );
	conserve( cold, cool );
	require( air.EvaporatedKg > b.EvaporatedKg && cool.EvaporatedKg < b.EvaporatedKg &&
				 damp.EvaporatedKg < b.EvaporatedKg && damp.EvaporatedKg > 0,
			 "vapor deficit or ventilation insensitive" );
	require( once.Upper < once.Hem, "heated fabric remained wetter than unheated hem" );
	std::printf( "Chamber 60 s %.8f kg loss, ventilated %.8f kg, humid %.8f kg\n", b.EvaporatedKg,
				 air.EvaporatedKg, damp.EvaporatedKg );
}
void legacy() {
	FOrraMoisture w;
	w.EvaporationScale = 0;
	w.Hem = .6f;
	const float start = w.WaterKg();
	w.Step( 8, 0, 0, 0, 0 );
	require( w.Middle > .02f, "Yard wick" );
	near( w.WaterKg(), start, 1.e-6, "Yard water conservation" );
	w.Saturate( 1 );
	w.Step( 9, 0, 0, 0, 0 );
	require( w.Load() > .70f && w.Load() < .8f, "Yard held fraction" );
	w.EvaporationScale = 120;
	auto air = w;
	w.Step( 20, 0, 0, 0, 0 );
	air.Step( 20, 0, 0, 540, 1 );
	require( air.WaterKg() < w.WaterKg() && w.Upper < w.Hem && w.Load() > .1f, "Yard wet recovery" );
	w.Step( 300, 0, 0, 0, 0 );
	require( w.Load() == 0 && w.AirScale( 1 ) == 1 && !w.NeedsStep(), "Yard failed to dry" );
	for ( int i = 0; i < 120; ++i )
		w.Step( 1.f / 120, 0, i < 78 ? 1.f : 0.f, 540, 1 );
	require( w.Skirt( 1 ) > .55f && w.Skirt( 0 ) < .05f && w.AirScale( 1 ) < .7f, "apron retained water" );
	w.Saturate( 0 );
	auto direct = w;
	for ( int i = 0; i < 240; ++i ) {
		w.Step( 1.f / 120, 1, 0, 0, 0 );
		conserve( direct,
				  direct.Advance( { 1.f / 120, 1, 0, 0, 0, 20, FOrraPrecipitation::RelativeHumidity( 1 ) } ) );
	}
	require( w.Upper > .38f && w.Load() > .2f && w.Load() < .8f && digest( w ) == digest( direct ),
			 "Yard rain and typed exposure diverged" );
}

void alternate() {
	auto data = FOrraMoisture::Standard.data;
	data.skirtCapacityKgM2 *= .5f;
	data.skirtExchangePerS = 0;
	data.panelExchangePerS = 0;
	data.waistCatch = 0;
	data.hemCatch = 0;
	auto key = FOrraMoisture::Standard.uuid;
	key.bytes[0] ^= 0x80;
	const FOrraMoisture::Resource sample{ key, data };
	FOrraMoisture w( sample );
	FOrraMoisture base;
	require( digest( w ) != digest( base ), "replay omits material UUID" );
	w.EvaporationScale = 0;
	base.EvaporationScale = 0;
	conserve( w, w.Deposit( 3, .08 ) );
	conserve( base, base.Deposit( 3, .08 ) );
	near( w.Hem, 2. * base.Hem, 1.e-6, "capacity did not scale saturation" );
	near( w.AirScale( 1 ), base.AirScale( 1 ), 1.e-6, "equal water mass has different air response" );
	conserve( w, w.Advance( { 8 } ) );
	conserve( base, base.Advance( { 8 } ) );
	require( !w.NeedsStep() && w.Layer( 3, true ) == 0 && w.Middle == 0 && base.Layer( 3, true ) > 0 &&
				 base.Middle > 0,
			 "exchange is not resource driven" );
	data.skirtOuterFraction = 1;
	require( !FOrraMoisture::Valid( data ), "zero lining capacity accepted" );
	data = sample.data;
	data.drainagePerS = -1;
	require( !FOrraMoisture::Valid( data ), "negative drain rate accepted" );
}
void contacts() {
	impact::Event e{};
	e.hit.recipient = impact::nell;
	e.hit.shape.object = impact::Object::Water;
	e.hit.shape.massKg = 8;
	e.hit.site.part = anatomy::FootL;
	e.response.local = .1f;
	e.response.transfer.areaCm2 = 420;
	e.response.transfer.normalNs = 30;
	weather::Coating skin{};
	FOrraMoisture w;
	auto original = e;
	e.response.transfer.normalNs = 0;
	require( impact::wetNell( e, skin, w ) == 0 && !w.WaterKg(), "separating contact retained water" );
	e = original;
	e.hit.shape.object = impact::Object::Guard;
	require( impact::wetNell( e, skin, w ) == 0 && !w.WaterKg(), "solid contact retained water" );
	const auto foot = impact::wetNell( original, skin, w );
	require( foot > 0 && w.Hem > 0 && !w.Middle && !w.Upper && skin.bootWater > skin.water,
			 "lower contact bypassed cloth" );
	near( foot, w.WaterKg(), 1.e-6, "overstated contact transfer" );
	w.Saturate( 1 );
	require( impact::wetNell( original, skin, w ) == 0 && w.WaterKg() == FOrraMoisture::FullKg,
			 "contact overflow retained" );
	w.Saturate( 0 );
	original.hit.site.part = anatomy::Thorax;
	const auto chest = impact::wetNell( original, skin, w );
	require( chest > 0 && w.Upper > 0 && w.Waist > 0 && w.Middle > 0 && w.Hem > 0,
			 "chest contact did not travel down" );
	near( chest, w.WaterKg(), 1.e-6, "contact response lost mass" );
}
void replay() {
	FOrraMoisture live, recording;
	auto divergent = recording;
	double mass = 0;
	int first = -1;
	for ( int i = 0; i < 1800; ++i ) {
		const float rain = i < 480 ? .86f : 0;
		const float dip = ( i >= 360 && i < 430 ) ? 1.f : 0.f;
		const FOrraFabricExposure field{
			1.f / 120, rain, dip, 370, .8f, 16, FOrraPrecipitation::RelativeHumidity( rain ) };
		const auto b = live.Advance( field );
		conserve( live, b );
		mass += b.IncomingKg - b.RunoffKg - b.EvaporatedKg;
		if ( i % 4 == 0 ) {
			(void)live.Layer( 2, false );
			(void)live.Friction( .62f, true );
			(void)live.AirScale( .92f );
		}
		recording.Advance( field );
		if ( i == 422 )
			divergent.Deposit( 1, .047 );
		divergent.Advance( field );
		require( digest( live ) == digest( recording ), "presentation changed moisture" );
		if ( first < 0 && digest( live ) != digest( divergent ) )
			first = i;
	}
	near( live.WaterKg(), mass, 1.e-6, "long-run ledger" );
	require( first == 422, "first divergent moisture event missed" );
}
} // namespace
int main() {
	try {
		forcing();
		equilibrium();
		capture();
		chamber();
		legacy();
		alternate();
		contacts();
		replay();
		std::puts( "Moisture tests passed" );
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "MoistureTest %s\n", e.what() );
		return 1;
	}
}
