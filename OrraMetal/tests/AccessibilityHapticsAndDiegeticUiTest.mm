// Verification suite for OrraMetal Frontier Accessibility, CoreHaptics/DualSense AHAP,
// Multi-Modal Input Routing, 3D Diegetic UI, and Immediate-Mode Editor Toolkit:
//   - OrraMetal/Engine/UI/Frontier/AccessibilityHapticsInputAndDiegeticUi.h
//   - OrraMetal/Engine/UI/Frontier/AccessibilityHapticsInputAndDiegeticUi.hpp
//   - OrraMetal/Engine/Config/UI/Frontier/accessibility_haptics_input_and_diegetic_ui_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/UI/Frontier/AccessibilityHapticsInputAndDiegeticUi.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <new>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0ull, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::ui::frontier;

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _a = static_cast<double>( a );                                                            \
		const double _b = static_cast<double>( b );                                                            \
		const double _e = static_cast<double>( eps );                                                          \
		if ( !std::isfinite( _a ) || !std::isfinite( _b ) || std::fabs( _a - _b ) > _e ) {                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

// Independent W3C WCAG 2.1 contrast oracle (does not call production code).
double oracleWcagContrast( UiRgba fg, UiRgba bg ) {
	auto lin = []( double c ) {
		c = std::clamp( c, 0.0, 1.0 );
		return ( c <= 0.04045 ) ? ( c / 12.92 ) : std::pow( ( c + 0.055 ) / 1.055, 2.4 );
	};
	const double a = std::clamp( static_cast<double>( fg.a ), 0.0, 1.0 );
	const double fr = std::clamp( static_cast<double>( fg.r ), 0.0, 1.0 ) * a +
					  std::clamp( static_cast<double>( bg.r ), 0.0, 1.0 ) * ( 1.0 - a );
	const double fgG = std::clamp( static_cast<double>( fg.g ), 0.0, 1.0 ) * a +
					   std::clamp( static_cast<double>( bg.g ), 0.0, 1.0 ) * ( 1.0 - a );
	const double fb = std::clamp( static_cast<double>( fg.b ), 0.0, 1.0 ) * a +
					  std::clamp( static_cast<double>( bg.b ), 0.0, 1.0 ) * ( 1.0 - a );
	const double l1 = 0.2126 * lin( fr ) + 0.7152 * lin( fgG ) + 0.0722 * lin( fb );
	const double l2 = 0.2126 * lin( bg.r ) + 0.7152 * lin( bg.g ) + 0.0722 * lin( bg.b );
	return ( std::max( l1, l2 ) + 0.05 ) / ( std::min( l1, l2 ) + 0.05 );
}

// 1. Shared POD ABI sizes & live Metal 3.1 GPU round-trip.
void testAbiAndMetalGpu() {
	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		CHECK( device != nil );
		if ( device == nil ) {
			return;
		}
		const auto root = engine::core::detail::discoverConfigRoot( {} );
		const auto headerPath =
			root / "Engine" / "UI" / "Frontier" / "AccessibilityHapticsInputAndDiegeticUi.h";
		std::ifstream ifs( headerPath );
		CHECK( ifs.good() );
		std::ostringstream src;
		std::string line;
		while ( std::getline( ifs, line ) ) {
			if ( line.find( "#pragma once" ) != std::string::npos ) {
				continue;
			}
			src << line << "\n";
		}
		src << R"METAL(
kernel void verifyAhidAbiSizes(
	device uint32_t* outSizes [[buffer(0)]],
	uint tid [[thread_position_in_grid]] ) {
	if ( tid != 0u ) {
		return;
	}
	using namespace engine::ui::frontier;
	outSizes[0] = static_cast<uint32_t>( sizeof( UiVec2 ) );
	outSizes[1] = static_cast<uint32_t>( sizeof( UiVec3 ) );
	outSizes[2] = static_cast<uint32_t>( sizeof( UiRect2D ) );
	outSizes[3] = static_cast<uint32_t>( sizeof( UiRgba ) );
	outSizes[4] = static_cast<uint32_t>( sizeof( SoundRadarArcGpu ) );
	outSizes[5] = static_cast<uint32_t>( sizeof( AccessibilityMetricsSnapshot ) );
	outSizes[6] = static_cast<uint32_t>( sizeof( HapticEnvelopeParams ) );
	outSizes[7] = static_cast<uint32_t>( sizeof( AdaptiveTriggerProfile ) );
	outSizes[8] = static_cast<uint32_t>( sizeof( AdaptiveTriggerSample ) );
	outSizes[9] = static_cast<uint32_t>( sizeof( DiegeticPanelSpec ) );
	outSizes[10] = static_cast<uint32_t>( sizeof( DiegeticRayHit ) );
}
)METAL";

		MTLCompileOptions* opts = [[MTLCompileOptions alloc] init];
		opts.languageVersion = MTLLanguageVersion3_1;
		NSError* err = nil;
		NSString* msl = [NSString stringWithUTF8String:src.str().c_str()];
		id<MTLLibrary> lib = [device newLibraryWithSource:msl options:opts error:&err];
		if ( lib == nil ) {
			std::cerr << "[FAIL] Metal 3.1 compile error: "
					  << ( err ? err.localizedDescription.UTF8String : "unknown" ) << "\n";
			++gFailures;
			return;
		}
		id<MTLFunction> fn = [lib newFunctionWithName:@"verifyAhidAbiSizes"];
		CHECK( fn != nil );
		id<MTLComputePipelineState> pso = [device newComputePipelineStateWithFunction:fn error:&err];
		CHECK( pso != nil );
		if ( pso == nil ) {
			return;
		}
		id<MTLBuffer> buf = [device newBufferWithLength:sizeof( uint32_t ) * 16u
												options:MTLResourceStorageModeShared];
		id<MTLCommandQueue> q = [device newCommandQueue];
		id<MTLCommandBuffer> cmd = [q commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pso];
		[enc setBuffer:buf offset:0 atIndex:0];
		[enc dispatchThreads:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 1, 1, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto* gpuSizes = static_cast<const uint32_t*>( buf.contents );
		CHECK( gpuSizes[0] == sizeof( UiVec2 ) );
		CHECK( gpuSizes[1] == sizeof( UiVec3 ) );
		CHECK( gpuSizes[2] == sizeof( UiRect2D ) );
		CHECK( gpuSizes[3] == sizeof( UiRgba ) );
		CHECK( gpuSizes[4] == sizeof( SoundRadarArcGpu ) );
		CHECK( gpuSizes[5] == sizeof( AccessibilityMetricsSnapshot ) );
		CHECK( gpuSizes[6] == sizeof( HapticEnvelopeParams ) );
		CHECK( gpuSizes[7] == sizeof( AdaptiveTriggerProfile ) );
		CHECK( gpuSizes[8] == sizeof( AdaptiveTriggerSample ) );
		CHECK( gpuSizes[9] == sizeof( DiegeticPanelSpec ) );
		CHECK( gpuSizes[10] == sizeof( DiegeticRayHit ) );
	}
}

