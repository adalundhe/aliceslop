#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/City/Storm.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>

namespace orra::weather {
// Speeds are world metres/second. Rain and spray are separate sources.
// Water level is relative to the actor root. A bridge can be above it.
struct Exposure {
	V3 windMps{};
	float rain = 0, spray = 0, immersion = 0, dirt = .34f, airC = 18;
	float surfaceCm = -10000.f;
	bool sheltered = false;
	float relativeHumidity = showerAir.dryRelativeHumidity;
	bool valid() const {
		auto unit = []( float x ) { return x >= 0.f && x <= 1.f; };
		return unit( relativeHumidity ) && unit( rain ) && unit( spray ) && unit( immersion ) && unit( dirt ) &&
			   std::abs( airC ) < 100.f && std::isfinite( surfaceCm ) &&
			   simd_length_squared( windMps ) < 40000.f && ( !sheltered || rain == 0.f );
	}
	bool operator==( const Exposure& b ) const {
		return simd_all( windMps == b.windMps ) && rain == b.rain && spray == b.spray &&
			   immersion == b.immersion && dirt == b.dirt && airC == b.airC && surfaceCm == b.surfaceCm &&
			   sheltered == b.sheltered && relativeHumidity == b.relativeHumidity;
	}
};
// One partition of the local flux. Cover removes incoming weather at the
// receiver, never the outdoor field behind it. All strengths are unitless.
struct Climate {
	V3 lightDirection{}, windMps{};
	float daylight = 0, fog = 0, rain = 0, sleet = 0, snow = 0;
	float snowCover = 0, wetness = 0, airC = 18;
	bool sheltered = false;
	float relativeHumidity = showerAir.dryRelativeHumidity;
	float storm = 0, lightning = 0;
	V3 strikeCm{};
	uint32_t strikeId = 0;
	// The key light stays above the horizon for the moon. Surface
	// heating instead needs the signed solar elevation.
	float sineAltitude = -1.f;
	float precipitation() const { return rain + sleet + snow; }
	// Relative uptake by cloth and skin before melt. Do not turn every
	// flake into a droplet or count the solid phases twice.
	float liquid() const { return rain + .63f * sleet + .18f * snow; }
};
struct Sky {
	static constexpr float cloudBaseCm = 85000.f;
	Cell cell{};
	float heatC = 0;
	float sineAltitude = -1.f;
	static constexpr int loopSeconds = 360;
	static constexpr int daySeconds = 12 * loopSeconds;
	float precipitation = 0, cold = 0; // reference mast at the origin
	V3 airMps{};
	V3 lightDirection = simd_normalize( V3{ .43f, .28f, .85f } );
	float daylight = 0, time = 0;
	bool trial = false;

	// Two hours of story time per loop. The sky continues across midnight
	// resets, starting at 23:00. The primary shadow source follows an arc
	// through twilight, avoiding a discontinuity when the sun takes over.
	static Sky at( uint64_t step, bool shower = false, Fronts* fronts = nullptr, Registry* world = nullptr ) {
		Sky sky;
		sky.trial = shower;
		if ( shower ) {
			if ( world && fronts )
				fronts->publish( *world, {}, 0 );
			float t = step < 5 * SimulationHz ? float( step ) / SimulationHz : 5.f;
			sky.precipitation = sky.cold = ramp( .16f, .78f, t ) * ( 1.f - ramp( 3.f, 5.f, t ) );
			sky.airMps = sky.wind( t, sky.cold );
			return sky;
		}
		const float seconds = float( step % ( daySeconds * SimulationHz ) ) / SimulationHz;
		sky.time = float( step % ( loopSeconds * SimulationHz ) ) / SimulationHz;
		// Pause at the moon's upper transit, then ease back into its orbit.
		// Keep the dark opening still on every route, including live play.
		const float arc = seconds * ramp( 60.f, 265.f, seconds );
		const float turn = arc * ( 6.28318530718f / daySeconds );
		const float altitude = -cosf( turn - .261799388f );
		sky.sineAltitude = altitude;
		sky.daylight = ramp( -.19f, .24f, altitude );
		const float x = .43f * cosf( turn ) - .28f * sinf( turn );
		const float y = .28f * cosf( turn ) + .43f * sinf( turn );
		if ( arc > 0.f )
			sky.lightDirection = simd_normalize( V3{ x, y, .15f + .7502577f * altitude * altitude } );

		sky.cold = chill( sky.time );
		sky.heatC = 10.f * ramp( 0, 1, altitude );
		const Track track = Track::plan(
			unsigned( step % ( daySeconds * SimulationHz ) / ( loopSeconds * SimulationHz ) ), sky.time );
		sky.cell = world && fronts ? fronts->publish( *world, track, sky.time )
								   : track.sample( sky.time, estuary.data );
		const auto mast = sky.outside( {} );
		sky.airMps = mast.windMps;
		sky.precipitation = mast.precipitation();
		return sky;
	}

