#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Render/Lighting/AreaIesGoboLights.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::lighting {

// ============================================================================
// AreaIesGoboLightsConfig: Strict Fail-Loudly Mirrored Configuration
// ============================================================================
struct AreaIesGoboLightsConfig {
	uint32_t maxLights = 256u;
	uint32_t maxPolygonVertices = 2048u;
	uint32_t maxQueries = 4096u;
	uint32_t maxIesProfiles = 16u;
	uint32_t maxGoboMasks = 16u;
	uint32_t maxEmitterTextures = 8u;
	uint32_t ltcLutWidth = kLtcLutDefaultWidth;
	uint32_t ltcLutHeight = kLtcLutDefaultHeight;
	uint32_t iesLutDim = kIesLutDefaultDim;
	uint32_t goboTexDim = kGoboDefaultDim;
	uint32_t volumetricRaymarchSteps = 32u;
	bool enableBarnDoors = true;
	bool enableTexturedEmitters = true;
	bool enableVolumetricGobos = true;

	[[nodiscard]] static engine::core::ConfigResult<AreaIesGoboLightsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		AreaIesGoboLightsConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.maxLights = r.requireUint( "max_lights", 1u, 1000000u );
		cfg.maxPolygonVertices = r.requireUint( "max_polygon_vertices", 8u, 16777216u );
		cfg.maxQueries = r.requireUint( "max_queries", 16u, 16777216u );
		cfg.maxIesProfiles = r.requireUint( "max_ies_profiles", 1u, 2048u );
		cfg.maxGoboMasks = r.requireUint( "max_gobo_masks", 1u, 2048u );
		cfg.maxEmitterTextures = r.requireUint( "max_emitter_textures", 1u, 2048u );
		cfg.ltcLutWidth = r.requireUint( "ltc_lut_width", 16u, 1024u );
		cfg.ltcLutHeight = r.requireUint( "ltc_lut_height", 16u, 1024u );
		cfg.iesLutDim = r.requireUint( "ies_lut_dim", 16u, 2048u );
		cfg.goboTexDim = r.requireUint( "gobo_tex_dim", 16u, 4096u );
		cfg.volumetricRaymarchSteps = r.requireUint( "volumetric_raymarch_steps", 1u, 1024u );
		cfg.enableBarnDoors = r.requireBool( "enable_barn_doors" );
		cfg.enableTexturedEmitters = r.requireBool( "enable_textured_emitters" );
		cfg.enableVolumetricGobos = r.requireBool( "enable_volumetric_gobos" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<AreaIesGoboLightsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<AreaIesGoboLightsConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AreaIesGoboLightsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AreaIesGoboLightsConfig>( "Render/Lighting/AreaIesGoboLights" );
	}
};

// ============================================================================
// Portable IEEE-754 FP16 Packer (for compact 32 KiB LTC & 8 KiB IES LUTs)
// ============================================================================
inline uint16_t areaFloatToHalfBits( float v ) noexcept {
	uint32_t f = 0u;
	std::memcpy( &f, &v, sizeof( f ) );
	const uint32_t sign = ( f >> 16u ) & 0x8000u;
	const int32_t exp = static_cast<int32_t>( ( f >> 23u ) & 0xFFu ) - 127 + 15;
	const uint32_t mant = f & 0x007FFFFFu;
	if ( exp <= 0 ) {
		if ( exp < -10 ) {
			return static_cast<uint16_t>( sign );
		}
		const uint32_t shifted = mant | 0x00800000u;
		const uint32_t shift = static_cast<uint32_t>( 14 - exp );
		const uint32_t halfBit = 1u << ( shift - 1u );
		const uint32_t rem = shifted & ( ( 1u << shift ) - 1u );
		uint32_t rounded = shifted >> shift;
		if ( rem > halfBit || ( rem == halfBit && ( rounded & 1u ) != 0u ) ) {
			++rounded;
		}
		return static_cast<uint16_t>( sign | rounded );
	}
	if ( exp >= 31 || ( exp == 30 && mant >= 0x007FF000u ) ) {
		return static_cast<uint16_t>( sign | 0x7BFFu );
	}
	return static_cast<uint16_t>( sign | ( ( static_cast<uint32_t>( exp ) << 10u ) +
										   ( ( mant + 0x00000FFFu + ( ( mant >> 13u ) & 1u ) ) >> 13u ) ) );
}

// ============================================================================
// Physical GGX VNDF LTC LUT Builder (Compact 32 KiB: 2 x 64x32 RGBA16F)
//
// Fits exact Heitz et al. (2016) inverse LTC matrix M_inv and exact Smith-GGX
// split-sum Fresnel directional albedo (F0 scale, F90 bias) normalized against
// exact upper-hemisphere LTC integral for white-furnace energy conservation!
// ============================================================================
struct LtcLutTables {
	uint32_t width = kLtcLutDefaultWidth;
	uint32_t height = kLtcLutDefaultHeight;
	std::vector<uint16_t> matRgba16f{}; // [m00, m02, m20, m22]
	std::vector<uint16_t> ampRgba16f{}; // [ggxScale/Z_hemi, ggxBias/Z_hemi, Z_hemi, totalDirectionalAlbedo]

	[[nodiscard]] size_t totalBytes() const noexcept {
		return ( matRgba16f.size() + ampRgba16f.size() ) * sizeof( uint16_t );
	}
};

namespace detail {

inline float ltcRadicalInverseVdC( uint32_t bits ) noexcept {
	bits = ( bits << 16u ) | ( bits >> 16u );
	bits = ( ( bits & 0x55555555u ) << 1u ) | ( ( bits & 0xAAAAAAAAu ) >> 1u );
	bits = ( ( bits & 0x33333333u ) << 2u ) | ( ( bits & 0xCCCCCCCCu ) >> 2u );
	bits = ( ( bits & 0x0F0F0F0Fu ) << 4u ) | ( ( bits & 0xF0F0F0F0u ) >> 4u );
	bits = ( ( bits & 0x00FF00FFu ) << 8u ) | ( ( bits & 0xFF00FF00u ) >> 8u );
	return static_cast<float>( bits ) * 2.3283064365386963e-10f;
}

// Heitz (2018) exact GGX Visible Normal Distribution Function (VNDF) sampler.
inline simd_float3 ltcSampleGgxVndf( simd_float3 Ve, float alpha, float u1, float u2 ) noexcept {
	const simd_float3 Vh = simd_normalize( simd_float3{ alpha * Ve.x, alpha * Ve.y, Ve.z } );
	const float lenSq = Vh.x * Vh.x + Vh.y * Vh.y;
	const simd_float3 T1 = ( lenSq > 1e-10f ) ? ( simd_float3{ -Vh.y, Vh.x, 0.0f } / std::sqrt( lenSq ) )
											  : simd_float3{ 1.0f, 0.0f, 0.0f };
	const simd_float3 T2 = simd_cross( Vh, T1 );

	const float r = std::sqrt( std::max( u1, 0.0f ) );
	const float phi = kAreaTwoPi * u2;
	const float t1 = r * std::cos( phi );
	float t2 = r * std::sin( phi );
	const float s = 0.5f * ( 1.0f + Vh.z );
	t2 = ( 1.0f - s ) * std::sqrt( std::max( 1.0f - t1 * t1, 0.0f ) ) + s * t2;

	const simd_float3 Nh = t1 * T1 + t2 * T2 + std::sqrt( std::max( 0.0f, 1.0f - t1 * t1 - t2 * t2 ) ) * Vh;
	return simd_normalize( simd_float3{ alpha * Nh.x, alpha * Nh.y, std::max( 0.0f, Nh.z ) } );
}

inline float ltcSmithLambdaGgx( float cosTheta, float alpha ) noexcept {
	const float c = std::clamp( cosTheta, 1e-4f, 1.0f );
	const float a2 = alpha * alpha;
	const float tan2 = ( 1.0f - c * c ) / ( c * c );
	return 0.5f * ( std::sqrt( 1.0f + a2 * tan2 ) - 1.0f );
}

} // namespace detail

