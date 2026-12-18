#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/Engine.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/Memory.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Core/StaticTileBlob.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Streaming/ResourceStreamEngine.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <new>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <unistd.h>
#include <vector>

namespace {
thread_local uint64_t gNewCalls = 0;
} // namespace

void* operator new( std::size_t size ) {
	++gNewCalls;
	if ( void* ptr = std::malloc( size ? size : 1u ) )
		return ptr;
	throw std::bad_alloc();
}

void* operator new( std::size_t size, std::align_val_t align ) {
	++gNewCalls;
	const std::size_t reqAlign = std::max( static_cast<std::size_t>( align ), sizeof( void* ) );
	const std::size_t reqSize = size ? size : 1u;
	void* ptr = nullptr;
	if ( ::posix_memalign( &ptr, reqAlign, reqSize ) == 0 && ptr != nullptr )
		return ptr;
	throw std::bad_alloc();
}

void operator delete( void* ptr ) noexcept {
	std::free( ptr );
}

void operator delete( void* ptr, std::size_t ) noexcept {
	std::free( ptr );
}

void operator delete( void* ptr, std::align_val_t ) noexcept {
	std::free( ptr );
}

void operator delete( void* ptr, std::size_t, std::align_val_t ) noexcept {
	std::free( ptr );
}

namespace {

using namespace engine::core;

void expect( bool condition, const char* message ) {
	if ( !condition )
		throw std::runtime_error( std::string( "ConfigSystemTest failure: " ) + message );
}

struct TempDirGuard {
	std::filesystem::path path;

	explicit TempDirGuard( std::string_view tag ) {
		path = std::filesystem::temp_directory_path() /
			   ( std::string( "orra_config_test_" ) + std::string( tag ) + "_" + std::to_string( ::getpid() ) );
		std::error_code ec;
		std::filesystem::remove_all( path, ec );
		std::filesystem::create_directories( path );
	}

	~TempDirGuard() {
		std::error_code ec;
		std::filesystem::remove_all( path, ec );
	}
};

void writeTextFileAtomic( const std::filesystem::path& target, std::string_view content ) {
	std::filesystem::create_directories( target.parent_path() );
	const std::filesystem::path tmp = target.parent_path() / ( target.filename().string() + ".tmp" );
	{
		std::ofstream ofs( tmp, std::ios::binary | std::ios::trunc );
		expect( static_cast<bool>( ofs ), "failed to open temp config file for writing" );
		ofs.write( content.data(), static_cast<std::streamsize>( content.size() ) );
		ofs.flush();
		expect( static_cast<bool>( ofs ), "failed to flush temp config file" );
	}
	std::filesystem::rename( tmp, target );
}

struct EnvRestoreGuard {
	std::string name;
	std::optional<std::string> prior;

	explicit EnvRestoreGuard( std::string varName ) : name( std::move( varName ) ) {
		if ( const char* val = std::getenv( name.c_str() ) )
			prior = std::string( val );
	}

	~EnvRestoreGuard() {
		if ( prior.has_value() )
			::setenv( name.c_str(), prior->c_str(), 1 );
		else
			::unsetenv( name.c_str() );
	}
};

struct ContactSubConfig {
	float baumgarteBias = 0.f;
	float slopCm = 0.f;
	int32_t maxManifoldPoints = 0;
};

struct LayerEntry {
	std::string name{};
	float density = 0.f;
};

struct SolverConfig {
	uint32_t schemaVersion = 0;
	float gravityCmS2 = 0.f;
	double energyTolJ = 0.0;
	int32_t velocityIterations = 0;
	uint32_t maxBodies = 0;
	bool warmStart = false;
	std::string solverName{};
	ConfigVec3 windDir{};
	std::array<float, 3> substepWeights{};
	std::vector<int32_t> bucketSizes{};
	std::vector<std::string> tags{};
	ContactSubConfig contact{};
	std::vector<LayerEntry> layers{};

	static ConfigResult<SolverConfig> fromConfig( const ConfigObject& obj, std::string_view filePath ) {
		ConfigReader r( obj, filePath );
		SolverConfig out{};
		out.schemaVersion = r.requireSchemaVersion( 1u );
		out.gravityCmS2 = r.requireFloat( "gravity_cm_s2", 0.f, 5000.f );
		out.energyTolJ = r.requireDouble( "energy_tol_j", 1e-12, 1.0 );
		out.velocityIterations = r.requireInt( "velocity_iterations", 1, 64 );
		out.maxBodies = r.requireUint( "max_bodies", 1u, 1000000u );
		out.warmStart = r.requireBool( "warm_start" );
		out.solverName = r.requireString( "solver_name", false );
		out.windDir = r.requireVec3( "wind_dir", -50.f, 50.f );
		r.requireFloatArray( "substep_weights", std::span<float>( out.substepWeights ), 0.f, 1.f );
		out.bucketSizes = r.requireIntVector( "bucket_sizes", 1u, 16u, 1, 4096 );
		out.tags = r.requireStringVector( "tags", 1u, 8u, false );
		r.requireObject( "contact", [&]( ConfigReader& c ) {
			out.contact.baumgarteBias = c.requireFloat( "baumgarte_bias", 0.f, 1.f );
			out.contact.slopCm = c.requireFloat( "slop_cm", 0.f, 5.f );
			out.contact.maxManifoldPoints = c.requireInt( "max_manifold_points", 1, 8 );
		} );
		r.requireObjectArray( "layers", 1u, 8u, [&]( size_t, ConfigReader& elem ) {
			LayerEntry entry{};
			entry.name = elem.requireString( "name", false );
			entry.density = elem.requireFloat( "density", 0.01f, 100.f );
			out.layers.push_back( std::move( entry ) );
		} );
		if ( auto status = r.finishStrict(); !status )
			return configErr<SolverConfig>( std::move( status ).error() );
		return configOk<SolverConfig>( std::move( out ) );
	}
};

struct MotorConfig {
	uint32_t schemaVersion = 0;
	float strideSpeedMps = 0.f;
	float turnRateRadS = 0.f;
	bool balletPrepEnabled = false;

	static ConfigResult<MotorConfig> fromConfig( const ConfigObject& obj, std::string_view filePath ) {
		ConfigReader r( obj, filePath );
		MotorConfig out{};
		out.schemaVersion = r.requireSchemaVersion( 2u );
		out.strideSpeedMps = r.requireFloat( "stride_speed_mps", 0.1f, 12.f );
		out.turnRateRadS = r.requireFloat( "turn_rate_rad_s", 0.1f, 30.f );
		out.balletPrepEnabled = r.requireBool( "ballet_prep_enabled" );
		if ( auto status = r.finishStrict(); !status )
			return configErr<MotorConfig>( std::move( status ).error() );
		return configOk<MotorConfig>( std::move( out ) );
	}
};

constexpr std::string_view kValidSolverJson = R"JSON({
  "schema_version": 1,
  "gravity_cm_s2": 980.665,
  "energy_tol_j": 1.5e-6,
  "velocity_iterations": 10,
  "max_bodies": 16384,
  "warm_start": true,
  "solver_name": "PGS-NEON\u0020\uD83D\uDE00",
  "wind_dir": [1.5, -0.25, 0.0],
  "substep_weights": [0.25, 0.5, 0.25],
  "bucket_sizes": [16, 64, 256],
  "tags": ["rigid", "neon"],
  "contact": {
    "baumgarte_bias": 0.2,
    "slop_cm": 0.05,
    "max_manifold_points": 4
  },
  "layers": [
    {"name": "stone", "density": 2.4},
    {"name": "timber", "density": 0.65}
  ]
})JSON";

void testDecimalEndpoints() {
	auto read = []( std::string_view literal, unsigned shape, float lo, float hi ) {
		const std::string x( literal );
		const std::string value = shape == 0 ? x : "[" + x + "," + x + "," + x + "]";
		auto document = parseConfigJson( "{\"input\":" + value + "}", "limits.json" );
		expect( bool( document ), "invalid numeric fixture" );
		ConfigReader reader( document.value().asObject(), "limits.json" );
		if ( shape == 0 )
			(void)reader.requireFloat( "input", lo, hi );
		if ( shape == 1 )
			(void)reader.requireVec3( "input", lo, hi );
		if ( shape == 2 ) {
			float out[3]{};
			reader.requireFloatArray( "input", out, lo, hi );
		}
		if ( shape == 3 )
			(void)reader.requireFloatVector( "input", 3, 3, lo, hi );
		auto status = reader.finishStrict();
		if ( !status )
			expect( status.error().code == ConfigErrorCode::RangeViolation, "wrong error for numeric bound" );
		return bool( status );
	};
	for ( unsigned shape = 0; shape < 4; ++shape ) {
		expect( read( "0.1", shape, .1f, .7f ), "decimal lower endpoint" );
		expect( read( "0.7", shape, .1f, .7f ), "decimal upper endpoint" );
		expect( !read( "0.09999999999999999", shape, .1f, .7f ), "double just below lower endpoint" );
		expect( !read( "0.7000000000000001", shape, .1f, .7f ), "double just above upper endpoint" );
		expect( read( "-0.2", shape, -.2f, -.1f ), "negative lower endpoint" );
		expect( read( "-0.1", shape, -.2f, -.1f ), "negative upper endpoint" );
		expect( !read( "-0.20000000000000004", shape, -.2f, -.1f ), "negative lower neighbour" );
		expect( !read( "-0.09999999999999999", shape, -.2f, -.1f ), "negative upper neighbour" );
		expect( read( "2e-4", shape, .0002f, .0002f ), "exact exponent endpoint" );
		expect( !read( "-1e-70", shape, 0.f, 1.f ), "underflow would have become negative zero" );
		expect( read( "0", shape, 0.f, 0.f ), "exact zero" );
		expect( read( "1.25", shape, -1.25f, 1.25f ), "exactly representable endpoint" );
	}
	std::puts( "48 strict decimal endpoint and adjacent-value checks passed" );
}

void testValidNestedParsing() {
	auto doc = parseConfigJson( kValidSolverJson, "solver_config.json" );
	expect( static_cast<bool>( doc ), "valid JSON must parse" );
	expect( doc.value().isObject(), "root must be object" );

	auto parsed = SolverConfig::fromConfig( doc.value().asObject(), "solver_config.json" );
	expect( static_cast<bool>( parsed ), "valid SolverConfig schema must pass" );
	const SolverConfig& cfg = parsed.value();
	expect( cfg.schemaVersion == 1u, "schemaVersion mismatch" );
	expect( std::abs( cfg.gravityCmS2 - 980.665f ) < 1e-3f, "gravityCmS2 mismatch" );
	expect( std::abs( cfg.energyTolJ - 1.5e-6 ) < 1e-12, "energyTolJ mismatch" );
	expect( cfg.velocityIterations == 10, "velocityIterations mismatch" );
	expect( cfg.maxBodies == 16384u, "maxBodies mismatch" );
	expect( cfg.warmStart, "warmStart mismatch" );
	expect( cfg.solverName == std::string( "PGS-NEON \xF0\x9F\x98\x80" ),
			"UTF-16 surrogate pair decode mismatch" );
	expect( cfg.windDir == ConfigVec3{ 1.5f, -0.25f, 0.f }, "windDir mismatch" );
	expect( std::abs( cfg.substepWeights[0] - 0.25f ) < 1e-6f &&
				std::abs( cfg.substepWeights[1] - 0.5f ) < 1e-6f &&
				std::abs( cfg.substepWeights[2] - 0.25f ) < 1e-6f,
			"substepWeights mismatch" );
	expect( cfg.bucketSizes.size() == 3u && cfg.bucketSizes[2] == 256, "bucketSizes mismatch" );
	expect( cfg.tags.size() == 2u && cfg.tags[0] == "rigid" && cfg.tags[1] == "neon", "tags mismatch" );
	expect( std::abs( cfg.contact.baumgarteBias - 0.2f ) < 1e-6f, "contact.baumgarteBias mismatch" );
	expect( std::abs( cfg.contact.slopCm - 0.05f ) < 1e-6f, "contact.slopCm mismatch" );
	expect( cfg.contact.maxManifoldPoints == 4, "contact.maxManifoldPoints mismatch" );
	expect( cfg.layers.size() == 2u && cfg.layers[0].name == "stone" && cfg.layers[1].name == "timber",
			"layers array mismatch" );

	// requireConfigOrThrow success path
	auto unwrapped = requireConfigOrThrow( SolverConfig::fromConfig( doc.value().asObject(), "ok.json" ) );
	expect( unwrapped.velocityIterations == 10, "requireConfigOrThrow value mismatch" );
}

