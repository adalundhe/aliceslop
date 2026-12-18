// Pure C++20 verification suite for Engine-owned Performing Stage Core (StageDirector):
//   1. Mirrored strict config load ("Stage/StageDirector") + negative controls + runtime override wiring
//   2. Complete canonical stage catalog (all 60 Studio/Stage kinds) load, bit-exact determinism & unload
//   3. Launch option (--stage <kind>) parsing & fail-loudly UnsupportedKind rejection with suggestions
//   4. Remote JSON-RPC surface (stage.list, stage.load, stage.tick, stage.status, stage.unload, stage.audit_safety)
//   5. WCAG 2.3.1 / ITU-R BT.1702 photosensitive safety governor (> 3.0 Hz flash & strobe enforcement)

#include "Engine/Core/Config.hpp"
#include "Engine/Remote/Json.hpp"
#include "Engine/Stage/StageDirector.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace {

int gFailures = 0;

void checkImpl( bool cond, const char* expr, int line ) {
	if ( !cond ) {
		std::fprintf( stderr, "StageDirectorNativeTest: CHECK FAILED at line %d: %s\n", line, expr );
		++gFailures;
	}
}

#define CHECK( expr ) checkImpl( static_cast<bool>( expr ), #expr, __LINE__ )

using namespace engine::stage;
using engine::core::ConfigErrorCode;
using engine::core::ConfigRegistry;
using engine::remote::Json;

bool approxEq( double a, double b, double eps = 1.0e-6 ) noexcept {
	return std::isfinite( a ) && std::isfinite( b ) && std::abs( a - b ) <= eps;
}

