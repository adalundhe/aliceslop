#pragma once
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/FlatMap.hpp"
#include "Game/Physics/Boundary.hpp"
#include "Game/Physics/ReliefSite.hpp"
#include "Game/City/StreetBed.h"
#include <deque>
#include <span>
#include <optional>

namespace orra::physics::drainage {
// Mouths carry chart-local abscissae. A page transition only replaces
// their bindings, leaving paid stock, trapped sediment and the hinge
// in the chamber identified by the source's stable port key.
struct Connection {
	water::Mouth deep{};
	std::array<water::SeatStrip, Tail::limit> bands{};
	size_t count{};
	double widthM{}, originZM{};
	explicit operator bool() const { return count && widthM > 0. && bool( deep ); }
	template <class Surface> Tail pressure( const Surface& level ) const {
		Tail state;
		state.count = count;
		for ( size_t i = 0; i < count; ++i ) {
			const auto& b = bands[i];
			state.sites[i] = { level.tail( b.mouth, originZM ), b.widthM / widthM };
		}
		return state;
	}
	template <class Surface, class Port>
	static Connection survey( const City& city, const City::Parcel& p, const Port& marker, V3 origin,
							  const Surface& level, const environment::StormRelief& q = {} ) {
		Connection link;
		link.originZM = .01 * origin.z;
		const auto main = liquidId( city, p, marker.runBoundary ),
				   canal = liquidId( city, p, marker.waterBoundary );
		if ( !marker.portId || main == canal )
			throw std::logic_error( "Ambiguous storm station" );
		const auto below = level.sectionAt( main ), upper = level.sectionAt( canal );
		// A missing chart cannot store an exterior delivery or drain a well.
		if ( below.first < 0 || upper.first < 0 )
			return {};
		const V3 offset = V3{ City::block * p.x, City::block * p.y, 0.f } - origin;
		auto point = offset + q.run;
		point.z = below.bedCm;
		const double fall = .01 * ( offset.z + q.toe.z - below.bedCm );
		if ( !( fall > 0. ) )
			throw std::logic_error( "Submerged discharge point" );
		link.deep = level.mouthAt( main, point, fall );
		const V3 opening = offset + q.seat;
		const auto stock = level.stock( canal );
		if ( !stock.authored || stock.spillM <= 0. )
			return {};
		const auto face = level.mouthAt( canal, opening, stock.spillM, q.toward.xy );
		if ( !face || uint32_t( face.owner ) != q.member || !link.deep )
			throw std::logic_error( "Absent storm landing" );
		const auto result =
			level.seat( canal, opening, q.toward.xy, .01 * q.clear, face.rimM, link.bands, face.owner );
		if ( !result.valid || !result.count || std::abs( result.widthM - .01 * q.clear ) > 1.e-8 )
			throw std::logic_error( "Incomplete tide flap span" );
		link.count = result.count;
		link.widthM = result.widthM;
		return link;
	}
};
struct BalanceSheet {
	double acceptedKg{}, returnedKg{}, inFlightKg{}, heldKg{}, deepKg{}, reliefKg{}, externalKg{}, vaporKg{},
		removedKg{};
	double errorKg() const {
		return acceptedKg -
			   ( returnedKg + inFlightKg + heldKg + deepKg + reliefKg + externalKg + vaporKg + removedKg );
	}
};
class Mains {
	struct Station {
		Interceptor sluice;
		Connection link{};
		Emergency open{};
		// Current is authority to exchange through the street inlet.
		// The physical outlets can stay in scope past that edge.
		bool current = false, active = false, pressureOnly = false;
		explicit Station( Spillway config, double now ) : sluice( config, now ) {}
	};
	struct Contact {
		uint32_t port;
		Connection link;
		const City::Parcel* survey;
	};
	Sumps ordinary;
	Advection arrested{};
	::engine::core::FlatMap<uint32_t, uint32_t> taps;
	std::deque<Station> stations;
	std::vector<uint32_t> freeStations;
	std::vector<uint32_t> resident;
	std::vector<uint32_t> hydraulic;
	std::vector<uint32_t> road;
	::engine::core::FlatHashSet<uint64_t> lodged;
	static bool same( double a, double b ) {
		return std::abs( a - b ) <= 2.e-12 * std::max( { 1., std::abs( a ), std::abs( b ) } );
	}
	static Gauge read( const Storage& where, double now ) {
		const auto& l = where.liquid();
		return { where.headM(),	  l.massKg(),			l.state().salinityGkg, l.kelvin,
				 l.iceFraction(), l.total().age( now ), l.total().original(),  where.sediment().m3,
				 l.mobileM3,	  where.availableM3() };
	}
	Station* slot( uint32_t id ) {
		const uint32_t* idx = taps.findPtr( id );
		return idx ? &stations[*idx] : nullptr;
	}
	const Station* slot( uint32_t id ) const {
		const uint32_t* idx = taps.findPtr( id );
		return idx ? &stations[*idx] : nullptr;
	}
	Station& stationAt( uint32_t id ) { return stations[taps.at( id )]; }
	const Station& stationAt( uint32_t id ) const { return stations[taps.at( id )]; }
	std::pair<Station*, bool> emplaceStation( uint32_t id, Spillway config, double now ) {
		if ( const uint32_t* existing = taps.findPtr( id ) )
			return { &stations[*existing], false };
		taps.reserve( taps.size() + 1 );
		uint32_t slotIdx = 0;
		if ( !freeStations.empty() ) {
			slotIdx = freeStations.back();
			stations[slotIdx] = Station( config, now );
			freeStations.pop_back();
		} else {
			slotIdx = static_cast<uint32_t>( stations.size() );
			stations.emplace_back( config, now );
		}
		taps.emplace( id, slotIdx );
		return { &stations[slotIdx], true };
	}
	void eraseStation( uint32_t id ) {
		if ( const uint32_t* idx = taps.findPtr( id ) ) {
			const uint32_t slotIdx = *idx;
			taps.erase( id );
			freeStations.push_back( slotIdx );
		}
	}

public:
	template <class Surface>
	void connect( const City& city, V3 origin, const Surface& level, std::span<const Aperture> intakes ) {
		// Only visit the survey on a district change. A stable outlet
		// cannot become a free sink when crossing a rendering LOD.
		std::vector<Contact> locations;
		for ( const auto& p : city.parcels() )
			if ( const auto* port = city.stormPort( p ) ) {
				locations.push_back(
					{ port->portId, Connection::survey( city, p, *port, origin, level ), &p } );
			}
		for ( auto id : hydraulic ) {
			auto& s = stationAt( id );
			s.current = false;
			s.link = {};
		}
		resident.clear();
		road.clear();
		for ( const auto& q : intakes ) {
			auto found = std::find_if( locations.begin(), locations.end(),
									   [&]( const auto& a ) { return a.port == q.id; } );
			if ( found == locations.end() && !taps.contains( q.id ) ) {
				ordinary.attach( q );
				road.push_back( q.id );
				continue;
			}
			if ( ordinary.has( q.id ) )
				throw std::logic_error( "Port classification changed" );
			auto [slotPtr, newly] = emplaceStation( q.id, surveyed( q.id, q.sillM ), seconds() );
			Station& t = *slotPtr;
			if ( !same( q.sillM, t.sluice.street().section().shape.rimM ) || t.current )
				throw std::logic_error( "Duplicate or moved intake" );
			if ( found != locations.end() )
				t.link = found->link;
			t.current = true;
			t.pressureOnly = false;
			if ( !newly )
				t.sluice.resume( seconds() );
			if ( t.link )
				t.sluice.observe( t.link.pressure( level ) );
			resident.push_back( q.id );
		}
		// The signed film map can leave the grate before it leaves
		// the two receiving water volumes. Continue paid transfers
		// at those real mouths without inventing a street inlet.
		auto next = resident;
		next.reserve( resident.size() + locations.size() );
		for ( const auto& port : locations ) {
			if ( !port.link )
				continue;
			Station* found = slot( port.port );
			if ( !found ) {
				if ( ordinary.has( port.port ) )
					throw std::logic_error( "Port classification changed" );
				// A visible, as-yet unvisited gate has the surveyed
				// empty chamber and an actual hydraulic head. Its
				// shelf is temporary until the road has owned it.
				const auto& page = *port.survey;
				const auto fixtures = city.outlets( page );
				const auto o = std::find_if( fixtures.begin(), fixtures.end(),
											 [&]( const auto& a ) { return a.id == port.port; } );
				if ( o == fixtures.end() || !o->inlet || o->source != City::Source::Drain )
					throw std::logic_error( "Unsurveyed receiving station" );
				const V3 centre = page.origin + o->centre;
				const V2 xy = centre.xy + o->inlet.centreOffsetCm;
				const double sill =
					.01 * ( double( street::profile( xy ).heightCm ) + o->inlet.base->data.lipCm );
				found = emplaceStation( port.port, surveyed( port.port, sill ), seconds() ).first;
				found->pressureOnly = true;
			}
			Station& station = *found;
			if ( station.current )
				continue;
			if ( station.link )
				throw std::logic_error( "Duplicate surveyed station" );
			station.link = port.link;
			station.sluice.resume( seconds() );
			station.sluice.observe( station.link.pressure( level ) );
			next.push_back( port.port );
		}
		// A passing dry gate with no stored charge, active mechanism
		// or road ownership does not grow the retained chamber table.
		for ( const auto id : hydraulic ) {
			const auto& station = stationAt( id );
			if ( station.pressureOnly && !station.link && !station.active && station.sluice.heldKg() == 0. &&
				 station.sluice.leaf().settled() )
				eraseStation( id );
		}
		std::sort( next.begin(), next.end() );
		hydraulic.swap( next );
		std::sort( resident.begin(), resident.end() );
		std::sort( road.begin(), road.end() );
		if ( std::adjacent_find( road.begin(), road.end() ) != road.end() )
			throw std::logic_error( "Duplicate ordinary outlet" );
	}
	double seconds() const { return ordinary.seconds(); }
	size_t surveyedCount() const { return resident.size(); }
	std::span<const uint32_t> registered() const { return resident; }
	bool has( uint32_t port ) const { return slot( port ) || ordinary.has( port ); }
	Stage stage( uint32_t port ) const {
		if ( auto* t = slot( port ) ) {
			if ( !t->current )
				return {};
			return t->sluice.street().stage();
		}
		return ordinary.stage( port );
	}
	Gauge gauge( uint32_t port ) const {
		if ( auto* t = slot( port ) )
			return read( t->sluice.street(), seconds() );
		return ordinary.gauge( port );
	}
	const Interceptor* plant( uint32_t port ) const {
		const auto* t = slot( port );
		return t ? &t->sluice : nullptr;
	}
	GatePose pose( uint32_t port ) const {
		if ( auto* t = slot( port ); t && t->link )
			return t->sluice.pose();
		return {};
	}
	void receive( uint32_t port, double signedM3, const liquids::Charge& q ) {
		auto* t = slot( port );
		if ( !t ) {
			ordinary.receive( port, signedM3, q );
			return;
		}
		if ( !( t->current && q.massKg > 0. && std::isfinite( signedM3 ) && signedM3 != 0. ) )
			throw std::domain_error( "Invalid storm receipt" );
		if ( signedM3 < 0. ) {
			auto held = stage( port );
			if ( -signedM3 > held.offerM3 )
				throw std::domain_error( "Unfunded return" );
			auto paid = held.offer.portion( -signedM3 / held.offerM3 );
			if ( !same( paid.massKg, q.massKg ) || !same( paid.enthalpyJ, q.enthalpyJ ) ||
				 !same( paid.saltKg, q.saltKg ) )
				throw std::domain_error( "Substituted return" );
			t->sluice.returnToStreet( -signedM3 );
		} else if ( !t->sluice.add( { basin::Cohort::stamped( q, seconds() ), signedM3 } ) )
			throw std::domain_error( "Rejected charged intake" );
		t->active = true;
	}
	// A receiving sump is a lumped storage node. Its structure arrests
	// incident momentum and work. Its downstream head calculation cannot
	// spend this impact a second time on the shaft or the relief.
	Advection inletLoad() const { return arrested; }
	// A short pressure neck holds a pending reverse receipt. It is not
	// freeboard below the physical rim for a newly arriving drop.
	Stage grateStage( uint32_t port ) const {
		auto result = stage( port );
		if ( const auto* t = slot( port ); t && t->current ) {
			const auto& store = t->sluice.street();
			const auto& shape = store.section().shape;
			const double pressure = shape.capacity() - shape.volume( shape.rimM );
			result.acceptM3 = std::max( 0., result.acceptM3 - pressure );
		}
		return result;
	}
	void receive( uint32_t port, double m3, const liquids::Charge& q, const Advection& load ) {
		const auto v = load.impulseNs;
		const double momentum2 = double( v.x ) * v.x + double( v.y ) * v.y + double( v.z ) * v.z;
		const double budget = 2. * q.massKg * load.kineticJ;
		if ( !( m3 > 0. && m3 <= grateStage( port ).acceptM3 && q.massKg > 0. && v.z < 0.f &&
				load.kineticJ >= 0. && std::isfinite( momentum2 + budget ) &&
				momentum2 <= budget * ( 1. + 8. * std::numeric_limits<float>::epsilon() ) ) )
			throw std::domain_error( "Invalid chamber load" );
		receive( port, m3, q );
		arrested.impulseNs += v;
		arrested.kineticJ += load.kineticJ;
	}
	bool trySediment( uint32_t port, const Solid& item ) {
		if ( lodged.contains( item.id ) )
			return false;
		auto* t = slot( port );
		if ( t ) {
			if ( !t->current || !t->sluice.deposit( item ) )
				return false;
			t->active = true;
		} else if ( !ordinary.trySediment( port, item ) )
			return false;
		lodged.insert( item.id );
		return true;
	}
	void service( uint32_t port, Emergency condition ) {
		auto& t = stationAt( port );
		if ( !( basin::unit( condition.shaft ) && basin::unit( condition.gratePipe ) &&
				basin::unit( condition.relief ) ) )
			throw std::domain_error( "Unphysical blockage" );
		t.pressureOnly = false;
		t.open = condition;
		t.active = true;
	}
	struct Release {
		uint32_t origin{};
		water::Mouth mouth{};
		Transfer supplied{};
		double timeS{};
		V3 into{};
		double workJ{}, impulseLimitNs{};
		bool deep = false;
		// The measured contact and paid admission can be different events.
		// Shaft::energy owns arrest loss. This value is diagnostic only.
		double contactS{}, contactZM{}, dissipatedJ{};
	};

private:
	template <class Surface, class Adopt> struct Trench {
		Surface& wet;
		Adopt& adopt;
		uint32_t id;
		Station& unit;
		water::Head surface() const { return wet.tail( unit.link.deep, unit.link.originZM ); }
		double operator()( const Transfer& grant, double ) {
			return wet.receive( unit.link.deep, grant.volumeM3, id );
		}
		void paid( const Transfer& accepted, const Approach& hit, const DropBudget& energy ) {
			const double impulse = std::sqrt( 2. * accepted.parcel.quantity.massKg * energy.workJ );
			adopt( Release{ id,
							unit.link.deep,
							accepted,
							unit.sluice.seconds(),
							{ 0, 0, -1 },
							energy.workJ,
							impulse,
							true,
							hit.contactS,
							hit.contactZM,
							energy.arrestJ } );
		}
	};