void testNegativeControls( const std::filesystem::path& tempRoot ) {
	// 1. Missing file -> FileNotFound
	{
		auto res = parseConfigFile( tempRoot / "does_not_exist_config.json" );
		expect( !res, "missing file must fail" );
		expect( res.error().code == ConfigErrorCode::FileNotFound, "missing file must yield FileNotFound" );
	}

	// 2. Syntax error with exact line and column -> ParseError
	{
		constexpr std::string_view badSyntax = "{\n  \"a\": 1,\n  \"b\": @\n}\n";
		auto res = parseConfigJson( badSyntax, "bad.json" );
		expect( !res, "syntax error must fail" );
		expect( res.error().code == ConfigErrorCode::ParseError, "syntax error must yield ParseError" );
		expect( res.error().line == 3u && res.error().column == 8u,
				"syntax error line/column must match exactly" );
	}

	// 3. Reject NaN, Infinity, trailing garbage, trailing comma, leading zero
	{
		const std::array<std::string_view, 7> invalidDocs = {
			R"({"x": NaN})", R"({"x": Infinity})", R"({"x": -Infinity})", R"({"x": 1} trailing)",
			R"({"x": 1,})",	 R"({"x": 01})",	   R"({"x": 1e400})",
		};
		for ( const std::string_view docText : invalidDocs ) {
			auto res = parseConfigJson( docText, "invalid.json" );
			expect( !res && res.error().code == ConfigErrorCode::ParseError,
					"strict RFC 8259 parser must reject malformed numbers/trailing tokens" );
		}
	}

	// 4. Duplicate key -> ParseError with exact line & keyPath
	{
		constexpr std::string_view dupDoc = "{\n  \"stride_speed_mps\": 2.0,\n  \"stride_speed_mps\": 3.0\n}\n";
		auto res = parseConfigJson( dupDoc, "dup.json" );
		expect( !res, "duplicate key must fail" );
		expect( res.error().code == ConfigErrorCode::ParseError, "duplicate key must yield ParseError" );
		expect( res.error().line == 3u && res.error().keyPath == "stride_speed_mps",
				"duplicate key must report exact line and key path" );
	}

	// 5. Missing required key -> MissingRequiredKey
	{
		constexpr std::string_view missingKeyDoc = R"({
			"schema_version": 2,
			"stride_speed_mps": 2.4,
			"ballet_prep_enabled": true
		})";
		auto doc = parseConfigJson( missingKeyDoc, "missing.json" );
		expect( static_cast<bool>( doc ), "missingKeyDoc syntax is valid" );
		auto res = MotorConfig::fromConfig( doc.value().asObject(), "missing.json" );
		expect( !res, "missing required key must fail" );
		expect( res.error().code == ConfigErrorCode::MissingRequiredKey, "must yield MissingRequiredKey" );
		expect( res.error().keyPath == "turn_rate_rad_s", "missing keyPath must match" );
	}

	// 6. Out-of-range value -> RangeViolation
	{
		constexpr std::string_view outOfRangeDoc = R"({
			"schema_version": 2,
			"stride_speed_mps": 45.0,
			"turn_rate_rad_s": 6.0,
			"ballet_prep_enabled": true
		})";
		auto doc = parseConfigJson( outOfRangeDoc, "range.json" );
		expect( static_cast<bool>( doc ), "outOfRangeDoc syntax is valid" );
		auto res = MotorConfig::fromConfig( doc.value().asObject(), "range.json" );
		expect( !res && res.error().code == ConfigErrorCode::RangeViolation &&
					res.error().keyPath == "stride_speed_mps",
				"out-of-range float must yield RangeViolation" );
	}

	// 7. Type mismatch -> TypeMismatch (including float given where int required!)
	{
		constexpr std::string_view badBoolDoc = R"({
			"schema_version": 2,
			"stride_speed_mps": 2.5,
			"turn_rate_rad_s": 5.0,
			"ballet_prep_enabled": 1
		})";
		auto doc = parseConfigJson( badBoolDoc, "type.json" );
		expect( static_cast<bool>( doc ), "badBoolDoc syntax is valid" );
		auto res = MotorConfig::fromConfig( doc.value().asObject(), "type.json" );
		expect( !res && res.error().code == ConfigErrorCode::TypeMismatch &&
					res.error().keyPath == "ballet_prep_enabled",
				"int for bool must yield TypeMismatch" );

		constexpr std::string_view floatSchemaVer = R"({
			"schema_version": 2.0,
			"stride_speed_mps": 2.5,
			"turn_rate_rad_s": 5.0,
			"ballet_prep_enabled": true
		})";
		auto doc2 = parseConfigJson( floatSchemaVer, "type2.json" );
		expect( static_cast<bool>( doc2 ), "floatSchemaVer syntax is valid" );
		auto res2 = MotorConfig::fromConfig( doc2.value().asObject(), "type2.json" );
		expect( !res2 && res2.error().code == ConfigErrorCode::TypeMismatch,
				"float for integer schema_version must yield TypeMismatch" );
	}

	// 8. Typo / unknown key -> UnknownKey (top-level AND nested)
	{
		constexpr std::string_view typoDoc = "{\n"
											 "  \"schema_version\": 2,\n"
											 "  \"stride_speed_mps\": 2.5,\n"
											 "  \"turn_rate_rad_s\": 5.0,\n"
											 "  \"ballet_prep_enabled\": true,\n"
											 "  \"strdie_typo\": 1.0\n"
											 "}\n";
		auto doc = parseConfigJson( typoDoc, "typo.json" );
		expect( static_cast<bool>( doc ), "typoDoc syntax is valid" );
		auto res = MotorConfig::fromConfig( doc.value().asObject(), "typo.json" );
		expect( !res && res.error().code == ConfigErrorCode::UnknownKey, "typo key must yield UnknownKey" );
		expect( res.error().keyPath == "strdie_typo" && res.error().line == 6u,
				"typo key must report exact keyPath and line" );
	}

	// 9. Schema version mismatch -> SchemaVersionMismatch
	{
		constexpr std::string_view wrongVersionDoc = R"({
			"schema_version": 99,
			"stride_speed_mps": 2.5,
			"turn_rate_rad_s": 5.0,
			"ballet_prep_enabled": true
		})";
		auto doc = parseConfigJson( wrongVersionDoc, "ver.json" );
		expect( static_cast<bool>( doc ), "wrongVersionDoc syntax is valid" );
		auto res = MotorConfig::fromConfig( doc.value().asObject(), "ver.json" );
		expect( !res && res.error().code == ConfigErrorCode::SchemaVersionMismatch,
				"wrong schema_version must yield SchemaVersionMismatch" );
	}

	// 10. requireConfigOrThrow throws ConfigException on failure
	{
		bool threw = false;
		try {
			auto bad = parseConfigFile( tempRoot / "definitely_missing.json" );
			(void)requireConfigOrThrow( std::move( bad ) );
		} catch ( const ConfigException& ex ) {
			threw = ( ex.error().code == ConfigErrorCode::FileNotFound );
		}
		expect( threw, "requireConfigOrThrow must throw ConfigException on error" );
	}
}

void testMirroredPathResolution( const std::filesystem::path& tempRoot ) {
	const auto engPath = resolveEngineConfigPath( "Physics/ParallelSolver", tempRoot );
	expect( engPath == tempRoot / "Engine" / "Config" / "Physics" / "parallel_solver_config.json",
			"resolveEngineConfigPath mismatch" );

	const auto gamePath = resolveGameConfigPath( "Characters/NellMotor", tempRoot );
	expect( gamePath == tempRoot / "Game" / "Config" / "Characters" / "nell_motor_config.json",
			"resolveGameConfigPath mismatch" );

	expect( resolveEngineConfigPath( "Render/CheckerboardTAA", tempRoot ).filename() ==
				"checkerboard_taa_config.json",
			"acronym snake_case mismatch for CheckerboardTAA" );
	expect( resolveEngineConfigPath( "Physics/QBVH4", tempRoot ).filename() == "qbvh4_config.json",
			"acronym snake_case mismatch for QBVH4" );
	expect( resolveEngineConfigPath( "Physics/TerrainIK", tempRoot ).filename() == "terrain_ik_config.json",
			"acronym snake_case mismatch for TerrainIK" );

	// Environment variable ORRA_CONFIG_ROOT fallback when explicitRoot is empty
	{
		EnvRestoreGuard envGuard( "ORRA_CONFIG_ROOT" );
		const std::filesystem::path envRoot = tempRoot / "env_root";
		::setenv( "ORRA_CONFIG_ROOT", envRoot.c_str(), 1 );
		expect( resolveEngineConfigPath( "Physics/ParallelSolver" ) ==
					envRoot / "Engine" / "Config" / "Physics" / "parallel_solver_config.json",
				"ORRA_CONFIG_ROOT env override must resolve engine path" );
		expect( resolveGameConfigPath( "Characters/NellMotor" ) ==
					envRoot / "Game" / "Config" / "Characters" / "nell_motor_config.json",
				"ORRA_CONFIG_ROOT env override must resolve game path" );
		// Explicit root still wins over ORRA_CONFIG_ROOT
		expect( resolveEngineConfigPath( "Physics/ParallelSolver", tempRoot ) == engPath,
				"explicit root must take precedence over ORRA_CONFIG_ROOT" );
	}

	// Path traversal must fail loudly
	{
		bool rejected = false;
		try {
			(void)resolveEngineConfigPath( "../Escape/Bad", tempRoot );
		} catch ( const ConfigException& ) {
			rejected = true;
		}
		expect( rejected, "path traversal in module path must be rejected" );
	}

	// End-to-end loadEngine & loadGame from mirrored files on disk
	writeTextFileAtomic( engPath, kValidSolverJson );
	writeTextFileAtomic( gamePath, R"({
		"schema_version": 2,
		"stride_speed_mps": 1.65,
		"turn_rate_rad_s": 8.5,
		"ballet_prep_enabled": true
	})" );

	ConfigRegistry registry( tempRoot );
	auto engLoaded = registry.loadEngine<SolverConfig>( "Physics/ParallelSolver" );
	expect( static_cast<bool>( engLoaded ), "loadEngine must succeed for valid mirrored file" );
	auto gameLoaded = registry.loadGame<MotorConfig>( "Characters/NellMotor" );
	expect( static_cast<bool>( gameLoaded ), "loadGame must succeed for valid mirrored file" );

	expect( registry.get<SolverConfig>().velocityIterations == 10, "typed get<SolverConfig> mismatch" );
	expect( std::abs( registry.get<MotorConfig>().strideSpeedMps - 1.65f ) < 1e-5f,
			"typed get<MotorConfig> mismatch" );
	expect( registry.get<MotorConfig>( "Game/Characters/NellMotor" ).balletPrepEnabled,
			"named get<MotorConfig> mismatch" );
}

