#pragma once
#include "Game/Runtime/Shared.h"
#include "Game/Characters/Nell/FaceFlex.h"
#include "Game/Characters/Nell/LipContact.hpp"
#include <algorithm>
#include <cmath>
namespace orra {
struct Delta {
	int16_t x, y, z;
};
static_assert( sizeof( Delta ) == 6 );
inline constexpr unsigned ListeningTicks = 192 * 5;
inline float listeningKey( unsigned tick ) {
	return ( float( tick % ListeningTicks ) / 120.f ) * 24.f;
}

// One staging copy of the 984 *actual* rim attachments. Cold data is
// shared immutably across live, playback and replay copies of the rig.
struct EyeStudy {
	struct Rim {
		V3 bind;
		unsigned range;
		Delta take[192];
	};
	LipContact lips;
	std::vector<Rim> rim;
	std::vector<FaceDelta> controls;
	std::vector<LidFrame> baseline;
	bool ready() const {
		if ( rim.size() != 4 * 41 * 6 || controls.empty() || baseline.size() != ListeningTicks ||
			 !lips.ready( ListeningTicks ) )
			return false;
		unsigned offset = 0;
		for ( const auto& site : rim ) {
			if ( faceStart( site.range ) != offset || ( offset += faceCount( site.range ) ) > controls.size() )
				return false;
		}
		return controls.size() == offset;
	}
};

// Bounded cubic at a single NP01 site. The centre of six sampled
// cubics is not the cubic of their six centres.
inline V3 quietDelta( float key, const auto& get ) {
	auto slope = []( float l, float r ) {
		return l * r <= 0 ? 0.f
						  : std::copysign( std::min( .5f * std::abs( l + r ),
													 2.f * std::min( std::abs( l ), std::abs( r ) ) ),
										   l );
	};
	int frame = int( key );
	float t = key - frame;
	auto at = [&]( int i ) {
		auto d = get( ( frame + i + 192 ) % 192 );
		return V3{ float( d.x ), float( d.y ), float( d.z ) };
	};
	auto a = at( -1 ), b = at( 0 ), c = at( 1 ), d = at( 2 );
	V3 result{};
	for ( int i = 0; i < 3; ++i ) {
		float l = slope( b[i] - a[i], c[i] - b[i] ), r = slope( c[i] - b[i], d[i] - c[i] );
		result[i] = .0005f * ( b[i] + ( c[i] - b[i] ) * ( t * t * ( 3.f - 2.f * t ) ) +
							   t * ( 1.f - t ) * ( ( 1.f - t ) * l - t * r ) );
	}
	return result;
}
} // namespace orra
