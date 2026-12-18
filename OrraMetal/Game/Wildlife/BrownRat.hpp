#pragma once
#include "Engine/Core/Config.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/City/City.hpp"
#include "Game/Graphs/Generated/Forage.hpp"
#include "Resources/Generated/Rodent.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/City/VariationEffects.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <numbers>
#include <optional>
#include <stdexcept>

namespace game::orra::wildlife {

struct BrownRatConfig {
	float trackBendCm = 16.f;
	float trackEscapeCm = 42.f;
	float trackMarginCm = 30.f;
	float trackClearanceCm = 16.f;
	float runMinCm = 150.f;
	float runMaxCm = 190.f;
	float wakeRadiusCm = 1270.f;
	float keepRadiusCm = 1520.f;
	float probeRecheckCm = 96.f;
	float holdDistanceCm = 700.f;
	float dartStepCm = 6.6f;
	float returnStepCm = 5.3f;
	float coatWetRate = 0.023f;
	float coatDryRate = 0.002f;
	float driveSlew = 0.24f;
	float lowCmSlew = 0.20f;
	float surfaceWakeHeightCm = 88.0f;
	float deepWakeHeightCm = 82.0f;
	float keepHeightCm = 180.0f;
	float observerHeightCm = 65.0f;
	float blockedAheadCm = 67.0f;
	float blockedSideCm = 46.0f;
	float daylightDelayGain = 0.62f;

	[[nodiscard]] static ::engine::core::ConfigResult<BrownRatConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		BrownRatConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.trackBendCm = r.requireFloat( "track_bend_cm", 2.f, 100.f );
		cfg.trackEscapeCm = r.requireFloat( "track_escape_cm", 5.f, 300.f );
		cfg.trackMarginCm = r.requireFloat( "track_margin_cm", 5.f, 200.f );
		cfg.trackClearanceCm = r.requireFloat( "track_clearance_cm", 4.f, 100.f );
		cfg.runMinCm = r.requireFloat( "run_min_cm", 20.f, 1000.f );
		cfg.runMaxCm = r.requireFloat( "run_max_cm", 20.f, 1000.f );
		cfg.wakeRadiusCm = r.requireFloat( "wake_radius_cm", 100.f, 5000.f );
		cfg.keepRadiusCm = r.requireFloat( "keep_radius_cm", 100.f, 5000.f );
		cfg.probeRecheckCm = r.requireFloat( "probe_recheck_cm", 5.f, 1000.f );
		cfg.holdDistanceCm = r.requireFloat( "hold_distance_cm", 50.f, 3000.f );
		cfg.dartStepCm = r.requireFloat( "dart_step_cm", 1.f, 40.f );
		cfg.returnStepCm = r.requireFloat( "return_step_cm", 1.f, 40.f );
		cfg.coatWetRate = r.requireFloat( "coat_wet_rate", 0.0001f, 1.f );
		cfg.coatDryRate = r.requireFloat( "coat_dry_rate", 0.0001f, 1.f );
		cfg.driveSlew = r.requireFloat( "drive_slew", 0.01f, 1.f );
		cfg.lowCmSlew = r.requireFloat( "low_cm_slew", 0.01f, 1.f );
		cfg.surfaceWakeHeightCm = r.requireFloat( "surface_wake_height_cm", 1.0f, 500.0f );
		cfg.deepWakeHeightCm = r.requireFloat( "deep_wake_height_cm", 1.0f, 500.0f );
		cfg.keepHeightCm = r.requireFloat( "keep_height_cm", 1.0f, 1000.0f );
		cfg.observerHeightCm = r.requireFloat( "observer_height_cm", 1.0f, 500.0f );
		cfg.blockedAheadCm = r.requireFloat( "blocked_ahead_cm", 1.0f, 1000.0f );
		cfg.blockedSideCm = r.requireFloat( "blocked_side_cm", 1.0f, 1000.0f );
		cfg.daylightDelayGain = r.requireFloat( "daylight_delay_gain", 0.0f, 10.0f );
		using enum ::engine::core::ConfigErrorCode;
		if ( cfg.keepHeightCm <= std::max( cfg.deepWakeHeightCm, cfg.surfaceWakeHeightCm ) )
			r.fail( RangeViolation, "keep_height_cm", "Retention must cover both wake heights" );

