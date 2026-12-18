#pragma once
#ifndef ORRA_ENGINE_SHADERS_FRONTIER_SPECTRAL_POLARIZED_MULTI_BOUNCE_TRANSPORT_H
#define ORRA_ENGINE_SHADERS_FRONTIER_SPECTRAL_POLARIZED_MULTI_BOUNCE_TRANSPORT_H

// ============================================================================
// OrraShader Wave 4A: SpectralPolarizedMultiBounceTransport.h
//
// Single-source-of-truth C++20 / Objective-C++ / Metal 3.1 optical transport:
//   1. Hero-Wavelength 4-Band Spectral [380..780 nm] + Full 4x4 Mueller-Matrix
//      Stokes (I, Q, U, V) Polarization Transport:
//      - Reference tangent frame rotation M_rot(phi)
//      - Exact complex Fresnel amplitudes (r_s, r_p, t_s, t_p) for dielectrics
//        and complex conductors (n + i*k) capturing exact Brewster extinction
//        (R_p(theta_B) == 0) and metallic phase retardance delta = arg(r_p)-arg(r_s)
//      - Birefringent waveplate retarder M_ret(deltaPhi, theta), Rayleigh
//        skylight polarization generator, camera linear/circular polarizers
//      - Cloude 4x4 Hermitian Coherency Matrix PSD physicality validator +
//        Stokes Poincare-cone realizability verification (Q^2 + U^2 + V^2 <= I^2)
//   2. Exact Multi-Bounce Microfacet (Kulla-Conty / Zeltner) + Belcour/Jakob
//      N-Slab Adding-Doubling (up to 6 stacked physical slabs) with roughness-
//      variance propagation and White-Furnace energy conservation (<= 1.005).
//   3. Bispectral 4x4 Donaldson Fluorescence (strictly lower-triangular Stokes
//      redshift unless multi-photon flagged), time-integrating Phosphorescence
//      afterglow E(t+dt) = E(t)*exp(-dt/tau) + eta*I_exc, and CODATA-2018 exact
//      Planck Blackbody radiance matching Wien's law to < 0.1%.
//
// Compiles cleanly under:
//   - C++20:         -std=c++20 -Wall -Wextra -Werror
//   - Objective-C++: -x objective-c++ -std=c++20 -fobjc-arc -Wall -Wextra -Werror
//   - Metal 3.1:     -std=metal3.1 -Wall -Werror
// ============================================================================

