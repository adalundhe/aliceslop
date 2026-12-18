// Live Apple Silicon Metal 3.1 + Pure C++20 Verification Suite for:
// `CaptureAndPlateStudio` (Engine-Generic Native Capture, Side-by-Side Plate
// Comparison & Automated Visual/Motion Review Subsystem)
//   - OrraMetal/Engine/Config/Diagnostics/capture_and_plate_studio_config.json
//   - OrraMetal/Engine/Diagnostics/CaptureAndPlateStudio.h
//   - OrraMetal/Engine/Diagnostics/CaptureAndPlateStudio.metal
//   - OrraMetal/Engine/Diagnostics/CaptureAndPlateStudio.hpp
//
// Proves:
//   0. Exact shared C++20/Metal 3.1 POD ABI layout, strict mirrored JSON config
//      loading, negative-control rejection, and dry-RGB default fixture guardrails.
//   1. Exact rational 24 fps -> 60 fps hold schedule over 600 frames (exact
//      repeating 3,2,3,2... cadence = 2.5 average with zero drift & zero blend).
//   2. Atomic single-previous-version archive rotation (`Previous/`) in an
//      isolated temporary directory, including identical-output skip.
//   3. Live Apple Silicon Metal 3.1 GPU execution & CPU<->GPU parity on:
//      - `plateSideBySideCompositeKernel` (Left | Right | Heatmap + Split + Loupe)
//      - `plateRoiErrorReduceKernel` (identical -> 0.0 MAE / +inf PSNR; known
//        delta -> exact analytic MAE/RMSE/maxDiff/PSNR; localized spike + ACEScg)
//      - `plateTemporalShimmerKernel` (static -> 0.0 shimmer; alternating +/-0.2
//        -> exact 0.8 / sqrt(6) shimmer; motion-compensated translation).
//   4. `MotionAndContactAuditor` passing clean contralateral gait + grounded
//      contacts + smooth transition seam AND catching deliberate foot slip,
//      floor penetration, joint angular snap, pacing gait, and transition pop.
//   5. Unified scorecard strict RFC 8259 JSON round-trip (even with +inf PSNR)
//      and Markdown export.

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Diagnostics/CaptureAndPlateStudio.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <vector>

namespace {

using namespace engine::diagnostics::capture;

void require( bool condition, const std::string& message ) {
	if ( !condition ) {
		throw std::runtime_error( message );
	}
}

bool near( double actual, double expected, double tol ) {
	return std::isfinite( actual ) && std::isfinite( expected ) && std::abs( actual - expected ) <= tol;
}

struct ScopedTempDir {
	std::filesystem::path path{};

	explicit ScopedTempDir( const std::string& tag ) {
		const std::string name = tag + "_" + std::to_string( static_cast<long long>( ::getpid() ) );
		path = std::filesystem::temp_directory_path() / name;
		std::error_code ec;
		std::filesystem::remove_all( path, ec );
		std::filesystem::create_directories( path, ec );
		require( !ec && std::filesystem::is_directory( path ),
				 "Failed to create temporary test directory: " + path.string() );
	}

