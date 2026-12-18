#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Core/Entity.hpp"
#include "Game/Graphs/Generated/Gust.hpp"
#include "Resources/Generated/Atlas.hpp"
#include "Resources/Generated/Precipitation.hpp"
#include "Resources/Generated/Storm.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace orra::weather {
inline float ramp( float lo, float hi, float t ) {
	float f = std::clamp( ( t - lo ) / ( hi - lo ), 0.f, 1.f );
	return f * f * ( 3.f - 2.f * f );
}

inline constexpr auto& showerAir = resources::Precipitation::CoastalShower.data;
inline constexpr auto& estuary = resources::Storm::Estuary;
static_assert( estuary.data.speedMps > 0 && estuary.data.gustMps >= 0 && estuary.data.radiusM > 0 );
static_assert( estuary.data.soundMps > 0 && estuary.data.flashSeconds > .025f &&
			   estuary.data.flashSeconds < 1 );
static_assert( estuary.data.rumbleSeconds > 0 &&
			   6000.f / estuary.data.soundMps + estuary.data.rumbleSeconds < 24.f );

// WMO No. 8, annex 4.B. Water reference even below freezing.
// Relative vapour pressure is enough here. The factor 6.112 hPa cancels.
inline float saturationRatio( float airC ) {
	return std::exp( 17.62f * airC / ( 243.12f + airC ) );
}
inline float humidity( float airC, float flux, float mist ) {
	const float wet = showerAir.wetRelativeHumidity;
	const float fair = airC == 18.f ? showerAir.dryRelativeHumidity
									: std::min( wet, showerAir.dryRelativeHumidity * saturationRatio( 18.f ) /
														 saturationRatio( airC ) );
	const float damp = fair + flux * ( wet - fair );
	return damp + mist * ( 1.f - damp );
}

struct Thunder {
	uint32_t id = 0;
	float ageSeconds = 0, distanceM = 0, strength = 0;
	V3 direction{};
};

inline constexpr float gustHalfSeconds = 30.f;
struct Cell {
	V3 centreCm{}, strikeCm{};
	V2 axis{};
	float strength = 0, ageSeconds = 0, flash = 0;
	uint32_t strikeId = 0;

	Thunder thunder( V3 earCm ) const {
		if ( !strikeId )
			return {};
		const V3 delta = strikeCm - earCm;
		const float distance = .01f * simd_length( delta );
		const float age = ageSeconds - distance / estuary.data.soundMps;
		if ( age < 0 || age >= estuary.data.rumbleSeconds || distance >= 6000.f )
			return {};
		return { strikeId, age, distance, 1.f - ramp( 4500, 6000, distance ),
				 distance > 0 ? delta * ( .01f / distance ) : V3{} };
	}
	template <class Climate> void expose( Climate& c, V3 p ) const {
		if ( strikeId ) {
			c.strikeId = strikeId;
			c.strikeCm = strikeCm;
			if ( flash > 0 ) {
				const V3 r = ( p - strikeCm ) / 200000.f;
				c.lightning = flash / ( 1.f + simd_length_squared( r ) );
			}
		}
		if ( strength <= 0 )
			return;
		const V2 metres = ( p.xy - centreCm.xy ) * .01f;
		const float d2 = simd_length_squared( metres ) / ( estuary.data.radiusM * estuary.data.radiusM );
		if ( d2 >= 1.f )
			return;
		c.storm = strength * ( 1.f - ramp( .015625f, 1.f, d2 ) );
		// Project the receiver back into the moving front's local clock.
		const float phase = gustHalfSeconds - simd_dot( metres, axis ) / estuary.data.speedMps;
		if ( phase <= 0 || phase >= 2 * gustHalfSeconds )
			return;
		const auto gust = graph::Gust::evaluate( { c.storm, phase, estuary.data.gustMps } );
		c.windMps.xy += axis * gust.downwindMps + V2{ -axis.y, axis.x } * gust.crosswindMps;
	}
};