void testMirroredConfigLoadAndNegativeControls() {
	ConfigRegistry registry;
	auto loaded = loadStageDirectorConfig( registry );
	CHECK( static_cast<bool>( loaded ) );
	if ( loaded ) {
		const StageDirectorConfig& cfg = *loaded.value();
		CHECK( approxEq( cfg.defaultTickHz, 60.0 ) );
		CHECK( cfg.maxActiveStages == 8u );
		CHECK( cfg.enforceWcagPhotosensitiveGovernor );
		CHECK( approxEq( cfg.maxFlashesPerSecond, 3.0 ) );
		CHECK( approxEq( cfg.maxLuminanceDeltaPerFlash, 0.1 ) );
		CHECK( cfg.strictRejectUnknownKind );
		CHECK( cfg.deterministicDefaultSeed == 1337ull );
	}

	auto directorRes = StageDirector::fromConfigRegistry( registry );
	CHECK( static_cast<bool>( directorRes ) );

	// Negative control 1: schema_version mismatch.
	{
		const std::string badSchema = R"({
			"schema_version": 2,
			"default_tick_hz": 60,
			"max_active_stages": 8,
			"enforce_wcag_photosensitive_governor": true,
			"max_flashes_per_second": 3.0,
			"max_luminance_delta_per_flash": 0.1,
			"strict_reject_unknown_kind": true,
			"deterministic_default_seed": 1337
		})";
		auto res = registry.loadFromMemory<StageDirectorConfig>( "bad_schema", badSchema );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::SchemaVersionMismatch );
		}
	}

	// Negative control 2: unknown/misspelled key rejected by finishStrict().
	{
		const std::string unknownKey = R"({
			"schema_version": 1,
			"default_tick_hz": 60,
			"max_active_stages": 8,
			"enforce_wcag_photosensitive_governor": true,
			"max_flashes_per_second": 3.0,
			"max_luminance_delta_per_flash": 0.1,
			"strict_reject_unknown_kind": true,
			"deterministic_default_seed": 1337,
			"unexpected_extra_key": 42
		})";
		auto res = registry.loadFromMemory<StageDirectorConfig>( "unknown_key", unknownKey );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::UnknownKey );
		}
	}

	// Negative control 3: missing required key.
	{
		const std::string missingKey = R"({
			"schema_version": 1,
			"default_tick_hz": 60,
			"max_active_stages": 8,
			"enforce_wcag_photosensitive_governor": true,
			"max_flashes_per_second": 3.0,
			"max_luminance_delta_per_flash": 0.1,
			"strict_reject_unknown_kind": true
		})";
		auto res = registry.loadFromMemory<StageDirectorConfig>( "missing_key", missingKey );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::MissingRequiredKey );
		}
	}

	// Negative control 4: type mismatch.
	{
		const std::string wrongType = R"({
			"schema_version": 1,
			"default_tick_hz": "sixty",
			"max_active_stages": 8,
			"enforce_wcag_photosensitive_governor": true,
			"max_flashes_per_second": 3.0,
			"max_luminance_delta_per_flash": 0.1,
			"strict_reject_unknown_kind": true,
			"deterministic_default_seed": 1337
		})";
		auto res = registry.loadFromMemory<StageDirectorConfig>( "wrong_type", wrongType );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::TypeMismatch );
		}
	}

	// Negative control 5: range violations.
	{
		const std::string badRange = R"({
			"schema_version": 1,
			"default_tick_hz": 60,
			"max_active_stages": 0,
			"enforce_wcag_photosensitive_governor": true,
			"max_flashes_per_second": 3.0,
			"max_luminance_delta_per_flash": 0.1,
			"strict_reject_unknown_kind": true,
			"deterministic_default_seed": 1337
		})";
		auto res = registry.loadFromMemory<StageDirectorConfig>( "bad_range_slots", badRange );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::RangeViolation );
		}
	}
	{
		const std::string badFlashRate = R"({
			"schema_version": 1,
			"default_tick_hz": 60,
			"max_active_stages": 8,
			"enforce_wcag_photosensitive_governor": true,
			"max_flashes_per_second": 25.0,
			"max_luminance_delta_per_flash": 0.1,
			"strict_reject_unknown_kind": true,
			"deterministic_default_seed": 1337
		})";
		auto res = registry.loadFromMemory<StageDirectorConfig>( "bad_range_flash", badFlashRate );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::RangeViolation );
		}
	}

	// Negative control 6: strict RFC 8259 JSON rejection (duplicate key & NaN).
	{
		const std::string dupKey = R"({
			"schema_version": 1,
			"default_tick_hz": 60,
			"default_tick_hz": 30,
			"max_active_stages": 8,
			"enforce_wcag_photosensitive_governor": true,
			"max_flashes_per_second": 3.0,
			"max_luminance_delta_per_flash": 0.1,
			"strict_reject_unknown_kind": true,
			"deterministic_default_seed": 1337
		})";
		auto res = registry.loadFromMemory<StageDirectorConfig>( "dup_key", dupKey );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::ParseError );
		}
	}

	// Working override test: trace config overrides all the way to live StageDirector consumer.
	{
		ConfigRegistry overrideRegistry;
		overrideRegistry.setEngineOverrideJson(
			StageDirectorConfig::kConfigModulePath,
			R"({"default_tick_hz": 30, "max_active_stages": 2, "deterministic_default_seed": 777})" );
		auto overrideDirectorRes = StageDirector::fromConfigRegistry( overrideRegistry );
		CHECK( static_cast<bool>( overrideDirectorRes ) );
		if ( overrideDirectorRes ) {
			StageDirector dir = std::move( overrideDirectorRes ).value();
			CHECK( approxEq( dir.config().defaultTickHz, 30.0 ) );
			CHECK( dir.config().maxActiveStages == 2u );
			CHECK( dir.config().deterministicDefaultSeed == 777ull );

			CHECK( dir.loadStageSlot( "slot_a", "gaffer.rig" ).ok() );
			StageTickFrameOutput frame{};
			CHECK( dir.tick( frame ).ok() );
			CHECK( frame.seed == 777ull );
			CHECK( approxEq( frame.dtSeconds, 1.0 / 30.0 ) );

			CHECK( dir.loadStageSlot( "slot_b", "lens.wave_optics" ).ok() );
			StageDiagnostic capDiag = dir.loadStageSlot( "slot_c", "world.weather_front" );
			CHECK( !capDiag.ok() );
			CHECK( capDiag.code == StageError::InvalidParameter );
		}
	}
}

