#pragma once
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"
#include "Game/Physics/RigidMass.hpp"
#include "Engine/Physics/Thermo/Enthalpy.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Physics/Thermo/WaveModes.hpp"
#include "Resources/Generated/FluidResponse.hpp"
#include <limits>
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <numbers>
#include <span>
#include <vector>

namespace orra::physics {
namespace water {
// Means over the wet portion of one interval. An uncoupled dry
// contact is all-zero. Available surface water excludes prior intake
// reservations by the ordered body callbacks in this solve.
struct Contact {
	uint64_t reach{};
	V3 pointCm{}, currentMps{};
	float fraction{}, wetTime{}, densityKgM3{}, submergedM3{};
	double availableM3{};
	V3 centreCm{};
	float surfaceCm{}, bedCm{};
};

// One continuous interval on a driven path. Fractions are local to
// [from,to]. Dry has no duration or reach. Non-admissions are explicit
// so a consumer cannot mistake missing work for a physical exit.
enum class TransitState : uint8_t { Dry, Wet, Invalid, Duplicate, Capacity };
struct Transit {
	TransitState state{ TransitState::Dry };
	uint64_t reach{};
	float begin{}, end{}, fraction{};
	V3 centreCm{}, currentMps{};
	bool startsWet{}, endsWet{};
};

// The segment fraction is local to [from,to]. An empty receipt has no reach.
struct Entry {
	uint64_t reach{};
	V3 pointCm{}, currentMps{};
	float fraction{}, densityKgM3{};
};
// A splash is one physical sphere. Preserve the ticket and admitted
// kilograms until the ordered particle owner settles it exactly once.
struct Cargo {
	uint64_t id{};
	double kg{};
};
// Physical source of an admitted drop. A prescribed column has no
// associated phase or temperature. Its density and tension still apply.
struct Parcel {
	uint64_t source{};
	Uuid material{};
	double temperatureK{}, pressurePa{};
	float densityKgM3{}, tensionNm{};
	bool valid() const {
		return source && std::isfinite( densityKgM3 ) && densityKgM3 > 0.f && std::isfinite( tensionNm ) &&
			   tensionNm > 0.f && std::isfinite( temperatureK + pressurePa ) && temperatureK >= 0. &&
			   pressurePa >= 0. && ( !material || ( temperatureK > 0. && pressurePa > 0. ) );
	}
};

// Extensive enthalpy and dissolved mass follow the admitted ticket,
// independent of page lifetime or a change of receiver.
struct Condensed {
	liquids::Charge retained{};
	// Keep the actual specific volume used for the hydraulic debit.
	// Particle and shading caches are rounded only for display.
	double iceKg{}, densityKgM3{};
	static Condensed launch( const Parcel& p, double kg ) {
		if ( !p.material )
			return {};
		const auto profile = ::engine::physics::thermo::catalog::find( p.material );
		if ( !profile )
			throw std::logic_error( "Missing airborne material" );
		ORRA_MARK_MODULE_RAN( "Physics/Thermo/Enthalpy" );
		return { liquids::charge( *profile, p.temperatureK, p.pressurePa, kg ), 0., p.densityKgM3 };
	}
};
struct ThermalReceipt {
	Cargo issued{}, remaining{};
	Parcel start{}, end{};
	Condensed before{}, after{};
	// Vapor enthalpy already includes sensible and latent terms. heatJ
	// is net accepted heat from air into this parcel. rejectedJ stays
	// with the gas. Vapor has its own momentum and never becomes export.
	double heatJ{}, vaporKg{}, vaporJ{}, rejectedJ{};
	V3 pointCm{}, vaporNs{};
	float begin{}, fraction{};
	// A negative mass moment marks an isolated source without a
	// residence history. Zero is a valid epoch on an authored chart.
	double vaporBirthKgS = -1., vaporOriginalKg{};
};
struct Suspended {
	Cargo cargo{};
	Parcel source{};
	float radiusCm{};
};
struct UncoupledGas {};
inline constexpr unsigned maxFlights = 1024;
// One read-only receipt before the velocity changes at contact.
// A solid ID is a generation-qualified receiver from the sweep.
// Its destination parcel remains empty. Only the authority that
// accepts a Transfer may move these kilograms into another ledger.
enum class Landing : uint8_t { Exit, Solid, Liquid, Expired, Roof };
enum class Disposition : uint8_t { Return, Transfer, Denied };
struct SettlementArrival {
	Cargo cargo;
	Parcel source, destination;
	uint64_t receiver{};
	Landing landing{};
	float fraction{};
	V3 pointCm{}, momentumNs{}, relativeNs{};
	Condensed condensed{};
	// A valid hydraulic support can be empty. The recipient decides if
	// it can accept delivery or must park the unmodified incoming charge.
	int site = -1;
	liquids::Charge resident{};
	V3 normal{}; // Upward support normal of a non-rigid roof.
	// Extensive residence history of the actual returning charge.
	double birthKgS = -1., originalKg{};
	liquids::Portion incoming() const {
		if ( !source.material || !condensed.retained.massKg )
			return {};
		return { ::engine::physics::thermo::catalog::find( source.material ), condensed.retained,
				 source.pressurePa, condensed.densityKgM3 };
	}
};
struct SameMaterial {
	Disposition operator()( const SettlementArrival& a ) const {
		if ( a.landing == Landing::Exit )
			return Disposition::Transfer;
		if ( a.landing != Landing::Liquid )
			return Disposition::Denied;
		const auto& p = a.source;
		const auto& q = a.destination;
		// Prescribed columns have no material or energy equation.
		// State-bearing arrivals need explicit authority for mixing.
		if ( !p.material && !q.material )
			return Disposition::Return;
		const auto profile = ::engine::physics::thermo::catalog::find( p.material );
		if ( !profile || a.condensed.iceKg > 0. ||
			 a.condensed.retained.saltKg != a.cargo.kg * .001 * profile->data.salinityGkg )
			return Disposition::Denied;
		return p.material == q.material && p.temperatureK == q.temperatureK && p.pressurePa == q.pressurePa
				   ? Disposition::Return
				   : Disposition::Denied;
	}
};
struct Splash {
	Cargo cargo{};
	uint64_t reach{}, seed{};
	V3 positionCm{}, velocityMps{};
	float radiusCm{}, start{};
	Parcel parcel{};
};
enum class Admission : uint8_t { Denied, Accepted };

// Cell-centred interpolation changes polynomial at every centre plane.
// Track those planes in increasing local segment time, including when
// traversal is reversed. Amanatides and Woo, pp. 2–3.
struct Cut {
	double next = 2, step = 2;
	Cut( double cell, double rate, double begin ) {
		if ( rate == 0 )
			return;
		const double start = cell + rate * begin;
		const double plane = rate > 0 ? std::floor( start ) + 1 : std::ceil( start ) - 1;
		next = ( plane - cell ) / rate;
		step = 1. / std::abs( rate );
		if ( next <= begin )
			next += step;
	}
};
// Lower pole minus the bilinear surface on one patch is a quadratic.
// Select the descending root. Positive gaps at both ends can still
// bracket two roots. The rationalized branch avoids cancellation.
inline double firstEntry( double left, double middle, double right ) {
	const double a = 2 * ( left + right - 2 * middle ), b = right - left - a;
	const double disc = b * b - 4 * a * left;
	if ( !( disc > 0 ) )
		return 2;
	const double root = std::sqrt( disc );
	double u;
	if ( b < 0 )
		u = 2 * left / ( root - b );
	else if ( a < 0 )
		u = ( -b - root ) / ( 2 * a );
	else
		return 2;
	return u >= 0 && u <= 1 ? u : 2;
}

// Fraction of the whole volume and its first moment / total volume,
// expressed about the centre of mass in world metres. Subtracting two
// sections clips the liquid to the bed even in very shallow channels.
struct Section {
	float fraction{};
	V3 momentM{};

