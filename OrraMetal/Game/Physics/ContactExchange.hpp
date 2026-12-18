#pragma once
#include "Engine/Core/Resource.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Core/Scene.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

// A read-only, post-solve view. No owning pointers, gameplay permissions or
// instructions to apply an impulse. Witnesses live until update() returns.
namespace orra::physics::exchange {
enum class Phase : uint8_t { Unknown, First, Persisting, Leaving };
enum class Source : uint8_t { Unknown, Rigid, Cloth, Support, Travel, Liquid };
struct Triangle {
	std::array<uint32_t, 3> sites{};
	V3 barycentric{};
};
struct Chart {
	uint64_t cut{};				// stable registration, one-based within the recipient
	uint32_t site = UINT32_MAX; // single source site or interpolated triangle
	V2 grid{};					// local material coordinates in cells
	std::optional<Triangle> triangle{};
};
// Dissipated energy, including its sliding contribution. An assignment
// belongs to just this endpoint of just this witness. No equal apportionment.
struct Settlement {
	double dissipatedJ{}, slidingJ{};
};
struct Side {
	uint64_t owner{}, generation{}, feature{};
	std::optional<V3> localCm{};
	std::optional<Chart> chart{};
	std::optional<Uuid> material{};
	std::optional<Settlement> allocated{};
	std::optional<double> areaCm2{}; // resolved recipient footprint, if known
};
struct Impulse {
	double normalNs{};
	V3 tangentNs{};
};
struct Observation {
	uint64_t tick{};
	uint32_t pair{}, ordinal{};
	double fraction{}; // within the physical step. End-pose-only samples use 1.
	Side a{}, b{};
	V3 pointCm{}; // simulation frame
	V3 normal{};  // B toward A
	// A minus B at the same site, immediately before and after the solve.
	// Omit for positional observations that cannot resolve the two velocities.
	std::optional<V3> relativeBeforeMps{}, relativeAfterMps{};
	Phase phase{};
	std::optional<Impulse> impulse{}; // on A, including the full committed solve
};
struct Batch {
	std::span<const Observation> rows{};
	std::optional<Settlement> payment{};
	Source source{};
	uint64_t producer{}; // stable stream identity within source, nonzero
};
inline bool finite( V3 p ) {
	return std::isfinite( p.x ) && std::isfinite( p.y ) && std::isfinite( p.z );
}
inline bool valid( const Settlement& s ) {
	return s.slidingJ >= 0. && s.dissipatedJ >= s.slidingJ && std::isfinite( s.dissipatedJ );
}
inline bool valid( const Chart& c ) {
	if ( !c.cut || !std::isfinite( c.grid.x ) || !std::isfinite( c.grid.y ) )
		return false;
	if ( !c.triangle )
		return c.site != UINT32_MAX;
	const auto& [s, b] = *c.triangle;
	constexpr float tol = 8 * std::numeric_limits<float>::epsilon();
	return c.site == UINT32_MAX && s[0] != UINT32_MAX && s[1] != UINT32_MAX && s[2] != UINT32_MAX &&
		   s[0] != s[1] && s[1] != s[2] && s[0] != s[2] && finite( b ) && b.x >= 0 && b.y >= 0 && b.z >= 0 &&
		   std::abs( b.x + b.y + b.z - 1.f ) <= tol;
}
inline bool valid( const Side& s ) {
	return s.owner && s.generation && ( !s.localCm || finite( *s.localCm ) ) &&
		   ( !s.chart || valid( *s.chart ) ) && ( !s.material || bool( *s.material ) ) &&
		   ( !s.allocated || valid( *s.allocated ) ) &&
		   ( !s.areaCm2 || ( *s.areaCm2 > 0. && std::isfinite( *s.areaCm2 ) ) );
}
inline bool valid( const Batch& batch ) {
	if ( batch.rows.empty() || batch.source == Source::Unknown || batch.source > Source::Liquid ||
		 !batch.producer || ( batch.payment && !valid( *batch.payment ) ) )
		return false;
	const auto& first = batch.rows.front();
	auto same = []( const Side& a, const Side& b ) {
		return a.owner == b.owner && a.generation == b.generation;
	};
	const Observation* last = nullptr;
	long double slide = 0., other = 0.;
	bool backed = false;
	for ( const auto& row : batch.rows ) {
		if ( row.tick != first.tick || row.pair != first.pair ||
			 ( last && ( row.ordinal <= last->ordinal || row.fraction < last->fraction ) ) ||
			 !( row.fraction >= 0. && row.fraction <= 1. ) || row.phase > Phase::Leaving ||
			 !same( row.a, first.a ) || !same( row.b, first.b ) || !valid( row.a ) || !valid( row.b ) ||
			 !finite( row.pointCm ) || !finite( row.normal ) ||
			 std::abs( simd_dot( row.normal, row.normal ) - 1.f ) > 1.e-4f ||
			 ( row.relativeBeforeMps && !finite( *row.relativeBeforeMps ) ) ||
			 ( row.relativeAfterMps && !finite( *row.relativeAfterMps ) ) )
			return false;
		last = &row;
		bool impulseAtWitness = false;
		if ( row.impulse ) {
			const auto& j = *row.impulse;
			if ( !( j.normalNs >= 0. ) || !std::isfinite( j.normalNs ) || !finite( j.tangentNs ) ||
				 std::abs( simd_dot( j.tangentNs, row.normal ) ) > 1.e-5 * std::max( 1., j.normalNs ) )
				return false;
			impulseAtWitness = j.normalNs > 0. || simd_any( j.tangentNs != V3{} );
			backed |= impulseAtWitness;
		}
		for ( auto s : { &row.a, &row.b } )
			if ( s->allocated ) {
				if ( !batch.payment || !row.impulse ||
					 ( s->allocated->dissipatedJ > 0. && !impulseAtWitness ) ||
					 ( s->allocated->slidingJ > 0. && !simd_any( row.impulse->tangentNs != V3{} ) ) )
					return false;
				slide += s->allocated->slidingJ;
				other += s->allocated->dissipatedJ - s->allocated->slidingJ;
			}
	}
	if ( !batch.payment )
		return true;
	const auto& p = *batch.payment;
	const double tol = 16. * std::numeric_limits<double>::epsilon() * p.dissipatedJ;
	return ( backed || p.dissipatedJ == 0. ) && slide <= p.slidingJ + tol &&
		   other <= p.dissipatedJ - p.slidingJ + tol;
}
// Producers issue one complete batch per (source,producer,tick,pair).
// Incomplete, unrelated or overpaid data never reaches a consumer.
template <class Observer> bool publish( const Batch& batch, Observer& observer ) {
	if ( !valid( batch ) )
		return false;
	observer.update( batch );
	return true;
}
} // namespace orra::physics::exchange
