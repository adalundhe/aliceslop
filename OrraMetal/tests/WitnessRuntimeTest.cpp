#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/City/City.hpp"
#include <cassert>
#include <cstdio>

using namespace orra;
static void exercise( City& city, const WitnessSettings& config, bool limited ) {
	Cast cast( config );
	cast.load();
	const auto point = Cast::sight( 0 );
	city.stream( point );
	cast.step( 0, point + V3{ 0, 0, 40 }, city );
	assert( bool( cast.replyCue().instance ) == !limited );
	cast.step( 0, point, city );
	assert( cast.replyCue().instance );
	// Both profiles must retain a real street witness and its identity.
	const auto key = cast.replyCue().instance;
	cast.step( 0, point, city );
	assert( cast.replyCue().instance == key );
	V3 travel{ 1820, 0, 0 };
	city.stream( travel );
	cast.step( 0, travel, city );
	for ( int i = 0; i < 60; ++i ) {
		travel.x += i % 2 ? -160 : 160;
		cast.step( 1, travel, city );
		if ( i == 4 )
			assert( cast.dirty() == limited );
	}
	assert( cast.activeSeconds() == 60 && cast.campaignLocked() == !limited );
	std::printf( "Witness %u half-height %.1f cm, gate %d s, autosave %.1f s\n", key,
				 config.witnessHalfHeightCm, cast.campaignSeconds(), config.autosaveIntervalSeconds );
}

int main() {
	City city;
	for ( bool limited : { false, true } ) {
		auto registry = game::orra::runtime::projectRegistry();
		if ( limited )
			registry->setGameOverrideJson( "Enemies/Cast", R"({"witness_half_height_cm":20,
				"minimum_campaign_seconds":60,"autosave_interval_seconds":5})" );
		exercise( city,
				  *::engine::core::requireConfigOrThrow( WitnessSettings::loadDefaultConfig( *registry ) ),
				  limited );
	}
	for ( auto bad : { R"({"crossings_width":401})", R"({"stroke_accent_phase":0.4})",
					   R"({"minimum_campaign_seconds":59})" } ) {
		auto invalid = game::orra::runtime::projectRegistry();
		invalid->setGameOverrideJson( "Enemies/Cast", bad );
		assert( !WitnessSettings::loadDefaultConfig( *invalid ) );
	}
}
