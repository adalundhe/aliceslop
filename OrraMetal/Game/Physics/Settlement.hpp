#pragma once
#include "Game/Physics/AirGrain.hpp"
#include "Game/Lighting/Incandescence.h"
#include "Game/Physics/SurfaceFrame.h"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Resources/Generated/Settlement.hpp"
#include "Game/Graphs/Generated/GrainCapture.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace orra::physics::surface {
enum class Status : uint8_t {
	Applied,
	Unchanged,
	Partial,
	Full,
	Unsupported,
	Invalid,
	Stale,
	Unhandled,
	Capacity
};
// kg and heatJ describe the entire material packet. Its optical weight
// belongs to the renderer. Radius is that of one physical grain.
struct Parcel {
	FieldKind kind{};
	double kg{}, heatJ{};
	float radiusM{}, closingMps{}, slipMps{};
};
struct Receipt {
	Status status = Status::Unchanged;
	double retainedKg{}, rejectedKg{}, retainedHeatJ{}, rejectedHeatJ{}, cooledJ{};
};
struct Lift {
	uint64_t receiver{};
	V3 localCm{}, pointCm{}, normal{};
	FieldKind kind{};
	double kg{}, heatJ{}, workJ{}, detachmentJ{};
	float radiusM{}, birthFraction{};
};
struct Climate {
	uint64_t step{};
	float wetness{}, airC = 18;
	bool valid() const { return wetness >= 0 && wetness <= 1 && std::abs( airC ) < 100; }
};
inline Receipt decline( Status status, const Parcel& packet ) {
	return { status, 0, packet.kg >= 0. && std::isfinite( packet.kg ) ? packet.kg : 0., 0,
			 packet.heatJ >= 0. && std::isfinite( packet.heatJ ) ? packet.heatJ : 0. };
}

