#pragma once
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Game/Lighting/Bake/Visibility.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <limits>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <vector>
#if defined( __ARM_NEON )
#include <arm_neon.h>
#endif

namespace orra::daylight {
// RG encodes the horizontal visibility moments around 128. B is
// projected sky access on an upward face. A is mean hemisphere access.
using Texel = std::array<uint8_t, 4>;
using Volume = std::vector<Texel>;
static_assert( sizeof( Texel ) == 4 );
inline constexpr Texel open{ 128, 128, 255, 255 };
inline constexpr Texel closed{ 128, 128, 0, 0 };
// Each centre has 20 complete pitches in x and y in the shared
// camera region. Reach the far edge of the last supported cell.
// The Q12 guard keeps the endpoint inside both translated grids.
inline constexpr int reach = 20;
inline constexpr double spanEdge = reach + .5 - 1. / bake::transfer::precision;
namespace detail {
using bake::Width, bake::Height;
using bake::transfer::Geometry;
static_assert( Width == 64 );
constexpr int rows = Width * Height;
using Row = uint64_t;
using Masks = std::array<Row, rows>;
struct Gates {
	static constexpr int cellsAcross = 4, phases = cellsAcross * cellsAcross;
	using Coverage = uint16_t;
	static_assert( phases == std::numeric_limits<Coverage>::digits );
	static constexpr Row all = std::numeric_limits<Coverage>::max();
	static constexpr Row line = ( Row( 1 ) << cellsAcross ) - 1, repeated = all / line;
	using Layers = std::array<std::array<Masks, phases>, 3>;

	std::array<Masks, 4> coarse{};
	std::unique_ptr<Layers> clipped;

	auto& operator[]( size_t i ) { return coarse[i]; }
	const auto& operator[]( size_t i ) const { return coarse[i]; }

	const Masks& source( int axis, uint8_t phase ) const {
		return axis == 3 || !clipped ? coarse[axis] : ( *clipped )[axis][phase];
	}
	// Local bit i represents the centre of subinterval i. Opposite
	// sides sharing a quantized endpoint leave no crack at that sample.
	static Row samples( float lo, float hi, int i ) {
		int a = std::clamp( int( std::ceil( ( lo - i ) * cellsAcross - .5f ) ), 0, cellsAcross );
		int b = std::clamp( 1 + int( std::floor( ( hi - i ) * cellsAcross - .5f ) ), a, cellsAcross );
		return ( Row( 1 ) << b ) - ( Row( 1 ) << a );
	}
	static Row scatter( Row span ) {
		Row out = 0;
		while ( span ) {
			out |= line << ( std::countr_zero( span ) * cellsAcross );
			span &= span - 1;
		}
		return out;
	}
	static bool clippedFace( const bake::transfer::Panel& q ) {
		return q.aligned() &&
			   ( q.d != float( int( q.d ) ) || q.u != float( int( q.u ) ) || q.U != float( int( q.U ) ) ||
				 q.v != float( int( q.v ) ) || q.V != float( int( q.V ) ) );
	}

	// The nearest grid faces at a closed corner have to meet.
	// Match a perpendicular panel only at the actual endpoint of
	// this panel. An adjacent wall across a gap cannot close it.
	static Row joint( const Geometry& g, int a, int key, Row mask, const bake::transfer::Panel& q ) {
		using namespace bake::transfer;
		if ( q.axis != a )
			return mask;
		V3 point = probe( key );
		point[a] = q.d;
		const int k = ( key / pitch[a] ) % limit[a];
		auto meets = [&]( int b, float edge, int side ) {
			const int cell = ( key / pitch[b] ) % limit[b] + side;
			if ( cell >= limit[b] ) {
				// The outer cut can be inside the field, but have its
				// rounded digital gate in the next column. Require the
				// same centre coverage as an interior representative.
				const int bin = key + ( int( q.d ) - k ) * pitch[a];
				for ( auto head = g.cells[bin].head; head; ) {
					const auto& link = g.links[head - 1];
					head = link.next;
					const auto& w = g.panels[link.panel];
					if ( w.axis != b || !w.aligned() || w.d != edge || !w.contains( point ) )
						continue;
					auto p = point;
					p[a] = float( k ) + .5f;
					if ( w.contains( p ) )
						return true;
					p[a] -= 1.f;
					if ( k && w.contains( p ) )
						return true;
				}
				return false;
			}
			const int offset = key + side * pitch[b];
			auto continuous = [&]( uint32_t other ) {
				if ( !exact( other ) )
					return false;
				const auto& w = g.resolve( other );
				return w.axis == b && w.aligned() && w.d == edge && w.contains( point );
			};
			return continuous( g.cells[offset].wall[b] ) ||
				   ( k && continuous( g.cells[offset - pitch[a]].wall[b] ) );
		};
		bool joined = false;
		auto clip = [&]( int b, float from, float to ) {
			int i = ( key / pitch[b] ) % limit[b];
			if ( from > i && meets( b, from, 0 ) ) {
				from = float( i );
				joined = true;
			}
			if ( to < i + 1 && meets( b, to, 1 ) ) {
				to = float( i + 1 );
				joined = true;
			}
			return samples( from, to, i );
		};
		const Row u = clip( q.b(), q.u, q.U ), v = clip( q.c(), q.v, q.V );
		if ( joined )
			mask |= ( u * repeated ) & scatter( v );
		return mask;
	}

