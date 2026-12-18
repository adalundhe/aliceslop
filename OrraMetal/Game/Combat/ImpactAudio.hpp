#pragma once
#include "Game/Combat/ContactEvents.hpp"
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/City/VariationEffects.hpp"
#include "Game/Graphs/Generated/ImpactAccent.hpp"
#include "Resources/Generated/ImpactTone.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace orra::combat {
// Values cross the listener snapshot by copy. No resource, graph, entity
// or simulation pointer is needed on the real-time audio thread.
struct ImpactAccent {
	uint16_t offset = 0;
	impact::Medium source : 4 = {}, target : 4 = {};
	uint8_t left = 0, right = 0, brightness = 0, stress = 0;
	int8_t pitch : 4 = 0;
	uint8_t damping : 4 = 0;
	bool operator==( const ImpactAccent& ) const = default;
};
struct ImpactMix {
	static constexpr uint32_t rate = 48000;
	static constexpr size_t capacity = 4 * impact::Batch::capacity;
	uint64_t opening = 0, end = 0;
	// Reader-local sample positions. An overwritten publication must not
	// rebase pending notes on a callback that never received its predecessor.
	uint64_t from = 0, through = 0;
	uint64_t origin() const { return through > UINT16_MAX ? through - UINT16_MAX : 0; }
	std::array<ImpactAccent, capacity> notes{};
	bool operator==( const ImpactMix& ) const = default;
};
static_assert( sizeof( ImpactAccent ) == 8 && unsigned( impact::Medium::Count ) < 16 );

// The arriving shape is the only material classification on an emitted
// feature. The other surface is the actual chart that accepted the event.
constexpr impact::Medium sourceMedium( impact::Object object ) {
	using enum impact::Medium;
	constexpr impact::Medium materials[] = { Skin,	Skin,  Iron, Iron,		Horn,	 Horn, Stone, Glass, Iron,
											 Brood, Water, Mist, Porcelain, Feather, Horn, Horn,  Wood };
	static_assert( std::size( materials ) == size_t( impact::Object::Count ) );
	return object < impact::Object::Count ? materials[size_t( object )] : Count;
}

struct ImpactListener;
enum class AccentFault { Invalid, MissingVariation };
struct HearImpact {
	using Receivers = Components<ImpactListener>;
	using Reply = ImpactAccent;
	using Error = AccentFault;
	struct Services {
		V3 earCm;
		V2 right;
	};
	impact::Event event;
	Reply initial() const { return {}; }
};

struct ImpactListener {
	auto receive( const HearImpact& message, const ImpactAccent& ) const {
		return fx::defer<ImpactAccent, AccentFault, HearImpact::Services>(
			[e = message.event]( const HearImpact::Services& listener ) {
				using R = fx::Result<ImpactAccent, AccentFault>;
				const auto& h = e.hit;
				const auto& r = e.response;
				const auto& t = r.transfer;
				const auto valid = []( float v ) { return v >= 0 && v <= 1; };
				const auto delta = h.contact.pointCm - listener.earCm;
				const float distance = simd_length( delta );
				const float impulse = simd_length( t.impulseNs );
				const bool deflected = ( h.shape.delivery == impact::Delivery::Spell ||
										 h.shape.delivery == impact::Delivery::Projectile ) &&
									   r.outcome.guard == Guard::Turned && !r.outcome.lost &&
									   r.outcome.applied == Effect::None;
				if ( !h.valid() || !( r.effective() || deflected ) ||
					 h.shape.delivery == impact::Delivery::Hex || e.surface >= impact::Medium::Count ||
					 !valid( r.local ) || !valid( r.strain ) || !valid( r.fracture ) ||
					 r.outcome.guard > Guard::Turned ||
					 !( t.energyJ > 0 && std::isfinite( t.energyJ ) && t.normalNs > 0 &&
						std::isfinite( t.normalNs ) && t.slideNs >= 0 && std::isfinite( t.slideNs ) &&
						impulse > 0 && std::isfinite( impulse ) &&
						simd_dot( h.contact.normal, t.impulseNs ) > 0 &&
						simd_dot( h.contact.normal, h.contact.velocityMps ) > 0 && std::isfinite( distance ) &&
						std::abs( simd_length_squared( listener.right ) - 1 ) < .001f ) )
					return R::failure( AccentFault::Invalid );

				// Shared endpoints split work but each carries the full impulse.
				// The audible pair starts at its first committed endpoint.
				const float work = std::min( t.energyJ, 1600.f ) * ( h.share.active() ? 2.f : 1.f );
				const float stress = e.disabled || e.separated || r.outcome.guard == Guard::Broken
										 ? 1.f
										 : std::max( { r.strain, r.fracture, .6f * r.local } );
				const auto mix = graph::ImpactAccent::evaluate(
					{ std::min( work, 1600.f ), std::min( t.normalNs, 320.f ),
					  simd_dot( listener.right, t.impulseNs.xy / impulse ), distance,
					  simd_dot( listener.right, delta.xy ) / std::max( 65.f, distance ), stress,
					  std::min( 1.f, t.slideNs / impulse ) } );
				const auto code = []( float x ) { return uint8_t( 255.f * std::clamp( x, 0.f, 1.f ) + .5f ); };
				const float edge = ( e.turned() || deflected )		   ? .52f + .48f * mix.brightness
								   : r.outcome.guard == Guard::Blocked ? .68f * mix.brightness
																	   : mix.brightness;
				return R::success( { 0, sourceMedium( h.shape.object ), e.surface,
									 code( mix.gain * sqrtf( .5f - .45f * mix.pan ) ),
									 code( mix.gain * sqrtf( .5f + .45f * mix.pan ) ), code( edge ),
									 code( stress ) } );
			} );
	}
};
inline void attachImpactListener( Registry& world, Entity camera ) {
	if ( !world.attach( camera, ImpactListener{} ) )
		throw std::logic_error( "Unbound impact listener" );
}

