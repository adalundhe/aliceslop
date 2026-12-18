#pragma once
#ifndef ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_MASTER_GAFFER_GRIP_AND_DI_COLOR_FINISHING_HPP
#define ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_MASTER_GAFFER_GRIP_AND_DI_COLOR_FINISHING_HPP

// ============================================================================
// OrraMetal Cinema Frontier Lane 3:
//   MasterGafferGripAndDiColorFinishing — Host C++20 Engine, Strict Mirrored
//   JSON Configuration Schema, Closed-Loop Portrait Lighting Goal Seeker,
//   Deterministic CPU Reference Solvers & Apple Silicon Metal 3.1 GPU Engine
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Graph/RenderGraph.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/MasterGafferGripAndDiColorFinishing.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#if defined( __OBJC__ ) && defined( __APPLE__ )
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Render/MetalEncoding.hpp"
#endif

namespace engine::render::lighting::cinema_frontier {

// ============================================================================
// Strict Mirrored Configuration Schema (Zero Hard-Coded Policy Limits!)
// Config Path:
//   Engine/Config/Render/Lighting/CinemaFrontier/master_gaffer_grip_and_di_color_finishing_config.json
// ============================================================================

struct MasterGafferAndDiBudgetsConfig {
	uint32_t maxPracticals = 256u;
	uint32_t maxGripModifiers = 256u;
	uint32_t maxMovingHeads = 128u;
	uint32_t maxGafferSamples = 4096u;
	uint32_t maxPowerWindows3D = 64u;
	uint32_t maxChromaQualifiers = 64u;
	uint32_t maxDiPixels = 32768u;
	uint32_t scopeWidth = 256u;
	uint32_t scopeHeight = 128u;
	uint32_t vectorscopeSize = 128u;
	uint32_t maxVramBudgetBytes = 8388608u; // 8 MiB default cap (configurable upward)

	[[nodiscard]] bool operator==( const MasterGafferAndDiBudgetsConfig& ) const noexcept = default;
};

struct MasterGafferPhysicsConfig {
	float negativeFillAbsorptionLimit = 0.96f;
	float minDistanceRegM = 0.25f;
	float practicalDarknessCeilingGain = 1.35f;
	float darkRoomFloorLux = 6.0f;
	float hazerScatterGain = 0.22f;
	engine::core::ConfigVec3 defaultAmbientRgb{ 0.88f, 0.92f, 1.0f };
	float movingHeadMaxTiltDeg = 135.0f;
	float movingHeadZoomRateRadS = 1.5f;
	float movingHeadDimmerRatePerS = 4.0f;

	[[nodiscard]] bool operator==( const MasterGafferPhysicsConfig& ) const noexcept = default;
};

struct PortraitGoalSeekerConfig {
	float keyToFillTolerance = 0.03f;
	uint32_t maxSolverIterations = 24u;
	float rembrandtTargetRatio = 4.0f;
	float butterflyTargetRatio = 2.5f;
	float splitTargetRatio = 6.0f;
	float chiaroscuroTargetRatio = 8.0f;
	float highKeyTargetRatio = 1.6f;
	float defaultKeyDistanceM = 2.2f;
	float defaultFillDistanceM = 2.6f;
	float defaultRimDistanceM = 2.4f;
	float defaultNegFillDistanceM = 1.15f;
	float defaultNegFillHalfExtentM = 1.2f;
	float rimToKeyRatio = 0.45f;

	[[nodiscard]] bool operator==( const PortraitGoalSeekerConfig& ) const noexcept = default;
};

struct DiColorFinishingConfig {
	float defaultContrastPivot = 0.18f;
	float sdrReferenceWhiteNits = 100.0f;
	float defaultHdrMaxCllNits = 1000.0f;
	float defaultHdrTargetDisplayNits = 100.0f;
	float maxSubtractiveDensityStrength = 2.0f;
	float falseColorSkinMinIre = 52.0f;
	float falseColorSkinMaxIre = 70.0f;
	float clipHighlightIre = 98.0f;
	float crushShadowIre = 2.0f;

	[[nodiscard]] bool operator==( const DiColorFinishingConfig& ) const noexcept = default;
};

struct MasterGafferAndDiConfig {
	bool enabled = true;
	bool strictZeroAllocSteadyState = true;
	MasterGafferAndDiBudgetsConfig budgets{};
	MasterGafferPhysicsConfig gaffer{};
	PortraitGoalSeekerConfig portraitSolver{};
	DiColorFinishingConfig diFinishing{};

	[[nodiscard]] bool operator==( const MasterGafferAndDiConfig& ) const noexcept = default;

	[[nodiscard]] uint64_t estimateGpuVramBytes() const noexcept {
		if ( !enabled ) {
			return 0ull;
		}
		const uint64_t waveBins = uint64_t( budgets.scopeWidth ) * uint64_t( budgets.scopeHeight );
		const uint64_t paradeBins = 3ull * waveBins;
		const uint64_t vecBins = uint64_t( budgets.vectorscopeSize ) * uint64_t( budgets.vectorscopeSize );
		uint64_t bytes = 0ull;
		bytes += uint64_t( budgets.maxPracticals ) * sizeof( PracticalEmitterGpu );
		bytes += uint64_t( budgets.maxGripModifiers ) * sizeof( GripHardwareModifierGpu );
		bytes += uint64_t( budgets.maxMovingHeads ) * sizeof( MovingHeadFixtureGpu );
		bytes += uint64_t( budgets.maxGafferSamples ) * sizeof( GafferSurfaceSampleGpu );
		bytes += uint64_t( budgets.maxGafferSamples ) * sizeof( GafferSurfaceLightingResultGpu );
		bytes += uint64_t( budgets.maxPowerWindows3D ) * sizeof( PowerWindow3DGpu );
		bytes += uint64_t( budgets.maxChromaQualifiers ) * sizeof( ChromaQualifierGpu );
		bytes += uint64_t( budgets.maxDiPixels ) * sizeof( DiPixelInputGpu );
		bytes += uint64_t( budgets.maxDiPixels ) * sizeof( DiPixelOutputGpu );
		bytes += waveBins * sizeof( uint32_t );
		bytes += paradeBins * sizeof( uint32_t );
		bytes += vecBins * sizeof( uint32_t ); // Vectorscope
		bytes += vecBins * sizeof( uint32_t ); // CIE-1931 xy diagram
		bytes += sizeof( TechnicalScopesAtomicGpu );
		return bytes;
	}

	[[nodiscard]] bool isValid() const noexcept {
		const uint64_t scopeArea = uint64_t( budgets.scopeWidth ) * uint64_t( budgets.scopeHeight );
		const uint64_t vecArea = uint64_t( budgets.vectorscopeSize ) * uint64_t( budgets.vectorscopeSize );
		return budgets.maxPracticals >= 1u && budgets.maxGripModifiers >= 1u && budgets.maxMovingHeads >= 1u &&
			   budgets.maxGafferSamples >= 1u && budgets.maxPowerWindows3D >= 1u &&
			   budgets.maxChromaQualifiers >= 1u && budgets.maxDiPixels >= 1u && budgets.scopeWidth >= 16u &&
			   budgets.scopeHeight >= 16u && budgets.vectorscopeSize >= 16u &&
			   scopeArea <= ( uint64_t( 1u ) << 22u ) && vecArea <= ( uint64_t( 1u ) << 22u ) &&
			   budgets.maxVramBudgetBytes >= 65536u && gaffer.negativeFillAbsorptionLimit > 0.0f &&
			   gaffer.negativeFillAbsorptionLimit <= 0.995f && gaffer.minDistanceRegM >= 0.01f &&
			   gaffer.practicalDarknessCeilingGain >= 0.0f && gaffer.darkRoomFloorLux >= 0.0f &&
			   portraitSolver.keyToFillTolerance >= 0.001f && portraitSolver.keyToFillTolerance <= 0.50f &&
			   portraitSolver.maxSolverIterations >= 2u && portraitSolver.rembrandtTargetRatio > 1.0f &&
			   portraitSolver.chiaroscuroTargetRatio > 1.0f &&
			   diFinishing.falseColorSkinMinIre < diFinishing.falseColorSkinMaxIre &&
			   diFinishing.crushShadowIre < diFinishing.clipHighlightIre &&
			   diFinishing.sdrReferenceWhiteNits >= 10.0f;
	}