// 2. Strict mirrored JSON config, negative overrides, upward overrides & opt-in zero-cost.
AccessibilityHapticsInputAndDiegeticUiConfig testConfigAndOptInZeroCost() {
	engine::core::ConfigRegistry reg{};
	auto loaded = AccessibilityHapticsInputAndDiegeticUiConfig::loadDefaultConfig( reg );
	CHECK( bool( loaded ) );
	if ( !loaded ) {
		std::cerr << "[FAIL] default config load error: " << loaded.error().format() << "\n";
		return AccessibilityHapticsInputAndDiegeticUiConfig{};
	}
	const AccessibilityHapticsInputAndDiegeticUiConfig cfg = *loaded.value();
	CHECK( cfg.enabled );
	CHECK_NEAR( cfg.wcagAaNormalRatio, 4.5f, 1e-6f );
	CHECK_NEAR( cfg.wcagAaaNormalRatio, 7.0f, 1e-6f );
	CHECK_NEAR( cfg.inputCombatBufferMs, 100.0f, 1e-6f );
	CHECK( cfg.a11yMaxNodes == 256u );
	CHECK( cfg.dockMaxNodes == 64u );

	// Negative override: wrong schema_version.
	{
		auto parsed = engine::core::parseConfigJson( R"({"schema_version": 2})", "bad_schema.json" );
		CHECK( bool( parsed ) );
		auto res = AccessibilityHapticsInputAndDiegeticUiConfig::fromConfig( parsed.value().asObject(),
																			 "bad_schema.json" );
		CHECK( !bool( res ) );
		CHECK( res.error().code == engine::core::ConfigErrorCode::SchemaVersionMismatch );
	}

	// Negative override: missing required keys.
	{
		auto parsed = engine::core::parseConfigJson( R"({"schema_version": 1})", "missing_keys.json" );
		CHECK( bool( parsed ) );
		auto res = AccessibilityHapticsInputAndDiegeticUiConfig::fromConfig( parsed.value().asObject(),
																			 "missing_keys.json" );
		CHECK( !bool( res ) );
		CHECK( res.error().code == engine::core::ConfigErrorCode::MissingRequiredKey );
	}

	// Negative override: unknown/misspelled key caught by finishStrict().
	{
		engine::core::ConfigRegistry badReg{};
		badReg.setEngineOverrideJson( "UI/Frontier/AccessibilityHapticsInputAndDiegeticUi",
									  R"({"unexpected_typo_field": 123})" );
		auto res = AccessibilityHapticsInputAndDiegeticUiConfig::loadDefaultConfig( badReg );
		CHECK( !bool( res ) );
		CHECK( res.error().code == engine::core::ConfigErrorCode::UnknownKey );
	}

	// Negative override: cross-field range violations.
	{
		engine::core::ConfigRegistry badScaleReg{};
		badScaleReg.setEngineOverrideJson( "UI/Frontier/AccessibilityHapticsInputAndDiegeticUi",
										   R"({"ui_scale_min": 2.0, "ui_scale_max": 1.25})" );
		auto res = AccessibilityHapticsInputAndDiegeticUiConfig::loadDefaultConfig( badScaleReg );
		CHECK( !bool( res ) );
		CHECK( res.error().code == engine::core::ConfigErrorCode::RangeViolation );

		engine::core::ConfigRegistry badWcagReg{};
		badWcagReg.setEngineOverrideJson( "UI/Frontier/AccessibilityHapticsInputAndDiegeticUi",
										  R"({"wcag_aa_normal_ratio": 8.0, "wcag_aaa_normal_ratio": 7.0})" );
		auto wRes = AccessibilityHapticsInputAndDiegeticUiConfig::loadDefaultConfig( badWcagReg );
		CHECK( !bool( wRes ) );
		CHECK( wRes.error().code == engine::core::ConfigErrorCode::RangeViolation );

		engine::core::ConfigRegistry badCapReg{};
		badCapReg.setEngineOverrideJson( "UI/Frontier/AccessibilityHapticsInputAndDiegeticUi",
										 R"({"caption_max_visible": 40, "caption_queue_capacity": 16})" );
		auto cRes = AccessibilityHapticsInputAndDiegeticUiConfig::loadDefaultConfig( badCapReg );
		CHECK( !bool( cRes ) );
		CHECK( cRes.error().code == engine::core::ConfigErrorCode::RangeViolation );
	}

	// Negative override: type mismatch.
	{
		engine::core::ConfigRegistry badTypeReg{};
		badTypeReg.setEngineOverrideJson( "UI/Frontier/AccessibilityHapticsInputAndDiegeticUi",
										  R"({"enabled": "yes"})" );
		auto res = AccessibilityHapticsInputAndDiegeticUiConfig::loadDefaultConfig( badTypeReg );
		CHECK( !bool( res ) );
		CHECK( res.error().code == engine::core::ConfigErrorCode::TypeMismatch );
	}

	// Valid override + opt-in zero-cost disabled path.
	{
		engine::core::ConfigRegistry disabledReg{};
		disabledReg.setEngineOverrideJson( "UI/Frontier/AccessibilityHapticsInputAndDiegeticUi",
										   R"({"enabled": false, "input_combat_buffer_ms": 120.0})" );
		auto res = AccessibilityHapticsInputAndDiegeticUiConfig::loadDefaultConfig( disabledReg );
		CHECK( bool( res ) );
		CHECK( !res.value()->enabled );
		CHECK_NEAR( res.value()->inputCombatBufferMs, 120.0f, 1e-6f );

		AccessibilityHapticsInputAndDiegeticUiEngine disabledEngine{};
		disabledEngine.configure( *res.value() );
		CHECK( !disabledEngine.isEnabled() );

		ScopedZeroAllocProbe probe;
		for ( int i = 0; i < 64; ++i ) {
			disabledEngine.tick( 1.0f / 60.0f, static_cast<double>( i ) / 60.0 );
		}
		CHECK( probe.allocations() == 0ull );
	}

	return cfg;
}

// 3. Live Semantic Accessibility Tree, Focus Order, Modal Trap & Live-Region Announcements.
void testSemanticAccessibilityTree( const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) {
	AccessibilitySuite suite{};
	suite.configure( cfg );
	SemanticAccessibilityTree& tree = suite.tree();

	const uint32_t rootId = tree.addNode( kSemanticRoleRegion, "Main HUD", UiRect2D{ 0, 0, 1920, 1080 } );
	const uint32_t btnLater =
		tree.addNode( kSemanticRoleButton, "Quit", UiRect2D{ 100, 300, 120, 40 }, rootId, true, 30 );
	const uint32_t btnFirst =
		tree.addNode( kSemanticRoleButton, "Play", UiRect2D{ 100, 100, 120, 40 }, rootId, true, 10 );
	const uint32_t sliderVol =
		tree.addNode( kSemanticRoleSlider, "Master Volume", UiRect2D{ 100, 200, 200, 32 }, rootId, true, 20,
					  kLiveRegionPolite, 1.0 );
	const uint32_t btnDisabled =
		tree.addNode( kSemanticRoleButton, "Locked", UiRect2D{ 100, 400, 120, 40 }, rootId, true, 15 );
	tree.setNodeState( btnDisabled, false, true );
	const uint32_t alertId =
		tree.addNode( kSemanticRoleAlert, "Low Health Warning", UiRect2D{ 500, 20, 300, 48 }, rootId, false, 0,
					  kLiveRegionOff, 1.1 );
	CHECK( alertId != kAhidInvalidId );

	// Alert must automatically emit an Assertive live-region announcement.
	bool sawAssertiveAlert = false;
	LiveAnnouncement ann{};
	while ( tree.popAnnouncement( ann ) ) {
		if ( ann.sourceNodeId == alertId && ann.politeness == kLiveRegionAssertive &&
			 ann.message.view() == "Low Health Warning" ) {
			sawAssertiveAlert = true;
		}
	}
	CHECK( sawAssertiveAlert );

	// Slider update announces on change and suppresses identical value re-announcement.
	tree.setNodeValue( sliderVol, 0.0f, 100.0f, 75.0f, "75 percent", 1.2 );
	CHECK( tree.pendingAnnouncementCount() == 1u );
	CHECK( tree.popAnnouncement( ann ) );
	CHECK( ann.politeness == kLiveRegionPolite );
	CHECK( ann.message.view() == "75 percent" );
	tree.setNodeValue( sliderVol, 0.0f, 100.0f, 75.0f, "75 percent", 1.3 );
	CHECK( tree.pendingAnnouncementCount() == 0u );

	// Tab-order traversal excludes disabled node and sorts (10, 20, 30).
	std::array<uint32_t, 8> order{};
	const size_t orderCount = tree.buildFocusTraversalOrder( order );
	CHECK( orderCount == 3u );
	CHECK( order[0] == btnFirst );
	CHECK( order[1] == sliderVol );
	CHECK( order[2] == btnLater );

	CHECK( tree.focusNext( 2.0 ) == btnFirst );
	CHECK( tree.focusNext( 2.1 ) == sliderVol );
	CHECK( tree.focusNext( 2.2 ) == btnLater );
	CHECK( tree.focusNext( 2.3 ) == btnFirst );
	CHECK( tree.focusPrevious( 2.4 ) == btnLater );

	// Modal dialog traps focus strictly inside its subtree.
	const uint32_t dlgId =
		tree.addNode( kSemanticRoleDialog, "Confirm Exit", UiRect2D{ 600, 300, 400, 220 }, rootId );
	const uint32_t dlgOk =
		tree.addNode( kSemanticRoleButton, "Confirm", UiRect2D{ 640, 440, 120, 40 }, dlgId, true, 1 );
	const uint32_t dlgCancel =
		tree.addNode( kSemanticRoleButton, "Cancel", UiRect2D{ 800, 440, 120, 40 }, dlgId, true, 2 );
	tree.setActiveModalDialog( dlgId, 3.0 );
	CHECK( tree.focusedNodeId() == dlgOk );
	CHECK( !tree.setFocus( btnFirst, 3.1 ) );
	CHECK( tree.focusNext( 3.2 ) == dlgCancel );
	CHECK( tree.focusNext( 3.3 ) == dlgOk );
	tree.clearModalDialog();
	CHECK( tree.setFocus( btnFirst, 3.4 ) );
}

