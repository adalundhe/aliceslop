// Verification suite for OrraMetal's Cross-Platform Build/Delta-Patcher (.orrapatch),
// Unicode i18n/L10n + UAX #9 Bidi, Zero-Macro C++20 Reflection, and Sandboxed Gas-Metered VM:
//   - OrraMetal/Engine/Core/Extensibility/CrossPlatformI18nReflectionAndScripting.h
//   - OrraMetal/Engine/Core/Extensibility/CrossPlatformI18nReflectionAndScripting.hpp
//   - OrraMetal/Engine/Config/Core/Extensibility/cross_platform_i18n_reflection_and_scripting_config.json

#import <Foundation/Foundation.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Extensibility/CrossPlatformI18nReflectionAndScripting.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace test_model {

enum class SurfaceBlendMode : uint8_t {
	Opaque = 0u,
	Masked = 1u,
	Translucent = 2u,
};

struct Vec3Property {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;

	[[nodiscard]] bool operator==( const Vec3Property& ) const noexcept = default;
};

struct MaterialTuning {
	float roughness = 0.5f;
	float metallic = 0.0f;
	SurfaceBlendMode blendMode = SurfaceBlendMode::Opaque;
	bool doubleSided = false;

	[[nodiscard]] bool operator==( const MaterialTuning& ) const noexcept = default;
};

struct AssetBlueprint {
	std::string name{};
	uint32_t lodCount = 1u;
	int32_t priorityBias = 0;
	double massKg = 1.0;
	bool castsShadow = true;
	Vec3Property pivot{};
	MaterialTuning material{};
	std::vector<Vec3Property> waypoints{};

	[[nodiscard]] bool operator==( const AssetBlueprint& ) const noexcept = default;
};

} // namespace test_model

namespace engine::core::extensibility {

template <> struct ReflectEnum<test_model::SurfaceBlendMode> {
	static constexpr bool hasNames = true;

	[[nodiscard]] static constexpr std::string_view toName( test_model::SurfaceBlendMode mode ) noexcept {
		switch ( mode ) {
			case test_model::SurfaceBlendMode::Opaque:
				return "Opaque";
			case test_model::SurfaceBlendMode::Masked:
				return "Masked";
			case test_model::SurfaceBlendMode::Translucent:
				return "Translucent";
		}
		return "Opaque";
	}

	[[nodiscard]] static constexpr std::optional<test_model::SurfaceBlendMode>
	fromName( std::string_view name ) noexcept {
		if ( name == "Opaque" ) {
			return test_model::SurfaceBlendMode::Opaque;
		}
		if ( name == "Masked" ) {
			return test_model::SurfaceBlendMode::Masked;
		}
		if ( name == "Translucent" ) {
			return test_model::SurfaceBlendMode::Translucent;
		}
		return std::nullopt;
	}
};

template <> struct Reflect<test_model::Vec3Property> {
	static constexpr std::string_view typeName = "Vec3Property";
	static constexpr auto fields() noexcept {
		return std::make_tuple( field<&test_model::Vec3Property::x>(
									"x", PropertyMetadata::range( -10000.0, 10000.0, "m", "X axis" ) ),
								field<&test_model::Vec3Property::y>(
									"y", PropertyMetadata::range( -10000.0, 10000.0, "m", "Y axis" ) ),
								field<&test_model::Vec3Property::z>(
									"z", PropertyMetadata::range( -10000.0, 10000.0, "m", "Z axis" ) ) );
	}
};

template <> struct Reflect<test_model::MaterialTuning> {
	static constexpr std::string_view typeName = "MaterialTuning";
	static constexpr auto fields() noexcept {
		return std::make_tuple(
			field<&test_model::MaterialTuning::roughness>(
				"roughness",
				PropertyMetadata::range( 0.0, 1.0, "0..1", "Microfacet GGX roughness", "Surface" ) ),
			field<&test_model::MaterialTuning::metallic>(
				"metallic",
				PropertyMetadata::range( 0.0, 1.0, "0..1", "Conductor reflectance mask", "Surface" ) ),
			field<&test_model::MaterialTuning::blendMode>(
				"blend_mode", PropertyMetadata::described( "Pipeline blend policy", {}, "Surface" ) ),
			field<&test_model::MaterialTuning::doubleSided>(
				"double_sided", PropertyMetadata::described( "Disable backface culling", {}, "Surface" ) ) );
	}
};

template <> struct Reflect<test_model::AssetBlueprint> {
	static constexpr std::string_view typeName = "AssetBlueprint";
	static constexpr auto fields() noexcept {
		return std::make_tuple(
			field<&test_model::AssetBlueprint::name>(
				"name", PropertyMetadata::described( "Display asset identifier", {}, "Identity" ) ),
			field<&test_model::AssetBlueprint::lodCount>(
				"lod_count",
				PropertyMetadata::range( 1.0, 8.0, "levels", "Authored LOD chain count", "Mesh" ) ),
			field<&test_model::AssetBlueprint::priorityBias>(
				"priority_bias",
				PropertyMetadata::range( -10.0, 10.0, "tier", "Streaming priority bias", "Mesh" ) ),
			field<&test_model::AssetBlueprint::massKg>(
				"mass_kg",
				PropertyMetadata::range( 0.01, 100000.0, "kg", "Rigid body total mass", "Physics" ) ),
			field<&test_model::AssetBlueprint::castsShadow>(
				"casts_shadow",
				PropertyMetadata::described( "Participate in shadow cascades", {}, "Rendering" ) ),
			field<&test_model::AssetBlueprint::pivot>(
				"pivot", PropertyMetadata::described( "Local origin offset", "m", "Transform" ) ),
			field<&test_model::AssetBlueprint::material>(
				"material", PropertyMetadata::described( "Surface optical parameters", {}, "Surface" ) ),
			field<&test_model::AssetBlueprint::waypoints>(
				"waypoints",
				PropertyMetadata::described( "Authored path control points", "m", "Navigation" ) ) );
	}
};

} // namespace engine::core::extensibility