	[[nodiscard]] static engine::core::ConfigResult<MasterGafferAndDiConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		MasterGafferAndDiConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );
		cfg.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );

		r.requireObject( "budgets", [&]( engine::core::ConfigReader& b ) {
			cfg.budgets.maxPracticals = b.requireUintAtLeast( "max_practicals", 1u );
			cfg.budgets.maxGripModifiers = b.requireUintAtLeast( "max_grip_modifiers", 1u );
			cfg.budgets.maxMovingHeads = b.requireUintAtLeast( "max_moving_heads", 1u );
			cfg.budgets.maxGafferSamples = b.requireUintAtLeast( "max_gaffer_samples", 1u );
			cfg.budgets.maxPowerWindows3D = b.requireUintAtLeast( "max_power_windows_3d", 1u );
			cfg.budgets.maxChromaQualifiers = b.requireUintAtLeast( "max_chroma_qualifiers", 1u );
			cfg.budgets.maxDiPixels = b.requireUintAtLeast( "max_di_pixels", 1u );
			cfg.budgets.scopeWidth = b.requireUintAtLeast( "scope_width", 16u );
			cfg.budgets.scopeHeight = b.requireUintAtLeast( "scope_height", 16u );
			cfg.budgets.vectorscopeSize = b.requireUintAtLeast( "vectorscope_size", 16u );
			cfg.budgets.maxVramBudgetBytes = b.requireUintAtLeast( "max_vram_budget_bytes", 65536u );

			if ( b.ok() && uint64_t( cfg.budgets.scopeWidth ) * uint64_t( cfg.budgets.scopeHeight ) >
							   ( uint64_t( 1u ) << 22u ) ) {
				b.fail( engine::core::ConfigErrorCode::RangeViolation, "scope_height",
						"scope_width * scope_height exceeds safe 32-bit GPU histogram buffer bound" );
			}
			if ( b.ok() && uint64_t( cfg.budgets.vectorscopeSize ) * uint64_t( cfg.budgets.vectorscopeSize ) >
							   ( uint64_t( 1u ) << 22u ) ) {
				b.fail( engine::core::ConfigErrorCode::RangeViolation, "vectorscope_size",
						"vectorscope_size^2 exceeds safe 32-bit GPU histogram buffer bound" );
			}
		} );

		r.requireObject( "gaffer", [&]( engine::core::ConfigReader& g ) {
			cfg.gaffer.negativeFillAbsorptionLimit =
				g.requireFloat( "negative_fill_absorption_limit", 0.01f, 0.995f );
			cfg.gaffer.minDistanceRegM = g.requireFloatAtLeast( "min_distance_reg_m", 0.01f );
			cfg.gaffer.practicalDarknessCeilingGain =
				g.requireFloatAtLeast( "practical_darkness_ceiling_gain", 0.0f );
			cfg.gaffer.darkRoomFloorLux = g.requireFloatAtLeast( "dark_room_floor_lux", 0.0f );
			cfg.gaffer.hazerScatterGain = g.requireFloatAtLeast( "hazer_scatter_gain", 0.0f );
			cfg.gaffer.defaultAmbientRgb = g.requireVec3( "default_ambient_rgb", 0.0f, 4.0f );
			cfg.gaffer.movingHeadMaxTiltDeg = g.requireFloat( "moving_head_max_tilt_deg", 10.0f, 180.0f );
			cfg.gaffer.movingHeadZoomRateRadS = g.requireFloatAtLeast( "moving_head_zoom_rate_rad_s", 0.05f );
			cfg.gaffer.movingHeadDimmerRatePerS =
				g.requireFloatAtLeast( "moving_head_dimmer_rate_per_s", 0.05f );
		} );

		r.requireObject( "portrait_solver", [&]( engine::core::ConfigReader& p ) {
			cfg.portraitSolver.keyToFillTolerance = p.requireFloat( "key_to_fill_tolerance", 0.001f, 0.50f );
			cfg.portraitSolver.maxSolverIterations = p.requireUintAtLeast( "max_solver_iterations", 2u );
			cfg.portraitSolver.rembrandtTargetRatio = p.requireFloatAtLeast( "rembrandt_target_ratio", 1.05f );
			cfg.portraitSolver.butterflyTargetRatio = p.requireFloatAtLeast( "butterfly_target_ratio", 1.05f );
			cfg.portraitSolver.splitTargetRatio = p.requireFloatAtLeast( "split_target_ratio", 1.05f );
			cfg.portraitSolver.chiaroscuroTargetRatio =
				p.requireFloatAtLeast( "chiaroscuro_target_ratio", 1.05f );
			cfg.portraitSolver.highKeyTargetRatio = p.requireFloatAtLeast( "high_key_target_ratio", 1.05f );
			cfg.portraitSolver.defaultKeyDistanceM = p.requireFloatAtLeast( "default_key_distance_m", 0.25f );
			cfg.portraitSolver.defaultFillDistanceM = p.requireFloatAtLeast( "default_fill_distance_m", 0.25f );
			cfg.portraitSolver.defaultRimDistanceM = p.requireFloatAtLeast( "default_rim_distance_m", 0.25f );
			cfg.portraitSolver.defaultNegFillDistanceM =
				p.requireFloatAtLeast( "default_neg_fill_distance_m", 0.20f );
			cfg.portraitSolver.defaultNegFillHalfExtentM =
				p.requireFloatAtLeast( "default_neg_fill_half_extent_m", 0.15f );
			cfg.portraitSolver.rimToKeyRatio = p.requireFloat( "rim_to_key_ratio", 0.0f, 3.0f );
		} );

		r.requireObject( "di_finishing", [&]( engine::core::ConfigReader& d ) {
			cfg.diFinishing.defaultContrastPivot = d.requireFloat( "default_contrast_pivot", 0.01f, 1.0f );
			cfg.diFinishing.sdrReferenceWhiteNits = d.requireFloatAtLeast( "sdr_reference_white_nits", 10.0f );
			cfg.diFinishing.defaultHdrMaxCllNits = d.requireFloatAtLeast( "default_hdr_max_cll_nits", 10.0f );
			cfg.diFinishing.defaultHdrTargetDisplayNits =
				d.requireFloatAtLeast( "default_hdr_target_display_nits", 10.0f );
			cfg.diFinishing.maxSubtractiveDensityStrength =
				d.requireFloatAtLeast( "max_subtractive_density_strength", 0.0f );
			cfg.diFinishing.falseColorSkinMinIre = d.requireFloat( "false_color_skin_min_ire", 0.0f, 100.0f );
			cfg.diFinishing.falseColorSkinMaxIre = d.requireFloat( "false_color_skin_max_ire", 0.0f, 100.0f );
			cfg.diFinishing.clipHighlightIre = d.requireFloat( "clip_highlight_ire", 10.0f, 100.0f );
			cfg.diFinishing.crushShadowIre = d.requireFloat( "crush_shadow_ire", 0.0f, 50.0f );

			if ( d.ok() && cfg.diFinishing.falseColorSkinMinIre >= cfg.diFinishing.falseColorSkinMaxIre ) {
				d.fail( engine::core::ConfigErrorCode::RangeViolation, "false_color_skin_min_ire",
						"false_color_skin_min_ire must be strictly less than false_color_skin_max_ire" );
			}
			if ( d.ok() && cfg.diFinishing.crushShadowIre >= cfg.diFinishing.clipHighlightIre ) {
				d.fail( engine::core::ConfigErrorCode::RangeViolation, "crush_shadow_ire",
						"crush_shadow_ire must be strictly less than clip_highlight_ire" );
			}
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<MasterGafferAndDiConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<MasterGafferAndDiConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const MasterGafferAndDiConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<MasterGafferAndDiConfig>(
			"Render/Lighting/CinemaFrontier/MasterGafferGripAndDiColorFinishing" );
	}
};

// ============================================================================
// Ergonomic Builders for Practicals, Physical Grip, Moving Heads & DI Nodes
// ============================================================================

[[nodiscard]] inline PracticalEmitterGpu
makePracticalEmitter( MgdVec3 worldPos, float candela, MgdVec3 rgbColor = mgdMakeVec3( 1.0f, 1.0f, 1.0f ),
					  float sourceRadiusM = 0.25f, uint32_t flags = kPracticalFlagEnabled,
					  MgdVec3 forwardDir = mgdMakeVec3( 0.0f, 0.0f, -1.0f ) ) noexcept {
	PracticalEmitterGpu e{};
	e.worldPos = worldPos;
	e.candela = std::max( candela, 0.0f );
	e.forwardDir = mgdNormalize3( forwardDir, mgdMakeVec3( 0.0f, 0.0f, -1.0f ) );
	e.sourceRadiusM = std::max( sourceRadiusM, 0.01f );
	e.rgbColor = rgbColor;
	e.flags = flags;
	return e;
}

[[nodiscard]] inline GripHardwareModifierGpu
makeGripHardwareModifier( GripHardwareKind kind, MgdVec3 worldPos, MgdVec3 normal, MgdVec3 tangent,
						  MgdVec2 halfExtentsXY, float diffusionStops = 0.0f, float absorptionFactor01 = 0.0f,
						  float beamGridAngleRad = 40.0f * kMgdDegToRad, float cookiePatternScale = 2.0f,
						  float cookiePhase = 0.0f, float bounceOrHazeDensity = 0.0f,
						  float edgeFeather01 = 0.10f,
						  uint16_t flags = static_cast<uint16_t>( kGripFlagEnabled ) ) noexcept {
	GripHardwareModifierGpu m{};
	m.worldPos = worldPos;
	m.normal = mgdEncodeUnitSnorm16( normal );
	m.kind = static_cast<uint16_t>( kind );
	m.tangent = mgdEncodeUnitSnorm16( tangent );
	m.flags = flags;
	m.halfExtentsXY = halfExtentsXY;
	m.diffusionStops = diffusionStops;
	m.absorptionFactor01 = absorptionFactor01;
	m.beamGridAngleRad = beamGridAngleRad;
	m.cookiePatternScale = cookiePatternScale;
	m.cookiePhase = cookiePhase;
	m.bounceOrHazeDensity = bounceOrHazeDensity;
	m.edgeFeather01 = edgeFeather01;
	return m;
}

[[nodiscard]] inline GripHardwareModifierGpu
makeGripNegativeFillFloppy( MgdVec3 worldPos, MgdVec3 normalFacingSubject, MgdVec2 halfExtentsXY,
							float absorptionFactor01 = 0.94f, bool twoSided = true ) noexcept {
	const MgdVec3 n = mgdNormalize3( normalFacingSubject, mgdMakeVec3( 0.0f, 1.0f, 0.0f ) );
	const MgdVec3 upHint =
		( std::abs( n.z ) < 0.95f ) ? mgdMakeVec3( 0.0f, 0.0f, 1.0f ) : mgdMakeVec3( 1.0f, 0.0f, 0.0f );
	const MgdVec3 t = mgdNormalize3( mgdCross3( upHint, n ), mgdMakeVec3( 1.0f, 0.0f, 0.0f ) );
	const uint16_t fl = static_cast<uint16_t>( kGripFlagEnabled | ( twoSided ? kGripFlagTwoSided : 0u ) );
	return makeGripHardwareModifier( kGripNegativeFillFloppy, worldPos, n, t, halfExtentsXY, 0.0f,
									 absorptionFactor01, 0.0f, 1.0f, 0.0f, 0.0f, 0.08f, fl );
}

[[nodiscard]] inline MovingHeadFixtureGpu
makeMovingHeadFixture( MgdVec3 worldPos, float panRad, float tiltRad, float maxPanRateRadS,
					   float maxTiltRateRadS, MgdVec3 rgbCandela, float zoomAngleRad = 28.0f * kMgdDegToRad,
					   float iris01 = 1.0f, float dimmer01 = 1.0f, float strobeHz = 0.0f,
					   uint32_t goboIndex = 0u, uint32_t prismFacets = 1u, float frost01 = 0.0f,
					   uint32_t flags = kMovingHeadFlagEnabled ) noexcept {
	MovingHeadFixtureGpu mh{};
	mh.worldPos = worldPos;
	mh.panRad = mgdWrapAnglePi( panRad );
	mh.tiltRad = tiltRad;
	mh.targetPanRad = mh.panRad;
	mh.targetTiltRad = tiltRad;
	mh.maxPanRateRadS = std::max( maxPanRateRadS, 0.0f );
	mh.maxTiltRateRadS = std::max( maxTiltRateRadS, 0.0f );
	mh.zoomAngleRad = zoomAngleRad;
	mh.iris01 = std::clamp( iris01, 0.0f, 1.0f );
	mh.dimmer01 = std::clamp( dimmer01, 0.0f, 1.0f );
	mh.strobeHz = std::max( strobeHz, 0.0f );
	mh.goboIndex = goboIndex;
	mh.prismFacets = std::max( prismFacets, 1u );
	mh.frost01 = std::clamp( frost01, 0.0f, 1.0f );
	mh.rgbColor = rgbCandela;
	mh.flags = flags;
	return mh;
}

[[nodiscard]] inline PowerWindow3DGpu
makePowerWindow3D( MgdVec3 worldCenter, MgdVec3 radiiM, float feather01 = 0.25f, float exposureDeltaEv = 0.0f,
				   float contrastDelta = 0.0f, float satDelta = 0.0f, float tempShiftK = 0.0f,
				   bool invertMask = false, MgdVec4 rotQuat = mgdMakeVec4( 0.0f, 0.0f, 0.0f, 1.0f ),
				   PowerWindowShapeKind shapeKind = kPowerWindowEllipsoid ) noexcept {
	PowerWindow3DGpu w{};
	w.worldCenter = worldCenter;
	w.invRadii = mgdMakeVec3( 1.0f / std::max( radiiM.x, 1.0e-4f ), 1.0f / std::max( radiiM.y, 1.0e-4f ),
							  1.0f / std::max( radiiM.z, 1.0e-4f ) );
	w.rotQuat = mgdQuatNormalize( rotQuat );
	w.feather01 = std::clamp( feather01, 1.0e-4f, 1.0f );
	w.exposureDeltaEv = exposureDeltaEv;
	w.contrastDelta = contrastDelta;
	w.satDelta = satDelta;
	w.tempShiftK = tempShiftK;
	w.invertMask = invertMask ? 1u : 0u;
	w.enabled = 1u;
	w.flags = kPowerWindowFlagWorldTracked;
	w.tintDelta = 0.0f;
	w.shapeKind = static_cast<uint32_t>( shapeKind );
	return w;
}

[[nodiscard]] inline ChromaQualifierGpu
makeChromaQualifier( float hueCenterDeg, float hueWidthDeg, float satMin, float satMax, float lumaMin,
					 float lumaMax, float softness, float outSatScale, float outHueShiftDeg = 0.0f,
					 float outLumaGain = 1.0f, uint32_t flags = kQualifierFlagNone ) noexcept {
	ChromaQualifierGpu q{};
	q.hueCenterDeg = mgdWrapDeg360( hueCenterDeg );
	q.hueWidthDeg = std::clamp( hueWidthDeg, 0.0f, 180.0f );
	q.satMin = std::clamp( satMin, 0.0f, 1.0f );
	q.satMax = std::clamp( satMax, 0.0f, 1.0f );
	q.lumaMin = std::clamp( lumaMin, 0.0f, 1.0f );
	q.lumaMax = std::clamp( lumaMax, 0.0f, 1.0f );
	q.softness = std::clamp( softness, 1.0e-4f, 1.0f );
	q.outSatScale = std::max( outSatScale, 0.0f );
	q.outHueShiftDeg = outHueShiftDeg;
	q.outLumaGain = std::max( outLumaGain, 0.0f );
	q.enabled = 1u;
	q.flags = flags;
	return q;
}

