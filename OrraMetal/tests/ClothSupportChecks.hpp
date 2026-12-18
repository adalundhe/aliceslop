#pragma once
#include "Game/Characters/Garments/ClothSurface.h"
#include "Game/Characters/Nell/NellFacing.hpp"

namespace orra::reachChecks {
struct SupportCheck {
	float error = 0, absent = 0, stale = 0, derivative = 0;
	unsigned active[2]{}, peakSite = 0, peakTime = 0;
	static void verify( bool x, const char* why ) {
		if ( !x )
			throw std::runtime_error( why );
	}
	void controls() {
		V4 basis[48]{};
		const V3 q{ 23.f, 2.f, 68.f };
		const auto quiet = clothSurface( basis, q );
		const ClothSupport pad{ V3{ 18.f, 2.f, 67.f }, 7.f, simd_normalize( V3{ 1, .2f, .1f } ), 1.f };
		pad.store( basis, 2 );
		const auto live = clothSurface( basis, q );
		verify( simd_distance( live.cm, quiet.cm ) > .5f, "One live pressure slot was ignored" );
		const auto n = live.carry( V3{ 1, 0, 0 } );
		verify( simd_length( n ) > .01f && std::abs( simd_dot( n, live.dy ) ) < .0001f &&
					std::abs( simd_dot( n, live.dz ) ) < .0001f,
				"Bent material normal no longer follows its surface" );
		for ( float z : { 31.f, 35.f, 41.f, 67.f, 87.5f, 89.5f, 90.f, 92.f, 96.f, 98.5f, 100.f } ) {
			const V3 p{ q.x, q.y, z };
			auto candidate = pad;
			candidate.center.z = z - 1.f;
			candidate.store( basis, 2 );
			const auto s = clothSurface( basis, p );
			if ( z >= 90.f && z <= 92.f )
				verify( simd_distance( s.cm, p ) > .1f, "Prematurely frozen facing" );
			const V3 axes[] = { s.dx, s.dy, s.dz };
			for ( int i = 0; i < 3; ++i ) {
				V3 d{};
				d[i] = .005f;
				V3 gradient = ( clothSurface( basis, p + d ).cm - clothSurface( basis, p - d ).cm ) / .01f;
				derivative = std::max( derivative, simd_length( axes[i] - gradient ) );
			}
		}
		// Compare the cylinder, both transitions and cap slopes, including
		// the zero-lateral shoulder where the old axis was ambiguous.
		for ( float rise : { -.32f, 0.f, .21f } ) {
			const V3 normal = simd_normalize( V3{ rise, 0.f, 1.f } );
			const V3 tangent = { normal.z, 0.f, -normal.x };
			const V3 mid = { 24.f, 9.f, 69.f };
			V4 test[48]{};
			ClothSupport{ mid, 8.55f, normal, 1.f }.store( test, 0 );
			ClothSupport{ mid + 20.f * tangent, 5.f, normal, 1.f }.store( test, 1 );
			for ( float f : { -11.f, -8.55f, -6.f, 0.f, 6.f, 8.55f, 11.f } ) {
				const V3 site = mid + f * tangent + normal * 5.f + V3{ 0, 1.4f, 0 };
				const auto s = clothSurface( test, site );
				verify( simd_dot( s.cm - site, normal ) > 2.f, "Shaft support lost under knee rotation" );
				const V3 axes[] = { s.dx, s.dy, s.dz };
				for ( int k = 0; k < 3; ++k ) {
					V3 d{};
					d[k] = .005f;
					const auto w =
						( clothSurface( test, site + d ).cm - clothSurface( test, site - d ).cm ) / .01f;
					derivative = std::max( derivative, simd_length( w - axes[k] ) );
				}
			}
		}
		// Distal support on either side. Measure the taper at the
		// transition and where the cuff turns back onto the finite cap.
		for ( float side : { -1.f, 1.f } ) {
			V4 test[48]{};
			const auto n = simd_normalize( V3{ 1.f, .35f * side, -.12f } );
			const auto lower = simd_normalize( V3{ 0, 0, -1 } + n.z * n );
			const auto across = simd_cross( n, lower );
			const V3 mid{ 33.f, 16.f * side, 62.f };
			const unsigned i = side > 0.f ? 3u : 0u;
			const float span = 12.36f;
			const ClothSupport calf{ mid, 8.8f, n, 1.f };
			calf.store( test, i + 2 );
			const auto at = mid + 1.2f * span * lower + 7.6f * n;
			const auto prior = clothSurface( test, at );
			// Isolate the distal shape from a knee at the opposite end.
			ClothSupport{ mid - span * lower, 6.f, n, 1.f }.store( test, i + 1 );
			const auto now = clothSurface( test, at );
			verify( simd_dot( now.cm - prior.cm, n ) > 2.f, "Missing actual cuff reach" );
			const auto clear = mid + 45.f * across;
			verify( simd_equal( clothSurface( test, clear ).cm, clear ), "Cuff moved a free panel" );
			for ( float x : { .12f, .32f, .42f, .52f, .91f, 1.19f, 1.25f, 1.39f } ) {
				const V3 point = mid + x * span * lower + 6.5f * n + 1.2f * across;
				const auto s = clothSurface( test, point );
				const V3 axes[]{ s.dx, s.dy, s.dz };
				for ( int j = 0; j < 3; ++j ) {
					V3 step{};
					step[j] = .005f;
					const V3 d =
						( clothSurface( test, point + step ).cm - clothSurface( test, point - step ).cm ) /
						.01f;
					derivative = std::max( derivative, simd_distance( d, axes[j] ) );
				}
			}
		}
		verify( derivative < .004f, "Incorrect pressure gradient or edge transport" );
		for ( float z : { 29.f, 30.f, 100.5f, 101.4f, 102.2f } ) {
			const V3 p{ q.x, q.y, z };
			auto candidate = pad;
			candidate.center.z = z - 1.f;
			candidate.store( basis, 2 );
			verify( simd_equal( clothSurface( basis, p ).cm, p ),
					"Contact moved a locked or clear material endpoint" );
		}
	}
	// Compare the same independent wool corner under each submitted
	// history and zero fine motion. Preserve the actual bones and xyz
	// controls when substituting a wrong prior or removing the pads.
	void observe( unsigned tick, const auto& mesh, const auto& study, const auto& probe, const auto* carrier ) {
		if ( !tick ) {
			for ( unsigned k = 0; k < 48; ++k )
				verify( simd_equal( probe.neck.now.skirt[k], probe.neck.prev.skirt[k] ),
						"Cut retained stale supports" );
		}
		for ( unsigned old = 0; old < 2; ++old ) {
			const auto& current = ( old ? probe.neck.prev : probe.neck.now ).skirt;
			const auto& other = ( old ? probe.neck.now : probe.neck.prev ).skirt;
			const auto seat = ( old ? probe.view.prev : probe.view.now ).bones[0];
			V4 empty[48], mixed[48];
			for ( unsigned j = 0; j < 48; ++j ) {
				empty[j] = simd_make_float4( current[j].xyz, 0.f );
				mixed[j] = simd_make_float4( current[j].xyz, other[j].w );
			}
			for ( unsigned j = 0; j < ClothSupport::slots; ++j ) {
				const auto p = ClothSupport::at( current, j );
				verify(
					std::isfinite( p.radius + p.load + simd_length( p.center ) + simd_length( p.normal ) ) &&
						p.load >= 0.f && p.load <= 1.f &&
						( p.load == 0.f ||
						  ( p.radius > 0.f && std::abs( simd_length( p.normal ) - 1.f ) < .0001f ) ),
					"Invalid pressure history" );
			}
			float peak = 0, wrong = 0, match = 0;
			for ( unsigned r = 0; r < nellFacing::woolRows; r += 3 )
				for ( unsigned c = 0; c < nellFacing::woolColumns; c += 4 ) {
					const unsigned id =
						mesh.indices.at( study.woolIndex + 6 * ( r * nellFacing::woolColumns + c ) );
					const V3 q = mesh.vertices.at( id ).p.xyz;
					const V3 drawn = old ? carrier[id].prior.xyz : carrier[id].pos.xyz;
					auto difference = [&]( const V4* guides ) {
						const auto local = clothSurface( guides, q );
						const auto d = simd_mul( seat, simd_make_float4( local.cm, 1.f ) ).xyz;
						verify( std::isfinite( simd_length( d ) + simd_length( drawn ) ),
								"Invalid submitted warp" );
						return simd_distance( d, drawn );
					};
					match = std::max( match, difference( current ) );
					const float free = difference( empty );
					if ( free > peak ) {
						peak = free;
						if ( free > absent ) {
							peakSite = id;
							peakTime = tick;
						}
					}
					if ( old )
						wrong = std::max( wrong, difference( mixed ) );
				}
			active[old] += peak > .01f;
			error = std::max( error, match );
			absent = std::max( absent, peak );
			stale = std::max( stale, wrong );
			std::printf( "Pressure %u %u error %.7f absent %.6f prior %.6f cm\n", tick, old, match, peak,
						 wrong );
		}
	}
	void finish( bool requirePressure ) const {
		std::printf(
			"Pressure active %u/%u error %.7f cm absent %.6f prior %.6f peak %u site %u derivative %.7f\n",
			active[0], active[1], error, absent, stale, peakTime, peakSite, derivative );
		verify( error < .003f, "Submitted wool did not follow its own pressure field" );
		if ( requirePressure ) {
			verify( active[0] && active[1] && absent > error + .01f,
					"Deleting all pads did not change the folded garment" );
			verify( stale > error + .01f, "Substituting current contacts on prior wool went undetected" );
		}
	}
};
} // namespace orra::reachChecks
