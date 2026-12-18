#include "Game/Physics/LayerExchange.hpp"
#include <array>
#include <cstdio>
using namespace orra;
using namespace orra::physics;
using namespace orra::physics::wetting;
namespace {
void need( bool ok, const char* reason ) {
	if ( !ok )
		throw std::runtime_error( reason );
}
void runner() {
	auto f = Fluid::at( liquids::evaluate( liquids::fresh, 293.15, 101325. ) );
	Layer base = Layer::from( Porous::make( .07, .20, .11, .075, .14, 5.e-6, f ), .07 );
	Layer paint = Layer::from( Porous::make( .0005, 0, 0, .01, 0, 0, f ), .0005 );
	Layer permeable = Layer::from( Porous::make( .0005, .15, .12, .015, .08, 2.e-6, f ), .0005 );
	auto caseRun = [&]( std::span<const Layer> pile, double creditM, int hz ) {
		std::array<Pores, 2> pores{};
		double supply = 0, water = 0, drained = 0;
		double peak = 0;
		Storage last;
		for ( int k = 0; k < 120 * hz; k++ ) {
			const double rain = k < 60 * hz ? 6.e-6 / hz : 0;
			water += rain;
			supply += rain;
			const auto x = infiltrate( pile, std::span<Pores>{ pores.data(), pile.size() }, f, water, 1. / hz,
									   creditM / hz );
			last = x.parts;
			drained += last.percolatedM;
			water = last.remainingM();
			peak = std::max( peak, std::abs( supply - water - drained ) );
		}
		printf( "Lining count%zu transmission %.7gm/s dt1/%d pore%.7g / %.7g mm mobile%.7gmm drained%.7gmm "
				"residual%.7gm\n",
				pile.size(), pile[0].porous.conductivityMps, hz, pores[0].depthM( f ) * 1000,
				pores[1].depthM( f ) * 1000, last.mobileM * 1000, drained * 1000, peak );
		fflush( stdout );
		need( peak < 1.e-12, "Double counted a coating" );
		if ( !creditM )
			need( !drained, "Drainage through a stopped backing" );
		return pores[pile.size() - 1].depthM( f );
	};
	for ( int rate : { 4, 30, 120 } ) {
		const auto sealed = caseRun( std::array{ paint, base }, 0., rate );
		const auto partial = caseRun( std::array{ permeable, base }, 0., rate );
		const auto naked = caseRun( std::array{ base }, 1.e-4, rate );
		need( sealed == 0 && partial > 0 && naked > partial, "Water shortcut between layers" );
	}
}
void lateral() {
	const auto f = Fluid::at( liquids::evaluate( liquids::fresh, 293.15, 101325 ) );
	const Layer wall = Layer::from( Porous::make( .05, .20, .10, .02, .05, 0, f ), .05, .08 );
	const Passage link{ .105, .27, .17, .23, 1, 1 };
	const auto along = link.wick( wall, wall, .005, 0, 90 );
	auto cross = link;
	cross.cosineB = 0;
	auto behind = link;
	behind.widthM = 0;
	const auto across = cross.wick( wall, wall, .005, 0, 90 );
	const auto none = behind.wick( wall, wall, .005, 0, 90 );
	need( none == 0 && along > across && across > 0, "Wicking ignored connectivity or orientation" );
	auto r = link;
	std::swap( r.areaA, r.areaB );
	need( r.wick( wall, wall, 0, .005, 90 ) == -along, "Reversed face disagreement" );
	double a = .005, b = 0, inv = a * link.areaA;
	for ( int i = 0; i < 900; i++ ) {
		double d = link.wick( wall, wall, a, b, .1 );
		a -= d / link.areaA;
		b += d / link.areaB;
	}
	need( std::abs( b * link.areaB - along ) < 1.e-15 &&
			  std::abs( inv - a * link.areaA - b * link.areaB ) < 1.e-15,
		  "Lateral splitting or retention leak" );
	printf( "Wicked along %.8g across %.8g sealed %.8g ml\n", 1e6 * along, 1e6 * across, 1e6 * none );
}
} // namespace
int main() {
	runner();
	lateral();
}
