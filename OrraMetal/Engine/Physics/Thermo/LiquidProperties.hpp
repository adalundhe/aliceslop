#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#include "Engine/Physics/Thermo/WaterEquation.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace engine::physics::thermo {
struct Data {
	uint32_t law = 1u;
	uint32_t vaporLaw = 1u;
	uint32_t viscosityLaw = 0u;
	float salinityGkg = 0.f;
	float minK = 253.15f;
	float maxK = 383.15f;
	float referenceK = 293.15f;
	float densityKgM3 = 998.21f;
	float expansionPerK = 0.000207f;
	float bulkPa = 2.18e9f;
	float viscosityPaS = 0.001001567f;
	float viscosityActivationK = 0.f;
	float tensionNm = 0.07274f;
	float tensionSlopeNmK = 0.f;
	float cpJkgK = 4184.f;
	float cpSlope = 0.f;
	float conductivityWmK = 0.598f;
	float conductivitySlope = 0.f;
	float freezingK = 273.1525f;
	float fusionJkg = 333550.f;
	float boilReferenceK = 373.1243f;
	float latentJkg = 2256400.f;
	float molarKg = 0.018015268f;
	float refractiveIndex = 1.333f;
};
using Profile = engine::core::Resource<Data>;

namespace catalog {
inline constexpr std::array<Profile, 6> all{ {
	// FreshWater (IAPWS-95 aqueous reference)
	{ engine::core::Uuid{
		  { 0x39, 0xc6, 0x2f, 0x93, 0x26, 0xbd, 0x4b, 0xa6, 0xb1, 0x49, 0xd8, 0x3f, 0x76, 0x12, 0xa5, 0x37 } },
	  Data{ 1u,		   1u,			 0u,		   0.f,		 253.15f,	383.15f,   293.15f,		 998.21f,
			0.000207f, 2180000000.f, 0.001001567f, 0.f,		 0.07274f,	0.f,	   4184.f,		 0.f,
			0.598f,	   0.f,			 273.1525f,	   333550.f, 373.1243f, 2256400.f, 0.018015268f, 1.333f } },
	// Seawater (35 g/kg standard ocean salinity)
	{ engine::core::Uuid{
		  { 0xae, 0x28, 0x0e, 0x2d, 0x78, 0xef, 0x41, 0x8b, 0x83, 0xc4, 0x37, 0x8f, 0x88, 0xf9, 0x78, 0xd0 } },
	  Data{ 1u,		   1u,			 0u,		35.f,	  271.15f, 383.15f,	  293.15f,		1024.8f,
			0.000257f, 2300000000.f, 0.001076f, 0.f,	  0.0737f, 0.f,		  3994.f,		0.f,
			0.59f,	   0.f,			 271.24f,	333550.f, 373.64f, 2256400.f, 0.018015268f, 1.339f } },
	// Ethanol (DIPPR 101 saturation, Andrade viscosity)
	{ engine::core::Uuid{
		  { 0x86, 0xbd, 0xad, 0x40, 0xf8, 0x90, 0x4d, 0xef, 0x92, 0x65, 0xab, 0x58, 0xf7, 0x26, 0xde, 0xcb } },
	  Data{ 2u,		 2u,	   1u,		 0.f,		  273.15f,	   366.63f,
			293.15f, 790.37f,  0.00118f, 870000000.f, 0.001186f,   1741.7632206247588f,
			0.0223f, -8.4e-5f, 2400.f,	 7.5f,		  0.171f,	   -0.00022f,
			159.f,	 108000.f, 351.5f,	 853000.f,	  0.04606844f, 1.361f } },
	// Glycerol (Cheng 2008 viscosity correlation)
	{ engine::core::Uuid{
		  { 0xfc, 0xcd, 0x98, 0xd5, 0xb5, 0x03, 0x4e, 0xe4, 0xa8, 0x4c, 0xf6, 0x04, 0x25, 0xe8, 0x6b, 0xbb } },
	  Data{ 2u,		   3u,			 2u,	   0.f,		 273.15f, 373.15f,	293.15f,	 1261.3f,
			0.000503f, 4540000000.f, 1.41383f, 0.f,		 0.0634f, -8.8e-5f, 2401.7f,	 2.738f,
			0.285f,	   0.00013f,	 291.8f,   199000.f, 563.f,	  852000.f, 0.09209382f, 1.473f } },
	// Silicone20 (20 cSt non-volatile PDMS fluid)
	{ engine::core::Uuid{
		  { 0x63, 0xa6, 0xc5, 0xb9, 0x2e, 0x33, 0x42, 0xd2, 0xb5, 0xf2, 0x30, 0x2f, 0xfd, 0x1a, 0x76, 0x54 } },
	  Data{ 2u,		 0u,	3u,		  0.f,			273.15f,   373.15f,
			298.15f, 950.f, 0.00107f, 1000000000.f, 0.019f,	   1692.4939984337332f,
			0.0206f, 0.f,	1600.f,	  0.f,			0.142256f, 0.f,
			0.f,	 0.f,	0.f,	  0.f,			0.f,	   1.4009f } },
	// Silicone100 (100 cSt non-volatile PDMS fluid)
	{ engine::core::Uuid{
		  { 0x6d, 0xf3, 0xf1, 0x89, 0xaf, 0x48, 0x46, 0x8c, 0xbe, 0xa1, 0x22, 0xc7, 0x3b, 0xc8, 0x74, 0x70 } },
	  Data{ 2u,		 0u,	3u,		  0.f,			273.15f,   373.15f,
			298.15f, 966.f, 0.00096f, 1000000000.f, 0.0966f,   1739.3672451476502f,
			0.0209f, 0.f,	1500.f,	  0.f,			0.154808f, 0.f,
			0.f,	 0.f,	0.f,	  0.f,			0.f,	   1.4025f } },
} };
inline constexpr const Profile& FreshWater = all[0];
inline constexpr const Profile& Seawater = all[1];
inline constexpr const Profile& Ethanol = all[2];
inline constexpr const Profile& Glycerol = all[3];
inline constexpr const Profile& Silicone20 = all[4];
inline constexpr const Profile& Silicone100 = all[5];

constexpr const Profile* find( engine::core::Uuid id ) noexcept {
	for ( const auto& item : all ) {
		if ( item.uuid == id )
			return &item;
	}
	return nullptr;
}
} // namespace catalog