void testHotReloadSuccessAndFailure( const std::filesystem::path& tempRoot ) {
	const std::filesystem::path motorPath = resolveGameConfigPath( "Characters/NellMotorHotReload", tempRoot );
	writeTextFileAtomic( motorPath, R"({
		"schema_version": 2,
		"stride_speed_mps": 1.8,
		"turn_rate_rad_s": 6.0,
		"ballet_prep_enabled": true
	})" );

	ConfigRegistry registry( tempRoot );
	auto loaded = registry.loadGame<MotorConfig>( "Characters/NellMotorHotReload" );
	expect( static_cast<bool>( loaded ), "initial hot-reload fixture load must succeed" );

	constexpr std::string_view kKey = "Game/Characters/NellMotorHotReload";
	expect( registry.generation() == 1u && registry.keyGeneration( kKey ) == 1u,
			"initial generation must be 1" );

	// Hold a reference to gen 1 POD to verify retirement keeps it valid after swap.
	const MotorConfig& gen1Ref = registry.get<MotorConfig>( kKey );
	expect( std::abs( gen1Ref.strideSpeedMps - 1.8f ) < 1e-5f, "gen1 value mismatch" );

	// Unchanged file must report ReloadStatus::Unchanged
	auto unchanged = registry.reloadIfModified( kKey );
	expect( static_cast<bool>( unchanged ) && unchanged.value() == ReloadStatus::Unchanged,
			"unmodified file must report Unchanged" );
	expect( registry.generation() == 1u, "unchanged reload must not increment generation" );

	// Valid modification -> atomic swap + generation increment
	writeTextFileAtomic( motorPath, R"({
		"schema_version": 2,
		"stride_speed_mps": 3.25,
		"turn_rate_rad_s": 11.5,
		"ballet_prep_enabled": false
	})" );
	auto reloaded = registry.reloadIfModified( kKey );
	expect( static_cast<bool>( reloaded ) && reloaded.value() == ReloadStatus::Reloaded,
			"modified valid config must report Reloaded" );
	expect( registry.generation() == 2u && registry.keyGeneration( kKey ) == 2u,
			"generation must increment to 2" );

	const MotorConfig& gen2Ref = registry.get<MotorConfig>( kKey );
	expect( std::abs( gen2Ref.strideSpeedMps - 3.25f ) < 1e-5f && !gen2Ref.balletPrepEnabled,
			"gen2 values must be active" );
	expect( std::abs( gen1Ref.strideSpeedMps - 1.8f ) < 1e-5f, "retired gen1 POD must remain intact" );

	// Malformed syntax edit -> returns ConfigError, keeps gen 2 POD untouched!
	writeTextFileAtomic( motorPath, "{ \"schema_version\": 2, \"stride_speed_mps\": broken }" );
	auto badSyntaxReload = registry.reloadIfModified( kKey );
	expect( !badSyntaxReload && badSyntaxReload.error().code == ConfigErrorCode::ParseError,
			"malformed edit must fail with ParseError" );
	expect( registry.generation() == 2u && registry.keyGeneration( kKey ) == 2u,
			"failed reload must not increment generation" );
	expect( std::abs( registry.get<MotorConfig>( kKey ).strideSpeedMps - 3.25f ) < 1e-5f,
			"failed reload must keep previous valid POD untouched" );

	// Out-of-range schema violation edit -> returns RangeViolation, keeps gen 2 POD untouched!
	writeTextFileAtomic( motorPath, R"({
		"schema_version": 2,
		"stride_speed_mps": 999.0,
		"turn_rate_rad_s": 11.5,
		"ballet_prep_enabled": false
	})" );
	auto badRangeReload = registry.reloadIfModified( kKey );
	expect( !badRangeReload && badRangeReload.error().code == ConfigErrorCode::RangeViolation,
			"out-of-range edit must fail with RangeViolation" );
	expect( registry.generation() == 2u, "schema-invalid reload must preserve generation 2" );
	expect( std::abs( registry.get<MotorConfig>( kKey ).strideSpeedMps - 3.25f ) < 1e-5f,
			"schema-invalid reload must preserve previous valid POD" );

	// Fix file -> next reload succeeds and advances to gen 3
	writeTextFileAtomic( motorPath, R"({
		"schema_version": 2,
		"stride_speed_mps": 2.75,
		"turn_rate_rad_s": 9.25,
		"ballet_prep_enabled": true
	})" );
	auto recovered = registry.reloadIfModified( kKey );
	expect( static_cast<bool>( recovered ) && recovered.value() == ReloadStatus::Reloaded,
			"repaired config must reload cleanly" );
	expect( registry.generation() == 3u && registry.keyGeneration( kKey ) == 3u,
			"generation must advance to 3" );
	expect( std::abs( registry.get<MotorConfig>( kKey ).strideSpeedMps - 2.75f ) < 1e-5f &&
				registry.get<MotorConfig>( kKey ).balletPrepEnabled,
			"recovered gen3 values must be active" );
}

void testHotPathZeroAllocationAndAlignment() {
	ConfigRegistry registry;
	// Intentionally long key (> 48 chars) to defeat SSO and prove zero heap allocs on lookup!
	constexpr std::string_view kLongKey =
		"Engine/Physics/Subsystems/ParallelSolver/ExtremelyLongNonSsoHotPathConfigKey";

	auto loaded = registry.loadFromMemory<SolverConfig>( kLongKey, kValidSolverJson, "hotpath_config.json" );
	expect( static_cast<bool>( loaded ), "in-memory load must succeed" );

	// Verify 128-byte Apple Silicon cache-line alignment of stored POD box.
	const SolverConfig& alignedRef = registry.get<SolverConfig>();
	expect( ( reinterpret_cast<std::uintptr_t>( &alignedRef ) % kConfigCacheLineBytes ) == 0u,
			"stored config POD must be 128-byte cache-line aligned" );

	// Pure fx::Effect integration check
	const auto effResult =
		readConfigEffect<SolverConfig>( std::string( kLongKey ) ).run( ConfigService{ &registry } );
	expect( static_cast<bool>( effResult ) && effResult.value().velocityIterations == 10,
			"readConfigEffect must compose with fx::Effect" );

	// Hot-path zero-allocation proof across 100,000 typed + 100,000 named lookups!
	volatile float sink = 0.f;
	const uint64_t allocsBefore = gNewCalls;
	for ( int i = 0; i < 100000; ++i ) {
		const SolverConfig& byType = registry.get<SolverConfig>();
		const SolverConfig& byKey = registry.get<SolverConfig>( kLongKey );
		sink = sink + byType.gravityCmS2 + byKey.contact.baumgarteBias;
	}
	const uint64_t allocsDuring = gNewCalls - allocsBefore;
	expect( allocsDuring == 0u, "hot-path ConfigRegistry::get<T>() must perform ZERO heap allocations" );
	expect( sink > 0.f, "sink sanity check" );
}