// Two paths are eligible in each weather cycle. The atlas permutes a lattice
// of cells without coupling identity, strike position or timing to the viewer.
struct Track {
	uint32_t serial = 0;
	V3 anchorCm{};
	V2 axis{};
	float firstSeconds = 0;
	static constexpr float halfGust = gustHalfSeconds;
	static constexpr float lead = 43.f, wake = 60.f;
	float opening() const { return firstSeconds - lead; }
	float closing() const { return firstSeconds + wake; }
	static float release( unsigned loop, bool later ) {
		const auto n = loop * 2 + unsigned( later );
		const unsigned key = n * ( resources::Atlas::SaintOrra.data.seed | 1u );
		return ( later ? 270.f : 104.5f ) + .25f * float( ( key * 2654435761u ) >> 28 );
	}
	static Track plan( unsigned loop, float time ) {
		const bool later = time >= 200.f;
		const float first = release( loop, later );
		if ( time <= first - lead || time >= first + wake )
			return {};
		return sweep( loop, later );
	}
	static Track sweep( unsigned loop, bool later ) {
		const uint32_t n = loop * 2 + uint32_t( later );
		const auto& atlas = resources::Atlas::SaintOrra.data;
		const unsigned key = n * ( atlas.seed | 1u );
		const float first = release( loop, later );
		// Stagger a 4 by 3 grid, then a second offset pass. The origin
		// belongs to the inner band. Values below are in world metres.
		const unsigned column = ( 5 * n ) % 12;
		const float east = ( int( ( column + 2 ) % 4 ) - 2 ) * .45f * atlas.halfWidthMetres;
		const float north = ( int( ( column / 4 + 1 ) % 3 ) - 1 ) * .66f * atlas.halfDepthMetres;
		V3 anchor = V3{ east + 650.f, north + 150.f, 0 };
		if ( n >= 12 )
			anchor += V3{ 2050, -1220, 0 };
		const auto axis = simd_normalize( V2{ -.38f + .015f * float( ( key * 7334147u ) >> 28 ), .925f } );
		return { n + 1, anchor * 100.f, axis, first };
	}
	Cell sample( float time, const resources::Storm::Data& data ) const {
		if ( !serial )
			return {};
		Cell c;
		const float dt = time - firstSeconds;
		c.strength = ramp( -lead, -18, dt ) * ( 1 - ramp( 31, wake, dt ) );
		c.axis = axis;
		const V3 velocity = V3{ axis.x, axis.y, 0 } * ( 100.f * data.speedMps );
		c.centreCm = anchorCm + velocity * dt;
		const bool second = dt >= 30.25f;
		const float release = second ? 30.25f : 0.f;
		const float age = dt - release;
		if ( age >= 0 && age < 24.f ) {
			c.strikeId = 2 * serial - 1 + uint32_t( second );
			c.strikeCm = anchorCm + velocity * release;
			c.ageSeconds = age;
			c.flash = ramp( 0, .025f, age ) * ( 1.f - ramp( .025f, data.flashSeconds, age ) );
		}
		return c;
	}
};
struct Outflow;
enum class ForecastError { InvalidTime };
struct Forecast {
	struct Services {
		float time;
	};
	using Receivers = Components<Outflow>;
	using Reply = Cell;
	using Error = ForecastError;
	Cell initial() const { return {}; }
};
struct Outflow {
	Instance<resources::Storm::Data, Track> track;
	auto receive( const Forecast&, const Cell& ) const {
		return fx::defer<Cell, ForecastError, Forecast::Services>(
			[instance = track]( const Forecast::Services& service ) {
				const float time = service.time;
				using R = fx::Result<Cell, ForecastError>;
				if ( !( time >= 0 && time < 360 ) )
					return R::failure( ForecastError::InvalidTime );
				return R::success( instance.state.sample( time, instance.base->data ) );
			} );
	}
};
class Fronts {
	Entity active{};

public:
	Cell publish( Registry& registry, const Track& track, float time ) {
		if ( !track.serial && !active )
			return {};
		const auto* old = registry.get<Outflow>( active );
		if ( active && ( !old || old->track.state.serial != track.serial ) ) {
			if ( old )
				registry.destroy( active );
			active = {};
		}
		if ( !track.serial )
			return {};
		if ( !active ) {
			active = registry.create();
			if ( !registry.attach( active, Outflow{ { &estuary, track } } ) )
				throw std::logic_error( "Cannot attach storm track" );
		}
		const auto result = active.send( Forecast{} ).run( Context<Forecast::Services>{ registry, { time } } );
		if ( !result )
			throw std::logic_error( "Cannot sample storm track" );
		return result.value();
	}
};
} // namespace orra::weather

namespace game::orra::city {

struct StormConfig {
	float gustHalfSeconds = 30.f;
	float trackLeadSeconds = 43.f;
	float trackWakeSeconds = 60.f;
	float secondStrikeDelaySeconds = 30.25f;
	float strikeAgeLimitSeconds = 24.f;
	float maxThunderDistanceM = 6000.f;
	float thunderFalloffStartM = 4500.f;
	float lightningFalloffCm = 200000.f;
	float flashRiseSeconds = 0.025f;
	float cycleSplitSeconds = 200.f;
	float earlyReleaseBaseSeconds = 104.5f;
	float lateReleaseBaseSeconds = 270.f;
	float cycleDurationSeconds = 360.f;

	[[nodiscard]] static ::engine::core::ConfigResult<StormConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		StormConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.gustHalfSeconds = r.requireFloat( "gust_half_seconds", 1.f, 300.f );
		cfg.trackLeadSeconds = r.requireFloat( "track_lead_seconds", 1.f, 300.f );
		cfg.trackWakeSeconds = r.requireFloat( "track_wake_seconds", 1.f, 300.f );
		cfg.secondStrikeDelaySeconds = r.requireFloat( "second_strike_delay_seconds", 1.f, 180.f );
		cfg.strikeAgeLimitSeconds = r.requireFloat( "strike_age_limit_seconds", 1.f, 120.f );
		cfg.maxThunderDistanceM = r.requireFloat( "max_thunder_distance_m", 100.f, 30000.f );
		cfg.thunderFalloffStartM = r.requireFloat( "thunder_falloff_start_m", 50.f, 30000.f );
		cfg.lightningFalloffCm = r.requireFloat( "lightning_falloff_cm", 1000.f, 10000000.f );
		cfg.flashRiseSeconds = r.requireFloat( "flash_rise_seconds", 0.001f, 0.5f );
		cfg.cycleSplitSeconds = r.requireFloat( "cycle_split_seconds", 10.f, 3600.f );
		cfg.earlyReleaseBaseSeconds = r.requireFloat( "early_release_base_seconds", 0.f, 3600.f );
		cfg.lateReleaseBaseSeconds = r.requireFloat( "late_release_base_seconds", 0.f, 3600.f );
		cfg.cycleDurationSeconds = r.requireFloat( "cycle_duration_seconds", 30.f, 7200.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<StormConfig>( std::move( status ).error() );
		return ::engine::core::configOk<StormConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const StormConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<StormConfig>( "City/Storm" );
	}
};

} // namespace game::orra::city
