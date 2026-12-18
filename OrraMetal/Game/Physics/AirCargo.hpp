#pragma once
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"
#include "Game/Physics/Outlets.hpp"
#include "Game/Physics/Settlement.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Engine/Physics/Collision/QBVH4.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Physics/StreetFace.hpp"
#include <memory>
#include <span>

namespace orra::physics::field {
// A carrier follows a material parcel. radiusM is the radius of one
// constituent and never grows as the turbulent envelope widens. Sensible
// heat is measured relative to the ambient state at emission.
// The transport interval of a continuous packet is independent of exposure.
// Record actual local motion over that interval in origin-free increments.
// Individual grains and bursts retain their individual world trajectories.
struct GasPath {
	static_assert( SimulationHz % ventHz == 0 );
	static constexpr unsigned steps = SimulationHz / ventHz;
	// The fourth word fits the alignment of the existing travel vector.
	// Keep excess kelvin at each solved tick with its displacement.
	std::array<V4, steps> increments{};
	unsigned cursor{}, filled{};
	void append( V3 travelCm, float excessK ) {
		increments[cursor] = simd_make_float4( travelCm, excessK );
		filled = std::min( steps, filled + 1u );
		cursor = cursor + 1 == steps ? 0 : cursor + 1;
	}
	float solvedExcessK( unsigned lag ) const { return increments[( cursor + steps - 1u - lag ) % steps].w; }
	V3 tail() const {
		V3 d{};
		for ( auto x : increments )
			d -= x.xyz;
		return d;
	}
};
struct Carrier {
	V3 localCm{}, velocityMps{};
	double kg{}, heatJ{};
	uint64_t id{};
	float age{}, lifetime{}, radiusM{}, widthM{}, releaseM{};
	FieldKind kind{};
	uint32_t seed{}, source{};
	moist::Exhaust moisture;
	float birthFraction{}; // Pending part of this step before release.
	GasPath path;
	bool continuous() const { return source && cloud(); }
	float suspendedFraction( const moist::Environment& air ) const {
		if ( moisture.ratio == 0 )
			return 1.f;
		ORRA_MARK_MODULE_RAN( "Physics/Thermo/Condensation" );
		double linear = std::min( 1., double( releaseM ) / widthM );
		return float( air.condensed( moisture.ratio, linear * linear * linear, excessK() ) );
	}
	bool cloud() const { return grain( kind ).extinctionM2Kg > 0.f; }
	float excessK() const { return float( heatJ / ( kg * grain( kind ).heatJkgK ) ); }
	float areaCm2() const {
		const auto& d = grain( kind );
		const double perMass =
			cloud() ? double( d.extinctionM2Kg ) : .75 / ( double( radiusM ) * d.densityKgM3 );
		return float( 1.e4 * kg * perMass );
	}
};
struct Budget {
	double kg{}, heatJ{};
	void add( double m, double q ) {
		kg += m;
		heatJ += q;
	}
};
struct Balance {
	Budget offered, refused, settled, retired;
	double cooledJ{};
	uint64_t births{}, collisions{}, denials{}, reentrained{};
	unsigned peak{};
};
// Bounded relaxation to the gas temperature. For a grain the heat flux
// combines forced convection (Ranz and Marshall) and radiation. Hot
// entrained air mixes as the envelope volume increases.
inline void cool( Carrier& c, float speed, float density, float temperature, float oldWidth, float dt ) {
	if ( c.heatJ <= 0 )
		return;
	if ( c.cloud() ) {
		const double ratio = std::min( 1.f, oldWidth / c.widthM );
		c.heatJ *= ratio * ratio * ratio;
		return;
	}
	const auto& prop = grain( c.kind );
	const float diameter = 2 * c.radiusM;
	const float reynolds = density * diameter * speed / 1.81e-5f;
	const float convection = .026f * ( 2.f + .6f * .892f * std::sqrt( reynolds ) ) / diameter;
	const float hot = temperature + c.excessK();
	const float radiation =
		prop.emissivity * 5.6703744e-8f * ( hot + temperature ) * ( hot * hot + temperature * temperature );
	const float rate = 6.f * ( convection + radiation ) / ( diameter * prop.densityKgM3 * prop.heatJkgK );
	c.heatJ *= std::exp( -double( dt ) * rate );
}
inline V3 localWind( V3 wind, const Carrier& c ) {
	// A cyclic fluctuation carried with the material. No render sample,
	// execution order or global clock supplies a phase.
	const float phase = 6.2831853f * field_sample::unitSample( c.seed ^ 0x68c2u );
	const float t = phase + c.age * ( 2.4f + field_sample::unitSample( c.seed ) * 2.f );
	const float amplitude = ( .27f + .063f * simd_length( wind ) ) * std::min( 1.f, c.age * 1.8f );
	return wind + amplitude * V3{ std::sin( t ), std::sin( t * 1.26f + phase ), .34f * std::cos( 1.85f * t ) };
}
struct Passage {
	uint64_t receiver{};
	V3 point{}, normal{}, relative{}, localPoint{};
	double cooledJ{};
	bool end{};
};
template <class Scene, class Shelters>
inline Passage trace( Carrier& c, const Scene& scene, const Shelters& shelter, const Forcing& air, float rho,
					  V3 originRelativeEye ) {
	const auto& prop = grain( c.kind );
	Passage result;
	const float start = c.birthFraction;
	c.birthFraction = 0.f;
	if ( start == 1.f )
		return result;
	const float dt = ( 1.f - start ) * SimulationTick;
	const float ambient = air.airC + 273.15f;
	const V3 breeze = localWind( shelter.blocked( c.localCm ) ? V3{} : air.windMps, c );
	const V3 v0 = c.velocityMps;
	const float speed = simd_length( v0 - breeze );
	float oldWidth = c.widthM;
	if ( c.cloud() ) {
		// Entrainment of a quiescent volume transfers momentum towards
		// local wind, including gust reversals and the edge of a canopy.
		c.widthM += dt * prop.entrainment * std::hypot( .43f, speed );
		const float expansion = oldWidth / c.widthM;
		const float excess = c.excessK();
		const V3 buoyant = -air.gravityMps2 * ( excess / ( ambient + excess ) );
		const float settling = ( prop.densityKgM3 - rho ) * 2.f * c.radiusM * c.radiusM / ( 9.f * 1.81e-5f );
		const V3 flow = breeze + air.gravityMps2 * settling;
		c.velocityMps = flow + ( v0 - flow + dt * buoyant ) * ( expansion * expansion * expansion );
	} else {
		const float linear = 4.5f * 1.81e-5f / ( prop.densityKgM3 * c.radiusM * c.radiusM );
		const float quadratic = .375f * rho * prop.drag / ( prop.densityKgM3 * c.radiusM );
		const float resist = linear + speed * quadratic;
		c.velocityMps = breeze + ( v0 - breeze + dt * air.gravityMps2 * ( 1.f - rho / prop.densityKgM3 ) ) /
									 ( 1.f + dt * resist );
	}
	const V3 end = c.localCm + ( c.velocityMps + v0 ) * ( 50.f * dt );
	// Even with a large visible envelope only the actual grain collides.
	// A small geometric tolerance prevents sub-micron float denormals.
	const float radius = std::max( c.radiusM * 100.f, .001f );
	const auto hit = scene.sweepSphere( c.localCm, end, radius, ~0u, 0, start, 1.f );
	const float f = hit.b ? std::clamp( ( hit.fraction - start ) / ( 1.f - start ), 0.f, 1.f ) : 1.f;
	const double before = c.heatJ;
	c.widthM = std::lerp( oldWidth, c.widthM, f );
	cool( c, speed, rho, ambient, oldWidth, dt * f );
	if ( c.continuous() )
		c.path.append( ( end - c.localCm ) * f, c.excessK() );
	result.cooledJ = before - c.heatJ;
	c.age += dt * f;
	if ( hit.b ) {
		result.receiver = hit.b;
		// The sweep travels at the mean speed over the available
		// interval. Recover the surface from that same displacement
		// before evaluating this carrier's velocity at impact.
		const V3 surface = ( end - c.localCm ) * ( .01f / dt ) - hit.relativeMps;
		c.velocityMps = v0 + f * ( c.velocityMps - v0 );
		result.relative = c.velocityMps - surface;
		result.normal = hit.normal;
		result.localPoint = hit.localPointBCm;
		result.point = hit.pointCm;
		c.localCm = hit.pointCm + hit.normal * ( radius + .004f );
	} else
		c.localCm = end;
	result.end =
		c.age >= c.lifetime || simd_length_squared( c.localCm - originRelativeEye ) > 16000.f * 16000.f;
	return result;
}

class AirCargo {
public:
	static constexpr unsigned capacity = 23552;

private:
	std::vector<Carrier> rows;
	uint64_t next{};
	Balance totals;
	// Scratch never carries authoritative state across an advance or copy.
	std::unique_ptr<Passage[]> events;
	bool insert( Carrier c, bool lift ) {
		if ( !( c.kg > 0 && std::isfinite( c.kg ) && c.heatJ >= 0 && std::isfinite( c.heatJ ) &&
				c.radiusM > 0 && c.radiusM < .1f && c.widthM > 0 && c.lifetime > 0 &&
				simd_length_squared( c.localCm ) < 1.e14f && simd_length_squared( c.velocityMps ) < 1.e6f ) )
			throw std::domain_error( "Invalid material carrier" );
		totals.offered.add( c.kg, c.heatJ );
		if ( rows.size() == capacity ) {
			++totals.denials;
			totals.refused.add( c.kg, c.heatJ );
			return false;
		}
		c.id = ++next;
		if ( lift )
			++totals.reentrained;
		++totals.births;
		rows.push_back( c );
		totals.peak = std::max( totals.peak, unsigned( rows.size() ) );
		return true;
	}

public:
	AirCargo() : events( std::make_unique<Passage[]>( capacity ) ) { rows.reserve( capacity ); }
	AirCargo( const AirCargo& other ) : AirCargo() { *this = other; }
	AirCargo& operator=( const AirCargo& other ) {
		if ( this != &other ) {
			next = other.next;
			totals = other.totals;
			rows = other.rows;
		}
		return *this;
	}
	std::span<const Carrier> active() const { return rows; }
	const Balance& balance() const { return totals; }
	void shift( V3 delta ) {
		for ( auto& c : rows )
			c.localCm += delta;
	}
	uint64_t digest() const {
		if ( !next && !totals.denials )
			return 0;
		uint64_t h = next;
		auto add = [&]( uint64_t word ) { h = ( h ^ word ) * 1099511628211ull; };
		const auto scalar = [&]( float x ) { add( std::bit_cast<uint32_t>( x ) ); };
		for ( const auto& q : rows ) {
			add( unsigned( q.kind ) );
			add( q.id );
			add( q.seed );
			if ( q.source ) {
				add( q.source );
				scalar( q.moisture.ratio );
				if ( q.continuous() ) {
					add( q.path.cursor );
					add( q.path.filled );
					for ( const auto& d : q.path.increments ) {
						scalar( d.x );
						scalar( d.y );
						scalar( d.z );
						scalar( d.w );
					}
				}
			}
			for ( int j = 0; j < 3; ++j ) {
				scalar( q.localCm[j] );
				scalar( q.velocityMps[j] );
			}
			if ( q.birthFraction )
				scalar( q.birthFraction );
			scalar( q.age );
			scalar( q.lifetime );
			scalar( q.radiusM );
			scalar( q.widthM );
			scalar( q.releaseM );
			add( std::bit_cast<uint64_t>( q.heatJ ) );
			add( std::bit_cast<uint64_t>( q.kg ) );
		}
		add( totals.denials );
		add( totals.collisions );
		for ( auto b : { totals.offered, totals.refused, totals.settled, totals.retired } ) {
			add( std::bit_cast<uint64_t>( b.kg ) );
			add( std::bit_cast<uint64_t>( b.heatJ ) );
		}
		add( std::bit_cast<uint64_t>( totals.cooledJ ) );
		return h;
	}
	bool lift( const surface::Lift& event ) {
		if ( !surface::settled::profile( event.kind ) ||
			 !( event.birthFraction >= 0.f && event.birthFraction <= 1.f && event.workJ > 0 && event.kg > 0 &&
				event.radiusM > 0 && std::abs( simd_length_squared( event.normal ) - 1.f ) < .001f ) )
			return false;
		const auto& d = grain( event.kind );
		Carrier item;
		item.kind = event.kind;
		item.birthFraction = event.birthFraction;
		item.kg = event.kg;
		item.heatJ = event.heatJ;
		item.radiusM = event.radiusM;
		item.widthM = item.releaseM = std::max( .006f, event.radiusM );
		item.lifetime = d.lifeSeconds;
		item.localCm = event.pointCm + event.normal * ( 100.f * event.radiusM + .004f );
		item.seed = field_sample::mixBits( unsigned( event.receiver ) ^ unsigned( next + 1 ) );
		item.velocityMps = event.normal * float( std::sqrt( 2. * event.workJ / event.kg ) );
		return insert( item, true );
	}
	void supply( const Release& r, V3 origin, float ambientK ) {
		if ( !( r.radiusCm > 0 && r.source && r.serial && r.temperatureK > 0 && r.temperatureK < 5000 &&
				ambientK > 0 && r.spread >= 0 ) )
			throw std::invalid_argument( "Malformed source" );
		for ( unsigned i = 0; i < products.size(); ++i ) {
			const double payload = r.massKg[i];
			if ( !std::isfinite( payload ) || payload < 0 )
				throw std::invalid_argument( "Bad source mass" );
			if ( payload == 0 )
				continue;
			const auto type = products[i];
			const auto& d = grain( type );
			const float ref = .0005f * ( d.minMm + d.maxMm );
			const unsigned n =
				d.extinctionM2Kg > 0
					? 1u
					: unsigned(
						  std::clamp( std::ceil( payload / sphereKg( ref * 100.f, d.densityKgM3 ) ), 1., 8. ) );
			for ( unsigned j = 0; j < n; ++j ) {
				Carrier c;
				c.seed =
					field_sample::cellKey( r.seed, unsigned( r.serial ), i + unsigned( r.serial >> 32 ), j );
				const auto roll = [&]( unsigned k ) {
					return field_sample::unitSample( c.seed + 0x6d2b79f5u * k );
				};
				const float az = 6.2831853f * roll( 0 );
				const V3 side = { std::cos( az ), std::sin( az ), 0 };
				const float spread = r.spread * ( .5f + roll( 1 ) );
				c.kind = type;
				c.kg = payload / n;
				if ( r.gasVolumeM3 > 0 ) {
					c.source = r.source;
					if ( type == FieldKind::Condensate )
						c.moisture = moist::Exhaust::source( c.kg, r.gasVolumeM3, r.temperatureK );
				}
				c.radiusM = .001f * std::lerp( d.minMm, d.maxMm, roll( 2 ) );
				if ( !c.cloud() ) {
					const float effective =
						float( std::cbrt( c.kg / ( 4. * std::numbers::pi / 3. * d.densityKgM3 ) ) );
					c.radiusM = std::clamp( effective, .001f * d.minMm, .001f * d.maxMm );
				}
				c.widthM = c.releaseM = std::max( c.radiusM, .01f * r.radiusCm );
				c.lifetime = d.lifeSeconds * ( .82f + .36f * roll( 3 ) );
				c.localCm = ( r.worldCm - origin ) +
							side * ( ( c.cloud() ? .13f : .82f ) * r.radiusCm * std::sqrt( roll( 4 ) ) ) +
							V3{ 0, 0, 100.f * c.radiusM + .008f };
				c.velocityMps =
					( V3{ 0, 0, 1 } + spread * side ) * ( r.outflowMps * ( .87f + .26f * roll( 5 ) ) );
				const float hot = d.hotK > 0 ? std::min( r.temperatureK, d.hotK ) : r.temperatureK;
				c.heatJ = c.kg * d.heatJkgK * std::max( 0.f, hot - ambientK );
				insert( c, false );
			}
		}
	}
	template <class Scene, class Screens, class Deposit>
	void step( const Scene& scene, const Screens& cover, const Forcing& field, V3 focus,
			   const Deposit& deposit ) {
		stepBatch( scene, cover, field, focus, deposit, []( size_t count, const auto& query ) {
			::engine::physics::collision::qbvh4Settings().forQueries( count, query );
		} );
	}
	template <class Scene, class Screens, class Deposit, class Dispatch>
	void stepBatch( const Scene& scene, const Screens& cover, const Forcing& field, V3 focus,
					const Deposit& deposit, const Dispatch& dispatch ) {
		if ( rows.empty() )
			return;
		if ( !field.valid() )
			throw std::logic_error( "Invalid gas state" );
		const float rho = airDensityKgM3( field.airC, field.humidity );
		dispatch( rows.size(),
				  [&]( size_t i ) { events[i] = trace( rows[i], scene, cover, field, rho, focus ); } );
		const moist::Environment mixture( field.airC, field.humidity );
		size_t keep = 0;
		for ( size_t i = 0; i < rows.size(); ++i ) {
			auto& c = rows[i];
			const auto& e = events[i];
			totals.cooledJ += e.cooledJ;
			bool spent = e.end;
			if ( e.receiver ) {
				++totals.collisions;
				const float vn = simd_dot( e.normal, e.relative );
				const V3 slide = e.relative - vn * e.normal;
				// Airborne vapour has no material impact. Account for gas leaving
				// the resolved volume separately before asking the receiving surface.
				if ( c.moisture.ratio > 0 ) {
					const double share = c.suspendedFraction( mixture );
					totals.retired.add( c.kg * ( 1. - share ), c.heatJ * ( 1. - share ) );
					if ( share <= 0. )
						continue;
					c.kg *= share;
					c.heatJ *= share;
				}
				surface::Parcel packet{
					c.kind, c.kg, c.heatJ, c.radiusM, std::max( -vn, 0.f ), simd_length( slide ) };
				const auto result =
					surface::deliverOnFace( deposit, e.receiver, e.localPoint, packet, e.normal );
				if ( !( result.retainedKg >= 0 && result.retainedKg <= c.kg && result.retainedHeatJ >= 0 &&
						result.retainedHeatJ <= c.heatJ &&
						std::abs( result.rejectedKg + result.retainedKg - c.kg ) <= 1.e-12 * c.kg &&
						std::abs( result.rejectedHeatJ + result.retainedHeatJ - c.heatJ ) <=
							1.e-12 * c.heatJ ) )
					throw std::logic_error( "Carrier transfer mismatch" );
				totals.settled.add( result.retainedKg, result.retainedHeatJ );
				c.kg = result.rejectedKg;
				c.heatJ = result.rejectedHeatJ;
				// A parcel meeting a solid either sticks, deflects
				// with reduced energy in its surface frame, or joins
				// the unresolved near-surface material ledger.
				const auto host = c.velocityMps - e.relative;
				const V3 scatter = .58f * slide - .18f * std::min( 0.f, vn ) * e.normal;
				spent |= c.kg <= .0001 * packet.kg || c.cloud() || simd_length_squared( scatter ) < .01f;
				c.velocityMps = host + scatter;
			}
			if ( spent )
				totals.retired.add( c.kg, c.heatJ );
			else {
				if ( keep != i )
					rows[keep] = c;
				++keep;
			}
		}
		rows.resize( keep );
	}
};
} // namespace orra::physics::field