[[nodiscard]] inline DiGradeUniforms
makeNeutralDiGradeUniforms( const MasterGafferAndDiConfig& cfg, uint32_t viewportW,
							uint32_t viewportH ) noexcept {
	DiGradeUniforms u{};
	u.liftRgb = mgdMakeVec3( 0.0f, 0.0f, 0.0f );
	u.gammaRgb = mgdMakeVec3( 1.0f, 1.0f, 1.0f );
	u.gainRgb = mgdMakeVec3( 1.0f, 1.0f, 1.0f );
	u.offsetRgb = mgdMakeVec3( 0.0f, 0.0f, 0.0f );
	for ( uint32_t i = 0u; i < 6u; ++i ) {
		u.hueVsHue[i] = 0.0f;
		u.hueVsSat[i] = 1.0f;
		u.hueVsLuma[i] = 1.0f;
	}
	for ( uint32_t i = 0u; i < 4u; ++i ) {
		u.lumaVsSat[i] = 1.0f;
	}
	u.subtractiveDensityStrength = 0.0f;
	u.hdrMaxCllNits = cfg.diFinishing.defaultHdrMaxCllNits;
	u.hdrTargetDisplayNits = cfg.diFinishing.defaultHdrTargetDisplayNits;
	u.dolbyL1MinMaxAvg[0] = 0.0f;
	u.dolbyL1MinMaxAvg[1] = cfg.diFinishing.defaultHdrMaxCllNits;
	u.dolbyL1MinMaxAvg[2] = cfg.diFinishing.sdrReferenceWhiteNits * 0.18f;
	u.dolbyL2TrimLiftGainSat[0] = 0.0f;
	u.dolbyL2TrimLiftGainSat[1] = 0.0f;
	u.dolbyL2TrimLiftGainSat[2] = 0.0f;
	u.falseColorEnable = 0u;
	u.windowCount = 0u;
	u.qualifierCount = 0u;
	u.viewportDims = mgdMakeU2( viewportW, viewportH );
	u.flags = cfg.enabled ? ( kDiFlagEnabled | kDiFlagEnablePrimary | kDiFlagEnableHueCurves |
							  kDiFlagEnablePowerWindows | kDiFlagEnableQualifiers |
							  kDiFlagEnableSubtractiveDensity | kDiFlagEnableDolbyTrim )
						  : kDiFlagNone;
	u.globalExposureEv = 0.0f;
	u.globalContrast = 1.0f;
	u.contrastPivot = cfg.diFinishing.defaultContrastPivot;
	u.globalSaturation = 1.0f;
	u.sdrReferenceWhiteNits = cfg.diFinishing.sdrReferenceWhiteNits;
	u.dolbyL2MidtonesBias = 0.0f;
	u.falseColorSkinMinIre = cfg.diFinishing.falseColorSkinMinIre;
	u.falseColorSkinMaxIre = cfg.diFinishing.falseColorSkinMaxIre;
	u.clipHighlightIre = cfg.diFinishing.clipHighlightIre;
	u.crushShadowIre = cfg.diFinishing.crushShadowIre;
	u.scopeWidth = cfg.budgets.scopeWidth;
	u.scopeHeight = cfg.budgets.scopeHeight;
	u.vectorscopeSize = cfg.budgets.vectorscopeSize;
	u.pixelCount = viewportW * viewportH;
	u.reserved0 = 0u;
	return u;
}

// ============================================================================
// MasterGafferAndDiEngine: Host C++20 Motivated Gaffer, Grip, Portrait Solver
// & DI Color Finishing Engine (Zero-Cost Disabled Path, 0 Steady-State Allocs)
// ============================================================================
class MasterGafferAndDiEngine {
	MasterGafferAndDiConfig cfg_{};
	bool initialized_ = false;

	struct MovingHeadOpticsTarget {
		float targetZoomAngleRad = 0.4363323f;
		float targetDimmer01 = 1.0f;
	};

	std::vector<PracticalEmitterGpu> practicals_{};
	std::vector<GripHardwareModifierGpu> gripModifiers_{};
	std::vector<MovingHeadFixtureGpu> movingHeads_{};
	std::vector<MovingHeadOpticsTarget> movingHeadOpticsTargets_{};
	std::vector<PowerWindow3DGpu> powerWindows_{};
	std::vector<ChromaQualifierGpu> qualifiers_{};

	// Pre-allocated scratch buffers so Portrait Goal Seeker & CPU Scopes allocate 0 bytes in steady state!
	mutable std::vector<PracticalEmitterGpu> solverPracticalsScratch_{};
	mutable std::vector<GripHardwareModifierGpu> solverGripScratch_{};
	mutable std::vector<uint32_t> cpuWaveformBins_{};
	mutable std::vector<uint32_t> cpuParadeBins_{};
	mutable std::vector<uint32_t> cpuVectorscopeBins_{};
	mutable std::vector<uint32_t> cpuCie1931Bins_{};

	[[nodiscard]] float defaultTargetRatioForStyle( uint32_t style ) const noexcept {
		switch ( style ) {
			case kPortraitRembrandt:
				return cfg_.portraitSolver.rembrandtTargetRatio;
			case kPortraitButterfly:
				return cfg_.portraitSolver.butterflyTargetRatio;
			case kPortraitSplit:
				return cfg_.portraitSolver.splitTargetRatio;
			case kPortraitChiaroscuro:
				return cfg_.portraitSolver.chiaroscuroTargetRatio;
			case kPortraitHighKey:
				return cfg_.portraitSolver.highKeyTargetRatio;
			default:
				return cfg_.portraitSolver.rembrandtTargetRatio;
		}
	}

public:
	MasterGafferAndDiEngine() = default;
	explicit MasterGafferAndDiEngine( const MasterGafferAndDiConfig& cfg ) { init( cfg ); }

	void init( const MasterGafferAndDiConfig& cfg ) {
		cfg_ = cfg;
		practicals_.clear();
		gripModifiers_.clear();
		movingHeads_.clear();
		movingHeadOpticsTargets_.clear();
		powerWindows_.clear();
		qualifiers_.clear();
		solverPracticalsScratch_.clear();
		solverGripScratch_.clear();
		cpuWaveformBins_.clear();
		cpuParadeBins_.clear();
		cpuVectorscopeBins_.clear();
		cpuCie1931Bins_.clear();
		initialized_ = true;

		// Zero-cost disabled path: allocate 0 bytes on heap!
		if ( !cfg_.enabled ) {
			practicals_.shrink_to_fit();
			gripModifiers_.shrink_to_fit();
			movingHeads_.shrink_to_fit();
			movingHeadOpticsTargets_.shrink_to_fit();
			powerWindows_.shrink_to_fit();
			qualifiers_.shrink_to_fit();
			solverPracticalsScratch_.shrink_to_fit();
			solverGripScratch_.shrink_to_fit();
			cpuWaveformBins_.shrink_to_fit();
			cpuParadeBins_.shrink_to_fit();
			cpuVectorscopeBins_.shrink_to_fit();
			cpuCie1931Bins_.shrink_to_fit();
			return;
		}

		practicals_.reserve( cfg_.budgets.maxPracticals );
		gripModifiers_.reserve( cfg_.budgets.maxGripModifiers );
		movingHeads_.reserve( cfg_.budgets.maxMovingHeads );
		movingHeadOpticsTargets_.reserve( cfg_.budgets.maxMovingHeads );
		powerWindows_.reserve( cfg_.budgets.maxPowerWindows3D );
		qualifiers_.reserve( cfg_.budgets.maxChromaQualifiers );

		solverPracticalsScratch_.reserve( size_t( cfg_.budgets.maxPracticals ) + 4u );
		solverGripScratch_.reserve( size_t( cfg_.budgets.maxGripModifiers ) + 2u );

		const size_t waveLen = size_t( cfg_.budgets.scopeWidth ) * size_t( cfg_.budgets.scopeHeight );
		const size_t vecLen = size_t( cfg_.budgets.vectorscopeSize ) * size_t( cfg_.budgets.vectorscopeSize );
		cpuWaveformBins_.assign( waveLen, 0u );
		cpuParadeBins_.assign( 3u * waveLen, 0u );
		cpuVectorscopeBins_.assign( vecLen, 0u );
		cpuCie1931Bins_.assign( vecLen, 0u );
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] const MasterGafferAndDiConfig& config() const noexcept { return cfg_; }

	void clearScene() noexcept {
		practicals_.clear();
		gripModifiers_.clear();
		movingHeads_.clear();
		movingHeadOpticsTargets_.clear();
		powerWindows_.clear();
		qualifiers_.clear();
	}

	void clearPracticals() noexcept { practicals_.clear(); }
	void clearGripModifiers() noexcept { gripModifiers_.clear(); }
	void clearMovingHeads() noexcept {
		movingHeads_.clear();
		movingHeadOpticsTargets_.clear();
	}
	void clearPowerWindows() noexcept { powerWindows_.clear(); }
	void clearChromaQualifiers() noexcept { qualifiers_.clear(); }

	[[nodiscard]] uint32_t registerPractical( const PracticalEmitterGpu& emitter ) noexcept {
		if ( !isEnabled() || practicals_.size() >= cfg_.budgets.maxPracticals ) {
			return kMgdInvalidIndex;
		}
		const uint32_t idx = static_cast<uint32_t>( practicals_.size() );
		practicals_.push_back( emitter );
		return idx;
	}

	[[nodiscard]] uint32_t registerGripModifier( const GripHardwareModifierGpu& mod ) noexcept {
		if ( !isEnabled() || gripModifiers_.size() >= cfg_.budgets.maxGripModifiers ) {
			return kMgdInvalidIndex;
		}
		const uint32_t idx = static_cast<uint32_t>( gripModifiers_.size() );
		gripModifiers_.push_back( mod );
		return idx;
	}

	[[nodiscard]] uint32_t registerMovingHead( const MovingHeadFixtureGpu& fixture ) noexcept {
		if ( !isEnabled() || movingHeads_.size() >= cfg_.budgets.maxMovingHeads ) {
			return kMgdInvalidIndex;
		}
		const uint32_t idx = static_cast<uint32_t>( movingHeads_.size() );
		movingHeads_.push_back( fixture );
		movingHeadOpticsTargets_.push_back( MovingHeadOpticsTarget{
			mgdClamp( fixture.zoomAngleRad, 0.02f, kMgdPi * 0.9f ),
			mgdClamp( fixture.dimmer01, 0.0f, 1.0f ),
		} );
		return idx;
	}

	[[nodiscard]] uint32_t registerPowerWindow3D( const PowerWindow3DGpu& win ) noexcept {
		if ( !isEnabled() || powerWindows_.size() >= cfg_.budgets.maxPowerWindows3D ) {
			return kMgdInvalidIndex;
		}
		const uint32_t idx = static_cast<uint32_t>( powerWindows_.size() );
		powerWindows_.push_back( win );
		return idx;
	}

	[[nodiscard]] uint32_t registerChromaQualifier( const ChromaQualifierGpu& qual ) noexcept {
		if ( !isEnabled() || qualifiers_.size() >= cfg_.budgets.maxChromaQualifiers ) {
			return kMgdInvalidIndex;
		}
		const uint32_t idx = static_cast<uint32_t>( qualifiers_.size() );
		qualifiers_.push_back( qual );
		return idx;
	}

	bool setPowerWindow3DTransform( uint32_t idx, MgdVec3 worldCenter, MgdVec4 rotQuat ) noexcept {
		if ( !isEnabled() || idx >= powerWindows_.size() ) {
			return false;
		}
		powerWindows_[idx].worldCenter = worldCenter;
		powerWindows_[idx].rotQuat = mgdQuatNormalize( rotQuat );
		return true;
	}

	bool setMovingHeadTarget( uint32_t idx, float targetPanRad, float targetTiltRad ) noexcept {
		if ( !isEnabled() || idx >= movingHeads_.size() ) {
			return false;
		}
		movingHeads_[idx].targetPanRad = mgdWrapAnglePi( targetPanRad );
		movingHeads_[idx].targetTiltRad = targetTiltRad;
		return true;
	}

