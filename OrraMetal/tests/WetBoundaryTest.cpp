#include "Game/Physics/Fluid.hpp"
#include <cstdio>
#include <algorithm>
#include <numbers>

namespace {
using namespace orra;
using namespace orra::physics;
using water::Skin;
using water::WetBoundary;
namespace finishes = resources::Waterline;
void require( bool b, const char* msg ) {
	if ( !b )
		throw std::runtime_error( msg );
}
void run() {
	float error = 0.f, slopeError = 0.f;
	unsigned evals = 0;
	// Parameterize the exact solution by inclination, independently
	// mapping that angle to signed distance from a vertical plate.
	constexpr double L = .271;
	for ( int degrees = 25; degrees <= 155; ++degrees ) {
		const double phi = ( 90 - degrees ) * std::numbers::pi / 180.;
		const double w = std::tan( phi / 4. );
		if ( !w )
			continue;
		for ( int sample = 0; sample <= 300; ++sample ) {
			const double angle = phi * std::exp( -sample / 35. );
			const double t = std::tan( angle / 4. );
			const double x = L * ( std::log( w / t ) + 2 * std::cos( phi / 2 ) - 2 * std::cos( angle / 2 ) );
			auto actual = fluid_margin::section( float( x ), float( L ), float( w ) );
			error = std::max( error, float( std::abs( actual.heightCm - 2 * L * std::sin( angle / 2 ) ) ) );
			slopeError = std::max( slopeError, float( std::abs( actual.slope + std::tan( angle ) ) ) );
			++evals;
		}
	}
	std::printf( "Water contact shape %u signed probes, %.8g cm and %.8g slope error\n", evals, error,
				 slopeError );
	std::fflush( stdout );
	require( error < 4.e-6f && slopeError < 6.e-5f, "Vertical capillary solution" );
	for ( float deg : { -35.f, 0.f, 35.f } ) {
		float u = std::tan( deg * std::numbers::pi_v<float> / 720.f );
		float integral = 0;
		for ( int i = 0; i < 100; ++i )
			integral += .05f * fluid_margin::lineAverage( .05f * ( i + .5f ), .05f, L, u );
		require( std::abs( integral + fluid_margin::section( 0, L, u ).heightCm ) < 2.e-6f,
				 "Missing subpixel slope" );
	}
	const FluidBox waterBox{ 18, V3{ -800, -1600, -211 }, V3{ 200, 400, -11 }, 998 };
	const FluidBox peer{ 3, V3{ 200, -1600, -211 }, V3{ 1200, 400, -11 }, 998 };
	std::vector<Skin> f;
	auto add = [&]( V2 start, V2 end, uint64_t owner, const water::WetProfile& profile, float lean = 0 ) {
		const V3 a = { start.x - 800, start.y - 1600, -111 }, b = { end.x - 800, end.y - 1600, -111 };
		const V3 rise = { lean, 0, 200 };
		f.push_back( { 18, owner, a, b, a + rise, b + rise, &profile } );
	};
	// Tapered face moving +x 0.25 cm per cm of head. Its direction
	// points up into the sheet, with water on its right.
	add( V2{ 0, 0 }, V2{ 0, 2000 }, 111, finishes::Masonry, 50 );
	add( V2{ 235, 982 }, V2{ 244, 982 }, 222, finishes::Timber );
	add( V2{ 244, 982 }, V2{ 244, 1006 }, 222, finishes::Timber );
	add( V2{ 244, 1006 }, V2{ 235, 1006 }, 222, finishes::Timber );
	add( V2{ 235, 1006 }, V2{ 235, 982 }, 222, finishes::Timber );
	auto table = WetBoundary::fit( f, waterBox, 14, 28 );
	require( table && table->faces == 5 && table->groups.size() == 2, "Bank silhouette missing" );
	require( table->solid( V2{ 238, 991 } ) && !table->solid( V2{ 234, 991 } ) &&
				 !table->solid( V2{ 200, 1008 } ),
			 "Winding of thin pile" );
	require( table->blocked( V2{ 200, 991 }, V2{ 280, 991 } ) &&
				 table->blocked( V2{ 280, 991 }, V2{ 200, 991 } ) &&
				 table->blocked( V2{ 239, 991 }, V2{ 239, 994 } ) &&
				 table->blocked( V2{ 10, 100 }, V2{ 100, 100 } ) &&
				 !table->blocked( V2{ 200, 1011 }, V2{ 280, 1011 } ) &&
				 !table->blocked( V2{ 27, 1100 }, V2{ 65, 1100 } ),
			 "Grid segment through solid" );
	auto world = std::make_unique<FluidWorld>();
	FluidBox boxes[] = { waterBox, peer };
	require( world->setWater( boxes ), "Signed placement" );
	auto write = []( const FluidWorld& w, V3 offset = {} ) {
		std::vector<V4> words( w.maxWords );
		size_t n = w.pack( words, offset );
		require( n > 0, "Packed bank" );
		words.resize( n );
		return words;
	};
	require( write( *world ).size() == 1, "Dry calibration" );
	auto originalVolume = world->balance().liquidM3;
	auto baseStamp = world->digest();
	world->setMargins( f );
	require( !world->needsStep( earth ) && !world->active(), "Passive chart woke sleeping fluid" );
	auto frozen = write( *world );
	require( frozen[0].w < 0 && frozen[0].x == 1, "Stationary bank was omitted" );
	auto before = world->digest();
	require( before != baseStamp, "Waterline identity absent" );
	auto stamp = world->revision();
	std::reverse( f.begin(), f.end() );
	world->setMargins( f );
	require( world->revision() == stamp && world->digest() == before, "Source order changed table" );
	auto clone = std::make_unique<FluidWorld>( *world );
	auto signedView = write( *clone, V3{ 4150, -7200, 330 } );
	require( signedView.size() == frozen.size() && signedView[1].x == 3350 && signedView[1].z == 319,
			 "Rebased chart" );
	require( std::equal( frozen.begin() + 2, frozen.end(), signedView.begin() + 2,
						 []( V4 a, V4 b ) { return simd_all( a == b ); } ),
			 "Offset changed bank shape" );
	std::vector<V4> sentinel( frozen.size() - 1, V4{ 4, 4, 4, 4 } );
	require( world->pack( sentinel, {} ) == 0 &&
				 std::all_of( sentinel.begin(), sentinel.end(), []( V4 v ) { return simd_all( v == 4.f ); } ),
			 "Partial write on rejected page" );
	auto directory = frozen[size_t( -frozen[0].w )];
	require( directory.x == 0 && directory.y == 0 && directory.z > 0, "Calm map fabricated forcing" );
	auto inspect = [&]( V2 p, float level ) {
		const V4 grid = frozen[2];
		return fluid_margin::nearest( frozen.data(), frozen[unsigned( directory.z )], p, p * grid.xy,
									  unsigned( grid.z ), unsigned( grid.w ), level );
	};
	for ( float h : { -3.f, 0.f, 3.f } ) {
		auto s = inspect( V2{ 26 + .25f * h, 991 }, h );
		require( s.inward.x > .999f && std::abs( s.gapCm - 1.f ) < .001f && s.tangentU > 0.f,
				 "Tapered margin moved off its chart" );
	}
	require( inspect( V2{ 855, 115 }, 0 ).extinctionCm == 0 &&
				 inspect( V2{ 234.75f, 991 }, 0 ).inward.x < -.99f,
			 "Facing error at pile" );
	f.front().material = &finishes::Metal;
	world->setMargins( f );
	require( world->digest() != before && clone->digest() == before, "Chart surface alias" );
	f.front().reach = 404;
	bool denied = false;
	auto good = world->digest();
	try {
		world->setMargins( f );
	} catch ( const std::invalid_argument& ) {
		denied = true;
	}
	require( denied && good == world->digest(), "Unknown reach accepted" );
	world->setMargins( {} );
	require( write( *world ).size() == 1 && world->balance().liquidM3 == originalVolume,
			 "Charge after removal" );
	std::printf( "Fixed shores %u segments, %u candidates packed %zu words, %.7g m3 unchanged\n", table->faces,
				 table->pairs, frozen.size(), originalVolume );
}
} // namespace
int main() {
	run();
}