inline constexpr const Profile& fresh = catalog::FreshWater;
inline constexpr double atmospherePa = 101325.;
enum class VaporLaw : uint32_t { Nonvolatile, Water, Ethanol, Integrated };
enum class ViscosityLaw : uint32_t { Water, Andrade, Glycerol, Kinematic };
enum class Family : uint32_t { Aqueous = 1, Expansion = 2 };

struct LiquidProfileEntry {
	std::string name{};
	engine::core::Uuid uuid{};
	Data data{};

	[[nodiscard]] Profile asProfile() const noexcept { return Profile{ uuid, data }; }
};

struct LiquidPropertiesConfig {
	double atmospherePa = 101325.0;
	double minPressurePa = 1000.0;
	double maxPressurePa = 1.e7;
	double maxDepthM = 20000.0;
	double maxLowCompressionRatio = 0.02;
	std::vector<LiquidProfileEntry> profiles{};

	[[nodiscard]] const LiquidProfileEntry* findProfile( std::string_view name ) const noexcept {
		for ( const auto& entry : profiles ) {
			if ( entry.name == name )
				return &entry;
		}
		return nullptr;
	}

	[[nodiscard]] const LiquidProfileEntry* findProfile( engine::core::Uuid id ) const noexcept {
		for ( const auto& entry : profiles ) {
			if ( entry.uuid == id )
				return &entry;
		}
		return nullptr;
	}