	bool setMovingHeadOpticsTarget( uint32_t idx, float targetZoomAngleRad, float targetDimmer01 ) noexcept {
		if ( !isEnabled() || idx >= movingHeads_.size() || idx >= movingHeadOpticsTargets_.size() ) {
			return false;
		}
		movingHeadOpticsTargets_[idx].targetZoomAngleRad = mgdClamp( targetZoomAngleRad, 0.02f, kMgdPi * 0.9f );
		movingHeadOpticsTargets_[idx].targetDimmer01 = mgdClamp( targetDimmer01, 0.0f, 1.0f );
		return true;
	}

	bool setMovingHeadTarget( uint32_t idx, float targetPanRad, float targetTiltRad, float targetZoomAngleRad,
							  float targetDimmer01 ) noexcept {
		if ( !setMovingHeadTarget( idx, targetPanRad, targetTiltRad ) ) {
			return false;
		}
		return setMovingHeadOpticsTarget( idx, targetZoomAngleRad, targetDimmer01 );
	}

	void stepMovingHeads( float dtSec ) noexcept {
		if ( !isEnabled() || dtSec <= 0.0f ) {
			return;
		}
		const float maxTiltRad = cfg_.gaffer.movingHeadMaxTiltDeg * kMgdDegToRad;
		const float maxZoomStep = std::max( cfg_.gaffer.movingHeadZoomRateRadS, 0.0f ) * dtSec;
		const float maxDimmerStep = std::max( cfg_.gaffer.movingHeadDimmerRatePerS, 0.0f ) * dtSec;
		const size_t count = movingHeads_.size();
		for ( size_t i = 0u; i < count; ++i ) {
			auto& mh = movingHeads_[i];
			if ( ( mh.flags & kMovingHeadFlagEnabled ) == 0u ) {
				continue;
			}
			mgdStepMovingHeadYoke( mh, dtSec, maxTiltRad );
			if ( i < movingHeadOpticsTargets_.size() ) {
				const auto& opt = movingHeadOpticsTargets_[i];
				const float targetZoom = mgdClamp( opt.targetZoomAngleRad, 0.02f, kMgdPi * 0.9f );
				const float deltaZoom = targetZoom - mh.zoomAngleRad;
				mh.zoomAngleRad = mgdClamp(
					mh.zoomAngleRad + mgdClamp( deltaZoom, -maxZoomStep, maxZoomStep ),
					0.02f, kMgdPi * 0.9f );

				const float targetDimmer = mgdClamp( opt.targetDimmer01, 0.0f, 1.0f );
				const float deltaDimmer = targetDimmer - mh.dimmer01;
				mh.dimmer01 = mgdClamp(
					mh.dimmer01 + mgdClamp( deltaDimmer, -maxDimmerStep, maxDimmerStep ),
					0.0f, 1.0f );
			}
		}
	}

	[[nodiscard]] std::span<const PracticalEmitterGpu> practicals() const noexcept { return practicals_; }
	[[nodiscard]] std::span<const GripHardwareModifierGpu> gripModifiers() const noexcept {
		return gripModifiers_;
	}
	[[nodiscard]] std::span<const MovingHeadFixtureGpu> movingHeads() const noexcept { return movingHeads_; }
	[[nodiscard]] std::span<const PowerWindow3DGpu> powerWindows() const noexcept { return powerWindows_; }
	[[nodiscard]] std::span<const ChromaQualifierGpu> chromaQualifiers() const noexcept { return qualifiers_; }

	[[nodiscard]] std::span<const uint32_t> cpuWaveformBins() const noexcept { return cpuWaveformBins_; }
	[[nodiscard]] std::span<const uint32_t> cpuParadeBins() const noexcept { return cpuParadeBins_; }
	[[nodiscard]] std::span<const uint32_t> cpuVectorscopeBins() const noexcept { return cpuVectorscopeBins_; }
	[[nodiscard]] std::span<const uint32_t> cpuCie1931Bins() const noexcept { return cpuCie1931Bins_; }

	[[nodiscard]] GafferEvalUniforms buildGafferUniforms( uint32_t sampleCount, float timeSec = 0.0f,
														  bool enableMotivatedDucking = true ) const noexcept {
		GafferEvalUniforms u{};
		u.ambientRgb = mgdMakeVec3( cfg_.gaffer.defaultAmbientRgb.x, cfg_.gaffer.defaultAmbientRgb.y,
									cfg_.gaffer.defaultAmbientRgb.z );
		u.timeSec = timeSec;
		u.maxNegativeFillAbsorption = cfg_.gaffer.negativeFillAbsorptionLimit;
		u.minDistanceRegM = cfg_.gaffer.minDistanceRegM;
		u.practicalDarknessCeilingGain = cfg_.gaffer.practicalDarknessCeilingGain;
		u.darkRoomFloorLux = cfg_.gaffer.darkRoomFloorLux;
		u.hazerScatterGain = cfg_.gaffer.hazerScatterGain;
		u.practicalCount = static_cast<uint32_t>( practicals_.size() );
		u.gripModifierCount = static_cast<uint32_t>( gripModifiers_.size() );
		u.movingHeadCount = static_cast<uint32_t>( movingHeads_.size() );
		u.sampleCount = sampleCount;
		u.flags = isEnabled()
					  ? ( kGafferEvalEnabled | ( enableMotivatedDucking ? kGafferEvalMotivatedDucking : 0u ) )
					  : kGafferEvalNone;
		return u;
	}

	[[nodiscard]] GafferSurfaceLightingResultGpu
	evalGafferSurfaceSingleCpu( const GafferSurfaceSampleGpu& sample, float timeSec = 0.0f,
								bool enableMotivatedDucking = true ) const noexcept {
		if ( !isEnabled() ) {
			return GafferSurfaceLightingResultGpu{};
		}
		const GafferEvalUniforms u = buildGafferUniforms( 1u, timeSec, enableMotivatedDucking );
		return mgdEvalGafferSurface( sample, practicals_.data(), gripModifiers_.data(), movingHeads_.data(), u );
	}

	void evalGafferSurfaceBatchCpu( std::span<const GafferSurfaceSampleGpu> samples,
									std::span<GafferSurfaceLightingResultGpu> outResults,
									float timeSec = 0.0f, bool enableMotivatedDucking = true ) const noexcept {
		const size_t n = std::min( samples.size(), outResults.size() );
		if ( !isEnabled() || n == 0u ) {
			for ( size_t i = 0u; i < outResults.size(); ++i ) {
				outResults[i] = GafferSurfaceLightingResultGpu{};
			}
			return;
		}
		const GafferEvalUniforms u =
			buildGafferUniforms( static_cast<uint32_t>( n ), timeSec, enableMotivatedDucking );
		for ( size_t i = 0u; i < n; ++i ) {
			outResults[i] =
				mgdEvalGafferSurface( samples[i], practicals_.data(), gripModifiers_.data(), movingHeads_.data(), u );
		}
	}

