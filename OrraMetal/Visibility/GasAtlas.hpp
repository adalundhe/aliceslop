#pragma once
#include "City.hpp"
#include "GasVisibility.h"
#include <algorithm>
#include <bit>
#include <type_traits>
#include <array>
#include <cmath>
#include <cstring>
#include <stdexcept>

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
		std::vector<Block> solids;
		std::vector<Surface> shapes;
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
					shapes.emplace_back( mesh, b.opticalFirst, b.opticalCount, p.origin, bounds );
					continue;
				}
				solids.push_back( bounds );
			}
		}
		build( solids, city.lights, shapes );
	}
	void build( std::span<const Block> solids, std::span<const V4> lights ) { build( solids, lights, {} ); }

private:
	struct Surface {
		Geometry source;
		V3 offset, low, high;
		V3 support{};
		Surface( Geometry mesh, size_t first, size_t count, V3 pivot, Block bounds )
			: source( mesh ), offset( pivot ) {
			if ( first % 3 || count % 3 || !count || first > mesh.indices.size() ||
				 count > mesh.indices.size() - first )
				throw std::out_of_range( "Invalid optical surface span" );
			source.indices = mesh.indices.subspan( first, count );
			low = V3{} + INFINITY;
			high = -low;
			for ( uint32_t index : source.indices ) {
				if ( index >= mesh.vertices.size() )
					throw std::out_of_range( "Invalid optical vertex" );
				const V3 v = mesh.vertices[index].p.xyz;
				if ( !std::isfinite( simd_reduce_add( v ) ) )
					throw std::invalid_argument( "Invalid optical surface" );
				low = simd_min( low, v );
				high = simd_max( high, v );
			}
			if ( bounds.lampZ != 0 )
				support = simd_make_float3( bounds.centre.xy, bounds.lampZ );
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
		depth.assign( width * rows * gas::Side, UINT16_MAX );
		for ( size_t i = 0; i < n; ++i ) {
			const V3 lamp = lights[i].xyz;
			Cube cube;
			cube.t.fill( V4{} + float( LightReachCm ) );
			cube.plane.fill( V4{} + 65535.f );
			for ( const auto& b : solids ) {
				const V3 delta = b.centre - lamp;
				const V3 gap = simd_max( simd_abs( delta ) - b.half, V3{} );
				if ( simd_length_squared( gap ) >= LightReachCm * LightReachCm )
					continue;
				// The supporting post transmits its own light only.
				if ( b.lampZ != 0.f && b.lampZ == lamp.z && simd_all( delta.xy == 0.f ) )
					continue;
				// An embedded source has no entrance plane on this box.
				if ( simd_all( gap == 0.f ) )
					continue;
				cover( cube, delta - b.half, delta + b.half );
			}
			for ( const auto& s : shapes )
				cover( cube, planes, s, lamp );
			save( cube, unsigned( i ) );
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
		bool full() const { return data.size() >= extra * columns / 2; }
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
		const V3 edge[3] = { simd_cross( a, b ), simd_cross( b, c ), simd_cross( c, a ) };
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
			V3 ray{};
			ray[axis] = sign;
			for ( int j = y0; j <= y1; ++j ) {
				ray[v] = ( float( j ) - ( side - 1 ) * .5f ) / cone;
				for ( int i = x0; i <= x1; ++i ) {
					ray[u] = ( float( i ) - ( side - 1 ) * .5f ) / cone;
					if ( simd_dot( edge[0], ray ) < -.0001f || simd_dot( edge[1], ray ) < -.0001f ||
						 simd_dot( edge[2], ray ) < -.0001f )
						continue;
					const float denom = simd_dot( normal, ray );
					const int q = ( face * side + j ) * lanes + i / 4, k = i % 4;
					if ( denom <= 0 || d >= denom * cube.t[q][k] )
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
					cube.t[q][k] = d / denom;
					cube.plane[q][k] = float( code );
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
		for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
			const auto& a = mesh.vertices[mesh.indices[i]];
			if ( !City::opaqueForGas( a ) )
				continue;
			facet( cube, planes, bits, a.p.xyz + delta, mesh.vertices[mesh.indices[i + 1]].p.xyz + delta,
				   mesh.vertices[mesh.indices[i + 2]].p.xyz + delta );
		}
	}

	// A cell direction has one signed unit component and two slopes.
	// Side is even so every centre, including the border, has a finite
	// reciprocal. The three slab intervals share that axial distance.
	static constexpr float inv( int k ) { return cone / ( float( k ) + .5f - side / 2 ); }
	template <int D> static void face( Cube& cube, V3 lo, V3 hi, V3 label ) {
		constexpr int axis = D / 2, u = ( axis + 1 ) % 3, v = ( axis + 2 ) % 3;
		const float front = std::max( 0.f, D % 2 ? -hi[axis] : lo[axis] ), back = D % 2 ? -lo[axis] : hi[axis];
		const float span = back * float( cone + .5f ) / cone;
		if ( back <= 0 || lo[u] > span || hi[u] < -span || lo[v] > span || hi[v] < -span )
			return;
		const auto reciprocal = []() {
			std::array<V4, lanes> table;
			for ( int i = 0; i < lanes; ++i )
				table[i] = V4{ inv( 4 * i ), inv( 4 * i + 1 ), inv( 4 * i + 2 ), inv( 4 * i + 3 ) };
			return table;
		}();
		// Reuse horizontal intervals through every row.
		V4 start[lanes], end[lanes];
		for ( int i = 0; i < lanes; ++i ) {
			V4 x = reciprocal[i] * lo[u], y = reciprocal[i] * hi[u];
			start[i] = simd_max( V4{} + front, simd_min( x, y ) );
			end[i] = simd_min( V4{} + back, simd_max( x, y ) );
		}
		for ( int k = 0; k < side; ++k ) {
			const float a = lo[v] * inv( k ), b = hi[v] * inv( k );
			const float begin = std::max( front, std::min( a, b ) ), stop = std::min( back, std::max( a, b ) );
			if ( begin > stop )
				continue;
			for ( int j = 0; j < lanes; ++j ) {
				const V4 near = simd_max( start[j], V4{} + begin );
				const V4 far = simd_min( end[j], V4{} + stop );
				const auto index = ( D * side + k ) * lanes + j;
				V4& cell = cube.t[index];
				auto& surface = cube.plane[index];
				const auto hit = ( near <= far ) & ( near < cell );
				auto code = simd_select( V4{} + label[u], V4{} + label[v], near == begin );
				code = simd_select( code, V4{} + label[axis], near == front );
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