void testRealEngineMirroredConfigs() {
	EnvRestoreGuard rootEnvGuard( "ORRA_CONFIG_ROOT" );
	EnvRestoreGuard ovEnvGuard( "ORRA_CONFIG_OVERRIDES" );
	::unsetenv( "ORRA_CONFIG_ROOT" );
	::unsetenv( "ORRA_CONFIG_OVERRIDES" );

	ConfigRegistry registry;

	auto engineCfgRes = registry.loadEngine<engine::core::EngineConfig>( "Core/Engine" );
	expect( static_cast<bool>( engineCfgRes ), "real Engine/Config/Core/engine_config.json must load cleanly" );
	const engine::core::EngineConfig engineDefaults{};
	const auto& loadedEngine = registry.get<engine::core::EngineConfig>( "Engine/Core/Engine" );
	expect( loadedEngine.streamingHeapBytes == engineDefaults.streamingHeapBytes &&
				loadedEngine.enableParallel == engineDefaults.enableParallel &&
				loadedEngine.defragCopyBudgetBytes == engineDefaults.defragCopyBudgetBytes &&
				loadedEngine.physicsRigidHz == engineDefaults.physicsRigidHz &&
				loadedEngine.combatHz == engineDefaults.combatHz &&
				loadedEngine.animationIkHz == engineDefaults.animationIkHz &&
				loadedEngine.animationIkHz == 120u &&
				engine::core::EngineFramePlan::kAnimationIkHz.numerator == 120u &&
				engine::core::EngineFramePlan::kAnimationIkHz.denominator == 1u &&
				loadedEngine.visibilityPlacementHz == engineDefaults.visibilityPlacementHz &&
				loadedEngine.fluidGasHz == engineDefaults.fluidGasHz &&
				loadedEngine.htnAiHz == engineDefaults.htnAiHz &&
				loadedEngine.environmentWeatherHz == engineDefaults.environmentWeatherHz &&
				loadedEngine.streamingDefragHz == engineDefaults.streamingDefragHz,
			"loaded EngineConfig must match C++ defaults 1-to-1 (including 120 Hz animation_ik_hz)" );

	// Prove 1-arg DecimaEngineHost::advanceFrame(dt) honors configured defragCopyBudgetBytes
	// while explicit 2-arg advanceFrame(dt, budget) remains backwards-compatible!
	{
		engine::core::EngineConfig cfgZero = loadedEngine;
		cfgZero.streamingHeapBytes = 256u * 1024u;
		cfgZero.defragCopyBudgetBytes = 0u;
		engine::core::DecimaEngineHost hostZero( cfgZero );
		const auto z0 = hostZero.heap().allocate( 4096u, 16u );
		const auto z1 = hostZero.heap().allocate( 4096u, 16u );
		expect( hostZero.heap().free( z0 ), "free z0" );
		const void* beforeZero = hostZero.heap().resolve( z1 );
		(void)hostZero.advanceFrame( 1.0 / 60.0 );
		expect( hostZero.heap().resolve( z1 ) == beforeZero,
				"1-arg advanceFrame(dt) must honor defragCopyBudgetBytes == 0 from EngineConfig" );
		(void)hostZero.advanceFrame( 1.0 / 60.0, 64u * 1024u );
		expect( hostZero.heap().resolve( z1 ) < beforeZero,
				"explicit 2-arg advanceFrame(dt, budget) must still compact heap" );

		engine::core::EngineConfig cfgActive = loadedEngine;
		cfgActive.streamingHeapBytes = 256u * 1024u;
		cfgActive.defragCopyBudgetBytes = 64u * 1024u;
		engine::core::DecimaEngineHost hostActive( cfgActive );
		const auto a0 = hostActive.heap().allocate( 4096u, 16u );
		const auto a1 = hostActive.heap().allocate( 4096u, 16u );
		expect( hostActive.heap().free( a0 ), "free a0" );
		const void* beforeActive = hostActive.heap().resolve( a1 );
		(void)hostActive.advanceFrame( 1.0 / 60.0 );
		expect( hostActive.heap().resolve( a1 ) < beforeActive,
				"1-arg advanceFrame(dt) must apply non-zero defragCopyBudgetBytes from EngineConfig" );
	}

	// Load and verify every Core mirrored base-default config file 1-to-1 with C++ defaults.
	auto ebRes = engine::events::EventBusConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( ebRes ), "real Engine/Config/Core/event_bus_config.json must load cleanly" );
	const engine::events::EventBusConfig ebDefaults{};
	const auto& ebCfg = *ebRes.value();
	expect( ebCfg.defaultRingCapacity == ebDefaults.defaultRingCapacity &&
				ebCfg.maxWakeDomains == ebDefaults.maxWakeDomains &&
				ebCfg.maxConcurrentProducers == ebDefaults.maxConcurrentProducers &&
				ebCfg.stagingChunkBytes == ebDefaults.stagingChunkBytes &&
				ebCfg.overflowSlabChunks == ebDefaults.overflowSlabChunks &&
				ebCfg.maxOverflowSlabs == ebDefaults.maxOverflowSlabs &&
				ebCfg.minBaseStagingChunks == ebDefaults.minBaseStagingChunks &&
				ebCfg.extraBaseStagingChunks == ebDefaults.extraBaseStagingChunks &&
				ebCfg.defaultOverflowPolicy == ebDefaults.defaultOverflowPolicy,
			"loaded EventBusConfig must match C++ defaults 1-to-1" );

	auto schedRes = engine::tick::SystemSchedulerConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( schedRes ),
			"real Engine/Config/Core/system_scheduler_config.json must load cleanly" );
	const engine::tick::SystemSchedulerConfig schedDefaults{};
	const auto& schedCfg = *schedRes.value();
	expect( schedCfg.allowParallel == schedDefaults.allowParallel &&
				schedCfg.measureCpuTelemetry == schedDefaults.measureCpuTelemetry &&
				std::abs( schedCfg.ewmaAlpha - schedDefaults.ewmaAlpha ) < 1e-12 &&
				schedCfg.inputControlHz == schedDefaults.inputControlHz &&
				schedCfg.rigidPhysicsHz == schedDefaults.rigidPhysicsHz &&
				schedCfg.rigidPhysicsSubsteps == schedDefaults.rigidPhysicsSubsteps &&
				schedCfg.animationIkHz == schedDefaults.animationIkHz &&
				schedCfg.fluidSimulationHz == schedDefaults.fluidSimulationHz &&
				schedCfg.audioHapticsHz == schedDefaults.audioHapticsHz &&
				schedCfg.gasAtmosphereHz == schedDefaults.gasAtmosphereHz &&
				schedCfg.aiHtnPlanningHz == schedDefaults.aiHtnPlanningHz &&
				schedCfg.proceduralStreamingHz == schedDefaults.proceduralStreamingHz &&
				schedCfg.weatherCloudsHz == schedDefaults.weatherCloudsHz &&
				schedCfg.thermalTransferHz == schedDefaults.thermalTransferHz &&
				schedCfg.defaultMaxCatchUpSteps == schedDefaults.defaultMaxCatchUpSteps &&
				schedCfg.maxCausalIterations == schedDefaults.maxCausalIterations &&
				schedCfg.maxDomains == schedDefaults.maxDomains,
			"loaded SystemSchedulerConfig must match C++ defaults 1-to-1" );

	auto tileRes = SpatialRingConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( tileRes ),
			"real Engine/Config/Core/static_tile_blob_config.json must load cleanly" );
	const SpatialRingConfig tileDefaults{};
	const auto& tileCfg = *tileRes.value();
	expect( tileCfg.lod0Radius == tileDefaults.lod0Radius && tileCfg.lod1Radius == tileDefaults.lod1Radius &&
				tileCfg.lod2Radius == tileDefaults.lod2Radius &&
				tileCfg.maxCommitsPerFrame == tileDefaults.maxCommitsPerFrame &&
				tileCfg.defragBudgetPerFrame == tileDefaults.defragBudgetPerFrame,
			"loaded SpatialRingConfig must match C++ defaults 1-to-1" );

	auto acrRes = AllCoreRuntimeConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( acrRes ),
			"real Engine/Config/Core/all_core_runtime_config.json must load cleanly" );
	const AllCoreRuntimeConfig acrDefaults{};
	const auto& acrCfg = *acrRes.value();
	expect( acrCfg.workerSpinUs == acrDefaults.workerSpinUs && acrCfg.joinSpinUs == acrDefaults.joinSpinUs &&
				acrCfg.barrierSpinUs == acrDefaults.barrierSpinUs &&
				acrCfg.maxTeamThreads == acrDefaults.maxTeamThreads &&
				acrCfg.dynamicChunkDivisorPerWorker == acrDefaults.dynamicChunkDivisorPerWorker &&
				acrCfg.defaultExecutionTier == acrDefaults.defaultExecutionTier,
			"loaded AllCoreRuntimeConfig must match C++ defaults 1-to-1" );

	auto jobsRes = engine::jobs::JobsConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( jobsRes ), "real Engine/Config/Core/jobs_config.json must load cleanly" );
	const engine::jobs::JobsConfig jobsDefaults{};
	const auto& jobsCfg = *jobsRes.value();
	expect( jobsCfg.defaultThreadCount == jobsDefaults.defaultThreadCount &&
				jobsCfg.maxWorkerThreads == jobsDefaults.maxWorkerThreads &&
				jobsCfg.localDequeCapacity == jobsDefaults.localDequeCapacity &&
				jobsCfg.injectorQueueCapacity == jobsDefaults.injectorQueueCapacity &&
				jobsCfg.workerSpinUs == jobsDefaults.workerSpinUs &&
				jobsCfg.waitSpinUs == jobsDefaults.waitSpinUs &&
				jobsCfg.workerWaitTimeoutUs == jobsDefaults.workerWaitTimeoutUs &&
				jobsCfg.superClusterSliceMultiplier == jobsDefaults.superClusterSliceMultiplier,
			"loaded JobsConfig must match C++ defaults 1-to-1" );

	auto memRes = MemoryConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( memRes ), "real Engine/Config/Core/memory_config.json must load cleanly" );
	const MemoryConfig memDefaults{};
	const auto& memCfg = *memRes.value();
	expect( memCfg.defaultArenaCapacityBytes == memDefaults.defaultArenaCapacityBytes &&
				memCfg.defaultRelocatableHeapBytes == memDefaults.defaultRelocatableHeapBytes &&
				memCfg.maxAllocationAlignmentBytes == memDefaults.maxAllocationAlignmentBytes &&
				memCfg.initialHeapSlotReserve == memDefaults.initialHeapSlotReserve &&
				memCfg.initialHeapSpanReserve == memDefaults.initialHeapSpanReserve &&
				memCfg.tlsfExactBinProbes == memDefaults.tlsfExactBinProbes &&
				memCfg.defaultStreamBlockBytes == memDefaults.defaultStreamBlockBytes,
			"loaded MemoryConfig must match C++ defaults 1-to-1" );

	auto entRes = engine::ecs::EntityConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( entRes ), "real Engine/Config/Core/entity_config.json must load cleanly" );
	const engine::ecs::EntityConfig entDefaults{};
	const auto& entCfg = *entRes.value();
	expect( entCfg.initialEntityCapacity == entDefaults.initialEntityCapacity &&
				entCfg.initialComponentPoolCapacity == entDefaults.initialComponentPoolCapacity &&
				entCfg.initialBindingsCapacity == entDefaults.initialBindingsCapacity &&
				entCfg.initialMessageHandlerCapacity == entDefaults.initialMessageHandlerCapacity &&
				entCfg.revisionBatchSize == entDefaults.revisionBatchSize,
			"loaded EntityConfig must match C++ defaults 1-to-1" );

	auto sceneRes = SceneConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( sceneRes ), "real Engine/Config/Core/scene_config.json must load cleanly" );
	const SceneConfig sceneDefaults{};
	const auto& sceneCfg = *sceneRes.value();
	expect( sceneCfg.initialMeshVertexCapacity == sceneDefaults.initialMeshVertexCapacity &&
				sceneCfg.initialMeshIndexCapacity == sceneDefaults.initialMeshIndexCapacity &&
				sceneCfg.maxVerticesPerMesh == sceneDefaults.maxVerticesPerMesh &&
				sceneCfg.maxIndicesPerMesh == sceneDefaults.maxIndicesPerMesh,
			"loaded SceneConfig must match C++ defaults 1-to-1" );

	auto streamCfgRes =
		registry.loadEngine<engine::streaming::ResourceStreamEngineConfig>( "Streaming/ResourceStreamEngine" );
	expect( static_cast<bool>( streamCfgRes ),
			"real Engine/Config/Streaming/resource_stream_engine_config.json must load cleanly" );
	const engine::streaming::ResourceStreamEngineConfig streamDefaults{};
	const auto& loadedStream =
		registry.get<engine::streaming::ResourceStreamEngineConfig>( "Engine/Streaming/ResourceStreamEngine" );
	expect( loadedStream.assetHeapBytes == streamDefaults.assetHeapBytes &&
				loadedStream.decodeScratchBytes == streamDefaults.decodeScratchBytes &&
				loadedStream.maxResidentAssets == streamDefaults.maxResidentAssets &&
				loadedStream.maxZones == streamDefaults.maxZones &&
				std::abs( loadedStream.defaultLoadRadiusCm - streamDefaults.defaultLoadRadiusCm ) < 1e-4f &&
				std::abs( loadedStream.hysteresisBandCm - streamDefaults.hysteresisBandCm ) < 1e-4f &&
				std::abs( loadedStream.predictionLeadSec - streamDefaults.predictionLeadSec ) < 1e-5f &&
				loadedStream.minZoneResidencyFrames == streamDefaults.minZoneResidencyFrames &&
				loadedStream.verifyCrcOnMount == streamDefaults.verifyCrcOnMount &&
				loadedStream.eventSourceDomain == streamDefaults.eventSourceDomain &&
				loadedStream.textureConfig.maxTextures == streamDefaults.textureConfig.maxTextures &&
				loadedStream.textureConfig.highMipPoolBytes == streamDefaults.textureConfig.highMipPoolBytes &&
				loadedStream.shaderConfig.maxConcurrentCompiles ==
					streamDefaults.shaderConfig.maxConcurrentCompiles &&
				loadedStream.defaultFrameBudget.maxAssetMountsPerFrame ==
					streamDefaults.defaultFrameBudget.maxAssetMountsPerFrame,
			"loaded ResourceStreamEngineConfig must match C++ defaults 1-to-1" );

	// Zero-allocation hot lookup proof on real engine config PODs.
	const uint64_t allocsBefore = gNewCalls;
	volatile uint64_t acc = 0u;
	for ( int i = 0; i < 10000; ++i ) {
		acc = acc + registry.get<engine::core::EngineConfig>().streamingHeapBytes +
			  registry.get<engine::events::EventBusConfig>().defaultRingCapacity +
			  registry.get<engine::tick::SystemSchedulerConfig>().maxCausalIterations +
			  registry.get<engine::streaming::ResourceStreamEngineConfig>().assetHeapBytes;
	}
	expect( gNewCalls - allocsBefore == 0u, "real engine config hot lookups must do 0 heap allocations" );
	expect( acc > 0u, "real engine config accumulator sanity check" );
}

struct GenerousLimitsSchema {
	uint32_t uVal = 0u;
	int32_t iVal = 0;
	int64_t i64Val = 0;
	size_t szVal = 0u;
	uint32_t pow2Val = 0u;
	float fVal = 0.f;
	double dVal = 0.0;

	static ConfigResult<GenerousLimitsSchema> fromConfig( const ConfigObject& obj, std::string_view filePath ) {
		ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		GenerousLimitsSchema out{};
		out.uVal = r.requireUintAtLeast( "u_val", 1u );
		out.iVal = r.requireIntAtLeast( "i_val", -10 );
		out.i64Val = r.requireInt64AtLeast( "i64_val", 0 );
		out.szVal = r.requireSizeAtLeast( "sz_val", 16u );
		out.pow2Val = r.requirePowerOfTwoUint( "pow2_val", 2u );
		out.fVal = r.requireFloatAtLeast( "f_val", 0.f );
		out.dVal = r.requireDoubleAtLeast( "d_val", 0.0 );
		if ( auto st = r.finishStrict(); !st )
			return configErr<GenerousLimitsSchema>( std::move( st ).error() );
		return configOk<GenerousLimitsSchema>( std::move( out ) );
	}
};