	// Each task owns one axis and four complete z slices. Union
	// overlapping finite rectangles before transposing to bit rows.
	// Full grid faces and the separate slope correction stay intact.
	void prepare( const Geometry& g ) {
		std::array<std::vector<uint32_t>, 3> byAxis;
		for ( uint32_t idx = 0; idx < uint32_t( g.panels.size() ); ++idx ) {
			const auto& q = g.panels[idx];
			if ( clippedFace( q ) )
				byAxis[q.axis].push_back( idx );
		}
		if ( byAxis[0].empty() && byAxis[1].empty() && byAxis[2].empty() )
			return;
		using namespace bake::transfer;
		clipped = std::make_unique_for_overwrite<Layers>();
		constexpr int depth = 4, stripes = Height / depth;
		static_assert( depth * stripes == Height );
		constexpr int plane = Width * Width, section = plane * depth;
		engine::core::allCoreTeam().parallelForDeterministic( 3 * stripes, [&]( size_t job ) {
			const int a = int( job / stripes );
			const int z0 = int( job % stripes ) * depth, z1 = z0 + depth;
			const int base = z0 * plane;
			std::array<Coverage, section> bits{};
			for ( uint32_t idx : byAxis[a] ) {
				const auto& q = g.panels[idx];
				const int k = int( std::ceil( q.d - .5f ) );
				if ( unsigned( k ) >= unsigned( limit[a] ) || ( a == 2 && ( k < z0 || k >= z1 ) ) )
					continue;
				const int x0 = int( q.u ), x1 = int( std::ceil( q.U ) ) - 1;
				const int y0 = int( q.v ), y1 = int( std::ceil( q.V ) ) - 1;
				const int xL = a == 1 ? std::max( x0, z0 ) : x0, xR = a == 1 ? std::min( x1, z1 - 1 ) : x1;
				const int yL = a == 0 ? std::max( y0, z0 ) : y0, yR = a == 0 ? std::min( y1, z1 - 1 ) : y1;
				if ( xR < xL || yR < yL )
					continue;
				const int first = k * pitch[a] - base;
				const auto lo = samples( q.u, q.U, x0 ) * repeated;
				const auto hi = samples( q.u, q.U, x1 ) * repeated;
				for ( int y = yL; y <= yR; ++y ) {
					const auto support = ( y == y0 || y == y1 ) ? scatter( samples( q.v, q.V, y ) ) : all;
					const int offset = first + y * pitch[q.c()];
					for ( int x = xL; x <= xR; ++x ) {
						const auto mask = x == x0 ? lo : x == x1 ? hi : all;
						bits[offset + x * pitch[q.b()]] |= Coverage( support & mask );
					}
				}
			}
			auto& layers = ( *clipped )[a];
			for ( int j = 0; j < section; j += Width ) {
				Row mask[phases]{};
				Row common = 0;
				for ( int i = 0; i < Width; ++i ) {
					const int key = base + j + i;
					const auto wall = g.cells[key].wall[a];
					auto coverage = Row( bits[j + i] );
					if ( !coverage && !wall )
						continue;
					if ( gridFace( wall ) )
						coverage = all;
					else if ( coverage != all && exact( wall ) ) {
						const auto& q = g.resolve( wall );
						coverage = q.aligned() ? joint( g, a, key, coverage, q ) : all;
					}
					if ( coverage == all ) {
						common |= Row( 1 ) << i;
						continue;
					}
					for ( auto n = coverage; n; n &= n - 1 )
						mask[std::countr_zero( n )] |= Row( 1 ) << i;
				}
				for ( int phase = 0; phase < phases; ++phase )
					layers[phase][( base + j ) / Width] = common | mask[phase];
			}
		} );
	}
};
using Slopes = std::array<Masks, 3>;

// The high byte of a wall remains nonzero on a completely black absorber.
// Every nonempty encoded link resolves to a nonzero wall crossing.
inline void raster( const Geometry& g, Gates& gates, Slopes* stair = nullptr ) {
	if ( g.cells.size() != size_t( Width * rows ) )
		throw std::invalid_argument( "Incomplete sky visibility geometry" );
	engine::core::allCoreTeam().parallelForRangesDynamic( rows, 32, [&]( size_t begin, size_t end, uint32_t ) {
		const auto* cells = g.cells.data();
		for ( size_t j = begin; j < end; ++j ) {
			Row x = 0, y = 0, z = 0;
			Row touch[3]{};
			const auto* rowCells = cells + j * Width;
			for ( int i = 0; i < Width; ++i ) {
				const auto& wall = rowCells[i].wall;
				if ( ( wall[0] | wall[1] | wall[2] ) == 0u )
					continue;
				x |= Row( wall[0] != 0 ) << i;
				y |= Row( wall[1] != 0 ) << i;
				z |= Row( wall[2] != 0 ) << i;
				if ( stair )
					for ( int a = 0; a < 3; ++a )
						if ( bake::transfer::exact( wall[a] ) && !( wall[a] & bake::transfer::regular ) &&
							 g.resolve( wall[a] ).axis != a )
							touch[a] |= Row( 1 ) << i;
			}
			gates[0][j] = x;
			gates[1][j] = y;
			gates[2][j] = z;
			if ( stair )
				for ( int a = 0; a < 3; ++a )
					( *stair )[a][j] = touch[a];
		}
	} );
	// A finite ray under uninterrupted cover cannot infer sky from
	// distance alone. Record blocked vertical egress at its far endpoint.
	for ( int j = rows - 1; j >= 0; --j )
		gates[3][j] = j + Width >= rows ? 0u : ( gates[2][j + Width] | gates[3][j + Width] );
}
// Translate whole rows in one operation, avoiding an identical grid traversal
// at every probe. A probe never illuminates another probe.
struct Step {
	int8_t x, y, z, axis;
	uint8_t phase = 0;
	void apply( const Gates& gates, Masks& blocked ) const { place( gates.source( axis, phase ), blocked ); }
	void apply( const Slopes& stairs, Masks& blocked ) const { place( stairs[axis], blocked ); }
	void place( const Masks& source, Masks& blocked ) const {
		const int y0 = std::max( 0, -int( y ) ), n = Width - std::abs( int( y ) );
#if defined( __ARM_NEON )
		const int64x2_t vShift = vdupq_n_s64( -int64_t( x ) );
#endif
		for ( int k = 0; k < Height - z; ++k ) {
			auto* out = blocked.data() + k * Width + y0;
			const auto* in = source.data() + ( ( k + z ) * Width + y0 + y );
			int j = 0;
#if defined( __ARM_NEON )
			for ( ; j + 4 <= n; j += 4 ) {
				const uint64x2_t a0 = vld1q_u64( in + j );
				const uint64x2_t a1 = vld1q_u64( in + j + 2 );
				const uint64x2_t b0 = vld1q_u64( out + j );
				const uint64x2_t b1 = vld1q_u64( out + j + 2 );
				vst1q_u64( out + j, vorrq_u64( b0, vshlq_u64( a0, vShift ) ) );
				vst1q_u64( out + j + 2, vorrq_u64( b1, vshlq_u64( a1, vShift ) ) );
			}
			for ( ; j + 2 <= n; j += 2 ) {
				const uint64x2_t a0 = vld1q_u64( in + j );
				const uint64x2_t b0 = vld1q_u64( out + j );
				vst1q_u64( out + j, vorrq_u64( b0, vshlq_u64( a0, vShift ) ) );
			}
#endif
			if ( x >= 0 )
				for ( ; j < n; ++j )
					out[j] |= in[j] >> x;
			else
				for ( ; j < n; ++j )
					out[j] |= in[j] << -x;
		}
	}
};
struct Ray {
	V3 direction;
	float span;
	static constexpr unsigned nearby = 4, prefix = 8;
	static_assert( nearby <= prefix && prefix < reach && prefix < Height && 2 * reach + Height + 1 <= Width );
	simd_short4 weight;
	unsigned count{};
	std::array<Step, Width> steps;
	static constexpr short mass = 256;
	void compile( V3 unit ) {
		direction = unit;
		auto moment = [&]( float x ) { return short( std::lround( 2. * mass * x ) ); };
		weight = { moment( unit.x ), moment( unit.y ), moment( unit.z ), mass };
		int cursor[3]{};
		const double horizontal = std::max( std::abs( double( unit.x ) ), std::abs( double( unit.y ) ) );
		const double range = horizontal > 0 ? spanEdge / horizontal : INFINITY;
		span = float( range );
		double delta[3], next[3];
		for ( int a = 0; a < 3; ++a ) {
			delta[a] = unit[a] == 0.f ? INFINITY : 1. / std::abs( double( unit[a] ) );
			next[a] = .5 * delta[a];
		}
		count = 0;
		while ( true ) {
			int a = next[2] <= std::min( next[0], next[1] ) ? 2 : ( next[0] < next[1] ? 0 : 1 );
			if ( next[a] > range ) {
				steps.at( count++ ) = { int8_t( cursor[0] ), int8_t( cursor[1] ), int8_t( cursor[2] ), 3 };
				break;
			}
			if ( unit[a] > 0.f )
				++cursor[a];
			if ( cursor[2] >= Height )
				break;
			steps.at( count++ ) = { int8_t( cursor[0] ), int8_t( cursor[1] ), int8_t( cursor[2] ),
									int8_t( a ) };
			// All origins lie at cell centres. The tangential fraction of a
			// crossing is therefore independent of the translated origin.
			const auto fraction = [&]( int j ) {
				const double u = .5 + next[a] * unit[j] - cursor[j];
				return std::clamp( int( u * Gates::cellsAcross ), 0, Gates::cellsAcross - 1 );
			};
			steps[count - 1].phase =
				uint8_t( fraction( ( a + 1 ) % 3 ) + Gates::cellsAcross * fraction( ( a + 2 ) % 3 ) );
			if ( unit[a] < 0.f )
				--cursor[a];
			next[a] += delta[a];
		}
	}

