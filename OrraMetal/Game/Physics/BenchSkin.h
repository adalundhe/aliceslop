#pragma once
// C++ and Metal agree on the surveyed bed. Coordinates here are cm
// from the low corner of a single parcel, independent of view origin.
#ifdef __METAL_VERSION__
namespace bench_skin {
using Point = float2;
using Record = float4;
#else
#include "Game/Environment/Bench.hpp"
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <bit>
#include <cmath>
namespace orra::physics::bench_skin {
using Point = V2;
using Record = V4;
using std::abs;
using std::min;
#endif
inline constexpr float innerCm() {
	return 61.f;
}
inline constexpr float outerCm() {
	return 240.f;
}
inline constexpr float slabCm() {
	return -1024.f;
}
inline constexpr float parcelCm() {
	return 5000.f;
}
inline constexpr float crossX() {
	return 3660.f;
}
inline constexpr float crossY() {
	return 2500.f;
}
inline constexpr int lanes() {
	return 3;
}
inline constexpr float laneCm() {
	return ( outerCm() - innerCm() ) / lanes();
}
inline constexpr bool alongX( int run ) {
	return run < 2;
}
inline constexpr float startCm( int run ) {
	return run == 1 ? crossX() + outerCm() : run == 3 ? crossY() + outerCm() : 0.f;
}
inline constexpr float endCm( int run ) {
	return run == 0 ? crossX() - outerCm() : run == 2 ? crossY() - outerCm() : parcelCm();
}
inline constexpr int stations( int run ) {
	return ( int( endCm( run ) - startCm( run ) ) + 59 ) / 60;
}
inline constexpr int before( int run ) {
	return lanes() * 2 *
		   ( ( run > 0 ? stations( 0 ) : 0 ) + ( run > 1 ? stations( 1 ) : 0 ) +
			 ( run > 2 ? stations( 2 ) : 0 ) + ( run > 3 ? stations( 3 ) : 0 ) );
}
inline constexpr int runCell( int run, int i, int side, int lane ) {
	return before( run ) + ( 2 * i + ( side > 0 ? 1 : 0 ) ) * lanes() + lane;
}
// In the four unkerbed corners each coordinate increases away from the
// channel. The horizontal coordinate varies fastest, on either bank.
inline constexpr int cornerCell( int sx, int sy, int ix, int iy ) {
	return before( 4 ) + ( ( ( sx > 0 ? 1 : 0 ) + ( sy > 0 ? 2 : 0 ) ) * lanes() + iy ) * lanes() + ix;
}
inline constexpr int wordsPerPage() {
	return before( 4 ) + 4 * lanes() * lanes();
}
// Binary32 coordinates of the existing survey. Round the reach offset first,
// then add its start. Collapsing to one rational division moves eight cuts.
// The C++ assertion below rejects stale tables. Both languages compare the
// position to these exact values, even when Metal contracts arithmetic.
#ifdef __METAL_VERSION__
constant float stationKnots[] = {
#else
inline constexpr float stationKnots[] = {
#endif
	// Arm 0, including both ends.
	0.f, 60.f, 120.f, 180.f, 240.f, 300.f, 360.f, 420.f, 480.f, 540.f, 600.f, 660.f, 720.f, 780.f, 840.f, 900.f,
	960.f, 1020.f, 1080.f, 1140.f, 1200.f, 1260.f, 1320.f, 1380.f, 1440.f, 1500.f, 1560.f, 1620.f, 1680.f,
	1740.f, 1800.f, 1860.f, 1920.f, 1980.f, 2040.f, 2100.f, 2160.f, 2220.f, 2280.f, 2340.f, 2400.f, 2460.f,
	2520.f, 2580.f, 2640.f, 2700.f, 2760.f, 2820.f, 2880.f, 2940.f, 3000.f, 3060.f, 3120.f, 3180.f, 3240.f,
	3300.f, 3360.f, 3420.f,
	// Arm 1, including both ends.
	3900.f, 3957.89478f, 4015.78955f, 4073.68408f, 4131.57910f, 4189.47363f, 4247.36816f, 4305.26318f,
	4363.15771f, 4421.05273f, 4478.94727f, 4536.84229f, 4594.73682f, 4652.63184f, 4710.52637f, 4768.42090f,
	4826.31592f, 4884.21045f, 4942.10547f, 5000.f,
	// Arm 2, including both ends.
	0.f, 59.4736824f, 118.947365f, 178.421051f, 237.894730f, 297.368408f, 356.842102f, 416.315796f, 475.789459f,
	535.263184f, 594.736816f, 654.210510f, 713.684204f, 773.157898f, 832.631592f, 892.105286f, 951.578918f,
	1011.05261f, 1070.52637f, 1130.f, 1189.47363f, 1248.94739f, 1308.42102f, 1367.89478f, 1427.36841f,
	1486.84216f, 1546.31580f, 1605.78943f, 1665.26318f, 1724.73682f, 1784.21057f, 1843.68420f, 1903.15784f,
	1962.63159f, 2022.10522f, 2081.57886f, 2141.05273f, 2200.52637f, 2260.f,
	// Arm 3, including both ends.
	2740.f, 2799.47363f, 2858.94727f, 2918.42114f, 2977.89478f, 3037.36841f, 3096.84204f, 3156.31592f,
	3215.78955f, 3275.26318f, 3334.73682f, 3394.21045f, 3453.68408f, 3513.15796f, 3572.63159f, 3632.10522f,
	3691.57886f, 3751.05273f, 3810.52637f, 3870.f, 3929.47363f, 3988.94727f, 4048.42090f, 4107.89453f,
	4167.36816f, 4226.84229f, 4286.31592f, 4345.78955f, 4405.26318f, 4464.73682f, 4524.21045f, 4583.68408f,
	4643.15771f, 4702.63184f, 4762.10547f, 4821.57910f, 4881.05273f, 4940.52637f, 5000.f };
inline constexpr int firstKnot( int run ) {
	return before( run ) / ( 2 * lanes() ) + run;
}
#ifdef __METAL_VERSION__
inline float stationCm( int run, int n ) {
#else
inline constexpr float stationCm( int run, int n ) {
#endif
	return stationKnots[firstKnot( run ) + n];
}
#ifndef __METAL_VERSION__
static_assert( sizeof( stationKnots ) / sizeof( float ) == firstKnot( 4 ) );
static_assert(
	[] {
		for ( int r = 0; r < 4; ++r )
			for ( int n = 0; n <= stations( r ); ++n ) {
				const float d = ( endCm( r ) - startCm( r ) ) * n / stations( r );
				if ( stationCm( r, n ) != startCm( r ) + d ||
					 ( n > 0 && stationCm( r, n ) <= stationCm( r, n - 1 ) ) )
					return false;
			}
		return true;
	}(),
	"A station no longer matches the surveyed reach" );
static_assert( lanes() == 3, "Adjust the two interior bank cuts when the transverse subdivision changes" );
static_assert(
	[] {
		using B = environment::Bench;
		if ( B::wallCm != outerCm() || B::floorCm != slabCm() || B::extent != parcelCm() ||
			 B::runs.size() != 4 )
			return false;
		for ( int i = 0; i < 4; ++i ) {
			auto r = B::runs[i];
			if ( r.alongX != alongX( i ) || r.startCm != startCm( i ) || r.endCm != endCm( i ) ||
				 r.midCm != ( alongX( i ) ? crossY() : crossX() ) )
				return false;
		}
		return true;
	}(),
	"The wet shoulder layout and the surveyed bed must agree" );
#endif
// Native parcel coordinates are nonnegative. Inspect the sign bit as well
// as the value so even the predecessor of +0 stays outside on a device
// that flushes subnormal arithmetic. Signed zero denotes the same edge.
inline unsigned int coordinateBits( float p ) {
#ifdef __METAL_VERSION__
	return as_type<uint>( p );
#else
	return std::bit_cast<unsigned int>( p );
#endif
}
inline bool inParcel( float p ) {
	const auto u = coordinateBits( p );
	return u < coordinateBits( parcelCm() ) || u == 0x80000000u;
}
// Compare absolute coordinates at a bank. Endpoints are closed at the
// outer wall and open against the central channel. Increasing lane index
// follows the outward direction, including on a negative bank.
inline int bankLane( float p, float middle, int side ) {
	const float a = middle + side * ( innerCm() + laneCm() );
	const float b = middle + side * ( innerCm() + 2.f * laneCm() );
	return side > 0 ? int( p >= a ) + int( p >= b ) : int( p <= a ) + int( p <= b );
}
inline int stationAt( int run, float t ) {
	const int n = stations( run );
	// The quotient is an estimate. At this scale its rounding error is
	// less than one station. The half-open cuts determine ownership.
	const int i = min( n - 1, int( ( t - startCm( run ) ) * n / ( endCm( run ) - startCm( run ) ) ) );
	if ( i > 0 && t < stationCm( run, i ) )
		return i - 1;
	if ( i + 1 < n && t >= stationCm( run, i + 1 ) )
		return i + 1;
	return i;
}
// Ordinal of the cell containing p. The core owns its wet face up to
// and including ±61 cm. Shared station ends use the following cell.
// A triangle clipped to one station can instead supply its own cell.
inline int owner( Point p ) {
	if ( !inParcel( p.x ) || !inParcel( p.y ) )
		return -1;
	if ( ( p.x >= crossX() - innerCm() && p.x <= crossX() + innerCm() ) ||
		 ( p.y >= crossY() - innerCm() && p.y <= crossY() + innerCm() ) )
		return -1;
	const bool byX = p.x >= crossX() - outerCm() && p.x <= crossX() + outerCm();
	const bool byY = p.y >= crossY() - outerCm() && p.y <= crossY() + outerCm();
	if ( !byX && !byY )
		return -1;
	const int sx = p.x > crossX() ? 1 : -1, sy = p.y > crossY() ? 1 : -1;
	const int ix = bankLane( p.x, crossX(), sx ), iy = bankLane( p.y, crossY(), sy );
	if ( byX && byY )
		return cornerCell( sx, sy, ix, iy );
	const int run = byY ? ( sx < 0 ? 0 : 1 ) : ( sy < 0 ? 2 : 3 );
	return runCell( run, stationAt( run, byY ? p.x : p.y ), byY ? sy : sx, byY ? iy : ix );
}

struct Patch {
	Point centreCm;
	Point extentCm;
	int west, east, south, north;
	float highCm;
};
inline Patch patch( int id ) {
	Patch out{};
	if ( id >= before( 4 ) ) {
		const int offset = id - before( 4 ), key = offset / ( lanes() * lanes() );
		const int x = offset % lanes(), y = ( offset / lanes() ) % lanes();
		const int sx = ( key & 1 ) ? 1 : -1, sy = key >= 2 ? 1 : -1;
		out.centreCm = Point{ crossX() + sx * ( innerCm() + ( x + .5f ) * laneCm() ),
							  crossY() + sy * ( innerCm() + ( y + .5f ) * laneCm() ) };
		out.extentCm = Point{ laneCm(), laneCm() };
		out.west = x - sx >= 0 && x - sx < lanes() ? id - sx : -1;
		out.east = x + sx >= 0 && x + sx < lanes() ? id + sx : -1;
		out.south = y - sy >= 0 && y - sy < lanes() ? id - sy * lanes() : -1;
		out.north = y + sy >= 0 && y + sy < lanes() ? id + sy * lanes() : -1;
		return out;
	}
	const int run = id < before( 1 ) ? 0 : id < before( 2 ) ? 1 : id < before( 3 ) ? 2 : 3;
	const int pos = id - before( run ), n = pos / ( 2 * lanes() ), lane = pos % lanes();
	const int side = ( pos / lanes() ) % 2 ? 1 : -1;
	const float step = ( endCm( run ) - startCm( run ) ) / stations( run );
	const float t = startCm( run ) + ( n + .5f ) * step;
	const float u = ( alongX( run ) ? crossY() : crossX() ) + side * ( innerCm() + ( lane + .5f ) * laneCm() );
	out.centreCm = alongX( run ) ? Point{ t, u } : Point{ u, t };
	out.extentCm = alongX( run ) ? Point{ step, laneCm() } : Point{ laneCm(), step };
	const int prior = n > 0 ? id - 2 * lanes() : -1;
	const int next = n + 1 < stations( run ) ? id + 2 * lanes() : -1;
	const int low = lane - side >= 0 && lane - side < lanes() ? id - side : -1;
	const int high = lane + side >= 0 && lane + side < lanes() ? id + side : -1;
	out.west = alongX( run ) ? prior : low;
	out.east = alongX( run ) ? next : high;
	out.south = alongX( run ) ? low : prior;
	out.north = alongX( run ) ? high : next;
	// At full width a crest may be just submerged. Bound each
	// reconstructed corner against the highest possible in-cell stone.
	out.highCm = lane == 0 ? 3.2f : 0.f;
	return out;
}
inline Point centreCm( int id ) {
	return patch( id ).centreCm;
}
#ifdef __METAL_VERSION__
using Page = device const Record*;
#else
using Page = const Record*;
#endif
// A half-dry section stays at the volume-inverted level. Interpolating
// by the occupancy would move its shoreline and lose paid storage.
inline float variation( Page page, int minusId, int plusId, float level ) {
	if ( minusId < 0 || plusId < 0 )
		return 0.f;
	const Record lo = page[minusId], hi = page[plusId];
	if ( lo.w < 1.f || hi.w < 1.f )
		return 0.f;
	const float a = level - lo.x, b = hi.x - level;
	if ( a > 0 && b > 0 )
		return min( a, b );
	if ( a < 0 && b < 0 )
		return -min( -a, -b );
	return 0.f;
}
// Centred affine reconstruction with minmod slopes, in cm/cm. Its
// integral over a fully submerged rectangular cell is unchanged.
// Stop at a corner, a dry cell or a break in the surveyed run.
inline Point gradientAt( Page page, int id, Patch box ) {
	const Record cell = page[id];
	const float top = cell.x;
	if ( cell.w < 1.f || top <= box.highCm )
		return Point{};
	const Point d{ variation( page, box.west, box.east, top ), variation( page, box.south, box.north, top ) };
	const float swing = .5f * ( abs( d.x ) + abs( d.y ) );
	const float available = top - box.highCm;
	const float scale = swing > available ? available / swing : 1.f;
	return scale * d / box.extentCm;
}
inline Point gradient( Page page, int id ) {
	return gradientAt( page, id, patch( id ) );
}
inline float levelCm( Page page, int id, Point p ) {
	const Patch box = patch( id );
	const Point v = gradientAt( page, id, box ) * ( p - box.centreCm );
	return page[id].x + ( v.x + v.y );
}
}
