#pragma once
#include "Engine/Core/Config.hpp"
#include "Game/City/City.hpp"
#include "Engine/Core/FlatMap.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Environment/GasView.hpp"
#include "Game/City/VariationEffects.hpp"
#include "Resources/Generated/Governor.hpp"
#include "Game/Graphs/Generated/Mantle.hpp"
#include <bit>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace orra::gas {
using Identity = std::pair<uint64_t, uint64_t>;
struct Regulator;
struct Lantern;
struct Order {
	enum class Work : uint8_t { Sense, SetSupply, LoseMantle, Refit };
	Work work = Work::Sense;
	uint64_t event = 0;
	float value = 0;
};
struct Supply {
	float valve = 1;
	float retained = 1;
	uint64_t last = 0;
	bool operator==( const Supply& ) const = default;
};
struct Adjustment {
	Supply line;
	float gain = 1;
};
enum class Fault : uint8_t { UnknownOutlet, NoAuthority, InvalidOrder, OutOfSequence, InvalidAir };
struct Pressure {
	float windMps, storm;
};
struct Notice {
	using Receivers = Components<Regulator, Lantern>;
	static constexpr bool requireAll = true;
	using Services = Pressure;
	using Reply = Adjustment;
	using Error = Fault;
	Order request;
	Reply initial() const { return {}; }
};
using Outcome = fx::Result<Adjustment, Fault>;
struct Regulator {
	Supply state;
	auto receive( const Notice& notice, const Adjustment& ) const {
		return fx::defer<Adjustment, Fault, Pressure>( [prior = state, o = notice.request]( const Pressure& ) {
			auto s = prior;
			if ( !( o.value >= 0 && o.value <= 1 ) )
				return Outcome::failure( Fault::InvalidOrder );
			if ( o.work != Order::Work::Sense ) {
				if ( !o.event || o.event <= prior.last )
					return Outcome::failure( Fault::OutOfSequence );
				s.last = o.event;
			}
			switch ( o.work ) {
				case Order::Work::SetSupply:
					s.valve = o.value;
					break;
				case Order::Work::LoseMantle:
					s.retained *= 1.f - o.value;
					break;
				case Order::Work::Refit:
					s.retained = 1;
					break;
				case Order::Work::Sense:
					break;
				default:
					return Outcome::failure( Fault::InvalidOrder );
			}
			return Outcome::success( Adjustment{ s, 1.f } );
		} );
	}
};
struct Fettle {
	float vibration;
	uint32_t lag;
};
struct Housing {
	bool underCover;
};
struct Lantern {
	Instance<resources::Governor::Data, V3, Fettle, Housing> mount;
	auto receive( const Notice&, const Adjustment& value ) const {
		return fx::defer<Adjustment, Fault, Pressure>(
			[lamp = mount, line = value.line]( const Pressure& air ) {
				if ( !( air.windMps >= 0 && std::isfinite( air.windMps ) && air.storm >= 0 && air.storm <= 1 ) )
					return Outcome::failure( Fault::InvalidAir );
				const auto& d = lamp.base->data;
				const float baffle = lamp.mutation.underCover ? d.shelter : 1.f;
				const auto response =
					graph::Mantle::evaluate( { line.valve, line.retained, air.windMps, air.storm, baffle,
											   d.holdMps, d.upperMps, d.sag, lamp.variant.vibration } );
				if ( !( response.gain >= 0 && response.gain <= 1 ) )
					return Outcome::failure( Fault::InvalidAir );
				return Outcome::success( Adjustment{ line, response.gain } );
			} );
	}
};
struct Inspection {
	uint64_t sample, next;
};
// Forecast the interval of influence of this moving cell at this particular
// outlet. Schedule only local pressure readings within the gust. Quantisation
// belongs to each stable casting, so unloading cannot restart its response.
inline Inspection appointment( uint64_t date, const Lantern& head ) {
	constexpr uint64_t quiet = std::numeric_limits<uint64_t>::max();
	constexpr uint64_t span = uint64_t( weather::Sky::loopSeconds ) * SimulationHz;
	constexpr uint64_t cycles = weather::Sky::daySeconds / weather::Sky::loopSeconds;
	const auto& mount = head.mount;
	const auto& model = mount.base->data;
	const auto& air = weather::estuary.data;
	const uint64_t cycle = date / span;
	for ( uint64_t i = cycle; i <= cycle + cycles; ++i ) {
		for ( bool late : { false, true } ) {
			const auto path = weather::Track::sweep( unsigned( i % cycles ), late );
			const V2 displacement = ( mount.state.xy - path.anchorCm.xy ) * .01f;
			const float ahead = simd_dot( displacement, path.axis );
			const V2 lateral = displacement - path.axis * ahead;
			if ( simd_length_squared( lateral ) >= air.radiusM * air.radiusM )
				continue;
			const float centre = path.firstSeconds + ahead / air.speedMps;
			const float start = std::max( path.opening(), centre - weather::Track::halfGust );
			const float end = std::min( path.closing(), centre + weather::Track::halfGust );
			if ( start >= end )
				continue;
			const uint64_t a = i * span + uint64_t( std::floor( start * SimulationHz ) );
			const uint64_t b = i * span + uint64_t( std::ceil( end * SimulationHz ) );
			if ( date >= b )
				continue;
			const uint64_t first = a + mount.variant.lag;
			if ( first >= b )
				continue;
			if ( date < first )
				return { quiet, first };
			const auto tap = first + ( date - first ) / model.stormStep * model.stormStep;
			return { tap, std::min( b, tap + model.stormStep ) };
		}
	}
	return { quiet, quiet };
}
class Service {
	static constexpr uint64_t quiet = std::numeric_limits<uint64_t>::max();
	struct Seat {
		Identity name;
		Entity entity;
	};
	struct Alarm {
		uint64_t due;
		uint32_t index;
		bool operator<( const Alarm& b ) const { return due > b.due || ( due == b.due && index > b.index ); }
	};
	std::vector<Seat> seats;
	std::vector<Gain> published;
	std::vector<Alarm> alarms;
	core::FlatMap<Identity, Supply> history;
	uint64_t revision = 0, calls = 0, signature = 0;
	void schedule( uint64_t due, uint32_t index ) {
		if ( due == quiet )
			return;
		alarms.push_back( { due, index } );
		std::push_heap( alarms.begin(), alarms.end() );
	}
	static Pressure reading( const Lantern& head, Inspection event ) {
		if ( event.sample == quiet )
			return {};
		const auto c = weather::Sky::at( event.sample, false ).outside( head.mount.state );
		return { simd_length( c.windMps.xy ), c.storm };
	}
	static uint64_t fingerprint( const Seat& seat, float power ) {
		return std::rotl( seat.name.first, 23 ) ^ std::rotl( seat.name.second, 9 ) ^
			   ( uint64_t( std::bit_cast<uint32_t>( power ) ) * 0x9e3779b97f4a7c15ULL ^ seat.name.second ) *
				   0x28adad3bULL;
	}
	static const Lantern& requireHead( const Registry& world, Entity e ) {
		auto* found = world.get<Lantern>( e );
		if ( !found )
			throw std::logic_error( "Lost gas head attachment" );
		return *found;
	}
	using Err = std::variant<Delivery, Fault>;
	using Reply = fx::Result<Adjustment, Err>;
	Reply deliver( Registry& world, uint32_t i, Order o, Pressure air ) {
		const auto seat = seats.at( i );
		const auto result = seat.entity.send( Notice{ o } ).run( Context<Pressure>{ world, air } );
		if ( !result )
			return result;
		const auto& delta = result.value();
		if ( o.work != Order::Work::Sense ) {
			history.insert_or_assign( seat.name, delta.line );
			if ( !world.replace( seat.entity, Regulator{ delta.line } ) )
				throw std::logic_error( "Lost service valve" );
		}
		++calls;
		auto& old = published.at( i ).value;
		if ( old != delta.gain ) {
			signature ^= fingerprint( seat, old ) ^ fingerprint( seat, delta.gain );
			old = delta.gain;
			++revision;
		}
		return result;
	}
	void arrive( Registry& world, uint64_t date, uint32_t i ) {
		const auto& head = requireHead( world, seats.at( i ).entity );
		const auto visit = appointment( date, head );
		if ( !deliver( world, i, {}, reading( head, visit ) ) )
			throw std::runtime_error( "Gas draft delivery failed" );
		schedule( visit.next, i );
	}

public:
	View view() const { return { revision, published }; }
	uint64_t deadline() const { return alarms.empty() ? quiet : alarms.front().due; }
	uint64_t deliveries() const { return calls; }
	uint64_t digest() const { return signature; }
	Entity subscriber( Identity name ) const {
		for ( const auto& s : seats )
			if ( s.name == name )
				return s.entity;
		return {};
	}
	// The weather publisher calls this only when a scheduled time is crossed.
	// A delayed wake reads the last physical value and schedules one successor.
	void wake( Registry& world, uint64_t date ) {
		while ( deadline() <= date && !alarms.empty() ) {
			std::pop_heap( alarms.begin(), alarms.end() );
			const auto i = alarms.back().index;
			alarms.pop_back();
			arrive( world, date, i );
		}
	}
	Reply order( Registry& world, Identity name, Order o, uint64_t date ) {
		if ( o.work == Order::Work::Sense )
			return Reply::failure( Err( Fault::NoAuthority ) );
		for ( uint32_t i = 0; i < seats.size(); ++i )
			if ( seats[i].name == name ) {
				const auto& head = requireHead( world, seats[i].entity );
				return deliver( world, i, o, reading( head, appointment( date, head ) ) );
			}
		return Reply::failure( Err( Fault::UnknownOutlet ) );
	}
	// The same registry is copied with the engine by the audio prepass.
	void stream( Registry& world, const City& city ) {
		const auto& spec = resources::Governor::Warden;
		const auto& data = spec.data;
		if ( !data.stormStep ||
			 !( data.sag >= 0 && data.sag <= 1 && data.serviceAgeHours > 0 && data.holdMps > 0 &&
				data.holdMps < data.upperMps && data.shelter >= 0 && data.shelter <= 1 ) )
			throw std::logic_error( "Invalid governor" );
		const auto count = city.lights.size();
		if ( city.placement.size() != count || city.fixtures.size() != count )
			throw std::logic_error( "Missing gas identity" );
		core::FlatMap<Identity, Entity> available;
		available.reserve( seats.size() );
		for ( auto s : seats )
			available.emplace( s.name, s.entity );
		core::FlatMap<Identity, uint32_t> active;
		active.reserve( count );
		for ( uint32_t slot = 0; slot < count; ++slot ) {
			const auto& where = city.placement.at( slot );
			if ( where.transfer != fixture::Transfer::Dynamic )
				continue;
			if ( !where.key || !active.emplace( Identity{ where.owner, where.key }, slot ).second )
				throw std::logic_error( "Duplicate resident gas placement" );
		}
		for ( auto [key, e] : available )
			if ( !active.contains( key ) && !world.destroy( e ) )
				throw std::logic_error( "Lost service recipient" );
		seats.clear();
		published.clear();
		alarms.clear();
		seats.reserve( active.size() );
		published.reserve( active.size() );
		alarms.reserve( active.size() );
		++revision;
		signature = 0;
		for ( uint32_t slot = 0; slot < count; ++slot ) {
			const auto& site = city.placement[slot];
			if ( site.transfer != fixture::Transfer::Dynamic )
				continue;
			const Identity name{ site.owner, site.key };
			const V3 point = city.lights[slot].xyz;
			const bool underCover = city.shelteredAt( point );
			auto prior = available.find( name );
			Entity e{};
			if ( prior == available.end() ) {
				e = world.create();
				if ( !world.attach( e, Placement{ City::source.data.seed, name.first, name.second } ) )
					throw std::logic_error( "Invalid gas service address" );
				const auto draw = variationFor( e, spec.uuid ).run( Context<fx::Unit>{ world, fx::Unit{} } );
				if ( !draw )
					throw std::logic_error( "Missing gas variant" );
				const auto v = draw.value();
				const float age = data.serviceAgeHours * v.unit( 13 );
				Fettle style{ .23f + .77f * ( age / data.serviceAgeHours ), v.pick( 14, data.stormStep ) };
				const auto saved = history.find( name );
				const Supply supply = saved != history.end() ? saved->second : Supply{};
				if ( !world.attach( e, Regulator{ supply } ) ||
					 !world.attach( e, Lantern{ { &spec, point, style, Housing{ underCover } } } ) )
					throw std::logic_error( "Missing attachment on street head" );
			} else {
				e = prior->second;
				const auto& last = requireHead( world, e );
				if ( !simd_equal( last.mount.state, point ) )
					throw std::logic_error( "Gaslight moved between static pages" );
				if ( last.mount.mutation.underCover != underCover &&
					 !world.replace( e,
									 Lantern{ { &spec, point, last.mount.variant, Housing{ underCover } } } ) )
					throw std::logic_error( "Lost gas housing" );
			}
			seats.push_back( { name, e } );
			published.push_back( { slot, 1 } );
			signature ^= fingerprint( seats.back(), 1 );
			if ( !city.sky.trial )
				arrive( world, city.weatherDate(), uint32_t( seats.size() - 1 ) );
			else if ( !deliver( world, uint32_t( seats.size() - 1 ), {}, {} ) )
				throw std::logic_error( "Lost gas state" );
		}
	}
};
} // namespace orra::gas

