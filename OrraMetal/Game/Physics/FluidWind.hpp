#pragma once
#include "Game/Physics/FluidLoad.hpp"
#include "Game/Physics/FluidFilter.h"

namespace orra::physics {
namespace water {
inline constexpr int windBands = 4, windDirections = 4;
inline constexpr int windModes = windBands * windDirections;
inline constexpr int windAxes = 2 * windBands;
static_assert( windDirections == 4 );
inline constexpr double fullTurn = 2. * std::numbers::pi;
inline float ramp( float a, float b, float x ) {
	const float t = std::clamp( ( x - a ) / ( b - a ), 0.f, 1.f );
	return t * t * ( 3.f - 2.f * t );
}

// A fixed spatial basis keeps the phase at every world point continuous
// while air turns. Projecting onto the positive axes of each rotated
// orthonormal frame splits a band's budget without creating energy.
struct WindBasis {
	std::array<float, windAxes> k{};
	std::array<V2, windModes> direction{};
	void init( const Response& d ) {
		for ( int b = 0; b < windBands; ++b ) {
			// Equal intrinsic frequencies on orthogonal axes lock the
			// interference envelope to the world. Place one wave in each
			// half of the logarithmic band, reversing their angular order
			// in adjacent bands to balance the directional moments.
			for ( int a = 0; a < 2; ++a ) {
				const float shift = ( ( a ^ b ) & 1 ) ? .25f : -.25f;
				const float u = std::clamp( ( b + shift ) / ( windBands - 1 ), 0.f, 1.f );
				const float lambda = d.windShortestM * std::pow( d.windLongestM / d.windShortestM, u );
				k[2 * b + a] = float( fullTurn ) / lambda;
			}
			const float angle = float( fullTurn * ( b + .5 ) / ( windDirections * windBands ) );
			const float c = std::cos( angle ), s = std::sin( angle );
			direction[4 * b] = { c, s };
			direction[4 * b + 1] = { -s, c };
			direction[4 * b + 2] = { -c, -s };
			direction[4 * b + 3] = { s, -c };
		}
	}
	float waveNumberRadM( int i ) const { return k[2 * ( i / windDirections ) + ( i & 1 )]; }
	V2 vectorPerCm( int i ) const { return .01f * waveNumberRadM( i ) * direction[i]; }
	bool supported( float h, V2 slip, const Response& d ) const {
		return k[0] * h >= 1.f && d.windGrowth > 0 && d.frictionVelocityRatio > 0 && d.windSlopePerMps > 0 &&
			   d.windSlopeLimit > 0 && simd_length_squared( slip ) > d.windOnsetMps * d.windOnsetMps;
	}
};

struct WindSample {
	float heightCm{};
	V2 slope{};
	float variance{}, energyJm2{};
};
struct Wind {
	// Submission identity. A completely dormant interval may contain
	// no rendered frames, leaving the old reach id in WaterHistory.
	uint64_t started{};
	std::array<double, windModes> phase{}, group{}, cross{}, shutter{};
	std::array<float, windModes> variance{};
	float total{}, restoringGravity{};
	int modes{};
	V4 cardinal{};
	// Uz et al. figs. 1–3, Plant's growth-rate law and Cox–Munk's
	// mean-square slope envelope. This is an explicitly bounded closure,
	// not a fetch-integrated ocean spectrum. Rates are per second.
	template <bool initialize = false>
	void advance( const WindBasis& basis, const FluidBox& box, float h, float gravity, V2 air,
				  const Response& d ) {
		restoringGravity = gravity;
		const V2 slip = air - box.currentMps.xy;
		const float speed = simd_length( slip );
		const V2 axis = slip / std::max( speed, 1.e-6f );
		const float target = ramp( d.windOnsetMps, d.windFullMps, speed ) *
							 std::min( d.windSlopePerMps * speed, d.windSlopeLimit ) / windBands;
		const float friction = d.frictionVelocityRatio * speed;
		total = 0;
		modes = 0;
		cardinal = {};
		for ( int axisIndex = 0; axisIndex < windAxes; ++axisIndex ) {
			const float k = basis.k[axisIndex];
			const auto w = dispersion( k, h, gravity, box.densityKgM3, d );
			// kh < 1 and overdamped modes cannot carry a resolved train.
			const bool carries = k * h >= 1.f && w.omega > 0;
			const float inverseAge = carries ? friction * k / w.omega : 0;
			const float growth = target > 0 ? d.windGrowth * w.omega * inverseAge * inverseAge : 0.f;
			const float rate = growth + d.windMixPerS + 2.f * w.decayPerS;
			const float weight = initialize ? 1.f : -std::expm1( -SimulationTick * rate );
			const float equilibrium = target * growth / rate;
			for ( int a = axisIndex & 1; a < windDirections; a += 2 ) {
				const int i = ( axisIndex / 2 ) * windDirections + a;
				const V2 dir = basis.direction[i];
				const float along = std::max( 0.f, simd_dot( dir, axis ) );
				float& v = variance[i];
				if constexpr ( initialize ) {
					// A loaded exterior has an existing sea state. Assign
					// the stationary variance without inventing elapsed time.
					phase[i] = group[i] = cross[i] = shutter[i] = 0;
					v = weight * equilibrium * along * along;
				} else {
					const float drift = k * simd_dot( dir, box.currentMps.xy );
					const auto band = fluid_filter::band( basis.vectorPerCm( i ) );
					const float forward = k * w.groupMps + drift;
					const float lateral = simd_dot( fluid_filter::perpendicular( dir ), box.currentMps.xy );
					const float frequency = w.omega + band.carrier * drift;
					const float u = band.group * forward;
					const float side = band.lateral * k * lateral;
					phase[i] += SimulationTick * double( frequency );
					group[i] += SimulationTick * double( u );
					cross[i] += SimulationTick * double( side );
					// Include the envelope in the exposure even when opposing
					// current stalls the central carrier.
					const V2 spread = fluid_filter::packetVariation( band, frequency, u, side );
					float edge = std::max( spread.x, spread.y );
					constexpr auto narrow = fluid_filter::shortBand();
					if ( band.lateral != narrow.lateral ) {
						const auto guard = fluid_filter::packetVariation(
							narrow, w.omega + narrow.carrier * drift, narrow.group * forward,
							narrow.lateral * k * lateral );
						edge = std::max( { edge, guard.x, guard.y } );
					}
					shutter[i] += SimulationTick * double( std::sqrt( edge ) );
					v += weight * ( equilibrium * along * along - v );
				}
				if ( !carries || v < 1.e-9f ) {
					v = 0;
					continue;
				}
				total += v;
				++modes;
				cardinal[dir.x > 0 ? 0 : 1] += v * dir.x * dir.x;
				cardinal[dir.y > 0 ? 2 : 3] += v * dir.y * dir.y;
			}
		}
		if ( !modes ) {
			started = 0;
			phase.fill( 0 );
			group.fill( 0 );
			cross.fill( 0 );
			shutter.fill( 0 );
			return;
		}
		cardinal /= total;
		if ( total > d.windSlopeLimit ) {
			for ( float& v : variance )
				v *= d.windSlopeLimit / total;
			total = d.windSlopeLimit;
		}
	}

