#pragma once
#include "Game/Physics/RainPath.h"
#include "Game/Physics/Shelter.hpp"
#include <array>
#include <bit>
#include <limits>
#include <vector>
namespace orra::physics::rain_path {
// Build once on publication from the same panels and boundaries as
// physical contacts. Keep no references into the streamed city cache.
class Atlas {
	std::vector<V4> words;
	uint64_t stamp{};
	struct Face {
		V4 bounds, centre, axes, flags;
		float highZ() const {
			if ( flags.z > 2.5f )
				return flags.y;
			return centre.z + std::max( 0.f, flags.x ) + std::max( 0.f, flags.y );
		}
		template <class F> void each( const F& fn ) const {
			const float pad = centre.w + .05f;
			const int x0 = cell( bounds.x - pad ), x1 = cell( bounds.z + pad );
			const int y0 = cell( bounds.y - pad ), y1 = cell( bounds.w + pad );
			for ( int y = y0; y <= y1; ++y )
				for ( int x = x0; x <= x1; ++x )
					fn( unsigned( 1 + y * side + x ) );
		}
	};

	static uint64_t extend( uint64_t hash, std::span<const V4> rows ) {
		for ( const auto& w : rows )
			for ( int i = 0; i < 4; ++i )
				hash = ( hash ^ std::bit_cast<uint32_t>( float( w[i] ) ) ) * 0x100000001b3ULL;
		return hash;
	}
	struct Slot {
		uint64_t id;
		V3 pivot;
	};
	std::vector<Slot> attached;
	size_t moving{};
	uint64_t baseStamp{};
	static Face hinged( const Collider& box ) {
		const V4 q = box.rotation;
		if ( box.shape.kind != Geometry::Box || q.y != 0 || q.z != 0 ||
			 !( std::abs( simd_length_squared( q ) - 1.f ) < 1.e-5f ) )
			throw std::logic_error( "Invalid hinged weather contact" );
		const V3 pivot = box.positionCm - box.pivotArmCm, h = box.shape.halfCm;
		const float arc = simd_length( box.pivotArmCm.yz ) + simd_length( h.yz ) + .025f;
		const float dx = h.x + .025f;
		return { { box.positionCm.x - dx, pivot.y - arc, box.positionCm.x + dx, pivot.y + arc },
				 simd_make_float4( box.positionCm, 0.f ),
				 simd_make_float4( h, 1.f - 2.f * q.x * q.x ),
				 { pivot.z - arc, pivot.z + arc, 4.f, q.x == 0.f ? 0.f : 2.f * q.x * q.w } };
	}
	void finish() {
		stamp = extend( baseStamp, page().subspan( moving ) );
		if ( !stamp )
			stamp = 1;
	}

public:
	// Geometry and pose are separate revisions. No cell memberships
	// or stationary payloads change as a plate swings.
	uint64_t staticKey() const { return baseStamp; }
	size_t fixedWords() const { return moving; }
	void swing( std::span<const Collider> plates ) {
		if ( plates.size() != attached.size() )
			throw std::logic_error( "Lost moving rain surface" );
		size_t row = moving;
		for ( size_t i = 0; i < attached.size(); ++i, row += stride ) {
			const auto& p = plates[i];
			const Face f = hinged( p );
			if ( p.id != attached[i].id || simd_any( f.axes.xyz != words[row + 2].xyz ) ||
				 simd_distance( attached[i].pivot, p.positionCm - p.pivotArmCm ) > .01f )
				throw std::logic_error( "Moving rain topology needs publication" );
			words[row + 1] = f.centre;
			words[row + 2].w = f.axes.w;
			words[row + 3].w = f.flags.w;
		}
		finish();
	}
	void publish( const Shelter& screens, std::span<const Collider> solids,
				  std::span<const Collider> plates = {} ) {
		std::vector<Face> faces;
		faces.reserve( screens.size() + solids.size() );
		screens.forEach( [&]( const auto& p ) {
			faces.push_back( { { p.low.x, p.low.y, p.high.x, p.high.y },
							   simd_make_float4( p.centre, p.radius ),
							   { p.u.x, p.u.y, p.v.x, p.v.y },
							   { p.rise.x, p.rise.y, p.pitched ? ( p.triangle ? 2.f : 1.f ) : 0.f, 0.f } } );
		} );
		for ( const auto& obstacle : solids ) {
			if ( obstacle.shape.kind != Geometry::Box || simd_any( obstacle.rotation != identity ) )
				throw std::logic_error( "Non-axis-aligned weather volume needs oriented intersection" );
			const auto lo = obstacle.positionCm - obstacle.shape.halfCm;
			const auto hi = obstacle.positionCm + obstacle.shape.halfCm;
			faces.push_back( { { lo.x, lo.y, hi.x, hi.y }, {}, {}, { lo.z, hi.z, 3.f, 0.f } } );
		}
		attached.clear();
		for ( const auto& plate : plates ) {
			attached.push_back( { plate.id, plate.positionCm - plate.pivotArmCm } );
			faces.push_back( hinged( plate ) );
		}
		static constexpr unsigned header = 1 + side * side;
		words.assign( header, V4{ 0, 0, -std::numeric_limits<float>::max(), 0 } );
		words[0] = { screens.base(), float( faces.size() ), 0, 0 };
		for ( auto& f : faces )
			f.each( [&]( unsigned i ) {
				words[i].y += 1.f;
				words[i].z = std::max( words[i].z, f.highZ() + .01f );
			} );
		size_t at = header * 4;
		for ( unsigned i = 1; i < header; ++i ) {
			const auto count = unsigned( words[i].y );
			words[i].x = words[i].y = float( at );
			at += count;
		}
		const auto start = ( at + 3 ) / 4;
		if ( at >= 1u << 24 || start + faces.size() * stride >= 1u << 24 )
			throw std::length_error( "Weather boundary index capacity" );
		words.resize( start + faces.size() * stride, V4{} );
		unsigned row = unsigned( start );
		for ( auto& f : faces ) {
			f.each( [&]( unsigned i ) {
				auto link = unsigned( words[i].y );
				words[i].y += 1;
				words[link >> 2][link & 3u] = float( row );
			} );
			words[row++] = f.bounds;
			words[row++] = f.centre;
			words[row++] = f.axes;
			words[row++] = f.flags;
		}
		moving = words.size() - plates.size() * stride;
		baseStamp = extend( 0xcbf29ce484222325ULL, page().first( moving ) );
		finish();
	}
	uint64_t revision() const { return stamp; }
	std::span<const V4> page() const { return words; }
	float first( V3 a, V3 b, bool fromSky = true ) const {
		if ( words.empty() )
			throw std::logic_error( "Weather path before publication" );
		return trace( words.data(), a, b, fromSky );
	}
};
} // namespace orra::physics::rain_path
