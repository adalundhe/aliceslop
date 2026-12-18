#include "Game/City/StreetBed.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

// Evidence for the camber, materials and water budget (indexed text).
// Boulnois, The Municipal and Sanitary Engineer's Handbook, ch. on
// macadamised roads, pp. 37 and following. A circular 1:27 rise and
// later 6-9 in on a 30 ft road are period examples. He explicitly warns
// about water following wheel ruts. Granite channels and crossings,
// pp. 124-127. https://www.gutenberg.org/files/55935/55935-h/55935-h.htm
// Historic England, Streets for All, p. 17. Keep granite and York stone
// legible as separate surfaces. Account for wet drainage and repairs.
// https://historicengland.org.uk/images-books/publications/streets-for-all/heag149-sfa-national/#page=17
// Water 12 (2020) 2777, infiltration table, ref. 56. Double-ring tests
// on urban paving span 1.08-21.6 mm/h. Fractures, joints, age and test
// method matter. https://www.mdpi.com/2073-4441/12/10/2777
// EPA National Stormwater Calculator guide, p. 69. Changes in storage
// must equal rainfall + run-on minus evaporation, infiltration and runoff.
// https://www.epa.gov/sites/default/files/2019-04/documents/swc_users_guide_desktop_v1.2.0.3_april_2019.pdf#page=69
//
// Design choices. Use an effective 0.5% fall on the existing flat support
// under the shared wet shader. The 88/232 cm marks match Paving.metal.
// Settlement +/-1.2 mm, intermittent ruts to 3.2 mm, uptake and capacity
// 0.48-9.1 mm/h are authored. The low, compacted, silty strip can admit
// less than the reference pavement. These are effective surface values,
// distinct from measured pore volumes or intrinsic stone permeability.
// When integrating, cap infiltration *depth* by available water and
// permeabilityMmH * seconds / 3600. Apply a grate sink once, separately.
// Internal flux must leave one cell and enter the next. Use surface head
// (bed + depth in matching units) when the free surface matters. This
// standalone test exercises the bed only. GPU parity and flux accounting
// require the actual shader and hydrology consumers.

