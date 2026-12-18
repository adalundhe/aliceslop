#pragma once
#include "Game/Physics/FluidGravity.hpp"

namespace orra::physics::water {
// A solid cut is independent of the vertical sky test. Keep these tags
// above the four existing six-bit exposure channels, off the GPU.
inline constexpr uint32_t waveEdgeBit = 1u << 24, waveSolidBit = 1u << 28, waveCutMask = 31u << 24;
template <class Grid> uint32_t incidentCuts( const Grid& g, int x, int y ) {
	if ( !g.bank )
		return 0;
	const auto point = [&]( int u, int v ) {
		const V2 span = g.box.highCm.xy - g.box.lowCm.xy;
		return V2{ u == g.nx ? span.x : 100.f * g.dx * u, v == g.ny ? span.y : 100.f * g.dy * v };
	};
	const V2 centre = point( x, y );
	if ( g.bank->solid( centre ) )
		return waveCutMask;
	uint32_t bits = 0;
	for ( int c = 0; c < 4; ++c ) {
		const int i = x + ( c == 1 ) - ( c == 0 ), j = y + ( c == 3 ) - ( c == 2 );
		if ( i >= 0 && j >= 0 && i <= g.nx && j <= g.ny && g.bank->blocked( centre, point( i, j ) ) )
			bits |= waveEdgeBit << c;
	}
	return bits;
}

// Independent from direct air stress and precipitation. A propagating
// action density decays per unit time along the ray. The travel front
// advances even on an open span so a newly streamed overhang inherits
// the age of its incident water, and never creates another clock.
struct Incident {
	struct Mode {
		V2 frontM{}, lossPerM{};
	};
	std::array<Mode, windModes> modes{};
	template <bool initial>
	void advance( const Wind& wind, const WindBasis& basis, const FluidBox& box, const Response& fluid,
				  float depth ) {
		constexpr float range = gravityBins * gravityCoverStepM;
		for ( int axis = 0; axis < windAxes; ++axis ) {
			const int j = ( axis / 2 ) * windDirections + ( axis & 1 );
			if ( !( wind.variance[j] > 0 || wind.variance[j + 2] > 0 ) ) {
				modes[j] = modes[j + 2] = {};
				continue;
			}
			const auto w = dispersion( basis.k[axis], depth, wind.restoringGravity, box.densityKgM3, fluid );
			const float beta = fluid.windMixPerS + 2 * w.decayPerS;
			for ( int i : { j, j + 2 } ) {
				auto& m = modes[i];
				if ( !wind.variance[i] ) {
					m = {};
					continue;
				}
				const V2 direction = basis.direction[i];
				const V2 group = direction * w.groupMps + box.currentMps.xy;
				for ( unsigned a = 0; a < 2; ++a ) {
					const float toward = group[a] * ( direction[a] < 0 ? -1.f : 1.f );
					if ( toward <= 0 ) {
						m.frontM[a] = m.lossPerM[a] = 0;
						continue;
					}
					const float limit = range + fluid.windLongestM;
					m.frontM[a] = initial ? limit : std::min( limit, m.frontM[a] + SimulationTick * toward );
					m.lossPerM[a] = beta / toward;
				}
			}
		}
	}
	template <class Digest> void digest( Digest real ) const {
		for ( const auto& m : modes ) {
			real( m.frontM.x );
			real( m.frontM.y );
			real( m.lossPerM.x );
			real( m.lossPerM.y );
		}
	}
};

struct IncidentFetch {
	std::array<float, gravityBins> power{};
	void init( const Response& d, float limitM ) {
		for ( unsigned i = 1; i < gravityBins; ++i )
			power[i] = -std::expm1( -std::min( limitM, i * gravityFetchStepM ) / d.windFetchM );
	}
};

// Collapse intensity with the same directional second moment as the
// direct bank. Mean transmitted power changes, rain masks, carrier
// phases and the already filtered direct modes remain unchanged.
struct IncidentSignal {
	const Incident& travel;
	const Wind& wind;
	const WindBasis& basis;
	const IncidentFetch& fetch;
	float power( unsigned side, unsigned shadow ) const {
		if ( !shadow || !( wind.cardinal[side] > 0 ) )
			return 0;
		const float distance = shadow * gravityCoverStepM;
		const unsigned axis = side / 2u;
		const bool opposite = side & 1u;
		float sum = 0;
		for ( int i = 0; i < windModes; ++i ) {
			const float dir = basis.direction[i][axis];
			if ( !wind.variance[i] || ( ( dir < 0 ) != opposite ) )
				continue;
			const auto& m = travel.modes[i];
			if ( m.frontM[axis] <= distance )
				continue;
			const float phase =
				ramp( 0.f, 1.f, ( m.frontM[axis] - distance ) * basis.waveNumberRadM( i ) / float( fullTurn ) );
			sum += dir * dir * wind.variance[i] * phase * std::exp( -distance * m.lossPerM[axis] );
		}
		return std::min( 1.f, sum / ( wind.total * wind.cardinal[side] ) );
	}
	template <class Query> uint32_t encode( GravityFetch f, Query query ) const {
		if ( !f.shadow )
			return 0;
		unsigned result = 0;
		for ( unsigned c = 0; c < 4; ++c ) {
			if ( !f.distance( c ) || !f.covered( c ) )
				continue;
			const float v = fetch.power[f.distance( c )] * query( c, f.covered( c ) );
			result |= GravityWave::code( v ) << ( 6 * c );
		}
		return result;
	}
	uint32_t code( GravityFetch f ) const {
		return encode( f, [&]( unsigned c, unsigned i ) { return power( c, i ); } );
	}
};

// A packed reach visits many nodes at the same sheltered path length.
// Only requested side/distance pairs pay for the exponentials.
struct IncidentPage {
	static_assert( gravityBins == 128 );
	uint64_t valid[4][2]{};
	float value[4][gravityBins];
	uint32_t code( const IncidentSignal& q, GravityFetch f ) {
		return q.encode( f, [&]( unsigned c, unsigned i ) {
			auto& ready = valid[c][i >> 6u];
			const auto bit = uint64_t{ 1 } << ( i & 63u );
			if ( !( ready & bit ) ) {
				value[c][i] = q.power( c, i );
				ready |= bit;
			}
			return value[c][i];
		} );
	}
};
} // namespace orra::physics::water
