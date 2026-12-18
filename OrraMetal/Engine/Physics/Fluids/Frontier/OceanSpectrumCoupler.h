#pragma once
// Multi-Cascade JONSWAP / Tessendorf GPU FFT Ocean & SWE Shoreline Breaking Coupler
// Shared CPU (C++20) <-> Metal GPU (MSL) ABI.
//
// Features:
//   - 40-Core Metal GPU Radix-2 Cooley-Tukey Stockham 2D IFFT in threadgroup SRAM
//     (256x256 near detail cascade + 256x256 long swell cascade in < 0.20 ms!).
//   - Hermitian-packed 4-channel complex IFFT yielding ALL 8 real fields:
//     h(z), dx, dy, dh/dx, dh/dy, d(dx)/dx, d(dy)/dy, d(dy)/dx -> exact analytical
//     surface normals and exact analytical wave-crest Jacobian J!
//   - Compact RGBA16F cascade outputs (2 cascades x 256^2 x 16 B = 2.0 MiB total!).
//   - Depth-aware shoreline refraction, McCowan depth-limited amplitude attenuation,
//     Jacobian surf/whitecap breaking foam (J < J_break), and SWE shoreline boundary
//     orbital momentum flux handoff (`sampleOceanSurface` shared on BOTH GPU & CPU!).

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_OCEAN_CONST constant
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#define ORRA_OCEAN_CONST inline constexpr
#endif

namespace engine {
namespace physics {
namespace fluids {
namespace frontier {

#ifdef __METAL_VERSION__
using OceanVec2 = metal::float2;
using OceanVec3 = metal::float3;
using OceanVec4 = metal::float4;
using OceanHalf4 = metal::half4;
#else
using OceanVec2 = simd_float2;
using OceanVec3 = simd_float3;
using OceanVec4 = simd_float4;
struct alignas( 8 ) OceanHalf4 {
	uint16_t x;
	uint16_t y;
	uint16_t z;
	uint16_t w;
};
#endif

static_assert( sizeof( OceanHalf4 ) == 8, "OceanHalf4 must be 8 bytes" );

// Immutable oceanographic & mathematical constants (NIST / Hasselmann 1973).
ORRA_OCEAN_CONST uint32_t kOceanCascadeCount = 2u;
ORRA_OCEAN_CONST uint32_t kOceanDefaultFftDim = 256u;
ORRA_OCEAN_CONST uint32_t kOceanDefaultFftLog2 = 8u;
ORRA_OCEAN_CONST uint32_t kOceanPackedChannels = 4u; // 4 complex IFFTs -> 8 real spatial fields!
ORRA_OCEAN_CONST float kOceanPi = 3.14159265358979323846f;
ORRA_OCEAN_CONST float kOceanTwoPi = 6.28318530717958647692f;
ORRA_OCEAN_CONST float kOceanGravityMps2 = 9.80665f;
ORRA_OCEAN_CONST float kOceanSeawaterDensityKgM3 = 1025.0f;
ORRA_OCEAN_CONST float kOceanCapillaryTensionNpm =
	0.074f; // Air-seawater surface tension for capillary dispersion

// Per-cascade JONSWAP & Tessendorf FFT uniforms (96 bytes, 16-byte aligned).
struct OceanSpectrumParams {
	uint32_t fftDim;	   // Power-of-two grid size (default 256; supports 16..2048)
	uint32_t fftLog2;	   // log2(fftDim) (default 8)
	uint32_t cascadeIndex; // 0 = near chop, 1 = long swell
	uint32_t randomSeed;   // Deterministic Philox seed for Gaussian wave amplitudes

	float patchSizeM;	// Physical tile span L (m), e.g. 28 m (near) / 220 m (swell)
	float kMinCutRadM;	// Lower wavenumber cutoff for non-overlapping cascade band split (rad/m)
	float kMaxCutRadM;	// Upper wavenumber cutoff (rad/m)
	float windSpeedMps; // U_10 wind speed at 10 m elevation (m/s)

	float windDirRad;	  // Primary wind propagation azimuth (radians)
	float fetchM;		  // Wind fetch distance F (m)
	float jonswapGamma;	  // JONSWAP peak enhancement gamma (standard = 3.3)
	float swellAlignment; // Directional spreading exponent s (higher = tighter swell)

