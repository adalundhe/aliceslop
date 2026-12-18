// Comprehensive Verification Suite for DX Lane 4 (Pillars #10 & #11):
//   AssetProvenanceAndTimeTravelRepro
//   - Suite 0: ABI static_asserts, Strict Engine JSON Config, Overrides,
//              Negative Controls, and Zero-Cost Disabled Path (0 heap allocs)
//   - Suite 1: AssetProvenanceLedger (12-channel clean character asset across
//              all 9 channel kinds & 5 stages, all 4 silent-failure classes,
//              authorized override exemption, runOmissionCanarySelfTest(),
//              human & strict RFC 8259 --format=json defect export)
//   - Suite 2: TimeTravelReproCapsule (30-frame deterministic physics+camera
//              stream, config/presets/breadcrumbs/GPU-NaN-trap/Perfetto spans,
//              atomic .orrarepro disk round-trip, CRC32 & SHA-256 verification,
//              1-bit tamper & truncation rejection, ring-wrap behavior)
//   - Suite 3: TimeTravelScrubber (forward/backward scrubbing 0->29->12->0->20,
//              sparse keyframe replay, bit-exact replay verification, exact
//              frame-17 planted nondeterminism catch, OrraDagBisectEngine JSON
//              export validation)
//
// Compiles cleanly under both pure C++20 (-x c++) and Objective-C++ (-x objective-c++).
// Engine-only: zero project-specific dependencies.

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#endif