	Climate outside( V3 p ) const {
		Climate c;
		c.daylight = daylight;
		c.lightDirection = lightDirection;
		c.sineAltitude = sineAltitude;
		if ( trial ) {
			c.airC -= 10.4f * cold;
			c.windMps = airMps;
			c.rain = c.wetness = precipitation;
			c.relativeHumidity =
				showerAir.dryRelativeHumidity +
				precipitation * ( showerAir.wetRelativeHumidity - showerAir.dryRelativeHumidity );
			return c;
		}
		// The front arrives from the south-east. Project world centimetres
		// onto its track, not integer parcels. The 32 s buffer at both ends
		// is dry even at the four corners, so loop wrap has no hard seam.
		const float lag = std::clamp( .000027f * p.y - .000011f * p.x, -32.f, 32.f );
		const float t = time - lag;
		c.airC += heatC;
		if ( t <= 44.f || t >= 326.f ) {
			cell.expose( c, p );
			c.airC -= 2.8f * c.storm;
			c.relativeHumidity = humidity( c.airC, 0, 0 );
			return c;
		}
		const float coldHere = chill( t );
		c.windMps = wind( t, coldHere );
		cell.expose( c, p );
		// Warmer clear skies and a cooler leading outflow. Preserve the cold core.
		c.airC -= ( 21.f + heatC - 4.5f * daylight ) * coldHere + 2.8f * c.storm * ( 1.f - coldHere );
		const float regional = flux( t );
		const float amount = regional + c.storm * regional * ( 1.f - regional );
		const float snowFraction = 1.f - ramp( -2.f, .5f, c.airC );
		const float rainFraction = ramp( .5f, 3.f, c.airC );
		c.snow = amount * snowFraction;
		c.rain = amount * rainFraction;
		c.sleet = amount * ( 1.f - snowFraction - rainFraction );
		c.fog = pulse( t, 112, 180, 191, 259 ) * ( 1.f - .38f * daylight );
		// Analytic accumulation and thaw curves. Linger after the last
		// drop, including for parcels first streamed during the thaw.
		const float frost = 1.f - ramp( -2.f, .5f, -3.f + 4.5f * daylight );
		c.snowCover = frost * pulse( t, 151, 193, 202, 246 );
		c.wetness = std::max( pulse( t, 75, 112, 216, 282 ), pulse( t, 244, 283, 289, 326 ) );
		c.relativeHumidity = humidity( c.airC, amount, c.fog );
		return c;
	}

private:
	static float pulse( float t, float a, float b, float c, float d ) {
		return ramp( a, b, t ) * ( 1.f - ramp( c, d, t ) );
	}
	static float flux( float t ) { return pulse( t, 73, 99, 181, 200 ) + pulse( t, 240, 270, 279, 300 ); }
	static float chill( float t ) { return pulse( t, 44, 173, 182, 298 ); }
	static V3 wind( float t, float cold ) {
		const float gust = .36f * sinf( 1.73f * t ) + .22f * sinf( 3.89f * t );
		return cold * V3{ -.73f + gust, 2.68f + .92f * gust, .11f * gust };
	}
};
// The simulation supplies an elapsed interval. This local phase belongs to
// the weather, survives copies for replay, and never reads the engine clock.
// Samples name the beginning of a contact interval. Already elapsed time is
// applied before publishing the next sample, including after a long pause.
class Timeline {
	Fronts fronts;
	bool bind = false;
	static constexpr uint64_t day = Sky::daySeconds * SimulationHz;
	uint64_t phase = 0, delivered = 0, revision = 0;
	// Local calendar time of the last published field. Deadlines may
	// straddle midnight even when the sky returns to a prior phase.
	uint64_t dayStart = 0, published = 0;
	static constexpr uint64_t divisions = 1000000;
	uint64_t remainder = 0;
	bool trial = false;
	// Opening transit is static. Even the most advanced coastal front
	// cannot change any local receiver until 44 - 32 seconds. A finished
	// test shower is stationary forever.
	uint64_t key() const {
		if ( trial )
			return std::min<uint64_t>( phase, 5 * SimulationHz );
		return phase <= 12 * SimulationHz ? 0 : phase;
	}

public:
	uint64_t changes() const { return revision; }
	uint64_t date() const { return published; }
	void start( Sky& field, int seconds, bool shower ) {
		if ( seconds < 0 || seconds >= Sky::daySeconds || ( shower && seconds ) )
			throw std::invalid_argument( "Weather start outside local cycle" );
		phase = uint64_t( seconds ) * SimulationHz;
		trial = shower;
		remainder = 0;
		delivered = key();
		dayStart = 0;
		published = delivered;
		field = Sky::at( delivered, trial );
		bind = true;
		++revision;
	}
	bool consume( Sky& field, double elapsedSeconds, Registry* world = nullptr ) {
		if ( !( elapsedSeconds >= 0 && elapsedSeconds <= Sky::daySeconds ) )
			throw std::invalid_argument( "Invalid weather interval" );
		if ( !elapsedSeconds )
			return false;
		const auto stamp = key();
		const bool changed = delivered != stamp || published != dayStart + stamp;
		if ( changed || ( world && bind ) ) {
			field = Sky::at( stamp, trial, &fronts, world );
			bind = !world;
			delivered = stamp;
			published = dayStart + stamp;
			if ( changed )
				++revision;
		}
		// Keep fractional intervals without accumulating an unbounded
		// floating point timestamp. No loop over missed observer samples.
		const auto elapsed = remainder + uint64_t( std::llround( elapsedSeconds * SimulationHz * divisions ) );
		const auto whole = elapsed / divisions;
		remainder = elapsed % divisions;
		if ( !trial && phase + whole >= day )
			dayStart += day;
		phase = trial ? std::min<uint64_t>( phase + whole, 5 * SimulationHz ) : ( phase + whole ) % day;
		return changed;
	}
};
enum Transition : unsigned {
	RainStarts = 1,
	RainEnds = 2,
	EnterWater = 4,
	LeaveWater = 8,
	CoverChanged = 16,
	Drained = 32
};

// One state per simulation owner. A rain change or an immersion edge
// is emitted once. Continuous reservoirs integrate only while exposed,
// draining, or transporting sediment. No surface lookup owns a timer.
struct Coating {
	float water = 0.f, sediment = .34f, drops = 0.f, exertion = 0.f;
	float bootWater = 0.f;
	unsigned transitions = 0;
	Exposure local{};
	V4 film() const { return { water, sediment, drops, exertion }; }
	static void approach( float& x, float goal, float amount ) {
		if ( x == goal )
			return;
		x += ( goal - x ) * ( 1.f - std::exp( -amount ) );
		if ( std::abs( x - goal ) < .000015f )
			x = goal;
	}
	void advance( const Exposure& next, float dt, float motion ) {
		if ( !next.valid() || !( dt >= 0.f && dt <= 1.f ) || !std::isfinite( motion ) )
			throw std::invalid_argument( "Non-finite or out-of-range surface input" );
		if ( dt == 0.f )
			return;
		transitions = 0;
		if ( ( next.rain > 0 ) != ( local.rain > 0 ) )
			transitions |= next.rain > 0 ? RainStarts : RainEnds;
		if ( ( next.immersion > 0 ) != ( local.immersion > 0 ) )
			transitions |= next.immersion > 0 ? EnterWater : LeaveWater;
		if ( local.sheltered != next.sheltered )
			transitions |= CoverChanged;
		local = next;
		approach( exertion, std::clamp( motion, 0.f, 1.f ), dt * ( motion > exertion ? 14.f : 4.f ) );
		const bool draining = water > 0.f || drops > 0.f || bootWater > 0.f;
		if ( !draining && !next.rain && !next.spray && !next.immersion && sediment == next.dirt )
			return;
		const float fresh = std::max( next.rain, next.spray );
		const float wash = std::max( fresh, ramp( .11f, .91f, next.immersion ) );
		// Surface runoff and motion keep removing free water even at
		// saturation. Only the evaporative share responds to the local
		// vapour pressure deficit, relative to the fair 18 C baseline.
		const float vapour = saturationRatio( std::clamp( next.airC, -45.f, 60.f ) );
		const float deficit = ( 1.f - next.relativeHumidity ) * vapour /
							  ( ( 1.f - showerAir.dryRelativeHumidity ) * saturationRatio( 18.f ) );
		const float drainage = .046f + .032f * exertion;
		const float evaporation = ( .013f + .021f * simd_length( next.windMps ) ) * std::min( 3.f, deficit );
		const float dry = drainage + evaporation;
		approach( water, wash, dt * ( wash > water ? 1.75f + .93f * next.immersion : dry ) );
		approach( drops, fresh, dt * ( fresh > drops ? 5.9f : 1.26f + exertion ) );
		const float wetSole = std::max( fresh, .99f * ramp( 0.f, .075f, next.immersion ) );
		approach( bootWater, wetSole, dt * ( wetSole > bootWater ? 3.9f : .65f * dry ) );
		const float goal = next.dirt * ( 1.f - .71f * wash );
		approach( sediment, goal, dt * ( .017f + .08f * exertion + .31f * wash ) );
		if ( draining && !water && !drops && !bootWater )
			transitions |= Drained;
	}
	uint64_t digest() const {
		uint64_t key = transitions + 64u * local.sheltered;
		for ( float f : { water, sediment, drops, exertion, bootWater, local.windMps.x, local.windMps.y,
						  local.windMps.z, local.rain, local.spray, local.immersion, local.dirt, local.airC,
						  local.surfaceCm, local.relativeHumidity } )
			key = ( key ^ std::bit_cast<uint32_t>( f ) ) * 1099511628211ull;
		return key;
	}
};
} // namespace orra::weather