// 4. WCAG 2.1 AA / AAA contrast checker & auto-adjuster verified against independent oracle.
void testWcagContrastAndPreferences( const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) {
	const UiRgba white{ 1.0f, 1.0f, 1.0f, 1.0f };
	const UiRgba black{ 0.0f, 0.0f, 0.0f, 1.0f };
	const WcagContrastReport wb = WcagContrastEngine::verify( white, black, kWcagLevelAAA, false, cfg );
	CHECK_NEAR( wb.ratio, 21.0f, 1e-3f );
	CHECK( wb.passesAA && wb.passesAAA && wb.passesRequested );

	// Low-contrast pair must be flagged for both AA and AAA.
	const UiRgba lowFg{ 0.28f, 0.30f, 0.42f, 1.0f };
	const UiRgba darkBg{ 0.08f, 0.09f, 0.12f, 1.0f };
	const WcagContrastReport lowRep = WcagContrastEngine::verify( lowFg, darkBg, kWcagLevelAAA, false, cfg );
	CHECK_NEAR( lowRep.ratio, oracleWcagContrast( lowFg, darkBg ), 1e-4 );
	CHECK( !lowRep.passesAA );
	CHECK( !lowRep.passesAAA );

	// Auto-adjust to WCAG 2.1 AAA (>= 7.0:1) on darkBg without modifying background.
	const WcagAdjustedPair fixedAaa = WcagContrastEngine::autoAdjust( lowFg, darkBg, cfg.wcagAaaNormalRatio );
	const double oracleFixedRatio = oracleWcagContrast( fixedAaa.foreground, fixedAaa.background );
	CHECK( !fixedAaa.backgroundModified );
	CHECK( fixedAaa.achievedRatio >= 7.0f );
	CHECK( oracleFixedRatio >= 7.0 );
	CHECK_NEAR( fixedAaa.achievedRatio, oracleFixedRatio, 1e-4 );

	// Worst-case mid-gray background where fg alone cannot reach 7.0:1 must adjust pair to >= 7.0:1.
	const UiRgba midGray{ 0.5f, 0.5f, 0.5f, 1.0f };
	const UiRgba midFg{ 0.45f, 0.48f, 0.52f, 1.0f };
	const WcagAdjustedPair fixedMid = WcagContrastEngine::autoAdjust( midFg, midGray, cfg.wcagAaaNormalRatio );
	const double oracleMidRatio = oracleWcagContrast( fixedMid.foreground, fixedMid.background );
	CHECK( fixedMid.backgroundModified );
	CHECK( fixedMid.achievedRatio >= 7.0f );
	CHECK( oracleMidRatio >= 7.0 );

	// Visual/cognitive preferences: UI scale clamp, dyslexia spacing, reduced motion.
	AccessibilitySuite suite{};
	suite.configure( cfg );
	suite.setUiScale( 0.1f );
	CHECK_NEAR( suite.settings().uiScale, cfg.uiScaleMin, 1e-6f );
	suite.setUiScale( 9.0f );
	CHECK_NEAR( suite.settings().uiScale, cfg.uiScaleMax, 1e-6f );
	suite.setUiScale( 1.5f );
	suite.setDyslexiaFriendlySpacing( true );
	suite.setReducedMotion( true );
	suite.setHighContrast( true );
	suite.setWcagLevel( kWcagLevelAAA );

	CHECK( suite.effectiveLineHeightMultiplier() >= 1.5f );
	CHECK( suite.effectiveLetterSpacingEm() >= 0.12f );
	CHECK( suite.effectiveWordSpacingEm() >= 0.16f );
	CHECK_NEAR( suite.filterMotionDuration( 0.45f ), 0.0f, 1e-6f );
	CHECK_NEAR( suite.filterMotionAmplitude( 8.0f ), 0.0f, 1e-6f );

	const AccessibilityMetricsSnapshot snap = suite.buildMetricsSnapshot();
	CHECK_NEAR( snap.uiScale, 1.5f, 1e-6f );
	CHECK_NEAR( snap.contrastTargetRatio, 7.0f, 1e-6f );
	CHECK( ( snap.flags & kA11yFlagReducedMotion ) != 0u );
	CHECK( ( snap.flags & kA11yFlagDyslexiaSpacing ) != 0u );
	CHECK( ( snap.flags & kA11yFlagHighContrast ) != 0u );
}

// 5. Closed-Captioning priority queue & 360-degree Directional Sound Radar azimuth accuracy.
void testSoundRadarAndClosedCaptions( const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) {
	ClosedCaptionAndSoundRadar radar{};
	radar.configure( cfg );

	const UiVec3 listenerPos{ 10.0f, 1.7f, 5.0f };
	const UiVec3 listenerFwd{ 0.0f, 0.0f, -1.0f };
	const UiVec3 listenerRight{ 1.0f, 0.0f, 0.0f };

	auto checkAzimuth = [&]( UiVec3 soundPos, float expectedDeg ) {
		float dist = 0.0f;
		const float azDeg = ClosedCaptionAndSoundRadar::computeAzimuthRad( listenerPos, listenerFwd,
																		   listenerRight, soundPos, dist ) *
							kAhidUiRadToDeg;
		CHECK_NEAR( azDeg, expectedDeg, 1e-3f );
		CHECK( dist > 0.0f );
	};

	checkAzimuth( UiVec3{ 10.0f, 1.7f, -5.0f }, 0.0f );	  // Front
	checkAzimuth( UiVec3{ 20.0f, 1.7f, 5.0f }, 90.0f );	  // Right
	checkAzimuth( UiVec3{ 10.0f, 1.7f, 15.0f }, 180.0f ); // Behind
	checkAzimuth( UiVec3{ 0.0f, 1.7f, 5.0f }, 270.0f );	  // Left
	checkAzimuth( UiVec3{ 15.0f, 1.7f, 0.0f }, 45.0f );	  // Front-Right
	checkAzimuth( UiVec3{ 5.0f, 1.7f, 10.0f }, 225.0f );  // Rear-Left

	auto makeCue = []( uint32_t speakerId, SoundRadarCategory cat, uint32_t prio, UiVec3 pos, float dur,
					   std::string_view tag, std::string_view text ) {
		SpatialSoundCue c{};
		c.speakerId = speakerId;
		c.category = cat;
		c.priority = prio;
		c.worldPosition = pos;
		c.loudness01 = 0.9f;
		c.durationSec = dur;
		c.speakerTag.assign( tag );
		c.captionText.assign( text );
		return c;
	};

	radar.submitSoundEvent(
		makeCue( 1u, kSoundCategoryAmbient, 1u, UiVec3{ 15.0f, 1.7f, 5.0f }, 1.2f, "Wind", "Gust blows" ),
		listenerPos, listenerFwd, listenerRight );
	radar.submitSoundEvent(
		makeCue( 2u, kSoundCategorySpeech, 6u, UiVec3{ 10.0f, 1.7f, -3.0f }, 4.0f, "Scout", "Hold position!" ),
		listenerPos, listenerFwd, listenerRight );
	radar.submitSoundEvent(
		makeCue( 3u, kSoundCategoryHazard, 10u, UiVec3{ 0.0f, 1.7f, 5.0f }, 2.5f, "Alarm", "Incoming mortar!" ),
		listenerPos, listenerFwd, listenerRight );
	radar.submitSoundEvent(
		makeCue( 4u, kSoundCategoryFootstep, 3u, UiVec3{ 10.0f, 1.7f, 12.0f }, 1.0f, "Guard", "Heavy boots" ),
		listenerPos, listenerFwd, listenerRight );

	const auto vis = radar.visibleCaptions();
	CHECK( vis.size() == 4u );
	CHECK( vis[0].priority == 10u && vis[0].speakerTag.view() == "Alarm" );
	CHECK_NEAR( vis[0].azimuthDeg, 270.0f, 1e-2f );
	CHECK( vis[1].priority == 6u && vis[1].speakerTag.view() == "Scout" );
	CHECK_NEAR( vis[1].azimuthDeg, 0.0f, 1e-2f );
	CHECK( vis[2].priority == 3u && vis[3].priority == 1u );

	const auto arcs = radar.activeRadarArcs();
	CHECK( arcs.size() == 4u );
	CHECK( arcs[0].priority == 10u );
	CHECK_NEAR( arcs[0].azimuthRad * kAhidUiRadToDeg, 270.0f, 1e-2f );

	// Expire short captions & radar arcs cleanly.
	radar.tick( 1.5f );
	CHECK( radar.activeRadarArcs().empty() );
	CHECK( radar.visibleCaptions().size() == 2u );
	CHECK( radar.visibleCaptions()[0].speakerTag.view() == "Alarm" );
	CHECK( radar.visibleCaptions()[1].speakerTag.view() == "Scout" );
}

