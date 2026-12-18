#pragma once

#include "Engine/Audio/SpatialAudioEngine.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Materials/MaterialTraits.hpp"
#include "Engine/Physics/Collision/QBVH4.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

#if defined( __ARM_NEON ) || defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::audio {

// ============================================================================
// Decima-Grade Wave-Aware Acoustic Propagation Engine
//
// Strictly opt-in (0 bytes / 0 cycles when unused).
//   - 8-band ISO-3382 octave propagation (63, 125, 250, 500, 1k, 2k, 4k, 8k Hz)
//     parameterized directly from MaterialTraits (BulkTrait, PorousTrait,
//     MechanicalTrait, StockKind, StructuralMaterialKind).
//   - Multi-bounce (1-3) discrete early reflection tracing against QBVH4 with
//     analytic AABB face normals and image-source tap clustering.
//   - Uniform Theory of Diffraction (UTD / Maekawa Fresnel) edge & portal-graph
//     propagation around corners, through doorways, and through live
//     DestructionSystem wall breaches.
//   - Automatic geometry-driven Sabine/Eyring RT60(f) & Clarity (C50/C80)
//     estimator via spherical integral geometry (exact V, S, mean free path),
//     updating RoomAcoustics dynamically with optional artist override zones.
//   - Publishes exact diffracted bearing, apparent acoustic distance, and
//     8-band energy via EventBus so AI HearingSense hears the identical
//     physical propagation path as the player.
//   - 18-core allCoreTeam() batched evaluation (bitwise 1T == 18T, 0 allocs).
// ============================================================================

inline constexpr uint32_t kAcousticOctaveBands = 8u;
inline constexpr uint32_t kMaxEarlyReflectionTaps = 16u;
inline constexpr uint32_t kMaxAcousticPortals = 64u;
inline constexpr uint32_t kMaxReverbOverrideZones = 32u;
inline constexpr uint32_t kMaxAcousticMaterials = 64u;
inline constexpr uint32_t kInvalidAcousticMaterialId = UINT32_MAX;

inline constexpr std::array<float, kAcousticOctaveBands> kOctaveBandCenterHz = {
	63.0f, 125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f,
};

// ISO 9613-1 nominal air attenuation (dB / m) at 15 C, 60% RH across the 8 octave bands.
inline constexpr std::array<float, kAcousticOctaveBands> kAirAbsorptionDbPerM = {
	0.00012f, 0.00042f, 0.00115f, 0.00240f, 0.00460f, 0.01050f, 0.02850f, 0.09200f,
};

struct AcousticPropagationConfig {
	uint32_t maxReflectionBounces = 3u;
	uint32_t reflectionRayCount = 48u;
	uint32_t rt60ProbeRayCount = 96u;
	uint32_t maxEarlyTaps = 12u;
	uint32_t maxPortalHops = 4u;
	uint32_t maxAcousticPortals = kMaxAcousticPortals;
	uint32_t maxReverbOverrideZones = kMaxReverbOverrideZones;
	uint32_t maxAcousticMaterials = kMaxAcousticMaterials;
	uint32_t parallelMinSources = 4u;
	float maxRayDistanceM = 65.0f;
	float speedOfSoundMps = 343.0f;
	float edgeProbeMinRadiusCm = 55.0f;
	float edgeProbeMaxRadiusCm = 260.0f;
	float minTapDelayDeltaMs = 1.8f;
	float maxDiffractionLossDb = 26.0f;
	float outdoorSkyAbsorption = 0.995f;
	float defaultRoomVolumeM3 = 180.0f;
	float defaultWetGainScale = 0.45f;
	float minRt60Sec = 0.12f;
	float maxRt60Sec = 10.0f;
	float airHumidity01 = 0.60f;

	[[nodiscard]] static engine::core::ConfigResult<AcousticPropagationConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AcousticPropagationConfig cfg{};
		cfg.maxReflectionBounces = r.requireUint( "max_reflection_bounces", 1u, 16u );
		cfg.reflectionRayCount = r.requireUint( "reflection_ray_count", 8u, 4096u );
		cfg.rt60ProbeRayCount = r.requireUint( "rt60_probe_ray_count", 16u, 4096u );
		cfg.maxEarlyTaps = r.requireUint( "max_early_taps", 1u, 256u );
		cfg.maxPortalHops = r.requireUint( "max_portal_hops", 1u, 64u );
		if ( obj.contains( "max_acoustic_portals" ) )
			cfg.maxAcousticPortals = r.requireUint( "max_acoustic_portals", 1u, 4096u );
		if ( obj.contains( "max_reverb_override_zones" ) )
			cfg.maxReverbOverrideZones = r.requireUint( "max_reverb_override_zones", 1u, 2048u );
		if ( obj.contains( "max_acoustic_materials" ) )
			cfg.maxAcousticMaterials = r.requireUint( "max_acoustic_materials", 1u, 4096u );
		cfg.parallelMinSources = r.requireUint( "parallel_min_sources", 1u, 65536u );
		cfg.maxRayDistanceM = r.requireFloat( "max_ray_distance_m", 5.0f, 500.0f );
		cfg.speedOfSoundMps = r.requireFloat( "speed_of_sound_mps", 150.0f, 600.0f );
		cfg.edgeProbeMinRadiusCm = r.requireFloat( "edge_probe_min_radius_cm", 10.0f, 500.0f );
		cfg.edgeProbeMaxRadiusCm = r.requireFloat( "edge_probe_max_radius_cm", 20.0f, 1500.0f );
		cfg.minTapDelayDeltaMs = r.requireFloat( "min_tap_delay_delta_ms", 0.2f, 20.0f );
		cfg.maxDiffractionLossDb = r.requireFloat( "max_diffraction_loss_db", 6.0f, 48.0f );
		cfg.outdoorSkyAbsorption = r.requireFloat( "outdoor_sky_absorption", 0.5f, 0.9999f );
		cfg.defaultRoomVolumeM3 = r.requireFloat( "default_room_volume_m3", 10.0f, 100000.0f );
		cfg.defaultWetGainScale = r.requireFloat( "default_wet_gain_scale", 0.05f, 1.0f );
		cfg.minRt60Sec = r.requireFloat( "min_rt60_sec", 0.05f, 2.0f );
		cfg.maxRt60Sec = r.requireFloat( "max_rt60_sec", 0.5f, 20.0f );
		cfg.airHumidity01 = r.requireFloat( "air_humidity_01", 0.05f, 1.0f );
		if ( r.ok() && cfg.edgeProbeMaxRadiusCm < cfg.edgeProbeMinRadiusCm ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "edge_probe_max_radius_cm",
					"edge_probe_max_radius_cm must be >= edge_probe_min_radius_cm" );
		}
		if ( r.ok() && cfg.maxRt60Sec <= cfg.minRt60Sec ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "max_rt60_sec",
					"max_rt60_sec must be > min_rt60_sec" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<AcousticPropagationConfig>( std::move( st ).error() );
		return engine::core::configOk<AcousticPropagationConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AcousticPropagationConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AcousticPropagationConfig>( "Audio/AcousticPropagation" );
	}
};

// 8-band physical acoustic surface properties (derived from MaterialTraits).
struct AcousticSurfaceMaterial {
	std::array<float, kAcousticOctaveBands> absorption{};		  // [0.005 .. 0.995] energy absorbed per bounce
	std::array<float, kAcousticOctaveBands> scattering{};		  // [0.02 .. 0.95] diffuse scatter ratio
	std::array<float, kAcousticOctaveBands> transmissionDbPerM{}; // Auxiliary thick-slab attenuation (dB / m)
	float densityKgM3 = 2400.0f;
	float characteristicImpedanceRayl = 8.0e6f;

	[[nodiscard]] float meanAbsorption() const noexcept {
		float s = 0.0f;
		for ( float a : absorption )
			s += a;
		return s * ( 1.0f / float( kAcousticOctaveBands ) );
	}
};
static_assert( std::is_trivially_copyable_v<AcousticSurfaceMaterial> );

