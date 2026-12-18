#pragma once
#include "Game/Lighting/FilterArrival.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace orra::ambience {
// A camera-local mechanical sound, independent of the rain room and
// surface splashes. No weather rate, stochastic re-trigger or screen test.
struct FilterNote {
	uint16_t offset = 0, hz = 0;
	uint8_t impulse = 0, drive = 0, radius = 0;
	int8_t side = 0;
	bool operator==( const FilterNote& ) const = default;
};
struct FilterMix {
	static constexpr unsigned capacity = 16;
	uint64_t end = 0;
	std::array<FilterNote, capacity> notes{};
	bool operator==( const FilterMix& ) const = default;
};
static_assert( sizeof( FilterNote ) == 8 && sizeof( FilterMix ) == 136 );

// Thin clamped circular plate. An authored 1.2 mm borosilicate substrate,
// specified independently of the image. Diameter and support follow the actual
// filter. The mount absorbs the remainder of the normal impulse.
inline float plateHz( float outerMm ) {
	const float radius = outerMm * .001f;
	constexpr float youngPa = 64.e9f, densityKgM3 = 2230.f, nu = .2f, thicknessM = .0012f;
	constexpr float rigidity = youngPa * thicknessM * thicknessM / ( 12.f * ( 1.f - nu * nu ) * densityKgM3 );
	return 10.215f * std::sqrt( rigidity ) / ( 2.f * std::numbers::pi_v<float> * radius * radius );
}
inline FilterNote projectArrival( const wet_lens::Arrival& a, float outerMm, float densityKgM3 ) {
	if ( !( outerMm > 0 && densityKgM3 > 0 && a.normalMps > 0 && a.volumeMm3 > 0 && a.diameterMm > 0 &&
			a.radial >= 0 && a.radial <= 1.00001f && std::abs( a.across ) <= 1.00001f ) )
		return {};
	// mm^3 to kg times m/s, expressed in micro-newton seconds.
	const float impulse = .001f * densityKgM3 * a.volumeMm3 * a.normalMps;
	const float hz = plateHz( outerMm );
	const float rise = .13f * .001f * a.diameterMm / a.normalMps;
	if ( !( hz >= 80.f && hz < 18000.f && std::isfinite( impulse ) && std::isfinite( rise ) ) )
		return {};
	const auto scale = []( float t ) { return uint8_t( .5f + 255.f * std::clamp( t, 0.f, 1.f ) ); };
	// Bounded recording gain. The short contact drives high modes more
	// efficiently. Water moving tangentially never excites a tap.
	return { 0,
			 uint16_t( hz + .5f ),
			 scale( impulse / ( impulse + 4.f ) ),
			 scale( 48000.f * rise / 32.f ),
			 scale( a.radial ),
			 int8_t( std::lround( std::clamp( a.across, -1.f, 1.f ) * 127.f ) ) };
}
class FilterTrack {
	uint64_t written = 0, excess = 0;
	struct Event {
		uint64_t at = 0;
		FilterNote note{};
	};
	std::array<Event, FilterMix::capacity> history{};

public:
	uint64_t opening() const { return written; }
	uint64_t losses() const { return excess; }
	void commit( const wet_lens::Arrivals& batch, float outer, float density, uint64_t from,
				 uint64_t through ) {
		excess += batch.excess;
		if ( through <= from )
			return;
		for ( unsigned i = 0; i < batch.used; ++i ) {
			const auto& a = batch.events[i];
			if ( !( a.fraction >= 0.f && a.fraction <= 1.f ) )
				continue;
			auto note = projectArrival( a, outer, density );
			if ( !note.impulse )
				continue;
			const auto offset = uint64_t( double( a.fraction ) * double( through - from ) + .5 );
			history[written++ % history.size()] = { from + offset, note };
		}
	}
	// Absolute simulation samples are rebased exactly once per reader.
	// Carry recent notes across redraws so a missed callback cannot erase
	// a contact. A take started in drizzle cannot hear pre-roll strikes.
	FilterMix snapshot( uint64_t opening, uint64_t firstSample, uint64_t localBase ) const {
		FilterMix m;
		if ( opening >= written )
			return m;
		m.end = written - opening;
		const auto first = m.end - std::min<uint64_t>( m.end, history.size() );
		for ( uint64_t n = first; n < m.end; ++n ) {
			const auto& e = history[( n + opening ) % history.size()];
			if ( e.at < firstSample + localBase || e.at - firstSample - localBase > UINT16_MAX )
				continue;
			auto& note = m.notes[n % history.size()];
			note = e.note;
			note.offset = uint16_t( e.at - firstSample - localBase );
		}
		return m;
	}
};