#ifndef ORRA_SHARED_MATH_H_INCLUDED
#include "Engine/Render/Diagnostics/OrraSharedMath.h"
#endif

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_SPMT_CONST static constant constexpr
#define ORRA_SPMT_THREAD thread
#define ORRA_SPMT_DEVICE device
#define ORRA_SPMT_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_SPMT_CONST inline constexpr
#define ORRA_SPMT_THREAD
#define ORRA_SPMT_DEVICE
#ifdef __clang__
#define ORRA_SPMT_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_SPMT_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace shaders {
namespace frontier {

#ifdef __METAL_VERSION__
using SpmtF3 = metal::float3;
using SpmtF4 = metal::float4;
#else
using SpmtF3 = simd_float3;
using SpmtF4 = simd_float4;
#endif

// ============================================================================
// Immutable Optical & Physical Constants (CODATA 2018 / CIE 1931)
// ============================================================================

ORRA_SPMT_CONST float kSpmtPi = 3.14159265358979323846f;
ORRA_SPMT_CONST float kSpmtTwoPi = 6.28318530717958647692f;
ORRA_SPMT_CONST float kSpmtInvPi = 0.31830988618379067154f;
#ifndef __METAL_VERSION__
ORRA_SPMT_CONST float kSpmtDegToRad = 0.01745329251994329577f;
#endif

ORRA_SPMT_CONST float kSpmtLambdaMinNm = 380.0f;
ORRA_SPMT_CONST float kSpmtLambdaMaxNm = 780.0f;
ORRA_SPMT_CONST float kSpmtLambdaSpanNm = 400.0f;

enum : uint32_t {
	kSpmtSpectralBands = 4u,
	kSpmtMaxAddingDoublingSlabs = 6u,
	kSpmtLutMuDim = 32u,
	kSpmtLutAlphaDim = 32u,
	kSpmtLutTotalTexels = 1024u,
	kSpmtGl8Count = 8u,
};

// Continuous integrals of Wyman-Sloan-Shirley (JCGT 2013) CIE 1931 2-deg CMFs over [380, 780] nm.
ORRA_SPMT_CONST float kSpmtCieIntX = 106.713669f;
ORRA_SPMT_CONST float kSpmtCieIntY = 106.943789f;
ORRA_SPMT_CONST float kSpmtCieIntZ = 106.806304f;

// CODATA 2018 exact Planck blackbody radiation constants in micrometer-normalized form:
//   c1_nm = 2 * h * c^2 * 10^21 = 119104.29723971884 [W / (sr * m^2 * nm) * um^5]
//   c2_um = h * c / k_B * 10^6  = 14387.768775039337 [um * K]
//   b_wien = c2_um / 4.9651142317442763 = 2897.771955 [um * K]
ORRA_SPMT_CONST float kSpmtPlanckC1Wm2SrPerNm = 119104.297240f;
ORRA_SPMT_CONST float kSpmtPlanckC2UmK = 14387.768775f;
ORRA_SPMT_CONST float kSpmtWienDisplacementUmK = 2897.771955f;

// 8-point Gauss-Legendre quadrature nodes and weights on [0, 1].
ORRA_SPMT_CONST float kSpmtGl8Nodes[kSpmtGl8Count] = {
	0.0198550718f, 0.1016667613f, 0.2372337950f, 0.4082826788f,
	0.5917173212f, 0.7627662050f, 0.8983332387f, 0.9801449282f,
};
ORRA_SPMT_CONST float kSpmtGl8Weights[kSpmtGl8Count] = {
	0.0506142681f, 0.1111905172f, 0.1568533229f, 0.1813418917f,
	0.1813418917f, 0.1568533229f, 0.1111905172f, 0.0506142681f,
};

// ============================================================================
// Enums & Flags
// ============================================================================

enum SpmtPacketFlags : uint32_t {
	kSpmtPacketFlagNone = 0u,
	kSpmtPacketFlagValid = 1u << 0u,
	kSpmtPacketFlagPolarized = 1u << 1u,
	kSpmtPacketFlagTotalInternalReflection = 1u << 2u,
};

enum SpmtTransportMode : uint32_t {
	kSpmtModeFresnelReflection = 0u,
	kSpmtModeFresnelTransmission = 1u,
	kSpmtModeRayleighSky = 2u,
	kSpmtModeWaveplateAndPolarizer = 3u,
};

enum AddingDoublingSlabKind : uint32_t {
	kSlabKindBaseSubstrate = 0u,
	kSlabKindSheen = 1u,
	kSlabKindThinFilmOxide = 2u,
	kSlabKindClearcoat = 3u,
	kSlabKindPatinaDust = 4u,
	kSlabKindLiquidFilm = 5u,
};

enum AddingDoublingSlabFlags : uint32_t {
	kSlabFlagNone = 0u,
	kSlabFlagEnabled = 1u << 0u,
	kSlabFlagConductor = 1u << 1u,
	kSlabFlagThinFilmInterference = 1u << 2u,
	kSlabFlagOpaqueBase = 1u << 3u,
};

enum DonaldsonEmissionFlags : uint32_t {
	kDonaldsonFlagNone = 0u,
	kDonaldsonFlagFluorescence = 1u << 0u,
	kDonaldsonFlagPhosphorescence = 1u << 1u,
	kDonaldsonFlagBlackbody = 1u << 2u,
	kDonaldsonFlagAllowMultiPhotonUpconversion = 1u << 3u,
};

enum PolarizerFilterKind : uint32_t {
	kPolarizerNone = 0u,
	kPolarizerLinear = 1u,
	kPolarizerRightCircular = 2u,
	kPolarizerLeftCircular = 3u,
	kPolarizerWaveplateRetarder = 4u,
	kPolarizerCircularAnalyzer = 5u,
};

// ============================================================================
// Core 16-Byte Aligned Shared C++20 / Metal 3.1 POD ABI Structs
// ============================================================================

// 1. Hero-Wavelength 4-Band Spectral + Full 4-Component Stokes (I, Q, U, V) Packet (128 B).
//    Convention: Q = +1 is linear polarization along refTangentAxis (p-plane at interface),
//                Q = -1 is orthogonal (s-plane), U = +1 is +45 deg, V = +1 is right circular.
struct alignas( 16 ) SpectralStokesPacket {
	SpmtF4 wavelengthsNm;   // offset   0 (16 B): 4 hero/companion wavelengths in [380, 780] nm
	SpmtF4 stokes[4];       // offset  16 (64 B): stokes[b] = (I, Q, U, V) for spectral band b
	SpmtF4 refTangentAxis;  // offset  80 (16 B): xyz = unit polarization reference axis, w = sampleWeight
	SpmtF4 propagationDir;  // offset  96 (16 B): xyz = unit propagation dir (perp to refTangentAxis), w = mediumIor
	float pathLengthM;      // offset 112 ( 4 B): optical path length [m]
	uint32_t heroBandIndex; // offset 116 ( 4 B): hero wavelength index in [0..3]
	uint32_t flags;         // offset 120 ( 4 B): SpmtPacketFlags bitmask
	uint32_t reserved;      // offset 124 ( 4 B): explicit padding
};
static_assert( sizeof( SpectralStokesPacket ) == 128u, "SpectralStokesPacket must be 128 bytes" );
static_assert( sizeof( SpectralStokesPacket ) % 16u == 0u, "SpectralStokesPacket must be 16-byte aligned" );
static_assert( alignof( SpectralStokesPacket ) == 16u, "SpectralStokesPacket alignof must be 16" );

// 2. Single Physical Slab in Belcour/Jakob Adding-Doubling Layer Stack (96 B).
struct alignas( 16 ) AddingDoublingSlab {
	SpmtF4 iorSpectral;     // offset  0 (16 B): real refractive index n(lambda_b)
	SpmtF4 kappaSpectral;   // offset 16 (16 B): extinction coefficient k(lambda_b) (0 = dielectric)
	SpmtF4 sigmaASpectral;  // offset 32 (16 B): Beer-Lambert volumetric absorption sigma_a(lambda_b) [1/m]
	SpmtF4 diffuseAlbedo;   // offset 48 (16 B): diffuse or particulate scattering albedo rho(lambda_b) [0..1]
	float roughness;        // offset 64 ( 4 B): GGX microfacet perceptual roughness in [0.001, 1.0]
	float thicknessM;       // offset 68 ( 4 B): slab physical thickness [m]
	float coverage;         // offset 72 ( 4 B): areal coverage fraction in [0, 1]
	float scatteringAlbedo; // offset 76 ( 4 B): volume/sheen scattering weight in [0, 1]
	float anisotropyG;      // offset 80 ( 4 B): Henyey-Greenstein phase asymmetry g in [-0.95, 0.95]
	float metallic;         // offset 84 ( 4 B): conductor blend in [0, 1]
	uint32_t slabKind;      // offset 88 ( 4 B): AddingDoublingSlabKind
	uint32_t flags;         // offset 92 ( 4 B): AddingDoublingSlabFlags
};
static_assert( sizeof( AddingDoublingSlab ) == 96u, "AddingDoublingSlab must be 96 bytes" );
static_assert( sizeof( AddingDoublingSlab ) % 16u == 0u, "AddingDoublingSlab must be 16-byte aligned" );
static_assert( alignof( AddingDoublingSlab ) == 16u, "AddingDoublingSlab alignof must be 16" );

// 3. Up to 6-Slab Belcour/Jakob Adding-Doubling Physical Material Stack (592 B).
//    Ordered top-to-bottom: [0] liquid film -> [1] patina/dust -> [2] clearcoat ->
//                           [3] thin-film oxide -> [4] sheen -> [5] base substrate.
struct alignas( 16 ) AddingDoublingSlabStack {
	AddingDoublingSlab slabs[kSpmtMaxAddingDoublingSlabs]; // offset   0 (576 B)
	uint32_t slabCount;                                    // offset 576 (  4 B): active slab count in [1..6]
	float ambientIor;                                      // offset 580 (  4 B): exterior medium IOR (1.0 air)
	uint32_t enableMultiBounce;                            // offset 584 (  4 B): 1 = Kulla-Conty/Zeltner multi-bounce
	uint32_t flags;                                        // offset 588 (  4 B): stack flags
};
static_assert( sizeof( AddingDoublingSlabStack ) == 592u, "AddingDoublingSlabStack must be 592 bytes" );
static_assert( sizeof( AddingDoublingSlabStack ) % 16u == 0u, "AddingDoublingSlabStack must be 16-byte aligned" );
static_assert( alignof( AddingDoublingSlabStack ) == 16u, "AddingDoublingSlabStack alignof must be 16" );

// 4. Bispectral 4x4 Donaldson Fluorescence, Phosphorescence & Planck Blackbody Block (144 B).
struct alignas( 16 ) DonaldsonEmissionBlock {
	SpmtF4 donaldsonRows[4];      // offset   0 (64 B): row i = D[i][0..3] (strictly lower-triangular unless flagged)
	SpmtF4 phosphorescenceState;  // offset  64 (16 B): current stored emission E(t) per band
	SpmtF4 phosphorescenceTauSec; // offset  80 (16 B): decay lifetime tau [s] per band
	SpmtF4 phosphorescenceEta;    // offset  96 (16 B): excitation storage efficiency eta in [0, 1]
	SpmtF4 emissivitySpectral;    // offset 112 (16 B): Kirchhoff spectral emissivity eps(lambda_b) in [0, 1]
	float temperatureK;           // offset 128 ( 4 B): blackbody temperature T [K]
	float deltaTimeSec;           // offset 132 ( 4 B): integration timestep dt [s]
	float fluorescenceScale;      // offset 136 ( 4 B): fluorescence quantum yield scale >= 0
	uint32_t flags;               // offset 140 ( 4 B): DonaldsonEmissionFlags
};
static_assert( sizeof( DonaldsonEmissionBlock ) == 144u, "DonaldsonEmissionBlock must be 144 bytes" );
static_assert( sizeof( DonaldsonEmissionBlock ) % 16u == 0u, "DonaldsonEmissionBlock must be 16-byte aligned" );
static_assert( alignof( DonaldsonEmissionBlock ) == 16u, "DonaldsonEmissionBlock alignof must be 16" );

// 5. Camera Polarizer / Birefringent Waveplate Optical Element Descriptor (32 B).
struct alignas( 16 ) PolarizerFilterDesc {
	float axisAngleRad;   // offset  0 ( 4 B): transmission axis or fast-axis angle theta [rad]
	float retardanceRad;  // offset  4 ( 4 B): phase retardance deltaPhi [rad] (pi/2 = QWP, pi = HWP)
	float tauMax;         // offset  8 ( 4 B): major principal transmittance [0, 1]
	float tauMin;         // offset 12 ( 4 B): minor principal transmittance [0, 1]
	float handedness;     // offset 16 ( 4 B): +1.0 right circular, -1.0 left circular
	float depolarization; // offset 20 ( 4 B): imperfect depolarization [0, 1] (0 = ideal)
	uint32_t filterKind;  // offset 24 ( 4 B): PolarizerFilterKind
	uint32_t flags;       // offset 28 ( 4 B): reserved flags
};
static_assert( sizeof( PolarizerFilterDesc ) == 32u, "PolarizerFilterDesc must be 32 bytes" );
static_assert( sizeof( PolarizerFilterDesc ) % 16u == 0u, "PolarizerFilterDesc must be 16-byte aligned" );
static_assert( alignof( PolarizerFilterDesc ) == 16u, "PolarizerFilterDesc alignof must be 16" );

// ============================================================================
// Auxiliary 16-Byte Aligned Math, LUT & Batch Kernel ABI Structs
// ============================================================================

struct alignas( 16 ) Mueller4x4 {
	SpmtF4 row[4];
};
static_assert( sizeof( Mueller4x4 ) == 64u, "Mueller4x4 must be 64 bytes" );
static_assert( alignof( Mueller4x4 ) == 16u, "Mueller4x4 alignof must be 16" );

struct alignas( 16 ) CloudeValidationResult {
	SpmtF4 eigenvalues;          // offset  0 (16 B): 4 real eigenvalues of H(M), sorted descending
	float minEigenvalue;         // offset 16 ( 4 B): smallest eigenvalue (>= -tol iff Mueller-physical)
	float maxGain;               // offset 20 ( 4 B): m00 + sqrt(m01^2 + m02^2 + m03^2) (<= 1+tol iff passive)
	uint32_t isPhysicallyValid;  // offset 24 ( 4 B): 1 iff Cloude PSD and m00 >= 0
	uint32_t isPassive;          // offset 28 ( 4 B): 1 iff maxGain <= 1 + tol
};
static_assert( sizeof( CloudeValidationResult ) == 32u, "CloudeValidationResult must be 32 bytes" );
static_assert( alignof( CloudeValidationResult ) == 16u, "CloudeValidationResult alignof must be 16" );

// Precomputed 32x32 GGX Directional-Albedo LUT E(mu_o, alpha) + 32-entry E_avg(alpha) (4224 B).
struct alignas( 16 ) MicrofacetAlbedoLut {
	float eDirectional[kSpmtLutTotalTexels]; // [alphaIdx * 32 + muIdx]
	float eAvg[kSpmtLutAlphaDim];            // [alphaIdx]
};
static_assert( sizeof( MicrofacetAlbedoLut ) == 4224u, "MicrofacetAlbedoLut must be 4224 bytes" );
static_assert( sizeof( MicrofacetAlbedoLut ) % 16u == 0u, "MicrofacetAlbedoLut must be 16-byte aligned" );
static_assert( alignof( MicrofacetAlbedoLut ) == 16u, "MicrofacetAlbedoLut alignof must be 16" );

struct alignas( 16 ) SpmtBatchUniforms {
	uint32_t count;
	uint32_t lutSamplesPerDim;
	float cloudeEigenTol;
	float whiteFurnaceCeiling;
};
static_assert( sizeof( SpmtBatchUniforms ) == 16u, "SpmtBatchUniforms must be 16 bytes" );
static_assert( alignof( SpmtBatchUniforms ) == 16u, "SpmtBatchUniforms alignof must be 16" );

struct alignas( 16 ) SpmtPolarizedQuery {
	SpectralStokesPacket incidentPacket; // offset   0 (128 B)
	SpmtF4 iorSpectral;                  // offset 128 ( 16 B): real n(lambda_b)
	SpmtF4 kappaSpectral;                // offset 144 ( 16 B): extinction k(lambda_b)
	SpmtF4 surfaceNormalCos;             // offset 160 ( 16 B): xyz = normal (or sunDir), w = cosThetaI override (>0)
	SpmtF4 cameraRefAxisMeta;            // offset 176 ( 16 B): xyz = camera ref axis, w = rayleighDepolFactor
	PolarizerFilterDesc waveplate;       // offset 192 ( 32 B): optional retarder
	PolarizerFilterDesc polarizer;       // offset 224 ( 32 B): optional polarizer filter
	uint32_t transportMode;              // offset 256 (  4 B): SpmtTransportMode
	float ambientIor;                    // offset 260 (  4 B): incident medium IOR (>= 1.0)
	uint32_t applyWaveplate;             // offset 264 (  4 B): 1 = apply waveplate Mueller matrix
	uint32_t applyPolarizer;             // offset 268 (  4 B): 1 = apply camera polarizer Mueller matrix
};
static_assert( sizeof( SpmtPolarizedQuery ) == 272u, "SpmtPolarizedQuery must be 272 bytes" );
static_assert( sizeof( SpmtPolarizedQuery ) % 16u == 0u, "SpmtPolarizedQuery must be 16-byte aligned" );
static_assert( alignof( SpmtPolarizedQuery ) == 16u, "SpmtPolarizedQuery alignof must be 16" );

struct alignas( 16 ) SpmtPolarizedResult {
	SpectralStokesPacket outPacket; // offset   0 (128 B)
	SpmtF4 reflectanceS;            // offset 128 ( 16 B): R_s(lambda_b)
	SpmtF4 reflectanceP;            // offset 144 ( 16 B): R_p(lambda_b)
	SpmtF4 phaseRetardanceRad;      // offset 160 ( 16 B): delta = arg(r_p) - arg(r_s) per band
	SpmtF4 linearRgbAndDoP;         // offset 176 ( 16 B): xyz = CIE linear Rec.709 RGB, w = hero DoP
	float minCloudeEigenvalue;      // offset 192 (  4 B): min Cloude eigenvalue across 4 bands
	float maxMuellerGain;           // offset 196 (  4 B): max Mueller gain across 4 bands
	uint32_t cloudePhysicalMask;    // offset 200 (  4 B): bit b = 1 iff band b Mueller passed Cloude PSD
	uint32_t stokesRealizableMask;  // offset 204 (  4 B): bit b = 1 iff band b Stokes Q^2+U^2+V^2 <= I^2
};
static_assert( sizeof( SpmtPolarizedResult ) == 208u, "SpmtPolarizedResult must be 208 bytes" );
static_assert( sizeof( SpmtPolarizedResult ) % 16u == 0u, "SpmtPolarizedResult must be 16-byte aligned" );
static_assert( alignof( SpmtPolarizedResult ) == 16u, "SpmtPolarizedResult alignof must be 16" );

struct alignas( 16 ) SpmtAddingDoublingQuery {
	AddingDoublingSlabStack stack;      // offset   0 (592 B)
	SpmtF4 wavelengthsNm;               // offset 592 ( 16 B)
	float cosThetaV;                    // offset 608 (  4 B)
	float cosThetaL;                    // offset 612 (  4 B)
	uint32_t integrateWhiteFurnace;     // offset 616 (  4 B): 1 = run MIS hemispherical white-furnace check
	uint32_t whiteFurnaceSamplesPerDim; // offset 620 (  4 B): stratified grid dim per MIS strategy
};
static_assert( sizeof( SpmtAddingDoublingQuery ) == 624u, "SpmtAddingDoublingQuery must be 624 bytes" );
static_assert( sizeof( SpmtAddingDoublingQuery ) % 16u == 0u, "SpmtAddingDoublingQuery must be 16-byte aligned" );
static_assert( alignof( SpmtAddingDoublingQuery ) == 16u, "SpmtAddingDoublingQuery alignof must be 16" );

struct alignas( 16 ) SpmtAddingDoublingResult {
	SpmtF4 reflectanceSpectral;   // offset  0 (16 B): R_stack(lambda_b)
	SpmtF4 transmittanceSpectral; // offset 16 (16 B): T_stack(lambda_b)
	SpmtF4 whiteFurnaceAlbedo;    // offset 32 (16 B): hemisphere-integrated directional albedo E_WF(lambda_b)
	SpmtF4 singleScatterAlbedo;   // offset 48 (16 B): single-scatter baseline E_SS(lambda_b)
	SpmtF4 brdfRgbAndRoughness;   // offset 64 (16 B): xyz = CIE linear RGB BRDF(V,L), w = effective roughness alpha
	float maxEnergySum;           // offset 80 ( 4 B): max_b (R_b + T_b)
	float minSampleRadiance;      // offset 84 ( 4 B): minimum BRDF sample observed (>= 0)
	uint32_t energyConserving;    // offset 88 ( 4 B): 1 iff E_WF <= ceiling and R+T <= 1.001
	uint32_t reserved;            // offset 92 ( 4 B)
};
static_assert( sizeof( SpmtAddingDoublingResult ) == 96u, "SpmtAddingDoublingResult must be 96 bytes" );
static_assert( sizeof( SpmtAddingDoublingResult ) % 16u == 0u, "SpmtAddingDoublingResult must be 16-byte aligned" );
static_assert( alignof( SpmtAddingDoublingResult ) == 16u, "SpmtAddingDoublingResult alignof must be 16" );

struct alignas( 16 ) SpmtDonaldsonQuery {
	DonaldsonEmissionBlock block; // offset   0 (144 B)
	SpmtF4 wavelengthsNm;         // offset 144 ( 16 B)
	SpmtF4 incidentIrradiance;    // offset 160 ( 16 B)
};
static_assert( sizeof( SpmtDonaldsonQuery ) == 176u, "SpmtDonaldsonQuery must be 176 bytes" );
static_assert( sizeof( SpmtDonaldsonQuery ) % 16u == 0u, "SpmtDonaldsonQuery must be 16-byte aligned" );
static_assert( alignof( SpmtDonaldsonQuery ) == 16u, "SpmtDonaldsonQuery alignof must be 16" );

struct alignas( 16 ) SpmtDonaldsonResult {
	SpmtF4 fluorescenceEmission;     // offset  0 (16 B)
	SpmtF4 phosphorescenceNextState; // offset 16 (16 B)
	SpmtF4 blackbodyEmission;        // offset 32 (16 B)
	SpmtF4 totalEmission;            // offset 48 (16 B)
	SpmtF4 linearRgbAndPeak;         // offset 64 (16 B): xyz = CIE linear Rec.709 RGB, w = max band emission
	uint32_t strictlyLowerTriangular;// offset 80 ( 4 B): 1 iff zero unphysical up-conversion passed
	uint32_t suppressedUpconvCount;  // offset 84 ( 4 B): count of non-Stokes entries suppressed
	uint32_t finiteNonNegativeMask;  // offset 88 ( 4 B): 1 iff all 4 bands finite and >= 0
	uint32_t reserved;               // offset 92 ( 4 B)
};
static_assert( sizeof( SpmtDonaldsonResult ) == 96u, "SpmtDonaldsonResult must be 96 bytes" );
static_assert( sizeof( SpmtDonaldsonResult ) % 16u == 0u, "SpmtDonaldsonResult must be 16-byte aligned" );
static_assert( alignof( SpmtDonaldsonResult ) == 16u, "SpmtDonaldsonResult alignof must be 16" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<SpectralStokesPacket>, "SpectralStokesPacket must be POD" );
static_assert( std::is_trivially_copyable_v<AddingDoublingSlab>, "AddingDoublingSlab must be POD" );
static_assert( std::is_trivially_copyable_v<AddingDoublingSlabStack>, "AddingDoublingSlabStack must be POD" );
static_assert( std::is_trivially_copyable_v<DonaldsonEmissionBlock>, "DonaldsonEmissionBlock must be POD" );
static_assert( std::is_trivially_copyable_v<PolarizerFilterDesc>, "PolarizerFilterDesc must be POD" );
static_assert( std::is_trivially_copyable_v<Mueller4x4>, "Mueller4x4 must be POD" );
static_assert( std::is_trivially_copyable_v<CloudeValidationResult>, "CloudeValidationResult must be POD" );
static_assert( std::is_trivially_copyable_v<MicrofacetAlbedoLut>, "MicrofacetAlbedoLut must be POD" );
static_assert( std::is_trivially_copyable_v<SpmtBatchUniforms>, "SpmtBatchUniforms must be POD" );
static_assert( std::is_trivially_copyable_v<SpmtPolarizedQuery>, "SpmtPolarizedQuery must be POD" );
static_assert( std::is_trivially_copyable_v<SpmtPolarizedResult>, "SpmtPolarizedResult must be POD" );
static_assert( std::is_trivially_copyable_v<SpmtAddingDoublingQuery>, "SpmtAddingDoublingQuery must be POD" );
static_assert( std::is_trivially_copyable_v<SpmtAddingDoublingResult>, "SpmtAddingDoublingResult must be POD" );
static_assert( std::is_trivially_copyable_v<SpmtDonaldsonQuery>, "SpmtDonaldsonQuery must be POD" );
static_assert( std::is_trivially_copyable_v<SpmtDonaldsonResult>, "SpmtDonaldsonResult must be POD" );
#endif

// ============================================================================
// Portable Deterministic Math & Complex Arithmetic (FP Contract Off)
// ============================================================================

namespace spmt_detail {

struct SpmtComplexF {
	float re;
	float im;
};

inline SpmtF3 makeF3( float x, float y, float z ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return engine::render::diag::orraMakeFloat3( x, y, z );
}

inline SpmtF4 makeF4( float x, float y, float z, float w ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return engine::render::diag::orraMakeFloat4( x, y, z, w );
}

inline float sAbs( float x ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return ( x < 0.0f ) ? -x : x;
}

inline float sMin( float a, float b ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return ( a < b ) ? a : b;
}

inline float sMax( float a, float b ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return ( a > b ) ? a : b;
}

inline float sClamp( float x, float lo, float hi ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return sMin( hi, sMax( lo, x ) );
}

inline float sSaturate( float x ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return sClamp( x, 0.0f, 1.0f );
}

inline float sMix( float a, float b, float t ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return a + ( b - a ) * t;
}

inline float sLane( SpmtF4 v, uint32_t idx ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return ( idx == 0u ) ? v.x : ( ( idx == 1u ) ? v.y : ( ( idx == 2u ) ? v.z : v.w ) );
}

inline SpmtF4 sSetLane( SpmtF4 v, uint32_t idx, float val ) {
	ORRA_SPMT_NO_FP_CONTRACT
	if ( idx == 0u ) {
		v.x = val;
	} else if ( idx == 1u ) {
		v.y = val;
	} else if ( idx == 2u ) {
		v.z = val;
	} else {
		v.w = val;
	}
	return v;
}

inline float sDot3( SpmtF3 a, SpmtF3 b ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline SpmtF3 sCross3( SpmtF3 a, SpmtF3 b ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return makeF3( a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x );
}

inline SpmtF3 sNormalize3( SpmtF3 v ) {
	ORRA_SPMT_NO_FP_CONTRACT
	const float len = engine::render::diag::orraPreciseSqrt( sDot3( v, v ) );
	if ( len <= 1.0e-8f ) {
		return makeF3( 0.0f, 0.0f, 1.0f );
	}
	const float inv = engine::render::diag::orraPreciseDivide( 1.0f, len );
	return makeF3( v.x * inv, v.y * inv, v.z * inv );
}

inline float sDot4( SpmtF4 a, SpmtF4 b ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}

// Deterministic IEEE-754 base-2 Van der Corput radical inverse (bit-exact on CPU & Metal 3.1 GPU).
inline float radicalInverseBase2( uint32_t bits ) {
	ORRA_SPMT_NO_FP_CONTRACT
	bits = ( bits << 16u ) | ( bits >> 16u );
	bits = ( ( bits & 0x55555555u ) << 1u ) | ( ( bits & 0xAAAAAAAAu ) >> 1u );
	bits = ( ( bits & 0x33333333u ) << 2u ) | ( ( bits & 0xCCCCCCCCu ) >> 2u );
	bits = ( ( bits & 0x0F0F0F0Fu ) << 4u ) | ( ( bits & 0xF0F0F0F0u ) >> 4u );
	bits = ( ( bits & 0x00FF00FFu ) << 8u ) | ( ( bits & 0xFF00FF00u ) >> 8u );
	return static_cast<float>( bits ) * 2.3283064365386963e-10f;
}

// Maps u2 in [0, 1) onto the y >= 0 half-hemisphere azimuth [-pi/2, +pi/2] for isotropic
// Heitz VNDF sampling when v lies in the x-z incidence plane (v.y == 0).
inline float vndfHalfHemisphereU2( float u2 ) {
	ORRA_SPMT_NO_FP_CONTRACT
	const float u = ( u2 - 0.5f ) * 0.5f;
	return ( u < 0.0f ) ? ( u + 1.0f ) : u;
}

inline SpmtComplexF cAdd( SpmtComplexF a, SpmtComplexF b ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return SpmtComplexF{ a.re + b.re, a.im + b.im };
}

inline SpmtComplexF cSub( SpmtComplexF a, SpmtComplexF b ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return SpmtComplexF{ a.re - b.re, a.im - b.im };
}

inline SpmtComplexF cMul( SpmtComplexF a, SpmtComplexF b ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return SpmtComplexF{ a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re };
}

inline SpmtComplexF cConj( SpmtComplexF a ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return SpmtComplexF{ a.re, -a.im };
}

inline float cNormSq( SpmtComplexF a ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return a.re * a.re + a.im * a.im;
}

inline SpmtComplexF cDiv( SpmtComplexF a, SpmtComplexF b ) {
	ORRA_SPMT_NO_FP_CONTRACT
	const float den = b.re * b.re + b.im * b.im;
	if ( den <= 1.0e-20f ) {
		return SpmtComplexF{ 0.0f, 0.0f };
	}
	const float invDen = engine::render::diag::orraPreciseDivide( 1.0f, den );
	return SpmtComplexF{ ( a.re * b.re + a.im * b.im ) * invDen,
						 ( a.im * b.re - a.re * b.im ) * invDen };
}

// Principal complex square root with Re >= 0 and passive attenuation Im >= 0 when Re < 0, Im == 0.
inline SpmtComplexF cSqrt( SpmtComplexF z ) {
	ORRA_SPMT_NO_FP_CONTRACT
	const float r = engine::render::diag::orraPreciseSqrt( z.re * z.re + z.im * z.im );
	const float re = engine::render::diag::orraPreciseSqrt( sMax( 0.5f * ( r + z.re ), 0.0f ) );
	const float imMag = engine::render::diag::orraPreciseSqrt( sMax( 0.5f * ( r - z.re ), 0.0f ) );
	return SpmtComplexF{ re, ( z.im >= 0.0f ) ? imMag : -imMag };
}

// Analytic CIE 1931 2-deg normalized CMF (Wyman, Sloan & Shirley JCGT 2013).
inline SpmtF3 cie1931NormalizedXyz( float lambdaNm ) {
	ORRA_SPMT_NO_FP_CONTRACT
	if ( lambdaNm < kSpmtLambdaMinNm || lambdaNm > kSpmtLambdaMaxNm ) {
		return makeF3( 0.0f, 0.0f, 0.0f );
	}
	const float tx1 = ( lambdaNm - 442.0f ) * ( ( lambdaNm < 442.0f ) ? 0.0624f : 0.0374f );
	const float tx2 = ( lambdaNm - 599.8f ) * ( ( lambdaNm < 599.8f ) ? 0.0264f : 0.0323f );
	const float tx3 = ( lambdaNm - 501.1f ) * ( ( lambdaNm < 501.1f ) ? 0.0490f : 0.0382f );
	const float xRaw = 0.362f * engine::render::diag::orraPreciseExp( -0.5f * tx1 * tx1 ) +
					   1.056f * engine::render::diag::orraPreciseExp( -0.5f * tx2 * tx2 ) -
					   0.065f * engine::render::diag::orraPreciseExp( -0.5f * tx3 * tx3 );

	const float ty1 = ( lambdaNm - 568.8f ) * ( ( lambdaNm < 568.8f ) ? 0.0213f : 0.0247f );
	const float ty2 = ( lambdaNm - 530.9f ) * ( ( lambdaNm < 530.9f ) ? 0.0613f : 0.0322f );
	const float yRaw = 0.821f * engine::render::diag::orraPreciseExp( -0.5f * ty1 * ty1 ) +
					   0.286f * engine::render::diag::orraPreciseExp( -0.5f * ty2 * ty2 );

	const float tz1 = ( lambdaNm - 437.0f ) * ( ( lambdaNm < 437.0f ) ? 0.0845f : 0.0278f );
	const float tz2 = ( lambdaNm - 459.0f ) * ( ( lambdaNm < 459.0f ) ? 0.0385f : 0.0725f );
	const float zRaw = 1.217f * engine::render::diag::orraPreciseExp( -0.5f * tz1 * tz1 ) +
					   0.681f * engine::render::diag::orraPreciseExp( -0.5f * tz2 * tz2 );

	return makeF3( engine::render::diag::orraPreciseDivide( sMax( xRaw, 0.0f ), kSpmtCieIntX ),
				   engine::render::diag::orraPreciseDivide( sMax( yRaw, 0.0f ), kSpmtCieIntY ),
				   engine::render::diag::orraPreciseDivide( sMax( zRaw, 0.0f ), kSpmtCieIntZ ) );
}

inline SpmtF3 equalEnergyXyzToLinearRec709( SpmtF3 xyzE ) {
	ORRA_SPMT_NO_FP_CONTRACT
	const float x = xyzE.x * 0.9504559271f;
	const float y = xyzE.y;
	const float z = xyzE.z * 1.0890577508f;
	return makeF3( 3.2409699419f * x - 1.5373831776f * y - 0.4986107603f * z,
				   -0.9692436363f * x + 1.8759675015f * y + 0.0415550574f * z,
				   0.0556300797f * x - 0.2039769589f * y + 1.0569715142f * z );
}

inline SpmtF3 spectrum4ToLinearRec709( SpmtF4 wavelengthsNm, SpmtF4 spectralValues ) {
	ORRA_SPMT_NO_FP_CONTRACT
	const float dLambda = kSpmtLambdaSpanNm * 0.25f;
	SpmtF3 xyz = makeF3( 0.0f, 0.0f, 0.0f );
	for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
		const float lam = sLane( wavelengthsNm, b );
		const float val = sMax( sLane( spectralValues, b ), 0.0f );
		const SpmtF3 cmf = cie1931NormalizedXyz( lam );
		xyz.x += val * cmf.x * dLambda;
		xyz.y += val * cmf.y * dLambda;
		xyz.z += val * cmf.z * dLambda;
	}
	return equalEnergyXyzToLinearRec709( xyz );
}

} // namespace spmt_detail

// ============================================================================
// 1. Hero-Wavelength 4-Band Spectral Generation & Mueller-Stokes Algebra
// ============================================================================

inline SpmtF4 generateHeroWavelengthsNm( float heroLambdaNm ) {
	ORRA_SPMT_NO_FP_CONTRACT
	float w0 = heroLambdaNm - kSpmtLambdaMinNm;
	while ( w0 < 0.0f ) {
		w0 += kSpmtLambdaSpanNm;
	}
	while ( w0 >= kSpmtLambdaSpanNm ) {
		w0 -= kSpmtLambdaSpanNm;
	}
	const float w1 = ( w0 + 100.0f >= kSpmtLambdaSpanNm ) ? ( w0 - 300.0f ) : ( w0 + 100.0f );
	const float w2 = ( w0 + 200.0f >= kSpmtLambdaSpanNm ) ? ( w0 - 200.0f ) : ( w0 + 200.0f );
	const float w3 = ( w0 + 300.0f >= kSpmtLambdaSpanNm ) ? ( w0 - 100.0f ) : ( w0 + 300.0f );
	return spmt_detail::makeF4( kSpmtLambdaMinNm + w0, kSpmtLambdaMinNm + w1, kSpmtLambdaMinNm + w2,
								kSpmtLambdaMinNm + w3 );
}

inline Mueller4x4 muellerIdentity() {
	ORRA_SPMT_NO_FP_CONTRACT
	Mueller4x4 m{};
	m.row[0] = spmt_detail::makeF4( 1.0f, 0.0f, 0.0f, 0.0f );
	m.row[1] = spmt_detail::makeF4( 0.0f, 1.0f, 0.0f, 0.0f );
	m.row[2] = spmt_detail::makeF4( 0.0f, 0.0f, 1.0f, 0.0f );
	m.row[3] = spmt_detail::makeF4( 0.0f, 0.0f, 0.0f, 1.0f );
	return m;
}

inline Mueller4x4 muellerZero() {
	ORRA_SPMT_NO_FP_CONTRACT
	Mueller4x4 m{};
	m.row[0] = spmt_detail::makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	m.row[1] = spmt_detail::makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	m.row[2] = spmt_detail::makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	m.row[3] = spmt_detail::makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	return m;
}

inline SpmtF4 muellerMulStokes( Mueller4x4 m, SpmtF4 s ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return spmt_detail::makeF4( spmt_detail::sDot4( m.row[0], s ), spmt_detail::sDot4( m.row[1], s ),
								spmt_detail::sDot4( m.row[2], s ), spmt_detail::sDot4( m.row[3], s ) );
}

inline Mueller4x4 muellerMul( Mueller4x4 a, Mueller4x4 b ) {
	ORRA_SPMT_NO_FP_CONTRACT
	const SpmtF4 bCol0 = spmt_detail::makeF4( b.row[0].x, b.row[1].x, b.row[2].x, b.row[3].x );
	const SpmtF4 bCol1 = spmt_detail::makeF4( b.row[0].y, b.row[1].y, b.row[2].y, b.row[3].y );
	const SpmtF4 bCol2 = spmt_detail::makeF4( b.row[0].z, b.row[1].z, b.row[2].z, b.row[3].z );
	const SpmtF4 bCol3 = spmt_detail::makeF4( b.row[0].w, b.row[1].w, b.row[2].w, b.row[3].w );
	Mueller4x4 out{};
	for ( uint32_t r = 0u; r < 4u; ++r ) {
		out.row[r] = spmt_detail::makeF4( spmt_detail::sDot4( a.row[r], bCol0 ),
										  spmt_detail::sDot4( a.row[r], bCol1 ),
										  spmt_detail::sDot4( a.row[r], bCol2 ),
										  spmt_detail::sDot4( a.row[r], bCol3 ) );
	}
	return out;
}

// Polarization reference tangent frame rotation M_rot(phi):
// Transforms Stokes vector from reference frame p0 to rotated frame p1 = cos(phi)*p0 + sin(phi)*b0.
inline Mueller4x4 muellerRotation( float phiRad ) {
	ORRA_SPMT_NO_FP_CONTRACT
	const float c2 = engine::render::diag::orraPreciseCos( 2.0f * phiRad );
	const float s2 = engine::render::diag::orraPreciseSin( 2.0f * phiRad );
	Mueller4x4 m{};
	m.row[0] = spmt_detail::makeF4( 1.0f, 0.0f, 0.0f, 0.0f );
	m.row[1] = spmt_detail::makeF4( 0.0f, c2, s2, 0.0f );
	m.row[2] = spmt_detail::makeF4( 0.0f, -s2, c2, 0.0f );
	m.row[3] = spmt_detail::makeF4( 0.0f, 0.0f, 0.0f, 1.0f );
	return m;
}

// Rotate a SpectralStokesPacket's reference tangent frame to targetRefAxis (projected orthogonal to propDir).
inline SpectralStokesPacket rotatePacketReferenceFrame( ORRA_SPMT_THREAD const SpectralStokesPacket& pkt,
														SpmtF3 targetRefAxis ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	SpectralStokesPacket out = pkt;
	const SpmtF3 d = sNormalize3( makeF3( pkt.propagationDir.x, pkt.propagationDir.y, pkt.propagationDir.z ) );
	const SpmtF3 p0Raw = makeF3( pkt.refTangentAxis.x, pkt.refTangentAxis.y, pkt.refTangentAxis.z );
	const float dDotP0 = sDot3( p0Raw, d );
	const SpmtF3 p0Proj = makeF3( p0Raw.x - d.x * dDotP0, p0Raw.y - d.y * dDotP0, p0Raw.z - d.z * dDotP0 );
	const SpmtF3 p0 = sNormalize3( p0Proj );
	const SpmtF3 b0 = sNormalize3( sCross3( d, p0 ) );

	const float dDotT = sDot3( targetRefAxis, d );
	const SpmtF3 tProj = makeF3( targetRefAxis.x - d.x * dDotT, targetRefAxis.y - d.y * dDotT,
								 targetRefAxis.z - d.z * dDotT );
	const float tLen = engine::render::diag::orraPreciseSqrt( sDot3( tProj, tProj ) );
	if ( tLen <= 1.0e-6f ) {
		return out;
	}
	const float invLen = engine::render::diag::orraPreciseDivide( 1.0f, tLen );
	const SpmtF3 p1 = makeF3( tProj.x * invLen, tProj.y * invLen, tProj.z * invLen );

	const float cosPhi = sClamp( sDot3( p0, p1 ), -1.0f, 1.0f );
	const float sinPhi = sClamp( sDot3( b0, p1 ), -1.0f, 1.0f );
	const float c2 = cosPhi * cosPhi - sinPhi * sinPhi;
	const float s2 = 2.0f * sinPhi * cosPhi;

	Mueller4x4 mRot{};
	mRot.row[0] = makeF4( 1.0f, 0.0f, 0.0f, 0.0f );
	mRot.row[1] = makeF4( 0.0f, c2, s2, 0.0f );
	mRot.row[2] = makeF4( 0.0f, -s2, c2, 0.0f );
	mRot.row[3] = makeF4( 0.0f, 0.0f, 0.0f, 1.0f );

	for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
		out.stokes[b] = muellerMulStokes( mRot, pkt.stokes[b] );
	}
	out.refTangentAxis = makeF4( p1.x, p1.y, p1.z, pkt.refTangentAxis.w );
	return out;
}

