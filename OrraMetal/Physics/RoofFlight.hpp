#pragma once
#include "RoofRelease.hpp"
#include "AirColumn.hpp"
#include "Aerosol.hpp"
#include "SimulationTime.hpp"
#include "Resources/Generated/RunoffFlight.hpp"
#include "Resources/Generated/FluidResponse.hpp"
#include <algorithm>
#include <bit>
#include <memory>
#include <numbers>
#include <span>
#include <vector>
#include <utility>

namespace orra::physics::roof {
// Each row carries a finite share of a release. Camera-facing quadrature
// never creates or consumes water. Local coordinates match the rigid index.
inline constexpr auto& flightLaw = resources::RunoffFlight::Fresh.data;
inline constexpr float tensionNm = resources::FluidResponse::QuayWater.data.tensionNm;
inline constexpr float liquidKgM3 = substance( Material::Water ).densityKgM3;
static_assert( flightLaw.minimumSeed > 0 && flightLaw.maximumSeed >= flightLaw.minimumSeed &&
			   flightLaw.maximumSeed < 1 && flightLaw.gasWeBreak > 0 && flightLaw.secondaryRatio >= 0 &&
			   flightLaw.secondaryRatio < 1 && flightLaw.secondaryReturn >= 0 &&
			   flightLaw.secondaryReturn < 1 && flightLaw.ejectRadiusRatio > 0 &&
			   flightLaw.ejectRadiusRatio < 1 && flightLaw.onsetWe > 0 &&
			   flightLaw.saturationWe > flightLaw.onsetWe && flightLaw.maxNormalShare < 1 &&
			   flightLaw.maxNormalShare > 0 && flightLaw.sprayRatio > 0 && flightLaw.sprayRatio < 1 &&
			   flightLaw.retireAfterS > 0 && flightLaw.lowCm < 0 && flightLaw.districtRadiusCm > 0 &&
			   tensionNm > 0 );

inline uint32_t mixSeed( uint32_t i ) {
	i ^= i >> 16;
	i *= 0x7feb352du;
	i ^= i >> 15;
	i *= 0x846ca68bu;
	return i ^ ( i >> 16 );
}
inline float sample01( uint32_t seed ) {
	return float( mixSeed( seed ) >> 8 ) * 0x1p-24f;
}
enum class Phase : uint8_t { Thread, Train, Bead, Spray };
enum class Receiver : uint8_t { InFlight, Street, Water, Roof, Solid, LeftDomain };
struct Parcel {
	V3 centreCm{}, velocityMps{}, trailCm{};
	uint64_t id{}, serial{};
	double volumeM3{};
	uint32_t source{}, seed{};
	float radiusCm{}, inletCm{}, inletMps{}, ageS{}, durationS{}, start{}, remainingGrowth{};
	Phase phase = Phase::Bead;
	bool strand() const { return phase == Phase::Thread || phase == Phase::Train; }
};
struct Account {
	uint64_t accepted{}, denied{}, breaks{}, street{}, water{}, roof{}, solid{}, departed{}, sprays{},
		limited{};
	unsigned peak{};
	double admittedM3{}, transitM3{}, filmM3{}, waterM3{}, roofM3{}, solidM3{}, departedM3{}, sprayM3{},
		strikeJ{}, sprayJ{}, fromFilmM3{}, releaseJ{};
	uint64_t sheetPairs{}, sheetLimited{};
	double errorM3() const {
		return admittedM3 + fromFilmM3 - ( transitM3 + filmM3 + waterM3 + roofM3 + solidM3 + departedM3 );
	}
};
// The force and first intersection are resolved on immutable indices.
// Only the caller can pay a receiving reservoir after all workers join.
struct Arrival {
	V3 pointCm{}, normal{}, surfaceMps{};
	uint64_t target{};
	float fraction{};
	Receiver receiver{};
	bool pinch{};
};
inline float normalWeber( float radiusCm, float speedMps ) {
	return liquidKgM3 * .02f * radiusCm * speedMps * speedMps / tensionNm;
}
inline float radiusForM3( double volume ) {
	return float( 100. * std::cbrt( volume * ( .75 / std::numbers::pi ) ) );
}
// Linear capillary growth integrated along a stretched jet. Number of
// e-folds, not a hard-coded time to detach. See RunoffResearch.md.
inline bool advanceThread( Parcel& p, float dt, float airKgM3, float slip2 ) {
	const float u = std::max( .00001f, simd_length( p.velocityMps ) );
	p.radiusCm = p.inletCm * std::sqrt( p.inletMps / std::max( u, p.inletMps ) );
	const float r = .01f * p.radiusCm;
	const float growth = .343f * std::sqrt( tensionNm / ( liquidKgM3 * r * r * r ) );
	p.remainingGrowth -= dt * growth;
	const float gasWe = 2.f * r * airKgM3 * slip2 / tensionNm;
	if ( p.remainingGrowth > 0 && gasWe < flightLaw.gasWeBreak )
		return false;
	// One wavelength of jet goes into a volume-equivalent sphere. The air
	// shear bound is applied to a diameter, never directly to its mass.
	const float rp = 1.8915f * p.radiusCm;
	const float limit = gasWe > 0 ? p.radiusCm * flightLaw.gasWeBreak / gasWe : rp;
	p.radiusCm = std::min( radiusForM3( p.volumeM3 ), std::min( rp, limit ) );
	p.phase = Phase::Train;
	return true;
}
struct Ambient {
	V3 gravityMps2{}, windMps{};
	float airKgM3{};
	air_motion::Domain eddy{};
};
template <class Scene, class Panels, class Basin>
inline Arrival travel( Parcel& p, float seconds, const Ambient& air, const Scene& scene, const Panels& panels,
					   const Basin& basin ) {
	Arrival result{};
	const float start = p.start;
	p.start = 0;
	const float dt = seconds * ( 1.f - start );
	if ( !( dt > 0 ) )
		return result;
	const auto wind = air_motion::incidentMps( air.eddy, p.centreCm, air.windMps, p.radiusCm );
	const auto old = p.velocityMps;
	const auto rel = old - wind;
	const auto gravity = air.gravityMps2 * ( 1.f - air.airKgM3 / liquidKgM3 );
	const auto drag = aerosol::resistance( Material::Water, p.radiusCm, air.airKgM3 );
	// Implicit drag with a midpoint predictor keeps a falling drop close to
	// terminal velocity even in a strong cross-flow.
	const V3 mid = ( rel + gravity * ( .5f * dt ) ) * drag.decay( rel, .5f * dt );
	p.velocityMps = wind + ( rel + gravity * dt ) * drag.decay( mid, dt );
	const V3 d = ( old + p.velocityMps ) * ( 50.f * dt );
	const V3 end = p.centreCm + d;
	if ( p.phase == Phase::Thread )
		result.pinch = advanceThread( p, dt, air.airKgM3, simd_length_squared( mid ) );
	// Only the actual stream head requests a contact. The tail represents
	// earlier positions within its release interval and has no second mass.
	const auto hit = scene.sweepSphere( p.centreCm, end, p.radiusCm, ~0u, 0, start, 1.f );
	const float hard = hit.b ? std::clamp( ( hit.fraction - start ) / ( 1.f - start ), 0.f, 1.f ) : 1.f;
	const float panel = panels.first( p.centreCm, p.centreCm + d * hard, false );
	const V3 last = p.centreCm + d * ( hard * panel );
	const auto wet = basin.entry( p.centreCm, last, p.radiusCm );
	float alpha = hard * panel;
	if ( wet.reach ) {
		result.receiver = Receiver::Water;
		result.target = wet.reach;
		result.pointCm = wet.pointCm;
		result.normal = { 0, 0, 1 };
		result.surfaceMps = wet.currentMps;
		alpha *= wet.fraction;
	} else if ( panel < 1.f ) {
		result.receiver = Receiver::Roof;
		result.pointCm = last;
	} else if ( hit.b ) {
		result.receiver = Receiver::Solid;
		result.target = hit.b;
		result.pointCm = hit.pointCm;
		result.normal = hit.normal;
		result.surfaceMps = d / ( 100.f * dt ) - hit.relativeMps;
	}
	result.fraction = start + ( 1.f - start ) * alpha;
	p.centreCm += d * alpha;
	p.velocityMps = old + ( p.velocityMps - old ) * alpha;
	p.ageS += dt * alpha;
	if ( p.strand() ) {
		const float tail = std::min( p.ageS, p.durationS );
		p.trailCm = -100.f * tail * ( p.velocityMps - ( p.velocityMps - old ) * ( .5f * tail / dt ) );
	}
	if ( result.receiver == Receiver::InFlight &&
		 ( p.ageS >= flightLaw.retireAfterS || p.centreCm.z < flightLaw.lowCm ||
		   simd_any( simd_abs( p.centreCm.xy ) > flightLaw.districtRadiusCm ) ) )
		result.receiver = Receiver::LeftDomain;
	return result;
}

struct Rebound {
	Parcel child{};
	double joules{};
};
inline Rebound secondary( const Parcel& p, const Arrival& h, double incidentJ ) {
	if ( p.phase == Phase::Spray || !( incidentJ > 0 ) )
		return {};
	const auto n = h.normal;
	const float speed = std::max( 0.f, -simd_dot( p.velocityMps, n ) );
	const float we = normalWeber( p.radiusCm, speed );
	if ( we <= flightLaw.onsetWe )
		return {};
	const float f =
		std::min( 1.f, ( we - flightLaw.onsetWe ) / ( flightLaw.saturationWe - flightLaw.onsetWe ) );
	const double budget =
		p.volumeM3 * f * ( p.phase == Phase::Thread ? flightLaw.secondaryReturn : flightLaw.secondaryRatio );
	if ( !( budget > 0 ) )
		return {};
	Parcel child;
	child.phase = Phase::Spray;
	child.source = p.source;
	child.serial = p.serial;
	child.seed = mixSeed( p.seed + 0x66526167u );
	child.radiusCm = std::min( flightLaw.ejectRadiusRatio * p.radiusCm, radiusForM3( budget ) );
	const float azimuth = sample01( child.seed ) * 2.f * std::numbers::pi_v<float>;
	const V3 t = simd_normalize( simd_cross( n, std::abs( n.z ) > .75f ? V3{ 0, 1, 0 } : V3{ 0, 0, 1 } ) );
	const V3 direction = std::cos( azimuth ) * t + std::sin( azimuth ) * simd_cross( n, t );
	const float vertical = flightLaw.maxNormalShare * ( .25f + .75f * sample01( child.seed + 1 ) );
	child.velocityMps = speed * ( vertical * n + flightLaw.sprayRatio * direction );
	child.centreCm = h.pointCm + child.radiusCm * n;
	child.start = h.fraction;
	// Charge the full new liquid-air area. For an upward collision the
	// smaller spray bead starts below the incoming centre.
	// No unbilled spray when a small or slow drop arrives.
	const double specific =
		.5 * simd_length_squared( child.velocityMps ) + 300. * tensionNm / ( liquidKgM3 * child.radiusCm );
	child.volumeM3 = std::min( budget, incidentJ / ( specific * liquidKgM3 ) );
	constexpr double sphere = 4.e-6 * std::numbers::pi / 3.;
	if ( child.volumeM3 < sphere * std::pow( double( child.radiusCm ), 3 ) * ( 1. - 1.e-6 ) )
		return {};
	return { child, child.volumeM3 * liquidKgM3 * specific };
}
class Flights {
public:
	static constexpr unsigned capacity = 16384;

private:
	std::vector<Parcel> rows;
	std::unique_ptr<Arrival[]> events;
	Account ledger{};
	uint64_t next{};
	void append( Parcel p ) {
		p.id = ++next;
		rows.push_back( p );
		ledger.peak = std::max( ledger.peak, unsigned( rows.size() ) );
	}

public:
	Flights() : events( std::make_unique<Arrival[]>( capacity ) ) { rows.reserve( capacity ); }
	Flights( const Flights& q ) : Flights() { *this = q; }
	Flights& operator=( const Flights& q ) {
		if ( this != &q ) {
			rows = q.rows;
			ledger = q.ledger;
			next = q.next;
		}
		return *this;
	}
	std::span<const Parcel> active() const { return rows; }
	const Account& account() const { return ledger; }
	void shift( V3 d ) {
		for ( auto& p : rows )
			p.centreCm += d;
	}
	// Atomically reserve both opposite rims before the sheet releases
	// the water. Droplet offsets, unlike collector origins, are local.
	bool sprayPair( const Parcel& a, const Parcel& b, double workJ ) {
		const auto good = []( const Parcel& p ) {
			return p.phase == Phase::Spray && p.serial && p.source && p.volumeM3 > 0 && p.volumeM3 < 1. &&
				   p.start >= 0 && p.start <= 1 && p.radiusCm > 0 &&
				   p.radiusCm <= radiusForM3( p.volumeM3 ) * 1.00001f &&
				   simd_length_squared( p.centreCm ) < 1.e14f && simd_length_squared( p.velocityMps ) < 1.e6f;
		};
		if ( !good( a ) || !good( b ) || a.source != b.source || a.serial != b.serial || a.seed == b.seed ||
			 !( workJ >= 0 && workJ < 1.e10 ) )
			throw std::invalid_argument( "Invalid paired film spray" );
		if ( capacity - rows.size() < 2 ) {
			++ledger.sheetLimited;
			return false;
		}
		append( a );
		append( b );
		++ledger.sheetPairs;
		ledger.fromFilmM3 += a.volumeM3 + b.volumeM3;
		ledger.transitM3 += a.volumeM3 + b.volumeM3;
		ledger.releaseJ += workJ;
		return true;
	}
	bool admit( const Release& offer, V3 originCm ) {
		if ( !offer.source || !offer.serial ||
			 !( offer.volumeM3 > 0 && offer.volumeM3 < 1.e3 && offer.radiusCm > 0 && offer.radiusCm <= 1000 &&
				offer.durationS > 0 && offer.durationS <= 1 && offer.ageS >= 0 &&
				offer.ageS <= SimulationTick + 1.e-7 && offer.strands >= 1 && offer.strands <= 3 &&
				( offer.runnel ? offer.drops == 0 : offer.drops >= 1 && offer.strands == 1 ) &&
				simd_length_squared( offer.velocityMps ) < 1.e6f &&
				simd_length_squared( offer.worldCm ) < 1.e14f && simd_length_squared( offer.aCm ) < 1.e14f &&
				simd_length_squared( offer.bCm ) < 1.e14f ) )
			throw std::invalid_argument( "Invalid detached water" );
		if ( offer.strands > capacity - rows.size() ) {
			++ledger.denied;
			return false;
		}
		for ( unsigned i = 0; i < offer.strands; ++i ) {
			Parcel p;
			p.centreCm = strand( offer, i ) - originCm;
			p.velocityMps = offer.velocityMps;
			p.source = offer.source;
			p.serial = offer.serial;
			p.seed = mixSeed( offer.seed + i * 0x9e3779b9u );
			p.volumeM3 = offer.volumeM3 / offer.strands;
			p.start = std::clamp( 1.f - float( offer.ageS / SimulationTick ), 0.f, 1.f );
			p.durationS = float( offer.durationS );
			p.radiusCm = p.inletCm = std::min( offer.radiusCm, radiusForM3( p.volumeM3 ) );
			p.inletMps = simd_length( p.velocityMps );
			if ( offer.runnel && p.inletMps > 0 ) {
				p.phase = Phase::Thread;
				const auto initial = flightLaw.minimumSeed +
									 sample01( p.seed ) * ( flightLaw.maximumSeed - flightLaw.minimumSeed );
				p.remainingGrowth = -std::log( initial );
			} else if ( offer.drops > 1 )
				p.phase = Phase::Train;
			append( p );
		}
		++ledger.accepted;
		ledger.admittedM3 += offer.volumeM3;
		ledger.transitM3 += offer.volumeM3;
		return true;
	}
	template <class Jobs, class Scene, class Panels, class Water, class Sink>
	void step( const Jobs& jobs, const Ambient& air, const Scene& scene, const Panels& panels, Water& basin,
			   const Sink& sink ) {
		if ( rows.empty() )
			return;
		const auto count = unsigned( rows.size() );
		constexpr unsigned grain = 96;
		jobs( ( count + grain - 1 ) / grain, [&]( size_t k ) {
			for ( unsigned i = unsigned( k ) * grain; i < std::min( count, unsigned( k + 1 ) * grain ); ++i )
				events[i] = travel( rows[i], SimulationTick, air, scene, panels, std::as_const( basin ) );
		} );
		unsigned out = 0;
		// Appending a spray schedules a single bounded second traversal.
		// Its starting fraction is the original impact time. IDs stay
		// monotone even as the spent parents are compacted in place.
		for ( unsigned i = 0; i < rows.size(); ++i ) {
			if ( i >= count )
				events[i] = travel( rows[i], SimulationTick, air, scene, panels, std::as_const( basin ) );
			const auto p = rows[i];
			const auto& h = events[i];
			ledger.breaks += h.pinch;
			if ( h.receiver == Receiver::InFlight ) {
				if ( i != out )
					rows[out] = p;
				++out;
				continue;
			}
			const double m3 = p.volumeM3;
			const V3 momentum = float( liquidKgM3 * m3 ) * ( p.velocityMps - h.surfaceMps );
			ledger.transitM3 -= m3;
			switch ( h.receiver ) {
				case Receiver::LeftDomain:
					ledger.departedM3 += m3;
					++ledger.departed;
					continue;
				case Receiver::Water:
					if ( basin.disturb( h.pointCm, momentum, p.radiusCm, m3 ) ) {
						ledger.waterM3 += m3;
						++ledger.water;
						continue;
					}
					// Rejected outside the active reach. Account it explicitly.
					ledger.departedM3 += m3;
					++ledger.departed;
					continue;
				case Receiver::Solid:
				case Receiver::Roof:
					break;
				default:
					throw std::logic_error( "Unknown discharge receiver" );
			}
			// Reservoirs publish one receipt. Child mass and recoil leave
			// the parent before the remaining impulse is paid to the street.
			if ( h.receiver == Receiver::Solid && h.normal.z > 0 && sink.street( h.target, h.pointCm ) ) {
				const double normal = std::max( 0.f, -simd_dot( p.velocityMps, h.normal ) );
				const double work = .5 * m3 * liquidKgM3 * normal * normal;
				auto offer = secondary( p, h, work );
				if ( offer.child.volumeM3 > 0 && rows.size() >= capacity ) {
					++ledger.limited;
					offer = {};
				}
				const auto& e = offer.child;
				const double retained = m3 - e.volumeM3;
				const V3 retainedImpulse = momentum - float( e.volumeM3 * liquidKgM3 ) * e.velocityMps;
				if ( sink.film( h.pointCm, retained, retainedImpulse ) ) {
					++ledger.street;
					ledger.filmM3 += retained;
					ledger.strikeJ += work;
					if ( e.volumeM3 > 0 ) {
						++ledger.sprays;
						ledger.sprayM3 += e.volumeM3;
						ledger.sprayJ += offer.joules;
						append( e );
						ledger.transitM3 += e.volumeM3;
					}
					continue;
				}
			}
			// Canopy crossings are already one-sided. A rigid contact
			// needs separate proof that it belongs to the upper skin.
			const auto feed = [&]() {
				if ( h.receiver == Receiver::Roof )
					return sink.roof( h.pointCm, p.source, m3 );
				if constexpr ( requires { sink.roof( h.pointCm, p.source, m3, h.normal ); } ) {
					if ( h.normal.z > 0 && simd_dot( p.velocityMps - h.surfaceMps, h.normal ) < 0 )
						return sink.roof( h.pointCm, p.source, m3, h.normal );
				}
				return false;
			};
			if ( feed() ) {
				++ledger.roof;
				ledger.roofM3 += m3;
				continue;
			}
			sink.solid( h.target, h.pointCm, momentum, m3 );
			++ledger.solid;
			ledger.solidM3 += m3;
		}
		rows.resize( out );
	}
	uint64_t digest() const {
		if ( !next && !ledger.denied )
			return 0;
		uint64_t h = 0xcbf29ce484222325ULL;
		const auto add = [&]( uint64_t x ) { h = ( h ^ x ) * 0x100000001b3ULL; };
		const auto scalar = [&]( float x ) { add( std::bit_cast<uint32_t>( x ) ); };
		add( next );
		add( ledger.denied );
		add( ledger.limited );
		if ( ledger.sheetPairs || ledger.sheetLimited ) {
			add( ledger.sheetPairs );
			add( ledger.sheetLimited );
			add( std::bit_cast<uint64_t>( ledger.fromFilmM3 ) );
			add( std::bit_cast<uint64_t>( ledger.releaseJ ) );
		}
		for ( double d : { ledger.admittedM3, ledger.transitM3, ledger.filmM3, ledger.waterM3, ledger.roofM3,
						   ledger.solidM3, ledger.departedM3, ledger.sprayM3, ledger.strikeJ, ledger.sprayJ } )
			add( std::bit_cast<uint64_t>( d ) );
		for ( const auto& p : rows ) {
			add( p.source );
			add( p.seed );
			add( p.id );
			add( p.serial );
			add( unsigned( p.phase ) );
			add( std::bit_cast<uint64_t>( p.volumeM3 ) );
			for ( V3 v : { p.centreCm, p.velocityMps, p.trailCm } )
				for ( int k = 0; k < 3; ++k )
					scalar( v[k] );
			for ( float x :
				  { p.radiusCm, p.inletCm, p.inletMps, p.ageS, p.durationS, p.remainingGrowth, p.start } )
				scalar( x );
		}
		return h;
	}
};
} // namespace orra::physics::roof