namespace {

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

void testMirroredConfigAndNegativeOverrides() {
	using namespace engine::core;
	using namespace engine::core::extensibility;

	static constexpr std::string_view kModuleRelPath =
		"Core/Extensibility/CrossPlatformI18nReflectionAndScripting";

	ConfigRegistry registry;
	auto loaded = CrossPlatformI18nReflectionAndScriptingConfig::loadDefaultConfig( registry );
	CHECK( loaded );
	if ( !loaded ) {
		std::cerr << "[FAIL] default config load error: " << loaded.error().format() << "\n";
		return;
	}

	const CrossPlatformI18nReflectionAndScriptingConfig& cfg = *loaded.value();
	CHECK( cfg.enabled );
	CHECK( cfg.patcher.enabled );
	CHECK( cfg.patcher.rollingWindowBytes == 32u );
	CHECK( cfg.patcher.minMatchBytes == 32u );
	CHECK( cfg.patcher.maxHashChainSteps == 16u );
	CHECK( cfg.patcher.maxPatchBytes == 67108864ull );
	CHECK( cfg.patcher.verifySha256 );
	CHECK( cfg.i18n.enabled );
	CHECK( cfg.i18n.defaultLocale == "en-US" );
	CHECK( cfg.i18n.fallbackLocale == "en" );
	CHECK( cfg.i18n.maxFallbackChainLength == 8u );
	CHECK( cfg.i18n.maxInterpolationPlaceholders == 64u );
	CHECK( cfg.i18n.bidiMaxNestingDepth == 125u );
	CHECK( cfg.reflection.enabled );
	CHECK( cfg.reflection.maxNestingDepth == 32u );
	CHECK( cfg.reflection.maxArrayElements == 65536u );
	CHECK( !cfg.reflection.prettyPrintJson );
	CHECK( cfg.reflection.rejectUnknownJsonFields );
	CHECK( cfg.scriptingVm.enabled );
	CHECK( cfg.scriptingVm.defaultGasLimit == 100000ull );
	CHECK( cfg.scriptingVm.instructionGasCost == 1u );
	CHECK( cfg.scriptingVm.memoryOpGasCost == 2u );
	CHECK( cfg.scriptingVm.syscallGasCost == 5u );
	CHECK( cfg.scriptingVm.linearMemoryBytes == 65536u );
	CHECK( cfg.scriptingVm.maxStackDepth == 1024u );
	CHECK( cfg.scriptingVm.maxCallDepth == 64u );
	CHECK( cfg.scriptingVm.trapOnNonFiniteFloat );

	// Valid partial override.
	{
		ConfigRegistry ovReg;
		ovReg.setEngineOverrideJson(
			kModuleRelPath,
			R"({"patcher":{"rolling_window_bytes":64,"min_match_bytes":64},"scripting_vm":{"default_gas_limit":5000}})" );
		auto res = CrossPlatformI18nReflectionAndScriptingConfig::loadDefaultConfig( ovReg );
		CHECK( res );
		if ( res ) {
			CHECK( res.value()->patcher.rollingWindowBytes == 64u );
			CHECK( res.value()->patcher.minMatchBytes == 64u );
			CHECK( res.value()->scriptingVm.defaultGasLimit == 5000ull );
		}
	}

	// Negative override 1: unknown nested key rejected by finishStrict().
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( kModuleRelPath, R"({"patcher":{"unknown_knob":42}})" );
		auto res = CrossPlatformI18nReflectionAndScriptingConfig::loadDefaultConfig( badReg );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::UnknownKey );
		}
	}

	// Negative override 2: schema_version mismatch.
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( kModuleRelPath, R"({"schema_version":2})" );
		auto res = CrossPlatformI18nReflectionAndScriptingConfig::loadDefaultConfig( badReg );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::SchemaVersionMismatch );
		}
	}

	// Negative override 3: min_match_bytes < rolling_window_bytes cross-field violation.
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( kModuleRelPath,
									  R"({"patcher":{"rolling_window_bytes":64,"min_match_bytes":16}})" );
		auto res = CrossPlatformI18nReflectionAndScriptingConfig::loadDefaultConfig( badReg );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::RangeViolation );
		}
	}

	// Negative override 4: unaligned VM linear memory bytes.
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( kModuleRelPath, R"({"scripting_vm":{"linear_memory_bytes":100}})" );
		auto res = CrossPlatformI18nReflectionAndScriptingConfig::loadDefaultConfig( badReg );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::RangeViolation );
		}
	}

	// Negative override 5: type mismatch on string key.
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( kModuleRelPath, R"({"i18n":{"default_locale":123}})" );
		auto res = CrossPlatformI18nReflectionAndScriptingConfig::loadDefaultConfig( badReg );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::TypeMismatch );
		}
	}

	// Negative override 6: missing required key from memory.
	{
		ConfigRegistry memReg;
		auto res = memReg.loadFromMemory<CrossPlatformI18nReflectionAndScriptingConfig>(
			"test_missing", R"({"schema_version":1,"enabled":true})" );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::MissingRequiredKey );
		}
	}

	// Opt-in zero-cost disabled state propagates cleanly across all 4 pillars.
	{
		ConfigRegistry offReg;
		offReg.setEngineOverrideJson( kModuleRelPath, R"({"enabled":false})" );
		auto res = CrossPlatformI18nReflectionAndScriptingConfig::loadDefaultConfig( offReg );
		CHECK( res );
		if ( res ) {
			const auto& off = *res.value();
			CHECK( !off.enabled );
			OrraPatchEngine patcher( off.effectivePatcherConfig() );
			const std::array<uint8_t, 4> sample = { { 1u, 2u, 3u, 4u } };
			auto p = patcher.generatePatch( sample, sample );
			CHECK( !p && p.error().code == PatchErrorCode::Disabled );

			LocalizationEngine l10n( off.effectiveI18nConfig() );
			auto addRes = l10n.addTranslation( "en-US", "hello", "Hello" );
			CHECK( !addRes && addRes.error().code == I18nErrorCode::Disabled );
			CHECK( l10n.segmentBidi( "Hello" ).logicalRuns.empty() );

			test_model::Vec3Property v{ 1.0f, 2.0f, 3.0f };
			auto j = toJson( v, off.effectiveReflectionConfig() );
			CHECK( !j && j.error().code == ReflectionErrorCode::Disabled );

			SandboxedScriptVm vm( off.effectiveScriptingVmConfig() );
			CHECK( vm.linearMemory().empty() );
			BytecodeBuilder bb;
			bb.emitHalt();
			auto prog = bb.finish();
			CHECK( prog.has_value() );
			const auto exec = vm.execute( *prog );
			CHECK( exec.status == VmStatus::Disabled );
			CHECK( exec.gasUsed == 0ull );
		}
	}
}