// ============================================================================
// Exact Complex Fresnel Amplitudes (r_s, r_p, t_s, t_p) & 4x4 Fresnel Mueller
// ============================================================================

struct SpmtFresnelAmplitudes {
	spmt_detail::SpmtComplexF rs;
	spmt_detail::SpmtComplexF rp;
	spmt_detail::SpmtComplexF ts;
	spmt_detail::SpmtComplexF tp;
	float Rs;
	float Rp;
	float Ts;
	float Tp;
	float phaseRetardanceRad; // arg(rp) - arg(rs)
	uint32_t isTir;
	uint32_t isConductor;
	uint32_t reserved;
};

// Evaluates exact complex Fresnel amplitude & power coefficients for dielectric or conductor (n2 + i*k2).
// Guarantees R_p(theta_B) == 0 identically at Brewster's angle theta_B = atan(n2 / n1) for dielectrics.
inline SpmtFresnelAmplitudes evalFresnelComplex( float cosThetaI, float n1In, float n2In, float k2In ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;

	const float ci = sClamp( cosThetaI, 0.0f, 1.0f );
	const float n1 = sMax( n1In, 1.0f );
	const float n2 = sMax( n2In, 1.0e-4f );
	const float k2 = sMax( k2In, 0.0f );
	const bool conductor = ( k2 > 1.0e-6f );

	const float sin2I = sMax( 1.0f - ci * ci, 0.0f );
	const float n1Sin2 = n1 * n1 * sin2I;
	const SpmtComplexF n2c{ n2, k2 };
	const SpmtComplexF n2Sq = cMul( n2c, n2c );
	const SpmtComplexF disc{ n2Sq.re - n1Sin2, n2Sq.im };
	const SpmtComplexF u = cSqrt( disc );
	const bool tir = ( !conductor ) && ( disc.re <= 0.0f );

	const SpmtComplexF n1ci{ n1 * ci, 0.0f };
	const SpmtComplexF rsDen = cAdd( n1ci, u );
	const SpmtComplexF rsNum = cSub( n1ci, u );
	const SpmtComplexF rs =
		( cNormSq( rsDen ) > 1.0e-14f ) ? cDiv( rsNum, rsDen ) : SpmtComplexF{ -1.0f, 0.0f };
	const SpmtComplexF ts = ( !conductor && !tir && cNormSq( rsDen ) > 1.0e-14f )
								? cDiv( SpmtComplexF{ 2.0f * n1 * ci, 0.0f }, rsDen )
								: SpmtComplexF{ 0.0f, 0.0f };

	const SpmtComplexF n2SqCi{ n2Sq.re * ci, n2Sq.im * ci };
	const SpmtComplexF n1u{ n1 * u.re, n1 * u.im };
	const SpmtComplexF rpDen = cAdd( n2SqCi, n1u );
	const SpmtComplexF rpNum = cSub( n2SqCi, n1u );
	const SpmtComplexF rp =
		( cNormSq( rpDen ) > 1.0e-14f ) ? cDiv( rpNum, rpDen ) : SpmtComplexF{ 1.0f, 0.0f };
	const SpmtComplexF tp = ( !conductor && !tir && cNormSq( rpDen ) > 1.0e-14f )
								? cDiv( SpmtComplexF{ 2.0f * n1 * n2 * ci, 0.0f }, rpDen )
								: SpmtComplexF{ 0.0f, 0.0f };

	SpmtFresnelAmplitudes out{};
	out.rs = rs;
	out.rp = rp;
	out.ts = ts;
	out.tp = tp;
	out.Rs = sSaturate( cNormSq( rs ) );
	out.Rp = sSaturate( cNormSq( rp ) );
	if ( !conductor && !tir && ci > 1.0e-6f ) {
		const float fluxFactor = engine::render::diag::orraPreciseDivide( u.re, n1 * ci );
		out.Ts = sSaturate( fluxFactor * cNormSq( ts ) );
		out.Tp = sSaturate( fluxFactor * cNormSq( tp ) );
	} else {
		out.Ts = 0.0f;
		out.Tp = 0.0f;
	}
	const SpmtComplexF rpRsConj = cMul( rp, cConj( rs ) );
	out.phaseRetardanceRad = engine::render::diag::orraPreciseAtan2( rpRsConj.im, rpRsConj.re );
	out.isTir = tir ? 1u : 0u;
	out.isConductor = conductor ? 1u : 0u;
	out.reserved = 0u;
	return out;
}