namespace accent {
namespace tone = resources::ImpactTone;
// Keep the UUID and the oscillator data in the same order even when the
// authored file is reordered. Only compiled constants reach the mixer.
inline constexpr const Resource<tone::Data>* tones[] = {
	&tone::Skin, &tone::Textile, &tone::Hide,  &tone::Feather, &tone::Wood,	 &tone::Stone, &tone::Porcelain,
	&tone::Iron, &tone::Glass,	 &tone::Cable, &tone::Mist,	   &tone::Brood, &tone::Water, &tone::Horn };
static_assert( std::size( tones ) == size_t( impact::Medium::Count ) && [] {
	for ( const auto* resource : tones ) {
		const auto& d = resource->data;
		if ( !( resource->uuid && d.hz > 20 && d.hz < 3800 && d.decay > 0 && d.decay < 1 && d.resonance > 0 &&
				d.resonance <= 1 ) )
			return false;
	}
	return true;
}() );

struct Variant {
	int8_t pitch;
	uint8_t sensitivity;
};
struct Mutation {
	uint8_t damping;
};
// The ring lives for this onset. Its placement survives by key and its
// change in damping is projected from the already committed stress.
using Ring = Instance<tone::Data, uint8_t, Variant, Mutation>;
inline Ring ring( const Resource<tone::Data>* tone, Variation key, uint8_t stress ) {
	constexpr uint64_t pitch = 0x7069746368ULL, loss = 0x6c6f7373ULL;
	Ring result{
		tone, stress, { int8_t( int( key.pick( pitch, 15 ) ) - 7 ), uint8_t( 8 + key.pick( loss, 8 ) ) }, {} };
	result.mutation.damping = uint8_t( ( result.variant.sensitivity * result.state + 127 ) / 255 );
	return result;
}
} // namespace accent

// Only a committed, validated accent may ask the receiver for its placement.
// A chart starts at zero while the placement reserves zero for the whole.
inline auto hearImpact( Entity camera, const impact::Event& e ) {
	const auto listen = camera.send( HearImpact{ e } );
	using Failure = typename decltype( listen )::Error;
	using Services = Context<HearImpact::Services>;
	return listen.flatMap( [owner = e.hit.recipient, part = e.hit.site.part]( ImpactAccent note ) {
		return fx::defer<ImpactAccent, Failure, Services>( [=]( const Services& ctx ) {
			using R = fx::Result<ImpactAccent, Failure>;
			const auto receiver = ctx.world.resolve( owner );
			if ( !receiver || !ctx.world.get<Placement>( receiver ) )
				return R::success( note );
			const auto* resource = accent::tones[size_t( note.target )];
			const auto key = variationFor( receiver, resource->uuid, 1u + part )
								 .run( Context<fx::Unit>{ ctx.world, fx::Unit{} } );
			if ( !key )
				return R::failure( Failure{ AccentFault::MissingVariation } );
			const auto ring = accent::ring( resource, key.value(), note.stress );
			auto result = note;
			result.pitch = ring.variant.pitch;
			result.damping = ring.mutation.damping;
			return R::success( result );
		} );
	} );
}

