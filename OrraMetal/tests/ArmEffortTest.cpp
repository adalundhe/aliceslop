// Both physical arm sides must agree between the pose and the muscle
// solver. No camera, external impulse, damage, equipment or visual sample
// is needed to exercise the unequal residual brace after pressure.
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "CoreMinimal.h"
#include "OrraMuscleData.h"
#include <array>
#include <cstdio>
#include <stdexcept>
using namespace orra;

namespace {
constexpr auto left = 2 * OrraMuscle::Brachialis;
constexpr auto right = left + 1;
double active( const Recovery::Path& p ) {
	return p.rapidActive + p.enduringActive;
}
double spent( const Recovery::Path& p ) {
	return p.rapidFatigued + p.enduringFatigued;
}
void expect( bool ok, const char* reason ) {
	if ( !ok )
		throw std::logic_error( reason );
}
struct Trial {
	std::array<double, 2> total{}, peak{};
	Recovery load, rest;
	double peakWrist[2]{};
};
Trial drive( const City& city, const Cast& cast, int test ) {
	Rig rig;
	Trial out{};
	V3 wrist[2]{};
	PlayerIntent input{};
	if ( test == 3 || test == 4 )
		input.held = input.pressed =
			PlayerIntent::bit( test == 3 ? ActionKey::GuardLeft : ActionKey::GuardRight );
	for ( int k = 0; k < 300; ++k ) {
		Perception cue{};
		if ( test == 1 || test == 2 ) {
			cue.target = 11;
			cue.serial = 0x11; // incoming load, unchanged while pressure is retained
			cue.impulse = { -.93f, test == 1 ? -.35f : .35f };
			cue.contact = k == 0 ? .8f : 0.f;
			cue.press = k < 110 ? 1.f : 0.f;
		}
		expect( cue.valid(), "Invalid support fixture" );
		rig.stepTick( {}, false, city, cast, false, false, cue, false, input );
		input = input.withoutEdges();
		if ( k == 192 )
			input = {};
		expect( !rig.injuryEvents().size() && !rig.guardImpact().serial, "Unexpected transfer" );
		const auto state = rig.recovery();
		for ( int i = 0; i < 2; ++i ) {
			const double demand = active( state.paths[left + i] );
			out.total[i] += demand;
			out.peak[i] = std::max( out.peak[i], demand );
			const auto p = rig.bones[5 + 3 * i].columns[3].xyz;
			const double d = simd_distance( p, wrist[i] );
			expect( std::isfinite( d ), "Nonfinite hand frame" );
			if ( k )
				out.peakWrist[i] = std::max( out.peakWrist[i], d );
			wrist[i] = p;
		}
	}
	out.load = rig.recovery();
	Rig restart( out.load );
	expect( out.load.valid() && restart.recovery() == out.load, "Restart lost the loaded arm" );
	for ( int k = 0; k < 720; ++k )
		restart.stepTick( {}, false, city, cast );
	out.rest = restart.recovery();
	const auto& p = out.load.paths;
	std::printf( "Case %d demand L %.8f R %.8f peak %.8f %.8f fatigue %.9f %.9f rest %.9f %.9f "
				 "frameTranslation %.4f %.4f\n",
				 test, out.total[0], out.total[1], out.peak[0], out.peak[1], spent( p[left] ),
				 spent( p[right] ), spent( out.rest.paths[left] ), spent( out.rest.paths[right] ),
				 out.peakWrist[0], out.peakWrist[1] );
	std::fflush( stdout );
	return out;
}
} // namespace
int main() {
	try {
		City city;
		city.stream( {} );
		const Cast cast{};
		std::array<Trial, 5> t{};
		for ( int i = 0; i < 5; ++i )
			t[i] = drive( city, cast, i );
		for ( int test : { 1, 2 } ) {
			const auto& pass = t[test];
			expect( pass.total[0] > pass.total[1], "Residual brace crossed the rig" );
			expect( pass.total[1] > t[0].total[1], "Independent occupied arm remained inactive" );
		}
		expect( t[3].total[0] > t[4].total[0] && t[4].total[1] > t[3].total[1], "Held input changed sides" );
		for ( int test : { 1, 2, 3, 4 } ) {
			for ( int i : { left, right } ) {
				const auto& activePath = t[test].load.paths[i];
				const auto& quietPath = t[test].rest.paths[i];
				expect( spent( quietPath ) < spent( activePath ), "Path did not recover" );
			}
		}
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "%s\n", e.what() );
		return 1;
	}
}
