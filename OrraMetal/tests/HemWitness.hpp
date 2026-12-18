#pragma once
#include "Game/Characters/Garments/ClothSurface.h"
#include "Game/Characters/Garments/Dress.hpp"
#include "tests/LegWitness.hpp"
#include <array>
#include <cstdio>

namespace orra::reachChecks {
// Follow the same material sites on every live simulation sample, with
// independent GPU observations on each flight transition and in crouch.
// No per-frame draw or action drives this data. All lengths are in cm.
struct HemWitness {
	struct Site {
		DressPin pin;
		V3 rest;
		unsigned sector;
		V3 now{}, prior{}, material{}, lastDelta{}, world{};
	};
	struct Arc {
		unsigned id = 0;
		float rigid = 1.e6f, coarse = 1.e6f, low = 1.e6f, lift = 0, fine = 0, radial = 0;
		float travel = 0, change = 0, bend = 0, world = 0;
	};
	std::vector<Site> ring[2];
	std::array<Arc, 16> arc[2];
	unsigned visits = 0, checks = 0, launches = 0, landings = 0, summits = 0, tick = 0, mask = 0;
	bool flying = false, follow = false, seeking = false;
	float maxError = 0, previousHeight = 0, peakShift = 0;
	static void require( bool b, const char* reason ) {
		if ( !b )
			throw std::runtime_error( reason );
	}
	void bind( const Mesh& mesh, const DressStudy& dress, const std::vector<unsigned>& cuts ) {
		std::vector<unsigned> slot( mesh.vertices.size(), UINT32_MAX );
		for ( unsigned i = 0; i < dress.pins.size(); ++i )
			slot.at( dress.pins[i].site ) = i;
		unsigned consumed[2]{};
		for ( unsigned id : mesh.indices ) {
			unsigned i = slot.at( id );
			if ( i == UINT32_MAX )
				continue;
			unsigned k = cuts.at( i );
			if ( k != DressStudy::Under && k != DressStudy::Skirt )
				continue;
			const unsigned s = unsigned( k == DressStudy::Under );
			const unsigned j = consumed[s]++;
			if ( j % 6 || j / 6 >= ( s ? 456u : 396u ) )
				continue;
			V3 p = mesh.vertices.at( id ).p.xyz;
			require( p.z < 40.f, "Missing lower continuous course" );
			ring[s].push_back( { dress.pins[i], p, weave::ShinSection::station( p ) } );
		}
		require( ring[0].size() == 396 && ring[1].size() == 456, "Truncated outer or inner course" );
	}
	bool step( const Rig& r, unsigned sample, float plane ) {
		require( sample == visits++, "Skipped hem simulation sample" );
		tick = sample;
		std::printf( "ShinRoot %u %.9g %.9g %.9g %.9g %.9g %.9g %.9g\n", tick, r.position.x, r.position.y,
					 r.position.z, r.yaw, r.muscles[2].x, r.muscles[2].y, plane );
		const auto yaw = simd_quaternion( r.yaw, V3{ 0, 0, 1 } );
		const auto& seat = r.bones[0];
		const auto inverse = simd_inverse( seat );
		const auto fine = r.clothField();
		auto carry = [&]( V3 p ) -> V3 { return simd_mul( seat, simd_make_float4( p, 1.f ) ).xyz; };
		bool air = r.airborne();
		bool edge = air != flying;
		if ( edge ) {
			if ( air ) {
				++launches;
				seeking = true;
			} else {
				++landings;
				seeking = false;
			}
		}
		const float rise = carry( V3{ 0, 0, 86 } ).z - plane;
		const bool summit = air && !edge && seeking && rise < previousHeight;
		if ( summit ) {
			++summits;
			seeking = false;
		}
		previousHeight = rise;
		const bool draw = edge || follow || summit;
		follow = edge;
		flying = air;
		mask = 0;
		for ( unsigned i = 0; i < 2; ++i )
			if ( LegWitness::tread( r.bones[11 + 3 * i], i, plane ) <= .16f )
				mask |= 1u << i;
		for ( unsigned s = 0; s < 2; ++s ) {
			arc[s] = {};
			auto& cells = ring[s];
			for ( auto& pt : cells ) {
				auto& a = arc[s][pt.sector];
				const V3 p = pt.rest;
				const V3 bare = carry( p ), draped = carry( clothSurface( r.skirt, p ).cm );
				const V3 posed = draped + pt.pin.read( fine ).xyz;
				const V3 siteWorld = r.position + simd_act( yaw, posed );
				const V3 delta = simd_mul( inverse, simd_make_float4( posed - bare, 0.f ) ).xyz;
				const V3 change = delta - pt.material;
				require( std::isfinite( simd_length_squared( posed ) + simd_length_squared( delta ) ),
						 "Nonfinite hem site" );
				if ( sample ) {
					a.travel = std::max( a.travel, simd_length( change ) );
					a.world = std::max( a.world, simd_distance( pt.world, siteWorld ) );
					if ( sample > 1 )
						a.change = std::max( a.change, simd_distance( change, pt.lastDelta ) );
				}
				a.rigid = std::min( a.rigid, bare.z - plane );
				a.coarse = std::min( a.coarse, draped.z - plane );
				if ( posed.z - plane < a.low ) {
					a.low = posed.z - plane;
					a.id = pt.pin.site;
					a.lift = posed.z - bare.z;
					a.fine = posed.z - draped.z;
					a.radial = simd_dot( delta.xy, simd_normalize( p.xy ) );
				}
				pt.prior = sample ? pt.now : posed;
				pt.now = posed;
				pt.material = delta;
				pt.lastDelta = change;
				pt.world = siteWorld;
			}
			for ( size_t i = 0; i < cells.size(); ++i ) {
				const auto& a = cells[i];
				const auto& b = cells[( i + 1 ) % cells.size()];
				auto& lane = arc[s][a.sector];
				const float width = simd_distance( a.rest, b.rest );
				require( width > 0, "Missing angular interval" );
				lane.bend = std::max( lane.bend, simd_distance( a.material, b.material ) / width );
			}
		}
		report( false );
		return draw;
	}
	// Raw log records extrema including the opposite sector. Consecutive
	// samples use a fixed station, never differences between moving minima.
	void report( bool detailed ) const {
		for ( unsigned s = 0; s < 2; ++s ) {
			const auto& band = arc[s];
			unsigned low = 0, shift = 0, change = 0, slope = 0;
			for ( unsigned j = 0; j < 16; ++j ) {
				const auto& a = band[j];
				require( a.id && a.low < 1.e5f, "Sector missing lower course" );
				if ( a.low < band[low].low )
					low = j;
				if ( a.travel > band[shift].travel )
					shift = j;
				if ( a.change > band[change].change )
					change = j;
				if ( a.bend > band[slope].bend )
					slope = j;
				if ( detailed )
					std::printf( "Arc %u %u %u %u %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f\n", tick, s,
								 j, a.id, a.rigid, a.coarse, a.low, a.lift, a.fine, a.radial, a.travel,
								 a.change, a.bend, a.world );
			}
			if ( !detailed ) {
				const auto& x = band[low];
				const auto& y = band[( low + 8 ) % 16];
				std::printf( "Hem %u %u %u %u %u %.5f %.5f %.5f %.5f %u %.5f %u %.5f %u %.5f\n", tick, s,
							 unsigned( flying ), mask, low, x.low, x.lift, y.low, y.lift, shift,
							 band[shift].travel, change, band[change].change, slope, band[slope].bend );
			}
		}
	}
	void check( const auto* live ) {
		++checks;
		for ( const auto& sites : ring )
			for ( const auto& p : sites ) {
				const auto& q = live[p.pin.site];
				const float a = simd_distance( p.now, q.pos.xyz ), b = simd_distance( p.prior, q.prior.xyz );
				require( a < .0005f && b < .0005f, "Hem history diverged from submitted surface" );
				maxError = std::max( { maxError, a, b } );
				peakShift = std::max( peakShift, simd_distance( p.now, q.prior.xyz ) );
			}
		report( true );
	}
	void finish( bool flight ) const {
		std::printf( "Hem summary %u states %u submissions %u launches %u peaks %u landings, error %.7f, stale "
					 "%.5f cm\n",
					 visits, checks, launches, summits, landings, maxError, peakShift );
		require( visits && checks && peakShift > .01f, "Omitted prior hem sample went unnoticed" );
		if ( flight )
			require( launches && landings == launches && !flying, "Incomplete bound flight or landing" );
	}
};
} // namespace orra::reachChecks