void testDeepMergeAndPartialOverrides() {
	auto baseDoc = parseConfigJson( kValidSolverJson, "base_solver_config.json" );
	expect( static_cast<bool>( baseDoc ), "base solver JSON must parse" );

	// 1. Single-key top-level partial patch (no schema_version -> inherited from base).
	{
		auto patchDoc = parseConfigJson( R"({"max_bodies": 524288})", "user_patch.json" );
		expect( static_cast<bool>( patchDoc ), "single-key patch must parse" );
		auto merged =
			mergeConfigObject( baseDoc.value().asObject(), patchDoc.value().asObject(), "user_patch.json" );
		expect( static_cast<bool>( merged ), "single-key merge must succeed" );
		auto cfgRes = SolverConfig::fromConfig( merged.value(), "base_solver_config.json" );
		expect( static_cast<bool>( cfgRes ), "merged SolverConfig must validate cleanly" );
		const auto& cfg = cfgRes.value();
		expect( cfg.schemaVersion == 1u && cfg.maxBodies == 524288u,
				"overridden max_bodies and inherited schema_version must match" );
		expect( cfg.velocityIterations == 10 && cfg.warmStart &&
					std::abs( cfg.gravityCmS2 - 980.665f ) < 1e-3f &&
					std::abs( cfg.contact.baumgarteBias - 0.2f ) < 1e-6f && cfg.layers.size() == 2u,
				"all non-overridden base defaults must remain intact" );
	}

	// 2. Deep nested object partial patch preserves untouched sibling keys inside nested objects.
	{
		auto patchDoc =
			parseConfigJson( R"({"contact": {"max_manifold_points": 8}})", "nested_contact_patch.json" );
		expect( static_cast<bool>( patchDoc ), "nested partial patch must parse" );
		auto merged = mergeConfigObject( baseDoc.value().asObject(), patchDoc.value().asObject(),
										 "nested_contact_patch.json" );
		expect( static_cast<bool>( merged ), "nested merge must succeed" );
		auto cfgRes = SolverConfig::fromConfig( merged.value(), "base_solver_config.json" );
		expect( static_cast<bool>( cfgRes ), "nested merged SolverConfig must validate cleanly" );
		const auto& cfg = cfgRes.value();
		expect( cfg.contact.maxManifoldPoints == 8 && std::abs( cfg.contact.baumgarteBias - 0.2f ) < 1e-6f &&
					std::abs( cfg.contact.slopCm - 0.05f ) < 1e-6f && cfg.maxBodies == 16384u,
				"nested partial override must change only the specified nested field" );
	}

	// 3. Matching schema_version in partial patch succeeds; mismatched fails loudly with SchemaVersionMismatch.
	{
		auto okVerPatch = parseConfigJson( R"({"schema_version": 1, "velocity_iterations": 32})", "v1.json" );
		expect( static_cast<bool>( okVerPatch ), "v1 patch must parse" );
		auto mergedOk =
			mergeConfigObject( baseDoc.value().asObject(), okVerPatch.value().asObject(), "v1.json" );
		expect( static_cast<bool>( mergedOk ), "matching schema_version patch must merge cleanly" );
		auto cfgOk = SolverConfig::fromConfig( mergedOk.value(), "base_solver_config.json" );
		expect( static_cast<bool>( cfgOk ) && cfgOk.value().velocityIterations == 32,
				"matching schema_version patch must apply" );

		auto badVerPatch =
			parseConfigJson( R"({"schema_version": 99, "velocity_iterations": 32})", "v99.json" );
		expect( static_cast<bool>( badVerPatch ), "v99 patch syntax is valid" );
		auto mergedBad =
			mergeConfigObject( baseDoc.value().asObject(), badVerPatch.value().asObject(), "v99.json" );
		expect( !mergedBad && mergedBad.error().code == ConfigErrorCode::SchemaVersionMismatch &&
					mergedBad.error().filePath == "v99.json",
				"mismatched schema_version in partial patch must fail loudly with overlay file attribution" );

		auto floatVerPatch = parseConfigJson( R"({"schema_version": 1.0})", "vfloat.json" );
		expect( static_cast<bool>( floatVerPatch ), "float schema_version syntax is valid" );
		auto mergedFloat =
			mergeConfigObject( baseDoc.value().asObject(), floatVerPatch.value().asObject(), "vfloat.json" );
		expect( !mergedFloat && mergedFloat.error().code == ConfigErrorCode::TypeMismatch,
				"non-integer schema_version in partial patch must yield TypeMismatch" );
	}

	// 4. Strict typo detection in partial overlays (top-level AND nested) attributes error to overlay file.
	{
		auto topTypo = parseConfigJson( R"({"max_bodiez": 4096})", "top_typo_patch.json" );
		expect( static_cast<bool>( topTypo ), "topTypo syntax is valid" );
		auto merged =
			mergeConfigObject( baseDoc.value().asObject(), topTypo.value().asObject(), "top_typo_patch.json" );
		expect( static_cast<bool>( merged ), "merge preserves unknown keys for finishStrict validation" );
		auto res = SolverConfig::fromConfig( merged.value(), "base_solver_config.json" );
		expect( !res && res.error().code == ConfigErrorCode::UnknownKey &&
					res.error().keyPath == "max_bodiez" && res.error().filePath == "top_typo_patch.json",
				"top-level typo in partial override must fail with UnknownKey + overlay provenance" );

		auto nestedTypo = parseConfigJson( R"({"contact": {"slop_typo": 0.1}})", "nested_typo_patch.json" );
		expect( static_cast<bool>( nestedTypo ), "nestedTypo syntax is valid" );
		auto mergedNested = mergeConfigObject( baseDoc.value().asObject(), nestedTypo.value().asObject(),
											   "nested_typo_patch.json" );
		expect( static_cast<bool>( mergedNested ), "nested merge preserves unknown keys for finishStrict" );
		auto resNested = SolverConfig::fromConfig( mergedNested.value(), "base_solver_config.json" );
		expect(
			!resNested && resNested.error().code == ConfigErrorCode::UnknownKey &&
				resNested.error().keyPath == "contact.slop_typo" &&
				resNested.error().filePath == "nested_typo_patch.json",
			"nested typo in partial override must fail with UnknownKey + nested keyPath + overlay provenance" );
	}

	// 5. Range violation in partial overlay attributes error to overlay file.
	{
		auto badRange = parseConfigJson( R"({"velocity_iterations": 999})", "range_patch.json" );
		auto merged =
			mergeConfigObject( baseDoc.value().asObject(), badRange.value().asObject(), "range_patch.json" );
		expect( static_cast<bool>( merged ), "range patch merges cleanly" );
		auto res = SolverConfig::fromConfig( merged.value(), "base_solver_config.json" );
		expect( !res && res.error().code == ConfigErrorCode::RangeViolation &&
					res.error().keyPath == "velocity_iterations" && res.error().filePath == "range_patch.json",
				"range violation in overlay must attribute error to overlay file" );
	}

	// 6. Generous ConfigReader helpers (`require*AtLeast`, `requirePowerOfTwoUint`) allow large values
	//    and still reject invalid lower bounds or non-powers-of-two.
	{
		constexpr std::string_view kGenerousJson = R"({
			"schema_version": 1,
			"u_val": 10000000,
			"i_val": 500000,
			"i64_val": 1099511627776,
			"sz_val": 4294967296,
			"pow2_val": 65536,
			"f_val": 125000.5,
			"d_val": 1e12
		})";
		auto doc = parseConfigJson( kGenerousJson, "generous.json" );
		expect( static_cast<bool>( doc ), "generous JSON must parse" );
		auto res = GenerousLimitsSchema::fromConfig( doc.value().asObject(), "generous.json" );
		expect( static_cast<bool>( res ) && res.value().uVal == 10000000u && res.value().pow2Val == 65536u &&
					res.value().szVal == 4294967296ull,
				"generous ConfigReader helpers must accept large valid values without artificial caps" );

		constexpr std::string_view kBadPow2Json = R"({
			"schema_version": 1,
			"u_val": 10,
			"i_val": 1,
			"i64_val": 1,
			"sz_val": 64,
			"pow2_val": 300,
			"f_val": 1.0,
			"d_val": 1.0
		})";
		auto docBadPow2 = parseConfigJson( kBadPow2Json, "bad_pow2.json" );
		auto resBadPow2 = GenerousLimitsSchema::fromConfig( docBadPow2.value().asObject(), "bad_pow2.json" );
		expect( !resBadPow2 && resBadPow2.error().code == ConfigErrorCode::RangeViolation &&
					resBadPow2.error().keyPath == "pow2_val",
				"requirePowerOfTwoUint must reject non-power-of-two values loudly" );
	}
}