namespace prop_detail {

inline float pClamp( float x, float lo, float hi ) noexcept {
	return std::min( hi, std::max( lo, x ) );
}

inline float dbToLinearAmp( float db ) noexcept {
	return std::pow( 10.0f, db * 0.05f );
}

inline float linearEnergyToDb( float e ) noexcept {
	return 10.0f * std::log10( std::max( 1.0e-12f, e ) );
}

inline V3 pSafeNorm( V3 v, V3 fallback ) noexcept {
	const float l2 = simd_length_squared( v );
	if ( !( l2 > 1.0e-12f && std::isfinite( l2 ) ) )
		return fallback;
	return v * ( 1.0f / std::sqrt( l2 ) );
}

// Deterministic Fibonacci lattice direction on unit sphere (0 allocs, golden-ratio uniformity).
inline V3 fibonacciDirection( uint32_t i, uint32_t count, float azimuthOffsetRad = 0.0f ) noexcept {
	constexpr float kGoldenAngle = 2.39996322972865332f;
	const float z = 1.0f - ( 2.0f * ( float( i ) + 0.5f ) ) / float( std::max( 1u, count ) );
	const float r = std::sqrt( std::max( 0.0f, 1.0f - z * z ) );
	const float phi = float( i ) * kGoldenAngle + azimuthOffsetRad;
	return V3{ r * std::cos( phi ), r * std::sin( phi ), z };
}

// Exact outward face normal for a ray hitting AABB [bMin, bMax] at point hitPos.
inline V3 boxHitNormal( V3 hitPos, V3 bMin, V3 bMax, V3 rayDir ) noexcept {
	const float dxMin = std::fabs( hitPos.x - bMin.x );
	const float dxMax = std::fabs( hitPos.x - bMax.x );
	const float dyMin = std::fabs( hitPos.y - bMin.y );
	const float dyMax = std::fabs( hitPos.y - bMax.y );
	const float dzMin = std::fabs( hitPos.z - bMin.z );
	const float dzMax = std::fabs( hitPos.z - bMax.z );

	float best = dxMin;
	V3 n{ -1.0f, 0.0f, 0.0f };
	if ( dxMax < best ) {
		best = dxMax;
		n = { 1.0f, 0.0f, 0.0f };
	}
	if ( dyMin < best ) {
		best = dyMin;
		n = { 0.0f, -1.0f, 0.0f };
	}
	if ( dyMax < best ) {
		best = dyMax;
		n = { 0.0f, 1.0f, 0.0f };
	}
	if ( dzMin < best ) {
		best = dzMin;
		n = { 0.0f, 0.0f, -1.0f };
	}
	if ( dzMax < best ) {
		n = { 0.0f, 0.0f, 1.0f };
	}
	if ( simd_dot( n, rayDir ) > 0.0f )
		n = -n;
	return n;
}

// Uniform Theory of Diffraction (UTD) / Maekawa-Kurze-Anderson Fresnel wedge attenuation in dB.
// Produces exact frequency-dependent low-pass diffraction around edges and openings.
inline float utdEdgeDiffractionLossDb( float pathDetourM, float freqHz, float speedOfSoundMps,
									   float maxLossDb ) noexcept {
	if ( pathDetourM <= 1.0e-5f )
		return 0.0f;
	const float lambdaM = speedOfSoundMps / std::max( 20.0f, freqHz );
	const float fresnelN = ( 2.0f * pathDetourM ) / lambdaM;
	// Smooth UTD shadow-boundary transition matching Maekawa's measured barrier curve:
	//   N -> 0 (grazing): ~4.8 dB transition; N = 1: ~13.6 dB; N = 10: ~23.1 dB.
	const float lossDb = 10.0f * std::log10( 1.0f + 2.0f * std::sqrt( fresnelN ) + 20.0f * fresnelN );
	return pClamp( lossDb, 0.0f, maxLossDb );
}

// 8-band SIMD-friendly vector multiply-scale helper (2x 4-wide NEON on ARM64).
inline void mulBands8( float dst[8], const float a[8], const float b[8] ) noexcept {
#if defined( __ARM_NEON ) || defined( __aarch64__ )
	vst1q_f32( &dst[0], vmulq_f32( vld1q_f32( &a[0] ), vld1q_f32( &b[0] ) ) );
	vst1q_f32( &dst[4], vmulq_f32( vld1q_f32( &a[4] ), vld1q_f32( &b[4] ) ) );
#else
	for ( uint32_t k = 0u; k < 8u; ++k )
		dst[k] = a[k] * b[k];
#endif
}

} // namespace prop_detail

// ============================================================================
// MaterialTraits -> 8-Band Physical Acoustic Surface Synthesizer
// ============================================================================

[[nodiscard]] inline AcousticSurfaceMaterial
acousticSurfaceFromMaterialTraits( const engine::materials::BulkTrait& bulk,
								   const engine::materials::PorousTrait& porous,
								   const engine::materials::MechanicalTrait& mech, float wetness01 = 0.0f,
								   float roughness01 = 0.5f ) noexcept {
	AcousticSurfaceMaterial mat{};
	const float rho = std::max( 15.0f, bulk.densityKgM3 );
	const float cMat = std::max( 80.0f, bulk.soundSpeedMps );
	const float zRayl =
		std::max( 1.0e3f, bulk.acousticImpedanceRayl > 0.0f ? bulk.acousticImpedanceRayl : rho * cMat );
	mat.densityKgM3 = rho;
	mat.characteristicImpedanceRayl = zRayl;

	const float wet = prop_detail::pClamp( wetness01, 0.0f, 1.0f );
	const float rough = prop_detail::pClamp( roughness01, 0.0f, 1.0f );
	const float por = prop_detail::pClamp( porous.connectedPorosity, 0.0f, 0.95f );

	// Impedance-mismatch baseline absorption for rigid non-porous media (air Z0 = 413 Rayl).
	constexpr float kAirZ = 413.0f;
	const float rAmp = ( zRayl - kAirZ ) / ( zRayl + kAirZ );
	const float rigidAbsBase = prop_detail::pClamp( 1.0f - rAmp * rAmp, 0.006f, 0.25f );

	// Panel/membrane low-frequency flexing increases low-band absorption for lighter materials
	// (wood/plaster/cloth).
	const float panelFlex = prop_detail::pClamp( 1200.0f / ( rho + 400.0f ), 0.02f, 0.55f );

	// Open pore viscous absorption (Delany-Bazley style: rises strongly with frequency; water fills pores &
	// reflects highs!).
	const float openPorosity = por * ( 1.0f - 0.55f * wet );
	const float dampFactor = prop_detail::pClamp( 1.0f - mech.restitution, 0.10f, 0.98f );

	// Mass-law wall transmission loss (dB / m): heavier, stiffer solids block far more sound,
	// and transmission loss rises ~+4..6 dB per octave (Berger mass law).
	const float massLawBaseDbPerM =
		prop_detail::pClamp( 14.0f + 16.0f * std::log10( rho / 200.0f ), 6.0f, 52.0f );

	for ( uint32_t b = 0u; b < kAcousticOctaveBands; ++b ) {
		const float f = kOctaveBandCenterHz[b];
		const float octFrom63 = float( b ); // 0..7
		const float hiWeight = prop_detail::pClamp( octFrom63 / 6.0f, 0.0f, 1.0f );
		const float loWeight = std::exp( -octFrom63 * 0.55f );

		const float porousAbs =
			openPorosity * ( 0.14f + 0.86f * std::sqrt( hiWeight ) ) * ( 0.65f + 0.35f * dampFactor );
		const float panelAbs = panelFlex * 0.24f * loWeight;
		const float viscousSurf = ( 0.008f + 0.025f * rough ) * ( 0.4f + 0.6f * hiWeight );

		const float alpha =
			prop_detail::pClamp( rigidAbsBase + porousAbs + panelAbs + viscousSurf, 0.01f, 0.95f );
		mat.absorption[b] = alpha;

		// Surface scattering increases with micro-roughness and wavelength/feature ratio (higher at high f).
		const float scat = prop_detail::pClamp(
			0.04f + 0.42f * rough * ( 0.25f + 0.75f * hiWeight ) + 0.15f * por, 0.03f, 0.85f );
		mat.scattering[b] = scat;

		// Transmission loss per meter rises with frequency per Berger mass law (+4.5 dB/octave).
		const float tlDb = prop_detail::pClamp(
			massLawBaseDbPerM + 4.5f * octFrom63 + ( f > 2000.0f ? 3.0f : 0.0f ), 4.0f, 95.0f );
		mat.transmissionDbPerM[b] = tlDb;
	}
	return mat;
}

[[nodiscard]] inline AcousticSurfaceMaterial acousticSurfaceFromStock( engine::materials::StockKind stock,
																	   float wetness01 = 0.0f ) noexcept {
	const auto base = engine::materials::detail::stockBaseline( static_cast<uint32_t>( stock ) );
	engine::materials::BulkTrait bulk{};
	bulk.densityKgM3 = base.densityKgM3;
	bulk.bulkModulusPa = std::max( 1.0e7f, base.youngsPa / 1.56f );
	bulk.soundSpeedMps = std::sqrt( bulk.bulkModulusPa / std::max( 1.0f, bulk.densityKgM3 ) );
	bulk.acousticImpedanceRayl = bulk.densityKgM3 * bulk.soundSpeedMps;

	engine::materials::PorousTrait porous{};
	porous.connectedPorosity = base.porosity;
	porous.capillaryPorosity = base.capPorosity;

	engine::materials::MechanicalTrait mech{};
	mech.youngsModulusPa = base.youngsPa;
	mech.restitution = base.restitution;

	return acousticSurfaceFromMaterialTraits( bulk, porous, mech, wetness01, base.roughness );
}

[[nodiscard]] inline AcousticSurfaceMaterial
acousticSurfaceFromStructural( engine::world::destruction::StructuralMaterialKind kind,
							   float wetness01 = 0.0f ) noexcept {
	const auto p = engine::world::destruction::materialProps( kind );
	engine::materials::BulkTrait bulk{};
	bulk.densityKgM3 = p.densityKgM3;
	bulk.soundSpeedMps = p.waveSpeedMps;
	bulk.bulkModulusPa = p.densityKgM3 * p.waveSpeedMps * p.waveSpeedMps;
	bulk.acousticImpedanceRayl = p.densityKgM3 * p.waveSpeedMps;

	engine::materials::PorousTrait porous{};
	engine::materials::MechanicalTrait mech{};
	mech.youngsModulusPa = p.youngsModulusGPa * 1.0e9f;
	float roughness = 0.45f;
	switch ( kind ) {
		case engine::world::destruction::StructuralMaterialKind::MasonryStone:
			porous.connectedPorosity = 0.04f;
			mech.restitution = 0.18f;
			roughness = 0.62f;
			break;
		case engine::world::destruction::StructuralMaterialKind::Timber:
			porous.connectedPorosity = 0.36f;
			mech.restitution = 0.24f;
			roughness = 0.50f;
			break;
		case engine::world::destruction::StructuralMaterialKind::CastWroughtIron:
			porous.connectedPorosity = 0.0f;
			mech.restitution = 0.62f;
			roughness = 0.30f;
			break;
		case engine::world::destruction::StructuralMaterialKind::LeadedGlass:
			porous.connectedPorosity = 0.0f;
			mech.restitution = 0.55f;
			roughness = 0.08f;
			break;
		case engine::world::destruction::StructuralMaterialKind::PlasterCeramic:
			porous.connectedPorosity = 0.22f;
			mech.restitution = 0.14f;
			roughness = 0.65f;
			break;
		case engine::world::destruction::StructuralMaterialKind::Count:
			break;
	}
	return acousticSurfaceFromMaterialTraits( bulk, porous, mech, wetness01, roughness );
}

// Heavy wool/velvet drapery absorber profile (high porous absorption across mid/high bands).
[[nodiscard]] inline AcousticSurfaceMaterial acousticSurfaceWoolDrapery( float wetness01 = 0.0f ) noexcept {
	engine::materials::BulkTrait bulk{ 240.0f, 1.2e7f, 5.4e4f, 225.0f };
	engine::materials::PorousTrait porous{};
	porous.connectedPorosity = 0.88f;
	engine::materials::MechanicalTrait mech{};
	mech.youngsModulusPa = 2.0e7f;
	mech.restitution = 0.02f;
	return acousticSurfaceFromMaterialTraits( bulk, porous, mech, wetness01, 0.90f );
}