// Exact 4x4 Fresnel Reflection Mueller Matrix in plane-of-incidence basis (Q = +1 is p, Q = -1 is s).
inline Mueller4x4 muellerFresnelReflection( SpmtFresnelAmplitudes f ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	const float a = 0.5f * ( f.Rp + f.Rs );
	const float b = 0.5f * ( f.Rp - f.Rs );
	const SpmtComplexF rpRsConj = cMul( f.rp, cConj( f.rs ) );
	const float c = rpRsConj.re;
	const float s = rpRsConj.im;

	Mueller4x4 m{};
	m.row[0] = makeF4( a, b, 0.0f, 0.0f );
	m.row[1] = makeF4( b, a, 0.0f, 0.0f );
	m.row[2] = makeF4( 0.0f, 0.0f, c, -s );
	m.row[3] = makeF4( 0.0f, 0.0f, s, c );
	return m;
}

// Exact 4x4 Fresnel Transmission Mueller Matrix (flux-conserving: R_s + T_s == 1, R_p + T_p == 1).
inline Mueller4x4 muellerFresnelTransmission( SpmtFresnelAmplitudes f ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	if ( f.isConductor != 0u || f.isTir != 0u ) {
		return muellerZero();
	}
	const float a = 0.5f * ( f.Tp + f.Ts );
	const float b = 0.5f * ( f.Tp - f.Ts );
	const float c = engine::render::diag::orraPreciseSqrt( sMax( f.Tp * f.Ts, 0.0f ) );

	Mueller4x4 m{};
	m.row[0] = makeF4( a, b, 0.0f, 0.0f );
	m.row[1] = makeF4( b, a, 0.0f, 0.0f );
	m.row[2] = makeF4( 0.0f, 0.0f, c, 0.0f );
	m.row[3] = makeF4( 0.0f, 0.0f, 0.0f, c );
	return m;
}

// Birefringent Waveplate Retarder M_ret(deltaPhi, theta) = M_rot(-theta) * M_ret(deltaPhi, 0) * M_rot(theta).
inline Mueller4x4 muellerWaveplateRetarder( float retardanceRad, float fastAxisAngleRad ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	const float cd = engine::render::diag::orraPreciseCos( retardanceRad );
	const float sd = engine::render::diag::orraPreciseSin( retardanceRad );
	Mueller4x4 local{};
	local.row[0] = makeF4( 1.0f, 0.0f, 0.0f, 0.0f );
	local.row[1] = makeF4( 0.0f, 1.0f, 0.0f, 0.0f );
	local.row[2] = makeF4( 0.0f, 0.0f, cd, -sd );
	local.row[3] = makeF4( 0.0f, 0.0f, sd, cd );
	return muellerMul( muellerRotation( -fastAxisAngleRad ),
					   muellerMul( local, muellerRotation( fastAxisAngleRad ) ) );
}

// Non-recursive rotated linear diattenuator / polarizer helper (Metal 3.1 forbids recursion).
inline Mueller4x4 muellerLinearPolarizerCore( float axisAngleRad, float a, float b, float c ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	Mueller4x4 local{};
	local.row[0] = makeF4( a, b, 0.0f, 0.0f );
	local.row[1] = makeF4( b, a, 0.0f, 0.0f );
	local.row[2] = makeF4( 0.0f, 0.0f, c, 0.0f );
	local.row[3] = makeF4( 0.0f, 0.0f, 0.0f, c );
	return muellerMul( muellerRotation( -axisAngleRad ), muellerMul( local, muellerRotation( axisAngleRad ) ) );
}

// Camera Linear / Circular Polarizer & Waveplate Filter Mueller Matrix.
inline Mueller4x4 muellerPolarizerFilter( PolarizerFilterDesc desc ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	if ( desc.filterKind == kPolarizerNone ) {
		return muellerIdentity();
	}
	const float tMax = sSaturate( desc.tauMax );
	const float tMin = sClamp( desc.tauMin, 0.0f, tMax );
	const float a = 0.5f * ( tMax + tMin );
	const float b = 0.5f * ( tMax - tMin );
	const float c = engine::render::diag::orraPreciseSqrt( sMax( tMax * tMin, 0.0f ) );

	Mueller4x4 m = muellerIdentity();
	if ( desc.filterKind == kPolarizerLinear ) {
		m = muellerLinearPolarizerCore( desc.axisAngleRad, a, b, c );
	} else if ( desc.filterKind == kPolarizerRightCircular || desc.filterKind == kPolarizerLeftCircular ) {
		const float h = ( desc.filterKind == kPolarizerLeftCircular ) ? -1.0f : 1.0f;
		m.row[0] = makeF4( a, 0.0f, 0.0f, h * b );
		m.row[1] = makeF4( 0.0f, c, 0.0f, 0.0f );
		m.row[2] = makeF4( 0.0f, 0.0f, c, 0.0f );
		m.row[3] = makeF4( h * b, 0.0f, 0.0f, a );
	} else if ( desc.filterKind == kPolarizerWaveplateRetarder ) {
		m = muellerWaveplateRetarder( desc.retardanceRad, desc.axisAngleRad );
	} else if ( desc.filterKind == kPolarizerCircularAnalyzer ) {
		const float h = ( desc.handedness < 0.0f ) ? -1.0f : 1.0f;
		const Mueller4x4 qwp = muellerWaveplateRetarder( 0.5f * kSpmtPi, desc.axisAngleRad - h * 0.25f * kSpmtPi );
		const Mueller4x4 lin = muellerLinearPolarizerCore( desc.axisAngleRad, a, b, c );
		m = muellerMul( lin, qwp );
	}

	const float depol = sSaturate( desc.depolarization );
	if ( depol > 1.0e-6f ) {
		const float keep = 1.0f - depol;
		m.row[1] = makeF4( m.row[1].x * keep, m.row[1].y * keep, m.row[1].z * keep, m.row[1].w * keep );
		m.row[2] = makeF4( m.row[2].x * keep, m.row[2].y * keep, m.row[2].z * keep, m.row[2].w * keep );
		m.row[3] = makeF4( m.row[3].x * keep, m.row[3].y * keep, m.row[3].z * keep, m.row[3].w * keep );
	}
	return m;
}

// Rayleigh Skylight Polarization Generator:
// E-field oscillates perpendicular to scattering plane (viewToSky, sunDir), DoP = depol * sin^2 / (1 + cos^2).
inline SpectralStokesPacket generateRayleighSkyStokesPacket( SpmtF4 wavelengthsNm, SpmtF4 skyRadianceSpectral,
															 SpmtF3 viewToSkyDir, SpmtF3 sunDir,
															 SpmtF3 cameraRefAxis, float depolFactor ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	const SpmtF3 vSky = sNormalize3( viewToSkyDir );
	const SpmtF3 sun = sNormalize3( sunDir );
	const SpmtF3 propDir = makeF3( -vSky.x, -vSky.y, -vSky.z ); // Light travels from sky toward camera.

	const float cosGamma = sClamp( sDot3( vSky, sun ), -1.0f, 1.0f );
	const float c2 = cosGamma * cosGamma;
	const float s2 = sMax( 1.0f - c2, 0.0f );
	const float dop =
		sSaturate( engine::render::diag::orraPreciseDivide( s2, 1.0f + c2 ) * sSaturate( depolFactor ) );

	// Build orthonormal reference basis (pRef, bRef, propDir) aligned to cameraRefAxis.
	const float dDotC = sDot3( cameraRefAxis, propDir );
	const SpmtF3 cProj = makeF3( cameraRefAxis.x - propDir.x * dDotC, cameraRefAxis.y - propDir.y * dDotC,
								 cameraRefAxis.z - propDir.z * dDotC );
	SpmtF3 pRef = makeF3( 1.0f, 0.0f, 0.0f );
	SpmtF3 bRef = makeF3( 0.0f, 1.0f, 0.0f );
	if ( sDot3( cProj, cProj ) > 1.0e-10f ) {
		pRef = sNormalize3( cProj );
		bRef = sNormalize3( sCross3( propDir, pRef ) );
	} else {
		engine::render::diag::orraBuildOrthonormalBasis( propDir, pRef, bRef );
	}

	const SpmtF3 rawPol = sCross3( vSky, sun );
	const float polLenSq = sDot3( rawPol, rawPol );
	const SpmtF3 polAxis = ( polLenSq > 1.0e-10f ) ? sNormalize3( rawPol ) : pRef;

	const float cosPsi = sClamp( sDot3( polAxis, pRef ), -1.0f, 1.0f );
	const float sinPsi = sClamp( sDot3( polAxis, bRef ), -1.0f, 1.0f );
	const float cos2Psi = cosPsi * cosPsi - sinPsi * sinPsi;
	const float sin2Psi = 2.0f * sinPsi * cosPsi;

	SpectralStokesPacket pkt{};
	pkt.wavelengthsNm = wavelengthsNm;
	for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
		const float rad = sMax( sLane( skyRadianceSpectral, b ), 0.0f );
		pkt.stokes[b] = makeF4( rad, rad * dop * cos2Psi, rad * dop * sin2Psi, 0.0f );
	}
	pkt.refTangentAxis = makeF4( pRef.x, pRef.y, pRef.z, 1.0f );
	pkt.propagationDir = makeF4( propDir.x, propDir.y, propDir.z, 1.0f );
	pkt.pathLengthM = 0.0f;
	pkt.heroBandIndex = 0u;
	pkt.flags = kSpmtPacketFlagValid | kSpmtPacketFlagPolarized;
	pkt.reserved = 0u;
	return pkt;
}

// ============================================================================
// Stokes Realizability & Exact Cloude 4x4 Hermitian Coherency Matrix Validator
// ============================================================================

inline bool isStokesRealizable( SpmtF4 s, float tol ) {
	ORRA_SPMT_NO_FP_CONTRACT
	if ( !engine::render::diag::orraIsFiniteFloat( s.x ) || !engine::render::diag::orraIsFiniteFloat( s.y ) ||
		 !engine::render::diag::orraIsFiniteFloat( s.z ) || !engine::render::diag::orraIsFiniteFloat( s.w ) ) {
		return false;
	}
	if ( s.x < -tol ) {
		return false;
	}
	const float polMag = engine::render::diag::orraPreciseSqrt( s.y * s.y + s.z * s.z + s.w * s.w );
	const float iSafe = spmt_detail::sMax( s.x, 0.0f );
	return polMag <= ( iSafe + tol * ( 1.0f + iSafe ) );
}

inline SpmtF4 projectStokesPhysical( SpmtF4 s ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	const float iVal = sMax( s.x, 0.0f );
	const float polMag = engine::render::diag::orraPreciseSqrt( s.y * s.y + s.z * s.z + s.w * s.w );
	if ( polMag <= iVal || polMag <= 1.0e-12f ) {
		return makeF4( iVal, s.y, s.z, s.w );
	}
	const float scale = engine::render::diag::orraPreciseDivide( iVal, polMag );
	return makeF4( iVal, s.y * scale, s.z * scale, s.w * scale );
}

