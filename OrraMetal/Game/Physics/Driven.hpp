#pragma once
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Physics/PassageObserver.hpp"
#include "Resources/Generated/ContactPattern.hpp"
#include <cstdint>
#include <stdexcept>

namespace orra::physics {
namespace patterns = resources::ContactPattern;
using ContactPattern = Resource<patterns::Data>;

// Profile selection is a residency decision. A motion may use a custom
// surface sampler or the collision bounds supplied at the end of its pose.
enum class Sampler : unsigned { Receiver, Bound, PairedPalm, Waterplane };
constexpr const ContactPattern& contactPattern( int motion ) {
	for ( const auto& p : patterns::all )
		if ( p.data.motionKey >= 0 && p.data.motionKey == motion )
			return p;
	return patterns::Transport;
}
constexpr Sampler sampler( const ContactPattern& p ) {
	return Sampler( p.data.sampler );
}
static_assert( []() {
	for ( const auto& profile : resources::PassageProfile::all ) {
		const auto* p = patterns::find( profile.data.contactPattern );
		if ( !profile.uuid || !p || passage::profile( p->uuid ) != &profile || sampler( *p ) == Sampler::Bound )
			return false;
	}
	for ( const auto& record : patterns::all ) {
		const auto& d = record.data;
		if ( !record.uuid || d.sampler > unsigned( Sampler::Waterplane ) )
			return false;
		if ( sampler( record ) != Sampler::Bound && !passage::profile( record.uuid ) )
			return false;
		if ( sampler( record ) == Sampler::Receiver && !( d.nearRadiusCm > 0 && d.farRadiusCm > 0 ) )
			return false;
		if ( sampler( record ) == Sampler::Waterplane &&
			 !( d.halfSpanCm > 0 && d.endBeamCm > 0 && d.beamCm > 0 && d.displacementRadiusCm > 0 ) )
			return false;
		for ( const auto& other : patterns::all )
			if ( &record != &other && record.data.motionKey == other.data.motionKey )
				return false;
	}
	return true;
}() );

// Only the owner allocates addresses. Never derive a site's history
// from a draw index, a table offset or the order of contact messages.
struct DriverAddress {
	uint64_t root;
	uint32_t instance;
	bool observePassage = false;
};
struct Driven;
enum class DriveFault : uint8_t { Owner, Pattern, Station, Invalid };
template <class Frame> struct ObservePose {
	using Receivers = Components<Driven>;
	using Services = Frame;
	using Reply = typename Frame::Reply;
	using Error = DriveFault;
	uint32_t instance;
	Reply initial() const { return {}; }
};
struct Driven {
	Instance<patterns::Data, DriverAddress> shape;
	template <class Frame>
	auto receive( const ObservePose<Frame>& request, const typename Frame::Reply& ) const {
		using Output = typename Frame::Reply;
		return fx::defer<Output, DriveFault, Frame>(
			[source = shape, expected = request.instance]( const Frame& snapshot ) {
				using Outcome = fx::Result<Output, DriveFault>;
				if ( !expected || source.state.instance != expected )
					return Outcome::failure( DriveFault::Owner );
				if ( !source.base || !source.state.root )
					return Outcome::failure( DriveFault::Pattern );
				return snapshot.measure( *source.base, source.state );
			} );
	}
};
class DriveBindings {
	uint64_t sequence = 0;

public:
	void attach( Registry& world, Entity e, uint32_t instance, const ContactPattern& pattern ) {
		if ( !instance || !e || world.resolve( instance ) != e || sequence == ( ( 1ull << 44 ) - 1 ) )
			throw std::logic_error( "Invalid pose owner" );
		const uint64_t group = sampler( pattern ) == Sampler::Receiver ? 2 : 3;
		const auto root = ( group << 60 ) | ( ( sequence + 1 ) << 16 );
		const auto* profile = passage::profile( pattern.uuid );
		const bool watch = profile && profile->data.water;
		if ( world.get<PassageObserver>( e ) ||
			 !world.attach( e, Driven{ { &pattern, { root, instance, watch } } } ) )
			throw std::logic_error( "Duplicate pose owner" );
		if ( watch && !world.attach( e, PassageObserver{ { profile, { root, instance } } } ) ) {
			world.remove<Driven>( e );
			throw std::logic_error( "Unbound passage observer" );
		}
		++sequence;
	}
};
} // namespace orra::physics
