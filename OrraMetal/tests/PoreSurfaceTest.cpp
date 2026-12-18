#include "Game/Physics/PavementFlow.hpp"
#include "Game/Environment/BuildingSkin.hpp"
#include <cstdio>
using namespace orra;
using namespace orra::physics;
using namespace orra::physics::pavement;
namespace {
void need( bool ok, const char* reason ) {
	if ( !ok )
		throw std::runtime_error( reason );
}
Forcing applied( float dt = 1.f / 60 ) {
	return { dt, 9.80665f, 1.e-6f, 9.80665f * .015f * .015f };
}
void pressure() {
	Grid g( 8 );
	g.emit( { 0, 0, 0 }, { 50, 0, 0 }, { 50, 50, 0 } );
	g.emit( { 50, 50, 0 }, { 0, 50, 0 }, { 0, 0, 0 } );
	g.seal();
	Block b;
	b.survey( g );
	for ( int k = 0; k < 64; k++ )
		b.place( k, .001 );
	int k = 3 + 3 * 8;
	auto& a = b.film[k];
	auto& l = b.film[k + 1];
	const auto raw = [&]( Forcing r ) {
		return transfer( b.mesh.rim, b.mesh.patches[k].east, a, l, b.pitchM(), r, 0, 1 );
	};
	b.pressure();
	need( raw( applied() ) == 0, "Rest state disturbed" );
	b.place( k, .00125 );
	const float hydro = raw( applied() );
	b.pressure();
	auto noGravity = applied();
	noGravity.gravity = 0;
	const auto curved = raw( applied() ), capillaryOnly = raw( noGravity );
	need( curved > hydro && hydro > capillaryOnly && capillaryOnly > 0, "Missing capillary restoration" );
	b.place( k, .001 );
	b.pressure();
	a.skin.sigma = .03f;
	l.skin.sigma = .04f;
	const float highRight = raw( noGravity );
	std::swap( a.skin.sigma, l.skin.sigma );
	const float highLeft = raw( noGravity );
	need( highLeft < 0 && highRight > 0 && std::abs( highLeft + highRight ) < 1.e-11,
		  "Surface tension gradient" );
	a.skin.sigma = l.skin.sigma;
	b.place( k + 1, 0 );
	b.pressure();
	const float free = raw( applied() );
	a.skin.cosSpan = l.skin.cosSpan = .5f;
	const float held = raw( applied() );
	a.skin.gaugePa = 24;
	b.pressure();
	const float pressed = raw( applied() );
	need( free > 0 && !held && pressed > 0, "Failed hysteresis" );
	printf(
		"Flux m2/s. Hydro %.8g capillary %.8g coupled %.8g thermal ±%.8g free %.8g held %.8g disturbed %.8g\n",
		hydro, capillaryOnly, curved, highRight, free, held, pressed );
}
void offers() {
	for ( double heat : { 278.15, 293.15, 316.15 } ) {
		auto ref = wetting::Fluid::at( liquids::evaluate( liquids::fresh, 293.15, 101325 ) );
		auto fluid = wetting::Fluid::at( liquids::evaluate( liquids::fresh, heat, 101325 ) );
		int checked = 0;
		double maxMobile = 0, maxCoat = 0, maxPore = 0, peak = 0;
		for ( int region : { -1, 0, 1, 2 } )
			for ( int x = 0; x < 48; x++ )
				for ( int y = 0; y < 192; y++ ) {
					V2 p{ region * 5000.f + x * 7.31f + 478.f, ( y - 96 ) * 6.1f };
					auto t = fabrication::paving( p );
					for ( auto& layer : { t.body, t.deposit } )
						if ( layer.thicknessM > 0 ) {
							const auto& d = layer.data;
							auto bond = wetting::Porous::make( layer.thicknessM, d.connectedFraction,
															   d.capillaryFraction, d.retainedMm,
															   d.sorptivityKgM2RootS, d.conductivityMps, ref )
											.condition( ref, fluid, 9.80665 );
							auto w = wetting::divide( bond, .0002, 0, 31. );
							peak = std::max( peak, std::abs( w.sumM() - .0002 ) );
							maxMobile = std::max( maxMobile, w.mobileM );
							maxCoat = std::max( maxCoat, w.coatM );
							maxPore = std::max( maxPore, w.poreM );
							checked++;
							const auto angle = wetting::Angles::degrees( d.advancingDeg, d.recedingDeg );
							need( angle.retentionNm( fluid ) >= 0, "Invalid contact pair" );
						}
				}
		printf(
			"Loaded %d solid layers at %.4gK peak mobile %.8gmm coat %.8gmm absorbed %.8gmm sum error %.8gm\n",
			checked, heat, 1000 * maxMobile, 1000 * maxCoat, 1000 * maxPore, peak );
		fflush( stdout );
		need( peak < 1.e-14 && maxMobile > 0 && maxPore > 0 && maxCoat > 0, "Placed layer partition" );
	}
}
} // namespace
int main() {
	pressure();
	offers();
}