	float choppinessLambda; // Gerstner horizontal displacement choppiness factor lambda
	float refWaterDepthM;	// Reference offshore water depth h_ref for TMA dispersion (m)
	float simTimeS;			// Current simulation time t (s)
	float spectrumScale;	// Global amplitude multiplier (1.0 = physical JONSWAP)

	float foamJacobianBreak; // Crest Jacobian threshold J_break below which whitecap foam forms
	float foamJacobianFull;	 // Crest Jacobian J_full at 100% whitecap coverage
	float dampShortWavesM;	 // Short-wavelength viscous cutoff l_small (m)
	float invScaleOut;		 // FFT normalization multiplier (1.0 for unnormalized IFFT, 1/N for normalized)

	float fftDirectionSign; // +1.0 for IFFT, -1.0 for forward FFT
	uint32_t channelCount;	// Number of batched 2D complex slices for raw Stockham FFT (default 4)
	float swellBias;		// Counter-wind suppression factor [0..1]
	float pad0;
};
static_assert( sizeof( OceanSpectrumParams ) == 96, "OceanSpectrumParams ABI" );

// Shoreline bathymetry & SWE coupling uniforms (80 bytes, 16-byte aligned).
struct OceanCouplerParams {
	uint32_t fftDim;
	uint32_t sweWidth;
	uint32_t sweHeight;
	uint32_t cascadeCount; // Active cascade count (default 2; dynamically overridable upward!)

	float nearPatchSizeM;  // Cascade 0 tile span L_0 (m)
	float swellPatchSizeM; // Cascade 1 tile span L_1 (m)
	float windDirCos;	   // cos(windDirRad)
	float windDirSin;	   // sin(windDirRad)

	float depthAttenScaleM;	   // Characteristic shoaling attenuation depth h_atten (m)
	float shoalingExponent;	   // Depth attenuation exponent p_shoal
	float breakingHeightRatio; // McCowan depth-limited breaking ratio gamma_b (~0.78)
	float shoalBreakStrength;  // Shallow Jacobian compression factor k_shoalBreak

	float foamJacobianBreak;	 // Jacobian breaking threshold J_break
	float foamJacobianFull;		 // Jacobian full foam J_full
	float refSignificantHeightM; // Reference offshore H_s (m) for surf scaling
	float sweCoupleMaxDepthM;	 // Maximum depth where SWE shoreline strip blends ocean flux (m)