	bool visible( const Geometry& g, int key ) const {
		V3 p = bake::transfer::probe( key );
		// A centre exactly on a panel belongs to the positive side.
		for ( auto link = g.cells[key].head; link; ) {
			const auto& entry = g.links[link - 1];
			const auto& panel = g.panels[entry.panel];
			if ( panel.contains( p ) && panel.side( p ) == 0.f )
				p[panel.axis] += .25f / bake::transfer::precision;
			link = entry.next;
		}
		auto hit = g.trace<false>( nullptr, p, direction, span, V4{} );
		return hit.distance == 0.f && !hit.panel;
	}
	void trace( const Gates& gates, Masks& result ) const {
		result.fill( 0 );
		for ( unsigned i = 0; i < count; ++i )
			steps[i].apply( gates, result );
	}
	// A digital step on a shallow slope can occlude half of a sky lobe.
	// Only a ray that touches a local secondary slope crossing and would
	// otherwise escape is eligible for a precise ray query. Keep the
	// entire angular range. A real crossing can occur later than its digital one.
	void precise( const Geometry& g, const Gates& gates, const Slopes& stair, Masks& result ) const {
		Masks local{};
		for ( unsigned i = 0; i < nearby; ++i )
			steps[i].apply( stair, local );
		result.fill( 0 );
		for ( unsigned i = prefix; i < count; ++i )
			steps[i].apply( gates, result );
		for ( int j = 0; j < rows; ++j )
			local[j] &= ~result[j];
		for ( unsigned i = 0; i < prefix; ++i )
			steps[i].apply( gates, result );
		for ( int j = 0; j < rows; ++j ) {
			for ( auto r = local[j]; r; r &= r - 1u ) {
				const auto bit = std::countr_zero( r );
				if ( visible( g, j * Width + bit ) )
					result[j] &= ~( Row( 1 ) << bit );
			}
		}
	}
};
struct Bundle {
	static constexpr int n = 96, sectors = 4;
	static constexpr int rings = n / sectors, unit = n * Ray::mass;
	std::array<Ray, n> rays{};
	// Uniform solid angle, one height per rotated quartet. Keep every ray
	// fixed in world space across camera and origin changes.
	Bundle() {
		for ( int i = 0; i < rings; ++i ) {
			const double phi =
				std::fmod( ( i + .5 ) * .61803398874989485, 1. ) * 2. * std::numbers::pi / sectors;
			const double mu = ( i + .5 ) / rings;
			const double r = std::sqrt( 1. - mu * mu );
			V3 w{ float( r * std::cos( phi ) ), float( r * std::sin( phi ) ), float( mu ) };
			for ( int j = 0; j < sectors; ++j ) {
				rays[sectors * i + j].compile( w );
				w = V3{ -w.y, w.x, w.z };
			}
		}
		int total = 0;
		for ( auto& r : rays )
			total += r.weight.z;
		// Keep each quartet balanced, including the upper endpoint.
		for ( int j = 0; j < sectors; ++j )
			rays[j].weight.z += short( ( unit - total ) / sectors );
		// Per-column corrections can have either sign. The sum of
		// absolute values bounds every intermediate signed-short sum.
		for ( int c = 0; c < 4; ++c ) {
			int magnitude = 0;
			for ( const auto& r : rays )
				magnitude += std::abs( int( r.weight[c] ) );
			if ( magnitude > std::numeric_limits<short>::max() )
				throw std::overflow_error( "Sky quadrature overflow" );
		}
	}
	static Texel pack( simd_short4 q ) {
		const auto scaled = __builtin_convertvector( q, V4 ) / float( unit );
		auto y = scaled * V4{ 254, 254, 255, 255 } + V4{ 128.5f, 128.5f, .5f, .5f };
		y = simd_clamp( y, V4{ 1, 1, 0, 0 }, V4{ 255, 255, 255, 255 } );
		return { uint8_t( y[0] ), uint8_t( y[1] ), uint8_t( y[2] ), uint8_t( y[3] ) };
	}
	using Occlusion = std::array<Masks, n>;
#if defined( __ARM_NEON )
	static constexpr std::array<std::array<int16_t, 8>, 256> kByteMask = []() {
		std::array<std::array<int16_t, 8>, 256> tbl{};
		for ( unsigned b = 0; b < 256; ++b )
			for ( unsigned k = 0; k < 8; ++k )
				tbl[b][k] = ( b & ( 1u << k ) ) ? int16_t( -1 ) : int16_t( 0 );
		return tbl;
	}();
#endif
	void distributeBlock8( const Occlusion& blocked, int j0, Texel* outBase ) const {
#if defined( __ARM_NEON )
		// Process 8 consecutive rows together so every ray d reads ONE contiguous 64-byte cache line
		// (eliminates 16 KiB power-of-2 L1D set-aliasing across blocked[0..95][j]!).
		alignas( 64 ) int16_t accX[8][Width]{};
		alignas( 64 ) int16_t accY[8][Width]{};
		alignas( 64 ) int16_t accZ[8][Width]{};
		alignas( 64 ) int16_t accW[8][Width]{};
		int16_t commonX[8]{}, commonY[8]{}, commonZ[8]{}, commonW[8]{};

		for ( int d = 0; d < n; ++d ) {
			const Row* rayRows = blocked[d].data() + j0;
			const auto wBase = rays[d].weight;
			const int16_t bx = wBase[0], by = wBase[1], bz = wBase[2], bw = wBase[3];
			for ( int r = 0; r < 8; ++r ) {
				Row bits = ~rayRows[r];
				if ( !bits )
					continue;
				int16_t wx = bx, wy = by, wz = bz, ww = bw;
				const int pop = std::popcount( bits );
				if ( pop > Width / 2 ) {
					commonX[r] = int16_t( commonX[r] + wx );
					commonY[r] = int16_t( commonY[r] + wy );
					commonZ[r] = int16_t( commonZ[r] + wz );
					commonW[r] = int16_t( commonW[r] + ww );
					bits = ~bits;
					if ( !bits )
						continue;
					wx = int16_t( -wx );
					wy = int16_t( -wy );
					wz = int16_t( -wz );
					ww = int16_t( -ww );
				}
				int16_t* rx = accX[r];
				int16_t* ry = accY[r];
				int16_t* rz = accZ[r];
				int16_t* rw = accW[r];
				if ( std::popcount( bits ) <= 4 ) {
					for ( ; bits; bits &= bits - 1 ) {
						const int col = std::countr_zero( bits );
						rx[col] = int16_t( rx[col] + wx );
						ry[col] = int16_t( ry[col] + wy );
						rz[col] = int16_t( rz[col] + wz );
						rw[col] = int16_t( rw[col] + ww );
					}
					continue;
				}
				const int16x8_t vx = vdupq_n_s16( wx );
				const int16x8_t vy = vdupq_n_s16( wy );
				const int16x8_t vz = vdupq_n_s16( wz );
				const int16x8_t vw = vdupq_n_s16( ww );
				for ( int c = 0; c < 8; ++c ) {
					const uint8_t b = uint8_t( bits >> ( c * 8 ) );
					if ( !b )
						continue;
					const int off = c * 8;
					if ( b == 0xffu ) {
						vst1q_s16( rx + off, vaddq_s16( vld1q_s16( rx + off ), vx ) );
						vst1q_s16( ry + off, vaddq_s16( vld1q_s16( ry + off ), vy ) );
						vst1q_s16( rz + off, vaddq_s16( vld1q_s16( rz + off ), vz ) );
						vst1q_s16( rw + off, vaddq_s16( vld1q_s16( rw + off ), vw ) );
					} else {
						const int16x8_t m = vld1q_s16( kByteMask[b].data() );
						vst1q_s16( rx + off, vaddq_s16( vld1q_s16( rx + off ), vandq_s16( vx, m ) ) );
						vst1q_s16( ry + off, vaddq_s16( vld1q_s16( ry + off ), vandq_s16( vy, m ) ) );
						vst1q_s16( rz + off, vaddq_s16( vld1q_s16( rz + off ), vandq_s16( vz, m ) ) );
						vst1q_s16( rw + off, vaddq_s16( vld1q_s16( rw + off ), vandq_s16( vw, m ) ) );
					}
				}
			}
		}

		const float32x4_t vUnit = vdupq_n_f32( float( unit ) );
		const float32x4_t vScaleXY = vdupq_n_f32( 254.f );
		const float32x4_t vScaleZW = vdupq_n_f32( 255.f );
		const float32x4_t vBiasXY = vdupq_n_f32( 128.5f );
		const float32x4_t vBiasZW = vdupq_n_f32( .5f );
		const float32x4_t vMinXY = vdupq_n_f32( 1.f );
		const float32x4_t vMinZW = vdupq_n_f32( 0.f );
		const float32x4_t vMax255 = vdupq_n_f32( 255.f );

		auto pack8Channel = [&]( int16x8_t v, float32x4_t scale, float32x4_t bias, float32x4_t lo ) noexcept {
			const float32x4_t fLo = vdivq_f32( vcvtq_f32_s32( vmovl_s16( vget_low_s16( v ) ) ), vUnit );
			const float32x4_t fHi = vdivq_f32( vcvtq_f32_s32( vmovl_s16( vget_high_s16( v ) ) ), vUnit );
			const float32x4_t yLo =
				vminq_f32( vmaxq_f32( vaddq_f32( vmulq_f32( fLo, scale ), bias ), lo ), vMax255 );
			const float32x4_t yHi =
				vminq_f32( vmaxq_f32( vaddq_f32( vmulq_f32( fHi, scale ), bias ), lo ), vMax255 );
			const uint16x8_t u16 =
				vcombine_u16( vmovn_u32( vcvtq_u32_f32( yLo ) ), vmovn_u32( vcvtq_u32_f32( yHi ) ) );
			return vmovn_u16( u16 );
		};

		for ( int r = 0; r < 8; ++r ) {
			const int16x8_t vcx = vdupq_n_s16( commonX[r] );
			const int16x8_t vcy = vdupq_n_s16( commonY[r] );
			const int16x8_t vcz = vdupq_n_s16( commonZ[r] );
			const int16x8_t vcw = vdupq_n_s16( commonW[r] );
			uint8_t* dstRow = reinterpret_cast<uint8_t*>( outBase + r * Width );
			for ( int c = 0; c < 8; ++c ) {
				const int off = c * 8;
				uint8x8x4_t rgba;
				rgba.val[0] =
					pack8Channel( vaddq_s16( vld1q_s16( accX[r] + off ), vcx ), vScaleXY, vBiasXY, vMinXY );
				rgba.val[1] =
					pack8Channel( vaddq_s16( vld1q_s16( accY[r] + off ), vcy ), vScaleXY, vBiasXY, vMinXY );
				rgba.val[2] =
					pack8Channel( vaddq_s16( vld1q_s16( accZ[r] + off ), vcz ), vScaleZW, vBiasZW, vMinZW );
				rgba.val[3] =
					pack8Channel( vaddq_s16( vld1q_s16( accW[r] + off ), vcw ), vScaleZW, vBiasZW, vMinZW );
				vst4_u8( dstRow + off * 4, rgba );
			}
		}
#else
		for ( int r = 0; r < 8; ++r ) {
			const int j = j0 + r;
			Texel* out = outBase + r * Width;
			simd_short4 common{}, local[Width]{};
			for ( int d = 0; d < n; ++d ) {
				Row bits = ~blocked[d][j];
				if ( !bits )
					continue;
				auto w = rays[d].weight;
				if ( std::popcount( bits ) > Width / 2 ) {
					common += w;
					bits = ~bits;
					w = -w;
				}
				for ( ; bits; bits &= bits - 1 )
					local[std::countr_zero( bits )] += w;
			}
			for ( int i = 0; i < Width; ++i )
				out[i] = pack( common + local[i] );
		}
#endif
	}