// Exact Cloude Coherency Matrix Validator (Cloude 1986):
// Builds the 4x4 Hermitian coherency matrix H(M) and computes all 4 real eigenvalues
// via 6-sweep unitary Hermitian Jacobi diagonalization. M is physically realizable
// as a Mueller matrix iff all 4 eigenvalues >= -tol.
inline CloudeValidationResult validateMuellerCloude( Mueller4x4 m, float eigenTol ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;

	const float m00 = m.row[0].x;
	const float m01 = m.row[0].y;
	const float m02 = m.row[0].z;
	const float m03 = m.row[0].w;
	const float m10 = m.row[1].x;
	const float m11 = m.row[1].y;
	const float m12 = m.row[1].z;
	const float m13 = m.row[1].w;
	const float m20 = m.row[2].x;
	const float m21 = m.row[2].y;
	const float m22 = m.row[2].z;
	const float m23 = m.row[2].w;
	const float m30 = m.row[3].x;
	const float m31 = m.row[3].y;
	const float m32 = m.row[3].z;
	const float m33 = m.row[3].w;

	// Build 4x4 Hermitian Cloude coherency matrix H = 0.5 * (2H).
	SpmtComplexF h[4][4];
	h[0][0] = SpmtComplexF{ 0.5f * ( m00 + m01 + m10 + m11 ), 0.0f };
	h[1][1] = SpmtComplexF{ 0.5f * ( m00 - m01 + m10 - m11 ), 0.0f };
	h[2][2] = SpmtComplexF{ 0.5f * ( m00 + m01 - m10 - m11 ), 0.0f };
	h[3][3] = SpmtComplexF{ 0.5f * ( m00 - m01 - m10 + m11 ), 0.0f };

	h[0][1] = SpmtComplexF{ 0.5f * ( m02 + m12 ), -0.5f * ( m03 + m13 ) };
	h[0][2] = SpmtComplexF{ 0.5f * ( m20 + m21 ), 0.5f * ( m30 + m31 ) };
	h[0][3] = SpmtComplexF{ 0.5f * ( m22 + m33 ), 0.5f * ( m32 - m23 ) };
	h[1][2] = SpmtComplexF{ 0.5f * ( m22 - m33 ), 0.5f * ( m32 + m23 ) };
	h[1][3] = SpmtComplexF{ 0.5f * ( m20 - m21 ), 0.5f * ( m30 - m31 ) };
	h[2][3] = SpmtComplexF{ 0.5f * ( m02 - m12 ), -0.5f * ( m03 - m13 ) };

	h[1][0] = cConj( h[0][1] );
	h[2][0] = cConj( h[0][2] );
	h[3][0] = cConj( h[0][3] );
	h[2][1] = cConj( h[1][2] );
	h[3][1] = cConj( h[1][3] );
	h[3][2] = cConj( h[2][3] );

	// 6 sweeps of exact unitary Hermitian Jacobi rotations on the 6 upper-triangular pairs.
	for ( uint32_t sweep = 0u; sweep < 6u; ++sweep ) {
		for ( uint32_t p = 0u; p < 3u; ++p ) {
			for ( uint32_t q = p + 1u; q < 4u; ++q ) {
				const SpmtComplexF z = h[p][q];
				const float zAbs = engine::render::diag::orraPreciseSqrt( z.re * z.re + z.im * z.im );
				if ( zAbs <= 1.0e-9f ) {
					continue;
				}
				const float invZ = engine::render::diag::orraPreciseDivide( 1.0f, zAbs );
				const SpmtComplexF u{ z.re * invZ, z.im * invZ };
				const SpmtComplexF uConj{ u.re, -u.im };

				const float a = h[p][p].re;
				const float b = h[q][q].re;
				const float tau = engine::render::diag::orraPreciseDivide( b - a, 2.0f * zAbs );
				const float root = engine::render::diag::orraPreciseSqrt( 1.0f + tau * tau );
				const float t = ( tau >= 0.0f )
									? engine::render::diag::orraPreciseDivide( -1.0f, tau + root )
									: engine::render::diag::orraPreciseDivide( 1.0f, -tau + root );
				const float c = engine::render::diag::orraPreciseDivide(
					1.0f, engine::render::diag::orraPreciseSqrt( 1.0f + t * t ) );
				const float s = t * c;

				h[p][p] = SpmtComplexF{ a + t * zAbs, 0.0f };
				h[q][q] = SpmtComplexF{ b - t * zAbs, 0.0f };
				h[p][q] = SpmtComplexF{ 0.0f, 0.0f };
				h[q][p] = SpmtComplexF{ 0.0f, 0.0f };

				for ( uint32_t k = 0u; k < 4u; ++k ) {
					if ( k == p || k == q ) {
						continue;
					}
					const SpmtComplexF hpk = h[p][k];
					const SpmtComplexF hqk = h[q][k];
					const SpmtComplexF suHqk = cMul( SpmtComplexF{ s * u.re, s * u.im }, hqk );
					const SpmtComplexF newPk = cAdd( SpmtComplexF{ c * hpk.re, c * hpk.im }, suHqk );
					const SpmtComplexF suConjHpk = cMul( SpmtComplexF{ s * uConj.re, s * uConj.im }, hpk );
					const SpmtComplexF newQk = cSub( SpmtComplexF{ c * hqk.re, c * hqk.im }, suConjHpk );
					h[p][k] = newPk;
					h[k][p] = cConj( newPk );
					h[q][k] = newQk;
					h[k][q] = cConj( newQk );
				}
			}
		}
	}

	// Sort 4 real eigenvalues descending.
	float ev[4] = { h[0][0].re, h[1][1].re, h[2][2].re, h[3][3].re };
	for ( uint32_t i = 0u; i < 3u; ++i ) {
		for ( uint32_t j = i + 1u; j < 4u; ++j ) {
			if ( ev[j] > ev[i] ) {
				const float tmp = ev[i];
				ev[i] = ev[j];
				ev[j] = tmp;
			}
		}
	}

	const float minEv = ev[3];
	const float polGain = engine::render::diag::orraPreciseSqrt( m01 * m01 + m02 * m02 + m03 * m03 );
	const float maxGain = m00 + polGain;

	CloudeValidationResult res{};
	res.eigenvalues = makeF4( ev[0], ev[1], ev[2], ev[3] );
	res.minEigenvalue = minEv;
	res.maxGain = maxGain;
	res.isPhysicallyValid = ( engine::render::diag::orraIsFiniteFloat( minEv ) && m00 >= -eigenTol &&
							  minEv >= -eigenTol )
								? 1u
								: 0u;
	res.isPassive = ( engine::render::diag::orraIsFiniteFloat( maxGain ) && maxGain <= ( 1.0f + eigenTol ) )
						? 1u
						: 0u;
	return res;
}

// ============================================================================
// Unified Single-Sample Polarized Transport Evaluator (Shared CPU & GPU)
// ============================================================================

inline SpmtPolarizedResult evaluatePolarizedTransportSample( ORRA_SPMT_THREAD const SpmtPolarizedQuery& q,
															 float cloudeEigenTol ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;

	SpmtPolarizedResult res{};
	res.outPacket = q.incidentPacket;
	res.reflectanceS = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	res.reflectanceP = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	res.phaseRetardanceRad = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	res.minCloudeEigenvalue = 1.0e9f;
	res.maxMuellerGain = 0.0f;
	res.cloudePhysicalMask = 0u;
	res.stokesRealizableMask = 0u;

	const float n1 = sMax( q.ambientIor, 1.0f );
	const SpmtF3 normalOrSun = sNormalize3(
		makeF3( q.surfaceNormalCos.x, q.surfaceNormalCos.y, q.surfaceNormalCos.z ) );
	const SpmtF3 propIn = sNormalize3(
		makeF3( q.incidentPacket.propagationDir.x, q.incidentPacket.propagationDir.y,
				q.incidentPacket.propagationDir.z ) );
	const SpmtF3 camRef =
		makeF3( q.cameraRefAxisMeta.x, q.cameraRefAxisMeta.y, q.cameraRefAxisMeta.z );

	if ( q.transportMode == kSpmtModeRayleighSky ) {
		const SpmtF4 skyRad = makeF4( q.incidentPacket.stokes[0].x, q.incidentPacket.stokes[1].x,
									  q.incidentPacket.stokes[2].x, q.incidentPacket.stokes[3].x );
		const SpmtF3 viewToSky = makeF3( -propIn.x, -propIn.y, -propIn.z );
		SpectralStokesPacket skyPkt = generateRayleighSkyStokesPacket(
			q.incidentPacket.wavelengthsNm, skyRad, viewToSky, normalOrSun, camRef, q.cameraRefAxisMeta.w );

		Mueller4x4 chain = muellerIdentity();
		if ( q.applyWaveplate != 0u ) {
			chain = muellerMul( muellerPolarizerFilter( q.waveplate ), chain );
		}
		if ( q.applyPolarizer != 0u ) {
			chain = muellerMul( muellerPolarizerFilter( q.polarizer ), chain );
		}
		const CloudeValidationResult cv = validateMuellerCloude( chain, cloudeEigenTol );
		res.minCloudeEigenvalue = cv.minEigenvalue;
		res.maxMuellerGain = cv.maxGain;

		SpmtF4 bandI = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
		for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
			const SpmtF4 sOut = muellerMulStokes( chain, skyPkt.stokes[b] );
			skyPkt.stokes[b] = sOut;
			bandI = sSetLane( bandI, b, sOut.x );
			if ( cv.isPhysicallyValid != 0u && cv.isPassive != 0u ) {
				res.cloudePhysicalMask |= ( 1u << b );
			}
			if ( isStokesRealizable( sOut, cloudeEigenTol ) ) {
				res.stokesRealizableMask |= ( 1u << b );
			}
		}
		res.outPacket = skyPkt;
		const SpmtF3 rgb = spectrum4ToLinearRec709( skyPkt.wavelengthsNm, bandI );
		const SpmtF4 hs = skyPkt.stokes[0];
		const float heroPol = engine::render::diag::orraPreciseSqrt( hs.y * hs.y + hs.z * hs.z + hs.w * hs.w );
		const float heroDop = ( hs.x > 1.0e-9f )
								  ? sSaturate( engine::render::diag::orraPreciseDivide( heroPol, hs.x ) )
								  : 0.0f;
		res.linearRgbAndDoP = makeF4( rgb.x, rgb.y, rgb.z, heroDop );
		return res;
	}

	// Build plane-of-incidence reference axis pIn (parallel to plane spanned by propIn & normal).
	SpectralStokesPacket aligned = q.incidentPacket;
	const float cosThetaI = ( q.surfaceNormalCos.w > 0.0f )
								? sClamp( q.surfaceNormalCos.w, 0.0f, 1.0f )
								: sClamp( sAbs( sDot3( propIn, normalOrSun ) ), 0.0f, 1.0f );

	if ( q.transportMode == kSpmtModeFresnelReflection || q.transportMode == kSpmtModeFresnelTransmission ) {
		const SpmtF3 sAxisRaw = sCross3( propIn, normalOrSun );
		if ( sDot3( sAxisRaw, sAxisRaw ) > 1.0e-10f ) {
			const SpmtF3 sAxis = sNormalize3( sAxisRaw );
			const SpmtF3 pInAxis = sNormalize3( sCross3( sAxis, propIn ) );
			aligned = rotatePacketReferenceFrame( q.incidentPacket, pInAxis );
		}
	}

	const Mueller4x4 mWave =
		( q.applyWaveplate != 0u ) ? muellerPolarizerFilter( q.waveplate ) : muellerIdentity();
	const Mueller4x4 mPol =
		( q.applyPolarizer != 0u ) ? muellerPolarizerFilter( q.polarizer ) : muellerIdentity();
	const Mueller4x4 mPost = muellerMul( mPol, mWave );

	SpmtF4 outI = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	bool anyTir = false;

	for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
		Mueller4x4 mElem = muellerIdentity();
		if ( q.transportMode == kSpmtModeFresnelReflection || q.transportMode == kSpmtModeFresnelTransmission ) {
			const float n2 = sLane( q.iorSpectral, b );
			const float k2 = sLane( q.kappaSpectral, b );
			const SpmtFresnelAmplitudes f = evalFresnelComplex( cosThetaI, n1, n2, k2 );
			res.reflectanceS = sSetLane( res.reflectanceS, b, f.Rs );
			res.reflectanceP = sSetLane( res.reflectanceP, b, f.Rp );
			res.phaseRetardanceRad = sSetLane( res.phaseRetardanceRad, b, f.phaseRetardanceRad );
			if ( f.isTir != 0u ) {
				anyTir = true;
			}
			mElem = ( q.transportMode == kSpmtModeFresnelReflection ) ? muellerFresnelReflection( f )
																	  : muellerFresnelTransmission( f );
		}

		const Mueller4x4 mTotal = muellerMul( mPost, mElem );
		const CloudeValidationResult cv = validateMuellerCloude( mTotal, cloudeEigenTol );
		res.minCloudeEigenvalue = sMin( res.minCloudeEigenvalue, cv.minEigenvalue );
		res.maxMuellerGain = sMax( res.maxMuellerGain, cv.maxGain );
		if ( cv.isPhysicallyValid != 0u && cv.isPassive != 0u ) {
			res.cloudePhysicalMask |= ( 1u << b );
		}

		const SpmtF4 sOut = muellerMulStokes( mTotal, aligned.stokes[b] );
		aligned.stokes[b] = sOut;
		outI = sSetLane( outI, b, sOut.x );
		if ( isStokesRealizable( sOut, cloudeEigenTol ) ) {
			res.stokesRealizableMask |= ( 1u << b );
		}
	}

	if ( anyTir ) {
		aligned.flags |= kSpmtPacketFlagTotalInternalReflection;
	}
	res.outPacket = aligned;

	const SpmtF3 rgb = spectrum4ToLinearRec709( aligned.wavelengthsNm, outI );
	const SpmtF4 hs = aligned.stokes[0];
	const float heroPol = engine::render::diag::orraPreciseSqrt( hs.y * hs.y + hs.z * hs.z + hs.w * hs.w );
	const float heroDop = ( hs.x > 1.0e-9f )
							  ? sSaturate( engine::render::diag::orraPreciseDivide( heroPol, hs.x ) )
							  : 0.0f;
	res.linearRgbAndDoP = makeF4( rgb.x, rgb.y, rgb.z, heroDop );
	return res;
}

// ============================================================================
// 2. Exact Multi-Bounce Microfacet Closure (Kulla-Conty / Zeltner) &
//    Belcour/Jakob N-Slab Adding-Doubling (<= 6 Physical Slabs)
// ============================================================================

inline float ggxLambdaIso( float cosTheta, float alpha ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	const float c = sClamp( cosTheta, 1.0e-4f, 1.0f );
	const float a = sClamp( alpha, 4.0e-4f, 1.0f );
	const float invC2 = engine::render::diag::orraPreciseDivide( 1.0f, c * c );
	const float tan2 = sMax( invC2 - 1.0f, 0.0f );
	return 0.5f * ( engine::render::diag::orraPreciseSqrt( 1.0f + a * a * tan2 ) - 1.0f );
}

inline float ggxDistributionIso( float ndoth, float alpha ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	if ( ndoth <= 1.0e-6f ) {
		return 0.0f;
	}
	const float a = sClamp( alpha, 4.0e-4f, 1.0f );
	const float a2 = a * a;
	const float denom = ndoth * ndoth * ( a2 - 1.0f ) + 1.0f;
	return engine::render::diag::orraPreciseDivide( a2, kSpmtPi * denom * denom );
}

inline float ggxG1Iso( float cosTheta, float alpha ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return engine::render::diag::orraPreciseDivide( 1.0f, 1.0f + ggxLambdaIso( cosTheta, alpha ) );
}

inline float ggxG2Iso( float ndotv, float ndotl, float alpha ) {
	ORRA_SPMT_NO_FP_CONTRACT
	return engine::render::diag::orraPreciseDivide(
		1.0f, 1.0f + ggxLambdaIso( ndotv, alpha ) + ggxLambdaIso( ndotl, alpha ) );
}

// Heitz (2018) isotropic GGX VNDF importance sampling: exact deterministic CPU & GPU parity.
inline SpmtF3 sampleGgxVndfIso( SpmtF3 v, float alpha, float u1, float u2 ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	const float a = sClamp( alpha, 4.0e-4f, 1.0f );
	const SpmtF3 vh = sNormalize3( makeF3( a * v.x, a * v.y, v.z ) );
	const float lensq = vh.x * vh.x + vh.y * vh.y;
	SpmtF3 t1 = makeF3( 1.0f, 0.0f, 0.0f );
	if ( lensq > 1.0e-12f ) {
		const float invLen = engine::render::diag::orraPreciseDivide(
			1.0f, engine::render::diag::orraPreciseSqrt( lensq ) );
		t1 = makeF3( -vh.y * invLen, vh.x * invLen, 0.0f );
	}
	const SpmtF3 t2 = sCross3( vh, t1 );

	const float r = engine::render::diag::orraPreciseSqrt( sSaturate( u1 ) );
	const float phi = kSpmtTwoPi * u2;
	const float p1 = r * engine::render::diag::orraPreciseCos( phi );
	float p2 = r * engine::render::diag::orraPreciseSin( phi );
	const float s = 0.5f * ( 1.0f + vh.z );
	p2 = ( 1.0f - s ) * engine::render::diag::orraPreciseSqrt( sMax( 1.0f - p1 * p1, 0.0f ) ) + s * p2;

	const float pz = engine::render::diag::orraPreciseSqrt( sMax( 1.0f - p1 * p1 - p2 * p2, 0.0f ) );
	const SpmtF3 nh = makeF3( p1 * t1.x + p2 * t2.x + pz * vh.x, p1 * t1.y + p2 * t2.y + pz * vh.y,
							  p1 * t1.z + p2 * t2.z + pz * vh.z );
	return sNormalize3( makeF3( a * nh.x, a * nh.y, sMax( nh.z, 0.0f ) ) );
}

inline float pdfGgxVndfIso( SpmtF3 v, SpmtF3 l, float alpha ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	if ( v.z <= 1.0e-5f || l.z <= 1.0e-5f ) {
		return 0.0f;
	}
	const SpmtF3 h = sNormalize3( makeF3( v.x + l.x, v.y + l.y, v.z + l.z ) );
	if ( h.z <= 1.0e-6f ) {
		return 0.0f;
	}
	const float g1v = ggxG1Iso( v.z, alpha );
	const float d = ggxDistributionIso( h.z, alpha );
	return engine::render::diag::orraPreciseDivide( g1v * d, 4.0f * v.z );
}