	// World anchoring uses double precision only at the low corner. The
	// shader evaluates a local displacement with a small phase argument.
	V2 anchor( const WindBasis& basis, int i, double lowXcm, double lowYcm ) const {
		const V2 k = basis.vectorPerCm( i );
		// Periodic cell indices keep world-scale arguments out of Metal.
		// Independent irrational offsets decouple the mode origins.
		constexpr double cells = double( fluid_filter::packetMask() + 1u );
		const auto band = fluid_filter::band( k );
		const double a = ( k.x * lowXcm + k.y * lowYcm ) * band.group - group[i];
		const double b = ( -k.y * lowXcm + k.x * lowYcm ) * band.lateral - cross[i];
		return { float( std::remainder( a + cells * .41421356237309505 * ( i + 1 ), cells ) ),
				 float( std::remainder( b + cells * .73205080756887729 * ( i + 1 ), cells ) ) };
	}
	V4 wave( const WindBasis& basis, int i, double lowXcm, double lowYcm ) const {
		const V2 k = basis.vectorPerCm( i );
		const double seed = fullTurn * .61803398874989485 * ( i + 1 );
		const double angle = std::remainder(
			fluid_filter::band( k ).carrier * ( k.x * lowXcm + k.y * lowYcm ) + seed - phase[i], fullTurn );
		return V4{ k.x, k.y, float( angle ), std::sqrt( 2.f * variance[i] ) / simd_length( k ) };
	}
};
} // namespace water

// Kept only by the renderer, never copied back into gameplay. The phase
// difference uses actual submissions. Re-presenting the same tick keeps
// the prior exposure even if the preceding draw spanned several ticks.
class WaterHistory {
	friend class FluidWorld;
	struct Entry {
		uint64_t id, rainTick, windStart;
		float rainGain;
		std::array<double, water::windModes> phase;
		std::array<float, water::windModes> gain;
		uint64_t gravityStart;
		std::array<double, 8> gravityPhase;
		std::array<float, 8> gravityGain;
	};
	static constexpr int capacity = 64;
	std::array<Entry, capacity> previous_{};
	int count_{};
	static float gain( double interval ) {
		const float turn = float( std::abs( interval ) );
		if ( turn >= std::numbers::pi_v<float> )
			return 0;
		if ( turn < .001f )
			return 1;
		return ( 1.f - water::ramp( 2.2f, std::numbers::pi_v<float>, turn ) ) * std::sin( .5f * turn ) /
			   ( .5f * turn );
	}
	const Entry* find( uint64_t id ) const {
		for ( int i = 0; i < count_; ++i )
			if ( previous_[i].id == id )
				return &previous_[i];
		return nullptr;
	}

public:
	bool active() const { return count_ > 0; }
};
} // namespace orra::physics