void testAllCanonicalStageKindsDeterminismAndCustomRegistration() {
	ConfigRegistry configRegistry;
	auto loaded = loadStageDirectorConfig( configRegistry );
	CHECK( static_cast<bool>( loaded ) );
	const StageDirectorConfig cfg = loaded ? *loaded.value() : StageDirectorConfig{};

	StageDirector directorA( cfg );
	StageDirector directorB( cfg );
	const StageRegistry& reg = directorA.registry();

	CHECK( reg.canonicalCount() == kCanonicalStageKindCount );
	CHECK( reg.canonicalCount() >= 59u );
	CHECK( reg.count() == kCanonicalStageKindCount );

	// Verify all 14 Engine stage categories are populated and all names are unique.
	std::set<std::string> seenKinds;
	std::set<StageCategory> seenCategories;
	for ( const StageKindMetadata& meta : reg.all() ) {
		CHECK( !meta.kindName.empty() );
		CHECK( !meta.title.empty() );
		CHECK( !meta.domainOwner.empty() );
		CHECK( meta.supportsLiveTick );
		CHECK( meta.defaultDurationTicks > 0u );
		CHECK( seenKinds.insert( meta.kindName ).second );
		seenCategories.insert( meta.category );
	}
	CHECK( seenCategories.count( StageCategory::Rendering ) == 1u );
	CHECK( seenCategories.count( StageCategory::Optics ) == 1u );
	CHECK( seenCategories.count( StageCategory::Lighting ) == 1u );
	CHECK( seenCategories.count( StageCategory::Weather ) == 1u );
	CHECK( seenCategories.count( StageCategory::Fluids ) == 1u );
	CHECK( seenCategories.count( StageCategory::Destruction ) == 1u );
	CHECK( seenCategories.count( StageCategory::Rigging ) == 1u );
	CHECK( seenCategories.count( StageCategory::Crowds ) == 1u );
	CHECK( seenCategories.count( StageCategory::Audio ) == 1u );
	CHECK( seenCategories.count( StageCategory::AI ) == 1u );
	CHECK( seenCategories.count( StageCategory::OpenWorld ) == 1u );
	CHECK( seenCategories.count( StageCategory::Shaders ) == 1u );
	CHECK( seenCategories.count( StageCategory::CinemaGafferDi ) == 1u );
	CHECK( seenCategories.count( StageCategory::ModernFrontier ) == 1u );

	// Every canonical stage kind loads, ticks deterministically (bit-identical hashes across
	// two independent runs with identical seed), stays WCAG compliant, and unloads cleanly.
	constexpr uint64_t kSeed = 1337ull;
	constexpr double kDt = 1.0 / 60.0;
	constexpr uint32_t kTicks = 10u;

	for ( const StageKindMetadata& meta : reg.all() ) {
		CHECK( directorA.loadStage( meta.kindName, "{}", kSeed ).ok() );
		CHECK( directorB.loadStage( meta.kindName, "{}", kSeed ).ok() );
		CHECK( directorA.isLoaded() );

		uint64_t finalHashA = 0ull;
		for ( uint32_t t = 0u; t < kTicks; ++t ) {
			StageTickFrameOutput frameA{};
			StageTickFrameOutput frameB{};
			CHECK( directorA.tick( kDt, frameA ).ok() );
			CHECK( directorB.tick( kDt, frameB ).ok() );
			CHECK( frameA.tickIndex == static_cast<uint64_t>( t + 1u ) );
			CHECK( frameA.frameStateHash != 0ull );
			CHECK( frameA.frameStateHash == frameB.frameStateHash );
			CHECK( frameA.safetyAudit.wcagCompliant );
			CHECK( std::isfinite( frameA.camera.focalLengthMm ) );
			CHECK( std::isfinite( frameA.lighting.compositeRelativeLuminance01 ) );
			CHECK( std::isfinite( frameA.weather.visibilityM ) );
			CHECK( std::isfinite( frameA.materialDecay.roughnessDelta ) );
			finalHashA = frameA.frameStateHash;
		}

		CHECK( directorA.unloadStage().ok() );
		CHECK( directorB.unloadStage().ok() );
		CHECK( !directorA.isLoaded() );

		// Confirm a different seed changes the deterministic frame state hash.
		CHECK( directorA.loadStage( meta.kindName, "{}", 9001ull ).ok() );
		StageTickFrameOutput diffSeedFrame{};
		for ( uint32_t t = 0u; t < kTicks; ++t ) {
			CHECK( directorA.tick( kDt, diffSeedFrame ).ok() );
		}
		CHECK( diffSeedFrame.frameStateHash != finalHashA );
		CHECK( directorA.unloadStage().ok() );
	}

	// Verify verifyDeterminism() helper directly.
	std::vector<uint64_t> hashes;
	CHECK( directorA.verifyDeterminism( "gaffer.rig", R"({"portrait_ratio": 3.5})", 2026ull, 12u, kDt, &hashes ).ok() );
	CHECK( hashes.size() == 12u );

	// Extensible custom stage registration for applications.
	StageKindMetadata customMeta{};
	customMeta.kindName = "custom.caustic_benchmark";
	customMeta.category = StageCategory::Custom;
	customMeta.title = "Custom Caustic Transport Stage";
	customMeta.supportsLiveTick = true;
	customMeta.requiresGpu = true;
	customMeta.defaultDurationTicks = 180u;

	StageDiagnostic regDiag = directorA.registry().registerCustomStage(
		customMeta, []( const StageEvalContext& ctx, StageTickFrameOutput& out ) {
			out.camera.focalLengthMm = 85.0;
			out.weather.surfaceLiquidFilmMm = 4.25 + 0.01 * static_cast<double>( ctx.tickIndex );
		} );
	CHECK( regDiag.ok() );
	CHECK( directorA.registry().customCount() == 1u );
	CHECK( !directorA.registry().registerCustomStage( customMeta ).ok() );

	CHECK( directorA.loadStage( "custom.caustic_benchmark", "{}", 555ull ).ok() );
	StageTickFrameOutput customFrame{};
	CHECK( directorA.tick( kDt, customFrame ).ok() );
	CHECK( approxEq( customFrame.camera.focalLengthMm, 85.0 ) );
	CHECK( approxEq( customFrame.weather.surfaceLiquidFilmMm, 4.26 ) );
	CHECK( directorA.verifyDeterminism( "custom.caustic_benchmark", "{}", 555ull, 5u, kDt ).ok() );
	CHECK( directorA.unloadStage().ok() );
}