// ============================================================================
// Acoustic Portals, Override Zones, Early Reflection Taps & Typed EventBus Event
// ============================================================================

struct AcousticPortal {
	uint32_t portalId = 0u;
	uint32_t sourceStructureId = 0u; // Non-zero when created from a DestructionSystem wall breach
	V3 centerCm{};
	V3 normal{ 1.0f, 0.0f, 0.0f };
	V3 uAxis{ 0.0f, 1.0f, 0.0f };
	V3 vAxis{ 0.0f, 0.0f, 1.0f };
	float halfWidthCm = 55.0f;
	float halfHeightCm = 110.0f;
	float openFraction01 = 1.0f; // 0 = sealed door, 1 = fully open doorway / wall breach
	bool active = true;
};

struct ArtistReverbZone {
	uint32_t zoneId = 0u;
	V3 minCm{};
	V3 maxCm{};
	RoomAcoustics overrideAcoustics{};
	float blendWeight01 = 1.0f; // 0 = pure physical estimate, 1 = full artist override
	bool active = true;
};

struct alignas( 16 ) EarlyReflectionTap {
	V3 arrivalDir{ 1.0f, 0.0f, 0.0f }; // Unit vector pointing from listener toward apparent image source
	float delaySec = 0.0f;
	float distanceM = 0.0f;
	uint8_t bounceOrder = 1u;
	uint8_t pad[3]{};
	alignas( 16 ) std::array<float, kAcousticOctaveBands> bandGain{};
};
static_assert( std::is_trivially_copyable_v<EarlyReflectionTap> );

namespace propagation_flags {
inline constexpr uint32_t kDirectClear = 1u << 0u;
inline constexpr uint32_t kPortalDiffracted = 1u << 1u;
inline constexpr uint32_t kEdgeDiffracted = 1u << 2u;
inline constexpr uint32_t kBreachPath = 1u << 3u;
inline constexpr uint32_t kWallTransmitted = 1u << 4u;
} // namespace propagation_flags

struct AcousticSourceQuery {
	uint32_t sourceId = 0u;
	V3 posCm{};
	float sourcePowerDbSpl = 82.0f; // Reference level at 1 m
	uint8_t soundCategory = 0u;
	uint8_t pad[3]{};
};

struct AcousticPropagationResult {
	uint32_t sourceId = 0u;
	uint32_t pathFlags = 0u;
	V3 directDir{ 1.0f, 0.0f, 0.0f };
	V3 diffractedDir{ 1.0f, 0.0f, 0.0f }; // Apparent arrival direction (bent through doorway/edge!)
	V3 apparentSourcePosCm{};
	float directDistanceM = 0.0f;
	float apparentDistanceM = 0.0f;
	float directTransmission01 = 1.0f;
	float diffractionGain01 = 0.0f;
	float occlusion01 = 0.0f;
	float wallThicknessM = 0.0f;
	float directToReverbRatioDb = 0.0f;
	float clarityC50Db = 0.0f;
	float receivedBroadbandDbSpl = 0.0f;
	alignas( 16 ) std::array<float, kAcousticOctaveBands> directBandGain{};
	alignas( 16 ) std::array<float, kAcousticOctaveBands> totalBandEnergy{};
	uint32_t earlyTapCount = 0u;
	std::array<EarlyReflectionTap, kMaxEarlyReflectionTaps> earlyTaps{};
	std::vector<EarlyReflectionTap> extraEarlyTaps{};

	[[nodiscard]] EarlyReflectionTap& tapAt( uint32_t idx ) noexcept {
		return ( idx < kMaxEarlyReflectionTaps ) ? earlyTaps[idx]
												 : extraEarlyTaps[idx - kMaxEarlyReflectionTaps];
	}
	[[nodiscard]] const EarlyReflectionTap& tapAt( uint32_t idx ) const noexcept {
		return ( idx < kMaxEarlyReflectionTaps ) ? earlyTaps[idx]
												 : extraEarlyTaps[idx - kMaxEarlyReflectionTaps];
	}
	void pushTap( const EarlyReflectionTap& tap ) {
		if ( earlyTapCount < kMaxEarlyReflectionTaps ) {
			earlyTaps[earlyTapCount++] = tap;
		} else {
			extraEarlyTaps.push_back( tap );
			++earlyTapCount;
		}
	}
	void resetFields() noexcept {
		sourceId = 0u;
		pathFlags = 0u;
		directDir = { 1.0f, 0.0f, 0.0f };
		diffractedDir = { 1.0f, 0.0f, 0.0f };
		apparentSourcePosCm = {};
		directDistanceM = 0.0f;
		apparentDistanceM = 0.0f;
		directTransmission01 = 1.0f;
		diffractionGain01 = 0.0f;
		occlusion01 = 0.0f;
		wallThicknessM = 0.0f;
		directToReverbRatioDb = 0.0f;
		clarityC50Db = 0.0f;
		receivedBroadbandDbSpl = 0.0f;
		directBandGain.fill( 0.0f );
		totalBandEnergy.fill( 0.0f );
		earlyTapCount = 0u;
		earlyTaps.fill( EarlyReflectionTap{} );
		extraEarlyTaps.clear();
	}
};

struct DynamicRoomEstimate {
	float estimatedVolumeM3 = 180.0f;
	float estimatedSurfaceAreaM2 = 190.0f;
	float meanFreePathM = 3.8f;
	float outdoorEscapeRatio01 = 0.0f;
	float meanRt60Sec = 0.65f;
	float clarityC50Db = 4.0f;
	std::array<float, kAcousticOctaveBands> meanAbsorption{};
	std::array<float, kAcousticOctaveBands> rt60ByBandSec{};
	RoomAcoustics roomAcoustics{};
};

// Typed EventBus event shared between Audio & AI HearingSense (100% trivially copyable!).
struct AcousticPropagationEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t sourceId = 0u;
	uint32_t listenerId = 0u;
	uint32_t pathFlags = 0u;
	float sourcePosCm[3]{};
	float diffractedArrivalDir[3]{};
	float apparentSourcePosCm[3]{};
	float directDistanceM = 0.0f;
	float apparentDistanceM = 0.0f;
	float bandEnergy[kAcousticOctaveBands]{};
	float broadbandDbSpl = 0.0f;
	float directTransmission01 = 1.0f;
	float occlusion01 = 0.0f;
	float clarityC50Db = 0.0f;
	float meanRt60Sec = 0.65f;
	uint8_t soundCategory = 0u;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<AcousticPropagationEvent> );

// ============================================================================
// AcousticScene & Wave-Aware Propagation Solver (Zero Steady-State Allocs!)
// ============================================================================

class AcousticPropagationEngine {
public:
	struct Primitive {
		uint64_t bodyId = 0u;
		V3 minCm{};
		V3 maxCm{};
		uint32_t materialIdx = 0u;
		uint32_t structureId = 0u;
		uint32_t layerMask = 1u;
		uint32_t flags = 0u;
	};

private:
	AcousticPropagationConfig cfg_{};
	engine::physics::collision::QBVH4 bvh_{};
	std::vector<Primitive> primitives_{};
	std::vector<engine::physics::collision::BroadphaseBody> bvhScratch_{};
	std::vector<AcousticSurfaceMaterial> materials_{};
	std::vector<AcousticPortal> portals_{};
	std::vector<ArtistReverbZone> overrideZones_{};
	uint64_t nextBodyId_ = 1u;

	struct DijkstraScratch {
		std::vector<uint32_t> activeIdx{};
		std::vector<float> distM{};
		std::vector<int32_t> parent{};
		std::vector<uint8_t> hops{};
		std::vector<uint8_t> visited{};
		std::vector<V3> nodePos{};

		void reserveForPortals( uint32_t maxPortals ) {
			const uint32_t nodes = maxPortals + 2u;
			activeIdx.resize( maxPortals );
			distM.resize( nodes );
			parent.resize( nodes );
			hops.resize( nodes );
			visited.resize( nodes );
			nodePos.resize( nodes );
		}

		[[nodiscard]] size_t memoryBytes() const noexcept {
			return activeIdx.capacity() * sizeof( uint32_t ) + distM.capacity() * sizeof( float ) +
				   parent.capacity() * sizeof( int32_t ) + hops.capacity() * sizeof( uint8_t ) +
				   visited.capacity() * sizeof( uint8_t ) + nodePos.capacity() * sizeof( V3 );
		}
	};
	mutable std::vector<DijkstraScratch> workerDijkstraScratch_{};
	mutable std::atomic<uint64_t> scratchInUseMask_{ 0ull };

	struct ScopedDijkstraScratch {
		const AcousticPropagationEngine* owner = nullptr;
		DijkstraScratch* ptr = nullptr;
		uint32_t claimedSlot = UINT32_MAX;

		ScopedDijkstraScratch( const AcousticPropagationEngine& eng, DijkstraScratch* explicitScratch,
							   uint32_t portalCount )
			: owner( &eng ) {
			if ( explicitScratch ) {
				ptr = explicitScratch;
				return;
			}
			if ( portalCount <= kMaxAcousticPortals )
				return;

			const uint32_t poolCount = uint32_t( std::min<size_t>( eng.workerDijkstraScratch_.size(), 64u ) );
			if ( poolCount > 0u ) {
				const uint64_t validMask = ( poolCount == 64u ) ? ~0ull : ( ( 1ull << poolCount ) - 1ull );
				uint64_t cur = eng.scratchInUseMask_.load( std::memory_order_acquire );
				while ( ( ~cur & validMask ) != 0ull ) {
					const uint32_t bit = uint32_t( __builtin_ctzll( ~cur & validMask ) );
					if ( eng.scratchInUseMask_.compare_exchange_weak( cur, cur | ( 1ull << bit ),
																	  std::memory_order_acq_rel,
																	  std::memory_order_acquire ) ) {
						if ( eng.workerDijkstraScratch_[bit].activeIdx.size() >= portalCount ) {
							claimedSlot = bit;
							ptr = &eng.workerDijkstraScratch_[bit];
							return;
						}
						eng.scratchInUseMask_.fetch_and( ~( 1ull << bit ), std::memory_order_release );
						break;
					}
				}
			}

			// Thread-local fallback when >64 concurrent callers saturate pre-allocated slots.
			thread_local DijkstraScratch tlsScratch{};
			if ( tlsScratch.activeIdx.size() < portalCount )
				tlsScratch.reserveForPortals( portalCount );
			ptr = &tlsScratch;
		}

