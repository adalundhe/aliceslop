#pragma once
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Game/City/City.hpp"
#include "Game/Visibility/GasVisibility.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <type_traits>
#include <vector>

namespace orra {
// Rebuild along with the immutable source list. The two bind the same
// ordinal in City::lights, including when the previous window is restored.
// Overflow sources retain their existing unshadowed fallback. Never sample
// a different lamp's tile or grow the texture beyond 774 KiB.
// The last two rows remain available for plane labels even at 256 sources.
struct GasAtlas {
	static constexpr unsigned width = gas::Width;
	unsigned height() const { return unsigned( depth.size() / width ); }
	std::vector<uint16_t> depth;

	struct Geometry {
		std::span<const Vertex> vertices;
		std::span<const uint32_t> indices;
	};
	struct Block {
		V3 centre, half;
		float lampZ = 0.f;
	};

	// Consume immutable spans only while publishing the district. The
	// atlas owns no references to cached meshes once this call returns.
	template <class GetMesh>
		requires std::is_invocable_r_v<Geometry, GetMesh&, const City::Parcel&>
	void build( const City& city, GetMesh&& get ) {
		struct PendingShape {
			Geometry mesh;
			size_t first, count;
			V3 origin;
			Block bounds;
		};
		std::vector<Block> solids;
		std::vector<PendingShape> pending;
		solids.reserve( 1024 );
		pending.reserve( 128 );
		for ( const auto& p : city.parcels() ) {
			// Bounds use the southwest corner, emitted vertices use the
			// precision pivot closest to the world origin.
			const V3 base{ p.x * City::block, p.y * City::block, 0 };
			Geometry mesh{};
			for ( const auto& b : city.boundaries( p ) ) {
				if ( b.matter == City::Matter::Water || b.matter == City::Matter::Glass )
					continue;
				const Block bounds{ base + b.centre, b.half, b.lampZ };
				if ( b.opticalCount ) {
					if ( mesh.indices.empty() )
						mesh = get( p );
					pending.push_back( { mesh, b.opticalFirst, b.opticalCount, p.origin, bounds } );
					continue;
				}
				solids.push_back( bounds );
			}
		}
		std::vector<Surface> shapes;
		if ( pending.size() >= 8 && engine::core::allCoreTeam().maxThreads() > 1u ) {
			shapes.resize( pending.size() );
			engine::core::allCoreTeam().parallelForRangesDynamic(
				pending.size(), 1u, [&]( size_t begin, size_t endIdx, uint32_t ) {
					for ( size_t i = begin; i < endIdx; ++i ) {
						const auto& ps = pending[i];
						shapes[i] = Surface( ps.mesh, ps.first, ps.count, ps.origin, ps.bounds );
					}
				} );
		} else {
			shapes.reserve( pending.size() );
			for ( const auto& ps : pending )
				shapes.emplace_back( ps.mesh, ps.first, ps.count, ps.origin, ps.bounds );
		}
		build( solids, city.lights, shapes );
	}
	void build( std::span<const Block> solids, std::span<const V4> lights ) { build( solids, lights, {} ); }

private:
	struct Surface {
		Geometry source{};
		V3 offset{}, low{}, high{};
		V3 support{};
		Surface() = default;
		Surface( Geometry mesh, size_t first, size_t count, V3 pivot, Block bounds )
			: source( mesh ), offset( pivot ) {
			if ( first % 3 || count % 3 || !count || first > mesh.indices.size() ||
				 count > mesh.indices.size() - first )
				throw std::out_of_range( "Invalid optical surface span" );
			source.indices = mesh.indices.subspan( first, count );
			low = V3{} + INFINITY;
			high = -low;
			const size_t vCount = mesh.vertices.size();
			const Vertex* verts = mesh.vertices.data();
			V3 finCheck{};
			for ( uint32_t index : source.indices ) {
				if ( index >= vCount )
					throw std::out_of_range( "Invalid optical vertex" );
				const V3 v = verts[index].p.xyz;
				finCheck += v * v;
				low = simd_min( low, v );
				high = simd_max( high, v );
			}
			if ( !std::isfinite( simd_reduce_add( finCheck ) ) )
				throw std::invalid_argument( "Invalid optical surface" );
			if ( bounds.lampZ != 0 )
				support = simd_make_float3( bounds.centre.xy, bounds.lampZ );
		}
	};

