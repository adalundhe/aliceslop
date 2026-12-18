#pragma once
#include "Game/Physics/GatePose.hpp"
#include "Game/Physics/TidalGate.hpp"
#include "Resources/Generated/SluiceMetal.hpp"
#include <numbers>
#include <array>
#include <stdexcept>

namespace orra::physics::drainage {
// One hinge can span several hydraulic cells. The moment on each
// strip is a physical force, so weighting happens after integrating
// its own water column. A mean water level is only a display reading.
struct Tail {
	struct Band {
		water::Head level{};
		double fraction{};
	};
	static constexpr size_t limit = 12;
	std::array<Band, limit> sites{};
	size_t count{};
	Tail() = default;
	Tail( water::Head state ) {
		sites[0] = { state, 1. };
		count = 1;
	}
	double mean() const {
		double z = 0.;
		for ( size_t i = 0; i < count; ++i )
			z += sites[i].fraction * sites[i].level.levelM;
		return z;
	}
	bool valid() const {
		if ( !count || count > limit )
			return false;
		double total = 0.;
		for ( size_t i = 0; i < count; ++i ) {
			if ( !sites[i].level.valid() || !( sites[i].fraction > 0. ) )
				return false;
			total += sites[i].fraction;
		}
		return std::abs( total - 1. ) < 1.e-10;
	}
};
using FlapMetal = Resource<resources::SluiceMetal::Data>;
struct Sluice {
	double sillM{}, crownM{}, shaftM{}, bottomM{}, widthM{}, openRad{};
	const FlapMetal* plate{};
	bool valid() const {
		if ( !( plate && sillM < crownM && shaftM >= crownM && bottomM <= sillM && widthM > 0. &&
				openRad < 0. && openRad > -.5 * std::numbers::pi &&
				std::isfinite( sillM + crownM + shaftM + bottomM + widthM ) ) )
			return false;
		const auto& m = plate->data;
		return m.massKg > 0 && m.inertiaKgM2 > 0 && m.solidKgM3 > 0 && m.leverCm > 0 && m.outsetCm >= 0 &&
			   .01 * m.leverCm <= shaftM - bottomM && m.dragCd >= 0 && m.contraction > 0 &&
			   m.contraction <= 1 &&
			   std::isfinite( m.massKg + m.inertiaKgM2 + m.solidKgM3 + m.leverCm + m.outsetCm + m.dragCd );
	}
};
// Positive angles within the integrator open towards the tail.
// The exposed face has differential hydrostatic force normal to it.
// Water depth varies along the leaf. The band outside the clear
// passage belongs to the frame when shut. Its mass is never clipped.
struct Leaf {
	double radians{}, speed{};
	struct Load {
		double frontNm{}, backNm{}, airNm{}, weightNm{}, buoyancyNm{}, drag{};
		double driving() const { return frontNm - backNm + airNm - weightNm + buoyancyNm; }
	};
	static double moment( double a, double b, double axisLevel, double cosine ) {
		a = std::clamp( -axisLevel / cosine, a, b );
		const double d = b - a, h = std::max( 0., axisLevel + a * cosine );
		return d * ( h * ( a + .5 * d ) + cosine * d * ( .5 * a + d / 3. ) );
	}
	Load load( const Sluice& s, const water::Head& pit, const water::Head& river, double gravity ) const {
		const auto& p = s.plate->data;
		const double cs = std::cos( radians ), sn = std::sin( radians );
		const double a = s.shaftM - s.crownM, b = s.shaftM - s.sillM;
		const auto torque = [&]( const water::Head& h ) {
			return gravity * h.densityKgM3 * s.widthM * moment( a, b, h.levelM - s.shaftM, cs );
		};
		const double air = ( pit.pressurePa - river.pressurePa ) * .5 * s.widthM * ( b * b - a * a );
		const double y = .01 * ( p.leverCm * sn + p.outsetCm * cs );
		const double weight = p.massKg * gravity * y;
		const auto start = [&]( const water::Head& h ) {
			return std::clamp( ( s.shaftM - h.levelM ) / cs, a, b );
		};
		const double f = start( pit ), r = start( river );
		// Common submerged thickness contributes lift. Plane pressure
		// already accounts for the water specific to either side.
		const double k = std::max( f, r ), ratio = ( b - k ) / ( b - a );
		const double buoyancy = ( p.massKg / double( p.solidKgM3 ) ) *
								std::min( pit.densityKgM3, river.densityKgM3 ) * gravity * ratio *
								( .5 * ( k + b ) * sn + .01 * p.outsetCm * cs );
		// Integrate |ωs|²s over the swept, wetted band on the leading side.
		const double t = speed > 0 ? r : f;
		const double drag = .125 * p.dragCd * s.widthM * ( speed > 0 ? river : pit ).densityKgM3 * ( b - t ) *
							( b + t ) * ( b * b + t * t );
		return { torque( pit ), torque( river ), air, weight, buoyancy, drag };
	}
	Load load( const Sluice& s, const water::Head& pit, const Tail& tail, double g ) const {
		if ( tail.count == 1 )
			return load( s, pit, tail.sites[0].level, g );
		Load sum{};
		for ( size_t i = 0; i < tail.count; ++i ) {
			const auto& b = tail.sites[i];
			const auto t = load( s, pit, b.level, g );
			sum.frontNm += b.fraction * t.frontNm;
			sum.backNm += b.fraction * t.backNm;
			sum.airNm += b.fraction * t.airNm;
			sum.weightNm += b.fraction * t.weightNm;
			sum.buoyancyNm += b.fraction * t.buoyancyNm;
			sum.drag += b.fraction * t.drag;
		}
		return sum;
	}
	// Limit the hydraulically effective aperture by the bottom gap
	// and the two triangular side gaps, and by the clear parent opening.
	double opening( const Sluice& s ) const {
		const double a = s.shaftM - s.crownM, b = s.shaftM - s.sillM;
		return std::clamp(
			std::sin( radians ) * ( s.widthM * b + ( b * b - a * a ) ) / ( s.widthM * ( b - a ) ), 0., 1. );
	}
	bool settled() const { return radians == 0. && speed == 0.; }
	void advance( const Sluice& s, const water::Head& pit, const Tail& river, double gravity, double dt ) {
		if ( !( s.valid() && pit.valid() && river.valid() && gravity >= 0. && std::isfinite( gravity ) &&
				dt >= 0. && std::isfinite( dt ) && std::isfinite( radians + speed ) && radians >= 0. &&
				radians <= -s.openRad ) )
			throw std::domain_error( "Invalid tide gate" );
		// Event driven. A seated valve under adverse pressure has no
		// angular work, however long the intervening dry spell.
		if ( settled() && load( s, pit, river, gravity ).driving() <= 0. )
			return;
		while ( dt > 0. ) {
			const auto p = load( s, pit, river, gravity );
			const double h = std::min( dt, 1. / 480. );
			const double inv = h / s.plate->data.inertiaKgM2;
			const double v0 = speed;
			const double target = speed + p.driving() * inv;
			const double v = 2. * target / ( 1. + std::sqrt( 1. + 4. * inv * p.drag * std::abs( target ) ) );
			radians += .5 * h * ( v0 + v );
			speed = v;
			dt -= h;
			if ( radians <= 0. || radians >= -s.openRad ) {
				const bool shut = radians <= 0.;
				radians = shut ? 0. : -s.openRad;
				speed = 0.;
				const double q = load( s, pit, river, gravity ).driving();
				if ( shut ? q <= 0. : q >= 0. )
					break;
			}
		}
	}
};
} // namespace orra::physics::drainage
