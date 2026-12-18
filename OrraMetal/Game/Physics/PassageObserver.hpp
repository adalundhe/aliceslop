#pragma once
#include "Game/Physics/Passage.hpp"
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Resources/Generated/PassageProfile.hpp"
#include <span>

namespace orra::physics {
struct PassageObserver;
namespace passage {
using Profile = Resource<resources::PassageProfile::Data>;
constexpr const Profile* profile( Uuid pattern ) {
	for ( const auto& r : resources::PassageProfile::all )
		if ( r.data.contactPattern == pattern )
			return &r;
	return nullptr;
}
struct Listener {
	uint64_t root{};
	uint32_t instance{};
	Totals total{};
	Change last{};
};
struct Notice {
	Entity owner;
	Change event;
};
struct Observe {
	using Receivers = Components<PassageObserver>;
	using Services = std::span<const Notice>;
	using Reply = Listener;
	using Error = Fault;
	Entity owner;
	Reply initial() const { return {}; }
};
} // namespace passage

// A query of this component is a deferred, immutable observation. The
// owner publishes the new states only once all affected owners agree.
struct PassageObserver {
	Instance<resources::PassageProfile::Data, passage::Listener> policy;
	auto receive( const passage::Observe& request, const passage::Listener& ) const {
		using namespace passage;
		using Result = fx::Result<Listener, Fault>;
		return fx::defer<Listener, Fault, Observe::Services>(
			[owner = request.owner, source = policy]( const Observe::Services& changes ) {
				if ( !owner || !source.base || !source.base->data.water )
					return Result::failure( Fault::Unbound );
				auto next = source.state;
				bool seen = false;
				for ( const auto& row : changes ) {
					if ( row.owner != owner )
						continue;
					const auto& site = row.event.site;
					if ( site.instance != next.instance || ( site.station & ~0xffffULL ) != next.root ||
						 !( site.station & 0xffffu ) || !site.reach || !next.total.accept( row.event.edge ) )
						return Result::failure( Fault::Mismatched );
					next.last = row.event;
					seen = true;
				}
				return seen ? Result::success( next ) : Result::failure( Fault::Mismatched );
			} );
	}
};
} // namespace orra::physics