	// ========================================================================
	// Closed-Loop Portrait Lighting Goal Seeker ("Deakins Engine")
	// Solves physically motivated key / fill / rim + negative-fill floppy
	// placement & intensity to hit target Rembrandt / Butterfly / Split /
	// Chiaroscuro / High-Key key-to-fill ratios while strictly clamping helpers
	// to the scene's physically motivated darkness floor! (0 heap allocs!)
	// ========================================================================
	[[nodiscard]] PortraitGoalSolution solvePortraitLightingGoal( const PortraitGoalRequest& req,
																  float timeSec = 0.0f ) const noexcept {
		PortraitGoalSolution sol{};
		if ( !isEnabled() ) {
			return sol;
		}

		const float targetRatio =
			( req.targetKeyToFillRatio > 1.0f ) ? req.targetKeyToFillRatio : defaultTargetRatioForStyle( req.style );
		sol.targetKeyToFillRatio = targetRatio;

		// Build subject orthonormal face basis (F = face forward, U = world up, R = key lateral side).
		const MgdVec3 F = mgdNormalize3( req.subjectForward, mgdMakeVec3( 1.0f, 0.0f, 0.0f ) );
		const MgdVec3 upWorld =
			( std::abs( F.z ) < 0.96f ) ? mgdMakeVec3( 0.0f, 0.0f, 1.0f ) : mgdMakeVec3( 0.0f, 1.0f, 0.0f );
		const float sideSign = ( req.keySideSign >= 0.0f ) ? 1.0f : -1.0f;
		const MgdVec3 R = mgdScale3( mgdNormalize3( mgdCross3( upWorld, F ), mgdMakeVec3( 0.0f, 1.0f, 0.0f ) ),
									 sideSign );
		const MgdVec3 U = mgdNormalize3( mgdCross3( F, mgdScale3( R, sideSign ) ), mgdMakeVec3( 0.0f, 0.0f, 1.0f ) );

		// Style-specific canonical cinema key angles (azimuth toward R, elevation toward U).
		float keyAzDeg = 45.0f;
		float keyElDeg = 38.0f;
		if ( req.style == kPortraitButterfly ) {
			keyAzDeg = 0.0f;
			keyElDeg = 42.0f;
		} else if ( req.style == kPortraitSplit ) {
			keyAzDeg = 82.0f;
			keyElDeg = 12.0f;
		} else if ( req.style == kPortraitChiaroscuro ) {
			keyAzDeg = 68.0f;
			keyElDeg = 32.0f;
		} else if ( req.style == kPortraitHighKey ) {
			keyAzDeg = 28.0f;
			keyElDeg = 24.0f;
		}

		const float azRad = keyAzDeg * kMgdDegToRad;
		const float elRad = keyElDeg * kMgdDegToRad;
		const MgdVec3 keyDir = mgdNormalize3(
			mgdAdd3( mgdScale3( mgdAdd3( mgdScale3( F, std::cos( azRad ) ), mgdScale3( R, std::sin( azRad ) ) ),
								std::cos( elRad ) ),
					 mgdScale3( U, std::sin( elRad ) ) ),
			F );

		const MgdVec3 fillDir =
			( req.style == kPortraitButterfly )
				? mgdNormalize3( mgdAdd3( mgdScale3( F, 0.78f ), mgdScale3( U, -0.62f ) ), F )
				: mgdNormalize3(
					  mgdAdd3( mgdAdd3( mgdScale3( F, 0.70f ), mgdScale3( R, -0.68f ) ), mgdScale3( U, 0.14f ) ), F );
		const MgdVec3 negFillDir =
			( req.style == kPortraitButterfly )
				? mgdNormalize3( mgdAdd3( mgdScale3( F, 0.45f ), mgdScale3( U, -0.89f ) ), mgdScale3( U, -1.0f ) )
				: mgdNormalize3( mgdAdd3( mgdScale3( F, 0.52f ), mgdScale3( R, -0.85f ) ), mgdScale3( R, -1.0f ) );
		const MgdVec3 rimDir = mgdNormalize3(
			mgdAdd3( mgdAdd3( mgdScale3( F, -0.74f ), mgdScale3( R, -0.45f ) ), mgdScale3( U, 0.49f ) ),
			mgdScale3( F, -1.0f ) );

		const float keyDist = cfg_.portraitSolver.defaultKeyDistanceM;
		const float fillDist = cfg_.portraitSolver.defaultFillDistanceM;
		const float rimDist = cfg_.portraitSolver.defaultRimDistanceM;
		const float negDist = cfg_.portraitSolver.defaultNegFillDistanceM;
		const float headR = std::max( req.headRadiusM, 0.05f );

		sol.keyLightPos = mgdAdd3( req.subjectHeadPos, mgdScale3( keyDir, keyDist ) );
		sol.fillLightPos = mgdAdd3( req.subjectHeadPos, mgdScale3( fillDir, fillDist ) );
		sol.rimLightPos = mgdAdd3( req.subjectHeadPos, mgdScale3( rimDir, rimDist ) );
		sol.negFillPos = mgdAdd3( req.subjectHeadPos, mgdScale3( negFillDir, negDist ) );

		// Key and fill face probe points on the subject head sphere.
		const MgdVec3 nKey =
			( req.style == kPortraitButterfly )
				? mgdNormalize3( mgdAdd3( mgdScale3( F, 0.85f ), mgdScale3( U, 0.52f ) ), F )
				: mgdNormalize3( mgdAdd3( mgdScale3( F, 0.78f ), mgdScale3( R, 0.62f ) ), F );
		const MgdVec3 nFill =
			( req.style == kPortraitButterfly )
				? mgdNormalize3( mgdAdd3( mgdScale3( F, 0.75f ), mgdScale3( U, -0.66f ) ), F )
				: mgdNormalize3( mgdAdd3( mgdScale3( F, 0.78f ), mgdScale3( R, -0.62f ) ), F );

		GafferSurfaceSampleGpu keySample{};
		keySample.worldPos = mgdAdd3( req.subjectHeadPos, mgdScale3( nKey, headR ) );
		keySample.normal = nKey;
		keySample.roughness = 0.45f;
		keySample.ambientFillLux = std::max( req.ambientFillLux, 0.0f );
		keySample.viewDir = mgdNormalize3( mgdSub3( req.cameraPos, keySample.worldPos ), F );

		GafferSurfaceSampleGpu fillSample{};
		fillSample.worldPos = mgdAdd3( req.subjectHeadPos, mgdScale3( nFill, headR ) );
		fillSample.normal = nFill;
		fillSample.roughness = 0.45f;
		fillSample.ambientFillLux = std::max( req.ambientFillLux, 0.0f );
		fillSample.viewDir = mgdNormalize3( mgdSub3( req.cameraPos, fillSample.worldPos ), F );

		// Measure scene incident motivated illuminance (practicals + visible moving heads + scattered bounce/haze)
		// matching mgdEvalGafferSurface so helper ducking knees are exact even through dense grip packages!
		const GafferEvalUniforms baseU = buildGafferUniforms( 1u, timeSec, true );
		const float minReg = cfg_.gaffer.minDistanceRegM;
		auto computeMotivatedCeilingAt = [&]( MgdVec3 probePos ) noexcept -> float {
			float incLux = 0.0f;
			for ( const auto& em : practicals_ ) {
				if ( ( em.flags & kPracticalFlagEnabled ) == 0u ||
					 ( em.flags & kPracticalFlagMotivatedHelper ) != 0u || em.candela <= 0.0f ) {
					continue;
				}
				const MgdVec3 toL = mgdSub3( em.worldPos, probePos );
				const float distSq = mgdLenSq3( toL );
				const float dist = mgdSqrt( distSq );
				const MgdVec3 L =
					( dist > 1.0e-5f ) ? mgdScale3( toL, 1.0f / dist ) : mgdMakeVec3( 0.0f, 0.0f, 1.0f );
				float dirAtten = 1.0f;
				if ( ( em.flags & kPracticalFlagDirectional ) != 0u ) {
					const MgdVec3 fwd = mgdNormalize3( em.forwardDir, mgdMakeVec3( 0.0f, 0.0f, -1.0f ) );
					dirAtten = mgdSmoothstep( 0.15f, 0.85f, mgdDot3( mgdScale3( L, -1.0f ), fwd ) );
					if ( dirAtten <= 1.0e-5f ) {
						continue;
					}
				}
				const float rEff = std::max( em.sourceRadiusM, minReg );
				const float invSq = em.candela / ( distSq + rEff * rEff );
				const MgdVec3 rawIrr = mgdScale3( em.rgbColor, invSq * dirAtten );
				float gripTrans = 1.0f;
				float gripSoft = 0.0f;
				float gripCookie = 1.0f;
				MgdVec3 gripBounce = mgdMakeVec3( 0.0f, 0.0f, 0.0f );
				uint32_t tmpMask = 0u;
				mgdEvalGripChainOnLightRay( probePos, L, dist, rawIrr, gripModifiers_.data(),
											static_cast<uint32_t>( gripModifiers_.size() ), baseU, gripTrans,
											gripSoft, gripCookie, gripBounce, tmpMask );
				incLux += std::max( mgdLumaRec709( rawIrr ), 0.0f ) * gripTrans +
						  std::max( mgdLumaRec709( gripBounce ), 0.0f );
			}
			for ( const auto& mh : movingHeads_ ) {
				if ( ( mh.flags & kMovingHeadFlagEnabled ) == 0u || mh.dimmer01 <= 1.0e-5f ) {
					continue;
				}
				float strobeGain = 1.0f;
				if ( mh.strobeHz > 1.0e-4f ) {
					const float phase = mgdFract( timeSec * mh.strobeHz );
					strobeGain = ( ( mh.flags & kMovingHeadFlagStrobeSmooth ) != 0u )
									 ? ( 0.5f + 0.5f * mgdCos( phase * kMgdTwoPi ) )
									 : ( ( phase < 0.5f ) ? 1.0f : 0.0f );
					if ( strobeGain <= 1.0e-5f ) {
						continue;
					}
				}
				const MgdVec3 toL = mgdSub3( mh.worldPos, probePos );
				const float distSq = mgdLenSq3( toL );
				const float dist = mgdSqrt( distSq );
				const MgdVec3 L =
					( dist > 1.0e-5f ) ? mgdScale3( toL, 1.0f / dist ) : mgdMakeVec3( 0.0f, 0.0f, 1.0f );
				const MgdVec3 dirFromLight = mgdScale3( L, -1.0f );
				MgdVec3 mhFwd{};
				MgdVec3 mhT{};
				MgdVec3 mhB{};
				mgdBuildMovingHeadBasis( mh.panRad, mh.tiltRad, mhFwd, mhT, mhB );
				const float cosBeam = mgdDot3( dirFromLight, mhFwd );
				if ( cosBeam <= 1.0e-4f ) {
					continue;
				}
				const float theta = mgdAcos( cosBeam );
				const float halfZoom =
					0.5f * mgdClamp( mh.zoomAngleRad, 2.0f * kMgdDegToRad, 120.0f * kMgdDegToRad ) *
					( 0.25f + 0.75f * mgdClamp( mh.iris01, 0.0f, 1.0f ) );
				const float frostSpread = 1.0f + 0.65f * mgdClamp( mh.frost01, 0.0f, 1.0f );
				const float coneAtten =
					1.0f - mgdSmoothstep( halfZoom * ( 0.78f / frostSpread ), halfZoom * ( 1.15f * frostSpread ), theta );
				if ( coneAtten <= 1.0e-5f ) {
					continue;
				}
				const float tanHalf = mgdMax( mgdTan( halfZoom ), 1.0e-3f );
				const float uNorm = ( mgdDot3( dirFromLight, mhT ) / cosBeam ) / tanHalf;
				const float vNorm = ( mgdDot3( dirFromLight, mhB ) / cosBeam ) / tanHalf;
				float goboGain = mgdEvalMovingHeadGobo( uNorm, vNorm, mh.goboIndex, mh.frost01 );
				if ( mh.prismFacets >= 2u ) {
					const float r = mgdSqrt( uNorm * uNorm + vNorm * vNorm );
					const float prismMod =
						0.55f + 0.45f * mgdCos( float( mh.prismFacets ) * ( uNorm * 1.5f + vNorm * 1.5f ) );
					goboGain *= mgdMix( 1.0f, mgdClamp( prismMod, 0.15f, 1.0f ), mgdSmoothstep( 0.15f, 0.85f, r ) );
				}
				const float totalGain =
					mgdClamp( mh.dimmer01, 0.0f, 1.0f ) * strobeGain * coneAtten * goboGain /
					( distSq + minReg * minReg );
				const MgdVec3 rawIrr = mgdScale3( mh.rgbColor, totalGain );
				float gripTrans = 1.0f;
				float gripSoft = 0.0f;
				float gripCookie = 1.0f;
				MgdVec3 gripBounce = mgdMakeVec3( 0.0f, 0.0f, 0.0f );
				uint32_t tmpMask = 0u;
				mgdEvalGripChainOnLightRay( probePos, L, dist, rawIrr, gripModifiers_.data(),
											static_cast<uint32_t>( gripModifiers_.size() ), baseU, gripTrans,
											gripSoft, gripCookie, gripBounce, tmpMask );
				incLux += std::max( mgdLumaRec709( rawIrr ), 0.0f ) * gripTrans +
						  std::max( mgdLumaRec709( gripBounce ), 0.0f );
			}
			return incLux * cfg_.gaffer.practicalDarknessCeilingGain + cfg_.gaffer.darkRoomFloorLux;
		};

		// Populate pre-reserved scratch buffers with existing non-helper practicals (0 heap allocs!).
		solverPracticalsScratch_.clear();
		for ( const auto& p : practicals_ ) {
			if ( ( p.flags & kPracticalFlagMotivatedHelper ) == 0u ) {
				solverPracticalsScratch_.push_back( p );
			}
		}
		GafferEvalUniforms baseEvalU = baseU;
		baseEvalU.practicalCount = static_cast<uint32_t>( solverPracticalsScratch_.size() );
		const GafferSurfaceLightingResultGpu baseKeyRes = mgdEvalGafferSurface(
			keySample, solverPracticalsScratch_.data(), gripModifiers_.data(), movingHeads_.data(), baseEvalU );
		const GafferSurfaceLightingResultGpu baseFillRes = mgdEvalGafferSurface(
			fillSample, solverPracticalsScratch_.data(), gripModifiers_.data(), movingHeads_.data(), baseEvalU );
		const float motivatedCeilingLux = computeMotivatedCeilingAt( req.subjectHeadPos );
		const float keyCeilLux = computeMotivatedCeilingAt( keySample.worldPos );
		const float fillCeilLux = computeMotivatedCeilingAt( fillSample.worldPos );
		sol.motivatedCeilingLux = motivatedCeilingLux;

		const size_t keySlot = solverPracticalsScratch_.size();
		solverPracticalsScratch_.push_back( makePracticalEmitter(
			sol.keyLightPos, 0.0f, mgdMakeVec3( 1.0f, 1.0f, 1.0f ), cfg_.gaffer.minDistanceRegM,
			kPracticalFlagEnabled | kPracticalFlagMotivatedHelper ) );
		const size_t fillSlot = solverPracticalsScratch_.size();
		solverPracticalsScratch_.push_back( makePracticalEmitter(
			sol.fillLightPos, 0.0f, mgdMakeVec3( 1.0f, 1.0f, 1.0f ), cfg_.gaffer.minDistanceRegM,
			kPracticalFlagEnabled | kPracticalFlagMotivatedHelper ) );

		solverGripScratch_.clear();
		for ( const auto& g : gripModifiers_ ) {
			solverGripScratch_.push_back( g );
		}
		const size_t negSlot = solverGripScratch_.size();
		const float negHalf = cfg_.portraitSolver.defaultNegFillHalfExtentM;
		solverGripScratch_.push_back( makeGripNegativeFillFloppy(
			sol.negFillPos, mgdScale3( negFillDir, -1.0f ), mgdMakeVec2( negHalf, negHalf ), 0.0f, true ) );
		solverGripScratch_[negSlot].flags = 0u;

		GafferEvalUniforms evalU = buildGafferUniforms( 1u, timeSec, true );
		evalU.practicalCount = static_cast<uint32_t>( solverPracticalsScratch_.size() );
		evalU.gripModifierCount = static_cast<uint32_t>( solverGripScratch_.size() );

		// Measure exact effective grip-chain sensitivities (dLux/dCd and dFill/dNegAbs) with 0 heap allocs.
		GafferEvalUniforms probeU = evalU;
		probeU.flags &= ~kGafferEvalMotivatedDucking;
		solverPracticalsScratch_[keySlot].candela = 1.0f;
		const GafferSurfaceLightingResultGpu probeKeyRes = mgdEvalGafferSurface(
			keySample, solverPracticalsScratch_.data(), solverGripScratch_.data(), movingHeads_.data(), probeU );
		solverPracticalsScratch_[keySlot].candela = 0.0f;
		solverPracticalsScratch_[fillSlot].candela = 1.0f;
		const GafferSurfaceLightingResultGpu probeFillRes = mgdEvalGafferSurface(
			fillSample, solverPracticalsScratch_.data(), solverGripScratch_.data(), movingHeads_.data(), probeU );
		solverPracticalsScratch_[fillSlot].candela = 0.0f;

		const float maxNegAbs = cfg_.gaffer.negativeFillAbsorptionLimit;
		solverGripScratch_[negSlot].absorptionFactor01 = maxNegAbs;
		solverGripScratch_[negSlot].flags = static_cast<uint16_t>( kGripFlagEnabled | kGripFlagTwoSided );
		const GafferSurfaceLightingResultGpu probeNegFillRes = mgdEvalGafferSurface(
			fillSample, solverPracticalsScratch_.data(), solverGripScratch_.data(), movingHeads_.data(), evalU );
		solverGripScratch_[negSlot].absorptionFactor01 = 0.0f;
		solverGripScratch_[negSlot].flags = 0u;

		const float dKeyPerCd = std::max( probeKeyRes.totalIlluminanceLux - baseKeyRes.totalIlluminanceLux, 1.0e-4f );
		const float dFillPerCd =
			std::max( probeFillRes.totalIlluminanceLux - baseFillRes.totalIlluminanceLux, 1.0e-4f );
		const float ambSlope =
			std::max( ( baseFillRes.totalIlluminanceLux - probeNegFillRes.totalIlluminanceLux ) /
						  std::max( maxNegAbs, 0.05f ),
					  1.0e-3f );

		// Cap keyCd/fillCd strictly at each probe's motivated ducking knee so excess candela never floods the shadow cheek.
		const float maxHelperKeyCd = keyCeilLux / dKeyPerCd;
		const float maxHelperFillCd = fillCeilLux / dFillPerCd;

		const float desiredKeyTotal = std::max( req.desiredKeyLux, 1.0e-3f );
		const float keyGoalLux =
			std::min( desiredKeyTotal, baseKeyRes.totalIlluminanceLux + keyCeilLux );

		float keyCd =
			std::clamp( std::max( keyGoalLux - baseKeyRes.totalIlluminanceLux, 0.0f ) / dKeyPerCd, 0.0f,
						maxHelperKeyCd );
		float fillCd = 0.0f;
		float negAbs = 0.0f;

		float achievedKey = 0.0f;
		float achievedFill = 0.0f;
		float achievedRatio = 1.0f;
		float relErr = 1.0f;
		uint32_t iterUsed = 0u;
		uint32_t converged = 0u;

		const uint32_t maxIters = std::max( cfg_.portraitSolver.maxSolverIterations, 2u );
		for ( uint32_t iter = 0u; iter < maxIters; ++iter ) {
			iterUsed = iter + 1u;
			solverPracticalsScratch_[keySlot].candela = keyCd;
			solverPracticalsScratch_[fillSlot].candela = fillCd;
			solverGripScratch_[negSlot].absorptionFactor01 = negAbs;
			solverGripScratch_[negSlot].flags =
				( negAbs > 1.0e-5f ) ? static_cast<uint16_t>( kGripFlagEnabled | kGripFlagTwoSided ) : 0u;

			const GafferSurfaceLightingResultGpu rK = mgdEvalGafferSurface(
				keySample, solverPracticalsScratch_.data(), solverGripScratch_.data(), movingHeads_.data(), evalU );
			const GafferSurfaceLightingResultGpu rF = mgdEvalGafferSurface(
				fillSample, solverPracticalsScratch_.data(), solverGripScratch_.data(), movingHeads_.data(), evalU );

			achievedKey = rK.totalIlluminanceLux;
			achievedFill = rF.totalIlluminanceLux;
			achievedRatio = achievedKey / std::max( achievedFill, 1.0e-5f );
			relErr = std::fabs( achievedRatio - targetRatio ) / targetRatio;

			if ( relErr <= cfg_.portraitSolver.keyToFillTolerance && iter >= 1u ) {
				converged = 1u;
				break;
			}

			// 1. Track target key illuminance (strictly bounded by motivated ducking knee!).
			const float keyErr = keyGoalLux - achievedKey;
			keyCd = std::clamp( keyCd + 0.70f * ( keyErr / dKeyPerCd ), 0.0f, maxHelperKeyCd );

			// 2. Track target fill illuminance for exact key-to-fill contrast ratio!
			const float fillGoalLux = std::max( achievedKey, 1.0e-3f ) / targetRatio;
			const float fillErr = fillGoalLux - achievedFill;
			if ( fillErr > 0.0f ) {
				if ( negAbs > 1.0e-4f ) {
					negAbs = std::max( negAbs - 0.65f * ( fillErr / ambSlope ), 0.0f );
				} else {
					fillCd = std::clamp( fillCd + 0.70f * ( fillErr / dFillPerCd ), 0.0f, maxHelperFillCd );
				}
			} else {
				if ( fillCd > 1.0e-4f ) {
					fillCd = std::max( fillCd + 0.70f * ( fillErr / dFillPerCd ), 0.0f );
				} else {
					negAbs = std::clamp( negAbs + 0.70f * ( ( -fillErr ) / ambSlope ), 0.0f, maxNegAbs );
				}
			}
		}

		// Final verification pass with solved parameters.
		solverPracticalsScratch_[keySlot].candela = keyCd;
		solverPracticalsScratch_[fillSlot].candela = fillCd;
		solverGripScratch_[negSlot].absorptionFactor01 = negAbs;
		solverGripScratch_[negSlot].flags =
			( negAbs > 1.0e-5f ) ? static_cast<uint16_t>( kGripFlagEnabled | kGripFlagTwoSided ) : 0u;
		const GafferSurfaceLightingResultGpu finalK = mgdEvalGafferSurface(
			keySample, solverPracticalsScratch_.data(), solverGripScratch_.data(), movingHeads_.data(), evalU );
		const GafferSurfaceLightingResultGpu finalF = mgdEvalGafferSurface(
			fillSample, solverPracticalsScratch_.data(), solverGripScratch_.data(), movingHeads_.data(), evalU );

		sol.keyCandela = keyCd;
		sol.fillCandela = fillCd;
		const float rimScale = cfg_.portraitSolver.rimToKeyRatio * ( ( rimDist * rimDist ) / ( keyDist * keyDist ) );
		sol.rimCandela = std::min( keyCd * rimScale, maxHelperKeyCd );
		sol.negFillAbsorption01 = negAbs;
		sol.achievedKeyLux = finalK.totalIlluminanceLux;
		sol.achievedFillLux = finalF.totalIlluminanceLux;
		sol.achievedKeyToFillRatio = sol.achievedKeyLux / std::max( sol.achievedFillLux, 1.0e-5f );
		sol.relativeRatioError = std::fabs( sol.achievedKeyToFillRatio - targetRatio ) / targetRatio;
		sol.converged =
			( converged != 0u || sol.relativeRatioError <= cfg_.portraitSolver.keyToFillTolerance ) ? 1u : 0u;
		sol.iterationsUsed = iterUsed;
		return sol;
	}

