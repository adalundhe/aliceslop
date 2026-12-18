#include "Game/City/City.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#include <cassert>
#include <cstdio>

using namespace orra;
using Profile = game::orra::city::CityConfig;
static City load( const char* patch ) {
	auto registry = game::orra::runtime::projectRegistry();
	registry->setGameOverrideJson( "City/City", patch );
	return City( *::engine::core::requireConfigOrThrow( Profile::loadDefaultConfig( *registry ) ) );
}

int main() {
	const V3 eye{ 6, 0, 155 }, gaze{ 1, 0, 0 };
	const V3 target{ 6, 0, -65 };
	auto control = load( "{}" );
	assert( control.stream( V3{} ) );
	auto variant =
		load( R"({"camera_clearance_cm":40,"bell_window_strength":0.5,"choir_window_strength":0.15})" );
	assert( variant.stream( V3{} ) );
	assert( simd_equal( control.window().sill, variant.window().sill ) && variant.hasWindow() );
	const auto reference = control.windowAtEye( eye, gaze );
	assert( reference > 0.f && variant.windowAtEye( eye, gaze ) == reference * .5f );
	assert( variant.windowAtEye( eye, -gaze ) == 0.f );
	assert( variant.camera( eye, target ).z > control.camera( eye, target ).z );
	assert( simd_equal( variant.camera( eye, target, 0 ), control.camera( eye, target, 0 ) ) );
	City copy = variant;
	const V3 choir{ City::choirX * City::block + 2980, City::choirY * City::block + 3370, 384 };
	assert( variant.stream( choir ) && variant.window().strength == .15f );
	assert( copy.window().strength == .5f && copy.windowAtEye( eye, gaze ) == reference * .5f );
	for ( auto invalid : { R"({"parcel_size_cm":1250})", R"({"parcel_cache_capacity":121})",
						   R"({"shelter_floor_cm":-15})", R"({"camera_clearance_cm":0})" } ) {
		auto registry = game::orra::runtime::projectRegistry();
		registry->setGameOverrideJson( "City/City", invalid );
		assert( !Profile::loadDefaultConfig( *registry ) );
	}
	std::printf( "City eye power %.7g -> %.7g, camera Z %.1f -> %.1f cm, choir and copy independent\n",
				 reference, copy.windowAtEye( eye, gaze ), control.camera( eye, target ).z,
				 copy.camera( eye, target ).z );
}