	// Lightweight 2D spatial grid indexing solids & shapes by XY bounds (LightReachCm buckets).
	struct SpatialGrid {
		float minX = 0.f, minY = 0.f, invCell = 0.f;
		int nx = 0, ny = 0;
		std::vector<uint32_t> offsets;
		std::vector<uint32_t> indices;
		bool active = false;

		template <class BoundsFn> void build( size_t count, BoundsFn&& bounds ) {
			if ( count < 24 )
				return;
			float loX = INFINITY, loY = INFINITY, hiX = -INFINITY, hiY = -INFINITY;
			for ( size_t i = 0; i < count; ++i ) {
				const auto [bx0, by0, bx1, by1] = bounds( i );
				loX = std::min( loX, bx0 );
				loY = std::min( loY, by0 );
				hiX = std::max( hiX, bx1 );
				hiY = std::max( hiY, by1 );
			}
			const float cell = float( LightReachCm ) * 0.5f;
			const float spanX = std::max( hiX - loX, cell );
			const float spanY = std::max( hiY - loY, cell );
			if ( spanX > cell * 128.f || spanY > cell * 128.f )
				return;
			minX = loX;
			minY = loY;
			invCell = 1.f / cell;
			nx = std::clamp( int( std::ceil( spanX * invCell ) ), 1, 128 );
			ny = std::clamp( int( std::ceil( spanY * invCell ) ), 1, 128 );
			const size_t nCells = size_t( nx ) * size_t( ny );
			offsets.assign( nCells + 1u, 0u );

			for ( size_t i = 0; i < count; ++i ) {
				const auto [bx0, by0, bx1, by1] = bounds( i );
				const int x0 = std::clamp( int( std::floor( ( bx0 - minX ) * invCell ) ), 0, nx - 1 );
				const int x1 = std::clamp( int( std::floor( ( bx1 - minX ) * invCell ) ), 0, nx - 1 );
				const int y0 = std::clamp( int( std::floor( ( by0 - minY ) * invCell ) ), 0, ny - 1 );
				const int y1 = std::clamp( int( std::floor( ( by1 - minY ) * invCell ) ), 0, ny - 1 );
				for ( int y = y0; y <= y1; ++y )
					for ( int x = x0; x <= x1; ++x )
						++offsets[size_t( y * nx + x ) + 1u];
			}
			for ( size_t c = 0; c < nCells; ++c )
				offsets[c + 1u] += offsets[c];
			indices.resize( offsets[nCells] );
			std::vector<uint32_t> cur = offsets;
			for ( size_t i = 0; i < count; ++i ) {
				const auto [bx0, by0, bx1, by1] = bounds( i );
				const int x0 = std::clamp( int( std::floor( ( bx0 - minX ) * invCell ) ), 0, nx - 1 );
				const int x1 = std::clamp( int( std::floor( ( bx1 - minX ) * invCell ) ), 0, nx - 1 );
				const int y0 = std::clamp( int( std::floor( ( by0 - minY ) * invCell ) ), 0, ny - 1 );
				const int y1 = std::clamp( int( std::floor( ( by1 - minY ) * invCell ) ), 0, ny - 1 );
				for ( int y = y0; y <= y1; ++y )
					for ( int x = x0; x <= x1; ++x )
						indices[cur[size_t( y * nx + x )]++] = uint32_t( i );
			}
			active = true;
		}