		if ( cfg.runMinCm > cfg.runMaxCm )
			r.fail( RangeViolation, "run_max_cm", "Track minimum exceeds maximum" );
		if ( cfg.keepRadiusCm < cfg.wakeRadiusCm )
			r.fail( RangeViolation, "keep_radius_cm", "Retention must cover the wake radius" );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<BrownRatConfig>( std::move( status ).error() );
		return ::engine::core::configOk<BrownRatConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const BrownRatConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<BrownRatConfig>( "Wildlife/BrownRat" );
	}
};

} // namespace game::orra::wildlife

namespace orra::rats {

using RatSettings = ::game::orra::wildlife::BrownRatConfig;
inline const RatSettings& standaloneBrownRat() {
	static const auto standalone = *::engine::core::requireConfigOrThrow(
		RatSettings::loadDefaultConfig( *::game::orra::runtime::projectRegistry() ) );
	return standalone;
}

inline constexpr float pi = std::numbers::pi_v<float>;
using Species = resources::Rodent::Data;
inline constexpr auto& brown = resources::Rodent::BrownRat;

struct Station {
	V3 point;
	float yaw;
	V3 forward() const { return { cosf( yaw ), sinf( yaw ), 0 }; }
	V3 left() const { return { -sinf( yaw ), cosf( yaw ), 0 }; }
	V3 at( float x, float y, float z ) const { return point + x * forward() + y * left() + V3{ 0, 0, z }; }
};

// A food patch and a wall-side refuge. Turns follow the bend rather
// than turning in place. Evaluate entirely in cm relative to the food.
struct Track {