#include "Engine/Persistence/Diagnostics/AssetProvenanceAndTimeTravelRepro.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <new>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <unistd.h>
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
	if ( ::posix_memalign( &p, effAlign, req ) != 0 || p == nullptr ) {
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

using namespace engine::core;
using namespace engine::persistence::diagnostics;
namespace frontier = engine::persistence::frontier;

void expectTrue( bool cond, const std::string& msg ) {
	if ( !cond ) {
		throw std::runtime_error( "AssetProvenanceAndTimeTravelReproTest FAILED: " + msg );
	}
}

std::filesystem::path findOrraMetalRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::is_directory( cur / "OrraMetal" / "Engine" / "Config", ec ) ) {
			return cur / "OrraMetal";
		}
		if ( std::filesystem::is_directory( cur / "Engine" / "Config", ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	throw std::runtime_error( "Unable to locate OrraMetal root from current working directory" );
}

struct TempDirGuard {
	std::filesystem::path root{};

	explicit TempDirGuard( std::string_view tag ) {
		std::error_code ec;
		root = std::filesystem::temp_directory_path( ec ) /
			   ( "orra_asset_provenance_repro_test_" + std::string( tag ) + "_" +
				 std::to_string( static_cast<long long>( ::getpid() ) ) + "_" +
				 std::to_string( engine::persistence::diagnostics::detail::nextAtomicTempSequence() ) );
		std::filesystem::remove_all( root, ec );
		std::filesystem::create_directories( root, ec );
		expectTrue( !ec && std::filesystem::is_directory( root, ec ),
					"failed to create temp test dir: " + root.string() );
	}

	~TempDirGuard() noexcept {
		std::error_code ec;
		if ( !root.empty() ) {
			std::filesystem::remove_all( root, ec );
		}
	}

	TempDirGuard( const TempDirGuard& ) = delete;
	TempDirGuard& operator=( const TempDirGuard& ) = delete;
};

// ============================================================================
// Deterministic Physics + Camera POD State for Suites 2 & 3
// ============================================================================

struct SimPhysicsCameraState {
	double posX = 0.0;
	double posY = 1.65;
	double posZ = 0.0;
	double velX = 0.0;
	double velY = 0.0;
	double velZ = 0.0;
	float camYawRad = 0.0f;
	float camPitchRad = -0.08f;
	float camFovDeg = 50.0f;
	uint32_t stepCounter = 0u;
	uint64_t rngState = 0ull;
};

static_assert( std::is_trivially_copyable_v<SimPhysicsCameraState> );
static_assert( std::is_standard_layout_v<SimPhysicsCameraState> );
static_assert( sizeof( SimPhysicsCameraState ) == 72u );

[[nodiscard]] std::vector<uint8_t> serializeSimState( const SimPhysicsCameraState& s ) {
	std::vector<uint8_t> out( sizeof( SimPhysicsCameraState ) );
	std::memcpy( out.data(), &s, sizeof( SimPhysicsCameraState ) );
	return out;
}

[[nodiscard]] bool deserializeSimState( std::span<const uint8_t> bytes, SimPhysicsCameraState& out ) noexcept {
	if ( bytes.size() != sizeof( SimPhysicsCameraState ) ) {
		return false;
	}
	std::memcpy( &out, bytes.data(), sizeof( SimPhysicsCameraState ) );
	return true;
}

[[nodiscard]] uint64_t splitMix64Next( uint64_t& state ) noexcept {
	state += 0x9E3779B97F4A7C15ull;
	uint64_t z = state;
	z = ( z ^ ( z >> 30u ) ) * 0xBF58476D1CE4E5B9ull;
	z = ( z ^ ( z >> 27u ) ) * 0x94D049BB133111EBull;
	return z ^ ( z >> 31u );
}

[[nodiscard]] bool deterministicPhysicsCameraStep( const ScrubStepContext& ctx,
												   std::span<const uint8_t> prevBytes,
												   std::vector<uint8_t>& outNextBytes ) {
	SimPhysicsCameraState st{};
	if ( !deserializeSimState( prevBytes, st ) ) {
		return false;
	}

	const double dt = static_cast<double>( ctx.fixedDtNs ) * 1.0e-9;
	double accelX = 0.0;
	double accelY = -9.80665;
	double accelZ = 0.0;

	for ( const ReproInputEvent& ev : ctx.inputsForTargetFrame ) {
		const auto kind = static_cast<ReproInputKind>( ev.inputKind );
		if ( kind == ReproInputKind::AxisMove ) {
			accelX += static_cast<double>( ev.valueX ) * 6.0;
			accelZ += static_cast<double>( ev.valueY ) * 6.0;
		} else if ( kind == ReproInputKind::PointerDelta ) {
			st.camYawRad += ev.valueX * 0.01f;
			st.camPitchRad = std::clamp( st.camPitchRad + ev.valueY * 0.01f, -1.2f, 1.2f );
		} else if ( kind == ReproInputKind::ButtonDown && ev.controlCode == 101u ) {
			st.velY += 4.2;
		}
	}

	// Deterministic micro-perturbation derived purely from seeded PRNG & frame index.
	const uint64_t draw = splitMix64Next( st.rngState );
	const double microNoise =
		( static_cast<double>( draw & 0xFFFFu ) / 65535.0 - 0.5 ) * 0.002;
	accelX += microNoise;

	st.velX = ( st.velX + accelX * dt ) * 0.99;
	st.velY = st.velY + accelY * dt;
	st.velZ = ( st.velZ + accelZ * dt ) * 0.99;

	st.posX += st.velX * dt;
	st.posY += st.velY * dt;
	st.posZ += st.velZ * dt;

	if ( st.posY < 0.0 ) {
		st.posY = 0.0;
		if ( st.velY < 0.0 ) {
			st.velY = -st.velY * 0.25;
		}
	}

	st.camFovDeg = 50.0f + static_cast<float>( std::min( 10.0, std::abs( st.velX ) + std::abs( st.velZ ) ) );
	st.stepCounter += 1u;

	outNextBytes = serializeSimState( st );
	return true;
}

// ============================================================================
// Suite 0: ABI Asserts, Strict Engine JSON Config, Overrides, Negatives & Zero-Alloc Disabled
// ============================================================================

AssetProvenanceAndTimeTravelReproConfig runSuite0ConfigAndAbi( const std::filesystem::path& orraRoot ) {
	std::cout << "[Suite 0] ABI checks, strict Engine JSON config, overrides, negatives & disabled zero-alloc...\n";

	// 1. Runtime confirmation of fixed ABI contracts and crypto primitives.
	expectTrue( sizeof( OrraReproCapsuleHeader ) == 96u, "OrraReproCapsuleHeader must be 96 bytes" );
	expectTrue( sizeof( ReproFrameSnapshotHeader ) == 40u, "ReproFrameSnapshotHeader must be 40 bytes" );
	expectTrue( sizeof( ReproInputEvent ) == 40u, "ReproInputEvent must be 40 bytes" );
	expectTrue( sizeof( StageBounds3f ) == 24u, "StageBounds3f must be 24 bytes" );

	// Verify IEEE-802.3 CRC32 against standard test vector "123456789" -> 0xCBF43926.
	const char crcVec[] = "123456789";
	const uint32_t crcObserved =
		engine::persistence::diagnostics::detail::crc32Compute( std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( crcVec ), 9u ) );
	expectTrue( crcObserved == 0xCBF43926u, "IEEE-802.3 CRC32 standard test vector mismatch" );

	// Verify reused Orra SHA-256 against FIPS 180-4 empty-message digest.
	const Sha256Digest emptySha = frontier::Sha256::hash( std::span<const uint8_t>{} );
	expectTrue( engine::persistence::diagnostics::detail::hexSha256( emptySha ) ==
					"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
				"FIPS 180-4 empty SHA-256 mismatch" );

	// 2. Load Engine-only mirrored JSON config.
	ConfigRegistry registry( orraRoot );
	auto loadedRes = AssetProvenanceAndTimeTravelReproConfig::loadDefaultConfig( registry );
	expectTrue( static_cast<bool>( loadedRes ),
				"loadDefaultConfig failed: " + ( loadedRes ? std::string{} : loadedRes.error().format() ) );
	const AssetProvenanceAndTimeTravelReproConfig baseCfg = *loadedRes.value();
	expectTrue( baseCfg.isValid(), "base config must be valid" );
	expectTrue( baseCfg.schemaVersion == 1u, "schema_version must be 1" );
	expectTrue( baseCfg.enabled, "default enabled must be true" );
	expectTrue( baseCfg.maxTrackedAssets == 4096u, "default max_tracked_assets mismatch" );
	expectTrue( baseCfg.maxSlotsPerAsset == 256u, "default max_slots_per_asset mismatch" );
	expectTrue( baseCfg.requireOmissionCanaryPass, "default require_omission_canary_pass must be true" );
	expectTrue( baseCfg.maxReproRingFrames == 3600u, "default max_repro_ring_frames mismatch" );
	expectTrue( baseCfg.maxReproInputEvents == 65536u, "default max_repro_input_events mismatch" );
	expectTrue( baseCfg.maxReproBreadcrumbs == 4096u, "default max_repro_breadcrumbs mismatch" );
	expectTrue( baseCfg.maxReproCapsuleMiB == 64u, "default max_repro_capsule_mib mismatch" );
	expectTrue( baseCfg.verifyCrc32AndSha256OnLoad, "default verify_crc32_and_sha256_on_load must be true" );

	// 3. Verify partial override reaches live consumers (both upward & tighter limits).
	ConfigRegistry overrideReg( orraRoot );
	overrideReg.setEngineOverrideJson(
		"Persistence/Diagnostics/AssetProvenanceAndTimeTravelRepro",
		R"({
			"max_tracked_assets": 2,
			"max_slots_per_asset": 2,
			"require_omission_canary_pass": false,
			"max_repro_ring_frames": 4,
			"max_repro_capsule_mib": 128
		})" );
	auto ovRes = AssetProvenanceAndTimeTravelReproConfig::loadDefaultConfig( overrideReg );
	expectTrue( static_cast<bool>( ovRes ), "override load failed" );
	const AssetProvenanceAndTimeTravelReproConfig ovCfg = *ovRes.value();
	expectTrue( ovCfg.maxTrackedAssets == 2u, "override max_tracked_assets not applied" );
	expectTrue( ovCfg.maxSlotsPerAsset == 2u, "override max_slots_per_asset not applied" );
	expectTrue( !ovCfg.requireOmissionCanaryPass, "override require_omission_canary_pass not applied" );
	expectTrue( ovCfg.maxReproRingFrames == 4u, "override max_repro_ring_frames not applied" );
	expectTrue( ovCfg.maxReproCapsuleMiB == 128u, "upward override max_repro_capsule_mib not applied" );
	expectTrue( ovCfg.maxReproInputEvents == 65536u, "untouched sibling key must remain unchanged" );

	// Prove override values reach final AssetProvenanceLedger consumer.
	AssetProvenanceLedger tightLedger( ovCfg );
	expectTrue( static_cast<bool>( tightLedger.registerAsset( "asset_a" ) ), "register asset_a failed" );
	expectTrue( static_cast<bool>( tightLedger.registerAsset( "asset_b" ) ), "register asset_b failed" );
	auto capAssetRes = tightLedger.registerAsset( "asset_c" );
	expectTrue( !capAssetRes && capAssetRes.error().status == DiagnosticsStatus::CapacityExceeded,
				"overridden max_tracked_assets=2 must reject 3rd asset" );

	expectTrue( static_cast<bool>( tightLedger.declareSlot( "asset_a", "slot_1", AssetChannelKind::Bone ) ),
				"declare slot_1 failed" );
	expectTrue(
		static_cast<bool>( tightLedger.declareSlot( "asset_a", "slot_2", AssetChannelKind::MaterialSlot ) ),
		"declare slot_2 failed" );
	auto capSlotRes = tightLedger.declareSlot( "asset_a", "slot_3", AssetChannelKind::ShaderFeature );
	expectTrue( !capSlotRes && capSlotRes.error().status == DiagnosticsStatus::CapacityExceeded,
				"overridden max_slots_per_asset=2 must reject 3rd slot" );

	auto auditNoCanary = tightLedger.auditAsset( "asset_b" );
	expectTrue( static_cast<bool>( auditNoCanary ) && !auditNoCanary.value().canaryRequired &&
					!auditNoCanary.value().canaryExecuted,
				"overridden require_omission_canary_pass=false must skip automatic canary gate" );

	// 4. Negative config controls (must fail loudly with exact ConfigErrorCode).
	auto expectConfigFail = [&]( std::string_view label, std::string_view jsonText, ConfigErrorCode expected ) {
		ConfigRegistry negReg( orraRoot );
		auto r = negReg.loadFromMemory<AssetProvenanceAndTimeTravelReproConfig>( "neg_test", jsonText );
		expectTrue( !r, std::string( "negative control unexpectedly succeeded: " ) + std::string( label ) );
		expectTrue( r.error().code == expected,
					std::string( "negative control '" ) + std::string( label ) + "' got wrong error: " +
						r.error().format() );
	};

	const std::string validBaseJson = R"({
		"schema_version": 1,
		"enabled": true,
		"max_tracked_assets": 4096,
		"max_slots_per_asset": 256,
		"require_omission_canary_pass": true,
		"max_repro_ring_frames": 3600,
		"max_repro_input_events": 65536,
		"max_repro_breadcrumbs": 4096,
		"max_repro_capsule_mib": 64,
		"verify_crc32_and_sha256_on_load": true
	})";
	{
		ConfigRegistry sanityReg( orraRoot );
		expectTrue( static_cast<bool>(
						sanityReg.loadFromMemory<AssetProvenanceAndTimeTravelReproConfig>( "valid_mem",
																						   validBaseJson ) ),
					"in-memory valid JSON baseline failed" );
	}

	expectConfigFail(
		"unknown_key",
		R"({
			"schema_version": 1,
			"enabled": true,
			"max_tracked_assets": 4096,
			"max_slots_per_asset": 256,
			"require_omission_canary_pass": true,
			"max_repro_ring_frames": 3600,
			"max_repro_input_events": 65536,
			"max_repro_breadcrumbs": 4096,
			"max_repro_capsule_mib": 64,
			"verify_crc32_and_sha256_on_load": true,
			"bogus_extra_key": 123
		})",
		ConfigErrorCode::UnknownKey );

	expectConfigFail(
		"missing_required_key",
		R"({
			"schema_version": 1,
			"enabled": true,
			"max_tracked_assets": 4096,
			"max_slots_per_asset": 256,
			"require_omission_canary_pass": true,
			"max_repro_ring_frames": 3600,
			"max_repro_input_events": 65536,
			"max_repro_breadcrumbs": 4096,
			"max_repro_capsule_mib": 64
		})",
		ConfigErrorCode::MissingRequiredKey );

	expectConfigFail(
		"wrong_schema_version",
		R"({
			"schema_version": 2,
			"enabled": true,
			"max_tracked_assets": 4096,
			"max_slots_per_asset": 256,
			"require_omission_canary_pass": true,
			"max_repro_ring_frames": 3600,
			"max_repro_input_events": 65536,
			"max_repro_breadcrumbs": 4096,
			"max_repro_capsule_mib": 64,
			"verify_crc32_and_sha256_on_load": true
		})",
		ConfigErrorCode::SchemaVersionMismatch );

	expectConfigFail(
		"type_mismatch_bool",
		R"({
			"schema_version": 1,
			"enabled": "yes",
			"max_tracked_assets": 4096,
			"max_slots_per_asset": 256,
			"require_omission_canary_pass": true,
			"max_repro_ring_frames": 3600,
			"max_repro_input_events": 65536,
			"max_repro_breadcrumbs": 4096,
			"max_repro_capsule_mib": 64,
			"verify_crc32_and_sha256_on_load": true
		})",
		ConfigErrorCode::TypeMismatch );

	expectConfigFail(
		"range_violation_zero_assets",
		R"({
			"schema_version": 1,
			"enabled": true,
			"max_tracked_assets": 0,
			"max_slots_per_asset": 256,
			"require_omission_canary_pass": true,
			"max_repro_ring_frames": 3600,
			"max_repro_input_events": 65536,
			"max_repro_breadcrumbs": 4096,
			"max_repro_capsule_mib": 64,
			"verify_crc32_and_sha256_on_load": true
		})",
		ConfigErrorCode::RangeViolation );

	expectConfigFail(
		"range_violation_zero_capsule_mib",
		R"({
			"schema_version": 1,
			"enabled": true,
			"max_tracked_assets": 4096,
			"max_slots_per_asset": 256,
			"require_omission_canary_pass": true,
			"max_repro_ring_frames": 3600,
			"max_repro_input_events": 65536,
			"max_repro_breadcrumbs": 4096,
			"max_repro_capsule_mib": 0,
			"verify_crc32_and_sha256_on_load": true
		})",
		ConfigErrorCode::RangeViolation );

	expectConfigFail(
		"non_finite_json",
		R"({
			"schema_version": 1,
			"enabled": true,
			"max_tracked_assets": NaN
		})",
		ConfigErrorCode::ParseError );

	// 5. Zero-cost disabled path (0 heap allocations verified with ScopedZeroAllocProbe).
	AssetProvenanceAndTimeTravelReproConfig disabledCfg = baseCfg;
	disabledCfg.enabled = false;
	const std::array<uint8_t, 8> dummyBytes{ 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u };
	const ReproInputEvent dummyInput{};

	uint64_t disabledAllocs = 0ull;
	bool ledgerDisabledOk = false;
	bool capsuleDisabledOk = false;
	{
		AssetProvenanceLedger disabledLedger;
		TimeTravelReproCapsule disabledCapsule;
		ScopedZeroAllocProbe probe;

		auto cfgL = disabledLedger.configure( disabledCfg );
		auto cfgC = disabledCapsule.configure( disabledCfg );
		auto regR = disabledLedger.registerAsset( "disabled_rig" );
		auto slotR = disabledLedger.declareSlot( "disabled_rig", "bone_0", AssetChannelKind::Bone );
		auto srcR = disabledLedger.recordSourceAuthored( "disabled_rig", "bone_0", AssetChannelKind::Bone,
														 "Armature.bone_0", 0x1234ull, 1u );
		auto audR = disabledLedger.auditAll();
		const bool canR = disabledLedger.runOmissionCanarySelfTest();

		auto frmR = disabledCapsule.recordFrameSnapshot( 0ull, 0ull, dummyBytes, 1024ull, 16.0f, true );
		auto inpR = disabledCapsule.recordInputEvent( dummyInput );
		auto crmR = disabledCapsule.recordBreadcrumb( 1ull, 100ull, 0ull, 1u, 0u, "sim", "noop" );
		auto serR = disabledCapsule.serializeToBytes();

		disabledAllocs = probe.allocations();
		ledgerDisabledOk = static_cast<bool>( cfgL ) && !disabledLedger.isEnabled() && !regR &&
						   regR.error().status == DiagnosticsStatus::Disabled && !slotR && !srcR && !audR &&
						   !canR;
		capsuleDisabledOk = static_cast<bool>( cfgC ) && !disabledCapsule.isEnabled() && !frmR &&
							frmR.error().status == DiagnosticsStatus::Disabled && !inpR && !crmR && !serR;
	}
	expectTrue( ledgerDisabledOk, "disabled AssetProvenanceLedger did not short-circuit with Disabled status" );
	expectTrue( capsuleDisabledOk, "disabled TimeTravelReproCapsule did not short-circuit with Disabled status" );
	expectTrue( disabledAllocs == 0ull,
				"disabled path performed unexpected heap allocations: " + std::to_string( disabledAllocs ) );

	std::cout << "  [PASS] Suite 0 (0 disabled allocs, all config defaults/overrides/negatives verified)\n";
	return baseCfg;
}

