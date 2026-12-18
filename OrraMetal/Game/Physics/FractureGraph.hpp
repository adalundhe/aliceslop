#pragma once
#include "Engine/Physics/Collision/RigidGeometry.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Physics/Matter.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>

namespace orra::physics::fracture {
// Four bits of permanent loss per joint keep surviving paths and
// partial failures in one word, independent of the authored structure.
inline constexpr unsigned pieceLimit = 12, seamLimit = 16;
using Wear = uint64_t;
inline unsigned lost( Wear wear, unsigned seam ) {
	return ( wear >> ( 4 * seam ) ) & 15;
}

// Joint properties describe the mounting, independent of bulk density.
inline const Substance& joint( Material material ) {
	const auto& s = substance( material );
	if ( !( s.shearKPa > 0 && s.separationJm2 > 0 ) )
		throw std::logic_error( "Unsupported bonded material" );
	return s;
}

struct Piece {
	Material material;
	V3 centreCm, halfCm;
};
struct Seam {
	unsigned a, b;
	V3 centreCm, normal; // Normal points out of A towards B.
	float areaM2, strengthNs, radiusM, workJ;
};

struct Pattern {
	std::array<Piece, pieceLimit> pieces{};
	std::array<Seam, seamLimit> seams{};
	unsigned count = 0, joints = 0, anchors = 0;
	unsigned all() const { return ( 1u << count ) - 1; }

	// All members are expressed in one local frame. Bond the actual
	// shared area of each face. Point and edge contacts have no area.
	// Author fixed attachments anywhere in the graph, in any order.
	unsigned member( Material material, V3 centreCm, V3 sizeCm, bool anchored = false ) {
		if ( count >= pieceLimit || !rigid::bounded( centreCm, 1.e6f ) )
			throw std::invalid_argument( "Invalid fracture member" );
		const V3 h = .5f * sizeCm;
		rigid::validate( { Geometry::Box, h } );
		const Piece p{ material, centreCm, h };
		const auto& surface = joint( material );
		unsigned next = joints;
		for ( unsigned i = 0; i < count; ++i ) {
			const auto& q = pieces[i];
			const auto lo = simd_max( centreCm - h, q.centreCm - q.halfCm );
			const auto hi = simd_min( centreCm + h, q.centreCm + q.halfCm );
			const V3 extent = hi - lo;
			if ( simd_reduce_min( extent ) < -rigid::toleranceCm )
				continue;
			if ( simd_reduce_min( extent ) > rigid::toleranceCm )
				throw std::logic_error( "Interpenetrating fracture members" );
			const unsigned axis = extent.x <= rigid::toleranceCm ? 0 : extent.y <= rigid::toleranceCm ? 1 : 2;
			const float width = extent[( axis + 1 ) % 3], depth = extent[( axis + 2 ) % 3];
			if ( std::min( width, depth ) <= rigid::toleranceCm )
				continue;
			const float area = width * depth * .0001f;
			if ( next == seamLimit )
				throw std::logic_error( "Too many fracture seams" );
			V3 normal{};
			normal[axis] = centreCm[axis] > q.centreCm[axis] ? 1.f : -1.f;
			const auto& mate = joint( q.material );
			// Authored impulse duration of the short stress wave, independent of tick rate.
			const float strength = 1000.f * .0045f * std::min( surface.shearKPa, mate.shearKPa ) * area;
			seams[next++] = { i,
							  count,
							  .5f * ( lo + hi ),
							  normal,
							  area,
							  strength,
							  std::sqrt( area * .25f ),
							  area * std::min( surface.separationJm2, mate.separationJm2 ) };
		}
		// Commit only after the complete new set of joins has been checked.
		joints = next;
		pieces[count] = p;
		if ( anchored )
			anchors |= 1u << count;
		return count++;
	}

