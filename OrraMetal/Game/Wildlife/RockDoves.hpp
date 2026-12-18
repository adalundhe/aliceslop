#pragma once
#include "Engine/Core/Config.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/City/City.hpp"
#include "Game/City/VariationEffects.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Graphs/Generated/Roost.hpp"
#include "Game/Graphs/Generated/DoveStep.hpp"
#include "Resources/Generated/Bird.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <numbers>
#include <optional>
#include <stdexcept>

namespace game::orra::wildlife {

struct RockDovesConfig {
	// Four territory parities, two authored individuals per territory.
	static constexpr unsigned slotCount = 2 * 2 * 2;
	uint32_t flockCapacity = slotCount;
	float territoryOffsetXCm = 1200.f;
	float territoryOffsetYCm = 1800.f;
	float suspendBelowZCm = -512.f;
	int32_t liftTicks = 19;
	int32_t settleTicks = 27;
	int32_t climbTicks = 58;
	int32_t descentTicks = 65;
	uint32_t retreatStrideTicks = 32u;
	float retreatStepCm = 4.f;
	float cruiseAltitudeBaseCm = 208.f;
	float corridorRadiusCm = 72.f;
	float corridorHeightLitCm = 282.f;
	float corridorHeightDarkCm = 290.f;
	float alertFlightSlew = 0.26f;
	float alertGroundSlew = 0.074f;
	float feedSlew = 0.39f;
	float observerMinZCm = -50.0f;
	float observerMaxZCm = 170.0f;
	float speedLeadLimitCmS = 500.0f;
	float retreatProbePaddingCm = 25.0f;

	[[nodiscard]] static ::engine::core::ConfigResult<RockDovesConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		RockDovesConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.flockCapacity = r.requireUint( "flock_capacity", 1u, slotCount );
		cfg.territoryOffsetXCm = r.requireFloat( "territory_offset_x_cm", 100.f, 5000.f );
		cfg.territoryOffsetYCm = r.requireFloat( "territory_offset_y_cm", 100.f, 5000.f );
		cfg.suspendBelowZCm = r.requireFloat( "suspend_below_z_cm", -5000.f, 500.f );
		cfg.liftTicks = r.requireInt( "lift_ticks", 1, 240 );
		cfg.settleTicks = r.requireInt( "settle_ticks", 1, 240 );
		cfg.climbTicks = r.requireInt( "climb_ticks", 1, 480 );
		cfg.descentTicks = r.requireInt( "descent_ticks", 1, 480 );
		cfg.retreatStrideTicks = r.requireUint( "retreat_stride_ticks", 1u, 240u );
		cfg.retreatStepCm = r.requireFloat( "retreat_step_cm", 0.5f, 50.f );
		cfg.cruiseAltitudeBaseCm = r.requireFloat( "cruise_altitude_base_cm", 50.f, 2000.f );
		cfg.corridorRadiusCm = r.requireFloat( "corridor_radius_cm", 10.f, 500.f );
		cfg.corridorHeightLitCm = r.requireFloat( "corridor_height_lit_cm", 50.f, 1000.f );
		cfg.corridorHeightDarkCm = r.requireFloat( "corridor_height_dark_cm", 50.f, 1000.f );
		cfg.alertFlightSlew = r.requireFloat( "alert_flight_slew", 0.01f, 1.f );
		cfg.alertGroundSlew = r.requireFloat( "alert_ground_slew", 0.005f, 1.f );
		cfg.feedSlew = r.requireFloat( "feed_slew", 0.01f, 1.f );
		cfg.observerMinZCm = r.requireFloat( "observer_min_z_cm", -1000.0f, 0.0f );
		cfg.observerMaxZCm = r.requireFloat( "observer_max_z_cm", 0.0f, 1000.0f );
		cfg.speedLeadLimitCmS = r.requireFloat( "speed_lead_limit_cm_s", 0.0f, 5000.0f );
		cfg.retreatProbePaddingCm = r.requireFloat( "retreat_probe_padding_cm", 0.0f, 1000.0f );
		using enum ::engine::core::ConfigErrorCode;
		if ( cfg.observerMinZCm >= cfg.observerMaxZCm )
			r.fail( RangeViolation, "observer_max_z_cm", "Observer height interval is empty" );

		// Beyond this boundary the western landing can leave the streamed contact set.
		if ( cfg.territoryOffsetXCm >= ::orra::City::block * .25f )
			r.fail( RangeViolation, "territory_offset_x_cm", "West landing outside LOD1 contact coverage" );
		// The existing pose has an 18-tick preparation and 26-tick recovery.
		if ( cfg.liftTicks < 18 )
			r.fail( RangeViolation, "lift_ticks", "Preparation needs at least 18 ticks" );
		if ( cfg.settleTicks <= 26 )
			r.fail( RangeViolation, "settle_ticks", "Recovery ends at tick 26" );
		if ( cfg.descentTicks <= 26 )
			r.fail( RangeViolation, "descent_ticks", "Braking must begin before the final 26 ticks" );
		if ( cfg.cruiseAltitudeBaseCm + 20.f >= std::min( cfg.corridorHeightLitCm, cfg.corridorHeightDarkCm ) )
			r.fail( RangeViolation, "cruise_altitude_base_cm",
					"Cruise height plus individual variation exceeds corridor" );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<RockDovesConfig>( std::move( status ).error() );
		return ::engine::core::configOk<RockDovesConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const RockDovesConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<RockDovesConfig>( "Wildlife/RockDoves" );
	}
};

} // namespace game::orra::wildlife

