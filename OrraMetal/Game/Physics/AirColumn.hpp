#pragma once
#include "Game/Physics/AirGrain.hpp"
#include "Game/Physics/Gust.hpp"
#include "Game/Physics/Aerosol.hpp"
#include "Game/Physics/Fall.hpp"
#include "Game/Physics/FieldHash.h"
#include "Resources/Generated/DropSpectrum.hpp"
#include <bit>
#include <numbers>
#include <stdexcept>

namespace orra::physics::field {
inline constexpr auto rainBins = [] {
	std::array<resources::DropSpectrum::Data, 6> r{};
	for ( const auto& item : resources::DropSpectrum::all ) {
		const auto& a = item.data;
		if ( a.indexNo >= r.size() || r[a.indexNo].radiusMm != 0 ||
			 !( a.leftMm >= .3f && a.rightMm <= 2.9f && a.leftMm < a.radiusMm && a.radiusMm < a.rightMm ) )
			throw std::invalid_argument( "Invalid size class" );
		r[a.indexNo] = a;
	}
	for ( size_t i = 0; i < r.size(); ++i )
		if ( !r[i].radiusMm || ( i && r[i - 1].rightMm != r[i].leftMm ) )
			throw std::invalid_argument( "Gap or overlap in drop sizes" );
	return r;
}();
static_assert( grain( FieldKind::Rain ).matter == matterResource( Material::Water ).uuid &&
			   grain( FieldKind::Snow ).matter == matterResource( Material::Snow ).uuid &&
			   grain( FieldKind::Sleet ).matter == matterResource( Material::Sleet ).uuid );
struct Forcing {
	V3 windMps{}, gravityMps2{};
	float rain{}, sleet{}, snow{}, airC{}, humidity{}, storm{};
	bool valid() const {
		return rain >= 0 && sleet >= 0 && snow >= 0 && rain + sleet + snow <= 1.001f && airC >= -100 &&
			   airC <= 100 && humidity >= 0 && humidity <= 1 && storm >= 0 && storm <= 1 &&
			   simd_length_squared( windMps ) < 40000.f && simd_length_squared( gravityMps2 ) < 1.e6f;
	}
	bool operator==( const Forcing& f ) const {
		return simd_all( windMps == f.windMps ) && simd_all( gravityMps2 == f.gravityMps2 ) && rain == f.rain &&
			   sleet == f.sleet && snow == f.snow && airC == f.airC && humidity == f.humidity &&
			   storm == f.storm;
	}
};
// An advected lattice. Its records describe mass flux per horizontal m².
// Motion accrues in double so moving the observation origin cannot
// teleport or reseed a bank of falling matter.
struct Band {
	FieldKind kind{};
	float radiusCm{}, terminalMps{}, numberPerM3{};
	V3 velocityMps{};
	simd_double3 driftM{};
	uint64_t generation{};
	double seconds{};
	float crossSectionM2M3() const {
		return numberPerM3 * std::numbers::pi_v<float> * .0001f * radiusCm * radiusCm;
	}
	double fluxKgM2S() const {
		return numberPerM3 > 0
				   ? double( numberPerM3 ) * terminalMps * sphereKg( radiusCm, grain( kind ).densityKgM3 )
				   : 0.;
	}
};
struct Column {
	static constexpr unsigned total = rainBins.size() + 2;
	std::array<Band, total> bands{};
	Forcing air{};
	air_motion::Flow eddy;
	bool enabled = false;
	uint64_t revision{};
	void condition( const Forcing& input ) {
		if ( input == air )
			return;
		if ( !input.valid() )
			throw std::invalid_argument( "Nonphysical weather column" );
		eddy.condition( input.windMps, input.storm, !enabled );
		air = input;
		++revision;
		enabled = false;
		const float g = simd_length( air.gravityMps2 );
		const V3 down = g > 1.e-5f ? air.gravityMps2 / g : V3{};
		const float rho = airDensityKgM3( air.airC, air.humidity );
		const auto prepare = [&]( Band& b, FieldKind kind, Material m, float radiusCm, float strength ) {
			b.kind = kind;
			b.radiusCm = radiusCm;
			if ( g <= 1.e-5f || strength <= 0 ) {
				b.numberPerM3 = b.terminalMps = 0;
				b.velocityMps = {};
				return false;
			}
			if ( !b.numberPerM3 ) {
				b.generation = revision;
				b.driftM = {};
				b.seconds = 0.;
			}
			b.terminalMps =
				aerosol::resistance( m, radiusCm, rho ).speed( g * ( 1.f - rho / grain( kind ).densityKgM3 ) );
			b.velocityMps = air.windMps + down * b.terminalMps;
			enabled = true;
			return true;
		};
		// Relative numbers from the integrated exponential radius law.
		// Reconstruct the *authored* rain flux, including the truncated
		// tails, rather than changing the world supply with sample count.
		const double target = FOrraPrecipitation::LiquidKgM2S( air.rain );
		const double lambda = target > 0 ? 8.2 * std::pow( 3600. * target, -.21 ) : 0.;
		double flux = 0.;
		for ( auto a : rainBins ) {
			auto& b = bands[a.indexNo];
			if ( prepare( b, FieldKind::Rain, Material::Water, .1f * a.radiusMm, air.rain ) ) {
				// Shift the exponent to retain relative weights in drizzle.
				const double x = std::exp( -lambda * ( a.leftMm - rainBins.front().leftMm ) );
				b.numberPerM3 = float( x * -std::expm1( -lambda * ( a.rightMm - a.leftMm ) ) );
				flux += b.fluxKgM2S();
			}
		}
		if ( flux > 0 )
			for ( unsigned i = 0; i < rainBins.size(); ++i )
				bands[i].numberPerM3 = float( bands[i].numberPerM3 * target / flux );
		const auto frozen = [&]( unsigned index, FieldKind kind, Material m, float amount ) {
			auto& b = bands[index];
			const auto& ice = grain( kind );
			const float radiusCm = ( ice.minMm + ice.maxMm ) * .05f;
			if ( prepare( b, kind, m, radiusCm, amount ) )
				b.numberPerM3 = FOrraPrecipitation::LiquidKgM2S( amount ) /
								( b.terminalMps * sphereKg( radiusCm, ice.densityKgM3 ) );
		};
		frozen( total - 2, FieldKind::Sleet, Material::Sleet, air.sleet );
		frozen( total - 1, FieldKind::Snow, Material::Snow, air.snow );
	}
	void integrate( double seconds ) {
		if ( !( seconds >= 0 && seconds <= 1. ) )
			throw std::invalid_argument( "Air advection interval" );
		if ( !enabled || !seconds )
			return;
		eddy.advance( seconds );
		for ( auto& b : bands )
			if ( b.numberPerM3 > 0 ) {
				b.driftM += simd_double3{ b.velocityMps.x, b.velocityMps.y, b.velocityMps.z } * seconds;
				b.seconds += seconds;
			}
	}
};
} // namespace orra::physics::field