void testLaunchOptionParsingAndFailLoudlyRejection() {
	StageDirector director{};

	// No --stage argument: succeeds with requested == false.
	{
		const char* argv[] = { "orra-app", "--windowed" };
		StageLaunchOption opt{};
		StageDiagnostic diag = director.parseLaunchOption( 2, argv, opt );
		CHECK( diag.ok() );
		CHECK( !opt.requested );
	}

	// Valid --stage <kind>.
	{
		const char* argv[] = { "orra-app", "--stage", "gaffer.rig" };
		StageLaunchOption opt{};
		StageDiagnostic diag = director.parseLaunchOption( 3, argv, opt );
		CHECK( diag.ok() );
		CHECK( opt.requested );
		CHECK( opt.stageKind == "gaffer.rig" );
		CHECK( opt.seed == 1337ull );
		CHECK( opt.tickCount == 600u );
	}

	// Valid --stage=<kind> with explicit seed, ticks, and params.
	{
		const char* argv[] = {
			"orra-app",
			"--stage=world.weather_front",
			"--stage-seed",
			"4242",
			"--stage-ticks=120",
			"--stage-params",
			R"({"wind_speed_mps": 22.5, "rain_rate_mm_hr": 30.0})",
		};
		StageLaunchOption opt{};
		StageDiagnostic diag = director.parseLaunchOption( 7, argv, opt );
		CHECK( diag.ok() );
		CHECK( opt.requested );
		CHECK( opt.stageKind == "world.weather_front" );
		CHECK( opt.seed == 4242ull );
		CHECK( opt.hasExplicitSeed );
		CHECK( opt.tickCount == 120u );
		CHECK( opt.hasExplicitTickCount );

		CHECK( director.loadFromLaunchOption( opt ).ok() );
		StageTickFrameOutput frame{};
		CHECK( director.tick( frame ).ok() );
		CHECK( frame.weather.rainRateMmHr >= 29.9 );
		CHECK( director.unloadStage().ok() );
	}

	// Fail-loudly UnsupportedKind rejection with exact rejected kind & closest suggestions.
	{
		const char* argv[] = { "orra-app", "--stage", "gaffer.rigg" };
		StageLaunchOption opt{};
		StageDiagnostic diag = director.parseLaunchOption( 3, argv, opt );
		CHECK( !diag.ok() );
		CHECK( diag.code == StageError::UnsupportedKind );
		CHECK( diag.rejectedKind == "gaffer.rigg" );
		CHECK( diag.message.find( "gaffer.rigg" ) != std::string::npos );
		CHECK( !diag.suggestions.empty() );
		bool suggestedGafferRig = false;
		for ( const std::string& s : diag.suggestions ) {
			if ( s == "gaffer.rig" ) {
				suggestedGafferRig = true;
			}
		}
		CHECK( suggestedGafferRig );
	}
	{
		const char* argv[] = { "orra-app", "--stage=completely.bogus.stage" };
		StageLaunchOption opt{};
		StageDiagnostic diag = director.parseLaunchOption( 2, argv, opt );
		CHECK( !diag.ok() );
		CHECK( diag.code == StageError::UnsupportedKind );
		CHECK( diag.rejectedKind == "completely.bogus.stage" );
		CHECK( diag.message.find( "completely.bogus.stage" ) != std::string::npos );
	}

	// strict_reject_unknown_kind == true rejects case mismatch; false folds valid case while
	// still failing loudly on genuinely nonexistent kinds.
	{
		const char* argvCase[] = { "orra-app", "--stage", "GAFFER.RIG" };
		StageLaunchOption opt{};
		StageDiagnostic strictDiag = director.parseLaunchOption( 3, argvCase, opt );
		CHECK( !strictDiag.ok() );
		CHECK( strictDiag.code == StageError::UnsupportedKind );

		StageDirectorConfig relaxedCfg{};
		relaxedCfg.strictRejectUnknownKind = false;
		StageDirector relaxedDirector( relaxedCfg );
		StageDiagnostic foldedDiag = relaxedDirector.parseLaunchOption( 3, argvCase, opt );
		CHECK( foldedDiag.ok() );
		CHECK( opt.stageKind == "gaffer.rig" );

		const char* argvBogus[] = { "orra-app", "--stage", "does.not.exist" };
		StageDiagnostic bogusDiag = relaxedDirector.parseLaunchOption( 3, argvBogus, opt );
		CHECK( !bogusDiag.ok() );
		CHECK( bogusDiag.code == StageError::UnsupportedKind );
	}

	// Malformed launch arguments fail loudly with InvalidLaunchArg.
	{
		const char* argvMissing[] = { "orra-app", "--stage" };
		StageLaunchOption opt{};
		CHECK( director.parseLaunchOption( 2, argvMissing, opt ).code == StageError::InvalidLaunchArg );

		const char* argvEmptyEq[] = { "orra-app", "--stage=" };
		CHECK( director.parseLaunchOption( 2, argvEmptyEq, opt ).code == StageError::InvalidLaunchArg );

		const char* argvBadSeed[] = { "orra-app", "--stage", "gaffer.rig", "--stage-seed", "-7" };
		CHECK( director.parseLaunchOption( 5, argvBadSeed, opt ).code == StageError::InvalidLaunchArg );

		const char* argvZeroTicks[] = { "orra-app", "--stage", "gaffer.rig", "--stage-ticks", "0" };
		CHECK( director.parseLaunchOption( 5, argvZeroTicks, opt ).code == StageError::InvalidLaunchArg );

		const char* argvOrphanSeed[] = { "orra-app", "--stage-seed", "42" };
		CHECK( director.parseLaunchOption( 3, argvOrphanSeed, opt ).code == StageError::InvalidLaunchArg );
	}
}