namespace orra::doves {

using DoveSettings = ::game::orra::wildlife::RockDovesConfig;
inline const DoveSettings& standaloneRockDoves() {
	static const auto standalone = *::engine::core::requireConfigOrThrow(
		DoveSettings::loadDefaultConfig( *::game::orra::runtime::projectRegistry() ) );
	return standalone;
}

// West/East are the low/high ends of an axis-aligned path. On a quay
// their compass directions are south/north. All three share one support.
enum Station : unsigned { West, Grain, East };
inline constexpr float pi = std::numbers::pi_v<float>;

// One short transfer, two foot placements and a gather. The sample
// belongs to this bird. Visitor contact and rain can still preempt it.
struct Retreat {

	unsigned sample = 0;
	float previousCm = 0, originCm = 0, yaw = 0, correction = 0;
	bool positive = true;
	unsigned denied = 0;
	float beat( const DoveSettings& cfg ) const { return float( sample ) / cfg.retreatStrideTicks; }
	float distanceCm( const DoveSettings& cfg ) const {
		return 2 * cfg.retreatStepCm * weather::ramp( .06f, 2.94f, beat( cfg ) );
	}
	float swivel( const DoveSettings& cfg ) const {
		return correction * weather::ramp( .06f, 2.65f, beat( cfg ) );
	}
};

struct Dove {
	uint32_t id = 0;
	std::array<V3, 3> site{};
	std::array<bool, 3> cover{};
	Station from = Grain, to = Grain;
	unsigned age = 0, duration = 0, quiet = 0;
	float heading = 0, turn = 0, phase = 0, glance = 0, alert = 0, feed = 0, wind = 0;
	float roostLight = 0; // Lamplit street birds can feed after dusk.
	bool flyIn = false, flyPast = false, westAtRest = true;
	Retreat retreat{};
	DoveSettings settings{};
	unsigned retreatTicks() const { return 3 * settings.retreatStrideTicks; }