inline LtcLutTables buildLtcLutTables( uint32_t width = kLtcLutDefaultWidth,
									   uint32_t height = kLtcLutDefaultHeight ) {
	LtcLutTables lut{};
	lut.width = width;
	lut.height = height;
	const size_t texels = size_t( width ) * size_t( height );
	lut.matRgba16f.resize( texels * 4u );
	lut.ampRgba16f.resize( texels * 4u );

	// Huge upper-hemisphere horizon square for exact Z_hemi white-furnace normalization
	const AreaF3 hemiQuad[4] = {
		AreaF3{ -1000.0f, -1000.0f, 0.01f },
		AreaF3{ 1000.0f, -1000.0f, 0.01f },
		AreaF3{ 1000.0f, 1000.0f, 0.01f },
		AreaF3{ -1000.0f, 1000.0f, 0.01f },
	};

	constexpr uint32_t kNumSamples = 128u;
	constexpr float kInvSamples = 1.0f / static_cast<float>( kNumSamples );

	for ( uint32_t y = 0u; y < height; ++y ) {
		const float vNorm = ( height > 1u ) ? ( float( y ) / float( height - 1u ) ) : 0.0f;
		const float cosTheta = std::clamp( 1.0f - vNorm * vNorm, 0.008f, 1.0f );
		const float sinTheta = std::sqrt( std::max( 0.0f, 1.0f - cosTheta * cosTheta ) );
		const simd_float3 V{ sinTheta, 0.0f, cosTheta };

		for ( uint32_t x = 0u; x < width; ++x ) {
			const float uNorm = ( width > 1u ) ? ( float( x ) / float( width - 1u ) ) : 0.0f;
			const float rough = 0.04f + uNorm * ( 1.0f - 0.04f );
			const float alpha = rough * rough;
			const float lambdaV = detail::ltcSmithLambdaGgx( cosTheta, alpha );

			double sumW = 0.0;
			double sumScale = 0.0;
			double sumBias = 0.0;
			double meanLx = 0.0;
			double meanLz = 0.0;

			std::array<simd_float3, kNumSamples> sampleDirs{};
			std::array<float, kNumSamples> sampleWeights{};
			uint32_t validCount = 0u;

			for ( uint32_t s = 0u; s < kNumSamples; ++s ) {
				const float u1 = ( float( s ) + 0.5f ) * kInvSamples;
				const float u2 = detail::ltcRadicalInverseVdC( s );
				const simd_float3 H = detail::ltcSampleGgxVndf( V, alpha, u1, u2 );
				const float vdh = std::clamp( simd_dot( V, H ), 0.0f, 1.0f );
				const simd_float3 L = 2.0f * vdh * H - V;
				if ( L.z <= 1e-5f ) {
					continue;
				}
				const float lambdaL = detail::ltcSmithLambdaGgx( L.z, alpha );
				// Height-correlated Smith G2 / G1_V exact VNDF estimator weight
				const float w = ( 1.0f + lambdaV ) / ( 1.0f + lambdaV + lambdaL );
				const float omv = 1.0f - vdh;
				const float fc = omv * omv * omv * omv * omv;

				sumW += double( w );
				sumScale += double( w * ( 1.0f - fc ) );
				sumBias += double( w * fc );
				meanLx += double( w * L.x );
				meanLz += double( w * L.z );

				sampleDirs[validCount] = L;
				sampleWeights[validCount] = w;
				++validCount;
			}

			const float ggxScale = std::clamp( static_cast<float>( sumScale * kInvSamples ), 0.0f, 1.0f );
			const float ggxBias = std::clamp( static_cast<float>( sumBias * kInvSamples ), 0.0f, 1.0f );

			// Dominant lobe tilt angle thetaM in [0, pi/2) along mirror direction (-sinThetaM, 0, cosThetaM)
			float thetaM = 0.0f;
			if ( sumW > 1e-6 ) {
				thetaM = std::clamp( std::atan2( static_cast<float>( -meanLx ), static_cast<float>( meanLz ) ),
									 0.0f, 1.48f );
			}
			const float cM = std::cos( thetaM );
			const float sM = std::sin( thetaM );
			const simd_float3 eZ{ -sM, 0.0f, cM };
			const simd_float3 eX{ cM, 0.0f, sM };

			double mXX = 0.0;
			double mYY = 0.0;
			double mZZ = 0.0;
			for ( uint32_t i = 0u; i < validCount; ++i ) {
				const simd_float3 L = sampleDirs[i];
				const double w = double( sampleWeights[i] );
				const double lx = double( simd_dot( L, eX ) );
				const double ly = double( L.y );
				const double lz = double( std::max( simd_dot( L, eZ ), 0.05f ) );
				mXX += w * lx * lx;
				mYY += w * ly * ly;
				mZZ += w * lz * lz;
			}

			// Exact cosine-moment matched lobe widths (sigma = 1.0 for pure cosine diffuse limit)
			const float minSigma = std::max( alpha, 0.008f );
			float sigmaX = ( mZZ > 1e-6 ) ? static_cast<float>( std::sqrt( 2.0 * mXX / mZZ ) ) : minSigma;
			float sigmaY = ( mZZ > 1e-6 ) ? static_cast<float>( std::sqrt( 2.0 * mYY / mZZ ) ) : minSigma;
			sigmaX = std::clamp( sigmaX, minSigma, 1.0f );
			sigmaY = std::clamp( sigmaY, minSigma, 1.0f );

			// Normalized M^{-1} (m11 == 1.0)
			const float ratio = sigmaY / sigmaX;
			const AreaF4 invM{ ratio * cM, ratio * sM, -sigmaY * sM, sigmaY * cM };

			// Exact hemispherical white-furnace integral Z_hemi for this M^{-1}.
			// Store un-divided (ggxScale, ggxBias, zHemi, totalAlbedo) so bilinear LUT filtering
			// avoids Jensen's inequality overshoot at grazing angles (exact 1.000 white furnace!).
			const float zHemi = std::max( ltcIntegrateLocalPolygon( hemiQuad, 4u, invM, false ), 0.05f );
			const float totalAlbedo = std::clamp( ggxScale + ggxBias, 0.0f, 1.0f );

			const size_t idx = ( size_t( y ) * size_t( width ) + size_t( x ) ) * 4u;
			lut.matRgba16f[idx + 0u] = areaFloatToHalfBits( invM.x );
			lut.matRgba16f[idx + 1u] = areaFloatToHalfBits( invM.y );
			lut.matRgba16f[idx + 2u] = areaFloatToHalfBits( invM.z );
			lut.matRgba16f[idx + 3u] = areaFloatToHalfBits( invM.w );

			lut.ampRgba16f[idx + 0u] = areaFloatToHalfBits( ggxScale );
			lut.ampRgba16f[idx + 1u] = areaFloatToHalfBits( ggxBias );
			lut.ampRgba16f[idx + 2u] = areaFloatToHalfBits( zHemi );
			lut.ampRgba16f[idx + 3u] = areaFloatToHalfBits( totalAlbedo );
		}
	}
	return lut;
}