// ============================================================================
// Suite 1: AssetProvenanceLedger (12-Channel Clean Asset, All 4 Defect Classes,
//          Authorized Override, Omission-Canary Self-Test, Human & JSON Export)
// ============================================================================

struct SampleChannelSpec {
	const char* slotName;
	AssetChannelKind kind;
	const char* dccNode;
	uint64_t hash64;
	uint32_t elementCount;
};

void populateCleanCharacterAsset( AssetProvenanceLedger& ledger, std::string_view assetId ) {
	static constexpr std::array<SampleChannelSpec, 12> kChannels = { {
		{ "bone_pelvis", AssetChannelKind::Bone, "Armature.Pelvis", 0x10010000A1B2C3D4ull, 1u },
		{ "bone_spine_upper", AssetChannelKind::Bone, "Armature.SpineUpper", 0x10020000B2C3D4E5ull, 1u },
		{ "bs_brow_raise", AssetChannelKind::Blendshape, "FaceMesh.Key_BrowRaise", 0x20010000C3D4E5F6ull, 2048u },
		{ "mat_garment_shell", AssetChannelKind::MaterialSlot, "MAT_OuterGarment", 0x30010000D4E5F607ull, 6u },
		{ "mat_skin_surface", AssetChannelKind::MaterialSlot, "MAT_SkinSubsurface", 0x30020000E5F60718ull, 8u },
		{ "uv_primary_0", AssetChannelKind::UvChannel, "Mesh.UVMap_Primary", 0x40010000F6071829ull, 42000u },
		{ "groom_strand_width", AssetChannelKind::GroomAttribute, "Curves.strand_radius", 0x500100000718293Aull, 18500u },
		{ "tex_albedo_srgb", AssetChannelKind::TextureMap, "IMG_SurfaceAlbedo_4K", 0x6001000018293A4Bull, 16777216u },
		{ "feat_subsurface_lut", AssetChannelKind::ShaderFeature, "SHD_SSS_Profile", 0x70010000293A4B5Cull, 3u },
		{ "feat_aniso_sheen", AssetChannelKind::ShaderFeature, "SHD_AnisotropicSheen", 0x700200003A4B5C6Dull, 2u },
		{ "col_capsule_torso", AssetChannelKind::PhysicsCollider, "COL_TorsoCapsule", 0x800100004B5C6D7Eull, 1u },
		{ "sock_footstep_l", AssetChannelKind::AudioSocket, "SFX_LeftHeelSocket", 0x900100005C6D7E8Full, 1u },
	} };

	expectTrue( static_cast<bool>( ledger.registerAsset( assetId, "dcc/character_rig_alpha.dcc",
														 "cooked/character_rig_alpha.orck" ) ),
				"registerAsset failed for " + std::string( assetId ) );

	const StageBounds3f validBounds{ -0.45f, 0.0f, -0.30f, 0.45f, 1.72f, 0.30f };
	for ( const SampleChannelSpec& ch : kChannels ) {
		expectTrue( static_cast<bool>( ledger.recordSourceAuthored( assetId, ch.slotName, ch.kind, ch.dccNode,
																	ch.hash64, ch.elementCount, validBounds ) ),
					"recordSourceAuthored failed" );
		expectTrue( static_cast<bool>( ledger.recordExported( assetId, ch.slotName, ch.kind,
															  std::string( "orck://" ) + ch.slotName, ch.hash64,
															  ch.elementCount ) ),
					"recordExported failed" );
		expectTrue( static_cast<bool>( ledger.recordImported( assetId, ch.slotName, ch.kind,
															  std::string( "runtime://" ) + ch.slotName,
															  ch.hash64, ch.elementCount ) ),
					"recordImported failed" );
		expectTrue( static_cast<bool>( ledger.recordBoundLive( assetId, ch.slotName, ch.kind,
															   std::string( "live_slot://" ) + ch.slotName,
															   ch.hash64, ch.elementCount ) ),
					"recordBoundLive failed" );
		expectTrue( static_cast<bool>( ledger.recordFinalRendered( assetId, ch.slotName, ch.kind,
																   std::string( "draw_eval://" ) + ch.slotName,
																   ch.hash64, ch.elementCount, true,
																   validBounds ) ),
					"recordFinalRendered failed" );
	}
}