namespace settled {
using Properties = resources::Settlement::Data;
using Profile = Resource<Properties>;
inline constexpr auto profiles = [] {
	std::array<const Profile*, unsigned( FieldKind::Count )> entries{};
	for ( const auto& p : resources::Settlement::all ) {
		const auto& d = p.data;
		const auto* carrier = resources::AirGrain::find( d.grain );
		if ( !p.uuid || !carrier || carrier->data.kind >= entries.size() || entries[carrier->data.kind] ||
			 !( d.captureMps > 0 && d.captureMps <= 10 && d.obliquity >= 0 && d.obliquity <= 1 &&
				d.wetBinding >= 1 && d.wetBinding <= 12 && d.scourRatio > 0 && d.scourRatio <= 10 &&
				d.launchMps > 0 && d.launchMps <= 8 && d.wetBrightness > 0 && d.wetBrightness <= 1 &&
				d.roughness > 0 && d.roughness <= 1 ) )
			throw std::invalid_argument( "Invalid settling material" );
		entries[carrier->data.kind] = &p;
	}
	return entries;
}();
inline constexpr const Profile* profile( FieldKind kind ) {
	return kind < FieldKind::Count ? profiles[unsigned( kind )] : nullptr;
}
inline constexpr unsigned count = resources::Settlement::all.size();
inline constexpr unsigned index( FieldKind kind ) {
	const auto* p = profile( kind );
	return p ? unsigned( p - resources::Settlement::all.data() ) : count;
}
inline constexpr FieldKind kind( unsigned i ) {
	return FieldKind( resources::AirGrain::find( resources::Settlement::all[i].data.grain )->data.kind );
}
static_assert( profile( FieldKind::Ash ) && profile( FieldKind::Dust ) && profile( FieldKind::Soot ) &&
			   profile( FieldKind::Ember ) && profile( FieldKind::Spark ) );
inline bool valid( const Parcel& p ) {
	return p.kg > 0 && std::isfinite( p.kg ) && p.heatJ >= 0 && std::isfinite( p.heatJ ) &&
		   p.radiusM >= 1.e-9f && p.radiusM < 1.f && p.closingMps >= 0 && p.closingMps <= 2.e4f &&
		   p.slipMps >= 0 && p.slipMps <= 2.e4f;
}
inline float referenceM( FieldKind type ) {
	const auto& grainData = grain( type );
	return .001f * std::sqrt( grainData.minMm * grainData.maxMm );
}
inline auto response( const Parcel& packet, float wet ) {
	const auto& d = profile( packet.kind )->data;
	const auto result =
		graph::GrainCapture::evaluate( { referenceM( packet.kind ) / packet.radiusM, d.captureMps, d.wetBinding,
										 wet, packet.closingMps, packet.slipMps, d.obliquity } );
	if ( !( result.retention >= 0 && result.retention <= 1 && result.thresholdMps > 0 &&
			std::isfinite( result.thresholdMps ) ) )
		throw std::domain_error( "Invalid capture graph" );
	return result;
}

// A bin stores the harmonic radius by mass. This preserves the summed
// sphere projected area under a merge, including unequal grain sizes.
struct Bin {
	double kg{}, heatJ{};
	float radiusM{};
	bool operator==( const Bin& ) const = default;
	double projectedM2( FieldKind type ) const {
		return kg > 0. ? .75 * kg / ( double( grain( type ).densityKgM3 ) * radiusM ) : 0.;
	}
	double kelvin( FieldKind type, float airC ) const {
		return 273.15 + airC + ( kg > 0. ? heatJ / ( kg * grain( type ).heatJkgK ) : 0. );
	}
	// One frozen coefficient over each event interval. Still-air Nu=2,
	// partial liquid contact and linearized radiation to ambient.
	double loss( FieldKind type, double seconds, float wet, float airC ) const {
		if ( !( heatJ > 0. && seconds > 0. ) )
			return 0.;
		const auto& g = grain( type );
		const double air = 273.15 + airC;
		const double ref = std::max( air, double( g.hotK ) );
		const double rad = 5.670374419e-8 * g.emissivity * ( air + ref ) * ( air * air + ref * ref );
		const double conductivity = std::lerp( .0264, .596, .25 * wet );
		const double rate =
			3. * ( conductivity / radiusM + rad ) / ( double( g.densityKgM3 ) * g.heatJkgK * radiusM );
		return -heatJ * std::expm1( -seconds * rate );
	}
};
struct Mixture {
	std::array<Bin, count> bins{};
	uint64_t step{};
	float wetness{}, airC = 18;
	bool operator==( const Mixture& ) const = default;
	double kg() const {
		double total = 0.;
		for ( const auto& b : bins )
			total += b.kg;
		return total;
	}
	double heat() const {
		double total = 0.;
		for ( const auto& b : bins )
			total += b.heatJ;
		return total;
	}
	void stamp( Climate climate ) {
		if ( !( heat() > 0. ) ) {
			step = 0;
			wetness = 0;
			airC = 18;
			return;
		}
		step = climate.step;
		wetness = climate.wetness;
		airC = climate.airC;
	}
	double cool( Climate climate ) {
		if ( !step && !heat() )
			return 0.;
		const double seconds = double( climate.step > step ? climate.step - step : 0 ) / SimulationHz;
		double loss = 0.;
		for ( unsigned i = 0; i < count; ++i ) {
			auto& b = bins[i];
			if ( !( b.heatJ > 0. ) )
				continue;
			const double dissipated = b.loss( kind( i ), seconds, wetness, airC );
			b.heatJ -= dissipated;
			loss += dissipated;
		}
		stamp( climate );
		return loss;
	}
	// Return unaccepted mass and its proportional heat to the moving carrier.
	Receipt land( const Parcel& packet, Climate climate, double limitKg ) {
		const auto type = packet.kind;
		if ( !profile( type ) )
			return decline( Status::Unsupported, packet );
		if ( !climate.valid() || !valid( packet ) || climate.step < step ||
			 !( packet.heatJ / ( packet.kg * grain( type ).heatJkgK ) <= 5000. ) )
			return decline( Status::Invalid, packet );
		// Determine whether the incident grain can stick to this receiver
		// before consulting engineering limits or the occupied mass.
		const double eligible = packet.kg * response( packet, climate.wetness ).retention;
		if ( !( eligible > 0. ) )
			return decline( Status::Unchanged, packet );
		const double room = std::max( 0., limitKg - kg() );
		if ( !room )
			return decline( Status::Full, packet );
		const double amount = std::min( room, eligible );
		auto& bin = bins[index( type )];
		double next = bin.kg + amount;
		if ( next - bin.kg > packet.kg || next - bin.kg > room )
			next = std::nextafter( next, bin.kg );
		const double taken = next - bin.kg;
		if ( !( taken > 0. ) )
			return decline( Status::Unchanged, packet );
		const double dissipated = cool( climate );
		const double absorbed = packet.heatJ * ( taken / packet.kg );
		if ( bin.kg == 0. )
			bin.radiusM = packet.radiusM;
		else if ( bin.radiusM != packet.radiusM )
			bin.radiusM = float( next / ( bin.kg / bin.radiusM + taken / packet.radiusM ) );
		bin.kg = next;
		bin.heatJ += absorbed;
		stamp( climate );
		return { taken == packet.kg ? Status::Applied : Status::Partial,
				 taken,
				 packet.kg - taken,
				 absorbed,
				 packet.heatJ - absorbed,
				 dissipated };
	}
};
// One candidate per material. Non-accepted offers are left on the solid.
struct Offers {
	std::array<Lift, count> items{};
	unsigned used{};
};
inline Offers lifted( const Mixture& bed, double slideJ, double scourJ, Climate climate ) {
	Offers result;
	double requested = 0.;
	for ( unsigned i = 0; i < count; ++i ) {
		const auto& b = bed.bins[i];
		if ( !( b.kg > 0 ) )
			continue;
		const auto type = kind( i );
		const auto& p = profile( type )->data;
		const float grab = response( { type, b.kg, b.heatJ, b.radiusM }, climate.wetness ).thresholdMps;
		const double bond = std::lerp( 1., double( p.wetBinding ), double( climate.wetness ) );
		const double share = -std::expm1( -slideJ * p.scourRatio / ( scourJ * bond * bond ) );
		const double mass = b.kg * share;
		if ( !( mass > 0. ) )
			continue;
		auto& q = result.items[result.used++];
		q.kind = type;
		q.radiusM = b.radiusM;
		q.kg = mass;
		q.detachmentJ = .5 * mass * grab * grab;
		q.workJ = .5 * mass * p.launchMps * p.launchMps;
		requested += q.detachmentJ + q.workJ;
	}
	// Limit the entire offer set together before invoking a receiver.
	// Reserve roundoff for both work sums. Never create a microscopic
	// airborne packet when subtraction would leave its bin unchanged.
	if ( requested > 0. ) {
		const double safe = slideJ * ( 1. - 16. * std::numeric_limits<double>::epsilon() );
		const double factor = std::min( 1., safe / requested );
		unsigned count = 0;
		for ( unsigned n = 0; n < result.used; ++n ) {
			auto q = result.items[n];
			const auto& b = bed.bins[index( q.kind )];
			const double desired = q.kg * factor;
			double after = b.kg - desired;
			if ( b.kg - after > desired )
				after = std::nextafter( after, b.kg );
			const double removed = b.kg - after;
			if ( !( removed > 0. ) )
				continue;
			const double scale = removed / q.kg;
			q.kg = removed;
			q.heatJ = b.heatJ - ( b.heatJ - b.heatJ * ( removed / b.kg ) );
			q.detachmentJ *= scale;
			q.workJ *= scale;
			result.items[count++] = q;
		}
		result.used = count;
	} else
		result.used = 0;
	return result;
}
struct Appearance {
	float opacity{};
	SurfacePigment pigment{};
};
inline Appearance appearance( Mixture bed, double areaM2, double limitKg, Climate climate ) {
	bed.cool( climate );
	V4 color{};
	V3 radiance{};
	double optical = 0., dust = 0., hot = 0.;
	for ( unsigned i = 0; i < count; ++i ) {
		const auto& b = bed.bins[i];
		if ( !( b.kg > 0 ) )
			continue;
		const auto type = kind( i );
		const auto& g = grain( type );
		const auto& p = profile( type )->data;
		const double projected = b.projectedM2( type ) / areaM2;
		const double extinction =
			type == FieldKind::Dust ? b.kg / limitKg : std::max( projected, b.kg * g.extinctionM2Kg / areaM2 );
		if ( type == FieldKind::Dust )
			dust = extinction;
		optical += extinction;
		const float darkening = std::lerp( 1.f, p.wetBrightness, climate.wetness );
		color += float( extinction ) * simd_make_float4( p.tint * darkening, p.roughness );
		const double temperature = b.kelvin( type, climate.airC );
		if ( temperature >= 800. ) {
			const double fraction = projected * g.emissivity;
			hot += fraction;
			radiance += float( fraction ) * field_light::incandescence( float( temperature ) );
		}
	}
	Appearance out;
	if ( float( optical ) > 0.f ) {
		out.opacity = float( std::min( dust, 1. ) -
							 ( 1. - std::min( dust, 1. ) ) * std::expm1( -std::max( 0., optical - dust ) ) );
		const auto finish = color / float( optical );
		out.pigment.colorRough = __builtin_convertvector( finish, simd_half4 );
	}
	if ( hot > 0. ) {
		// Convert each material at its own temperature before adding. Averaging temperatures loses bright
		// grains.
		const V4 emission = simd_make_float4( radiance, float( hot ) ) / float( std::max( 1., hot ) );
		out.pigment.glow = __builtin_convertvector( emission, simd_half4 );
	}
	return out;
}
} // namespace settled
} // namespace orra::physics::surface
