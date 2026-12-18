#pragma once
#include "Game/Physics/FluidLoad.hpp"
#include "Game/Physics/Aerosol.hpp"
#include "Game/Physics/Fall.hpp"

namespace orra::physics::water {
// One second of recent flux is enough to reconstruct the resolved
// annuli. Older subgrid energy decays without a live particle list.
inline constexpr unsigned rainIntervals = SimulationHz;
inline constexpr unsigned rainHistoryWords = ( rainIntervals + 3 ) / 4;
inline constexpr float rainSeconds = float( rainIntervals ) / SimulationHz;
inline constexpr unsigned rainWords = 4;
inline constexpr unsigned rainSubcells = 4;
inline constexpr uint16_t clearSky = 0xffffu;

struct RainSample {
	float exposure{}, fluxKgM2s{}, variance{}, resolvedVariance{}, energyJm2{};
};

// Precompute on material, depth or gravity changes. Incident power
// uses the droplet owner's physical radius distribution and terminal
// speed. The selected rings are a subset of that energy.
struct RainBand {
	float k{}, speedCmS{}, omega{}, damping{}, pitchCm{}, widthCm{}, amplitude{}, maxCm{};
	float chancePerFlux{}, powerPerFlux{}, dropJ{}, varianceDenominator{}, weight{}, tail{};
	static RainBand make( float depth, float gravity, float density, const Response& d ) {
		if ( !( gravity > 0 ) )
			return {};
		RainBand r;
		r.k = d.rainWaveRadM;
		const Dispersion w = dispersion( r.k, depth, gravity, density, d );
		if ( !( w.omega > 0 ) )
			return {};
		r.speedCmS = 100.f * w.groupMps;
		r.omega = w.omega;
		r.widthCm = d.rainHalfWidthCm;
		r.pitchCm = 2.f * ( r.widthCm + r.speedCmS * rainSeconds );
		r.damping = w.decayPerS + d.rainDecayPerS;
		r.varianceDenominator = density * gravity / ( r.k * r.k ) + d.tensionNm;
		r.weight = -std::expm1( -2.f * r.damping * SimulationTick );
		r.tail = std::exp( -2.f * r.damping * rainSeconds );
		const float mobility = std::tanh( r.k * depth );
		constexpr float standardAir = 1.2041f;
		constexpr float waterKgM3 = substance( Material::Water ).densityKgM3;
		const auto work = [&]( float radiusMm ) {
			const float speed = aerosol::resistance( Material::Water, .1f * radiusMm, standardAir )
									.speed( gravity * ( 1.f - standardAir / waterKgM3 ) );
			// Craeye et al. at D=2.8 mm and D=2.2 mm. The cubic
			// interpolation and shallow-depth reduction are local models.
			const float ratio = std::min( 1.f, 2.f * radiusMm / d.rainReferenceMm );
			return .5f * speed * speed * d.rainWorkRatio * ratio * ratio * ratio * mobility;
		};
		const float reference = .5f * d.rainReferenceMm;
		const float m = float( dropKg( .1f * reference, waterKgM3 ) );
		r.dropJ = m * work( reference );
		const float area = r.pitchCm * r.pitchCm * .0001f;
		r.chancePerFlux = d.rainTrackedShare * area * rainSeconds / m;
		// Three-node Gauss quadrature on each side of the work-ratio knee.
		double energy = 0, mass = 0;
		const auto interval = [&]( float a, float b ) {
			if ( !( b > a ) )
				return;
			for ( int i = -1; i <= 1; ++i ) {
				const float u = .5f + .3872983346207417f * i;
				const float x = std::lerp( a, b, u );
				const double factor = double( b - a ) * ( i == 0 ? 8 : 5 ) * x * x * x;
				energy += factor * work( x );
				mass += factor;
			}
		};
		const float low = fall::sample.minimumRadiusMm, high = fall::sample.maximumRadiusMm;
		interval( low, std::min( reference, high ) );
		interval( std::max( reference, low ), high );
		r.powerPerFlux = float( energy / mass );
		// Energy of a travelling annulus with quartic amplitude
		// envelope. Integral from -1 to 1 of (1-u²)^4 is 256/315.
		const double stiffness = density * gravity + d.tensionNm * r.k * r.k;
		r.amplitude = float(
			1000. * std::sqrt( 2. * r.dropJ /
							   ( stiffness * 2. * std::numbers::pi * .01 * r.widthCm * ( 256. / 315. ) ) ) );
		r.maxCm = std::min( 100.f * depth * d.amplitudePerDepth,
							200.f * std::numbers::pi_v<float> * d.amplitudePerWavelength / r.k );
		return r;
	}
	float probability( float flux ) const { return std::min( 1.f, chancePerFlux * flux ); }
	float heightCm( float seconds ) const {
		const float radius = std::max( .5f * widthCm, speedCmS * seconds );
		return std::min( maxCm, amplitude / std::sqrt( radius ) ) * std::exp( -damping * seconds );
	}
};

// Exponentially damped total slope energy and a finite moving window
// of its coherent part. A renderer can resolve progressively less of
// the latter as pixel or presentation footprints grow.
struct Rain {
	RainBand band{};
	float variance{}, resolved{};
	unsigned elapsed{};
	void reset() {
		variance = resolved = 0;
		elapsed = 0;
	}
	void advance( float flux, float delayed, const Response& d ) {
		const auto& b = band;
		if ( !b.omega || !d.rainSlopeLimit || !d.rainWorkRatio ) {
			reset();
			return;
		}
		const float denominator = 2.f * b.damping * b.varianceDenominator;
		const float equilibrium = std::min( d.rainSlopeLimit, flux * b.powerPerFlux / denominator );
		variance += b.weight * ( equilibrium - variance );
		const float prior = elapsed >= rainIntervals ? b.probability( delayed ) * b.tail : 0;
		const float area = b.pitchCm * b.pitchCm * .0001f;
		const float emission = ( b.probability( flux ) - prior ) * b.dropJ / ( area * rainSeconds );
		resolved = std::max( 0.f, resolved + b.weight * ( emission / denominator - resolved ) );
		elapsed = std::min( rainIntervals, elapsed + 1 );
		if ( variance < 1.e-10f && !flux )
			reset();
	}
	float selected() const { return std::min( variance, resolved ); }
	float gain() const { return resolved > variance ? std::sqrt( variance / resolved ) : 1.f; }
};
} // namespace orra::physics::water