void runSuite1AssetProvenanceLedger( const AssetProvenanceAndTimeTravelReproConfig& baseCfg ) {
	std::cout << "[Suite 1] AssetProvenanceLedger: 12-channel clean asset, all 4 defect classes, canary & JSON...\n";

	AssetProvenanceLedger ledger( baseCfg );
	populateCleanCharacterAsset( ledger, "character_rig_alpha" );

	// 1. Clean 12-channel character asset passes all 5 pipeline stages with 0 defects.
	auto cleanAuditRes = ledger.auditAsset( "character_rig_alpha" );
	expectTrue( static_cast<bool>( cleanAuditRes ), "clean auditAsset failed" );
	const ProvenanceAuditReport& cleanAudit = cleanAuditRes.value();
	expectTrue( cleanAudit.passed, "clean 12-channel asset must pass" );
	expectTrue( cleanAudit.assetsAudited == 1u, "expected 1 asset audited" );
	expectTrue( cleanAudit.channelsAudited == 12u, "expected 12 channels audited" );
	expectTrue( cleanAudit.defects.empty(), "clean asset must report 0 defects" );
	expectTrue( cleanAudit.canaryRequired && cleanAudit.canaryExecuted && cleanAudit.canaryPassed,
				"omission canary gate must execute and pass under default config" );

	// 2. Built-in runOmissionCanarySelfTest() cloning the registered clean 12-channel asset.
	OmissionCanarySelfTestReport canaryReport{};
	const bool canaryOk = ledger.runOmissionCanarySelfTest( "character_rig_alpha", &canaryReport );
	expectTrue( canaryOk && canaryReport.passed, "runOmissionCanarySelfTest on registered asset failed" );
	expectTrue( canaryReport.baselineClean, "canary baselineClean must be true" );
	expectTrue( canaryReport.caughtOmittedAtExport, "canary must catch OmittedAtExport" );
	expectTrue( canaryReport.caughtExportedButUnused, "canary must catch ExportedButUnused" );
	expectTrue( canaryReport.caughtImportedButUnbound, "canary must catch ImportedButUnbound (BoundLive)" );
	expectTrue( canaryReport.caughtImportedButNotRendered,
				"canary must catch ImportedButUnbound (FinalRendered)" );
	expectTrue( canaryReport.caughtOverriddenDownstream, "canary must catch OverriddenDownstream (hash)" );
	expectTrue( canaryReport.caughtDegenerateFinalRender,
				"canary must catch OverriddenDownstream (degenerate FinalRendered)" );
	expectTrue( canaryReport.cases.size() == 6u, "expected 6 canary mutation cases" );

	// Also confirm empty ledger runOmissionCanarySelfTest() passes via canonical synthetic manifest.
	AssetProvenanceLedger emptyLedger( baseCfg );
	OmissionCanarySelfTestReport syntheticCanary{};
	expectTrue( emptyLedger.runOmissionCanarySelfTest( &syntheticCanary ) && syntheticCanary.passed,
				"default runOmissionCanarySelfTest on empty ledger failed" );

	// 3. Exercise EVERY SINGLE ONE of the 4 failure classes explicitly + provenance chains.
	AssetProvenanceLedger defectLedger( baseCfg );
	populateCleanCharacterAsset( defectLedger, "rig_all_four_defects" );

	// Class 1: OmittedAtExport (present in SourceAuthored, missing in Exported)
	expectTrue( static_cast<bool>(
					defectLedger.clearStage( "rig_all_four_defects", "bone_spine_upper", PipelineStage::Exported ) ),
				"clearStage Exported failed" );
	expectTrue( static_cast<bool>(
					defectLedger.clearStage( "rig_all_four_defects", "bone_spine_upper", PipelineStage::Imported ) ),
				"clearStage Imported failed" );
	expectTrue( static_cast<bool>( defectLedger.clearStage( "rig_all_four_defects", "bone_spine_upper",
															PipelineStage::BoundLive ) ),
				"clearStage BoundLive failed" );
	expectTrue( static_cast<bool>( defectLedger.clearStage( "rig_all_four_defects", "bone_spine_upper",
															PipelineStage::FinalRendered ) ),
				"clearStage FinalRendered failed" );

	// Class 2: ExportedButUnused (present in Exported, missing in Imported)
	expectTrue( static_cast<bool>(
					defectLedger.clearStage( "rig_all_four_defects", "tex_albedo_srgb", PipelineStage::Imported ) ),
				"clearStage tex Imported failed" );
	expectTrue( static_cast<bool>( defectLedger.clearStage( "rig_all_four_defects", "tex_albedo_srgb",
															PipelineStage::BoundLive ) ),
				"clearStage tex BoundLive failed" );
	expectTrue( static_cast<bool>( defectLedger.clearStage( "rig_all_four_defects", "tex_albedo_srgb",
															PipelineStage::FinalRendered ) ),
				"clearStage tex FinalRendered failed" );

	// Class 3a: ImportedButUnbound at BoundLive
	expectTrue( static_cast<bool>( defectLedger.clearStage( "rig_all_four_defects", "groom_strand_width",
															PipelineStage::BoundLive ) ),
				"clearStage groom BoundLive failed" );
	expectTrue( static_cast<bool>( defectLedger.clearStage( "rig_all_four_defects", "groom_strand_width",
															PipelineStage::FinalRendered ) ),
				"clearStage groom FinalRendered failed" );

	// Class 3b: ImportedButUnbound at FinalRendered (bound live, never reached draw/eval)
	expectTrue( static_cast<bool>( defectLedger.clearStage( "rig_all_four_defects", "uv_primary_0",
															PipelineStage::FinalRendered ) ),
				"clearStage uv FinalRendered failed" );

	// Class 4a: OverriddenDownstream at BoundLive (silent hash replacement without authorization)
	expectTrue( static_cast<bool>( defectLedger.recordBoundLive( "rig_all_four_defects", "mat_garment_shell",
																 AssetChannelKind::MaterialSlot,
																 "live_slot://fallback_grey",
																 0xDEAD0000BEEF1234ull, 6u, false ) ),
				"recordBoundLive override mutation failed" );

	// Class 4b: OverriddenDownstream at FinalRendered (degenerate transform/material check failed)
	expectTrue( static_cast<bool>( defectLedger.recordFinalRendered( "rig_all_four_defects",
																	 "feat_subsurface_lut",
																	 AssetChannelKind::ShaderFeature,
																	 "draw_eval://degenerate",
																	 0x70010000293A4B5Cull, 3u, false,
																	 std::nullopt, false ) ),
				"recordFinalRendered degenerate mutation failed" );

	auto defectAuditRes = defectLedger.auditAsset( "rig_all_four_defects" );
	expectTrue( static_cast<bool>( defectAuditRes ), "defect auditAsset failed" );
	const ProvenanceAuditReport& defectAudit = defectAuditRes.value();
	expectTrue( !defectAudit.passed, "defective asset MUST fail audit" );
	expectTrue( defectAudit.defectCount( ProvenanceDefectKind::OmittedAtExport ) == 1u,
				"expected exactly 1 OmittedAtExport defect" );
	expectTrue( defectAudit.defectCount( ProvenanceDefectKind::ExportedButUnused ) == 1u,
				"expected exactly 1 ExportedButUnused defect" );
	expectTrue( defectAudit.defectCount( ProvenanceDefectKind::ImportedButUnbound ) == 2u,
				"expected 2 ImportedButUnbound defects (BoundLive + FinalRendered)" );
	expectTrue( defectAudit.defectCount( ProvenanceDefectKind::OverriddenDownstream ) == 2u,
				"expected 2 OverriddenDownstream defects (BoundLive hash + FinalRendered degenerate)" );
	expectTrue( defectAudit.defects.size() == 6u, "expected 6 total defects" );

	auto findDefect = [&]( std::string_view slotName, ProvenanceDefectKind kind,
						   PipelineStage failedStage ) -> const ProvenanceDefect* {
		for ( const ProvenanceDefect& d : defectAudit.defects ) {
			if ( d.slotName == slotName && d.defectKind == kind && d.failedStage == failedStage ) {
				return &d;
			}
		}
		return nullptr;
	};

	const ProvenanceDefect* dExport =
		findDefect( "bone_spine_upper", ProvenanceDefectKind::OmittedAtExport, PipelineStage::Exported );
	expectTrue( dExport != nullptr, "missing OmittedAtExport defect on bone_spine_upper" );
	expectTrue( dExport->provenanceChain[0].present && !dExport->provenanceChain[1].present,
				"OmittedAtExport provenance chain mismatch" );

	const ProvenanceDefect* dUnused =
		findDefect( "tex_albedo_srgb", ProvenanceDefectKind::ExportedButUnused, PipelineStage::Imported );
	expectTrue( dUnused != nullptr, "missing ExportedButUnused defect on tex_albedo_srgb" );
	expectTrue( dUnused->provenanceChain[0].present && dUnused->provenanceChain[1].present &&
					!dUnused->provenanceChain[2].present,
				"ExportedButUnused provenance chain mismatch" );

	const ProvenanceDefect* dUnboundLive =
		findDefect( "groom_strand_width", ProvenanceDefectKind::ImportedButUnbound, PipelineStage::BoundLive );
	expectTrue( dUnboundLive != nullptr, "missing ImportedButUnbound(BoundLive) on groom_strand_width" );

	const ProvenanceDefect* dUnboundRender =
		findDefect( "uv_primary_0", ProvenanceDefectKind::ImportedButUnbound, PipelineStage::FinalRendered );
	expectTrue( dUnboundRender != nullptr, "missing ImportedButUnbound(FinalRendered) on uv_primary_0" );

	const ProvenanceDefect* dOverrideBind =
		findDefect( "mat_garment_shell", ProvenanceDefectKind::OverriddenDownstream, PipelineStage::BoundLive );
	expectTrue( dOverrideBind != nullptr && dOverrideBind->observedHash64 == 0xDEAD0000BEEF1234ull,
				"missing OverriddenDownstream(BoundLive) on mat_garment_shell" );

	const ProvenanceDefect* dOverrideRender = findDefect(
		"feat_subsurface_lut", ProvenanceDefectKind::OverriddenDownstream, PipelineStage::FinalRendered );
	expectTrue( dOverrideRender != nullptr && !dOverrideRender->provenanceChain[4].nonDegenerateCheckPassed,
				"missing OverriddenDownstream(FinalRendered degenerate) on feat_subsurface_lut" );

	// 4. Authorized override exemption must pass with 0 defects.
	AssetProvenanceLedger authLedger( baseCfg );
	populateCleanCharacterAsset( authLedger, "rig_authorized_override" );
	const uint64_t kAuthorizedVariantHash = 0xCAFEBABE11223344ull;
	expectTrue( static_cast<bool>( authLedger.recordBoundLive( "rig_authorized_override", "mat_skin_surface",
															   AssetChannelKind::MaterialSlot,
															   "live_slot://skin_lod1_variant",
															   kAuthorizedVariantHash, 8u, true,
															   "authorized_lod1_material_swap" ) ),
				"authorized BoundLive override failed" );
	expectTrue( static_cast<bool>( authLedger.recordFinalRendered(
					"rig_authorized_override", "mat_skin_surface", AssetChannelKind::MaterialSlot,
					"draw_eval://skin_lod1_variant", kAuthorizedVariantHash, 8u, true,
					StageBounds3f{ -0.45f, 0.0f, -0.30f, 0.45f, 1.72f, 0.30f }, false ) ),
				"FinalRendered matching authorized BoundLive override failed" );
	auto authAuditRes = authLedger.auditAsset( "rig_authorized_override" );
	expectTrue( static_cast<bool>( authAuditRes ), "authorized override audit failed" );
	expectTrue( authAuditRes.value().passed && authAuditRes.value().defects.empty(),
				"authorized downstream override must pass with 0 defects" );
	expectTrue( authAuditRes.value().authorizedOverrideCount == 1u,
				"expected authorizedOverrideCount == 1" );

	// 5. Human report & strict RFC 8259 --format=json defect export verification.
	const std::string humanText = AssetProvenanceLedger::exportReport( defectAudit, ReportFormat::Human );
	expectTrue( humanText.find( "OmittedAtExport" ) != std::string::npos &&
					humanText.find( "ExportedButUnused" ) != std::string::npos &&
					humanText.find( "ImportedButUnbound" ) != std::string::npos &&
					humanText.find( "OverriddenDownstream" ) != std::string::npos &&
					humanText.find( " -> " ) != std::string::npos,
				"human diagnostic report missing defect details or provenance chains" );

	const std::string jsonText = AssetProvenanceLedger::exportReport( defectAudit, ReportFormat::Json );
	auto parsedJson = parseConfigJson( jsonText, "<provenance_audit_report.json>" );
	expectTrue( static_cast<bool>( parsedJson ) && parsedJson.value().isObject(),
				"exported provenance JSON must parse as strict RFC 8259 object: " +
					( parsedJson ? std::string{} : parsedJson.error().format() ) );
	const ConfigObject& rootObj = parsedJson.value().asObject();
	expectTrue( rootObj.find( "passed" ) != nullptr && !rootObj.find( "passed" )->asBool(),
				"JSON passed flag must be false" );
	expectTrue( rootObj.find( "defect_count" ) != nullptr && rootObj.find( "defect_count" )->asInt() == 6,
				"JSON defect_count must be 6" );
	expectTrue( rootObj.find( "defects" ) != nullptr && rootObj.find( "defects" )->isArray() &&
					rootObj.find( "defects" )->asArray().size() == 6u,
				"JSON defects array length must be 6" );
	const ConfigObject& firstDefObj = rootObj.find( "defects" )->asArray()[0].asObject();
	expectTrue( firstDefObj.find( "provenance_chain" ) != nullptr &&
					firstDefObj.find( "provenance_chain" )->asArray().size() == 5u,
				"each JSON defect must include all 5 provenance_chain stages" );

	std::cout << "  [PASS] Suite 1 (12-channel clean pass, all 4 failure classes, authorized override, "
				 "6/6 canary cases, strict JSON export verified)\n";
}

