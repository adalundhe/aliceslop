#pragma once
#include "Game/Physics/SurfaceLiquid.hpp"
#include <span>
#include <cstdint>
// A connected pore network and a mobile interface share a pressure
// field. The receiver supplies one layer or a front-to-back sequence,
// including finite coatings. All amounts here are per projected m².
// The authoritative pool resolves temperature and phase before entry.
namespace orra::physics::wetting {
struct Layer {
	Porous porous;
	double thicknessM{}, connected{}, capillary{};
	// The rest orientation can be supplied by a joint, course or fibre.
	// Unit anisotropy recovers isotropic diffusion.
	double diffusivityM2s{}, acrossRatio{ 1. };
	static Layer from( Porous p, double thickness, double ratio = 1. ) {
		if ( !( thickness > 0 && std::isfinite( thickness + ratio ) && ratio >= 0 &&
				p.connectedM <= thickness && p.capillaryM <= p.connectedM && p.capillaryM >= 0 ) )
			throw std::invalid_argument( "Invalid wet backing" );
		const double theta = p.capillaryM / thickness;
		const double scale = theta > 0 ? p.sorptivityMRootS / theta : 0.;
		return { p, thickness, p.connectedM / thickness, theta, std::numbers::pi * .25 * scale * scale, ratio };
	}
	double diffusivity( double cosine ) const {
		const double x = std::clamp( cosine * cosine, 0., 1. );
		return diffusivityM2s * ( x + ( 1. - x ) * acrossRatio );
	}
};
struct Pores {
	double massKgM2{};
	double depthM( Fluid f ) const { return massKgM2 / f.densityKgM3; }
	double saturation( const Layer& l, Fluid f ) const {
		return l.porous.connectedM > 0 ? std::min( 1., depthM( f ) / l.porous.connectedM ) : 0.;
	}
};
// Exact integrated hydraulic exchange between two well-mixed finite
// volumes under constant conductances. Conductance vanishes across a
// sealed joint or a disconnected lining. No change for a common
// potential. Positive volume travels from a to b.
struct Passage {
	double areaA, areaB, lengthM, widthM, cosineA, cosineB;
	double wick( const Layer& a, const Layer& b, double poreA, double poreB, double seconds ) const {
		if ( !( seconds >= 0 && lengthM > 0 && widthM >= 0 && areaA > 0 && areaB > 0 && poreA >= 0 &&
				poreB >= 0 &&
				std::isfinite( lengthM + widthM + areaA + areaB + seconds + poreA + poreB + cosineA +
							   cosineB ) ) )
			throw std::invalid_argument( "Invalid wet contact geometry" );
		if ( !widthM || !seconds )
			return 0;
		const double ca = areaA * a.porous.capillaryM, cb = areaB * b.porous.capillaryM;
		const double da = a.diffusivity( cosineA ) * a.porous.capillaryM;
		const double db = b.diffusivity( cosineB ) * b.porous.capillaryM;
		if ( !( da > 0 && db > 0 ) )
			return 0;
		const double gradient =
			std::min( 1., poreA / a.porous.capillaryM ) - std::min( 1., poreB / b.porous.capillaryM );
		const double area = ca * cb / ( ca + cb );
		const double conductance = widthM / lengthM * ( 2. * da * db / ( da + db ) );
		const double transfer = area * gradient * ( -std::expm1( -seconds * conductance / area ) );
		return std::clamp( transfer, -poreB * areaB, poreA * areaA );
	}
};
// Match the available liquid to a coating and its substrate. The
// incoming depth is fresh wet area at the top. Prior pore inventories
// are included in totalM and can only enter a layer below after payment
// by the upstream one. Extra gravity flow meets actual backing credit.
struct StackResult {
	Storage parts{};
	double pressedM{};
};
inline StackResult infiltrate( std::span<const Layer> layers, std::span<Pores> history, Fluid f, double totalM,
							   double seconds, double backingCreditM ) {
	if ( !( layers.size() == history.size() && !layers.empty() && f.valid() && totalM >= 0 && seconds >= 0 &&
			backingCreditM >= 0 && std::isfinite( totalM + seconds ) ) )
		throw std::invalid_argument( "Invalid interface column" );
	double prior = 0;
	for ( auto& s : history ) {
		if ( !( s.massKgM2 >= 0 && std::isfinite( s.massKgM2 ) ) )
			throw std::invalid_argument( "Invalid pore history" );
		prior += s.depthM( f );
	}
	// Ice, evaporation or another explicit owner may have removed liquid.
	// Retain the remaining pore water in proportion to its old mass.
	const double reduce = prior > totalM ? totalM / prior : 1.;
	double free = std::max( 0., totalM - prior ), pore = 0;
	StackResult out{};
	for ( size_t j = 0; j < layers.size(); j++ ) {
		const auto& p = layers[j].porous;
		const double before = history[j].depthM( f ) * reduce;
		const double credit = j + 1 == layers.size() ? backingCreditM : std::numeric_limits<double>::infinity();
		const auto m = divide( p, before + free, before, seconds, credit );
		history[j].massKgM2 = m.poreM * f.densityKgM3;
		pore += m.poreM;
		// Only the permeability-limited discharge can reach the layer below.
		// A backed-up receiver returns the excess to the upper free surface.
		free = m.percolatedM;
		out.pressedM += m.coatM + m.mobileM;
	}
	const double bottom = std::min( free, backingCreditM );
	const double top = std::max( 0., totalM - pore - bottom );
	const double coat = std::min( top, layers[0].porous.coatM );
	out.parts = { pore, coat, top - coat, bottom };
	return out;
}
} // namespace orra::physics::wetting
