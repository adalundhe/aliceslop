#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace orra::physics::cloth {
// A measured, signed chord of one hanging section. A flared panel
// pays more length to move farther out than to turn back into a fold.
// The cut is read once. Distances and displacement are in centimetres.
struct WarpLink {
	float radial = 0, drop = 0, allowance = 0;
	float tail = 1, previous = 0;
	V2 station{};
	float lengthCm = 0;
	V3 delta( V3 axis, V3 parent, V3 child, V3 earlier ) const {
		const V3 rest = axis * radial - V3{ 0, 0, drop };
		return rest + tail * ( child - parent ) + previous * ( earlier - parent );
	}
	// Smallest vertical offset needed to keep this signed span within
	// its length budget. Retain the solver's 20% compression stop.
	float lowerHeight( V3 axis, V3 parent, V3 child, V3 earlier ) const {
		const V3 edge = delta( axis, parent, child, earlier );
		const float h2 = allowance * allowance - simd_length_squared( edge.xy );
		const float depth = std::sqrt( std::max( .04f * drop * drop, h2 ) );
		const float lift = ( drop - depth - previous * ( earlier.z - parent.z ) ) / tail;
		return parent.z + std::max( 0.f, lift );
	}
	V3 pull( V3 edge ) const {
		const float length = simd_length( edge );
		if ( length <= allowance )
			return {};
		return edge * ( 1.f - allowance / length );
	}
};

template <unsigned Columns, unsigned Rows> class PanelWarp {
	std::array<float, Columns> anchor{};
	std::array<WarpLink, Columns * Rows> links{};
	bool ready = false;

public:
	float radius( unsigned c ) const {
		if ( !ready )
			throw std::invalid_argument( "Missing hanging support profile" );
		return anchor[c];
	}
	const WarpLink& span( unsigned i ) const { return links[i]; }
	bool fitted() const { return ready; }
	void fit( const auto& sections, float waist, float pitch, unsigned divisions ) {
		ready = false;
		if ( !( pitch > 0.f && std::isfinite( pitch ) && divisions >= 2 ) )
			throw std::invalid_argument( "Invalid hanging station spacing" );
		for ( unsigned c = 0; c < Columns; ++c ) {
			const auto root = sections.lining( c, waist );
			if ( !root || !std::isfinite( *root ) || *root <= 0.f )
				throw std::invalid_argument( "Missing waist station for garment transport" );
			float radius = anchor[c] = *root;
			float reach = 0.f;
			for ( unsigned row = 0; row < Rows; ++row ) {
				float drop = pitch;
				auto sample = [&]() { return sections.lining( c, waist - row * pitch - drop ); };
				auto r = sample();
				// A shaped hem can end inside the last span. Use only
				// material actually present, with its shared mirrored
				// cubic weights. Never extend it to a fictional rim.
				if ( row + 1 == Rows ) {
					for ( unsigned j = 1; !r && j <= divisions / 2; ++j ) {
						drop = pitch * float( divisions - j ) / float( divisions );
						r = sample();
					}
				}
				if ( !r || !std::isfinite( *r ) || *r <= 0.f )
					throw std::invalid_argument( "Missing interior skirt sector" );
				auto& link = links[row * Columns + c];
				const float u = drop / pitch;
				link.previous = -.5f * u * ( 1.f - u ) * ( 1.f - u );
				link.tail = u * u * ( 3.f - 2.f * u ) - link.previous;
				link.radial = *r - radius;
				link.drop = drop;
				const float chord = std::hypot( drop, link.radial );
				link.allowance = 1.10f * chord;
				link.station = V2{ *r, waist - row * pitch - drop };
				reach += chord;
				link.lengthCm = reach;
				radius = *r;
			}
		}
		ready = true;
	}
};
} // namespace orra::physics::cloth
