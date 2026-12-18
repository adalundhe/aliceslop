#include "Engine/Input/Frontier/AdaptiveHapticsAndSubframeInput.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace engine::input::frontier;

static SubframeInputEvent edge( uint64_t time, bool down, uint16_t code = 5 ) {
	SubframeInputEvent event{};
	event.timestampNs = time;
	event.code = code;
	event.kind = uint8_t( down ? SubframeEventKind::ButtonPress : SubframeEventKind::ButtonRelease );
	return event;
}

static void boundedStream() {
	engine::core::ConfigRegistry registry;
	registry.setEngineOverrideJson( "Input/Frontier/AdaptiveHapticsAndSubframeInput",
									R"({"max_event_queue_capacity":4})" );
	const auto& cfg = *engine::core::requireConfigOrThrow(
		AdaptiveHapticsAndSubframeInputConfig::loadDefaultConfig( registry ) );
	SubframeInputStream stream( cfg );
	for ( unsigned i = 0; i < 4; ++i )
		assert( stream.pushEvent( edge( i, i % 2 == 0 ) ) );
	const bool accepted = stream.pushEvent( edge( 4, true ) );
	std::fprintf( stderr, "Frontier input limit %u, allocated %zu, accepted fifth %d, drops %llu\n",
				  cfg.maxEventQueueCapacity, stream.queueCapacity(), int( accepted ),
				  static_cast<unsigned long long>( stream.droppedEventCount() ) );
	assert( !accepted && stream.droppedEventCount() == 1 && stream.pendingEventCount() == 4 );
	assert( stream.resolveFrame( 0, 4 ) == 4 );
	assert( stream.pushEvent( edge( 5, true ) ) );
}

static void queueGrowth() {
	AdaptiveHapticsAndSubframeInputConfig cfg{};
	SubframeInputStream stream( cfg );
	assert( !cfg.maxEventQueueCapacity && stream.queueCapacity() == cfg.initialEventQueueCapacity );
	cfg.initialEventQueueCapacity = 16;
	for ( uint32_t limit : { 0u, 17u } ) {
		cfg.maxEventQueueCapacity = limit;
		stream.configure( cfg );
		assert( stream.queueCapacity() == 16 );
		for ( unsigned i = 0; i < 17; ++i )
			assert( stream.pushEvent( edge( i, i % 2 == 0 ) ) );
		assert( stream.pushEvent( edge( 17, false ) ) == ( limit == 0 ) );
		assert( stream.droppedEventCount() == ( limit == 0 ? 0u : 1u ) );
		assert( stream.resolveFrame( 0, 18 ) == ( limit == 0 ? 18u : 17u ) );
		assert( stream.buttonDown( 5 ) == ( limit != 0 ) );
	}
}

static void nativeButtons() {
	SubframeInputStream stream;
	assert( stream.pushEvent( edge( 2, true ) ) );
	assert( stream.resolveFrame( 0, 10 ) == 1 );
	assert( stream.buttonDown( 5 ) && stream.buttonPressed( 5 ) );
	assert( stream.resolveFrame( 10, 20 ) == 0 );
	assert( stream.buttonDown( 5 ) && !stream.buttonPressed( 5 ) && !stream.buttonTiming( 5 ) );
	// A repeat counts as a hardware event but cannot trigger another action.
	assert( stream.pushEvent( edge( 22, true ) ) );
	assert( stream.resolveFrame( 20, 30 ) == 1 );
	assert( stream.buttonTiming( 5 )->pressCount == 1 && !stream.buttonPressed( 5 ) );
	assert( stream.pushEvent( edge( 32, false ) ) );
	assert( stream.pushEvent( edge( 34, true ) ) );
	assert( stream.pushEvent( edge( 38, false ) ) );
	assert( stream.resolveFrame( 30, 40 ) == 3 );
	const auto* timing = stream.buttonTiming( 5 );
	assert( timing && timing->startedDown && !timing->endedDown && timing->releaseCount == 2 );
	assert( std::abs( timing->dutyCycle01 - .6f ) < 1.e-6f && stream.buttonPressed( 5 ) );
	// A focus cut cancels the tap and hold without erasing a queued future press.
	assert( stream.pushEvent( edge( 41, true ) ) );
	assert( stream.pushEvent( edge( 51, true ) ) );
	assert( stream.resolveFrame( 40, 50 ) == 1 );
	stream.cancelButton( 512 );
	assert( !stream.buttonDown( 512 ) && !stream.buttonPressed( 512 ) && stream.buttonDown( 5 ) );
	stream.cancelButton( 5 );
	assert( !stream.buttonDown( 5 ) && !stream.buttonPressed( 5 ) && !stream.buttonTiming( 5 ) );
	assert( stream.resolveFrame( 50, 60 ) == 1 );
	assert( stream.buttonDown( 5 ) && stream.buttonPressed( 5 ) && !stream.buttonTiming( 5 )->startedDown );
}

int main() {
	boundedStream();
	queueGrowth();
	nativeButtons();
	std::puts( "Frontier input queue limits, repeat, tap timing, cancellation and future edges passed" );
}
