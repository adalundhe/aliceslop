#pragma once

#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Resources/Generated/DriftStock.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <fstream>
#include <type_traits>
#include <span>
#include <stdexcept>
#include <utility>
#include <zlib.h>

namespace orra::environment {
// The same material UUID identifies the body, the retained water capacity
// and the two independently evaluated Maya meshes. Normal splits, material
// seams and texture seams are intentional. Never weld on position alone.
class Lamina {
public:
	using Bytes = std::span<const uint8_t>;
	struct Finish {
		uint32_t dry, relief;
		float ior, bump;
		// dry + 1 is the matching saturated pigment / roughness layer.
	};
	struct Sample {
		V3 p, n;
	};
	struct Corner {
		V2 uv;
		uint32_t finish;
	};
	struct Sheet {
		// Ray and distant passes need the same water-dependent colour
		// and cuticle as the primary material. Cache each split corner
		// in linear space once, from its own two Maya chart layers.
		struct Tint {
			V4 dry, wet;
			V4 at( float f ) const { return dry + f * ( wet - dry ); }
		};
		std::vector<Tint> tint;
		std::vector<Corner> corners;
		std::vector<uint16_t> indices;
		std::vector<Sample> frames;
		std::span<const Sample> frame( size_t k ) const {
			const size_t n = corners.size();
			if ( !n || k >= frames.size() / n )
				throw std::out_of_range( "Lamina exposure index" );
			return std::span<const Sample>( frames ).subspan( k * n, n );
		}
		struct Blend {
			std::span<const Sample> earlier, later;
			float weight;
			Sample operator[]( size_t i ) const {
				auto a = earlier[i], b = later[i];
				return { a.p + weight * ( b.p - a.p ), simd_normalize( a.n + weight * ( b.n - a.n ) ) };
			}
		};
		Blend at( float absorbed ) const {
			if ( !( absorbed >= 0.f && absorbed <= 1.f ) )
				throw std::invalid_argument( "Invalid absorbed water fraction" );
			const auto n = corners.size();
			if ( n == 0 || frames.size() < 2 * n )
				throw std::logic_error( "Missing tissue shape" );
			const size_t last = frames.size() / n - 1;
			const float key = absorbed * float( last );
			const size_t left = std::min( size_t( key ), last - 1 );
			return { frame( left ), frame( left + 1 ), key - float( left ) };
		}
	};
	struct Specimen {
		Uuid material;
		std::array<Sheet, 2> detail;
		std::vector<Finish> finishes;
	};
	const Specimen& operator[]( Uuid id ) const {
		for ( const auto& card : cards )
			if ( card.material == id )
				return card;
		throw std::out_of_range( "Unregistered tissue material" );
	}
	uint32_t resolution() const { return side; }
	uint32_t layers() const { return uint32_t( atlas.size() / ( size_t( side ) * side * 4 ) ); }
	Bytes pixels() const { return atlas; }
	Bytes layer( uint32_t k ) const {
		if ( k >= layers() )
			throw std::out_of_range( "Missing tissue chart" );
		const size_t size = size_t( side ) * side * 4;
		return pixels().subspan( k * size, size );
	}
	static Lamina read( const char* file ) {
		std::ifstream in( file, std::ios::binary | std::ios::ate );
		const auto extent = in.tellg();
		check( in.good() && extent > 0 && extent <= std::streamoff( maxFile ),
			   "Missing or invalid Maya tissue asset" );
		std::vector<uint8_t> raw( static_cast<size_t>( extent ) );
		in.seekg( 0 );
		check( bool( in.read( reinterpret_cast<char*>( raw.data() ), extent ) ), "Short tissue asset" );
		return Lamina( raw );
	}

