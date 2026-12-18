#pragma once
#include "Game/Characters/Garments/SettingPose.h"
#include "Game/Characters/Nell/EyeStudy.hpp"
#include <array>
#include <cmath>
#include <memory>

namespace orra {
struct StockFit;
struct SettingStudy {
	// First two swags share the breast clasp. The longer two share
	// front and rear pins but have different routes over the right hip.
	struct Span {
		int first, last, from, to;
	};
	static constexpr Span route[] = {
		{ 0, 27, 137, 135 }, { 28, 55, 137, 136 }, { 56, 90, 138, 139 }, { 91, 134, 138, 139 } };
	// Both the displacement and its *limited derivative* are accumulated
	// from independent NY01 rows before averaging. The interpolation
	// commutes with the sum once the nonlinear limiter has run.
	struct Key {
		V3 displacement{}, derivative{};
	};
	struct Take {
		Key frame[192]{};
		V3 at( float key ) const {
			int i = int( key );
			auto& a = frame[i];
			auto& b = frame[( i + 1 ) % 192];
			const float t = key - i;
			auto p = a.displacement + ( b.displacement - a.displacement ) * ( t * t * ( 3.f - 2.f * t ) ) +
					 t * ( 1.f - t ) * ( ( 1.f - t ) * a.derivative - t * b.derivative );
			const float seam = std::clamp( ( key - 186.f ) / 6.f, 0.f, 1.f );
			return p + seam * seam * ( 3.f - 2.f * seam ) * ( frame[0].displacement - p );
		}
	};
	struct Station {
		V3 p{};
		int part = 0, material = 0, take = -1;
	};
	struct Mount {
		Station bind{}, ground{};
		V3 backing[3]{}, weight{};
		V3 outward{}, tangent{};
		float pitch = 0; // distance to next link centre
		float radiusCm = 0;
		float thickness = 0; // signed interior support, measured at rest
		unsigned vertices = 0, triangles = 0;
	};
	static constexpr int crestCount = 48;
	Mount mount[140]{};
	V3 rim[135][44]{};
	Station crest[crestCount]{};
	std::vector<Take> takes;
	unsigned rows = 0, comb[2]{};
	std::shared_ptr<const StockFit> stock;
	bool complete() const {
		if ( !stock || !rows || comb[0] != 3466 || comb[1] != 1068 || takes.size() != 2 * 59 + crestCount )
			return false;
		auto bound = [&]( const Station& s ) {
			return s.part == 3 ? s.take >= 0 && size_t( s.take ) < takes.size()
							   : ( s.part == 7 && s.take == -1 );
		};
		for ( int i = 0; i < 140; ++i ) {
			const auto& m = mount[i];
			if ( !bound( m.bind ) || !bound( m.ground ) || m.bind.part != m.ground.part ||
				 m.ground.material < 2 || m.ground.material > 4 || !m.vertices ||
				 ( i < 135 && ( m.triangles != 84 || m.vertices != 44 ||
								!( m.radiusCm > 0.f && std::isfinite( m.radiusCm ) ) ) ) ||
				 !( simd_length_squared( m.outward ) > .99f ) )
				return false;
		}
		for ( auto s : crest )
			if ( !bound( s ) || s.part != 3 || s.material != 4 )
				return false;
		for ( auto r : route )
			for ( int i = r.first; i < r.last; ++i )
				if ( !( mount[i].pitch > .4f && mount[i].pitch < 1.2f ) )
					return false;
		return true;
	}
};
} // namespace orra
