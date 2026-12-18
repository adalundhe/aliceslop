#pragma once
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Game/City/City.hpp"
#include "Game/Lighting/Weather/Shelter.h"
#include <array>
#include <bit>
#include <cmath>
#include <vector>
#if defined( __ARM_NEON )
#include <arm_neon.h>
#endif

namespace orra::shelter {
static_assert( sizeof( Texel ) == 2 && Side * Side * sizeof( Texel ) < 2 * 1024 * 1024 );
static_assert( City::shelterFloorCm + OffsetCm == 0.f );
static_assert( City::block == 5000.f );

// For a fixed XY, shelter is the union of intervals extending downward.
// Their union is represented by just the largest exclusive Z threshold.
// City owns the profiles, position tolerances and individual roof shapes.
inline std::vector<Texel> build( const City& city, V3 origin ) {
	constexpr float step = City::block * .5f;
	if ( !simd_all( simd_abs( origin ) <= V3{ City::width * .5f, City::depth * .5f, 0.f } ) ||
		 fmodf( origin.x, step ) || fmodf( origin.y, step ) )
		throw std::invalid_argument( "Expected a half-block shelter origin" );

	constexpr int guard = 4;
	constexpr int loBound = guard;
	constexpr int hiBound = Side - guard;
	static const auto centres = [] {
		std::array<float, Side> result;
		for ( int i = 0; i < Side; ++i )
			result[i] = centreCm( i );
		return result;
	}();

	// O(1) exact equivalents to lower_bound / upper_bound on strictly increasing centres[guard..Side-guard].
	auto start = [&]( float x ) noexcept -> int {
		int idx = std::clamp( address( x ), loBound, hiBound );
		while ( idx > loBound && centres[idx - 1] >= x )
			--idx;
		while ( idx < hiBound && centres[idx] < x )
			++idx;
		return idx;
	};
	auto end = [&]( float x ) noexcept -> int {
		int idx = std::clamp( address( x ) + 1, loBound, hiBound );
		while ( idx > loBound && centres[idx - 1] > x )
			--idx;
		while ( idx < hiBound && centres[idx] <= x )
			++idx;
		return idx;
	};

	struct BoxPrim {
		float lowX, highX, lowY, highY;
		float z, r2;
		Texel zTexel;
		int left, right, bottom, top;
	};
	struct PlanePrim {
		float px, py, baseZ;
		float ux, uy, vx, vy;
		float riseX, riseY;
		bool triangle;
		int left, right, bottom, top;
	};
	// Preserve exact City::forEachShelter rasterization order across mixed boxes and planes.
	struct Entry {
		uint32_t idx;
		bool isPlane;
	};

	// Reuse compact thread-local scratch across builds (zero transient heap allocs/frees per call!).
	thread_local std::vector<BoxPrim> boxes;
	thread_local std::vector<PlanePrim> planes;
	thread_local std::vector<Entry> order;
	boxes.clear();
	planes.clear();
	order.clear();
	if ( boxes.capacity() < 1024 )
		boxes.reserve( 1024 );
	if ( planes.capacity() < 512 )
		planes.reserve( 512 );
	if ( order.capacity() < 1536 )
		order.reserve( 1536 );

	int minY = hiBound;
	int maxY = loBound;

	auto box = [&]( V2 low, V2 high, float thresholdCm, float radiusCm ) {
		if ( thresholdCm <= City::shelterFloorCm )
			return;
		const float z = thresholdCm + OffsetCm;
		if ( !( z <= 65504.f ) || !( radiusCm >= 0.f ) || !simd_all( low <= high ) )
			throw std::invalid_argument( "Invalid shelter ceiling" );
		low -= origin.xy;
		high -= origin.xy;
		const int bottom = start( low.y - radiusCm ), top = end( high.y + radiusCm );
		const int left = start( low.x - radiusCm ), right = end( high.x + radiusCm );
		if ( bottom >= top || left >= right )
			return;
		minY = std::min( minY, bottom );
		maxY = std::max( maxY, top );
		order.push_back( { uint32_t( boxes.size() ), false } );
		boxes.push_back(
			{ low.x, high.x, low.y, high.y, z, radiusCm * radiusCm, Texel( z ), left, right, bottom, top } );
	};
	auto plane = [&]( V3 world, V2 u, V2 v, V2 rise, bool triangle ) {
		const V3 p = world - origin;
		const float determinant = u.x * v.y - u.y * v.x;
		if ( !std::isfinite( determinant ) || determinant == 0.f ||
			 !std::isfinite( simd_reduce_add( p ) + simd_reduce_add( rise ) ) )
			throw std::invalid_argument( "Invalid shelter canopy" );
		const float maximum =
			p.z + OffsetCm +
			std::max( std::max( 0.f, rise.x ), std::max( rise.y, triangle ? 0.f : rise.x + rise.y ) );
		if ( !( maximum <= 65504.f ) )
			throw std::invalid_argument( "Shelter canopy exceeds half-float range" );
		const V2 a = V2{ v.y, -v.x } / determinant, b = V2{ -u.y, u.x } / determinant;
		const V2 other = triangle ? V2{} : a + b;
		const V2 low = p.xy + simd_min( simd_min( a, b ), simd_min( V2{}, other ) );
		const V2 high = p.xy + simd_max( simd_max( a, b ), simd_max( V2{}, other ) );
		const int bottom = start( low.y - .125f ), top = end( high.y + .125f );
		const int left = start( low.x - .125f ), right = end( high.x + .125f );
		if ( bottom >= top || left >= right )
			return;
		minY = std::min( minY, bottom );
		maxY = std::max( maxY, top );
		order.push_back( { uint32_t( planes.size() ), true } );
		planes.push_back( { p.x, p.y, p.z + OffsetCm, u.x, u.y, v.x, v.y, rise.x, rise.y, triangle, left, right,
							bottom, top } );
	};
	city.forEachShelter( box, plane );

	// Default-initialize to 0.0h (City::shelterFloorCm + OffsetCm == 0.f) so macOS VM/calloc skips
	// single-threaded explicit value-fill across 2 MiB and lets 18 workers first-touch their tiles in parallel!
	std::vector<Texel> field( Side * Side );
	if ( order.empty() || minY >= maxY )
		return field;

	// Bucket primitives into 16-row horizontal tiles so every thread touches only overlapping shapes!
	constexpr int tileShift = 4; // 16 rows per tile (32 KiB per tile -> 100% L1-resident!)
	constexpr int tileRows = 1 << tileShift;
	const int firstTile = minY >> tileShift;
	const int lastTile = ( maxY - 1 ) >> tileShift;
	const int numTiles = lastTile - firstTile + 1;

	thread_local std::vector<uint32_t> tileCounts;
	thread_local std::vector<Entry> tileEntries;
	thread_local std::vector<uint32_t> tileCursor;
	tileCounts.assign( size_t( numTiles ) + 1u, 0u );
	for ( const Entry& e : order ) {
		const int b = e.isPlane ? planes[e.idx].bottom : boxes[e.idx].bottom;
		const int t = e.isPlane ? planes[e.idx].top : boxes[e.idx].top;
		const int t0 = ( b >> tileShift ) - firstTile;
		const int t1 = ( ( t - 1 ) >> tileShift ) - firstTile;
		for ( int ti = t0; ti <= t1; ++ti )
			++tileCounts[size_t( ti ) + 1u];
	}
	for ( int ti = 0; ti < numTiles; ++ti )
		tileCounts[size_t( ti ) + 1u] += tileCounts[size_t( ti )];

	tileEntries.resize( tileCounts[size_t( numTiles )] );
	tileCursor = tileCounts;
	for ( const Entry& e : order ) {
		const int b = e.isPlane ? planes[e.idx].bottom : boxes[e.idx].bottom;
		const int t = e.isPlane ? planes[e.idx].top : boxes[e.idx].top;
		const int t0 = ( b >> tileShift ) - firstTile;
		const int t1 = ( ( t - 1 ) >> tileShift ) - firstTile;
		for ( int ti = t0; ti <= t1; ++ti )
			tileEntries[tileCursor[size_t( ti )]++] = e;
	}

	const BoxPrim* boxesPtr = boxes.data();
	const PlanePrim* planesPtr = planes.data();
	const uint32_t* tileCountsPtr = tileCounts.data();
	const Entry* tileEntriesPtr = tileEntries.data();
	const float* cxPtr = centres.data();
	Texel* fieldPtr = field.data();

	auto rasterTile = [=]( int ti ) noexcept {
		const uint32_t eBeg = tileCountsPtr[size_t( ti )];
		const uint32_t eEnd = tileCountsPtr[size_t( ti ) + 1u];
		if ( eBeg == eEnd )
			return;
		const int yTile0 = std::max( minY, ( firstTile + ti ) * tileRows );
		const int yTile1 = std::min( maxY, ( firstTile + ti + 1 ) * tileRows );

		for ( uint32_t ei = eBeg; ei < eEnd; ++ei ) {
			const Entry e = tileEntriesPtr[ei];
			if ( !e.isPlane ) {
				const BoxPrim& b = boxesPtr[e.idx];
				const int y0 = std::max( yTile0, b.bottom );
				const int y1 = std::min( yTile1, b.top );
				const int left = b.left;
				const int right = b.right;
				const uint16_t zMag = std::bit_cast<uint16_t>( b.zTexel );
				const uint16_t strictBound = uint16_t( zMag + uint16_t( b.z > float( b.zTexel ) ) );
				if ( b.r2 == 0.f ) {
					// Axis-aligned rectangle (98% of buildings): bit-exact 8-wide fp16 magnitude NEON max!
#if defined( __ARM_NEON )
					const uint16x8_t vBound = vdupq_n_u16( strictBound );
					const uint16x8_t vZ16 = vdupq_n_u16( zMag );
					const uint16x8_t vAbsMask = vdupq_n_u16( 0x7FFFu );
#endif
					for ( int y = y0; y < y1; ++y ) {
						uint16_t* rowU16 = reinterpret_cast<uint16_t*>( fieldPtr + y * Side );
						int x = left;
#if defined( __ARM_NEON )
						for ( ; x + 8 <= right; x += 8 ) {
							const uint16x8_t old16 = vld1q_u16( rowU16 + x );
							const uint16x8_t mask = vcltq_u16( vandq_u16( old16, vAbsMask ), vBound );
							vst1q_u16( rowU16 + x, vbslq_u16( mask, vZ16, old16 ) );
						}
#endif
						for ( ; x < right; ++x )
							if ( ( rowU16[x] & 0x7FFFu ) < strictBound )
								rowU16[x] = zMag;
					}
					continue;
				}
#if defined( __ARM_NEON )
				const float32x4_t vLowX = vdupq_n_f32( b.lowX );
				const float32x4_t vHighX = vdupq_n_f32( b.highX );
				const float32x4_t vZ = vdupq_n_f32( b.z );
				const float32x4_t vR2 = vdupq_n_f32( b.r2 );
				const float32x4_t vZero = vdupq_n_f32( 0.f );
				const uint16x4_t vZ16 = vdup_n_u16( zMag );
#endif
				for ( int y = y0; y < y1; ++y ) {
					const float cy = cxPtr[y];
					const float dy = cy - std::clamp( cy, b.lowY, b.highY );
					const float dy2 = dy * dy;
					Texel* row = fieldPtr + y * Side;
					int x = left;
#if defined( __ARM_NEON )
					const float32x4_t vDy2 = vdupq_n_f32( dy2 );
					for ( ; x + 4 <= right; x += 4 ) {
						const float32x4_t vx = vld1q_f32( cxPtr + x );
						const float32x4_t dx = vsubq_f32( vx, vminq_f32( vmaxq_f32( vx, vLowX ), vHighX ) );
						const float32x4_t d2 = vfmaq_f32( vDy2, dx, dx );
						const uint32x4_t inShape = vorrq_u32( vceqq_f32( d2, vZero ), vcltq_f32( d2, vR2 ) );
						const uint16x4_t old16 = vld1_u16( reinterpret_cast<const uint16_t*>( row + x ) );
						const float32x4_t oldAbs = vabsq_f32( vcvt_f32_f16( vreinterpret_f16_u16( old16 ) ) );
						const uint32x4_t mask32 = vandq_u32( inShape, vcgtq_f32( vZ, oldAbs ) );
						const uint16x4_t mask16 = vmovn_u32( mask32 );
						const uint16x4_t out16 = vbsl_u16( mask16, vZ16, old16 );
						vst1_u16( reinterpret_cast<uint16_t*>( row + x ), out16 );
					}
#endif
					for ( ; x < right; ++x ) {
						const float dx = cxPtr[x] - std::clamp( cxPtr[x], b.lowX, b.highX );
						const float d2 = dx * dx + dy2;
						if ( ( d2 == 0.f || d2 < b.r2 ) && b.z > abs( float( row[x] ) ) )
							row[x] = b.zTexel;
					}
				}
			} else {
				const PlanePrim& pl = planesPtr[e.idx];
				const int y0 = std::max( yTile0, pl.bottom );
				const int y1 = std::min( yTile1, pl.top );
				const int left = pl.left;
				const int right = pl.right;
#if defined( __ARM_NEON )
				const float32x4_t vPx = vdupq_n_f32( pl.px );
				const float32x4_t vUx = vdupq_n_f32( pl.ux );
				const float32x4_t vVx = vdupq_n_f32( pl.vx );
				const float32x4_t vRiseX = vdupq_n_f32( pl.riseX );
				const float32x4_t vRiseY = vdupq_n_f32( pl.riseY );
				const float32x4_t vBaseZ = vdupq_n_f32( pl.baseZ );
				const float32x4_t vZero = vdupq_n_f32( 0.f );
				const float32x4_t vOne = vdupq_n_f32( 1.f );
#endif
				for ( int y = y0; y < y1; ++y ) {
					const float dy = cxPtr[y] - pl.py;
					const float dyUy = dy * pl.uy;
					const float dyVy = dy * pl.vy;
					Texel* row = fieldPtr + y * Side;
					int x = left;
#if defined( __ARM_NEON )
					const float32x4_t vDyUy = vdupq_n_f32( dyUy );
					const float32x4_t vDyVy = vdupq_n_f32( dyVy );
					for ( ; x + 4 <= right; x += 4 ) {
						const float32x4_t dx = vsubq_f32( vld1q_f32( cxPtr + x ), vPx );
						const float32x4_t s = vfmaq_f32( vDyUy, dx, vUx );
						const float32x4_t t = vfmaq_f32( vDyVy, dx, vVx );
						uint32x4_t inside =
							vandq_u32( vandq_u32( vcgeq_f32( s, vZero ), vcleq_f32( s, vOne ) ),
									   vandq_u32( vcgeq_f32( t, vZero ), vcleq_f32( t, vOne ) ) );
						if ( pl.triangle )
							inside = vandq_u32( inside, vcleq_f32( vaddq_f32( s, t ), vOne ) );
						if ( vmaxvq_u32( inside ) == 0u )
							continue;
						const float32x4_t vz = vfmaq_f32( vfmaq_f32( vBaseZ, s, vRiseX ), t, vRiseY );
						const uint16x4_t old16 = vld1_u16( reinterpret_cast<const uint16_t*>( row + x ) );
						const float32x4_t oldAbs = vabsq_f32( vcvt_f32_f16( vreinterpret_f16_u16( old16 ) ) );
						const uint32x4_t mask32 = vandq_u32( inside, vcgtq_f32( vz, oldAbs ) );
						const uint16x4_t mask16 = vmovn_u32( mask32 );
						const uint16x4_t negZ16 = vreinterpret_u16_f16( vcvt_f16_f32( vnegq_f32( vz ) ) );
						vst1_u16( reinterpret_cast<uint16_t*>( row + x ), vbsl_u16( mask16, negZ16, old16 ) );
					}
#endif
					for ( ; x < right; ++x ) {
						const float dx = cxPtr[x] - pl.px;
						const float s = dx * pl.ux + dyUy, t = dx * pl.vx + dyVy;
						if ( s < 0.f || s > 1.f || t < 0.f || t > 1.f || ( pl.triangle && s + t > 1.f ) )
							continue;
						const float z = pl.baseZ + s * pl.riseX + t * pl.riseY;
						if ( z > abs( float( row[x] ) ) )
							row[x] = Texel( -z );
					}
				}
			}
		}
	};

	if ( numTiles >= 4 && order.size() >= 32 ) {
		engine::core::allCoreTeam().parallelForDeterministic(
			size_t( numTiles ), [&]( size_t ti ) noexcept { rasterTile( int( ti ) ); } );
	} else {
		for ( int ti = 0; ti < numTiles; ++ti )
			rasterTile( ti );
	}
	return field;
}
} // namespace orra::shelter