	bool active() const { return from != to; }
	bool stepping() const { return retreat.sample && retreat.sample < retreatTicks(); }
	bool north() const { return site[East].y > site[West].y; }
	bool restWest() const { return cover[West] != cover[East] ? cover[West] : westAtRest; }
	bool pathClear( const City& city, bool positive ) const;
	void ground( const City& city, const graph::Roost::Inputs& in, float speed, float bandCm ) {
		if ( from != Grain || ( in.dusk && !retreat.sample ) || retreat.sample == retreatTicks() )
			return;
		const int axis = north() ? 1 : 0;
		if ( retreat.sample == 0 ) {
			const float before = retreat.previousCm;
			retreat.previousCm =
				in.onStreet && in.hereCm < in.frightCm + bandCm + settings.retreatProbePaddingCm ? in.hereCm
																								 : 0.f;
			if ( !before || !retreat.previousCm || speed <= 0 )
				return;
			const float bearing =
				north() ? ( in.observerWest ? .5f : -.5f ) * pi : ( in.observerWest ? 0.f : pi );
			const float swivel = std::remainder( bearing - heading, 2 * pi );
			const auto choice = graph::DoveStep::evaluate( {
				.speedCmS = speed,
				.closingCmS = ( before - in.hereCm ) * SimulationHz,
				.rangeCm = in.hereCm,
				.frightCm = in.frightCm,
				.bandCm = bandCm,
				.paceSeconds = retreatTicks() * SimulationTick,
				.turnRad = swivel,
				.rainFraction = in.precipitation,
			} );
			const unsigned side = in.observerWest ? 1u : 2u;
			if ( !choice.stepAway || ( retreat.denied & side ) )
				return;
			// The static support won't change under a resident. Probe at
			// most once in either direction, including on a failed attempt.
			if ( !pathClear( city, in.observerWest ) ) {
				retreat.denied |= side;
				return;
			}
			retreat = { 0, 0, site[Grain][axis], heading, swivel, in.observerWest, 0 };
		}
		++retreat.sample;
		site[Grain][axis] =
			retreat.originCm + ( retreat.positive ? 1.f : -1.f ) * retreat.distanceCm( settings );
		heading = retreat.yaw + retreat.swivel( settings );
	}
	float progress() const {
		return active() ? std::clamp( ( float( age ) - settings.liftTicks ) / duration, 0.f, 1.f ) : 0.f;
	}
	float altitude() const {
		if ( !active() )
			return 0;
		const float tick = float( age ) - settings.liftTicks;
		const float up = flyIn ? 1.f : weather::ramp( 0, settings.climbTicks, tick );
		const float down = flyPast ? 1.f : weather::ramp( 0, settings.descentTicks, float( duration ) - tick );
		return up * down * ( settings.cruiseAltitudeBaseCm + float( id % 21 ) );
	}
	// A reversal straddles two legs. Turn in the same lateral direction
	// through their shared endpoint, even as the direction of travel flips.
	float passPhase() const {
		const float tick = float( age ) - settings.liftTicks;
		if ( flyIn && tick < settings.descentTicks )
			return tick / settings.descentTicks;
		return flyPast ? std::max( -1.f, ( tick - duration ) / settings.descentTicks ) : 1.f;
	}
	float turnSense() const { return ( id & 1 ? 1.f : -1.f ) * ( to > from ? 1.f : -1.f ); }
	float passBank() const {
		const float u = passPhase();
		if ( std::abs( u ) >= 1 )
			return 0;
		return ( u < 0 ? turnSense() : -turnSense() ) * ( 1 - u * u ) * ( 1 - u * u );
	}
	float yaw() const {
		if ( !active() )
			return heading;
		const float tick = float( age ) - settings.liftTicks;
		const float incoming =
			flyIn ? 2 * weather::ramp( -settings.descentTicks, settings.descentTicks, tick ) - 1
				  : weather::ramp( 0, .27f, progress() );
		const float outgoing =
			flyPast ? turnSense() * pi *
						  weather::ramp( -settings.descentTicks, settings.descentTicks, tick - duration )
					: 0;
		return heading + turn * incoming + outgoing;
	}
	V3 root( V3 origin = {} ) const {
		V3 p = site[from] - origin;
		// Recover the fractional step after subtracting the render
		// origin. A planted pad must stay fixed on distant streets too.
		if ( retreat.sample && from == Grain ) {
			const int axis = north() ? 1 : 0;
			const float along = ( retreat.positive ? 1.f : -1.f ) * retreat.distanceCm( settings );
			p[axis] += ( 1 - progress() ) * ( along - ( site[Grain][axis] - retreat.originCm ) );
		}
		if ( active() ) {
			float t = progress(), s = weather::ramp( 0, 1, t ), arc = 4 * t * ( 1 - t );
			p += ( site[to] - site[from] ) * s;
			const float side = id & 1 ? 1.f : -1.f;
			float drift = arc * arc * ( side * 12.f + wind );
			const float u = passPhase();
			if ( std::abs( u ) < 1 )
				drift += ( side * 22.f * sinf( pi * u ) - drift ) * ( 1 - u * u );
			if ( north() )
				p.x -= drift;
			else
				p.y += drift;
			p.z += altitude();
		}
		return p;
	}
	void go( Station end, float breezeMps, bool airborne = false ) {
		to = end;
		flyIn = airborne;
		flyPast = false;
		age = airborne ? settings.liftTicks : 0;
		const int axis = north() ? 1 : 0;
		const float run = site[end][axis] - site[from][axis];
		// A short corridor still needs the complete approach and descent.
		const unsigned travel = unsigned( 90.f + .084f * std::abs( run ) ) + id % 7;
		duration = std::max( travel, unsigned( settings.climbTicks + settings.descentTicks ) );
		const float bearing = north() ? ( run > 0.f ? .5f : -.5f ) * pi : ( run > 0.f ? 0.f : pi );
		turn = std::remainder( bearing - heading, 2 * pi );
		wind = std::clamp( breezeMps * 3.f, -10.f, 10.f );
	}
	graph::Roost::Inputs survey( const weather::Climate& sky, V3 feet, float speed,
								 const resources::Bird::Data& species ) const {
		const float rain = cover[Grain] ? 0.f : sky.precipitation();
		const float level = feet.z - site[Grain].z;
		const bool street = level > settings.observerMinZCm && level < settings.observerMaxZCm;
		const bool dusk = sky.daylight < roostLight;
		auto distance = [&]( Station k ) { return street ? simd_distance( site[k].xy, feet.xy ) : 10000.f; };
		const float fright = species.startleCm +
							 species.speedLeadSeconds * std::min( settings.speedLeadLimitCmS, speed ) +
							 float( id % 16 );
		const std::array<float, 3> rangeCm{ distance( West ), distance( Grain ), distance( East ) };
		const unsigned contact = settings.liftTicks + duration;
		return {
			.originSite = from,
			.goalSite = to,
			.westSite = West,
			.grainSite = Grain,
			.eastSite = East,
			.legAge = age,
			.contactAge = contact,
			.checkAge = active() ? contact - settings.descentTicks : 0u,
			.settledAge = contact + settings.settleTicks,
			.passLatched = flyPast,
			.onStreet = street,
			.goalCm = rangeCm[to],
			.travelCm = speed * ( settings.descentTicks + settings.settleTicks ) * SimulationTick,
			.hereCm = rangeCm[from],
			.frightCm = fright,
			.observerWest = north() ? feet.y < site[Grain].y : feet.x < site[Grain].x,
			.precipitation = rain,
			.hereRoof = cover[from],
			.westRoof = cover[West],
			.eastRoof = cover[East],
			.westCm = rangeCm[West],
			.eastCm = rangeCm[East],
			.grainCm = rangeCm[Grain],
			.clearCm = species.landingClearCm,
			.nextQuiet = quiet + 1u,
			.quietLimit = species.quietSeconds * SimulationHz + id % 157,
			.dusk = dusk,
			.preferWest = restWest(),
		};
	}
	// A new territory can already be in rain. Settle the very first pose
	// on an available refuge. A visitor close to the food still triggers
	// the usual launch, including its turn and preparation. Never used
	// for live or remembered birds, even after a change in weather.
	void admit( const City& city, V3 feet, float speed ) {
		if ( city.sky.daylight < roostLight ) {
			from = to = restWest() ? West : East;
			return;
		}
		if ( cover[Grain] || !( cover[West] || cover[East] ) )
			return;
		const auto in =
			survey( city.climate( site[Grain], false ), feet, speed, resources::Bird::RockDove.data );
		if ( in.hereCm < in.frightCm )
			return;
		const auto plan = graph::Roost::evaluate( in );
		const float refugeCm = plan.nextSite == West ? in.westCm : in.eastCm;
		if ( plan.launch && plan.nextSite <= East && cover[plan.nextSite] && refugeCm >= in.frightCm )
			from = to = Station( plan.nextSite );
	}
	void advance( const City& city, V3 feet, float speed, const resources::Bird::Data& species ) {
		const auto sky = city.climate( site[Grain], false );
		auto in = survey( sky, feet, speed, species );
		const float watch = 1.f - weather::ramp( in.frightCm, in.frightCm + species.watchBandCm, in.hereCm );
		alert += ( ( active() ? 1.f : watch ) - alert ) *
				 ( active() ? settings.alertFlightSlew : settings.alertGroundSlew );
		// A rapid reach follows a pause. Daylight changes the interval,
		// never the speed of the bill's return or the clock of the wings.
		const float period =
			species.feedingSeconds + .15f * ( id % 5 ) + species.nightDelaySeconds * ( 1.f - sky.daylight );
		phase += SimulationTick;
		if ( phase >= period )
			phase -= period;
		const float cycle = 2 * pi * phase / period;
		glance = .38f * sinf( cycle ) + .13f * sinf( cycle * 3 );
		const float target =
			( weather::ramp( .18f, .36f, phase ) - weather::ramp( .389f, .62f, phase ) ) * ( 1.f - alert ) *
			( from == Grain && !active() && !stepping() && !in.dusk ? 1.f - in.precipitation : 0.f );
		feed += ( target - feed ) * settings.feedSlew;
		// The filters above see the previous leg. A flight decision sees
		// the new age, before any station changes.
		if ( active() )
			in.legAge = ++age;
		const auto plan = graph::Roost::evaluate( in );
		if ( !active() && !plan.launch )
			ground( city, in, speed, species.watchBandCm );
		if ( plan.sampleApproach )
			flyPast = plan.blocked;
		if ( plan.pivot || plan.land ) {
			heading = std::remainder( yaw(), 2 * pi );
			from = to;
			// We reached an end of the corridor. The unoccupied grain
			// mark can now be used again at its authored coordinate.
			if ( retreat.sample )
				site[Grain][north() ? 1 : 0] = retreat.originCm;
			retreat = {};
		}
		if ( plan.land ) {
			flyIn = flyPast = false;
			age = duration = quiet = 0;
			turn = wind = 0;
		}
		if ( plan.countQuiet )
			++quiet;
		if ( plan.resetQuiet )
			quiet = 0;
		if ( plan.launch || plan.pivot ) {
			if ( plan.nextSite > East || plan.nextSite == from )
				throw std::logic_error( "Invalid roost destination" );
			// Read shelter over the leg only when launching. A roof over a
			// receiving perch does not imply still air over the open crossing.
			const auto end = Station( plan.nextSite );
			const V3 flow =
				roostLight > 0 ? city.climate( .5f * ( site[from] + site[end] ) ).windMps : sky.windMps;
			go( end, north() ? -flow.x : flow.y, plan.pivot );
		}
	}
};

// Identity is the entity handle. The stable site id remains content data.
// Forward the observation to memory, then the active decision component.
// No receiver writes through its requirements. Only the owner can publish.
// The feeding territory and the member within the pair identify a
// bird. Replacement at a territory boundary does not use the entity index.
struct Morph {
	float scale = 1, blue = 1, warm = 1, density = 1;
	static Morph make( const Variation& v ) {
		const bool red = v.pick( 0x420, 7 ) == 0;
		return { .96f + .08f * v.unit( 0x421 ), red ? .69f : .95f + .14f * v.unit( 0x422 ),
				 red ? 1.43f : .81f + .18f * v.unit( 0x423 ), .68f + .50f * v.unit( 0x424 ) };
	}
};
struct PlumageHistory {
	uint32_t landings = 0;
	float soil = 0;
};
using BirdInstance = Instance<resources::Bird::Data, Dove, Morph, PlumageHistory>;
struct Memory;
struct Instinct;
struct Air {
	const City& city;
};
enum class Fault { MissingState, InvalidObservation };
struct Change {
	std::optional<BirdInstance> next{};
	bool integrated = false;
};
struct Observe {
	using Receivers = Components<Memory, Instinct>;
	using Reply = Change;
	using Error = Fault;
	using Services = Air;
	V3 feet;
	float speed;
	unsigned samples;
	Reply initial() const { return {}; }
};

struct Memory {
	BirdInstance instance;
	auto receive( const Observe&, const Change& ) const {
		return fx::defer<Change, Fault, Air>( [value = instance]( const Air& ) {
			using Result = fx::Result<Change, Fault>;
			if ( !value.base || !value.state.id )
				return Result::failure( Fault::MissingState );
			return Result::success( Change{ value, false } );
		} );
	}
};

struct Instinct {
	auto receive( const Observe& in, const Change& prior ) const {
		return fx::defer<Change, Fault, Air>( [in, prior]( const Air& air ) {
			using Result = fx::Result<Change, Fault>;
			if ( !prior.next || !prior.next->base || !prior.next->state.id )
				return Result::failure( Fault::MissingState );
			if ( !std::isfinite( in.speed ) || !std::isfinite( simd_length_squared( in.feet ) ) ||
				 in.samples > SimulationHz || in.speed < 0 )
				return Result::failure( Fault::InvalidObservation );
			auto next = *prior.next;
			for ( unsigned k = 0; k < in.samples; ++k ) {
				const bool flight = next.state.active();
				next.state.advance( air.city, in.feet, in.speed, next.base->data );
				if ( flight && !next.state.active() ) {
					// Soil on the feet is exchanged at landings only. The artistic
					// transfer coefficient is not a measured feather absorption rate.
					auto& wear = next.mutation;
					++wear.landings;
					const auto surface = air.city.climate( next.state.site[next.state.from] );
					wear.soil = std::clamp( .56f * wear.soil + .12f + .26f * surface.rain, 0.f, 1.f );
				}
			}
			return Result::success( Change{ next, true } );
		} );
	}
};

// Presence enables the articulated draw packet, independent of flight.
struct Feathering {
	float extent = 1;
};

// The old crossing hash still fixes each lamplit lane. Rank seven adjacent
// owners before allocating the two feeding territories in their district.
// The order depends on construction and stable seeds, never on entry order.
struct Habitat {
	using Use = City::Use;
	static constexpr int halfX = StaticTile::halfWidth / City::source.data.parcelMetres;
	static constexpr int halfY = StaticTile::halfDepth / City::source.data.parcelMetres;
	static constexpr int width = 7;
	static_assert( ( 2 * halfX - 1 ) % width == 0 );
	static uint32_t address( int x, int y ) { return uint32_t( ( x + halfX ) * ( 2 * halfY ) + y + halfY ); }
	static uint32_t lane( int x, int y ) {
		const uint32_t h = uint32_t( x ) * 0x5bf03635u ^ uint32_t( y ) * 0x68331da4u;
		return ( h ^ ( h >> 16 ) ) * 0x85ebca6bu;
	}
	static auto traits( int x, int y ) {
		return Variation::at( resources::Bird::RockDove.uuid, StaticTile::source.data.seed, address( x, y ),
							  3 );
	}
	static uint64_t rank( int x, int y ) {
		const auto use = City::landUse( x, y );
		const bool old = lane( x, y ) % 7 < 2;
		// Shared sheltered crossings, transhipment ends, green walks,
		// through courts and open galleries compete with ordinary streets.
		const unsigned tier = use == Use::Chapel && old ? 0
							  : use == Use::Quay		? ( City::reach( x, y ).left > 0 ? 1 : 3 )
							  : use == Use::Cemetery	? 2
							  : use == Use::Court		? 3
							  : use == Use::Chapel		? 4
							  : old						? 5
														: 6;
		return ( uint64_t( tier ) << 32 ) | traits( x, y ).word( 0x431 );
	}
	static bool admits( int x, int y ) {
		if ( x <= -halfX || x >= halfX || y <= -halfY || y >= halfY )
			return false;
		const auto key = rank( x, y );
		if ( ( key >> 32 ) == 6 )
			return false;
		const int first = x - ( x + halfX - 1 ) % width;
		unsigned ahead = 0;
		for ( int i = first; i < first + width; ++i ) {
			if ( i == x )
				continue;
			const auto other = rank( i, y );
			if ( ( other < key || ( other == key && i < x ) ) && ++ahead == 2 )
				return false;
		}
		return true;
	}
	static void layout( Dove& b, int x, int y, unsigned i ) {
		const auto use = City::landUse( x, y );
		const auto h = lane( x, y );
		const V3 corner{ x * City::block, y * City::block, 0 };
		const bool loft = use == Use::Chapel && h % 7 >= 2;
		if ( use != Use::Cemetery && use != Use::Court && use != Use::Quay && !loft ) {
			const V3 mark =
				corner + V3{ float( h % 67 ) + 52.f * i, 108.f + 112 * i + float( ( h >> 8 ) % 19 ), 0 };
			b.site = { mark - V3{ 927, 0, 0 }, mark + V3{ 416, 0, 0 }, mark + V3{ 1142, 0, 0 } };
			return;
		}
		const auto v = traits( x, y );
		b.roostLight = .09f + .16f * v.unit( 0x432 ) + .003f * i;
		b.westAtRest = v.pick( 0x434, 2 ) != 0;
		const float s = i ? -60.f : 60.f;
		const float shift = float( int( v.pick( 0x433, 69, i ) ) - 34 );
		auto line = [&]( V3 centre, V3 axis, float back, float ahead ) {
			const V3 p = corner + centre;
			b.site = { p - axis * back, p + axis * shift, p + axis * ahead };
		};
		if ( use == Use::Quay ) {
			const auto water = City::reach( x, y );
			// A closed bank has 15.5 cm of coping and up to 48 cm of
			// swept silt. Preserve the whole 72 cm free flight corridor.
			line( V3{ water.west - ( water.left > 0 ? 204.f : 180.f ) - s, 2680, 0 }, V3{ 0, 1, 0 }, 1210,
				  810 );
		} else if ( use == Use::Court ) {
			const auto c = City::courtCentre( x, y );
			line( V3{ c.x, c.y + s, 0 }, V3{ 1, 0, 0 }, 1040, 1040 );
		} else if ( loft ) {
			line( V3{ 3030, 3370 + s, 384 }, V3{ 1, 0, 0 }, 610, 600 );
		} else {
			line( V3{ 2110, 2570 + s, 0 }, V3{ 1, 0, 0 }, 900, 1270 );
		}
	}
	// Check the exact axial lane against movement and the immutable metre
	// index. A parapet, glazed leaf or physical brace need not be a wall.
	static bool clear( const City& city, Dove& bird ) {
		const V3 a = bird.site[West], b = bird.site[East];
		const float radius = bird.settings.corridorRadiusCm;
		const float height =
			bird.roostLight > 0 ? bird.settings.corridorHeightLitCm : bird.settings.corridorHeightDarkCm;
		auto centre = []( const City::Parcel& page, const City::Boundary& bound ) {
			return V2{ page.x * City::block, page.y * City::block } + bound.centre.xy;
		};
		for ( unsigned k = West; k <= East; ++k ) {
			const V3 p = bird.site[k];
			if ( city.floor( p ) != p.z || !city.room( p, radius, height ) )
				return false;
			// The height field alone also returns street level over a basin.
			// Require a published landing surface, including the toes.
			bool support = false;
			city.forEachBoundary(
				StaticTile::at( p.xy ), [&]( const City::Parcel& page, uint32_t, const City::Boundary& bound ) {
					if ( ( bound.matter == City::Matter::Stone || bound.matter == City::Matter::Wood ) &&
						 std::abs( bound.centre.z + bound.half.z - p.z ) < .125f &&
						 simd_all( simd_abs( centre( page, bound ) - p.xy ) + 10.f <= bound.half.xy ) )
						support = true;
				} );
			if ( !support )
				return false;
			bird.cover[k] = city.shelteredAt( p );
		}
		if ( simd_distance( city.travel( a, b, radius, height ), b ) >= .1f )
			return false;
		const V2 low = a.xy - radius, high = b.xy + radius;
		const auto first = StaticTile::at( low ), last = StaticTile::at( high );
		bool free = true;
		for ( int y = first.y; free && y <= last.y; ++y )
			for ( int x = first.x; free && x <= last.x; ++x )
				city.forEachBoundary(
					StaticTile{ x, y }, [&]( const City::Parcel& page, uint32_t, const City::Boundary& bound ) {
						if ( bound.centre.z + bound.half.z <= a.z + .125f ||
							 bound.centre.z - bound.half.z >= a.z + height )
							return;
						const V2 c = centre( page, bound );
						if ( simd_all( c + bound.half.xy > low ) && simd_all( c - bound.half.xy < high ) )
							free = false;
					} );
		return free;
	}
	// One street bird may use a second patch beyond a roofed crossing.
	// Require cover over the centre and four corners, then validate the
	// whole reach once. Misses leave the public lane untouched. The other
	// member and the specialised habitats keep their original marks.
	static bool crossing( const City& city, Dove& bird, int x, int y, unsigned member ) {
		if ( member != 1 || bird.roostLight > 0 )
			return false;
		// A single retreat stays below 5 m with at least 128 travel
		// samples, long enough for the separate climb and descent.
		const V3 along{ 455.f + float( traits( x, y ).pick( 0x435, 31, member ) ), 0, 0 };
		const float laneY = bird.site[Grain].y - 96.f;
		// Even at the outermost probe x + 2 strides <= 3670 cm.
		// The next street's nearest western landing is at 4073 cm.
		for ( int dx = 2200; dx <= 2700; dx += 100 ) {
			const V3 p{ x * City::block + dx, laneY, 0 };
			if ( !city.shelteredAt( p ) || !city.shelteredAt( p + V3{ -65, -65, 0 } ) ||
				 !city.shelteredAt( p + V3{ -65, 65, 0 } ) || !city.shelteredAt( p + V3{ 65, -65, 0 } ) ||
				 !city.shelteredAt( p + V3{ 65, 65, 0 } ) )
				continue;
			auto reach = bird;
			reach.site = { p, p + along, p + 2.f * along };
			if ( !clear( city, reach ) || !reach.cover[West] || reach.cover[Grain] || reach.cover[East] )
				return false;
			bird = reach;
			return true;
		}
		return false;
	}
};

// Only on admission to the gait, re-use the same floor, toe support,
// stepped ceiling and full swept lane checks at the candidate mark.
inline bool Dove::pathClear( const City& city, bool positive ) const {
	auto proposed = *this;
	proposed.site[Grain][north() ? 1 : 0] += ( positive ? 2.f : -2.f ) * settings.retreatStepCm;
	return Habitat::clear( city, proposed ) && proposed.cover == cover;
}

// At most four nearby territories, each with a stable pair. Position is
// indexed in world cm. The half-parcel renderer rebase cannot change a key.
struct Flock {
	static constexpr size_t capacity = DoveSettings::slotCount;