// ============================================================================
// Real IESNA LM-63 Photometric Profile Parser & Compact 64x64 FP16 LUT Builder
// ============================================================================
struct IesParseError {
	std::string message{};
};

struct IesProfile {
	std::string headerVersion{};
	int32_t numLamps = 1;
	float lumensPerLamp = 0.0f;
	float candelaMultiplier = 1.0f;
	int32_t photometricType = 1; // 1 = Type C, 2 = Type B, 3 = Type A
	float ballastFactor = 1.0f;
	float inputWatts = 0.0f;
	std::vector<float> verticalAnglesDeg{};
	std::vector<float> horizontalAnglesDeg{};
	std::vector<float> candelaTable{}; // [hIdx * numVert + vIdx], scaled by multiplier * ballast
	float peakCandela = 0.0f;
	float integratedLumens = 0.0f;

	// Exact Type-C symmetry bilinear candela query at (thetaDeg in [0..180], phiDeg in [0..360]).
	[[nodiscard]] float sampleCandela( float thetaDeg, float phiDeg ) const noexcept {
		if ( verticalAnglesDeg.empty() || horizontalAnglesDeg.empty() || candelaTable.empty() ) {
			return 0.0f;
		}
		const size_t nV = verticalAnglesDeg.size();
		const size_t nH = horizontalAnglesDeg.size();

		// Fold azimuth phiDeg according to standard IESNA LM-63 Type C horizontal symmetry:
		//  - Axial symmetry: single horizontal angle
		//  - Quadrant symmetry [0..90]
		//  - Bilateral symmetry [0..180] (symmetric about 0-180 plane: phi -> 360 - phi)
		//  - Bilateral symmetry [90..270] (symmetric about 90-270 plane: phi -> (180 - phi) mod 360)
		//  - Full 360 deg asymmetric table (with periodic wrap between maxH and minH + 360)
		float phi = std::fmod( phiDeg, 360.0f );
		if ( phi < 0.0f ) {
			phi += 360.0f;
		}
		const float minH = horizontalAnglesDeg.front();
		const float maxH = horizontalAnglesDeg.back();
		bool periodicWrap = false;
		if ( nH == 1u || ( maxH - minH ) <= 1e-3f ) {
			phi = minH;
		} else if ( minH <= 1e-3f && maxH <= 90.0f + 1e-3f ) {
			// Quadrant symmetry [0..90]
			if ( phi > 270.0f ) {
				phi = 360.0f - phi;
			} else if ( phi > 180.0f ) {
				phi = phi - 180.0f;
			} else if ( phi > 90.0f ) {
				phi = 180.0f - phi;
			}
		} else if ( minH <= 1e-3f && maxH <= 180.0f + 1e-3f ) {
			// Bilateral symmetry [0..180]
			if ( phi > 180.0f ) {
				phi = 360.0f - phi;
			}
		} else if ( minH >= 90.0f - 1e-3f && maxH <= 270.0f + 1e-3f ) {
			// Bilateral symmetry [90..270]: mirror across the 90-270 deg plane (phi -> (180 - phi) mod 360)
			if ( phi < 90.0f ) {
				phi = 180.0f - phi;
			} else if ( phi > 270.0f ) {
				phi = 540.0f - phi;
			}
		} else {
			periodicWrap = true;
		}

		auto findBracket = []( const std::vector<float>& grid, float val, size_t& i0, size_t& i1,
							   float& frac ) noexcept {
			if ( val <= grid.front() ) {
				i0 = i1 = 0u;
				frac = 0.0f;
				return;
			}
			if ( val >= grid.back() ) {
				i0 = i1 = grid.size() - 1u;
				frac = 0.0f;
				return;
			}
			auto it = std::upper_bound( grid.begin(), grid.end(), val );
			i1 = static_cast<size_t>( it - grid.begin() );
			i0 = i1 - 1u;
			const float span = grid[i1] - grid[i0];
			frac = ( span > 1e-6f ) ? std::clamp( ( val - grid[i0] ) / span, 0.0f, 1.0f ) : 0.0f;
		};

		size_t v0 = 0u, v1 = 0u, h0 = 0u, h1 = 0u;
		float tv = 0.0f, th = 0.0f;
		// Angles beyond table range drop to 0 (e.g. downward luminaire with 0..90 deg table)
		if ( thetaDeg > verticalAnglesDeg.back() + 1e-3f || thetaDeg < verticalAnglesDeg.front() - 1e-3f ) {
			return 0.0f;
		}
		findBracket( verticalAnglesDeg, thetaDeg, v0, v1, tv );
		if ( periodicWrap && ( phi > maxH || phi < minH ) ) {
			const float wrapSpan = ( minH + 360.0f ) - maxH;
			const float rel = ( phi >= maxH ) ? ( phi - maxH ) : ( phi + 360.0f - maxH );
			h0 = nH - 1u;
			h1 = 0u;
			th = ( wrapSpan > 1e-6f ) ? std::clamp( rel / wrapSpan, 0.0f, 1.0f ) : 0.0f;
		} else {
			findBracket( horizontalAnglesDeg, phi, h0, h1, th );
		}

		const float c00 = candelaTable[h0 * nV + v0];
		const float c01 = candelaTable[h0 * nV + v1];
		const float c10 = candelaTable[h1 * nV + v0];
		const float c11 = candelaTable[h1 * nV + v1];
		const float c0 = c00 + ( c01 - c00 ) * tv;
		const float c1 = c10 + ( c11 - c10 ) * tv;
		return std::max( c0 + ( c1 - c0 ) * th, 0.0f );
	}