	[[nodiscard]] static engine::core::ConfigResult<LiquidPropertiesConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		LiquidPropertiesConfig out{};
		out.atmospherePa = r.requireDouble( "atmosphere_pa", 1000.0, 1.e7 );
		out.minPressurePa = r.requireDouble( "min_pressure_pa", 1.0, 1.e6 );
		out.maxPressurePa = r.requireDouble( "max_pressure_pa", 1.e5, 1.e9 );
		if ( r.ok() && out.minPressurePa >= out.maxPressurePa )
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_pressure_pa",
					"min_pressure_pa must be < max_pressure_pa" );
		if ( r.ok() && ( out.atmospherePa < out.minPressurePa || out.atmospherePa > out.maxPressurePa ) )
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "atmosphere_pa",
					"atmosphere_pa must be within [min_pressure_pa, max_pressure_pa]" );
		out.maxDepthM = r.requireDouble( "max_depth_m", 1.0, 100000.0 );
		out.maxLowCompressionRatio = r.requireDouble( "max_low_compression_ratio", 1.e-4, 0.25 );

		auto parseHexNibble = []( char c, uint8_t& dst ) noexcept -> bool {
			if ( c >= '0' && c <= '9' ) {
				dst = static_cast<uint8_t>( c - '0' );
				return true;
			}
			if ( c >= 'a' && c <= 'f' ) {
				dst = static_cast<uint8_t>( 10 + ( c - 'a' ) );
				return true;
			}
			if ( c >= 'A' && c <= 'F' ) {
				dst = static_cast<uint8_t>( 10 + ( c - 'A' ) );
				return true;
			}
			return false;
		};
		auto parseUuid = [&]( std::string_view s, engine::core::Uuid& dst ) noexcept -> bool {
			if ( s.size() != 36u || s[8] != '-' || s[13] != '-' || s[18] != '-' || s[23] != '-' )
				return false;
			static constexpr std::array<size_t, 16> kOff{ 0,  2,  4,  6,  9,  11, 14, 16,
														  19, 21, 24, 26, 28, 30, 32, 34 };
			for ( size_t i = 0; i < 16u; ++i ) {
				uint8_t hi = 0, lo = 0;
				if ( !parseHexNibble( s[kOff[i]], hi ) || !parseHexNibble( s[kOff[i] + 1u], lo ) )
					return false;
				dst.bytes[i] = static_cast<uint8_t>( ( hi << 4u ) | lo );
			}
			return true;
		};

		r.requireObjectArray( "liquids", 1u, 64u, [&]( size_t, engine::core::ConfigReader& l ) {
			LiquidProfileEntry entry{};
			entry.name = l.requireString( "name" );
			const std::string uuidStr = l.requireString( "uuid" );
			if ( l.ok() && !parseUuid( uuidStr, entry.uuid ) )
				l.fail( engine::core::ConfigErrorCode::RangeViolation, "uuid",
						"invalid canonical UUID string" );
			entry.data.law = l.requireUint( "law", 1u, 2u );
			entry.data.vaporLaw = l.requireUint( "vapor_law", 0u, 3u );
			entry.data.viscosityLaw = l.requireUint( "viscosity_law", 0u, 3u );
			entry.data.salinityGkg = l.requireFloat( "salinity_g_kg", 0.f, 42.f );
			entry.data.minK = l.requireFloat( "min_k", 1.f, 2000.f );
			entry.data.maxK = l.requireFloat( "max_k", 1.f, 2000.f );
			entry.data.referenceK = l.requireFloat( "reference_k", 1.f, 2000.f );
			if ( l.ok() && entry.data.minK >= entry.data.maxK )
				l.fail( engine::core::ConfigErrorCode::RangeViolation, "min_k", "min_k must be < max_k" );
			if ( l.ok() &&
				 ( entry.data.referenceK < entry.data.minK || entry.data.referenceK > entry.data.maxK ) )
				l.fail( engine::core::ConfigErrorCode::RangeViolation, "reference_k",
						"reference_k must be within [min_k, max_k]" );
			entry.data.densityKgM3 = l.requireFloat( "density_kg_m3", 1.f, 1.e5f );
			entry.data.expansionPerK = l.requireFloat( "expansion_per_k", -0.1f, 0.1f );
			entry.data.bulkPa = l.requireFloat( "bulk_pa", 1.e5f, 1.e12f );
			entry.data.viscosityPaS = l.requireFloat( "viscosity_pa_s", 1.e-7f, 1.e5f );
			entry.data.viscosityActivationK = l.requireFloat( "viscosity_activation_k", 0.f, 50000.f );
			entry.data.tensionNm = l.requireFloat( "tension_n_m", 1.e-5f, 10.f );
			entry.data.tensionSlopeNmK = l.requireFloat( "tension_slope_n_m_k", -0.1f, 0.1f );
			entry.data.cpJkgK = l.requireFloat( "cp_j_kg_k", 10.f, 50000.f );
			entry.data.cpSlope = l.requireFloat( "cp_slope", -1000.f, 1000.f );
			entry.data.conductivityWmK = l.requireFloat( "conductivity_w_m_k", 1.e-4f, 1000.f );
			entry.data.conductivitySlope = l.requireFloat( "conductivity_slope", -10.f, 10.f );
			entry.data.freezingK = l.requireFloat( "freezing_k", 0.f, 2000.f );
			entry.data.fusionJkg = l.requireFloat( "fusion_j_kg", 0.f, 1.e7f );
			entry.data.boilReferenceK = l.requireFloat( "boil_reference_k", 0.f, 2000.f );
			entry.data.latentJkg = l.requireFloat( "latent_j_kg", 0.f, 1.e8f );
			entry.data.molarKg = l.requireFloat( "molar_kg", 0.f, 10.f );
			entry.data.refractiveIndex = l.requireFloat( "refractive_index", 1.f, 10.f );
			out.profiles.push_back( std::move( entry ) );
		} );

		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<LiquidPropertiesConfig>( std::move( status ).error() );
		return engine::core::configOk<LiquidPropertiesConfig>( std::move( out ) );
	}
};