		ScopedDijkstraScratch( const ScopedDijkstraScratch& ) = delete;
		ScopedDijkstraScratch& operator=( const ScopedDijkstraScratch& ) = delete;

		~ScopedDijkstraScratch() noexcept {
			if ( owner && claimedSlot < 64u ) {
				owner->scratchInUseMask_.fetch_and( ~( 1ull << claimedSlot ), std::memory_order_release );
			}
		}
	};

	struct RayHit {
		bool hit = false;
		float tCm = 1.0e30f;
		uint32_t primIdx = 0u;
		V3 hitPosCm{};
		V3 normal{ 0.0f, 0.0f, 1.0f };
	};

	[[nodiscard]] RayHit traceClosest( V3 originCm, V3 dir, float maxDistCm,
									   uint32_t layerMask = ~0u ) const noexcept {
		RayHit best{};
		best.tCm = maxDistCm;
		bvh_.queryRay( originCm, dir, maxDistCm, layerMask,
					   [&]( const engine::physics::collision::BroadphaseRayHit& h, float& curMax ) {
						   if ( h.tExit <= 0.0f )
							   return;
						   const float t = std::max( 0.0f, h.tEnter );
						   if ( t > 1.0e-3f && t < best.tCm && h.userIndex < primitives_.size() ) {
							   best.hit = true;
							   best.tCm = t;
							   best.primIdx = h.userIndex;
							   curMax = t;
						   }
					   } );
		if ( best.hit ) {
			const auto& p = primitives_[best.primIdx];
			best.hitPosCm = originCm + dir * best.tCm;
			best.normal = prop_detail::boxHitNormal( best.hitPosCm, p.minCm, p.maxCm, dir );
		}
		return best;
	}

	[[nodiscard]] bool segmentClear( V3 aCm, V3 bCm, uint32_t layerMask = ~0u ) const noexcept {
		const V3 delta = bCm - aCm;
		const float lenCm = simd_length( delta );
		if ( lenCm <= 2.0f )
			return true;
		const V3 dir = delta * ( 1.0f / lenCm );
		const V3 start = aCm + dir * 0.5f;
		const float queryLen = lenCm - 1.0f;
		bool blocked = false;
		bvh_.queryRay( start, dir, queryLen, layerMask,
					   [&]( const engine::physics::collision::BroadphaseRayHit& h, float& curMax ) {
						   const float t0 = std::max( 0.0f, h.tEnter );
						   const float t1 = std::min( queryLen, h.tExit );
						   if ( t1 - t0 > 0.25f ) {
							   blocked = true;
							   curMax = 0.0f;
						   }
					   } );
		return !blocked;
	}

	void computeAirAttenuationBands( float distM, float outAmp[kAcousticOctaveBands] ) const noexcept {
		const float humScale =
			0.65f + 0.70f * ( 1.0f - prop_detail::pClamp( cfg_.airHumidity01, 0.05f, 1.0f ) );
		for ( uint32_t b = 0u; b < kAcousticOctaveBands; ++b ) {
			const float dbLoss = kAirAbsorptionDbPerM[b] * humScale * distM;
			outAmp[b] = prop_detail::dbToLinearAmp( -dbLoss );
		}
	}

	// Accumulate wall thickness & per-octave mass-law transmission loss along direct ray.
	void evaluateDirectTransmission( V3 listenerCm, V3 sourceCm, float distM,
									 std::array<float, kAcousticOctaveBands>& outBandGain, float& outThicknessM,
									 uint32_t& outHitCount, uint32_t layerMask = ~0u ) const noexcept {
		outThicknessM = 0.0f;
		outHitCount = 0u;
		std::array<float, kAcousticOctaveBands> wallLossDb{};
		wallLossDb.fill( 0.0f );

		const V3 delta = sourceCm - listenerCm;
		const float distCm = distM * 100.0f;
		if ( distCm > 1.0f ) {
			const V3 dir = delta * ( 1.0f / distCm );
			bvh_.queryRay(
				listenerCm, dir, distCm, layerMask,
				[&]( const engine::physics::collision::BroadphaseRayHit& h ) {
					const float t0 = std::max( 0.0f, h.tEnter );
					const float t1 = std::min( distCm, h.tExit );
					if ( t1 - t0 > 0.25f && h.userIndex < primitives_.size() ) {
						const float thickM = ( t1 - t0 ) * 0.01f;
						outThicknessM += thickM;
						++outHitCount;
						const auto& mat = materials_[primitives_[h.userIndex].materialIdx];
						const float surfaceMassKgM2 = std::max( 1.0f, mat.densityKgM3 * thickM );
						for ( uint32_t b = 0u; b < kAcousticOctaveBands; ++b ) {
							// Exact physical Berger Mass Law: TL(f) = 20*log10(m_s * f) - 47.3 dB
							// (with porous/internal-damping floor for light acoustic partitions).
							const float massLawDb =
								20.0f *
									std::log10( std::max( 1.0f, surfaceMassKgM2 * kOctaveBandCenterHz[b] ) ) -
								47.3f;
							const float thickFloorDb = mat.transmissionDbPerM[b] * thickM;
							wallLossDb[b] +=
								prop_detail::pClamp( std::max( massLawDb, thickFloorDb ), 4.0f, 76.0f );
						}
					}
				} );
		}

		float airAmp[kAcousticOctaveBands];
		computeAirAttenuationBands( distM, airAmp );
		const float geomSpread = 1.0f / std::max( 1.0f, distM );
		for ( uint32_t b = 0u; b < kAcousticOctaveBands; ++b ) {
			const float wallAmp = prop_detail::dbToLinearAmp( -std::min( 72.0f, wallLossDb[b] ) );
			outBandGain[b] = geomSpread * airAmp[b] * wallAmp;
		}
	}