// ============================================================================
// Suite 2: TimeTravelReproCapsule (.orrarepro Disk Round-Trip, CRC32 & SHA-256
//          Integrity, 1-Bit Tamper & Truncation Rejection, Ring Wrap)
// ============================================================================

struct Suite2CapsuleBundle {
	TimeTravelReproCapsule reloadedCapsule{};
	std::filesystem::path capsulePath{};
	OrraReproCapsuleHeader writtenHeader{};
};

Suite2CapsuleBundle runSuite2CapsuleRoundTripAndIntegrity( const AssetProvenanceAndTimeTravelReproConfig& baseCfg,
														   const std::filesystem::path& tempRoot ) {
	std::cout << "[Suite 2] TimeTravelReproCapsule: 30-frame capture, .orrarepro disk round-trip, "
				 "CRC32+SHA-256 tamper & truncation rejection...\n";

	TimeTravelReproCapsule capsule( baseCfg );

	const uint64_t kSeed = 0x5EED1234ABCD5678ull;
	const uint64_t kFixedDtNs = 16666667ull; // 60 Hz fixed step

	ReproCapsuleMetadata meta{};
	meta.engineVersion = "0.9.0-engine";
	meta.commitSha = "9f8e7d6c5b4a3210fedcba9876543210abcdef01";
	meta.platformTag = "macOS-arm64-Metal3";
	meta.capsuleLabel = "physics_camera_30f_gpu_nan_capture";
	meta.configSnapshotJson = R"({"schema_version":1,"fixed_dt_hz":60,"gpu_nan_trap":true})";
	meta.activePresetStackIds = {
		"perf/m_series_60fps",
		"lookdev/neutral_studio",
		"diag/deterministic_capture",
	};
	meta.rngSeed = kSeed;
	meta.fixedDtNs = kFixedDtNs;
	meta.userFlags = 0x00010000u;
	expectTrue( static_cast<bool>( capsule.setMetadata( meta ) ), "setMetadata failed" );

	// Timestamped deterministic input stream across frames 0..29.
	std::vector<ReproInputEvent> allInputs;
	auto pushInput = [&]( uint64_t frameIdx, ReproInputKind kind, uint32_t controlCode, float vx, float vy ) {
		ReproInputEvent ev{};
		ev.frameIndex = frameIdx;
		ev.timestampNs = frameIdx * kFixedDtNs + 500000ull;
		ev.deviceId = 1u;
		ev.controlCode = controlCode;
		ev.inputKind = static_cast<uint8_t>( kind );
		ev.modifiers = 0u;
		ev.flags = 0u;
		ev.valueX = vx;
		ev.valueY = vy;
		ev.payloadBits = static_cast<uint32_t>( frameIdx * 17u );
		allInputs.push_back( ev );
		expectTrue( static_cast<bool>( capsule.recordInputEvent( ev ) ), "recordInputEvent failed" );
	};

	pushInput( 3ull, ReproInputKind::AxisMove, 10u, 0.85f, 0.25f );
	pushInput( 7ull, ReproInputKind::PointerDelta, 20u, 14.0f, -3.5f );
	pushInput( 12ull, ReproInputKind::ButtonDown, 101u, 1.0f, 0.0f );
	pushInput( 17ull, ReproInputKind::AxisMove, 10u, -0.60f, 0.90f );
	pushInput( 24ull, ReproInputKind::PointerDelta, 20u, -9.0f, 2.0f );

	// Generate 30 deterministic frames using the same physics+camera stepper used in Suite 3.
	SimPhysicsCameraState initState{};
	initState.posX = 1.25;
	initState.posY = 1.65;
	initState.posZ = -0.5;
	initState.velX = 0.4;
	initState.velY = 0.0;
	initState.velZ = 0.2;
	initState.camYawRad = 0.15f;
	initState.camPitchRad = -0.05f;
	initState.camFovDeg = 50.0f;
	initState.stepCounter = 0u;
	initState.rngState = kSeed;

	std::vector<uint8_t> curBytes = serializeSimState( initState );
	for ( uint64_t f = 0ull; f < 30ull; ++f ) {
		if ( f > 0ull ) {
			std::vector<ReproInputEvent> frameInputs;
			for ( const ReproInputEvent& ev : allInputs ) {
				if ( ev.frameIndex == f ) {
					frameInputs.push_back( ev );
				}
			}
			ScrubStepContext ctx{};
			ctx.fromFrameIndex = f - 1ull;
			ctx.targetFrameIndex = f;
			ctx.simTimeNs = f * kFixedDtNs;
			ctx.fixedDtNs = kFixedDtNs;
			ctx.rngSeed = kSeed;
			ctx.inputsForTargetFrame = frameInputs;
			std::vector<uint8_t> nextBytes;
			expectTrue( deterministicPhysicsCameraStep( ctx, curBytes, nextBytes ),
						"deterministic step failed during capture" );
			curBytes.swap( nextBytes );
		}

		const uint64_t vram = 256ull * 1024ull * 1024ull + f * 65536ull;
		const float frameMs = 8.4f + static_cast<float>( f % 5u ) * 0.25f;
		expectTrue(
			static_cast<bool>( capsule.recordFrameSnapshot( f, f * kFixedDtNs, curBytes, vram, frameMs, true ) ),
			"recordFrameSnapshot failed at frame " + std::to_string( f ) );
	}

	// FlightRecorder breadcrumbs.
	expectTrue( static_cast<bool>( capsule.recordBreadcrumb( 1ull, 0ull, 0ull, 1001u, 0u, "sim",
															 "capture_started" ) ),
				"recordBreadcrumb 1 failed" );
	expectTrue( static_cast<bool>( capsule.recordBreadcrumb( 2ull, 12ull * kFixedDtNs, 12ull, 1001u, 0u,
															 "input", "jump_impulse" ) ),
				"recordBreadcrumb 2 failed" );
	expectTrue( static_cast<bool>( capsule.recordBreadcrumb( 3ull, 17ull * kFixedDtNs, 17ull, 1002u, 2u, "gpu",
															 "nan_trap_triggered" ) ),
				"recordBreadcrumb 3 failed" );

	// GPU diagnostic NaN trap event at frame 17.
	ReproGpuDiagEvent nanTrap{};
	nanTrap.frameIndex = 17ull;
	nanTrap.timestampNs = 17ull * kFixedDtNs + 3200000ull;
	nanTrap.trapKind = GpuDiagTrapKind::NanOrInfDetected;
	nanTrap.dispatchX = 128u;
	nanTrap.dispatchY = 72u;
	nanTrap.dispatchZ = 1u;
	nanTrap.errorCode = 0xE0010011u;
	nanTrap.passName = "DeferredLightingPass";
	nanTrap.shaderFunction = "lightingEvalKernel";
	nanTrap.detailMessage = "NaN radiance detected at tile (42, 19) sample 0";
	expectTrue( static_cast<bool>( capsule.recordGpuDiagEvent( nanTrap ) ), "recordGpuDiagEvent failed" );

	// Perfetto span summaries.
	expectTrue( static_cast<bool>( capsule.recordPerfettoSpanSummary(
					ReproPerfettoSpanSummary{ "PhysicsStep", "cpu", 30u, 0.85, 1.12, 1.41, 1.65, 33.6 } ) ),
				"recordPerfettoSpanSummary 1 failed" );
	expectTrue( static_cast<bool>( capsule.recordPerfettoSpanSummary(
					ReproPerfettoSpanSummary{ "VisibilityCull", "gpu", 30u, 0.42, 0.58, 0.71, 0.84, 17.4 } ) ),
				"recordPerfettoSpanSummary 2 failed" );
	expectTrue( static_cast<bool>( capsule.recordPerfettoSpanSummary(
					ReproPerfettoSpanSummary{ "DeferredLightingPass", "gpu", 30u, 1.95, 2.34, 2.81, 3.12,
											  70.2 } ) ),
				"recordPerfettoSpanSummary 3 failed" );

	// Write capsule to temp .orrarepro file and reload.
	const std::filesystem::path capsulePath = tempRoot / "session_capture_30f.orrarepro";
	OrraReproCapsuleHeader writtenHdr{};
	auto writeRes = capsule.writeToFile( capsulePath, &writtenHdr );
	expectTrue( static_cast<bool>( writeRes ),
				"writeToFile failed: " + ( writeRes ? std::string{} : writeRes.error().format() ) );
	expectTrue( std::filesystem::is_regular_file( capsulePath ), ".orrarepro file missing after write" );
	expectTrue( writtenHdr.magic == kReproCapsuleMagic, "header magic must equal ORRP" );
	expectTrue( writtenHdr.version == 1u, "header version must equal 1" );
	expectTrue( writtenHdr.rngSeed == kSeed, "header rngSeed mismatch" );
	expectTrue( writtenHdr.fixedDtNs == kFixedDtNs, "header fixedDtNs mismatch" );
	expectTrue( writtenHdr.frameCount == 30u, "header frameCount must be 30" );
	expectTrue( writtenHdr.inputEventCount == 5u, "header inputEventCount must be 5" );
	expectTrue( writtenHdr.breadcrumbCount == 3u, "header breadcrumbCount must be 3" );
	expectTrue( writtenHdr.gpuDiagEventCount == 1u, "header gpuDiagEventCount must be 1" );
	expectTrue( writtenHdr.perfettoSpanCount == 3u, "header perfettoSpanCount must be 3" );
	expectTrue( ( writtenHdr.flags & kReproFlagHasConfigSnapshot ) != 0u &&
					( writtenHdr.flags & kReproFlagHasPresets ) != 0u &&
					( writtenHdr.flags & kReproFlagHasGpuTrap ) != 0u &&
					( writtenHdr.flags & kReproFlagHasPerfettoSummary ) != 0u,
				"expected capability flag bits in header" );

	auto readRes = TimeTravelReproCapsule::readFromFile( capsulePath, baseCfg );
	expectTrue( static_cast<bool>( readRes ),
				"readFromFile failed: " + ( readRes ? std::string{} : readRes.error().format() ) );
	const TimeTravelReproCapsule& reloaded = readRes.value();

	// Exact round-trip field-for-field checks.
	expectTrue( reloaded.lastHeader() == writtenHdr, "reloaded header mismatch" );
	expectTrue( reloaded.metadata() == capsule.metadata(), "reloaded metadata mismatch" );
	expectTrue( reloaded.frames().size() == 30u, "reloaded frames size mismatch" );
	for ( size_t i = 0u; i < 30u; ++i ) {
		expectTrue( reloaded.frames()[i] == capsule.frames()[i],
					"reloaded frame mismatch at index " + std::to_string( i ) );
	}
	expectTrue( reloaded.inputEvents().size() == 5u, "reloaded inputEvents size mismatch" );
	for ( size_t i = 0u; i < 5u; ++i ) {
		expectTrue( reloaded.inputEvents()[i] == capsule.inputEvents()[i], "reloaded input event mismatch" );
	}
	expectTrue( reloaded.breadcrumbs().size() == 3u && reloaded.breadcrumbs()[2].message == "nan_trap_triggered",
				"reloaded breadcrumbs mismatch" );
	expectTrue( reloaded.gpuDiagEvents().size() == 1u && reloaded.gpuDiagEvents()[0] == nanTrap,
				"reloaded GPU NaN trap event mismatch" );
	expectTrue( reloaded.perfettoSpans().size() == 3u &&
					reloaded.perfettoSpans()[2].spanName == "DeferredLightingPass",
				"reloaded Perfetto span summaries mismatch" );

	// Verify exact serialized bytes, header CRC32, and independent FIPS 180-4 SHA-256.
	auto origBytesRes = capsule.serializeToBytes();
	auto reserBytesRes = reloaded.serializeToBytes();
	expectTrue( static_cast<bool>( origBytesRes ) && static_cast<bool>( reserBytesRes ),
				"serializeToBytes failed" );
	const std::vector<uint8_t>& blob = origBytesRes.value();
	expectTrue( blob == reserBytesRes.value(), "re-serialized bytes must be bit-for-bit identical" );
	expectTrue( blob.size() == kReproCapsuleHeaderBytes + static_cast<size_t>( writtenHdr.payloadBytes ),
				"serialized blob length mismatch" );
	expectTrue( blob[0] == 'O' && blob[1] == 'R' && blob[2] == 'R' && blob[3] == 'P',
				"raw on-disk magic bytes must spell ORRP" );
	expectTrue( engine::persistence::diagnostics::detail::computeHeaderCrc32( writtenHdr ) == writtenHdr.headerCrc32,
				"independent header CRC32 verification failed" );
	const Sha256Digest indepSha = frontier::Sha256::hash(
		std::span<const uint8_t>( blob.data() + kReproCapsuleHeaderBytes,
								  static_cast<size_t>( writtenHdr.payloadBytes ) ) );
	expectTrue( indepSha == writtenHdr.payloadSha256, "independent payload SHA-256 verification failed" );

	// Deliberate 1-bit tamper & truncation negative controls.
	{
		std::vector<uint8_t> tamperedMagic = blob;
		tamperedMagic[0] ^= 0x01u;
		auto r = TimeTravelReproCapsule::deserializeFromBytes( tamperedMagic, baseCfg );
		expectTrue( !r && r.error().status == DiagnosticsStatus::InvalidMagic,
					"1-bit magic tamper must fail with InvalidMagic" );
	}
	{
		std::vector<uint8_t> tamperedVersion = blob;
		tamperedVersion[4] ^= 0x02u;
		auto r = TimeTravelReproCapsule::deserializeFromBytes( tamperedVersion, baseCfg );
		expectTrue( !r && r.error().status == DiagnosticsStatus::UnsupportedVersion,
					"1-bit version tamper must fail with UnsupportedVersion" );
	}
	{
		std::vector<uint8_t> tamperedHeaderSeed = blob;
		tamperedHeaderSeed[offsetof( OrraReproCapsuleHeader, rngSeed ) + 3u] ^= 0x10u;
		auto r = TimeTravelReproCapsule::deserializeFromBytes( tamperedHeaderSeed, baseCfg );
		expectTrue( !r && r.error().status == DiagnosticsStatus::HeaderCrcMismatch,
					"1-bit header rngSeed tamper must fail with HeaderCrcMismatch" );
	}
	{
		std::vector<uint8_t> tamperedHeaderCrc = blob;
		tamperedHeaderCrc[offsetof( OrraReproCapsuleHeader, headerCrc32 )] ^= 0x01u;
		auto r = TimeTravelReproCapsule::deserializeFromBytes( tamperedHeaderCrc, baseCfg );
		expectTrue( !r && r.error().status == DiagnosticsStatus::HeaderCrcMismatch,
					"1-bit headerCrc32 tamper must fail with HeaderCrcMismatch" );
	}
	{
		std::vector<uint8_t> tamperedHeaderSha = blob;
		tamperedHeaderSha[offsetof( OrraReproCapsuleHeader, payloadSha256 ) + 15u] ^= 0x80u;
		auto r = TimeTravelReproCapsule::deserializeFromBytes( tamperedHeaderSha, baseCfg );
		expectTrue( !r && r.error().status == DiagnosticsStatus::HeaderCrcMismatch,
					"1-bit header payloadSha256 tamper must fail with HeaderCrcMismatch" );
	}
	{
		std::vector<uint8_t> tamperedPayload = blob;
		tamperedPayload[kReproCapsuleHeaderBytes + ( writtenHdr.payloadBytes / 2u )] ^= 0x04u;
		auto r = TimeTravelReproCapsule::deserializeFromBytes( tamperedPayload, baseCfg );
		expectTrue( !r && r.error().status == DiagnosticsStatus::PayloadSha256Mismatch,
					"1-bit payload tamper must fail with PayloadSha256Mismatch" );
	}
	{
		std::vector<uint8_t> truncatedTail( blob.begin(), blob.end() - 1 );
		auto r = TimeTravelReproCapsule::deserializeFromBytes( truncatedTail, baseCfg );
		expectTrue( !r && r.error().status == DiagnosticsStatus::Truncated,
					"1-byte payload truncation must fail with Truncated" );
	}
	{
		std::vector<uint8_t> truncatedHeader( blob.begin(), blob.begin() + 48 );
		auto r = TimeTravelReproCapsule::deserializeFromBytes( truncatedHeader, baseCfg );
		expectTrue( !r && r.error().status == DiagnosticsStatus::Truncated,
					"mid-header truncation must fail with Truncated" );
	}
	{
		std::vector<uint8_t> trailingByte = blob;
		trailingByte.push_back( 0xAAu );
		auto r = TimeTravelReproCapsule::deserializeFromBytes( trailingByte, baseCfg );
		expectTrue( !r && r.error().status == DiagnosticsStatus::TrailingBytes,
					"trailing byte must fail with TrailingBytes" );
	}

	// Ring-buffer eviction & wrap flag check.
	{
		AssetProvenanceAndTimeTravelReproConfig ringCfg = baseCfg;
		ringCfg.maxReproRingFrames = 8u;
		TimeTravelReproCapsule ringCap( ringCfg );
		expectTrue( static_cast<bool>( ringCap.setMetadata( meta ) ), "ringCap setMetadata failed" );
		for ( uint64_t i = 0ull; i < 15ull; ++i ) {
			const std::array<uint8_t, 4> st{ static_cast<uint8_t>( i ), 1u, 2u, 3u };
			expectTrue( static_cast<bool>(
							ringCap.recordFrameSnapshot( i, i * kFixedDtNs, st, 1024ull, 8.0f, true ) ),
						"ringCap recordFrameSnapshot failed" );
		}
		expectTrue( ringCap.frames().size() == 8u, "ring cap must hold exactly 8 frames" );
		expectTrue( ringCap.droppedFrames() == 7ull, "ring cap must record 7 dropped frames" );
		expectTrue( ringCap.frames().front().frameIndex == 7ull && ringCap.frames().back().frameIndex == 14ull,
					"ring cap must retain latest frames 7..14" );
		OrraReproCapsuleHeader ringHdr{};
		auto ringBytes = ringCap.serializeToBytes( &ringHdr );
		expectTrue( static_cast<bool>( ringBytes ) && ( ringHdr.flags & kReproFlagRingWrapped ) != 0u,
					"ring-wrapped capsule must set kReproFlagRingWrapped flag" );
	}

	std::cout << "  [PASS] Suite 2 (30-frame .orrarepro round-trip, bit-exact re-serialization, CRC32 & "
				 "SHA-256 tamper/truncation rejections, ring-wrap verified)\n";

	Suite2CapsuleBundle result{};
	result.reloadedCapsule = std::move( readRes ).value();
	result.capsulePath = capsulePath;
	result.writtenHeader = writtenHdr;
	return result;
}