	Section operator-( Section other ) const { return { fraction - other.fraction, momentM - other.momentM }; }
};

// Integrate a finite spherical slab directly. Two rounded cumulative
// fractions can both be exactly one while their upper cap is still wet.
inline Section sphereSlab( double radius, double low, double high, double toMetres = 1. ) {
	if ( !( radius > 0 ) || !( high > low ) || high <= -radius || low >= radius )
		return {};
	if ( high >= radius && low <= -radius )
		return { 1, {} };
	const double a = std::max( -1., low / radius ), b = std::min( 1., high / radius );
	const double span = b - a, ends = ( 1. - a ) * ( 1. + a ) + ( 1. - b ) * ( 1. + b );
	const double volume = .125 * span * ( 3. * ends + span * span );
	const double first = ( 3. / 16. ) * ( radius * toMetres ) * span * ( a + b ) * ends;
	return { float( volume ), V3{ 0, 0, float( first ) } };
}
inline Section sphereBelow( float radius, float planeM ) {
	return sphereSlab( radius, -radius, planeM );
}

namespace clipping {
// Unit cube cut along widths a >= b >= c. Signs, axis order and physical
// half lengths are restored only after subtracting both cuts in double.
struct Integral {
	double fraction{}, x{}, y{}, z{};
};
inline Integral rectangle( double a, double b, double t ) {
	// The cumulative area and the two first moments are polynomials
	// between the four projected vertices 0,b,a,a+b.
	if ( t <= 0. )
		return {};
	if ( t >= a + b )
		return { 1., 0., 0., 0. };
	const bool mirror = t > .5 * ( a + b );
	const double h = mirror ? a + b - t : t;
	Integral s;
	if ( h < b ) {
		s.fraction = .5 * h * h / ( a * b );
		s.x = s.fraction * ( 2. * h / ( 3. * a ) - 1. );
		s.y = s.fraction * ( 2. * h / ( 3. * b ) - 1. );
	} else {
		s.fraction = ( h - .5 * b ) / a;
		s.x = s.fraction * ( s.fraction - 1. ) + ( b * b ) / ( 12. * a * a );
		s.y = -b / ( 6. * a );
	}
	if ( mirror )
		s.fraction = 1. - s.fraction;
	return s;
}
inline Integral cap( double a, double b, double c, double distance ) {
	// The small cap of either end. In a central cut along one dominant
	// axis the limiting coordinate is linear across the entire end face.
	const double t = ( .5 * a - distance ) + .5 * ( b + c );
	if ( t <= 0. )
		return {};
	if ( t >= b + c ) {
		const double f = .5 - distance / a;
		return { f, f * ( f - 1. ) + ( b * b + c * c ) / ( 12. * a * a ), -b / ( 6. * a ), -c / ( 6. * a ) };
	}
	if ( c == 0. )
		return rectangle( a, b, t );
	// Integrate each cubic piece over the shortest projected side.
	// Two Gauss nodes exactly integrate these moments. Even a nearly
	// parallel face contributes its true first moment.
	double begin = 0;
	Integral result;
	for ( double breakPoint : { t - a, t - b, t } ) {
		const double end = std::min( 1., breakPoint / c );
		if ( end <= begin )
			continue;
		const double weight = .5 * ( end - begin ), midpoint = begin + weight;
		const double offset = .5773502691896257645 * weight;
		for ( double z : { midpoint - offset, midpoint + offset } ) {
			const auto s = rectangle( a, b, t - c * z );
			result.fraction += weight * s.fraction;
			result.x += weight * s.x;
			result.y += weight * s.y;
			result.z += weight * ( 2. * z - 1. ) * s.fraction;
		}
		if ( end >= 1. )
			break;
		begin = end;
	}
	return result;
}
} // namespace clipping
inline Section boxSlab( V3 half, simd_quatf q, double low, double high, double toMetres = 1. ) {
	if ( !( high > low ) )
		return {};
	const V3 up = simd_act( simd_conjugate( q ), V3{ 0, 0, 1 } );
	const double widths[]{ 2. * std::abs( up.x ) * half.x, 2. * std::abs( up.y ) * half.y,
						   2. * std::abs( up.z ) * half.z };
	const double extent = .5 * ( widths[0] + widths[1] + widths[2] );
	if ( high <= -extent || low >= extent || !( extent > 0 ) )
		return {};
	if ( high >= extent && low <= -extent )
		return { 1, {} };
	int i = 0, j = 1, k = 2;
	if ( widths[i] < widths[j] )
		std::swap( i, j );
	if ( widths[j] < widths[k] )
		std::swap( j, k );
	if ( widths[i] < widths[j] )
		std::swap( i, j );
	const auto cap = [&]( double plane ) {
		return clipping::cap( widths[i], widths[j], widths[k], std::abs( plane ) );
	};
	const auto top = cap( high ), bottom = cap( low );
	// Reflection through the centre exchanges volume with its complement
	// while preserving the signed first moment of a below-plane cut.
	const double fraction = low >= 0	? bottom.fraction - top.fraction
							: high <= 0 ? top.fraction - bottom.fraction
										: ( 1. - top.fraction ) - bottom.fraction;
	if ( !( fraction > 0 ) )
		return {};
	V3 coefficient{};
	coefficient[i] = float( top.x - bottom.x );
	coefficient[j] = float( top.y - bottom.y );
	coefficient[k] = float( top.z - bottom.z );
	V3 moment{};
	const float f = std::min( 1.f, float( fraction ) );
	for ( int axis = 0; axis < 3; ++axis )
		moment[axis] =
			float( toMetres * std::copysign( half[axis], up[axis] ) ) * std::clamp( coefficient[axis], -f, f );
	return { f, simd_act( q, moment ) };
}
inline Section boxBelow( V3 halfM, simd_quatf q, float planeM ) {
	return boxSlab( halfM, q, -std::numeric_limits<double>::infinity(), planeM );
}

inline Section section( const Body& b, float surfaceCm, float bedCm ) {
	const double top = double( surfaceCm ) - b.positionCm.z, bottom = double( bedCm ) - b.positionCm.z;
	return b.shape.kind == Geometry::Sphere
			   ? sphereSlab( b.shape.halfCm.x, bottom, top, .01 )
			   : boxSlab( b.shape.halfCm, simd_quaternion( b.rotation ), bottom, top, .01 );
}

// Shared contact, wave and resolution parameters. A physical fill
// replaces the reference transport coefficients at its own state.
using Response = resources::FluidResponse::Data;
using Profile = Resource<Response>;
inline constexpr const auto& standard = resources::FluidResponse::QuayWater;
constexpr bool validResponse( const Response& d ) {
	constexpr auto max = std::numeric_limits<float>::max();
	const auto physical = []( float x ) { return x > 0 && x <= std::numeric_limits<float>::max(); };
	const auto rate = []( float x ) { return x >= 0 && x <= std::numeric_limits<float>::max(); };
	return physical( d.viscosityPaS ) && physical( d.tensionNm ) && rate( d.bulkDecayPerS ) &&
		   rate( d.detailDecayPerS ) && rate( d.retentionDepthM ) && rate( d.boxSpinDecayPerS ) &&
		   rate( d.boxSpinGain ) && physical( d.foamLifetimeS ) && rate( d.foamThresholdPerS ) &&
		   rate( d.foamGain ) && physical( d.foamDepthM ) && physical( d.minimumWavelengthCm ) &&
		   d.minimumWavelengthCm <= d.maximumWavelengthCm && d.maximumWavelengthCm <= max &&
		   d.amplitudePerWavelength >= 0 && d.amplitudePerWavelength <= 1 && d.amplitudePerDepth >= 0 &&
		   d.amplitudePerDepth <= 1 && d.tangentialImpact >= 0 && d.tangentialImpact <= 1 &&
		   d.windShortestM >= .005f && d.windShortestM < d.windLongestM && d.windLongestM <= 2.f &&
		   rate( d.windOnsetMps ) && d.windOnsetMps < d.windFullMps && d.windFullMps <= 100.f &&
		   rate( d.frictionVelocityRatio ) && d.frictionVelocityRatio <= 1 && rate( d.windGrowth ) &&
		   d.windGrowth <= 1 && physical( d.windMixPerS ) && rate( d.windSlopePerMps ) &&
		   d.windSlopePerMps <= 1 && rate( d.windSlopeLimit ) && d.windSlopeLimit <= 1.f / 32.f &&
		   d.windFetchM >= .01f && d.windFetchM <= 100.f && d.bankFeatherM >= .01f && d.bankFeatherM <= 10.f &&
		   d.filmReferenceM > 0 && d.filmReferenceM <= .01f && d.residualDensityKgM3 >= .01f &&
		   d.residualDensityKgM3 <= 1.e5f && d.sheetSpeedRatio > 0 && d.sheetSpeedRatio <= 1 &&
		   d.sheetRadiusRatio > 0 && d.sheetRadiusRatio <= 1 && rate( d.sprayWorkFraction ) &&
		   d.sprayWorkFraction <= 1 && rate( d.sprayMassFraction ) && d.sprayMassFraction <= 1 &&
		   d.spraySizeRatio > 0 && d.spraySizeRatio <= 1 && d.sprayMinRadiusCm >= .001f &&
		   d.sprayMinRadiusCm <= d.sprayMaxRadiusCm && d.sprayMaxRadiusCm <= 1.f && rate( d.sprayYield ) &&
		   d.sprayYield <= 1 && rate( d.sprayTangentRatio ) && d.sprayTangentRatio <= 1 &&
		   d.sprayMinVertical > 0 && d.sprayMinVertical <= 1 && d.rainWaveRadM >= 20.f &&
		   d.rainWaveRadM <= 1000.f && d.rainHalfWidthCm >= .1f && d.rainHalfWidthCm <= 20.f &&
		   d.rainReferenceMm >= .6f && d.rainReferenceMm <= 5.8f && rate( d.rainWorkRatio ) &&
		   d.rainWorkRatio <= 1 && d.rainDecayPerS >= .1f && d.rainDecayPerS <= 100.f &&
		   rate( d.rainTrackedShare ) && d.rainTrackedShare <= 1 && rate( d.rainSlopeLimit ) &&
		   d.rainSlopeLimit <= 1.f / 32.f;
}
static_assert( validResponse( standard.data ) );

// The speed criterion is Taylor–Culick retraction of a sheet. Its
// thickness and the launch-size closure are bounded authored mappings,
// not a cavity solver. See FluidResearch for calibration and limits.
struct Sheet {
	float speedMps{}, meanRadiusCm{};
	unsigned count{};
	double viscousJkg{};
};
inline float sheetThickness( float R, float depthM, float gravity, float density, const Response& d ) {
	float thickness = std::min( d.sheetRadiusRatio * R, depthM );
	if ( gravity > 0 )
		thickness = std::min( thickness, std::sqrt( d.tensionNm / ( density * gravity ) ) );

	return thickness;
}
inline Sheet sheetAtThickness( float radiusCm, float thickness, float downwardMps, float density,
							   const Response& d ) {
	const float R = .01f * radiusCm;
	if ( !( thickness > 0 && downwardMps > 0 ) )
		return {};
	const float speed = d.sheetSpeedRatio * downwardMps;
	const float free = speed * speed - 2.f * d.tensionNm / ( density * thickness );
	if ( !( free > 0 ) )
		return {};
	const float we = 2.f * R * density * downwardMps * downwardMps / d.tensionNm;
	const float quarter = std::sqrt( std::sqrt( we ) );
	return { std::sqrt( free ), d.spraySizeRatio * radiusCm / quarter,
			 unsigned( std::min( 16.f, d.sprayYield * quarter * quarter * quarter ) ) };
}

// Inviscid curtain. Kept as an upper bound and independent control.
inline Sheet sheet( float radiusCm, float depthM, float downwardMps, float gravity, float density,
					const Response& d ) {

	return sheetAtThickness( radiusCm, sheetThickness( .01f * radiusCm, depthM, gravity, density, d ),
							 downwardMps, density, d );
}
// Free expansion after emergence. A wall jet already paid for its
// wetted climb and never enters this branch. The assumed biaxial
// strain rate is speed / spread. Integrating its Newtonian dissipation
// 6 nu (speed / spread)^2 from thickness to impact radius gives a
// speed decrement independent of rendering or solver frequency.
inline double stretchLossMps( double fromM, double toM, double nuM2s ) {
	return 6. * nuM2s * ( ( toM - fromM ) / toM ) / fromM;
}
inline Sheet entrySheet( float radiusCm, float depthM, float downwardMps, float gravity, float density,
						 const Response& d ) {
	const float radius = .01f * radiusCm;
	if ( !( radius > 0 && density > 0 && downwardMps > 0 && d.viscosityPaS >= 0 ) )
		return {};
	const float h = sheetThickness( radius, depthM, gravity, density, d );
	if ( !( h > 0 ) )
		return {};
	const float v0 = d.sheetSpeedRatio * downwardMps;
	const double loss = stretchLossMps( h, radius, double( d.viscosityPaS ) / density );
	if ( !( v0 > loss ) )
		return {};
	const float speed = float( v0 - loss );
	const float equivalent = std::min( downwardMps, speed / d.sheetSpeedRatio );
	auto out = sheetAtThickness( radiusCm, h, equivalent, density, d );
	if ( out.count ) {
		const double after = d.sheetSpeedRatio * equivalent;
		out.viscousJkg = .5 * ( double( v0 ) - after ) * ( double( v0 ) + after );
	}
	return out;
}
inline double dropKg( float radiusCm, float density ) {
	const double r = double( radiusCm ) * .01;
	return ( 4. * std::numbers::pi / 3. ) * r * r * r * density;
}
// Choose the actual float passed to the particle owner first. A
// nearest-rounded cube root can otherwise overdraw the last column.
inline float dropRadiusCm( float wanted, double capacityKg, float density, const Response& d ) {
	if ( !( capacityKg >= dropKg( d.sprayMinRadiusCm, density ) ) )
		return 0;
	float r = std::clamp( wanted, d.sprayMinRadiusCm, d.sprayMaxRadiusCm );
	if ( dropKg( r, density ) > capacityKg ) {
		r = std::min( r, float( 100. * std::cbrt( .75 * capacityKg / ( std::numbers::pi * density ) ) ) );
		if ( dropKg( r, density ) > capacityKg )
			r = std::nextafter( r, 0.f );
	}
	return r >= d.sprayMinRadiusCm && dropKg( r, density ) <= capacityKg ? r : 0;
}

// Torque on a sphere rotating in an unbounded Newtonian fluid.
// Liu and Prosperetti, table 1 and equations 3.5, 3.7. The bridge
// above Re=100 is continuous with the final numerical sample and
// approaches the high-Re boundary layer result.
inline float rotationFactor( float re ) {
	constexpr float input[]{ 0, 2, 10, 20, 50, 100 };
	constexpr float torque[]{ 1, 1.0038f, 1.0692f, 1.1980f, 1.5207f, 1.8781f };
	if ( re > 100 ) {
		constexpr float scale = 2.06f / 16.f;
		return std::sqrt( torque[5] * torque[5] + scale * scale * ( re - 100.f ) );
	}
	for ( int i = 1; i < 6; ++i )
		if ( re <= input[i] )
			return torque[i - 1] +
				   ( torque[i] - torque[i - 1] ) * ( ( re - input[i - 1] ) / ( input[i] - input[i - 1] ) );
	return torque[5];
}
// Power-equivalent resistance for an ellipsoid with the box half axes.
// The three components are h_i² ζ_i, in 1/m, in (8)–(10) of the
// plate-ellipsoid validation in Soft Matter C6SM02105K. One Carlson RD
// duplication (DLMF 19.26.20) advances all three integrals together.
// For an exact cube the calibrated resistances below are isotropic.
inline V3 boxStokesTerms( V3 h ) {
	const V3 squared = h * h;
	V3 q = squared, sum{};
	float weight = 1.f;
	const auto root = []( V3 x ) { return V3{ std::sqrt( x.x ), std::sqrt( x.y ), std::sqrt( x.z ) }; };
	for ( int n = 0; n < 10 && simd_reduce_max( q ) > 1.0005f * simd_reduce_min( q ); ++n ) {
		const V3 r = root( q );
		const V3 shifted = q + simd_dot( r, r.yzx );
		sum += 2.f * weight / ( r * shifted );
		q = .25f * shifted;
		weight *= .25f;
	}
	// The repeated axis has weight three. Around this weighted mean
	// the first-order error of the equal-axis remainder is zero.
	const V3 mean = .2f * ( simd_reduce_add( q ) + 2.f * q );
	return squared * ( sum + ( 2.f / 3.f ) * weight / ( mean * root( mean ) ) );
}

// Okada and Satoh (2019), eq. (14). Torque for a slowly rotating cube
// of edge d is 2.552 π μ d³ ω. Project the rectangular proxy onto its
// instantaneous kinetic energy, since the step accepts a scalar decay.
inline float boxSpinRate( const Body& b, float spin, float fraction, float density, float mass,
						  float effectiveDensity, const Response& d ) {
	if ( fraction <= 0.f || ( d.boxSpinDecayPerS == 0.f && d.boxSpinGain == 0.f ) )
		return 0.f;
	const V3 h = .01f * b.shape.halfCm;
	const float fast = ( d.boxSpinDecayPerS + d.boxSpinGain * spin ) * density * fraction / effectiveDensity;
	// Each ζ_i >= 2/(3 max(h)^3), giving a conservative lower
	// bound for the normalized rotational Reynolds number.
	const V3 lengths = h / simd_reduce_max( h );
	const float shortest = simd_reduce_min( h );
	if ( density * spin * shortest * shortest * lengths.x * lengths.y * lengths.z >= 201.f * d.viscosityPaS )
		return fast;
	const V3 u = boxStokesTerms( h ), s = h * h;
	const V3 w = simd_act( simd_conjugate( simd_quaternion( b.rotation ) ), b.angularRadS );
	const V3 energy = ( s.yzx + s.zxy ) * ( simd_length_squared( w ) > 1.e-20f ? w * w : V3{ 1, 1, 1 } );
	const float length = simd_reduce_add( energy / ( u.yzx + u.zxy ) ) / simd_reduce_add( energy );
	constexpr float pi = std::numbers::pi_v<float>;
	const float slow = 16.f * pi * 2.552f * d.viscosityPaS * length / mass;
	// Normalization gives ρ d² |ω|/(4 μ) on a cube. The crossover
	// is a closure choice. Keep the authored rapid-spin rate exactly.
	constexpr float scale = 1.5f * pi * 2.552f;
	const float re = scale * density * spin / ( effectiveDensity * slow );
	if ( re >= 200.f )
		return fast;
	const float t = re / 200.f;
	const float atJoin =
		d.boxSpinDecayPerS * density / effectiveDensity + ( 200.f / scale ) * d.boxSpinGain * slow;
	// Match the measured low-spin slope and the high-spin endpoint.
	// When authored resistance is weak, a harmonic interpolation keeps
	// torque nondecreasing in |ω| even if the decay rate must decrease.
	if ( atJoin < slow )
		return fraction * atJoin / std::lerp( atJoin / slow, 1.f, t );
	return fraction * std::lerp( slow, atJoin, t * t * ( 3.f - 2.f * t ) );
}
inline float angularResistance( const Body& b, float spin, float fraction, float density,
								const Response& d = standard.data ) {
	const float mass = massKg( b );
	const float effectiveDensity = mass / volumeM3( b.shape );
	if ( b.shape.kind == Geometry::Box )
		return boxSpinRate( b, spin, fraction, density, mass, effectiveDensity, d );
	const float r = .01f * b.shape.halfCm.x;
	const float re = r * r * spin * density / d.viscosityPaS;
	return 15.f * d.viscosityPaS * fraction * rotationFactor( re ) / ( effectiveDensity * r * r );
}
// Balance no-slip basal shear against downslope gravity in a laminar
// film with a stress-free surface and depth-averaged velocity.
inline float bedRate( float depth, float density, const Response& d = standard.data ) {
	return 3.f * d.viscosityPaS / ( density * depth * depth );
}
// The same force balance governs a viscous skin and an open column.
inline Dispersion dispersion( float k, float depth, float gravity, float density,
							  const Response& d = standard.data ) {
	ORRA_MARK_MODULE_RAN( "Physics/Thermo/WaveModes" );
	return modes::surface( k, depth, gravity, density, d.tensionNm, d.viscosityPaS );
}

// Area of the submerged silhouette along slip. For a sphere, u is the
// coordinate parallel to projected up in the unit disk. Lines that need
// to reach the bed or surface before hitting liquid trace two elliptical
// arcs. The middle band is an unobstructed portion of the circular disk.
inline float sphereAreaM2( float r, float bottomM, float surfaceM, float upDotDir ) {
	const double a = std::max( -1., double( bottomM ) / r ), b = std::min( 1., double( surfaceM ) / r );
	if ( a >= b )
		return 0;
	constexpr double pi = std::numbers::pi;
	if ( a <= -1 && b >= 1 )
		return float( pi * r * r );
	const double c = std::min( 1., std::abs( double( upDotDir ) ) );
	const double s = std::sqrt( 1. - c * c );
	if ( s == 0 ) {
		const double nearest = std::clamp( 0., a, b );
		return float( pi * r * r * ( 1. - nearest * nearest ) );
	}
	const auto primitive = []( double x ) {
		if ( x <= -1. )
			return -.5 * pi;
		if ( x >= 1. )
			return .5 * pi;
		return std::asin( x ) + x * std::sqrt( 1. - x * x );
	};
	double area = primitive( b / s ) - primitive( a / s );
	const auto end = [&]( double z ) {
		const double rr = 1. - z * z;
		return rr <= 0. ? 0. : c * rr * ( .5 * pi + primitive( z * c / ( s * std::sqrt( rr ) ) ) );
	};
	if ( c > 0 )
		area += end( a ) + end( -b );
	return float( area * r * r );
}

// Fraction below a horizontal plane of a rectangular face. The two
// projected side lengths yield a trapezoidal density (triangle if equal).
inline double faceBelow( double first, double second, double plane ) {
	const double u = std::min( first, second ), v = std::max( first, second );
	const double cut = plane + .5 * ( u + v );
	if ( cut >= u + v )
		return 1;
	if ( cut <= 0 )
		return 0;
	if ( cut < u )
		return .5 * cut * cut / ( u * v );
	if ( cut <= v )
		return ( cut - .5 * u ) / v;
	const double over = u + v - cut;
	return 1. - .5 * over * over / ( u * v );
}
inline float boxAreaM2( V3 halfM, simd_quatf q, float bottomM, float surfaceM, V3 dir ) {
	if ( surfaceM <= bottomM )
		return 0;
	const V3 up = simd_act( simd_conjugate( q ), V3{ 0, 0, 1 } );
	const V3 local = simd_abs( simd_act( simd_conjugate( q ), dir ) );
	const V3 centre = halfM * up;
	const V3 width = 2.f * simd_abs( centre );
	const V3 faceArea = 4.f * halfM.yzx * halfM.zxy;
	const float extent = .5f * simd_reduce_add( width );
	if ( surfaceM <= -extent || bottomM >= extent )
		return 0;
	if ( surfaceM >= extent && bottomM <= -extent )
		return simd_dot( local, faceArea );
	// Cauchy's projection formula. Recover the cap areas from closure
	// of the oriented face area vectors below each of the two planes.
	double twice = 0, lowerCap = 0, upperCap = 0;
	for ( int i = 0; i < 3; ++i ) {
		const double u = width[( i + 1 ) % 3], v = width[( i + 2 ) % 3];
		for ( int sign : { -1, 1 } ) {
			const double z = sign * double( centre[i] );
			const double low = faceArea[i] * faceBelow( u, v, bottomM - z );
			const double high = faceArea[i] * faceBelow( u, v, surfaceM - z );
			twice += local[i] * ( high - low );
			lowerCap -= sign * up[i] * low;
			upperCap -= sign * up[i] * high;
		}
	}
	return float( .5 *
				  ( twice + std::abs( dir.z ) * ( std::max( 0., lowerCap ) + std::max( 0., upperCap ) ) ) );
}

// Force per relative speed, kg/s. Evaluating Cd * Re removes the
// singularity at zero speed and gives 6 pi mu r for a whole slow sphere.
inline float sphereDragKgS( float r, float areaM2, float speed, float density,
							const Response& d = standard.data ) {
	const float re = 2.f * r * speed * density / d.viscosityPaS;
	if ( re >= 1000.f )
		return .22f * density * speed * areaM2;
	return 6.f * d.viscosityPaS * areaM2 / r * ( 1.f + .15f * std::pow( re, .687f ) );
}

// Okada and Satoh (2019), eq. (11), and Bagheri and Bonadonna (2016),
// eq. (34). Substitute actual limiting resistances so the whole cube is
// isotropic for creeping flow and retains its projected pressure at speed.
inline float boxDragKgS( V3 halfM, V3 local, float area, float speed, float density, const Response& d ) {
	if ( area <= 0 )
		return 0.f;
	constexpr float cubeCd = 1.07f, pi = std::numbers::pi_v<float>;
	const float pressure = .5f * density * cubeCd * area * speed;
	// φ >= 2/max(h) bounds even the largest creeping coefficient.
	const float upper = 1.384f * 8.f * pi * d.viscosityPaS * simd_reduce_max( halfM );
	const float full = simd_dot( simd_abs( local ), 4.f * halfM.yzx * halfM.zxy );
	const float inertial = .5f * density * cubeCd * full * speed;
	if ( inertial >= 20.f * upper )
		return pressure;
	const V3 terms = boxStokesTerms( halfM );
	// By integrating d(s/Δ)/ds, φ = sum h_i² ζ_i.
	const float viscous = 1.384f * 16.f * pi * d.viscosityPaS *
						  simd_dot( local * local, 1.f / ( simd_reduce_add( terms ) + terms ) );
	if ( inertial >= 20.f * viscous )
		return pressure;
	// x = Re k_N/k_S. Avoid dividing by speed, even at exact rest.
	const float x = ( 24.f / .46f ) * ( inertial / viscous ), y = std::cbrt( x );
	const float mixed = viscous * ( 1.f + .125f * y * y ) + inertial * x / ( x + 5330.f );
	// Use the first meeting with the pressure asymptote. Partial
	// immersion scales both limits by the same measured silhouette.
	return std::max( pressure, mixed * std::clamp( area / full, 0.f, 1.f ) );
}
inline float dragKgS( const Body& b, float bottomM, float surfaceM, V3 dir, float speed, float density,
					  const Response& d = standard.data ) {
	const V3 halfM = b.shape.halfCm * .01f;
	if ( b.shape.kind == Geometry::Sphere ) {
		const float area = sphereAreaM2( halfM.x, bottomM, surfaceM, dir.z );
		return sphereDragKgS( halfM.x, area, speed, density, d );
	}
	const auto q = simd_quaternion( b.rotation );
	const float area = boxAreaM2( halfM, q, bottomM, surfaceM, dir );
	return boxDragKgS( halfM, simd_act( simd_conjugate( q ), dir ), area, speed, density, d );
}
} // namespace water
} // namespace orra::physics