struct ContactForce {
	// Integrate the density t*exp(-t/peak)/peak^2 over each audio sample.
	// The recurrence advances the remaining share, independent of callback length.
	double remaining = 1, tail = 0, ratio = 0;
	void start( uint8_t duration ) noexcept {
		const double peak = std::max( .125, double( duration ) * 32. / 255. * ( 0.23 / .13 ) );
		const double dt = 1. / peak;
		ratio = std::exp( -dt );
		remaining = 1.;
		tail = dt;
	}
	float next( uint16_t age ) noexcept {
		(void)age;
		const double now = remaining;
		remaining = ratio * ( remaining + tail );
		tail *= ratio;
		return float( now - remaining );
	}
};

// A bounded linear resonator bank. Diffuse room reflections do not pass
// through the camera mount, and a dry callback adds no energy or noise.
template <class Mode> class FilterVoices {
	struct Band {
		Mode ring{};
		float step = 0, decay = 0, gain = 0;
		float next( float weight ) noexcept { return ring.Next( step, decay, weight * gain ); }
	};
	struct Voice {
		std::array<Band, 3> bands{};
		ContactForce force{};
		float pan = 0;
		uint16_t delay = 0, age = 0;
		void start( FilterNote note ) noexcept {
			*this = {};
			delay = note.offset;
			force.start( note.drive );
			pan = .45f * float( note.side ) / 127.f;
			const float r = note.radius / 255.f;
			const float edge = 1.f - r * r;
			// Contact microphone trim, in mixer units. This does not
			// change the normal impulse, force rise or spatial nodes.
			constexpr float trim = 0.192f;
			const float power = trim * ( note.impulse / 255.f );
			constexpr float modes[] = { 1.f, 21.26f / 10.215f, 34.88f / 10.215f };
			constexpr float losses[] = { 0.958f, 0.938f, 0.92f };
			// Compact clamped-mode approximations. The off-axis modes
			// vanish at the centre. The outer ring closes on its seat.
			const float shape[] = { edge * edge, 2.41f * r * edge * edge, 3.7f * r * r * edge * edge };
			for ( unsigned i = 0; i < bands.size(); ++i ) {
				float hz = modes[i] * note.hz;
				if ( hz >= 21000.f )
					continue;
				auto& b = bands[i];
				b.step = 2.f * std::sin( std::numbers::pi_v<float> * hz / 48000.f );
				b.decay = losses[i];
				b.gain = power * shape[i];
			}
		}
		bool render( float& l, float& r ) noexcept {
			if ( delay ) {
				--delay;
				return true;
			}
			float v = 0;
			const float weight = force.next( age );
			for ( auto& b : bands )
				v += b.next( weight );
			l += v * ( 1.f - pan );
			r += v * ( 1.f + pan );
			return ++age < 1152;
		}
	};
	std::array<Voice, FilterMix::capacity> voices{};
	unsigned count = 0;
	uint64_t next = 0, played = 0;

public:
	bool begin( const FilterMix& m, uint64_t base, uint64_t from, uint64_t through, size_t samples ) noexcept {
		const auto now = std::max( played, base );
		played = from == through ? std::min( now + samples, through ) : now + samples;
		if ( m.end > next && m.end - next > FilterMix::capacity )
			next = m.end - FilterMix::capacity;
		while ( next < m.end ) {
			auto n = m.notes[next++ % FilterMix::capacity];
			if ( !n.impulse || !n.hz )
				continue;
			const auto due = base + n.offset;
			n.offset = uint16_t( due > now ? due - now : 0 );
			auto slot = count;
			if ( count == voices.size() ) {
				slot = 0;
				for ( unsigned i = 1; i < count; ++i )
					if ( voices[i].age > voices[slot].age )
						slot = i;
			} else
				++count;
			voices[slot].start( n );
		}
		return count > 0;
	}
	void add( float& l, float& r ) noexcept {
		for ( unsigned i = 0; i < count; ) {
			if ( voices[i].render( l, r ) )
				++i;
			else
				voices[i] = voices[--count];
		}
	}
};
} // namespace orra::ambience
