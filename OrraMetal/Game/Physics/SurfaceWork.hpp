#pragma once
#include "Game/Physics/SurfaceHistory.hpp"
#include "Game/Physics/SurfaceLiquid.hpp"
#include "Resources/Generated/Fabric.hpp"
#include <cmath>

namespace orra::physics::wetting {
// Condense the actual physical resource supplied by the caller. Its
// ordinal in a catalogue, shader family or palette is never a key.
struct Wearing {
	float dryKgM3{}, particleKgM3{}, diameterM{}, criticalPa{}, depositPa{}, rate{}, crushPa{};
	static Wearing from( const resources::Fabric::Data& d ) {
		if ( !( d.dryDensityKgM3 > 0 && d.compressivePa >= 0 && d.erodibilityKgM2SPa >= 0 &&
				std::isfinite( d.dryDensityKgM3 + d.compressivePa + d.erodibilityKgM2SPa ) ) )
			throw std::invalid_argument( "Invalid solid wear constants" );
		const Wearing r{ d.dryDensityKgM3,	   d.grainDensityKgM3,	 d.grainDiameterM, d.erosionThresholdPa,
						 d.depositThresholdPa, d.erodibilityKgM2SPa, d.compressivePa };
		if ( r.rate > 0 && !r.grain( 0 ).valid() )
			throw std::invalid_argument( "Unresolved mobile grain" );
		return r;
	}
	Grain grain( double workJkg ) const {
		return { diameterM, particleKgM3, criticalPa, rate, depositPa, workJkg };
	}
};
struct Load {
	V2 tangentNsM2{};
	double dissipationJm2{}, normalPa{};
};
struct Change {
	double massKgM2{}, energyJm2{};
};
struct Memory {
	float peakPa{}, cycles{}, lastSaturation{};
	float lossKgM2{};
	V2 direction{};
	double shearJm2{};
	double remaining( double initialKgM2 ) const {
		return initialKgM2 > 0 ? std::max( 0., 1. - lossKgM2 / initialKgM2 ) : 0.;
	}
	void moisture( double massKgM2, double fullKgM2 ) {
		const float s = fullKgM2 > 0 ? float( std::clamp( massKgM2 / fullKgM2, 0., 1. ) ) : 0.f;
		cycles += .5f * std::abs( s - lastSaturation );
		lastSaturation = s;
	}
	// Work is dissipated once, after the new face velocity is known.
	// No erosion from static compression or from an unpriced projection.
	Change receive( const Wearing& solid, double initialKgM2, double failureJm2, Load offered, double wet,
					double seconds ) {
		if ( !( initialKgM2 >= 0 && failureJm2 > 0 && seconds >= 0 && wet >= 0 && wet <= 1 &&
				offered.dissipationJm2 >= 0 && offered.normalPa >= 0 &&
				std::isfinite( initialKgM2 + failureJm2 + seconds + offered.dissipationJm2 + offered.normalPa +
							   simd_length_squared( offered.tangentNsM2 ) ) ) )
			throw std::domain_error( "Unresolved solid loading" );
		peakPa = std::max( peakPa, float( offered.normalPa ) );
		const double work = offered.dissipationJm2;
		if ( !( wet > 0 && seconds > 0 && work > 0 && initialKgM2 > lossKgM2 ) )
			return {};
		shearJm2 += work;
		const double impulse = simd_length( offered.tangentNsM2 );
		if ( impulse > 0 )
			direction = offered.tangentNsM2 / float( impulse );
		if ( !( solid.rate > 0 && impulse > 0 ) )
			return {};
		const double shear = impulse / ( seconds * wet );
		const double excess = std::max( 0., shear - solid.criticalPa );
		const double budget = work * initialKgM2 / failureJm2;
		const double want = std::min( { initialKgM2 - lossKgM2, budget, seconds * wet * solid.rate * excess } );
		// Book only the representable increment. Rounding toward the
		// previous quantity prevents overdrawing the work or grain store.
		if ( !( want > 0 ) )
			return {};
		const double stop = double( lossKgM2 ) + want;
		float next = float( stop );
		if ( next > stop )
			next = std::nextafter( next, lossKgM2 );
		double moved = double( next ) - lossKgM2;
		if ( !( moved > 0 && moved <= want ) )
			return {};
		lossKgM2 = next;
		return { moved, moved * failureJm2 / initialKgM2 };
	}
	SurfaceHistory at( uint64_t layer, Uuid material, V3 point, const Wearing& body, double mass ) const {
		SurfaceHistory out{};
		out.layer = layer;
		out.material = material;
		out.pointCm = point;
		if ( simd_length_squared( direction ) > 0 )
			out.tangent = V3{ direction.x, direction.y, 0 };
		out.shearJm2 = shearJm2;
		out.peakPa = peakPa;
		out.lossM = body.dryKgM3 > 0 ? double( lossKgM2 ) / body.dryKgM3 : 0.;
		out.detachedKgM2 = lossKgM2;
		out.cycles = cycles;
		out.saturation = lastSaturation;
		out.damage = mass > 0 ? 1. - remaining( mass ) : 0.;
		return out;
	}
};
} // namespace orra::physics::wetting
