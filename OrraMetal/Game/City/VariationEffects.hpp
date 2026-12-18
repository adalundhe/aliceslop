#pragma once
#include "Engine/Core/Resource.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Core/Entity.hpp"

namespace orra {
// A component may own several independently variable resources. Store the
// placement once and request the key for the exact resource and part.
struct Placement;
struct Vary {
	using Receivers = Components<Placement>;
	enum class Error { MissingResource };
	using Services = fx::Unit;
	using Reply = std::optional<Variation>;
	Uuid resource;
	uint64_t part = 0;
	Reply initial() const { return {}; }
};
struct Placement {
	uint64_t seed, owner, authoredKey;
	constexpr Variation on( Uuid resource, uint64_t part = 0 ) const {
		return Variation::at( resource, seed, owner, authoredKey ).part( part );
	}
	auto receive( const Vary& request, const Vary::Reply& ) const {
		return fx::defer<Vary::Reply, Vary::Error, fx::Unit>( [where = *this, request]( const fx::Unit& ) {
			using R = fx::Result<Vary::Reply, Vary::Error>;
			if ( !request.resource )
				return R::failure( Vary::Error::MissingResource );
			return R::success( where.on( request.resource, request.part ) );
		} );
	}
};
// An attached component is immutable to senders. The owning subsystem stores
// the resulting variant and any later mutations alongside instance state.
inline auto variationFor( Entity target, Uuid resource, uint64_t part = 0 ) {
	return target.send( Vary{ resource, part } ).map( []( const Vary::Reply& reply ) {
		return reply.value();
	} );
}
} // namespace orra
