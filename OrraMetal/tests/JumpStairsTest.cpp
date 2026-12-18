// Exercise the actual 120 Hz controller, with no renderer, save or actors.
// The chapel stair and the passage underneath share the same XY coordinates.
#include "tests/Markers.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <stdexcept>

using namespace orra;

namespace {
constexpr float toleranceCm = .01f;
constexpr float bodyHeightCm = 169, radiusCm = 28;
// First stone in the south row of the grave garden at parcel (-2, 4).
constexpr float plinthWest = -10000.f + 1120.f - 141.f * .5f - radiusCm;
constexpr V3 gardenStart{ -9029, 22159, 0 };
enum class Route { Stair, Under, Plinth };
struct Trial {
	const char* name;
	Route route;
	float startX, direction;
	int supportChange; // Required sign from last grounded sample to first contact.
};
struct Sample {
	float x, z, floor;
	bool air;
};

// Survey of the chapel centreline at Y = 3370 cm. Use the dimensions of
// the 24 masonry boxes in Mason::stairs and the 28 cm thick gallery deck.
// Do not ask the floor or ceiling implementation for the expected result.
float top( float x ) {
	for ( int i = 0; i < 24; ++i )
		if ( x < 1560.f + i * 32.f )
			return i * 16.f;
	return 384;
}
float roof( float x ) {
	// Since the soffit rises eastward and the route lies on its centreline,
	// the west edge of the collision body has the lowest overhead clearance.
	return top( x - radiusCm ) - 28;
}

enum class Fault { None, Invalid, Layer, Below, Roof, Rise, Drop, Plinth };
Fault inspect( Route route, Sample old, Sample now, bool falling ) {
	if ( !std::isfinite( now.x ) || !std::isfinite( now.z ) || !std::isfinite( now.floor ) )
		return Fault::Invalid;
	const float ground = route == Route::Stair ? top( now.x ) : 0.f;
	if ( now.floor != ground )
		return Fault::Layer;
	if ( now.z < ground - toleranceCm || ( !now.air && now.z != ground ) )
		return Fault::Below;
	if ( route == Route::Under && now.z + bodyHeightCm > roof( now.x ) + toleranceCm )
		return Fault::Roof;
	if ( old.air && ( falling || !now.air ) && now.z > old.z + toleranceCm )
		return Fault::Rise;
	// A standing launch at up to 222 cm/s, returning to the same floor,
	// cannot fall 2 cm in one 120 Hz step, even after clipping the roof.
	if ( route == Route::Under && old.air && old.z - now.z > 2.f )
		return Fault::Drop;
	if ( route == Route::Plinth && now.x > plinthWest + toleranceCm )
		return Fault::Plinth;
	return Fault::None;
}

void negativeControls() {
	// Each counterfeit is a change to a syntactically valid root/floor pair.
	const Sample before{ 1591, 19.5f, 16, true }, under{ 1977, 10, 0, true };
	if ( inspect( Route::Stair, before, { 1593, 32, 32, false }, true ) != Fault::Rise ||
		 inspect( Route::Under, under, { 1977, 12, 0, true }, false ) != Fault::Roof ||
		 inspect( Route::Under, under, { 1977, 224, 224, false }, false ) != Fault::Layer ||
		 inspect( Route::Stair, before, { 1591, 15, 16, true }, true ) != Fault::Below ||
		 inspect( Route::Under, { 2005.44f, 21, 0, true }, { 2003.58f, 11, 0, true }, false ) != Fault::Drop ||
		 inspect( Route::Plinth, { plinthWest, 1, 0, true }, { -8910, 0, 0, false }, true ) != Fault::Plinth ||
		 inspect( Route::Under, under, { 1977, 11, 0, true }, false ) != Fault::None ||
		 inspect( Route::Stair, before, { 1591, 16, 16, false }, true ) != Fault::None )
		throw std::runtime_error( "Stair jump controls failed" );
}

bool run( const City& city, const Cast& cast, Trial trial ) {
	Rig rig;
	const float startZ = trial.route == Route::Stair ? top( trial.startX ) : 0.f;
	rig.position = { trial.startX, trial.route == Route::Plinth ? gardenStart.y : 3370.f, startZ };
	rig.yaw = trial.direction < 0 ? std::numbers::pi_v<float> : 0.f;
	Sample old{ trial.startX, startZ, startZ, false };
	bool falling = false;
	int first = -1, landed = -1;
	std::array<Markers, 300> poses{};
	float launch = 0, touchdown = 0, peak = startZ, maxX = trial.startX;
	for ( int n = 0; n < int( poses.size() ); ++n ) {
		const V2 wish = n == 0 ? V2{ trial.direction, 0 } : V2{};
		rig.stepTick( wish, false, city, cast, n == 0 );
		poses[n].sample( rig );
		const Sample now{ rig.position.x, rig.position.z, rig.supportZ(), rig.airborne() };
		const auto fault = inspect( trial.route, old, now, falling );
		if ( fault != Fault::None ) {
			const char* labels[] = { "none",		   "invalid sample",	  "wrong support",
									 "floor mismatch", "head through soffit", "upward snap",
									 "roof push down", "plinth penetration" };
			std::fprintf( stderr,
						  "%s tick %d %s. XZ %.3f %.3f -> %.3f %.3f, support %.3f -> %.3f, "
						  "air %d -> %d\n",
						  trial.name, n, labels[int( fault )], old.x, old.z, now.x, now.z, old.floor, now.floor,
						  old.air, now.air );
			return false;
		}
		if ( now.air && !old.air ) {
			if ( first >= 0 )
				throw std::runtime_error( "Second takeoff on one press" );
			first = n;
			launch = old.floor;
		}
		if ( old.air && !now.air ) {
			landed = n;
			touchdown = now.floor;
		}
		if ( !now.air && city.floor( rig.position ) != now.z )
			throw std::runtime_error( "Grounded height would fail save validation" );
		if ( old.air && now.z < old.z - toleranceCm )
			falling = true;
		peak = std::max( peak, now.z );
		maxX = std::max( maxX, now.x );
		old = now;
	}
	std::printf( "%s air %d, land %d, support %.1f -> %.1f cm, peak Z %.2f, last XZ %.2f %.2f\n", trial.name,
				 first, landed, launch, touchdown, peak, old.x, old.z );
	const bool changed =
		trial.supportChange == 0 ? launch == touchdown : trial.supportChange * ( touchdown - launch ) > 0;
	if ( first < 0 || landed <= first || !changed || old.air ) {
		std::fprintf( stderr, "%s missing flight, contact or intended change of support\n", trial.name );
		return false;
	}
	if ( trial.route == Route::Plinth && std::abs( maxX - plinthWest ) > toleranceCm ) {
		std::fprintf( stderr, "Flight stopped at %.3f without reaching stone at %.3f\n", maxX, plinthWest );
		return false;
	}
	if ( landed < 3 || landed + 2 >= int( poses.size() ) )
		throw std::runtime_error( "Missing measurements around landing" );
	bool continuous = true;
	for ( int n = landed - 2; n <= landed + 2; ++n )
		if ( !poses[n].report( n, poses[n - 1] ) )
			continuous = false;
	return continuous;
}
} // namespace

