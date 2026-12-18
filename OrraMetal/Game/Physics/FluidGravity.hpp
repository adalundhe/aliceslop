#pragma once
#include "Game/Physics/FluidWind.hpp"
#include "Game/Physics/FluidGravity.h"
#include "Resources/Generated/GravitySea.hpp"

namespace orra::physics::water {
using SeaData = resources::GravitySea::Data;
inline constexpr auto& citySea = resources::GravitySea::Urban;
inline constexpr unsigned gravityModes = 8, gravityBins = 128;
inline constexpr float gravityFetchStepM = .5f, gravityCoverStepM = .125f;
constexpr bool validSea( const SeaData& p ) {
	return p.lowerM > 0 && p.upperM > p.lowerM && p.upperM <= 10 && p.fetchStartM > 0 &&
		   p.fetchFullM > p.fetchStartM && p.fetchLimitM >= p.fetchFullM &&
		   p.fetchLimitM <= gravityFetchStepM * ( gravityBins - 1 ) && p.startMps > 0 &&
		   p.stormMps > p.startMps && p.maxSlopeShare > 0 && p.maxSlopeShare <= 1 && p.geometryPitchCm > 0;
}
static_assert( validSea( citySea.data ) );

// One finite length of connected open water on each incident ray.
// The second word is the unforced distance to that source through cover.
struct GravityFetch {
	uint32_t open{}, shadow{}, direct{};
	unsigned local( unsigned axis ) const { return ( direct >> ( 8 * axis ) ) & 255u; }
	unsigned distance( unsigned axis ) const { return ( open >> ( 8 * axis ) ) & 255u; }
	unsigned covered( unsigned axis ) const { return ( shadow >> ( 8 * axis ) ) & 255u; }
};
struct GravityExtent {
	std::array<unsigned, 4> fetch{};
	float gradient2{};
	bool supported( const SeaData& p ) const {
		return *std::max_element( fetch.begin(), fetch.end() ) * gravityFetchStepM > p.fetchStartM;
	}
	void join( const GravityExtent& other ) {
		for ( int a = 0; a < 4; ++a )
			fetch[a] = std::max( fetch[a], other.fetch[a] );
		gradient2 = std::max( gradient2, other.gradient2 );
	}
};
struct GravityAxis {
	V2 direction{}, kPerCm{};
	float k{}, lengthM{}, mesh{};
	unsigned side{};
};
struct GravityBasis {
	std::array<GravityAxis, gravityModes> axis{};
	std::array<float, gravityBins> fetchPower{}, open{};
	explicit GravityBasis( const SeaData& p = citySea.data ) {
		if ( !validSea( p ) )
			throw std::domain_error( "Invalid gravity response" );
		for ( unsigned j = 0; j < gravityModes; ++j ) {
			auto& a = axis[j];
			// Independent, non-degenerate phasors on four half-turn axes.
			// Opposite wind uses the matching reverse direction.
			const unsigned i = j & 3u;
			const float order = float( i ^ ( i >> 1u ) ) / 3.f;
			const float t = float( fullTurn * .125 * ( i + .5 ) );
			const float sign = j < 4u ? 1.f : -1.f;
			a.direction = V2{ std::cos( t ), std::sin( t ) } * sign;
			const auto n = a.direction;
			a.side = std::abs( n.x ) > std::abs( n.y ) ? unsigned( n.x < 0 ) : 2u + unsigned( n.y < 0 );
			a.lengthM = p.lowerM * std::pow( p.upperM / p.lowerM, order );
			a.k = float( fullTurn ) / a.lengthM;
			a.kPerCm = .01f * a.k * n;
			const float step = p.geometryPitchCm;
			const auto spread =
				fluid_filter::packetSpread( a.kPerCm, V2{ step, 0 }, V2{ 0, step }, 2 * step * step );
			// A 2–3 vertex fade precedes the independent angular Nyquist
			// cut. Lost mesh power is still available at shading resolution.
			a.mesh = ramp( 2.f, 3.f, 100.f * a.lengthM / step ) * fluid_filter::packetGain( spread );
		}
		for ( unsigned i = 1; i < gravityBins; ++i ) {
			const float x = std::min( p.fetchLimitM, i * gravityFetchStepM );
			fetchPower[i] = std::pow( x, -1.4f );
			open[i] = std::sqrt( ramp( p.fetchStartM, p.fetchFullM, x ) );
		}
	}
};
struct GravityWave {
	double phase{}, along{}, cross{}, shutter{};
	float power{}, speed2{}, frontM{}, groundMps{}, loss{}, shape{};
	float incident( unsigned i, const GravityBasis& basis ) const {
		return basis.open[i] * std::exp( -shape * basis.fetchPower[i] );
	}
	float transmission( unsigned i, const GravityAxis& a ) const {
		if ( !i )
			return 1.f;
		const float distance = i * gravityCoverStepM;
		if ( distance >= frontM || groundMps <= 0 )
			return 0.f;
		return ramp( distance, distance + a.lengthM, frontM ) * std::exp( -.5f * loss * distance / groundMps );
	}
	// Use the same quantized node amplitude in simulation and rendering.
	static unsigned code( float value ) { return unsigned( 63.f * std::clamp( value, 0.f, 1.f ) + .5f ); }
	unsigned codeAt( GravityFetch node, const GravityBasis& basis, const GravityAxis& a ) const {
		const float local = incident( node.local( a.side ), basis );
		const float previous =
			incident( node.distance( a.side ), basis ) * transmission( node.covered( a.side ), a );
		return code( std::max( local, previous ) );
	}
};
struct GravityLookup {
	float open[gravityBins], covered[gravityBins];
	unsigned side{};
	void make( const GravityWave& w, const GravityBasis& b, const GravityAxis& a ) {
		side = a.side;
		for ( unsigned i = 0; i < gravityBins; ++i ) {
			open[i] = w.incident( i, b );
			covered[i] = w.transmission( i, a );
		}
	}
	unsigned codeAt( GravityFetch q ) const {
		return GravityWave::code(
			std::max( open[q.local( side )], open[q.distance( side )] * covered[q.covered( side )] ) );
	}
};
struct GravityState {
	uint64_t started{};
	std::array<GravityWave, gravityModes> wave{};
	float down{}, variance{}, envelopeCm{};
};
struct Gravity {
	Instance<SeaData, GravityState> sea{ &citySea };
	unsigned modes{};
	template <bool initial>
	void advance( const GravityBasis& basis, const GravityExtent& extent, const FluidBox& box,
				  const Response& fluid, float depth, float down, V2 air, float shortVariance,
				  uint64_t revision ) {
		const auto& p = sea.base->data;
		auto& s = sea.state;
		const auto slip = air - box.currentMps.xy;
		const float speed = simd_length( slip );
		if ( !extent.supported( p ) || !( down > 0 ) || ( !modes && speed <= p.startMps ) ) {
			if ( modes )
				*this = {};
			return;
		}
		s.down = down;
		s.envelopeCm = 0;
		const float floor = std::max( 0.f, fluid.windSlopeLimit - shortVariance );
		const float input = p.maxSlopeShare * std::min( fluid.windSlopeLimit, fluid.windSlopePerMps * speed ) *
							ramp( p.startMps, p.stormMps, speed );
		const auto airAxis = slip / std::max( speed, 1.e-6f );
		const float stress = fluid.frictionVelocityRatio * speed;
		modes = 0;
		float total = 0;
		for ( unsigned i = 0; i < gravityModes; ++i ) {
			auto& q = s.wave[i];
			const auto& a = basis.axis[i];
			const auto dir = a.direction;
			const auto open = extent.fetch[a.side];
			const float projection = std::max( 0.f, simd_dot( dir, airAxis ) );
			if ( !( a.k * depth >= 1 && basis.open[open] > 0 && floor > 0 ) ||
				 ( !q.power && !( projection > 0 && input > 0 ) ) ) {
				q = {};
				continue;
			}
			const auto w = dispersion( a.k, depth, down, box.densityKgM3, fluid );
			if ( !( w.omega > 0 ) ) {
				q = {};
				continue;
			}
			q.loss = fluid.windMixPerS + 2.f * w.decayPerS;
			const float growth = input > 0 ? fluid.windGrowth * stress * stress * a.k * a.k / w.omega : 0;
			const float rate = q.loss + growth;
			// Four half-turn axes have sum of squared projections equal
			// to two. Carry old directional energy through a wind shift.
			const float target = .5f * input * projection * projection * growth / rate;
			const float gain = initial ? 1.f : -std::expm1( -SimulationTick * rate );
			const float supply = gain * target;
			q.power = ( 1.f - gain ) * q.power + supply;
			if ( !( q.power >= 1.e-9f ) ) {
				q = {};
				continue;
			}
			if ( supply > 0 )
				q.speed2 += supply / q.power * ( speed * speed - q.speed2 );
			if ( !( q.speed2 > 0 ) ) {
				q = {};
				continue;
			}
			// Peak frequency fit (Polnikov et al., eq 2) followed by the
			// low-frequency Pierson–Moskowitz amplitude factor. Fetch
			// appears only as X^-1.4, tabulated per static ray length.
			const float ratio = a.lengthM * ( 256.f / float( fullTurn ) ) * std::pow( down / q.speed2, .3f );
			q.shape = .625f * ratio * ratio;
			const float support = q.incident( open, basis );
			if ( support * support * q.power < 1.e-9f || !GravityWave::code( support ) ) {
				q = {};
				continue;
			}
			const auto band = fluid_filter::band( a.kPerCm );
			const auto drift = a.k * simd_dot( dir, box.currentMps.xy );
			const auto lateral = a.k * simd_dot( fluid_filter::perpendicular( dir ), box.currentMps.xy );
			const float forward = a.k * w.groupMps + drift;
			// The support rays measure distance normal to a cardinal edge.
			// Use that component of c_g*d + current for arrival and loss.
			const unsigned coordinate = a.side / 2u;
			const float incoming = a.side & 1u ? -1.f : 1.f;
			q.groundMps = incoming * ( w.groupMps * dir[coordinate] + box.currentMps[coordinate] );
			if constexpr ( initial ) {
				q.phase = q.along = q.cross = q.shutter = 0.;
				q.frontM = gravityBins * gravityCoverStepM + p.upperM;
			} else {
				const float rate0 = w.omega + band.carrier * drift;
				q.phase += SimulationTick * double( rate0 );
				q.along += SimulationTick * double( band.group * forward );
				q.cross += SimulationTick * double( band.lateral * lateral );
				q.frontM = std::clamp( q.frontM + SimulationTick * q.groundMps, 0.f,
									   gravityBins * gravityCoverStepM + p.upperM );
				const auto spread = [&]( fluid_filter::WaveBand shape ) {
					return fluid_filter::packetVariation( shape, w.omega + shape.carrier * drift,
														  shape.group * forward, shape.lateral * lateral );
				};
				const auto broad = spread( band ), narrow = spread( fluid_filter::shortBand() );
				q.shutter += SimulationTick *
							 double( std::sqrt( std::max( { broad.x, broad.y, narrow.x, narrow.y } ) ) );
			}
			++modes;
			// Bound the complete derivative, including the coverage
			// gradient, with the same wind variance available to shorts.
			total += q.power * ( 1.f + extent.gradient2 / ( a.k * a.k ) );
		}
		if ( !modes ) {
			*this = {};
			return;
		}
		if ( !s.started )
			s.started = revision;
		bound( basis, extent, floor, total );
	}
	void bound( const GravityBasis& basis, const GravityExtent& extent, float floor, float total = 0 ) {
		if ( !modes )
			return;
		auto& s = sea.state;
		if ( !( total > 0 ) ) {
			for ( unsigned i = 0; i < gravityModes; ++i ) {
				const auto k = basis.axis[i].k;
				total += s.wave[i].power * ( 1.f + extent.gradient2 / ( k * k ) );
			}
		}
		if ( !( floor > 0 && total > 0 ) ) {
			*this = {};
			return;
		}
		const float scale = std::min( 1.f, floor / total );
		s.variance = total * scale;
		s.envelopeCm = 0;
		for ( unsigned i = 0; i < gravityModes; ++i ) {
			auto& q = s.wave[i];
			if ( !( q.power > 0 ) )
				continue;
			q.power *= scale;
			const auto& a = basis.axis[i];
			// The normalized bilinear interpolation has four coefficients
			// with squared sum one. Each quadrature is bounded by one.
			const float maxNode = GravityWave::code( q.incident( extent.fetch[a.side], basis ) ) / 63.f;
			s.envelopeCm += 2.f * maxNode * a.mesh * std::sqrt( 2.f * q.power ) / simd_length( a.kPerCm );
		}
		s.envelopeCm *= 1.f + 16.f * std::numeric_limits<float>::epsilon();
	}
	std::array<V4, 2> mode( const GravityBasis& basis, unsigned i, double xCm, double yCm,
							float gain = 1.f ) const {
		const auto& q = sea.state.wave[i];
		const auto& a = basis.axis[i];
		const auto k = a.kPerCm;
		const auto band = fluid_filter::band( k );
		const double along = k.x * xCm + k.y * yCm;
		const double lateral = -k.y * xCm + k.x * yCm;
		const double cell = double( fluid_filter::packetMask() + 1u );
		const double seed = i + 1. + windModes;
		const double phase = band.carrier * along + fullTurn * .61803398874989485 * seed - q.phase;
		const double u =
			std::remainder( along * band.group - q.along + cell * .41421356237309505 * seed, cell );
		const double v =
			std::remainder( lateral * band.lateral - q.cross + cell * .73205080756887729 * seed, cell );
		const auto amplitude = std::sqrt( 2.f * q.power ) / simd_length( k );
		return { V4{ k.x, k.y, float( std::remainder( phase, fullTurn ) ), amplitude },
				 V4{ float( u ), float( v ), a.mesh, gain } };
	}
};
} // namespace orra::physics::water