	// ========================================================================
	// DI Color Finishing & Technical Scopes (Deterministic CPU Reference)
	// ========================================================================
	[[nodiscard]] DiGradeUniforms prepareDiUniforms( DiGradeUniforms u, uint32_t pixelCount ) const noexcept {
		u.windowCount = static_cast<uint32_t>( powerWindows_.size() );
		u.qualifierCount = static_cast<uint32_t>( qualifiers_.size() );
		u.subtractiveDensityStrength =
			std::clamp( u.subtractiveDensityStrength, 0.0f, cfg_.diFinishing.maxSubtractiveDensityStrength );
		u.scopeWidth = cfg_.budgets.scopeWidth;
		u.scopeHeight = cfg_.budgets.scopeHeight;
		u.vectorscopeSize = cfg_.budgets.vectorscopeSize;
		u.falseColorSkinMinIre = cfg_.diFinishing.falseColorSkinMinIre;
		u.falseColorSkinMaxIre = cfg_.diFinishing.falseColorSkinMaxIre;
		u.clipHighlightIre = cfg_.diFinishing.clipHighlightIre;
		u.crushShadowIre = cfg_.diFinishing.crushShadowIre;
		u.pixelCount = pixelCount;
		if ( !isEnabled() ) {
			u.flags = kDiFlagNone;
		}
		return u;
	}

	[[nodiscard]] DiPixelOutputGpu evalDiPixelSingleCpu( const DiPixelInputGpu& px,
														 const DiGradeUniforms& rawU ) const noexcept {
		if ( !isEnabled() ) {
			return DiPixelOutputGpu{};
		}
		const DiGradeUniforms u = prepareDiUniforms( rawU, 1u );
		return mgdEvalDiPixel( px, powerWindows_.data(), qualifiers_.data(), u );
	}

	void evalDiPixelsBatchCpu( std::span<const DiPixelInputGpu> inPixels,
							   std::span<DiPixelOutputGpu> outPixels,
							   const DiGradeUniforms& rawU ) const noexcept {
		const size_t n = std::min( inPixels.size(), outPixels.size() );
		if ( !isEnabled() || n == 0u ) {
			for ( size_t i = 0u; i < outPixels.size(); ++i ) {
				outPixels[i] = DiPixelOutputGpu{};
			}
			return;
		}
		const DiGradeUniforms u = prepareDiUniforms( rawU, static_cast<uint32_t>( n ) );
		for ( size_t i = 0u; i < n; ++i ) {
			outPixels[i] = mgdEvalDiPixel( inPixels[i], powerWindows_.data(), qualifiers_.data(), u );
		}
	}

	[[nodiscard]] TechnicalScopesSummaryGpu
	accumulateTechnicalScopesCpu( std::span<const DiPixelOutputGpu> gradedPixels,
								  const DiGradeUniforms& rawU ) const noexcept {
		if ( !isEnabled() || gradedPixels.empty() ) {
			return TechnicalScopesSummaryGpu{};
		}
		std::fill( cpuWaveformBins_.begin(), cpuWaveformBins_.end(), 0u );
		std::fill( cpuParadeBins_.begin(), cpuParadeBins_.end(), 0u );
		std::fill( cpuVectorscopeBins_.begin(), cpuVectorscopeBins_.end(), 0u );
		std::fill( cpuCie1931Bins_.begin(), cpuCie1931Bins_.end(), 0u );

		const uint32_t n = static_cast<uint32_t>( gradedPixels.size() );
		const DiGradeUniforms u = prepareDiUniforms( rawU, n );

		TechnicalScopesAtomicGpu atom{};
		for ( uint32_t w = 0u; w < kScopeAtomWordCount; ++w ) {
			atom.words[w] = 0u;
		}
		atom.words[kScopeAtomMinLumaBits] = kMgdFloatMaxBits;

		for ( uint32_t tid = 0u; tid < n; ++tid ) {
			const DiPixelOutputGpu& pxOut = gradedPixels[tid];
			uint32_t waveIdx = 0u;
			uint32_t paradeR = 0u;
			uint32_t paradeG = 0u;
			uint32_t paradeB = 0u;
			uint32_t vecIdx = 0u;
			uint32_t cieIdx = 0u;
			float pixelPeakNits = 0.0f;
			mgdComputeScopeBins( tid, pxOut, u, waveIdx, paradeR, paradeG, paradeB, vecIdx, cieIdx, pixelPeakNits );

			if ( waveIdx < cpuWaveformBins_.size() ) {
				++cpuWaveformBins_[waveIdx];
			}
			if ( paradeR < cpuParadeBins_.size() ) {
				++cpuParadeBins_[paradeR];
			}
			if ( paradeG < cpuParadeBins_.size() ) {
				++cpuParadeBins_[paradeG];
			}
			if ( paradeB < cpuParadeBins_.size() ) {
				++cpuParadeBins_[paradeB];
			}
			if ( vecIdx < cpuVectorscopeBins_.size() ) {
				++cpuVectorscopeBins_[vecIdx];
			}
			if ( cieIdx < cpuCie1931Bins_.size() ) {
				++cpuCie1931Bins_[cieIdx];
			}

			const uint32_t lumaBits = mgdFloatToBits( mgdMax( pxOut.lumaIre, 0.0f ) );
			const uint32_t cllBits = mgdFloatToBits( mgdMax( pixelPeakNits, 0.0f ) );
			atom.words[kScopeAtomMinLumaBits] = std::min( atom.words[kScopeAtomMinLumaBits], lumaBits );
			atom.words[kScopeAtomMaxLumaBits] = std::max( atom.words[kScopeAtomMaxLumaBits], lumaBits );
			atom.words[kScopeAtomPeakCllBits] = std::max( atom.words[kScopeAtomPeakCllBits], cllBits );

			const uint32_t qLuma = mgdQuantizeScopeLuma( pxOut.lumaIre );
			const uint32_t prevLuma = atom.words[kScopeAtomSumLumaLo];
			atom.words[kScopeAtomSumLumaLo] = prevLuma + qLuma;
			if ( atom.words[kScopeAtomSumLumaLo] < prevLuma ) {
				++atom.words[kScopeAtomSumLumaHi];
			}

			const uint32_t qFall = mgdQuantizeScopeFall( pixelPeakNits );
			const uint32_t prevFall = atom.words[kScopeAtomSumFallLo];
			atom.words[kScopeAtomSumFallLo] = prevFall + qFall;
			if ( atom.words[kScopeAtomSumFallLo] < prevFall ) {
				++atom.words[kScopeAtomSumFallHi];
			}

			if ( ( pxOut.diagFlags & kDiDiagClippedHighlight ) != 0u ) {
				++atom.words[kScopeAtomClippedPixels];
			}
			if ( ( pxOut.diagFlags & kDiDiagCrushedShadow ) != 0u ) {
				++atom.words[kScopeAtomCrushedPixels];
			}
			if ( ( pxOut.diagFlags & kDiDiagOutOfRec709Gamut ) != 0u ) {
				++atom.words[kScopeAtomOutOfGamutPixels];
			}
			if ( ( pxOut.diagFlags & kDiDiagFalseColorSkinTone ) != 0u ) {
				++atom.words[kScopeAtomSkinTonePixels];
			}
			++atom.words[kScopeAtomTotalPixels];
		}

		return mgdFinalizeScopeSummary( atom );
	}
};