// A pressure is absolute unless specifically marked as a gauge value.
// A zero phase threshold denotes a missing transition in this material's
// range. It is never interpreted as a transition at zero kelvin.
struct Properties {
	double kelvin{}, pressurePa{}, densityKgM3{}, viscosityPaS{}, tensionNm{}, bulkPa{}, expansionPerK{};
	double cpJkgK{}, conductivityWmK{}, boilingK{}, freezingK{}, latentJkg{}, fusionJkg{}, vaporPa{};
	double refractiveIndex{};
	bool fitted{}, subcooledExtension{};
	bool vaporCurve() const { return boilingK > 0; }
	bool solidCurve() const { return freezingK > 0; }
	bool superheated() const { return vaporCurve() && kelvin >= boilingK; }
	bool belowFusion() const { return solidCurve() && kelvin < freezingK; }
	double kinematicM2S() const { return viscosityPaS / densityKgM3; }
	double diffusivityM2S() const { return conductivityWmK / ( densityKgM3 * cpJkgK ); }
	double prandtl() const { return viscosityPaS * cpJkgK / conductivityWmK; }
	double capillaryLengthM( double acceleration ) const {
		if ( !( acceleration >= 0 && std::isfinite( acceleration ) ) )
			throw std::invalid_argument( "Liquid acceleration" );
		return acceleration > 0 ? std::sqrt( tensionNm / ( densityKgM3 * acceleration ) )
								: std::numeric_limits<double>::infinity();
	}
};
struct AtDepth {
	double gaugePa{}, absolutePa{}, densityKgM3{}, columnKgM2{};
};
// Integrate dp/dz=rho(p)*g through an isothermal column. The volume
// derivative is frozen at the reference state, not the pressure gradient.
// Use the conjugate root to retain the head of a sub-millimetre film.
inline AtDepth head( const Properties& surface, double depthM, double downMps2,
					 const LiquidPropertiesConfig& cfg ) {
	if ( !( depthM >= 0 && depthM <= cfg.maxDepthM && downMps2 >= 0 && downMps2 <= 1.e4 && surface.bulkPa > 0 &&
			surface.densityKgM3 > 0 && surface.pressurePa > 0 &&
			std::isfinite( surface.bulkPa + surface.densityKgM3 + surface.pressurePa ) ) )
		throw std::invalid_argument( "Liquid pressure column" );
	const double m = surface.densityKgM3 * depthM;
	const double load = m * downMps2, ratio = load / surface.bulkPa;
	if ( !( ratio < cfg.maxLowCompressionRatio ) )
		throw std::domain_error( "Column exceeds low compression model" );
	const double v = std::sqrt( 1. - 2. * ratio ), f = 2. / ( 1. + v ), gauge = load * f;
	return { gauge, surface.pressurePa + gauge, surface.densityKgM3 / v, m * f };
}
inline AtDepth head( const Properties& surface, double depthM, double downMps2 ) {
	return head( surface, depthM, downMps2, LiquidPropertiesConfig{} );
}
inline bool valid( const Data& p ) {
	const bool water = p.law == unsigned( Family::Aqueous );
	if ( !water && p.law != unsigned( Family::Expansion ) )
		return false;
	if ( ( p.vaporLaw == unsigned( VaporLaw::Water ) ) != water ||
		 ( p.viscosityLaw == unsigned( ViscosityLaw::Water ) ) != water )
		return false;
	const auto finite = []( double x ) { return std::isfinite( x ); };
	return p.minK > 0 && p.minK <= p.referenceK && p.referenceK <= p.maxK && p.maxK < 2000 &&
		   p.salinityGkg >= 0 && p.salinityGkg <= ( water ? 42.f : 0.f ) && p.densityKgM3 > 0 &&
		   p.densityKgM3 <= 1.e5f && p.bulkPa > 0 && finite( p.bulkPa ) && p.viscosityPaS > 0 &&
		   finite( p.viscosityPaS ) && p.viscosityActivationK >= 0 && finite( p.viscosityActivationK ) &&
		   p.viscosityLaw <= unsigned( ViscosityLaw::Kinematic ) &&
		   p.vaporLaw <= unsigned( VaporLaw::Integrated ) && p.cpJkgK > 0 && finite( p.cpJkgK ) &&
		   p.conductivityWmK > 0 && finite( p.conductivityWmK ) && p.tensionNm > 0 && finite( p.tensionNm ) &&
		   finite( p.expansionPerK ) && finite( p.cpSlope ) && finite( p.conductivitySlope ) &&
		   finite( p.tensionSlopeNmK ) && p.refractiveIndex >= 1 && p.refractiveIndex < 10 &&
		   ( ( p.freezingK == 0 && p.fusionJkg == 0 ) ||
			 ( p.freezingK > 0 && p.freezingK < 2000 && p.fusionJkg > 0 && finite( p.fusionJkg ) ) ) &&
		   ( ( !p.vaporLaw && p.boilReferenceK == 0 && p.latentJkg == 0 ) ||
			 ( p.vaporLaw && p.boilReferenceK > p.freezingK && p.boilReferenceK < 2000 && p.latentJkg > 0 &&
			   finite( p.latentJkg ) && p.molarKg > 0 && finite( p.molarKg ) ) );
}
// Dissolved solids lower the partial pressure of water. Use one
// activity for both the ambient flux and the bubble-point inversion.
inline double activity( double s ) {
	return std::exp( -4.58180e-4 * s - 2.04430e-6 * s * s );
}
inline double freezing( const Data& d, double pa, const LiquidPropertiesConfig& cfg ) {
	if ( d.law != unsigned( Family::Aqueous ) )
		return d.freezingK;
	const double s = d.salinityGkg;
	if ( s == 0 )
		return 273.1525 - 7.43e-8 * ( pa - cfg.atmospherePa );
	// UNESCO 44, practical salinity and sea pressure (dbar).
	const double sp = s * ( 35. / 35.16504 );
	return 273.15 + sp * ( -.0575 + .001710523 * std::sqrt( sp ) - .0002154996 * sp ) -
		   7.53e-8 * ( pa - cfg.atmospherePa );
}
inline double freezing( const Data& d, double pa ) {
	return freezing( d, pa, LiquidPropertiesConfig{} );
}
// Authored temperatures are stored as f32 K to 1 mK precision.
// Restore their decimal endpoints before applying validity checks.
inline double sourceK( float k ) {
	return std::round( double( k ) * 1000. ) / 1000.;
}
// Pokki et al., JCED, pure ethanol vapour pressure, DIPPR 101.
// A continuous saturation curve avoids branch jumps at record boundaries.
inline double ethanolLogPa( double k ) {
	return 73.304 - 7122.3 / k - 7.1424 * std::log( k ) + 2.8853e-6 * k * k;
}
inline double ethanolBoilK( double pa ) {
	constexpr double maxK = 513.9;
	const double v = std::log( pa );
	if ( !( v >= ethanolLogPa( 159. ) && v <= ethanolLogPa( maxK ) ) )
		throw std::domain_error( "Ethanol pressure range" );
	double lo = 159., hi = maxK, x = 351.45;
	for ( int i = 0; i < 32; ++i ) {
		const double y = ethanolLogPa( x ) - v;
		if ( std::abs( y ) < 1.e-12 )
			return x;
		if ( y < 0. )
			lo = x;
		else
			hi = x;
		const double next = x - y / ( 7122.3 / ( x * x ) - 7.1424 / x + 2. * 2.8853e-6 * x );
		x = ( next > lo && next < hi ) ? next : .5 * ( lo + hi );
	}
	throw std::domain_error( "Ethanol saturation did not converge" );
}
inline constexpr double gasConstant = 8.31446261815324;
inline double boiling( const Data& d, double pa, const LiquidPropertiesConfig& cfg ) {
	if ( !( pa > 0 && std::isfinite( pa ) ) )
		throw std::invalid_argument( "Absolute pressure required" );
	switch ( VaporLaw( d.vaporLaw ) ) {
		case VaporLaw::Nonvolatile:
			return 0;
		case VaporLaw::Water:
			return ordinary::boilingK( pa / activity( d.salinityGkg ) );
		case VaporLaw::Ethanol:
			return ethanolBoilK( pa );
		case VaporLaw::Integrated: {
			const double t = 1. / d.boilReferenceK - gasConstant * std::log( pa / cfg.atmospherePa ) /
														 ( double( d.molarKg ) * d.latentJkg );
			if ( !( t > 0 ) )
				throw std::domain_error( "Vapour pressure out of range" );
			return 1. / t;
		}
	}
	throw std::invalid_argument( "Unknown vapor law" );
}
inline double boiling( const Data& d, double pa ) {
	return boiling( d, pa, LiquidPropertiesConfig{} );
}
inline double vapor( const Data& d, double k, const LiquidPropertiesConfig& cfg ) {
	switch ( VaporLaw( d.vaporLaw ) ) {
		case VaporLaw::Nonvolatile:
			return 0;
		case VaporLaw::Water: {
			// Extension over supercooled liquid only. No sublimation.
			const auto a = activity( d.salinityGkg );
			if ( k >= ordinary::tripleK )
				return a * ordinary::saturation( k ).pa;
			const double t = k - 273.15;
			return a * 611.21 * std::exp( ( 18.678 - t / 234.5 ) * t / ( 257.14 + t ) );
		}
		case VaporLaw::Ethanol:
			return std::exp( ethanolLogPa( k ) );
		case VaporLaw::Integrated:
			return cfg.atmospherePa * std::exp( double( d.latentJkg ) * d.molarKg / gasConstant *
												( 1. / d.boilReferenceK - 1. / k ) );
	}
	throw std::invalid_argument( "Unknown vapor law" );
}
inline double vapor( const Data& d, double k ) {
	return vapor( d, k, LiquidPropertiesConfig{} );
}
inline double latent( const Data& d, double k ) {
	switch ( VaporLaw( d.vaporLaw ) ) {
		case VaporLaw::Water:
			return ordinary::latentJkg( std::max( ordinary::tripleK, k ) );
		case VaporLaw::Ethanol: {
			const double t = std::max( 298., k ) / 513.9;
			return 50430. * std::exp( .4475 * t ) * std::pow( 1. - t, .4989 ) / d.molarKg;
		}
		case VaporLaw::Integrated:
			return d.latentJkg;
		default:
			return 0;
	}
}
// Differences from the pure solvent. Concentrations are entered once
// as g per kg solution. The viscosity regression takes kg per kg.
inline double salineCp( double k, double s ) {
	const double t = k + .00025 * ( k - 273.15 ), q = s * s;
	const double a = 5.328 - .0976 * s + .000404 * q, b = -.006913 + .0007351 * s - 3.15e-6 * q;
	const double c = 9.6e-6 - 1.927e-6 * s + 8.23e-9 * q, d = 2.5e-9 + 1.666e-9 * s - 7.125e-12 * q;
	return 1000. * ( a + t * ( b + t * ( c + t * d ) ) );
}
inline double saltDensity( double t, double s ) {
	const double w = .001 * s;
	return w * ( 802. - 2.001 * t + .01677 * t * t - 3.060e-5 * t * t * t - 1.613e-5 * w * t * t );
}
inline void solution( Properties& r, const Data& d ) {
	const double k = r.kelvin, s = d.salinityGkg, c = k - 273.15, w = .001 * s;
	const auto pure = ordinary::reference( k );
	const double rho = 1. / pure.specificM3Kg + saltDensity( c, s );
	const double v0 = 1. / rho;
	const double bulk = pure.isothermalPa() * ( 1. + .0015 * s );
	const double v = v0 * ( 1. - ( r.pressurePa - 1.e5 ) / bulk );
	r.densityKgM3 = 1. / v;
	r.bulkPa = bulk - ( r.pressurePa - 1.e5 );
	const double rhoRate = -pure.dVdT / ( pure.specificM3Kg * pure.specificM3Kg ) +
						   w * ( -2.001 + .03354 * c - 9.18e-5 * c * c - 3.226e-5 * w * c );
	r.expansionPerK = -rhoRate / rho;
	r.viscosityPaS =
		pure.viscosityPaS *
		( 1. + w * ( 1.541 + .01998 * c - 9.52e-5 * c * c + w * ( 7.974 - .07561 * c + 4.724e-4 * c * c ) ) );
	r.tensionNm = pure.tensionNm * ( 1. + s * ( 3.766e-4 + 2.347e-6 * c ) );
	r.cpJkgK = pure.cpJkgK - k * pure.d2VdT2 * ( r.pressurePa - 1.e5 );
	if ( s > 0 )
		r.cpJkgK += salineCp( k, s ) - salineCp( k, 0 );
	r.conductivityWmK = pure.conductivityWmK / ( 1. + .00022 * s );
	r.subcooledExtension = k < ordinary::tripleK;
	r.fitted = s > 0 || r.pressurePa > 3.e5 || r.pressurePa < .05e6;
}
inline Properties evaluate( const Profile& profile, double kelvin, double absolutePa,
							const LiquidPropertiesConfig& cfg ) {
	const Data& d = profile.data;
	if ( !profile.uuid || !valid( d ) ||
		 !( kelvin >= sourceK( d.minK ) && kelvin <= sourceK( d.maxK ) && absolutePa >= cfg.minPressurePa &&
			absolutePa <= cfg.maxPressurePa ) )
		throw std::domain_error( "Invalid liquid property state" );
	Properties r{};
	r.kelvin = kelvin;
	r.pressurePa = absolutePa;
	r.refractiveIndex = d.refractiveIndex;
	r.freezingK = freezing( d, absolutePa, cfg );
	r.boilingK = boiling( d, absolutePa, cfg );
	r.fusionJkg = d.fusionJkg;
	r.latentJkg = latent( d, kelvin );
	r.vaporPa = vapor( d, kelvin, cfg );
	if ( d.law == unsigned( Family::Aqueous ) )
		solution( r, d );
	else {
		const double dt = kelvin - sourceK( d.referenceK ), pressure = absolutePa - cfg.atmospherePa;
		const double relativeVolume = 1. + dt * d.expansionPerK;
		r.bulkPa = d.bulkPa - pressure;
		r.densityKgM3 = d.densityKgM3 / ( relativeVolume * ( 1. - pressure / d.bulkPa ) );
		r.expansionPerK = d.expansionPerK / relativeVolume;
		r.viscosityPaS = d.viscosityPaS *
						 std::exp( d.viscosityActivationK * ( 1. / kelvin - 1. / sourceK( d.referenceK ) ) );
		if ( d.viscosityLaw == unsigned( ViscosityLaw::Kinematic ) )
			r.viscosityPaS *= r.densityKgM3 / d.densityKgM3;
		if ( d.viscosityLaw == unsigned( ViscosityLaw::Glycerol ) ) {
			double t = kelvin - 273.15;
			r.viscosityPaS = 12.1 * std::exp( ( t - 1233. ) * t / ( 9900. + 70. * t ) );
		}
		r.tensionNm = d.tensionNm + d.tensionSlopeNmK * dt;
		r.conductivityWmK = d.conductivityWmK + d.conductivitySlope * dt;
		r.cpJkgK = d.cpJkgK + d.cpSlope * dt;
		r.fitted = true;
	}
	if ( !( r.conductivityWmK > 0 && r.tensionNm > 0 && r.cpJkgK > 0 && r.viscosityPaS > 0 &&
			r.densityKgM3 > 0 && r.bulkPa > 0 &&
			( !d.vaporLaw || ( r.boilingK > r.freezingK && r.vaporPa > 0 && r.latentJkg > 0 ) ) &&
			std::isfinite( r.conductivityWmK + r.tensionNm + r.cpJkgK + r.viscosityPaS + r.densityKgM3 +
						   r.bulkPa + r.latentJkg + r.freezingK + r.boilingK + r.vaporPa + r.expansionPerK ) ) )
		throw std::domain_error( "Degenerate material model" );
	return r;
}
inline Properties evaluate( const Profile& profile, double kelvin, double absolutePa ) {
	return evaluate( profile, kelvin, absolutePa, LiquidPropertiesConfig{} );
}
inline Properties evaluate( const LiquidPropertiesConfig& cfg, std::string_view profileName, double kelvin,
							double absolutePa ) {
	const auto* entry = cfg.findProfile( profileName );
	if ( !entry )
		throw std::invalid_argument( "Unknown liquid profile name" );
	return evaluate( entry->asProfile(), kelvin, absolutePa, cfg );
}
inline Properties evaluate( const LiquidPropertiesConfig& cfg, std::string_view profileName, double kelvin ) {
	return evaluate( cfg, profileName, kelvin, cfg.atmospherePa );
}