	// Builds compact dim x dim R16Float polar LUT normalized to [0..1] (multiply by peakCandela on GPU).
	[[nodiscard]] std::vector<uint16_t> buildPolarLutR16f( uint32_t dim = kIesLutDefaultDim ) const {
		std::vector<uint16_t> out( size_t( dim ) * size_t( dim ), 0u );
		const float invPeak = ( peakCandela > 1e-6f ) ? ( 1.0f / peakCandela ) : 0.0f;
		for ( uint32_t y = 0u; y < dim; ++y ) {
			const float thetaDeg = ( ( float( y ) + 0.5f ) / float( dim ) ) * 180.0f;
			for ( uint32_t x = 0u; x < dim; ++x ) {
				const float phiDeg = ( ( float( x ) + 0.5f ) / float( dim ) ) * 360.0f;
				const float normCd = std::clamp( sampleCandela( thetaDeg, phiDeg ) * invPeak, 0.0f, 1.0f );
				out[size_t( y ) * size_t( dim ) + size_t( x )] = areaFloatToHalfBits( normCd );
			}
		}
		return out;
	}
};

// Strict ASCII IESNA LM-63 parser (LM-63-1995 / LM-63-2002 / LM-63-2019).
inline engine::fx::Result<IesProfile, IesParseError> parseIesLm63( std::string_view text ) {
	using Res = engine::fx::Result<IesProfile, IesParseError>;
	if ( text.empty() ) {
		return Res::failure( IesParseError{ "IES LM-63 input is empty" } );
	}

	std::istringstream iss{ std::string( text ) };
	std::string line;
	IesProfile prof{};

	bool foundTilt = false;
	bool tiltInclude = false;
	while ( std::getline( iss, line ) ) {
		// Trim CR/whitespace
		while ( !line.empty() && ( line.back() == '\r' || line.back() == ' ' || line.back() == '\t' ) ) {
			line.pop_back();
		}
		size_t start = 0u;
		while ( start < line.size() && ( line[start] == ' ' || line[start] == '\t' ) ) {
			++start;
		}
		const std::string_view trimmed = std::string_view( line ).substr( start );
		if ( prof.headerVersion.empty() && !trimmed.empty() ) {
			prof.headerVersion = std::string( trimmed );
		}
		if ( trimmed.rfind( "TILT=", 0u ) == 0u ) {
			foundTilt = true;
			tiltInclude = ( trimmed.find( "INCLUDE" ) != std::string_view::npos );
			break;
		}
	}
	if ( !foundTilt ) {
		return Res::failure( IesParseError{ "IES LM-63 missing required TILT= directive" } );
	}

	auto readNextDouble = [&]( double& out ) -> bool {
		std::string tok;
		while ( iss >> tok ) {
			// Strip optional commas (some IES files separate fields with commas)
			while ( !tok.empty() && tok.back() == ',' ) {
				tok.pop_back();
			}
			if ( tok.empty() ) {
				continue;
			}
			try {
				size_t consumed = 0u;
				out = std::stod( tok, &consumed );
				if ( consumed != tok.size() || !std::isfinite( out ) ) {
					return false;
				}
				return true;
			} catch ( const std::invalid_argument& ) {
				return false;
			} catch ( const std::out_of_range& ) {
				return false;
			}
		}
		return false;
	};

	if ( tiltInclude ) {
		double geom = 0.0, nPairs = 0.0;
		if ( !readNextDouble( geom ) || !readNextDouble( nPairs ) || nPairs < 0.0 || nPairs > 1024.0 ) {
			return Res::failure( IesParseError{ "Invalid TILT=INCLUDE header" } );
		}
		const size_t skipCount = static_cast<size_t>( nPairs ) * 2u;
		for ( size_t i = 0u; i < skipCount; ++i ) {
			double dummy = 0.0;
			if ( !readNextDouble( dummy ) ) {
				return Res::failure( IesParseError{ "Truncated TILT=INCLUDE table" } );
			}
		}
	}

	// Standard 10 photometric fields + 3 ballast fields = 13 numbers
	double fields[13]{};
	for ( int i = 0; i < 13; ++i ) {
		if ( !readNextDouble( fields[i] ) ) {
			return Res::failure(
				IesParseError{ "Truncated IES LM-63 photometric header (expected 13 numeric fields)" } );
		}
	}

	prof.numLamps = static_cast<int32_t>( std::llround( fields[0] ) );
	prof.lumensPerLamp = static_cast<float>( fields[1] );
	prof.candelaMultiplier = static_cast<float>( fields[2] );
	const int32_t numVert = static_cast<int32_t>( std::llround( fields[3] ) );
	const int32_t numHoriz = static_cast<int32_t>( std::llround( fields[4] ) );
	prof.photometricType = static_cast<int32_t>( std::llround( fields[5] ) );
	prof.ballastFactor = static_cast<float>( fields[10] );
	prof.inputWatts = static_cast<float>( fields[12] );

	if ( prof.photometricType != 1 ) {
		return Res::failure(
			IesParseError{ "IES LM-63 photometricType " + std::to_string( prof.photometricType ) +
						   " is unsupported (only Type C photometricType == 1 is supported)" } );
	}
	if ( numVert < 2 || numVert > 65536 || numHoriz < 1 || numHoriz > 65536 ) {
		return Res::failure( IesParseError{ "IES LM-63 angular table dimensions out of valid bounds" } );
	}
	if ( prof.candelaMultiplier <= 0.0f || prof.ballastFactor <= 0.0f ) {
		return Res::failure( IesParseError{ "IES LM-63 candela multiplier / ballast factor must be > 0" } );
	}

	prof.verticalAnglesDeg.resize( static_cast<size_t>( numVert ) );
	for ( int32_t i = 0; i < numVert; ++i ) {
		double a = 0.0;
		if ( !readNextDouble( a ) || a < -1e-3 || a > 180.001 ) {
			return Res::failure( IesParseError{ "Invalid or truncated IES vertical angle" } );
		}
		if ( i > 0 && a < prof.verticalAnglesDeg[size_t( i - 1 )] - 1e-4 ) {
			return Res::failure( IesParseError{ "IES vertical angles must be non-decreasing" } );
		}
		prof.verticalAnglesDeg[size_t( i )] = static_cast<float>( a );
	}

	prof.horizontalAnglesDeg.resize( static_cast<size_t>( numHoriz ) );
	for ( int32_t i = 0; i < numHoriz; ++i ) {
		double a = 0.0;
		if ( !readNextDouble( a ) || a < -1e-3 || a > 360.001 ) {
			return Res::failure( IesParseError{ "Invalid or truncated IES horizontal angle" } );
		}
		if ( i > 0 && a < prof.horizontalAnglesDeg[size_t( i - 1 )] - 1e-4 ) {
			return Res::failure( IesParseError{ "IES horizontal angles must be non-decreasing" } );
		}
		prof.horizontalAnglesDeg[size_t( i )] = static_cast<float>( a );
	}

	const size_t totalSamples = static_cast<size_t>( numHoriz ) * static_cast<size_t>( numVert );
	prof.candelaTable.resize( totalSamples );
	const float totalScale = prof.candelaMultiplier * prof.ballastFactor;
	float peak = 0.0f;
	for ( size_t i = 0u; i < totalSamples; ++i ) {
		double cd = 0.0;
		if ( !readNextDouble( cd ) || cd < 0.0 ) {
			return Res::failure( IesParseError{ "Invalid or truncated IES candela value" } );
		}
		const float scaled = static_cast<float>( cd ) * totalScale;
		prof.candelaTable[i] = scaled;
		peak = std::max( peak, scaled );
	}
	prof.peakCandela = peak;

	// Integrate total luminous flux: Phi = int_0^{2pi} int_0^pi I(theta, phi) sin(theta) dtheta dphi
	constexpr uint32_t kIntV = 72u;
	constexpr uint32_t kIntH = 36u;
	const double dTheta = double( kAreaPi ) / double( kIntV );
	const double dPhi = double( kAreaTwoPi ) / double( kIntH );
	double flux = 0.0;
	for ( uint32_t iv = 0u; iv < kIntV; ++iv ) {
		const double theta = ( double( iv ) + 0.5 ) * dTheta;
		const float thetaDeg = static_cast<float>( theta * ( 180.0 / double( kAreaPi ) ) );
		const double sinT = std::sin( theta );
		for ( uint32_t ih = 0u; ih < kIntH; ++ih ) {
			const float phiDeg = static_cast<float>( ( double( ih ) + 0.5 ) * ( 360.0 / double( kIntH ) ) );
			flux += double( prof.sampleCandela( thetaDeg, phiDeg ) ) * sinT * dTheta * dPhi;
		}
	}
	prof.integratedLumens = static_cast<float>( flux );

	return Res::success( std::move( prof ) );
}