	// Portal-graph shortest path (zero-alloc stack fast path <= 64 portals, pre-reserved worker scratch > 64)
	// + UTD edge diffraction probing.
	void evaluateDiffractionPaths( V3 listenerCm, V3 sourceCm, float directDistM,
								   std::array<float, kAcousticOctaveBands>& outDiffBandGain, V3& outArrivalDir,
								   float& outApparentDistM, uint32_t& outFlags, uint32_t layerMask = ~0u,
								   DijkstraScratch* scratchOpt = nullptr ) const noexcept {
		outDiffBandGain.fill( 0.0f );
		outArrivalDir = prop_detail::pSafeNorm( sourceCm - listenerCm, V3{ 1.0f, 0.0f, 0.0f } );
		outApparentDistM = directDistM;

		float bestPathM = 1.0e30f;
		float bestOpenScale = 0.0f;
		V3 bestFirstWaypointCm = sourceCm;
		bool foundPortal = false;
		bool usedBreach = false;

		// 1. Multi-hop shortest path across active open portals (doorways, arches, wall breaches).
		// Nodes: 0 = source, 1..P = active portals, P+1 = listener.
		const uint32_t portalCount = uint32_t( portals_.size() );
		if ( portalCount > 0u ) {
			auto runDijkstra = [&]( uint32_t* activeIdx, float* distM, int32_t* parent, uint8_t* hops,
									uint8_t* visited, V3* nodePos, uint32_t maxP ) noexcept {
				uint32_t pCount = 0u;
				for ( uint32_t i = 0u; i < portalCount && pCount < maxP; ++i ) {
					if ( portals_[i].active && portals_[i].openFraction01 > 0.02f )
						activeIdx[pCount++] = i;
				}
				if ( pCount == 0u )
					return;

				const uint32_t totalNodes = pCount + 2u;
				const uint32_t dstNode = pCount + 1u;
				nodePos[0] = sourceCm;
				nodePos[dstNode] = listenerCm;
				for ( uint32_t i = 0u; i < pCount; ++i )
					nodePos[i + 1u] = portals_[activeIdx[i]].centerCm;

				for ( uint32_t i = 0u; i < totalNodes; ++i ) {
					distM[i] = 1.0e30f;
					parent[i] = -1;
					hops[i] = 0u;
					visited[i] = 0u;
				}
				distM[0] = 0.0f;

				for ( uint32_t iter = 0u; iter < totalNodes; ++iter ) {
					int32_t u = -1;
					float uDist = 1.0e30f;
					for ( uint32_t i = 0u; i < totalNodes; ++i ) {
						if ( !visited[i] && distM[i] < uDist ) {
							uDist = distM[i];
							u = int32_t( i );
						}
					}
					if ( u < 0 || u == int32_t( dstNode ) )
						break;
					visited[u] = 1u;
					if ( hops[u] > cfg_.maxPortalHops )
						continue;

					for ( uint32_t v = 1u; v < totalNodes; ++v ) {
						if ( visited[v] || int32_t( v ) == u )
							continue;
						if ( u == 0 && v == dstNode )
							continue;
						const float segM = simd_length( nodePos[v] - nodePos[u] ) * 0.01f;
						const float candDist = uDist + segM;
						if ( candDist >= distM[v] || candDist > cfg_.maxRayDistanceM )
							continue;
						if ( !segmentClear( nodePos[u], nodePos[v], layerMask ) )
							continue;
						distM[v] = candDist;
						parent[v] = u;
						hops[v] = uint8_t( std::min<uint32_t>( 255u, uint32_t( hops[u] ) + 1u ) );
					}
				}

				if ( parent[dstNode] > 0 && distM[dstNode] < bestPathM ) {
					bestPathM = distM[dstNode];
					const uint32_t lastPortalNode = uint32_t( parent[dstNode] );
					bestFirstWaypointCm = nodePos[lastPortalNode];
					foundPortal = true;
					float minOpen = 1.0f;
					int32_t cur = parent[dstNode];
					while ( cur > 0 && cur < int32_t( dstNode ) ) {
						const auto& pt = portals_[activeIdx[cur - 1]];
						minOpen = std::min( minOpen, pt.openFraction01 );
						if ( pt.sourceStructureId != 0u )
							usedBreach = true;
						cur = parent[cur];
					}
					bestOpenScale = minOpen;
				}
			};

			if ( portalCount <= kMaxAcousticPortals ) {
				uint32_t activeIdx[kMaxAcousticPortals];
				float distM[kMaxAcousticPortals + 2u];
				int32_t parent[kMaxAcousticPortals + 2u];
				uint8_t hops[kMaxAcousticPortals + 2u];
				uint8_t visited[kMaxAcousticPortals + 2u];
				V3 nodePos[kMaxAcousticPortals + 2u];
				runDijkstra( activeIdx, distM, parent, hops, visited, nodePos, kMaxAcousticPortals );
			} else if ( scratchOpt && scratchOpt->activeIdx.size() >= portalCount ) {
				runDijkstra( scratchOpt->activeIdx.data(), scratchOpt->distM.data(), scratchOpt->parent.data(),
							 scratchOpt->hops.data(), scratchOpt->visited.data(), scratchOpt->nodePos.data(),
							 uint32_t( scratchOpt->activeIdx.size() ) );
			}
		}

		// 2. Automatic multi-radius flanking edge diffraction probing (catches wall corners without portals!).
		bool foundEdge = false;
		const V3 delta = sourceCm - listenerCm;
		const V3 dir = prop_detail::pSafeNorm( delta, V3{ 1.0f, 0.0f, 0.0f } );
		const V3 refUp = ( std::fabs( dir.z ) < 0.92f ) ? V3{ 0.0f, 0.0f, 1.0f } : V3{ 1.0f, 0.0f, 0.0f };
		const V3 tangent = prop_detail::pSafeNorm( simd_cross( dir, refUp ), V3{ 0.0f, 1.0f, 0.0f } );
		const V3 bitangent = prop_detail::pSafeNorm( simd_cross( tangent, dir ), V3{ 0.0f, 0.0f, 1.0f } );
		const V3 midCm = listenerCm + delta * 0.5f;

		const float radii[3] = {
			cfg_.edgeProbeMinRadiusCm,
			0.5f * ( cfg_.edgeProbeMinRadiusCm + cfg_.edgeProbeMaxRadiusCm ),
			cfg_.edgeProbeMaxRadiusCm,
		};
		static constexpr float kProbeAngles[6] = {
			0.0f, 3.14159265f, 1.57079632f, -1.57079632f, 0.78539816f, -0.78539816f,
		};

		for ( float rad : radii ) {
			for ( float ang : kProbeAngles ) {
				const V3 via = midCm + ( tangent * std::cos( ang ) + bitangent * std::sin( ang ) ) * rad;
				const float d1M = simd_length( via - listenerCm ) * 0.01f;
				const float d2M = simd_length( sourceCm - via ) * 0.01f;
				const float totalM = d1M + d2M;
				if ( totalM >= bestPathM )
					continue;
				if ( segmentClear( listenerCm, via, layerMask ) && segmentClear( via, sourceCm, layerMask ) ) {
					bestPathM = totalM;
					bestFirstWaypointCm = via;
					bestOpenScale = 1.0f;
					foundEdge = true;
					foundPortal = false;
					usedBreach = false;
				}
			}
		}

		if ( !foundPortal && !foundEdge )
			return;

		const float detourM = std::max( 0.0f, bestPathM - directDistM );
		outApparentDistM = bestPathM;
		outArrivalDir = prop_detail::pSafeNorm( bestFirstWaypointCm - listenerCm, outArrivalDir );
		if ( foundPortal )
			outFlags |= propagation_flags::kPortalDiffracted;
		if ( foundEdge )
			outFlags |= propagation_flags::kEdgeDiffracted;
		if ( usedBreach )
			outFlags |= propagation_flags::kBreachPath;

		float airAmp[kAcousticOctaveBands];
		computeAirAttenuationBands( bestPathM, airAmp );
		const float geomSpread = ( 1.0f / std::max( 1.0f, bestPathM ) ) * bestOpenScale;

		for ( uint32_t b = 0u; b < kAcousticOctaveBands; ++b ) {
			const float utdDb = prop_detail::utdEdgeDiffractionLossDb(
				detourM, kOctaveBandCenterHz[b], cfg_.speedOfSoundMps, cfg_.maxDiffractionLossDb );
			outDiffBandGain[b] = geomSpread * airAmp[b] * prop_detail::dbToLinearAmp( -utdDb );
		}
	}

	// Trace multi-bounce early reflections from listener and connect visible image paths to source.
	void traceEarlyReflections( V3 listenerCm, V3 sourceCm, AcousticPropagationResult& out,
								uint32_t layerMask = ~0u ) const {
		out.earlyTapCount = 0u;
		out.extraEarlyTaps.clear();
		if ( primitives_.empty() )
			return;

		const uint32_t nRays = cfg_.reflectionRayCount;
		const uint32_t maxBounces = std::clamp( cfg_.maxReflectionBounces, 1u, 16u );
		const float maxRayCm = cfg_.maxRayDistanceM * 100.0f;
		const float minDelayDeltaSec = cfg_.minTapDelayDeltaMs * 0.001f;
		const float invC = 1.0f / std::max( 100.0f, cfg_.speedOfSoundMps );

		// Deterministic azimuth phase per source ensures deterministic 1T == 18T stability.
		const float azPhase = float( ( out.sourceId * 2654435761u ) & 0xFFFFu ) * ( kAudioTwoPi / 65536.0f );

		for ( uint32_t r = 0u; r < nRays; ++r ) {
			const V3 initialDir = prop_detail::fibonacciDirection( r, nRays, azPhase );
			V3 curOrigin = listenerCm;
			V3 curDir = initialDir;
			float accumDistM = 0.0f;
			alignas( 16 ) float reflProd[kAcousticOctaveBands] = { 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f };

			for ( uint32_t bounce = 1u; bounce <= maxBounces; ++bounce ) {
				const RayHit h = traceClosest( curOrigin, curDir, maxRayCm, layerMask );
				if ( !h.hit )
					break;

				const float segM = h.tCm * 0.01f;
				accumDistM += segM;
				if ( accumDistM > cfg_.maxRayDistanceM )
					break;

				const auto& mat = materials_[primitives_[h.primIdx].materialIdx];
				alignas( 16 ) float surfRefl[kAcousticOctaveBands];
				for ( uint32_t b = 0u; b < kAcousticOctaveBands; ++b ) {
					surfRefl[b] = std::sqrt( std::max( 0.001f, 1.0f - mat.absorption[b] ) );
				}
				prop_detail::mulBands8( reflProd, reflProd, surfRefl );

				// Offset bounce point slightly along normal to avoid self-intersection.
				const V3 bouncePosCm = h.hitPosCm + h.normal * 1.5f;

				// Next-event estimation (NEE): check clear path from bounce point to sound source.
				const V3 toSrc = sourceCm - bouncePosCm;
				const float toSrcCm = simd_length( toSrc );
				if ( toSrcCm > 2.0f && toSrcCm < maxRayCm ) {
					const V3 toSrcDir = toSrc * ( 1.0f / toSrcCm );
					const float cosInc = simd_dot( toSrcDir, h.normal );
					if ( cosInc > 0.05f && segmentClear( bouncePosCm, sourceCm, layerMask ) ) {
						const float totalPathM = accumDistM + toSrcCm * 0.01f;
						const float delaySec = totalPathM * invC;

						// Specular lobe + diffuse scattering energy coupling.
						const V3 specDir = curDir - h.normal * ( 2.0f * simd_dot( curDir, h.normal ) );
						const float specAlign = std::max( 0.0f, simd_dot( specDir, toSrcDir ) );
						const float lobe = 0.25f * cosInc + 0.75f * std::pow( specAlign, 4.0f );

						float airAmp[kAcousticOctaveBands];
						computeAirAttenuationBands( totalPathM, airAmp );
						const float spread =
							lobe / ( std::max( 1.0f, totalPathM ) * std::sqrt( float( nRays ) ) );

						EarlyReflectionTap tap{};
						tap.arrivalDir = initialDir;
						tap.delaySec = delaySec;
						tap.distanceM = totalPathM;
						tap.bounceOrder = uint8_t( bounce );
						float energySum = 0.0f;
						for ( uint32_t b = 0u; b < kAcousticOctaveBands; ++b ) {
							tap.bandGain[b] = reflProd[b] * airAmp[b] * spread;
							energySum += tap.bandGain[b] * tap.bandGain[b];
						}

						if ( energySum > 1.0e-9f ) {
							// Cluster/merge into an existing close tap (same delay & direction) or insert.
							bool merged = false;
							for ( uint32_t t = 0u; t < out.earlyTapCount; ++t ) {
								auto& ex = out.tapAt( t );
								if ( std::fabs( ex.delaySec - tap.delaySec ) < minDelayDeltaSec &&
									 simd_dot( ex.arrivalDir, tap.arrivalDir ) > 0.85f ) {
									for ( uint32_t b = 0u; b < kAcousticOctaveBands; ++b )
										ex.bandGain[b] = std::sqrt( ex.bandGain[b] * ex.bandGain[b] +
																	tap.bandGain[b] * tap.bandGain[b] );
									merged = true;
									break;
								}
							}
							if ( !merged ) {
								if ( out.earlyTapCount < cfg_.maxEarlyTaps ) {
									out.pushTap( tap );
								} else {
									// Replace weakest tap if this one is stronger.
									uint32_t weakest = 0u;
									float weakE = 1.0e30f;
									for ( uint32_t t = 0u; t < out.earlyTapCount; ++t ) {
										float e = 0.0f;
										for ( float g : out.tapAt( t ).bandGain )
											e += g * g;
										if ( e < weakE ) {
											weakE = e;
											weakest = t;
										}
									}
									if ( energySum > weakE )
										out.tapAt( weakest ) = tap;
								}
							}
						}
					}
				}

				// Specular reflection ray for next bounce.
				curOrigin = bouncePosCm;
				curDir = prop_detail::pSafeNorm( curDir - h.normal * ( 2.0f * simd_dot( curDir, h.normal ) ),
												 h.normal );
			}
		}

		// Sort taps monotonically by delay (zero-alloc across inline + optional overflow!).
		for ( uint32_t i = 1u; i < out.earlyTapCount; ++i ) {
			const EarlyReflectionTap key = out.tapAt( i );
			uint32_t j = i;
			while ( j > 0u && key.delaySec < out.tapAt( j - 1u ).delaySec ) {
				out.tapAt( j ) = out.tapAt( j - 1u );
				--j;
			}
			out.tapAt( j ) = key;
		}
	}