// ============================================================================
// Suite 3: TimeTravelScrubber (Forward/Backward Scrubbing 0->29->12->0->20,
//          Sparse Keyframe Replay, Bit-Exact Replay Verification, Planted
//          Frame-17 Nondeterminism Bug & exportBisectSpecJson())
// ============================================================================

void runSuite3ScrubberAndBisectBridge( const AssetProvenanceAndTimeTravelReproConfig& baseCfg,
									   const Suite2CapsuleBundle& bundle ) {
	std::cout << "[Suite 3] TimeTravelScrubber: scrubbing 0->29->12->0->20, bit-exact replay, "
				 "planted frame-17 divergence & OrraDagBisectEngine JSON export...\n";

	const TimeTravelReproCapsule& capsule = bundle.reloadedCapsule;
	TimeTravelScrubber scrubber;
	expectTrue( static_cast<bool>( scrubber.attach( capsule ) ), "scrubber.attach failed" );
	expectTrue( scrubber.firstFrameIndex() == 0ull && scrubber.lastFrameIndex() == 29ull,
				"scrubber frame range must be 0..29" );

	// 1. Forward & backward scrubbing sequence: frame 0 -> 29 -> 12 -> 0 -> 20
	const std::array<uint64_t, 5> scrubSequence = { 0ull, 29ull, 12ull, 0ull, 20ull };
	for ( const uint64_t target : scrubSequence ) {
		auto seekRes = scrubber.seekFrame( target );
		expectTrue( static_cast<bool>( seekRes ), "seekFrame failed for frame " + std::to_string( target ) );
		const ReproFrameSnapshot& expectedSnap = capsule.frames()[static_cast<size_t>( target )];
		expectTrue( scrubber.currentFrameIndex() == target, "currentFrameIndex mismatch" );
		expectTrue( scrubber.currentSimTimeNs() == expectedSnap.simTimeNs, "currentSimTimeNs mismatch" );
		expectTrue( scrubber.currentStateHash64() == expectedSnap.stateHash64, "currentStateHash64 mismatch" );
		expectTrue( scrubber.currentStateBytes().size() == expectedSnap.rawStateBytes.size() &&
						std::equal( scrubber.currentStateBytes().begin(), scrubber.currentStateBytes().end(),
									expectedSnap.rawStateBytes.begin() ),
					"currentStateBytes mismatch at frame " + std::to_string( target ) );
	}

	// Verify stepForward with deterministic step callback (20 -> 21) and stepBackward (21 -> 20).
	expectTrue( static_cast<bool>( scrubber.stepForward( deterministicPhysicsCameraStep ) ),
				"stepForward 20->21 failed" );
	expectTrue( scrubber.currentFrameIndex() == 21ull, "stepForward should land on frame 21" );
	expectTrue( scrubber.lastReplayStepsExecuted() == 1u, "stepForward must execute 1 deterministic step" );
	expectTrue( scrubber.currentStateHash64() == capsule.frames()[21].stateHash64,
				"stepForward frame 21 hash must match captured frame 21" );

	expectTrue( static_cast<bool>( scrubber.stepBackward() ), "stepBackward 21->20 failed" );
	expectTrue( scrubber.currentFrameIndex() == 20ull &&
					scrubber.currentStateHash64() == capsule.frames()[20].stateHash64,
				"stepBackward should restore frame 20 exactly" );

	// Verify out-of-range seek fails loudly.
	auto oobRes = scrubber.seekFrame( 30ull );
	expectTrue( !oobRes && oobRes.error().status == DiagnosticsStatus::FrameOutOfRange,
				"seekFrame(30) must fail with FrameOutOfRange" );

	// Verify full replay seek from origin keyframe 0 -> frame 15.
	expectTrue( static_cast<bool>( scrubber.seekFrameViaReplay( 15ull, deterministicPhysicsCameraStep, true ) ),
				"seekFrameViaReplay(15) failed" );
	expectTrue( scrubber.currentFrameIndex() == 15ull && scrubber.lastReplayStepsExecuted() == 15u &&
					scrubber.currentStateHash64() == capsule.frames()[15].stateHash64,
				"seekFrameViaReplay(15) must match frame 15 hash in 15 replay steps" );

	// 2. Sparse-keyframe scrubbing test (keyframes at 0, 10, 20; hash-only frames in between).
	{
		TimeTravelReproCapsule sparseCap( baseCfg );
		expectTrue( static_cast<bool>( sparseCap.setMetadata( capsule.metadata() ) ),
					"sparseCap setMetadata failed" );
		for ( const ReproInputEvent& ev : capsule.inputEvents() ) {
			expectTrue( static_cast<bool>( sparseCap.recordInputEvent( ev ) ),
						"sparseCap recordInputEvent failed" );
		}
		for ( const ReproFrameSnapshot& f : capsule.frames() ) {
			const bool isKf = ( f.frameIndex % 10ull ) == 0ull;
			expectTrue( static_cast<bool>( sparseCap.recordFrameSnapshot(
							f.frameIndex, f.simTimeNs, f.rawStateBytes, f.vramBytes, f.frameTimeMs, isKf ) ),
						"sparseCap recordFrameSnapshot failed" );
		}
		TimeTravelScrubber sparseScrubber( sparseCap );
		expectTrue( static_cast<bool>( sparseScrubber.seekFrame( 12ull, deterministicPhysicsCameraStep ) ),
					"sparse seekFrame(12) failed" );
		expectTrue( sparseScrubber.currentFrameIndex() == 12ull &&
						sparseScrubber.lastReplayStepsExecuted() == 2u &&
						sparseScrubber.currentStateHash64() == capsule.frames()[12].stateHash64,
					"sparse seekFrame(12) must replay 2 steps from keyframe 10 to exact frame 12 state" );

		expectTrue( static_cast<bool>( sparseScrubber.seekFrame( 27ull, deterministicPhysicsCameraStep ) ),
					"sparse seekFrame(27) failed" );
		expectTrue( sparseScrubber.currentFrameIndex() == 27ull &&
						sparseScrubber.lastReplayStepsExecuted() == 7u &&
						sparseScrubber.currentStateHash64() == capsule.frames()[27].stateHash64,
					"sparse seekFrame(27) must replay 7 steps from keyframe 20 to exact frame 27 state" );

		expectTrue( static_cast<bool>( sparseScrubber.seekFrame( 5ull, deterministicPhysicsCameraStep ) ),
					"sparse backward seekFrame(5) failed" );
		expectTrue( sparseScrubber.currentFrameIndex() == 5ull &&
						sparseScrubber.lastReplayStepsExecuted() == 5u &&
						sparseScrubber.currentStateHash64() == capsule.frames()[5].stateHash64,
					"sparse backward seekFrame(5) must replay 5 steps from keyframe 0 to exact frame 5 state" );
	}

	// 3. Bit-exact replay verification passing on clean deterministic stepper.
	auto cleanReplayRes = scrubber.verifyBitExactReplay( deterministicPhysicsCameraStep );
	expectTrue( static_cast<bool>( cleanReplayRes ), "verifyBitExactReplay (clean) returned error" );
	const ReplayVerificationReport& cleanRep = cleanReplayRes.value();
	expectTrue( cleanRep.bitExact, "deterministic stepper must pass verifyBitExactReplay" );
	expectTrue( !cleanRep.diverged, "deterministic stepper must report diverged == false" );
	expectTrue( !cleanRep.firstDivergentFrame.has_value(),
				"deterministic stepper must have empty firstDivergentFrame" );
	expectTrue( cleanRep.framesVerified == 30u && cleanRep.totalFramesChecked == 30u,
				"deterministic stepper must verify all 30 frames" );

	// 4. Planted nondeterminism bug at frame 17 -> MUST catch at EXACT firstDivergentFrame == 17!
	auto plantedBugStepFn = []( const ScrubStepContext& ctx, std::span<const uint8_t> prevBytes,
								std::vector<uint8_t>& outNextBytes ) -> bool {
		if ( !deterministicPhysicsCameraStep( ctx, prevBytes, outNextBytes ) ) {
			return false;
		}
		if ( ctx.targetFrameIndex == 17ull ) {
			SimPhysicsCameraState st{};
			if ( !deserializeSimState( outNextBytes, st ) ) {
				return false;
			}
			// Planted nondeterministic drift injected strictly on frame 17.
			st.velX += 0.001;
			outNextBytes = serializeSimState( st );
		}
		return true;
	};

	auto bugReplayRes = scrubber.verifyBitExactReplay( plantedBugStepFn );
	expectTrue( static_cast<bool>( bugReplayRes ), "verifyBitExactReplay (planted bug) returned error" );
	const ReplayVerificationReport& bugRep = bugReplayRes.value();
	expectTrue( !bugRep.bitExact, "planted bug replay must report bitExact == false" );
	expectTrue( bugRep.diverged, "planted bug replay must report diverged == true" );
	expectTrue( bugRep.firstDivergentFrame.has_value() && *bugRep.firstDivergentFrame == 17ull,
				"planted frame-17 nondeterminism bug must be pinpointed at EXACT firstDivergentFrame == 17" );
	expectTrue( bugRep.framesVerified == 17u && bugRep.totalFramesChecked == 18u,
				"expected frames 0..16 verified before frame 17 divergence" );
	expectTrue( bugRep.expectedHash64 != bugRep.observedHash64,
				"divergent frame must report distinct expected vs observed hashes" );

	// 5. exportBisectSpecJson() verification (compatible with OrraDagBisectEngine).
	const std::string bisectJson =
		scrubber.exportBisectSpecJson( bugRep, bundle.capsulePath.string(), "determinism_state_hash" );
	auto parsedBisect = parseConfigJson( bisectJson, "<repro_bisect_spec.json>" );
	expectTrue( static_cast<bool>( parsedBisect ) && parsedBisect.value().isObject(),
				"exported bisect spec JSON must parse as strict RFC 8259 object: " +
					( parsedBisect ? std::string{} : parsedBisect.error().format() ) );
	const ConfigObject& bObj = parsedBisect.value().asObject();

	expectTrue( bObj.find( "schema_version" ) != nullptr && bObj.find( "schema_version" )->asInt() == 1,
				"bisect spec schema_version must be 1" );
	expectTrue( bObj.find( "bisect_engine" ) != nullptr &&
					bObj.find( "bisect_engine" )->asString() == "OrraDagBisectEngine",
				"bisect_engine must be OrraDagBisectEngine" );
	expectTrue( bObj.find( "target_metric" ) != nullptr &&
					bObj.find( "target_metric" )->asString() == "determinism_state_hash",
				"target_metric mismatch in bisect spec" );
	expectTrue( bObj.find( "failing_frame_index" ) != nullptr &&
					bObj.find( "failing_frame_index" )->asInt() == 17,
				"failing_frame_index must be 17 in bisect spec" );
	expectTrue( bObj.find( "capsule_path" ) != nullptr &&
					bObj.find( "capsule_path" )->asString() == bundle.capsulePath.string(),
				"capsule_path mismatch in bisect spec" );
	expectTrue( bObj.find( "rng_seed" ) != nullptr &&
					static_cast<uint64_t>( bObj.find( "rng_seed" )->asInt() ) == capsule.metadata().rngSeed,
				"rng_seed mismatch in bisect spec" );
	expectTrue( bObj.find( "rng_seed_hex" ) != nullptr &&
					bObj.find( "rng_seed_hex" )->asString() == engine::persistence::diagnostics::detail::hexU64( capsule.metadata().rngSeed ),
				"rng_seed_hex mismatch in bisect spec" );
	expectTrue( bObj.find( "fixed_dt_ns" ) != nullptr &&
					static_cast<uint64_t>( bObj.find( "fixed_dt_ns" )->asInt() ) ==
						capsule.metadata().fixedDtNs,
				"fixed_dt_ns mismatch in bisect spec" );
	expectTrue( bObj.find( "gpu_trap_count" ) != nullptr && bObj.find( "gpu_trap_count" )->asInt() == 1,
				"gpu_trap_count must be 1 in bisect spec" );
	expectTrue( bObj.find( "expected_state_hash_hex" ) != nullptr &&
					bObj.find( "observed_state_hash_hex" ) != nullptr &&
					bObj.find( "expected_state_hash_hex" )->asString() !=
						bObj.find( "observed_state_hash_hex" )->asString(),
				"expected vs observed state hashes must differ in bisect spec" );

	// Verify preset_stack array preserved in exact order.
	expectTrue( bObj.find( "preset_stack" ) != nullptr && bObj.find( "preset_stack" )->isArray(),
				"preset_stack array missing in bisect spec" );
	const ConfigArray& presetsArr = bObj.find( "preset_stack" )->asArray();
	expectTrue( presetsArr.size() == 3u && presetsArr[0].asString() == "perf/m_series_60fps" &&
					presetsArr[1].asString() == "lookdev/neutral_studio" &&
					presetsArr[2].asString() == "diag/deterministic_capture",
				"preset_stack entries mismatch in bisect spec" );

	// Verify OrraDagBisectEngine::BisectMetricGate fields present and finite.
	expectTrue( bObj.find( "metric_gate" ) != nullptr && bObj.find( "metric_gate" )->isObject(),
				"metric_gate object missing in bisect spec" );
	const ConfigObject& gateObj = bObj.find( "metric_gate" )->asObject();
	expectTrue( gateObj.find( "max_latency_regression_pct" ) != nullptr &&
					gateObj.find( "welch_alpha" ) != nullptr &&
					gateObj.find( "max_vram_regression_bytes" ) != nullptr &&
					gateObj.find( "max_flip_regression" ) != nullptr &&
					gateObj.find( "require_zero_canary_failures" ) != nullptr &&
					gateObj.find( "min_samples_per_revision" ) != nullptr,
				"metric_gate missing required OrraDagBisectEngine fields" );

	std::cout << "  [PASS] Suite 3 (forward/backward scrub 0->29->12->0->20, sparse keyframe replay, "
				 "clean 30f bit-exact replay, exact frame-17 bug catch & OrraDagBisectEngine JSON verified)\n";
}

int runAllSuites() {
	const std::filesystem::path orraRoot = findOrraMetalRoot();
	TempDirGuard tempDir( "dx_lane4" );

	const AssetProvenanceAndTimeTravelReproConfig baseCfg = runSuite0ConfigAndAbi( orraRoot );
	runSuite1AssetProvenanceLedger( baseCfg );
	const Suite2CapsuleBundle bundle = runSuite2CapsuleRoundTripAndIntegrity( baseCfg, tempDir.root );
	runSuite3ScrubberAndBisectBridge( baseCfg, bundle );

	std::cout << "ALL SUITES PASSED: AssetProvenanceAndTimeTravelReproTest\n";
	return 0;
}

} // namespace

int main() {
	try {
#ifdef __OBJC__
		@autoreleasepool {
			return runAllSuites();
		}
#else
		return runAllSuites();
#endif
	} catch ( const std::exception& ex ) {
		std::cerr << ex.what() << "\n";
		return 1;
	}
}