		// Collects sorted unique indices overlapping [lx - reach, lx + reach] x [ly - reach, ly + reach]
		// preserving EXACT input index order for 100% bit-exact ties!
		void query( float lx, float ly, float reach, std::vector<uint32_t>& out, std::vector<uint32_t>& stamp,
					uint32_t& tag ) const {
			out.clear();
			const int x0 = std::max( 0, int( std::floor( ( lx - reach - minX ) * invCell ) ) );
			const int x1 = std::min( nx - 1, int( std::floor( ( lx + reach - minX ) * invCell ) ) );
			const int y0 = std::max( 0, int( std::floor( ( ly - reach - minY ) * invCell ) ) );
			const int y1 = std::min( ny - 1, int( std::floor( ( ly + reach - minY ) * invCell ) ) );
			if ( x0 > x1 || y0 > y1 )
				return;
			if ( x0 == x1 && y0 == y1 ) {
				const uint32_t c = uint32_t( y0 * nx + x0 );
				const uint32_t p0 = offsets[c], pe = offsets[c + 1u];
				out.assign( indices.data() + p0, indices.data() + pe );
				return;
			}
			const uint32_t t = ++tag;
			for ( int y = y0; y <= y1; ++y ) {
				const uint32_t row = uint32_t( y * nx );
				for ( int x = x0; x <= x1; ++x ) {
					const uint32_t c = row + uint32_t( x );
					for ( uint32_t p = offsets[c], pe = offsets[c + 1u]; p < pe; ++p ) {
						const uint32_t idx = indices[p];
						if ( stamp[idx] != t ) {
							stamp[idx] = t;
							out.push_back( idx );
						}
					}
				}
			}
			std::sort( out.begin(), out.end() );
		}
	};

