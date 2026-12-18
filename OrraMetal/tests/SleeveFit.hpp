#pragma once
#include "Game/Characters/Nell/AxialSurface.h"
#include "Game/Characters/Nell/SkeletonBind.hpp"
#include "tests/SurfaceProbe.hpp"
#include <array>
#include <cstdio>
#include <stdexcept>
#include <vector>

namespace orra::test {
// A valid shoulder joint can still have a collapsed sleeve. Measure the
// area of the cloth on the submitted mesh around that moving joint. Sample
// both sides in the same rig, including the quiet sleeve on each offer.
class SleeveFit {
	struct Face {
		std::array<unsigned, 3> site;
		float area;
	};
	std::vector<Face> ring[2];

	static void check( bool ok, const char* message ) {
		if ( !ok )
			throw std::runtime_error( message );
	}
	static float area( V3 a, V3 b, V3 c ) { return .5f * simd_length( simd_cross( b - a, c - a ) ); }
	static void orientation( int k ) {
		const float side = k ? 1.f : -1.f;
		const auto& bind = skeleton::side( k );
		check( simd_distance( AxialSurface::armRoot( side ), bind.shoulder ) < .0001f &&
				   simd_distance( AxialSurface::armBend( side ), bind.elbow ) < .0001f,
			   "Sleeve landmarks disagree with the body palette" );
		const M4 rest = matrix_identity_float4x4;
		// A translated, turned chest and upper arm sharing one orientation
		// must keep the complete original carrier. Pitch alone never lifts a sleeve.
		M4 chest = simd_matrix4x4( simd_quaternion( 1.25f, V3{ 0, 1, 0 } ) );
		chest.columns[3] = V4{ 3, 4, -6, 1 };
		auto unchanged = [&]( M4 upper, float height ) {
			auto result = SleeveArc::carry( rest, chest, chest, upper, chest, side, height );
			for ( int j = 0; j < 4; ++j )
				check( simd_distance( result.columns[j], rest.columns[j] ) == 0,
					   "Inactive cap changed the existing deformation" );
		};
		unchanged( chest, 139.f );
		// Exercise both handednesses, including a turn close to a half
		// revolution. Omit the new rotation by comparing to a linear blend.
		for ( float arc : { 2.12f, 2.39f, 2.81f, 3.14159265f } ) {
			M4 lift = simd_matrix4x4( simd_quaternion( arc, V3{ side, 0, 0 } ) );
			lift.columns[3].xyz += bind.shoulder - SleeveArc::apply( lift, bind.shoulder );
			M4 high = simd_mul( chest, lift );
			unchanged( high, 127.f );
			M4 blend = high;
			for ( int j = 0; j < 4; ++j )
				blend.columns[j] = .5f * ( high.columns[j] + chest.columns[j] );
			auto result = SleeveArc::carry( blend, high, chest, high, chest, side, 139.f );
			check( simd_distance( SleeveArc::apply( result, bind.shoulder ),
								  SleeveArc::apply( chest, bind.shoulder ) ) < .0001f,
				   "Gather left the moving shoulder" );
			check( std::abs( simd_determinant( result ) - 1.f ) < .0001f && simd_determinant( blend ) < .4f,
				   "Cross-section collapsed or negative control did not exercise the fold" );
		}
	}

public:
	explicit SleeveFit( const Nell& hero ) {
		const auto& m = hero.mesh;
		std::vector<bool> pinned( m.vertices.size() );
		for ( const auto& pin : hero.dress->pins )
			pinned.at( pin.site ) = true;
		for ( size_t t = 0; t < m.indices.size(); t += 3 ) {
			auto a = m.indices[t], b = m.indices[t + 1], c = m.indices[t + 2];
			if ( !pinned[a] || !pinned[b] || !pinned[c] )
				continue;
			const auto &u = m.vertices[a], &v = m.vertices[b], &w = m.vertices[c];
			if ( ( u.uv.w != 1 && u.uv.w != 2 ) || v.uv.w != u.uv.w || w.uv.w != u.uv.w ||
				 std::max( { float( u.uv.z ), float( v.uv.z ), float( w.uv.z ) } ) < 0 )
				continue;
			const int k = int( u.uv.w ) - 1;
			if ( simd_distance( u.p.xyz, skeleton::side( k ).shoulder ) >= 11.f )
				continue;
			const float rest = area( u.p.xyz, v.p.xyz, w.p.xyz );
			if ( rest > .00005f )
				ring[k].push_back( { { a, b, c }, rest } );
		}
		for ( int k = 0; k < 2; ++k ) {
			check( !ring[k].empty(), "Missing registered upper sleeve" );
			orientation( k );
		}
	}
	void review( SurfaceProbe& probe, City& city, Cast& cast ) const {
		for ( int side = 0; side < 2; ++side ) {
			Rig rig;
			rig.attachEyes( probe.study );
			rig.attachDress( probe.hero.dress );
			rig.attachSettings( probe.hero.settings );
			probe.attachContact( rig );
			const auto command = PlayerIntent::bit( side ? ActionKey::GuardRight : ActionKey::GuardLeft );
			bool first = true;
			unsigned poses = 0;
			float loss[2] = {}, positive[2] = {}, areaCm[2] = {};
			for ( unsigned i = 0; i < 158; ++i ) {
				PlayerIntent cue{};
				if ( i == 24 )
					cue.pressed = command;
				if ( i >= 24 && i < 107 )
					cue.held = command;
				rig.stepTick( {}, false, city, cast, false, false, {}, false, cue );
				if ( i != 23 && i != 24 && i != 106 && i != 107 && i != 157 && i % 6 )
					continue;
				const auto before = rig.digest();
				probe.update( rig, rig.listeningSample(), first );
				first = false;
				const auto* output = probe.read();
				check( rig.digest() == before, "Observing the sleeve changed the pose" );
				for ( int k = 0; k < 2; ++k ) {
					float total = 0, collapsed = 0, reject = 0;
					for ( auto& f : ring[k] ) {
						auto p = [&]( int j ) { return output[f.site[j]].pos.xyz; };
						auto a = p( 0 ), b = p( 1 ), c = p( 2 );
						float current = area( a, b, c );
						check( std::isfinite( current ), "Nonfinite posed sleeve" );
						total += f.area;
						if ( current < f.area * .25f )
							collapsed += f.area;
						// Pull two corners in without moving the joint or
						// changing visibility. The same area test must catch it.
						if ( area( a, a + .25f * ( b - a ), a + .25f * ( c - a ) ) < f.area * .25f )
							reject += f.area;
					}
					areaCm[k] = total;
					loss[k] = std::max( loss[k], collapsed );
					positive[k] = std::max( positive[k], reject );
				}
				++poses;
			}
			for ( int k = 0; k < 2; ++k ) {
				std::printf( "Sleeve lead %d side %d poses %u triangles %zu area %.3f cm2 below quarter %.5f "
							 "compressed %.3f\n",
							 side, k, poses, ring[k].size(), areaCm[k], loss[k], positive[k] );
				check( positive[k] > .9f * areaCm[k], "Compressed sleeve was not detected" );
				// Earlier contracted caps lost 16.92 and 36.53 cm2
				// in a single pose. Retain fine local pleat compression.
				check( loss[k] < 10.f, "Submitted fabric collapsed at the shoulder" );
			}
		}
	}
};
} // namespace orra::test
