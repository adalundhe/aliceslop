#pragma once
#include "Game/Combat/RecipientKey.hpp"
#include "Game/Combat/FabricCondition.hpp"

namespace orra::fabric {
// One active garment on one contact recipient. The garment retains its
// own persistent article identity. A new binding invalidates deliveries
// in flight even when the wearer, article and cut have identical values.
struct Address {
	combat::ArrestBinding wearer{};
	Binding article{};
	explicit operator bool() const { return bool( wearer ) && article.owner && article.generation; }
	bool operator==( const Address& q ) const {
		return wearer == q.wearer && article.owner == q.article.owner &&
			   article.generation == q.article.generation;
	}
};
struct Worn;
struct Registration {
	Address now;
};
struct Receive {
	using Receivers = Components<Worn>;
	using Reply = Address;
	using Error = impact::Fault;
	using Services = Registration;
	Address before;
	Reply initial() const { return {}; }
};
struct Worn {
	using TrackChanges = void;
	uint32_t recipient;
	uint64_t article;
	auto receive( const Receive& request, const Address& ) const {
		return fx::defer<Address, impact::Fault, Registration>(
			[before = request.before, recipient = recipient, article = article]( const Registration& r ) {
				using R = fx::Result<Address, impact::Fault>;
				if ( !before || r.now.wearer.recipient != recipient || r.now.article.owner != article )
					return R::failure( impact::Fault::WrongRecipient );
				if ( !( r.now == before ) )
					return R::failure( impact::Fault::Stale );
				return R::success( r.now );
			} );
	}
};
inline Address address( const Registry& world, uint32_t instance ) {
	const auto body = combat::ArrestBinding::read( world, instance );
	if ( !body )
		return {};
	const auto* garment = world.get<Worn>( body.entity );
	if ( !garment || !garment->article || garment->recipient != instance )
		return {};
	return { body, { garment->article, world.revision<Worn>( body.entity ) } };
}
inline Address current( const Registry& world, Address sent ) {
	if ( !sent )
		return {};
	Registration service{ address( world, sent.wearer.recipient ) };
	const auto result =
		sent.wearer.entity.send( Receive{ sent } ).run( Context<Registration>{ world, service } );
	return result ? result.value() : Address{};
}

// No entity token or pointer enters the campaign image or replay digest.
// Keep changes on the same solver-owned item across a pose discontinuity.
// A different garment has to be equipped explicitly with its own history.
class Garment {
	Address live{};
	std::optional<Wear> wear;

public:
	bool active() const { return wear.has_value(); }
	bool wearing( Address owner ) const { return owner && live == owner; }
	const Wear* state() const { return wear ? &*wear : nullptr; }
	std::span<const weave::Bond> bonds() const { return wear ? wear->bonds() : std::span<const weave::Bond>{}; }
	void equip( const Registry& world, Address owner, const DressStudy& pattern,
				const Wear::Saved* image = nullptr ) {
		if ( !current( world, owner ) )
			throw std::invalid_argument( "Unregistered garment" );
		if ( !image && wear && live.article.owner == owner.article.owner ) {
			if ( live == owner )
				return;
			const auto saved = wear->save();
			wear = Wear::restore( owner.article, pattern, saved );
		} else if ( image )
			wear = Wear::restore( owner.article, pattern, *image );
		else
			wear.emplace( owner.article );
		live = owner;
	}
	void unequip() {
		live = {};
		wear.reset();
	}
	void release() {
		if ( wear )
			wear->release();
	}
	void checkStudy( const DressStudy& pattern ) {
		if ( !wear )
			return;
		const auto image = wear->save();
		wear = Wear::restore( live.article, pattern, image );
	}
	bool apply( const Registry& world, Address before, const DressStudy& pattern, const weave::Loom& loom,
				const exchange::Batch& batch ) {
		if ( !wear || !wearing( before ) || !current( world, before ) || !exchange::valid( batch ) )
			return false;
		const auto& row = batch.rows.front();
		const auto tag = before.article;
		if ( tag.matches( row.a ) == tag.matches( row.b ) ||
			 !wear->accepts( tag, row.tick, { batch.source, batch.producer, row.pair } ) )
			return false;
		auto view = wear->observe( pattern, loom );
		return exchange::publish( batch, view );
	}
	void visit( const auto& add ) const {
		if ( !wear )
			return;
		wear->visit( add );
	}
};
} // namespace orra::fabric