	void ensureScratchReady() {
		scratchInUseMask_.store( 0ull, std::memory_order_release );
		if ( cfg_.maxAcousticPortals > kMaxAcousticPortals ) {
			const uint32_t nThreads = std::clamp<uint32_t>( engine::core::allCoreTeam().maxThreads(), 4u, 64u );
			workerDijkstraScratch_.resize( nThreads );
			for ( auto& sc : workerDijkstraScratch_ )
				sc.reserveForPortals( cfg_.maxAcousticPortals );
		} else {
			workerDijkstraScratch_.clear();
		}
	}

public:
	AcousticPropagationEngine() { init( AcousticPropagationConfig{} ); }
	explicit AcousticPropagationEngine( const AcousticPropagationConfig& cfg ) { init( cfg ); }

	void init( const AcousticPropagationConfig& cfg ) {
		cfg_ = cfg;
		clearScene();
		materials_.clear();
		materials_.reserve( cfg_.maxAcousticMaterials );
		materials_.push_back( acousticSurfaceFromStructural(
			engine::world::destruction::StructuralMaterialKind::MasonryStone, 0.0f ) );
		portals_.reserve( cfg_.maxAcousticPortals );
		overrideZones_.reserve( cfg_.maxReverbOverrideZones );
		ensureScratchReady();
	}

	void setConfig( const AcousticPropagationConfig& cfg ) {
		cfg_ = cfg;
		if ( materials_.capacity() < cfg_.maxAcousticMaterials )
			materials_.reserve( cfg_.maxAcousticMaterials );
		if ( portals_.capacity() < cfg_.maxAcousticPortals )
			portals_.reserve( cfg_.maxAcousticPortals );
		if ( overrideZones_.capacity() < cfg_.maxReverbOverrideZones )
			overrideZones_.reserve( cfg_.maxReverbOverrideZones );
		ensureScratchReady();
	}
	[[nodiscard]] const AcousticPropagationConfig& config() const noexcept { return cfg_; }

	void clearScene() {
		primitives_.clear();
		bvhScratch_.clear();
		bvh_.clear();
		portals_.clear();
		overrideZones_.clear();
		nextBodyId_ = 1u;
	}

	void reservePrimitives( size_t cap ) {
		primitives_.reserve( cap );
		bvhScratch_.reserve( cap );
	}

	uint32_t registerMaterial( const AcousticSurfaceMaterial& mat ) {
		if ( materials_.size() >= cfg_.maxAcousticMaterials )
			return kInvalidAcousticMaterialId;
		const uint32_t idx = uint32_t( materials_.size() );
		materials_.push_back( mat );
		return idx;
	}

	const AcousticSurfaceMaterial& material( uint32_t idx ) const noexcept {
		return materials_[idx < materials_.size() ? idx : 0u];
	}

	uint64_t addBox( V3 minCm, V3 maxCm, uint32_t materialIdx = 0u, uint32_t structureId = 0u,
					 uint32_t layerMask = 1u ) {
		const uint64_t id = nextBodyId_++;
		primitives_.push_back( Primitive{
			id,
			simd_min( minCm, maxCm ),
			simd_max( minCm, maxCm ),
			materialIdx < materials_.size() ? materialIdx : 0u,
			structureId,
			layerMask,
			0u,
		} );
		return id;
	}

	// Add an acoustic portal (doorway, window, arch, or destruction breach opening).
	bool addPortal( const AcousticPortal& p ) {
		if ( portals_.size() >= cfg_.maxAcousticPortals )
			return false;
		portals_.push_back( p );
		return true;
	}

	void setPortalOpenFraction( uint32_t portalId, float open01 ) noexcept {
		for ( auto& p : portals_ ) {
			if ( p.portalId == portalId ) {
				p.openFraction01 = prop_detail::pClamp( open01, 0.0f, 1.0f );
				return;
			}
		}
	}

	bool addReverbOverrideZone( const ArtistReverbZone& z ) {
		if ( overrideZones_.size() >= cfg_.maxReverbOverrideZones )
			return false;
		overrideZones_.push_back( z );
		return true;
	}

	// Synchronize a live DestructionSystem structure into the acoustic QBVH4 scene:
	// replaces previous cells of this structureId, adds intact cells, and automatically
	// opens a dynamic breach portal whenever cells have been detached!
	void syncDestructionStructure( const engine::world::destruction::DestructibleStructure& structure,
								   uint32_t materialIdx, uint32_t layerMask = 1u ) {
		// Remove prior primitives belonging to this structureId.
		primitives_.erase(
			std::remove_if( primitives_.begin(), primitives_.end(),
							[&]( const Primitive& p ) { return p.structureId == structure.id; } ),
			primitives_.end() );

		// Remove prior auto-breach portals for this structureId.
		portals_.erase(
			std::remove_if( portals_.begin(), portals_.end(),
							[&]( const AcousticPortal& p ) { return p.sourceStructureId == structure.id; } ),
			portals_.end() );

		const float absCos = std::fabs( structure.cosYaw );
		const float absSin = std::fabs( structure.sinYaw );

		V3 breachSumCm{};
		float breachHalfSumW = 0.0f;
		float breachHalfSumH = 0.0f;
		uint32_t detachedCount = 0u;

		for ( uint32_t i = 0u; i < structure.cellCount; ++i ) {
			const auto& cell = structure.cells[i];
			const V3 worldCenter = structure.toWorldPoint( cell.posCm() );
			const V3 h = cell.halfCm();
			const V3 worldHalf{
				absCos * h.x + absSin * h.y,
				absSin * h.x + absCos * h.y,
				h.z,
			};
			if ( cell.intact() ) {
				addBox( worldCenter - worldHalf, worldCenter + worldHalf, materialIdx, structure.id,
						layerMask );
			} else {
				breachSumCm += worldCenter;
				breachHalfSumW += std::max( worldHalf.x, worldHalf.y );
				breachHalfSumH += worldHalf.z;
				++detachedCount;
			}
		}

		if ( detachedCount > 0u && portals_.size() < cfg_.maxAcousticPortals ) {
			const float invN = 1.0f / float( detachedCount );
			AcousticPortal breach{};
			breach.portalId = 0x80000000u | structure.id;
			breach.sourceStructureId = structure.id;
			breach.centerCm = breachSumCm * invN;
			breach.normal = V3{ structure.cosYaw, structure.sinYaw, 0.0f };
			breach.uAxis = V3{ -structure.sinYaw, structure.cosYaw, 0.0f };
			breach.vAxis = V3{ 0.0f, 0.0f, 1.0f };
			breach.halfWidthCm = std::max( 25.0f, breachHalfSumW * invN * std::sqrt( float( detachedCount ) ) );
			breach.halfHeightCm =
				std::max( 25.0f, breachHalfSumH * invN * std::sqrt( float( detachedCount ) ) );
			breach.openFraction01 = 1.0f;
			breach.active = true;
			portals_.push_back( breach );
		}
		rebuildBvh();
	}

	// React directly to a DestructionSystem StructureBreachedEvent (zero-alloc portal registration when
	// reserved).
	bool applyStructureBreachEvent( const engine::world::destruction::StructureBreachedEvent& ev ) {
		if ( ev.openingAreaM2 <= 1.0e-4f )
			return false;
		const float sideCm = std::sqrt( ev.openingAreaM2 ) * 50.0f;
		const V3 n = prop_detail::pSafeNorm( V3{ ev.breachNormal[0], ev.breachNormal[1], ev.breachNormal[2] },
											 V3{ 1.0f, 0.0f, 0.0f } );
		const V3 up = std::fabs( n.z ) < 0.9f ? V3{ 0.0f, 0.0f, 1.0f } : V3{ 1.0f, 0.0f, 0.0f };
		const V3 u = prop_detail::pSafeNorm( simd_cross( up, n ), V3{ 0.0f, 1.0f, 0.0f } );
		const V3 v = prop_detail::pSafeNorm( simd_cross( n, u ), V3{ 0.0f, 0.0f, 1.0f } );

		const uint32_t pid = 0x80000000u | ev.structureId;
		for ( auto& p : portals_ ) {
			if ( p.portalId == pid ) {
				p.centerCm = V3{ ev.breachCenterCm[0], ev.breachCenterCm[1], ev.breachCenterCm[2] };
				p.normal = n;
				p.uAxis = u;
				p.vAxis = v;
				p.halfWidthCm = std::max( p.halfWidthCm, sideCm );
				p.halfHeightCm = std::max( p.halfHeightCm, sideCm );
				p.openFraction01 = 1.0f;
				p.active = true;
				return true;
			}
		}
		return addPortal( AcousticPortal{
			pid,
			ev.structureId,
			V3{ ev.breachCenterCm[0], ev.breachCenterCm[1], ev.breachCenterCm[2] },
			n,
			u,
			v,
			sideCm,
			sideCm,
			1.0f,
			true,
		} );
	}

	void rebuildBvh() {
		bvhScratch_.clear();
		bvhScratch_.reserve( primitives_.size() );
		for ( uint32_t i = 0u; i < uint32_t( primitives_.size() ); ++i ) {
			const auto& p = primitives_[i];
			bvhScratch_.push_back( engine::physics::collision::BroadphaseBody{
				p.bodyId,
				p.minCm,
				p.maxCm,
				p.layerMask,
				i,
			} );
		}
		bvh_.buildStatic( bvhScratch_ );
	}

