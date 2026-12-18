#pragma once
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/FlatMap.hpp"
#include "Game/Physics/Storage.hpp"
#include "Resources/Generated/StreetVault.hpp"
#include <vector>

namespace orra::physics::drainage {
// Relative chamber dimensions are authored once. The surveyed road
// sets the hydraulic datum of each casting, including negative lots.
using Vault = Resource<resources::StreetVault::Data>;
inline Section section( const Vault& resource, double sillM ) {
	const auto& v = resource.data;
	const double bottom = sillM - v.depthM;
	return { { bottom, sillM - v.collarM, sillM, sillM, v.chamberAreaM2, v.perimeterM, v.neckAreaM2 },
			 { bottom + v.spillAboveBedM, v.widthM, v.heightM, v.coefficient },
			 { v.permeabilityM2, v.bedPathM, v.floorFraction, v.wallFraction },
			 liquids::atmospherePa,
			 &::engine::physics::thermo::catalog::FreshWater };
}
struct Totals {
	Transfer roadIn{}, roadOut{}, conduit{}, soil{};
	double vaporKg{}, vaporJ{}, appliedJ{}, rejectedJ{};
	static void count( Transfer& sum, const Transfer& item ) {
		sum.volumeM3 += item.volumeM3;
		sum.parcel += item.parcel;
	}
};
struct Gauge {
	double headM{}, storedKg{}, salinityGkg{}, kelvin{}, iceFraction{}, meanAgeSeconds{}, initialFraction{},
		bedM3{};
	double mobileM3{}, reservedM3{};
};
// The road owns its sheet, each port owns one sump, and a pipe or
// porous boundary owns only what was actually sent through that exit.
// No credit from a head alone. Unoccupied pages allocate no chambers.
class Sumps {
	struct Chamber {
		Storage water;
		BoundaryHead heads;
		double at{};
		bool scheduled = false;
		Chamber( const Section& c, BoundaryHead h, double liquid, double k, double now )
			: water( c, liquid, k, now ), heads( h ), at( now ) {}
	};
	::engine::core::FlatMap<uint32_t, Chamber> occupied;
	::engine::core::FlatHashSet<uint64_t> settled;
	std::vector<uint32_t> pending;
	double now_{};
	Totals totals_{};
	void schedule( uint32_t port, Chamber& c ) {
		if ( !c.scheduled ) {
			pending.push_back( port );
			c.at = now_;
			c.scheduled = true;
		}
	}
	static bool same( double a, double b ) {
		return std::abs( a - b ) <= 2.e-12 * std::max( { 1., std::abs( a ), std::abs( b ) } );
	}

public:
	const Totals& totals() const { return totals_; }
	double seconds() const { return now_; }
	size_t scheduled() const { return pending.size(); }
	size_t size() const { return occupied.size(); }
	double heldKg() const {
		double sum = 0.;
		for ( const auto& chamber : occupied.values() )
			sum += chamber.water.liquid().massKg();
		return sum;
	}
	bool has( uint32_t id ) const { return occupied.contains( id ); }
	void put( uint32_t id, Section setup, BoundaryHead heads, double waterM3 = 0., double k = 293.15 ) {
		if ( !id || occupied.contains( id ) )
			throw std::invalid_argument( "Duplicate chamber" );
		Chamber c( setup, heads, waterM3, k, now_ );
		c.water.discharge( 0., heads );
		auto& store = occupied.emplace( id, std::move( c ) ).first->second;
		if ( waterM3 > 0. )
			schedule( id, store );
	}
	void attach( const Aperture& port, const Vault& shape = resources::StreetVault::IronGully ) {
		const auto c = section( shape, port.sillM );
		if ( const auto* existing = occupied.findPtr( port.id ) ) {
			const auto& g = existing->water.section().shape;
			if ( !same( g.rimM, port.sillM ) || !same( g.bottomM, c.shape.bottomM ) ||
				 !same( g.neckM2, c.shape.neckM2 ) || !same( g.capacity(), c.shape.capacity() ) )
				throw std::domain_error( "Occupied sump changed geometry" );
			return;
		}
		put( port.id, c, { c.shape.bottomM, c.shape.bottomM, 1. } );
	}
	Stage stage( uint32_t id ) const { return occupied.at( id ).water.stage(); }
	Gauge gauge( uint32_t id ) const {
		const auto& c = occupied.at( id ).water;
		const auto& l = c.liquid();
		return { c.headM(),
				 l.massKg(),
				 l.state().salinityGkg,
				 l.kelvin,
				 l.iceFraction(),
				 l.total().age( now_ ),
				 l.total().original(),
				 c.sediment().m3,
				 l.mobileM3,
				 c.availableM3() };
	}
	void receive( uint32_t id, double signedM3, const liquids::Charge& q ) {
		auto& c = occupied.at( id );
		if ( !( q.massKg > 0. && std::isfinite( signedM3 ) && signedM3 != 0. ) )
			throw std::domain_error( "Empty road payload" );
		if ( signedM3 < 0. ) {
			const auto offer = c.water.stage();
			if ( -signedM3 > offer.offerM3 )
				throw std::domain_error( "Unfunded reversal" );
			const auto paid = offer.offer.portion( -signedM3 / offer.offerM3 );
			if ( !same( paid.massKg, q.massKg ) || !same( paid.saltKg, q.saltKg ) ||
				 !same( paid.enthalpyJ, q.enthalpyJ ) )
				throw std::domain_error( "Reversed charge changed" );
			Totals::count( totals_.roadOut, c.water.backUp( -signedM3 ) );
		} else {
			const Transfer t{ basin::Cohort::stamped( q, now_ ), signedM3 };
			if ( !c.water.receive( t ) )
				throw std::domain_error( "Road overfill" );
			Totals::count( totals_.roadIn, t );
		}
		schedule( id, c );
	}
	// A grain ID is consumed once, even if a blocked slot is retried
	// or a camera origin change rebuilds the road's contact stencils.
	bool trySediment( uint32_t id, const Solid& grains ) {
		if ( settled.contains( grains.id ) )
			return false;
		auto& c = occupied.at( id );
		if ( !c.water.deposit( grains ) )
			return false;
		settled.insert( grains.id );
		schedule( id, c );
		return true;
	}
	// A receipt or an independent external energy event can reunite
	// mobile and fixed phases without resetting their entry ages.
	basin::Change heat( uint32_t id, gas::Demand air ) {
		auto& c = occupied.at( id );
		const auto changed = c.water.condition( now_, air );
		totals_.vaporKg += changed.vaporKg;
		totals_.vaporJ += changed.vaporJ;
		totals_.appliedJ += air.heatJ;
		totals_.rejectedJ += changed.rejectedJ;
		schedule( id, c );
		return changed;
	}
	// Publish after servicing the previous boundary interval. The wake
	// returned to the film is a changed head, never a fictitious flow.
	void resetHead( uint32_t id, BoundaryHead next ) {
		auto& c = occupied.at( id );
		c.water.discharge( 0., next );
		c.at = now_;
		c.heads = next;
		schedule( id, c );
	}
	template <class Wake> void advance( double seconds, Wake&& wake ) {
		if ( !( seconds >= now_ && std::isfinite( seconds ) ) )
			throw std::domain_error( "Sump clock" );
		now_ = seconds;
		size_t retained = 0;
		for ( const uint32_t id : pending ) {
			auto& c = occupied.at( id );
			const auto before = c.water.stage();
			const double interval = now_ - c.at;
			const auto removed = c.water.discharge( interval, c.heads );
			c.at = now_;
			const bool sent = bool( removed.conduit ) || bool( removed.percolation );
			if ( sent ) {
				Totals::count( totals_.conduit, removed.conduit );
				Totals::count( totals_.soil, removed.percolation );
			}
			const auto next = c.water.stage();
			if ( next.offerM3 > 0. || ( sent && before.acceptM3 == 0. && next.acceptM3 > 0. ) )
				wake( id );
			c.scheduled = sent || interval == 0.;
			if ( c.scheduled )
				pending[retained++] = id;
		}
		pending.resize( retained );
	}
};
} // namespace orra::physics::drainage