	~ScopedTempDir() {
		std::error_code ec;
		std::filesystem::remove_all( path, ec );
	}
};

void writeTextFile( const std::filesystem::path& filePath, const std::string& content ) {
	std::error_code ec;
	if ( filePath.has_parent_path() ) {
		std::filesystem::create_directories( filePath.parent_path(), ec );
	}
	std::ofstream out( filePath, std::ios::binary | std::ios::trunc );
	require( static_cast<bool>( out ), "Failed to open file for write: " + filePath.string() );
	out.write( content.data(), static_cast<std::streamsize>( content.size() ) );
	out.flush();
	require( static_cast<bool>( out ), "Failed to write file: " + filePath.string() );
}

std::string readTextFile( const std::filesystem::path& filePath ) {
	std::ifstream in( filePath, std::ios::binary );
	require( static_cast<bool>( in ), "Failed to open file for read: " + filePath.string() );
	return std::string( std::istreambuf_iterator<char>( in ), std::istreambuf_iterator<char>() );
}

Rgba32fImage makePatternImage( uint32_t width, uint32_t height, float phaseShiftX = 0.0f ) {
	Rgba32fImage img = Rgba32fImage::create( width, height );
	for ( uint32_t y = 0u; y < height; ++y ) {
		for ( uint32_t x = 0u; x < width; ++x ) {
			const float fx = ( static_cast<float>( x ) + phaseShiftX ) / static_cast<float>( width );
			const float fy = static_cast<float>( y ) / static_cast<float>( height );
			const float wave = 0.15f * std::sin( 6.2831853f * ( fx * 4.0f + fy * 2.0f ) );
			const float r = std::clamp( 0.25f + 0.50f * fx + wave, 0.05f, 0.90f );
			const float g = std::clamp( 0.20f + 0.45f * fy + 0.5f * wave, 0.05f, 0.90f );
			const float b = std::clamp( 0.30f + 0.35f * ( 1.0f - fx ) - 0.5f * wave, 0.05f, 0.90f );
			img.setPixel( x, y, r, g, b, 1.0f );
		}
	}
	return img;
}

struct MotionFixture {
	std::vector<JointChainSample> chains{};
	std::vector<ContactSample> contacts{};
	std::vector<Vec3f> actorRoots{};
};

MotionFixture buildLocomotionFixture( bool ipsilateralArms = false ) {
	MotionFixture fx{};
	constexpr uint32_t kFrames = 120u;
	constexpr float kFps = 60.0f;
	constexpr float kSpeedCmPerSec = 120.0f;
	constexpr float kStridePeriodFrames = 60.0f;
	constexpr float kTwoPi = 6.28318530717958647692f;

	fx.actorRoots.reserve( kFrames );
	fx.chains.reserve( kFrames * 4u );
	fx.contacts.reserve( kFrames * 2u );

	for ( uint32_t f = 0u; f < kFrames; ++f ) {
		const float tSec = static_cast<float>( f ) / kFps;
		const float rootX = kSpeedCmPerSec * tSec;
		const float phase = kTwoPi * ( static_cast<float>( f ) / kStridePeriodFrames );
		const float s = std::sin( phase );
		const uint32_t clipSeg = ( f < 60u ) ? 0u : 1u;

		fx.actorRoots.push_back( Vec3f{ rootX, 0.0f, 0.0f } );

		const float leftLegReach = 24.0f * s;
		const float rightLegReach = -24.0f * s;
		const float armSign = ipsilateralArms ? 1.0f : -1.0f;
		const float leftArmReach = armSign * 14.0f * s;
		const float rightArmReach = -leftArmReach;

		struct ChainDef {
			uint32_t id;
			LimbChainRole role;
			float sideY;
			float rootZ;
			float reachX;
		};
		const std::array<ChainDef, 4> defs = { {
			{ 0u, LimbChainRole::LeftArm, -18.0f, 135.0f, leftArmReach },
			{ 1u, LimbChainRole::RightArm, 18.0f, 135.0f, rightArmReach },
			{ 2u, LimbChainRole::LeftLeg, -10.0f, 90.0f, leftLegReach },
			{ 3u, LimbChainRole::RightLeg, 10.0f, 90.0f, rightLegReach },
		} };

		for ( const ChainDef& d : defs ) {
			JointChainSample js{};
			js.frameIndex = f;
			js.chainId = d.id;
			js.role = d.role;
			js.rootPositionCm = Vec3f{ rootX, d.sideY, d.rootZ };
			js.midPositionCm = Vec3f{ rootX + ( 0.5f * d.reachX ) + 3.0f, d.sideY, d.rootZ - 30.0f };
			js.tipPositionCm = Vec3f{ rootX + d.reachX, d.sideY, d.rootZ - 60.0f };
			js.primaryJointAngleDeg = 165.0f + ( 5.0f * s );
			js.hasExplicitJointAngle = true;
			js.clipSegmentId = clipSeg;
			js.isTransitionBoundary = ( f == 60u );
			fx.chains.push_back( js );
		}

		// Grounded contact anchors: completely stationary in world space during stance.
		for ( uint32_t eff = 0u; eff < 2u; ++eff ) {
			const uint32_t shifted = f + ( eff == 1u ? 30u : 0u );
			const uint32_t cycle = shifted / 60u;
			const uint32_t inCycle = shifted % 60u;
			const bool stance = ( inCycle < 30u );
			const float anchorX = static_cast<float>( cycle ) * 120.0f;
			const float swingU = stance ? 0.0f : static_cast<float>( inCycle - 30u ) / 30.0f;

			ContactSample cs{};
			cs.frameIndex = f;
			cs.effectorId = eff;
			cs.supportSurfaceHeightCm = 0.0f;
			cs.inContact = stance;
			cs.isTransitionBoundary = false;
			if ( stance ) {
				cs.worldPositionCm = Vec3f{ anchorX, ( eff == 0u ? -10.0f : 10.0f ), 0.0f };
			} else {
				const float liftZ = 12.0f * std::sin( 3.14159265f * swingU );
				cs.worldPositionCm =
					Vec3f{ anchorX + ( 120.0f * swingU ), ( eff == 0u ? -10.0f : 10.0f ), liftZ };
			}
			fx.contacts.push_back( cs );
		}
	}
	return fx;
}

bool hasAnomalyCategory( const MotionAuditReport& report, std::string_view category ) {
	for ( const MotionAnomaly& a : report.anomalies ) {
		if ( a.category == category ) {
			return true;
		}
	}
	return false;
}

// ============================================================================
// Test 0: POD ABI Layout, Mirrored JSON Config & Dry-RGB Fixture Guardrails
// ============================================================================

CaptureAndPlateStudioConfig runTest0ConfigAndPolicy() {
	static_assert( sizeof( RoiRect ) == 16u && alignof( RoiRect ) == 16u );
	static_assert( sizeof( PlateCompositeUniforms ) == 112u && alignof( PlateCompositeUniforms ) == 16u );
	static_assert( sizeof( PlateRoiReduceUniforms ) == 48u && alignof( PlateRoiReduceUniforms ) == 16u );
	static_assert( sizeof( PlateRoiReduceTileResult ) == 128u && alignof( PlateRoiReduceTileResult ) == 16u );
	static_assert( sizeof( PlateTemporalShimmerUniforms ) == 64u &&
				   alignof( PlateTemporalShimmerUniforms ) == 16u );
	static_assert( sizeof( PlateTemporalShimmerTileResult ) == 48u &&
				   alignof( PlateTemporalShimmerTileResult ) == 16u );

	engine::core::ConfigRegistry registry{};
	auto cfgRes = CaptureAndPlateStudioConfig::loadDefaultConfig( registry );
	require( static_cast<bool>( cfgRes ),
			 "Failed to load mirrored capture_and_plate_studio_config.json: " +
				 ( cfgRes ? std::string{} : cfgRes.error().format() ) );
	const CaptureAndPlateStudioConfig cfg = *cfgRes.value();

	require( cfg.schemaVersion == 1u, "Expected schema_version == 1" );
	require( cfg.enabled, "Expected enabled == true" );
	require( cfg.targetFps == 60u, "Expected target_fps == 60" );
	require( cfg.referenceHoldFps == 24u, "Expected reference_hold_fps == 24" );
	require( !cfg.dryRgbLinear && cfg.dryRgbDisplay, "Expected dry_rgb_display default" );
	require( cfg.archivePreviousCount == 1u, "Expected archive_previous_count == 1" );
	require( cfg.archiveDirectoryName == "Previous", "Expected archive_directory_name == 'Previous'" );
	require( near( cfg.heatmapGain, 8.0, 1.0e-6 ), "Expected heatmap_gain == 8.0" );
	require( cfg.enableProRes4444Output && cfg.enablePngOutput && cfg.enableExrOutput,
			 "Expected ProRes4444/PNG/EXR output modes enabled by default" );

	// Negative control: unknown key and invalid schema_version must be rejected strictly.
	const std::string badSchemaJson = R"({"schema_version": 2, "enabled": true})";
	auto badSchema = registry.loadFromMemory<CaptureAndPlateStudioConfig>( "neg_schema", badSchemaJson );
	require( !badSchema, "Expected schema_version != 1 to fail strict validation" );

	const std::string badDirJson = R"({
		"schema_version": 1, "enabled": true, "target_fps": 60, "reference_hold_fps": 24,
		"dry_rgb_linear": false, "dry_rgb_display": true, "require_dry_ungraded_default": true,
		"allow_wet_or_graded_fixture_override": false, "default_color_space": "rec709",
		"default_output_format": "png", "enable_prores4444_output": true, "enable_png_output": true,
		"enable_exr_output": true, "archive_previous_count": 1, "archive_directory_name": "../escape",
		"roi_crop_padding_px": 8, "split_line_width_px": 2, "loupe_zoom_factor": 2, "heatmap_gain": 8.0,
		"max_temporal_flicker_index": 2.5, "min_shared_edge_energy": 0.01, "ssim_window_radius": 3,
		"ssim_k1": 0.01, "ssim_k2": 0.03, "ssim_pass_threshold": 0.985, "psnr_pass_db": 40.0,
		"max_mae": 0.015, "max_rmse": 0.025, "max_p99_abs_diff": 0.04, "max_abs_diff": 0.08,
		"max_contact_slip_cm": 1.0, "max_floor_penetration_cm": 0.5, "max_angular_snap_deg_per_frame": 25.0,
		"min_contralateral_phase_correlation": 0.5, "max_ipsilateral_phase_correlation": -0.35,
		"max_transition_position_jump_cm": 1.5, "max_transition_velocity_jump_cm_per_sec": 45.0,
		"min_steady_span_frames": 30, "gpu_threadgroup_width": 16, "gpu_threadgroup_height": 16
	})";
	auto badDir = registry.loadFromMemory<CaptureAndPlateStudioConfig>( "neg_dir", badDirJson );
	require( !badDir, "Expected path-traversal archive_directory_name to fail validation" );

	// Dry-RGB default policy guardrail check.
	CaptureSessionController controller( cfg );
	CaptureShotSpec dryShot{};
	dryShot.shotName = "turntable_dry_check";
	dryShot.subjectId = "generic_actor_a";
	dryShot.cameraRigMode = CaptureCameraRigMode::MultiAngleTurntable;
	dryShot.colorMode = CaptureColorMode::DryDisplaySrgb;
	dryShot.outputFormat = CaptureOutputFormat::PngSequence;
	dryShot.width = 512u;
	dryShot.height = 512u;
	dryShot.referenceFrameCount = 240u;
	dryShot.roiCrops.push_back( NamedRoiCrop{ "detail_patch", RoiRect{ 64u, 64u, 96u, 96u } } );

	auto planRes = controller.planShot( dryShot );
	require( static_cast<bool>( planRes ), "Expected dry shot plan to succeed" );
	require( planRes.value().plannedOutputFrames == 600u, "Expected 240 ref @ 24fps -> 600 out @ 60fps" );
	require( planRes.value().paddedRoiCrops.size() == 1u &&
				 planRes.value().paddedRoiCrops[0].rect == RoiRect{ 56u, 56u, 112u, 112u },
			 "Expected ROI padding of 8px to be applied cleanly" );

	// Accidental wet capture without explicit authorization must fail loudly.
	CaptureShotSpec accidentalWet = dryShot;
	accidentalWet.colorMode = CaptureColorMode::ExplicitWetFixture;
	auto wetBlocked = controller.planShot( accidentalWet );
	require( !wetBlocked && wetBlocked.error().status == CaptureStudioStatus::PolicyRejected,
			 "Expected unauthorized wet fixture shot to be rejected" );

	// Authorized wet fixture succeeds only when both config and shot explicitly opt in.
	CaptureAndPlateStudioConfig fixtureCfg = cfg;
	fixtureCfg.allowWetOrGradedFixtureOverride = true;
	CaptureSessionController fixtureController( fixtureCfg );
	accidentalWet.explicitFixtureOverride = true;
	accidentalWet.fixtureName = "rain_validation_fixture_01";
	auto wetAllowed = fixtureController.planShot( accidentalWet );
	require( static_cast<bool>( wetAllowed ), "Expected explicitly authorized wet fixture shot to succeed" );

	std::printf( "[PASS] Test 0: POD ABI, mirrored JSON config, negative controls & dry-RGB guardrails\n" );
	return cfg;
}

