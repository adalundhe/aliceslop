#pragma once
#ifndef __METAL_VERSION__
#include "Game/Runtime/Shared.h"
namespace orra {
#endif

// Centimetres in the same bind space as the submitted film. The fourth
// component holds the local wet radius. A zero terminates a track.
// Each bit indexes one complete path, including both ends of every span.
enum : unsigned { FilmColumns = 8, FilmRows = 10, FilmRuns = 16, FilmSamples = 13 };
struct FilmLine {
	V4 points[FilmSamples];
};
struct FilmTracks {
	unsigned cells[FilmRows * FilmColumns];
	FilmLine lines[FilmRuns];
	V4 prior[FilmRuns];
};
#ifndef __METAL_VERSION__
static_assert( sizeof( FilmTracks ) == 3904 && sizeof( FilmTracks ) <= 4096 );
namespace film {
inline V2 chart( V3 p ) {
	return V2{ p.y + 8.f, p.z - 144.f };
}
inline void mark( FilmTracks& packet, unsigned i, V3 p, V3 prev, float radius ) {
	const V2 a = chart( p ), b = chart( prev );
	const V2 lo = simd_max( V2{}, .5f * ( simd_min( a, b ) - 2.f * radius ) );
	const V2 hi = simd_min( V2{ float( FilmColumns - 1 ), float( FilmRows - 1 ) },
							.5f * ( simd_max( a, b ) + 2.f * radius ) );
	if ( !( lo.x <= hi.x && lo.y <= hi.y ) )
		return;
	for ( unsigned y = unsigned( lo.y ); y <= unsigned( hi.y ); ++y )
		for ( unsigned x = unsigned( lo.x ); x <= unsigned( hi.x ); ++x )
			packet.cells[y * FilmColumns + x] |= 1u << i;
}
// This state follows command submission, never camera queries or game ticks.
struct History {
	V4 previous[FilmRuns]{};
	void pair( FilmTracks& packet, bool cut ) const {
		for ( unsigned i = 0; i < FilmRuns; ++i ) {
			const V4 h = cut ? packet.lines[i].points[0] : previous[i];
			packet.prior[i] = h;
			if ( h.w > 0.f )
				mark( packet, i, h.xyz, h.xyz, h.w );
		}
	}
	void commit( const FilmTracks& packet ) {
		for ( unsigned i = 0; i < FilmRuns; ++i )
			previous[i] = packet.lines[i].points[0];
	}
};
} // namespace film
} // namespace orra
#endif
