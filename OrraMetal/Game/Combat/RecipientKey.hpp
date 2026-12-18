#pragma once
#include "Game/Combat/Contact.hpp"
namespace orra::combat {
// A warm diagnostic cursor distinguishes a reused slot, same-value
// replacement or changed binding from an unbroken run. This value is
// never a campaign identifier and is not serialized.
struct ArrestBinding {
	Entity entity{};
	uint64_t version{};
	uint32_t recipient{};
	bool operator==( const ArrestBinding& ) const = default;
	explicit operator bool() const { return bool( entity ) && version && recipient; }
	static ArrestBinding read( const Registry& world, uint32_t id ) {
		auto e = world.resolve( id );
		const auto* body = world.get<impact::ContactBody>( e );
		if ( !body || body->instance != id )
			return {};
		return { e, world.revision<impact::ContactBody>( e ), id };
	}
};
} // namespace orra::combat