// 6. CoreHaptics AHAP waveform synth, strict RFC 8259 JSON export & DualSense trigger profiles.
void testHapticsAhapAndAdaptiveTriggers( const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) {
	HapticsAndTriggerSynth synth{};
	synth.configure( cfg );

	CHECK( synth.addTransient( 0.0f, 0.85f, 0.75f ) );
	CHECK( synth.addContinuous( 0.05f, 0.50f, 0.90f, 0.40f, 0.05f, 0.10f, 0.60f, 0.15f ) );

	// Independent ADSR envelope checkpoints on continuous event (starts at t=0.05).
	const HapticEnvelopeParams cont = synth.events()[1];
	CHECK_NEAR( HapticsAndTriggerSynth::evaluateEnvelopeAmplitude( cont, 0.075f ), 0.90f * 0.50f, 1e-4f );
	CHECK_NEAR( HapticsAndTriggerSynth::evaluateEnvelopeAmplitude( cont, 0.100f ), 0.90f * 1.00f, 1e-4f );
	CHECK_NEAR( HapticsAndTriggerSynth::evaluateEnvelopeAmplitude( cont, 0.150f ), 0.90f * 0.80f, 1e-4f );
	CHECK_NEAR( HapticsAndTriggerSynth::evaluateEnvelopeAmplitude( cont, 0.300f ), 0.90f * 0.60f, 1e-4f );
	CHECK_NEAR( HapticsAndTriggerSynth::evaluateEnvelopeAmplitude( cont, 0.475f ), 0.90f * 0.30f, 1e-4f );
	CHECK_NEAR( HapticsAndTriggerSynth::evaluateEnvelopeAmplitude( cont, 0.600f ), 0.00f, 1e-5f );

	std::array<float, 256> wave{};
	std::array<float, 256> env{};
	synth.synthesizeWaveform( 0.0f, wave, env );
	float peakAbs = 0.0f;
	for ( size_t i = 0u; i < wave.size(); ++i ) {
		CHECK( std::isfinite( wave[i] ) && std::fabs( wave[i] ) <= 1.0f );
		CHECK( std::isfinite( env[i] ) && env[i] >= 0.0f && env[i] <= 1.0f );
		peakAbs = std::max( peakAbs, std::fabs( wave[i] ) );
	}
	CHECK( peakAbs > 0.25f );

	// AHAP JSON export must parse strictly under RFC 8259 JSON parser and match CoreHaptics schema.
	bool truncated = true;
	const std::string_view ahapJson = synth.exportAhapJsonToScratch( truncated );
	CHECK( !truncated );
	CHECK( !ahapJson.empty() );

	auto parsed = engine::core::parseConfigJson( ahapJson, "exported_pattern.ahap" );
	CHECK( bool( parsed ) );
	if ( parsed ) {
		const engine::core::ConfigObject& root = parsed.value().asObject();
		const auto* ver = root.find( "Version" );
		const auto* pat = root.find( "Pattern" );
		CHECK( ver != nullptr && ver->isNumber() );
		CHECK_NEAR( ver->asNumber(), 1.0, 1e-6 );
		CHECK( pat != nullptr && pat->isArray() );
		// 1 transient Event + 1 continuous Event + 1 ADSR ParameterCurve = 3 items.
		CHECK( pat != nullptr && pat->isArray() && pat->asArray().size() == 3u );
		if ( pat != nullptr && pat->isArray() && pat->asArray().size() == 3u ) {
			const auto* ev0Val = pat->asArray()[0].asObject().find( "Event" );
			CHECK( ev0Val != nullptr && ev0Val->isObject() );
			if ( ev0Val != nullptr && ev0Val->isObject() ) {
				const auto* et0 = ev0Val->asObject().find( "EventType" );
				CHECK( et0 != nullptr && et0->isString() && et0->asString() == "HapticTransient" );
			}
			const auto* ev1Val = pat->asArray()[1].asObject().find( "Event" );
			CHECK( ev1Val != nullptr && ev1Val->isObject() );
			if ( ev1Val != nullptr && ev1Val->isObject() ) {
				const auto* et1 = ev1Val->asObject().find( "EventType" );
				const auto* ed1 = ev1Val->asObject().find( "EventDuration" );
				CHECK( et1 != nullptr && et1->isString() && et1->asString() == "HapticContinuous" );
				CHECK( ed1 != nullptr && ed1->isNumber() );
				if ( ed1 != nullptr && ed1->isNumber() ) {
					CHECK_NEAR( ed1->asNumber(), 0.5, 1e-5 );
				}
			}
			const auto* curveVal = pat->asArray()[2].asObject().find( "ParameterCurve" );
			CHECK( curveVal != nullptr && curveVal->isObject() );
			if ( curveVal != nullptr && curveVal->isObject() ) {
				const auto* pid = curveVal->asObject().find( "ParameterID" );
				const auto* ptsVal = curveVal->asObject().find( "ParameterCurveControlPoints" );
				CHECK( pid != nullptr && pid->isString() && pid->asString() == "HapticIntensityControl" );
				CHECK( ptsVal != nullptr && ptsVal->isArray() && ptsVal->asArray().size() >= 4u );
				if ( ptsVal != nullptr && ptsVal->isArray() ) {
					const auto& pts = ptsVal->asArray();
					double prevT = -1.0;
					for ( size_t i = 0u; i < pts.size(); ++i ) {
						const auto* tVal = pts[i].asObject().find( "Time" );
						CHECK( tVal != nullptr && tVal->isNumber() );
						if ( tVal != nullptr && tVal->isNumber() ) {
							const double ptT = tVal->asNumber();
							CHECK( ptT > prevT );
							prevT = ptT;
						}
					}
				}
			}
		}
	}

	// DualSense adaptive trigger profiles.
	const AdaptiveTriggerProfile offProf = synth.makeOffTriggerProfile();
	CHECK_NEAR( HapticsAndTriggerSynth::evaluateTrigger( offProf, 0.7f ).forceNewtons, 0.0f, 1e-6f );

	// Weapon-Break-Wall must exhibit crisp sear-break force discontinuity right at breakPos01 = 0.60.
	const AdaptiveTriggerProfile weaponProf = synth.makeWeaponBreakWallProfile( 0.15f, 0.60f, 0.95f, 12.0f );
	const AdaptiveTriggerSample beforeBreak = HapticsAndTriggerSynth::evaluateTrigger( weaponProf, 0.598f );
	const AdaptiveTriggerSample afterBreak = HapticsAndTriggerSynth::evaluateTrigger( weaponProf, 0.602f );
	CHECK( beforeBreak.pastBreakWall == 0u );
	CHECK( afterBreak.pastBreakWall == 1u );
	CHECK( beforeBreak.forceNewtons > 11.5f );
	CHECK( afterBreak.forceNewtons < 3.5f );
	CHECK( ( beforeBreak.forceNewtons - afterBreak.forceNewtons ) > 8.5f );

	// Bow-Progressive-Tension monotonically increases force and stiffness.
	const AdaptiveTriggerProfile bowProf = synth.makeBowProgressiveTensionProfile( 0.10f, 0.95f, 13.0f, 1.7f );
	const AdaptiveTriggerSample bowLow = HapticsAndTriggerSynth::evaluateTrigger( bowProf, 0.30f );
	const AdaptiveTriggerSample bowMid = HapticsAndTriggerSynth::evaluateTrigger( bowProf, 0.60f );
	const AdaptiveTriggerSample bowHigh = HapticsAndTriggerSynth::evaluateTrigger( bowProf, 0.90f );
	CHECK( bowLow.forceNewtons < bowMid.forceNewtons && bowMid.forceNewtons < bowHigh.forceNewtons );
	CHECK( bowLow.stiffnessNPerUnit < bowHigh.stiffnessNPerUnit );

	// Engine-Vibration oscillates cleanly around preload at configured frequency.
	const AdaptiveTriggerProfile engProf = synth.makeEngineVibrationProfile( 0.10f, 5.0f, 25.0f, 2.0f );
	const AdaptiveTriggerSample engPeak = HapticsAndTriggerSynth::evaluateTrigger( engProf, 1.0f, 0.01 );
	const AdaptiveTriggerSample engTrough = HapticsAndTriggerSynth::evaluateTrigger( engProf, 1.0f, 0.03 );
	CHECK( engPeak.vibrationOffsetN > 1.8f );
	CHECK( engTrough.vibrationOffsetN < -1.8f );
	CHECK( engPeak.forceNewtons > engTrough.forceNewtons + 3.5f );
}

