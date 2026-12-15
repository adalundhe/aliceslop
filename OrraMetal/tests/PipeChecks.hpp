#pragma once
#include "TrimTies.hpp"
#include <cstdio>

namespace orra::pipeCheck {
// Independently resolve the planar Procrustes rotation using the
// deformed first edge as a reference. The device uses both material
// axes directly. Test the full sampled sections, including UV splits.
struct Report {
	struct Rail {
		float width, slant, height;
		unsigned first;
	};
	struct Site {
		V3 local, now{}, old{};
	};
	std::vector<unsigned> points;
	std::vector<Rail> cords;
	std::vector<Site> sites;
	unsigned measured = 0;
	float residual = 0, correction = 0;
	void prepare( const Mesh& mesh, const tailoring::TrimTies& ties, const auto& pin, size_t count ) {
		points.assign( count, UINT32_MAX );
		auto rest = [&]( unsigned id ) -> V3 { return mesh.vertices.at( id ).p.xyz; };
		for ( const auto& row : ties.rows )
			if ( row.profile == RolledPiping ) {
				const V3 a = rest( row.a ), b = rest( row.b ) - a, c = rest( row.c ) - a;
				const V3 x = simd_normalize( b ), z = simd_normalize( simd_cross( b, c ) ),
						 y = simd_cross( z, x );
				cords.push_back(
					{ simd_length( b ), simd_dot( c, x ), simd_dot( c, y ), unsigned( sites.size() ) } );
				const V3 center = ties.center( row, rest );
				for ( unsigned j = 0; j < row.count; ++j ) {
					const auto id = ties.copies[row.first + j];
					const V3 d = rest( id ) - center;
					points.at( pin.at( id ) ) = unsigned( sites.size() );
					sites.push_back( { { simd_dot( d, x ), simd_dot( d, y ), simd_dot( d, z ) } } );
				}
			}
		if ( cords.size() != 698 || sites.size() < 698 * 5 )
			throw std::invalid_argument( "Missing sewn pipe" );
	}

	struct Frame {
		V3 x, y, z, root;
		V3 carry( V3 p ) const { return root + x * p.x + y * p.y + z * p.z; }
	};
	static Frame basis( const StitchTie& row, const Rail& rest, const auto& at ) {
		const V3 a = at( row.a ), b = at( row.b ) - a, c = at( row.c ) - a;
		const auto z = simd_normalize( simd_cross( b, c ) ), u = simd_normalize( b ), v = simd_cross( z, u );
		const float ax = simd_length( b ) / rest.width;
		const float bx = ( simd_dot( c, u ) - rest.slant * ax ) / rest.height;
		const float by = simd_dot( c, v ) / rest.height;
		const float twist = std::atan2( -bx, ax + by );
		const V3 x = std::cos( twist ) * u + std::sin( twist ) * v;
		return { x, simd_cross( z, x ), z, a + row.s * b + row.t * c + row.heightCm * z };
	}

	void compare( const DressStudy& study, const auto& pin, const auto& held, const auto* erased,
				  std::span<const V4> current, std::span<const V4> previous ) {
		unsigned k = 0;
		for ( const auto& row : study.ties.rows )
			if ( row.profile == RolledPiping ) {
				auto& rail = cords.at( k++ );
				auto run = [&]( bool past, std::span<const V4> field ) {
					auto frame = [&]( bool loaded ) {
						return basis( row, rail, [&]( unsigned id ) -> V3 {
							const auto& q = loaded ? held[pin.at( id )] : erased[id];
							return past ? q.prior.xyz : q.pos.xyz;
						} );
					};
					const auto with = frame( true ), without = frame( false );
					for ( unsigned j = 0; j < row.count; ++j ) {
						const auto id = study.ties.copies.at( row.first + j );
						auto& s = sites.at( rail.first + j );
						const auto i = pin.at( id );
						const V3 a = with.carry( s.local ), b = without.carry( s.local );
						const V3 p = past ? held[i].prior.xyz : held[i].pos.xyz;
						const V3 q = past ? erased[id].prior.xyz : erased[id].pos.xyz;
						residual = std::max( { residual, simd_distance( p, a ), simd_distance( q, b ) } );
						V3 delta = a - b - study.pins[i].read( field ).xyz;
						correction = std::max( correction, simd_length( delta ) );
						( past ? s.old : s.now ) = delta;
						++measured;
					}
				};
				run( false, current );
				run( true, previous );
			}
	}
	void finish( unsigned frames ) const {
		std::printf( "Pipe %u sites and histories, placement %.6f cm, correction %.5f cm\n", measured, residual,
					 correction );
		if ( measured != 2 * frames * sites.size() || residual > .0002f || correction < .001f )
			throw std::runtime_error( "Missing piping rotation or pose" );
	}
};
} // namespace orra::pipeCheck
