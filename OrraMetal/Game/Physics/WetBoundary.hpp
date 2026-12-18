#pragma once
#include "Game/Physics/FluidMargin.h"
#include "Resources/Generated/Waterline.hpp"
#include "Engine/Physics/Rigid/Types.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <vector>
#include <bit>

namespace orra::physics::water {
// A fully located cross section of a fixed solid. The input uses
// simulation cm. Packed records are relative to this liquid box.
using WetProfile = Resource<resources::Waterline::Data>;
struct Skin {
	uint64_t reach, owner;
	V3 a, b, topA, topB;
	const WetProfile* material;
};
struct WetBoundary {
	static constexpr size_t maxCells = 65535, maxPairs = 65535, maxFaces = 4096;
	static constexpr size_t wordBudget = ( maxCells + 3 ) / 4 + ( maxPairs + 3 ) / 4 + 4 * maxFaces + 256;
	struct Address {
		uint16_t index, face;
	};
	std::vector<V4> packet;
	uint64_t digest = 14695981039346656037ull;
	unsigned record{}, table{}, pairs{}, faces{};

	// Coverage is solved on immutable rest-plane segments, independently
	// of the overhead rainfall masks. Each edge is tested as a segment,
	// including piles narrower than a cell. A lone quay return blocks
	// transport across it. Only a closed oriented skin encloses a solid.
	struct Edge {
		V2 a, b;
	};
	struct Island {
		V2 low, high;
		unsigned start, end;
		bool closed;
	};
	std::vector<Edge> lines;
	// Signed wetted sections and their authored solids in exactly the
	// same canonical order as lines, including clipped and tapered skins.
	// The local origin is (low.x,low.y,high.z), in cm, not a world point.
	std::vector<Skin> facets;
	std::vector<uint64_t> owners;
	std::vector<Island> groups;
	static double orient( V2 a, V2 b, V2 c ) {
		return ( double( b.x ) - a.x ) * ( double( c.y ) - a.y ) -
			   ( double( b.y ) - a.y ) * ( double( c.x ) - a.x );
	}
	bool solid( V2 point ) const noexcept {
		for ( const Island& group : groups ) {
			if ( simd_any( point < group.low ) || simd_any( point > group.high ) )
				continue;
			int winding = 0;
			for ( auto n = group.start; n < group.end; ++n ) {
				const auto [a, b] = lines[n];
				double side = orient( a, b, point );
				if ( side == 0. && simd_all( point >= simd_min( a, b ) ) &&
					 simd_all( point <= simd_max( a, b ) ) )
					return true;
				if ( a.y <= point.y && b.y > point.y && side > 0. )
					++winding;
				if ( b.y <= point.y && a.y > point.y && side < 0. )
					--winding;
			}
			if ( group.closed && winding != 0 )
				return true;
		}
		return false;
	}
	bool blocked( V2 p, V2 q ) const noexcept {
		const V2 lo = simd_min( p, q ), hi = simd_max( p, q );
		for ( const Island& group : groups ) {
			if ( simd_any( hi < group.low ) || simd_any( lo > group.high ) )
				continue;
			for ( auto n = group.start; n < group.end; ++n ) {
				const auto [a, b] = lines[n];
				if ( simd_any( hi < simd_min( a, b ) ) || simd_any( lo > simd_max( a, b ) ) )
					continue;
				if ( orient( a, b, p ) * orient( a, b, q ) <= 0. &&
					 orient( p, q, a ) * orient( p, q, b ) <= 0. )
					return true;
			}
		}
		// Both ends could be inside a broad closed hull without crossing
		// the skin. A single endpoint suffices after the segment test.
		return solid( p );
	}
	void mapSolids( const std::vector<Skin>& local ) {
		std::vector<V2> first, last;
		for ( size_t i = 0; i < local.size(); ) {
			unsigned start = unsigned( lines.size() );
			V2 lo = { INFINITY, INFINITY }, hi = -lo;
			uint64_t id = local[i].owner;
			first.clear();
			last.clear();
			do {
				const auto& s = local[i++];
				float u = -s.a.z / ( s.topA.z - s.a.z ), v = -s.b.z / ( s.topB.z - s.b.z );
				if ( ( u < 0 && v < 0 ) || ( u > 1 && v > 1 ) )
					continue;
				V2 a = s.a.xy + std::clamp( u, 0.f, 1.f ) * ( s.topA.xy - s.a.xy );
				V2 b = s.b.xy + std::clamp( v, 0.f, 1.f ) * ( s.topB.xy - s.b.xy );
				if ( !( simd_length_squared( b - a ) > 1.e-8f ) )
					throw std::invalid_argument( "Collapsed wetted cross-section" );
				lo = simd_min( lo, simd_min( a, b ) );
				hi = simd_max( hi, simd_max( a, b ) );
				lines.push_back( { a, b } );
				facets.push_back( s );
				owners.push_back( s.owner );
				first.push_back( a );
				last.push_back( b );
			} while ( i < local.size() && local[i].owner == id );
			if ( start == lines.size() )
				continue;
			auto order = []( V2 a, V2 b ) { return a.x != b.x ? a.x < b.x : a.y < b.y; };
			std::sort( first.begin(), first.end(), order );
			std::sort( last.begin(), last.end(), order );
			bool closed = first.size() >= 3;
			for ( size_t k = 0; k < first.size(); ++k )
				if ( simd_length_squared( first[k] - last[k] ) > 1.e-5f )
					closed = false;
			groups.push_back( { lo, hi, start, unsigned( lines.size() ), closed } );
		}
	}
	void hash( uint64_t word ) { digest = ( digest ^ word ) * 1099511628211ull; }
	static constexpr unsigned words( unsigned laneCount ) { return ( laneCount + 3 ) / 4; }
	V4 header( size_t start, float capillaryCm ) const {
		return { float( start ), float( start + table ), float( start + record ), capillaryCm };
	}
	static std::shared_ptr<const WetBoundary> fit( std::span<const Skin> sections, const FluidBox& volume,
												   unsigned nx, unsigned ny ) {
		auto chart = std::make_shared<WetBoundary>();
		if ( nx == 0 || ny == 0 || nx * ny > maxCells )
			throw std::length_error( "Invalid hydraulic margin extent" );
		const V3 origin = { volume.lowCm.x, volume.lowCm.y, volume.highCm.z };
		const V2 pitch = ( volume.highCm.xy - volume.lowCm.xy ) / V2{ float( nx ), float( ny ) };
		std::vector<Skin> local;
		for ( const auto& s : sections )
			if ( s.reach == volume.id )
				local.push_back( s );
		if ( local.empty() )
			return {};
		for ( auto& s : local ) {
			if ( !( s.owner && s.material && s.topA.z > s.a.z && s.topB.z > s.b.z &&
					simd_length_squared( s.a ) < 1.e15f && simd_length_squared( s.topA ) < 1.e15f &&
					simd_length_squared( s.b ) < 1.e15f && simd_length_squared( s.topB ) < 1.e15f ) )
				throw std::invalid_argument( "Invalid waterline face" );
			s.a -= origin;
			s.b -= origin;
			s.topA -= origin;
			s.topB -= origin;
		}
		auto compare = []( V3 a, V3 b ) {
			for ( int i = 0; i < 3; ++i )
				if ( a[i] != b[i] )
					return a[i] < b[i];
			return false;
		};
		std::sort( local.begin(), local.end(), [&]( const Skin& a, const Skin& b ) {
			if ( a.owner != b.owner )
				return a.owner < b.owner;
			if ( simd_any( a.a != b.a ) )
				return compare( a.a, b.a );
			if ( simd_any( a.b != b.b ) )
				return compare( a.b, b.b );
			if ( simd_any( a.topA != b.topA ) )
				return compare( a.topA, b.topA );
			if ( simd_any( a.topB != b.topB ) )
				return compare( a.topB, b.topB );
			return a.material->uuid < b.material->uuid;
		} );
		chart->mapSolids( local );
		std::vector<Address> addresses;
		std::vector<V4> records;
		const V2 last = { float( nx - 1 ), float( ny - 1 ) };
		for ( auto& s : local ) {
			const auto& profile = s.material->data;
			const float width = profile.transportWidthCm;
			if ( !( profile.contactDegrees >= 25 && profile.contactDegrees <= 155 && width >= 1 &&
					width <= 100 ) )
				throw std::logic_error( "Unsupported bank material" );
			if ( chart->faces >= maxFaces )
				throw std::length_error( "Too many wetted faces" );
			const auto db = s.topB - s.b, da = s.topA - s.a;
			const auto index = uint16_t( chart->faces++ );
			chart->hash( s.owner );
			const float u =
				std::tan( ( 90.f - profile.contactDegrees ) * ( std::numbers::pi_v<float> / 720.f ) );
			records.push_back( V4{ s.a.x, s.a.y, s.b.x, s.b.y } );
			records.push_back( V4{ da.x, da.y, db.x, db.y } );
			records.push_back( V4{ s.a.z, s.b.z, 1.f / da.z, 1.f / db.z } );
			records.push_back( V4{ u, width, 0, 0 } );
			const V2 rawLow = simd_min( simd_min( s.a.xy, s.topA.xy ), simd_min( s.b.xy, s.topB.xy ) ) - width;
			const V2 rawHigh = simd_max( simd_max( s.a.xy, s.topA.xy ), simd_max( s.b.xy, s.topB.xy ) ) + width;
			const V2 low = simd_clamp( rawLow / pitch, V2{}, last );
			const V2 high = simd_clamp( rawHigh / pitch, V2{}, last );
			for ( unsigned y = unsigned( low.y ); y <= unsigned( high.y ); ++y )
				for ( unsigned x = unsigned( low.x ); x <= unsigned( high.x ); ++x ) {
					if ( addresses.size() == maxPairs )
						throw std::length_error( "Waterline candidate limit" );
					addresses.push_back( { uint16_t( y * nx + x ), index } );
				}
		}
		std::sort( addresses.begin(), addresses.end(), []( Address a, Address b ) {
			return a.index < b.index || ( a.index == b.index && a.face < b.face );
		} );
		chart->pairs = unsigned( addresses.size() );
		chart->table = words( nx * ny );
		chart->record = chart->table + words( chart->pairs );
		auto& data = chart->packet;
		data.assign( chart->record, V4{} );
		for ( unsigned i = 0; i < chart->pairs; ) {
			unsigned first = i, cell = addresses[i].index;
			do {
				data[chart->table + ( i >> 2 )][i & 3] = float( addresses[i].face );
				++i;
			} while ( i < chart->pairs && addresses[i].index == cell );
			if ( i - first > 255 )
				throw std::length_error( "Saturated waterline span" );
			data[cell >> 2][cell & 3] = float( ( first << 8 ) | ( i - first ) );
		}
		data.insert( data.end(), records.begin(), records.end() );
		for ( const V4& w : data )
			for ( int j = 0; j < 4; ++j )
				chart->hash( std::bit_cast<uint32_t>( float( w[j] ) ) );
		return chart;
	}
};
} // namespace orra::physics::water