	explicit Lamina( Bytes bytes ) {
		static_assert( std::endian::native == std::endian::little );
		check( bytes.size() <= maxFile, "Oversize tissue" );
		Stream in{ bytes };
		check( in.word() == 0x3159524f, "Expected Maya ORY1" );
		const auto count = in.word(), states = in.word();
		side = in.word();
		const auto paints = in.word(), structure = in.word(), pictures = in.word(), crc = in.word();
		check( count == resources::DriftStock::all.size() && count > 0, "Incomplete drift stock" );
		check( states >= 2 && states <= 65 && side >= 16 && side <= 2048 && std::has_single_bit( side ),
			   "Lamina dimensions" );
		check( paints >= count && paints <= 256 && size_t( structure ) + pictures == in.data.size(),
			   "Lamina section sizes" );
		check( ( size_t( paints ) * 2 + count ) * side * side * 4 == pictures, "Lamina atlas dimensions" );
		check( crc32( 0, in.data.data(), uInt( in.data.size() ) ) == crc, "Lamina checksum" );
		Stream blocks{ in.pull( structure ) };
		uint32_t slot = 0;
		for ( auto& item : cards ) {
			const auto key = blocks.get<Uuid>();
			const auto* stock = resources::DriftStock::find( key );
			check( stock, "Unknown tissue owner" );
			for ( auto& q : cards )
				check( q.material != key, "Duplicate tissue owner" );
			item.material = key;
			const auto nm = blocks.word();
			check( nm && slot + 2ull * nm + 1 <= count + 2 * paints, "Lamina chart range" );
			for ( uint32_t m = 0; m < nm; m++ ) {
				const float ior = blocks.scalar(), bump = blocks.scalar();
				check( ior > 1 && ior < 2.6f && bump > 0 && bump < 1, "Invalid tissue material response" );
				item.finishes.push_back( { slot + 2 * m, slot + 2 * nm, ior, bump } );
			}
			slot += 2 * nm + 1;
			std::vector<bool> linked( nm, false );
			for ( auto& sheet : item.detail )
				decode( blocks, sheet, states, linked );
			check( std::find( linked.begin(), linked.end(), false ) == linked.end(), "Unused tissue chart" );
			confirm( item.detail[0], stock->data );
		}
		check( slot == 2 * paints + count && blocks.data.empty(), "Unclaimed tissue records" );
		atlas.assign( in.data.begin(), in.data.end() );
		for ( const auto& q : cards )
			for ( const auto& material : q.finishes ) {
				// Alpha stores linear roughness in both pigment slices. A relief
				// chart uses the same linear channel. RGB is decoded as sRGB.
				const auto dry = layer( material.dry ), wet = layer( material.dry + 1 );
				bool responds = false;
				for ( size_t k = 3; k < dry.size(); k += 4 )
					if ( dry[k] != wet[k] ) {
						responds = true;
						break;
					}
				check( responds, "Missing tissue cuticle response" );
			}
		std::array<float, 256> decodeRGB;
		for ( size_t i = 0; i < decodeRGB.size(); i++ ) {
			const float x = float( i ) / 255.f;
			decodeRGB[i] = x <= .04045f ? x / 12.92f : std::pow( ( x + .055f ) / 1.055f, 2.4f );
		}
		for ( auto& card : cards )
			for ( auto& sheet : card.detail ) {
				sheet.tint.reserve( sheet.corners.size() );
				for ( auto corner : sheet.corners ) {
					const auto k = card.finishes[corner.finish].dry;
					sheet.tint.push_back( { sampleChart( layer( k ), corner.uv, decodeRGB ),
											sampleChart( layer( k + 1 ), corner.uv, decodeRGB ) } );
				}
			}
	}

private:
	V4 sampleChart( Bytes map, V2 uv, const std::array<float, 256>& decodeRGB ) const {
		const V2 xy = uv * float( side ) - .5f;
		const int x = int( std::floor( xy.x ) ), y = int( std::floor( xy.y ) );
		const float u = xy.x - float( x ), v = xy.y - float( y );
		auto pixel = [&]( int i, int j ) {
			int last = int( side ) - 1;
			const auto k = 4 * ( std::clamp( j, 0, last ) * int( side ) + std::clamp( i, 0, last ) );
			return V4{ decodeRGB[map[k]], decodeRGB[map[k + 1]], decodeRGB[map[k + 2]],
					   float( map[k + 3] ) / 255.f };
		};
		return ( 1 - v ) * ( ( 1 - u ) * pixel( x, y ) + u * pixel( x + 1, y ) ) +
			   v * ( ( 1 - u ) * pixel( x, y + 1 ) + u * pixel( x + 1, y + 1 ) );
	}
	static constexpr size_t maxFile = 96 * 1024 * 1024;
	static void check( bool ok, const char* reason ) {
		if ( !ok )
			throw std::runtime_error( reason );
	}
	std::array<Specimen, resources::DriftStock::all.size()> cards{};
	uint32_t side;
	std::vector<uint8_t> atlas;
	struct Stream {
		Bytes data;
		Bytes pull( size_t n ) {
			check( n <= data.size(), "Truncated tissue record" );
			auto part = data.first( n );
			data = data.subspan( n );
			return part;
		}
		template <class T> T get() {
			static_assert( std::is_trivially_copyable_v<T> );
			T out;
			std::memcpy( &out, pull( sizeof( T ) ).data(), sizeof( T ) );
			return out;
		}
		float scalar() { return get<float>(); }
		uint32_t word() { return get<uint32_t>(); }
		float component() { return get<int16_t>() * ( 1.f / 32767.f ); }
	};
	static void decode( Stream& in, Sheet& out, uint32_t states, std::vector<bool>& linked ) {
		const size_t points = in.word(), size = in.word();
		check( points > 3 && points <= 65536 && size >= 12 && size % 3 == 0 && size <= ( 1u << 20 ),
			   "Invalid tissue topology" );
		check( points * ( 12 + 18 * states ) + 2 * size <= in.data.size(), "Incomplete tissue samples" );
		out.corners.reserve( points );
		for ( size_t i = 0; i < points; i++ ) {
			float u = in.scalar(), v = in.scalar();
			const auto m = in.word();
			check( u >= 0 && u <= 1 && v >= 0 && v <= 1 && m < linked.size(), "Invalid tissue chart" );
			out.corners.push_back( { { u, v }, m } );
		}
		out.indices.reserve( size );
		std::vector<bool> used( points, false );
		for ( size_t i = 0; i < size; i += 3 ) {
			const auto a = in.get<uint16_t>(), b = in.get<uint16_t>(), c = in.get<uint16_t>();
			check( a < points && b < points && c < points && a != b && b != c && c != a,
				   "Invalid tissue triangle" );
			const auto m = out.corners[a].finish;
			check( m == out.corners[b].finish && m == out.corners[c].finish, "Split tissue slot" );
			linked[m] = true;
			used[a] = used[b] = used[c] = true;
			out.indices.insert( out.indices.end(), { a, b, c } );
		}
		check( std::find( used.begin(), used.end(), false ) == used.end(), "Orphan tissue point" );
		out.frames.reserve( points * states );
		for ( size_t i = 0; i < points * states; i++ ) {
			const V3 p{ in.scalar(), in.scalar(), in.scalar() };
			const V3 n{ in.component(), in.component(), in.component() };
			check( std::abs( p.x ) < 100 && std::abs( p.y ) < 100 && std::abs( p.z ) < 100,
				   "Invalid tissue position" );
			check( std::abs( simd_length_squared( n ) - 1 ) < .0001f, "Invalid tissue normal" );
			if ( i >= points )
				check( simd_dot( n, out.frames[i - points].n ) > 0, "Inverted tissue normal" );
			out.frames.push_back( { p, simd_normalize( n ) } );
		}
	}
	static void confirm( const Sheet& sheet, const resources::DriftStock::Data& stock ) {
		const auto shape = sheet.frame( 0 );
		auto lo = shape.front().p, hi = lo;
		for ( const auto& v : shape ) {
			lo = simd_min( lo, v.p );
			hi = simd_max( hi, v.p );
		}
		double volume = 0, plan = 0;
		const auto position = [&]( uint16_t k ) {
			auto p = shape[k].p;
			return simd_double3{ p.x, p.y, p.z };
		};
		for ( size_t i = 0; i < sheet.indices.size(); i += 3 ) {
			auto a = position( sheet.indices[i] ), b = position( sheet.indices[i + 1] ),
				 c = position( sheet.indices[i + 2] );
			auto face = simd_cross( b - a, c - a );
			volume += simd_dot( a, face ) / 6.;
			plan += std::max( 0., face.z * .5 );
		}
		check( std::abs( ( hi.x - lo.x ) - stock.lengthCm ) < .0002f &&
				   std::abs( ( hi.y - lo.y ) - stock.widthCm ) < .0002f &&
				   std::abs( plan - stock.areaCm2 ) < .0002 && std::abs( volume - stock.displacedCm3 ) < .0002,
			   "Maya geometry and liquid stock disagree" );
	}
};
} // namespace orra::environment