	void build( std::span<const Block> solids, std::span<const V4> lights, std::span<const Surface> shapes ) {
		for ( const auto& b : solids )
			if ( !std::isfinite( simd_reduce_add( b.centre ) + simd_reduce_add( b.half ) + b.lampZ ) ||
				 simd_any( b.half < 0.f ) )
				throw std::invalid_argument( "Invalid gas occluder" );
		const auto n = std::min<size_t>( gas::Capacity, lights.size() );
		for ( const auto& light : lights )
			if ( !std::isfinite( simd_reduce_add( light ) ) || light.w < 0.f )
				throw std::invalid_argument( "Invalid gas fixture" );
		const size_t rows = std::max<size_t>( 1, ( n + gas::Columns - 1 ) / gas::Columns );
		Planes planes( shapes.empty() ? 0u : rows * gas::Columns < gas::Capacity ? unsigned( side - 2 ) : 2u );
		depth.reserve( width * ( rows * gas::Side + planes.extra ) );
		if ( n == 0 ) {
			depth.assign( width * rows * gas::Side, UINT16_MAX );
			planes.finish( depth );
			return;
		}
		depth.resize( width * rows * gas::Side );
		// Only fill trailing unoccupied lamp slots with UINT16_MAX; active lamps 0..n-1 are fully overwritten
		// by save().
		for ( size_t slot = n; slot < rows * gas::Columns; ++slot ) {
			uint16_t* tile = depth.data() + ( slot / gas::Columns ) * side * width +
							 ( slot % gas::Columns ) * gas::Faces * side;
			for ( int r = 0; r < side; ++r )
				std::fill_n( tile + r * width, gas::Faces * side, UINT16_MAX );
		}

		// Build 2D spatial grids for fast O(local) occluder & optical surface lookup (100% order-preserving).
		SpatialGrid solidGrid;
		if ( n >= 4 ) {
			solidGrid.build( solids.size(), [&]( size_t i ) {
				const auto& b = solids[i];
				return std::array<float, 4>{ b.centre.x - b.half.x, b.centre.y - b.half.y,
											 b.centre.x + b.half.x, b.centre.y + b.half.y };
			} );
		}
		SpatialGrid shapeGrid;
		if ( n >= 4 && !shapes.empty() ) {
			shapeGrid.build( shapes.size(), [&]( size_t i ) {
				const auto& s = shapes[i];
				const V3 lo = s.offset + s.low;
				const V3 hi = s.offset + s.high;
				return std::array<float, 4>{ lo.x, lo.y, hi.x, hi.y };
			} );
		}

		auto rasterLamp = [&]( size_t i, Planes& lampPlanes, std::vector<uint32_t>& candSolids,
							   std::vector<uint32_t>& solidStamp, uint32_t& solidTag,
							   std::vector<uint32_t>& candShapes, std::vector<uint32_t>& shapeStamp,
							   uint32_t& shapeTag ) {
			const V3 lamp = lights[i].xyz;
			Cube cube;
			cube.t.fill( V4{} + float( LightReachCm ) );
			cube.plane.fill( V4{} + 65535.f );
			auto visitSolid = [&]( const Block& b ) {
				const V3 delta = b.centre - lamp;
				const V3 gap = simd_max( simd_abs( delta ) - b.half, V3{} );
				if ( simd_length_squared( gap ) >= LightReachCm * LightReachCm )
					return;
				// The supporting post transmits its own light only.
				if ( b.lampZ != 0.f && b.lampZ == lamp.z && simd_all( delta.xy == 0.f ) )
					return;
				// An embedded source has no entrance plane on this box.
				if ( simd_all( gap == 0.f ) )
					return;
				cover( cube, delta - b.half, delta + b.half );
			};
			if ( solidGrid.active ) {
				solidGrid.query( lamp.x, lamp.y, float( LightReachCm ), candSolids, solidStamp, solidTag );
				for ( uint32_t idx : candSolids )
					visitSolid( solids[idx] );
			} else {
				for ( const auto& b : solids )
					visitSolid( b );
			}
			if ( !shapes.empty() ) {
				if ( shapeGrid.active ) {
					shapeGrid.query( lamp.x, lamp.y, float( LightReachCm ), candShapes, shapeStamp, shapeTag );
					for ( uint32_t idx : candShapes )
						cover( cube, lampPlanes, shapes[idx], lamp );
				} else {
					for ( const auto& s : shapes )
						cover( cube, lampPlanes, s, lamp );
				}
			}
			save( cube, unsigned( i ) );
		};

		if ( n < 4 || ( solids.size() + shapes.size() * 8 ) < 8 ) {
			std::vector<uint32_t> cs, ch, ss, hs;
			uint32_t st = 0, ht = 0;
			for ( size_t i = 0; i < n; ++i )
				rasterLamp( i, planes, cs, ss, st, ch, hs, ht );
			planes.finish( depth );
			return;
		}

		// Parallelize all lamps across 18 Apple Silicon cores with per-worker reused scratch & deterministic
		// plane merge!
		std::vector<std::vector<simd_ushort4>> lampPlanesData( n );
		const unsigned planeCap = planes.capacity();
		const uint32_t nw = uint32_t( std::min<size_t>( engine::core::allCoreTeam().maxThreads(), n ) );
		std::atomic<size_t> nextLamp{ 0 };
		engine::core::allCoreTeam().run( nw, [&]( uint32_t, uint32_t ) {
			std::vector<uint32_t> candSolids, candShapes;
			std::vector<uint32_t> solidStamp( solidGrid.active ? solids.size() : 0u, 0u );
			std::vector<uint32_t> shapeStamp( shapeGrid.active ? shapes.size() : 0u, 0u );
			uint32_t solidTag = 0u, shapeTag = 0u;
			Planes localPlanes( planes.extra );
			localPlanes.data.reserve( 32 );
			for ( ;; ) {
				const size_t i = nextLamp.fetch_add( 1u, std::memory_order_relaxed );
				if ( i >= n )
					break;
				localPlanes.data.clear();
				rasterLamp( i, localPlanes, candSolids, solidStamp, solidTag, candShapes, shapeStamp,
							shapeTag );
				if ( !localPlanes.data.empty() )
					lampPlanesData[i].assign( localPlanes.data.begin(), localPlanes.data.end() );
			}
		} );

		// Deterministic merge of oblique planes in exact lamp order 0..n-1.
		// If the plane table overflows (rare synthetic stress test), re-run only the overflowed tail serially.
		if ( !shapes.empty() ) {
			size_t overflowAt = n;
			for ( size_t i = 0; i < n; ++i ) {
				const auto& lp = lampPlanesData[i];
				if ( lp.empty() )
					continue;
				if ( planes.data.size() + lp.size() > planeCap ) {
					overflowAt = i;
					break;
				}
				const uint32_t baseOffset = uint32_t( planes.data.size() );
				planes.data.insert( planes.data.end(), lp.begin(), lp.end() );
				if ( baseOffset != 0u ) {
					auto* tile = depth.data() + ( i / gas::Columns ) * side * width +
								 ( i % gas::Columns ) * gas::Faces * side;
					for ( int row = 0; row < side; ++row ) {
						uint16_t* r = tile + row * width;
						for ( unsigned col = 0; col < gas::Faces * side; ++col ) {
							const uint16_t v = r[col];
							if ( v >= 0xc000u && v < 0xffffu )
								r[col] = uint16_t( v + baseOffset );
						}
					}
				}
			}
			if ( overflowAt < n ) {
				std::vector<uint32_t> candSolids, candShapes;
				std::vector<uint32_t> solidStamp( solidGrid.active ? solids.size() : 0u, 0u );
				std::vector<uint32_t> shapeStamp( shapeGrid.active ? shapes.size() : 0u, 0u );
				uint32_t solidTag = 0u, shapeTag = 0u;
				for ( size_t i = overflowAt; i < n; ++i ) {
					if ( !lampPlanesData[i].empty() )
						rasterLamp( i, planes, candSolids, solidStamp, solidTag, candShapes, shapeStamp,
									shapeTag );
				}
			}
		}
		planes.finish( depth );
	}

