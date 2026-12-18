// Sample the actual command and SceneCamera APIs without a drawable or a GPU.
// A stationary target isolates orbit. A translating target isolates the view shift.
#include "Game/Runtime/Controls.hpp"
#include "Game/Lighting/SceneCamera.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace {
using game::orra::lighting::SceneCamera;
using game::orra::lighting::ShotMark;
using orra::Controls;
constexpr unsigned hz = engine::core::SimulationHz;
struct Input {
	float yaw = 0, pitch = 0, zoom = 1;
	bool portrait = false;
	void answer() {}
	void reviewMark( uint16_t ) {}
	void setPortrait( bool p ) { portrait = p; }
};
enum class Move { Hold, Turn, Shift, Drag };
struct Run {
	unsigned first = 0, min = 999, max = 0, repeats = 0;
	double stepMin = 1e9, stepMax = 0, peak = 0, final = 0;
	uint64_t ticks = 0;
};
Run sample( const char* label, Move move, int target, double jitter, bool record = false ) {
	constexpr double origin = 9200000.125;
	auto config = game::orra::runtime::projectRegistry();
	Controls keys{ Controls::Profile( *config ) };
	SceneCamera camera( *config );
	Input game;
	const double epoch = record ? 0. : origin;
	keys.start( epoch, 0 );
	if ( move == Move::Turn )
		keys.key( epoch + .0001, ::game::orra::runtime::ControlsConfig::right, true );
	if ( move == Move::Drag )
		for ( unsigned t = 0; t < hz; ++t )
			keys.drag( epoch + ( t + .5 ) / hz, 1., 0. );
	Run r;
	const auto mark = [&]() {
		const auto& f = camera.marks();
		const float y = move == Move::Shift ? .25f * float( r.ticks ) : 0.f;
		const simd_float3 pivot = { 0.f, y, 93.f };
		const simd_float3 forward = { std::cos( game.yaw ), std::sin( game.yaw ), 0.f };
		return ShotMark{ pivot - forward * f.travelBoom, pivot, f.travelMm, 1.f, f.travelBoom };
	};
	auto locate = [&]( bool cut ) { return camera.locate( mark(), r.ticks, 1.f / hz, cut, 1.f ).forward(); };
	auto previous = locate( true );
	auto shot = camera.expose( 1920, 1080, { 0.f, 0.f } );
	const double focalPx = shot.focalPx;
	const double speed = move == Move::Turn	   ? keys.profile.keyTurnRateRadPerSec
						 : move == Move::Drag  ? keys.profile.dragYawScale * hz
						 : move == Move::Shift ? .25 * hz / camera.marks().travelBoom
											   : 0.;
	double lastTime = 0;
	uint64_t oldTick = 0;
	auto batch = [&]( uint64_t end ) {
		while ( r.ticks < end ) {
			(void)keys.consume( r.ticks, game );
			++r.ticks;
			(void)locate( false );
		}
	};
	if ( !record )
		batch( keys.due( epoch + .00002, r.ticks ) );
	if ( r.ticks )
		throw std::logic_error( "Expected opening draw at tick zero" );
	for ( int frame = 1; frame <= target; ++frame ) {
		const double time = double( frame ) / target + ( frame % 2 ? -jitter : jitter );
		if ( record )
			keys.drainThrough( time, batch );
		else
			batch( keys.due( epoch + time, r.ticks ) );
		(void)locate( false );
		camera.setPresentationAlpha( record ? 1.f : keys.presentationFraction(), float( time - lastTime ),
									 false );
		const auto current = camera.pose().forward();
		const auto next = camera.expose( 1920, 1080, { 0.f, 0.f } );
		const double angle =
			std::atan2( simd_length( simd_cross( previous, current ) ), simd_dot( previous, current ) );
		const double delta = move == Move::Shift
								 ? std::abs( double( next.eyeCm.y - shot.eyeCm.y ) ) / camera.marks().travelBoom
								 : angle;
		const auto step = unsigned( r.ticks - oldTick );
		if ( frame == 1 )
			r.first = step;
		if ( !step )
			++r.repeats;
		if ( frame >= 3 ) {
			r.min = std::min( r.min, step );
			r.max = std::max( r.max, step );
			r.stepMin = std::min( r.stepMin, delta * focalPx );
			r.stepMax = std::max( r.stepMax, delta * focalPx );
			r.peak = std::max( r.peak, std::abs( delta - speed * ( time - lastTime ) ) * focalPx );
		}
		oldTick = r.ticks;
		lastTime = time;
		previous = current;
		shot = next;
	}
	r.final = game.yaw;
	std::printf( "%-18s Hz %3d first %u steady %u..%u ticks repeated %u "
				 "step %.3f..%.3f px peak timing residual %.3f px total %llu yaw %.8f\n",
				 label, target, r.first, r.min, r.max, r.repeats, r.stepMin, r.stepMax, r.peak,
				 (unsigned long long)r.ticks, r.final );
	if ( r.ticks != hz || keys.stats().late || keys.stats().outstandingTicks )
		throw std::logic_error( "Lost command or input backlog" );
	return r;
}
} // namespace
int main() {
	const auto fixed = sample( "recording clock", Move::Turn, orra::recording::fps, 0., true );
	const auto exact = sample( "exact live", Move::Turn, 60, 0. );
	const auto hold = sample( "held camera", Move::Hold, 60, .0001 );
	if ( exact.final != fixed.final || exact.peak > .05 || fixed.peak > .05 || hold.peak > .05 )
		return 2;
	bool ok = true;
	for ( int frequency : { 30, 60, 120 } ) {
		const auto turn = sample( "turn +/-100us", Move::Turn, frequency, .0001 );
		const auto slide = sample( "shift +/-100us", Move::Shift, frequency, .0001 );
		const auto drag = sample( "drag +/-100us", Move::Drag, frequency, .0001 );
		ok &= turn.final == fixed.final && turn.peak < .05 && slide.peak < .05 && drag.peak < .05;
	}
	auto config = game::orra::runtime::projectRegistry();
	Controls keys{ Controls::Profile( *config ) };
	Input game;
	keys.start( 0., 0 );
	ok &= keys.presentationFraction() == 1.f;
	uint64_t tick = 0;
	auto advance = [&]( double time ) {
		const auto target = keys.due( time, tick );
		while ( tick < target ) {
			(void)keys.consume( tick, game );
			++tick;
		}
	};
	advance( 1.75 / hz );
	ok &= std::abs( keys.presentationFraction() - .75f ) < 1.e-5f;
	keys.excludeExport( 2. / hz, 3. + 2. / hz );
	ok &= std::abs( keys.presentationFraction() - .75f ) < 1.e-5f;
	advance( 3. + ( keys.ticksPerDraw + 5. ) / hz );
	ok &= keys.stats().outstandingTicks && keys.presentationFraction() == 1.f;
	SceneCamera camera( *config );
	auto point = [&]( float shift, uint64_t index, bool cut, float base = 0.f ) {
		const simd_float3 pivot{ 0, shift, 93 };
		ShotMark mark{ pivot - simd_float3{ camera.marks().travelBoom, 0, 0 }, pivot, camera.marks().travelMm,
					   1.f, camera.marks().travelBoom };
		mark.referenceCm = { 0, base, 0 };
		camera.locate( mark, index, 1.f / hz, cut, 1.f );
		camera.setPresentationAlpha( .25f, 1.f / 60, cut );
		return camera.pose().positionCm.y;
	};
	ok &= point( 10, 1, true ) == 10 && point( 14, 2, false ) == 11 && point( 14, 2, false ) == 11;
	ok &= point( 21, 3, true ) == 21 && point( 42, 5, false ) == 42 && point( 2, 1, false ) == 2;
	// A moving player's render transform is authoritative. A shift of the subject
	// or a change of render origin must not displace it in the viewfinder.
	ok &= point( 102, 2, false, 100 ) == 102 && point( -2398, 3, false, -2400 ) == -2398;
	camera.setPresentationAlpha( 1.f, 0.f, false );
	const auto endpoint = camera.pose().positionCm;
	const auto shot = camera.expose( 1920, 1080, { 0.f, 0.f } );
	ok &= simd_equal( shot.eyeCm, endpoint );
	SceneCamera follow( *config );
	const float distance = follow.marks().travelBoom;
	float peak = 0;
	for ( int f = 0; f < 12; ++f ) {
		const simd_float3 pivot{ 0.f, 1.625f * f, 93.f };
		ShotMark mark{ pivot - simd_float3{ distance, 0, 0 }, pivot, follow.marks().travelMm, 1.f, distance };
		mark.referenceCm = pivot;
		follow.locate( mark, f, 1.f / hz, f == 0, 1.f );
		follow.setPresentationAlpha( ( f % 2 ) ? .012f : .988f, 1.f / hz, f == 0 );
		const auto shot = follow.expose( 1920, 1080, { 0.f, 0.f } );
		const auto p = simd_mul( shot.stable, simd_make_float4( pivot, 1.f ) );
		peak = std::max( peak, std::abs( 960.f * p.x / p.w ) );
	}
	std::printf( "Current subject peak distance from centre %.4f px\n", peak );
	return ok && peak < .05f ? 0 : 1;
}