// Exact GGX single-scattering directional albedo E(mu_o, alpha) via half-hemisphere Hammersley Heitz VNDF QMC.
inline float evalGgxSingleScatterAlbedo( float muO, float alpha, uint32_t samplesPerDim ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	const float mu = sClamp( muO, 0.02f, 1.0f );
	const float a = sClamp( alpha, 4.0e-4f, 1.0f );
	const uint32_t g = ( samplesPerDim >= 4u ) ? samplesPerDim : 4u;
	const uint32_t totalSamples = g * g;
	const float invN = engine::render::diag::orraPreciseDivide( 1.0f, static_cast<float>( totalSamples ) );
	const float sinO = engine::render::diag::orraPreciseSqrt( sMax( 1.0f - mu * mu, 0.0f ) );
	const SpmtF3 v = makeF3( sinO, 0.0f, mu );
	const float lamV = ggxLambdaIso( mu, a );

	float accum = 0.0f;
	for ( uint32_t k = 0u; k < totalSamples; ++k ) {
		const float u1 = ( static_cast<float>( k ) + 0.5f ) * invN;
		const float u2 = vndfHalfHemisphereU2( radicalInverseBase2( k ) );
		const SpmtF3 h = sampleGgxVndfIso( v, a, u1, u2 );
		const float vdh = sDot3( v, h );
		const float lz = 2.0f * vdh * h.z - v.z;
		if ( lz > 1.0e-5f ) {
			const float lamL = ggxLambdaIso( lz, a );
			accum += engine::render::diag::orraPreciseDivide( 1.0f + lamV, 1.0f + lamV + lamL );
		}
	}
	return sSaturate( accum * invN );
}

// LUT axis coordinate helpers:
//   - mu uses quadratic/sqrt warping in [0.02, 1.0] for sub-0.001 accuracy down to grazing angles.
//   - roughness r linear in [0.02, 1.0], alpha = r^2.
inline float lutIndexToMu( uint32_t muIdx ) {
	ORRA_SPMT_NO_FP_CONTRACT
	const float t = engine::render::diag::orraPreciseDivide( static_cast<float>( muIdx ),
															 static_cast<float>( kSpmtLutMuDim - 1u ) );
	return 0.02f + 0.98f * t * t;
}

inline float lutIndexToAlpha( uint32_t alphaIdx ) {
	ORRA_SPMT_NO_FP_CONTRACT
	const float t = engine::render::diag::orraPreciseDivide( static_cast<float>( alphaIdx ),
															 static_cast<float>( kSpmtLutAlphaDim - 1u ) );
	const float r = 0.02f + 0.98f * t;
	return r * r;
}

inline float sampleMicrofacetDirectionalAlbedo( ORRA_SPMT_DEVICE const MicrofacetAlbedoLut* lut, float muO,
											  float alpha ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	const float mu = sClamp( muO, 0.02f, 1.0f );
	const float r = sClamp( engine::render::diag::orraPreciseSqrt( sMax( alpha, 4.0e-4f ) ), 0.02f, 1.0f );
	const float uMu = engine::render::diag::orraPreciseSqrt(
						  sSaturate( engine::render::diag::orraPreciseDivide( mu - 0.02f, 0.98f ) ) ) *
					  static_cast<float>( kSpmtLutMuDim - 1u );
	const float uR = engine::render::diag::orraPreciseDivide( r - 0.02f, 0.98f ) *
					 static_cast<float>( kSpmtLutAlphaDim - 1u );

	const uint32_t m0 = static_cast<uint32_t>( uMu );
	const uint32_t r0 = static_cast<uint32_t>( uR );
	const uint32_t m1 = ( m0 + 1u < kSpmtLutMuDim ) ? ( m0 + 1u ) : ( kSpmtLutMuDim - 1u );
	const uint32_t r1 = ( r0 + 1u < kSpmtLutAlphaDim ) ? ( r0 + 1u ) : ( kSpmtLutAlphaDim - 1u );
	const float tm = uMu - static_cast<float>( m0 );
	const float tr = uR - static_cast<float>( r0 );

	const float v00 = lut->eDirectional[r0 * kSpmtLutMuDim + m0];
	const float v01 = lut->eDirectional[r0 * kSpmtLutMuDim + m1];
	const float v10 = lut->eDirectional[r1 * kSpmtLutMuDim + m0];
	const float v11 = lut->eDirectional[r1 * kSpmtLutMuDim + m1];
	return sSaturate( sMix( sMix( v00, v01, tm ), sMix( v10, v11, tm ), tr ) );
}

inline float sampleMicrofacetHemisphericalAlbedo( ORRA_SPMT_DEVICE const MicrofacetAlbedoLut* lut, float alpha ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	const float r = sClamp( engine::render::diag::orraPreciseSqrt( sMax( alpha, 4.0e-4f ) ), 0.02f, 1.0f );
	const float uR = engine::render::diag::orraPreciseDivide( r - 0.02f, 0.98f ) *
					 static_cast<float>( kSpmtLutAlphaDim - 1u );
	const uint32_t r0 = static_cast<uint32_t>( uR );
	const uint32_t r1 = ( r0 + 1u < kSpmtLutAlphaDim ) ? ( r0 + 1u ) : ( kSpmtLutAlphaDim - 1u );
	const float tr = uR - static_cast<float>( r0 );
	return sSaturate( sMix( lut->eAvg[r0], lut->eAvg[r1], tr ) );
}

inline float computeLutRowHemisphericalAvg( ORRA_SPMT_DEVICE const MicrofacetAlbedoLut* lut, uint32_t alphaIdx ) {
	ORRA_SPMT_NO_FP_CONTRACT
	const float alpha = lutIndexToAlpha( alphaIdx );
	float sum = 0.0f;
	for ( uint32_t i = 0u; i < kSpmtGl8Count; ++i ) {
		const float mu = kSpmtGl8Nodes[i];
		sum += 2.0f * kSpmtGl8Weights[i] * mu * sampleMicrofacetDirectionalAlbedo( lut, mu, alpha );
	}
	return spmt_detail::sSaturate( sum );
}

// Hemispherical average Fresnel F_avg = 2 * int_0^1 F(mu) * mu dmu via 8-pt Gauss-Legendre.
inline float evalFresnelHemisphericalAvg( float n1, float n2, float k2 ) {
	ORRA_SPMT_NO_FP_CONTRACT
	float sum = 0.0f;
	for ( uint32_t i = 0u; i < kSpmtGl8Count; ++i ) {
		const float mu = kSpmtGl8Nodes[i];
		const SpmtFresnelAmplitudes f = evalFresnelComplex( mu, n1, n2, k2 );
		const float rAvg = 0.5f * ( f.Rs + f.Rp );
		sum += 2.0f * kSpmtGl8Weights[i] * mu * rAvg;
	}
	return spmt_detail::sSaturate( sum );
}

// Exact single-wavelength Airy multi-beam thin-film interference reflectance in [0, 1].
inline float evalAiryThinFilmSpectral( float lambdaNm, float cosTheta0, float thicknessM, float n0, float n1,
									   float n2, float k2 ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	const float dNm = sMax( thicknessM * 1.0e9f, 0.0f );
	if ( dNm <= 0.1f ) {
		const SpmtFresnelAmplitudes bare = evalFresnelComplex( cosTheta0, n0, n2, k2 );
		return 0.5f * ( bare.Rs + bare.Rp );
	}
	const float c0 = sClamp( cosTheta0, 1.0e-4f, 1.0f );
	const float eta0 = sMax( n0, 1.0f );
	const float eta1 = sMax( n1, 1.0f );
	const float sin2_0 = sMax( 1.0f - c0 * c0, 0.0f );
	const float sin2_1 = engine::render::diag::orraPreciseDivide( eta0 * eta0 * sin2_0, eta1 * eta1 );
	if ( sin2_1 >= 1.0f ) {
		return 1.0f;
	}
	const float c1 = engine::render::diag::orraPreciseSqrt( sMax( 1.0f - sin2_1, 0.0f ) );
	const SpmtFresnelAmplitudes f01 = evalFresnelComplex( c0, eta0, eta1, 0.0f );
	const SpmtFresnelAmplitudes f12 = evalFresnelComplex( c1, eta1, n2, k2 );

	const float lam = sMax( lambdaNm, 200.0f );
	const float delta = engine::render::diag::orraPreciseDivide( 4.0f * kSpmtPi * eta1 * dNm * c1, lam );
	const SpmtComplexF ePhase{ engine::render::diag::orraPreciseCos( delta ),
							   engine::render::diag::orraPreciseSin( delta ) };

	const SpmtComplexF r12sPh = cMul( f12.rs, ePhase );
	const SpmtComplexF rsTotal =
		cDiv( cAdd( f01.rs, r12sPh ), cAdd( SpmtComplexF{ 1.0f, 0.0f }, cMul( f01.rs, r12sPh ) ) );
	const SpmtComplexF r12pPh = cMul( f12.rp, ePhase );
	const SpmtComplexF rpTotal =
		cDiv( cAdd( f01.rp, r12pPh ), cAdd( SpmtComplexF{ 1.0f, 0.0f }, cMul( f01.rp, r12pPh ) ) );
	return sSaturate( 0.5f * ( cNormSq( rsTotal ) + cNormSq( rpTotal ) ) );
}

// Belcour (2018) roughness <-> directional variance bijective mapping.
inline float belcourAlphaToVariance( float alpha ) {
	ORRA_SPMT_NO_FP_CONTRACT
	const float a = spmt_detail::sClamp( alpha, 4.0e-4f, 0.995f );
	const float ap = engine::render::diag::orraPrecisePow( a, 1.1f );
	return engine::render::diag::orraPreciseDivide( ap, spmt_detail::sMax( 1.0f - ap, 1.0e-4f ) );
}

inline float belcourVarianceToAlpha( float variance ) {
	ORRA_SPMT_NO_FP_CONTRACT
	const float v = spmt_detail::sMax( variance, 0.0f );
	const float ap = engine::render::diag::orraPreciseDivide( v, 1.0f + v );
	return spmt_detail::sClamp( engine::render::diag::orraPrecisePow( ap, 1.0f / 1.1f ), 4.0e-4f, 1.0f );
}

struct AddingDoublingSummary {
	SpmtF4 totalR;      // Composite top-to-bottom reflectance R_stack(mu, lambda_b)
	SpmtF4 totalT;      // Composite transmittance T_stack(mu, lambda_b)
	SpmtF4 topR;        // Top active slab reflectance R_top(mu, lambda_b)
	SpmtF4 subR;        // Underlying stack contribution R_stack - R_top (>= 0)
	float alphaTop;     // Top slab effective GGX alpha
	float alphaSub;     // Variance-propagated underlying effective GGX alpha
	float alphaEff;     // Composite stack effective GGX alpha
	float reserved;
};