namespace {
using orra::V2;
using orra::street::profile;
void check( bool ok, const char* note, V2 p ) {
	if ( !ok ) {
		std::fprintf( stderr, "StreetBed failed at (%.6f, %.6f) cm, %s\n", p.x, p.y, note );
		std::exit( EXIT_FAILURE );
	}
}

void verify( V2 p ) {
	const auto a = profile( p );
	check( a.heightCm >= -2.31f && a.heightCm < .25f, "height bounds", p );
	check( a.porosity > 0.f && a.porosity < 1.f, "uptake fraction", p );
	check( a.permeabilityMmH > .47f && a.permeabilityMmH < 9.11f, "capacity in mm/h", p );
	// A binary step remains representable at both ends of the Atlas.
	constexpr float h = .0625f;
	for ( int i = 0; i < 2; ++i ) {
		V2 dp{ 0, 0 };
		dp[i] = h;
		const auto lo = profile( p - dp ), hi = profile( p + dp );
		const float secant = ( hi.heightCm - lo.heightCm ) / ( 2.f * h );
		check( std::abs( a.grade[i] ) < .07f, "unbounded grade", p );
		check( std::abs( secant - a.grade[i] ) < .00026f, "analytical derivative", p );
		check( std::abs( hi.grade[i] - lo.grade[i] ) < .0015f, "gradient jump", p );
	}
}

void drainage() {
	for ( float sign : { -1.f, 1.f } ) {
		for ( float station : { 564.f, 1852.f } ) {
			const V2 p{ station, sign * 411.f };
			const auto a = profile( p );
			check( std::abs( a.heightCm + 2.30f ) < .0001f, "paired channel invert", p );
			check( std::abs( a.grade.x ) + std::abs( a.grade.y ) < .00001f, "inlet is not stationary", p );
			check( profile( p - V2{ 44, 0 } ).grade.x < 0.f && profile( p + V2{ 44, 0 } ).grade.x > 0.f,
				   "longitudinal fall away from inlet", p );
			check( profile( p - V2{ 0, 21 } ).grade.y < 0.f && profile( p + V2{ 0, 21 } ).grade.y > 0.f,
				   "crossfall away from inlet", p );
		}
		for ( float x : { -996200.f, -1200.f, 64200.f, 996200.f } ) {
			const V2 p{ x, sign * 411.f };
			const auto channel = profile( p ), flag = profile( V2{ x, sign * 480.f } );
			const float slope = ( profile( V2{ x, 0 } ).heightCm - channel.heightCm ) / 411.f;
			check( slope > .0045f && slope < .0053f, "crown to channel", p );
			check( std::abs( channel.heightCm + 2.01f ) < .0001f, "unexpected inlet replica", p );
			check( flag.heightCm > channel.heightCm && flag.permeabilityMmH > channel.permeabilityMmH,
				   "flagstone return or silt compaction", p );
			const auto transverse = profile( V2{ p.y, p.x } );
			check( std::abs( transverse.heightCm - channel.heightCm ) < .0001f, "axis transposition", p );
		}
	}
}

// A true potential gives the same change in height along either route.
// Integrate in double to isolate the sampled grade from accumulation error.
double rise( V2 a, V2 b ) {
	constexpr int steps = 4096;
	const V2 dp = ( b - a ) * ( 1.f / steps );
	double sum = 0;
	for ( int i = 0; i < steps; ++i ) {
		const V2 g = profile( a + dp * ( float( i ) + .5f ) ).grade;
		sum += double( g.x ) * dp.x + double( g.y ) * dp.y;
	}
	return sum;
}

void junctions() {
	const V2 a{ -128, -64 }, b{ 672, -64 }, c{ 672, 432 }, d{ -128, 432 };
	const double expected = profile( c ).heightCm - profile( a ).heightCm;
	check( std::abs( rise( a, b ) + rise( b, c ) - expected ) < .001, "east then north grade", a );
	check( std::abs( rise( a, d ) + rise( d, c ) - expected ) < .001, "north then east grade", a );
	for ( float k : { -495000.f, 0.f, 635000.f } ) {
		for ( float u : { -2500.f, -411.f, -88.f, -36.f, 0.f,	 36.f,	 88.f,	 128.f, 160.f,
						  232.f,   294.f,  359.f, 363.f, 379.f,	 411.f,	 443.f,	 459.f, 476.f,
						  500.f,   564.f,  620.f, 740.f, 1208.f, 1852.f, 2496.f, 2500.f } ) {
			for ( float v : { 0.f, 88.f, 411.f, 459.f, 500.f, u - 64.f, u, u + 64.f, -u } ) {
				verify( V2{ k + u, k + v } );
				verify( V2{ k + v, k + u } );
			}
		}
	}
	// No crossing cusp, including the edge of a central throat and a
	// simultaneous wrap on both signed axes. No time, load order or LOD.
	for ( int i = 0; i < 1500; ++i )
		verify( V2{ float( i * 977 % 2103 - 1038 ) + .25f, float( i * 617 % 1121 - 554 ) + .75f } );
	verify( V2{ -999912.f, 748720.f } );
	verify( V2{ 999999.f, -749589.f } );
}

void brokenTracks() {
	// Compare the two cm-scale surfaces at many along-road positions.
	// A uniform trough would score one depth, as would an absent track.
	float deepest = -10.f, shallowest = 10.f;
	for ( int i = 0; i < 256; ++i ) {
		const float x = 5000.f * i - 638500.f;
		const V2 p{ x, 88 };
		const auto a = profile( p );
		verify( p );
		const float depth =
			.5f * ( profile( V2{ x, 56 } ).heightCm + profile( V2{ x, 120 } ).heightCm ) - a.heightCm;
		deepest = std::max( deepest, depth );
		shallowest = std::min( shallowest, depth );
		const auto b = profile( p );
		check( a.heightCm == b.heightCm && a.porosity == b.porosity && a.permeabilityMmH == b.permeabilityMmH &&
				   a.grade.x == b.grade.x && a.grade.y == b.grade.y,
			   "evaluation order", p );
	}
	check( deepest > .22f && shallowest < .05f, "track never forms or never breaks", V2{ 0, 88 } );
}
} // namespace

int main() {
	drainage();
	junctions();
	brokenTracks();
	std::puts( "StreetBed checked both axes, paired falls, broken tracks and analytic grade" );
}