	// A centred masonry course, with the first course on the ground.
	void course( Material material, float x, float bottom, float width, float depth, float height ) {
		member( material, { x, 0, bottom + .5f * height }, { width, depth, height }, !count );
	}
	void validate() const {
		if ( !count || count > pieceLimit || joints > seamLimit || !anchors || ( anchors & ~all() ) )
			throw std::logic_error( "Invalid fracture structure" );
		for ( unsigned i = 0; i < joints; ++i ) {
			const auto& s = seams[i];
			if ( s.a >= count || s.b >= count || s.a == s.b ||
				 !( s.areaM2 > 0 && s.strengthNs > 0 && s.radiusM > 0 && s.workJ > 0 &&
					std::isfinite( s.areaM2 + s.strengthNs + s.radiusM + s.workJ ) &&
					std::abs( simd_length_squared( s.normal ) - 1.f ) < .0002f &&
					rigid::bounded( s.centreCm, 1.e7f ) ) )
				throw std::logic_error( "Invalid fracture seam" );
		}
		if ( supported( 0 ) != all() )
			throw std::logic_error( "Every fracture member needs a support path" );
	}

	// Anchored and detached components traverse the same live seams.
	unsigned supported( Wear wear ) const { return reachable( anchors, wear ); }
	unsigned component( unsigned member, Wear wear ) const {
		return member < count ? reachable( 1u << member, wear ) : 0;
	}
	unsigned reachable( unsigned connected, Wear wear ) const {
		for ( ;; ) {
			const auto before = connected;
			for ( unsigned i = 0; i < joints; ++i ) {
				const auto ends = ( 1u << seams[i].a ) | ( 1u << seams[i].b );
				if ( ( connected & ends ) && lost( wear, i ) < 15 )
					connected |= ends;
			}
			if ( connected == before )
				return connected;
		}
	}

	// Use one factorization for a scalar load or a full impulse and
	// torque. A free component has zero net input. Fix one arbitrary
	// potential in that case, removing only the null space.
	template <unsigned N>
	void distribute( unsigned linked, unsigned reference, Wear wear, double ( &load )[pieceLimit][N],
					 double ( &flow )[seamLimit][N] ) const {
		const unsigned free = linked & ~reference;
		double rows[pieceLimit][pieceLimit]{}, stiffness[seamLimit]{};
		for ( unsigned i = 0; i < joints; ++i ) {
			const auto& s = seams[i];
			if ( lost( wear, i ) == 15 || !( linked & ( 1u << s.a ) ) || !( linked & ( 1u << s.b ) ) )
				continue;
			const double k = s.areaM2 * ( 1. - lost( wear, i ) / 20. );
			stiffness[i] = k;
			rows[s.a][s.a] += k;
			rows[s.b][s.b] += k;
			rows[s.a][s.b] -= k;
			rows[s.b][s.a] -= k;
		}
		for ( unsigned k = 0; k < count; ++k ) {
			if ( !( free & ( 1u << k ) ) )
				continue;
			if ( !( rows[k][k] > 0. ) )
				throw std::logic_error( "Unreferenced fracture component" );
			for ( unsigned i = k + 1; i < count; ++i ) {
				if ( !rows[i][k] || !( free & ( 1u << i ) ) )
					continue;
				const double scale = rows[i][k] / rows[k][k];
				for ( unsigned j = k + 1; j < count; ++j )
					rows[i][j] -= scale * rows[k][j];
				for ( unsigned d = 0; d < N; ++d )
					load[i][d] -= scale * load[k][d];
			}
		}
		for ( unsigned i = count; i-- > 0; ) {
			for ( unsigned d = 0; d < N; ++d ) {
				if ( !( free & ( 1u << i ) ) ) {
					load[i][d] = 0;
					continue;
				}
				double q = load[i][d];
				for ( unsigned j = i + 1; j < count; ++j )
					q -= rows[i][j] * load[j][d];
				load[i][d] = q / rows[i][i];
			}
		}
		for ( unsigned i = 0; i < joints; ++i )
			for ( unsigned d = 0; d < N; ++d )
				flow[i][d] = stiffness[i] * ( load[seams[i].b][d] - load[seams[i].a][d] );
	}
	void split( unsigned target, unsigned linked, Wear wear, float ( &flow )[seamLimit] ) const {
		if ( target >= count || !( linked & ~anchors & ( 1u << target ) ) )
			throw std::invalid_argument( "Invalid fracture load path" );
		double load[pieceLimit][1]{}, result[seamLimit][1]{};
		load[target][0] = 1.;
		distribute( linked, anchors, wear, load, result );
		for ( unsigned i = 0; i < joints; ++i )
			flow[i] = float( result[i][0] );
	}