// ============================================================================
// Apple Silicon Metal 3.1 GPU Compute Engine (`#ifdef __OBJC__`)
//   - Zero-cost disabled path (0 VRAM bytes allocated when cfg.enabled == false)
//   - Strictly audits total VRAM <= cfg.budgets.maxVramBudgetBytes (< 8 MiB!)
//   - Kernels: gafferEvalGripAndMovingHeads, diApplyGradeWindowsAndQualifiers,
//              diAccumulateTechnicalScopes
// ============================================================================
#if defined( __OBJC__ ) && defined( __APPLE__ )

class MasterGafferAndDiGpuEngine {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;

	id<MTLComputePipelineState> pGafferEval_ = nil;
	id<MTLComputePipelineState> pDiGrade_ = nil;
	id<MTLComputePipelineState> pDiScopes_ = nil;
	id<MTLComputePipelineState> pDiGradeFrameTex_ = nil;

	id<MTLBuffer> bufPracticals_ = nil;
	id<MTLBuffer> bufGripMods_ = nil;
	id<MTLBuffer> bufMovingHeads_ = nil;
	id<MTLBuffer> bufGafferSamples_ = nil;
	id<MTLBuffer> bufGafferResults_ = nil;

	id<MTLBuffer> bufPowerWindows_ = nil;
	id<MTLBuffer> bufQualifiers_ = nil;
	id<MTLBuffer> bufDiPixelsIn_ = nil;
	id<MTLBuffer> bufDiPixelsOut_ = nil;

	id<MTLBuffer> bufWaveform_ = nil;
	id<MTLBuffer> bufParade_ = nil;
	id<MTLBuffer> bufVectorscope_ = nil;
	id<MTLBuffer> bufCie1931_ = nil;
	id<MTLBuffer> bufScopeAccum_ = nil;

	MasterGafferAndDiConfig cfg_{};
	uint64_t vramBytesAllocated_ = 0ull;
	uint32_t uploadedPracticals_ = 0u;
	uint32_t uploadedGripMods_ = 0u;
	uint32_t uploadedMovingHeads_ = 0u;
	uint32_t uploadedPowerWindows_ = 0u;
	uint32_t uploadedQualifiers_ = 0u;
	uint32_t lastGafferSampleCount_ = 0u;
	uint32_t lastDiPixelCount_ = 0u;
	TechnicalScopesSummaryGpu lastScopeSummary_{};
	bool initialized_ = false;

	static void requireOrThrow( bool ok, const char* msg ) {
		if ( !ok ) {
			throw std::runtime_error( msg );
		}
	}

	static id<MTLComputePipelineState> makePipeline( id<MTLDevice> dev, id<MTLLibrary> lib,
													 const char* fnName ) {
		id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:fnName]];
		requireOrThrow( fn != nil, fnName );
		NSError* err = nil;
		id<MTLComputePipelineState> pso = [dev newComputePipelineStateWithFunction:fn error:&err];
		if ( pso == nil ) {
			throw std::runtime_error( err ? err.localizedDescription.UTF8String : fnName );
		}
		return pso;
	}

