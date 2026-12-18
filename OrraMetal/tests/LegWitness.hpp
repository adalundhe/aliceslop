#pragma once
#include "Game/Characters/Garments/Dress.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Characters/Garments/Sole.hpp"
#include <array>
#include <cstdio>

namespace orra::reachChecks {
// Label supports from both the boot's authored sole hull and the actual
// rendered outsole. A contact is not a measured force. Keep ambiguity
// when support switches under two low feet, or the two surfaces differ.
struct LegWitness {
	struct Side {
		V3 knee{}, ankle{};
		float hull = 1.e6f, surface = 1.e6f;
		float low = 1.e6f, distance = 1.e6f, lift = 0, peak = 0;
		unsigned count = 0, pin = 0, below = 0;
		bool down() const { return hull <= .16f && surface <= .16f; }
		bool raised() const { return hull > .16f && surface > .16f; }
		float distance2( V3 p ) const {
			const V3 d = knee - ankle;
			float u = std::clamp( simd_dot( p - ankle, d ) / simd_length_squared( d ), 0.f, 1.f );
			return simd_length_squared( p - ( ankle + u * d ) );
		}
	};
	std::vector<unsigned> bootSites[2];
	unsigned states[4]{}, split[2]{}, disagreement = 0;
	bool requested[2]{};
	void bind( const Mesh& mesh ) {
		for ( unsigned id = 0; id < mesh.vertices.size(); ++id ) {
			const auto& v = mesh.vertices[id];
			if ( ( v.uv.w == 5.f || v.uv.w == 6.f ) && v.p.z < 2.f )
				bootSites[int( v.uv.w ) - 5].push_back( id );
		}
		if ( bootSites[0].empty() || bootSites[1].empty() )
			throw std::invalid_argument( "Missing final outsole" );
	}
	static float tread( const M4& bone, unsigned i, float floorCm ) {
		float minimum = 1.e6f;
		for ( auto& p : boot::tread ) {
			auto q = simd_mul( bone, V4{ float( p.x ), i ? p.right : p.left, float( p.z ), 1 } );
			minimum = std::min( minimum, q.z - floorCm );
		}
		return minimum;
	}
	// Include a discriminating high swing on each side, even if the
	// regular observation cadence falls entirely in double support.
	bool needs( const Rig& r, float plane ) {
		for ( unsigned i = 0; i < 2; ++i )
			if ( !requested[i] && !split[i] && tread( r.bones[11 + 3 * i], i, plane ) < .16f &&
				 tread( r.bones[14 - 3 * i], 1 - i, plane ) > .5f ) {
				requested[i] = true;
				return true;
			}
		return false;
	}
	struct Phase {
		Side side[2];
		void cotton( unsigned id, V3 p, V3 base, float plane ) {
			const auto a = side[0].distance2( p ), b = side[1].distance2( p );
			auto& s = side[unsigned( b < a )];
			++s.count;
			s.distance = std::min( s.distance, std::min( a, b ) );
			s.below += unsigned( p.z - plane < -.01f );
			s.peak = std::max( s.peak, simd_distance( p, base ) );
			if ( p.z - plane < s.low ) {
				s.low = p.z - plane;
				s.pin = id;
				s.lift = p.z - base.z;
			}
		}
	};
	Phase inspect( const auto& frame, const auto* live, float plane, bool past ) const {
		Phase trace;
		for ( unsigned i = 0; i < 2; ++i ) {
			auto& s = trace.side[i];
			const float y = i ? 8.8f : -8.8f;
			s.knee = simd_mul( frame.bones[10 + 3 * i], V4{ 1.2f, y, 49.3f, 1 } ).xyz;
			s.ankle = simd_mul( frame.bones[11 + 3 * i], V4{ -.8f, y, 10, 1 } ).xyz;
			s.hull = tread( frame.bones[11 + 3 * i], i, plane );
			for ( unsigned k : bootSites[i] ) {
				float gap = ( past ? live[k].prior.z : live[k].pos.z ) - plane;
				s.surface = std::min( s.surface, gap );
			}
		}
		return trace;
	}
	void report( unsigned tick, const Phase& trace, bool past ) {
		const auto& pair = trace.side;
		unsigned mask = unsigned( pair[0].down() ) | ( unsigned( pair[1].down() ) << 1 );
		++states[mask];
		for ( unsigned i = 0; i < 2; ++i ) {
			const auto& s = pair[i];
			const auto& other = pair[1 - i];
			bool single = s.down() && other.raised();
			split[i] += unsigned( single );
			disagreement += unsigned( !s.raised() && !s.down() );
			const char* role = single						? "support"
							   : s.raised() && other.down() ? "free"
							   : mask == 3					? "both"
															: "uncertain";
			if ( !s.count || !std::isfinite( s.distance + s.low + s.hull + s.surface + s.peak ) )
				throw std::runtime_error( "Incomplete lower-leg coverage" );
			std::printf( "CottonLeg %u %s %c %s tread %.4f sole %.4f calf-axis %.3f low %.4f lift %.4f max "
						 "%.4f site %u below %u of %u\n",
						 tick, past ? "prior" : "now", i ? 'R' : 'L', role, s.hull, s.surface,
						 std::sqrt( s.distance ), s.low, s.lift, s.peak, s.pin, s.below, s.count );
		}
	}
	void finish() const {
		std::printf( "CottonLeg summary single L/R %u %u, joint %u, conflicting hull/sole roles %u\n", split[0],
					 split[1], states[3], disagreement );
		if ( !split[0] || !split[1] || !states[3] )
			throw std::runtime_error( "Missing supporting or free-leg controls" );
	}
};
} // namespace orra::reachChecks
