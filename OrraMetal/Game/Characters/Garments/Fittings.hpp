#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Resources/Generated/Fittings.hpp"
#include <algorithm>
#include <utility>
#include <array>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <zlib.h>

namespace orra::foundry {
using Design = Resource<resources::Fittings::Data>;
struct Point {
	float x, y, z;
	int16_t nx, ny, nz;
	uint16_t finish;
	__fp16 r, g, b, emission;
	float roughness;
};
static_assert( sizeof( Point ) == 32 );
struct Part {
	uint32_t end = 0, count = 0;
};
class Library {
	struct Fitting {
		const Design* base = nullptr;
		Mesh mesh;
		std::array<Part, 9> parts{};
	};
	std::array<Fitting, resources::Fittings::all.size()> pieces{};

	// Fit one planar chart per geometric face. An interpolated shading
	// normal can cross an axis boundary halfway around a turned lip.
	// Split only the vertices actually shared between two projections.
	// This runs once per immutable design before worker access.
	static void chart( Fitting& piece ) {
		auto& mesh = piece.mesh;
		const auto points = std::move( mesh.vertices );
		std::vector<std::array<uint32_t, 3>> projected( points.size() );
		std::vector<uint8_t> planes( mesh.indices.size() );
		for ( size_t k = 0; k < mesh.indices.size(); k += 3 ) {
			const auto& a = points[mesh.indices[k]];
			const auto& b = points[mesh.indices[k + 1]];
			const auto& c = points[mesh.indices[k + 2]];
			if ( a.p.w != b.p.w || a.p.w != c.p.w )
				throw std::runtime_error( "Mixed foundry materials on one face" );
			const V3 area = simd_abs( simd_cross( b.p.xyz - a.p.xyz, c.p.xyz - a.p.xyz ) );
			if ( !( simd_length_squared( area ) > 1.e-12f ) )
				throw std::runtime_error( "Collapsed foundry material frame" );
			const auto plane = a.p.w == 40 || a.p.w == 45			  ? 2u
							   : area.z >= std::max( area.x, area.y ) ? 2u
							   : area.y >= area.x					  ? 1u
																	  : 0u;
			for ( auto j : { k, k + 1, k + 2 } ) {
				planes[j] = uint8_t( plane );
				projected[mesh.indices[j]][plane] = 1;
			}
		}
		piece.parts = {};
		mesh.vertices.clear();
		mesh.vertices.reserve( points.size() );
		for ( size_t i = 0; i < points.size(); ++i ) {
			auto v = points[i];
			const auto group = unsigned( v.uv.z );
			if ( projected[i] == std::array<uint32_t, 3>{} )
				throw std::runtime_error( "Orphan foundry vertex" );
			for ( unsigned plane = 0; plane < 3; ++plane ) {
				auto& copy = projected[i][plane];
				if ( !copy )
					continue;
				copy = uint32_t( mesh.vertices.size() );
				if ( group ) {
					auto& part = piece.parts[group];
					part.end = copy + 1;
					++part.count;
				}
				v.uv.xy = .01f * ( plane == 0 ? v.p.yz : plane == 1 ? v.p.xz : v.p.xy );
				mesh.vertices.push_back( v );
			}
		}
		for ( size_t k = 0; k < mesh.indices.size(); ++k ) {
			auto& index = mesh.indices[k];
			index = projected[index][planes[k]];
		}
	}

public:
	static constexpr auto path = "Art/Foundry/Fittings.orra";
	explicit Library( std::istream& file ) {
		auto require = []( bool ok ) {
			if ( !ok )
				throw std::runtime_error( "Missing, stale or corrupt foundry library" );
		};
		auto read = [&]( void* p, size_t n ) { require( bool( file.read( static_cast<char*>( p ), n ) ) ); };
		uint32_t magic, count;
		read( &magic, 4 );
		read( &count, 4 );
		require( magic == 0x324e524f && count == pieces.size() );
		for ( auto& piece : pieces ) {
			Uuid id{};
			read( id.bytes.data(), 16 );
			piece.base = resources::Fittings::find( id );
			require( piece.base && piece.base == &resources::Fittings::all[&piece - pieces.data()] );
			const auto& spec = piece.base->data;
			require( spec.vertices && spec.vertices <= UINT16_MAX && spec.indices && spec.indices % 3 == 0 &&
					 spec.indices < 1000000 );
			std::vector<Point> points( spec.vertices );
			std::vector<uint16_t> corners( spec.indices );
			read( points.data(), points.size() * sizeof( Point ) );
			read( corners.data(), corners.size() * sizeof( uint16_t ) );
			auto crc =
				crc32( 0, reinterpret_cast<const Bytef*>( points.data() ), spec.vertices * sizeof( Point ) );
			crc = crc32( crc, reinterpret_cast<const Bytef*>( corners.data() ),
						 spec.indices * sizeof( uint16_t ) );
			require( crc == spec.crc );
			auto& m = piece.mesh;
			m.vertices.reserve( points.size() );
			for ( const auto& a : points ) {
				V3 p{ a.x, a.y, a.z }, n = V3{ float( a.nx ), float( a.ny ), float( a.nz ) } / 32767.f;
				V4 c{ a.r, a.g, a.b, a.emission };
				const unsigned group = a.finish >> 8;
				const unsigned label = a.finish & 255;
				require( group < piece.parts.size() &&
						 ( !group || ( ( label == 40 || label == 44 ) && a.emission == 0 ) ) );
				if ( group ) {
					auto& part = piece.parts[group];
					require( !part.count || part.end == m.vertices.size() );
					part.end = uint32_t( m.vertices.size() ) + 1;
					++part.count;
				}
				require( simd_reduce_max( simd_abs( p ) ) < 600 &&
						 std::abs( simd_length_squared( n ) - 1 ) < .001f && label >= 40 && label <= 47 &&
						 label != 41 && a.roughness >= 0 && a.roughness <= 1 && simd_reduce_min( c ) >= 0 &&
						 simd_reduce_max( c.xyz ) <= 1 && c.w <= 16 &&
						 std::isfinite( simd_reduce_add( c ) + simd_reduce_add( p ) ) );
				m.vertices.push_back( { simd_make_float4( p, float( label ) ),
										simd_make_float4( simd_normalize( n ), a.roughness ),
										c,
										{ 0, 0, float( group ), 0 } } );
			}
			m.indices.reserve( corners.size() );
			for ( auto i : corners ) {
				require( i < spec.vertices );
				if ( m.indices.size() % 3 )
					require( m.vertices[i].uv.z == m.vertices[m.indices.back()].uv.z );
				m.indices.push_back( i );
			}
			chart( piece );
		}
		require( file.peek() == std::char_traits<char>::eof() );
	}
	const Part& part( const Design& shape, unsigned group ) const {
		const auto* exact = resources::Fittings::find( shape.uuid );
		if ( !exact )
			throw std::invalid_argument( "Unknown part family" );
		return pieces.at( exact - resources::Fittings::all.data() ).parts.at( group );
	}
	const Mesh& lookup( const Design& shape ) const {
		auto* exact = resources::Fittings::find( shape.uuid );
		if ( !exact )
			throw std::invalid_argument( "Unknown foundry design" );
		return pieces.at( exact - resources::Fittings::all.data() ).mesh;
	}
};
inline const Library& library() {
	static const Library once = [] {
		std::ifstream file( Library::path, std::ios::binary );
		return Library( file );
	}();
	return once;
}
} // namespace orra::foundry