// ============================================================================
// Test 1: Exact Rational 24 fps -> 60 fps Cadence Over 600 Frames (3,2,3,2...)
// ============================================================================

void runTest1ExactRationalCadence( const CaptureAndPlateStudioConfig& cfg ) {
	CaptureSessionController controller( cfg );
	const PlateCadenceMapper mapper = controller.makeCadenceMapper( 24u, 60u, 0u, 240u );
	require( mapper.expectedOutputFrameCount( 240u ) == 600u,
			 "Expected 240 reference frames at 24 fps to span 600 output frames at 60 fps" );

	const std::vector<PlateCadenceEntry> schedule = mapper.buildSchedule( 600u );
	require( schedule.size() == 600u, "Expected 600 cadence schedule entries" );

	std::vector<uint32_t> holdCounts( 240u, 0u );
	for ( uint32_t outIdx = 0u; outIdx < 600u; ++outIdx ) {
		const PlateCadenceEntry& e = schedule[outIdx];
		const uint32_t expectedRef = ( outIdx * 24u ) / 60u;
		require( e.outputFrameIndex == outIdx, "Output index mismatch" );
		require( e.referenceFrameIndex == expectedRef, "Rational floor((outIdx*24)/60) mismatch" );
		const uint32_t expectedHold = ( expectedRef % 2u == 0u ) ? 3u : 2u;
		require( e.holdDurationFrames == expectedHold,
				 "Expected exact alternating 3,2,3,2... hold duration at frame " + std::to_string( outIdx ) );
		require( e.holdStepIndex == holdCounts[expectedRef], "Hold step counter mismatch" );
		require( e.isNewReferenceExposure == ( holdCounts[expectedRef] == 0u ),
				 "New reference exposure flag mismatch" );
		++holdCounts[expectedRef];

		// Verify presentation timestamp monotonicity and zero drift at 5-frame cycle boundaries.
		require( near( e.presentationTimeSec, static_cast<double>( outIdx ) / 60.0, 1.0e-12 ),
				 "Presentation timestamp error" );
		if ( outIdx % 5u == 0u ) {
			require( near( e.presentationTimeSec, e.referencePresentationTimeSec, 1.0e-12 ),
					 "Cycle sync drift detected at frame " + std::to_string( outIdx ) );
		}
	}

	for ( uint32_t refIdx = 0u; refIdx < 240u; ++refIdx ) {
		const uint32_t expectedHold = ( refIdx % 2u == 0u ) ? 3u : 2u;
		require( holdCounts[refIdx] == expectedHold,
				 "Reference frame " + std::to_string( refIdx ) + " hold count mismatch" );
	}

	double maxCycleDrift = -1.0;
	auto verRes = controller.verifyCadenceSchedule( mapper, 600u, &maxCycleDrift );
	require( static_cast<bool>( verRes ) && maxCycleDrift == 0.0,
			 "Expected exact 0.0 s rational cycle-sync drift over 600 frames" );

	std::printf( "[PASS] Test 1: Exact rational 24->60 fps cadence over 600 frames (3,2,3,2... zero drift)\n" );
}