void testCrossPlatformProfilesAndOrraPatch() {
	using namespace engine::core::extensibility;

	// Independent NIST FIPS 180-4 SHA-256 test vectors.
	{
		const auto emptyHash = sha256ToHex( computeSha256( {} ) );
		CHECK( emptyHash == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855" );

		const std::string_view abc = "abc";
		const std::span<const uint8_t> abcSpan( reinterpret_cast<const uint8_t*>( abc.data() ), abc.size() );
		CHECK( sha256ToHex( computeSha256( abcSpan ) ) ==
			   "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" );

		const std::string_view vec2 = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
		const std::span<const uint8_t> vec2Span( reinterpret_cast<const uint8_t*>( vec2.data() ), vec2.size() );
		CHECK( sha256ToHex( computeSha256( vec2Span ) ) ==
			   "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1" );
	}

	// Cross-platform target profiles & transcoder planner.
	{
		const TargetProfile macProf = getTargetProfile( TargetPlatform::MacOsAppleSiliconMetal31 );
		const TargetProfile iosProf = getTargetProfile( TargetPlatform::IosAstc );
		const TargetProfile visionProf = getTargetProfile( TargetPlatform::VisionOsAstc );
		const TargetProfile linuxProf = getTargetProfile( TargetPlatform::LinuxVulkanBc7 );
		const TargetProfile winProf = getTargetProfile( TargetPlatform::WindowsDx12Bc7 );
		const TargetProfile consoleProf = getTargetProfile( TargetPlatform::ConsoleGen9 );

		CHECK( macProf.graphics == GraphicsBackend::Metal31 && macProf.shaderIr == ShaderIrFormat::MetalAir31 );
		CHECK( iosProf.albedoTextureFormat == TextureCompressionFormat::Astc6x6 &&
			   iosProf.maxTextureDimension == 4096u );
		CHECK( visionProf.albedoTextureFormat == TextureCompressionFormat::Astc4x4 );
		CHECK( linuxProf.graphics == GraphicsBackend::Vulkan13 &&
			   linuxProf.shaderIr == ShaderIrFormat::SpirV16 &&
			   linuxProf.albedoTextureFormat == TextureCompressionFormat::Bc7 );
		CHECK( winProf.graphics == GraphicsBackend::DirectX12 && winProf.shaderIr == ShaderIrFormat::Dxil67 &&
			   winProf.normalTextureFormat == TextureCompressionFormat::Bc5Normal );
		CHECK( consoleProf.graphics == GraphicsBackend::ConsoleProprietary &&
			   consoleProf.shaderIr == ShaderIrFormat::ConsoleShaderBinary &&
			   consoleProf.musicAudioFormat == AudioCodecFormat::HardwareAdpcm &&
			   consoleProf.sfxAudioFormat == AudioCodecFormat::HardwareAdpcm );

		const std::array<TranscodeAssetInput, 4> batch = { {
			TranscodeAssetInput{ "textures/stone_albedo.png", AssetMediaKind::AlbedoTexture, 8192u, 8192u,
								 true },
			TranscodeAssetInput{ "textures/stone_normal.png", AssetMediaKind::NormalTexture, 4096u, 4096u,
								 false },
			TranscodeAssetInput{ "shaders/pbr.hlsl", AssetMediaKind::ShaderSource, 0u, 0u, false },
			TranscodeAssetInput{ "audio/ambient.wav", AssetMediaKind::MusicStream, 0u, 0u, false },
		} };

		const auto iosPlan = TranscoderPlanner::planBatch( TargetPlatform::IosAstc, batch );
		CHECK( iosPlan.size() == 4u );
		CHECK( iosPlan[0].entry.textureFormat == TextureCompressionFormat::Astc6x6 );
		CHECK( iosPlan[0].entry.targetWidth == 4096u && iosPlan[0].entry.targetHeight == 4096u );
		CHECK( iosPlan[0].entry.srgbDecode && iosPlan[0].entry.generateMipmaps );
		CHECK( iosPlan[1].entry.textureFormat == TextureCompressionFormat::Astc4x4 &&
			   !iosPlan[1].entry.srgbDecode );
		CHECK( iosPlan[2].entry.shaderFormat == ShaderIrFormat::MetalAir31 );
		CHECK( iosPlan[3].entry.audioFormat == AudioCodecFormat::AacLc );

		const auto dx12Plan = TranscoderPlanner::planBatch( TargetPlatform::WindowsDx12Bc7, batch );
		CHECK( dx12Plan[0].entry.textureFormat == TextureCompressionFormat::Bc7 );
		CHECK( dx12Plan[0].entry.targetWidth == 8192u );
		CHECK( dx12Plan[1].entry.textureFormat == TextureCompressionFormat::Bc5Normal );
		CHECK( dx12Plan[2].entry.shaderFormat == ShaderIrFormat::Dxil67 );
		CHECK( dx12Plan[3].entry.audioFormat == AudioCodecFormat::Opus );
	}

	// Rolling-hash .orrapatch on 256 KiB deterministic binary with 128 B edit (< 2% size, bit-exact).
	{
		constexpr size_t kFileBytes = 256u * 1024u;
		constexpr size_t kEditOffset = 100000u;
		constexpr size_t kEditLen = 128u;

		std::vector<uint8_t> base( kFileBytes );
		uint64_t rng = 0x9E3779B97F4A7C15ull;
		for ( size_t i = 0u; i < kFileBytes; ++i ) {
			rng ^= rng >> 12u;
			rng ^= rng << 25u;
			rng ^= rng >> 27u;
			base[i] = static_cast<uint8_t>( ( rng * 0x2545F4914F6CDD1Dull ) >> 56u );
		}

		std::vector<uint8_t> target = base;
		for ( size_t i = 0u; i < kEditLen; ++i ) {
			target[kEditOffset + i] ^= static_cast<uint8_t>( 0xA5u ^ static_cast<uint8_t>( i ) );
		}

		OrraPatchEngine engine{};
		auto gen = engine.generatePatch( base, target );
		CHECK( gen );
		if ( !gen ) {
			return;
		}
		const auto& summary = gen.value();
		const double ratioPct =
			100.0 * static_cast<double>( summary.patchBytes.size() ) / static_cast<double>( kFileBytes );
		std::cout << "[INFO] .orrapatch 256KiB+128B edit: patch=" << summary.patchBytes.size() << " B ("
				  << ratioPct << "%), copyOps=" << summary.copyOpCount << ", litOps=" << summary.literalOpCount
				  << ", literalBytes=" << summary.literalBytes << "\n";

		CHECK( summary.patchBytes.size() * 50u < kFileBytes ); // strictly < 2.0%
		CHECK( summary.literalBytes <= kEditLen );
		CHECK( summary.copiedBytes >= kFileBytes - kEditLen );

		auto applied = engine.applyPatch( base, summary.patchBytes );
		CHECK( applied );
		if ( applied ) {
			CHECK( applied.value() == target );
			CHECK( computeSha256( applied.value() ) == computeSha256( target ) );
		}

		// Insertion + deletion + moved 4 KiB block delta test.
		std::vector<uint8_t> shiftedTarget;
		shiftedTarget.reserve( kFileBytes + 200u );
		const std::array<uint8_t, 64> prefixInsert = { {
			0xDEu,
			0xADu,
			0xBEu,
			0xEFu,
			0x11u,
			0x22u,
			0x33u,
			0x44u,
		} };
		shiftedTarget.insert( shiftedTarget.end(), prefixInsert.begin(), prefixInsert.end() );
		shiftedTarget.insert( shiftedTarget.end(), base.begin() + 65536, base.begin() + 65536 + 4096 );
		shiftedTarget.insert( shiftedTarget.end(), base.begin(), base.begin() + 65536 );
		shiftedTarget.insert( shiftedTarget.end(), base.begin() + 65536 + 4096 + 50, base.end() );

		auto shiftedGen = engine.generatePatch( base, shiftedTarget );
		CHECK( shiftedGen );
		if ( shiftedGen ) {
			CHECK( shiftedGen.value().patchBytes.size() * 50u < kFileBytes );
			auto shiftedApplied = engine.applyPatch( base, shiftedGen.value().patchBytes );
			CHECK( shiftedApplied );
			if ( shiftedApplied ) {
				CHECK( shiftedApplied.value() == shiftedTarget );
			}
		}

		// Edge cases: identical asset, empty target, empty base.
		{
			auto sameGen = engine.generatePatch( base, base );
			CHECK( sameGen && sameGen.value().literalBytes == 0ull );
			if ( sameGen ) {
				auto sameApplied = engine.applyPatch( base, sameGen.value().patchBytes );
				CHECK( sameApplied && sameApplied.value() == base );
			}

			std::vector<uint8_t> emptyBuf;
			auto toEmpty = engine.generatePatch( base, emptyBuf );
			CHECK( toEmpty );
			if ( toEmpty ) {
				auto appliedEmpty = engine.applyPatch( base, toEmpty.value().patchBytes );
				CHECK( appliedEmpty && appliedEmpty.value().empty() );
			}

			std::vector<uint8_t> smallTarget = { 9u, 8u, 7u, 6u, 5u };
			auto fromEmpty = engine.generatePatch( emptyBuf, smallTarget );
			CHECK( fromEmpty );
			if ( fromEmpty ) {
				auto appliedSmall = engine.applyPatch( emptyBuf, fromEmpty.value().patchBytes );
				CHECK( appliedSmall && appliedSmall.value() == smallTarget );
			}
		}

		// Tamper rejection checks.
		{
			std::vector<uint8_t> tamperedBase = base;
			tamperedBase[42] ^= 0x01u;
			auto r = engine.applyPatch( tamperedBase, summary.patchBytes );
			CHECK( !r && r.error().code == PatchErrorCode::SourceHashMismatch );
		}
		{
			std::vector<uint8_t> shortBase( base.begin(), base.end() - 1 );
			auto r = engine.applyPatch( shortBase, summary.patchBytes );
			CHECK( !r && r.error().code == PatchErrorCode::SourceSizeMismatch );
		}
		{
			std::vector<uint8_t> tamperedPatch = summary.patchBytes;
			tamperedPatch[kOrraPatchWireHeaderBytes + 2u] ^= 0x80u;
			auto r = engine.applyPatch( base, tamperedPatch );
			CHECK( !r && r.error().code == PatchErrorCode::PatchHashMismatch );
		}
		{
			// Tamper targetSha256 AND re-sign envelope to verify TargetHashMismatch specifically.
			std::vector<uint8_t> badTargetHashPatch = summary.patchBytes;
			badTargetHashPatch[72u] ^= 0x01u; // first byte of targetSha256 in header
			const size_t bodyLen = badTargetHashPatch.size() - kOrraPatchWireTrailerBytes;
			const Sha256Digest newEnv =
				computeSha256( std::span<const uint8_t>( badTargetHashPatch.data(), bodyLen ) );
			std::memcpy( badTargetHashPatch.data() + bodyLen, newEnv.bytes.data(), kSha256DigestBytes );
			auto r = engine.applyPatch( base, badTargetHashPatch );
			CHECK( !r && r.error().code == PatchErrorCode::TargetHashMismatch );
		}
		{
			std::vector<uint8_t> badMagic = summary.patchBytes;
			badMagic[0] ^= 0xFFu;
			auto r = engine.applyPatch( base, badMagic );
			CHECK( !r && r.error().code == PatchErrorCode::InvalidMagic );
		}
		{
			std::vector<uint8_t> truncated( summary.patchBytes.begin(), summary.patchBytes.begin() + 64 );
			auto r = engine.applyPatch( base, truncated );
			CHECK( !r && r.error().code == PatchErrorCode::TruncatedInput );
		}
	}
}

void testUnicodeI18nPluralsFormattingAndBidi() {
	using namespace engine::core::extensibility;

	I18nConfig cfg{};
	cfg.defaultLocale = "en-US";
	cfg.fallbackLocale = "en";
	LocalizationEngine l10n( cfg );

	// BCP-47 fallback chain verification.
	{
		const auto frChain = buildBcp47FallbackChain( "fr-CA", cfg );
		CHECK( frChain.size() == 4u );
		CHECK( frChain[0] == "fr-CA" );
		CHECK( frChain[1] == "fr" );
		CHECK( frChain[2] == "en-US" );
		CHECK( frChain[3] == "en" );

		const auto zhChain = buildBcp47FallbackChain( "zh_hant_tw", cfg );
		CHECK( zhChain.size() == 5u );
		CHECK( zhChain[0] == "zh-Hant-TW" );
		CHECK( zhChain[1] == "zh-Hant" );
		CHECK( zhChain[2] == "zh" );
		CHECK( zhChain[3] == "en-US" );
		CHECK( zhChain[4] == "en" );

		CHECK( !LocaleTag::parse( "" ) );
		CHECK( !LocaleTag::parse( "en--US" ) );
		CHECK( !LocaleTag::parse( "123" ) );
	}

	// Catalog fallback + named {var} interpolation + escaped braces.
	{
		CHECK( l10n.addTranslation( "fr-CA", "greeting", "Bonjour {name}, bienvenue au {{Qu\u00E9bec}}!" ) );
		CHECK( l10n.addTranslation( "fr", "farewell", "Au revoir {name}." ) );
		CHECK( l10n.addTranslation( "en-US", "color_label", "Color: {val}" ) );
		CHECK( l10n.addTranslation( "en", "global_ok", "OK" ) );

		const std::array<NamedFormatArg, 1> nameArg = { { NamedFormatArg{ "name", "Ada" } } };
		const auto m1 = l10n.translate( "fr-CA", "greeting", nameArg );
		CHECK( m1.found && m1.resolvedLocale == "fr-CA" );
		CHECK( m1.text == "Bonjour Ada, bienvenue au {Qu\u00E9bec}!" );

		const auto m2 = l10n.translate( "fr-CA", "farewell", nameArg );
		CHECK( m2.found && m2.resolvedLocale == "fr" && m2.text == "Au revoir Ada." );

		const std::array<NamedFormatArg, 1> valArg = { { NamedFormatArg{ "val", "Cobalt" } } };
		const auto m3 = l10n.translate( "fr-CA", "color_label", valArg );
		CHECK( m3.found && m3.resolvedLocale == "en-US" && m3.text == "Color: Cobalt" );

		const auto m4 = l10n.translate( "fr-CA", "global_ok" );
		CHECK( m4.found && m4.resolvedLocale == "en" && m4.text == "OK" );
	}

	// CLDR plural rules: English (2), French, Slavic East (3), Polish, Arabic (6), CJK (1).
	{
		CHECK( selectPluralCategory( "en-US", 0 ) == PluralCategory::Other );
		CHECK( selectPluralCategory( "en-US", 1 ) == PluralCategory::One );
		CHECK( selectPluralCategory( "en-US", 2 ) == PluralCategory::Other );
		CHECK( selectPluralCategory( "en-US", 21 ) == PluralCategory::Other );

		CHECK( selectPluralCategory( "fr-FR", 0 ) == PluralCategory::One );
		CHECK( selectPluralCategory( "fr-FR", 1 ) == PluralCategory::One );
		CHECK( selectPluralCategory( "fr-FR", 2 ) == PluralCategory::Other );
		CHECK( selectPluralCategory( "fr-FR", 1000000 ) == PluralCategory::Many );

		CHECK( selectPluralCategory( "ru-RU", 0 ) == PluralCategory::Many );
		CHECK( selectPluralCategory( "ru-RU", 1 ) == PluralCategory::One );
		CHECK( selectPluralCategory( "ru-RU", 2 ) == PluralCategory::Few );
		CHECK( selectPluralCategory( "ru-RU", 4 ) == PluralCategory::Few );
		CHECK( selectPluralCategory( "ru-RU", 5 ) == PluralCategory::Many );
		CHECK( selectPluralCategory( "ru-RU", 11 ) == PluralCategory::Many );
		CHECK( selectPluralCategory( "ru-RU", 12 ) == PluralCategory::Many );
		CHECK( selectPluralCategory( "ru-RU", 14 ) == PluralCategory::Many );
		CHECK( selectPluralCategory( "ru-RU", 21 ) == PluralCategory::One );
		CHECK( selectPluralCategory( "ru-RU", 22 ) == PluralCategory::Few );
		CHECK( selectPluralCategory( "ru-RU", 25 ) == PluralCategory::Many );
		CHECK( selectPluralCategory( "ru-RU", 111 ) == PluralCategory::Many );

		// CLDR Bosnian / Croatian / Serbian (bs, hr, sr): one, few, other (no `many` form).
		for ( const std::string_view bcms : { std::string_view( "sr-RS" ), std::string_view( "hr-HR" ),
											  std::string_view( "bs-BA" ) } ) {
			CHECK( selectPluralCategory( bcms, 0 ) == PluralCategory::Other );
			CHECK( selectPluralCategory( bcms, 1 ) == PluralCategory::One );
			CHECK( selectPluralCategory( bcms, 2 ) == PluralCategory::Few );
			CHECK( selectPluralCategory( bcms, 4 ) == PluralCategory::Few );
			CHECK( selectPluralCategory( bcms, 5 ) == PluralCategory::Other );
			CHECK( selectPluralCategory( bcms, 11 ) == PluralCategory::Other );
			CHECK( selectPluralCategory( bcms, 12 ) == PluralCategory::Other );
			CHECK( selectPluralCategory( bcms, 14 ) == PluralCategory::Other );
			CHECK( selectPluralCategory( bcms, 21 ) == PluralCategory::One );
			CHECK( selectPluralCategory( bcms, 22 ) == PluralCategory::Few );
			CHECK( selectPluralCategory( bcms, 25 ) == PluralCategory::Other );
			CHECK( selectPluralCategory( bcms, 111 ) == PluralCategory::Other );
		}
		{
			PluralForms srForms{};
			srForms.one = "one:{count}";
			srForms.few = "few:{count}";
			srForms.many = "many:{count}";
			srForms.other = "other:{count}";
			CHECK( l10n.addPluralTranslation( "sr", "items", std::move( srForms ) ) );
			CHECK( l10n.translatePlural( "sr-RS", "items", 1 ).text == "one:1" );
			CHECK( l10n.translatePlural( "sr-RS", "items", 3 ).text == "few:3" );
			CHECK( l10n.translatePlural( "sr-RS", "items", 5 ).text == "other:5" );
			CHECK( l10n.translatePlural( "sr-RS", "items", 11 ).text == "other:11" );
		}

		CHECK( selectPluralCategory( "pl-PL", 1 ) == PluralCategory::One );
		CHECK( selectPluralCategory( "pl-PL", 2 ) == PluralCategory::Few );
		CHECK( selectPluralCategory( "pl-PL", 5 ) == PluralCategory::Many );
		CHECK( selectPluralCategory( "pl-PL", 21 ) == PluralCategory::Many );
		CHECK( selectPluralCategory( "pl-PL", 22 ) == PluralCategory::Few );

		CHECK( selectPluralCategory( "ar-SA", 0 ) == PluralCategory::Zero );
		CHECK( selectPluralCategory( "ar-SA", 1 ) == PluralCategory::One );
		CHECK( selectPluralCategory( "ar-SA", 2 ) == PluralCategory::Two );
		CHECK( selectPluralCategory( "ar-SA", 3 ) == PluralCategory::Few );
		CHECK( selectPluralCategory( "ar-SA", 10 ) == PluralCategory::Few );
		CHECK( selectPluralCategory( "ar-SA", 11 ) == PluralCategory::Many );
		CHECK( selectPluralCategory( "ar-SA", 99 ) == PluralCategory::Many );
		CHECK( selectPluralCategory( "ar-SA", 100 ) == PluralCategory::Other );
		CHECK( selectPluralCategory( "ar-SA", 102 ) == PluralCategory::Other );
		CHECK( selectPluralCategory( "ar-SA", 103 ) == PluralCategory::Few );
		CHECK( selectPluralCategory( "ar-SA", 111 ) == PluralCategory::Many );

		CHECK( selectPluralCategory( "ja-JP", 0 ) == PluralCategory::Other );
		CHECK( selectPluralCategory( "ja-JP", 1 ) == PluralCategory::Other );
		CHECK( selectPluralCategory( "zh-CN", 2 ) == PluralCategory::Other );

		PluralForms arForms{};
		arForms.zero = "zero:{count}";
		arForms.one = "one:{count}";
		arForms.two = "two:{count}";
		arForms.few = "few:{count}";
		arForms.many = "many:{count}";
		arForms.other = "other:{count}";
		CHECK( l10n.addPluralTranslation( "ar", "items", std::move( arForms ) ) );

		CHECK( l10n.translatePlural( "ar-EG", "items", 0 ).text == "zero:0" );
		CHECK( l10n.translatePlural( "ar-EG", "items", 1 ).text == "one:1" );
		CHECK( l10n.translatePlural( "ar-EG", "items", 2 ).text == "two:2" );
		CHECK( l10n.translatePlural( "ar-EG", "items", 5 ).text == "few:5" );
		CHECK( l10n.translatePlural( "ar-EG", "items", 42 ).text == "many:42" );
		CHECK( l10n.translatePlural( "ar-EG", "items", 100 ).text == "other:100" );
	}

	// Locale-aware number, exact minor-unit currency, and date formatting.
	{
		CHECK( l10n.formatInteger( "en-US", 1234567 ) == "1,234,567" );
		CHECK( l10n.formatInteger( "de-DE", -1234567 ) == "-1.234.567" );
		CHECK( l10n.formatInteger( "fr-CA", 1234567 ) == "1\u00A0234\u00A0567" );

		auto decUs = l10n.formatDecimal( "en-US", 12345.67, 2u );
		CHECK( decUs && decUs.value() == "12,345.67" );
		auto decDe = l10n.formatDecimal( "de-DE", 12345.67, 2u );
		CHECK( decDe && decDe.value() == "12.345,67" );
		auto decNan = l10n.formatDecimal( "en-US", std::numeric_limits<double>::quiet_NaN(), 2u );
		CHECK( !decNan && decNan.error().code == I18nErrorCode::NonFiniteNumber );

		auto curUs = l10n.formatCurrency( "en-US", 123456, "USD", 2u );
		CHECK( curUs && curUs.value() == "$1,234.56" );
		auto curNeg = l10n.formatCurrency( "en-US", -4205, "USD", 2u );
		CHECK( curNeg && curNeg.value() == "-$42.05" );
		auto curDe = l10n.formatCurrency( "de-DE", 123456, "EUR", 2u );
		CHECK( curDe && curDe.value() == "1.234,56\u00A0\u20AC" );
		auto curJp = l10n.formatCurrency( "ja-JP", 123456, "JPY", 0u );
		CHECK( curJp && curJp.value() == "\u00A5123,456" );

		const CivilDate leapDay{ 2024, 2u, 29u };
		auto dIso = l10n.formatDate( "en-US", leapDay, DateStyle::Iso8601 );
		CHECK( dIso && dIso.value() == "2024-02-29" );
		auto dUs = l10n.formatDate( "en-US", leapDay, DateStyle::ShortNumeric );
		CHECK( dUs && dUs.value() == "02/29/2024" );
		auto dDe = l10n.formatDate( "de-DE", leapDay, DateStyle::ShortNumeric );
		CHECK( dDe && dDe.value() == "29.02.2024" );
		auto dCa = l10n.formatDate( "fr-CA", leapDay, DateStyle::ShortNumeric );
		CHECK( dCa && dCa.value() == "2024-02-29" );
		auto dMed = l10n.formatDate( "en-US", leapDay, DateStyle::MediumAbbrev );
		CHECK( dMed && dMed.value() == "Feb 29, 2024" );
		auto dBad = l10n.formatDate( "en-US", CivilDate{ 2023, 2u, 29u }, DateStyle::Iso8601 );
		CHECK( !dBad && dBad.error().code == I18nErrorCode::InvalidDate );
	}

	// UAX #9-inspired RTL/LTR bidirectional run segmentation (Arabic & Hebrew embedded in Latin + RTL base).
	{
		// Arabic "مرحبا" embedded in Latin.
		const std::string arabicInLatin = "Hello \xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7 World";
		const auto arBidi = l10n.segmentBidi( arabicInLatin );
		CHECK( arBidi.baseDirection == TextDirection::Ltr );
		CHECK( arBidi.logicalRuns.size() == 3u );
		if ( arBidi.logicalRuns.size() == 3u ) {
			CHECK( arBidi.logicalRuns[0].direction == TextDirection::Ltr );
			CHECK( arabicInLatin.substr( arBidi.logicalRuns[0].startByteOffset,
										 arBidi.logicalRuns[0].byteLength ) == "Hello " );
			CHECK( arBidi.logicalRuns[1].direction == TextDirection::Rtl );
			CHECK( arBidi.logicalRuns[1].embeddingLevel == 1u );
			CHECK( arabicInLatin.substr( arBidi.logicalRuns[1].startByteOffset,
										 arBidi.logicalRuns[1].byteLength ) ==
				   "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7" );
			CHECK( arBidi.logicalRuns[2].direction == TextDirection::Ltr );
			CHECK( arabicInLatin.substr( arBidi.logicalRuns[2].startByteOffset,
										 arBidi.logicalRuns[2].byteLength ) == " World" );
		}

		// Hebrew "שלום" embedded in Latin.
		const std::string hebrewInLatin = "Score \xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D End";
		const auto heBidi = l10n.segmentBidi( hebrewInLatin );
		CHECK( heBidi.baseDirection == TextDirection::Ltr );
		CHECK( heBidi.logicalRuns.size() == 3u );
		if ( heBidi.logicalRuns.size() == 3u ) {
			CHECK( heBidi.logicalRuns[0].direction == TextDirection::Ltr );
			CHECK( heBidi.logicalRuns[1].direction == TextDirection::Rtl );
			CHECK( hebrewInLatin.substr( heBidi.logicalRuns[1].startByteOffset,
										 heBidi.logicalRuns[1].byteLength ) ==
				   "\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D" );
			CHECK( heBidi.logicalRuns[2].direction == TextDirection::Ltr );
		}

		// RTL base paragraph with embedded Latin ("مرحبا Hello عالم") -> verify L2 visual reversal.
		const std::string latinInArabic =
			"\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7 Hello \xD8\xB9\xD8\xA7\xD9\x84\xD9\x85";
		const auto rtlBidi = l10n.segmentBidi( latinInArabic );
		CHECK( rtlBidi.baseDirection == TextDirection::Rtl );
		CHECK( rtlBidi.logicalRuns.size() == 3u );
		CHECK( rtlBidi.visualRuns.size() == 3u );
		if ( rtlBidi.logicalRuns.size() == 3u && rtlBidi.visualRuns.size() == 3u ) {
			CHECK( rtlBidi.logicalRuns[0].direction == TextDirection::Rtl );
			CHECK( rtlBidi.logicalRuns[1].direction == TextDirection::Ltr );
			CHECK( rtlBidi.logicalRuns[1].embeddingLevel == 2u );
			CHECK( rtlBidi.logicalRuns[2].direction == TextDirection::Rtl );
			CHECK( latinInArabic.substr( rtlBidi.visualRuns[0].startByteOffset,
										 rtlBidi.visualRuns[0].byteLength ) ==
				   " \xD8\xB9\xD8\xA7\xD9\x84\xD9\x85" );
			CHECK( latinInArabic.substr( rtlBidi.visualRuns[1].startByteOffset,
										 rtlBidi.visualRuns[1].byteLength ) == "Hello" );
			CHECK( latinInArabic.substr( rtlBidi.visualRuns[2].startByteOffset,
										 rtlBidi.visualRuns[2].byteLength ) ==
				   "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7 " );
		}
	}
}

void testZeroMacroReflectionSerializationAndDiff() {
	using namespace engine::core::extensibility;
	using namespace test_model;

	static_assert( ReflectableStruct<Vec3Property> );
	static_assert( ReflectableStruct<MaterialTuning> );
	static_assert( ReflectableStruct<AssetBlueprint> );
	static_assert( reflectedFieldCount<Vec3Property>() == 3u );
	static_assert( reflectedFieldCount<MaterialTuning>() == 4u );
	static_assert( reflectedFieldCount<AssetBlueprint>() == 8u );

	// Compile-time schema introspection & editor metadata.
	const ReflectedTypeSchema schema = describeSchema<AssetBlueprint>();
	CHECK( schema.typeName == "AssetBlueprint" );
	CHECK( schema.schemaHash == schemaHashOf<AssetBlueprint>() );
	CHECK( schema.fields.size() == 8u );
	CHECK( schema.fields[3].name == "mass_kg" );
	CHECK( schema.fields[3].metadata.hasRange );
	CHECK_NEAR( schema.fields[3].metadata.minValue, 0.01, 1e-12 );
	CHECK_NEAR( schema.fields[3].metadata.maxValue, 100000.0, 1e-12 );
	CHECK( schema.fields[3].metadata.units == "kg" );
	CHECK( schema.fields[3].metadata.tooltip == "Rigid body total mass" );
	CHECK( schema.fields[6].name == "material" && schema.fields[6].children.size() == 4u );
	CHECK( schema.fields[6].children[0].path == "material.roughness" );
	CHECK( schema.fields[6].children[0].metadata.units == "0..1" );

	AssetBlueprint original{};
	original.name = "Basalt_Column_01";
	original.lodCount = 4u;
	original.priorityBias = -2;
	original.massKg = 1485.25;
	original.castsShadow = true;
	original.pivot = Vec3Property{ 1.25f, -3.5f, 8.75f };
	original.material = MaterialTuning{ 0.35f, 0.125f, SurfaceBlendMode::Masked, true };
	original.waypoints = {
		Vec3Property{ 0.0f, 0.0f, 0.0f },
		Vec3Property{ 4.5f, 1.5f, -2.25f },
		Vec3Property{ 9.0f, 2.0f, 3.0f },
	};

	ReflectionConfig cfg{};

	// JSON compact & pretty round-trip.
	auto jsonRes = toJson( original, cfg );
	CHECK( jsonRes );
	if ( jsonRes ) {
		auto decoded = fromJson<AssetBlueprint>( jsonRes.value(), cfg );
		CHECK( decoded );
		if ( decoded ) {
			CHECK( decoded.value() == original );
		}
	}

	ReflectionConfig prettyCfg = cfg;
	prettyCfg.prettyPrintJson = true;
	auto prettyJson = toJson( original, prettyCfg );
	CHECK( prettyJson );
	if ( prettyJson ) {
		auto decoded = fromJson<AssetBlueprint>( prettyJson.value(), prettyCfg );
		CHECK( decoded && decoded.value() == original );
	}

	// JSON negative validation checks.
	{
		auto unknownField = fromJson<Vec3Property>( R"({"x":1,"y":2,"z":3,"extra":9})", cfg );
		CHECK( !unknownField && unknownField.error().code == ReflectionErrorCode::UnknownField );

		auto missingField = fromJson<Vec3Property>( R"({"x":1,"y":2})", cfg );
		CHECK( !missingField && missingField.error().code == ReflectionErrorCode::MissingField );

		Vec3Property badFloat{ std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f };
		auto nanJson = toJson( badFloat, cfg );
		CHECK( !nanJson && nanJson.error().code == ReflectionErrorCode::NonFiniteNumber );
	}

	// Compact binary round-trip & size comparison vs JSON.
	auto binRes = toBinary( original, cfg );
	CHECK( binRes );
	if ( binRes && jsonRes ) {
		std::cout << "[INFO] Reflection AssetBlueprint wire size: binary=" << binRes.value().size()
				  << " B vs compact JSON=" << jsonRes.value().size() << " B\n";
		CHECK( binRes.value().size() < jsonRes.value().size() );

		auto decodedBin = fromBinary<AssetBlueprint>( binRes.value(), cfg );
		CHECK( decodedBin );
		if ( decodedBin ) {
			CHECK( decodedBin.value() == original );
		}

		// Schema mismatch rejected cleanly when decoding as a different struct.
		auto wrongType = fromBinary<Vec3Property>( binRes.value(), cfg );
		CHECK( !wrongType && wrongType.error().code == ReflectionErrorCode::SchemaMismatch );

		// Truncated & trailing bytes rejected cleanly.
		std::vector<uint8_t> truncated( binRes.value().begin(), binRes.value().end() - 3 );
		auto truncRes = fromBinary<AssetBlueprint>( truncated, cfg );
		CHECK( !truncRes && truncRes.error().code == ReflectionErrorCode::TruncatedBinary );

		std::vector<uint8_t> padded = binRes.value();
		padded.push_back( 0xAAu );
		auto padRes = fromBinary<AssetBlueprint>( padded, cfg );
		CHECK( !padRes && padRes.error().code == ReflectionErrorCode::TrailingBytes );
	}

	// Structural field diffing.
	{
		CHECK( diffReflected( original, original, cfg ).empty() );

		AssetBlueprint mutated = original;
		mutated.pivot.y = 4.25f;
		mutated.material.roughness = 0.875f;
		mutated.material.blendMode = SurfaceBlendMode::Translucent;
		mutated.waypoints[1].z = 7.5f;
		mutated.waypoints.push_back( Vec3Property{ 12.0f, 0.0f, 0.0f } );

		const auto diffs = diffReflected( original, mutated, cfg );
		CHECK( diffs.size() == 5u );
		if ( diffs.size() == 5u ) {
			CHECK( diffs[0].path == "pivot.y" && diffs[0].beforeValue == "-3.5" &&
				   diffs[0].afterValue == "4.25" && diffs[0].metadata.units == "m" );
			CHECK( diffs[1].path == "material.roughness" && diffs[1].afterValue == "0.875" &&
				   diffs[1].metadata.units == "0..1" );
			CHECK( diffs[2].path == "material.blend_mode" && diffs[2].beforeValue == "Masked" &&
				   diffs[2].afterValue == "Translucent" );
			CHECK( diffs[3].path == "waypoints.size" && diffs[3].beforeValue == "3" &&
				   diffs[3].afterValue == "4" );
			CHECK( diffs[4].path == "waypoints[1].z" && diffs[4].beforeValue == "-2.25" &&
				   diffs[4].afterValue == "7.5" );
		}
	}
}

void testSandboxedGasMeteredVm() {
	using namespace engine::core::extensibility;

	ScriptingVmConfig cfg{};
	cfg.defaultGasLimit = 100000ull;
	cfg.instructionGasCost = 1u;
	cfg.memoryOpGasCost = 2u;
	cfg.syscallGasCost = 5u;
	cfg.linearMemoryBytes = 4096u;
	cfg.maxStackDepth = 256u;
	cfg.maxCallDepth = 32u;
	cfg.trapOnNonFiniteFloat = true;

	// 1. Recursive Fibonacci (tests Call/Ret, Push/Pop stack, Int64 ALU, branches, bytecode wire round-trip).
	{
		BytecodeBuilder b;
		const auto lFib = b.createLabel();
		const auto lRecurse = b.createLabel();

		b.emitLoadImmI64( 1u, 1 );
		b.emitLoadImmI64( 2u, 2 );
		b.emitCall( lFib );
		b.emitHalt();

		b.bindLabel( lFib );
		b.emitAlu( VmOpcode::CmpLtI64, 3u, 0u, 2u );
		b.emitJumpIfZero( 3u, lRecurse );
		b.emitRet();

		b.bindLabel( lRecurse );
		b.emitPush( 0u );
		b.emitAlu( VmOpcode::SubI64, 0u, 0u, 1u );
		b.emitCall( lFib );
		b.emitPop( 3u );
		b.emitPush( 0u );
		b.emitAlu( VmOpcode::SubI64, 0u, 3u, 2u );
		b.emitCall( lFib );
		b.emitPop( 3u );
		b.emitAlu( VmOpcode::AddI64, 0u, 0u, 3u );
		b.emitRet();

		auto progOpt = b.finish();
		CHECK( progOpt.has_value() );
		if ( !progOpt ) {
			return;
		}

		// Bytecode wire serialization round-trip.
		const auto wire = serializeVmProgram( *progOpt );
		auto decoded = deserializeVmProgram( wire );
		CHECK( decoded && decoded.value() == *progOpt );

		SandboxedScriptVm vm( cfg );
		const std::array<std::pair<uint8_t, uint64_t>, 1> args = { { { 0u, 12ull } } };
		const auto run1 = vm.execute( decoded.value(), std::nullopt, args );
		const auto run2 = vm.execute( decoded.value(), std::nullopt, args );
		CHECK( run1.status == VmStatus::Halted );
		CHECK( run1.regI64( 0u ) == 144 ); // Independent oracle: fib(12) == 144
		CHECK( run1.gasUsed == run2.gasUsed && run1.instructionsExecuted == run2.instructionsExecuted &&
			   run1.registers == run2.registers );
	}

	// 2. Iterative Fibonacci(30) deterministic loop verification.
	{
		BytecodeBuilder b;
		const auto lLoop = b.createLabel();
		const auto lDone = b.createLabel();

		b.emitLoadImmI64( 1u, 0 ); // a = 0
		b.emitLoadImmI64( 2u, 1 ); // b = 1
		b.emitLoadImmI64( 3u, 0 ); // i = 0
		b.emitLoadImmI64( 4u, 1 ); // inc = 1
		b.bindLabel( lLoop );
		b.emitAlu( VmOpcode::CmpLtI64, 5u, 3u, 0u );
		b.emitJumpIfZero( 5u, lDone );
		b.emitAlu( VmOpcode::AddI64, 6u, 1u, 2u );
		b.emitMov( 1u, 2u );
		b.emitMov( 2u, 6u );
		b.emitAlu( VmOpcode::AddI64, 3u, 3u, 4u );
		b.emitJump( lLoop );
		b.bindLabel( lDone );
		b.emitMov( 0u, 1u );
		b.emitHalt();

		auto prog = b.finish();
		CHECK( prog.has_value() );
		SandboxedScriptVm vm( cfg );
		const std::array<std::pair<uint8_t, uint64_t>, 1> args = { { { 0u, 30ull } } };
		const auto res = vm.execute( *prog, std::nullopt, args );
		CHECK( res.status == VmStatus::Halted );
		CHECK( res.regI64( 0u ) == 832040 ); // Independent oracle: fib(30) == 832040
	}

	// 3. Deterministic 120-step Float64 physics spring-damper + gravity mod with capability-gated syscall.
	{
		constexpr uint32_t kSyscallKineticEnergy = 101u;
		uint32_t syscallInvokeCount = 0u;
		auto kineticEnergySyscall = []( VmSyscallContext& ctx, void* userData ) -> VmStatus {
			auto* counter = static_cast<uint32_t*>( userData );
			++( *counter );
			const double speed = ctx.getF64( ctx.argReg );
			ctx.setF64( ctx.dstReg, 0.5 * speed * speed );
			return VmStatus::Ready;
		};

		std::vector<uint8_t> initMem( 16u, 0u );
		const double initX = 2.5;
		const double initV = 0.0;
		std::memcpy( initMem.data() + 0u, &initX, 8u );
		std::memcpy( initMem.data() + 8u, &initV, 8u );

		BytecodeBuilder b;
		const auto lStep = b.createLabel();
		const auto lDone = b.createLabel();

		b.emitLoadImmI64( 0u, 0 );			// base linear address
		b.emitLoadImmI64( 1u, 0 );			// step = 0
		b.emitLoadImmI64( 2u, 120 );		// steps = 120
		b.emitLoadImmI64( 3u, 1 );			// inc = 1
		b.emitLoadImmF64( 4u, 1.0 / 60.0 ); // dt
		b.emitLoadImmF64( 5u, -18.0 );		// -k/m
		b.emitLoadImmF64( 6u, -1.25 );		// -c/m
		b.emitLoadImmF64( 7u, -9.80665 );	// gravity

		b.bindLabel( lStep );
		b.emitAlu( VmOpcode::CmpLtI64, 8u, 1u, 2u );
		b.emitJumpIfZero( 8u, lDone );
		b.emitMem( VmOpcode::LoadF64, 9u, 0u, 0 );
		b.emitMem( VmOpcode::LoadF64, 10u, 0u, 8 );
		b.emitAlu( VmOpcode::FmaF64, 11u, 5u, 9u, 7u );
		b.emitAlu( VmOpcode::FmaF64, 11u, 6u, 10u, 11u );
		b.emitAlu( VmOpcode::FmaF64, 10u, 11u, 4u, 10u );
		b.emitAlu( VmOpcode::FmaF64, 9u, 10u, 4u, 9u );
		b.emitMem( VmOpcode::StoreF64, 9u, 0u, 0 );
		b.emitMem( VmOpcode::StoreF64, 10u, 0u, 8 );
		b.emitAlu( VmOpcode::AddI64, 1u, 1u, 3u );
		b.emitJump( lStep );

		b.bindLabel( lDone );
		b.emitMem( VmOpcode::LoadF64, 9u, 0u, 0 );
		b.emitMem( VmOpcode::LoadF64, 10u, 0u, 8 );
		b.emitAlu( VmOpcode::MulF64, 12u, 10u, 10u );
		b.emitAlu( VmOpcode::SqrtF64, 12u, 12u );
		b.emitSyscall( kSyscallKineticEnergy, 12u, 13u );
		b.emitHalt();

		auto prog = b.finish( 0u, initMem );
		CHECK( prog.has_value() );

		// Independent C++ oracle.
		double refX = initX;
		double refV = initV;
		const double dt = 1.0 / 60.0;
		for ( int s = 0; s < 120; ++s ) {
			double a = std::fma( -18.0, refX, -9.80665 );
			a = std::fma( -1.25, refV, a );
			refV = std::fma( a, dt, refV );
			refX = std::fma( refV, dt, refX );
		}
		const double refSpeed = std::sqrt( refV * refV );
		const double refKe = 0.5 * refSpeed * refSpeed;

		// Without required capability -> CapabilityDenied and handler never invoked.
		SandboxedScriptVm vmDenied( cfg, vmCapBits( VmCapability::ReadWorldQuery ) );
		vmDenied.registerSyscall( VmSyscallBinding{
			kSyscallKineticEnergy,
			vmCapBits( VmCapability::DeterministicMath ),
			kineticEnergySyscall,
			&syscallInvokeCount,
		} );
		const auto deniedRes = vmDenied.execute( *prog );
		CHECK( deniedRes.status == VmStatus::CapabilityDenied );
		CHECK( syscallInvokeCount == 0u );

		// With capability granted -> Halted with bit-exact physics & 0 NaN/Inf.
		SandboxedScriptVm vmAllowed( cfg, vmCapBits( VmCapability::DeterministicMath ) );
		vmAllowed.registerSyscall( VmSyscallBinding{
			kSyscallKineticEnergy,
			vmCapBits( VmCapability::DeterministicMath ),
			kineticEnergySyscall,
			&syscallInvokeCount,
		} );
		const auto runA = vmAllowed.execute( *prog );
		const auto runB = vmAllowed.execute( *prog );
		CHECK( runA.status == VmStatus::Halted );
		CHECK( syscallInvokeCount == 2u );
		CHECK( std::isfinite( runA.regF64( 9u ) ) && std::isfinite( runA.regF64( 10u ) ) &&
			   std::isfinite( runA.regF64( 12u ) ) && std::isfinite( runA.regF64( 13u ) ) );
		CHECK_NEAR( runA.regF64( 9u ), refX, 1e-12 );
		CHECK_NEAR( runA.regF64( 10u ), refV, 1e-12 );
		CHECK_NEAR( runA.regF64( 12u ), refSpeed, 1e-12 );
		CHECK_NEAR( runA.regF64( 13u ), refKe, 1e-12 );
		CHECK( runA.registers == runB.registers && runA.gasUsed == runB.gasUsed );
	}

	// 4. Strict linear sandbox memory bounds checking (zero host memory escape).
	{
		auto runMemTrap = [&]( VmOpcode op, int64_t baseAddr, int64_t offset ) -> VmStatus {
			BytecodeBuilder b;
			b.emitLoadImmI64( 0u, baseAddr );
			b.emitLoadImmI64( 1u, 0x12345678 );
			b.emitMem( op, 1u, 0u, offset );
			b.emitHalt();
			auto prog = b.finish();
			CHECK( prog.has_value() );
			SandboxedScriptVm vm( cfg );
			return vm.execute( *prog ).status;
		};

		CHECK( runMemTrap( VmOpcode::LoadU8, static_cast<int64_t>( cfg.linearMemoryBytes ), 0 ) ==
			   VmStatus::OutOfBounds );
		CHECK( runMemTrap( VmOpcode::StoreI64, static_cast<int64_t>( cfg.linearMemoryBytes ) - 4, 0 ) ==
			   VmStatus::OutOfBounds );
		CHECK( runMemTrap( VmOpcode::LoadI64, -8, 0 ) == VmStatus::OutOfBounds );
		CHECK( runMemTrap( VmOpcode::LoadU8, std::numeric_limits<int64_t>::max(), 16 ) ==
			   VmStatus::OutOfBounds );
		CHECK( runMemTrap( VmOpcode::StoreI64, static_cast<int64_t>( cfg.linearMemoryBytes ) - 8, 0 ) ==
			   VmStatus::Halted );
	}

	// 5. Exact instruction-gas metering traps infinite loop cleanly with VmStatus::OutOfGas.
	{
		BytecodeBuilder b;
		const auto lLoop = b.createLabel();
		b.bindLabel( lLoop );
		b.emitAlu( VmOpcode::AddI64, 0u, 0u, 1u );
		b.emitJump( lLoop );
		auto prog = b.finish();
		CHECK( prog.has_value() );

		SandboxedScriptVm vm( cfg );
		const std::array<std::pair<uint8_t, uint64_t>, 2> initRegs = { { { 0u, 0ull }, { 1u, 1ull } } };
		const auto res = vm.execute( *prog, 1000ull, initRegs );
		CHECK( res.status == VmStatus::OutOfGas );
		CHECK( res.gasUsed == 1000ull );
		CHECK( res.gasRemaining == 0ull );
		CHECK( res.instructionsExecuted == 1000ull );
		CHECK( res.regI64( 0u ) == 500 );
		CHECK( res.finalPc == 0u );
	}

	// 6. Safety traps: DivisionByZero (int & float), NonFiniteFloat (sqrt(-1)), CallDepthExceeded,
	// StackOverflow.
	{
		SandboxedScriptVm vm( cfg );

		BytecodeBuilder bDiv;
		bDiv.emitLoadImmI64( 0u, 42 );
		bDiv.emitLoadImmI64( 1u, 0 );
		bDiv.emitAlu( VmOpcode::DivI64, 2u, 0u, 1u );
		bDiv.emitHalt();
		CHECK( vm.execute( *bDiv.finish() ).status == VmStatus::DivisionByZero );

		BytecodeBuilder bMinDiv;
		bMinDiv.emitLoadImmI64( 0u, std::numeric_limits<int64_t>::min() );
		bMinDiv.emitLoadImmI64( 1u, -1 );
		bMinDiv.emitAlu( VmOpcode::DivI64, 2u, 0u, 1u );
		bMinDiv.emitHalt();
		CHECK( vm.execute( *bMinDiv.finish() ).status == VmStatus::DivisionByZero );

		BytecodeBuilder bNan;
		bNan.emitLoadImmF64( 0u, -4.0 );
		bNan.emitAlu( VmOpcode::SqrtF64, 1u, 0u );
		bNan.emitHalt();
		CHECK( vm.execute( *bNan.finish() ).status == VmStatus::NonFiniteFloat );

		BytecodeBuilder bCall;
		const auto lSelf = bCall.createLabel();
		bCall.bindLabel( lSelf );
		bCall.emitCall( lSelf );
		bCall.emitHalt();
		CHECK( vm.execute( *bCall.finish() ).status == VmStatus::CallDepthExceeded );

		BytecodeBuilder bPush;
		const auto lPush = bPush.createLabel();
		bPush.bindLabel( lPush );
		bPush.emitPush( 0u );
		bPush.emitJump( lPush );
		CHECK( vm.execute( *bPush.finish() ).status == VmStatus::StackOverflow );
	}
}

} // namespace

int main() {
	@autoreleasepool {
		testMirroredConfigAndNegativeOverrides();
		testCrossPlatformProfilesAndOrraPatch();
		testUnicodeI18nPluralsFormattingAndBidi();
		testZeroMacroReflectionSerializationAndDiff();
		testSandboxedGasMeteredVm();

		if ( gFailures != 0 ) {
			std::cerr << "[FAIL] CrossPlatformI18nReflectionScriptingTest failed with " << gFailures
					  << " error(s).\n";
			return 1;
		}
		std::cout << "[PASS] CrossPlatformI18nReflectionScriptingTest: all checks passed.\n";
		return 0;
	}
}