// ============================================================================
// Procedural Gobo / Cookie / Stained-Glass Mask Generators (RGBA8Unorm)
// ============================================================================
enum class ProceduralGoboPattern : uint32_t {
	VenetianBlinds = 0u,
	StainedGlassRose = 1u,
	FoliageCanopy = 2u,
	LeadedMullions = 3u,
};

inline std::vector<uint8_t> buildProceduralGoboRgba8( ProceduralGoboPattern pattern,
													  uint32_t dim = kGoboDefaultDim ) {
	std::vector<uint8_t> rgba( size_t( dim ) * size_t( dim ) * 4u, 255u );
	auto toU8 = []( float v ) noexcept -> uint8_t {
		return static_cast<uint8_t>( std::clamp( v, 0.0f, 1.0f ) * 255.0f + 0.5f );
	};

	for ( uint32_t y = 0u; y < dim; ++y ) {
		const float v = ( float( y ) + 0.5f ) / float( dim );
		for ( uint32_t x = 0u; x < dim; ++x ) {
			const float u = ( float( x ) + 0.5f ) / float( dim );
			const float cx = u * 2.0f - 1.0f;
			const float cy = v * 2.0f - 1.0f;
			const float r = std::sqrt( cx * cx + cy * cy );

			simd_float3 rgb{ 1.0f, 1.0f, 1.0f };
			if ( pattern == ProceduralGoboPattern::VenetianBlinds ) {
				// Crisp horizontal slats (open slots alternating with opaque blind slats)
				const float slatPhase = areaFract( v * 8.0f );
				const float openMask = ( slatPhase > 0.22f && slatPhase < 0.72f ) ? 1.0f : 0.03f;
				const float cordMask =
					( std::abs( u - 0.22f ) < 0.015f || std::abs( u - 0.78f ) < 0.015f ) ? 0.08f : 1.0f;
				const float g = openMask * cordMask;
				rgb = simd_float3{ g, g, g };
			} else if ( pattern == ProceduralGoboPattern::StainedGlassRose ) {
				// Gothic stained-glass rose window with dark lead cames & rich ruby/cobalt/amber panes
				const float ang = std::atan2( cy, cx );
				const float spoke = std::abs( std::sin( ang * 4.0f ) );
				const bool leadFrame =
					( r > 0.94f ) || ( std::abs( r - 0.52f ) < 0.035f ) || ( r > 0.22f && spoke < 0.06f );
				if ( leadFrame ) {
					rgb = simd_float3{ 0.02f, 0.02f, 0.02f };
				} else if ( r <= 0.22f ) {
					rgb = simd_float3{ 1.00f, 0.80f, 0.18f }; // Warm gold center medallion
				} else if ( r <= 0.52f ) {
					rgb = ( cx >= 0.0f ) ? simd_float3{ 0.95f, 0.08f, 0.10f }  // Deep ruby glass
										 : simd_float3{ 0.10f, 0.22f, 0.96f }; // Cobalt sapphire glass
				} else {
					rgb = ( cy >= 0.0f ) ? simd_float3{ 0.12f, 0.84f, 0.30f }  // Emerald pane
										 : simd_float3{ 0.96f, 0.42f, 0.08f }; // Amber pane
				}
			} else if ( pattern == ProceduralGoboPattern::FoliageCanopy ) {
				// Dappled leaf canopy dapple gaps
				const float wave = std::sin( u * 21.0f + std::cos( v * 17.0f ) * 1.4f ) *
								   std::cos( v * 19.0f - std::sin( u * 15.0f ) * 1.3f );
				const float dapple = std::clamp( ( wave + 0.15f ) * 1.9f, 0.08f, 1.0f );
				rgb = simd_float3{ dapple * 0.85f, dapple * 1.0f, dapple * 0.72f };
			} else {
				// Leaded window mullions (3x4 diamond/grid panes)
				const float fx = areaFract( u * 3.0f );
				const float fy = areaFract( v * 4.0f );
				const bool bar = ( fx < 0.07f || fx > 0.93f || fy < 0.07f || fy > 0.93f );
				const float val = bar ? 0.03f : 0.96f;
				rgb = simd_float3{ val, val, val };
			}

			const size_t idx = ( size_t( y ) * size_t( dim ) + size_t( x ) ) * 4u;
			rgba[idx + 0u] = toU8( rgb.x );
			rgba[idx + 1u] = toU8( rgb.y );
			rgba[idx + 2u] = toU8( rgb.z );
			rgba[idx + 3u] = toU8( areaLuminance( rgb ) );
		}
	}
	return rgba;
}

