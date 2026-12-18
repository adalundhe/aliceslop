#include "Game/Combat/Flexure.hpp"
#include "Game/Enemies/ApplauseFlex.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <cstdio>
#include <limits>
#include <type_traits>

using namespace orra;
using namespace orra::combat;
namespace {
static_assert( std::is_trivially_copyable_v<Flexure> && sizeof( Flexure ) <= 96 );
constexpr auto& profile = resources::FlexureProfile::FreeLink;
constexpr auto& p = profile.data;
void check( bool passed, const char* why ) {
	if ( !passed )
		throw std::logic_error( why );
}
void invalid( const auto& call ) {
	try {
		call();
	} catch ( const std::invalid_argument& ) {
		return;
	}
	throw std::logic_error( "Accepted malformed flexure input" );
}
void closeMotion( FlexMotion actual, V3 shift, V3 turn ) {
	check( simd_distance( actual.shiftCm, shift ) < 2.e-5f, "Incorrect translation" );
	check( simd_distance( actual.turnRad, turn ) < 2.e-6f, "Incorrect rotation" );
}

// At rest, the response to an isolated impulse is deltaV * t * exp(-rate*t).
// Check both signs and the right-hand rule, a central load and doubled mass.
void isolated() {
	const V3 pivot{ 15200.f, -650.f, 83.f };
	const float t = 1.f / p.ratePerSec;
	const float peak = t * std::exp( -1.f );
	const float radiusM = p.gyrationCm * .01f;
	for ( float mass : { 20.f, 40.f } )
		for ( float impulse : { -20.f, 20.f } )
			for ( float x : { -20.f, 0.f, 20.f } ) {
				Flexure link( profile.uuid );
				const FlexLoad load{ 2, { 0, impulse, 0 }, pivot + V3{ x, 0, 0 }, pivot, mass };
				check( link.apply( load ) && link.active(), "Load did not wake support" );
				closeMotion( link.motion(), {}, {} );
				const auto before = link.digest();
				link.advance( 0 );
				check( !link.apply( load ) && before == link.digest(), "Repeated receipt changed state" );
				auto split = link;
				link.advance( t );
				split.advance( t * .25f );
				split.advance( t * .75f );
				const V3 shift{ 0, 100.f * impulse / mass * peak, 0 };
				const V3 turn{ 0, 0, .01f * x * impulse / ( mass * radiusM * radiusM ) * peak };
				closeMotion( link.motion(), shift, turn );
				closeMotion( split.motion(), shift, turn );
				check( link.active(), "Slept at peak excursion" );
			}
}

void evolvingPivot() {
	Flexure link;
	const V3 first{ 300, -25, 70 };
	const V3 j{ 0, 0, 10 };
	constexpr float early = .04f, late = .025f;
	link.apply( { 4, j, first, first, 10.f } );
	link.advance( early );
	const auto before = link.motion();
	const V3 pivot = first + V3{ 35, 8, 0 } + before.shiftCm;
	const V3 point = pivot + V3{ 0, 15, 0 };
	check( link.apply( { 5, -j, point, pivot, 10.f } ), "Rejected second load" );
	closeMotion( link.motion(), before.shiftCm, before.turnRad );
	const auto stamp = link.digest();
	check( !link.apply( { 4, j, point, first, 10.f } ) && stamp == link.digest(), "Replayed stale load" );
	link.advance( late );
	const auto at = []( float t ) { return t * std::exp( -p.ratePerSec * t ); };
	const float radiusM = .01f * p.gyrationCm;
	closeMotion( link.motion(), V3{ 0, 0, 100.f * ( at( early + late ) - at( late ) ) },
				 V3{ -.15f / ( radiusM * radiusM ) * at( late ), 0, 0 } );
}

// Two different contacts in one local interval. The later arrest sees
// the measured free approach. That sample predates the first transfer.
void orderedLoads( bool warm ) {
	applause::PalmSupport base;
	if ( warm ) {
		base.advance( SimulationTick, 0.f );
		base.receive( { 1, .25f, 0, false, { 0, 1, 0 } }, 0.f );
	}
	base.advance( SimulationTick, 0.f );
	const applause::PalmImpact early{ 2, .5f, 0, false, { 1, 0, 0 }, { 0, 36, 0 } };
	const applause::PalmImpact stop{ 3, 9.f / 16.f, 0, false, { 0, -1, 0 }, {}, {}, {}, { 0, 8, 0 } };
	auto earlyOnly = base, stopOnly = base, both = base;
	earlyOnly.receive( early, 0.f );
	stopOnly.receive( stop, 0.f );
	both.receive( early, 0.f );
	both.receive( stop, 0.f );
	// Small loads stay below the profile caps. The first transfer's
	// linear and angular contributions survive the second handoff.
	for ( const auto arm : { V3{}, V3{ 0, 36, 0 } } ) {
		const auto expected = earlyOnly.velocityAt( arm ) - base.velocityAt( arm );
		const auto retained = both.velocityAt( arm ) - stopOnly.velocityAt( arm );
		check( expected.x > 0.f && simd_distance( expected, retained ) < 1.e-4f,
			   "Later arrest erased earlier transfer" );
	}
	const auto stamp = both.digest();
	both.receive( stop, 0.f );
	check( stamp == both.digest(), "Arrest replay changed support" );
}

void boundsAndSleep() {
	Flexure link, replay( profile.uuid );
	Flexure untouched;
	const V3 j{ 1.e20f, -2.e20f, 3.e20f };
	const V3 point{ 0, 120, -100 };
	const float step = 1.f / 120.f;
	for ( uint64_t serial = 1; serial <= 360; ++serial ) {
		const FlexLoad load{ serial, j, point, {}, 1.f };
		for ( auto* state : { &link, &replay } ) {
			const auto prior = state->motion();
			check( state->apply( load ), "Ignored new load" );
			closeMotion( state->motion(), prior.shiftCm, prior.turnRad );
			state->advance( step );
			const auto q = state->motion();
			check( simd_length( q.shiftCm ) <= p.travelCm && simd_length( q.turnRad ) <= p.angleRad,
				   "Unbounded response" );
		}
		check( link.digest() == replay.digest(), "Divergent local response" );
	}
	check( simd_dot( link.motion().shiftCm, j ) > 0.f && simd_length( link.motion().turnRad ) > .001f,
		   "Large signed load vanished" );
	replay.advance( std::numeric_limits<float>::max() );
	for ( unsigned i = 0; link.active() && i < 480; ++i )
		link.advance( step );
	check( !link.active() && !replay.active() && replay.digest() == link.digest(), "Unsettled support" );
	check( !link.apply( { 360, j, point, {}, 1.f } ), "Sleep forgot receipt" );
	closeMotion( link.motion(), {}, {} );
	check( !untouched.active() && untouched.digest() == 0, "Unrelated support changed" );
	check( link.apply( { 361, j, point, {}, 1.f } ) && link.active(), "No wake after rest" );
}

void rejection() {
	Flexure link;
	const float nan = std::numeric_limits<float>::quiet_NaN();
	const auto infinity = std::numeric_limits<float>::infinity();
	invalid( [] { (void)Flexure( Uuid{} ); } );
	invalid( [&] { link.apply( { 1, { nan, 0, 0 }, {}, {}, 1.f } ); } );
	invalid( [&] { link.apply( { 1, {}, { 0, infinity, 0 }, {}, 1.f } ); } );
	invalid( [&] { link.apply( { 1, {}, {}, { 0, 0, nan }, 1.f } ); } );
	invalid( [&] { link.apply( { 1, {}, {}, {}, 0.f } ); } );
	invalid( [&] { link.advance( -1.f ); } );
	invalid( [&] { link.advance( infinity ); } );
	check( link.digest() == 0, "Failure consumed a receipt" );
	check( !link.apply( { 1, {}, {}, {}, 1.f } ) && !link.active(), "Zero load woke support" );
	check( !link.apply( { 1, { 1, 0, 0 }, {}, {}, 1.f } ), "Reused zero-load serial" );
}
} // namespace

int main() {
	isolated();
	evolvingPivot();
	orderedLoads( false );
	orderedLoads( true );
	boundsAndSleep();
	rejection();
	std::puts( "Flexure passed isolated, moving pivot, split interval, bounded replay, sleep and rejection" );
}