	static constexpr int side = gas::Side, lanes = side / 4, cone = side / 2 - 1;
	static_assert( 4 * LightReachCm < 8191 && side % 4 == 0 && gas::Capacity % gas::Columns == 0 );
	struct Cube {
		std::array<V4, gas::Faces * side * lanes> t;
		std::array<V4, gas::Faces * side * lanes> plane;
	};

	// Extra planes occupy pairs of rows in the last incomplete strip.
	// The regular height still rounds down to a whole number of faces.
	struct Planes {
		static constexpr unsigned columns = width / 2;
		unsigned extra;
		std::vector<simd_ushort4> data;
		explicit Planes( unsigned rows ) : extra( rows ) {}
		unsigned capacity() const { return extra * columns / 2; }
		bool full() const { return data.size() >= capacity(); }
		unsigned add( V3 n, float distance ) {
			const simd_half4 coeff = __builtin_convertvector( simd_make_float4( n, distance ), simd_half4 );
			data.push_back( std::bit_cast<simd_ushort4>( coeff ) );
			return 0xc000u + unsigned( data.size() - 1 );
		}
		void finish( std::vector<uint16_t>& depth ) const {
			if ( data.empty() )
				return;
			const size_t first = depth.size();
			depth.resize( first + ( ( data.size() + columns - 1 ) / columns ) * 2 * width, 0 );
			for ( size_t i = 0; i < data.size(); ++i ) {
				uint16_t* texel = depth.data() + first + ( i / columns ) * 2 * width + ( i % columns ) * 2;
				// Pack in MSL gather order, lower-left first.
				texel[width] = data[i].x;
				texel[width + 1] = data[i].y;
				texel[1] = data[i].z;
				texel[0] = data[i].w;
			}
		}
	};

	static constexpr std::array<float, side> invTable = []() {
		std::array<float, side> tbl{};
		for ( int k = 0; k < side; ++k )
			tbl[k] = cone / ( float( k ) + .5f - side / 2 );
		return tbl;
	}();
	static constexpr std::array<float, side> slopeTable = []() {
		std::array<float, side> tbl{};
		for ( int k = 0; k < side; ++k )
			tbl[k] = ( float( k ) - ( side - 1 ) * .5f ) / cone;
		return tbl;
	}();
	static constexpr std::array<V4, lanes> slopeVecTable = []() {
		auto slopeAt = []( int k ) constexpr { return ( float( k ) - ( side - 1 ) * .5f ) / cone; };
		std::array<V4, lanes> table{};
		for ( int i = 0; i < lanes; ++i )
			table[i] = V4{ slopeAt( 4 * i ), slopeAt( 4 * i + 1 ), slopeAt( 4 * i + 2 ), slopeAt( 4 * i + 3 ) };
		return table;
	}();
	static constexpr std::array<V4, lanes> reciprocalTable = []() {
		auto invAt = []( int k ) constexpr { return cone / ( float( k ) + .5f - side / 2 ); };
		std::array<V4, lanes> table{};
		for ( int i = 0; i < lanes; ++i )
			table[i] = V4{ invAt( 4 * i ), invAt( 4 * i + 1 ), invAt( 4 * i + 2 ), invAt( 4 * i + 3 ) };
		return table;
	}();