	Volume solve( const Geometry& g, std::vector<uint32_t>* visibility = nullptr ) const {
		Gates gates;
		Slopes stair;
		const bool has =
			std::any_of( g.panels.begin(), g.panels.end(), []( const auto& q ) { return !q.aligned(); } );
		raster( g, gates, has ? &stair : nullptr );
		gates.prepare( g );
		auto blocked = std::make_unique_for_overwrite<Occlusion>();
		// Run all 96 rays across all 18 Apple Silicon cores, then run 18-core
		// visibility buildAll (when requested) so no single thread ever straggles!
		engine::core::allCoreTeam().parallelForDeterministic( n, [&]( size_t d ) {
			if ( has )
				rays[d].precise( g, gates, stair, ( *blocked )[d] );
			else
				rays[d].trace( gates, ( *blocked )[d] );
		} );
		if ( visibility )
			*visibility = bake::transfer::Visibility( g ).buildAll();
		Volume out( Width * rows );
		static_assert( rows % 8 == 0 );
		engine::core::allCoreTeam().parallelForRangesDynamic(
			rows / 8, 2, [&]( size_t begin, size_t end, uint32_t ) {
				for ( size_t blk = begin; blk < end; ++blk ) {
					const int j0 = int( blk * 8 );
					distributeBlock8( *blocked, j0, out.data() + j0 * Width );
				}
			} );
		return out;
	}
};
inline const Bundle& bundle() {
	static const Bundle samples;
	return samples;
}
} // namespace detail

// Hybrid districts already have a table covering every geometric cut.
inline Volume solve( const bake::transfer::Geometry& g ) {
	return detail::bundle().solve( g );
}

// Dynamic lighting captures only structural geometry and publishes the
// common visibility table alongside the sky field.
struct Prepared {
	Volume field;
	std::vector<uint32_t> visibility;
};
inline Prepared prepare( const bake::transfer::Geometry& g ) {
	Prepared output;
	output.field = detail::bundle().solve( g, &output.visibility );
	return output;
}
} // namespace orra::daylight