	V3 food{};
	float run = 0;
	RatSettings settings{};
	uint32_t key() const { return StaticTile::at( food.xy ).index() + 1; }
	float leg() const { return settings.trackEscapeCm + run + pi * settings.trackBendCm; }
	float toCorner( float t ) const {
		const float arc = .5f * pi * settings.trackBendCm;
		return std::min( std::max( settings.trackEscapeCm - t, t - settings.trackEscapeCm - arc ),
						 std::max( settings.trackEscapeCm + arc + run - t, t - leg() ) );
	}
	Station sample( float cm ) const {
		const float length = leg();
		if ( cm < 0 )
			cm += 2 * length;
		if ( cm >= 2 * length )
			cm -= 2 * length;
		const bool back = cm >= length;
		const float t = back ? cm - length : cm;
		// The first straight crosses toward the wall. Two quarter turns
		// put the long axis outside the approaching visitor's foot line.
		const float arc = .5f * pi * settings.trackBendCm;
		Station p{};
		if ( t <= settings.trackEscapeCm ) {
			p = Station{ V3{ 0, t, 0 }, .5f * pi };
		} else if ( t <= settings.trackEscapeCm + arc ) {
			const float v = ( t - settings.trackEscapeCm ) / settings.trackBendCm;
			p = Station{ V3{ settings.trackBendCm * ( 1 - cosf( v ) ),
							 settings.trackEscapeCm + settings.trackBendCm * sinf( v ), 0 },
						 .5f * pi - v };
		} else if ( t <= settings.trackEscapeCm + arc + run ) {
			p = Station{ V3{ settings.trackBendCm + t - settings.trackEscapeCm - arc,
							 settings.trackEscapeCm + settings.trackBendCm, 0 },
						 0 };
		} else {
			const float v = ( t - settings.trackEscapeCm - arc - run ) / settings.trackBendCm;
			p = Station{ V3{ settings.trackBendCm + run + settings.trackBendCm * sinf( v ),
							 settings.trackEscapeCm + settings.trackBendCm * cosf( v ), 0 },
						 -v };
		}
		if ( back )
			return Station{ V3{ run + 2 * settings.trackBendCm, settings.trackEscapeCm, 0 } - p.point,
							p.yaw + pi };
		return p;
	}
	V3 low() const {
		return food + V3{ -settings.trackMarginCm, -settings.trackBendCm - settings.trackMarginCm, 0 };
	}
	V3 high() const {
		return food + V3{ run + 2 * settings.trackBendCm + settings.trackMarginCm,
						  settings.trackEscapeCm + settings.trackBendCm + settings.trackMarginCm,
						  settings.trackClearanceCm };
	}
	// The footprint, turns, head and trailing tail must fit on one level
	// support. Fail closed on an unloaded page, a stair, a hole, or water.
	bool clear( const City& city ) const {
		if ( !( run >= settings.runMinCm && run <= settings.runMaxCm ) )
			return false;
		const V3 lo = low(), hi = high();
		const V3 end{ hi.x, hi.y, lo.z };
		for ( V3 p : { lo, end, V3{ lo.x, hi.y, lo.z }, V3{ hi.x, lo.y, lo.z }, food } )
			if ( city.floor( p ) != lo.z || !city.room( p, 1, settings.trackClearanceCm ) )
				return false;
		const auto first = StaticTile::at( lo.xy ), last = StaticTile::at( hi.xy );
		bool floor = false, open = true;
		for ( int y = first.y; open && y <= last.y; ++y )
			for ( int x = first.x; open && x <= last.x; ++x )
				city.forEachBoundary( StaticTile{ x, y }, [&]( const City::Parcel& page, uint32_t,
															   const City::Boundary& b ) {
					const V3 c = b.centre + V3{ page.x * City::block, page.y * City::block, 0 };
					const V3 a = c - b.half, d = c + b.half;
					if ( b.matter == City::Matter::Stone && d.z == lo.z && simd_all( a.xy <= lo.xy ) &&
						 simd_all( d.xy >= hi.xy ) )
						floor = true;
					if ( d.z > lo.z && a.z < hi.z && simd_all( d.xy >= lo.xy ) && simd_all( a.xy <= hi.xy ) )
						open = false;
				} );
		return floor && open;
	}
	static std::optional<Track> near( V3 feet, const RatSettings& settings = standaloneBrownRat() ) {
		const bool deep = std::abs( feet.z + 1024.f ) < settings.deepWakeHeightCm;
		if ( !deep && std::abs( feet.z ) > settings.surfaceWakeHeightCm )
			return {};
		// Keep the authored food anchors and seed even when a wider wake
		// disk crosses the parcel seam. Only visit cells whose jittered
		// marker can lie within range. Equal distances keep address order.
		const V3 anchor = deep ? V3{ 2519 + 154.f, 2500 + 116.f, -1024 } : V3{ 1040, 3536 - 116.f, 0 };
		constexpr unsigned xChoices = 61, yChoices = 9;
		const V2 point = ( feet - anchor ).xy;
		const float wake = settings.wakeRadiusCm;
		const int lowX = int( ceilf( ( point.x - wake - ( xChoices - 1 ) ) / City::block ) );
		const int lowY = int( ceilf( ( point.y - wake - ( yChoices - 1 ) ) / City::block ) );
		const int highX = int( floorf( ( point.x + wake ) / City::block ) );
		const int highY = int( floorf( ( point.y + wake ) / City::block ) );
		float nearest = wake;
		std::optional<Track> result;
		for ( int x = lowX; x <= highX; ++x )
			for ( int y = lowY; y <= highY; ++y ) {
				const V3 corner{ x * City::block, y * City::block, 0 };
				const auto tile = StaticTile::at( corner.xy );
				if ( !tile.inside() || ( !deep && !City::hasBasin( x, y ) ) )
					continue;
				const auto v =
					Variation::at( brown.uuid, StaticTile::source.data.seed, tile.index(), deep ? 1 : 2 );
				const V3 food =
					corner + anchor + V3{ float( v.pick( 1, xChoices ) ), float( v.pick( 2, yChoices ) ), 0 };
				const float distance = simd_distance( food.xy, feet.xy );
				if ( distance <= nearest && ( !result || distance < nearest ) ) {
					result = Track{ food, 154.f + v.pick( 3, 34 ), settings };
					nearest = distance;
				}
			}
		return result;
	}
};

struct Traits {
	float size, umber, lead, delay, nose;
	static Traits from( const Variation& v ) {
		return { .965f + .07f * v.unit( 11 ), .78f + .4f * v.unit( 12 ), .89f + .22f * v.unit( 13 ),
				 .76f + .64f * v.unit( 14 ), 2 * pi * v.unit( 15 ) };
	}
};
enum class Mode : uint8_t { Feed, Dart, Watch, Return };
struct Motion {
	Track track;
	Mode mode = Mode::Feed;
	unsigned clock = 0, quiet = 0;
	float phase = 0, lowCm = 0, drive = 0;
	bool walking() const { return mode == Mode::Dart || mode == Mode::Return; }
	bool back() const { return mode == Mode::Return || mode == Mode::Watch; }
	float base() const { return back() ? track.leg() : 0.f; }
	int steps() const {
		return 1 + int( ceilf( track.leg() /
							   ( back() ? track.settings.returnStepCm : track.settings.dartStepCm ) ) );
	}
	float stepCm() const { return track.leg() / float( steps() - 1 ); }
	float arc() const {
		// Ramp over one exchange at either end. The first foot holds
		// through departure. Both feet finish their last swing at rest.
		const float last = float( steps() );
		const float tail = last - phase;
		const float d = phase < 1 ? .5f * phase * phase : tail < 1 ? last - 1 - .5f * tail * tail : phase - .5f;
		return base() + d * stepCm();
	}
	Station root() const { return track.sample( arc() ); }
	// A stance names a fixed point on the track. Only the swinging
	// pair changes its point, including on a turn or a shortened step.
	struct Paw {
		Station floor;
		float rise;
	};
	Paw paw( int leg, float size ) const {
		const bool front = leg < 2;
		const float side = leg & 1 ? 1.f : -1.f;
		const int pair = ( leg ^ ( leg >> 1 ) ) & 1;
		const float k = 2.f * floorf( .5f * ( phase - pair ) ) + pair;
		const float u = std::clamp( ( phase - k - 1.04f ) / .92f, 0.f, 1.f );
		const float last = float( steps() - 1 );
		const float a = std::clamp( k, 0.f, last ), b = std::clamp( k + 2, 0.f, last );
		const float travel = a + ( b - a ) * weather::ramp( 0, 1, u );
		auto stance = track.sample( base() + travel * stepCm() );
		stance.point = stance.at( ( front ? 4.f : -4.35f ) * size, side * ( front ? 1.7f : 2.1f ) * size, 0 );
		const float lift = 4 * u * ( 1 - u );
		return { stance, ( front ? .98f : 1.19f ) * size * lift * lift };
	}
};
struct Wear {
	float damp = 0;
	uint32_t visits = 0;
};
using Animal = Instance<Species, Motion, Traits, Wear>;

// One delivery carries the observer after contacts. The route and weather
// are read-only until the owner publishes the complete result.
struct Memory;
struct Instinct;
struct Habitat {
	const City& city;
};
// Once motion and coat have settled, the animal can wait on the two
// sources that could disturb it. Daylight only changes an active delay.
struct Hold {
	V3 marker;
	bool exposed;
	float rain, wet;
	uint64_t weather;
};
struct Change {
	std::optional<Animal> value;
	bool integrated = false;
	std::optional<Hold> hold{};
};
enum class Fault { Missing, Invalid };
struct Observe {
	using Receivers = Components<Memory, Instinct>;
	using Services = Habitat;
	using Reply = Change;
	using Error = Fault;
	V3 feet;
	float speed;
	unsigned samples;
	Reply initial() const { return {}; }
};
struct Memory {
	Animal animal;
	auto receive( const Observe&, const Change& ) const {
		return fx::defer<Change, Fault, Habitat>( [a = animal]( const Habitat& ) {
			using R = fx::Result<Change, Fault>;
			if ( !a.base || a.state.track.run <= 0 )
				return R::failure( Fault::Missing );
			return R::success( Change{ a, false } );
		} );
	}
};

struct Instinct {
	static void advance( Animal& a, const Observe& in, const weather::Climate& air ) {
		auto& b = a.state;
		auto& coat = a.mutation;
		const auto& data = a.base->data;
		const auto& settings = b.track.settings;
		const float wet = std::max( air.precipitation(), air.wetness );
		coat.damp += ( wet - coat.damp ) * ( wet > coat.damp ? settings.coatWetRate : settings.coatDryRate );
		if ( std::abs( wet - coat.damp ) < .001f )
			coat.damp = wet;
		const V3 local = in.feet - b.track.food;
		const bool level = std::abs( local.z ) < settings.observerHeightCm;
		const float cm = b.arc();
		const auto now = b.track.sample( cm );
		const V3 delta = local - now.point;
		const float ahead = simd_dot( delta.xy, now.forward().xy );
		const bool blocked = level && ahead > 0 && ahead < settings.blockedAheadCm &&
							 std::abs( simd_dot( delta.xy, now.left().xy ) ) < settings.blockedSideCm;
		const unsigned quiet = b.quiet + 1;
		const auto plan = graph::Forage::evaluate( {
			.feeding = b.mode == Mode::Feed,
			.tucked = b.mode == Mode::Watch,
			.outbound = b.mode == Mode::Dart,
			.feetCm = level ? simd_length( delta.xy ) : 10000.f,
			.foodCm = level ? simd_length( local.xy ) : 10000.f,
			.approachCmS = in.speed,
			.startleCm = data.startleCm * a.variant.lead,
			.leadSeconds = data.speedLeadSeconds,
			.releaseCm = data.releaseCm,
			.blocked = blocked,
			.precipitation = air.precipitation(),
			.damp = wet,
			.wetLimit = data.wetLimit,
			.nextQuiet = quiet * SimulationTick,
			.quietLimit =
				data.quietSeconds * a.variant.delay * ( 1 + settings.daylightDelayGain * air.daylight ),
			.dartCmS = data.dartCmS,
			.returnCmS = data.returnCmS,
			.toBendCm = b.track.toCorner( cm - b.base() ),
			.settling = 1.f - weather::ramp( 0, 2.f, float( b.steps() ) - b.phase ),
		} );
		b.quiet = plan.canWait ? quiet : 0;
		b.clock = ( b.clock + 1 ) % ( 100 * SimulationHz );
		b.lowCm += settings.lowCmSlew * ( plan.yieldCm - b.lowCm );
		bool moving = false;
		if ( plan.leave || plan.home ) {
			b.mode = plan.leave ? Mode::Dart : Mode::Return;
			b.quiet = 0;
		} else if ( b.walking() ) {
			const float last = float( b.steps() );
			const float limit = plan.stop ? ceilf( b.phase ) : last;
			const float next = std::min( limit, b.phase + plan.speedCmS * SimulationTick / b.stepCm() );
			moving = next > b.phase;
			b.phase = next;
			if ( next >= last ) {
				if ( b.mode == Mode::Return )
					++coat.visits;
				b.mode = b.mode == Mode::Dart ? Mode::Watch : Mode::Feed;
				b.phase = 0;
			}
		}
		b.drive += settings.driveSlew * ( float( moving ) - b.drive );
		if ( b.drive < .0001f )
			b.drive = 0;
		if ( b.lowCm < .0001f )
			b.lowCm = 0;
	}
	auto receive( const Observe& in, const Change& prior ) const {
		return fx::defer<Change, Fault, Habitat>( [in, prior]( const Habitat& habitat ) {
			using R = fx::Result<Change, Fault>;
			if ( !prior.value || !prior.value->base )
				return R::failure( Fault::Missing );
			if ( !std::isfinite( simd_length_squared( in.feet ) ) || !std::isfinite( in.speed ) ||
				 in.speed < 0 || !in.samples || in.samples > SimulationHz )
				return R::failure( Fault::Invalid );
			auto a = *prior.value;
			const auto sky = habitat.city.climate( a.state.track.food );
			for ( unsigned i = 0; i < in.samples; ++i ) {
				advance( a, in, sky );
				const auto& b = a.state;
				if ( b.walking() || b.quiet || b.drive || b.lowCm ||
					 a.mutation.damp != std::max( sky.precipitation(), sky.wetness ) )
					continue;
				// A close forager is still sniffing. A waiting animal stays
				// still only when its release delay cannot yet be running.
				if ( b.mode == Mode::Watch ||
					 simd_distance( b.track.food.xy, in.feet.xy ) >= b.track.settings.holdDistanceCm ) {
					const Hold hold{ b.track.food, !sky.sheltered, sky.precipitation(), sky.wetness,
									 habitat.city.weatherRevision() };
					return R::success( Change{ a, true, hold } );
				}
			}
			return R::success( Change{ a, true } );
		} );
	}
};

// One local animal. A dormant observer must leave the last probe's
// neighbourhood to request another static marker. No global animal list.
struct Runway {
	RatSettings settings;
	Runway() : settings( standaloneBrownRat() ) {}
	explicit Runway( ::engine::core::ConfigRegistry& registry )
		: settings( *::engine::core::requireConfigOrThrow( RatSettings::loadDefaultConfig( registry ) ) ) {}

private:
	// Two recently departed markers survive an out-and-back walk.
	// Empty records have no track. Neither clocks nor effects run here.
	struct Rest {
		Motion state{};
		Wear wear{};
		double fraction = 0;
	};
	std::array<Rest, 2> resting{};

public:
	Entity owner{};
	V3 probe{};
	double remainder = 0;
	bool checked = false;
	std::optional<Hold> hold;