void testMultiLayerOverridePrecedenceAndHotReload( const std::filesystem::path& tempRoot ) {
	EnvRestoreGuard ovEnvGuard( "ORRA_CONFIG_OVERRIDES" );

	const std::filesystem::path basePath = resolveEngineConfigPath( "Physics/OverrideDemo", tempRoot );
	writeTextFileAtomic( basePath, kValidSolverJson );

	const std::filesystem::path envDir1 = tempRoot / "env_overrides_1";
	const std::filesystem::path envDir2 = tempRoot / "env_overrides_2";
	const std::filesystem::path rootDir1 = tempRoot / "registered_overrides_1";
	const std::filesystem::path rootDir2 = tempRoot / "registered_overrides_2";

	// Layer 3a (ORRA_CONFIG_OVERRIDES[0]): flat <Subdir>/<snake>_config.json
	writeTextFileAtomic( envDir1 / "Physics" / "override_demo_config.json", R"({
		"max_bodies": 32768,
		"velocity_iterations": 12,
		"contact": {
			"baumgarte_bias": 0.35
		}
	})" );

	// Layer 3b (ORRA_CONFIG_OVERRIDES[1]): mirrored Engine/Config/<Subdir>/<snake>_config.json (beats 3a)
	writeTextFileAtomic( envDir2 / "Engine" / "Config" / "Physics" / "override_demo_config.json", R"({
		"velocity_iterations": 16,
		"contact": {
			"slop_cm": 0.08
		}
	})" );

	// Layer 2a (addOverrideSearchRoot[0]): flat layout (beats ORRA_CONFIG_OVERRIDES)
	const std::filesystem::path root1File = rootDir1 / "Physics" / "override_demo_config.json";
	writeTextFileAtomic( root1File, R"({
		"velocity_iterations": 20
	})" );

	// Layer 2b (addOverrideSearchRoot[1]): <Domain>/<Subdir>/<snake>_config.json layout (beats 2a)
	writeTextFileAtomic( rootDir2 / "Engine" / "Physics" / "override_demo_config.json", R"({
		"gravity_cm_s2": 1200.0
	})" );

	const std::string envVal = envDir1.string() + ":" + envDir2.string();
	::setenv( "ORRA_CONFIG_OVERRIDES", envVal.c_str(), 1 );

	ConfigRegistry registry( tempRoot );
	registry.addOverrideSearchRoot( rootDir1 );
	registry.addOverrideSearchRoot( rootDir2 );
	expect( registry.overrideSearchRoots().size() == 2u, "overrideSearchRoots count mismatch" );

	auto loaded = registry.loadEngine<SolverConfig>( "Physics/OverrideDemo" );
	expect( static_cast<bool>( loaded ), "multi-layer overridden engine config must load cleanly" );
	{
		const SolverConfig& c = *loaded.value();
		expect( std::abs( c.gravityCmS2 - 1200.0f ) < 1e-3f, "rootDir2 must override gravity_cm_s2" );
		expect( c.velocityIterations == 20, "rootDir1 must override envDir2 & envDir1 velocity_iterations" );
		expect( c.maxBodies == 32768u, "envDir1 must override base max_bodies" );
		expect( std::abs( c.contact.baumgarteBias - 0.35f ) < 1e-6f,
				"envDir1 must override nested contact.baumgarte_bias" );
		expect( std::abs( c.contact.slopCm - 0.08f ) < 1e-6f, "envDir2 must override nested contact.slop_cm" );
		expect( c.contact.maxManifoldPoints == 4,
				"untouched nested contact.max_manifold_points must come from base" );
		expect( c.warmStart && c.layers.size() == 2u, "untouched base fields must be preserved" );
	}

	constexpr std::string_view kKey = "Engine/Physics/OverrideDemo";
	auto unchanged = registry.reloadIfModified( kKey );
	expect( static_cast<bool>( unchanged ) && unchanged.value() == ReloadStatus::Unchanged,
			"unmodified multi-layer config must report Unchanged" );

	// Layer 1 (highest precedence): programmatic runtime JSON patch!
	registry.setEngineOverrideJson( "Physics/OverrideDemo", R"({
		"velocity_iterations": 24,
		"contact": { "max_manifold_points": 6 }
	})" );
	auto progReload = registry.reloadIfModified( kKey );
	expect( static_cast<bool>( progReload ) && progReload.value() == ReloadStatus::Reloaded,
			"programmatic override update must trigger ReloadStatus::Reloaded" );
	{
		const SolverConfig& c = registry.get<SolverConfig>( kKey );
		expect( c.velocityIterations == 24 && c.contact.maxManifoldPoints == 6 &&
					std::abs( c.gravityCmS2 - 1200.0f ) < 1e-3f && c.maxBodies == 32768u &&
					std::abs( c.contact.baumgarteBias - 0.35f ) < 1e-6f &&
					std::abs( c.contact.slopCm - 0.08f ) < 1e-6f,
				"programmatic override must win over directories while preserving lower layers" );
	}

	// Live hot-reload when an external override file changes on disk!
	writeTextFileAtomic( root1File, R"({
		"velocity_iterations": 20,
		"warm_start": false
	})" );
	auto fileOvReload = registry.reloadIfModified( kKey );
	expect( static_cast<bool>( fileOvReload ) && fileOvReload.value() == ReloadStatus::Reloaded,
			"edited override file on disk must trigger ReloadStatus::Reloaded" );
	expect( !registry.get<SolverConfig>( kKey ).warmStart &&
				registry.get<SolverConfig>( kKey ).velocityIterations == 24,
			"override file edit must apply while programmatic patch keeps highest precedence" );

	// Strict typo rejection in external override file on hot-reload -> keeps previous valid POD untouched!
	const uint64_t genBeforeTypo = registry.keyGeneration( kKey );
	writeTextFileAtomic( root1File, R"({
		"velocity_iterations": 20,
		"unknown_override_typo": 123
	})" );
	auto typoReload = registry.reloadIfModified( kKey );
	expect( !typoReload && typoReload.error().code == ConfigErrorCode::UnknownKey &&
				typoReload.error().keyPath == "unknown_override_typo",
			"typo in external override file must fail loudly with UnknownKey" );
	expect( registry.keyGeneration( kKey ) == genBeforeTypo && !registry.get<SolverConfig>( kKey ).warmStart,
			"failed override reload must preserve previous valid POD & generation" );

	// Repair override file and clear programmatic overrides -> falls back cleanly to directory layers!
	writeTextFileAtomic( root1File, R"({ "velocity_iterations": 20 })" );
	registry.clearProgrammaticOverrides();
	auto fallbackReload = registry.reloadIfModified( kKey );
	expect( static_cast<bool>( fallbackReload ) && fallbackReload.value() == ReloadStatus::Reloaded,
			"clearing programmatic overrides must reload cleanly" );
	expect( registry.get<SolverConfig>( kKey ).velocityIterations == 20 &&
				registry.get<SolverConfig>( kKey ).contact.maxManifoldPoints == 4 &&
				registry.get<SolverConfig>( kKey ).warmStart,
			"after clearProgrammaticOverrides, directory and base layers must take effect" );

	// Verify setGameOverrideJson + strict typo rejection on programmatic game override + clearOverrides().
	const std::filesystem::path motorPath = resolveGameConfigPath( "Characters/NellOverrideMotor", tempRoot );
	writeTextFileAtomic( motorPath, R"({
		"schema_version": 2,
		"stride_speed_mps": 1.8,
		"turn_rate_rad_s": 7.0,
		"ballet_prep_enabled": true
	})" );
	registry.setGameOverrideJson( "Characters/NellOverrideMotor", R"({ "stride_speed_mps": 4.25 })" );
	auto gameRes = registry.loadGame<MotorConfig>( "Characters/NellOverrideMotor" );
	expect( static_cast<bool>( gameRes ) && std::abs( gameRes.value()->strideSpeedMps - 4.25f ) < 1e-5f &&
				std::abs( gameRes.value()->turnRateRadS - 7.0f ) < 1e-5f && gameRes.value()->balletPrepEnabled,
			"setGameOverrideJson must patch 1 key while preserving base game defaults" );

	registry.setGameOverrideJson( "Characters/NellOverrideMotor", R"({ "stride_speed_typo": 4.25 })" );
	auto badGameRes = registry.loadGame<MotorConfig>( "Characters/NellOverrideMotor" );
	expect( !badGameRes && badGameRes.error().code == ConfigErrorCode::UnknownKey &&
				badGameRes.error().keyPath == "stride_speed_typo",
			"typo in programmatic game override must fail loudly with UnknownKey" );

	registry.clearOverrides();
	expect( registry.overrideSearchRoots().empty(), "clearOverrides must clear search roots" );
	auto cleanGameRes = registry.loadGame<MotorConfig>( "Characters/NellOverrideMotor" );
	expect( static_cast<bool>( cleanGameRes ) &&
				std::abs( cleanGameRes.value()->strideSpeedMps - 1.8f ) < 1e-5f,
			"after clearOverrides, base game defaults must load cleanly" );
}

struct HighCapOverrideEvent {
	uint32_t seq = 0u;
	float value = 0.f;
};

struct PreAllocatedTestComponent {
	float x = 0.f;
	float y = 0.f;
	float z = 0.f;
};

