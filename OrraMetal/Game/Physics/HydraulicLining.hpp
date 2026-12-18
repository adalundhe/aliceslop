#pragma once
#include "Game/Physics/LayerExchange.hpp"
#include "Resources/Generated/Fabric.hpp"
#include <array>
#include <utility>

// Constitutive response of a physical patch. Input is the uppermost
// supporting layer and its actual loose cover. The two remain separate
// receivers even when a fine grain and its substrate share a substance.
namespace orra::physics::wetting {
struct InterfaceScale {
	double wetting, conductivity;
	static InterfaceScale at( Fluid ref, Fluid f, double normal ) {
		if ( !( normal >= 0 && std::isfinite( normal ) && ref.valid() && ref.tensionNm > 0 && f.valid() ) )
			throw std::invalid_argument( "Invalid reference for solid contact" );
		return { std::sqrt( f.tensionNm / ref.tensionNm * ( ref.viscosityPaS / f.viscosityPaS ) ),
				 ref.nu() / f.nu() * normal / gravity };
	}
};
struct SolidContact {
	// Per square metre covered by this solid. Compiled once from the
	// placed material, before integration with other parts of a face.
	float connectedM{}, capillaryM{}, coatM{}, wick{}, pass{}, roughM{}, n2{}, pin{};
	float kgM2{}, failureJm2{}, compliancePaInv{};
	static SolidContact from( const resources::Fabric::Data& d, float thicknessM, Fluid ref ) {
		const auto p = Porous::make( thicknessM, d.connectedFraction, d.capillaryFraction, d.retainedMm,
									 d.sorptivityKgM2RootS, d.conductivityMps, ref );
		const auto angle = Angles::degrees( d.advancingDeg, d.recedingDeg );
		if ( !( d.manningN >= 0 && d.roughnessM >= 0 && d.dryDensityKgM3 > 0 && d.durabilityJm2 > 0 &&
				d.compliancePerPa >= 0 &&
				std::isfinite( d.manningN + d.roughnessM + d.dryDensityKgM3 + d.durabilityJm2 +
							   d.compliancePerPa ) ) )
			throw std::invalid_argument( "Nonphysical surface material" );
		return { float( p.connectedM ),
				 float( p.capillaryM ),
				 float( p.coatM ),
				 float( p.sorptivityMRootS ),
				 float( p.conductivityMps ),
				 d.roughnessM,
				 d.manningN * d.manningN,
				 float( angle.recedingCos - angle.advancingCos ),
				 d.dryDensityKgM3 * thicknessM,
				 d.durabilityJm2,
				 d.compliancePerPa };
	}
	double volumeFraction( double remaining, double pressurePa ) const {
		return remaining / ( 1. + compliancePaInv * std::max( pressurePa, 0. ) );
	}
	double capacityKgM2( double densityKgM3, double remaining, double pressurePa ) const {
		return double( connectedM ) * volumeFraction( remaining, pressurePa ) * densityKgM3;
	}
	Porous state( InterfaceScale scale, double remaining, double pressurePa ) const {
		// Compression consumes available void space first. The liquid expelled
		// by reduced storage returns to the surface in divide(). No mass is
		// created on unloading. Pore geometry beyond compression is unresolved.
		const double v = volumeFraction( remaining, pressurePa );
		return { connectedM * v, capillaryM * v, coatM, wick * scale.wetting, pass * scale.conductivity };
	}
};
struct SurfaceResponse {
	double mobile{}, pore{}, coat{}, percolated{}, coatFraction{}, n2{}, pin{}, roughM{};
	double held() const { return coat + pore; }
	double total() const { return mobile + held() + percolated; }
	void add( const SurfaceResponse& s, double fraction ) {
		mobile += fraction * s.mobile;
		pore += fraction * s.pore;
		coat += fraction * s.coat;
		percolated += fraction * s.percolated;
		coatFraction += fraction * s.coatFraction;
		n2 += fraction * s.n2;
		pin += fraction * s.pin;
		roughM += fraction * s.roughM;
	}
};
struct Lining {
	SolidContact support, loose;
	template <class Section> static Lining from( const Section& s, Fluid ref ) {
		if ( !( s.body.thicknessM > 0 && s.deposit.thicknessM >= 0 ) )
			throw std::invalid_argument( "Missing solid support" );
		return { SolidContact::from( s.body.data, s.body.thicknessM, ref ),
				 s.deposit.thicknessM > 0 ? SolidContact::from( s.deposit.data, s.deposit.thicknessM, ref )
										  : SolidContact{} };
	}
};
// The previous charges are stored as mass. A change of liquid density
// therefore cannot make a wet pore silently lose or take up liquid.
struct Absorbed {
	float baseKgM2{}, coverKgM2{};
	double amount() const { return double( baseKgM2 ) + coverKgM2; }
	SurfaceResponse respond( const Lining& bed, InterfaceScale scale, Fluid f, double totalM, double seconds,
							 double creditM, double normalPa = 0., double baseLeft = 1.,
							 double coverLeft = 1. ) {
		if ( !( totalM >= 0 && seconds >= 0 && creditM >= 0 && baseLeft >= 0 && baseLeft <= 1 &&
				coverLeft >= 0 && coverLeft <= 1 && std::isfinite( totalM + seconds + normalPa ) ) )
			throw std::invalid_argument( "Invalid contact load" );
		const double mass = amount();
		const double m = mass > f.densityKgM3 * totalM ? totalM / mass : 1. / f.densityKgM3;
		double priorBase = baseKgM2 * m;
		double priorCover = coverKgM2 * m;
		const auto ground = bed.support.state( scale, baseLeft, normalPa );
		double surface = std::max( 0., totalM - priorBase - priorCover );
		// The remaining volume above the substrate is split into a path
		// across grains and their exposed interstices as wear strips the face.
		const double cover = bed.loose.kgM2 > 0 ? coverLeft : 0.;
		const double through = surface * ( 1. - cover );
		double entered = through, heldCover = 0.;
		if ( cover > 0 ) {
			const auto deposit = bed.loose.state( scale, 1., normalPa );
			const auto depth = priorCover / cover;
			auto top = divide( deposit, depth + surface, depth, seconds );
			heldCover = cover * top.poreM;
			entered += cover * top.percolatedM;
		}
		// Explicitly route pore water from missing cover back to the surface.
		const auto body = divide( ground, priorBase + entered, priorBase, seconds, creditM );
		const auto retained = body.poreM + heldCover;
		baseKgM2 = float( body.poreM * f.densityKgM3 );
		coverKgM2 = float( heldCover * f.densityKgM3 );
		const auto areaSum = [&]( double a, double b ) { return a + cover * ( b - a ); };
		const double cap = areaSum( bed.support.coatM, bed.loose.coatM );
		const double outer = std::max( 0., totalM - retained - body.percolatedM );
		const double coat = std::min( cap, outer );
		return { outer - coat,
				 retained,
				 coat,
				 body.percolatedM,
				 cap > 0 ? coat / cap : 0,
				 areaSum( bed.support.n2, bed.loose.n2 ),
				 areaSum( bed.support.pin, bed.loose.pin ),
				 areaSum( bed.support.roughM, bed.loose.roughM ) };
	}
};
} // namespace orra::physics::wetting
