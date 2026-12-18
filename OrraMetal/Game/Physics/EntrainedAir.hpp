#pragma once
#include "Game/Physics/SurfaceLiquid.hpp"

// Air volumes per unit of projected surface, expressed at the local
// ambient pressure. Captured gas is never booked as additional liquid.
// Capture and stabilisation require paired liquid and surface data.
namespace orra::physics::interface_air {
using wetting::Fluid;
struct Bubbles {
	double metres{}, area{};
	double radius() const { return area > 0 ? 3. * metres / area : 0.; }
	void add( const Bubbles& q ) {
		metres += q.metres;
		area += q.area;
	}
	Bubbles fraction( double x ) const { return { metres * x, area * x }; }
	Bubbles remove( double f ) {
		if ( !( f >= 0 && f <= 1 ) )
			throw std::domain_error( "Invalid gas transport fraction" );
		auto out = fraction( f );
		metres -= out.metres;
		area -= out.area;
		return out;
	}
};
struct Yield {
	// Upper fractions of the paid mechanical energy available for
	// interface creation and for outward motion. The rest is lost.
	double aeration{}, outgoing{}, captureRatio{}, radiusRatio{}, capMobilitySeconds{};
	bool valid() const {
		return aeration >= 0 && outgoing >= 0 && aeration + outgoing <= 1 && captureRatio >= 0 &&
			   radiusRatio > 0 && capMobilitySeconds >= 0 &&
			   std::isfinite( captureRatio + radiusRatio + capMobilitySeconds );
	}
};
struct Input {
	double projectedDepthM{}, wetArea{}, incidentVolumeM{}, radiusM{}, normalMps{}, kineticJm2{};
};
struct Response {
	Bubbles captured{};
	double surfaceJm2{}, hydrostaticJm2{}, waveJm2{}, lossJm2{};
	double sum() const { return surfaceJm2 + hydrostaticJm2 + waveJm2 + lossJm2; }
};
// Smooth dimensionless coupling. Neither a fixed minimum impact
// speed nor a liquid-name check decides whether a pulse can aerate.
inline Response collision( const Input& s, Fluid f, double normal, const Yield& y ) {
	if ( !( f.valid() && y.valid() && normal >= 0 && s.projectedDepthM >= 0 && s.wetArea >= 0 &&
			s.wetArea <= 1 && s.incidentVolumeM >= 0 && s.radiusM > 0 && s.normalMps >= 0 &&
			s.kineticJm2 >= 0 &&
			std::isfinite( normal + s.projectedDepthM + s.incidentVolumeM + s.radiusM + s.normalMps +
						   s.kineticJm2 ) ) )
		throw std::invalid_argument( "Invalid incident work" );
	Response out;
	out.lossJm2 = s.kineticJm2;
	if ( !( s.wetArea > 0 && s.projectedDepthM > 0 && s.kineticJm2 > 0 && s.normalMps > 0 &&
			s.incidentVolumeM > 0 ) )
		return out;
	const double depth = s.projectedDepthM / s.wetArea;
	const double incident =
		std::min( s.kineticJm2, .5 * f.densityKgM3 * s.incidentVolumeM * s.normalMps * s.normalMps );
	const double resistance = f.tensionNm + f.viscosityPaS * s.normalMps;
	const double inertia = 2. * s.radiusM * f.densityKgM3 * s.normalMps * s.normalMps;
	const double access = s.wetArea * inertia / ( inertia + resistance ) * depth / ( depth + s.radiusM );
	const double energy = incident * access;
	// A submerged bubble cannot exceed the volume available at depth.
	// The reversible cost includes both its interface and lifting the
	// displaced water from the centre of the wetted layer.
	const double r = std::min( .5 * depth, s.radiusM * y.radiusRatio );
	const double surfaceCost = 3. * f.tensionNm / r;
	const double head = .5 * normal * depth * f.densityKgM3;
	const double affordable = head + surfaceCost > 0 ? y.aeration * energy / ( head + surfaceCost ) : 0.;
	const double gas =
		std::min( { affordable, y.captureRatio * s.incidentVolumeM * access, s.projectedDepthM } );
	out.captured = { gas, 3. * gas / r };
	out.surfaceJm2 = gas * surfaceCost;
	out.hydrostaticJm2 = gas * head;
	out.waveJm2 = y.outgoing * energy;
	out.lossJm2 = std::max( 0., s.kineticJm2 - out.surfaceJm2 - out.hydrostaticJm2 - out.waveJm2 );
	return out;
}
struct Gas {
	Bubbles immersed{}, cap{};
	double volume() const { return immersed.metres + cap.metres; }
	double coverage( double wetArea ) const {
		// Projected discs on a locally wet area with random overlap.
		return wetArea > 0 ? wetArea * ( -std::expm1( -.25 * cap.area / wetArea ) ) : 0.;
	}
	void add( const Gas& s ) {
		immersed.add( s.immersed );
		cap.add( s.cap );
	}
	Gas fraction( double f ) const { return { immersed.fraction( f ), cap.fraction( f ) }; }
	// Terminal speed from a rigid-interface Stokes limit and a quadratic
	// inertial drag. This is a closure for fouled bubbles, not clean gas.
	static double rise( Fluid f, double r, double normal, double gasKgM3 ) {
		if ( !( r > 0 && normal > 0 && f.densityKgM3 > gasKgM3 ) )
			return 0;
		const double d = 2. * r, buoy = normal * ( 1. - gasKgM3 / f.densityKgM3 );
		const double linear = 18. * f.nu() / ( d * d ), quadratic = .75 * .44 / d;
		return 2. * buoy / ( linear + std::sqrt( linear * linear + 4. * buoy * quadratic ) );
	}
	// A cap may move from a protected bath to a dry or ventilated one.
	// The thickness-loss term uses the actual liquid evaporation rate.
	// The cap strength parameter is provisional and is not a universal
	// lifetime. Tension, agitation, size and humidity all affect survival.
	static double rupture( Fluid f, double radius, double normal, double evaporationMps, double stressPa,
						   double strengthS ) {
		if ( radius <= 0 )
			return 0.;
		const double tension = f.tensionNm;
		const double restore = tension + f.densityKgM3 * normal * radius * radius;
		if ( !( restore > 0 ) )
			return 0.;
		const double acceleration = std::sqrt( f.densityKgM3 * radius * radius * radius / restore );
		const double relax = f.viscosityPaS * radius / restore;
		const double thin = evaporationMps > 0 ? std::pow( restore / f.viscosityPaS, .4 ) *
													 std::pow( evaporationMps, .6 ) / ( 1.23 * radius )
											   : 0.;
		return 1. / ( strengthS + acceleration + relax ) + thin +
			   std::abs( stressPa ) * radius / ( restore * ( strengthS + acceleration + relax ) );
	}
	// Integrate the sequential linear transfers together. A bubble that
	// reaches the surface partway through dt must not age there for all dt.
	double advance( Fluid f, double depth, double wet, double normal, double gasKgM3, double dt, double evapMps,
					double stressPa, double strengthS ) {
		if ( !( f.valid() && depth >= 0 && wet >= 0 && wet <= 1 && normal >= 0 && gasKgM3 > 0 && dt >= 0 &&
				evapMps >= 0 && strengthS >= 0 &&
				std::isfinite( depth + normal + gasKgM3 + dt + evapMps + stressPa + strengthS ) ) )
			throw std::invalid_argument( "Invalid air exchange" );
		const double before = volume();
		if ( !( depth > 0 && wet > 0 ) ) {
			*this = {};
			return before;
		}
		if ( !( before > 0 && dt > 0 ) )
			return 0;
		const double down = immersed.radius();
		const double up = cap.radius();
		const double k = rise( f, down, normal, gasKgM3 ) * wet / depth;
		const double a = rupture( f, down, normal, evapMps, stressPa, strengthS );
		const double b = up == down ? a : rupture( f, up, normal, evapMps, stressPa, strengthS );
		const double rel = std::abs( a - k ) * dt;
		const double stay = std::exp( -k * dt );
		const double arrive =
			k * dt * std::exp( -std::min( a, k ) * dt ) * ( rel > 0 ? -std::expm1( -rel ) / rel : 1. );
		cap = cap.fraction( std::exp( -b * dt ) );
		cap.add( immersed.fraction( std::clamp( arrive, 0., 1. - stay ) ) );
		immersed = immersed.fraction( stay );
		// Once the sheet shallows below the bubbles they are exposed to air.
		if ( immersed.metres > depth )
			cap.add( immersed.remove( 1. - depth / immersed.metres ) );
		return std::max( 0., before - volume() );
	}
};
} // namespace orra::physics::interface_air