namespace game::orra::environment {

struct GasServiceConfig {
	float defaultValve = 1.f;
	float defaultRetainedMantle = 1.f;
	float fettleBaseVibration = 0.23f;
	float fettleAgeVibrationSpan = 0.77f;
	uint32_t ageVariationChannel = 13u;
	uint32_t lagVariationChannel = 14u;

	[[nodiscard]] static ::engine::core::ConfigResult<GasServiceConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		GasServiceConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.defaultValve = r.requireFloat( "default_valve", 0.f, 1.f );
		cfg.defaultRetainedMantle = r.requireFloat( "default_retained_mantle", 0.f, 1.f );
		cfg.fettleBaseVibration = r.requireFloat( "fettle_base_vibration", 0.f, 1.f );
		cfg.fettleAgeVibrationSpan = r.requireFloat( "fettle_age_vibration_span", 0.f, 1.f );
		cfg.ageVariationChannel = r.requireUint( "age_variation_channel", 1u, 1024u );
		cfg.lagVariationChannel = r.requireUint( "lag_variation_channel", 1u, 1024u );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<GasServiceConfig>( std::move( status ).error() );
		return ::engine::core::configOk<GasServiceConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const GasServiceConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<GasServiceConfig>( "Environment/GasService" );
	}
};

} // namespace game::orra::environment
