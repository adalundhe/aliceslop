#pragma once
#include "Game/Characters/Locomotion/FloorReach.hpp"
#include <cstdio>
namespace orra::reachChecks {
// The cap approximates a moving curved patch. Record its influence at
// submitted sites separately from KneeSeat's exact crossed triangles.
struct UpperCheck {
	using Cap = physics::cloth::UpperContact;
	using Posed = std::array<Cap::Posed, 2>;
	struct Site {
		unsigned side, id;
		V3 rest;
	};
	std::vector<Site> rigid;
	float error = 0.f, stale = 0.f;
	unsigned frames = 0;
	static void verify( bool ok, const char* message ) {
		if ( !ok )
			throw std::runtime_error( message );
	}
	void fit( const Mesh& mesh ) {
		bool rejected = false;
		Cap box;
		try {
			box.fit( []( const auto& ) {} );
		} catch ( const std::invalid_argument& ) {
			rejected = true;
		}
		verify( rejected, "Missing fitted support accepted" );
		box.fit( []( const auto& add ) {
			for ( float x : { -3.f, 4.f } )
				for ( float y : { -2.f, 2.f } )
					for ( float z : { 0.f, 4.f } )
						add( V3{ x, y, z } );
		} );
		M4 frame = matrix_identity_float4x4;
		const auto a = box.place( frame );
		const V3 held{ 1.f, 0.f, 3.f };
		verify( std::abs( a.lift( held ) - 1.30f ) < .0001f, "Missing direct upper support" );
		verify( a.lift( V3{ 1, 0, -2 } ) == 0.f && a.lift( V3{ 1, 0, 6 } ) == 0.f &&
					a.lift( V3{ 1, 8, 2 } ) == 0.f,
				"Support activated outside the upper face" );
		frame.columns[3].y = 15.f;
		const auto b = box.place( frame );
		verify( b.lift( held ) == 0.f && b.lift( held + V3{ 0, 15, 0 } ) > 1.f,
				"Stale upper transform accepted" );
		frame.columns[0] = V4{ 1, 0, 0, 0 };
		frame.columns[1] = V4{ 0, 0, 1, 0 };
		frame.columns[2] = V4{ 0, -1, 0, 0 };
		verify( box.place( frame ).lift( V3{ 1, 12, 0 } ) == 0.f, "Side-on support raised a free panel" );
		unsigned count[2]{};
		for ( unsigned id = 0; id < mesh.vertices.size(); ++id ) {
			const auto& v = mesh.vertices[id];
			if ( ( v.uv.w != 5.f && v.uv.w != 6.f ) || v.p.w != 6.f || v.p.x < 7 || v.p.z > 8 )
				continue;
			unsigned side = unsigned( v.uv.w ) - 5;
			rigid.push_back( { side, id, v.p.xyz } );
			++count[side];
		}
		verify( count[0] && count[1], "Both rigid shoes required" );
	}
	void see( const auto* live, const auto& view ) {
		for ( const auto& s : rigid ) {
			unsigned joint = 11 + 3 * s.side;
			V4 bind = simd_make_float4( s.rest, 1.f );
			V3 now = simd_mul( view.now.bones[joint], bind ).xyz;
			V3 past = simd_mul( view.prev.bones[joint], bind ).xyz;
			const auto& p = live[s.id];
			error = std::max( { error, simd_distance( now, p.pos.xyz ), simd_distance( past, p.prior.xyz ) } );
			stale = std::max( stale, simd_distance( now, p.prior.xyz ) );
		}
		++frames;
	}
	struct Sample {
		Posed surface;
		unsigned touched[2]{};
		float shift[2]{}, coarse[2]{};
		void observe( V3 p, V3 base ) {
			for ( unsigned i = 0; i < 2; ++i ) {
				float d = surface[i].lift( p );
				touched[i] += unsigned( d > .001f );
				shift[i] = std::max( shift[i], d );
				coarse[i] = std::max( coarse[i], surface[i].lift( base ) );
			}
		}
		void report( unsigned tick, bool prior ) const {
			std::printf( "ToeSupport %u %u %u %u %.6f %.6f %.6f %.6f\n", tick, unsigned( prior ), touched[0],
						 touched[1], shift[0], shift[1], coarse[0], coarse[1] );
		}
	};
	void finish() const {
		std::printf( "ToeBinding %u %zu %.7f %.7f\n", frames, rigid.size(), error, stale );
		verify( frames && error < .001f && stale > .001f, "Rigid upper binding or history failed" );
	}
};
} // namespace orra::reachChecks