// ============================================================================
// Test 2: Atomic Single-Previous-Version Archive Rotation (`Previous/`)
// ============================================================================

void runTest2ArchiveRotation( const CaptureAndPlateStudioConfig& cfg ) {
	ScopedTempDir tempDir( "orra_capture_plate_studio_archive_test" );
	CaptureSessionController controller( cfg );

	const std::filesystem::path dest = tempDir.path / "shot_comparison.png";
	const std::filesystem::path prevDir = tempDir.path / "Previous";
	const std::filesystem::path prevFile = prevDir / "shot_comparison.png";

	// Publish v1: no prior destination, so no archive created.
	const std::filesystem::path stage1 = tempDir.path / "stage_v1.tmp";
	writeTextFile( stage1, "frame_payload_version_1" );
	auto r1 = controller.archivePreviousOutput( stage1, dest );
	require( static_cast<bool>( r1 ), "v1 publish failed" );
	require( !r1.value().rotatedExisting && !r1.value().skippedIdentical,
			 "v1 should publish without rotation" );
	require( readTextFile( dest ) == "frame_payload_version_1", "v1 content mismatch" );
	require( !std::filesystem::exists( prevDir ), "Previous/ should not exist after initial publish" );

	// Publish identical v1 again: must skip rotation without touching Previous/.
	const std::filesystem::path stage1Dup = tempDir.path / "stage_v1_dup.tmp";
	writeTextFile( stage1Dup, "frame_payload_version_1" );
	auto r1Dup = controller.archivePreviousOutput( stage1Dup, dest );
	require( static_cast<bool>( r1Dup ) && r1Dup.value().skippedIdentical && !r1Dup.value().rotatedExisting,
			 "Identical re-publish must skip archive rotation" );
	require( !std::filesystem::exists( prevDir ), "Previous/ must still not exist on identical publish" );

	// Publish v2: v1 rotates into Previous/shot_comparison.png.
	const std::filesystem::path stage2 = tempDir.path / "stage_v2.tmp";
	writeTextFile( stage2, "frame_payload_version_2" );
	auto r2 = controller.archivePreviousOutput( stage2, dest );
	require( static_cast<bool>( r2 ) && r2.value().rotatedExisting, "v2 publish must rotate v1" );
	require( readTextFile( dest ) == "frame_payload_version_2", "v2 content mismatch" );
	require( std::filesystem::exists( prevFile ) && readTextFile( prevFile ) == "frame_payload_version_1",
			 "Previous/ must hold v1 after v2 publish" );

	// Publish v3: v2 replaces v1 inside Previous/, keeping strictly ONE immediately previous version.
	const std::filesystem::path stage3 = tempDir.path / "stage_v3.tmp";
	writeTextFile( stage3, "frame_payload_version_3" );
	auto r3 = controller.archivePreviousOutput( stage3, dest );
	require( static_cast<bool>( r3 ) && r3.value().rotatedExisting, "v3 publish must rotate v2" );
	require( readTextFile( dest ) == "frame_payload_version_3", "v3 content mismatch" );
	require( readTextFile( prevFile ) == "frame_payload_version_2",
			 "Previous/ must hold only v2 after v3 publish" );

	size_t archiveEntries = 0u;
	for ( const auto& entry : std::filesystem::directory_iterator( prevDir ) ) {
		if ( entry.is_regular_file() ) {
			++archiveEntries;
		}
	}
	require( archiveEntries == 1u, "Expected strictly 1 file in Previous/ archive directory" );

	std::printf( "[PASS] Test 2: Atomic single-previous-version archive rotation (Previous/)\n" );
}

// ============================================================================
// Test 3: Live Apple Silicon Metal 3.1 GPU Execution & CPU<->GPU Parity
// ============================================================================

struct GpuAuditOutputs {
	PixelRoiMetrics identicalMetrics{};
	TemporalShimmerReport staticShimmer{};
};