public:
	MasterGafferAndDiGpuEngine() = default;

	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const MasterGafferAndDiConfig& cfg ) {
		cfg_ = cfg;
		vramBytesAllocated_ = 0ull;
		uploadedPracticals_ = 0u;
		uploadedGripMods_ = 0u;
		uploadedMovingHeads_ = 0u;
		uploadedPowerWindows_ = 0u;
		uploadedQualifiers_ = 0u;
		lastGafferSampleCount_ = 0u;
		lastDiPixelCount_ = 0u;
		lastScopeSummary_ = TechnicalScopesSummaryGpu{};
		initialized_ = false;

		pGafferEval_ = nil;
		pDiGrade_ = nil;
		pDiScopes_ = nil;
		pDiGradeFrameTex_ = nil;
		bufPracticals_ = nil;
		bufGripMods_ = nil;
		bufMovingHeads_ = nil;
		bufGafferSamples_ = nil;
		bufGafferResults_ = nil;
		bufPowerWindows_ = nil;
		bufQualifiers_ = nil;
		bufDiPixelsIn_ = nil;
		bufDiPixelsOut_ = nil;
		bufWaveform_ = nil;
		bufParade_ = nil;
		bufVectorscope_ = nil;
		bufCie1931_ = nil;
		bufScopeAccum_ = nil;

		// Zero-cost disabled path: allocate 0 GPU resources!
		if ( !cfg_.enabled ) {
			gpu_ = dev;
			queue_ = q;
			initialized_ = true;
			return;
		}

		requireOrThrow( dev != nil && q != nil && lib != nil,
						"MasterGafferAndDiGpuEngine::init requires valid Metal device/queue/library" );
		const uint64_t estVram = cfg_.estimateGpuVramBytes();
		requireOrThrow( estVram <= uint64_t( cfg_.budgets.maxVramBudgetBytes ),
						"MasterGafferAndDiGpuEngine VRAM exceeds configured max_vram_budget_bytes" );

		gpu_ = dev;
		queue_ = q;
		pGafferEval_ = makePipeline( gpu_, lib, "gafferEvalGripAndMovingHeads" );
		pDiGrade_ = makePipeline( gpu_, lib, "diApplyGradeWindowsAndQualifiers" );
		pDiScopes_ = makePipeline( gpu_, lib, "diAccumulateTechnicalScopes" );
		if ( [lib newFunctionWithName:@"diApplyGradeFrameTexture"] != nil ) {
			pDiGradeFrameTex_ = makePipeline( gpu_, lib, "diApplyGradeFrameTexture" );
		}

		const MTLResourceOptions shrd = MTLResourceStorageModeShared;
		const size_t waveLen = size_t( cfg_.budgets.scopeWidth ) * size_t( cfg_.budgets.scopeHeight );
		const size_t vecLen = size_t( cfg_.budgets.vectorscopeSize ) * size_t( cfg_.budgets.vectorscopeSize );

		bufPracticals_ = [gpu_ newBufferWithLength:size_t( cfg_.budgets.maxPracticals ) *
												  sizeof( PracticalEmitterGpu )
										   options:shrd];
		bufGripMods_ = [gpu_ newBufferWithLength:size_t( cfg_.budgets.maxGripModifiers ) *
												 sizeof( GripHardwareModifierGpu )
										 options:shrd];
		bufMovingHeads_ = [gpu_ newBufferWithLength:size_t( cfg_.budgets.maxMovingHeads ) *
												   sizeof( MovingHeadFixtureGpu )
											options:shrd];
		bufGafferSamples_ = [gpu_ newBufferWithLength:size_t( cfg_.budgets.maxGafferSamples ) *
													 sizeof( GafferSurfaceSampleGpu )
											  options:shrd];
		bufGafferResults_ = [gpu_ newBufferWithLength:size_t( cfg_.budgets.maxGafferSamples ) *
													 sizeof( GafferSurfaceLightingResultGpu )
											  options:shrd];
		bufPowerWindows_ = [gpu_ newBufferWithLength:size_t( cfg_.budgets.maxPowerWindows3D ) *
													 sizeof( PowerWindow3DGpu )
											 options:shrd];
		bufQualifiers_ = [gpu_ newBufferWithLength:size_t( cfg_.budgets.maxChromaQualifiers ) *
												   sizeof( ChromaQualifierGpu )
										   options:shrd];
		bufDiPixelsIn_ = [gpu_ newBufferWithLength:size_t( cfg_.budgets.maxDiPixels ) *
												   sizeof( DiPixelInputGpu )
										   options:shrd];
		bufDiPixelsOut_ = [gpu_ newBufferWithLength:size_t( cfg_.budgets.maxDiPixels ) *
													sizeof( DiPixelOutputGpu )
											options:shrd];
		bufWaveform_ = [gpu_ newBufferWithLength:waveLen * sizeof( uint32_t ) options:shrd];
		bufParade_ = [gpu_ newBufferWithLength:3u * waveLen * sizeof( uint32_t ) options:shrd];
		bufVectorscope_ = [gpu_ newBufferWithLength:vecLen * sizeof( uint32_t ) options:shrd];
		bufCie1931_ = [gpu_ newBufferWithLength:vecLen * sizeof( uint32_t ) options:shrd];
		bufScopeAccum_ = [gpu_ newBufferWithLength:sizeof( TechnicalScopesAtomicGpu ) options:shrd];

		requireOrThrow( bufPracticals_ && bufGripMods_ && bufMovingHeads_ && bufGafferSamples_ &&
							bufGafferResults_ && bufPowerWindows_ && bufQualifiers_ && bufDiPixelsIn_ &&
							bufDiPixelsOut_ && bufWaveform_ && bufParade_ && bufVectorscope_ && bufCie1931_ &&
							bufScopeAccum_,
						"MasterGafferAndDiGpuEngine MTLBuffer allocation failed" );

		vramBytesAllocated_ =
			uint64_t( bufPracticals_.length ) + uint64_t( bufGripMods_.length ) +
			uint64_t( bufMovingHeads_.length ) + uint64_t( bufGafferSamples_.length ) +
			uint64_t( bufGafferResults_.length ) + uint64_t( bufPowerWindows_.length ) +
			uint64_t( bufQualifiers_.length ) + uint64_t( bufDiPixelsIn_.length ) +
			uint64_t( bufDiPixelsOut_.length ) + uint64_t( bufWaveform_.length ) +
			uint64_t( bufParade_.length ) + uint64_t( bufVectorscope_.length ) +
			uint64_t( bufCie1931_.length ) + uint64_t( bufScopeAccum_.length );
		initialized_ = true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] uint64_t vramBytesAllocated() const noexcept { return vramBytesAllocated_; }
	[[nodiscard]] const MasterGafferAndDiConfig& config() const noexcept { return cfg_; }

	void uploadFromHost( const MasterGafferAndDiEngine& host ) noexcept {
		if ( !isEnabled() ) {
			return;
		}
		const auto pr = host.practicals();
		const auto gm = host.gripModifiers();
		const auto mh = host.movingHeads();
		const auto pw = host.powerWindows();
		const auto cq = host.chromaQualifiers();

		uploadedPracticals_ =
			static_cast<uint32_t>( std::min<size_t>( pr.size(), cfg_.budgets.maxPracticals ) );
		uploadedGripMods_ =
			static_cast<uint32_t>( std::min<size_t>( gm.size(), cfg_.budgets.maxGripModifiers ) );
		uploadedMovingHeads_ =
			static_cast<uint32_t>( std::min<size_t>( mh.size(), cfg_.budgets.maxMovingHeads ) );
		uploadedPowerWindows_ =
			static_cast<uint32_t>( std::min<size_t>( pw.size(), cfg_.budgets.maxPowerWindows3D ) );
		uploadedQualifiers_ =
			static_cast<uint32_t>( std::min<size_t>( cq.size(), cfg_.budgets.maxChromaQualifiers ) );

		if ( uploadedPracticals_ > 0u ) {
			std::memcpy( bufPracticals_.contents, pr.data(),
						 uploadedPracticals_ * sizeof( PracticalEmitterGpu ) );
		}
		if ( uploadedGripMods_ > 0u ) {
			std::memcpy( bufGripMods_.contents, gm.data(),
						 uploadedGripMods_ * sizeof( GripHardwareModifierGpu ) );
		}
		if ( uploadedMovingHeads_ > 0u ) {
			std::memcpy( bufMovingHeads_.contents, mh.data(),
						 uploadedMovingHeads_ * sizeof( MovingHeadFixtureGpu ) );
		}
		if ( uploadedPowerWindows_ > 0u ) {
			std::memcpy( bufPowerWindows_.contents, pw.data(),
						 uploadedPowerWindows_ * sizeof( PowerWindow3DGpu ) );
		}
		if ( uploadedQualifiers_ > 0u ) {
			std::memcpy( bufQualifiers_.contents, cq.data(),
						 uploadedQualifiers_ * sizeof( ChromaQualifierGpu ) );
		}
	}

	double dispatchGafferEval( GafferEvalUniforms u, std::span<const GafferSurfaceSampleGpu> samples ) {
		if ( !isEnabled() || samples.empty() ) {
			lastGafferSampleCount_ = 0u;
			return 0.0;
		}
		const uint32_t n =
			static_cast<uint32_t>( std::min<size_t>( samples.size(), cfg_.budgets.maxGafferSamples ) );
		lastGafferSampleCount_ = n;
		std::memcpy( bufGafferSamples_.contents, samples.data(), n * sizeof( GafferSurfaceSampleGpu ) );

		u.sampleCount = n;
		u.practicalCount = std::min( u.practicalCount, uploadedPracticals_ );
		u.gripModifierCount = std::min( u.gripModifierCount, uploadedGripMods_ );
		u.movingHeadCount = std::min( u.movingHeadCount, uploadedMovingHeads_ );

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pGafferEval_];
			[enc setBuffer:bufGafferSamples_ offset:0 atIndex:0];
			[enc setBuffer:bufPracticals_ offset:0 atIndex:1];
			[enc setBuffer:bufGripMods_ offset:0 atIndex:2];
			[enc setBuffer:bufMovingHeads_ offset:0 atIndex:3];
			[enc setBuffer:bufGafferResults_ offset:0 atIndex:4];
			[enc setBytes:&u length:sizeof( u ) atIndex:5];
			const uint32_t tgW = std::min<uint32_t>( 64u, n );
			[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tgW, 1u, 1u )];
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted,
						"gafferEvalGripAndMovingHeads GPU failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	double dispatchDiGradeAndScopes( DiGradeUniforms u, std::span<const DiPixelInputGpu> pixels ) {
		if ( !isEnabled() || pixels.empty() ) {
			lastDiPixelCount_ = 0u;
			lastScopeSummary_ = TechnicalScopesSummaryGpu{};
			return 0.0;
		}
		const uint32_t n =
			static_cast<uint32_t>( std::min<size_t>( pixels.size(), cfg_.budgets.maxDiPixels ) );
		lastDiPixelCount_ = n;
		std::memcpy( bufDiPixelsIn_.contents, pixels.data(), n * sizeof( DiPixelInputGpu ) );

		// Reset histogram & atomic summary buffers before GPU dispatch.
		std::memset( bufWaveform_.contents, 0, bufWaveform_.length );
		std::memset( bufParade_.contents, 0, bufParade_.length );
		std::memset( bufVectorscope_.contents, 0, bufVectorscope_.length );
		std::memset( bufCie1931_.contents, 0, bufCie1931_.length );
		auto* atom = static_cast<TechnicalScopesAtomicGpu*>( bufScopeAccum_.contents );
		std::memset( atom, 0, sizeof( TechnicalScopesAtomicGpu ) );
		atom->words[kScopeAtomMinLumaBits] = kMgdFloatMaxBits;

		u.pixelCount = n;
		u.windowCount = std::min( u.windowCount, uploadedPowerWindows_ );
		u.qualifierCount = std::min( u.qualifierCount, uploadedQualifiers_ );
		u.scopeWidth = cfg_.budgets.scopeWidth;
		u.scopeHeight = cfg_.budgets.scopeHeight;
		u.vectorscopeSize = cfg_.budgets.vectorscopeSize;

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		const uint32_t tgW = std::min<uint32_t>( 64u, n );

		// Pass 1: DI Grade + 3D World-Tracked Power Windows + Qualifiers + Subtractive Density + Dolby Trim.
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pDiGrade_];
			[enc setBuffer:bufDiPixelsIn_ offset:0 atIndex:0];
			[enc setBuffer:bufPowerWindows_ offset:0 atIndex:1];
			[enc setBuffer:bufQualifiers_ offset:0 atIndex:2];
			[enc setBuffer:bufDiPixelsOut_ offset:0 atIndex:3];
			[enc setBytes:&u length:sizeof( u ) atIndex:4];
			[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tgW, 1u, 1u )];
		} );

		// Pass 2: GPU Technical Scopes (Waveform, RGB Parade, Vectorscope, CIE-1931 xy, Summary Atomics).
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pDiScopes_];
			[enc setBuffer:bufDiPixelsOut_ offset:0 atIndex:0];
			[enc setBuffer:bufWaveform_ offset:0 atIndex:1];
			[enc setBuffer:bufParade_ offset:0 atIndex:2];
			[enc setBuffer:bufVectorscope_ offset:0 atIndex:3];
			[enc setBuffer:bufCie1931_ offset:0 atIndex:4];
			[enc setBuffer:bufScopeAccum_ offset:0 atIndex:5];
			[enc setBytes:&u length:sizeof( u ) atIndex:6];
			[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tgW, 1u, 1u )];
		} );

		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted,
						"diApplyGradeWindowsAndQualifiers / diAccumulateTechnicalScopes GPU failed" );

		lastScopeSummary_ = mgdFinalizeScopeSummary( *atom );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	// Async, zero-allocation, zero-CPU-stall frame-graph DI Color Finishing encoder.
	// Consumes live HDR frame texture and writes DI-graded display output directly into ldrOut
	// on the caller's frame command buffer (never commits or waits synchronously!).
	[[nodiscard]] bool encodeDiGradeFrameTexture(
		id<MTLCommandBuffer> cmd, id<MTLTexture> hdrIn, id<MTLTexture> ldrOut, DiGradeUniforms u,
		const engine::render::graph::PassResources* graphResources = nullptr, bool waitBeginSync = true,
		bool signalEndSync = true ) const noexcept {
		if ( !isEnabled() || cmd == nil || hdrIn == nil || ldrOut == nil || pDiGradeFrameTex_ == nil ||
			 bufPowerWindows_ == nil || bufQualifiers_ == nil ) {
			return false;
		}
		const uint32_t w = static_cast<uint32_t>( ldrOut.width );
		const uint32_t h = static_cast<uint32_t>( ldrOut.height );
		if ( w == 0u || h == 0u ) {
			return false;
		}
		u.pixelCount = w * h;
		u.windowCount = std::min( u.windowCount, uploadedPowerWindows_ );
		u.qualifierCount = std::min( u.qualifierCount, uploadedQualifiers_ );
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		enc.label = @"OrraMetal.MasterGafferDi.FrameTextureGrade";
		if ( waitBeginSync && graphResources != nullptr ) {
			graphResources->beginSync( enc );
		}
		[enc setComputePipelineState:pDiGradeFrameTex_];
		[enc setTexture:hdrIn atIndex:0];
		[enc setTexture:ldrOut atIndex:1];
		[enc setBuffer:bufPowerWindows_ offset:0 atIndex:0];
		[enc setBuffer:bufQualifiers_ offset:0 atIndex:1];
		[enc setBytes:&u length:sizeof( u ) atIndex:2];
		const NSUInteger side = ( pDiGradeFrameTex_.maxTotalThreadsPerThreadgroup >= 256u ) ? 16u : 8u;
		[enc dispatchThreads:MTLSizeMake( w, h, 1u ) threadsPerThreadgroup:MTLSizeMake( side, side, 1u )];
		if ( signalEndSync && graphResources != nullptr ) {
			graphResources->endSync( enc );
		}
		[enc endEncoding];
		return true;
	}

	[[nodiscard]] std::span<const GafferSurfaceLightingResultGpu> gafferResultsSpan() const noexcept {
		if ( !isEnabled() || bufGafferResults_ == nil ) {
			return {};
		}
		return { static_cast<const GafferSurfaceLightingResultGpu*>( bufGafferResults_.contents ),
				 lastGafferSampleCount_ };
	}

	[[nodiscard]] std::span<const DiPixelOutputGpu> diOutputsSpan() const noexcept {
		if ( !isEnabled() || bufDiPixelsOut_ == nil ) {
			return {};
		}
		return { static_cast<const DiPixelOutputGpu*>( bufDiPixelsOut_.contents ), lastDiPixelCount_ };
	}

	[[nodiscard]] std::span<const uint32_t> waveformBinsSpan() const noexcept {
		if ( !isEnabled() || bufWaveform_ == nil ) {
			return {};
		}
		return { static_cast<const uint32_t*>( bufWaveform_.contents ),
				 size_t( cfg_.budgets.scopeWidth ) * size_t( cfg_.budgets.scopeHeight ) };
	}

	[[nodiscard]] std::span<const uint32_t> paradeBinsSpan() const noexcept {
		if ( !isEnabled() || bufParade_ == nil ) {
			return {};
		}
		return { static_cast<const uint32_t*>( bufParade_.contents ),
				 3u * size_t( cfg_.budgets.scopeWidth ) * size_t( cfg_.budgets.scopeHeight ) };
	}

	[[nodiscard]] std::span<const uint32_t> vectorscopeBinsSpan() const noexcept {
		if ( !isEnabled() || bufVectorscope_ == nil ) {
			return {};
		}
		return { static_cast<const uint32_t*>( bufVectorscope_.contents ),
				 size_t( cfg_.budgets.vectorscopeSize ) * size_t( cfg_.budgets.vectorscopeSize ) };
	}

	[[nodiscard]] std::span<const uint32_t> cie1931BinsSpan() const noexcept {
		if ( !isEnabled() || bufCie1931_ == nil ) {
			return {};
		}
		return { static_cast<const uint32_t*>( bufCie1931_.contents ),
				 size_t( cfg_.budgets.vectorscopeSize ) * size_t( cfg_.budgets.vectorscopeSize ) };
	}

	[[nodiscard]] TechnicalScopesSummaryGpu scopeSummary() const noexcept { return lastScopeSummary_; }
};

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

} // namespace engine::render::lighting::cinema_frontier

#endif // ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_MASTER_GAFFER_GRIP_AND_DI_COLOR_FINISHING_HPP