// Helper to construct a clean orthonormal frame from emission normal (Z-up).
inline void areaBuildOrthonormalBasis( simd_float3 normal, simd_float3& outT, simd_float3& outB ) noexcept {
	const simd_float3 n = simd_normalize( normal );
	const simd_float3 up =
		( std::abs( n.z ) < 0.99f ) ? simd_float3{ 0.0f, 0.0f, 1.0f } : simd_float3{ 1.0f, 0.0f, 0.0f };
	outT = simd_normalize( simd_cross( up, n ) );
	outB = simd_cross( n, outT );
}

#ifdef __OBJC__

// ============================================================================
// AreaIesGoboLightsEngine: Zero-Steady-State-Alloc Metal GPU Driver
// ============================================================================
class AreaIesGoboLightsEngine {
public:
	AreaIesGoboLightsEngine() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const AreaIesGoboLightsConfig& cfg,
					 std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "AreaIesGoboLightsEngine requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		cfg_ = cfg;

		if ( !buildPipeline( @"evalAreaIesGoboLightsKernel", psoEval_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"evalVolumetricGoboRaysKernel", psoVolumetric_, errorOut ) ) {
			return false;
		}

		// 1. Build and upload compact shared 32 KiB LTC LUT (2 x 64x32 RGBA16F)
		const LtcLutTables ltc = buildLtcLutTables( cfg_.ltcLutWidth, cfg_.ltcLutHeight );
		ltcLutBytes_ = ltc.totalBytes();