void testRemoteJsonRpcSurface() {
	StageDirector director{};

	// stage.list (all canonical kinds).
	{
		StageRemoteRpcResponse resp = director.handleRemoteRpc( "stage.list", "{}" );
		CHECK( resp.ok );
		CHECK( resp.errorCode == 0 );
		auto parsed = Json::parse( resp.resultJson );
		CHECK( static_cast<bool>( parsed ) );
		if ( parsed ) {
			CHECK( parsed.value().at( "count" ).integer( -1 ) == static_cast<int64_t>( kCanonicalStageKindCount ) );
			CHECK( parsed.value().at( "canonical_count" ).integer( -1 ) ==
				   static_cast<int64_t>( kCanonicalStageKindCount ) );
			CHECK( parsed.value().at( "kinds" ).size() == kCanonicalStageKindCount );
		}
	}

	// stage.list with category filter + negative control on invalid category.
	{
		StageRemoteRpcResponse filtered = director.handleRemoteRpc( "stage.list", R"({"category": "CinemaGafferDi"})" );
		CHECK( filtered.ok );
		auto parsed = Json::parse( filtered.resultJson );
		CHECK( static_cast<bool>( parsed ) );
		if ( parsed ) {
			CHECK( parsed.value().at( "count" ).integer( -1 ) == 5 );
		}
		StageRemoteRpcResponse badCat = director.handleRemoteRpc( "stage.list", R"({"category": "NotACategory"})" );
		CHECK( !badCat.ok );
		CHECK( badCat.errorCode == rpc_code::kInvalidParams );
	}

	// stage.status / stage.tick / stage.unload / stage.audit_safety before load.
	{
		StageRemoteRpcResponse st = director.handleRemoteRpc( "stage.status", "" );
		CHECK( st.ok );
		auto parsed = Json::parse( st.resultJson );
		CHECK( static_cast<bool>( parsed ) );
		if ( parsed ) {
			CHECK( !parsed.value().at( "loaded" ).boolean( true ) );
			CHECK( parsed.value().at( "active_stage_count" ).integer( -1 ) == 0 );
		}

		StageRemoteRpcResponse tickBefore = director.handleRemoteRpc( "stage.tick", "{}" );
		CHECK( !tickBefore.ok );
		CHECK( tickBefore.errorCode == rpc_code::kUnavailable );
		CHECK( tickBefore.stageError == StageError::NotLoaded );

		StageRemoteRpcResponse unloadBefore = director.handleRemoteRpc( "stage.unload", "{}" );
		CHECK( !unloadBefore.ok );
		CHECK( unloadBefore.stageError == StageError::NotLoaded );

		StageRemoteRpcResponse auditBefore = director.handleRemoteRpc( "stage.audit_safety", "{}" );
		CHECK( !auditBefore.ok );
		CHECK( auditBefore.stageError == StageError::NotLoaded );
	}

	// stage.load on unsupported kind MUST fail loudly with JSON-RPC -32602 and suggestions.
	{
		StageRemoteRpcResponse badLoad =
			director.handleRemoteRpc( "stage.load", R"({"kind": "bogus.unsupported.stage", "seed": 42})" );
		CHECK( !badLoad.ok );
		CHECK( badLoad.errorCode == rpc_code::kInvalidParams );
		CHECK( badLoad.stageError == StageError::UnsupportedKind );
		auto env = Json::parse( badLoad.envelopeJson );
		CHECK( static_cast<bool>( env ) );
		if ( env ) {
			const Json& err = env.value().at( "error" );
			CHECK( err.at( "code" ).integer( 0 ) == -32602 );
			CHECK( err.at( "data" ).at( "rejected_kind" ).string() == "bogus.unsupported.stage" );
			CHECK( err.at( "data" ).at( "stage_error" ).string() == "UnsupportedKind" );
			CHECK( err.at( "data" ).at( "suggestions" ).size() > 0u );
		}
	}

	// Full RPC lifecycle: stage.load -> stage.status -> stage.tick -> stage.audit_safety -> stage.unload.
	{
		StageRemoteRpcResponse loadResp = director.handleRemoteRpc(
			"stage.load",
			R"({"kind": "gaffer.rig", "seed": 2026, "params": {"portrait_ratio": 4.0, "negative_fill": 0.45}})" );
		CHECK( loadResp.ok );

		StageRemoteRpcResponse statusResp = director.handleRemoteRpc( "stage.status", "{}" );
		CHECK( statusResp.ok );
		auto stParsed = Json::parse( statusResp.resultJson );
		CHECK( static_cast<bool>( stParsed ) );
		if ( stParsed ) {
			CHECK( stParsed.value().at( "loaded" ).boolean( false ) );
			CHECK( stParsed.value().at( "stage_kind" ).string() == "gaffer.rig" );
			CHECK( stParsed.value().at( "seed" ).integer( 0 ) == 2026 );
		}

		StageRemoteRpcResponse tickResp =
			director.handleRemoteRpc( "stage.tick", R"({"steps": 5, "dt_seconds": 0.016666666666666666})" );
		CHECK( tickResp.ok );
		auto tickParsed = Json::parse( tickResp.resultJson );
		CHECK( static_cast<bool>( tickParsed ) );
		if ( tickParsed ) {
			CHECK( tickParsed.value().at( "tick_index" ).integer( 0 ) == 5 );
			CHECK( tickParsed.value().at( "steps_executed" ).integer( 0 ) == 5 );
			CHECK( tickParsed.value().at( "frame_state_hash" ).string().starts_with( "0x" ) );
			CHECK( tickParsed.value().at( "safety_audit" ).at( "output_wcag_compliant" ).boolean( false ) );
		}

		StageRemoteRpcResponse auditResp = director.handleRemoteRpc( "stage.audit_safety", "{}" );
		CHECK( auditResp.ok );
		auto auditParsed = Json::parse( auditResp.resultJson );
		CHECK( static_cast<bool>( auditParsed ) );
		if ( auditParsed ) {
			CHECK( auditParsed.value().at( "standard" ).string() == "WCAG 2.3.1 / ITU-R BT.1702" );
			CHECK( auditParsed.value().at( "output_wcag_compliant" ).boolean( false ) );
		}

		StageRemoteRpcResponse unloadResp = director.handleRemoteRpc( "stage.unload", "{}" );
		CHECK( unloadResp.ok );
		auto unloadParsed = Json::parse( unloadResp.resultJson );
		CHECK( static_cast<bool>( unloadParsed ) );
		if ( unloadParsed ) {
			CHECK( unloadParsed.value().at( "unloaded" ).boolean( false ) );
			CHECK( unloadParsed.value().at( "previous_kind" ).string() == "gaffer.rig" );
			CHECK( unloadParsed.value().at( "active_stage_count" ).integer( -1 ) == 0 );
		}
	}

	// Parse error (-32700) and method-not-found (-32601) negative controls.
	{
		StageRemoteRpcResponse badJson = director.handleRemoteRpc( "stage.load", "{broken_json" );
		CHECK( !badJson.ok );
		CHECK( badJson.errorCode == rpc_code::kParseError );

		StageRemoteRpcResponse badMethod = director.handleRemoteRpc( "stage.nonexistent_method", "{}" );
		CHECK( !badMethod.ok );
		CHECK( badMethod.errorCode == rpc_code::kMethodNotFound );
	}
}