// 7. Multi-Modal Input Action Router, Motor Assist, Chord/Hold/DoubleTap/Combo, 100ms Buffer & Rebind
// Conflicts.
void testMultiModalInputAndMotorAssist( const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) {
	AccessibilitySuite a11y{};
	a11y.configure( cfg );
	MultiModalInputEngine input{};
	input.configure( cfg );

	// Deadzone (radial vs axial) and response curve verification.
	const UiVec2 insideRadial = MultiModalInputEngine::applyDeadzone2D( UiVec2{ 0.10f, 0.10f }, 0.15f, 0.0f,
																		kDeadzoneRadial, kCurveLinear, 1.0f );
	CHECK_NEAR( insideRadial.x, 0.0f, 1e-6f );
	CHECK_NEAR( insideRadial.y, 0.0f, 1e-6f );

	const UiVec2 axialFiltered = MultiModalInputEngine::applyDeadzone2D( UiVec2{ 0.10f, 0.575f }, 0.15f, 0.0f,
																		 kDeadzoneAxial, kCurveLinear, 1.0f );
	CHECK_NEAR( axialFiltered.x, 0.0f, 1e-6f );
	CHECK_NEAR( axialFiltered.y, 0.5f, 1e-4f );

	CHECK_NEAR( MultiModalInputEngine::applyResponseCurve( 0.5f, kCurveExponential, 2.0f ), 0.25f, 1e-5f );
	CHECK_NEAR( MultiModalInputEngine::applyResponseCurve( 0.5f, kCurveSCurve, 2.0f ), 0.5f, 1e-5f );
	const float scLo = MultiModalInputEngine::applyResponseCurve( 0.25f, kCurveSCurve, 2.0f );
	const float scHi = MultiModalInputEngine::applyResponseCurve( 0.75f, kCurveSCurve, 2.0f );
	CHECK_NEAR( scLo + scHi, 1.0f, 1e-5f );

	constexpr uint32_t kActSprintToggle = 1u;
	constexpr uint32_t kActRapidEscape = 2u;
	constexpr uint32_t kActParryChord = 3u;
	constexpr uint32_t kActChargeHold = 4u;
	constexpr uint32_t kActDashDoubleTap = 5u;
	constexpr uint32_t kActFinisherCombo = 6u;
	constexpr uint32_t kActGyroAim = 7u;
	constexpr uint32_t kActSwipeDodge = 8u;
	constexpr uint32_t kActSteer = 9u;
	constexpr uint32_t kActThrottle = 10u;

	auto regAct = [&]( uint32_t id, InputTriggerKind trig, MotorAssistKind motor, std::string_view name ) {
		InputActionSpec s{};
		s.actionId = id;
		s.triggerKind = trig;
		s.motorAssist = motor;
		s.name.assign( name );
		CHECK( input.registerAction( s ) );
	};

	regAct( kActSprintToggle, kTriggerPressed, kMotorAssistHoldToToggle, "SprintToggle" );
	regAct( kActRapidEscape, kTriggerPressed, kMotorAssistRapidTapToHold, "RapidEscape" );
	regAct( kActParryChord, kTriggerChord, kMotorAssistNone, "ParryChord" );
	regAct( kActChargeHold, kTriggerHeld, kMotorAssistNone, "ChargeHold" );
	regAct( kActDashDoubleTap, kTriggerDoubleTap, kMotorAssistNone, "DashDoubleTap" );
	regAct( kActFinisherCombo, kTriggerCombo, kMotorAssistNone, "FinisherCombo" );
	regAct( kActGyroAim, kTriggerPressed, kMotorAssistNone, "GyroAim" );
	regAct( kActSwipeDodge, kTriggerPressed, kMotorAssistNone, "SwipeDodge" );
	regAct( kActSteer, kTriggerPressed, kMotorAssistNone, "Steer" );
	regAct( kActThrottle, kTriggerPressed, kMotorAssistNone, "Throttle" );

	auto bindDigital = [&]( uint32_t actId, uint16_t primary, uint16_t chord = 0u ) {
		InputBindingSpec b{};
		b.actionId = actId;
		b.device = kDeviceGamepad;
		b.controlKind = kControlDigital;
		b.primaryCode = primary;
		b.secondaryChordCode = chord;
		CHECK( input.addBinding( b ) );
	};

	bindDigital( kActSprintToggle, kPadLeftStickPress );
	bindDigital( kActRapidEscape, kPadEast );
	bindDigital( kActParryChord, kPadLeftShoulder, kPadRightShoulder );
	bindDigital( kActChargeHold, kPadNorth );
	bindDigital( kActDashDoubleTap, kPadSouth );
	{
		InputBindingSpec b{};
		b.actionId = kActFinisherCombo;
		b.device = kDeviceGamepad;
		b.controlKind = kControlDigital;
		b.primaryCode = kPadWest;
		b.comboLength = 3u;
		b.comboCodes = { kPadWest, kPadWest, kPadNorth, 0u };
		CHECK( input.addBinding( b ) );
	}
	{
		InputBindingSpec b{};
		b.actionId = kActGyroAim;
		b.device = kDeviceGyro;
		b.controlKind = kControlGyro3D;
		b.innerDeadzone = 1.0f;
		CHECK( input.addBinding( b ) );
	}
	{
		InputBindingSpec b{};
		b.actionId = kActSwipeDodge;
		b.device = kDeviceTouch;
		b.controlKind = kControlTouchGesture;
		b.gestureKind = kGestureSwipeLeft;
		CHECK( input.addBinding( b ) );
	}
	{
		InputBindingSpec b{};
		b.actionId = kActSteer;
		b.device = kDeviceSteeringWheel;
		b.controlKind = kControlWheelAxis;
		b.innerDeadzone = 0.0f;
		b.outerDeadzone = 0.0f;
		CHECK( input.addBinding( b ) );
	}
	{
		InputBindingSpec b{};
		b.actionId = kActThrottle;
		b.device = kDeviceHotas;
		b.controlKind = kControlHotasThrottle;
		b.innerDeadzone = 0.05f;
		CHECK( input.addBinding( b ) );
	}

	// Conflict detector: initially 0 conflicts.
	std::array<InputBindingConflict, 8> conflicts{};
	CHECK( input.detectBindingConflicts( conflicts ) == 0u );

	// Hold-to-Toggle motor assist: press -> release keeps active; bounce within 35ms ignored; second press
	// turns OFF.
	input.beginFrame( 1.00, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadLeftStickPress, true );
	input.resolveFrame( a11y );
	CHECK( input.findActionState( kActSprintToggle )->active );

	input.beginFrame( 1.015, 0.015f );
	input.submitDigital( kDeviceGamepad, kPadLeftStickPress, false );
	input.resolveFrame( a11y );
	CHECK( input.findActionState( kActSprintToggle )->active ); // Latched ON after release!

	input.beginFrame( 1.025, 0.010f );
	input.submitDigital( kDeviceGamepad, kPadLeftStickPress, true ); // Inside 35ms debounce: ignored!
	input.resolveFrame( a11y );
	CHECK( input.findActionState( kActSprintToggle )->active );

	input.beginFrame( 1.045, 0.020f );
	input.submitDigital( kDeviceGamepad, kPadLeftStickPress, false );
	input.resolveFrame( a11y );
	CHECK( input.findActionState( kActSprintToggle )->active );

	input.beginFrame( 1.10, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadLeftStickPress, true );
	input.resolveFrame( a11y );
	CHECK( !input.findActionState( kActSprintToggle )->active ); // Toggled OFF cleanly!
	input.beginFrame( 1.12, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadLeftStickPress, false );
	input.resolveFrame( a11y );

	// Rapid-Tap-to-Hold motor assist: sustained 0.52 s hold (27 frames @ 0.02s) at 10 Hz emits 6 pulses.
	uint32_t totalRapidPulses = 0u;
	for ( int f = 0; f < 27; ++f ) {
		input.beginFrame( 2.00 + static_cast<double>( f ) * 0.02, 0.02f );
		input.submitDigital( kDeviceGamepad, kPadEast, true );
		input.resolveFrame( a11y );
		totalRapidPulses += input.findActionState( kActRapidEscape )->syntheticTapPulses;
	}
	CHECK( totalRapidPulses == 6u );
	input.beginFrame( 2.60, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadEast, false );
	input.resolveFrame( a11y );

	// Chord trigger (LB + RB within 90 ms) + 100 ms combat input buffer recognition.
	input.beginFrame( 3.00, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadLeftShoulder, true );
	input.resolveFrame( a11y );
	CHECK( !input.findActionState( kActParryChord )->justTriggered );

	input.beginFrame( 3.04, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadRightShoulder, true );
	input.resolveFrame( a11y );
	CHECK( input.findActionState( kActParryChord )->justTriggered );
	CHECK( input.peekBufferedAction( kActParryChord, 3.12 ) );		// 80 ms later: inside 100 ms buffer!
	CHECK( input.consumeBufferedAction( kActParryChord, 3.135 ) );	// 95 ms later: consumed!
	CHECK( !input.consumeBufferedAction( kActParryChord, 3.136 ) ); // Consumed once only!

	input.beginFrame( 3.20, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadLeftShoulder, false );
	input.submitDigital( kDeviceGamepad, kPadRightShoulder, false );
	input.resolveFrame( a11y );

	// Hold trigger (350 ms threshold) + expired combat buffer check (> 100 ms).
	for ( int f = 0; f < 10; ++f ) {
		input.beginFrame( 4.00 + static_cast<double>( f ) * 0.04, 0.04f );
		input.submitDigital( kDeviceGamepad, kPadNorth, true );
		input.resolveFrame( a11y );
	}
	CHECK( input.findActionState( kActChargeHold )->triggerCount == 1u );
	const double holdTrigTime = input.findActionState( kActChargeHold )->lastTriggeredTimeSec;
	CHECK( !input.consumeBufferedAction( kActChargeHold, holdTrigTime + 0.15 ) ); // Expired > 100 ms!
	input.beginFrame( 4.50, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadNorth, false );
	input.resolveFrame( a11y );

	// Double-Tap trigger (two taps 140 ms apart <= 280 ms window).
	input.beginFrame( 5.00, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadSouth, true );
	input.resolveFrame( a11y );
	input.beginFrame( 5.05, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadSouth, false );
	input.resolveFrame( a11y );
	input.beginFrame( 5.14, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadSouth, true );
	input.resolveFrame( a11y );
	CHECK( input.findActionState( kActDashDoubleTap )->justTriggered );
	input.beginFrame( 5.18, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadSouth, false );
	input.resolveFrame( a11y );

	// Sequential Combo (West -> West -> North) + Gyro + Touch Gesture + Steering Wheel + HOTAS Detent.
	input.beginFrame( 6.00, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadWest, true );
	input.resolveFrame( a11y );
	input.beginFrame( 6.05, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadWest, false );
	input.resolveFrame( a11y );
	input.beginFrame( 6.12, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadWest, true );
	input.resolveFrame( a11y );
	input.beginFrame( 6.16, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadWest, false );
	input.resolveFrame( a11y );
	input.beginFrame( 6.24, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadNorth, true );
	input.submitGyro3D( UiVec3{ 12.0f, -30.0f, 0.0f } );
	input.submitTouchGesture( kGestureSwipeLeft, 1.0f );
	input.submitSteeringWheel( -225.0f );
	input.submitHotasThrottle( 0.815f ); // Inside [0.77, 0.83] detent -> snaps to 0.80!
	input.resolveFrame( a11y );

	CHECK( input.findActionState( kActFinisherCombo )->justTriggered );
	CHECK_NEAR( input.findActionState( kActGyroAim )->gyroDegPerSec.y, -30.0f, 1e-4f );
	CHECK( input.findActionState( kActSwipeDodge )->justTriggered );
	CHECK_NEAR( input.findActionState( kActSteer )->scalarValue, -0.5f, 1e-4f );
	CHECK( input.hotasThrottleInDetent() );
	CHECK_NEAR( input.findActionState( kActThrottle )->scalarValue, 0.80f, 1e-4f );

	// One-handed Left preset remaps kPadSouth -> physical kPadDpadDown seamlessly (live input routing!).
	a11y.setOneHandedPreset( kOneHandedLeft );
	CHECK( AccessibilitySuite::remapOneHandedCode( kPadSouth, kOneHandedLeft ) == kPadDpadDown );
	CHECK( AccessibilitySuite::remapOneHandedCode( kPadRightTrigger, kOneHandedLeft ) == kPadLeftTrigger );
	CHECK( AccessibilitySuite::remapOneHandedCode( kPadDpadUp, kOneHandedRight ) == kPadNorth );
	// Double-tapping physical kPadDpadDown while Left-Handed triggers kActDashDoubleTap (bound to kPadSouth)!
	const uint32_t prevDashCount = input.findActionState( kActDashDoubleTap )->triggerCount;
	input.beginFrame( 7.00, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadDpadDown, true );
	input.resolveFrame( a11y );
	input.beginFrame( 7.04, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadDpadDown, false );
	input.resolveFrame( a11y );
	input.beginFrame( 7.12, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadDpadDown, true );
	input.resolveFrame( a11y );
	CHECK( input.findActionState( kActDashDoubleTap )->triggerCount == prevDashCount + 1u );
	input.beginFrame( 7.16, 0.02f );
	input.submitDigital( kDeviceGamepad, kPadDpadDown, false );
	input.resolveFrame( a11y );
	a11y.setOneHandedPreset( kOneHandedOff );

	// Rebind conflict detection: rebinding binding 1 onto binding 0's key creates an exact conflict.
	CHECK( input.rebind( 1u, kDeviceGamepad, kControlDigital, kPadLeftStickPress ) );
	const size_t conflictCount = input.detectBindingConflicts( conflicts, kOneHandedOff );
	CHECK( conflictCount == 1u );
	CHECK( conflicts[0].bindingIndexA == 0u && conflicts[0].bindingIndexB == 1u );
	CHECK( conflicts[0].conflictingCode == kPadLeftStickPress );
}

