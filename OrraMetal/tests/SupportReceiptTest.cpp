// A projected sound can fade, repeat or be omitted. Only a resolved
// outcome changes the support interval. Compare a loaded ankle after
// an attempted return and through the following step on a level floor.
#include "Game/Enemies/Cast.hpp"
#include "Game/City/City.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Combat/Combat.hpp"
#include "tests/ReturnReceipt.inl"
#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace {
using namespace orra;
enum class Trial { Silent, Noise, Fresh, WithSound, Wrong, Stale, Interrupted };
struct TrialTrace {
	std::array<V3, 120> foot{};
	float difference( const TrialTrace& other ) const {
		float max = 0;
		for ( unsigned i = 0; i < foot.size(); ++i )
			max = std::max( max, simd_distance( foot[i], other.foot[i] ) );
		return max;
	}
};
TrialTrace sample( const City& city, const Cast& cast, Trial mode, bool high ) {
	using enum Trial;
	constexpr int answer = 40;
	constexpr int tap = answer - combat::plan( combat::Command::Return ).open;
	constexpr uint64_t receipt = ( uint64_t( 1 ) << 33 ) + 7;
	Perception base{};
	base.target = base.challenger = 37;
	base.arrival = 1.f;
	base.markCm = { 220, -89, 180 };
	base.warning = .82f;
	base.breadth = .74f;
	base.crossing = -1.f;
	base.interest = .91f;
	base.overhead = high ? .5f : 0.f;
	Rig r;
	TrialTrace record;
	for ( int t = 1; t <= int( record.foot.size() ); ++t ) {
		auto q = base;
		if ( mode == Interrupted && t == answer - 2 ) {
			// Lost sight before the live interval.
			q.challenger = 0;
			q.arrival = 0.f;
		}
		if ( mode == Stale && t == answer - 3 )
			confirmReturn( q, q.target, receipt );
		if ( t == answer && mode != Silent && mode != Noise )
			confirmReturn( q, mode == Wrong ? 42 : q.target, receipt );
		if ( ( mode == Noise || mode == WithSound ) && t >= answer )
			q.serial = t == answer ? 0x47 : 0;
		r.stepTick( {}, false, city, cast, false, false, q, t == tap );
		if ( t == answer &&
			 bool( r.parryTarget() ) != ( mode != Fresh && mode != WithSound && mode != Interrupted ) )
			throw std::logic_error( "Unexpected receipt credit" );
		const auto p = simd_mul( r.bones[14], V4{ -.8f, 8.8f, 10, 1 } ).xyz;
		const float c = std::cos( r.yaw ), s = std::sin( r.yaw );
		const auto value = r.position + V3{ c * p.x - s * p.y, s * p.x + c * p.y, p.z };
		if ( !std::isfinite( simd_length_squared( value ) ) )
			throw std::logic_error( "Invalid foot" );
		record.foot[t - 1] = value;
	}
	return record;
}
// A held warning pays for one step. Once it settles, loss of
// warning, another caller and a station cut each rearm the solver.
void rearm( const City& city, const Cast& cast ) {
	Rig r;
	Perception q{};
	q.target = q.challenger = 37;
	q.arrival = 1.f;
	q.markCm = { 220, -89, 180 };
	q.warning = .82f;
	q.breadth = .74f;
	q.crossing = -1.f;
	q.interest = .91f;
	auto ankle = [&]() { return simd_mul( r.bones[14], V4{ -.8f, 8.8f, 10, 1 } ).xyz; };
	auto step = [&]( const Perception& v ) { r.stepTick( {}, false, city, cast, false, false, v ); };
	for ( int t = 0; t < 32; ++t )
		step( {} );
	auto base = ankle();
	for ( int round = 0; round < 4; ++round ) {
		if ( round == 1 )
			step( {} );
		if ( round == 2 )
			q.challenger = q.target = 43;
		if ( round == 3 ) {
			r.position.x += 6;
			step( q );
		}
		for ( int t = 0; t < 62; ++t )
			step( q );
		if ( simd_distance( base.xy, ankle().xy ) < 15.f )
			throw std::logic_error( "A newly visible caller failed to wake support" );
		for ( int t = 62; t < 232; ++t )
			step( q );
		if ( simd_distance( base.xy, ankle().xy ) > .5f )
			throw std::logic_error( "A held warning replayed the settled step" );
	}
}
} // namespace
int main() {
	using enum Trial;
	orra::City city;
	city.stream( {} );
	const orra::Cast cast;
	rearm( city, cast );
	for ( bool high : { false, true } ) {
		const auto silent = sample( city, cast, Silent, high );
		const auto fresh = sample( city, cast, Fresh, high );
		const float release = silent.difference( fresh );
		const float noise = silent.difference( sample( city, cast, Noise, high ) );
		const float omitted = fresh.difference( sample( city, cast, WithSound, high ) );
		const float wrong = silent.difference( sample( city, cast, Wrong, high ) );
		const float stale = silent.difference( sample( city, cast, Stale, high ) );
		const float interrupted = silent.difference( sample( city, cast, Interrupted, high ) );
		std::printf( "high=%d release %.3f cm sound %.3f omitted %.3f wrong %.3f stale %.3f interrupted %.3f\n",
					 high, release, noise, omitted, wrong, stale, interrupted );
		if ( release < 10.f || std::max( { noise, omitted, wrong, stale, interrupted } ) > .3f )
			throw std::logic_error( "A projected cue changed the supporting print" );
	}
}