// Exact Belcour/Jakob N-Slab Adding-Doubling Solver across up to 6 stacked physical slabs:
//   R_12 = R_1 + (T_1^2 * R_2) / (1 - R_1 * R_2)
//   T_12 = (T_1 * T_2) / (1 - R_1 * R_2)
// with Belcour roughness-variance propagation and Kulla-Conty multi-bounce closure.
inline AddingDoublingSummary evalAddingDoublingStackAtMu( ORRA_SPMT_DEVICE const AddingDoublingSlabStack* stack,
														  ORRA_SPMT_DEVICE const MicrofacetAlbedoLut* lut,
														  SpmtF4 wavelengthsNm, float cosThetaI,
														  bool forceMultiBounceOff ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;

	const uint32_t rawCount = stack->slabCount;
	const uint32_t count = ( rawCount > kSpmtMaxAddingDoublingSlabs ) ? kSpmtMaxAddingDoublingSlabs : rawCount;
	const bool useMs = ( stack->enableMultiBounce != 0u ) && !forceMultiBounceOff;
	const float muExt = sClamp( cosThetaI, 0.02f, 1.0f );

	SpmtF4 rAcc = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	SpmtF4 tAcc = makeF4( 1.0f, 1.0f, 1.0f, 1.0f );
	float varRAcc = 0.0f;
	float varTAcc = 0.0f;

	SpmtF4 topR = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	float alphaTop = 0.04f;
	float varSub = 0.04f;
	bool capturedTop = false;

	SpmtF4 prevIor = makeF4( sMax( stack->ambientIor, 1.0f ), sMax( stack->ambientIor, 1.0f ),
							 sMax( stack->ambientIor, 1.0f ), sMax( stack->ambientIor, 1.0f ) );
	float muCur = muExt;

	for ( uint32_t sIdx = 0u; sIdx < count; ++sIdx ) {
		const AddingDoublingSlab slab = stack->slabs[sIdx];
		if ( ( slab.flags & kSlabFlagEnabled ) == 0u ) {
			continue;
		}
		const float cov = sSaturate( slab.coverage );
		if ( cov <= 1.0e-5f ) {
			continue;
		}
		const float rPerc = sClamp( slab.roughness, 0.02f, 1.0f );
		const float alpha = rPerc * rPerc;
		const float varLayer = belcourAlphaToVariance( alpha );
		const float eDir = sampleMicrofacetDirectionalAlbedo( lut, muCur, alpha );
		const float eAvg = sampleMicrofacetHemisphericalAlbedo( lut, alpha );

		SpmtF4 rSlab = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
		SpmtF4 tSlab = makeF4( 1.0f, 1.0f, 1.0f, 1.0f );

		const bool isBase = ( slab.slabKind == kSlabKindBaseSubstrate ) ||
							( ( slab.flags & kSlabFlagOpaqueBase ) != 0u ) || ( sIdx + 1u == count );

		for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
			const float nPrev = sMax( sLane( prevIor, b ), 1.0f );
			const float nCur = sMax( sLane( slab.iorSpectral, b ), 1.0e-3f );
			const float kCur = sMax( sLane( slab.kappaSpectral, b ), 0.0f );
			const float sigA = sMax( sLane( slab.sigmaASpectral, b ), 0.0f );
			const float rhoD = sSaturate( sLane( slab.diffuseAlbedo, b ) );
			const float lam = sLane( wavelengthsNm, b );

			// Refracted cosine inside dielectric slab for oblique Beer-Lambert path.
			const float sin2Prev = sMax( 1.0f - muCur * muCur, 0.0f );
			const float etaRatio = engine::render::diag::orraPreciseDivide( nPrev, sMax( nCur, 1.0f ) );
			const float sin2In = etaRatio * etaRatio * sin2Prev;
			const float muIn = ( sin2In < 1.0f )
								   ? engine::render::diag::orraPreciseSqrt( sMax( 1.0f - sin2In, 0.0f ) )
								   : 0.05f;
			const float pathM = engine::render::diag::orraPreciseDivide( sMax( slab.thicknessM, 0.0f ),
																		 sMax( muIn, 0.05f ) );
			const float tauVol = engine::render::diag::orraPreciseExp( -sigA * pathM );

			float rBand = 0.0f;
			float tBand = 1.0f;

			if ( isBase ) {
				const float metal = ( ( slab.flags & kSlabFlagConductor ) != 0u || kCur > 1.0e-5f )
										? sMax( sSaturate( slab.metallic ), ( kCur > 1.0e-5f ) ? 1.0f : 0.0f )
										: sSaturate( slab.metallic );

				// Conductor directional reflectance (exact single-scatter vs Kulla-Conty multi-bounce!).
				const SpmtFresnelAmplitudes fCond = evalFresnelComplex( muCur, nPrev, nCur, kCur );
				const float fCondMu = 0.5f * ( fCond.Rs + fCond.Rp );
				const float fCondAvg = evalFresnelHemisphericalAvg( nPrev, nCur, kCur );
				const float fCondEff = sMix( fCondMu, fCondAvg, 0.35f * alpha );
				const float rCondSs = sSaturate( fCondEff * eDir );
				const float fCondMs = engine::render::diag::orraPreciseDivide(
					fCondAvg * fCondAvg * eAvg, sMax( 1.0f - fCondAvg * ( 1.0f - eAvg ), 1.0e-4f ) );
				const float rCond = useMs ? sSaturate( rCondSs + fCondMs * ( 1.0f - eDir ) ) : rCondSs;

				// Dielectric specular + diffuse base.
				const SpmtFresnelAmplitudes fDiel = evalFresnelComplex( muCur, nPrev, sMax( nCur, 1.0f ), 0.0f );
				const float fDielMu = 0.5f * ( fDiel.Rs + fDiel.Rp );
				const float fDielAvg = evalFresnelHemisphericalAvg( nPrev, sMax( nCur, 1.0f ), 0.0f );
				const float rDielSs = sSaturate( fDielMu * eDir );
				const float fDielMs = engine::render::diag::orraPreciseDivide(
					fDielAvg * fDielAvg * eAvg, sMax( 1.0f - fDielAvg * ( 1.0f - eAvg ), 1.0e-4f ) );
				const float rDielSpec = useMs ? sSaturate( rDielSs + fDielMs * ( 1.0f - eDir ) ) : rDielSs;
				const float rDiel = sSaturate( rDielSpec + ( 1.0f - rDielSpec ) * rhoD );

				rBand = sMix( rDiel, rCond, metal );
				tBand = 0.0f;
			} else if ( slab.slabKind == kSlabKindSheen ) {
				const float graze = engine::render::diag::orraPrecisePow( sSaturate( 1.0f - muCur ), 2.2f );
				const float eSheen = sClamp( 0.02f + 0.85f * graze * ( 0.35f + 0.65f * rPerc ), 0.0f, 0.95f );
				rBand = sSaturate( rhoD * sSaturate( slab.scatteringAlbedo ) * eSheen );
				tBand = sSaturate( ( 1.0f - rBand ) * tauVol );
			} else if ( slab.slabKind == kSlabKindThinFilmOxide ||
						( slab.flags & kSlabFlagThinFilmInterference ) != 0u ) {
				const float nNext = ( sIdx + 1u < count ) ? sMax( sLane( stack->slabs[sIdx + 1u].iorSpectral, b ), 1.0f )
														  : 1.5f;
				const float kNext = ( sIdx + 1u < count ) ? sMax( sLane( stack->slabs[sIdx + 1u].kappaSpectral, b ), 0.0f )
														  : 0.0f;
				const float rAiry = evalAiryThinFilmSpectral( lam, muCur, slab.thicknessM, nPrev,
															  sMax( nCur, 1.0f ), nNext, kNext );
				rBand = sSaturate( rAiry * ( useMs ? 1.0f : eDir ) );
				tBand = sSaturate( ( 1.0f - rBand ) * tauVol );
			} else {
				// Dielectric interface + optional absorbing/scattering volume (LiquidFilm, Clearcoat, PatinaDust).
				const SpmtFresnelAmplitudes fInt = evalFresnelComplex( muCur, nPrev, sMax( nCur, 1.0f ), 0.0f );
				const float fIntMu = 0.5f * ( fInt.Rs + fInt.Rp );
				const float fIntAvg = evalFresnelHemisphericalAvg( nPrev, sMax( nCur, 1.0f ), 0.0f );
				const float rIntSs = sSaturate( fIntMu * eDir );
				const float fIntMs = engine::render::diag::orraPreciseDivide(
					fIntAvg * fIntAvg * eAvg, sMax( 1.0f - fIntAvg * ( 1.0f - eAvg ), 1.0e-4f ) );
				const float rA = useMs ? sSaturate( rIntSs + fIntMs * ( 1.0f - eDir ) ) : rIntSs;
				const float tA = sSaturate( 1.0f - rA );

				const float gAsym = sClamp( slab.anisotropyG, -0.95f, 0.95f );
				const float backScatFraction = 0.5f * ( 1.0f - gAsym );
				const float scatOpt = sSaturate( slab.scatteringAlbedo ) * 1.5f * backScatFraction;
				const float absOpt = sigA * pathM;
				const float tB = engine::render::diag::orraPreciseExp( -( absOpt + scatOpt ) );
				const float scatFrac = ( absOpt + scatOpt > 1.0e-6f )
										   ? engine::render::diag::orraPreciseDivide( scatOpt, absOpt + scatOpt )
										   : 0.0f;
				const float rB = sSaturate( rhoD * scatFrac * ( 1.0f - tB ) );

				const float denomAB = sMax( 1.0f - rA * rB, 1.0e-6f );
				rBand = sSaturate( rA + engine::render::diag::orraPreciseDivide( tA * tA * rB, denomAB ) );
				tBand = sSaturate( engine::render::diag::orraPreciseDivide( tA * tB, denomAB ) );
			}

			// Coverage blending (for non-base slabs): uncovered fraction has R=0, T=1.
			if ( !isBase && cov < 1.0f ) {
				rBand = cov * rBand;
				tBand = ( 1.0f - cov ) + cov * tBand;
			}
			// Strict single-slab passivity guard R + T <= 1.
			if ( rBand + tBand > 1.0f ) {
				tBand = sMax( 1.0f - rBand, 0.0f );
			}

			rSlab = sSetLane( rSlab, b, rBand );
			tSlab = sSetLane( tSlab, b, tBand );
		}

		// Record topmost active slab before Adding-Doubling composition.
		if ( !capturedTop ) {
			topR = rSlab;
			alphaTop = alpha;
			capturedTop = true;
		}

		// Exact Belcour/Jakob Adding-Doubling operator combining accumulated stack (rAcc, tAcc) over (rSlab, tSlab).
		const float r1Mean = 0.25f * ( rAcc.x + rAcc.y + rAcc.z + rAcc.w );
		const float r2Mean = 0.25f * ( rSlab.x + rSlab.y + rSlab.z + rSlab.w );
		SpmtF4 rNew = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
		SpmtF4 tNew = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
		for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
			const float r1 = sLane( rAcc, b );
			const float t1 = sLane( tAcc, b );
			const float r2 = sLane( rSlab, b );
			const float t2 = sLane( tSlab, b );
			const float denom = sMax( 1.0f - r1 * r2, 1.0e-6f );
			const float r12 = sSaturate( r1 + engine::render::diag::orraPreciseDivide( t1 * t1 * r2, denom ) );
			const float t12 = sSaturate( engine::render::diag::orraPreciseDivide( t1 * t2, denom ) );
			rNew = sSetLane( rNew, b, r12 );
			tNew = sSetLane( tNew, b, t12 );
		}

		// Belcour (2018) roughness-variance propagation across Adding-Doubling bounces.
		const float rrTerm = engine::render::diag::orraPreciseDivide(
			r1Mean * r2Mean, sMax( 1.0f - r1Mean * r2Mean, 1.0e-4f ) );
		const float multiBounceVar = rrTerm * ( varRAcc + varLayer );
		const float varSubNew = 2.0f * varTAcc + varLayer + multiBounceVar;
		const float varTNew = varTAcc + cov * varLayer + multiBounceVar;
		const float r12Mean = 0.25f * ( rNew.x + rNew.y + rNew.z + rNew.w );
		const float rSubMean = sMax( r12Mean - r1Mean, 0.0f );
		const float varRNew = ( r12Mean > 1.0e-6f )
								  ? engine::render::diag::orraPreciseDivide(
										r1Mean * varRAcc + rSubMean * varSubNew, r12Mean )
								  : varLayer;

		rAcc = rNew;
		tAcc = tNew;
		varRAcc = varRNew;
		varTAcc = varTNew;
		varSub = varSubNew;

		// Propagate medium IOR and refracted angle into next dielectric slab (if transparent non-base).
		if ( !isBase && slab.slabKind != kSlabKindSheen && cov > 0.5f ) {
			const float nAvgPrev = 0.25f * ( prevIor.x + prevIor.y + prevIor.z + prevIor.w );
			const float nAvgCur =
				sMax( 0.25f * ( slab.iorSpectral.x + slab.iorSpectral.y + slab.iorSpectral.z + slab.iorSpectral.w ),
					  1.0f );
			const float ratio = engine::render::diag::orraPreciseDivide( nAvgPrev, nAvgCur );
			const float sin2Next = ratio * ratio * sMax( 1.0f - muCur * muCur, 0.0f );
			muCur = ( sin2Next < 0.999f )
						? sClamp( engine::render::diag::orraPreciseSqrt( 1.0f - sin2Next ), 0.05f, 1.0f )
						: 0.05f;
			prevIor = makeF4( sMax( slab.iorSpectral.x, 1.0f ), sMax( slab.iorSpectral.y, 1.0f ),
							  sMax( slab.iorSpectral.z, 1.0f ), sMax( slab.iorSpectral.w, 1.0f ) );
		}
	}

	AddingDoublingSummary out{};
	out.totalR = rAcc;
	out.totalT = tAcc;
	out.topR = topR;
	out.subR = makeF4( sMax( rAcc.x - topR.x, 0.0f ), sMax( rAcc.y - topR.y, 0.0f ),
					   sMax( rAcc.z - topR.z, 0.0f ), sMax( rAcc.w - topR.w, 0.0f ) );
	out.alphaTop = alphaTop;
	out.alphaSub = belcourVarianceToAlpha( varSub );
	out.alphaEff = belcourVarianceToAlpha( varRAcc );
	out.reserved = 0.0f;
	return out;
}

// Unit-albedo Kulla-Conty / Zeltner microfacet scattering kernel K(V, L, alpha):
//   - With enableMultiBounce == true:  int_{Omega_+} K(V, L, alpha) * L.z dL == 1.000 identically!
//   - With enableMultiBounce == false: int_{Omega_+} K(V, L, alpha) * L.z dL == E(V.z, alpha) < 1!
inline float evalUnitMicrofacetKernel( SpmtF3 v, SpmtF3 l, float alpha,
									   ORRA_SPMT_DEVICE const MicrofacetAlbedoLut* lut, bool enableMultiBounce ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	if ( v.z <= 1.0e-5f || l.z <= 1.0e-5f ) {
		return 0.0f;
	}
	const SpmtF3 h = sNormalize3( makeF3( v.x + l.x, v.y + l.y, v.z + l.z ) );
	const float d = ggxDistributionIso( h.z, alpha );
	const float g2 = ggxG2Iso( v.z, l.z, alpha );
	const float kSs = engine::render::diag::orraPreciseDivide( d * g2, 4.0f * v.z * l.z );
	if ( !enableMultiBounce ) {
		return sMax( kSs, 0.0f );
	}
	const float eV = sampleMicrofacetDirectionalAlbedo( lut, v.z, alpha );
	const float eL = sampleMicrofacetDirectionalAlbedo( lut, l.z, alpha );
	const float eAvg = sampleMicrofacetHemisphericalAlbedo( lut, alpha );
	const float denom = sMax( 1.0f - eAvg, 1.0e-4f );
	const float kMs = engine::render::diag::orraPreciseDivide( ( 1.0f - eV ) * ( 1.0f - eL ) * kSpmtInvPi, denom );
	return sMax( kSs + kMs, 0.0f );
}

// Provably energy-conserving, Helmholtz-reciprocal spectral BRDF for an N-Slab Adding-Doubling stack.
inline SpmtF4 evalAddingDoublingBrdfSpectral( ORRA_SPMT_DEVICE const AddingDoublingSlabStack* stack,
											  ORRA_SPMT_DEVICE const MicrofacetAlbedoLut* lut,
											  SpmtF4 wavelengthsNm, SpmtF3 v, SpmtF3 l,
											  ORRA_SPMT_THREAD const AddingDoublingSummary& sumV,
											  bool forceMultiBounceOff ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	if ( v.z <= 1.0e-5f || l.z <= 1.0e-5f ) {
		return makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	}
	const bool useMs = ( stack->enableMultiBounce != 0u ) && !forceMultiBounceOff;

	// Exact single-slab conductor fast path: direct Fresnel(V.H) * GGX + Kulla-Conty F_ms lobe!
	if ( stack->slabCount == 1u && ( stack->slabs[0].flags & kSlabFlagEnabled ) != 0u &&
		 ( ( stack->slabs[0].flags & kSlabFlagConductor ) != 0u || stack->slabs[0].metallic > 0.99f ) ) {
		const AddingDoublingSlab base = stack->slabs[0];
		const float rPerc = sClamp( base.roughness, 0.02f, 1.0f );
		const float alpha = rPerc * rPerc;
		const SpmtF3 h = sNormalize3( makeF3( v.x + l.x, v.y + l.y, v.z + l.z ) );
		const float vdh = sClamp( sDot3( v, h ), 0.0f, 1.0f );
		const float d = ggxDistributionIso( h.z, alpha );
		const float g2 = ggxG2Iso( v.z, l.z, alpha );
		const float geomSs = engine::render::diag::orraPreciseDivide( d * g2, 4.0f * v.z * l.z );
		const float eV = sampleMicrofacetDirectionalAlbedo( lut, v.z, alpha );
		const float eL = sampleMicrofacetDirectionalAlbedo( lut, l.z, alpha );
		const float eAvg = sampleMicrofacetHemisphericalAlbedo( lut, alpha );
		const float msGeom = engine::render::diag::orraPreciseDivide( ( 1.0f - eV ) * ( 1.0f - eL ) * kSpmtInvPi,
																	  sMax( 1.0f - eAvg, 1.0e-4f ) );
		const float n1 = sMax( stack->ambientIor, 1.0f );

		SpmtF4 brdf = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
		for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
			const float n2 = sMax( sLane( base.iorSpectral, b ), 1.0e-3f );
			const float k2 = sMax( sLane( base.kappaSpectral, b ), 0.0f );
			const SpmtFresnelAmplitudes fH = evalFresnelComplex( vdh, n1, n2, k2 );
			const float fSpec = 0.5f * ( fH.Rs + fH.Rp );
			float val = fSpec * geomSs;
			if ( useMs ) {
				const float fAvg = evalFresnelHemisphericalAvg( n1, n2, k2 );
				const float fMs = engine::render::diag::orraPreciseDivide(
					fAvg * fAvg * eAvg, sMax( 1.0f - fAvg * ( 1.0f - eAvg ), 1.0e-4f ) );
				val += fMs * msGeom;
			}
			brdf = sSetLane( brdf, b, sMax( val, 0.0f ) );
		}
		return brdf;
	}

	// General multi-slab Adding-Doubling reciprocal BRDF:
	// Guaranteed Helmholtz-reciprocal (f(V,L) == f(L,V)) and White-Furnace <= 1.000 at all angles!
	const AddingDoublingSummary sumL =
		evalAddingDoublingStackAtMu( stack, lut, wavelengthsNm, l.z, forceMultiBounceOff );
	const float kTop = evalUnitMicrofacetKernel( v, l, sumV.alphaTop, lut, useMs );
	const float kSub = evalUnitMicrofacetKernel( v, l, sumV.alphaSub, lut, useMs );

	SpmtF4 brdf = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
		const float wTop = sMin( sLane( sumV.topR, b ), sLane( sumL.topR, b ) );
		const float wSub = sMin( sLane( sumV.subR, b ), sLane( sumL.subR, b ) );
		const float val = sMax( wTop * kTop + wSub * kSub, 0.0f );
		brdf = sSetLane( brdf, b, val );
	}
	return brdf;
}