// ============================================================================
// Bidirectional Bridge: LiquidProperties (IAPWS-95 / DIPPR) <-> LiquidSpecies
// ============================================================================

[[nodiscard]] inline std::optional<LiquidSpeciesKind>
trySpeciesKindForProfileUuid( engine::core::Uuid id ) noexcept {
	if ( id == catalog::FreshWater.uuid ) {
		return kLiquidSpeciesFreshWater;
	}
	if ( id == catalog::Seawater.uuid ) {
		return kLiquidSpeciesSeawaterBrine;
	}
	if ( id == catalog::Ethanol.uuid ) {
		return kLiquidSpeciesEthanolSolvent;
	}
	return std::nullopt;
}

[[nodiscard]] inline const Profile* findThermoProfileForSpecies( uint32_t speciesId ) noexcept {
	switch ( speciesId ) {
		case kLiquidSpeciesFreshWater:
			return &catalog::FreshWater;
		case kLiquidSpeciesSeawaterBrine:
			return &catalog::Seawater;
		case kLiquidSpeciesEthanolSolvent:
			return &catalog::Ethanol;
		default:
			return nullptr;
	}
}

[[nodiscard]] inline Data makeThermoDataFromSpecies( const LiquidSpeciesGpu& sp ) noexcept {
	if ( const Profile* exact = findThermoProfileForSpecies( sp.speciesId ) ) {
		return exact->data;
	}

	Data d{};
	d.law = static_cast<uint32_t>( Family::Expansion );
	d.viscosityLaw = static_cast<uint32_t>( ViscosityLaw::Andrade );
	d.salinityGkg = 0.f;

	const float refK = kLiquidRefTempK;
	const float freezeK = std::clamp( sp.freezingTempK, 50.f, 1500.f );
	const float boilK = std::clamp( sp.boilingTempK, freezeK + 1.f, 1950.f );
	const float minK = std::clamp( std::min( freezeK, refK - 20.f ), 50.f, refK );
	const float maxK = std::clamp( std::max( boilK, refK + 90.f ), refK + 1.f, 1990.f );

	d.minK = minK;
	d.maxK = maxK;
	d.referenceK = refK;
	d.densityKgM3 = std::clamp( sp.densityKgM3, 10.f, 99999.f );
	d.expansionPerK = ( ( sp.flags & kLiquidFlagHydrophobicOil ) != 0u ) ? 0.00072f : 0.00032f;
	d.bulkPa = ( ( sp.flags & kLiquidFlagHydrophobicOil ) != 0u ) ? 1.5e9f : 2.18e9f;
	d.viscosityPaS = std::clamp( sp.baseViscosityPaS, 1e-6f, 1e4f );
	d.viscosityActivationK = std::clamp( sp.viscosityActivationK, 0.f, 49000.f );

	const float sigmaRef = std::clamp( sp.surfaceTensionNm, 1e-4f, 2.f );
	const float maxSlopeNeg = -( 0.85f * sigmaRef ) / std::max( 1.f, maxK - refK );
	const float maxSlopePos = ( 0.85f * sigmaRef ) / std::max( 1.f, refK - minK );
	d.tensionNm = sigmaRef;
	d.tensionSlopeNmK = std::clamp( sp.dSigmaDtNmK, maxSlopeNeg, maxSlopePos );

	const bool isHydrocarbon = ( ( sp.flags & kLiquidFlagHydrophobicOil ) != 0u );
	d.cpJkgK = isHydrocarbon ? 2050.f : 3850.f;
	d.cpSlope = 0.f;
	d.conductivityWmK = isHydrocarbon ? 0.145f : 0.54f;
	d.conductivitySlope = 0.f;
	d.freezingK = freezeK;
	d.fusionJkg = isHydrocarbon ? 140000.f : 310000.f;

	if ( sp.vaporPressure20CPa > 0.5f && sp.volatilityScale > 1e-4f && boilK > refK + 0.5f ) {
		d.vaporLaw = static_cast<uint32_t>( VaporLaw::Integrated );
		d.boilReferenceK = boilK;
		const double invDelta = ( 1.0 / double( refK ) ) - ( 1.0 / double( boilK ) );
		const double pRatio = std::clamp( atmospherePa / double( sp.vaporPressure20CPa ), 1.05, 1.0e8 );
		const double molarEnthalpyJ =
			std::clamp( ( gasConstant * std::log( pRatio ) ) / std::max( invDelta, 1e-6 ), 12000.0, 120000.0 );
		d.molarKg = isHydrocarbon ? 0.120f : 0.018015268f;
		d.latentJkg = static_cast<float>( molarEnthalpyJ / double( d.molarKg ) );
	} else {
		d.vaporLaw = static_cast<uint32_t>( VaporLaw::Nonvolatile );
		d.boilReferenceK = 0.f;
		d.latentJkg = 0.f;
		d.molarKg = 0.f;
	}
	d.refractiveIndex = std::clamp( sp.ior589, 1.0f, 9.9f );
	return d;
}