void testCoreCapacityOverridesBeyondDefaults() {
	EnvRestoreGuard rootEnvGuard( "ORRA_CONFIG_ROOT" );
	EnvRestoreGuard ovEnvGuard( "ORRA_CONFIG_OVERRIDES" );
	::unsetenv( "ORRA_CONFIG_ROOT" );
	::unsetenv( "ORRA_CONFIG_OVERRIDES" );

	ConfigRegistry registry;

	// 1. EventBus: override ring capacity to 4096 (16x base 256), wake domains to 128 (> old 64 cap),
	//    concurrent producers to 128 (> old 64 cap), overflow slabs to 64 (> old 16 cap).
	registry.setEngineOverrideJson( "Core/EventBus", R"({
		"default_ring_capacity": 4096,
		"max_wake_domains": 128,
		"max_concurrent_producers": 128,
		"overflow_slab_chunks": 128,
		"max_overflow_slabs": 64
	})" );
	auto ebCfgRes = engine::events::EventBusConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( ebCfgRes ), "overridden EventBusConfig must load cleanly" );
	const auto& ebCfg = *ebCfgRes.value();
	expect( ebCfg.defaultRingCapacity == 4096u && ebCfg.maxWakeDomains == 128u &&
				ebCfg.maxConcurrentProducers == 128u && ebCfg.overflowSlabChunks == 128u &&
				ebCfg.maxOverflowSlabs == 64u && ebCfg.stagingChunkBytes == 512u,
			"overridden EventBusConfig must apply patches while preserving untouched base fields" );

	engine::events::EventBus bus( ebCfg );
	bus.registerEvent<HighCapOverrideEvent>();
	expect( bus.channelCapacity<HighCapOverrideEvent>() == 4096u,
			"EventBus channel must inherit overridden 4096 ring capacity" );

	constexpr engine::events::DomainId kHighDomain = 96u;
	bus.wakeDomainOn<HighCapOverrideEvent>( kHighDomain );
	auto cursor = bus.subscribe<HighCapOverrideEvent>();

	// Warm up thread-local lane lease once before measuring steady-state 0-allocation hot path.
	bus.publish<HighCapOverrideEvent>( 1000u, 1u, HighCapOverrideEvent{ 0u, 1.0f } );
	(void)bus.flush();
	(void)bus.drain<HighCapOverrideEvent>( cursor );

	{
		const uint64_t allocsBefore = gNewCalls;
		for ( uint32_t i = 0u; i < 4096u; ++i ) {
			auto res = bus.tryPublish<HighCapOverrideEvent>( 2000u + uint64_t( i ), 1u,
															 HighCapOverrideEvent{ i, float( i ) * 0.5f }, {},
															 uint16_t( i & 0xFFFFu ) );
			expect( static_cast<bool>( res ), "4096-event burst must fit in overridden ring with 0 overflow" );
		}
		bool wokeHighDomain = false;
		const uint32_t committed = bus.flush( [&]( engine::events::DomainId dom, engine::events::SimTimeNs ) {
			if ( dom == kHighDomain )
				wokeHighDomain = true;
		} );
		expect( committed == 4096u && wokeHighDomain,
				"flush must commit all 4096 events and wake domain 96 (> old 64 cap)" );
		const auto slice = bus.drain<HighCapOverrideEvent>( cursor );
		expect( slice.size() == 4096u && slice[0].payload.seq == 0u && slice[4095].payload.seq == 4095u,
				"drained 4096-event slice must preserve exact causal ordering" );
		expect( gNewCalls - allocsBefore == 0u,
				"overridden 4096-slot EventBus publish/flush/drain must perform ZERO heap allocations" );
	}

	// Verify EventBus snapshot/restore preserves high wake domain (> 63).
	{
		engine::events::EventBus::Snapshot snap{};
		bus.snapshotInto( snap );
		engine::events::EventBus restoredBus( ebCfg );
		restoredBus.restore( snap );
		restoredBus.publish<HighCapOverrideEvent>( 9000u, 1u, HighCapOverrideEvent{ 77u, 2.5f } );
		bool wokeAfterRestore = false;
		(void)restoredBus.flush( [&]( engine::events::DomainId dom, engine::events::SimTimeNs ) {
			if ( dom == kHighDomain )
				wokeAfterRestore = true;
		} );
		expect( wokeAfterRestore, "EventBus snapshot/restore must preserve wake domains >= 64" );
	}

	// 2. SystemScheduler: override max_causal_iterations (16384 > old 4096), max_domains (128 > old 64),
	//    default_max_catch_up_steps (256 > old 64), rigid_physics_hz (2000 > old 1000), substeps (32 > old 16).
	registry.setEngineOverrideJson( "Core/SystemScheduler", R"({
		"allow_parallel": false,
		"max_causal_iterations": 16384,
		"default_max_catch_up_steps": 256,
		"max_domains": 128,
		"rigid_physics_hz": 2000,
		"rigid_physics_substeps": 32
	})" );
	auto schedCfgRes = engine::tick::SystemSchedulerConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( schedCfgRes ), "overridden SystemSchedulerConfig must load cleanly" );
	const auto& schedCfg = *schedCfgRes.value();
	expect( schedCfg.maxCausalIterations == 16384u && schedCfg.defaultMaxCatchUpSteps == 256u &&
				schedCfg.maxDomains == 128u && schedCfg.rigidPhysicsHz == 2000u &&
				schedCfg.rigidPhysicsSubsteps == 32u && schedCfg.inputControlHz == 120u,
			"overridden SystemSchedulerConfig must apply patches while preserving untouched base defaults" );

	const auto rigidPreset =
		engine::tick::SystemScheduler::preset( engine::tick::Domain::RigidPhysics, schedCfg );
	expect( rigidPreset.rate.numerator == 2000u && rigidPreset.substeps == 32u &&
				rigidPreset.maxCatchUpSteps == 256u,
			"SystemScheduler::preset must apply overridden Hz, substeps, and catch-up limits" );

	engine::events::EventBus schedBus( ebCfg );
	schedBus.registerEvent<HighCapOverrideEvent>();
	engine::tick::SystemScheduler scheduler( schedBus, schedCfg );
	expect( scheduler.maxDomains() == 128u && scheduler.maxCausalIterations() == 16384u,
			"SystemScheduler runtime capacities must match overridden config" );

	constexpr engine::events::DomainId kPeriodicHighDomain = 80u;
	constexpr engine::events::DomainId kEventHighDomain = 96u;
	uint32_t periodicTicks = 0u;
	uint32_t eventWakeTicks = 0u;

	engine::tick::DomainConfig highPeriodicCfg{};
	highPeriodicCfg.id = kPeriodicHighDomain;
	highPeriodicCfg.name = "HighPeriodicDomain80";
	highPeriodicCfg.mode = engine::tick::TickMode::FixedRate;
	highPeriodicCfg.rate = engine::tick::TickRate::hz( 1000u );
	highPeriodicCfg.maxCatchUpSteps = 5000u;
	highPeriodicCfg.priority = 10u;

	scheduler.registerEffectDomain(
		highPeriodicCfg,
		engine::fx::defer<engine::tick::TickOutcome, engine::tick::TickError, engine::tick::TickEnv>(
			[&]( const engine::tick::TickEnv& ) {
				++periodicTicks;
				return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::success(
					engine::tick::TickOutcome::keepRunning() );
			} ) );

	engine::tick::DomainConfig highEventCfg{};
	highEventCfg.id = kEventHighDomain;
	highEventCfg.name = "HighEventDomain96";
	highEventCfg.mode = engine::tick::TickMode::EventDriven;
	highEventCfg.rate = engine::tick::TickRate::eventDriven();
	highEventCfg.maxCatchUpSteps = 0u; // inherits default_max_catch_up_steps (256)
	highEventCfg.priority = 20u;
	highEventCfg.startAsleep = true;

	scheduler.registerEffectDomain(
		highEventCfg,
		engine::fx::defer<engine::tick::TickOutcome, engine::tick::TickError, engine::tick::TickEnv>(
			[&]( const engine::tick::TickEnv& ) {
				++eventWakeTicks;
				return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::success(
					engine::tick::TickOutcome::sleepUntilEvent() );
			} ) );
	schedBus.wakeDomainOn<HighCapOverrideEvent>( kEventHighDomain );

	// Warm up one tick so TLS state is initialized, then run 5000 causal ticks (> old 4096 ceiling!)
	// plus an event wakeup on domain 96 with ZERO heap allocations!
	(void)scheduler.advanceTo( 1'000'000ull );
	expect( periodicTicks == 1u, "warmup periodic tick mismatch" );

	{
		const uint64_t allocsBefore = gNewCalls;
		(void)schedBus.tryPublish<HighCapOverrideEvent>( 2'000'000ull, kPeriodicHighDomain,
														 HighCapOverrideEvent{ 1u, 1.f } );
		const auto summary = scheduler.advanceTo( 5'001'000'000ull );
		expect( summary.totalTicks == 5001u && periodicTicks == 5001u && eventWakeTicks == 1u,
				"overridden SystemScheduler must execute > 4096 causal iterations and wake domain 96" );
		expect( gNewCalls - allocsBefore == 0u,
				"overridden SystemScheduler hot advanceTo with 128 domains must do ZERO heap allocations" );
	}

	// 3. StaticTileBlob: override radii & budgets far beyond previous 64/128/256/1024/64 MiB ceilings.
	registry.setEngineOverrideJson( "Core/StaticTileBlob", R"({
		"lod0_radius": 64,
		"lod1_radius": 256,
		"lod2_radius": 512,
		"max_commits_per_frame": 4096,
		"defrag_budget_per_frame_bytes": 268435456
	})" );
	auto tileCfgRes = SpatialRingConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( tileCfgRes ) && tileCfgRes.value()->lod2Radius == 512 &&
				tileCfgRes.value()->maxCommitsPerFrame == 4096u &&
				tileCfgRes.value()->defragBudgetPerFrame == 268435456ull,
			"overridden SpatialRingConfig must accept large LOD radii and streaming budgets" );

	// 4. AllCoreRuntime: override max_team_threads (> old 32) & spin budgets (0 us and > 100000 us).
	registry.setEngineOverrideJson( "Core/AllCoreRuntime", R"({
		"max_team_threads": 128,
		"worker_spin_us": 250000,
		"join_spin_us": 0,
		"barrier_spin_us": 0,
		"dynamic_chunk_divisor_per_worker": 8
	})" );
	auto acrCfgRes = AllCoreRuntimeConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( acrCfgRes ) && acrCfgRes.value()->maxTeamThreads == 128u &&
				acrCfgRes.value()->workerSpinUs == 250000ull && acrCfgRes.value()->barrierSpinUs == 0ull &&
				acrCfgRes.value()->dynamicChunkDivisorPerWorker == 8u,
			"overridden AllCoreRuntimeConfig must allow >32 max_team_threads and 0/large spin budgets" );

	// 5. Jobs: override local_deque_capacity (4096) & injector_queue_capacity (16384) & max_worker_threads
	// (512).
	registry.setEngineOverrideJson( "Core/Jobs", R"({
		"default_thread_count": 2,
		"max_worker_threads": 512,
		"local_deque_capacity": 4096,
		"injector_queue_capacity": 16384
	})" );
	auto jobsCfgRes = engine::jobs::JobsConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( jobsCfgRes ) && jobsCfgRes.value()->maxWorkerThreads == 512u &&
				jobsCfgRes.value()->localDequeCapacity == 4096u &&
				jobsCfgRes.value()->injectorQueueCapacity == 16384u,
			"overridden JobsConfig must accept >254 workers and larger deque/injector rings" );
	{
		engine::jobs::Scheduler jobSched( *jobsCfgRes.value() );
		expect( jobSched.localDequeCapacity() == 4096u && jobSched.injectorQueueCapacity() == 16384u,
				"jobs::Scheduler must apply overridden localDequeCapacity and injectorQueueCapacity" );
		std::atomic<uint32_t> doneCount{ 0u };
		jobSched.parallelFor( 256u, 8u,
							  [&]( size_t ) { doneCount.fetch_add( 1u, std::memory_order_relaxed ); } );
		expect( doneCount.load() == 256u, "config-driven jobs::Scheduler must execute parallelFor cleanly" );
	}

	// 6. Memory: override max_allocation_alignment_bytes to 65536 (> old 4096 ceiling!) & reserves to
	// 4096/8192.
	registry.setEngineOverrideJson( "Core/Memory", R"({
		"max_allocation_alignment_bytes": 65536,
		"initial_heap_slot_reserve": 4096,
		"initial_heap_span_reserve": 8192,
		"tlsf_exact_bin_probes": 16
	})" );
	auto memCfgRes = MemoryConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( memCfgRes ), "overridden MemoryConfig must load cleanly" );
	{
		RelocatableHeap heap( 1u * 1024u * 1024u, *memCfgRes.value() );
		expect( heap.maxAllocationAlignmentBytes() == 65536u && heap.slotCapacity() >= 4096u &&
					heap.spanCapacity() >= 8192u,
				"RelocatableHeap must apply overridden alignment ceiling and pre-reserves" );
		const uint64_t allocsBefore = gNewCalls;
		for ( int i = 0; i < 64; ++i ) {
			const auto h = heap.allocate( 4096u, 65536u );
			expect( heap.valid( h ), "65536-byte aligned allocation must succeed" );
			const auto ptr = reinterpret_cast<std::uintptr_t>( heap.resolve( h ) );
			expect( ( ptr % 65536u ) == 0u, "allocated block must respect 65536-byte alignment" );
			heap.free( h );
		}
		expect( gNewCalls - allocsBefore == 0u,
				"pre-reserved RelocatableHeap allocate/free must perform ZERO host heap allocations" );
	}

	// 7. Entity: override initial capacities to 4096 and verify 4000 entity/component insertions with 0 allocs.
	registry.setEngineOverrideJson( "Core/Entity", R"({
		"initial_entity_capacity": 4096,
		"initial_component_pool_capacity": 4096,
		"revision_batch_size": 8192
	})" );
	auto entCfgRes = engine::ecs::EntityConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( entCfgRes ), "overridden EntityConfig must load cleanly" );
	{
		engine::ecs::Registry ecs( *entCfgRes.value() );
		// Warm up first pool allocation (Pool<PreAllocatedTestComponent> auto-reserves 4096 entries).
		const auto warm = ecs.create();
		expect( ecs.attach<PreAllocatedTestComponent>( warm, PreAllocatedTestComponent{ 1.f, 2.f, 3.f } ),
				"warmup attach must succeed" );
		expect( ecs.capacity<PreAllocatedTestComponent>() >= 4096u,
				"EntityConfig must pre-reserve overridden component pool capacity" );

		// Cold insertion of 4000 entities triggers zero addresses/dense reallocations
		// (only <= 4 lazy 4 KiB PagedSparse pages across entity indices 1..4000).
		std::vector<engine::ecs::Entity> created;
		created.reserve( 4000u );
		const uint64_t coldAllocsBefore = gNewCalls;
		for ( uint32_t i = 0u; i < 4000u; ++i ) {
			const auto e = ecs.create();
			created.push_back( e );
			(void)ecs.attach<PreAllocatedTestComponent>(
				e, PreAllocatedTestComponent{ float( i ), float( i ) * 2.f, 0.f } );
		}
		expect(
			gNewCalls - coldAllocsBefore <= 4u,
			"config pre-reserved ECS Registry must avoid addresses/dense reallocations (<= 4 sparse pages)" );
		expect( ecs.size() == 4001u, "ECS entity count mismatch" );

		// Steady-state destroy + recreate + attach + iterate across all 4000 entities: ZERO allocs!
		const uint64_t steadyAllocsBefore = gNewCalls;
		for ( auto& e : created ) {
			expect( ecs.destroy( e ), "steady-state destroy must succeed" );
			e = ecs.create();
			expect( ecs.attach<PreAllocatedTestComponent>( e, PreAllocatedTestComponent{ 4.f, 5.f, 6.f } ),
					"steady-state attach must succeed" );
		}
		double sumX = 0.0;
		ecs.each<PreAllocatedTestComponent>(
			[&]( engine::ecs::Entity, const PreAllocatedTestComponent& c ) { sumX += double( c.x ); } );
		expect( gNewCalls - steadyAllocsBefore == 0u,
				"steady-state ECS destroy/create/attach/each over 4000 entities must perform ZERO allocs" );
		expect( ecs.size() == 4001u && sumX > 16000.0, "steady-state ECS iteration checksum mismatch" );
	}

	// 8. Scene: override mesh pre-reservation capacities and enforce per-mesh vertex/index limits cleanly.
	registry.setEngineOverrideJson( "Core/Scene", R"({
		"initial_mesh_vertex_capacity": 8192,
		"initial_mesh_index_capacity": 24576
	})" );
	auto sceneCfgRes = SceneConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( sceneCfgRes ), "overridden SceneConfig must load cleanly" );
	{
		const Mesh m = Mesh::createReserved( *sceneCfgRes.value() );
		expect( m.vertices.capacity() >= 8192u && m.indices.capacity() >= 24576u,
				"Scene Mesh::createReserved must respect overridden capacities" );
		expect( bool( sceneCfgRes.value()->validateMeshCounts( 1000000ull, 3000000ull ) ),
				"Unbounded default SceneConfig (0/0) must accept arbitrary mesh sizes" );
	}
	registry.setEngineOverrideJson( "Core/Scene", R"({
		"initial_mesh_vertex_capacity": 64,
		"initial_mesh_index_capacity": 192,
		"max_vertices_per_mesh": 3,
		"max_indices_per_mesh": 3
	})" );
	auto cappedSceneRes = SceneConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( cappedSceneRes ), "capped SceneConfig override must load cleanly" );
	{
		const SceneConfig& sc = *cappedSceneRes.value();
		Mesh m = Mesh::createReserved( sc );
		const Vertex v{};
		expect( bool( m.tryAddVertex( v, sc ) ) && bool( m.tryAddVertex( v, sc ) ) &&
					bool( m.tryAddVertex( v, sc ) ),
				"Mesh::tryAddVertex must succeed up to max_vertices_per_mesh" );
		auto overVert = m.tryAddVertex( v, sc );
		expect( !overVert && overVert.error() == SceneLimitError::MaxVerticesExceeded &&
					m.vertices.size() == 3u,
				"Mesh::tryAddVertex must reject vertices above max_vertices_per_mesh" );
		expect( bool( m.tryAddTriangle( 0u, 1u, 2u, sc ) ),
				"Mesh::tryAddTriangle must succeed up to max_indices_per_mesh" );
		auto overTri = m.tryAddTriangle( 0u, 1u, 2u, sc );
		expect( !overTri && overTri.error() == SceneLimitError::MaxIndicesExceeded && m.indices.size() == 3u,
				"Mesh::tryAddTriangle must reject indices above max_indices_per_mesh" );
		expect( bool( m.validateLimits( sc ) ), "In-bounds mesh must pass validateLimits" );
		m.vertices.push_back( v );
		auto badMesh = m.validateLimits( sc );
		expect( !badMesh && badMesh.error() == SceneLimitError::MaxVerticesExceeded,
				"Out-of-bounds mesh must fail validateLimits with MaxVerticesExceeded" );
	}
}