GpuAuditOutputs runTest3MetalGpuParity( const CaptureAndPlateStudioConfig& cfg ) {
	id<MTLDevice> device = MTLCreateSystemDefaultDevice();
	require( device != nil, "No Apple Silicon Metal device available" );

	PlateComparatorGpu gpu{};
	std::string gpuErr;
	const bool initOk = gpu.initialize( device, gpuErr );
	require( initOk && gpu.isInitialized(), "Failed to initialize PlateComparatorGpu: " + gpuErr );

	constexpr uint32_t kW = 128u;
	constexpr uint32_t kH = 96u;
	const Rgba32fImage leftImg = makePatternImage( kW, kH, 0.0f );

	// ---- 3A: plateSideBySideCompositeKernel CPU <-> Metal GPU parity ----
	Rgba32fImage rightForComp = leftImg;
	for ( uint32_t y = 20u; y < 60u; ++y ) {
		for ( uint32_t x = 32u; x < 96u; ++x ) {
			const auto p = rightForComp.getPixel( x, y );
			rightForComp.setPixel( x, y, std::min( 1.0f, p[0] + 0.06f ), std::max( 0.0f, p[1] - 0.03f ),
								   std::min( 1.0f, p[2] + 0.09f ), 1.0f );
		}
	}

	PlateCompositeUniforms compU{};
	compU.panelWidth = kW;
	compU.panelHeight = kH;
	compU.outputWidth = kW * 3u; // Left | Right | Amplified |L - R| Heatmap
	compU.outputHeight = kH;
	compU.flags = kPlateFlagCenterSplitLine | kPlateFlagRoiLoupeInset | kPlateFlagAmplifiedHeatmapPanel |
				  kPlateFlagHighlightRoiBox;
	compU.colorSpace = kPlateColorSpaceRec709;
	compU.splitLineWidthPx = 2u;
	compU.loupeZoom = 2u;
	compU.heatmapGain = 8.0f;
	compU.loupeSourceRoi = RoiRect{ 40u, 24u, 16u, 16u };
	compU.loupeDestLeft = RoiRect{ 4u, 60u, 32u, 32u };
	compU.loupeDestRight = RoiRect{ kW + 4u, 60u, 32u, 32u };

	const Rgba32fImage cpuPlate = composeSideBySideCpu( leftImg, rightForComp, compU );
	Rgba32fImage gpuPlate{};
	require( gpu.composeSideBySideImages( leftImg, rightForComp, compU, gpuPlate, gpuErr ),
			 "composeSideBySideImages failed: " + gpuErr );
	require( cpuPlate.width == gpuPlate.width && cpuPlate.height == gpuPlate.height &&
				 cpuPlate.rgba.size() == gpuPlate.rgba.size(),
			 "Composite output dimensions mismatch" );

	float maxCompDiff = 0.0f;
	for ( size_t i = 0u; i < cpuPlate.rgba.size(); ++i ) {
		maxCompDiff = std::max( maxCompDiff, std::abs( cpuPlate.rgba[i] - gpuPlate.rgba[i] ) );
	}
	require( maxCompDiff < 1.0e-5f,
			 "Composite CPU<->GPU mismatch exceeded 1e-5: " + std::to_string( maxCompDiff ) );

	// Spot-check split line, nearest-neighbor loupe (zero blur), and amplified heatmap panel.
	const auto seamPx = gpuPlate.getPixel( kW, 10u );
	require( near( seamPx[0], 1.0, 1.0e-5 ) && near( seamPx[1], 1.0, 1.0e-5 ) && near( seamPx[2], 1.0, 1.0e-5 ),
			 "Center split line color mismatch" );
	const auto loupePx = gpuPlate.getPixel( compU.loupeDestLeft.x + 2u, compU.loupeDestLeft.y + 2u );
	const auto srcLoupePx = leftImg.getPixel( compU.loupeSourceRoi.x + 1u, compU.loupeSourceRoi.y + 1u );
	require( near( loupePx[0], srcLoupePx[0], 1.0e-6 ) && near( loupePx[1], srcLoupePx[1], 1.0e-6 ) &&
				 near( loupePx[2], srcLoupePx[2], 1.0e-6 ),
			 "Loupe inset must preserve exact nearest-neighbor source pixels with zero blur" );
	const auto hmIdentical = gpuPlate.getPixel( ( 2u * kW ) + 5u, 5u );
	require( near( hmIdentical[0], 0.0, 1.0e-6 ) && near( hmIdentical[1], 0.0, 1.0e-6 ) &&
				 near( hmIdentical[2], 0.0, 1.0e-6 ),
			 "Identical pixel must map to exact black on amplified heatmap panel" );

	// ---- 3B: plateRoiErrorReduceKernel CPU <-> Metal GPU parity & exact analytic checks ----
	const RoiRect roi{ 16u, 12u, 80u, 64u };

	// Case 1: Identical frames -> exact 0.0 MAE, 0.0 RMSE, +inf PSNR, 1.0 SSIM.
	const PixelRoiMetrics cpuIdent =
		evaluateRoiComparisonCpu( leftImg, leftImg, roi, cfg, "identical_roi", kPlateColorSpaceRec709, 1.0f );
	PixelRoiMetrics gpuIdent{};
	require( gpu.evaluateRoiComparisonImages( leftImg, leftImg, roi, cfg, gpuIdent, gpuErr, "identical_roi",
											  kPlateColorSpaceRec709, 1.0f ),
			 "GPU identical ROI reduction failed: " + gpuErr );
	require( cpuIdent.mae == 0.0 && gpuIdent.mae == 0.0, "Identical frames must yield exact 0.0 MAE" );
	require( cpuIdent.rmse == 0.0 && gpuIdent.rmse == 0.0, "Identical frames must yield exact 0.0 RMSE" );
	require( cpuIdent.maxAbsDiff == 0.0 && gpuIdent.maxAbsDiff == 0.0,
			 "Identical frames must yield exact 0.0 maxAbsDiff" );
	require( std::isinf( cpuIdent.psnrDb ) && cpuIdent.psnrDb > 0.0 && std::isinf( gpuIdent.psnrDb ) &&
				 gpuIdent.psnrDb > 0.0,
			 "Identical frames must yield +inf PSNR" );
	require( near( cpuIdent.ssim, 1.0, 1.0e-9 ) && near( gpuIdent.ssim, 1.0, 1.0e-9 ),
			 "Identical frames must yield 1.0 SSIM" );
	require( cpuIdent.exactPixelCount == roi.pixelCount() && gpuIdent.exactPixelCount == roi.pixelCount(),
			 "Identical frames must match every ROI pixel" );
	require( cpuIdent.sharedEdgeEnergyRms > 0.0 &&
				 near( gpuIdent.sharedEdgeEnergyRms, cpuIdent.sharedEdgeEnergyRms, 1.0e-4 ),
			 "Shared edge RMS mismatch on identical textured ROI" );

	// Case 2: Known uniform delta (+0.05, -0.10, +0.15) -> exact analytic MAE/RMSE/maxDiff/PSNR.
	Rgba32fImage deltaImg = leftImg;
	for ( uint32_t y = roi.y; y < roi.bottom(); ++y ) {
		for ( uint32_t x = roi.x; x < roi.right(); ++x ) {
			const auto p = deltaImg.getPixel( x, y );
			deltaImg.setPixel( x, y, p[0] + 0.05f, p[1] - 0.10f, p[2] + 0.15f, 1.0f );
		}
	}
	const double expectedMae = ( 0.05 + 0.10 + 0.15 ) / 3.0;
	const double expectedMse = ( 0.05 * 0.05 + 0.10 * 0.10 + 0.15 * 0.15 ) / 3.0;
	const double expectedRmse = std::sqrt( expectedMse );
	const double expectedMaxDiff = 0.15;
	const double expectedPsnr = 10.0 * std::log10( 1.0 / expectedMse );

	const PixelRoiMetrics cpuDelta =
		evaluateRoiComparisonCpu( leftImg, deltaImg, roi, cfg, "delta_roi", kPlateColorSpaceRec709, 1.0f );
	PixelRoiMetrics gpuDelta{};
	require( gpu.evaluateRoiComparisonImages( leftImg, deltaImg, roi, cfg, gpuDelta, gpuErr, "delta_roi",
											  kPlateColorSpaceRec709, 1.0f ),
			 "GPU delta ROI reduction failed: " + gpuErr );

	require( near( cpuDelta.mae, expectedMae, 1.0e-5 ) && near( gpuDelta.mae, expectedMae, 1.0e-4 ),
			 "Uniform delta MAE mismatch" );
	require( near( cpuDelta.rmse, expectedRmse, 1.0e-5 ) && near( gpuDelta.rmse, expectedRmse, 1.0e-4 ),
			 "Uniform delta RMSE mismatch" );
	require( near( cpuDelta.maxAbsDiff, expectedMaxDiff, 1.0e-5 ) &&
				 near( gpuDelta.maxAbsDiff, expectedMaxDiff, 1.0e-5 ),
			 "Uniform delta maxAbsDiff mismatch" );
	require( near( cpuDelta.psnrDb, expectedPsnr, 1.0e-3 ) && near( gpuDelta.psnrDb, expectedPsnr, 1.0e-2 ),
			 "Uniform delta PSNR mismatch" );
	require( near( cpuDelta.meanSignedDiffRgb[0], 0.05, 1.0e-5 ) &&
				 near( gpuDelta.meanSignedDiffRgb[1], -0.10, 1.0e-4 ) &&
				 near( gpuDelta.meanSignedDiffRgb[2], 0.15, 1.0e-4 ),
			 "Signed RGB delta mismatch" );

	// Case 3: Single-pixel spike + ACEScg color space parity check.
	Rgba32fImage spikeImg = leftImg;
	const auto sp = spikeImg.getPixel( roi.x + 10u, roi.y + 10u );
	spikeImg.setPixel( roi.x + 10u, roi.y + 10u, sp[0] + 0.40f, sp[1], sp[2], 1.0f );
	const PixelRoiMetrics cpuSpike =
		evaluateRoiComparisonCpu( leftImg, spikeImg, roi, cfg, "spike_acescg", kPlateColorSpaceAcesCg, 1.0f );
	PixelRoiMetrics gpuSpike{};
	require( gpu.evaluateRoiComparisonImages( leftImg, spikeImg, roi, cfg, gpuSpike, gpuErr, "spike_acescg",
											  kPlateColorSpaceAcesCg, 1.0f ),
			 "GPU ACEScg spike ROI reduction failed: " + gpuErr );
	require( near( cpuSpike.maxAbsDiff, 0.40, 1.0e-5 ) && near( gpuSpike.maxAbsDiff, 0.40, 1.0e-5 ),
			 "Single-pixel spike maxAbsDiff mismatch" );
	require( cpuSpike.exactPixelCount == ( roi.pixelCount() - 1u ) &&
				 gpuSpike.exactPixelCount == ( roi.pixelCount() - 1u ),
			 "Single-pixel spike exactPixelCount mismatch" );
	require( near( gpuSpike.lumaLeft.mean, cpuSpike.lumaLeft.mean, 1.0e-4 ),
			 "ACEScg luma mean CPU<->GPU parity mismatch" );

	// ---- 3C: plateTemporalShimmerKernel CPU <-> Metal GPU parity & exact analytic checks ----
	PlateTemporalShimmerUniforms shimU{};
	shimU.imageWidth = kW;
	shimU.imageHeight = kH;
	shimU.colorSpace = kPlateColorSpaceRec709;
	shimU.flags = kShimmerFlagNone;
	shimU.roi = roi;
	shimU.valueScale = 1.0f;

	// Case 1: Static textured sequence -> exact 0.0 shimmer + non-zero shared edge energy.
	const TemporalShimmerReport cpuStatic =
		evaluateTemporalShimmerCpu( leftImg, leftImg, leftImg, shimU, cfg, "static_roi" );
	TemporalShimmerReport gpuStatic{};
	require( gpu.evaluateTemporalShimmerImages( leftImg, leftImg, leftImg, shimU, cfg, gpuStatic, gpuErr,
												"static_roi" ),
			 "GPU static shimmer kernel failed: " + gpuErr );
	require( cpuStatic.meanShimmer == 0.0 && gpuStatic.meanShimmer == 0.0,
			 "Static sequence must yield exact 0.0 meanShimmer" );
	require( cpuStatic.maxShimmer == 0.0 && gpuStatic.maxShimmer == 0.0,
			 "Static sequence must yield exact 0.0 maxShimmer" );
	require( cpuStatic.sharedEdgeEnergyRms > 0.0 &&
				 near( gpuStatic.sharedEdgeEnergyRms, cpuStatic.sharedEdgeEnergyRms, 1.0e-4 ),
			 "Static sequence shared edge energy CPU<->GPU mismatch" );

	// Case 2: Alternating +/- 0.2 sequence -> exact 0.8 / sqrt(6) shimmer.
	const Rgba32fImage lowImg = Rgba32fImage::create( kW, kH, 0.30f, 0.30f, 0.30f, 1.0f );
	const Rgba32fImage highImg = Rgba32fImage::create( kW, kH, 0.70f, 0.70f, 0.70f, 1.0f );
	const double expectedShimmer = 0.8 / std::sqrt( 6.0 );

	const TemporalShimmerReport cpuAlt =
		evaluateTemporalShimmerCpu( lowImg, highImg, lowImg, shimU, cfg, "alt_shimmer" );
	TemporalShimmerReport gpuAlt{};
	require( gpu.evaluateTemporalShimmerImages( lowImg, highImg, lowImg, shimU, cfg, gpuAlt, gpuErr,
												"alt_shimmer" ),
			 "GPU alternating shimmer kernel failed: " + gpuErr );
	require( near( cpuAlt.meanShimmer, expectedShimmer, 1.0e-5 ) &&
				 near( gpuAlt.meanShimmer, expectedShimmer, 1.0e-4 ),
			 "Alternating +/-0.2 sequence must yield exact 0.8 / sqrt(6) meanShimmer" );
	require( near( cpuAlt.maxShimmer, expectedShimmer, 1.0e-5 ) &&
				 near( gpuAlt.maxShimmer, expectedShimmer, 1.0e-4 ),
			 "Alternating +/-0.2 sequence must yield exact 0.8 / sqrt(6) maxShimmer" );
	require( near( cpuAlt.meanShimmer, gpuAlt.meanShimmer, 1.0e-5 ),
			 "Alternating shimmer CPU<->GPU parity mismatch" );

	// Case 3: Motion-compensated translating pattern (+1 px/frame in X).
	const Rgba32fImage transPrev = makePatternImage( kW, kH, 0.0f );
	const Rgba32fImage transCurr = makePatternImage( kW, kH, -1.0f );
	const Rgba32fImage transNext = makePatternImage( kW, kH, -2.0f );
	const TemporalShimmerReport cpuUncomp =
		evaluateTemporalShimmerCpu( transPrev, transCurr, transNext, shimU, cfg, "uncomp_translate" );
	require( cpuUncomp.meanShimmer > 1.0e-4,
			 "Uncompensated translating texture must show measurable temporal residual" );
	PlateTemporalShimmerUniforms mcU = shimU;
	mcU.flags = kShimmerFlagApplyMotionOffset;
	mcU.prevMotionOffsetX = -1.0f;
	mcU.prevMotionOffsetY = 0.0f;
	mcU.nextMotionOffsetX = 1.0f;
	mcU.nextMotionOffsetY = 0.0f;
	const TemporalShimmerReport cpuMc =
		evaluateTemporalShimmerCpu( transPrev, transCurr, transNext, mcU, cfg, "mc_translate" );
	TemporalShimmerReport gpuMc{};
	require( gpu.evaluateTemporalShimmerImages( transPrev, transCurr, transNext, mcU, cfg, gpuMc, gpuErr,
												"mc_translate" ),
			 "GPU motion-compensated shimmer failed: " + gpuErr );
	require( cpuMc.meanShimmer < 1.0e-5 && gpuMc.meanShimmer < 1.0e-5,
			 "Motion-compensated pure translation should yield ~0 shimmer" );

	std::printf( "[PASS] Test 3: Live Apple Silicon Metal 3.1 GPU parity on Composite, ROI Reduce & Shimmer\n" );
	return GpuAuditOutputs{ gpuIdent, gpuStatic };
}