	static void facet( Cube& cube, Planes& planes, unsigned bits, V3 a, V3 b, V3 c ) {
		V3 normal = simd_cross( b - a, c - a );
		float facing = simd_dot( normal, a );
		if ( std::abs( facing ) < .0001f )
			return;
		if ( facing < 0 ) {
			std::swap( b, c );
			normal = -normal;
		}
		// Each edge through the source is a half space. Test directions
		// only in the rectangle enclosing this triangle on the cube face.
		const V3 edge0 = simd_cross( a, b );
		const V3 edge1 = simd_cross( b, c );
		const V3 edge2 = simd_cross( c, a );
		const float d = std::abs( facing );
		unsigned label = UINT16_MAX;
		while ( bits ) {
			const int face = std::countr_zero( bits );
			bits &= bits - 1;
			const int axis = face / 2, u = ( axis + 1 ) % 3, v = ( axis + 2 ) % 3;
			const float sign = face % 2 ? -1.f : 1.f;
			V3 s = V3{ a[axis], b[axis], c[axis] } * sign;
			const float back = simd_reduce_max( s );
			if ( back <= 0 )
				continue;
			V3 x{ a[u], b[u], c[u] }, y{ a[v], b[v], c[v] };
			const float extent = back * float( cone + .5f ) / cone;
			if ( simd_reduce_min( x ) > extent || simd_reduce_max( x ) < -extent ||
				 simd_reduce_min( y ) > extent || simd_reduce_max( y ) < -extent )
				continue;
			int x0 = 0, x1 = side - 1, y0 = 0, y1 = side - 1;
			if ( simd_reduce_min( s ) > 0 ) {
				const V3 scale = float( cone ) / s;
				auto rect = [&]( V3 r, int& first, int& last ) {
					r = r * scale + ( side - 1 ) * .5f;
					first = int( std::ceil( std::clamp( simd_reduce_min( r ) - .0001f, 0.f, float( side ) ) ) );
					last = int(
						std::floor( std::clamp( simd_reduce_max( r ) + .0001f, -1.f, float( side - 1 ) ) ) );
				};
				rect( x, x0, x1 );
				rect( y, y0, y1 );
			}
			if ( x0 > x1 || y0 > y1 )
				continue;

			const float e0a = edge0[axis] * sign, e0u = edge0[u], e0v = edge0[v];
			const float e1a = edge1[axis] * sign, e1u = edge1[u], e1v = edge1[v];
			const float e2a = edge2[axis] * sign, e2u = edge2[u], e2v = edge2[v];
			const float na = normal[axis] * sign, nu = normal[u], nv = normal[v];
			const int q0 = x0 >> 2, q1 = x1 >> 2;
			const V4 vEps = V4{} - .0001f;
			const V4 vZero = V4{};
			const V4 vD = V4{} + d;
			const simd_int4 vX0 = simd_int4{ x0, x0, x0, x0 };
			const simd_int4 vX1 = simd_int4{ x1, x1, x1, x1 };
			for ( int j = y0; j <= y1; ++j ) {
				const float rv = slopeTable[j];
				const V4 b0 = V4{} + ( e0a + e0v * rv );
				const V4 b1 = V4{} + ( e1a + e1v * rv );
				const V4 b2 = V4{} + ( e2a + e2v * rv );
				const V4 bn = V4{} + ( na + nv * rv );
				const int rowBase = ( face * side + j ) * lanes;
				for ( int q = q0; q <= q1; ++q ) {
					const V4 ru = slopeVecTable[q];
					const V4 denom = bn + nu * ru;
					V4& cellT = cube.t[rowBase + q];
					auto hit = ( b0 + e0u * ru >= vEps ) & ( b1 + e1u * ru >= vEps ) &
							   ( b2 + e2u * ru >= vEps ) & ( denom > vZero ) & ( vD < denom * cellT );
					if ( q == q0 || q == q1 ) {
						const int baseI = q << 2;
						const simd_int4 laneI{ baseI, baseI + 1, baseI + 2, baseI + 3 };
						hit &= ( laneI >= vX0 ) & ( laneI <= vX1 );
					}
					if ( !simd_any( hit ) )
						continue;
					if ( label == UINT16_MAX ) {
						for ( int e = 0; e < 3; ++e )
							if ( normal[( e + 1 ) % 3] == 0 && normal[( e + 2 ) % 3] == 0 ) {
								label = unsigned( ( e * 2 + int( normal[e] < 0 ) ) * 8192 ) +
										unsigned( std::min( 8191.f, 4.f * std::abs( a[e] ) + .5f ) );
								break;
							}
						if ( label == UINT16_MAX && !planes.full() ) {
							const V3 n = simd_normalize( normal );
							label = planes.add( n, simd_dot( n, a ) );
						}
					}
					// A full table still tests the actual silhouette. Use
					// its far support so the facet cannot shadow itself.
					const unsigned code =
						label == UINT16_MAX
							? face * 8192 + unsigned( std::min( 8191.f, std::ceil( back * 4.f ) ) )
							: label;
					cellT = simd_select( cellT, vD / denom, hit );
					cube.plane[rowBase + q] = simd_select( cube.plane[rowBase + q], V4{} + float( code ), hit );
				}
			}
		}
	}