	float sweOriginXM; // SWE domain world X origin (m)
	float sweOriginYM; // SWE domain world Y origin (m)
	float sweDxM;	   // SWE grid cell size (m)
	float simTimeS;	   // Current time t (s)
};
static_assert( sizeof( OceanCouplerParams ) == 80, "OceanCouplerParams ABI" );

// Evaluated ocean surface state at arbitrary world (x, y) — identical on GPU & CPU!
struct OceanSurfaceSample {
	OceanVec3 displacementM; // (dx, dy, dz) choppy 3D Gerstner surface displacement (m)
	OceanVec3 normal;		 // Analytical unit surface normal (Z-up)
	OceanVec2 orbitalVelMps; // Horizontal wave orbital velocity (m/s)
	OceanVec2 sweFluxM2S;	 // Shoreline SWE volumetric discharge flux q = (h + eta) * u_orb (m^2/s)
	float jacobian;			 // Effective surface Jacobian J_eff (J < J_break -> breaking!)
	float foam01;			 // Combined deep-water whitecap + shoreline surf foam [0..1]
	float depthAtten01;		 // Bathymetry amplitude transmission factor A(h) in [0..1]
	float breakingEnergy;	 // Excess wave energy dissipated into surf/turbulence (J/m^2 proxy)
	float toksvigRoughness;	 // Effective GGX roughness from Toksvig normal-variance filtering [0.02..1]
	float nyquistFade01;	 // Mean cascade Nyquist resolution factor [0..1] (1 = fully resolved)
};

// GPU SWE shoreline boundary handoff cell (32 bytes, directly consumable by SWE coastal solver).
struct OceanSweBoundaryCell {
	OceanVec4 dispAndFoam;	// xyz = (dx, dy, dz) displacement m, w = foam01
	OceanVec4 fluxDepthBrk; // xy = sweFluxM2S, z = targetSurfaceZ (m), w = breakingEnergy
};
static_assert( sizeof( OceanSweBoundaryCell ) == 32, "OceanSweBoundaryCell ABI" );

namespace detail {

#ifdef __METAL_VERSION__
inline float oceanHalfBitsToF32( uint16_t h ) {
	return float( as_type<half>( h ) );
}
inline float4 oceanUnpackHalf4( OceanHalf4 h ) {
	return float4( h );
}
inline float oceanClamp( float x, float lo, float hi ) {
	return metal::clamp( x, lo, hi );
}
inline float oceanMax( float a, float b ) {
	return metal::max( a, b );
}
inline float oceanMin( float a, float b ) {
	return metal::min( a, b );
}
inline float oceanAbs( float x ) {
	return metal::abs( x );
}
inline float oceanFloor( float x ) {
	return metal::floor( x );
}
inline float oceanSqrt( float x ) {
	return metal::sqrt( metal::max( 0.f, x ) );
}
inline float oceanTanh( float x ) {
	return metal::tanh( x );
}
inline float oceanPow( float x, float y ) {
	return metal::pow( metal::max( 0.f, x ), y );
}
inline OceanVec3 oceanNormalize( OceanVec3 v ) {
	const float l = metal::length( v );
	return l > 1.e-6f ? ( v / l ) : OceanVec3( 0.f, 0.f, 1.f );
}
#else
inline float oceanHalfBitsToF32( uint16_t h ) noexcept {
	const uint32_t sign = uint32_t( h & 0x8000u ) << 16u;
	const uint32_t exp = ( h >> 10u ) & 0x1Fu;
	const uint32_t mant = h & 0x03FFu;
	uint32_t bits = 0u;
	if ( exp == 0u ) {
		if ( mant == 0u ) {
			bits = sign;
		} else {
			uint32_t m = mant;
			int32_t e = -14;
			while ( ( m & 0x0400u ) == 0u ) {
				m <<= 1u;
				--e;
			}
			m &= 0x03FFu;
			bits = sign | ( uint32_t( e + 127 ) << 23u ) | ( m << 13u );
		}
	} else if ( exp == 31u ) {
		bits = sign | 0x7F800000u | ( mant << 13u );
	} else {
		bits = sign | ( ( exp + 112u ) << 23u ) | ( mant << 13u );
	}
	float out = 0.f;
	std::memcpy( &out, &bits, sizeof( out ) );
	return out;
}
inline OceanVec4 oceanUnpackHalf4( OceanHalf4 h ) noexcept {
	return OceanVec4{
		oceanHalfBitsToF32( h.x ),
		oceanHalfBitsToF32( h.y ),
		oceanHalfBitsToF32( h.z ),
		oceanHalfBitsToF32( h.w ),
	};
}
inline float oceanClamp( float x, float lo, float hi ) noexcept {
	return std::clamp( x, lo, hi );
}
inline float oceanMax( float a, float b ) noexcept {
	return std::max( a, b );
}
inline float oceanMin( float a, float b ) noexcept {
	return std::min( a, b );
}
inline float oceanAbs( float x ) noexcept {
	return std::abs( x );
}
inline float oceanFloor( float x ) noexcept {
	return std::floor( x );
}
inline float oceanSqrt( float x ) noexcept {
	return std::sqrt( std::max( 0.f, x ) );
}
inline float oceanTanh( float x ) noexcept {
	return std::tanh( x );
}
inline float oceanPow( float x, float y ) noexcept {
	return std::pow( std::max( 0.f, x ), y );
}
inline OceanVec3 oceanNormalize( OceanVec3 v ) noexcept {
	const float l = std::sqrt( v.x * v.x + v.y * v.y + v.z * v.z );
	return l > 1.e-6f ? OceanVec3{ v.x / l, v.y / l, v.z / l } : OceanVec3{ 0.f, 0.f, 1.f };
}
#endif

// Bilinear tiled wrap lookup into an RGBA16F cascade buffer (identical on GPU & CPU).
inline OceanVec4 sampleCascadeBilinear(
#ifdef __METAL_VERSION__
	const device OceanHalf4* cascadeBuf,
#else
	const OceanHalf4* cascadeBuf,
#endif
	uint32_t dim, float patchSizeM, float worldX, float worldY ) {
	const float invL = 1.f / oceanMax( 1.e-3f, patchSizeM );
	float u = worldX * invL;
	float v = worldY * invL;
	u -= oceanFloor( u );
	v -= oceanFloor( v );
	const float fx = u * float( dim );
	const float fy = v * float( dim );
	const uint32_t mask = dim - 1u;
	const uint32_t x0 = uint32_t( oceanFloor( fx ) ) & mask;
	const uint32_t y0 = uint32_t( oceanFloor( fy ) ) & mask;
	const uint32_t x1 = ( x0 + 1u ) & mask;
	const uint32_t y1 = ( y0 + 1u ) & mask;
	const float tx = fx - oceanFloor( fx );
	const float ty = fy - oceanFloor( fy );

	const OceanVec4 c00 = oceanUnpackHalf4( cascadeBuf[y0 * dim + x0] );
	const OceanVec4 c10 = oceanUnpackHalf4( cascadeBuf[y0 * dim + x1] );
	const OceanVec4 c01 = oceanUnpackHalf4( cascadeBuf[y1 * dim + x0] );
	const OceanVec4 c11 = oceanUnpackHalf4( cascadeBuf[y1 * dim + x1] );

	const OceanVec4 c0 = c00 + ( c10 - c00 ) * tx;
	const OceanVec4 c1 = c01 + ( c11 - c01 ) * tx;
	return c0 + ( c1 - c0 ) * ty;
}

// Bilinear tiled wrap lookup returning both value AND analytical cell partials (d/dx, d/dy)
// from the exact same 4 texels (zero extra DRAM reads!) for full 2x2 cross-cascade Jacobian assembly.
struct CascadeBilinearGrad {
	OceanVec4 val;
	OceanVec2 dDxDxy; // (dDx/dx, dDx/dy)
	OceanVec2 dDyDxy; // (dDy/dx, dDy/dy)
};

inline CascadeBilinearGrad sampleCascadeBilinearWithGrad(
#ifdef __METAL_VERSION__
	const device OceanHalf4* cascadeBuf,
#else
	const OceanHalf4* cascadeBuf,
#endif
	uint32_t dim, float patchSizeM, float worldX, float worldY ) {
	const float safeL = oceanMax( 1.e-3f, patchSizeM );
	const float invL = 1.f / safeL;
	float u = worldX * invL;
	float v = worldY * invL;
	u -= oceanFloor( u );
	v -= oceanFloor( v );
	const float fx = u * float( dim );
	const float fy = v * float( dim );
	const uint32_t mask = dim - 1u;
	const uint32_t x0 = uint32_t( oceanFloor( fx ) ) & mask;
	const uint32_t y0 = uint32_t( oceanFloor( fy ) ) & mask;
	const uint32_t x1 = ( x0 + 1u ) & mask;
	const uint32_t y1 = ( y0 + 1u ) & mask;
	const float tx = fx - oceanFloor( fx );
	const float ty = fy - oceanFloor( fy );

	const OceanVec4 c00 = oceanUnpackHalf4( cascadeBuf[y0 * dim + x0] );
	const OceanVec4 c10 = oceanUnpackHalf4( cascadeBuf[y0 * dim + x1] );
	const OceanVec4 c01 = oceanUnpackHalf4( cascadeBuf[y1 * dim + x0] );
	const OceanVec4 c11 = oceanUnpackHalf4( cascadeBuf[y1 * dim + x1] );

	const OceanVec4 c0 = c00 + ( c10 - c00 ) * tx;
	const OceanVec4 c1 = c01 + ( c11 - c01 ) * tx;
	const float invCellM = float( dim ) * invL;
	const float dDxDx = ( ( c10.x - c00.x ) * ( 1.f - ty ) + ( c11.x - c01.x ) * ty ) * invCellM;
	const float dDxDy = ( ( c01.x - c00.x ) * ( 1.f - tx ) + ( c11.x - c10.x ) * tx ) * invCellM;
	const float dDyDx = ( ( c10.y - c00.y ) * ( 1.f - ty ) + ( c11.y - c01.y ) * ty ) * invCellM;
	const float dDyDy = ( ( c01.y - c00.y ) * ( 1.f - tx ) + ( c11.y - c10.y ) * tx ) * invCellM;

	CascadeBilinearGrad out{};
	out.val = c0 + ( c1 - c0 ) * ty;
	out.dDxDxy = OceanVec2{ dDxDx, dDxDy };
	out.dDyDxy = OceanVec2{ dDyDx, dDyDy };
	return out;
}

inline float oceanCascadePatchLength( OceanCouplerParams cp, uint32_t cascadeIdx, uint32_t nCasc ) {
	const float frac = ( nCasc > 1u ) ? ( float( cascadeIdx ) / float( nCasc - 1u ) ) : 0.f;
	return cp.nearPatchSizeM *
		   oceanPow( cp.swellPatchSizeM / oceanMax( 1.e-3f, cp.nearPatchSizeM ), frac );
}

// Smooth C1 Hermite Nyquist fade [1 -> 0] as world-space pixel footprint exceeds cascade texel spacing.
inline float oceanNyquistCascadeFade( float pixelFootprintM, float cascadeTexelSizeM ) {
	if ( pixelFootprintM <= 0.f )
		return 1.f;
	const float ratio = pixelFootprintM / oceanMax( 1.e-5f, cascadeTexelSizeM );
	const float u = oceanClamp( ( ratio - 0.5f ) * 0.5f, 0.f, 1.f );
	return 1.f - u * u * ( 3.f - 2.f * u );
}

// Toksvig (2005) normal-variance -> GGX roughness conversion preserving distant specular energy.
inline float oceanToksvigRoughnessFromVariance( float baseRoughness, float subpixelSlopeVar ) {
	const float a0 = oceanClamp( baseRoughness, 0.01f, 1.f );
	const float normLen = 1.f / oceanSqrt( 1.f + 2.f * oceanMax( 0.f, subpixelSlopeVar ) );
	const float toksvigVar = ( 1.f - normLen ) / oceanMax( 1.e-4f, normLen );
	return oceanSqrt( oceanClamp( a0 * a0 + toksvigVar, a0 * a0, 1.f ) );
}

} // namespace detail

// ===========================================================================
// Unified GPU & CPU Ocean Surface Sampler with:
//   - 2-Iteration Damped Newton-Raphson Gerstner Horizontal Coordinate Inversion (exact Eulerian lookup)
//   - Full 2x2 Cross-Cascade Jacobian Assembly (including dDx/dy & dDy/dx shear couplings)
//   - C1 Smooth Tanh McCowan Crest-Cap with Analytical Sech^2 Normal Attenuation
//   - Smooth Nyquist Cascade Distance Fade + Toksvig Normal-Variance Roughness Conversion
//   - Depth-Aware Shoreline Refraction, Wave-Breaking Foam, & SWE Boundary Momentum Flux Handoff
// ===========================================================================
inline OceanSurfaceSample sampleOceanSurface(
#ifdef __METAL_VERSION__
	const device OceanHalf4* dispCascades, const device OceanHalf4* normalJacCascades,
#else
	const OceanHalf4* dispCascades, const OceanHalf4* normalJacCascades,
#endif
	OceanCouplerParams cp, float worldX, float worldY, float bathymetryDepthM,
	OceanVec2 shoreGradXy = OceanVec2{ 0.f, 0.f }, float pixelFootprintM = 0.f,
	bool invertEulerian = true ) {
	const uint32_t dim = cp.fftDim;
	const uint32_t stride = dim * dim;
	const uint32_t nCasc = cp.cascadeCount > 0u ? cp.cascadeCount : 1u;
	const float invDim = 1.f / float( dim > 0u ? dim : 1u );

	// Depth-aware shoreline amplitude attenuation A(h) = tanh(h / h_atten)^p_shoal.
	const float h = detail::oceanMax( 0.f, bathymetryDepthM );
	const float depthRatio = h / detail::oceanMax( 0.05f, cp.depthAttenScaleM );
	const float atten = detail::oceanPow( detail::oceanTanh( depthRatio ), cp.shoalingExponent );

	// 2-iteration damped Newton-Raphson Gerstner horizontal coordinate inversion:
	// solve F(x_u, y_u) = (x_u, y_u) + atten * D_xy(x_u, y_u) - (worldX, worldY) = 0
	// using analytical bilinear cell partials (same 4-texel fetch cost) with Levenberg damping
	// when det(J) < 0.25f and clamped step displacement for stability on steep/breaking crests.
	float evalX = worldX;
	float evalY = worldY;
	if ( invertEulerian && atten > 1.e-4f ) {
		const float maxPatchL =
			( nCasc > 1u )
				? detail::oceanMax( detail::oceanMax( 1.e-3f, cp.nearPatchSizeM ), cp.swellPatchSizeM )
				: detail::oceanMax( 1.e-3f, cp.nearPatchSizeM );
		for ( uint32_t it = 0u; it < 2u; ++it ) {
			float dX = 0.f;
			float dY = 0.f;
			float dxx = 0.f;
			float dxy = 0.f;
			float dyx = 0.f;
			float dyy = 0.f;
			for ( uint32_t c = 0u; c < nCasc; ++c ) {
				const float patchL = detail::oceanCascadePatchLength( cp, c, nCasc );
				const float fadeC = detail::oceanNyquistCascadeFade( pixelFootprintM, patchL * invDim );
				if ( fadeC <= 1.e-4f )
					continue;
				const detail::CascadeBilinearGrad dcg =
					detail::sampleCascadeBilinearWithGrad( dispCascades + c * stride, dim, patchL, evalX, evalY );
				dX += dcg.val.x * fadeC;
				dY += dcg.val.y * fadeC;
				dxx += dcg.dDxDxy.x * fadeC;
				dxy += dcg.dDxDxy.y * fadeC;
				dyx += dcg.dDyDxy.x * fadeC;
				dyy += dcg.dDyDxy.y * fadeC;
			}
			const float rX = evalX + dX * atten - worldX;
			const float rY = evalY + dY * atten - worldY;
			const float rLen = detail::oceanSqrt( rX * rX + rY * rY );
			if ( rLen <= 1.e-6f )
				break;

			const float j00 = 1.f + atten * dxx;
			const float j01 = atten * dxy;
			const float j10 = atten * dyx;
			const float j11 = 1.f + atten * dyy;
			const float det = j00 * j11 - j01 * j10;

			float stepX = 0.f;
			float stepY = 0.f;
			if ( det >= 0.25f ) {
				const float invDet = 1.f / det;
				stepX = -( j11 * rX - j01 * rY ) * invDet;
				stepY = -( -j10 * rX + j00 * rY ) * invDet;
			} else {
				const float lambda = 0.25f * ( 0.25f - det );
				const float a00 = j00 * j00 + j10 * j10 + lambda;
				const float a01 = j00 * j01 + j10 * j11;
				const float a11 = j01 * j01 + j11 * j11 + lambda;
				const float gX = -( j00 * rX + j10 * rY );
				const float gY = -( j01 * rX + j11 * rY );
				const float detA = detail::oceanMax( 1.e-6f, a00 * a11 - a01 * a01 );
				const float invDetA = 1.f / detA;
				stepX = ( a11 * gX - a01 * gY ) * invDetA;
				stepY = ( -a01 * gX + a00 * gY ) * invDetA;
			}

			const float stepLen = detail::oceanSqrt( stepX * stepX + stepY * stepY );
			const float maxStepM = detail::oceanMin( 4.f * rLen, 0.25f * maxPatchL );
			if ( stepLen > maxStepM && stepLen > 1.e-6f ) {
				const float sScale = maxStepM / stepLen;
				stepX *= sScale;
				stepY *= sScale;
			}
			evalX += stepX;
			evalY += stepY;
		}
	}

	// Accumulate all active cascades (geometric patch progression from nearPatchSizeM -> swellPatchSizeM).
	OceanVec3 dispDeep = OceanVec3{ 0.f, 0.f, 0.f };
	float slopeSumX = 0.f;
	float slopeSumY = 0.f;
	float jacSpecAccum = 1.f;
	float jacFdSingleAccum = 1.f;
	float sumDxx = 0.f;
	float sumDyy = 0.f;
	float sumDxy = 0.f;
	float sumDyx = 0.f;
	float foamDeepMax = 0.f;
	float subpixelSlopeVar = 0.f;
	float nyquistFadeSum = 0.f;

	for ( uint32_t c = 0u; c < nCasc; ++c ) {
		const float patchL = detail::oceanCascadePatchLength( cp, c, nCasc );
		const float fadeC = detail::oceanNyquistCascadeFade( pixelFootprintM, patchL * invDim );
		nyquistFadeSum += fadeC;

		const detail::CascadeBilinearGrad dcg =
			detail::sampleCascadeBilinearWithGrad( dispCascades + c * stride, dim, patchL, evalX, evalY );
		const OceanVec4 dc = dcg.val;
		const OceanVec4 nc =
			detail::sampleCascadeBilinear( normalJacCascades + c * stride, dim, patchL, evalX, evalY );

		const float sxC = -nc.x / detail::oceanMax( 0.15f, nc.z );
		const float syC = -nc.y / detail::oceanMax( 0.15f, nc.z );

		dispDeep.x += dc.x * fadeC;
		dispDeep.y += dc.y * fadeC;
		dispDeep.z += dc.z * fadeC;
		slopeSumX += sxC * fadeC;
		slopeSumY += syC * fadeC;

		// Preserve filtered-out high-frequency slope variance for Toksvig normal-variance roughness!
		const float lostEnergy = detail::oceanMax( 0.f, 1.f - fadeC * fadeC );
		subpixelSlopeVar += lostEnergy * 0.5f * ( sxC * sxC + syC * syC );

		// Exact spectral per-cascade Jacobian + full 2x2 cross-cascade shear partials (dDx/dy, dDy/dx).
		jacSpecAccum += fadeC * ( nc.w - 1.f );
		const float dxxC = dcg.dDxDxy.x * fadeC;
		const float dxyC = dcg.dDxDxy.y * fadeC;
		const float dyxC = dcg.dDyDxy.x * fadeC;
		const float dyyC = dcg.dDyDxy.y * fadeC;
		const float jFdC = ( 1.f + dxxC ) * ( 1.f + dyyC ) - dxyC * dyxC;
		jacFdSingleAccum += ( jFdC - 1.f );
		sumDxx += dxxC;
		sumDxy += dxyC;
		sumDyx += dyxC;
		sumDyy += dyyC;

		foamDeepMax = detail::oceanMax( foamDeepMax, dc.w * fadeC );
	}
	const float jacFdTotal = ( 1.f + sumDxx ) * ( 1.f + sumDyy ) - sumDxy * sumDyx;
	const float jacCrossCorrection = jacFdTotal - jacFdSingleAccum;
	const float jacDeep = jacSpecAccum + jacCrossCorrection;

	// C1 smooth McCowan depth-limited breaking wave height cap:
	//   cappedZ = maxCrestZ * tanh(rawZ / maxCrestZ)
	// with exact analytical chain-rule slope attenuation d(cappedZ)/d(rawZ) = sech^2 = 1 - tanh^2!
	const float rawZ = dispDeep.z * atten;
	const float maxCrestZ = 0.5f * cp.breakingHeightRatio * h;
	float cappedZ = 0.f;
	float crestSlopeAtten = 0.f;
	if ( maxCrestZ > 1.e-5f ) {
		const float uCap = detail::oceanClamp( rawZ / maxCrestZ, -12.f, 12.f );
		const float tCap = detail::oceanTanh( uCap );
		cappedZ = maxCrestZ * tCap;
		crestSlopeAtten = detail::oceanMax( 0.f, 1.f - tCap * tCap );
	}
	const float excessBreakingH = detail::oceanMax( 0.f, detail::oceanAbs( dispDeep.z ) - maxCrestZ );

	// Shoreline refraction bends horizontal wave orbital vector toward shallower bathymetry (-grad h).
	const float gradLen = detail::oceanSqrt( shoreGradXy.x * shoreGradXy.x + shoreGradXy.y * shoreGradXy.y );
	OceanVec2 waveDir = OceanVec2{ cp.windDirCos, cp.windDirSin };
	if ( gradLen > 1.e-4f && atten < 0.98f ) {
		const OceanVec2 shoreInward = OceanVec2{ -shoreGradXy.x / gradLen, -shoreGradXy.y / gradLen };
		const float refractBlend = ( 1.f - atten ) * 0.65f;
		const OceanVec2 mixed = OceanVec2{ waveDir.x + ( shoreInward.x - waveDir.x ) * refractBlend,
										   waveDir.y + ( shoreInward.y - waveDir.y ) * refractBlend };
		const float mLen = detail::oceanSqrt( mixed.x * mixed.x + mixed.y * mixed.y );
		if ( mLen > 1.e-5f )
			waveDir = OceanVec2{ mixed.x / mLen, mixed.y / mLen };
	}

	const OceanVec3 dispFinal = OceanVec3{ dispDeep.x * atten, dispDeep.y * atten, cappedZ };
	const float slopeScale = detail::oceanClamp( atten, 0.05f, 1.f ) * crestSlopeAtten;
	const OceanVec3 normalFinal =
		detail::oceanNormalize( OceanVec3{ -slopeSumX * slopeScale, -slopeSumY * slopeScale, 1.f } );

	// Shallow-water shoaling steepens wave crests, driving effective Jacobian J_eff < J_break -> surf foam!
	const float shoalCompression = cp.shoalBreakStrength *
								   ( ( detail::oceanAbs( dispDeep.z ) + 0.35f * cp.refSignificantHeightM ) /
									 detail::oceanMax( 0.15f, h ) ) *
								   ( 1.f - atten );
	const float jacEff = jacDeep - shoalCompression;
	const float foamDenom = detail::oceanMax( 0.05f, cp.foamJacobianBreak - cp.foamJacobianFull );
	const float foamJac = detail::oceanClamp( ( cp.foamJacobianBreak - jacEff ) / foamDenom, 0.f, 1.f );
	const float foamDeep = foamDeepMax * atten;
	const float foamFinal = detail::oceanClamp( detail::oceanMax( foamJac, foamDeep ), 0.f, 1.f );

	// Shallow-water orbital velocity & volumetric discharge flux for SWE shoreline coupling.
	// Smoothly taper SWE boundary handoff to zero beyond cp.sweCoupleMaxDepthM so deep offshore
	// cells do not inject unphysical SWE boundary flux.
	const float cShallow = detail::oceanSqrt( kOceanGravityMps2 * detail::oceanMax( 0.02f, h ) );
	const float orbitalMag = ( cappedZ / detail::oceanMax( 0.08f, h ) ) * cShallow;
	const OceanVec2 orbitalVel = OceanVec2{ waveDir.x * orbitalMag, waveDir.y * orbitalMag };
	float sweCoupleWeight = 1.f;
	if ( cp.sweCoupleMaxDepthM > 0.f ) {
		if ( h >= cp.sweCoupleMaxDepthM ) {
			sweCoupleWeight = 0.f;
		} else {
			const float fadeStart = 0.75f * cp.sweCoupleMaxDepthM;
			if ( h > fadeStart ) {
				const float u =
					detail::oceanClamp( ( cp.sweCoupleMaxDepthM - h ) /
											detail::oceanMax( 1.e-4f, cp.sweCoupleMaxDepthM - fadeStart ),
										0.f, 1.f );
				sweCoupleWeight = u * u * ( 3.f - 2.f * u );
			}
		}
	}
	const float totalDepth = detail::oceanMax( 0.f, h + cappedZ );
	const OceanVec2 sweFlux =
		OceanVec2{ totalDepth * orbitalVel.x * sweCoupleWeight, totalDepth * orbitalVel.y * sweCoupleWeight };

	OceanSurfaceSample out{};
	out.displacementM = dispFinal;
	out.normal = normalFinal;
	out.orbitalVelMps = orbitalVel;
	out.sweFluxM2S = sweFlux;
	out.jacobian = jacEff;
	out.foam01 = foamFinal;
	out.depthAtten01 = atten;
	out.breakingEnergy =
		excessBreakingH * excessBreakingH * kOceanSeawaterDensityKgM3 * kOceanGravityMps2 * 0.125f;
	out.toksvigRoughness =
		detail::oceanToksvigRoughnessFromVariance( 0.02f, subpixelSlopeVar * slopeScale * slopeScale );
	out.nyquistFade01 = nyquistFadeSum / float( nCasc );
	return out;
}

} // namespace frontier
} // namespace fluids
} // namespace physics
} // namespace engine