// ============================================================================
// Test 4: MotionAndContactAuditor Clean Pass & Deliberate Defect Detection
// ============================================================================

MotionAuditReport runTest4MotionAndContactAuditor( const CaptureAndPlateStudioConfig& cfg ) {
	MotionAndContactAuditor auditor( cfg );

	// 4A: Clean contralateral gait + grounded contacts + smooth transition seam.
	const MotionFixture clean = buildLocomotionFixture( false );
	const MotionAuditReport cleanReport = auditor.audit( clean.chains, clean.contacts, clean.actorRoots );
	require( cleanReport.passed && cleanReport.anomalies.empty(),
			 "Clean contralateral locomotion fixture must pass MotionAndContactAuditor" );
	require( cleanReport.steadySpanCount >= 1u && cleanReport.hasLimbPhaseMetrics,
			 "Expected at least one steady travel span with limb phase metrics" );
	require( cleanReport.leftArmRightLegCorrelation > 0.90 && cleanReport.rightArmLeftLegCorrelation > 0.90,
			 "Expected strong positive contralateral arm-vs-leg correlation" );
	require( cleanReport.leftArmLeftLegCorrelation < -0.90 && cleanReport.rightArmRightLegCorrelation < -0.90,
			 "Expected strong negative ipsilateral arm-vs-leg correlation" );
	require( cleanReport.maxContactSlipCm < 1.0e-4, "Clean stance must have ~0 contact slip" );
	require( cleanReport.maxFloorPenetrationCm == 0.0, "Clean stance must have 0 floor penetration" );
	require( cleanReport.transitionSeamCount == 1u, "Expected exactly 1 transition seam at frame 60" );
	require( cleanReport.maxTransitionPositionJumpCm <= cfg.maxTransitionPositionJumpCm,
			 "Clean transition seam must stay within position continuity limit" );

	// 4B: Deliberate foot slip during stance (+3.5 cm horizontal slide).
	MotionFixture slipFx = clean;
	for ( ContactSample& c : slipFx.contacts ) {
		if ( c.effectorId == 0u && c.frameIndex >= 10u && c.frameIndex <= 20u && c.inContact ) {
			c.worldPositionCm.x += 0.35f * static_cast<float>( c.frameIndex - 10u );
		}
	}
	const MotionAuditReport slipReport = auditor.audit( slipFx.chains, slipFx.contacts, slipFx.actorRoots );
	require( !slipReport.passed && hasAnomalyCategory( slipReport, "contact_slip" ) &&
				 slipReport.maxContactSlipCm >= 3.4,
			 "Auditor failed to catch deliberate 3.5 cm contact slip" );

	// 4C: Deliberate floor penetration (1.8 cm below support plane).
	MotionFixture penFx = clean;
	for ( ContactSample& c : penFx.contacts ) {
		if ( c.effectorId == 1u && c.frameIndex == 40u ) {
			c.worldPositionCm.z = -1.8f;
		}
	}
	const MotionAuditReport penReport = auditor.audit( penFx.chains, penFx.contacts, penFx.actorRoots );
	require( !penReport.passed && hasAnomalyCategory( penReport, "floor_penetration" ) &&
				 penReport.maxFloorPenetrationCm >= 1.75,
			 "Auditor failed to catch deliberate 1.8 cm floor penetration" );

	// 4D: Deliberate single-frame joint angular snap (> 45 deg/frame).
	MotionFixture snapFx = clean;
	for ( JointChainSample& j : snapFx.chains ) {
		if ( j.chainId == 0u && j.frameIndex == 35u ) {
			j.midPositionCm.x += 25.0f;
			j.primaryJointAngleDeg += 45.0f;
		}
	}
	const MotionAuditReport snapReport = auditor.audit( snapFx.chains, snapFx.contacts, snapFx.actorRoots );
	require( !snapReport.passed && hasAnomalyCategory( snapReport, "angular_snap" ) &&
				 snapReport.maxAngularVelocityDegPerFrame >= 40.0,
			 "Auditor failed to catch deliberate joint angular snap" );

	// 4E: Deliberate pacing gait (ipsilateral arm swing).
	const MotionFixture pacingFx = buildLocomotionFixture( true );
	const MotionAuditReport pacingReport =
		auditor.audit( pacingFx.chains, pacingFx.contacts, pacingFx.actorRoots );
	require( !pacingReport.passed && hasAnomalyCategory( pacingReport, "limb_phase_coupling" ),
			 "Auditor failed to catch deliberate ipsilateral pacing gait defect" );

	// 4F: Deliberate transition-seam pop (+6.0 cm teleport at clip transition frame 60).
	MotionFixture popFx = clean;
	for ( JointChainSample& j : popFx.chains ) {
		if ( j.chainId == 2u && j.frameIndex >= 60u ) {
			j.tipPositionCm.x += 6.0f;
		}
	}
	const MotionAuditReport popReport = auditor.audit( popFx.chains, popFx.contacts, popFx.actorRoots );
	require( !popReport.passed && hasAnomalyCategory( popReport, "transition_position_jump" ) &&
				 hasAnomalyCategory( popReport, "transition_velocity_jump" ) &&
				 popReport.maxTransitionPositionJumpCm >= 5.5,
			 "Auditor failed to catch deliberate transition-seam pop" );

	std::printf( "[PASS] Test 4: MotionAndContactAuditor clean pass & slip/penetration/snap/gait/seam catches\n" );
	return cleanReport;
}