// Presentation history only. The incoming batch is one integration interval
// older than the outgoing batch. A watermark alone would erase distinct
// delayed lower serials when both streams are active.
class ImpactTrack {
public:
	struct Reader {
		uint64_t start = 0, sample = 0, origin = 0;
	};
	Reader opening() const { return { written, sample, sample }; }
	void observe( const Registry& world, Entity camera, const impact::Events& arrivals,
				  const impact::Events& departures, V3 earCm, float yaw, double seconds,
				  const impact::Event& deflection = {} ) {
		if ( !( seconds > 0 && seconds <= 1 ) )
			return;
		const double earlier = previousResidual, before = residual;
		previousResidual = before;
		const double exact = seconds * ImpactMix::rate + before;
		const auto frames = uint32_t( exact + .5 );
		residual = exact - frames;
		const auto start = sample;
		const auto prior = previous;
		previous = frames;
		sample += frames;
		if ( !arrivals.size() && !departures.size() && !deflection.hit.serial )
			return;
		const HearImpact::Services listener{ earCm, { -sinf( yaw ), cosf( yaw ) } };
		const auto append = [&]( const auto& events, uint64_t origin, uint32_t extent, double low,
								 double highError ) {
			write( world, camera, listener, events, origin, extent, low, highError );
		};
		append( arrivals, start - prior, prior, earlier, before );
		append( departures, start, frames, before, residual );
		if ( deflection.hit.serial )
			append( std::span( &deflection, 1 ), start, frames, before, residual );
	}
	// World contacts settle at the end of this same interval. Append
	// their actual crossing times without advancing the audio cursor.
	void late( const Registry& world, Entity camera, std::span<const impact::Event> events, V3 earCm,
			   float yaw ) {
		if ( !previous || events.empty() )
			return;
		const HearImpact::Services listener{ earCm, { -sinf( yaw ), cosf( yaw ) } };
		write( world, camera, listener, events, sample - previous, previous, previousResidual, residual );
	}
	ImpactMix snapshot( Reader& reader ) const {
		ImpactMix out;
		if ( reader.start > written || reader.sample > sample || reader.origin > reader.sample )
			reader = opening();
		out.opening = reader.start;
		out.end = written - reader.start;
		out.from = reader.sample - reader.origin;
		out.through = sample - reader.origin;
		const auto base = reader.origin + out.origin();
		const auto count = std::min<uint64_t>( out.end, ImpactMix::capacity );
		for ( uint64_t n = out.end - count; n < out.end; ++n ) {
			const auto slot = ( n + reader.start ) % ImpactMix::capacity;
			auto& note = out.notes[n % ImpactMix::capacity];
			note = notes[slot];
			const auto at = when[slot];
			note.offset = at > base ? uint16_t( at - base ) : 0;
		}
		reader.sample = sample;
		return out;
	}

private:
	void write( const Registry& world, Entity camera, const HearImpact::Services& listener, const auto& events,
				uint64_t origin, uint32_t extent, double low, double highError ) {
		for ( const auto& e : events ) {
			const uint64_t id = e.hit.serial;
			// Retain the largest distinct contact identities. Intervening
			// support-only transfers consume serials without emitting notes.
			const auto position = std::lower_bound( heard.begin(), heard.end(), id );
			if ( position == heard.begin() || ( position != heard.end() && *position == id ) )
				continue;
			const auto result = hearImpact( camera, e ).run( Context<HearImpact::Services>{ world, listener } );
			if ( !result )
				continue;
			std::move( heard.begin() + 1, position, heard.begin() );
			*( position - 1 ) = id;
			const auto& note = result.value();
			if ( !note.left && !note.right )
				continue;
			const auto slot = written++ % ImpactMix::capacity;
			notes[slot] = note;
			// Round the crossing once, including fractional samples carried
			// through both ends of this particular integration interval.
			const double at = low + e.hit.contact.fraction * ( extent + highError - low );
			when[slot] = origin + uint32_t( std::clamp( at + .5, 0., double( extent ) ) );
		}
	}
	// A deferred receipt can trail its own interval's outgoing batch,
	// a detached turn and the other arrivals in its incoming batch.
	std::array<uint64_t, 2 * impact::Batch::capacity + 1> heard{};
	uint64_t written = 0, sample = 0;
	uint32_t previous = 0;
	double residual = 0, previousResidual = 0;
	std::array<ImpactAccent, ImpactMix::capacity> notes{};
	std::array<uint64_t, ImpactMix::capacity> when{};
};

