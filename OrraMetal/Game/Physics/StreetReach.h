#pragma once
#ifndef __METAL_VERSION__
#include "Game/Physics/StreetFilm.h"
#endif
#ifdef __METAL_VERSION__
namespace street_film {
#else
namespace orra::physics::street_film {
#endif
// Walk the signed *station* grid, including changes of enclosing tile.
// This checks hydraulic connectivity. Within any single station a
// physical path must still clip against solid triangles, the moving
// top and registered openings. Two wet endpoints alone prove nothing.
inline Station roadStation( SurveyBuffer film, int x, int y, int n, int base, int end ) {
	return surfaceStation( film, x / n, y / n, x % n, y % n, n, base, end );
}
inline bool joinedSegment( SurveyBuffer film, Position from, Position to ) {
	const auto header = film[0];
	if ( !( header.w < 0.f ) )
		return false;
	const auto a = cellAddress( header, from ), b = cellAddress( header, to );
	if ( a.x < 0 || b.x < 0 )
		return false;
	constexpr int count = width() * width(), start = 2 * count + 1;
	const auto table = film[1 + count];
	if ( !( table.w == surveyTag() && table.z >= float( start ) && table.z <= float( surveyLimit() ) &&
			table.y < -table.z && table.y >= -float( packetLimit() ) ) )
		return false;
	const auto page = film[2 + count + a.x + a.y * width()];
	if ( !( page.y >= 2.f && page.y <= float( maximumSide() ) ) )
		return false;
	const int n = int( page.y ), base = int( table.z ), end = int( -table.y );
	if ( ( n & 1 ) || page.y != float( n ) || float( end ) != -table.y || float( base ) != table.z ||
		 ( base - start ) % ( n * n * localWords() ) != 0 || !completePage( base, n, end ) )
		return false;
	const auto fx = projected( a.relativeCm.x, a.x, n ), fy = projected( a.relativeCm.y, a.y, n );
	const auto tx = projected( b.relativeCm.x, b.x, n ), ty = projected( b.relativeCm.y, b.y, n );
	// Canonical traversal gives both callers the same round-off at a corner.
	const int x0 = a.x * n + fx.site, y0 = a.y * n + fy.site;
	const int x1 = b.x * n + tx.site, y1 = b.y * n + ty.site;
	const bool swap = x0 > x1 || ( x0 == x1 && y0 > y1 );
	int x = swap ? x1 : x0, y = swap ? y1 : y0;
	const int stopX = swap ? x0 : x1, stopY = swap ? y0 : y1;
	const int sx = stopX > x ? 1 : -1, sy = stopY > y ? 1 : -1;
	auto here = roadStation( film, x, y, n, base, end );
	if ( !here.valid || !here.wet )
		return false;
	const float dx = abs( float( x1 - x0 ) + ( tx.delta - fx.delta ) ),
				dy = abs( float( y1 - y0 ) + ( ty.delta - fy.delta ) );
	float nx = .5f - float( sx ) * ( swap ? tx.delta : fx.delta ),
		  ny = .5f - float( sy ) * ( swap ? ty.delta : fy.delta );
	while ( x != stopX || y != stopY ) {
		const float ux = nx * dy, uy = ny * dx;
		// Products indistinguishable within the precision of the grid
		// crossing both require the same four paths as an exact corner.
		const float uncertainty = 8.f * 1.1920928955078125e-7f * max( ux, uy );
		const bool east = x != stopX && ( y == stopY || ux - uy <= uncertainty );
		const bool north = y != stopY && ( x == stopX || uy - ux <= uncertainty );
		const int u = east ? x + sx : x, v = north ? y + sy : y;
		auto next = roadStation( film, u, v, n, base, end );
		if ( east && north ) {
			// A point contact between diagonals has zero open width.
			const auto e = roadStation( film, u, y, n, base, end ), w = roadStation( film, x, v, n, base, end );
			if ( !( crossing( here, e, sx, 0 ).shared && crossing( here, w, sy, 1 ).shared &&
					crossing( e, next, sy, 1 ).shared && crossing( w, next, sx, 0 ).shared ) )
				return false;
		} else if ( !crossing( here, next, east ? sx : sy, east ? 0 : 1 ).shared )
			return false;
		x = u;
		y = v;
		here = next;
		nx += float( east );
		ny += float( north );
	}
	return true;
}
}