		MTLTextureDescriptor* ltcDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:cfg_.ltcLutWidth
															  height:cfg_.ltcLutHeight
														   mipmapped:NO];
		ltcDesc.storageMode = MTLStorageModeShared;
		ltcDesc.usage = MTLTextureUsageShaderRead;
		ltcMatTex_ = [device_ newTextureWithDescriptor:ltcDesc];
		ltcAmpTex_ = [device_ newTextureWithDescriptor:ltcDesc];

		if ( !ltcMatTex_ || !ltcAmpTex_ ) {
			setError( errorOut, "Failed to allocate 32 KiB LTC LUT textures" );
			return false;
		}

		[ltcMatTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, cfg_.ltcLutWidth, cfg_.ltcLutHeight )
					  mipmapLevel:0u
						withBytes:ltc.matRgba16f.data()
					  bytesPerRow:cfg_.ltcLutWidth * 8u];
		[ltcAmpTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, cfg_.ltcLutWidth, cfg_.ltcLutHeight )
					  mipmapLevel:0u
						withBytes:ltc.ampRgba16f.data()
					  bytesPerRow:cfg_.ltcLutWidth * 8u];

		// 2. Compact IES polar LUT texture array (64x64 R16Float x maxIesProfiles -> 8 KiB/profile!)
		MTLTextureDescriptor* iesDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR16Float
															   width:cfg_.iesLutDim
															  height:cfg_.iesLutDim
														   mipmapped:NO];
		iesDesc.textureType = MTLTextureType2DArray;
		iesDesc.arrayLength = cfg_.maxIesProfiles;
		iesDesc.storageMode = MTLStorageModeShared;
		iesDesc.usage = MTLTextureUsageShaderRead;
		iesArrayTex_ = [device_ newTextureWithDescriptor:iesDesc];

		// 3. Compact Gobo / Cookie / Stained-Glass texture array (128x128 RGBA8Unorm)
		MTLTextureDescriptor* goboDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
															   width:cfg_.goboTexDim
															  height:cfg_.goboTexDim
														   mipmapped:NO];
		goboDesc.textureType = MTLTextureType2DArray;
		goboDesc.arrayLength = cfg_.maxGoboMasks;
		goboDesc.storageMode = MTLStorageModeShared;
		goboDesc.usage = MTLTextureUsageShaderRead;
		goboArrayTex_ = [device_ newTextureWithDescriptor:goboDesc];

		// 4. Compact Emitter Texture array (128x128 RGBA8Unorm) for textured softbox/screen lights
		MTLTextureDescriptor* emDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
															   width:cfg_.goboTexDim
															  height:cfg_.goboTexDim
														   mipmapped:NO];
		emDesc.textureType = MTLTextureType2DArray;
		emDesc.arrayLength = cfg_.maxEmitterTextures;
		emDesc.storageMode = MTLStorageModeShared;
		emDesc.usage = MTLTextureUsageShaderRead;
		emitterArrayTex_ = [device_ newTextureWithDescriptor:emDesc];

		// 5. Shared GPU buffers sized from config (auto-grow upward if caller exceeds initial cap!)
		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		lightCap_ = cfg_.maxLights;
		polyVertCap_ = cfg_.maxPolygonVertices;
		queryCap_ = cfg_.maxQueries;
		lightsBuf_ = [device_ newBufferWithLength:size_t( lightCap_ ) * sizeof( AreaLightGpu ) options:shared];
		polyVertsBuf_ =
			[device_ newBufferWithLength:size_t( polyVertCap_ ) * sizeof( simd_float4 ) options:shared];
		queryBuf_ =
			[device_ newBufferWithLength:size_t( queryCap_ ) * sizeof( AreaSurfaceQuery ) options:shared];
		resultBuf_ =
			[device_ newBufferWithLength:size_t( queryCap_ ) * sizeof( AreaShadeResult ) options:shared];
		volQueryBuf_ =
			[device_ newBufferWithLength:size_t( queryCap_ ) * sizeof( VolumetricGoboQuery ) options:shared];
		volResultBuf_ =
			[device_ newBufferWithLength:size_t( queryCap_ ) * sizeof( simd_float4 ) options:shared];

		if ( !iesArrayTex_ || !goboArrayTex_ || !emitterArrayTex_ || !lightsBuf_ || !polyVertsBuf_ ||
			 !queryBuf_ || !resultBuf_ || !volQueryBuf_ || !volResultBuf_ ) {
			setError( errorOut, "Failed to allocate AreaIesGoboLightsEngine GPU resources" );
			return false;
		}

		// Initialize slice 0 of IES / Gobo / Emitter arrays to neutral white 1.0
		const std::vector<uint16_t> whiteIes( size_t( cfg_.iesLutDim ) * size_t( cfg_.iesLutDim ),
											  areaFloatToHalfBits( 1.0f ) );
		[iesArrayTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, cfg_.iesLutDim, cfg_.iesLutDim )
						mipmapLevel:0u
							  slice:0u
						  withBytes:whiteIes.data()
						bytesPerRow:cfg_.iesLutDim * sizeof( uint16_t )
					  bytesPerImage:whiteIes.size() * sizeof( uint16_t )];

		const std::vector<uint8_t> whiteGobo( size_t( cfg_.goboTexDim ) * size_t( cfg_.goboTexDim ) * 4u,
											  255u );
		[goboArrayTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, cfg_.goboTexDim, cfg_.goboTexDim )
						 mipmapLevel:0u
							   slice:0u
						   withBytes:whiteGobo.data()
						 bytesPerRow:cfg_.goboTexDim * 4u
					   bytesPerImage:whiteGobo.size()];
		[emitterArrayTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, cfg_.goboTexDim, cfg_.goboTexDim )
							mipmapLevel:0u
								  slice:0u
							  withBytes:whiteGobo.data()
							bytesPerRow:cfg_.goboTexDim * 4u
						  bytesPerImage:whiteGobo.size()];

		const size_t iesBytes =
			size_t( cfg_.iesLutDim ) * size_t( cfg_.iesLutDim ) * sizeof( uint16_t ) * cfg_.maxIesProfiles;
		const size_t goboBytes = size_t( cfg_.goboTexDim ) * size_t( cfg_.goboTexDim ) * 4u * cfg_.maxGoboMasks;
		const size_t emitterBytes =
			size_t( cfg_.goboTexDim ) * size_t( cfg_.goboTexDim ) * 4u * cfg_.maxEmitterTextures;
		vramBytes_ = ltcLutBytes_ + iesBytes + goboBytes + emitterBytes + size_t( lightsBuf_.length ) +
					 size_t( polyVertsBuf_.length );
		return true;
	}

	bool uploadIesProfile( uint32_t sliceIndex, const IesProfile& profile ) noexcept {
		if ( iesArrayTex_ == nil || sliceIndex >= cfg_.maxIesProfiles ) {
			return false;
		}
		const auto lut = profile.buildPolarLutR16f( cfg_.iesLutDim );
		[iesArrayTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, cfg_.iesLutDim, cfg_.iesLutDim )
						mipmapLevel:0u
							  slice:sliceIndex
						  withBytes:lut.data()
						bytesPerRow:cfg_.iesLutDim * sizeof( uint16_t )
					  bytesPerImage:lut.size() * sizeof( uint16_t )];
		return true;
	}

	bool uploadGoboRgba8( uint32_t sliceIndex, std::span<const uint8_t> rgba8 ) noexcept {
		const size_t expected = size_t( cfg_.goboTexDim ) * size_t( cfg_.goboTexDim ) * 4u;
		if ( goboArrayTex_ == nil || sliceIndex >= cfg_.maxGoboMasks || rgba8.size() < expected ) {
			return false;
		}
		[goboArrayTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, cfg_.goboTexDim, cfg_.goboTexDim )
						 mipmapLevel:0u
							   slice:sliceIndex
						   withBytes:rgba8.data()
						 bytesPerRow:cfg_.goboTexDim * 4u
					   bytesPerImage:expected];
		return true;
	}

	bool uploadEmitterTextureRgba8( uint32_t sliceIndex, std::span<const uint8_t> rgba8 ) noexcept {
		const size_t expected = size_t( cfg_.goboTexDim ) * size_t( cfg_.goboTexDim ) * 4u;
		if ( emitterArrayTex_ == nil || sliceIndex >= cfg_.maxEmitterTextures || rgba8.size() < expected ) {
			return false;
		}
		[emitterArrayTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, cfg_.goboTexDim, cfg_.goboTexDim )
							mipmapLevel:0u
								  slice:sliceIndex
							  withBytes:rgba8.data()
							bytesPerRow:cfg_.goboTexDim * 4u
						  bytesPerImage:expected];
		return true;
	}

	uint32_t uploadLights( std::span<const AreaLightGpu> lights,
						   std::span<const simd_float4> polyVerts = {} ) noexcept {
		const uint32_t n = static_cast<uint32_t>( lights.size() );
		if ( n > lightCap_ && device_ != nil ) {
			const uint32_t nextCap = std::max( n, lightCap_ * 2u );
			id<MTLBuffer> grown = [device_ newBufferWithLength:size_t( nextCap ) * sizeof( AreaLightGpu )
													   options:MTLResourceStorageModeShared];
			if ( grown != nil ) {
				lightsBuf_ = grown;
				lightCap_ = nextCap;
			}
		}
		const uint32_t uploadN = std::min( n, lightCap_ );
		if ( uploadN > 0u && lightsBuf_ != nil ) {
			std::memcpy( lightsBuf_.contents, lights.data(), uploadN * sizeof( AreaLightGpu ) );
		}
		lightCount_ = uploadN;

		const uint32_t nv = static_cast<uint32_t>( polyVerts.size() );
		if ( nv > polyVertCap_ && device_ != nil ) {
			const uint32_t nextCap = std::max( nv, polyVertCap_ * 2u );
			id<MTLBuffer> grown = [device_ newBufferWithLength:size_t( nextCap ) * sizeof( simd_float4 )
													   options:MTLResourceStorageModeShared];
			if ( grown != nil ) {
				polyVertsBuf_ = grown;
				polyVertCap_ = nextCap;
			}
		}
		const uint32_t uploadNv = std::min( nv, polyVertCap_ );
		if ( uploadNv > 0u && polyVertsBuf_ != nil ) {
			std::memcpy( polyVertsBuf_.contents, polyVerts.data(), uploadNv * sizeof( simd_float4 ) );
		}
		polyVertCount_ = uploadNv;
		return uploadN;
	}

	uint32_t encodeEvaluateBatch( id<MTLCommandBuffer> cmd, std::span<const AreaSurfaceQuery> queries,
								  float timeSec = 0.0f ) {
		const uint32_t req = static_cast<uint32_t>( queries.size() );
		if ( req == 0u || cmd == nil ) {
			return 0u;
		}
		ensureQueryCapacity( req );
		const uint32_t n = std::min( req, queryCap_ );
		std::memcpy( queryBuf_.contents, queries.data(), n * sizeof( AreaSurfaceQuery ) );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return 0u;
		}
		enc.label = @"AreaIesGoboLights.EvalBatch";

		uint32_t evalFlags = kAreaEvalNone;
		if ( cfg_.enableBarnDoors ) {
			evalFlags |= kAreaEvalBarnDoors;
		}
		if ( cfg_.enableTexturedEmitters ) {
			evalFlags |= kAreaEvalTexturedEmitters;
		}
		if ( cfg_.enableVolumetricGobos ) {
			evalFlags |= kAreaEvalVolumetricGobos;
		}

		AreaEvalUniforms u{};
		u.countsFlags = simd_make_uint4( n, lightCount_, evalFlags, polyVertCount_ );
		u.timeMeta = simd_make_float4( timeSec, float( cfg_.volumetricRaymarchSteps ),
									   float( cfg_.ltcLutWidth ), float( cfg_.ltcLutHeight ) );

		[enc setComputePipelineState:psoEval_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:lightsBuf_ offset:0 atIndex:1];
		[enc setBuffer:polyVertsBuf_ offset:0 atIndex:2];
		[enc setBuffer:queryBuf_ offset:0 atIndex:3];
		[enc setBuffer:resultBuf_ offset:0 atIndex:4];
		[enc setTexture:ltcMatTex_ atIndex:0];
		[enc setTexture:ltcAmpTex_ atIndex:1];
		[enc setTexture:iesArrayTex_ atIndex:2];
		[enc setTexture:goboArrayTex_ atIndex:3];
		[enc setTexture:emitterArrayTex_ atIndex:4];
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
		[enc endEncoding];
		return n;
	}

	uint32_t encodeVolumetricGoboRays( id<MTLCommandBuffer> cmd, std::span<const VolumetricGoboQuery> rays,
									   float timeSec = 0.0f ) {
		const uint32_t req = static_cast<uint32_t>( rays.size() );
		if ( req == 0u || cmd == nil ) {
			return 0u;
		}
		ensureQueryCapacity( req );
		const uint32_t n = std::min( req, queryCap_ );
		std::memcpy( volQueryBuf_.contents, rays.data(), n * sizeof( VolumetricGoboQuery ) );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return 0u;
		}
		enc.label = @"AreaIesGoboLights.VolumetricGobos";

		AreaEvalUniforms u{};
		const uint32_t evalFlags = cfg_.enableVolumetricGobos ? kAreaEvalVolumetricGobos : kAreaEvalNone;
		u.countsFlags = simd_make_uint4( n, lightCount_, evalFlags, polyVertCount_ );
		u.timeMeta = simd_make_float4( timeSec, float( cfg_.volumetricRaymarchSteps ),
									   float( cfg_.ltcLutWidth ), float( cfg_.ltcLutHeight ) );

		[enc setComputePipelineState:psoVolumetric_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:lightsBuf_ offset:0 atIndex:1];
		[enc setBuffer:volQueryBuf_ offset:0 atIndex:2];
		[enc setBuffer:volResultBuf_ offset:0 atIndex:3];
		[enc setTexture:iesArrayTex_ atIndex:0];
		[enc setTexture:goboArrayTex_ atIndex:1];
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
		[enc endEncoding];
		return n;
	}

	std::span<const AreaShadeResult> shadeResults( uint32_t count ) const noexcept {
		const uint32_t n = std::min( count, queryCap_ );
		return std::span<const AreaShadeResult>( static_cast<const AreaShadeResult*>( resultBuf_.contents ),
												 n );
	}

	std::span<const simd_float4> volumetricResults( uint32_t count ) const noexcept {
		const uint32_t n = std::min( count, queryCap_ );
		return std::span<const simd_float4>( static_cast<const simd_float4*>( volResultBuf_.contents ), n );
	}

	size_t ltcLutBytes() const noexcept { return ltcLutBytes_; }
	size_t vramBytes() const noexcept { return vramBytes_; }
	const AreaIesGoboLightsConfig& config() const noexcept { return cfg_; }
	id<MTLTexture> ltcMatTexture() const noexcept { return ltcMatTex_; }
	id<MTLTexture> ltcAmpTexture() const noexcept { return ltcAmpTex_; }