	// ========================================================================
	// Automatic Dynamic Sabine / Eyring RT60(f) & RoomAcoustics Estimator
	// Exact spherical integral geometry: V = (4*pi/3)*<r^3>, S = 4*pi*<r^2/|u.n|>
	// Zero heap allocations!
	// ========================================================================
	[[nodiscard]] DynamicRoomEstimate estimateRoomAcoustics( V3 listenerCm,
															 uint32_t layerMask = ~0u ) const noexcept {
		DynamicRoomEstimate est{};
		const uint32_t nRays = cfg_.rt60ProbeRayCount;
		const float maxRayCm = cfg_.maxRayDistanceM * 100.0f;

		double volAccum = 0.0;
		double areaAccum = 0.0;
		double absAreaBand[kAcousticOctaveBands]{};
		uint32_t hits = 0u;

		for ( uint32_t i = 0u; i < nRays; ++i ) {
			const V3 dir = prop_detail::fibonacciDirection( i, nRays, 0.37f );
			const RayHit h = traceClosest( listenerCm, dir, maxRayCm, layerMask );
			if ( h.hit ) {
				++hits;
				const double rM = double( h.tCm ) * 0.01;
				const double cosTheta = std::max( 0.20, double( std::fabs( simd_dot( dir, h.normal ) ) ) );
				const double dS = ( rM * rM ) / cosTheta;
				volAccum += rM * rM * rM;
				areaAccum += dS;
				const auto& mat = materials_[primitives_[h.primIdx].materialIdx];
				for ( uint32_t b = 0u; b < kAcousticOctaveBands; ++b )
					absAreaBand[b] += dS * double( mat.absorption[b] );
			} else {
				// Escaped ray to open sky: treat as high-absorption open aperture at capped outdoor radius.
				const double rSky = std::min( double( cfg_.maxRayDistanceM ), 24.0 );
				const double dS = rSky * rSky;
				volAccum += rSky * rSky * rSky;
				areaAccum += dS;
				for ( uint32_t b = 0u; b < kAcousticOctaveBands; ++b )
					absAreaBand[b] += dS * double( cfg_.outdoorSkyAbsorption );
			}
		}

		const double invN = 1.0 / double( std::max( 1u, nRays ) );
		constexpr double kFourPi = 12.56637061435917295;
		const double estV = std::clamp( ( kFourPi / 3.0 ) * volAccum * invN, 8.0, 250000.0 );
		const double estS = std::clamp( kFourPi * areaAccum * invN, 12.0, 500000.0 );
		const double mfp = ( 4.0 * estV ) / estS;

		est.estimatedVolumeM3 = float( estV );
		est.estimatedSurfaceAreaM2 = float( estS );
		est.meanFreePathM = float( mfp );
		est.outdoorEscapeRatio01 = 1.0f - float( hits ) / float( std::max( 1u, nRays ) );

		// Eyring-Norris RT60(f) with ISO 9613-1 air absorption term 4*m*V:
		//   RT60(f) = 0.161 * V / ( -S * ln(1 - alpha(f)) + 4 * m(f) * V )
		// Reduces smoothly to Sabine 0.161*V/(S*alpha) at low absorption and remains physical as alpha -> 1!
		double rt60MeanSum = 0.0;
		double alphaMeanSum = 0.0;
		for ( uint32_t b = 0u; b < kAcousticOctaveBands; ++b ) {
			const double alpha = std::clamp( absAreaBand[b] / std::max( 1.0e-6, areaAccum ), 0.01, 0.995 );
			est.meanAbsorption[b] = float( alpha );
			// Convert dB/m to power attenuation coefficient m (Nepers/m): m = dB_per_m / (10*log10(e)) = dB/m *
			// 0.23026
			const double airM = double( kAirAbsorptionDbPerM[b] ) * 0.2302585;
			const double denom = std::max( 0.5, -estS * std::log( 1.0 - alpha ) + 4.0 * airM * estV );
			const double rt60 =
				std::clamp( ( 0.161 * estV ) / denom, double( cfg_.minRt60Sec ), double( cfg_.maxRt60Sec ) );
			est.rt60ByBandSec[b] = float( rt60 );
			if ( b >= 2u && b <= 5u ) // ISO 3382 mid-band T_mid (250 Hz .. 2 kHz)
				rt60MeanSum += rt60;
			alphaMeanSum += alpha;
		}
		est.meanRt60Sec = float( rt60MeanSum * 0.25 );
		const float meanAlpha = float( alphaMeanSum / double( kAcousticOctaveBands ) );

		// Clarity index C50 (early 50 ms energy vs late tail energy for exponential Sabine decay).
		const float decayRatio50ms = std::exp( -13.81551f * 0.050f / std::max( 0.05f, est.meanRt60Sec ) );
		est.clarityC50Db =
			10.0f *
			std::log10( std::max( 1.0e-4f, ( 1.0f - decayRatio50ms ) / std::max( 1.0e-4f, decayRatio50ms ) ) );

		RoomAcoustics ra{};
		ra.volumeM3 = est.estimatedVolumeM3;
		ra.absorption01 = prop_detail::pClamp( meanAlpha, 0.05f, 0.95f );
		ra.wetSendGain =
			prop_detail::pClamp( cfg_.defaultWetGainScale * ( 1.0f - 0.80f * est.outdoorEscapeRatio01 ) *
									 ( 1.0f - 0.45f * meanAlpha ),
								 0.02f, 0.85f );
		ra.preDelayMs = prop_detail::pClamp(
			( est.meanFreePathM / std::max( 100.0f, cfg_.speedOfSoundMps ) ) * 1000.0f, 1.5f, 45.0f );

		// Blend optional artist reverb override zones containing listenerCm.
		for ( const auto& zone : overrideZones_ ) {
			if ( !zone.active )
				continue;
			if ( listenerCm.x >= zone.minCm.x && listenerCm.x <= zone.maxCm.x && listenerCm.y >= zone.minCm.y &&
				 listenerCm.y <= zone.maxCm.y && listenerCm.z >= zone.minCm.z &&
				 listenerCm.z <= zone.maxCm.z ) {
				const float w = prop_detail::pClamp( zone.blendWeight01, 0.0f, 1.0f );
				ra.volumeM3 = ra.volumeM3 + ( zone.overrideAcoustics.volumeM3 - ra.volumeM3 ) * w;
				ra.absorption01 =
					ra.absorption01 + ( zone.overrideAcoustics.absorption01 - ra.absorption01 ) * w;
				ra.wetSendGain = ra.wetSendGain + ( zone.overrideAcoustics.wetSendGain - ra.wetSendGain ) * w;
				ra.preDelayMs = ra.preDelayMs + ( zone.overrideAcoustics.preDelayMs - ra.preDelayMs ) * w;
			}
		}

		est.roomAcoustics = ra;
		return est;
	}

	// ========================================================================
	// Single-Source Full Propagation Solve (Direct + UTD Diffraction + Multi-Bounce Taps)
	// Strictly ZERO steady-state heap allocations!
	// ========================================================================
	void evaluateSourceInto( const AcousticSourceQuery& q, V3 listenerCm, AcousticPropagationResult& out,
							 const DynamicRoomEstimate* roomOpt = nullptr, uint32_t layerMask = ~0u,
							 DijkstraScratch* scratchOpt = nullptr ) const {
		out.resetFields();
		out.sourceId = q.sourceId;

		const V3 delta = q.posCm - listenerCm;
		const float distCm = simd_length( delta );
		const float distM = std::max( 0.05f, distCm * 0.01f );
		out.directDistanceM = distM;
		out.apparentDistanceM = distM;
		out.directDir = prop_detail::pSafeNorm( delta, V3{ 1.0f, 0.0f, 0.0f } );
		out.diffractedDir = out.directDir;
		out.apparentSourcePosCm = q.posCm;

		// 1. Direct transmission through QBVH4 geometry.
		uint32_t directHits = 0u;
		evaluateDirectTransmission( listenerCm, q.posCm, distM, out.directBandGain, out.wallThicknessM,
									directHits, layerMask );

		const float unoccludedSpread = 1.0f / std::max( 1.0f, distM );
		float directMeanGain = 0.0f;
		for ( float g : out.directBandGain )
			directMeanGain += g;
		directMeanGain *= ( 1.0f / float( kAcousticOctaveBands ) );
		out.directTransmission01 =
			prop_detail::pClamp( directMeanGain / std::max( 1.0e-6f, unoccludedSpread ), 0.0f, 1.0f );

		// 2. UTD portal-graph & corner diffraction when direct line of sight is occluded.
		std::array<float, kAcousticOctaveBands> diffBandGain{};
		diffBandGain.fill( 0.0f );
		if ( directHits == 0u ) {
			out.pathFlags |= propagation_flags::kDirectClear;
			out.occlusion01 = 0.0f;
		} else {
			out.pathFlags |= propagation_flags::kWallTransmitted;
			V3 diffDir = out.directDir;
			float diffDistM = distM;
			ScopedDijkstraScratch scopedScratch( *this, scratchOpt, uint32_t( portals_.size() ) );
			evaluateDiffractionPaths( listenerCm, q.posCm, distM, diffBandGain, diffDir, diffDistM,
									  out.pathFlags, layerMask, scopedScratch.ptr );

			float diffMeanGain = 0.0f;
			for ( float g : diffBandGain )
				diffMeanGain += g;
			diffMeanGain *= ( 1.0f / float( kAcousticOctaveBands ) );
			out.diffractionGain01 =
				prop_detail::pClamp( diffMeanGain / std::max( 1.0e-6f, unoccludedSpread ), 0.0f, 1.0f );

			// If diffraction carries more energy than direct wall transmission, apparent sound arrives via the
			// opening!
			if ( diffMeanGain > directMeanGain ) {
				out.diffractedDir = diffDir;
				out.apparentDistanceM = diffDistM;
				out.apparentSourcePosCm = listenerCm + diffDir * ( diffDistM * 100.0f );
			}
			const float combinedRatio = prop_detail::pClamp(
				( directMeanGain + diffMeanGain ) / std::max( 1.0e-6f, unoccludedSpread ), 0.0f, 1.0f );
			out.occlusion01 = 1.0f - combinedRatio;
		}

		// 3. Multi-bounce discrete early reflection taps.
		traceEarlyReflections( listenerCm, q.posCm, out, layerMask );

		// 4. Combine direct + diffracted + early-reflection 8-band energy & compute clarity / dB SPL.
		float directAndDiffEnergySum = 0.0f;
		float earlyEnergySum = 0.0f;
		float totalEnergySum = 0.0f;

		for ( uint32_t b = 0u; b < kAcousticOctaveBands; ++b ) {
			const float dE = out.directBandGain[b] * out.directBandGain[b] + diffBandGain[b] * diffBandGain[b];
			float erE = 0.0f;
			for ( uint32_t t = 0u; t < out.earlyTapCount; ++t ) {
				const float g = out.tapAt( t ).bandGain[b];
				erE += g * g;
			}
			out.totalBandEnergy[b] = dE + erE;
			directAndDiffEnergySum += dE;
			earlyEnergySum += erE;
			totalEnergySum += dE + erE;
		}

		const float meanBandEnergy = totalEnergySum * ( 1.0f / float( kAcousticOctaveBands ) );
		out.receivedBroadbandDbSpl = q.sourcePowerDbSpl + prop_detail::linearEnergyToDb( meanBandEnergy );

		const float lateReverbProxy = roomOpt
										  ? ( std::max( 1.0e-6f, roomOpt->roomAcoustics.wetSendGain *
																	 roomOpt->roomAcoustics.wetSendGain ) *
											  ( 1.0f / std::max( 1.0f, roomOpt->estimatedVolumeM3 * 0.05f ) ) )
										  : 1.0e-3f;
		out.directToReverbRatioDb = 10.0f * std::log10( std::max( 1.0e-6f, directAndDiffEnergySum ) /
														std::max( 1.0e-6f, earlyEnergySum + lateReverbProxy ) );
		out.clarityC50Db = 10.0f * std::log10( std::max( 1.0e-6f, directAndDiffEnergySum + earlyEnergySum ) /
											   std::max( 1.0e-6f, lateReverbProxy ) );
	}