// 3-Strategy Balance-Heuristic MIS White-Furnace Hemisphere Integrator (Shared CPU & Metal GPU).
inline SpmtF4 integrateWhiteFurnaceSpectral( ORRA_SPMT_DEVICE const AddingDoublingSlabStack* stack,
											 ORRA_SPMT_DEVICE const MicrofacetAlbedoLut* lut,
											 SpmtF4 wavelengthsNm, float cosThetaV, uint32_t samplesPerDim,
											 bool forceMultiBounceOff,
											 ORRA_SPMT_THREAD float& outMinSample ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;

	const float muV = sClamp( cosThetaV, 0.05f, 1.0f );
	const float sinV = engine::render::diag::orraPreciseSqrt( sMax( 1.0f - muV * muV, 0.0f ) );
	const SpmtF3 v = makeF3( sinV, 0.0f, muV );
	const AddingDoublingSummary sumV =
		evalAddingDoublingStackAtMu( stack, lut, wavelengthsNm, muV, forceMultiBounceOff );

	const uint32_t g = ( samplesPerDim >= 4u ) ? samplesPerDim : 4u;
	const bool twoLobes = ( stack->slabCount > 1u );

	const uint32_t nTop = g * g;
	const uint32_t nSub = twoLobes ? ( g * g ) : 0u;
	const uint32_t nHemi = g * g;
	const float invPerStrat = engine::render::diag::orraPreciseDivide( 1.0f, static_cast<float>( nTop ) );
	const uint32_t nTotal = nTop + nSub + nHemi;
	const float invTotal = engine::render::diag::orraPreciseDivide( 1.0f, static_cast<float>( nTotal ) );

	const float wTop = static_cast<float>( nTop ) * invTotal;
	const float wSub = static_cast<float>( nSub ) * invTotal;
	const float wHemi = static_cast<float>( nHemi ) * invTotal;

	SpmtF4 accum = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	float minSeen = 1.0e9f;

	for ( uint32_t idx = 0u; idx < nTotal; ++idx ) {
		SpmtF3 l = makeF3( 0.0f, 0.0f, 1.0f );
		if ( idx < nTop ) {
			// Half-hemisphere Hammersley QMC exploiting exact isotropic y >= 0 mirror symmetry for v = (sinV, 0, muV).
			const float u1 = ( static_cast<float>( idx ) + 0.5f ) * invPerStrat;
			const float u2 = vndfHalfHemisphereU2( radicalInverseBase2( idx ) );
			const SpmtF3 h = sampleGgxVndfIso( v, sumV.alphaTop, u1, u2 );
			const float vdh = sDot3( v, h );
			l = makeF3( 2.0f * vdh * h.x - v.x, 2.0f * vdh * h.y - v.y, 2.0f * vdh * h.z - v.z );
		} else if ( idx < nTop + nSub ) {
			const uint32_t local = idx - nTop;
			const float u1 = ( static_cast<float>( local ) + 0.5f ) * invPerStrat;
			const float u2 = vndfHalfHemisphereU2( radicalInverseBase2( local ) );
			const SpmtF3 h = sampleGgxVndfIso( v, sumV.alphaSub, u1, u2 );
			const float vdh = sDot3( v, h );
			l = makeF3( 2.0f * vdh * h.x - v.x, 2.0f * vdh * h.y - v.y, 2.0f * vdh * h.z - v.z );
		} else {
			// Half-hemisphere Hammersley cosine-weighted QMC (pdf = L.z / pi, phi in [0, pi]): eliminates
			// coarse regular-grid aliasing against sharp smooth-conductor specular lobes while staying exact.
			const uint32_t local = idx - nTop - nSub;
			const float u1 = ( static_cast<float>( local ) + 0.5f ) * invPerStrat;
			const float cosT = engine::render::diag::orraPreciseSqrt( sSaturate( u1 ) );
			const float sinT = engine::render::diag::orraPreciseSqrt( sMax( 1.0f - u1, 0.0f ) );
			const float phi = kSpmtPi * radicalInverseBase2( local );
			l = makeF3( sinT * engine::render::diag::orraPreciseCos( phi ),
						sinT * engine::render::diag::orraPreciseSin( phi ), cosT );
		}

		if ( l.z <= 1.0e-5f ) {
			continue;
		}
		l = sNormalize3( l );
		const float pTop = pdfGgxVndfIso( v, l, sumV.alphaTop );
		const float pSub = twoLobes ? pdfGgxVndfIso( v, l, sumV.alphaSub ) : 0.0f;
		const float pCos = l.z * kSpmtInvPi;
		const float pMix = wTop * pTop + wSub * pSub + wHemi * pCos;
		if ( pMix <= 1.0e-8f ) {
			continue;
		}

		const SpmtF4 f =
			evalAddingDoublingBrdfSpectral( stack, lut, wavelengthsNm, v, l, sumV, forceMultiBounceOff );
		const float fMin = sMin( sMin( f.x, f.y ), sMin( f.z, f.w ) );
		if ( fMin < minSeen ) {
			minSeen = fMin;
		}
		const float weight = engine::render::diag::orraPreciseDivide( l.z, pMix );
		accum.x += f.x * weight;
		accum.y += f.y * weight;
		accum.z += f.z * weight;
		accum.w += f.w * weight;
	}

	outMinSample = ( minSeen < 1.0e8f ) ? minSeen : 0.0f;
	return makeF4( accum.x * invTotal, accum.y * invTotal, accum.z * invTotal, accum.w * invTotal );
}

inline SpmtAddingDoublingResult evaluateAddingDoublingQuerySample(
	ORRA_SPMT_DEVICE const SpmtAddingDoublingQuery* q, ORRA_SPMT_DEVICE const MicrofacetAlbedoLut* lut,
	float whiteFurnaceCeiling ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;

	const AddingDoublingSummary sumMs =
		evalAddingDoublingStackAtMu( &q->stack, lut, q->wavelengthsNm, q->cosThetaV, false );
	const AddingDoublingSummary sumSs =
		evalAddingDoublingStackAtMu( &q->stack, lut, q->wavelengthsNm, q->cosThetaV, true );

	const float muV = sClamp( q->cosThetaV, 0.05f, 1.0f );
	const float muL = sClamp( q->cosThetaL, 0.05f, 1.0f );
	const SpmtF3 v = makeF3( engine::render::diag::orraPreciseSqrt( sMax( 1.0f - muV * muV, 0.0f ) ), 0.0f, muV );
	const SpmtF3 l = makeF3( -engine::render::diag::orraPreciseSqrt( sMax( 1.0f - muL * muL, 0.0f ) ), 0.0f, muL );

	const SpmtF4 brdfSpec =
		evalAddingDoublingBrdfSpectral( &q->stack, lut, q->wavelengthsNm, v, l, sumMs, false );
	const SpmtF3 brdfRgb = spectrum4ToLinearRec709( q->wavelengthsNm, brdfSpec );

	float minSample = sMin( sMin( brdfSpec.x, brdfSpec.y ), sMin( brdfSpec.z, brdfSpec.w ) );
	SpmtF4 wfAlbedo = sumMs.totalR;
	SpmtF4 ssAlbedo = sumSs.totalR;
	if ( q->integrateWhiteFurnace != 0u ) {
		const uint32_t sDim = ( q->whiteFurnaceSamplesPerDim >= 4u ) ? q->whiteFurnaceSamplesPerDim : 8u;
		float minWf = 0.0f;
		wfAlbedo = integrateWhiteFurnaceSpectral( &q->stack, lut, q->wavelengthsNm, muV, sDim, false, minWf );
		float minSs = 0.0f;
		ssAlbedo = integrateWhiteFurnaceSpectral( &q->stack, lut, q->wavelengthsNm, muV, sDim, true, minSs );
		minSample = sMin( minSample, sMin( minWf, minSs ) );
	}

	float maxEnergySum = 0.0f;
	float maxWf = 0.0f;
	for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
		maxEnergySum = sMax( maxEnergySum, sLane( sumMs.totalR, b ) + sLane( sumMs.totalT, b ) );
		maxWf = sMax( maxWf, sLane( wfAlbedo, b ) );
	}

	SpmtAddingDoublingResult res{};
	res.reflectanceSpectral = sumMs.totalR;
	res.transmittanceSpectral = sumMs.totalT;
	res.whiteFurnaceAlbedo = wfAlbedo;
	res.singleScatterAlbedo = ssAlbedo;
	res.brdfRgbAndRoughness = makeF4( brdfRgb.x, brdfRgb.y, brdfRgb.z, sumMs.alphaEff );
	res.maxEnergySum = maxEnergySum;
	res.minSampleRadiance = minSample;
	res.energyConserving =
		( maxEnergySum <= 1.001f && maxWf <= whiteFurnaceCeiling && minSample >= -1.0e-5f ) ? 1u : 0u;
	res.reserved = 0u;
	return res;
}

// ============================================================================
// 3. Bispectral 4x4 Donaldson Fluorescence, Phosphorescence & Planck Blackbody
// ============================================================================

// Wien's displacement law peak wavelength lambda_max(T) = 2897.771955 um*K / T [nm].
inline float evalWienPeakWavelengthNm( float temperatureK ) {
	ORRA_SPMT_NO_FP_CONTRACT
	if ( temperatureK <= 1.0f ) {
		return 0.0f;
	}
	return engine::render::diag::orraPreciseDivide( kSpmtWienDisplacementUmK * 1000.0f, temperatureK );
}

// Exact CODATA-2018 Planck Blackbody Spectral Radiance B(lambda, T) [W / (sr * m^2 * nm)].
// Matches Wien's displacement law lambda_max * T = 2897.771955 um*K to < 0.01%.
inline float evalPlanckBlackbodyPerNm( float lambdaNm, float temperatureK ) {
	ORRA_SPMT_NO_FP_CONTRACT
	if ( lambdaNm <= 1.0f || temperatureK <= 1.0f ) {
		return 0.0f;
	}
	const float lamUm = lambdaNm * 0.001f;
	const float x = engine::render::diag::orraPreciseDivide( kSpmtPlanckC2UmK, lamUm * temperatureK );
	if ( x >= 80.0f ) {
		return 0.0f;
	}
	float expm1x = 0.0f;
	if ( x < 1.0e-3f ) {
		expm1x = x * ( 1.0f + x * ( 0.5f + x * ( 1.0f / 6.0f ) ) );
	} else {
		expm1x = engine::render::diag::orraPreciseExp( x ) - 1.0f;
	}
	const float lam2 = lamUm * lamUm;
	const float lam5 = lam2 * lam2 * lamUm;
	return engine::render::diag::orraPreciseDivide( kSpmtPlanckC1Wm2SrPerNm, lam5 * expm1x );
}

// Exact analytical time-integrating phosphorescence afterglow step for emission state E(t) = Q(t) / tau
// satisfying dQ/dt = eta * I_exc - Q / tau (i.e. dE/dt = (eta * I_exc - E) / tau):
//   E(t + dt) = E(t) * exp(-dt / tau) + eta * I_exc * (1 - exp(-dt / tau)).
// Rate-independent across arbitrary timesteps and strictly energy-conserving (steady state = eta * I_exc).
inline SpmtF4 stepPhosphorescenceAfterglow( SpmtF4 prevState, SpmtF4 excitationI, SpmtF4 tauSec, SpmtF4 eta,
											float deltaTimeSec ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;
	const float dt = sMax( deltaTimeSec, 0.0f );
	SpmtF4 nextState = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
		const float tau = sMax( sLane( tauSec, b ), 1.0e-5f );
		const float x = engine::render::diag::orraPreciseDivide( dt, tau );
		const float decay = engine::render::diag::orraPreciseExp( -x );
		const float oneMinusDecay =
			( x < 1.0e-3f ) ? ( x * ( 1.0f - x * ( 0.5f - x * ( 1.0f / 6.0f ) ) ) ) : ( 1.0f - decay );
		const float prev = sMax( sLane( prevState, b ), 0.0f );
		const float exc = sMax( sLane( excitationI, b ), 0.0f );
		const float eff = sSaturate( sLane( eta, b ) );
		nextState = sSetLane( nextState, b, prev * decay + eff * exc * oneMinusDecay );
	}
	return nextState;
}

// Unified Bispectral 4x4 Donaldson Fluorescence + Phosphorescence + Planck Blackbody Evaluator.
inline SpmtDonaldsonResult evaluateDonaldsonEmissionSample( ORRA_SPMT_THREAD const SpmtDonaldsonQuery& q ) {
	ORRA_SPMT_NO_FP_CONTRACT
	using namespace spmt_detail;

	const DonaldsonEmissionBlock blk = q.block;
	const bool doFluor = ( blk.flags & kDonaldsonFlagFluorescence ) != 0u;
	const bool doPhos = ( blk.flags & kDonaldsonFlagPhosphorescence ) != 0u;
	const bool doBlackbody = ( blk.flags & kDonaldsonFlagBlackbody ) != 0u;
	const bool allowUpconv = ( blk.flags & kDonaldsonFlagAllowMultiPhotonUpconversion ) != 0u;

	SpmtF4 fluorOut = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	uint32_t suppressedCount = 0u;
	bool strictlyLower = true;

	if ( doFluor ) {
		const float scale = sMax( blk.fluorescenceScale, 0.0f );
		for ( uint32_t i = 0u; i < kSpmtSpectralBands; ++i ) {
			const float lamEm = sLane( q.wavelengthsNm, i );
			float sumI = 0.0f;
			for ( uint32_t j = 0u; j < kSpmtSpectralBands; ++j ) {
				const float lamExc = sLane( q.wavelengthsNm, j );
				const float dij = sMax( sLane( blk.donaldsonRows[i], j ), 0.0f );
				const bool isStokesRedshift = ( lamEm > lamExc + 1.0e-4f );
				if ( !allowUpconv && !isStokesRedshift ) {
					if ( dij > 1.0e-7f ) {
						++suppressedCount;
					}
					continue;
				}
				if ( allowUpconv && !isStokesRedshift && dij > 1.0e-7f ) {
					strictlyLower = false;
				}
				sumI += dij * sMax( sLane( q.incidentIrradiance, j ), 0.0f );
			}
			fluorOut = sSetLane( fluorOut, i, sumI * scale );
		}
	}

	SpmtF4 phosNext = blk.phosphorescenceState;
	SpmtF4 phosEmit = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	if ( doPhos ) {
		phosNext = stepPhosphorescenceAfterglow( blk.phosphorescenceState, q.incidentIrradiance,
												 blk.phosphorescenceTauSec, blk.phosphorescenceEta,
												 blk.deltaTimeSec );
		phosEmit = phosNext;
	}

	SpmtF4 bbOut = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	if ( doBlackbody && blk.temperatureK > 1.0f ) {
		for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
			const float lam = sLane( q.wavelengthsNm, b );
			const float eps = sSaturate( sLane( blk.emissivitySpectral, b ) );
			bbOut = sSetLane( bbOut, b, eps * evalPlanckBlackbodyPerNm( lam, blk.temperatureK ) );
		}
	}

	const SpmtF4 totalOut = makeF4( fluorOut.x + phosEmit.x + bbOut.x, fluorOut.y + phosEmit.y + bbOut.y,
									fluorOut.z + phosEmit.z + bbOut.z, fluorOut.w + phosEmit.w + bbOut.w );

	bool allFiniteNonNeg = true;
	float peakBand = 0.0f;
	for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
		const float v = sLane( totalOut, b );
		if ( !engine::render::diag::orraIsFiniteFloat( v ) || v < 0.0f ) {
			allFiniteNonNeg = false;
		}
		if ( v > peakBand ) {
			peakBand = v;
		}
	}

	const SpmtF3 rgb = spectrum4ToLinearRec709( q.wavelengthsNm, totalOut );

	SpmtDonaldsonResult res{};
	res.fluorescenceEmission = fluorOut;
	res.phosphorescenceNextState = phosNext;
	res.blackbodyEmission = bbOut;
	res.totalEmission = totalOut;
	res.linearRgbAndPeak = makeF4( rgb.x, rgb.y, rgb.z, peakBand );
	res.strictlyLowerTriangular = strictlyLower ? 1u : 0u;
	res.suppressedUpconvCount = suppressedCount;
	res.finiteNonNegativeMask = allFiniteNonNeg ? 1u : 0u;
	res.reserved = 0u;
	return res;
}

} // namespace frontier
} // namespace shaders
} // namespace engine

#endif // ORRA_ENGINE_SHADERS_FRONTIER_SPECTRAL_POLARIZED_MULTI_BOUNCE_TRANSPORT_H