	DoveSettings settings;
	Flock() : settings( standaloneRockDoves() ) {}
	explicit Flock( ::engine::core::ConfigRegistry& registry )
		: settings( *::engine::core::requireConfigOrThrow( DoveSettings::loadDefaultConfig( registry ) ) ) {}
	std::array<Entity, capacity> birds{};
	std::array<size_t, capacity> active{};
	size_t count = 0;
	double remaining = 0;
	bool suspended = false;
	int west = 10000, south = 10000;
	const Dove& state( const Registry& world, size_t i ) const {
		const auto* memory = world.get<Memory>( birds.at( i ) );
		if ( !memory )
			throw std::logic_error( "Missing roost memory" );
		return memory->instance.state;
	}
	void place( Registry& world, size_t i, Dove value, PlumageHistory wear = {} ) {
		value.settings = settings;
		auto& entity = birds.at( i );
		if ( world.alive( entity ) )
			world.destroy( entity );
		entity = {};
		if ( !value.id )
			return;
		auto fresh = world.create();
		try {
			const uint64_t pair = value.id - 1u;
			if ( !world.attach<Placement>( fresh,
										   Placement{ StaticTile::source.data.seed, pair / 2, 1 + pair % 2 } ) )
				throw std::logic_error( "Missing territory" );
			const auto result = variationFor( fresh, resources::Bird::RockDove.uuid )
									.run( Context<fx::Unit>{ world, fx::Unit{} } );
			if ( !result )
				throw std::logic_error( "Missing plumage" );
			auto traits = Morph::make( result.value() );
			if ( !world.attach<Memory>(
					 fresh, Memory{ BirdInstance{ &resources::Bird::RockDove, value, traits, wear } } ) ||
				 !world.attach<Instinct>( fresh, Instinct{} ) ||
				 !world.attach<Feathering>( fresh, Feathering{} ) )
				throw std::logic_error( "Incomplete bird attachment" );
		} catch ( ... ) {
			world.destroy( fresh );
			throw;
		}
		entity = fresh;
	}

private:
	// A single crossing swaps each outgoing parity slot with its opposite.
	// Keep the last occupant's local clock and wear by value. No receivers,
	// render history, resource pointers or city pages remain attached.
	struct Rest {
		Dove state{};
		PlumageHistory wear{};
		double fraction = 0;
	};
	std::array<Rest, capacity> resting{};