[[nodiscard]] inline Profile makeThermoProfileFromSpecies( const LiquidSpeciesGpu& sp ) noexcept {
	if ( const Profile* exact = findThermoProfileForSpecies( sp.speciesId ) ) {
		return *exact;
	}
	engine::core::Uuid id{};
	// Deterministic v4-shaped synthetic UUID keyed to speciesId (strictly non-zero).
	id.bytes[0] = 0x51u;
	id.bytes[1] = 0x4Cu;
	id.bytes[2] = 0x53u;
	id.bytes[3] = 0x50u;
	id.bytes[4] = static_cast<uint8_t>( ( sp.speciesId >> 24u ) & 0xFFu );
	id.bytes[5] = static_cast<uint8_t>( ( sp.speciesId >> 16u ) & 0xFFu );
	id.bytes[6] = static_cast<uint8_t>( 0x40u | ( ( sp.speciesId >> 8u ) & 0x0Fu ) );
	id.bytes[7] = static_cast<uint8_t>( sp.speciesId & 0xFFu );
	id.bytes[8] = 0x80u;
	id.bytes[15] = static_cast<uint8_t>( ( sp.speciesId & 0xFFu ) ^ 0xA5u );
	return Profile{ id, makeThermoDataFromSpecies( sp ) };
}

