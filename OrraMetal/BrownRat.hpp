#pragma once
#include "City.hpp"
#include "Graph/Generated/Forage.hpp"
#include "Resources/Generated/Rodent.hpp"
#include "SimulationTime.hpp"
#include "VariationEffects.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <numbers>
#include <optional>
#include <stdexcept>

namespace orra::rats {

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
	static constexpr float bend = 16, escape = 42, margin = 30, clearance = 16;
	V3 food{};
	float run = 0;
	uint32_t key() const { return StaticTile::at( food.xy ).index() + 1; }
	float leg() const { return escape + run + pi * bend; }
	float toCorner( float t ) const {
		const float arc = .5f * pi * bend;
		return std::min( std::max( escape - t, t - escape - arc ),
						 std::max( escape + arc + run - t, t - leg() ) );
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
		const float arc = .5f * pi * bend;
		Station p{};
		if ( t <= escape ) {
			p = Station{ V3{ 0, t, 0 }, .5f * pi };
		} else if ( t <= escape + arc ) {
			const float v = ( t - escape ) / bend;
			p = Station{ V3{ bend * ( 1 - cosf( v ) ), escape + bend * sinf( v ), 0 }, .5f * pi - v };
		} else if ( t <= escape + arc + run ) {
			p = Station{ V3{ bend + t - escape - arc, escape + bend, 0 }, 0 };
		} else {
			const float v = ( t - escape - arc - run ) / bend;
			p = Station{ V3{ bend + run + bend * sinf( v ), escape + bend * cosf( v ), 0 }, -v };
		}
		if ( back )
			return Station{ V3{ run + 2 * bend, escape, 0 } - p.point, p.yaw + pi };
		return p;
	}
	V3 low() const { return food + V3{ -margin, -bend - margin, 0 }; }
	V3 high() const { return food + V3{ run + 2 * bend + margin, escape + bend + margin, clearance }; }
	// The footprint, turns, head and trailing tail must fit on one level
	// support. Fail closed on an unloaded page, a stair, a hole, or water.
	bool clear( const City& city ) const {
		if ( !( run >= 150 && run <= 190 ) )
			return false;
		const V3 lo = low(), hi = high();
		const V3 end{ hi.x, hi.y, lo.z };
		for ( V3 p : { lo, end, V3{ lo.x, hi.y, lo.z }, V3{ hi.x, lo.y, lo.z }, food } )
			if ( city.floor( p ) != lo.z || !city.room( p, 1, clearance ) )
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
	static std::optional<Track> near( V3 feet ) {
		const bool deep = std::abs( feet.z + 1024.f ) < 82.f;
		if ( !deep && std::abs( feet.z ) > 88.f )
			return {};
		// The western edge of a quay food disk lies in the previous
		// parcel. Shift that lookup seam into the gap between disks.
		// All other bounds, including the deeper valve, stay inside.
		constexpr float wake = 1270, west = 1040;
		const float shift = deep ? 0.f : wake - west;
		const int x = int( floorf( ( feet.x + shift ) / City::block ) );
		const int y = int( floorf( feet.y / City::block ) );
		const V3 corner{ x * City::block, y * City::block, 0 };
		const auto tile = StaticTile::at( corner.xy );
		if ( !tile.inside() || ( !deep && !City::hasBasin( x, y ) ) )
			return {};
		const auto v = Variation::at( brown.uuid, StaticTile::source.data.seed, tile.index(), deep ? 1 : 2 );
		// The return valve and the first taking-in door are stable markers.
		const V3 anchor = deep ? V3{ 2519 + 154.f, 2500 + 116.f, -1024 } : V3{ west, 3536 - 116.f, 0 };
		Track route{ corner + anchor + V3{ float( v.pick( 1, 61 ) ), float( v.pick( 2, 9 ) ), 0 },
					 154.f + v.pick( 3, 34 ) };
		if ( simd_distance( route.food.xy, feet.xy ) > wake )
			return {};
		return route;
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
	int steps() const { return 1 + int( ceilf( track.leg() / ( back() ? 5.3f : 6.6f ) ) ); }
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
		const float wet = std::max( air.precipitation(), air.wetness );
		coat.damp += ( wet - coat.damp ) * ( wet > coat.damp ? .023f : .002f );
		if ( std::abs( wet - coat.damp ) < .001f )
			coat.damp = wet;
		const V3 local = in.feet - b.track.food;
		const bool level = std::abs( local.z ) < 65;
		const float cm = b.arc();
		const auto now = b.track.sample( cm );
		const V3 delta = local - now.point;
		const float ahead = simd_dot( delta.xy, now.forward().xy );
		const bool blocked =
			level && ahead > 0 && ahead < 67 && std::abs( simd_dot( delta.xy, now.left().xy ) ) < 46;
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
			.quietLimit = data.quietSeconds * a.variant.delay * ( 1 + .62f * air.daylight ),
			.dartCmS = data.dartCmS,
			.returnCmS = data.returnCmS,
			.toBendCm = b.track.toCorner( cm - b.base() ),
			.settling = 1.f - weather::ramp( 0, 2.f, float( b.steps() ) - b.phase ),
		} );
		b.quiet = plan.canWait ? quiet : 0;
		b.clock = ( b.clock + 1 ) % ( 100 * SimulationHz );
		b.lowCm += .2f * ( plan.yieldCm - b.lowCm );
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
		b.drive += .24f * ( float( moving ) - b.drive );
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
				if ( b.mode == Mode::Watch || simd_distance( b.track.food.xy, in.feet.xy ) >= 700.f ) {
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
private:
	// Two recently departed markers survive an out-and-back walk.
	// Empty records have no track. Neither clocks nor effects run here.
	struct Rest {
		Motion state{};
		Wear wear{};
		unsigned fraction = 0;
	};
	std::array<Rest, 2> resting{};

public:
	Entity owner{};
	V3 probe{};
	unsigned remainder = 0;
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
			return !checked || simd_length_squared( feet - probe ) >= 96.f * 96.f;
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
			if ( std::abs( delta.z ) < 180 && simd_length_squared( delta.xy ) < 1520.f * 1520.f )
				return;
		}
		const auto track = Track::near( feet );
		if ( !owner && !track ) {
			probe = feet;
			checked = true;
			return;
		}
		auto next = resting;
		unsigned fraction = 0;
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
	void observe( Registry& world, const City& city, V3 feet, float speed, double seconds ) {
		if ( !( seconds >= 0 && seconds <= 1 ) || !std::isfinite( speed ) ||
			 !std::isfinite( simd_length_squared( feet ) ) )
			throw std::invalid_argument( "Invalid runway observation" );
		if ( !seconds || !due( city, feet ) )
			return;
		locate( world, city, feet );
		if ( !owner )
			return;
		constexpr unsigned divisions = 1000000;
		const auto units = remainder + unsigned( std::llround( seconds * SimulationHz * divisions ) );
		if ( units >= divisions ) {
			// A runner crossing the far side of the water or heading away
			// should not borrow a full sprint's worth of warning distance.
			const auto& b = state( world ).state;
			const V2 d = ( feet - probe ).xy;
			const V2 toAnimal = ( b.track.food - feet ).xy + b.root().point.xy;
			const float denominator = simd_length( d ) * simd_length( toAnimal );
			const float closing =
				denominator > 0 ? std::clamp( simd_dot( d, toAnimal ) / denominator, 0.f, 1.f ) : 0.f;
			const Observe event{ feet, closing * std::abs( speed ), units / divisions };
			const Habitat air{ city };
			const auto reply = owner.send( event ).run( Context<Habitat>{ world, air } );
			if ( !reply || !reply.value().integrated || !reply.value().value )
				throw std::logic_error( "Undelivered rat observation" );
			if ( !world.replace<Memory>( owner, { *reply.value().value } ) )
				throw std::logic_error( "Lost runway owner" );
			hold = reply.value().hold;
			probe = feet;
		}
		remainder = units % divisions;
	}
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
		add( remainder );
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
