#pragma once
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"
#include "Game/Physics/AirColumn.hpp"
#include "Engine/Physics/Thermo/Condensation.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/City/City.hpp"
#include "Game/City/VariationEffects.hpp"
#include "Game/Graphs/Generated/PlumeYield.hpp"
#include "Resources/Generated/FieldOutlet.hpp"
#include "Engine/Core/Jobs.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <span>
#include <vector>
namespace orra::physics::field {
using PortData = resources::FieldOutlet::Data;
using Profile = Resource<PortData>;
inline constexpr auto ports = []() {
	namespace resource = resources::FieldOutlet;
	std::array<const Profile*, 4> records{};
	for ( const auto& row : resource::all ) {
		const auto& p = row.data;
		if ( p.slot >= records.size() || records[p.slot] ||
			 !( p.portK > 180 && p.portK < 4000 && p.gasMps > 0 && p.gasMps <= 100 && p.duty >= 0 &&
				p.duty <= 1 && p.sootMgS >= 0 && p.sootMgS <= 10000 && p.emberMgS >= 0 && p.emberMgS <= 10000 &&
				p.ashMgS >= 0 && p.ashMgS <= 10000 && p.vapourGS >= 0 && p.vapourGS < 500 && p.jetSpread >= 0 &&
				p.jetSpread <= 1 && p.glowingArea >= 0 && p.glowingArea <= 1 ) )
			throw std::domain_error( "Invalid outlet data" );
		records[p.slot] = &row;
	}
	for ( const auto* p : records )
		if ( !p )
			throw std::domain_error( "Missing outlet" );
	return records;
}();
static_assert( ports[unsigned( City::Source::Hearth )] == &resources::FieldOutlet::Hearth &&
			   ports[unsigned( City::Source::Boiler )] == &resources::FieldOutlet::Boiler &&
			   ports[unsigned( City::Source::Drain )] == &resources::FieldOutlet::Drain &&
			   ports[unsigned( City::Source::Brazier )] == &resources::FieldOutlet::Brazier );

struct Mouth {
	V3 worldCm{};
	uint32_t id{};
	float radiusCm{};
	City::Source type{};
};
struct PortVariant {
	float draw{}, spread{};
	uint32_t seed{};
};
struct PortMutation {
	uint64_t last{};
	double dischargedKg{};
};
using OutletInstance = Instance<PortData, Mouth, PortVariant, PortMutation>;
inline constexpr unsigned ventHz = 12;
struct Release {
	V3 worldCm{};
	float radiusCm{}, outflowMps{}, temperatureK{}, spread{}, ambientK{};
	std::array<double, 4> massKg{};
	uint64_t serial{};
	uint32_t source{}, seed{};
	Glow light{};
	double gasVolumeM3{};
};
inline constexpr std::array<FieldKind, 4> products{ FieldKind::Condensate, FieldKind::Soot, FieldKind::Ash,
													FieldKind::Ember };
struct Supply {
	float airC{}, humidity{}, wet{};
	bool sheltered{};
};
struct Vent;
struct Discharge {
	using Receivers = Components<Vent>;
	using Services = Supply;
	enum class Error { Stale, Invalid };
	using Reply = Release;
	uint32_t source;
	uint64_t serial;
	double seconds;
	Reply initial() const { return {}; }
};
struct Vent {
	OutletInstance outlet;
	auto receive( const Discharge& event, const Release& ) const {
		using R = fx::Result<Release, Discharge::Error>;
		return fx::defer<Release, Discharge::Error, Supply>( [instance = outlet, event]( const Supply& air ) {
			const auto& m = instance.state;
			if ( event.source != m.id || event.serial <= instance.mutation.last )
				return R::failure( Discharge::Error::Stale );
			if ( !( event.seconds >= 0 && event.seconds <= 1 && air.airC >= -100 && air.airC <= 100 &&
					air.humidity >= 0 && air.humidity <= 1 && air.wet >= 0 && air.wet <= 1 ) )
				return R::failure( Discharge::Error::Invalid );
			const auto& p = instance.base->data;
			const auto yield = graph::PlumeYield::evaluate( { 1.f, air.wet, air.airC, air.humidity,
															  air.sheltered, m.type == City::Source::Brazier,
															  m.type == City::Source::Drain } );
			Release r;
			r.worldCm = m.worldCm;
			r.radiusCm = m.radiusCm;
			const float drive = instance.variant.draw;
			r.outflowMps = p.gasMps * drive * yield.carry;
			const float ambient = air.airC + 273.15f;
			r.ambientK = ambient;
			r.temperatureK = ambient + std::max( 0.f, p.portK - ambient ) * yield.hot;
			r.spread = instance.variant.spread;
			r.serial = event.serial;
			r.source = m.id;
			r.seed = instance.variant.seed;
			const double mg = event.seconds * 1.e-6 * drive;
			r.massKg = { mg * 1000. * p.vapourGS * yield.mist, mg * p.sootMgS * yield.hot,
						 mg * p.ashMgS * yield.hot, mg * p.emberMgS * yield.hot };
			// Vapour delivery is limited by the volume and pressure at the
			// bore, even when the water source itself is effectively unlimited.
			const double bore = .01 * m.radiusCm;
			r.gasVolumeM3 = std::numbers::pi * bore * bore * r.outflowMps * event.seconds;
			ORRA_MARK_MODULE_RAN( "Physics/Thermo/Condensation" );
			r.massKg[0] = std::min( r.massKg[0], moist::maxVapourKg( r.gasVolumeM3, r.temperatureK ) );
			if ( p.glowingArea > 0.f ) {
				const float radius = .01f * m.radiusCm;
				r.light = { m.worldCm, r.temperatureK,
							std::numbers::pi_v<float> * radius * radius * p.glowingArea * yield.hot, m.id };
			}
			return R::success( r );
		} );
	}
};
inline bool accept( Registry& world, Entity e, const Release& r ) {
	auto* current = world.get<Vent>( e );
	if ( !current || current->outlet.state.id != r.source || current->outlet.mutation.last >= r.serial )
		return false;
	auto next = *current;
	next.outlet.mutation.last = r.serial;
	for ( double m : r.massKg )
		next.outlet.mutation.dischargedKg += m;
	return world.replace( e, next );
}

// Static markers have no state. Only operating mouths get components.
// Birth occurs on the supply deadline, independently of display sampling.
// The registry is read in parallel and the ordered commit owns all writes.
class Vents {
	struct Handle {
		Entity e{};
		uint32_t key{};
	};
	static constexpr unsigned capacity = 512;
	std::array<Handle, capacity> active{};
	std::array<Glow, capacity> bright{};
	unsigned count = 0, lights = 0;
	uint64_t revision = 0, order = 0;
	double interval = 0.;
	bool changed = false;
	static Placement placement( const Mouth& m ) { return { City::source.data.seed, 0x706f7274u, m.id }; }
	static const Profile& profile( const Mouth& m ) {
		if ( !( m.id && unsigned( m.type ) < ports.size() && m.radiusCm > 0 && m.radiusCm <= 500 &&
				simd_length_squared( m.worldCm ) < 1.e14f ) )
			throw std::domain_error( "Invalid outlet geometry" );
		return *ports[unsigned( m.type )];
	}
	static Vent create( Registry& world, Entity e, const Mouth& m ) {
		const auto& reference = profile( m );
		if ( !world.attach( e, placement( m ) ) )
			throw std::logic_error( "Duplicate vent identity" );
		const auto variation = variationFor( e, reference.uuid ).run( Context<fx::Unit>{ world, {} } );
		if ( !variation )
			throw std::logic_error( "Missing vent placement" );
		const auto& key = variation.value();
		PortVariant variant{ .84f + .32f * key.unit( 0x666c6f77 ),
							 reference.data.jetSpread * ( .8f + .4f * key.unit( 0x636f6e65 ) ),
							 key.word( 0x7068617365 ) };
		return { { &reference, m, variant, {} } };
	}
	void update( std::span<const Release> events ) {
		unsigned at = 0;
		bool dirty = false;
		for ( const auto& r : events )
			if ( r.light.source ) {
				const auto& prior = bright[at];
				const auto& now = r.light;
				dirty |= prior.source != now.source || prior.kelvin != now.kelvin ||
						 prior.areaM2 != now.areaM2 || simd_any( prior.centreCm != now.centreCm );
				bright[at++] = now;
			}
		if ( dirty || lights != at )
			++revision;
		lights = at;
	}

public:
	std::span<const Glow> glow() const { return { bright.data(), lights }; }
	uint64_t glowRevision() const { return revision; }
	unsigned size() const { return count; }
	uint64_t digest() const {
		uint64_t h = order ^ std::bit_cast<uint64_t>( interval );
		for ( unsigned i = 0; i < count; ++i )
			h = ( h ^ active[i].key ) * 1099511628211ull;
		return h;
	}
	void clear( Registry& world ) {
		for ( unsigned i = 0; i < count; ++i )
			if ( !world.destroy( active[i].e ) )
				throw std::logic_error( "Stale outlet" );
		count = 0;
		update( {} );
	}
	void publish( Registry& world, std::span<const Mouth> mouths ) {
		std::array<const Mouth*, capacity> used{};
		unsigned n = 0;
		for ( const auto& m : mouths ) {
			const auto& ref = profile( m );
			if ( placement( m ).on( ref.uuid ).unit( 0x64757479u ) >= ref.data.duty )
				continue;
			if ( n == capacity )
				throw std::length_error( "Active city outlets exceed residency" );
			used[n++] = &m;
		}
		std::sort( used.begin(), used.begin() + n,
				   []( const Mouth* a, const Mouth* b ) { return a->id < b->id; } );
		for ( unsigned i = 1; i < n; ++i )
			if ( used[i]->id == used[i - 1]->id )
				throw std::logic_error( "Multiple outlets share an identity" );
		world.reserve<Vent>( capacity );
		world.reserve<Placement>( capacity );
		std::array<Handle, capacity> next{};
		unsigned old = 0;
		for ( unsigned i = 0; i < n; ++i ) {
			const auto& m = *used[i];
			while ( old < count && active[old].key < m.id ) {
				if ( !world.destroy( active[old++].e ) )
					throw std::logic_error( "Lost outlet at stream" );
			}
			if ( old < count && active[old].key == m.id ) {
				next[i] = active[old++];
				auto* source = world.get<Vent>( next[i].e );
				if ( !source || source->outlet.base != &profile( m ) )
					throw std::logic_error( "Outlet changed profile" );
				if ( simd_any( source->outlet.state.worldCm != m.worldCm ) ||
					 source->outlet.state.radiusCm != m.radiusCm ) {
					auto moved = *source;
					moved.outlet.state = m;
					if ( !world.replace( next[i].e, moved ) )
						throw std::logic_error( "Lost moving outlet" );
				}
			} else {
				const auto e = world.create();
				if ( !world.attach( e, create( world, e, m ) ) )
					throw std::logic_error( "Missing vent" );
				next[i] = { e, m.id };
			}
		}
		while ( old < count )
			if ( !world.destroy( active[old++].e ) )
				throw std::logic_error( "Stale retiring outlet" );
		count = n;
		active = next;
		changed = true;
		if ( !count ) {
			update( {} );
			interval = 0.;
		}
	}
	void stream( Registry& world, const City& city ) {
		std::vector<Mouth> markers;
		for ( const auto& page : city.parcels() )
			for ( const auto& o : city.outlets( page ) )
				markers.push_back( { o.centre + page.origin, o.id, o.radiusCm, o.source } );
		publish( world, markers );
	}