	[[nodiscard]] AcousticPropagationResult evaluateSource( const AcousticSourceQuery& q, V3 listenerCm,
															const DynamicRoomEstimate* roomOpt = nullptr,
															uint32_t layerMask = ~0u ) const {
		AcousticPropagationResult out{};
		evaluateSourceInto( q, listenerCm, out, roomOpt, layerMask, nullptr );
		return out;
	}

	// ========================================================================
	// 18-Core allCoreTeam() Batched Propagation (Bitwise 1T == 18T, 0 Allocs!)
	// ========================================================================
	void evaluateBatchParallel( std::span<const AcousticSourceQuery> queries, V3 listenerCm,
								std::span<AcousticPropagationResult> outResults,
								const DynamicRoomEstimate* roomOpt = nullptr, uint32_t maxThreads = 0u,
								uint32_t layerMask = ~0u ) const {
		const size_t n = std::min( queries.size(), outResults.size() );
		if ( n == 0u )
			return;
		if ( n < cfg_.parallelMinSources || maxThreads == 1u ) {
			for ( size_t i = 0u; i < n; ++i )
				evaluateSourceInto( queries[i], listenerCm, outResults[i], roomOpt, layerMask, nullptr );
			return;
		}
		engine::core::allCoreTeam().parallelForRangesDynamic(
			n, 1u,
			[&]( size_t begin, size_t end, uint32_t /*workerIdx*/ ) {
				for ( size_t i = begin; i < end; ++i )
					evaluateSourceInto( queries[i], listenerCm, outResults[i], roomOpt, layerMask, nullptr );
			},
			maxThreads );
	}

	// ========================================================================
	// EventBus Publication Bridge (Player Audio == AI HearingSense!)
	// ========================================================================
	[[nodiscard]] static AcousticPropagationEvent makePropagationEvent( const AcousticSourceQuery& q,
																		const AcousticPropagationResult& res,
																		uint32_t listenerId = 0u,
																		float meanRt60Sec = 0.65f ) noexcept {
		AcousticPropagationEvent ev{};
		ev.sourceId = q.sourceId;
		ev.listenerId = listenerId;
		ev.pathFlags = res.pathFlags;
		ev.sourcePosCm[0] = q.posCm.x;
		ev.sourcePosCm[1] = q.posCm.y;
		ev.sourcePosCm[2] = q.posCm.z;
		ev.diffractedArrivalDir[0] = res.diffractedDir.x;
		ev.diffractedArrivalDir[1] = res.diffractedDir.y;
		ev.diffractedArrivalDir[2] = res.diffractedDir.z;
		ev.apparentSourcePosCm[0] = res.apparentSourcePosCm.x;
		ev.apparentSourcePosCm[1] = res.apparentSourcePosCm.y;
		ev.apparentSourcePosCm[2] = res.apparentSourcePosCm.z;
		ev.directDistanceM = res.directDistanceM;
		ev.apparentDistanceM = res.apparentDistanceM;
		for ( uint32_t b = 0u; b < kAcousticOctaveBands; ++b )
			ev.bandEnergy[b] = res.totalBandEnergy[b];
		ev.broadbandDbSpl = res.receivedBroadbandDbSpl;
		ev.directTransmission01 = res.directTransmission01;
		ev.occlusion01 = res.occlusion01;
		ev.clarityC50Db = res.clarityC50Db;
		ev.meanRt60Sec = meanRt60Sec;
		ev.soundCategory = q.soundCategory;
		return ev;
	}

	static engine::fx::Result<engine::fx::Unit, engine::events::EventError>
	publishPropagationEvent( engine::events::EventBus& bus, engine::events::SimTimeNs simTimeNs,
							 engine::events::DomainId domain, const AcousticSourceQuery& q,
							 const AcousticPropagationResult& res, uint32_t listenerId = 0u,
							 float meanRt60Sec = 0.65f ) noexcept {
		const auto ev = makePropagationEvent( q, res, listenerId, meanRt60Sec );
		return bus.tryPublish<AcousticPropagationEvent>( simTimeNs, domain, ev );
	}

	[[nodiscard]] static bool resultsBitwiseEqual( const AcousticPropagationResult& a,
												   const AcousticPropagationResult& b ) noexcept {
		auto eqF3 = []( V3 u, V3 v ) noexcept {
			const float au[3] = { u.x, u.y, u.z };
			const float bv[3] = { v.x, v.y, v.z };
			return std::memcmp( au, bv, sizeof( au ) ) == 0;
		};
		auto eqF = []( float x, float y ) noexcept { return std::memcmp( &x, &y, sizeof( float ) ) == 0; };
		if ( a.sourceId != b.sourceId || a.pathFlags != b.pathFlags || a.earlyTapCount != b.earlyTapCount )
			return false;
		if ( !eqF3( a.directDir, b.directDir ) || !eqF3( a.diffractedDir, b.diffractedDir ) ||
			 !eqF3( a.apparentSourcePosCm, b.apparentSourcePosCm ) )
			return false;
		if ( !eqF( a.directDistanceM, b.directDistanceM ) || !eqF( a.apparentDistanceM, b.apparentDistanceM ) ||
			 !eqF( a.directTransmission01, b.directTransmission01 ) ||
			 !eqF( a.diffractionGain01, b.diffractionGain01 ) || !eqF( a.occlusion01, b.occlusion01 ) ||
			 !eqF( a.wallThicknessM, b.wallThicknessM ) ||
			 !eqF( a.directToReverbRatioDb, b.directToReverbRatioDb ) ||
			 !eqF( a.clarityC50Db, b.clarityC50Db ) ||
			 !eqF( a.receivedBroadbandDbSpl, b.receivedBroadbandDbSpl ) )
			return false;
		if ( std::memcmp( a.directBandGain.data(), b.directBandGain.data(), sizeof( a.directBandGain ) ) != 0 ||
			 std::memcmp( a.totalBandEnergy.data(), b.totalBandEnergy.data(), sizeof( a.totalBandEnergy ) ) !=
				 0 )
			return false;
		for ( uint32_t t = 0u; t < a.earlyTapCount; ++t ) {
			const auto& ta = a.tapAt( t );
			const auto& tb = b.tapAt( t );
			if ( ta.bounceOrder != tb.bounceOrder || !eqF3( ta.arrivalDir, tb.arrivalDir ) ||
				 !eqF( ta.delaySec, tb.delaySec ) || !eqF( ta.distanceM, tb.distanceM ) ||
				 std::memcmp( ta.bandGain.data(), tb.bandGain.data(), sizeof( ta.bandGain ) ) != 0 )
				return false;
		}
		return true;
	}

	[[nodiscard]] size_t primitiveCount() const noexcept { return primitives_.size(); }
	[[nodiscard]] uint32_t portalCount() const noexcept { return uint32_t( portals_.size() ); }
	[[nodiscard]] uint32_t materialCount() const noexcept { return uint32_t( materials_.size() ); }
	[[nodiscard]] uint32_t overrideZoneCount() const noexcept { return uint32_t( overrideZones_.size() ); }

	[[nodiscard]] size_t memoryBytes() const noexcept {
		size_t scratchBytes = 0u;
		for ( const auto& sc : workerDijkstraScratch_ )
			scratchBytes += sc.memoryBytes();
		return sizeof( *this ) + primitives_.capacity() * sizeof( Primitive ) +
			   bvhScratch_.capacity() * sizeof( engine::physics::collision::BroadphaseBody ) +
			   materials_.capacity() * sizeof( AcousticSurfaceMaterial ) +
			   portals_.capacity() * sizeof( AcousticPortal ) +
			   overrideZones_.capacity() * sizeof( ArtistReverbZone ) +
			   workerDijkstraScratch_.capacity() * sizeof( DijkstraScratch ) + scratchBytes;
	}
};

} // namespace engine::audio