	template <class Surface, class Adopt> struct Outlet {
		Surface& wet;
		Adopt& adopt;
		uint32_t id;
		Station& unit;
		std::array<Transfer, Tail::limit> received{};
		double operator()( size_t i, const Transfer& grant, double ) {
			const auto& mouth = unit.link.bands[i].mouth;
			const double receipt = wet.receive( mouth, grant.volumeM3, id );
			if ( receipt > 0. )
				received[i] = { grant.parcel.portion( receipt / grant.volumeM3 ), receipt };
			return receipt;
		}
		void paid( size_t i, const water::Relief& payment ) {
			const auto& mouth = unit.link.bands[i].mouth;
			if ( !received[i] || !same( payment.movedM3, received[i].volumeM3 ) )
				throw std::logic_error( "Inconsistent hydraulic debit" );
			const V3 direction = { mouth.intoX, mouth.intoY, 0 };
			adopt( Release{ id, mouth, received[i], unit.sluice.seconds(), direction, payment.pressureWorkJ,
							payment.maximumImpulseNs, false } );
			received[i] = {};
		}
	};

public:
	// A quiescent trap never pays a per-frame visit. Only resident tide
	// mouths sample a changing external head. At-rest time has no work.
	template <class Surface, class Wake, class Adopt>
	void advance( double now, double gravity, Surface& wet, Wake&& wake, Adopt&& adopt ) {
		if ( !std::isfinite( gravity ) || gravity < 0. )
			throw std::domain_error( "Invalid acceleration" );
		ordinary.advance( now, wake );
		for ( auto id : hydraulic ) {
			auto& t = stationAt( id );
			auto& c = t.sluice;
			if ( !t.link ) {
				c.resume( now );
				continue;
			}
			auto pressure = [&] { return t.link.pressure( wet ); };
			Trench<Surface, Adopt> trench{ wet, adopt, id, t };
			if ( !t.active ) {
				auto heads = pressure();
				c.observe( heads );
				if ( c.atRest( heads, gravity, t.open, trench ) ) {
					c.resume( now );
					continue;
				}
			}
			const auto before = c.street().stage();
			Outlet<Surface, Adopt> outlet{ wet, adopt, id, t };
			c.advance( now, gravity, t.open, pressure, trench, outlet );
			const auto after = c.street().stage();
			if ( t.current && ( after.offerM3 > 0. || ( after.acceptM3 > 0. && before.acceptM3 == 0. ) ) )
				wake( id );
			t.active = !c.atRest( pressure(), gravity, t.open, trench );
		}
	}
	BalanceSheet inventory() const {
		BalanceSheet b;
		const auto& drains = ordinary.totals();
		auto kg = []( const Transfer& t ) { return t.parcel.quantity.massKg; };
		b.acceptedKg = kg( drains.roadIn );
		b.returnedKg = kg( drains.roadOut );
		b.externalKg = kg( drains.conduit ) + kg( drains.soil );
		b.vaporKg = drains.vaporKg;
		b.heldKg = ordinary.heldKg();
		for ( uint32_t idx : taps.values() ) {
			const auto& s = stations[idx].sluice;
			const auto& q = s.totals();
			// Count stationary shaft stock once, as part of heldKg.
			const double flying = s.underway().movingKg();
			b.acceptedKg += kg( q.fromRoad ) + kg( q.fromLateral );
			b.returnedKg += kg( q.toRoad );
			b.heldKg += s.heldKg() - flying;
			b.inFlightKg += flying;
			b.deepKg += kg( q.toLow );
			b.reliefKg += kg( q.toHigh );
			b.vaporKg += q.vaporKg;
		}
		return b;
	}
};
} // namespace orra::physics::drainage