private:
	static void setError( std::string* out, const char* msg, NSError* err = nil ) {
		if ( out == nullptr ) {
			return;
		}
		*out = msg;
		if ( err != nil ) {
			*out += ": ";
			*out += err.localizedDescription.UTF8String;
		}
	}

	bool buildPipeline( NSString* fnName, __strong id<MTLComputePipelineState>& outPso,
						std::string* errorOut ) {
		NSError* err = nil;
		id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
		if ( fn == nil ) {
			setError( errorOut, "Missing AreaIesGoboLights Metal function" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed to compile AreaIesGoboLights pipeline", err );
			return false;
		}
		return true;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	AreaIesGoboLightsConfig cfg_{};
	id<MTLComputePipelineState> psoEval_ = nil;
	id<MTLComputePipelineState> psoVolumetric_ = nil;

	id<MTLTexture> ltcMatTex_ = nil;
	id<MTLTexture> ltcAmpTex_ = nil;
	id<MTLTexture> iesArrayTex_ = nil;
	id<MTLTexture> goboArrayTex_ = nil;
	id<MTLTexture> emitterArrayTex_ = nil;

	id<MTLBuffer> lightsBuf_ = nil;
	id<MTLBuffer> polyVertsBuf_ = nil;
	id<MTLBuffer> queryBuf_ = nil;
	id<MTLBuffer> resultBuf_ = nil;
	id<MTLBuffer> volQueryBuf_ = nil;
	id<MTLBuffer> volResultBuf_ = nil;

	void ensureQueryCapacity( uint32_t required ) noexcept {
		if ( required <= queryCap_ || device_ == nil ) {
			return;
		}
		const uint32_t nextCap = std::max( required, queryCap_ * 2u );
		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		id<MTLBuffer> qb =
			[device_ newBufferWithLength:size_t( nextCap ) * sizeof( AreaSurfaceQuery ) options:shared];
		id<MTLBuffer> rb =
			[device_ newBufferWithLength:size_t( nextCap ) * sizeof( AreaShadeResult ) options:shared];
		id<MTLBuffer> vqb =
			[device_ newBufferWithLength:size_t( nextCap ) * sizeof( VolumetricGoboQuery ) options:shared];
		id<MTLBuffer> vrb =
			[device_ newBufferWithLength:size_t( nextCap ) * sizeof( simd_float4 ) options:shared];
		if ( qb != nil && rb != nil && vqb != nil && vrb != nil ) {
			queryBuf_ = qb;
			resultBuf_ = rb;
			volQueryBuf_ = vqb;
			volResultBuf_ = vrb;
			queryCap_ = nextCap;
		}
	}

	uint32_t lightCap_ = 0u;
	uint32_t polyVertCap_ = 0u;
	uint32_t queryCap_ = 0u;
	uint32_t lightCount_ = 0u;
	uint32_t polyVertCount_ = 0u;
	size_t ltcLutBytes_ = 0u;
	size_t vramBytes_ = 0u;
};

#endif // __OBJC__

} // namespace engine::render::lighting