// 8. 3D World-Space Diegetic UI (Planar & Curved Cylinder Raycast, Exact UV & Distance Scaling).
void testDiegeticUi3D( const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) {
	DiegeticUiWorld world{};
	world.configure( cfg );

	// Planar panel centered at (0, 1.5, -2.0) facing +Z.
	DiegeticPanelSpec planar{};
	planar.shape = kDiegeticShapePlanar;
	planar.centerX = 0.0f;
	planar.centerY = 1.5f;
	planar.centerZ = -2.0f;
	planar.rightX = 1.0f;
	planar.upY = 1.0f;
	planar.normalZ = 1.0f;
	planar.widthMeters = 2.0f;
	planar.heightMeters = 1.0f;
	planar.pixelWidth = 1000.0f;
	planar.pixelHeight = 500.0f;
	const uint32_t planarIdx = world.registerPanel( planar );
	CHECK( planarIdx == 0u );
	CHECK( world.addWidget(
		planarIdx, DiegeticWidgetRect{ 100u, UiRect2D{ 0.0f, 0.0f, 1000.0f, 500.0f }, 1, true, true } ) );
	CHECK( world.addWidget(
		planarIdx, DiegeticWidgetRect{ 200u, UiRect2D{ 200.0f, 100.0f, 200.0f, 100.0f }, 5, true, true } ) );

	// Ray to UV (0.30, 0.30) -> worldX = (0.3-0.5)*2 = -0.4, worldY = 1.5 + (0.5-0.3)*1 = 1.7, worldZ = -2.0.
	const UiVec3 eye{ 0.0f, 1.5f, 1.0f };
	const UiVec3 targetPlanar{ -0.4f, 1.7f, -2.0f };
	const DiegeticRayHit pHit = world.raycastPanel(
		planarIdx, eye, UiVec3{ targetPlanar.x - eye.x, targetPlanar.y - eye.y, targetPlanar.z - eye.z } );
	CHECK( pHit.hit == 1u );
	CHECK( pHit.frontFacing == 1u );
	CHECK_NEAR( pHit.u, 0.30f, 1e-5f );
	CHECK_NEAR( pHit.v, 0.30f, 1e-5f );
	CHECK_NEAR( pHit.pixelX, 300.0f, 1e-3f );
	CHECK_NEAR( pHit.pixelY, 150.0f, 1e-3f );
	CHECK( pHit.widgetId == 200u ); // Higher zOrder widget wins!
	CHECK( pHit.distanceScale > 1.5f && pHit.distanceScale <= cfg.diegeticMaxReadabilityScale );

	// Curved cylindrical cockpit HUD panel (R = 2.0 m, arc = 90 deg, centered at (0, 1.5, -2.0)).
	DiegeticPanelSpec curved{};
	curved.shape = kDiegeticShapeCurvedCylinder;
	curved.centerX = 0.0f;
	curved.centerY = 1.5f;
	curved.centerZ = -2.0f;
	curved.rightX = 1.0f;
	curved.upY = 1.0f;
	curved.normalZ = 1.0f;
	curved.heightMeters = 1.0f;
	curved.cylinderRadiusMeters = 2.0f;
	curved.arcAngleRad = kAhidUiHalfPi;
	curved.pixelWidth = 1200.0f;
	curved.pixelHeight = 600.0f;
	const uint32_t curvedIdx = world.registerPanel( curved );
	CHECK( curvedIdx == 1u );
	CHECK( world.addWidget(
		curvedIdx, DiegeticWidgetRect{ 77u, UiRect2D{ 800.0f, 100.0f, 200.0f, 120.0f }, 2, true, true } ) );

	// Independent analytical cylinder surface point oracle for UV = (0.75, 0.25):
	// axisCenter = (0, 1.5, 0), theta = +pi/4 -> P = (2*sin(pi/4), 1.5 + 0.25, -2*cos(pi/4)).
	const float thetaOracle = ( 0.75f - 0.5f ) * kAhidUiHalfPi;
	const UiVec3 cylPtOracle{ 2.0f * std::sin( thetaOracle ), 1.75f, -2.0f * std::cos( thetaOracle ) };
	const UiVec3 shiftedOrigin{ 0.15f, 1.40f, 0.25f };
	const UiVec3 cylDir{ cylPtOracle.x - shiftedOrigin.x, cylPtOracle.y - shiftedOrigin.y,
						 cylPtOracle.z - shiftedOrigin.z };
	const DiegeticRayHit cHit = world.raycastPanel( curvedIdx, shiftedOrigin, cylDir );
	CHECK( cHit.hit == 1u );
	CHECK( cHit.frontFacing == 1u );
	CHECK_NEAR( cHit.u, 0.75f, 1e-4f );
	CHECK_NEAR( cHit.v, 0.25f, 1e-4f );
	CHECK_NEAR( cHit.worldX, cylPtOracle.x, 1e-4f );
	CHECK_NEAR( cHit.worldY, cylPtOracle.y, 1e-4f );
	CHECK_NEAR( cHit.worldZ, cylPtOracle.z, 1e-4f );
	CHECK_NEAR( cHit.pixelX, 900.0f, 0.1f );
	CHECK_NEAR( cHit.pixelY, 150.0f, 0.1f );
	CHECK( cHit.widgetId == 77u );

	// Ray outside arc bounds must cleanly miss.
	const DiegeticRayHit missHit =
		world.raycastPanel( curvedIdx, UiVec3{ 0.0f, 1.5f, 0.0f }, UiVec3{ 1.0f, 0.0f, 0.0f } );
	CHECK( missHit.hit == 0u );
	CHECK( missHit.widgetId == kAhidInvalidId );

	// Distance readability scaling clamps cleanly.
	CHECK_NEAR( DiegeticUiWorld::computeDistanceReadabilityScale( curved, 1.5f, 1.0f ), 1.0f, 1e-5f );
	CHECK_NEAR( DiegeticUiWorld::computeDistanceReadabilityScale( curved, 3.0f, 1.0f ), 2.0f, 1e-5f );
	CHECK_NEAR( DiegeticUiWorld::computeDistanceReadabilityScale( curved, 0.2f, 1.0f ),
				cfg.diegeticMinReadabilityScale, 1e-5f );
	CHECK_NEAR( DiegeticUiWorld::computeDistanceReadabilityScale( curved, 10.0f, 1.0f ),
				cfg.diegeticMaxReadabilityScale, 1e-5f );
}

