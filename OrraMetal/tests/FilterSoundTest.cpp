#include "Lighting/FrontGlass.hpp"
#include "Game/Audio/Sound.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <type_traits>
#include <vector>
using namespace orra;
namespace {
using namespace orra::ambience;
using namespace orra::wet_lens;
using Taps = FilterVoices<Mode>;
static_assert( std::is_trivially_copyable_v<FilterMix> );
static_assert( sizeof( SoundDSP ) < 40000 );

constexpr Arrival normal{ .67f, 4.8f, 1.5f, 1.7671459f, .44f, .5f };
constexpr unsigned frame = 400;
constexpr float span = 43.f;
auto tap( Arrival drop, uint64_t now = 0 ) {
	FilterTrack track;
	Arrivals first;
	first.submit( drop );
	track.commit( first, span, density, now, now + frame );
	return track;
}
struct Wave {
	std::array<float, 3200> l{}, r{};
	double power( unsigned start = 0 ) const {
		double sum = 0;
		for ( unsigned i = start; i < l.size(); ++i )
			sum += l[i] * l[i] + r[i] * r[i];
		return sum;
	}
	unsigned start() const {
		unsigned i = 0;
		while ( i < l.size() && l[i] == 0.f && r[i] == 0.f )
			++i;
		return i;
	}
};
Wave speak( FilterMix mix, int block = 800, uint64_t base = 0, uint64_t from = 0, uint64_t through = 400 ) {
	Wave w;
	Taps source;
	for ( size_t n = 0; n < w.l.size(); ) {
		const size_t k = std::min( size_t( block ), w.l.size() - n );
		if ( source.begin( mix, base, from, through, k ) )
			for ( size_t i = n; i < n + k; ++i )
				source.add( w.l[i], w.r[i] );
		n += k;
	}
	return w;
}
void measured() {
	const auto tone = plateHz( span );
	assert( tone > 1500 && tone < 1800 && std::abs( plateHz( 2 * span ) * 4 - tone ) < .01 );
	auto track = tap( normal );
	assert( track.opening() == 1 && !track.losses() );
	auto m = track.snapshot( 0, 0, 0 );
	unsigned k = unsigned( normal.fraction * frame + .5f );
	auto a = speak( m, 800 );
	assert( a.start() == k && a.power() > .0001 && a.power( k + 1152 ) == 0 );
	for ( auto block : { 1, 31, 64, 73, 127, 512, 800, 1024, 3200 } ) {
		auto b = speak( m, block );
		assert( a.l == b.l && a.r == b.r );
	}
	assert( a.r[k] > a.l[k] && a.l[k] > 0.f );
	Arrival other = normal;
	other.across = -other.across;
	auto b = speak( tap( other ).snapshot( 0, 0, 0 ) );
	assert( a.l == b.r && a.r == b.l );
	for ( float time : { 0.f, .00001f, .0075f, .287f, .95f, .999f, 1.f } ) {
		other.fraction = time;
		auto c = speak( tap( other ).snapshot( 0, 0, 0 ), 59 );
		assert( c.start() == unsigned( time * frame + .5f ) );
	}
	other = normal;
	other.volumeMm3 *= .1f;
	assert( speak( tap( other ).snapshot( 0, 0, 0 ) ).power() < a.power() * .25 );
	other = normal;
	other.normalMps = 0;
	assert( !tap( other ).opening() );
	other.normalMps = -1;
	assert( !tap( other ).opening() );
	other = normal;
	other.radial = 1.f;
	assert( speak( tap( other ).snapshot( 0, 0, 0 ) ).power() == 0 );
	other = normal;
	other.normalMps = NAN;
	assert( !tap( other ).opening() );
	// A new reader skips pre-roll even while the older reader's note
	// is still sounding. A delayed publication retains the sample clock.
	auto advanced = tap( normal, 91877 );
	assert( !advanced.snapshot( advanced.opening(), 92277, 0 ).end );
	auto delayed = advanced.snapshot( 0, 0, 91700 );
	assert( speak( delayed, 67, 91700, 91877, 92277 ).start() == k + 177 );
	assert( speak( advanced.snapshot( 0, 0, 92277 ) ).power() == 0 );
	assert( speak( advanced.snapshot( 0, 91877, 0 ) ).l == a.l );
	const auto cut = advanced.opening();
	Arrivals next;
	next.submit( normal );
	advanced.commit( next, span, density, 92277, 92677 );
	assert( speak( advanced.snapshot( cut, 92277, 0 ) ).l == a.l );
	assert( speak( advanced.snapshot( 0, 91877, 0 ) ).power() > a.power() );
	// Full DSP control. The glass is local and does not feed the
	// 54/71 ms returns of the room. Noise and room phases stay paired.
	SoundDSP quiet, wet;
	SoundMix off{};
	off.live = true;
	off.impacts.through = 400;
	auto on = off;
	on.filter = m;
	std::array<float, 6000> ql{}, qr{}, wl{}, wr{};
	quiet.Render( off, ql.data(), qr.data(), ql.size() );
	wet.Render( on, wl.data(), wr.data(), wl.size() );
	for ( unsigned i = 0; i < ql.size(); ++i ) {
		assert( std::isfinite( wl[i] ) && std::isfinite( wr[i] ) );
		if ( i < k || i >= k + 1152 )
			assert( ql[i] == wl[i] && qr[i] == wr[i] );
	}
	assert( ql[k] != wl[k] && qr[k] != wr[k] );
	std::printf( "Filter %.3f Hz tap at %u, energy %.9f, listener %zu B, DSP %zu B\n", tone, k, a.power(),
				 sizeof( SoundMix ), sizeof( SoundDSP ) );
}

void publication() {
	// A scripted opening still publishes the initial, held instant.
	// A recorded-input opening publishes exactly the first two steps.
	// Both share the same sample coordinate once motion starts.
	const auto one = [&]( unsigned opening, unsigned block ) {
		Taps source;
		FilterTrack events;
		unsigned printed = 0, admitted = 0;
		std::vector<float> output;
		const auto publish = [&]( unsigned from, unsigned through ) {
			auto mix = events.snapshot( 0, 0, 0 );
			for ( unsigned i = 0; i < 800; ) {
				const unsigned frames = std::min( block, 800 - i );
				const bool sounding = source.begin( mix, 0, from, through, frames );
				for ( unsigned j = 0; j < frames; ++j ) {
					float l = 0, r = 0;
					if ( sounding )
						source.add( l, r );
					output.push_back( l + r );
				}
				i += frames;
			}
		};
		for ( unsigned k = 0; k < opening; ++k )
			publish( 0, 0 );
		for ( unsigned n = 0; n < 6; ++n ) {
			for ( unsigned i = 0; i < 2; ++i ) {
				Arrivals batch;
				if ( n == 2 && i == 1 )
					batch.submit( normal );
				events.commit( batch, span, density, admitted, admitted + 400 );
				admitted += 400;
			}
			publish( printed, admitted );
			printed = admitted;
		}
		const auto at = 800 * opening + 2000 + unsigned( normal.fraction * 400 + .5f );
		for ( unsigned i = 0; i < at; ++i )
			assert( output[i] == 0 );
		assert( output[at] != 0 && events.opening() == 1 );
		for ( unsigned i = at + 1152; i < output.size(); ++i )
			assert( output[i] == 0 );
		return std::vector<float>( output.begin() + 800 * opening, output.end() );
	};
	const auto dry = one( 0, 800 );
	for ( auto rate : { 1, 47, 200, 440, 800 } )
		for ( auto count : { 0, 1, 3 } )
			assert( one( count, rate ) == dry );
}
void ledger() {
	Registry world;
	auto eye = world.create();
	attach( world, eye, { 749, 8, 23 } );
	physics::field::Column column;
	constexpr V3 gravity{ 0, 0, -9.80665f };
	column.condition( { { -4, 0, 0 }, gravity, 1, 0, 0, 12, .87f } );
	auto plate = mount( {}, V3{ 1, 0, 0 }, read( world, eye ).dimensions() );
	FilterTrack track;
	uint64_t tick = 0;
	auto advance = [&]( bool covered, bool blocked ) {
		expose( world, eye, column, gravity, plate, 1.f / 120.f, !tick, covered,
				[&]( V3, V3 ) { return blocked; } );
		const auto& f = read( world, eye );
		track.commit( f.film().contacts, f.dimensions().outerMm, density, tick * 400, ( tick + 1 ) * 400 );
		++tick;
	};
	for ( int i = 0; i < 240; ++i )
		advance( true, false );
	for ( int i = 0; i < 240; ++i )
		advance( false, true );
	assert( !track.opening() && !read( world, eye ).film().sum.impacts );
	for ( int i = 0; i < 7200; ++i )
		advance( false, false );
	const auto count = track.opening();
	const auto& total = read( world, eye ).film().sum;
	assert( !track.losses() && count >= 12 && count <= 36 && count == total.impacts && total.departures );
	std::printf( "Cover 60 s %llu arrivals %llu taps %llu merges %llu departed\n", total.impacts, count,
				 total.merges, total.departures );
	for ( int i = 0; i < 240; ++i )
		advance( true, false );
	assert( track.opening() == count );
	clear( world, eye );
	for ( int i = 0; i < 240; ++i )
		advance( false, true );
	assert( track.opening() == count && read( world, eye ).film().count == 0 );
	Arrivals tooMany;
	for ( unsigned i = 0; i < 20; ++i )
		tooMany.submit( normal );
	assert( tooMany.excess == 4 );
	track.commit( tooMany, span, density, tick * 400, ( tick + 1 ) * 400 );
	assert( track.losses() == 4 && track.opening() == count + 16 );
}
} // namespace
void pressureProfile() {
	float worst = 0, peak = -1;
	int leaks = 0;
	for ( int d = 0; d < 256; ++d ) {
		orra::ambience::ContactForce pulse;
		pulse.start( uint8_t( d ) );
		double integral = 0;
		float maxWeight = 0;
		for ( unsigned i = 0; i < 1152; ++i ) {
			const auto sample = pulse.next( i );
			assert( std::isfinite( sample ) && sample >= 0 );
			integral += sample;
			maxWeight = std::max( maxWeight, sample );
		}
		worst = std::max( worst, float( std::abs( 1 - integral ) ) );
		assert( integral > 0.99 && integral <= 1.00001 );
		if ( integral < .99999 )
			++leaks;
		if ( d && maxWeight > peak + .0001f )
			std::printf( "bin gain reversal %d\n", d );
		peak = maxWeight;
	}
	assert( worst < 1.e-6 && !leaks );
	std::printf( "256 pulses worst missing integral %.9g, over 1e-5 in %d bins\n", worst, leaks );
}
int main() {
	pressureProfile();
	measured();
	publication();
	ledger();
}