	// The first service at a publication describes current light with
	// zero submitted mass. A retained outlet cannot release its history twice.
	template <class SupplyAt, class Admit>
	void advance( Registry& world, double seconds, const SupplyAt& airAt, const Admit& consume ) {
		if ( !( seconds >= 0 && seconds <= 1. ) )
			throw std::domain_error( "Bad vent interval" );
		if ( !count )
			return;
		constexpr double period = 1. / ventHz;
		interval += seconds;
		if ( !changed && interval + 1.e-10 < period )
			return;
		auto produce = [&]( double dt ) {
			std::array<Release, capacity> packet;
			const auto serial = order + 1;
			const Registry& stable = world;
			const auto sample = [&]( size_t i ) {
				const auto sender = active[i];
				const auto* source = stable.get<Vent>( sender.e );
				if ( !source )
					return;
				const Supply exposure = airAt( source->outlet.state );
				const auto plan = sender.e.send( Discharge{ sender.key, serial, dt } );
				const auto result = plan.run( Context<Supply>{ stable, exposure } );
				if ( result )
					packet[i] = result.value();
			};
			if ( count >= 48 ) {
				if ( !jobs::parallelFor( count, 12, sample ) )
					throw std::runtime_error( "Outlet sampling interrupted" );
			} else
				for ( unsigned i = 0; i < count; ++i )
					sample( i );
			for ( unsigned i = 0; i < count; ++i )
				if ( !packet[i].source || packet[i].source != active[i].key || packet[i].serial != serial )
					throw std::logic_error( "Uncommitted vent signal" );
			update( { packet.data(), count } );
			if ( dt > 0 )
				for ( unsigned i = 0; i < count; ++i ) {
					if ( !accept( world, active[i].e, packet[i] ) )
						throw std::logic_error( "Repeated vent" );
					consume( packet[i] );
				}
			order = serial;
		};
		if ( changed && interval + 1.e-10 < period )
			produce( 0. );
		changed = false;
		while ( interval + 1.e-10 >= period ) {
			interval = std::max( 0., interval - period );
			produce( period );
		}
	}
};
} // namespace orra::physics::field