	// A surface often covers less than one angular sample. Project its
	// enclosing box first, retaining every face that could contain a hit.
	static unsigned candidates( V3 low, V3 high ) {
		const auto overlaps = []( float lo, float hi, float near, float far ) {
			const float limit = ( cone + .5f ) / cone;
			if ( lo > far * limit || hi < -far * limit )
				return false;
			const float a = lo >= 0 ? lo / far : ( near > 0 ? lo / near : -limit );
			const float b = hi <= 0 ? hi / far : ( near > 0 ? hi / near : limit );
			return std::ceil( a * cone + ( side - 1 ) * .5f - .0001f ) <=
				   std::floor( b * cone + ( side - 1 ) * .5f + .0001f );
		};
		unsigned bits = 0;
		for ( unsigned face = 0; face < 6; ++face ) {
			const unsigned axis = face / 2, u = ( axis + 1 ) % 3, v = ( axis + 2 ) % 3;
			const float near = face % 2 ? -high[axis] : low[axis], far = face % 2 ? -low[axis] : high[axis];
			if ( far > 0 && overlaps( low[u], high[u], near, far ) && overlaps( low[v], high[v], near, far ) )
				bits |= 1u << face;
		}
		return bits;
	}
	static void cover( Cube& cube, Planes& planes, const Surface& shape, V3 lamp ) {
		if ( shape.support.z && simd_all( shape.support == lamp ) )
			return;
		const V3 delta = shape.offset - lamp;
		const V3 gap = simd_max( V3{}, simd_max( delta + shape.low, -( delta + shape.high ) ) );
		if ( simd_length_squared( gap ) >= LightReachCm * LightReachCm )
			return;
		const auto bits = candidates( delta + shape.low, delta + shape.high );
		if ( !bits )
			return;
		const auto& mesh = shape.source;
		const Vertex* verts = mesh.vertices.data();
		const uint32_t* idx = mesh.indices.data();
		const size_t nIdx = mesh.indices.size();
		for ( size_t i = 0; i < nIdx; i += 3 ) {
			const auto& a = verts[idx[i]];
			if ( !City::opaqueForGas( a ) )
				continue;
			facet( cube, planes, bits, a.p.xyz + delta, verts[idx[i + 1]].p.xyz + delta,
				   verts[idx[i + 2]].p.xyz + delta );
		}
	}