	// Only a territory crossing needs a provisional set. Keep every old
	// entity alive until the new receivers all return a valid reply.
	void retire( Registry& world, const Flock& retained ) const {
		for ( size_t i = 0; i < capacity; ++i )
			if ( birds[i] && birds[i] != retained.birds[i] )
				world.destroy( birds[i] );
	}
	template <class Deliver>
	void withTerritory( Registry& world, const City& city, V3 feet, float speed, Deliver deliver ) {
		if ( !std::isfinite( simd_length_squared( feet ) ) || std::abs( feet.x ) > City::width * .5f ||
			 std::abs( feet.y ) > City::depth * .5f )
			throw std::invalid_argument( "Invalid wildlife observer" );
		// Below the second flight's landing the surface is sealed. Keep
		// memory and the fractional interval, with no delivery or posing.
		if ( feet.z < settings.suspendBelowZCm ) {
			suspended = true;
			return;
		}
		const int first = int( floorf( ( feet.x - settings.territoryOffsetXCm ) / City::block ) );
		const int low = int( floorf( ( feet.y - settings.territoryOffsetYCm ) / City::block ) );
		if ( west == first && south == low ) {
			deliver( *this );
			suspended = false;
			return;
		}
		Flock proposed = *this;
		try {
			proposed.build( world, city, first, low, feet, speed );
			deliver( proposed );
		} catch ( ... ) {
			proposed.retire( world, *this );
			throw;
		}
		retire( world, proposed );
		proposed.suspended = false;
		*this = proposed;
	}
	void build( Registry& world, const City& city, int first, int low, V3 feet, float speed ) {
		bool needClock = !count;
		size_t admitted = 0;
		for ( int x = first; x <= first + 1; ++x )
			for ( int y = low; y <= low + 1; ++y ) {
				const bool territory = Habitat::admits( x, y );
				const unsigned base = ( unsigned( x ) & 1 ) * 4 + ( unsigned( y ) & 1 ) * 2;
				for ( unsigned i = 0; i < 2; ++i ) {
					const auto slot = base + i;
					// Keep the same parity slots and IDs under a smaller population budget.
					const bool selected = territory && admitted < settings.flockCapacity;
					const uint32_t id = selected ? 2 * Habitat::address( x, y ) + 1 + i : 0;
					Rest outgoing{};
					if ( birds[slot] ) {
						const auto* old = world.get<Memory>( birds[slot] );
						if ( !old )
							throw std::logic_error( "Lost departing roost" );
						if ( old->instance.state.id == id ) {
							++admitted;
							continue;
						}
						outgoing = { old->instance.state, old->instance.mutation, remaining };
						birds[slot] = {};
					}
					auto& last = resting[slot];
					Dove bird{};
					bird.settings = settings;
					bool ready = false;
					if ( selected ) {
						if ( last.state.id == id ) {
							// Revalidate the exact saved reach, including a flight in progress.
							bird = last.state;
							ready = Habitat::clear( city, bird );
						} else {
							Habitat::layout( bird, x, y, i );
							ready = Habitat::crossing( city, bird, x, y, i ) || Habitat::clear( city, bird );
						}
					}
					if ( !ready ) {
						if ( outgoing.state.id )
							last = outgoing;
						continue;
					}
					++admitted;
					if ( last.state.id == id ) {
						place( world, slot, bird, last.wear );
						if ( needClock ) {
							remaining = last.fraction;
							needClock = false;
						}
						last = {};
					} else {
						bird.id = id;
						bird.phase = .013f * ( id % 107 );
						bird.heading = ( i ? -.89f : .28f ) + ( bird.north() ? .5f * pi : 0.f );
						bird.admit( city, feet, speed );
						place( world, slot, bird );
					}
					if ( outgoing.state.id )
						last = outgoing;
				}
			}
		count = 0;
		for ( size_t i = 0; i < capacity; ++i )
			if ( world.alive( birds[i] ) )
				active[count++] = i;
		if ( !count )
			remaining = 0;
		west = first;
		south = low;
	}

public:
	void locate( Registry& world, const City& city, V3 feet ) {
		withTerritory( world, city, feet, 0.f, []( Flock& ) {} );
	}
	// A wake or relocation updates membership. Empty territories have no
	// animation work. Integrate local elapsed time once per observation.
	void observeTicks( Registry& world, const City& city, V3 feet, float speed, unsigned count ) {
		deliverSpan( world, city, feet, speed, SimulationSpan::ticks( count ) );
	}
	void observe( Registry& world, const City& city, V3 feet, float speed, double seconds ) {
		deliverSpan( world, city, feet, speed, SimulationSpan::seconds( seconds ) );
	}

private:
	void deliverSpan( Registry& world, const City& city, V3 feet, float speed, SimulationSpan span ) {
		if ( !std::isfinite( speed ) )
			throw std::invalid_argument( "Invalid bird observation" );
		if ( span.empty() )
			return;
		withTerritory( world, city, feet, std::abs( speed ),
					   [&]( Flock& pending ) { pending.advance( world, city, feet, speed, span ); } );
	}
	void advance( Registry& world, const City& city, V3 feet, float speedCmPerSec, SimulationSpan span ) {
		if ( !count )
			return;
		const auto samples = span.split( remaining );
		const Observe message{ feet, std::abs( speedCmPerSec ), samples.ticks };
		if ( !message.samples ) {
			remaining = samples.remainder;
			return;
		}
		const Air services{ city };
		const Context<Air> context{ world, services };
		std::array<Change, capacity> replies{};
		if ( !jobs::parallelFor( count, 4, [&]( size_t k ) {
				 auto result = birds[active[k]].send( message ).run( context );
				 if ( result )
					 replies[k] = result.value();
			 } ) )
			throw std::runtime_error( "Interrupted roost delivery" );
		// Validate the whole set before the first mutation. A detached
		// behaviour is never mistaken for a stationary, simulated bird.
		for ( size_t k = 0; k < count; ++k )
			if ( !replies[k].integrated || !replies[k].next )
				throw std::logic_error( "Undelivered roost observation" );
		for ( size_t k = 0; k < count; ++k )
			if ( !world.replace<Memory>( birds[active[k]], Memory{ *replies[k].next } ) )
				throw std::logic_error( "Lost roost during commit" );
		remaining = samples.remainder;
	}

public:
	uint64_t digest( const Registry& world ) const {
		uint64_t key = 14695981039346656037ull;
		auto add = [&]( uint32_t v ) { key = ( key ^ v ) * 1099511628211ull; };
		SimulationSpan::hashFraction( remaining, add );
		add( unsigned( west ) );
		add( unsigned( south ) );
		if ( suspended )
			add( 0x53555350u );
		for ( size_t j = 0; j < count; ++j ) {
			const size_t slot = active[j];
			const auto& b = state( world, slot );
			const auto* base = world.get<Memory>( birds[slot] )->instance.base;
			if ( !base )
				throw std::logic_error( "Missing bird resource" );
			for ( auto octet : base->uuid.bytes )
				add( octet );
			add( unsigned( slot ) );
			add( b.id );
			const auto& r = b.retreat;
			if ( r.sample || r.previousCm || r.denied ) {
				add( 0x53544550u );
				add( r.sample );
				add( r.positive );
				add( r.denied );
				for ( float f : { r.previousCm, r.originCm, r.yaw, r.correction } )
					add( std::bit_cast<uint32_t>( f ) );
			}
			if ( b.roostLight > 0 ) {
				add( std::bit_cast<uint32_t>( b.roostLight ) );
				add( b.westAtRest );
			}
			const auto& individual = world.get<Memory>( birds[slot] )->instance;
			for ( float f : { individual.variant.scale, individual.variant.blue, individual.variant.warm,
							  individual.variant.density, individual.mutation.soil } )
				add( std::bit_cast<uint32_t>( f ) );
			add( individual.mutation.landings );
			const auto* plumage = world.get<Feathering>( birds[slot] );
			add( plumage ? std::bit_cast<uint32_t>( plumage->extent ) : 0 );
			add( world.get<Instinct>( birds[slot] ) != nullptr );
			for ( unsigned k = West; k <= East; ++k ) {
				for ( float v : { b.site[k].x, b.site[k].y, b.site[k].z } )
					add( std::bit_cast<uint32_t>( v ) );
				add( b.cover[k] );
			}
			for ( auto u : { unsigned( b.from ), unsigned( b.to ), b.age, b.duration, b.quiet } )
				add( u );
			add( unsigned( b.flyIn ) | unsigned( b.flyPast ) << 1 );
			for ( float v : { b.heading, b.turn, b.phase, b.glance, b.alert, b.feed, b.wind } )
				add( std::bit_cast<uint32_t>( v ) );
		}
		return key;
	}
};
} // namespace orra::doves