[[nodiscard]] inline Properties evaluateSpeciesProperties( const LiquidSpeciesGpu& sp, double kelvin,
														   double absolutePa = atmospherePa,
														   float shearRatePerS = 0.0f, float gelFrac01 = 0.0f,
														   const LiquidPropertiesConfig& cfg = {} ) {
	const Profile prof = makeThermoProfileFromSpecies( sp );
	Properties props = evaluate( prof, kelvin, absolutePa, cfg );
	if ( ( sp.flags & ( kLiquidFlagNonNewtonian | kLiquidFlagCoagulates ) ) != 0u ) {
		props.viscosityPaS = static_cast<double>(
			evalEffectiveViscosityPaS( sp, shearRatePerS, gelFrac01, static_cast<float>( kelvin - 273.15 ) ) );
	}
	return props;
}

[[nodiscard]] inline LiquidSpeciesGpu
makeLiquidSpeciesFromProfile( const Profile& profile, uint32_t speciesId = kLiquidSpeciesBuiltinCount,
							  double kelvin = 293.15, double absolutePa = atmospherePa ) {
	if ( const auto kind = trySpeciesKindForProfileUuid( profile.uuid ); kind.has_value() ) {
		LiquidSpeciesGpu sp = makeBuiltinLiquidSpecies( static_cast<uint32_t>( *kind ) );
		if ( speciesId != kLiquidSpeciesBuiltinCount ) {
			sp.speciesId = speciesId;
		}
		return sp;
	}
	const Properties p = evaluate( profile, kelvin, absolutePa );
	LiquidSpeciesGpu sp = makeBuiltinLiquidSpecies( kLiquidSpeciesFreshWater );
	sp.speciesId = speciesId;
	sp.flags = ( profile.data.vaporLaw == static_cast<uint32_t>( VaporLaw::Nonvolatile ) )
				   ? kLiquidFlagHydrophobicOil
				   : kLiquidFlagWashableSoluble;
	sp.densityKgM3 = static_cast<float>( p.densityKgM3 );
	sp.baseViscosityPaS = static_cast<float>( p.viscosityPaS );
	sp.zeroShearViscosityPaS = static_cast<float>( p.viscosityPaS );
	sp.surfaceTensionNm = static_cast<float>( p.tensionNm );
	sp.dSigmaDtNmK = profile.data.tensionSlopeNmK;
	sp.vaporPressure20CPa = static_cast<float>( std::max( 0.0, p.vaporPa ) );
	sp.volatilityScale = static_cast<float>( std::clamp( p.vaporPa / 2338.8, 0.0, 20.0 ) );
	sp.freezingTempK = static_cast<float>( p.freezingK > 0.0 ? p.freezingK : 200.0 );
	sp.boilingTempK =
		static_cast<float>( p.boilingK > sp.freezingTempK ? p.boilingK : sp.freezingTempK + 300.0f );
	sp.ior589 = static_cast<float>( std::max( 1.0, p.refractiveIndex ) );
	sp.absorptionAgedRgbIor.w = sp.ior589;
	sp.viscosityActivationK = std::max( 0.0f, profile.data.viscosityActivationK );
	return sp;
}

} // namespace engine::physics::thermo