// 9. Immediate-Mode Editor Toolkit: Docking Partition Invariants, Inspector & Pan/Zoom NodeGraph.
void testImmediateEditorToolkit( const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) {
	// 9a. Docking layout splitter: zero-overlap exact viewport area partition.
	ImmediateDockLayout dock{};
	dock.configure( cfg );
	dock.resetWithRootTab( 1u );
	CHECK( dock.addTabToLeaf( 0u, 2u, true ) );
	CHECK( dock.node( 0u ).tabCount == 2u && dock.node( 0u ).activeTabIndex == 1u );
	CHECK( dock.selectTab( 0u, 0u ) );

	uint32_t leftId = kAhidInvalidId;
	const uint32_t rightId = dock.splitLeaf( 0u, kDockSplitHorizontal, 0.25f, 3u, leftId );
	CHECK( leftId != kAhidInvalidId && rightId != kAhidInvalidId );

	uint32_t topRightId = kAhidInvalidId;
	const uint32_t bottomRightId = dock.splitLeaf( rightId, kDockSplitVertical, 0.70f, 4u, topRightId );
	CHECK( topRightId != kAhidInvalidId && bottomRightId != kAhidInvalidId );

	uint32_t centerId = kAhidInvalidId;
	const uint32_t inspectorId = dock.splitLeaf( topRightId, kDockSplitHorizontal, 0.75f, 5u, centerId );
	CHECK( centerId != kAhidInvalidId && inspectorId != kAhidInvalidId );

	uint32_t bottomLeftId = kAhidInvalidId;
	const uint32_t bottomRightSubId =
		dock.splitLeaf( bottomRightId, kDockSplitHorizontal, 0.50f, 6u, bottomLeftId );
	CHECK( bottomLeftId != kAhidInvalidId && bottomRightSubId != kAhidInvalidId );

	const std::array<UiRect2D, 3> viewports{
		UiRect2D{ 0.0f, 0.0f, 1920.0f, 1080.0f },
		UiRect2D{ 16.0f, 24.0f, 1280.0f, 720.0f },
		UiRect2D{ 0.0f, 0.0f, 60.0f, 40.0f },
	};
	for ( const UiRect2D& vp : viewports ) {
		dock.resolveLayout( vp );
		const auto leaves = dock.leafNodeIds();
		CHECK( leaves.size() == 5u );
		double totalArea = 0.0;
		for ( size_t i = 0u; i < leaves.size(); ++i ) {
			const UiRect2D a = dock.node( leaves[i] ).resolvedRect;
			CHECK( a.width >= 0.0f && a.height >= 0.0f );
			CHECK( a.x >= vp.x - 1e-4f && a.y >= vp.y - 1e-4f );
			CHECK( ( a.x + a.width ) <= ( vp.x + vp.width ) + 1e-4f );
			CHECK( ( a.y + a.height ) <= ( vp.y + vp.height ) + 1e-4f );
			totalArea += static_cast<double>( a.width ) * static_cast<double>( a.height );
			for ( size_t j = i + 1u; j < leaves.size(); ++j ) {
				const UiRect2D b = dock.node( leaves[j] ).resolvedRect;
				const double ox = std::max( 0.0, std::min<double>( a.x + a.width, b.x + b.width ) -
													 std::max<double>( a.x, b.x ) );
				const double oy = std::max( 0.0, std::min<double>( a.y + a.height, b.y + b.height ) -
													 std::max<double>( a.y, b.y ) );
				CHECK_NEAR( ox * oy, 0.0, 1e-6 );
			}
		}
		const double expectedArea = static_cast<double>( vp.width ) * static_cast<double>( vp.height );
		CHECK_NEAR( totalArea, expectedArea, 1e-2 );
	}

	// 9b. Property inspector widgets: Float, Vec3, Color, Enum, Curve.
	ImmediatePropertyInspector inspector{};
	inspector.configure( cfg );
	inspector.beginFrame( UiRect2D{ 1560.0f, 0.0f, 360.0f, 756.0f }, 28.0f );

	float rough = 0.4f;
	UiVec3 pos{ 1.0f, 2.0f, 3.0f };
	UiRgba tint{ 0.2f, 1.4f, -0.1f, 0.8f };
	uint32_t blendMode = 2u;
	const std::array<std::string_view, 3> blendOpts{ "Opaque", "Alpha", "Additive" };
	const std::array<CurveKeyframe, 3> keys{ CurveKeyframe{ 1.0f, 1.0f }, CurveKeyframe{ 0.0f, 0.0f },
											 CurveKeyframe{ 0.5f, 0.25f } };

	const uint32_t fFloat = inspector.addFloatField( 10u, "Roughness", rough, 0.0f, 1.0f, 0.25f );
	const uint32_t fVec3 =
		inspector.addVec3Field( 11u, "Position", pos, -10.0f, 10.0f, UiVec3{ 1.0f, -0.5f, 0.0f } );
	const uint32_t fColor = inspector.addColorField( 12u, "Tint", tint );
	const uint32_t fEnum = inspector.addEnumField( 13u, "Blend", blendMode, blendOpts, 1 );
	const uint32_t fCurve = inspector.addCurveField( 14u, "Falloff", keys );

	CHECK( fFloat == 0u && fVec3 == 1u && fColor == 2u && fEnum == 3u && fCurve == 4u );
	CHECK_NEAR( rough, 0.65f, 1e-6f );
	CHECK_NEAR( pos.x, 2.0f, 1e-6f );
	CHECK_NEAR( pos.y, 1.5f, 1e-6f );
	CHECK_NEAR( tint.g, 1.0f, 1e-6f );
	CHECK_NEAR( tint.b, 0.0f, 1e-6f );
	CHECK( blendMode == 0u ); // Wrapped 2 + 1 -> 0!
	CHECK_NEAR( inspector.evaluateCurveField( fCurve, 0.25f ), 0.125f, 1e-5f );
	CHECK_NEAR( inspector.evaluateCurveField( fCurve, 0.75f ), 0.625f, 1e-5f );
	CHECK( inspector.hitTestField( 1600.0f, 40.0f ) == 11u );

	// 9c. Interactive pan/zoom node-graph canvas hit-testing.
	ImmediateNodeGraphCanvas graph{};
	graph.configure( cfg );
	graph.setViewport( UiRect2D{ 100.0f, 50.0f, 1000.0f, 600.0f } );
	graph.setCamera( UiVec2{ 20.0f, -10.0f }, 1.25f );

	// Zoom around screen pivot preserves exact canvas point under cursor.
	const UiVec2 pivotScreen{ 420.0f, 260.0f };
	const UiVec2 beforeZoomCanvas = graph.screenToCanvas( pivotScreen );
	graph.zoomAtScreenPoint( pivotScreen, 1.6f );
	const UiVec2 afterZoomCanvas = graph.screenToCanvas( pivotScreen );
	CHECK_NEAR( beforeZoomCanvas.x, afterZoomCanvas.x, 1e-4f );
	CHECK_NEAR( beforeZoomCanvas.y, afterZoomCanvas.y, 1e-4f );
	const UiVec2 roundTripScreen = graph.canvasToScreen( afterZoomCanvas );
	CHECK_NEAR( roundTripScreen.x, pivotScreen.x, 1e-3f );
	CHECK_NEAR( roundTripScreen.y, pivotScreen.y, 1e-3f );

	NodeGraphCanvasNode n1{};
	n1.nodeId = 101u;
	n1.canvasPos = UiVec2{ 50.0f, 100.0f };
	n1.canvasSize = UiVec2{ 140.0f, 80.0f };
	n1.inputPinCount = 1u;
	n1.outputPinCount = 2u;
	n1.zOrder = 1;
	n1.title.assign( "Source" );

	NodeGraphCanvasNode n2{};
	n2.nodeId = 102u;
	n2.canvasPos = UiVec2{ 320.0f, 140.0f };
	n2.canvasSize = UiVec2{ 140.0f, 80.0f };
	n2.inputPinCount = 2u;
	n2.outputPinCount = 1u;
	n2.zOrder = 2;
	n2.title.assign( "Sink" );

	CHECK( graph.addNode( n1 ) );
	CHECK( graph.addNode( n2 ) );
	CHECK( graph.addEdge( NodeGraphCanvasEdge{ 501u, 101u, 0u, 102u, 0u } ) );

	// Output pin hit test.
	const UiVec2 outPinScreen =
		graph.canvasToScreen( ImmediateNodeGraphCanvas::pinCanvasPosition( n1, true, 0u ) );
	const NodeGraphHitResult pinHit =
		graph.hitTestScreen( UiVec2{ outPinScreen.x + 2.0f, outPinScreen.y - 1.0f } );
	CHECK( pinHit.kind == kGraphHitOutputPin && pinHit.id == 101u && pinHit.pinIndex == 0u );

	// Node body hit test.
	const UiVec2 bodyScreen = graph.canvasToScreen( UiVec2{ 380.0f, 180.0f } );
	const NodeGraphHitResult bodyHit = graph.hitTestScreen( bodyScreen );
	CHECK( bodyHit.kind == kGraphHitNodeBody && bodyHit.id == 102u );

	// Bezier edge midpoint hit test.
	const UiVec2 inPinScreen =
		graph.canvasToScreen( ImmediateNodeGraphCanvas::pinCanvasPosition( n2, false, 0u ) );
	const UiVec2 edgeMidScreen{ 0.5f * ( outPinScreen.x + inPinScreen.x ),
								0.5f * ( outPinScreen.y + inPinScreen.y ) };
	const NodeGraphHitResult edgeHit = graph.hitTestScreen( edgeMidScreen );
	CHECK( edgeHit.kind == kGraphHitEdge && edgeHit.id == 501u );
	CHECK( edgeHit.edgeParamT > 0.35f && edgeHit.edgeParamT < 0.65f );

	// Empty canvas miss.
	const NodeGraphHitResult emptyHit = graph.hitTestScreen( UiVec2{ 990.0f, 640.0f } );
	CHECK( emptyHit.kind == kGraphHitNone );
}