// ============================================================================
// Test 5: Unified Scorecard Strict RFC 8259 JSON Round-Trip & Markdown Export
// ============================================================================

void runTest5ScorecardExport( const CaptureAndPlateStudioConfig& cfg, const GpuAuditOutputs& gpuOut,
							  const MotionAuditReport& motionReport ) {
	CaptureSessionController controller( cfg );
	CaptureShotSpec spec{};
	spec.shotName = "studio_comparison_plate";
	spec.subjectId = "generic_actor_a";
	spec.colorMode = CaptureColorMode::DryDisplaySrgb;
	spec.colorSpace = kPlateColorSpaceRec709;
	spec.referenceFps = 24u;
	spec.targetFps = 60u;

	const PlateCadenceMapper cadence = controller.makeCadenceMapper( 24u, 60u, 0u, 240u );
	const PlateComparisonScorecard scorecard = controller.buildScorecard(
		spec, cadence, 600u, { gpuOut.identicalMetrics }, { gpuOut.staticShimmer }, motionReport );
	require( scorecard.overallPassed && scorecard.cadenceVerified && scorecard.allRoisPassed &&
				 scorecard.temporalShimmerPassed && scorecard.motionAuditPassed,
			 "Expected unified scorecard to pass overall" );

	const std::string jsonOut = controller.exportScorecardJson( scorecard );
	auto parsed = engine::core::parseConfigJson( jsonOut, "<scorecard>" );
	require( static_cast<bool>( parsed ) && parsed.value().isObject(),
			 "Exported scorecard JSON failed strict RFC 8259 parse: " +
				 ( parsed ? std::string{} : parsed.error().format() ) );

	const std::string mdOut = controller.exportScorecardMarkdown( scorecard );
	require( mdOut.find( "# Plate Comparison Scorecard:" ) != std::string::npos &&
				 mdOut.find( "## Optical ROI Metrics" ) != std::string::npos &&
				 mdOut.find( "## Temporal Shimmer Metrics" ) != std::string::npos &&
				 mdOut.find( "## Motion & Contact Audit" ) != std::string::npos,
			 "Exported scorecard Markdown missing expected sections" );

	std::printf( "[PASS] Test 5: Unified scorecard strict RFC 8259 JSON round-trip & Markdown export\n" );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			const CaptureAndPlateStudioConfig cfg = runTest0ConfigAndPolicy();
			runTest1ExactRationalCadence( cfg );
			runTest2ArchiveRotation( cfg );
			const GpuAuditOutputs gpuOut = runTest3MetalGpuParity( cfg );
			const MotionAuditReport motionReport = runTest4MotionAndContactAuditor( cfg );
			runTest5ScorecardExport( cfg, gpuOut, motionReport );
			std::printf( "ALL CaptureAndPlateStudioNativeTest CHECKS PASSED.\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "CaptureAndPlateStudioNativeTest FAILED: %s\n", ex.what() );
			return 1;
		}
	}
}