struct BundleRevisionHook {
	ConfigRegistry* liveRegistry = nullptr;
	uint32_t remainingBumps = 0u;
	uint32_t bumpsPerformed = 0u;
	uint32_t attemptsSeen = 0u;
};

BundleRevisionHook* gBundleRevisionHook = nullptr;

struct ScopedBundleRevisionHook {
	explicit ScopedBundleRevisionHook( BundleRevisionHook* hook ) noexcept { gBundleRevisionHook = hook; }
	~ScopedBundleRevisionHook() noexcept { gBundleRevisionHook = nullptr; }
};

struct BundleAlphaConfig {
	uint32_t revisionTag = 0u;

	static ConfigResult<BundleAlphaConfig> fromConfig( const ConfigObject& obj, std::string_view filePath ) {
		ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		BundleAlphaConfig out{};
		out.revisionTag = r.requireUint( "revision_tag", 0u, 100000u );
		if ( auto status = r.finishStrict(); !status )
			return configErr<BundleAlphaConfig>( std::move( status ).error() );
		return configOk<BundleAlphaConfig>( out );
	}

	static ConfigResult<const BundleAlphaConfig*> loadDefaultConfig( ConfigRegistry& reg ) {
		return reg.loadFromMemory<BundleAlphaConfig>(
			"BundleAlpha", R"({"schema_version": 1, "revision_tag": 0})", "<bundle_alpha>" );
	}
};

struct BundleBetaConfig {
	uint32_t revisionTag = 0u;

	static ConfigResult<BundleBetaConfig> fromConfig( const ConfigObject& obj, std::string_view filePath ) {
		ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		BundleBetaConfig out{};
		out.revisionTag = r.requireUint( "revision_tag", 0u, 100000u );
		if ( auto status = r.finishStrict(); !status )
			return configErr<BundleBetaConfig>( std::move( status ).error() );
		return configOk<BundleBetaConfig>( out );
	}

	static ConfigResult<const BundleBetaConfig*> loadDefaultConfig( ConfigRegistry& reg ) {
		auto res = reg.loadFromMemory<BundleBetaConfig>(
			"BundleBeta", R"({"schema_version": 1, "revision_tag": 0})", "<bundle_beta>" );
		if ( gBundleRevisionHook != nullptr && gBundleRevisionHook->liveRegistry != nullptr &&
			 &reg != gBundleRevisionHook->liveRegistry ) {
			++gBundleRevisionHook->attemptsSeen;
			if ( gBundleRevisionHook->remainingBumps > 0u ) {
				--gBundleRevisionHook->remainingBumps;
				++gBundleRevisionHook->bumpsPerformed;
				const std::string patch = std::string( R"({"revision_tag": )" ) +
										  std::to_string( gBundleRevisionHook->bumpsPerformed ) + "}";
				gBundleRevisionHook->liveRegistry->setOverrideJson( "BundleAlpha", patch );
				gBundleRevisionHook->liveRegistry->setOverrideJson( "BundleBeta", patch );
				auto liveA = BundleAlphaConfig::loadDefaultConfig( *gBundleRevisionHook->liveRegistry );
				auto liveB = BundleBetaConfig::loadDefaultConfig( *gBundleRevisionHook->liveRegistry );
				expect( static_cast<bool>( liveA ) && static_cast<bool>( liveB ),
						"concurrent live revision publish must succeed" );
			}
		}
		return res;
	}
};

void testBundleRevisionConflictPreservesLiveSlots() {
	// 1. Direct commitValidatedStaging rejects stale override revision even with nullptr out-param.
	{
		ConfigRegistry reg;
		reg.setOverrideJson( "BundleAlpha", R"({"revision_tag": 1})" );
		expect( static_cast<bool>( BundleAlphaConfig::loadDefaultConfig( reg ) ),
				"initial BundleAlpha load must succeed" );

		auto staleStaging = reg.createValidationStaging();
		expect( static_cast<bool>( BundleAlphaConfig::loadDefaultConfig( *staleStaging ) ),
				"staging BundleAlpha at rev 1 must succeed" );

		reg.setOverrideJson( "BundleAlpha", R"({"revision_tag": 2})" );
		expect( static_cast<bool>( BundleAlphaConfig::loadDefaultConfig( reg ) ),
				"live BundleAlpha update to rev 2 must succeed" );
		const uint64_t liveGen = reg.generation();

		auto nullCommit = reg.commitValidatedStaging( *staleStaging, nullptr );
		expect( !nullCommit && nullCommit.error().code == ConfigErrorCode::ConcurrentModification,
				"commitValidatedStaging with nullptr must reject stale override revision" );
		expect( reg.get<BundleAlphaConfig>().revisionTag == 2u && reg.generation() == liveGen,
				"stale commit with nullptr must preserve newer live slot and generation" );

		bool staleFlag = false;
		auto flagCommit = reg.commitValidatedStaging( *staleStaging, &staleFlag );
		expect( !flagCommit && staleFlag && flagCommit.error().code == ConfigErrorCode::ConcurrentModification,
				"commitValidatedStaging with out-param must flag and reject stale override revision" );
		expect( reg.get<BundleAlphaConfig>().revisionTag == 2u && reg.generation() == liveGen,
				"stale commit with out-param must preserve newer live slot and generation" );

		auto freshStaging = reg.createValidationStaging();
		expect( static_cast<bool>( BundleAlphaConfig::loadDefaultConfig( *freshStaging ) ),
				"fresh staging at rev 2 must succeed" );
		staleFlag = true;
		auto okCommit = reg.commitValidatedStaging( *freshStaging, &staleFlag );
		expect( static_cast<bool>( okCommit ) && !staleFlag && reg.get<BundleAlphaConfig>().revisionTag == 2u,
				"fresh staging matching live override revision must commit cleanly" );
	}

	// 2. loadConfigBundle under 16 consecutive concurrent revisions must NOT reverse live rev 16 -> 15.
	{
		ConfigRegistry liveReg;
		expect( static_cast<bool>( BundleAlphaConfig::loadDefaultConfig( liveReg ) ),
				"seed BundleAlpha must succeed" );
		expect( static_cast<bool>( BundleBetaConfig::loadDefaultConfig( liveReg ) ),
				"seed BundleBeta must succeed" );

		BundleRevisionHook hook{ &liveReg, 32u, 0u, 0u };
		ScopedBundleRevisionHook guard( &hook );

		auto exhausted = loadConfigBundle<BundleAlphaConfig, BundleBetaConfig>( liveReg );
		expect( !exhausted && exhausted.error().code == ConfigErrorCode::ConcurrentModification,
				"loadConfigBundle must return ConcurrentModification after 16 stale attempts" );
		expect( hook.attemptsSeen == 16u && hook.bumpsPerformed == 16u,
				"loadConfigBundle must attempt exactly 16 validated retries" );
		expect( liveReg.get<BundleAlphaConfig>().revisionTag == 16u &&
					liveReg.get<BundleBetaConfig>().revisionTag == 16u,
				"live bundle slots must remain at newest revision 16 without reversal" );

		// 3. Transient contention settling before retry limit must commit the latest settled revision.
		hook.remainingBumps = 3u;
		hook.attemptsSeen = 0u;
		auto settled = loadConfigBundle<BundleAlphaConfig, BundleBetaConfig>( liveReg );
		expect( static_cast<bool>( settled ),
				"loadConfigBundle must succeed once concurrent override mutations settle" );
		expect( hook.attemptsSeen == 4u && hook.bumpsPerformed == 19u,
				"loadConfigBundle must retry 3 conflicts and commit on attempt 4" );
		expect( std::get<0>( settled.value() ).revisionTag == 19u &&
					std::get<1>( settled.value() ).revisionTag == 19u,
				"returned bundle values must reflect settled revision 19" );
		expect( liveReg.get<BundleAlphaConfig>().revisionTag == 19u &&
					liveReg.get<BundleBetaConfig>().revisionTag == 19u,
				"live slots must reflect settled revision 19" );
	}
}

} // namespace

int main() {
	TempDirGuard tempDir( "suite" );
	testDecimalEndpoints();
	testValidNestedParsing();
	testNegativeControls( tempDir.path );
	testMirroredPathResolution( tempDir.path );
	testHotReloadSuccessAndFailure( tempDir.path );
	testHotPathZeroAllocationAndAlignment();
	testRealEngineMirroredConfigs();
	testDeepMergeAndPartialOverrides();
	testMultiLayerOverridePrecedenceAndHotReload( tempDir.path );
	testCoreCapacityOverridesBeyondDefaults();
	testBundleRevisionConflictPreservesLiveSlots();
	std::printf( "ConfigSystemTest: ALL PASSED (0 hot-path allocs + deep partial overrides + "
				 "4-layer precedence + Core capacity overrides + bundle revision conflict guard)\n" );
	return 0;
}
