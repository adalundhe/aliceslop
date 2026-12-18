#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Physics/Air.hpp"
#include <algorithm>
#include <cmath>

namespace orra {
// All guide solvers invert directions by transpose. Check the homogeneous
// matrix and each basis pair before doing so, including on a sleeping rig.
inline bool hairAttachment( const M4& frame ) {
	for ( unsigned j = 0; j < 3; ++j ) {
		const V4 u = frame.columns[j];
		if ( !( std::abs( simd_length_squared( u.xyz ) - 1.f ) < .002f && std::abs( u.w ) < .0001f ) )
			return false;
		for ( unsigned i = 0; i < j; ++i )
			if ( !( std::abs( simd_dot( u.xyz, frame.columns[i].xyz ) ) < .002f ) )
				return false;
	}
	const auto z = simd_cross( frame.columns[0].xyz, frame.columns[1].xyz );
	return simd_dot( z, frame.columns[2].xyz ) > .998f && std::abs( frame.columns[3].w - 1.f ) < .0001f &&
		   simd_length_squared( frame.columns[3].xyz ) < 1.e8f;
}
inline bool hairEnvironment( V3 windMps, float wet, float airKgM3 ) {
	return airKgM3 > 0 && std::isfinite( airKgM3 ) && wet >= 0 && wet <= 1.f &&
		   simd_length_squared( windMps ) < 1.e6f;
}

// Externally driven fields wake on exact input changes. Thresholds
// apply only to the residual motion after external drive has stopped.
struct FibreRest {
	static constexpr unsigned steady = 24;
	static constexpr float speed2 = .02f * .02f; // (cm/s)^2
	static constexpr float drive2 = .0001f * .0001f;
	unsigned quiet = 0;
	bool sleeping() const { return quiet >= steady; }
	void record( bool resting ) { quiet = resting ? quiet + 1 : 0; }
};

// Fraction of one settled edge length used by the shape projection.
inline constexpr float fibreBendRatio = .82f;

// The central difference is evaluated on the previous deformed chain,
// before any force update. At a fold use the authored unit direction.
inline V3 fibreAxis( V3 chord, V3 fallback ) {
	const float l2 = simd_length_squared( chord );
	return l2 > 1.e-10f ? chord / std::sqrt( l2 ) : fallback;
}

// One Newton step on distance constraints for an open or doubly pinned
// chain. J M^-1 J^T is tridiagonal. Row first-1 is a zero sentinel and
// fixed controls have zero inverse mass. Diagonal regularization keeps a
// taut, straight chain between two fixed controls nonsingular.
inline void fibreTension( unsigned first, unsigned last, auto* rows, const auto& point, const auto& invMass,
						  const auto& reach, const auto& restAxis ) {
	for ( unsigned i = first; i <= last; ++i ) {
		auto& e = rows[i];
		const auto& prev = rows[i - 1];
		const auto diff = point( i ) - point( i - 1 );
		const float length = simd_length( diff );
		// A contact can place adjacent points at the very same site.
		// A zero gradient could never separate them on the next pass.
		e.edge = length > .00001f ? diff / length : restAxis( i );
		const float inv = invMass( i ), up = invMass( i - 1 );
		const float off = i == first ? 0.f : -up * simd_dot( e.edge, prev.edge );
		const float diag = std::max( .00001f, 1.00002f * ( inv + up ) - off * off * prev.inverse );
		e.inverse = 1.f / diag;
		e.rhs = ( reach( i ) - length - off * prev.rhs ) * e.inverse;
	}
	float tension = 0;
	for ( unsigned i = last; i >= first; --i ) {
		const auto& e = rows[i];
		const float down = i == last ? 0.f : invMass( i ) * simd_dot( e.edge, rows[i + 1].edge );
		tension = e.rhs + down * e.inverse * tension;
		const auto dx = tension * e.edge;
		point( i ) += invMass( i ) * dx;
		point( i - 1 ) -= invMass( i - 1 ) * dx;
	}
}

struct FibrePose {
	M4 head{}, chest{};
	V3 origin{}, wind{};
	float yaw = 0, wet = 0, airKgM3 = physics::referenceAirKgM3;
	bool same( const FibrePose& p ) const {
		if ( airKgM3 != p.airKgM3 || yaw != p.yaw || wet != p.wet || simd_any( origin != p.origin ) ||
			 simd_any( wind != p.wind ) )
			return false;
		for ( int j = 0; j < 4; ++j )
			if ( simd_any( head.columns[j] != p.head.columns[j] ) ||
				 simd_any( chest.columns[j] != p.chest.columns[j] ) )
				return false;
		return true;
	}
	void visit( const auto& add ) const {
		for ( int j = 0; j < 4; ++j )
			for ( int k = 0; k < 4; ++k ) {
				add( head.columns[j][k] );
				add( chest.columns[j][k] );
			}
		for ( int k = 0; k < 3; ++k ) {
			add( origin[k] );
			add( wind[k] );
		}
		add( yaw );
		add( wet );
		add( airKgM3 );
	}
};
} // namespace orra