	float utilization( unsigned index, Wear wear, V3 load, V3 moment ) const {
		const auto& s = seams[index];
		const float axial = simd_dot( load, s.normal );
		const float shear = simd_length_squared( load - axial * s.normal );
		const float pull = axial * ( axial < 0 ? .23f : 1.32f );
		const float bend = .16f * simd_length( moment ) / s.radiusM;
		return std::sqrt( shear + pull * pull + bend * bend ) /
			   ( s.strengthNs * ( 1.f - .045f * lost( wear, index ) ) );
	}
	bool advance( unsigned candidate, float peak, double remaining, Wear& wear, double& spent ) const {
		const unsigned old = lost( wear, candidate );
		const double seamWork = seams[candidate].workJ;
		const unsigned affordable = unsigned( std::min( 15., remaining * 15. / seamWork ) );
		const unsigned loss = peak >= 1.f ? 15 : unsigned( 7.f * peak * peak );
		const unsigned amount = std::min( { 15 - old, affordable, loss } );
		wear += Wear( amount ) << ( 4 * candidate );
		spent += seamWork * amount / 15.;
		return amount + old == 15;
	}

	struct Result {
		Wear wear;
		unsigned released;
		float spentJ;
	};

	// Evaluate in assembly space. At most one pass over the joints may
	// accumulate fatigue. A failed joint immediately redistributes load.
	Result strike( Wear wear, unsigned target, V3 pointCm, V3 impulseNs, float energyJ ) const {
		if ( target >= count ||
			 !( energyJ >= 0.f && std::isfinite( energyJ ) && std::isfinite( simd_length_squared( pointCm ) ) &&
				std::isfinite( simd_length_squared( impulseNs ) ) ) )
			throw std::invalid_argument( "Invalid fracture load" );
		const unsigned intact = supported( wear );
		const unsigned mobile = ( 1u << target ) & ~anchors;
		unsigned linked = intact;
		// Keep the sum directly. Inferring a small charge from two
		// nearly equal float budgets loses the entire cost at large loads.
		double spent = 0;
		for ( unsigned pass = 0; pass < joints && ( linked & mobile ); ++pass ) {
			const double remaining = energyJ - spent;
			float flow[seamLimit]{};
			split( target, linked, wear, flow );
			float peak = .42f;
			unsigned candidate = joints;
			for ( unsigned i = 0; i < joints; ++i ) {
				if ( !flow[i] )
					continue;
				const auto& s = seams[i];
				const V3 load = impulseNs * flow[i];
				const V3 moment = simd_cross( .01f * ( pointCm - s.centreCm ), load );
				const float ratio = utilization( i, wear, load, moment );
				if ( ratio > peak && remaining >= double( s.workJ ) / 15. ) {
					candidate = i;
					peak = ratio;
				}
			}
			if ( candidate == joints )
				break;
			if ( !advance( candidate, peak, remaining, wear, spent ) )
				break;
			linked = supported( wear );
		}
		return { wear, intact & ~linked, std::min( energyJ, float( spent ) ) };
	}
};

// The provider maps a location to a region and enumerates stable site
// addresses. Each address always resolves to one placement and pattern.
struct Region {
	int x = 0, y = 0, z = 0;
	bool operator==( const Region& ) const = default;
};
struct Placement {
	unsigned pattern;
	V3 worldCm;
	V4 rotation = identity;
};
inline uint64_t mix( uint64_t x ) {
	x = ( x ^ ( x >> 30 ) ) * 0xbf58476d1ce4e5b9ULL;
	x = ( x ^ ( x >> 27 ) ) * 0x94d049bb133111ebULL;
	return x ^ ( x >> 31 );
}
} // namespace orra::physics::fracture