void testWcagPhotosensitiveSafetyGovernor() {
	constexpr double kDt = 1.0 / 60.0;
	constexpr uint32_t kTwoSecondsTicks = 120u;

	// Case A: Active WCAG 2.3.1 / ITU-R BT.1702 governor ON (<= 3.0 Hz enforcement).
	{
		StageDirectorConfig cfg{};
		cfg.enforceWcagPhotosensitiveGovernor = true;
		cfg.maxFlashesPerSecond = 3.0;
		cfg.maxLuminanceDeltaPerFlash = 0.1;
		StageDirector director( cfg );

		CHECK( director
				   .loadStage( "light.light",
							   R"({"strobe_rate_hz": 10.0, "flash_rate_hz": 8.0, "flash_amplitude": 0.95})", 1337ull )
				   .ok() );

		StageTickFrameOutput lastFrame{};
		for ( uint32_t i = 0u; i < kTwoSecondsTicks; ++i ) {
			CHECK( director.tick( kDt, lastFrame ).ok() );
			CHECK( lastFrame.lighting.key.strobeRateHz <= 3.0 + 1.0e-6 );
			CHECK( lastFrame.safetyAudit.effectiveStrobeRateHz <= 3.0 + 1.0e-6 );
			CHECK( lastFrame.safetyAudit.windowFlashesPerSec <= 3.0 + 1.0e-6 );
			CHECK( lastFrame.safetyAudit.peakFlashesPerSec <= 3.0 + 1.0e-6 );
			CHECK( lastFrame.safetyAudit.wcagCompliant );
		}

		CHECK( approxEq( lastFrame.safetyAudit.commandedStrobeRateHz, 10.0 ) );
		CHECK( approxEq( lastFrame.safetyAudit.effectiveStrobeRateHz, 3.0 ) );
		CHECK( lastFrame.safetyAudit.peakCommandedFlashesPerSec > 3.0 );
		CHECK( lastFrame.safetyAudit.inputStimulusViolated );
		CHECK( lastFrame.safetyAudit.strobeClampCount == kTwoSecondsTicks );
		CHECK( lastFrame.safetyAudit.flashClampCount > 0u );
		CHECK( lastFrame.safetyAudit.totalSafetyInterventions >= kTwoSecondsTicks );
		CHECK( lastFrame.safetyAudit.firstInterventionTick == 1u );

		// Confirm stage.audit_safety RPC reports both output compliance and input violation.
		StageRemoteRpcResponse auditRpc = director.handleRemoteRpc( "stage.audit_safety", "{}" );
		CHECK( auditRpc.ok );
		auto parsed = Json::parse( auditRpc.resultJson );
		CHECK( static_cast<bool>( parsed ) );
		if ( parsed ) {
			CHECK( parsed.value().at( "output_wcag_compliant" ).boolean( false ) );
			CHECK( parsed.value().at( "input_stimulus_violated" ).boolean( false ) );
			CHECK( parsed.value().at( "peak_governed_flashes_per_sec" ).number( 99.0 ) <= 3.0 + 1.0e-6 );
			CHECK( parsed.value().at( "peak_commanded_flashes_per_sec" ).number( 0.0 ) > 3.0 );
			CHECK( parsed.value().at( "flash_clamp_count" ).integer( 0 ) > 0 );
		}
	}

	// Case B: Safe control stimulus (<= 1.5 Hz) MUST pass unchanged with zero interventions.
	{
		StageDirectorConfig cfg{};
		cfg.enforceWcagPhotosensitiveGovernor = true;
		cfg.maxFlashesPerSecond = 3.0;
		cfg.maxLuminanceDeltaPerFlash = 0.1;
		StageDirector director( cfg );

		CHECK( director
				   .loadStage( "light.light",
							   R"({"strobe_rate_hz": 1.5, "flash_rate_hz": 1.5, "flash_amplitude": 0.60})", 1337ull )
				   .ok() );

		StageTickFrameOutput lastFrame{};
		for ( uint32_t i = 0u; i < kTwoSecondsTicks; ++i ) {
			CHECK( director.tick( kDt, lastFrame ).ok() );
		}
		CHECK( lastFrame.safetyAudit.wcagCompliant );
		CHECK( !lastFrame.safetyAudit.inputStimulusViolated );
		CHECK( approxEq( lastFrame.safetyAudit.effectiveStrobeRateHz, 1.5 ) );
		CHECK( lastFrame.safetyAudit.totalSafetyInterventions == 0u );
		CHECK( lastFrame.safetyAudit.strobeClampCount == 0u );
		CHECK( lastFrame.safetyAudit.flashClampCount == 0u );
	}

	// Case C: Passive audit mode (governor disabled) detects the > 3.0 Hz WCAG violation loudly.
	{
		StageDirectorConfig cfg{};
		cfg.enforceWcagPhotosensitiveGovernor = false;
		cfg.maxFlashesPerSecond = 3.0;
		cfg.maxLuminanceDeltaPerFlash = 0.1;
		StageDirector director( cfg );

		CHECK( director
				   .loadStage( "light.light",
							   R"({"strobe_rate_hz": 10.0, "flash_rate_hz": 8.0, "flash_amplitude": 0.95})", 1337ull )
				   .ok() );

		StageTickFrameOutput lastFrame{};
		for ( uint32_t i = 0u; i < kTwoSecondsTicks; ++i ) {
			CHECK( director.tick( kDt, lastFrame ).ok() );
		}
		CHECK( !lastFrame.safetyAudit.wcagCompliant );
		CHECK( lastFrame.safetyAudit.peakFlashesPerSec > 3.0 );
		CHECK( approxEq( lastFrame.safetyAudit.effectiveStrobeRateHz, 10.0 ) );
		CHECK( lastFrame.safetyAudit.totalSafetyInterventions == 0u );
	}
}

} // namespace

int main() {
	testMirroredConfigLoadAndNegativeControls();
	testAllCanonicalStageKindsDeterminismAndCustomRegistration();
	testLaunchOptionParsingAndFailLoudlyRejection();
	testRemoteJsonRpcSurface();
	testWcagPhotosensitiveSafetyGovernor();

	if ( gFailures > 0 ) {
		std::fprintf( stderr, "StageDirectorNativeTest FAILED (%d check(s) failed)\n", gFailures );
		return 1;
	}
	std::printf( "StageDirectorNativeTest PASSED (60 canonical stage kinds, determinism, RPC, WCAG 2.3.1 governor)\n" );
	return 0;
}