// 10. Strictly 0 steady-state heap allocations & 0 NaN/Inf under adversarial inputs.
void testZeroSteadyStateAllocsAndNanGuards( const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) {
	AccessibilityHapticsInputAndDiegeticUiEngine engine{};
	engine.configure( cfg );
	CHECK( engine.isEnabled() );

	// One-time setup before steady-state loop.
	InputActionSpec act{};
	act.actionId = 1u;
	act.triggerKind = kTriggerPressed;
	act.name.assign( "Primary" );
	CHECK( engine.input().registerAction( act ) );
	InputBindingSpec bind{};
	bind.actionId = 1u;
	bind.device = kDeviceGamepad;
	bind.controlKind = kControlDigital;
	bind.primaryCode = kPadSouth;
	CHECK( engine.input().addBinding( bind ) );

	DiegeticPanelSpec panel{};
	panel.shape = kDiegeticShapeCurvedCylinder;
	panel.centerZ = -2.0f;
	panel.normalZ = 1.0f;
	panel.rightX = 1.0f;
	panel.upY = 1.0f;
	panel.heightMeters = 1.0f;
	panel.cylinderRadiusMeters = 2.0f;
	panel.arcAngleRad = kAhidUiHalfPi;
	const uint32_t panelIdx = engine.diegetic().registerPanel( panel );
	CHECK( engine.diegetic().addWidget(
		panelIdx, DiegeticWidgetRect{ 1u, UiRect2D{ 100, 100, 300, 200 }, 1, true, true } ) );

	engine.dock().resetWithRootTab( 1u );
	uint32_t c0 = kAhidInvalidId;
	(void)engine.dock().splitLeaf( 0u, kDockSplitHorizontal, 0.4f, 2u, c0 );

	NodeGraphCanvasNode gn{};
	gn.nodeId = 1u;
	gn.canvasPos = UiVec2{ 10.0f, 10.0f };
	gn.canvasSize = UiVec2{ 120.0f, 60.0f };
	CHECK( engine.nodeGraph().addNode( gn ) );

	CHECK( engine.haptics().addTransient( 0.0f, 0.8f, 0.6f ) );
	CHECK( engine.haptics().addContinuous( 0.02f, 0.25f, 0.7f, 0.4f, 0.03f, 0.05f, 0.5f, 0.05f ) );
	const AdaptiveTriggerProfile trigProf = engine.haptics().makeWeaponBreakWallProfile();

	// Warm up digital key slot before entering zero-alloc steady-state probe.
	engine.input().beginFrame( 0.0, 1.0f / 60.0f );
	engine.input().submitDigital( kDeviceGamepad, kPadSouth, false );
	engine.tick( 1.0f / 60.0f, 0.0 );

	std::array<float, 64> waveBuf{};
	std::array<float, 64> envBuf{};
	std::array<uint32_t, 16> focusScratch{};

	{
		ScopedZeroAllocProbe probe;
		for ( int frame = 0; frame < 120; ++frame ) {
			const double now = static_cast<double>( frame + 1 ) / 60.0;
			engine.accessibility().tree().beginFrame();
			const uint32_t rId = engine.accessibility().tree().addNode( kSemanticRoleRegion, "HUD",
																		UiRect2D{ 0, 0, 1920, 1080 } );
			const uint32_t bId = engine.accessibility().tree().addNode(
				kSemanticRoleButton, "Action", UiRect2D{ 10, 10, 100, 40 }, rId, true, 1 );
			(void)engine.accessibility().tree().buildFocusTraversalOrder( focusScratch );
			(void)engine.accessibility().tree().setFocus( bId, now );

			(void)WcagContrastEngine::autoAdjust( UiRgba{ 0.3f, 0.3f, 0.35f, 1.0f },
												  UiRgba{ 0.08f, 0.08f, 0.10f, 1.0f }, 7.0f );

			SpatialSoundCue cue{};
			cue.speakerId = 1u;
			cue.category = kSoundCategoryFootstep;
			cue.priority = 3u;
			cue.worldPosition = UiVec3{ 4.0f, 0.0f, -4.0f };
			cue.loudness01 = 0.8f;
			cue.speakerTag.assign( "Guard" );
			cue.captionText.assign( "Step" );
			engine.accessibility().captionsAndRadar().submitSoundEvent( cue, UiVec3{ 0, 0, 0 },
																		UiVec3{ 0, 0, -1 }, UiVec3{ 1, 0, 0 } );

			engine.haptics().synthesizeWaveform( 0.0f, waveBuf, envBuf );
			bool trunc = false;
			(void)engine.haptics().exportAhapJsonToScratch( trunc );
			(void)HapticsAndTriggerSynth::evaluateTrigger( trigProf, 0.55f, now );

			engine.input().beginFrame( now, 1.0f / 60.0f );
			engine.input().submitDigital( kDeviceGamepad, kPadSouth, ( frame % 4 ) == 0 );
			engine.tick( 1.0f / 60.0f, now );

			(void)engine.diegetic().raycastPanel( panelIdx, UiVec3{ 0, 0, 0 }, UiVec3{ 0, 0, -1 } );
			engine.dock().resolveLayout( UiRect2D{ 0, 0, 1920, 1080 } );

			float fVal = 0.5f;
			engine.inspector().beginFrame( UiRect2D{ 0, 0, 300, 400 } );
			(void)engine.inspector().addFloatField( 1u, "Gain", fVal, 0.0f, 1.0f, 0.01f );
			(void)engine.nodeGraph().hitTestScreen( UiVec2{ 50.0f, 40.0f } );
		}
		CHECK( probe.allocations() == 0ull );
	}

	// Adversarial NaN / Inf / degenerate geometry stress checks (0 NaN/Inf outputs).
	const float kNan = std::numeric_limits<float>::quiet_NaN();
	const float kInf = std::numeric_limits<float>::infinity();

	const WcagAdjustedPair nanPair = WcagContrastEngine::autoAdjust( UiRgba{ kNan, kInf, -kInf, kNan },
																	 UiRgba{ kNan, 0.5f, kInf, 1.0f }, kNan );
	CHECK( std::isfinite( nanPair.achievedRatio ) && std::isfinite( nanPair.foreground.r ) &&
		   std::isfinite( nanPair.background.r ) );

	float nanDist = -1.0f;
	const float nanAz = ClosedCaptionAndSoundRadar::computeAzimuthRad(
		UiVec3{ kNan, 0, 0 }, UiVec3{ 0, 0, 0 }, UiVec3{ 0, 0, 0 }, UiVec3{ kInf, -kInf, kNan }, nanDist );
	CHECK( std::isfinite( nanAz ) && std::isfinite( nanDist ) );

	const AdaptiveTriggerSample nanTrig = HapticsAndTriggerSynth::evaluateTrigger( trigProf, kNan, kInf );
	CHECK( std::isfinite( nanTrig.forceNewtons ) && std::isfinite( nanTrig.stiffnessNPerUnit ) &&
		   std::isfinite( nanTrig.vibrationOffsetN ) );

	const UiVec2 nanDz = MultiModalInputEngine::applyDeadzone2D( UiVec2{ kNan, kInf }, kNan, kInf,
																 kDeadzoneRadial, kCurveSCurve, kNan );
	CHECK( std::isfinite( nanDz.x ) && std::isfinite( nanDz.y ) );

	const DiegeticRayHit nanHit =
		engine.diegetic().raycastPanel( panelIdx, UiVec3{ kNan, 0, 0 }, UiVec3{ 0, 0, 0 }, kNan );
	CHECK( nanHit.hit == 0u && std::isfinite( nanHit.u ) && std::isfinite( nanHit.v ) &&
		   std::isfinite( nanHit.distanceScale ) );

	engine.dock().resolveLayout( UiRect2D{ kNan, kInf, -10.0f, kNan } );
	for ( const uint32_t leafId : engine.dock().leafNodeIds() ) {
		const UiRect2D r = engine.dock().node( leafId ).resolvedRect;
		CHECK( std::isfinite( r.x ) && std::isfinite( r.y ) && std::isfinite( r.width ) &&
			   std::isfinite( r.height ) );
	}
}

} // namespace

int main() {
	testAbiAndMetalGpu();
	const AccessibilityHapticsInputAndDiegeticUiConfig cfg = testConfigAndOptInZeroCost();
	testSemanticAccessibilityTree( cfg );
	testWcagContrastAndPreferences( cfg );
	testSoundRadarAndClosedCaptions( cfg );
	testHapticsAhapAndAdaptiveTriggers( cfg );
	testMultiModalInputAndMotorAssist( cfg );
	testDiegeticUi3D( cfg );
	testImmediateEditorToolkit( cfg );
	testZeroSteadyStateAllocsAndNanGuards( cfg );

	if ( gFailures != 0 ) {
		std::cerr << "AccessibilityHapticsAndDiegeticUiTest FAILED (" << gFailures << " failures)\n";
		return 1;
	}
	std::cout << "AccessibilityHapticsAndDiegeticUiTest PASSED (all 10 proof suites, 0 steady-state allocs, 0 "
				 "NaN/Inf)\n";
	return 0;
}