int main() {
	negativeControls();
	City city;
	city.stream( V3{ 1500, 3370, 0 } );
	const Cast cast;
	const Trial trials[] = { { "Rising tread on descent", Route::Stair, 1500, 1, 1 },
							 { "Riser during ascent", Route::Stair, 1525, 1, 0 },
							 { "Leave first tread", Route::Stair, 1580, -1, -1 },
							 { "Leave loft", Route::Stair, 2350, -1, -1 },
							 { "Under tread edge", Route::Under, 1977, 0, 0 },
							 { "Toward low roof", Route::Under, 2012, -1, 0 },
							 { "Entering lower soffit", Route::Under, 2050, -1, 0 },
							 { "Beyond low roof", Route::Under, 2040, 0, 0 } };
	int failures = 0;
	for ( const auto& trial : trials )
		if ( !run( city, cast, trial ) )
			++failures;
	city.stream( gardenStart );
	const auto hit = city.collide( gardenStart, gardenStart + V3{ 100, 0, 0 }, radiusCm );
	if ( std::abs( hit.x - plinthWest ) > toleranceCm )
		throw std::runtime_error( "Missing garden wall at the predicted plinth edge" );
	if ( !run( city, cast, { "Grave garden plinth", Route::Plinth, gardenStart.x, 1, 0 } ) )
		++failures;
	return failures ? 1 : 0;
}