	const Animal& state( const Registry& world ) const {
		const auto* memory = world.get<Memory>( owner );
		if ( !memory )
			throw std::logic_error( "Missing rat state" );
		return memory->animal;
	}
	bool due( const City& city, V3 feet ) {
		if ( !owner )
			return !checked ||
				   simd_length_squared( feet - probe ) >= settings.probeRecheckCm * settings.probeRecheckCm;
		if ( !hold || simd_any( feet != probe ) )
			return true;
		if ( !hold->exposed || ( !city.sky.trial && hold->weather == city.weatherRevision() ) )
			return false;
		const auto next = city.sky.outside( hold->marker );
		if ( next.precipitation() != hold->rain || next.wetness != hold->wet )
			return true;
		hold->weather = city.weatherRevision();
		return false;
	}
	void locate( Registry& world, const City& city, V3 feet ) {
		if ( !std::isfinite( simd_length_squared( feet ) ) || std::abs( feet.x ) > City::width * .5f ||
			 std::abs( feet.y ) > City::depth * .5f )
			throw std::invalid_argument( "Invalid runway location" );
		if ( owner ) {
			const V3 delta = feet - state( world ).state.track.food;
			if ( std::abs( delta.z ) < settings.keepHeightCm &&
				 simd_length_squared( delta.xy ) < settings.keepRadiusCm * settings.keepRadiusCm )
				return;
		}
		const auto track = Track::near( feet, settings );
		if ( !owner && !track ) {
			probe = feet;
			checked = true;
			return;
		}
		auto next = resting;
		double fraction = 0;
		Entity incoming{};
		if ( track && track->clear( city ) ) {
			incoming = world.create();
			try {
				if ( !world.attach<Placement>( incoming, { StaticTile::source.data.seed, track->key(), 1 } ) )
					throw std::logic_error( "Lost rat marker" );
				const auto traits = variationFor( incoming, brown.uuid ).run( Context<fx::Unit>{ world, {} } );
				if ( !traits )
					throw std::logic_error( "Missing rat traits" );
				Animal animal{ &brown, Motion{ *track }, Traits::from( traits.value() ), {} };
				for ( size_t i = 0; i < next.size(); ++i ) {
					const auto& saved = next[i];
					if ( saved.state.track.run != track->run ||
						 simd_any( saved.state.track.food != track->food ) )
						continue;
					animal.state = saved.state;
					animal.mutation = saved.wear;
					fraction = saved.fraction;
					next[i] = next.back();
					next.back() = {};
					break;
				}
				if ( !world.attach<Memory>( incoming, { animal } ) || !world.attach<Instinct>( incoming, {} ) )
					throw std::logic_error( "Missing rat components" );
			} catch ( ... ) {
				world.destroy( incoming );
				throw;
			}
		}
		if ( owner ) {
			const auto& old = state( world );
			next[1] = next[0];
			next[0] = { old.state, old.mutation, remainder };
			world.destroy( owner );
		}
		owner = incoming;
		resting = next;
		hold.reset();
		probe = feet;
		remainder = fraction;
		checked = true;
	}
	void observeTicks( Registry& world, const City& city, V3 feet, float speed, unsigned count ) {
		deliverSpan( world, city, feet, speed, SimulationSpan::ticks( count ) );
	}
	void observe( Registry& world, const City& city, V3 feet, float speed, double seconds ) {
		deliverSpan( world, city, feet, speed, SimulationSpan::seconds( seconds ) );
	}

private:
	void deliverSpan( Registry& world, const City& city, V3 feet, float speed, SimulationSpan span ) {
		if ( !std::isfinite( speed ) || !std::isfinite( simd_length_squared( feet ) ) )
			throw std::invalid_argument( "Invalid runway observation" );
		if ( span.empty() || !due( city, feet ) )
			return;
		locate( world, city, feet );
		if ( !owner )
			return;
		const auto samples = span.split( remainder );
		if ( samples.ticks ) {
			// A runner crossing the far side of the water or heading away
			// should not borrow a full sprint's worth of warning distance.
			const auto& b = state( world ).state;
			const V2 d = ( feet - probe ).xy;
			const V2 toAnimal = ( b.track.food - feet ).xy + b.root().point.xy;
			const float denominator = simd_length( d ) * simd_length( toAnimal );
			const float closing =
				denominator > 0 ? std::clamp( simd_dot( d, toAnimal ) / denominator, 0.f, 1.f ) : 0.f;
			const Observe event{ feet, closing * std::abs( speed ), samples.ticks };
			const Habitat air{ city };
			const auto reply = owner.send( event ).run( Context<Habitat>{ world, air } );
			if ( !reply || !reply.value().integrated || !reply.value().value )
				throw std::logic_error( "Undelivered rat observation" );
			if ( !world.replace<Memory>( owner, { *reply.value().value } ) )
				throw std::logic_error( "Lost runway owner" );
			hold = reply.value().hold;
			probe = feet;
		}
		remainder = samples.remainder;
	}

public:
	uint64_t digest( const Registry& world ) const {
		if ( !owner )
			return 0;
		const auto& a = state( world );
		const auto& b = a.state;
		if ( !a.base )
			throw std::logic_error( "Null rat resource" );
		uint64_t h = 14695981039346656037ull;
		auto add = [&]( uint32_t v ) { h = ( h ^ v ) * 1099511628211ull; };
		for ( auto v : a.base->uuid.bytes )
			add( v );
		add( b.track.key() );
		add( unsigned( b.mode ) );
		add( b.clock );
		add( b.quiet );
		SimulationSpan::hashFraction( remainder, add );
		add( a.mutation.visits );
		add( world.get<Instinct>( owner ) != nullptr );
		add( bool( hold ) );
		for ( float v : { probe.x, probe.y, probe.z } )
			add( std::bit_cast<uint32_t>( v ) );
		if ( hold ) {
			add( hold->exposed );
			for ( float v : { hold->rain, hold->wet } )
				add( std::bit_cast<uint32_t>( v ) );
		}
		for ( float v : { b.track.food.x, b.track.food.y, b.track.food.z, b.track.run, b.phase, b.lowCm,
						  b.drive, a.variant.size, a.variant.umber, a.variant.lead, a.variant.delay,
						  a.variant.nose, a.mutation.damp } )
			add( std::bit_cast<uint32_t>( v ) );
		return h;
	}
};
} // namespace orra::rats