// The room mixer supplies the same damped mode used for its reply chime.
template <class Mode> class ImpactVoices {
	struct Voice {
		ImpactAccent note;
		Mode base{}, source{}, target{};
		uint32_t seed = 0;
		uint16_t age = 0;
		float edge = 0, stress = 0, grit = 0, attack = 1;
		float targetHz = 0, targetDecay = 0;

		bool add( float& left, float& right ) noexcept {
			if ( note.offset ) {
				--note.offset;
				return true;
			}
			constexpr float angle = 6.28318530718f / ImpactMix::rate;
			constexpr unsigned extent = ImpactMix::rate / 4;
			const auto& a = accent::tones[size_t( note.source )]->data;
			const auto& b = accent::tones[size_t( note.target )]->data;
			const float excite = age ? 0.f : 1.f;
			const float body = base.Next( ( 86.f + 38.f * stress ) * angle, .99906f, excite );
			const float first = source.Next( a.hz * angle, a.decay, a.resonance * excite );
			const float second = target.Next( targetHz * 1.23f * angle, targetDecay, b.resonance * excite );
			float wave = ( .034f + .028f * stress ) * body + ( .035f + .034f * edge ) * ( first + second );
			// A short, band-limited onset complements the pair of ringing surfaces.
			if ( age < 1280 ) {
				seed ^= seed << 13;
				seed ^= seed >> 17;
				seed ^= seed << 5;
				grit += ( float( seed >> 8 ) * ( 1.f / 8388608 ) - 1 - grit ) * ( .23f + .46f * edge );
				wave += grit * attack * ( .037f + .066f * edge );
				attack *= .9935f;
			}
			wave *= std::min( 1.f, std::min( ( age + 1.f ) / 13.f, ( extent - age ) / 192.f ) ) / 255.f;
			left += wave * note.left;
			right += wave * note.right;
			return ++age < extent;
		}
	};
	uint64_t accepted = 0, played = 0;
	std::array<Voice, ImpactMix::capacity> voices{};
	size_t count = 0;

public:
	bool begin( const ImpactMix& mix, size_t frames ) noexcept {
		const auto origin = mix.origin();
		const auto now = std::max( played, origin );
		// Repeated callbacks spend output samples even during a late window.
		// Only an explicit source hold stops this cursor at its endpoint.
		played = mix.from == mix.through ? std::min( now + frames, mix.through ) : now + frames;
		if ( mix.end > accepted ) {
			if ( mix.end - accepted > mix.capacity )
				accepted = mix.end - mix.capacity;
			while ( accepted < mix.end ) {
				auto note = mix.notes[accepted++ % mix.capacity];
				if ( ( !note.left && !note.right ) || note.source >= impact::Medium::Count ||
					 note.target >= impact::Medium::Count )
					continue;
				const auto due = origin + note.offset;
				note.offset = due > now ? uint16_t( due - now ) : 0;
				size_t slot = count;
				if ( count == voices.size() ) {
					slot = 0;
					for ( size_t i = 1; i < count; ++i )
						if ( voices[i].age > voices[slot].age )
							slot = i;
				} else
					++count;
				auto& voice = voices[slot];
				voice = {};
				voice.note = note;
				const auto& target = accent::tones[size_t( note.target )]->data;
				voice.targetHz = target.hz * ( 1.f + note.pitch / 512.f );
				const float loss = std::min( target.decay, 1.f - target.decay );
				voice.targetDecay = target.decay - loss * ( note.damping / 32.f );
				voice.seed = uint32_t( mix.opening + accepted ) * 2654435761u | 1u;
				voice.edge = note.brightness / 255.f;
				voice.stress = note.stress / 255.f;
			}
		}
		return count != 0;
	}
	void add( float& left, float& right ) noexcept {
		for ( size_t i = 0; i < count; ) {
			if ( voices[i].add( left, right ) )
				++i;
			else
				voices[i] = voices[--count];
		}
	}
};
} // namespace orra::combat