	template <int D> static void face( Cube& cube, V3 lo, V3 hi, V3 label ) {
		constexpr int axis = D / 2, u = ( axis + 1 ) % 3, v = ( axis + 2 ) % 3;
		const float front = std::max( 0.f, D % 2 ? -hi[axis] : lo[axis] ), back = D % 2 ? -lo[axis] : hi[axis];
		const float span = back * float( cone + .5f ) / cone;
		if ( back <= 0 || lo[u] > span || hi[u] < -span || lo[v] > span || hi[v] < -span )
			return;

		// Reuse horizontal intervals through every row and clip active lane range [j0..j1].
		V4 start[lanes], end[lanes];
		const V4 vFront = V4{} + front;
		const V4 vBack = V4{} + back;
		const float loU = lo[u], hiU = hi[u];
		int j0 = lanes, j1 = -1;
		for ( int i = 0; i < lanes; ++i ) {
			const V4 x = reciprocalTable[i] * loU;
			const V4 y = reciprocalTable[i] * hiU;
			start[i] = simd_max( vFront, simd_min( x, y ) );
			end[i] = simd_min( vBack, simd_max( x, y ) );
			if ( simd_any( start[i] <= end[i] ) ) {
				if ( j0 == lanes )
					j0 = i;
				j1 = i;
			}
		}
		if ( j0 > j1 )
			return;

		const V4 vLabelU = V4{} + label[u];
		const V4 vLabelV = V4{} + label[v];
		const V4 vLabelAxis = V4{} + label[axis];
		const float loV = lo[v], hiV = hi[v];
		for ( int k = 0; k < side; ++k ) {
			const float invK = invTable[k];
			const float a = loV * invK, b = hiV * invK;
			const float begin = std::max( front, std::min( a, b ) ), stop = std::min( back, std::max( a, b ) );
			if ( begin > stop )
				continue;
			const V4 vBegin = V4{} + begin;
			const V4 vStop = V4{} + stop;
			const int rowBase = ( D * side + k ) * lanes;
			for ( int j = j0; j <= j1; ++j ) {
				const V4 near = simd_max( start[j], vBegin );
				const V4 far = simd_min( end[j], vStop );
				const int index = rowBase + j;
				V4& cell = cube.t[index];
				V4& surface = cube.plane[index];
				const auto hit = ( near <= far ) & ( near < cell );
				if ( !simd_any( hit ) )
					continue;
				auto code = simd_select( vLabelU, vLabelV, near == vBegin );
				code = simd_select( code, vLabelAxis, near == vFront );
				cell = simd_select( cell, near, hit );
				surface = simd_select( surface, code, hit );
			}
		}
	}
	static void cover( Cube& cube, V3 lo, V3 hi ) {
		// Bits 15:14 identify the first-hit axis, bit 13 the sign,
		// and the rest store the plane's offset in quarter centimetres.
		// All labels, including the clear code, are exact in FP32.
		V3 label{};
		for ( int axis = 0; axis < 3; ++axis ) {
			const float distance = std::max( 0.f, std::max( lo[axis], -hi[axis] ) );
			label[axis] = uint32_t( ( 2 * axis + int( lo[axis] < 0 ) ) << 13 ) |
						  uint32_t( std::min( 8191.f, distance * 4 + .5f ) );
		}
		face<0>( cube, lo, hi, label );
		face<1>( cube, lo, hi, label );
		face<2>( cube, lo, hi, label );
		face<3>( cube, lo, hi, label );
		face<4>( cube, lo, hi, label );
		face<5>( cube, lo, hi, label );
	}
	void save( const Cube& cube, unsigned slot ) {
		auto* tile =
			depth.data() + ( slot / gas::Columns ) * side * width + ( slot % gas::Columns ) * gas::Faces * side;
		for ( unsigned f = 0; f < gas::Faces; ++f )
			for ( int row = 0; row < side; ++row )
				for ( int j = 0; j < lanes; ++j ) {
					auto z = cube.plane[( f * side + row ) * lanes + j];
					auto packed = __builtin_convertvector( z, simd_ushort4 );
					std::memcpy( tile + row * width + f * side + 4 * j, &packed, sizeof packed );
				}
	}
};
} // namespace orra
