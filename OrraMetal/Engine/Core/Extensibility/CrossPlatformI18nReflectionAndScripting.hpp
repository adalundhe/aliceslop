#pragma once
#ifndef ORRA_ENGINE_CORE_EXTENSIBILITY_CROSS_PLATFORM_I18N_REFLECTION_AND_SCRIPTING_HPP_INCLUDED
#define ORRA_ENGINE_CORE_EXTENSIBILITY_CROSS_PLATFORM_I18N_REFLECTION_AND_SCRIPTING_HPP_INCLUDED

// Pure C++20 host implementation for OrraMetal's extensibility core:
//   1. Cross-Platform Target Profiles, Transcoder Planner & Rolling-Hash .orrapatch Engine
//   2. Unicode i18n/L10n Engine (BCP-47 fallback, CLDR plurals, locale formatters, UAX #9 bidi)
//   3. Zero-Macro C++20 Compile-Time Reflection, JSON/Binary Serialization & Structural Diffing
//   4. Sandboxed Deterministic Gas-Metered Bytecode Modding VM
//
// Strictly pure C++20 (no __OBJC__, no Game/ includes), deterministic, opt-in zero-cost,
// mirroring Engine/Config/Core/Extensibility/cross_platform_i18n_reflection_and_scripting_config.json.

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Extensibility/CrossPlatformI18nReflectionAndScripting.h"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::core::extensibility {

// Strict mirrored configuration schema.

struct PatcherConfig {
	bool enabled = true;
	uint32_t rollingWindowBytes = 32u;
	uint32_t minMatchBytes = 32u;
	uint32_t maxHashChainSteps = 16u;
	uint64_t maxPatchBytes = 67108864ull;
	uint64_t maxTargetBytes = 268435456ull;
	bool verifySha256 = true;

	[[nodiscard]] bool operator==( const PatcherConfig& ) const noexcept = default;
};

struct I18nConfig {
	bool enabled = true;
	std::string defaultLocale = "en-US";
	std::string fallbackLocale = "en";
	uint32_t maxFallbackChainLength = 8u;
	uint32_t maxInterpolationPlaceholders = 64u;
	uint32_t bidiMaxNestingDepth = kBidiMaxSpecDepth;

	[[nodiscard]] bool operator==( const I18nConfig& ) const noexcept = default;
};

struct ReflectionConfig {
	bool enabled = true;
	uint32_t maxNestingDepth = 32u;
	uint32_t maxArrayElements = 65536u;
	bool prettyPrintJson = false;
	bool rejectUnknownJsonFields = true;

	[[nodiscard]] bool operator==( const ReflectionConfig& ) const noexcept = default;
};

struct ScriptingVmConfig {
	bool enabled = true;
	uint64_t defaultGasLimit = 100000ull;
	uint32_t instructionGasCost = 1u;
	uint32_t memoryOpGasCost = 2u;
	uint32_t syscallGasCost = 5u;
	uint32_t linearMemoryBytes = 65536u;
	uint32_t maxStackDepth = 1024u;
	uint32_t maxCallDepth = 64u;
	bool trapOnNonFiniteFloat = true;

	[[nodiscard]] bool operator==( const ScriptingVmConfig& ) const noexcept = default;
};

struct CrossPlatformI18nReflectionAndScriptingConfig {
	bool enabled = true;
	PatcherConfig patcher{};
	I18nConfig i18n{};
	ReflectionConfig reflection{};
	ScriptingVmConfig scriptingVm{};

	[[nodiscard]] bool
	operator==( const CrossPlatformI18nReflectionAndScriptingConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<CrossPlatformI18nReflectionAndScriptingConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		CrossPlatformI18nReflectionAndScriptingConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );

		r.requireObject( "patcher", [&]( engine::core::ConfigReader& pr ) {
			cfg.patcher.enabled = pr.requireBool( "enabled" );
			cfg.patcher.rollingWindowBytes = pr.requireUint( "rolling_window_bytes", 4u, 4096u );
			cfg.patcher.minMatchBytes = pr.requireUint( "min_match_bytes", 4u, 65536u );
			cfg.patcher.maxHashChainSteps = pr.requireUint( "max_hash_chain_steps", 1u, 1024u );
			cfg.patcher.maxPatchBytes = static_cast<uint64_t>( pr.requireInt64AtLeast( "max_patch_bytes", 0 ) );
			cfg.patcher.maxTargetBytes =
				static_cast<uint64_t>( pr.requireInt64( "max_patch_target_bytes", 1, 1073741824 ) );
			cfg.patcher.verifySha256 = pr.requireBool( "verify_sha256" );
			if ( pr.ok() && cfg.patcher.minMatchBytes < cfg.patcher.rollingWindowBytes ) {
				pr.fail( engine::core::ConfigErrorCode::RangeViolation, "min_match_bytes",
						 "min_match_bytes must be >= rolling_window_bytes" );
			}
		} );

		r.requireObject( "i18n", [&]( engine::core::ConfigReader& ir ) {
			cfg.i18n.enabled = ir.requireBool( "enabled" );
			cfg.i18n.defaultLocale = ir.requireString( "default_locale", false );
			cfg.i18n.fallbackLocale = ir.requireString( "fallback_locale", false );
			cfg.i18n.maxFallbackChainLength = ir.requireUint( "max_fallback_chain_length", 1u, 32u );
			cfg.i18n.maxInterpolationPlaceholders =
				ir.requireUint( "max_interpolation_placeholders", 1u, 1024u );
			cfg.i18n.bidiMaxNestingDepth = ir.requireUint( "bidi_max_nesting_depth", 1u, kBidiMaxSpecDepth );
		} );

		r.requireObject( "reflection", [&]( engine::core::ConfigReader& rr ) {
			cfg.reflection.enabled = rr.requireBool( "enabled" );
			cfg.reflection.maxNestingDepth = rr.requireUint( "max_nesting_depth", 1u, 128u );
			cfg.reflection.maxArrayElements = rr.requireUintAtLeast( "max_array_elements", 1u );
			cfg.reflection.prettyPrintJson = rr.requireBool( "pretty_print_json" );
			cfg.reflection.rejectUnknownJsonFields = rr.requireBool( "reject_unknown_json_fields" );
		} );

		r.requireObject( "scripting_vm", [&]( engine::core::ConfigReader& vr ) {
			cfg.scriptingVm.enabled = vr.requireBool( "enabled" );
			cfg.scriptingVm.defaultGasLimit =
				static_cast<uint64_t>( vr.requireInt64AtLeast( "default_gas_limit", 1 ) );
			cfg.scriptingVm.instructionGasCost = vr.requireUint( "instruction_gas_cost", 1u, 1000u );
			cfg.scriptingVm.memoryOpGasCost = vr.requireUint( "memory_op_gas_cost", 1u, 1000u );
			cfg.scriptingVm.syscallGasCost = vr.requireUint( "syscall_gas_cost", 1u, 10000u );
			cfg.scriptingVm.linearMemoryBytes = vr.requireUint( "linear_memory_bytes", 64u, 67108864u );
			cfg.scriptingVm.maxStackDepth = vr.requireUint( "max_stack_depth", 8u, 65536u );
			cfg.scriptingVm.maxCallDepth = vr.requireUint( "max_call_depth", 1u, 4096u );
			cfg.scriptingVm.trapOnNonFiniteFloat = vr.requireBool( "trap_on_non_finite_float" );
			if ( vr.ok() && ( cfg.scriptingVm.linearMemoryBytes % 8u ) != 0u ) {
				vr.fail( engine::core::ConfigErrorCode::RangeViolation, "linear_memory_bytes",
						 "linear_memory_bytes must be a multiple of 8 bytes" );
			}
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CrossPlatformI18nReflectionAndScriptingConfig>(
				std::move( st ).error() );
		}
		return engine::core::configOk<CrossPlatformI18nReflectionAndScriptingConfig>( std::move( cfg ) );
	}

	[[nodiscard]] PatcherConfig effectivePatcherConfig() const noexcept {
		PatcherConfig out = patcher;
		out.enabled = enabled && patcher.enabled;
		return out;
	}

	[[nodiscard]] I18nConfig effectiveI18nConfig() const {
		I18nConfig out = i18n;
		out.enabled = enabled && i18n.enabled;
		return out;
	}

	[[nodiscard]] ReflectionConfig effectiveReflectionConfig() const noexcept {
		ReflectionConfig out = reflection;
		out.enabled = enabled && reflection.enabled;
		return out;
	}

	[[nodiscard]] ScriptingVmConfig effectiveScriptingVmConfig() const noexcept {
		ScriptingVmConfig out = scriptingVm;
		out.enabled = enabled && scriptingVm.enabled;
		return out;
	}

	[[nodiscard]] static engine::core::ConfigResult<const CrossPlatformI18nReflectionAndScriptingConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CrossPlatformI18nReflectionAndScriptingConfig>(
			"Core/Extensibility/CrossPlatformI18nReflectionAndScripting" );
	}
};

// Pillar 1: FIPS 180-4 SHA-256, cross-platform target profiles, and .orrapatch delta engine.

namespace detail {

[[nodiscard]] constexpr uint32_t rotr32( uint32_t x, uint32_t n ) noexcept {
	return ( x >> n ) | ( x << ( 32u - n ) );
}

inline void appendLe16( std::vector<uint8_t>& out, uint16_t v ) {
	out.push_back( static_cast<uint8_t>( v & 0xFFu ) );
	out.push_back( static_cast<uint8_t>( ( v >> 8u ) & 0xFFu ) );
}

inline void appendLe32( std::vector<uint8_t>& out, uint32_t v ) {
	for ( uint32_t shift = 0u; shift < 32u; shift += 8u ) {
		out.push_back( static_cast<uint8_t>( ( v >> shift ) & 0xFFu ) );
	}
}

inline void appendLe64( std::vector<uint8_t>& out, uint64_t v ) {
	for ( uint32_t shift = 0u; shift < 64u; shift += 8u ) {
		out.push_back( static_cast<uint8_t>( ( v >> shift ) & 0xFFu ) );
	}
}

[[nodiscard]] inline bool readLe16( std::span<const uint8_t> in, size_t& cursor, uint16_t& out ) noexcept {
	if ( cursor + 2u > in.size() ) {
		return false;
	}
	out = static_cast<uint16_t>( in[cursor] ) | ( static_cast<uint16_t>( in[cursor + 1u] ) << 8u );
	cursor += 2u;
	return true;
}

[[nodiscard]] inline bool readLe32( std::span<const uint8_t> in, size_t& cursor, uint32_t& out ) noexcept {
	if ( cursor + 4u > in.size() ) {
		return false;
	}
	out = static_cast<uint32_t>( in[cursor] ) | ( static_cast<uint32_t>( in[cursor + 1u] ) << 8u ) |
		  ( static_cast<uint32_t>( in[cursor + 2u] ) << 16u ) |
		  ( static_cast<uint32_t>( in[cursor + 3u] ) << 24u );
	cursor += 4u;
	return true;
}

[[nodiscard]] inline bool readLe64( std::span<const uint8_t> in, size_t& cursor, uint64_t& out ) noexcept {
	if ( cursor + 8u > in.size() ) {
		return false;
	}
	uint64_t acc = 0ull;
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		acc |= static_cast<uint64_t>( in[cursor + i] ) << ( i * 8u );
	}
	cursor += 8u;
	out = acc;
	return true;
}

inline void appendUleb128( std::vector<uint8_t>& out, uint64_t value ) {
	do {
		uint8_t byte = static_cast<uint8_t>( value & 0x7Full );
		value >>= 7u;
		if ( value != 0ull ) {
			byte |= 0x80u;
		}
		out.push_back( byte );
	} while ( value != 0ull );
}

[[nodiscard]] inline bool readUleb128( std::span<const uint8_t> in, size_t& cursor, uint64_t& out ) noexcept {
	uint64_t result = 0ull;
	uint32_t shift = 0u;
	while ( cursor < in.size() ) {
		const uint8_t byte = in[cursor++];
		if ( shift >= 64u || ( shift == 63u && ( byte & 0x7Eu ) != 0u ) ) {
			return false;
		}
		result |= static_cast<uint64_t>( byte & 0x7Fu ) << shift;
		if ( ( byte & 0x80u ) == 0u ) {
			out = result;
			return true;
		}
		shift += 7u;
	}
	return false;
}

[[nodiscard]] constexpr uint64_t zigZagEncode( int64_t v ) noexcept {
	const uint64_t uv = static_cast<uint64_t>( v );
	return ( uv << 1u ) ^ static_cast<uint64_t>( v >> 63 );
}

[[nodiscard]] constexpr int64_t zigZagDecode( uint64_t v ) noexcept {
	return static_cast<int64_t>( ( v >> 1u ) ^ ( 0ull - ( v & 1ull ) ) );
}

inline constexpr uint32_t kRollingHashModulus = 65521u; // RFC 1950 largest prime < 2^16

struct RollingHashState {
	uint32_t a = 0u;
	uint32_t b = 0u;
	uint32_t window = 0u;

	void seed( std::span<const uint8_t> data, size_t start, uint32_t win ) noexcept {
		a = 0u;
		b = 0u;
		window = win;
		for ( uint32_t i = 0u; i < win; ++i ) {
			a = ( a + data[start + i] ) % kRollingHashModulus;
			b = ( b + a ) % kRollingHashModulus;
		}
	}

	void slide( uint8_t outByte, uint8_t inByte ) noexcept {
		const uint32_t outTerm = static_cast<uint32_t>( outByte );
		const uint32_t inTerm = static_cast<uint32_t>( inByte );
		a = ( a + kRollingHashModulus - outTerm + inTerm ) % kRollingHashModulus;
		const uint32_t weightedOut = static_cast<uint32_t>(
			( static_cast<uint64_t>( window ) * static_cast<uint64_t>( outTerm ) ) % kRollingHashModulus );
		b = ( b + kRollingHashModulus - weightedOut + a ) % kRollingHashModulus;
	}

	[[nodiscard]] uint32_t digest() const noexcept { return ( b << 16u ) | a; }
};

} // namespace detail

// FIPS 180-4 SHA-256 digest computation.
[[nodiscard]] inline Sha256Digest computeSha256( std::span<const uint8_t> data ) noexcept {
	static constexpr std::array<uint32_t, 64> kRoundK = {
		0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
		0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
		0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
		0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
		0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
		0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
		0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
		0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
	};

	std::array<uint32_t, 8> state = {
		0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au, 0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u,
	};

	auto compressBlock = [&]( const uint8_t* block ) noexcept {
		std::array<uint32_t, 64> w{};
		for ( size_t i = 0u; i < 16u; ++i ) {
			w[i] = ( static_cast<uint32_t>( block[i * 4u] ) << 24u ) |
				   ( static_cast<uint32_t>( block[i * 4u + 1u] ) << 16u ) |
				   ( static_cast<uint32_t>( block[i * 4u + 2u] ) << 8u ) |
				   static_cast<uint32_t>( block[i * 4u + 3u] );
		}
		for ( size_t i = 16u; i < 64u; ++i ) {
			const uint32_t s0 =
				detail::rotr32( w[i - 15u], 7u ) ^ detail::rotr32( w[i - 15u], 18u ) ^ ( w[i - 15u] >> 3u );
			const uint32_t s1 =
				detail::rotr32( w[i - 2u], 17u ) ^ detail::rotr32( w[i - 2u], 19u ) ^ ( w[i - 2u] >> 10u );
			w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
		}

		uint32_t a = state[0];
		uint32_t b = state[1];
		uint32_t c = state[2];
		uint32_t d = state[3];
		uint32_t e = state[4];
		uint32_t f = state[5];
		uint32_t g = state[6];
		uint32_t h = state[7];

		for ( size_t i = 0u; i < 64u; ++i ) {
			const uint32_t sum1 = detail::rotr32( e, 6u ) ^ detail::rotr32( e, 11u ) ^ detail::rotr32( e, 25u );
			const uint32_t ch = ( e & f ) ^ ( ( ~e ) & g );
			const uint32_t temp1 = h + sum1 + ch + kRoundK[i] + w[i];
			const uint32_t sum0 = detail::rotr32( a, 2u ) ^ detail::rotr32( a, 13u ) ^ detail::rotr32( a, 22u );
			const uint32_t maj = ( a & b ) ^ ( a & c ) ^ ( b & c );
			const uint32_t temp2 = sum0 + maj;

			h = g;
			g = f;
			f = e;
			e = d + temp1;
			d = c;
			c = b;
			b = a;
			a = temp1 + temp2;
		}

		state[0] += a;
		state[1] += b;
		state[2] += c;
		state[3] += d;
		state[4] += e;
		state[5] += f;
		state[6] += g;
		state[7] += h;
	};

	const size_t fullBlocks = data.size() / 64u;
	for ( size_t i = 0u; i < fullBlocks; ++i ) {
		compressBlock( data.data() + i * 64u );
	}

	std::array<uint8_t, 128> tail{};
	const size_t rem = data.size() % 64u;
	if ( rem > 0u ) {
		std::memcpy( tail.data(), data.data() + fullBlocks * 64u, rem );
	}
	tail[rem] = 0x80u;
	const size_t paddedLen = ( rem < 56u ) ? 64u : 128u;
	const uint64_t bitLen = static_cast<uint64_t>( data.size() ) * 8ull;
	for ( size_t i = 0u; i < 8u; ++i ) {
		tail[paddedLen - 8u + i] = static_cast<uint8_t>( ( bitLen >> ( 56u - i * 8u ) ) & 0xFFu );
	}
	compressBlock( tail.data() );
	if ( paddedLen == 128u ) {
		compressBlock( tail.data() + 64u );
	}

	Sha256Digest digest{};
	for ( size_t i = 0u; i < 8u; ++i ) {
		digest.bytes[i * 4u] = static_cast<uint8_t>( ( state[i] >> 24u ) & 0xFFu );
		digest.bytes[i * 4u + 1u] = static_cast<uint8_t>( ( state[i] >> 16u ) & 0xFFu );
		digest.bytes[i * 4u + 2u] = static_cast<uint8_t>( ( state[i] >> 8u ) & 0xFFu );
		digest.bytes[i * 4u + 3u] = static_cast<uint8_t>( state[i] & 0xFFu );
	}
	return digest;
}

[[nodiscard]] inline std::string sha256ToHex( const Sha256Digest& digest ) {
	static constexpr char kHex[] = "0123456789abcdef";
	std::string out;
	out.reserve( kSha256DigestBytes * 2u );
	for ( const uint8_t byte : digest.bytes ) {
		out.push_back( kHex[( byte >> 4u ) & 0x0Fu] );
		out.push_back( kHex[byte & 0x0Fu] );
	}
	return out;
}

[[nodiscard]] constexpr TargetProfile getTargetProfile( TargetPlatform platform ) noexcept {
	switch ( platform ) {
		case TargetPlatform::MacOsAppleSiliconMetal31:
			return TargetProfile{
				TargetPlatform::MacOsAppleSiliconMetal31,
				"macos-arm64-metal3.1",
				GraphicsBackend::Metal31,
				ShaderIrFormat::MetalAir31,
				TextureCompressionFormat::Astc4x4,
				TextureCompressionFormat::Astc4x4,
				TextureCompressionFormat::Rgba16Float,
				AudioCodecFormat::Opus,
				AudioCodecFormat::Pcm16,
				16384u,
				256u,
				192u,
				1411u,
				true,
				true,
				true,
			};
		case TargetPlatform::IosAstc:
			return TargetProfile{
				TargetPlatform::IosAstc,
				"ios-arm64-astc",
				GraphicsBackend::Metal31,
				ShaderIrFormat::MetalAir31,
				TextureCompressionFormat::Astc6x6,
				TextureCompressionFormat::Astc4x4,
				TextureCompressionFormat::Rgba16Float,
				AudioCodecFormat::AacLc,
				AudioCodecFormat::Pcm16,
				4096u,
				256u,
				128u,
				705u,
				true,
				true,
				true,
			};
		case TargetPlatform::VisionOsAstc:
			return TargetProfile{
				TargetPlatform::VisionOsAstc,
				"visionos-arm64-astc",
				GraphicsBackend::Metal31,
				ShaderIrFormat::MetalAir31,
				TextureCompressionFormat::Astc4x4,
				TextureCompressionFormat::Astc4x4,
				TextureCompressionFormat::Rgba16Float,
				AudioCodecFormat::AacLc,
				AudioCodecFormat::Pcm16,
				8192u,
				256u,
				160u,
				1411u,
				true,
				true,
				true,
			};
		case TargetPlatform::LinuxVulkanBc7:
			return TargetProfile{
				TargetPlatform::LinuxVulkanBc7,
				"linux-x64-vulkan-bc7",
				GraphicsBackend::Vulkan13,
				ShaderIrFormat::SpirV16,
				TextureCompressionFormat::Bc7,
				TextureCompressionFormat::Bc5Normal,
				TextureCompressionFormat::Bc6hHdr,
				AudioCodecFormat::Opus,
				AudioCodecFormat::Pcm16,
				16384u,
				256u,
				192u,
				1411u,
				true,
				true,
				true,
			};
		case TargetPlatform::WindowsDx12Bc7:
			return TargetProfile{
				TargetPlatform::WindowsDx12Bc7,
				"windows-x64-dx12-bc7",
				GraphicsBackend::DirectX12,
				ShaderIrFormat::Dxil67,
				TextureCompressionFormat::Bc7,
				TextureCompressionFormat::Bc5Normal,
				TextureCompressionFormat::Bc6hHdr,
				AudioCodecFormat::Opus,
				AudioCodecFormat::Pcm16,
				16384u,
				256u,
				192u,
				1411u,
				true,
				true,
				true,
			};
		case TargetPlatform::ConsoleGen9:
			return TargetProfile{
				TargetPlatform::ConsoleGen9,
				"console-gen9",
				GraphicsBackend::ConsoleProprietary,
				ShaderIrFormat::ConsoleShaderBinary,
				TextureCompressionFormat::Bc7,
				TextureCompressionFormat::Bc5Normal,
				TextureCompressionFormat::Bc6hHdr,
				AudioCodecFormat::HardwareAdpcm,
				AudioCodecFormat::HardwareAdpcm,
				16384u,
				256u,
				256u,
				512u,
				true,
				true,
				true,
			};
	}
	return getTargetProfile( TargetPlatform::MacOsAppleSiliconMetal31 );
}

struct TranscodeAssetInput {
	std::string assetPath{};
	AssetMediaKind mediaKind = AssetMediaKind::RawBinary;
	uint32_t sourceWidth = 0u;
	uint32_t sourceHeight = 0u;
	bool isSrgb = false;
};

struct TranscodePlanItem {
	std::string assetPath{};
	TranscodePlanEntry entry{};
};

class TranscoderPlanner {
public:
	[[nodiscard]] static TranscodePlanEntry planAsset( TargetPlatform platform, AssetMediaKind mediaKind,
													   uint32_t sourceWidth = 0u, uint32_t sourceHeight = 0u,
													   bool isSrgb = false ) noexcept {
		const TargetProfile prof = getTargetProfile( platform );
		TranscodePlanEntry out{};
		out.mediaKind = mediaKind;
		out.platform = platform;
		out.shaderFormat = prof.shaderIr;
		out.alignmentBytes = prof.alignmentBytes;

		switch ( mediaKind ) {
			case AssetMediaKind::AlbedoTexture:
				out.textureFormat = prof.albedoTextureFormat;
				out.targetWidth = std::min( sourceWidth, prof.maxTextureDimension );
				out.targetHeight = std::min( sourceHeight, prof.maxTextureDimension );
				out.srgbDecode = isSrgb;
				out.generateMipmaps = ( out.targetWidth > 1u || out.targetHeight > 1u );
				break;
			case AssetMediaKind::NormalTexture:
				out.textureFormat = prof.normalTextureFormat;
				out.targetWidth = std::min( sourceWidth, prof.maxTextureDimension );
				out.targetHeight = std::min( sourceHeight, prof.maxTextureDimension );
				out.srgbDecode = false;
				out.generateMipmaps = ( out.targetWidth > 1u || out.targetHeight > 1u );
				break;
			case AssetMediaKind::HdrCubemap:
				out.textureFormat = prof.hdrTextureFormat;
				out.targetWidth = std::min( sourceWidth, prof.maxTextureDimension );
				out.targetHeight = std::min( sourceHeight, prof.maxTextureDimension );
				out.srgbDecode = false;
				out.generateMipmaps = ( out.targetWidth > 1u || out.targetHeight > 1u );
				break;
			case AssetMediaKind::ShaderSource:
				out.shaderFormat = prof.shaderIr;
				break;
			case AssetMediaKind::MusicStream:
				out.audioFormat = prof.musicAudioFormat;
				out.audioBitrateKbps = prof.musicBitrateKbps;
				break;
			case AssetMediaKind::SfxOneShot:
				out.audioFormat = prof.sfxAudioFormat;
				out.audioBitrateKbps = prof.sfxBitrateKbps;
				break;
			case AssetMediaKind::RawBinary:
				break;
		}
		return out;
	}

	[[nodiscard]] static std::vector<TranscodePlanItem>
	planBatch( TargetPlatform platform, std::span<const TranscodeAssetInput> inputs ) {
		std::vector<TranscodePlanItem> plan;
		plan.reserve( inputs.size() );
		for ( const auto& input : inputs ) {
			plan.push_back( TranscodePlanItem{
				input.assetPath,
				planAsset( platform, input.mediaKind, input.sourceWidth, input.sourceHeight, input.isSrgb ),
			} );
		}
		return plan;
	}
};

struct PatchError {
	PatchErrorCode code = PatchErrorCode::Ok;
	std::string detail{};
};

template <class T> using PatchResult = engine::fx::Result<T, PatchError>;

struct PatchGenerationSummary {
	std::vector<uint8_t> patchBytes{};
	OrraPatchHeader header{};
	uint64_t copyOpCount = 0ull;
	uint64_t literalOpCount = 0ull;
	uint64_t copiedBytes = 0ull;
	uint64_t literalBytes = 0ull;
};

class OrraPatchEngine {
	PatcherConfig cfg_{};

	static constexpr uint64_t kDefaultMaxTargetBytes = 64ull * 1024ull * 1024ull;
	static constexpr uint64_t kAbsoluteMaxTargetBytes = 1024ull * 1024ull * 1024ull;

	[[nodiscard]] uint64_t effectiveMaxTargetBytes() const noexcept {
		const uint64_t configured =
			( cfg_.maxTargetBytes > 0ull ) ? cfg_.maxTargetBytes : kDefaultMaxTargetBytes;
		const uint64_t addressableMax = static_cast<uint64_t>( std::numeric_limits<size_t>::max() );
		return std::min<uint64_t>( configured, std::min<uint64_t>( kAbsoluteMaxTargetBytes, addressableMax ) );
	}

public:
	explicit OrraPatchEngine( PatcherConfig cfg = {} ) noexcept : cfg_( cfg ) {}

	[[nodiscard]] const PatcherConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] PatchResult<PatchGenerationSummary> generatePatch( std::span<const uint8_t> base,
																	 std::span<const uint8_t> target ) const {
		if ( !cfg_.enabled ) {
			return PatchResult<PatchGenerationSummary>::failure(
				PatchError{ PatchErrorCode::Disabled, "patcher subsystem is disabled" } );
		}
		if ( cfg_.rollingWindowBytes < 4u || cfg_.minMatchBytes < cfg_.rollingWindowBytes ) {
			return PatchResult<PatchGenerationSummary>::failure(
				PatchError{ PatchErrorCode::InvalidWindowSize, "invalid rolling hash window configuration" } );
		}
		if ( static_cast<uint64_t>( target.size() ) > effectiveMaxTargetBytes() ) {
			return PatchResult<PatchGenerationSummary>::failure(
				PatchError{ PatchErrorCode::PatchExceedsLimit, "target exceeds max_patch_target_bytes" } );
		}

		const uint32_t win = cfg_.rollingWindowBytes;
		const uint32_t minMatch = cfg_.minMatchBytes;
		const uint32_t maxChain = cfg_.maxHashChainSteps;

		std::vector<uint8_t> payload;
		uint32_t opCount = 0u;
		uint64_t copyOps = 0ull;
		uint64_t literalOps = 0ull;
		uint64_t copiedTotal = 0ull;
		uint64_t literalTotal = 0ull;

		auto emitCopy = [&]( uint64_t baseOffset, uint64_t length ) {
			if ( length == 0ull ) {
				return;
			}
			payload.push_back( static_cast<uint8_t>( PatchOpKind::CopyFromBase ) );
			detail::appendUleb128( payload, baseOffset );
			detail::appendUleb128( payload, length );
			++opCount;
			++copyOps;
			copiedTotal += length;
		};

		auto emitLiteral = [&]( size_t start, size_t length ) {
			if ( length == 0u ) {
				return;
			}
			payload.push_back( static_cast<uint8_t>( PatchOpKind::InsertLiteral ) );
			detail::appendUleb128( payload, static_cast<uint64_t>( length ) );
			payload.insert( payload.end(), target.begin() + static_cast<std::ptrdiff_t>( start ),
							target.begin() + static_cast<std::ptrdiff_t>( start + length ) );
			++opCount;
			++literalOps;
			literalTotal += static_cast<uint64_t>( length );
		};

		if ( base.size() < win || target.size() < win ) {
			emitLiteral( 0u, target.size() );
		} else {
			const size_t blockCount = base.size() / win;
			size_t bucketCount = 1u;
			while ( bucketCount < blockCount * 2u ) {
				bucketCount <<= 1u;
			}
			const size_t bucketMask = bucketCount - 1u;
			constexpr uint32_t kEmptySlot = std::numeric_limits<uint32_t>::max();
			std::vector<uint32_t> buckets( bucketCount, kEmptySlot );
			std::vector<uint32_t> nextBlock( blockCount, kEmptySlot );
			std::vector<uint32_t> blockDigests( blockCount, 0u );

			for ( size_t blk = 0u; blk < blockCount; ++blk ) {
				detail::RollingHashState rh{};
				rh.seed( base, blk * win, win );
				const uint32_t h = rh.digest();
				blockDigests[blk] = h;
				const size_t slot = static_cast<size_t>( h * 2654435761u ) & bucketMask;
				nextBlock[blk] = buckets[slot];
				buckets[slot] = static_cast<uint32_t>( blk );
			}

			size_t literalStart = 0u;
			size_t pos = 0u;
			detail::RollingHashState rolling{};
			rolling.seed( target, 0u, win );

			while ( pos + win <= target.size() ) {
				const uint32_t h = rolling.digest();
				const size_t slot = static_cast<size_t>( h * 2654435761u ) & bucketMask;

				size_t bestLen = 0u;
				size_t bestBaseStart = 0u;
				size_t bestTargetStart = 0u;
				uint32_t steps = 0u;

				for ( uint32_t blk = buckets[slot]; blk != kEmptySlot && steps < maxChain;
					  blk = nextBlock[blk], ++steps ) {
					if ( blockDigests[blk] != h ) {
						continue;
					}
					const size_t basePos = static_cast<size_t>( blk ) * win;
					if ( std::memcmp( base.data() + basePos, target.data() + pos, win ) != 0 ) {
						continue;
					}

					const size_t maxBack = std::min( basePos, pos - literalStart );
					size_t back = 0u;
					while ( back < maxBack && base[basePos - 1u - back] == target[pos - 1u - back] ) {
						++back;
					}

					const size_t maxFwd = std::min( base.size() - basePos, target.size() - pos );
					size_t fwd = win;
					while ( fwd < maxFwd && base[basePos + fwd] == target[pos + fwd] ) {
						++fwd;
					}

					const size_t totalMatch = back + fwd;
					if ( totalMatch > bestLen ) {
						bestLen = totalMatch;
						bestBaseStart = basePos - back;
						bestTargetStart = pos - back;
						if ( pos + fwd == target.size() ) {
							break;
						}
					}
				}

				if ( bestLen >= minMatch ) {
					emitLiteral( literalStart, bestTargetStart - literalStart );
					emitCopy( static_cast<uint64_t>( bestBaseStart ), static_cast<uint64_t>( bestLen ) );
					pos = bestTargetStart + bestLen;
					literalStart = pos;
					if ( pos + win <= target.size() ) {
						rolling.seed( target, pos, win );
					}
				} else {
					if ( pos + win < target.size() ) {
						rolling.slide( target[pos], target[pos + win] );
					}
					++pos;
				}
			}

			if ( literalStart < target.size() ) {
				emitLiteral( literalStart, target.size() - literalStart );
			}
		}

		OrraPatchHeader hdr{};
		hdr.magic = kOrraPatchMagic;
		hdr.formatVersion = kOrraPatchFormatVersion;
		hdr.flags = 0u;
		hdr.windowBytes = win;
		hdr.opCount = opCount;
		hdr.sourceSize = static_cast<uint64_t>( base.size() );
		hdr.targetSize = static_cast<uint64_t>( target.size() );
		hdr.payloadBytes = static_cast<uint64_t>( payload.size() );
		hdr.sourceSha256 = computeSha256( base );
		hdr.targetSha256 = computeSha256( target );

		const size_t totalBytes = kOrraPatchWireHeaderBytes + payload.size() + kOrraPatchWireTrailerBytes;
		if ( cfg_.maxPatchBytes > 0ull && static_cast<uint64_t>( totalBytes ) > cfg_.maxPatchBytes ) {
			return PatchResult<PatchGenerationSummary>::failure(
				PatchError{ PatchErrorCode::PatchExceedsLimit, "generated patch exceeds max_patch_bytes" } );
		}

		std::vector<uint8_t> wire;
		wire.reserve( totalBytes );
		detail::appendLe32( wire, hdr.magic );
		detail::appendLe16( wire, hdr.formatVersion );
		detail::appendLe16( wire, hdr.flags );
		detail::appendLe32( wire, hdr.windowBytes );
		detail::appendLe32( wire, hdr.opCount );
		detail::appendLe64( wire, hdr.sourceSize );
		detail::appendLe64( wire, hdr.targetSize );
		detail::appendLe64( wire, hdr.payloadBytes );
		wire.insert( wire.end(), hdr.sourceSha256.bytes.begin(), hdr.sourceSha256.bytes.end() );
		wire.insert( wire.end(), hdr.targetSha256.bytes.begin(), hdr.targetSha256.bytes.end() );
		wire.insert( wire.end(), payload.begin(), payload.end() );

		const Sha256Digest envelopeDigest = computeSha256( wire );
		wire.insert( wire.end(), envelopeDigest.bytes.begin(), envelopeDigest.bytes.end() );

		PatchGenerationSummary summary{};
		summary.patchBytes = std::move( wire );
		summary.header = hdr;
		summary.copyOpCount = copyOps;
		summary.literalOpCount = literalOps;
		summary.copiedBytes = copiedTotal;
		summary.literalBytes = literalTotal;
		return PatchResult<PatchGenerationSummary>::success( std::move( summary ) );
	}

	[[nodiscard]] PatchResult<std::vector<uint8_t>> applyPatch( std::span<const uint8_t> base,
																std::span<const uint8_t> patch ) const {
		if ( !cfg_.enabled ) {
			return PatchResult<std::vector<uint8_t>>::failure(
				PatchError{ PatchErrorCode::Disabled, "patcher subsystem is disabled" } );
		}
		if ( cfg_.maxPatchBytes > 0ull && static_cast<uint64_t>( patch.size() ) > cfg_.maxPatchBytes ) {
			return PatchResult<std::vector<uint8_t>>::failure(
				PatchError{ PatchErrorCode::PatchExceedsLimit, "patch exceeds max_patch_bytes" } );
		}
		if ( patch.size() < kOrraPatchWireHeaderBytes + kOrraPatchWireTrailerBytes ) {
			return PatchResult<std::vector<uint8_t>>::failure(
				PatchError{ PatchErrorCode::TruncatedInput, "patch smaller than wire header + trailer" } );
		}

		OrraPatchHeader hdr{};
		size_t cursor = 0u;
		if ( !detail::readLe32( patch, cursor, hdr.magic ) ||
			 !detail::readLe16( patch, cursor, hdr.formatVersion ) ||
			 !detail::readLe16( patch, cursor, hdr.flags ) ||
			 !detail::readLe32( patch, cursor, hdr.windowBytes ) ||
			 !detail::readLe32( patch, cursor, hdr.opCount ) ||
			 !detail::readLe64( patch, cursor, hdr.sourceSize ) ||
			 !detail::readLe64( patch, cursor, hdr.targetSize ) ||
			 !detail::readLe64( patch, cursor, hdr.payloadBytes ) ) {
			return PatchResult<std::vector<uint8_t>>::failure(
				PatchError{ PatchErrorCode::TruncatedInput, "failed to read patch header" } );
		}
		std::memcpy( hdr.sourceSha256.bytes.data(), patch.data() + cursor, kSha256DigestBytes );
		cursor += kSha256DigestBytes;
		std::memcpy( hdr.targetSha256.bytes.data(), patch.data() + cursor, kSha256DigestBytes );
		cursor += kSha256DigestBytes;

		if ( hdr.magic != kOrraPatchMagic ) {
			return PatchResult<std::vector<uint8_t>>::failure(
				PatchError{ PatchErrorCode::InvalidMagic, "invalid .orrapatch magic" } );
		}
		if ( hdr.formatVersion != kOrraPatchFormatVersion ) {
			return PatchResult<std::vector<uint8_t>>::failure(
				PatchError{ PatchErrorCode::UnsupportedVersion, "unsupported .orrapatch format version" } );
		}
		if ( hdr.flags != 0u ) {
			return PatchResult<std::vector<uint8_t>>::failure(
				PatchError{ PatchErrorCode::InvalidFlags, "unsupported non-zero .orrapatch flags" } );
		}
		if ( hdr.windowBytes < 4u ) {
			return PatchResult<std::vector<uint8_t>>::failure(
				PatchError{ PatchErrorCode::InvalidWindowSize, "invalid .orrapatch windowBytes" } );
		}

		const size_t bodySize = patch.size() - kOrraPatchWireTrailerBytes;
		if ( hdr.payloadBytes != static_cast<uint64_t>( bodySize - kOrraPatchWireHeaderBytes ) ) {
			return PatchResult<std::vector<uint8_t>>::failure(
				PatchError{ PatchErrorCode::TruncatedInput, "patch payload byte length mismatch" } );
		}

		if ( base.size() != hdr.sourceSize ) {
			return PatchResult<std::vector<uint8_t>>::failure( PatchError{
				PatchErrorCode::SourceSizeMismatch, "base asset size does not match patch header" } );
		}

		if ( cfg_.verifySha256 ) {
			if ( computeSha256( base ) != hdr.sourceSha256 ) {
				return PatchResult<std::vector<uint8_t>>::failure( PatchError{
					PatchErrorCode::SourceHashMismatch, "base asset SHA-256 does not match patch header" } );
			}
			Sha256Digest storedEnvelope{};
			std::memcpy( storedEnvelope.bytes.data(), patch.data() + bodySize, kSha256DigestBytes );
			if ( computeSha256( patch.subspan( 0u, bodySize ) ) != storedEnvelope ) {
				return PatchResult<std::vector<uint8_t>>::failure( PatchError{
					PatchErrorCode::PatchHashMismatch, "patch envelope SHA-256 verification failed" } );
			}
		}

		const uint64_t maxTargetBytes = effectiveMaxTargetBytes();
		if ( hdr.targetSize > maxTargetBytes ) {
			return PatchResult<std::vector<uint8_t>>::failure( PatchError{
				PatchErrorCode::PatchExceedsLimit, "declared target size exceeds max_patch_target_bytes" } );
		}

		const std::span<const uint8_t> payload =
			patch.subspan( kOrraPatchWireHeaderBytes, bodySize - kOrraPatchWireHeaderBytes );
		std::vector<uint8_t> output;
		const size_t initialReserveCap =
			std::max<size_t>( base.size() + payload.size(), static_cast<size_t>( 1024u * 1024u ) );
		output.reserve( std::min<size_t>( static_cast<size_t>( hdr.targetSize ), initialReserveCap ) );
		size_t pcur = 0u;
		for ( uint32_t opIdx = 0u; opIdx < hdr.opCount; ++opIdx ) {
			if ( pcur >= payload.size() ) {
				return PatchResult<std::vector<uint8_t>>::failure(
					PatchError{ PatchErrorCode::TruncatedInput, "unexpected end of patch op stream" } );
			}
			const auto op = static_cast<PatchOpKind>( payload[pcur++] );
			if ( op == PatchOpKind::CopyFromBase ) {
				uint64_t baseOffset = 0ull;
				uint64_t copyLen = 0ull;
				if ( !detail::readUleb128( payload, pcur, baseOffset ) ||
					 !detail::readUleb128( payload, pcur, copyLen ) ) {
					return PatchResult<std::vector<uint8_t>>::failure(
						PatchError{ PatchErrorCode::TruncatedInput, "truncated CopyFromBase operands" } );
				}
				if ( baseOffset > base.size() || copyLen > base.size() - baseOffset ) {
					return PatchResult<std::vector<uint8_t>>::failure( PatchError{
						PatchErrorCode::OutOfBoundsCopy, "CopyFromBase exceeds base asset bounds" } );
				}
				const uint64_t produced = static_cast<uint64_t>( output.size() );
				if ( copyLen > maxTargetBytes - produced ) {
					return PatchResult<std::vector<uint8_t>>::failure( PatchError{
						PatchErrorCode::PatchExceedsLimit, "CopyFromBase exceeds max_patch_target_bytes" } );
				}
				if ( copyLen > hdr.targetSize - produced ) {
					return PatchResult<std::vector<uint8_t>>::failure( PatchError{
						PatchErrorCode::TargetSizeMismatch, "CopyFromBase exceeds declared target size" } );
				}
				const size_t off = static_cast<size_t>( baseOffset );
				const size_t len = static_cast<size_t>( copyLen );
				output.insert( output.end(), base.begin() + static_cast<std::ptrdiff_t>( off ),
							   base.begin() + static_cast<std::ptrdiff_t>( off + len ) );
			} else if ( op == PatchOpKind::InsertLiteral ) {
				uint64_t litLen = 0ull;
				if ( !detail::readUleb128( payload, pcur, litLen ) ) {
					return PatchResult<std::vector<uint8_t>>::failure(
						PatchError{ PatchErrorCode::TruncatedInput, "truncated InsertLiteral length" } );
				}
				if ( litLen > payload.size() - pcur ) {
					return PatchResult<std::vector<uint8_t>>::failure(
						PatchError{ PatchErrorCode::TruncatedInput, "InsertLiteral exceeds payload bounds" } );
				}
				const uint64_t produced = static_cast<uint64_t>( output.size() );
				if ( litLen > maxTargetBytes - produced ) {
					return PatchResult<std::vector<uint8_t>>::failure( PatchError{
						PatchErrorCode::PatchExceedsLimit, "InsertLiteral exceeds max_patch_target_bytes" } );
				}
				if ( litLen > hdr.targetSize - produced ) {
					return PatchResult<std::vector<uint8_t>>::failure( PatchError{
						PatchErrorCode::TargetSizeMismatch, "InsertLiteral exceeds declared target size" } );
				}
				const size_t len = static_cast<size_t>( litLen );
				output.insert( output.end(), payload.begin() + static_cast<std::ptrdiff_t>( pcur ),
							   payload.begin() + static_cast<std::ptrdiff_t>( pcur + len ) );
				pcur += len;
			} else {
				return PatchResult<std::vector<uint8_t>>::failure(
					PatchError{ PatchErrorCode::CorruptOpcode, "unknown .orrapatch opcode" } );
			}
		}

		if ( pcur != payload.size() ) {
			return PatchResult<std::vector<uint8_t>>::failure(
				PatchError{ PatchErrorCode::CorruptOpcode, "unconsumed trailing bytes in patch payload" } );
		}
		if ( output.size() != hdr.targetSize ) {
			return PatchResult<std::vector<uint8_t>>::failure( PatchError{
				PatchErrorCode::TargetSizeMismatch, "reconstructed size differs from targetSize" } );
		}
		if ( cfg_.verifySha256 && computeSha256( output ) != hdr.targetSha256 ) {
			return PatchResult<std::vector<uint8_t>>::failure(
				PatchError{ PatchErrorCode::TargetHashMismatch,
							"reconstructed output SHA-256 does not match targetSha256" } );
		}

		return PatchResult<std::vector<uint8_t>>::success( std::move( output ) );
	}
};

// Pillar 2: Unicode i18n/L10n engine and UAX #9-inspired bidirectional segmentation.

enum class I18nErrorCode : uint8_t {
	Ok = 0u,
	Disabled = 1u,
	InvalidLocaleTag = 2u,
	InvalidDate = 3u,
	NonFiniteNumber = 4u,
	RangeViolation = 5u,
};

struct I18nError {
	I18nErrorCode code = I18nErrorCode::Ok;
	std::string detail{};
};

template <class T> using I18nResult = engine::fx::Result<T, I18nError>;

struct DecodedCodePoint {
	uint32_t codePoint = 0xFFFDu;
	uint32_t byteOffset = 0u;
	uint32_t byteLength = 0u;
};

[[nodiscard]] inline std::vector<DecodedCodePoint> decodeUtf8( std::string_view utf8 ) {
	std::vector<DecodedCodePoint> out;
	out.reserve( utf8.size() );
	size_t i = 0u;
	while ( i < utf8.size() ) {
		const uint8_t b0 = static_cast<uint8_t>( utf8[i] );
		const uint32_t start = static_cast<uint32_t>( i );
		if ( b0 < 0x80u ) {
			out.push_back( DecodedCodePoint{ b0, start, 1u } );
			i += 1u;
		} else if ( ( b0 & 0xE0u ) == 0xC0u && i + 1u < utf8.size() ) {
			const uint8_t b1 = static_cast<uint8_t>( utf8[i + 1u] );
			const uint32_t cp = ( static_cast<uint32_t>( b0 & 0x1Fu ) << 6u ) | ( b1 & 0x3Fu );
			if ( ( b1 & 0xC0u ) == 0x80u && cp >= 0x80u ) {
				out.push_back( DecodedCodePoint{ cp, start, 2u } );
				i += 2u;
			} else {
				out.push_back( DecodedCodePoint{ 0xFFFDu, start, 1u } );
				i += 1u;
			}
		} else if ( ( b0 & 0xF0u ) == 0xE0u && i + 2u < utf8.size() ) {
			const uint8_t b1 = static_cast<uint8_t>( utf8[i + 1u] );
			const uint8_t b2 = static_cast<uint8_t>( utf8[i + 2u] );
			const uint32_t cp = ( static_cast<uint32_t>( b0 & 0x0Fu ) << 12u ) |
								( static_cast<uint32_t>( b1 & 0x3Fu ) << 6u ) | ( b2 & 0x3Fu );
			if ( ( b1 & 0xC0u ) == 0x80u && ( b2 & 0xC0u ) == 0x80u && cp >= 0x800u &&
				 !( cp >= 0xD800u && cp <= 0xDFFFu ) ) {
				out.push_back( DecodedCodePoint{ cp, start, 3u } );
				i += 3u;
			} else {
				out.push_back( DecodedCodePoint{ 0xFFFDu, start, 1u } );
				i += 1u;
			}
		} else if ( ( b0 & 0xF8u ) == 0xF0u && i + 3u < utf8.size() ) {
			const uint8_t b1 = static_cast<uint8_t>( utf8[i + 1u] );
			const uint8_t b2 = static_cast<uint8_t>( utf8[i + 2u] );
			const uint8_t b3 = static_cast<uint8_t>( utf8[i + 3u] );
			const uint32_t cp = ( static_cast<uint32_t>( b0 & 0x07u ) << 18u ) |
								( static_cast<uint32_t>( b1 & 0x3Fu ) << 12u ) |
								( static_cast<uint32_t>( b2 & 0x3Fu ) << 6u ) | ( b3 & 0x3Fu );
			if ( ( b1 & 0xC0u ) == 0x80u && ( b2 & 0xC0u ) == 0x80u && ( b3 & 0xC0u ) == 0x80u &&
				 cp >= 0x10000u && cp <= 0x10FFFFu ) {
				out.push_back( DecodedCodePoint{ cp, start, 4u } );
				i += 4u;
			} else {
				out.push_back( DecodedCodePoint{ 0xFFFDu, start, 1u } );
				i += 1u;
			}
		} else {
			out.push_back( DecodedCodePoint{ 0xFFFDu, start, 1u } );
			i += 1u;
		}
	}
	return out;
}

// RFC 5646 BCP-47 normalized locale tag (language[-Script][-REGION]).
struct LocaleTag {
	std::string language{};
	std::string script{};
	std::string region{};

	[[nodiscard]] bool operator==( const LocaleTag& ) const noexcept = default;

	[[nodiscard]] std::string canonical() const {
		std::string out = language;
		if ( !script.empty() ) {
			out.push_back( '-' );
			out.append( script );
		}
		if ( !region.empty() ) {
			out.push_back( '-' );
			out.append( region );
		}
		return out;
	}

	[[nodiscard]] static I18nResult<LocaleTag> parse( std::string_view raw ) {
		if ( raw.empty() ) {
			return I18nResult<LocaleTag>::failure(
				I18nError{ I18nErrorCode::InvalidLocaleTag, "locale tag must not be empty" } );
		}
		std::vector<std::string_view> subtags;
		size_t pos = 0u;
		while ( pos <= raw.size() ) {
			const size_t sep = raw.find_first_of( "-_", pos );
			const std::string_view tok =
				( sep == std::string_view::npos ) ? raw.substr( pos ) : raw.substr( pos, sep - pos );
			if ( tok.empty() ) {
				return I18nResult<LocaleTag>::failure(
					I18nError{ I18nErrorCode::InvalidLocaleTag, "empty subtag in BCP-47 locale tag" } );
			}
			for ( const char ch : tok ) {
				const bool alnum =
					( ch >= 'a' && ch <= 'z' ) || ( ch >= 'A' && ch <= 'Z' ) || ( ch >= '0' && ch <= '9' );
				if ( !alnum ) {
					return I18nResult<LocaleTag>::failure( I18nError{
						I18nErrorCode::InvalidLocaleTag, "non-alphanumeric character in BCP-47 locale tag" } );
				}
			}
			subtags.push_back( tok );
			if ( sep == std::string_view::npos ) {
				break;
			}
			pos = sep + 1u;
		}

		auto toLowerStr = []( std::string_view s ) {
			std::string out( s );
			for ( char& c : out ) {
				if ( c >= 'A' && c <= 'Z' ) {
					c = static_cast<char>( c - 'A' + 'a' );
				}
			}
			return out;
		};
		auto toUpperStr = []( std::string_view s ) {
			std::string out( s );
			for ( char& c : out ) {
				if ( c >= 'a' && c <= 'z' ) {
					c = static_cast<char>( c - 'a' + 'A' );
				}
			}
			return out;
		};
		auto toTitleStr = [&]( std::string_view s ) {
			std::string out = toLowerStr( s );
			if ( !out.empty() && out[0] >= 'a' && out[0] <= 'z' ) {
				out[0] = static_cast<char>( out[0] - 'a' + 'A' );
			}
			return out;
		};

		if ( subtags[0].size() < 2u || subtags[0].size() > 3u ) {
			return I18nResult<LocaleTag>::failure(
				I18nError{ I18nErrorCode::InvalidLocaleTag, "BCP-47 language subtag must be 2-3 letters" } );
		}
		for ( const char ch : subtags[0] ) {
			if ( !( ( ch >= 'a' && ch <= 'z' ) || ( ch >= 'A' && ch <= 'Z' ) ) ) {
				return I18nResult<LocaleTag>::failure(
					I18nError{ I18nErrorCode::InvalidLocaleTag, "BCP-47 language subtag must be alphabetic" } );
			}
		}

		LocaleTag tag{};
		tag.language = toLowerStr( subtags[0] );

		size_t idx = 1u;
		if ( idx < subtags.size() && subtags[idx].size() == 4u ) {
			bool allAlpha = true;
			for ( const char ch : subtags[idx] ) {
				if ( !( ( ch >= 'a' && ch <= 'z' ) || ( ch >= 'A' && ch <= 'Z' ) ) ) {
					allAlpha = false;
				}
			}
			if ( allAlpha ) {
				tag.script = toTitleStr( subtags[idx++] );
			}
		}
		if ( idx < subtags.size() && ( subtags[idx].size() == 2u || subtags[idx].size() == 3u ) ) {
			tag.region = toUpperStr( subtags[idx++] );
		}
		return I18nResult<LocaleTag>::success( std::move( tag ) );
	}
};

[[nodiscard]] inline std::vector<std::string> buildBcp47FallbackChain( std::string_view requestedLocale,
																	   const I18nConfig& cfg = {} ) {
	std::vector<std::string> chain;
	auto appendUnique = [&]( const std::string& tag ) {
		if ( tag.empty() || chain.size() >= cfg.maxFallbackChainLength ) {
			return;
		}
		if ( std::find( chain.begin(), chain.end(), tag ) == chain.end() ) {
			chain.push_back( tag );
		}
	};

	auto appendTagHierarchy = [&]( std::string_view raw ) {
		auto parsed = LocaleTag::parse( raw );
		if ( !parsed ) {
			return;
		}
		const LocaleTag& t = parsed.value();
		appendUnique( t.canonical() );
		if ( !t.script.empty() && !t.region.empty() ) {
			appendUnique( t.language + "-" + t.script );
		}
		appendUnique( t.language );
	};

	appendTagHierarchy( requestedLocale );
	appendTagHierarchy( cfg.defaultLocale );
	appendTagHierarchy( cfg.fallbackLocale );
	return chain;
}

[[nodiscard]] inline PluralRuleSet pluralRuleSetForLanguage( std::string_view language ) noexcept {
	if ( language == "ar" ) {
		return PluralRuleSet::ArabicSixForm;
	}
	if ( language == "pl" ) {
		return PluralRuleSet::SlavicWestPolish;
	}
	if ( language == "ru" || language == "uk" || language == "be" ) {
		return PluralRuleSet::SlavicEast;
	}
	if ( language == "sr" || language == "hr" || language == "bs" || language == "sh" ) {
		return PluralRuleSet::SlavicSouth;
	}
	if ( language == "fr" ) {
		return PluralRuleSet::French;
	}
	if ( language == "ja" || language == "zh" || language == "ko" || language == "vi" || language == "th" ) {
		return PluralRuleSet::OneFormCjk;
	}
	return PluralRuleSet::TwoFormEnglish;
}

// CLDR cardinal integer plural rule evaluation.
[[nodiscard]] inline PluralCategory selectPluralCategory( PluralRuleSet rules, int64_t count ) noexcept {
	const uint64_t n =
		( count < 0 ) ? ( static_cast<uint64_t>( -( count + 1 ) ) + 1ull ) : static_cast<uint64_t>( count );
	const uint64_t mod10 = n % 10ull;
	const uint64_t mod100 = n % 100ull;

	switch ( rules ) {
		case PluralRuleSet::OneFormCjk:
			return PluralCategory::Other;
		case PluralRuleSet::TwoFormEnglish:
			return ( n == 1ull ) ? PluralCategory::One : PluralCategory::Other;
		case PluralRuleSet::French:
			if ( n == 0ull || n == 1ull ) {
				return PluralCategory::One;
			}
			if ( n >= 1000000ull && ( n % 1000000ull ) == 0ull ) {
				return PluralCategory::Many;
			}
			return PluralCategory::Other;
		case PluralRuleSet::SlavicEast:
			if ( mod10 == 1ull && mod100 != 11ull ) {
				return PluralCategory::One;
			}
			if ( mod10 >= 2ull && mod10 <= 4ull && !( mod100 >= 12ull && mod100 <= 14ull ) ) {
				return PluralCategory::Few;
			}
			return PluralCategory::Many;
		case PluralRuleSet::SlavicSouth:
			// CLDR Bosnian / Croatian / Serbian (bs, hr, sr, sh): one, few, other (no `many` category).
			if ( mod10 == 1ull && mod100 != 11ull ) {
				return PluralCategory::One;
			}
			if ( mod10 >= 2ull && mod10 <= 4ull && !( mod100 >= 12ull && mod100 <= 14ull ) ) {
				return PluralCategory::Few;
			}
			return PluralCategory::Other;
		case PluralRuleSet::SlavicWestPolish:
			if ( n == 1ull ) {
				return PluralCategory::One;
			}
			if ( mod10 >= 2ull && mod10 <= 4ull && !( mod100 >= 12ull && mod100 <= 14ull ) ) {
				return PluralCategory::Few;
			}
			return PluralCategory::Many;
		case PluralRuleSet::ArabicSixForm:
			if ( n == 0ull ) {
				return PluralCategory::Zero;
			}
			if ( n == 1ull ) {
				return PluralCategory::One;
			}
			if ( n == 2ull ) {
				return PluralCategory::Two;
			}
			if ( mod100 >= 3ull && mod100 <= 10ull ) {
				return PluralCategory::Few;
			}
			if ( mod100 >= 11ull && mod100 <= 99ull ) {
				return PluralCategory::Many;
			}
			return PluralCategory::Other;
	}
	return PluralCategory::Other;
}

[[nodiscard]] inline PluralCategory selectPluralCategory( std::string_view localeTag, int64_t count ) {
	auto parsed = LocaleTag::parse( localeTag );
	if ( !parsed ) {
		return selectPluralCategory( PluralRuleSet::TwoFormEnglish, count );
	}
	return selectPluralCategory( pluralRuleSetForLanguage( parsed.value().language ), count );
}

struct PluralForms {
	std::optional<std::string> zero{};
	std::optional<std::string> one{};
	std::optional<std::string> two{};
	std::optional<std::string> few{};
	std::optional<std::string> many{};
	std::string other{};

	[[nodiscard]] const std::string& resolve( PluralCategory cat ) const noexcept {
		switch ( cat ) {
			case PluralCategory::Zero:
				return zero.has_value() ? *zero : other;
			case PluralCategory::One:
				return one.has_value() ? *one : other;
			case PluralCategory::Two:
				return two.has_value() ? *two : other;
			case PluralCategory::Few:
				return few.has_value() ? *few : other;
			case PluralCategory::Many:
				return many.has_value() ? *many : other;
			case PluralCategory::Other:
				return other;
		}
		return other;
	}
};

struct NamedFormatArg {
	std::string_view name{};
	std::string value{};
};

struct LocaleNumberStyle {
	std::string_view decimalSep = ".";
	std::string_view groupSep = ",";
	std::string_view defaultCurrencySymbol = "$";
	bool currencyPrefix = true;
	std::string_view currencySpace = "";
	enum class DateOrder : uint8_t { Ymd, Mdy, Dmy } shortDateOrder = DateOrder::Mdy;
	char dateSep = '/';
	std::array<std::string_view, 12> monthAbbrev = {
		"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
	};
};

[[nodiscard]] inline LocaleNumberStyle numberStyleForLocale( std::string_view localeTag ) {
	auto parsed = LocaleTag::parse( localeTag );
	if ( !parsed ) {
		return LocaleNumberStyle{};
	}
	const LocaleTag& tag = parsed.value();
	if ( tag.language == "fr" && tag.region == "CA" ) {
		return LocaleNumberStyle{
			",",
			"\u00A0",
			"$",
			false,
			"\u00A0",
			LocaleNumberStyle::DateOrder::Ymd,
			'-',
			std::array<std::string_view, 12>{ { "janv.", "f\u00E9vr.", "mars", "avr.", "mai", "juin", "juill.",
												"ao\u00FBt", "sept.", "oct.", "nov.", "d\u00E9c." } },
		};
	}
	if ( tag.language == "fr" ) {
		return LocaleNumberStyle{
			",",
			"\u00A0",
			"\u20AC",
			false,
			"\u00A0",
			LocaleNumberStyle::DateOrder::Dmy,
			'/',
			std::array<std::string_view, 12>{ { "janv.", "f\u00E9vr.", "mars", "avr.", "mai", "juin", "juill.",
												"ao\u00FBt", "sept.", "oct.", "nov.", "d\u00E9c." } },
		};
	}
	if ( tag.language == "de" ) {
		return LocaleNumberStyle{
			",",
			".",
			"\u20AC",
			false,
			"\u00A0",
			LocaleNumberStyle::DateOrder::Dmy,
			'.',
			std::array<std::string_view, 12>{ { "Jan.", "Feb.", "M\u00E4rz", "Apr.", "Mai", "Juni", "Juli",
												"Aug.", "Sept.", "Okt.", "Nov.", "Dez." } },
		};
	}
	if ( tag.language == "ru" ) {
		return LocaleNumberStyle{
			",",
			"\xC2\xA0",
			"\xE2\x82\xBD",
			false,
			"\xC2\xA0",
			LocaleNumberStyle::DateOrder::Dmy,
			'.',
			std::array<std::string_view, 12>{
				{ "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" } },
		};
	}
	if ( tag.language == "ja" ) {
		return LocaleNumberStyle{
			".",
			",",
			"\xC2\xA5",
			true,
			"",
			LocaleNumberStyle::DateOrder::Ymd,
			'/',
			std::array<std::string_view, 12>{ { "1\xE6\x9C\x88", "2\xE6\x9C\x88", "3\xE6\x9C\x88",
												"4\xE6\x9C\x88", "5\xE6\x9C\x88", "6\xE6\x9C\x88",
												"7\xE6\x9C\x88", "8\xE6\x9C\x88", "9\xE6\x9C\x88",
												"10\xE6\x9C\x88", "11\xE6\x9C\x88", "12\xE6\x9C\x88" } },
		};
	}
	if ( tag.language == "ar" ) {
		return LocaleNumberStyle{
			".",
			",",
			"SAR",
			false,
			" ",
			LocaleNumberStyle::DateOrder::Dmy,
			'/',
			std::array<std::string_view, 12>{
				{ "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" } },
		};
	}
	return LocaleNumberStyle{};
}

[[nodiscard]] inline std::string_view currencySymbolForIsoCode( std::string_view isoCode,
																std::string_view fallbackSymbol ) noexcept {
	if ( isoCode == "USD" || isoCode == "CAD" ) {
		return "$";
	}
	if ( isoCode == "EUR" ) {
		return "\xE2\x82\xAC";
	}
	if ( isoCode == "GBP" ) {
		return "\xC2\xA3";
	}
	if ( isoCode == "JPY" ) {
		return "\xC2\xA5";
	}
	if ( isoCode == "RUB" ) {
		return "\xE2\x82\xBD";
	}
	return isoCode.empty() ? fallbackSymbol : isoCode;
}

namespace detail {

[[nodiscard]] inline std::string groupIntegerDigits( std::string_view digits, std::string_view groupSep ) {
	if ( digits.size() <= 3u || groupSep.empty() ) {
		return std::string( digits );
	}
	std::string out;
	const size_t firstGroup = ( digits.size() % 3u == 0u ) ? 3u : ( digits.size() % 3u );
	out.reserve( digits.size() + ( digits.size() / 3u ) * groupSep.size() );
	out.append( digits.substr( 0u, firstGroup ) );
	for ( size_t i = firstGroup; i < digits.size(); i += 3u ) {
		out.append( groupSep );
		out.append( digits.substr( i, 3u ) );
	}
	return out;
}

[[nodiscard]] constexpr bool isLeapYear( int32_t year ) noexcept {
	return ( year % 4 == 0 && year % 100 != 0 ) || ( year % 400 == 0 );
}

[[nodiscard]] constexpr uint8_t daysInCivilMonth( int32_t year, uint8_t month ) noexcept {
	switch ( month ) {
		case 1u:
		case 3u:
		case 5u:
		case 7u:
		case 8u:
		case 10u:
		case 12u:
			return 31u;
		case 4u:
		case 6u:
		case 9u:
		case 11u:
			return 30u;
		case 2u:
			return isLeapYear( year ) ? 29u : 28u;
		default:
			return 0u;
	}
}

inline void appendPaddedUint( std::string& out, uint32_t value, size_t width ) {
	std::array<char, 16> buf{};
	auto [end, ec] = std::to_chars( buf.data(), buf.data() + buf.size(), value );
	const size_t len = ( ec == std::errc{} ) ? static_cast<size_t>( end - buf.data() ) : 0u;
	for ( size_t i = len; i < width; ++i ) {
		out.push_back( '0' );
	}
	out.append( buf.data(), len );
}

} // namespace detail

// UAX #9 character bidi classification.
[[nodiscard]] constexpr BidiClass classifyBidiCodePoint( uint32_t cp ) noexcept {
	if ( cp == 0x000Au || cp == 0x000Du || cp == 0x0085u || cp == 0x2029u ) {
		return BidiClass::B;
	}
	if ( cp == 0x2066u ) {
		return BidiClass::LRI;
	}
	if ( cp == 0x2067u ) {
		return BidiClass::RLI;
	}
	if ( cp == 0x2068u ) {
		return BidiClass::FSI;
	}
	if ( cp == 0x2069u ) {
		return BidiClass::PDI;
	}
	if ( cp == 0x202Au ) {
		return BidiClass::LRE;
	}
	if ( cp == 0x202Bu ) {
		return BidiClass::RLE;
	}
	if ( cp == 0x202Cu ) {
		return BidiClass::PDF;
	}
	if ( cp == 0x202Du ) {
		return BidiClass::LRO;
	}
	if ( cp == 0x202Eu ) {
		return BidiClass::RLO;
	}
	if ( cp == ' ' || cp == '\t' || cp == '\f' || cp == 0x2000u || ( cp >= 0x2001u && cp <= 0x200Au ) ) {
		return BidiClass::WS;
	}
	if ( cp >= '0' && cp <= '9' ) {
		return BidiClass::EN;
	}
	if ( ( cp >= 0x0660u && cp <= 0x0669u ) || ( cp >= 0x06F0u && cp <= 0x06F9u ) ) {
		return BidiClass::AN;
	}
	if ( cp == '+' || cp == '-' ) {
		return BidiClass::ES;
	}
	if ( cp == '#' || cp == '$' || cp == '%' || cp == 0x00A2u || cp == 0x00A3u || cp == 0x00A5u ||
		 cp == 0x20ACu ) {
		return BidiClass::ET;
	}
	if ( cp == ',' || cp == '.' || cp == ':' || cp == '/' || cp == 0x00A0u ) {
		return BidiClass::CS;
	}
	// Hebrew, Syriac, Thaana, NKo, Samaritan, Mandaic (Strong R).
	if ( ( cp >= 0x0590u && cp <= 0x05FFu ) || ( cp >= 0x07C0u && cp <= 0x085Fu ) ||
		 ( cp >= 0xFB1Du && cp <= 0xFB4Fu ) ) {
		return BidiClass::R;
	}
	// Arabic, Syriac/Arabic Supplement, Arabic Extended, Presentation Forms (Strong AL).
	if ( ( cp >= 0x0600u && cp <= 0x07BFu ) || ( cp >= 0x0860u && cp <= 0x08FFu ) ||
		 ( cp >= 0xFB50u && cp <= 0xFDFFu ) || ( cp >= 0xFE70u && cp <= 0xFEFFu ) ) {
		return BidiClass::AL;
	}
	// Basic Latin, Latin Extended, Greek, Cyrillic, Armenian, Devanagari, CJK, Kana, Hangul (Strong L).
	if ( ( cp >= 'A' && cp <= 'Z' ) || ( cp >= 'a' && cp <= 'z' ) || ( cp >= 0x00C0u && cp <= 0x058Fu ) ||
		 ( cp >= 0x0900u && cp <= 0x1FFFu ) || ( cp >= 0x2C00u && cp <= 0xD7FFu ) ||
		 ( cp >= 0xF900u && cp <= 0xFAFFu ) ) {
		return BidiClass::L;
	}
	return BidiClass::ON;
}

struct BidiParagraphResult {
	TextDirection baseDirection = TextDirection::Ltr;
	std::vector<BidiRun> logicalRuns{};
	std::vector<BidiRun> visualRuns{};
};

// UAX #9-inspired bidirectional run segmentation and L2 visual reordering.
[[nodiscard]] inline BidiParagraphResult
segmentBidiParagraph( std::string_view utf8Text,
					  std::optional<TextDirection> explicitBaseDirection = std::nullopt,
					  uint32_t maxNestingDepth = kBidiMaxSpecDepth ) {
	BidiParagraphResult result{};
	const std::vector<DecodedCodePoint> cps = decodeUtf8( utf8Text );
	if ( cps.empty() ) {
		result.baseDirection = explicitBaseDirection.value_or( TextDirection::Ltr );
		return result;
	}

	const size_t n = cps.size();
	std::vector<BidiClass> origClasses( n, BidiClass::ON );
	for ( size_t i = 0u; i < n; ++i ) {
		origClasses[i] = classifyBidiCodePoint( cps[i].codePoint );
	}

	// Single O(N) pass resolving paragraph base direction (UAX #9 P2/P3) and every FSI
	// isolate's first strong direction bounded strictly by its matching PDI (UAX #9 X5c),
	// preventing both cross-PDI leakage and O(N^2) scans on repeated U+2068 (FSI).
	// Encoding: 0 = unset (defaults to Ltr), 1 = resolved Ltr, 2 = resolved Rtl.
	std::vector<uint8_t> fsiResolvedDir( n, 0u );
	std::vector<size_t> isolateStack;
	TextDirection detectedBaseDir = TextDirection::Ltr;
	bool baseDirResolved = false;

	for ( size_t i = 0u; i < n; ++i ) {
		const BidiClass bc = origClasses[i];
		if ( bc == BidiClass::LRI || bc == BidiClass::RLI || bc == BidiClass::FSI ) {
			isolateStack.push_back( i );
		} else if ( bc == BidiClass::PDI ) {
			if ( !isolateStack.empty() ) {
				isolateStack.pop_back();
			}
		} else if ( bc == BidiClass::L || bc == BidiClass::R || bc == BidiClass::AL ) {
			const bool isRtlStrong = ( bc == BidiClass::R || bc == BidiClass::AL );
			if ( isolateStack.empty() ) {
				if ( !baseDirResolved ) {
					detectedBaseDir = isRtlStrong ? TextDirection::Rtl : TextDirection::Ltr;
					baseDirResolved = true;
				}
			} else {
				const size_t openIdx = isolateStack.back();
				if ( origClasses[openIdx] == BidiClass::FSI && fsiResolvedDir[openIdx] == 0u ) {
					fsiResolvedDir[openIdx] = isRtlStrong ? 2u : 1u;
				}
			}
		}
	}

	const TextDirection baseDir = explicitBaseDirection.value_or( detectedBaseDir );
	result.baseDirection = baseDir;
	const uint8_t baseLevel = ( baseDir == TextDirection::Rtl ) ? 1u : 0u;
	const uint8_t clampedMaxDepth = static_cast<uint8_t>(
		std::min<uint32_t>( std::max<uint32_t>( 1u, maxNestingDepth ), kBidiMaxSpecDepth ) );

	enum class OverrideMode : uint8_t { Neutral, Ltr, Rtl };
	struct StatusEntry {
		uint8_t level = 0u;
		OverrideMode overrideMode = OverrideMode::Neutral;
		bool isolate = false;
	};

	std::vector<StatusEntry> stack;
	stack.reserve( clampedMaxDepth + 1u );
	stack.push_back( StatusEntry{ baseLevel, OverrideMode::Neutral, false } );

	std::vector<uint8_t> levels( n, baseLevel );
	std::vector<BidiClass> resolved( origClasses );

	uint32_t overflowIsolates = 0u;
	uint32_t overflowEmbeddings = 0u;
	uint32_t validIsolates = 0u;

	auto nextEven = []( uint8_t lvl ) noexcept -> uint8_t {
		return static_cast<uint8_t>( ( lvl + 2u ) & ~1u );
	};
	auto nextOdd = []( uint8_t lvl ) noexcept -> uint8_t { return static_cast<uint8_t>( ( lvl + 1u ) | 1u ); };

	for ( size_t i = 0u; i < n; ++i ) {
		const BidiClass bc = origClasses[i];
		const StatusEntry top = stack.back();

		if ( bc == BidiClass::RLE || bc == BidiClass::LRE || bc == BidiClass::RLO || bc == BidiClass::LRO ) {
			const bool isRtl = ( bc == BidiClass::RLE || bc == BidiClass::RLO );
			const uint8_t nextLvl = isRtl ? nextOdd( top.level ) : nextEven( top.level );
			levels[i] = top.level;
			resolved[i] = BidiClass::ON;
			if ( nextLvl <= clampedMaxDepth && overflowIsolates == 0u && overflowEmbeddings == 0u ) {
				const OverrideMode om = ( bc == BidiClass::LRO )   ? OverrideMode::Ltr
										: ( bc == BidiClass::RLO ) ? OverrideMode::Rtl
																   : OverrideMode::Neutral;
				stack.push_back( StatusEntry{ nextLvl, om, false } );
			} else if ( overflowIsolates == 0u ) {
				++overflowEmbeddings;
			}
		} else if ( bc == BidiClass::RLI || bc == BidiClass::LRI || bc == BidiClass::FSI ) {
			levels[i] = top.level;
			resolved[i] = BidiClass::ON;
			bool isRtl = ( bc == BidiClass::RLI );
			if ( bc == BidiClass::FSI ) {
				isRtl = ( fsiResolvedDir[i] == 2u );
			}
			const uint8_t nextLvl = isRtl ? nextOdd( top.level ) : nextEven( top.level );
			if ( nextLvl <= clampedMaxDepth && overflowIsolates == 0u && overflowEmbeddings == 0u ) {
				++validIsolates;
				stack.push_back( StatusEntry{ nextLvl, OverrideMode::Neutral, true } );
			} else {
				++overflowIsolates;
			}
		} else if ( bc == BidiClass::PDI ) {
			if ( overflowIsolates > 0u ) {
				--overflowIsolates;
			} else if ( validIsolates > 0u ) {
				overflowEmbeddings = 0u;
				while ( stack.size() > 1u && !stack.back().isolate ) {
					stack.pop_back();
				}
				if ( stack.size() > 1u ) {
					stack.pop_back();
				}
				--validIsolates;
			}
			levels[i] = stack.back().level;
			resolved[i] = BidiClass::ON;
		} else if ( bc == BidiClass::PDF ) {
			levels[i] = top.level;
			resolved[i] = BidiClass::ON;
			if ( overflowIsolates == 0u ) {
				if ( overflowEmbeddings > 0u ) {
					--overflowEmbeddings;
				} else if ( stack.size() > 1u && !stack.back().isolate ) {
					stack.pop_back();
				}
			}
		} else if ( bc == BidiClass::B ) {
			levels[i] = baseLevel;
			resolved[i] = BidiClass::B;
		} else {
			levels[i] = top.level;
			if ( top.overrideMode == OverrideMode::Ltr ) {
				resolved[i] = BidiClass::L;
			} else if ( top.overrideMode == OverrideMode::Rtl ) {
				resolved[i] = BidiClass::R;
			}
		}
	}

	// Weak resolution (W2..W7) within each explicit level run.
	size_t runStart = 0u;
	while ( runStart < n ) {
		const uint8_t runLvl = levels[runStart];
		size_t runEnd = runStart + 1u;
		while ( runEnd < n && levels[runEnd] == runLvl ) {
			++runEnd;
		}
		const BidiClass sos = ( ( runLvl & 1u ) != 0u ) ? BidiClass::R : BidiClass::L;
		const BidiClass eos = sos;

		// W2: EN following AL becomes AN.
		BidiClass lastStrong = sos;
		for ( size_t i = runStart; i < runEnd; ++i ) {
			if ( resolved[i] == BidiClass::L || resolved[i] == BidiClass::R || resolved[i] == BidiClass::AL ) {
				lastStrong = resolved[i];
			} else if ( resolved[i] == BidiClass::EN && lastStrong == BidiClass::AL ) {
				resolved[i] = BidiClass::AN;
			}
		}
		// W3: AL becomes R.
		for ( size_t i = runStart; i < runEnd; ++i ) {
			if ( resolved[i] == BidiClass::AL ) {
				resolved[i] = BidiClass::R;
			}
		}
		// W4: ES between ENs becomes EN; CS between same numeric types becomes that numeric type.
		for ( size_t i = runStart + 1u; i + 1u < runEnd; ++i ) {
			if ( resolved[i] == BidiClass::ES && resolved[i - 1u] == BidiClass::EN &&
				 resolved[i + 1u] == BidiClass::EN ) {
				resolved[i] = BidiClass::EN;
			} else if ( resolved[i] == BidiClass::CS ) {
				if ( resolved[i - 1u] == BidiClass::EN && resolved[i + 1u] == BidiClass::EN ) {
					resolved[i] = BidiClass::EN;
				} else if ( resolved[i - 1u] == BidiClass::AN && resolved[i + 1u] == BidiClass::AN ) {
					resolved[i] = BidiClass::AN;
				}
			}
		}
		// W5: ET sequences adjacent to EN become EN.
		for ( size_t i = runStart; i < runEnd; ++i ) {
			if ( resolved[i] != BidiClass::ET ) {
				continue;
			}
			size_t j = i;
			while ( j < runEnd && resolved[j] == BidiClass::ET ) {
				++j;
			}
			const bool adjLeft = ( i > runStart && resolved[i - 1u] == BidiClass::EN );
			const bool adjRight = ( j < runEnd && resolved[j] == BidiClass::EN );
			if ( adjLeft || adjRight ) {
				for ( size_t k = i; k < j; ++k ) {
					resolved[k] = BidiClass::EN;
				}
			}
			i = j - 1u;
		}
		// W6: remaining ES/ET/CS become ON.
		for ( size_t i = runStart; i < runEnd; ++i ) {
			if ( resolved[i] == BidiClass::ES || resolved[i] == BidiClass::ET ||
				 resolved[i] == BidiClass::CS ) {
				resolved[i] = BidiClass::ON;
			}
		}
		// W7: EN following strong L becomes L.
		BidiClass prevStrong = sos;
		for ( size_t i = runStart; i < runEnd; ++i ) {
			if ( resolved[i] == BidiClass::L || resolved[i] == BidiClass::R ) {
				prevStrong = resolved[i];
			} else if ( resolved[i] == BidiClass::EN && prevStrong == BidiClass::L ) {
				resolved[i] = BidiClass::L;
			}
		}

		// N1 & N2: resolve neutral/whitespace runs using surrounding strong types (EN/AN count as R).
		auto strongForNeutral = []( BidiClass bc ) noexcept -> std::optional<BidiClass> {
			if ( bc == BidiClass::L ) {
				return BidiClass::L;
			}
			if ( bc == BidiClass::R || bc == BidiClass::EN || bc == BidiClass::AN ) {
				return BidiClass::R;
			}
			return std::nullopt;
		};
		const BidiClass embedStrong = ( ( runLvl & 1u ) != 0u ) ? BidiClass::R : BidiClass::L;
		for ( size_t i = runStart; i < runEnd; ++i ) {
			if ( strongForNeutral( resolved[i] ).has_value() ) {
				continue;
			}
			size_t j = i;
			while ( j < runEnd && !strongForNeutral( resolved[j] ).has_value() ) {
				++j;
			}
			const BidiClass leftStrong =
				( i > runStart ) ? strongForNeutral( resolved[i - 1u] ).value_or( sos ) : sos;
			const BidiClass rightStrong =
				( j < runEnd ) ? strongForNeutral( resolved[j] ).value_or( eos ) : eos;
			const BidiClass fill = ( leftStrong == rightStrong ) ? leftStrong : embedStrong;
			for ( size_t k = i; k < j; ++k ) {
				resolved[k] = fill;
			}
			i = j - 1u;
		}

		// I1 & I2: resolve implicit embedding levels.
		for ( size_t i = runStart; i < runEnd; ++i ) {
			if ( ( runLvl & 1u ) == 0u ) {
				if ( resolved[i] == BidiClass::R ) {
					levels[i] = static_cast<uint8_t>( runLvl + 1u );
				} else if ( resolved[i] == BidiClass::AN || resolved[i] == BidiClass::EN ) {
					levels[i] = static_cast<uint8_t>( runLvl + 2u );
				}
			} else {
				if ( resolved[i] == BidiClass::L || resolved[i] == BidiClass::EN ||
					 resolved[i] == BidiClass::AN ) {
					levels[i] = static_cast<uint8_t>( runLvl + 1u );
				}
			}
		}

		runStart = runEnd;
	}

	// L1: reset trailing whitespace/paragraph separators to base paragraph level.
	for ( size_t i = n; i > 0u; --i ) {
		const BidiClass orig = origClasses[i - 1u];
		if ( orig == BidiClass::WS || orig == BidiClass::B || orig == BidiClass::LRI ||
			 orig == BidiClass::RLI || orig == BidiClass::FSI || orig == BidiClass::PDI ) {
			levels[i - 1u] = baseLevel;
		} else {
			break;
		}
	}

	// Coalesce contiguous runs with identical embedding level.
	size_t idx = 0u;
	while ( idx < n ) {
		const uint8_t lvl = levels[idx];
		size_t end = idx + 1u;
		while ( end < n && levels[end] == lvl ) {
			++end;
		}
		const uint32_t byteStart = cps[idx].byteOffset;
		const uint32_t byteEnd = cps[end - 1u].byteOffset + cps[end - 1u].byteLength;
		result.logicalRuns.push_back( BidiRun{
			static_cast<uint32_t>( idx ),
			static_cast<uint32_t>( end - idx ),
			byteStart,
			byteEnd - byteStart,
			lvl,
			( ( lvl & 1u ) != 0u ) ? TextDirection::Rtl : TextDirection::Ltr,
			0u,
		} );
		idx = end;
	}

	// L2: visual run reordering from maxLevel down to lowest odd level.
	result.visualRuns = result.logicalRuns;
	uint8_t maxLvl = 0u;
	uint8_t minOddLvl = 255u;
	for ( const auto& run : result.visualRuns ) {
		maxLvl = std::max( maxLvl, run.embeddingLevel );
		if ( ( run.embeddingLevel & 1u ) != 0u ) {
			minOddLvl = std::min( minOddLvl, run.embeddingLevel );
		}
	}
	if ( minOddLvl <= maxLvl ) {
		for ( int lvl = static_cast<int>( maxLvl ); lvl >= static_cast<int>( minOddLvl ); --lvl ) {
			size_t i = 0u;
			while ( i < result.visualRuns.size() ) {
				if ( result.visualRuns[i].embeddingLevel < static_cast<uint8_t>( lvl ) ) {
					++i;
					continue;
				}
				size_t j = i;
				while ( j < result.visualRuns.size() &&
						result.visualRuns[j].embeddingLevel >= static_cast<uint8_t>( lvl ) ) {
					++j;
				}
				std::reverse( result.visualRuns.begin() + static_cast<std::ptrdiff_t>( i ),
							  result.visualRuns.begin() + static_cast<std::ptrdiff_t>( j ) );
				i = j;
			}
		}
	}

	return result;
}

class LocalizationEngine {
	I18nConfig cfg_{};
	struct LocaleCatalog {
		std::string canonicalLocale{};
		std::vector<std::pair<std::string, PluralForms>> entries{};
	};
	std::vector<LocaleCatalog> catalogs_{};

	[[nodiscard]] LocaleCatalog& getOrCreateCatalog( const std::string& canonicalLocale ) {
		for ( auto& cat : catalogs_ ) {
			if ( cat.canonicalLocale == canonicalLocale ) {
				return cat;
			}
		}
		catalogs_.push_back( LocaleCatalog{ canonicalLocale, {} } );
		return catalogs_.back();
	}

	[[nodiscard]] const PluralForms* findEntry( std::string_view canonicalLocale,
												std::string_view key ) const noexcept {
		for ( const auto& cat : catalogs_ ) {
			if ( cat.canonicalLocale == canonicalLocale ) {
				for ( const auto& [k, forms] : cat.entries ) {
					if ( k == key ) {
						return &forms;
					}
				}
				return nullptr;
			}
		}
		return nullptr;
	}

	[[nodiscard]] std::string interpolateTemplate( std::string_view pattern,
												   std::span<const NamedFormatArg> args ) const {
		std::string out;
		out.reserve( pattern.size() + 16u );
		uint32_t substitutions = 0u;
		size_t i = 0u;
		while ( i < pattern.size() ) {
			const char ch = pattern[i];
			if ( ch == '{' ) {
				if ( i + 1u < pattern.size() && pattern[i + 1u] == '{' ) {
					out.push_back( '{' );
					i += 2u;
					continue;
				}
				const size_t close = pattern.find( '}', i + 1u );
				if ( close == std::string_view::npos ) {
					out.append( pattern.substr( i ) );
					break;
				}
				if ( substitutions >= cfg_.maxInterpolationPlaceholders ) {
					out.append( pattern.substr( i ) );
					break;
				}
				const std::string_view name = pattern.substr( i + 1u, close - ( i + 1u ) );
				bool replaced = false;
				for ( const auto& arg : args ) {
					if ( arg.name == name ) {
						out.append( arg.value );
						replaced = true;
						++substitutions;
						break;
					}
				}
				if ( !replaced ) {
					out.append( pattern.substr( i, close - i + 1u ) );
				}
				i = close + 1u;
			} else if ( ch == '}' && i + 1u < pattern.size() && pattern[i + 1u] == '}' ) {
				out.push_back( '}' );
				i += 2u;
			} else {
				out.push_back( ch );
				++i;
			}
		}
		return out;
	}

public:
	explicit LocalizationEngine( I18nConfig cfg = {} ) : cfg_( std::move( cfg ) ) {}

	[[nodiscard]] const I18nConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] I18nResult<engine::fx::Unit> addTranslation( std::string_view localeTag, std::string key,
															   std::string message ) {
		if ( !cfg_.enabled ) {
			return I18nResult<engine::fx::Unit>::failure(
				I18nError{ I18nErrorCode::Disabled, "i18n subsystem is disabled" } );
		}
		auto parsed = LocaleTag::parse( localeTag );
		if ( !parsed ) {
			return I18nResult<engine::fx::Unit>::failure( std::move( parsed ).error() );
		}
		PluralForms forms{};
		forms.other = std::move( message );
		return addPluralTranslation( parsed.value().canonical(), std::move( key ), std::move( forms ) );
	}

	[[nodiscard]] I18nResult<engine::fx::Unit> addPluralTranslation( std::string_view localeTag,
																	 std::string key, PluralForms forms ) {
		if ( !cfg_.enabled ) {
			return I18nResult<engine::fx::Unit>::failure(
				I18nError{ I18nErrorCode::Disabled, "i18n subsystem is disabled" } );
		}
		auto parsed = LocaleTag::parse( localeTag );
		if ( !parsed ) {
			return I18nResult<engine::fx::Unit>::failure( std::move( parsed ).error() );
		}
		LocaleCatalog& cat = getOrCreateCatalog( parsed.value().canonical() );
		for ( auto& [existingKey, existingForms] : cat.entries ) {
			if ( existingKey == key ) {
				existingForms = std::move( forms );
				return I18nResult<engine::fx::Unit>::success( engine::fx::Unit{} );
			}
		}
		cat.entries.emplace_back( std::move( key ), std::move( forms ) );
		return I18nResult<engine::fx::Unit>::success( engine::fx::Unit{} );
	}

	struct LookupMatch {
		std::string resolvedLocale{};
		std::string text{};
		bool found = false;
	};

	[[nodiscard]] LookupMatch translate( std::string_view requestedLocale, std::string_view key,
										 std::span<const NamedFormatArg> args = {} ) const {
		if ( !cfg_.enabled ) {
			return LookupMatch{ {}, std::string( key ), false };
		}
		const std::vector<std::string> chain = buildBcp47FallbackChain( requestedLocale, cfg_ );
		for ( const auto& loc : chain ) {
			if ( const PluralForms* forms = findEntry( loc, key ) ) {
				return LookupMatch{ loc, interpolateTemplate( forms->other, args ), true };
			}
		}
		return LookupMatch{ {}, std::string( key ), false };
	}

	[[nodiscard]] LookupMatch translatePlural( std::string_view requestedLocale, std::string_view key,
											   int64_t count,
											   std::span<const NamedFormatArg> extraArgs = {} ) const {
		if ( !cfg_.enabled ) {
			return LookupMatch{ {}, std::string( key ), false };
		}
		const std::vector<std::string> chain = buildBcp47FallbackChain( requestedLocale, cfg_ );
		for ( const auto& loc : chain ) {
			if ( const PluralForms* forms = findEntry( loc, key ) ) {
				const PluralCategory cat = selectPluralCategory( loc, count );
				const std::string& pattern = forms->resolve( cat );
				std::vector<NamedFormatArg> merged( extraArgs.begin(), extraArgs.end() );
				bool hasCount = false;
				for ( const auto& arg : merged ) {
					if ( arg.name == "count" ) {
						hasCount = true;
						break;
					}
				}
				if ( !hasCount ) {
					merged.push_back( NamedFormatArg{ "count", formatInteger( loc, count ) } );
				}
				return LookupMatch{ loc, interpolateTemplate( pattern, merged ), true };
			}
		}
		return LookupMatch{ {}, std::string( key ), false };
	}

	[[nodiscard]] std::string formatInteger( std::string_view localeTag, int64_t value ) const {
		const LocaleNumberStyle style = numberStyleForLocale( localeTag );
		const bool negative = ( value < 0 );
		const uint64_t absVal =
			negative ? ( static_cast<uint64_t>( -( value + 1 ) ) + 1ull ) : static_cast<uint64_t>( value );
		std::array<char, 32> buf{};
		auto [end, ec] = std::to_chars( buf.data(), buf.data() + buf.size(), absVal );
		const std::string_view digits( buf.data(),
									   ( ec == std::errc{} ) ? static_cast<size_t>( end - buf.data() ) : 0u );
		std::string grouped = detail::groupIntegerDigits( digits, style.groupSep );
		return negative ? ( "-" + grouped ) : grouped;
	}

	[[nodiscard]] I18nResult<std::string> formatDecimal( std::string_view localeTag, double value,
														 uint8_t fractionDigits = 2u ) const {
		if ( !cfg_.enabled ) {
			return I18nResult<std::string>::failure(
				I18nError{ I18nErrorCode::Disabled, "i18n subsystem is disabled" } );
		}
		if ( !std::isfinite( value ) ) {
			return I18nResult<std::string>::failure(
				I18nError{ I18nErrorCode::NonFiniteNumber, "cannot format non-finite number" } );
		}
		if ( fractionDigits > 12u ) {
			return I18nResult<std::string>::failure(
				I18nError{ I18nErrorCode::RangeViolation, "fractionDigits exceeds supported range [0, 12]" } );
		}
		const LocaleNumberStyle style = numberStyleForLocale( localeTag );
		const bool negative = std::signbit( value ) && ( value != 0.0 );
		const double absVal = std::fabs( value );
		std::array<char, 128> buf{};
		auto [end, ec] = std::to_chars( buf.data(), buf.data() + buf.size(), absVal, std::chars_format::fixed,
										static_cast<int>( fractionDigits ) );
		if ( ec != std::errc{} ) {
			return I18nResult<std::string>::failure(
				I18nError{ I18nErrorCode::RangeViolation, "decimal magnitude out of formatting range" } );
		}
		const std::string_view raw( buf.data(), static_cast<size_t>( end - buf.data() ) );
		const size_t dot = raw.find( '.' );
		const std::string_view intPart = ( dot == std::string_view::npos ) ? raw : raw.substr( 0u, dot );
		const std::string_view fracPart =
			( dot == std::string_view::npos ) ? std::string_view{} : raw.substr( dot + 1u );
		std::string out;
		if ( negative ) {
			out.push_back( '-' );
		}
		out.append( detail::groupIntegerDigits( intPart, style.groupSep ) );
		if ( !fracPart.empty() ) {
			out.append( style.decimalSep );
			out.append( fracPart );
		}
		return I18nResult<std::string>::success( std::move( out ) );
	}

	// Uses exact integer minor units (e.g. cents) to avoid binary floating-point rounding drift.
	[[nodiscard]] I18nResult<std::string> formatCurrency( std::string_view localeTag, int64_t minorUnits,
														  std::string_view isoCurrencyCode,
														  uint8_t minorDigits = 2u ) const {
		if ( !cfg_.enabled ) {
			return I18nResult<std::string>::failure(
				I18nError{ I18nErrorCode::Disabled, "i18n subsystem is disabled" } );
		}
		if ( minorDigits > 9u ) {
			return I18nResult<std::string>::failure(
				I18nError{ I18nErrorCode::RangeViolation, "minorDigits exceeds supported range [0, 9]" } );
		}
		const LocaleNumberStyle style = numberStyleForLocale( localeTag );
		const std::string_view symbol =
			currencySymbolForIsoCode( isoCurrencyCode, style.defaultCurrencySymbol );
		const bool negative = ( minorUnits < 0 );
		const uint64_t absMinor = negative ? ( static_cast<uint64_t>( -( minorUnits + 1 ) ) + 1ull )
										   : static_cast<uint64_t>( minorUnits );
		uint64_t divisor = 1ull;
		for ( uint8_t d = 0u; d < minorDigits; ++d ) {
			divisor *= 10ull;
		}
		const uint64_t major = absMinor / divisor;
		const uint64_t minor = absMinor % divisor;

		std::array<char, 32> majorBuf{};
		auto [end, ec] = std::to_chars( majorBuf.data(), majorBuf.data() + majorBuf.size(), major );
		const std::string_view majorStr(
			majorBuf.data(), ( ec == std::errc{} ) ? static_cast<size_t>( end - majorBuf.data() ) : 0u );

		std::string numStr = detail::groupIntegerDigits( majorStr, style.groupSep );
		if ( minorDigits > 0u ) {
			numStr.append( style.decimalSep );
			detail::appendPaddedUint( numStr, static_cast<uint32_t>( minor ), minorDigits );
		}

		std::string out;
		if ( negative ) {
			out.push_back( '-' );
		}
		if ( style.currencyPrefix ) {
			out.append( symbol );
			out.append( style.currencySpace );
			out.append( numStr );
		} else {
			out.append( numStr );
			out.append( style.currencySpace );
			out.append( symbol );
		}
		return I18nResult<std::string>::success( std::move( out ) );
	}

	[[nodiscard]] I18nResult<std::string> formatDate( std::string_view localeTag, CivilDate date,
													  DateStyle dateStyle = DateStyle::ShortNumeric ) const {
		if ( !cfg_.enabled ) {
			return I18nResult<std::string>::failure(
				I18nError{ I18nErrorCode::Disabled, "i18n subsystem is disabled" } );
		}
		const uint8_t maxDay = detail::daysInCivilMonth( date.year, date.month );
		if ( date.year < 1 || date.year > 9999 || maxDay == 0u || date.day < 1u || date.day > maxDay ) {
			return I18nResult<std::string>::failure(
				I18nError{ I18nErrorCode::InvalidDate, "civil date out of valid Gregorian bounds" } );
		}

		const LocaleNumberStyle style = numberStyleForLocale( localeTag );
		std::string out;
		if ( dateStyle == DateStyle::Iso8601 ) {
			detail::appendPaddedUint( out, static_cast<uint32_t>( date.year ), 4u );
			out.push_back( '-' );
			detail::appendPaddedUint( out, date.month, 2u );
			out.push_back( '-' );
			detail::appendPaddedUint( out, date.day, 2u );
			return I18nResult<std::string>::success( std::move( out ) );
		}
		if ( dateStyle == DateStyle::ShortNumeric ) {
			if ( style.shortDateOrder == LocaleNumberStyle::DateOrder::Ymd ) {
				detail::appendPaddedUint( out, static_cast<uint32_t>( date.year ), 4u );
				out.push_back( style.dateSep );
				detail::appendPaddedUint( out, date.month, 2u );
				out.push_back( style.dateSep );
				detail::appendPaddedUint( out, date.day, 2u );
			} else if ( style.shortDateOrder == LocaleNumberStyle::DateOrder::Dmy ) {
				detail::appendPaddedUint( out, date.day, 2u );
				out.push_back( style.dateSep );
				detail::appendPaddedUint( out, date.month, 2u );
				out.push_back( style.dateSep );
				detail::appendPaddedUint( out, static_cast<uint32_t>( date.year ), 4u );
			} else {
				detail::appendPaddedUint( out, date.month, 2u );
				out.push_back( style.dateSep );
				detail::appendPaddedUint( out, date.day, 2u );
				out.push_back( style.dateSep );
				detail::appendPaddedUint( out, static_cast<uint32_t>( date.year ), 4u );
			}
			return I18nResult<std::string>::success( std::move( out ) );
		}

		const std::string_view mon = style.monthAbbrev[date.month - 1u];
		if ( style.shortDateOrder == LocaleNumberStyle::DateOrder::Ymd ) {
			detail::appendPaddedUint( out, static_cast<uint32_t>( date.year ), 4u );
			out.push_back( ' ' );
			out.append( mon );
			out.push_back( ' ' );
			out.append( std::to_string( date.day ) );
		} else if ( style.shortDateOrder == LocaleNumberStyle::DateOrder::Dmy ) {
			out.append( std::to_string( date.day ) );
			out.push_back( ' ' );
			out.append( mon );
			out.push_back( ' ' );
			detail::appendPaddedUint( out, static_cast<uint32_t>( date.year ), 4u );
		} else {
			out.append( mon );
			out.push_back( ' ' );
			out.append( std::to_string( date.day ) );
			out.append( ", " );
			detail::appendPaddedUint( out, static_cast<uint32_t>( date.year ), 4u );
		}
		return I18nResult<std::string>::success( std::move( out ) );
	}

	[[nodiscard]] BidiParagraphResult
	segmentBidi( std::string_view utf8Text,
				 std::optional<TextDirection> explicitBaseDirection = std::nullopt ) const {
		if ( !cfg_.enabled ) {
			return BidiParagraphResult{};
		}
		return segmentBidiParagraph( utf8Text, explicitBaseDirection, cfg_.bidiMaxNestingDepth );
	}
};

// Pillar 3: Zero-macro C++20 compile-time reflection, JSON/binary serialization, and diffing.

template <class T> struct Reflect;

template <class E> struct ReflectEnum {
	static constexpr bool hasNames = false;
};

namespace detail {

template <class T> struct MemberPointerTraits;
template <class Owner, class Value> struct MemberPointerTraits<Value Owner::*> {
	using OwnerType = Owner;
	using ValueType = Value;
};

template <class T> struct IsStdVector : std::false_type {};
template <class U, class Alloc> struct IsStdVector<std::vector<U, Alloc>> : std::true_type {};

template <class T> inline constexpr bool kIsStdVectorV = IsStdVector<std::remove_cvref_t<T>>::value;

} // namespace detail

template <auto MemberPtr> struct FieldDescriptor {
	using Traits = detail::MemberPointerTraits<decltype( MemberPtr )>;
	using OwnerType = typename Traits::OwnerType;
	using ValueType = typename Traits::ValueType;

	std::string_view name{};
	PropertyMetadata metadata{};

	[[nodiscard]] constexpr const ValueType& get( const OwnerType& obj ) const noexcept {
		return obj.*MemberPtr;
	}
	[[nodiscard]] constexpr ValueType& get( OwnerType& obj ) const noexcept { return obj.*MemberPtr; }
};

template <auto MemberPtr>
[[nodiscard]] constexpr FieldDescriptor<MemberPtr> field( std::string_view name,
														  PropertyMetadata metadata = {} ) noexcept {
	return FieldDescriptor<MemberPtr>{ name, metadata };
}

template <class T>
concept ReflectableStruct = requires {
	{ Reflect<std::remove_cvref_t<T>>::typeName } -> std::convertible_to<std::string_view>;
	Reflect<std::remove_cvref_t<T>>::fields();
};

template <class T>
concept ReflectableScalar =
	std::same_as<std::remove_cvref_t<T>, bool> || std::integral<std::remove_cvref_t<T>> ||
	std::floating_point<std::remove_cvref_t<T>> || std::same_as<std::remove_cvref_t<T>, std::string> ||
	std::is_enum_v<std::remove_cvref_t<T>>;

template <class T>
concept ReflectableArray = detail::kIsStdVectorV<std::remove_cvref_t<T>>;

template <ReflectableStruct T> [[nodiscard]] constexpr size_t reflectedFieldCount() noexcept {
	return std::tuple_size_v<decltype( Reflect<std::remove_cvref_t<T>>::fields() )>;
}

template <ReflectableStruct T, class Fn> constexpr void forEachField( const T& obj, Fn&& fn ) {
	std::apply( [&]( const auto&... desc ) { ( fn( desc, desc.get( obj ) ), ... ); },
				Reflect<std::remove_cvref_t<T>>::fields() );
}

template <ReflectableStruct T, class Fn> constexpr void forEachField( T& obj, Fn&& fn ) {
	std::apply( [&]( const auto&... desc ) { ( fn( desc, desc.get( obj ) ), ... ); },
				Reflect<std::remove_cvref_t<T>>::fields() );
}

template <class T> [[nodiscard]] constexpr ReflectedKind reflectedKindOf() noexcept {
	using U = std::remove_cvref_t<T>;
	if constexpr ( std::same_as<U, bool> ) {
		return ReflectedKind::Bool;
	} else if constexpr ( std::is_enum_v<U> ) {
		return ReflectedKind::Enum;
	} else if constexpr ( std::signed_integral<U> ) {
		return ReflectedKind::Int64;
	} else if constexpr ( std::unsigned_integral<U> ) {
		return ReflectedKind::UInt64;
	} else if constexpr ( std::same_as<U, float> ) {
		return ReflectedKind::Float32;
	} else if constexpr ( std::same_as<U, double> ) {
		return ReflectedKind::Float64;
	} else if constexpr ( std::same_as<U, std::string> ) {
		return ReflectedKind::String;
	} else if constexpr ( ReflectableArray<U> ) {
		return ReflectedKind::Array;
	} else {
		return ReflectedKind::Struct;
	}
}

struct ReflectedFieldSchema {
	std::string name{};
	std::string path{};
	std::string typeName{};
	ReflectedKind kind = ReflectedKind::Int64;
	PropertyMetadata metadata{};
	std::vector<ReflectedFieldSchema> children{};
};

struct ReflectedTypeSchema {
	std::string typeName{};
	uint64_t schemaHash = 0ull;
	std::vector<ReflectedFieldSchema> fields{};
};

struct ReflectionError {
	ReflectionErrorCode code = ReflectionErrorCode::Ok;
	std::string path{};
	std::string detail{};
};

template <class T> using ReflectionResult = engine::fx::Result<T, ReflectionError>;

struct FieldDiffEntry {
	std::string path{};
	ReflectedKind kind = ReflectedKind::Int64;
	std::string beforeValue{};
	std::string afterValue{};
	PropertyMetadata metadata{};

	[[nodiscard]] bool operator==( const FieldDiffEntry& ) const noexcept = default;
};

namespace detail {

[[nodiscard]] constexpr uint64_t fnv1aMixBytes( uint64_t h, std::string_view s ) noexcept {
	for ( const unsigned char ch : s ) {
		h ^= static_cast<uint64_t>( ch );
		h *= 1099511628211ull;
	}
	return h;
}

[[nodiscard]] constexpr uint64_t fnv1aMixU8( uint64_t h, uint8_t v ) noexcept {
	h ^= static_cast<uint64_t>( v );
	h *= 1099511628211ull;
	return h;
}

template <class T> [[nodiscard]] constexpr uint64_t computeSchemaHash( uint64_t seed ) noexcept {
	using U = std::remove_cvref_t<T>;
	uint64_t h = fnv1aMixU8( seed, static_cast<uint8_t>( reflectedKindOf<U>() ) );
	if constexpr ( ReflectableStruct<U> ) {
		h = fnv1aMixBytes( h, Reflect<U>::typeName );
		std::apply(
			[&]( const auto&... desc ) {
				( ( h = fnv1aMixBytes( h, desc.name ),
					h = computeSchemaHash<typename std::remove_cvref_t<decltype( desc )>::ValueType>( h ) ),
				  ... );
			},
			Reflect<U>::fields() );
	} else if constexpr ( ReflectableArray<U> ) {
		h = computeSchemaHash<typename U::value_type>( fnv1aMixU8( h, 0x5Bu ) );
	}
	return h;
}

template <class T> [[nodiscard]] std::string reflectedTypeNameOf() {
	using U = std::remove_cvref_t<T>;
	if constexpr ( std::same_as<U, bool> ) {
		return "bool";
	} else if constexpr ( std::is_enum_v<U> ) {
		return "enum";
	} else if constexpr ( std::signed_integral<U> ) {
		return "int64";
	} else if constexpr ( std::unsigned_integral<U> ) {
		return "uint64";
	} else if constexpr ( std::same_as<U, float> ) {
		return "float32";
	} else if constexpr ( std::same_as<U, double> ) {
		return "float64";
	} else if constexpr ( std::same_as<U, std::string> ) {
		return "string";
	} else if constexpr ( ReflectableArray<U> ) {
		return "array<" + reflectedTypeNameOf<typename U::value_type>() + ">";
	} else if constexpr ( ReflectableStruct<U> ) {
		return std::string( Reflect<U>::typeName );
	} else {
		return "unknown";
	}
}

template <ReflectableStruct T>
void populateSchemaFields( std::string_view prefix, std::vector<ReflectedFieldSchema>& out ) {
	std::apply(
		[&]( const auto&... desc ) {
			auto addOne = [&]( const auto& d ) {
				using FieldT = typename std::remove_cvref_t<decltype( d )>::ValueType;
				ReflectedFieldSchema fs{};
				fs.name = std::string( d.name );
				fs.path = prefix.empty() ? fs.name : ( std::string( prefix ) + "." + fs.name );
				fs.typeName = reflectedTypeNameOf<FieldT>();
				fs.kind = reflectedKindOf<FieldT>();
				fs.metadata = d.metadata;
				if constexpr ( ReflectableStruct<FieldT> ) {
					populateSchemaFields<FieldT>( fs.path, fs.children );
				} else if constexpr ( ReflectableArray<FieldT> ) {
					using ElemT = typename FieldT::value_type;
					if constexpr ( ReflectableStruct<ElemT> ) {
						populateSchemaFields<ElemT>( fs.path + "[]", fs.children );
					}
				}
				out.push_back( std::move( fs ) );
			};
			( addOne( desc ), ... );
		},
		Reflect<std::remove_cvref_t<T>>::fields() );
}

inline void appendJsonEscapedString( std::string& out, std::string_view s ) {
	static constexpr char kHex[] = "0123456789abcdef";
	out.push_back( '"' );
	for ( const unsigned char ch : s ) {
		switch ( ch ) {
			case '"':
				out.append( "\\\"" );
				break;
			case '\\':
				out.append( "\\\\" );
				break;
			case '\b':
				out.append( "\\b" );
				break;
			case '\f':
				out.append( "\\f" );
				break;
			case '\n':
				out.append( "\\n" );
				break;
			case '\r':
				out.append( "\\r" );
				break;
			case '\t':
				out.append( "\\t" );
				break;
			default:
				if ( ch < 0x20u ) {
					out.append( "\\u00" );
					out.push_back( kHex[( ch >> 4u ) & 0x0Fu] );
					out.push_back( kHex[ch & 0x0Fu] );
				} else {
					out.push_back( static_cast<char>( ch ) );
				}
				break;
		}
	}
	out.push_back( '"' );
}

template <class F> [[nodiscard]] bool appendJsonFloat( std::string& out, F v ) {
	if ( !std::isfinite( v ) ) {
		return false;
	}
	std::array<char, 64> buf{};
	auto [end, ec] = std::to_chars( buf.data(), buf.data() + buf.size(), v, std::chars_format::general );
	if ( ec != std::errc{} ) {
		return false;
	}
	out.append( buf.data(), static_cast<size_t>( end - buf.data() ) );
	return true;
}

template <class T>
[[nodiscard]] ReflectionResult<engine::fx::Unit>
serializeJsonValue( const T& value, const ReflectionConfig& cfg, uint32_t depth,
					[[maybe_unused]] std::string_view path, std::string& out ) {
	if ( depth > cfg.maxNestingDepth ) {
		return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
			ReflectionErrorCode::DepthExceeded, std::string( path ), "reflection JSON depth exceeded" } );
	}
	using U = std::remove_cvref_t<T>;
	if constexpr ( std::same_as<U, bool> ) {
		out.append( value ? "true" : "false" );
	} else if constexpr ( std::is_enum_v<U> ) {
		if constexpr ( ReflectEnum<U>::hasNames ) {
			appendJsonEscapedString( out, ReflectEnum<U>::toName( value ) );
		} else {
			out.append( std::to_string( static_cast<int64_t>( value ) ) );
		}
	} else if constexpr ( std::integral<U> ) {
		out.append( std::to_string( value ) );
	} else if constexpr ( std::floating_point<U> ) {
		if ( !appendJsonFloat( out, value ) ) {
			return ReflectionResult<engine::fx::Unit>::failure(
				ReflectionError{ ReflectionErrorCode::NonFiniteNumber, std::string( path ),
								 "non-finite floating point value" } );
		}
	} else if constexpr ( std::same_as<U, std::string> ) {
		appendJsonEscapedString( out, value );
	} else if constexpr ( ReflectableArray<U> ) {
		if ( value.size() > cfg.maxArrayElements ) {
			return ReflectionResult<engine::fx::Unit>::failure(
				ReflectionError{ ReflectionErrorCode::ArraySizeExceeded, std::string( path ),
								 "array exceeds max_array_elements" } );
		}
		out.push_back( '[' );
		for ( size_t i = 0u; i < value.size(); ++i ) {
			if ( i > 0u ) {
				out.push_back( ',' );
			}
			const std::string elemPath = std::string( path ) + "[" + std::to_string( i ) + "]";
			auto st = serializeJsonValue( value[i], cfg, depth + 1u, elemPath, out );
			if ( !st ) {
				return st;
			}
		}
		out.push_back( ']' );
	} else if constexpr ( ReflectableStruct<U> ) {
		out.push_back( '{' );
		bool first = true;
		std::optional<ReflectionError> err{};
		forEachField( value, [&]( const auto& desc, const auto& memberVal ) {
			if ( err.has_value() ) {
				return;
			}
			if ( !first ) {
				out.push_back( ',' );
			}
			first = false;
			if ( cfg.prettyPrintJson ) {
				out.push_back( '\n' );
				out.append( ( depth + 1u ) * 2u, ' ' );
			}
			appendJsonEscapedString( out, desc.name );
			out.append( cfg.prettyPrintJson ? ": " : ":" );
			const std::string childPath = path.empty()
											  ? std::string( desc.name )
											  : ( std::string( path ) + "." + std::string( desc.name ) );
			auto st = serializeJsonValue( memberVal, cfg, depth + 1u, childPath, out );
			if ( !st ) {
				err = std::move( st ).error();
			}
		} );
		if ( err.has_value() ) {
			return ReflectionResult<engine::fx::Unit>::failure( std::move( *err ) );
		}
		if ( cfg.prettyPrintJson && !first ) {
			out.push_back( '\n' );
			out.append( depth * 2u, ' ' );
		}
		out.push_back( '}' );
	}
	return ReflectionResult<engine::fx::Unit>::success( engine::fx::Unit{} );
}

template <class T>
[[nodiscard]] ReflectionResult<engine::fx::Unit>
deserializeJsonValue( const engine::core::ConfigValue& node, const ReflectionConfig& cfg, uint32_t depth,
					  std::string_view path, T& out ) {
	if ( depth > cfg.maxNestingDepth ) {
		return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
			ReflectionErrorCode::DepthExceeded, std::string( path ), "reflection JSON depth exceeded" } );
	}
	using U = std::remove_cvref_t<T>;
	if constexpr ( std::same_as<U, bool> ) {
		if ( !node.isBool() ) {
			return ReflectionResult<engine::fx::Unit>::failure(
				ReflectionError{ ReflectionErrorCode::TypeMismatch, std::string( path ), "expected boolean" } );
		}
		out = node.asBool();
	} else if constexpr ( std::is_enum_v<U> ) {
		if constexpr ( ReflectEnum<U>::hasNames ) {
			if ( !node.isString() ) {
				return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
					ReflectionErrorCode::TypeMismatch, std::string( path ), "expected enum string" } );
			}
			auto parsed = ReflectEnum<U>::fromName( node.asString() );
			if ( !parsed.has_value() ) {
				return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
					ReflectionErrorCode::RangeViolation, std::string( path ), "unknown enum value name" } );
			}
			out = *parsed;
		} else {
			if ( !node.isInt() ) {
				return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
					ReflectionErrorCode::TypeMismatch, std::string( path ), "expected integer enum" } );
			}
			out = static_cast<U>( node.asInt() );
		}
	} else if constexpr ( std::signed_integral<U> ) {
		if ( !node.isInt() ) {
			return ReflectionResult<engine::fx::Unit>::failure(
				ReflectionError{ ReflectionErrorCode::TypeMismatch, std::string( path ), "expected integer" } );
		}
		const int64_t v = node.asInt();
		if constexpr ( sizeof( U ) < sizeof( int64_t ) ) {
			if ( v < static_cast<int64_t>( std::numeric_limits<U>::min() ) ||
				 v > static_cast<int64_t>( std::numeric_limits<U>::max() ) ) {
				return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
					ReflectionErrorCode::RangeViolation, std::string( path ), "integer out of target range" } );
			}
		}
		out = static_cast<U>( v );
	} else if constexpr ( std::unsigned_integral<U> ) {
		if ( !node.isInt() ) {
			return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
				ReflectionErrorCode::TypeMismatch, std::string( path ), "expected unsigned integer" } );
		}
		const int64_t v = node.asInt();
		if ( v < 0 ) {
			return ReflectionResult<engine::fx::Unit>::failure(
				ReflectionError{ ReflectionErrorCode::RangeViolation, std::string( path ),
								 "unsigned integer cannot be negative" } );
		}
		if constexpr ( sizeof( U ) < sizeof( uint64_t ) ) {
			if ( static_cast<uint64_t>( v ) > static_cast<uint64_t>( std::numeric_limits<U>::max() ) ) {
				return ReflectionResult<engine::fx::Unit>::failure(
					ReflectionError{ ReflectionErrorCode::RangeViolation, std::string( path ),
									 "unsigned integer out of range" } );
			}
		}
		out = static_cast<U>( v );
	} else if constexpr ( std::floating_point<U> ) {
		if ( !node.isNumber() ) {
			return ReflectionResult<engine::fx::Unit>::failure(
				ReflectionError{ ReflectionErrorCode::TypeMismatch, std::string( path ), "expected number" } );
		}
		const double d = node.asNumber();
		if ( !std::isfinite( d ) ) {
			return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
				ReflectionErrorCode::NonFiniteNumber, std::string( path ), "non-finite floating value" } );
		}
		if constexpr ( std::same_as<U, float> ) {
			if ( std::fabs( d ) > static_cast<double>( std::numeric_limits<float>::max() ) ) {
				return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
					ReflectionErrorCode::RangeViolation, std::string( path ), "float32 overflow" } );
			}
		}
		out = static_cast<U>( d );
	} else if constexpr ( std::same_as<U, std::string> ) {
		if ( !node.isString() ) {
			return ReflectionResult<engine::fx::Unit>::failure(
				ReflectionError{ ReflectionErrorCode::TypeMismatch, std::string( path ), "expected string" } );
		}
		out = node.asString();
	} else if constexpr ( ReflectableArray<U> ) {
		if ( !node.isArray() ) {
			return ReflectionResult<engine::fx::Unit>::failure(
				ReflectionError{ ReflectionErrorCode::TypeMismatch, std::string( path ), "expected array" } );
		}
		const auto& arr = node.asArray();
		if ( arr.size() > cfg.maxArrayElements ) {
			return ReflectionResult<engine::fx::Unit>::failure(
				ReflectionError{ ReflectionErrorCode::ArraySizeExceeded, std::string( path ),
								 "array exceeds max_array_elements" } );
		}
		out.clear();
		out.resize( arr.size() );
		for ( size_t i = 0u; i < arr.size(); ++i ) {
			const std::string elemPath = std::string( path ) + "[" + std::to_string( i ) + "]";
			auto st = deserializeJsonValue( arr[i], cfg, depth + 1u, elemPath, out[i] );
			if ( !st ) {
				return st;
			}
		}
	} else if constexpr ( ReflectableStruct<U> ) {
		if ( !node.isObject() ) {
			return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
				ReflectionErrorCode::TypeMismatch, std::string( path ), "expected JSON object" } );
		}
		const auto& obj = node.asObject();
		std::vector<uint8_t> consumed( obj.size(), 0u );
		std::optional<ReflectionError> err{};
		forEachField( out, [&]( const auto& desc, auto& memberRef ) {
			if ( err.has_value() ) {
				return;
			}
			const std::string childPath = path.empty()
											  ? std::string( desc.name )
											  : ( std::string( path ) + "." + std::string( desc.name ) );
			const uint32_t idx = obj.findIndex( desc.name );
			if ( idx == engine::core::kInvalidConfigSlot ) {
				err =
					ReflectionError{ ReflectionErrorCode::MissingField, childPath, "missing reflected field" };
				return;
			}
			consumed[idx] = 1u;
			auto st = deserializeJsonValue( obj.memberAt( idx ).value, cfg, depth + 1u, childPath, memberRef );
			if ( !st ) {
				err = std::move( st ).error();
			}
		} );
		if ( err.has_value() ) {
			return ReflectionResult<engine::fx::Unit>::failure( std::move( *err ) );
		}
		if ( cfg.rejectUnknownJsonFields ) {
			for ( size_t i = 0u; i < obj.size(); ++i ) {
				if ( consumed[i] == 0u ) {
					const std::string unkPath = path.empty()
													? obj.memberAt( i ).key
													: ( std::string( path ) + "." + obj.memberAt( i ).key );
					return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
						ReflectionErrorCode::UnknownField, unkPath, "unexpected JSON field" } );
				}
			}
		}
	}
	return ReflectionResult<engine::fx::Unit>::success( engine::fx::Unit{} );
}

template <class T>
[[nodiscard]] ReflectionResult<engine::fx::Unit>
serializeBinaryValue( const T& value, const ReflectionConfig& cfg, uint32_t depth,
					  [[maybe_unused]] std::string_view path, std::vector<uint8_t>& out ) {
	if ( depth > cfg.maxNestingDepth ) {
		return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
			ReflectionErrorCode::DepthExceeded, std::string( path ), "reflection binary depth exceeded" } );
	}
	using U = std::remove_cvref_t<T>;
	if constexpr ( std::same_as<U, bool> ) {
		out.push_back( value ? 1u : 0u );
	} else if constexpr ( std::is_enum_v<U> ) {
		appendUleb128( out, zigZagEncode( static_cast<int64_t>( value ) ) );
	} else if constexpr ( std::signed_integral<U> ) {
		appendUleb128( out, zigZagEncode( static_cast<int64_t>( value ) ) );
	} else if constexpr ( std::unsigned_integral<U> ) {
		appendUleb128( out, static_cast<uint64_t>( value ) );
	} else if constexpr ( std::same_as<U, float> ) {
		if ( !std::isfinite( value ) ) {
			return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
				ReflectionErrorCode::NonFiniteNumber, std::string( path ), "non-finite float32" } );
		}
		appendLe32( out, std::bit_cast<uint32_t>( value ) );
	} else if constexpr ( std::same_as<U, double> ) {
		if ( !std::isfinite( value ) ) {
			return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
				ReflectionErrorCode::NonFiniteNumber, std::string( path ), "non-finite float64" } );
		}
		appendLe64( out, std::bit_cast<uint64_t>( value ) );
	} else if constexpr ( std::same_as<U, std::string> ) {
		appendUleb128( out, static_cast<uint64_t>( value.size() ) );
		const auto* rawBytes = reinterpret_cast<const uint8_t*>( value.data() );
		out.insert( out.end(), rawBytes, rawBytes + value.size() );
	} else if constexpr ( ReflectableArray<U> ) {
		if ( value.size() > cfg.maxArrayElements ) {
			return ReflectionResult<engine::fx::Unit>::failure(
				ReflectionError{ ReflectionErrorCode::ArraySizeExceeded, std::string( path ),
								 "array exceeds max_array_elements" } );
		}
		appendUleb128( out, static_cast<uint64_t>( value.size() ) );
		for ( size_t i = 0u; i < value.size(); ++i ) {
			const std::string elemPath = std::string( path ) + "[" + std::to_string( i ) + "]";
			auto st = serializeBinaryValue( value[i], cfg, depth + 1u, elemPath, out );
			if ( !st ) {
				return st;
			}
		}
	} else if constexpr ( ReflectableStruct<U> ) {
		std::optional<ReflectionError> err{};
		forEachField( value, [&]( const auto& desc, const auto& memberVal ) {
			if ( err.has_value() ) {
				return;
			}
			const std::string childPath = path.empty()
											  ? std::string( desc.name )
											  : ( std::string( path ) + "." + std::string( desc.name ) );
			auto st = serializeBinaryValue( memberVal, cfg, depth + 1u, childPath, out );
			if ( !st ) {
				err = std::move( st ).error();
			}
		} );
		if ( err.has_value() ) {
			return ReflectionResult<engine::fx::Unit>::failure( std::move( *err ) );
		}
	}
	return ReflectionResult<engine::fx::Unit>::success( engine::fx::Unit{} );
}

template <class T>
[[nodiscard]] ReflectionResult<engine::fx::Unit>
deserializeBinaryValue( std::span<const uint8_t> bytes, size_t& cursor, const ReflectionConfig& cfg,
						uint32_t depth, std::string_view path, T& out ) {
	if ( depth > cfg.maxNestingDepth ) {
		return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
			ReflectionErrorCode::DepthExceeded, std::string( path ), "reflection binary depth exceeded" } );
	}
	using U = std::remove_cvref_t<T>;
	if constexpr ( std::same_as<U, bool> ) {
		if ( cursor >= bytes.size() ) {
			return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
				ReflectionErrorCode::TruncatedBinary, std::string( path ), "truncated bool" } );
		}
		const uint8_t b = bytes[cursor++];
		if ( b > 1u ) {
			return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
				ReflectionErrorCode::TypeMismatch, std::string( path ), "invalid bool byte" } );
		}
		out = ( b == 1u );
	} else if constexpr ( std::is_enum_v<U> ) {
		uint64_t encoded = 0ull;
		if ( !readUleb128( bytes, cursor, encoded ) ) {
			return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
				ReflectionErrorCode::TruncatedBinary, std::string( path ), "truncated enum" } );
		}
		out = static_cast<U>( zigZagDecode( encoded ) );
	} else if constexpr ( std::signed_integral<U> ) {
		uint64_t encoded = 0ull;
		if ( !readUleb128( bytes, cursor, encoded ) ) {
			return ReflectionResult<engine::fx::Unit>::failure(
				ReflectionError{ ReflectionErrorCode::TruncatedBinary, std::string( path ), "truncated int" } );
		}
		const int64_t v = zigZagDecode( encoded );
		if constexpr ( sizeof( U ) < sizeof( int64_t ) ) {
			if ( v < static_cast<int64_t>( std::numeric_limits<U>::min() ) ||
				 v > static_cast<int64_t>( std::numeric_limits<U>::max() ) ) {
				return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
					ReflectionErrorCode::RangeViolation, std::string( path ), "signed int out of range" } );
			}
		}
		out = static_cast<U>( v );
	} else if constexpr ( std::unsigned_integral<U> ) {
		uint64_t v = 0ull;
		if ( !readUleb128( bytes, cursor, v ) ) {
			return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
				ReflectionErrorCode::TruncatedBinary, std::string( path ), "truncated uint" } );
		}
		if constexpr ( sizeof( U ) < sizeof( uint64_t ) ) {
			if ( v > static_cast<uint64_t>( std::numeric_limits<U>::max() ) ) {
				return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
					ReflectionErrorCode::RangeViolation, std::string( path ), "unsigned int out of range" } );
			}
		}
		out = static_cast<U>( v );
	} else if constexpr ( std::same_as<U, float> ) {
		uint32_t bits = 0u;
		if ( !readLe32( bytes, cursor, bits ) ) {
			return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
				ReflectionErrorCode::TruncatedBinary, std::string( path ), "truncated float32" } );
		}
		const float f = std::bit_cast<float>( bits );
		if ( !std::isfinite( f ) ) {
			return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
				ReflectionErrorCode::NonFiniteNumber, std::string( path ), "non-finite float32" } );
		}
		out = f;
	} else if constexpr ( std::same_as<U, double> ) {
		uint64_t bits = 0ull;
		if ( !readLe64( bytes, cursor, bits ) ) {
			return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
				ReflectionErrorCode::TruncatedBinary, std::string( path ), "truncated float64" } );
		}
		const double d = std::bit_cast<double>( bits );
		if ( !std::isfinite( d ) ) {
			return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
				ReflectionErrorCode::NonFiniteNumber, std::string( path ), "non-finite float64" } );
		}
		out = d;
	} else if constexpr ( std::same_as<U, std::string> ) {
		uint64_t len = 0ull;
		if ( !readUleb128( bytes, cursor, len ) || len > bytes.size() - cursor ) {
			return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
				ReflectionErrorCode::TruncatedBinary, std::string( path ), "truncated string" } );
		}
		out.assign( reinterpret_cast<const char*>( bytes.data() + cursor ), static_cast<size_t>( len ) );
		cursor += static_cast<size_t>( len );
	} else if constexpr ( ReflectableArray<U> ) {
		uint64_t count = 0ull;
		if ( !readUleb128( bytes, cursor, count ) ) {
			return ReflectionResult<engine::fx::Unit>::failure( ReflectionError{
				ReflectionErrorCode::TruncatedBinary, std::string( path ), "truncated array count" } );
		}
		if ( count > cfg.maxArrayElements ) {
			return ReflectionResult<engine::fx::Unit>::failure(
				ReflectionError{ ReflectionErrorCode::ArraySizeExceeded, std::string( path ),
								 "array exceeds max_array_elements" } );
		}
		const size_t remainingBytes = bytes.size() - cursor;
		if ( count > static_cast<uint64_t>( remainingBytes ) ) {
			return ReflectionResult<engine::fx::Unit>::failure(
				ReflectionError{ ReflectionErrorCode::TruncatedBinary, std::string( path ),
								 "array count exceeds remaining binary buffer bytes" } );
		}
		out.clear();
		out.resize( static_cast<size_t>( count ) );
		for ( size_t i = 0u; i < out.size(); ++i ) {
			const std::string elemPath = std::string( path ) + "[" + std::to_string( i ) + "]";
			auto st = deserializeBinaryValue( bytes, cursor, cfg, depth + 1u, elemPath, out[i] );
			if ( !st ) {
				return st;
			}
		}
	} else if constexpr ( ReflectableStruct<U> ) {
		std::optional<ReflectionError> err{};
		forEachField( out, [&]( const auto& desc, auto& memberRef ) {
			if ( err.has_value() ) {
				return;
			}
			const std::string childPath = path.empty()
											  ? std::string( desc.name )
											  : ( std::string( path ) + "." + std::string( desc.name ) );
			auto st = deserializeBinaryValue( bytes, cursor, cfg, depth + 1u, childPath, memberRef );
			if ( !st ) {
				err = std::move( st ).error();
			}
		} );
		if ( err.has_value() ) {
			return ReflectionResult<engine::fx::Unit>::failure( std::move( *err ) );
		}
	}
	return ReflectionResult<engine::fx::Unit>::success( engine::fx::Unit{} );
}

template <class T> [[nodiscard]] std::string formatLeafValueForDiff( const T& v ) {
	using U = std::remove_cvref_t<T>;
	if constexpr ( std::same_as<U, bool> ) {
		return v ? "true" : "false";
	} else if constexpr ( std::is_enum_v<U> ) {
		if constexpr ( ReflectEnum<U>::hasNames ) {
			return std::string( ReflectEnum<U>::toName( v ) );
		} else {
			return std::to_string( static_cast<int64_t>( v ) );
		}
	} else if constexpr ( std::integral<U> ) {
		return std::to_string( v );
	} else if constexpr ( std::floating_point<U> ) {
		std::string s;
		if ( !appendJsonFloat( s, v ) ) {
			return "non-finite";
		}
		return s;
	} else if constexpr ( std::same_as<U, std::string> ) {
		return v;
	} else {
		return {};
	}
}

template <class T>
void diffReflectedValues( const T& before, const T& after, std::string_view path,
						  [[maybe_unused]] const PropertyMetadata& meta,
						  [[maybe_unused]] const ReflectionConfig& cfg, [[maybe_unused]] uint32_t depth,
						  std::vector<FieldDiffEntry>& diffs ) {
	if ( depth > cfg.maxNestingDepth ) {
		return;
	}
	using U = std::remove_cvref_t<T>;
	if constexpr ( ReflectableStruct<U> ) {
		std::apply(
			[&]( const auto&... desc ) {
				auto visit = [&]( const auto& d ) {
					const std::string childPath = path.empty()
													  ? std::string( d.name )
													  : ( std::string( path ) + "." + std::string( d.name ) );
					diffReflectedValues( d.get( before ), d.get( after ), childPath, d.metadata, cfg,
										 depth + 1u, diffs );
				};
				( visit( desc ), ... );
			},
			Reflect<U>::fields() );
	} else if constexpr ( ReflectableArray<U> ) {
		const size_t minLen = std::min( before.size(), after.size() );
		if ( before.size() != after.size() ) {
			diffs.push_back( FieldDiffEntry{
				std::string( path ) + ".size",
				ReflectedKind::UInt64,
				std::to_string( before.size() ),
				std::to_string( after.size() ),
				meta,
			} );
		}
		for ( size_t i = 0u; i < minLen; ++i ) {
			const std::string elemPath = std::string( path ) + "[" + std::to_string( i ) + "]";
			diffReflectedValues( before[i], after[i], elemPath, meta, cfg, depth + 1u, diffs );
		}
	} else {
		if ( before != after ) {
			diffs.push_back( FieldDiffEntry{
				std::string( path ),
				reflectedKindOf<U>(),
				formatLeafValueForDiff( before ),
				formatLeafValueForDiff( after ),
				meta,
			} );
		}
	}
}

} // namespace detail

template <ReflectableStruct T> [[nodiscard]] constexpr uint64_t schemaHashOf() noexcept {
	return detail::computeSchemaHash<T>( 14695981039346656037ull );
}

template <ReflectableStruct T> [[nodiscard]] ReflectedTypeSchema describeSchema() {
	ReflectedTypeSchema schema{};
	schema.typeName = std::string( Reflect<std::remove_cvref_t<T>>::typeName );
	schema.schemaHash = schemaHashOf<T>();
	detail::populateSchemaFields<T>( {}, schema.fields );
	return schema;
}

template <ReflectableStruct T>
[[nodiscard]] ReflectionResult<std::string> toJson( const T& value, const ReflectionConfig& cfg = {} ) {
	if ( !cfg.enabled ) {
		return ReflectionResult<std::string>::failure(
			ReflectionError{ ReflectionErrorCode::Disabled, {}, "reflection subsystem is disabled" } );
	}
	std::string out;
	auto st = detail::serializeJsonValue( value, cfg, 0u, {}, out );
	if ( !st ) {
		return ReflectionResult<std::string>::failure( std::move( st ).error() );
	}
	return ReflectionResult<std::string>::success( std::move( out ) );
}

template <ReflectableStruct T>
[[nodiscard]] ReflectionResult<T> fromJson( std::string_view jsonText, const ReflectionConfig& cfg = {} ) {
	if ( !cfg.enabled ) {
		return ReflectionResult<T>::failure(
			ReflectionError{ ReflectionErrorCode::Disabled, {}, "reflection subsystem is disabled" } );
	}
	auto parsed = engine::core::parseConfigJson( jsonText, "<reflection>" );
	if ( !parsed ) {
		return ReflectionResult<T>::failure( ReflectionError{
			ReflectionErrorCode::MalformedJson, parsed.error().keyPath, parsed.error().format() } );
	}
	T out{};
	auto st = detail::deserializeJsonValue( parsed.value(), cfg, 0u, {}, out );
	if ( !st ) {
		return ReflectionResult<T>::failure( std::move( st ).error() );
	}
	return ReflectionResult<T>::success( std::move( out ) );
}

template <ReflectableStruct T>
[[nodiscard]] ReflectionResult<std::vector<uint8_t>> toBinary( const T& value,
															   const ReflectionConfig& cfg = {} ) {
	if ( !cfg.enabled ) {
		return ReflectionResult<std::vector<uint8_t>>::failure(
			ReflectionError{ ReflectionErrorCode::Disabled, {}, "reflection subsystem is disabled" } );
	}
	std::vector<uint8_t> bytes;
	bytes.reserve( 64u );
	detail::appendLe32( bytes, kReflectionBinaryMagic );
	detail::appendLe16( bytes, kReflectionBinaryFormatVersion );
	detail::appendLe16( bytes, 0u );
	detail::appendLe64( bytes, schemaHashOf<T>() );
	auto st = detail::serializeBinaryValue( value, cfg, 0u, {}, bytes );
	if ( !st ) {
		return ReflectionResult<std::vector<uint8_t>>::failure( std::move( st ).error() );
	}
	return ReflectionResult<std::vector<uint8_t>>::success( std::move( bytes ) );
}

template <ReflectableStruct T>
[[nodiscard]] ReflectionResult<T> fromBinary( std::span<const uint8_t> bytes,
											  const ReflectionConfig& cfg = {} ) {
	if ( !cfg.enabled ) {
		return ReflectionResult<T>::failure(
			ReflectionError{ ReflectionErrorCode::Disabled, {}, "reflection subsystem is disabled" } );
	}
	size_t cursor = 0u;
	uint32_t magic = 0u;
	uint16_t version = 0u;
	uint16_t flags = 0u;
	uint64_t hash = 0ull;
	if ( !detail::readLe32( bytes, cursor, magic ) || !detail::readLe16( bytes, cursor, version ) ||
		 !detail::readLe16( bytes, cursor, flags ) || !detail::readLe64( bytes, cursor, hash ) ) {
		return ReflectionResult<T>::failure(
			ReflectionError{ ReflectionErrorCode::TruncatedBinary, {}, "truncated reflection binary header" } );
	}
	if ( magic != kReflectionBinaryMagic ) {
		return ReflectionResult<T>::failure(
			ReflectionError{ ReflectionErrorCode::InvalidMagic, {}, "invalid reflection binary magic" } );
	}
	if ( version != kReflectionBinaryFormatVersion || flags != 0u ) {
		return ReflectionResult<T>::failure( ReflectionError{
			ReflectionErrorCode::UnsupportedVersion, {}, "unsupported reflection binary version/flags" } );
	}
	if ( hash != schemaHashOf<T>() ) {
		return ReflectionResult<T>::failure(
			ReflectionError{ ReflectionErrorCode::SchemaMismatch, {}, "reflection schema hash mismatch" } );
	}
	T out{};
	auto st = detail::deserializeBinaryValue( bytes, cursor, cfg, 0u, {}, out );
	if ( !st ) {
		return ReflectionResult<T>::failure( std::move( st ).error() );
	}
	if ( cursor != bytes.size() ) {
		return ReflectionResult<T>::failure(
			ReflectionError{ ReflectionErrorCode::TrailingBytes,
							 {},
							 "unexpected trailing bytes in reflection binary payload" } );
	}
	return ReflectionResult<T>::success( std::move( out ) );
}

template <ReflectableStruct T>
[[nodiscard]] std::vector<FieldDiffEntry> diffReflected( const T& before, const T& after,
														 const ReflectionConfig& cfg = {} ) {
	std::vector<FieldDiffEntry> diffs;
	if ( !cfg.enabled ) {
		return diffs;
	}
	detail::diffReflectedValues( before, after, {}, PropertyMetadata{}, cfg, 0u, diffs );
	return diffs;
}

// Pillar 4: Sandboxed deterministic gas-metered bytecode modding VM.

struct VmProgram {
	std::vector<VmInstruction> code{};
	std::vector<uint8_t> initialData{};
	uint32_t entryPc = 0u;

	[[nodiscard]] bool operator==( const VmProgram& ) const noexcept = default;
};

[[nodiscard]] inline std::vector<uint8_t> serializeVmProgram( const VmProgram& prog ) {
	std::vector<uint8_t> out;
	out.reserve( 20u + prog.code.size() * 16u + prog.initialData.size() );
	detail::appendLe32( out, kScriptBytecodeMagic );
	detail::appendLe16( out, kScriptBytecodeFormatVersion );
	detail::appendLe16( out, 0u );
	detail::appendLe32( out, prog.entryPc );
	detail::appendLe32( out, static_cast<uint32_t>( prog.code.size() ) );
	detail::appendLe32( out, static_cast<uint32_t>( prog.initialData.size() ) );
	for ( const auto& ins : prog.code ) {
		out.push_back( static_cast<uint8_t>( ins.op ) );
		out.push_back( ins.dst );
		out.push_back( ins.srcA );
		out.push_back( ins.srcB );
		detail::appendLe32( out, ins.aux );
		detail::appendLe64( out, static_cast<uint64_t>( ins.imm ) );
	}
	out.insert( out.end(), prog.initialData.begin(), prog.initialData.end() );
	return out;
}

[[nodiscard]] inline engine::fx::Result<VmProgram, VmStatus>
deserializeVmProgram( std::span<const uint8_t> bytes ) {
	size_t cursor = 0u;
	uint32_t magic = 0u;
	uint16_t version = 0u;
	uint16_t flags = 0u;
	uint32_t entryPc = 0u;
	uint32_t insCount = 0u;
	uint32_t dataBytes = 0u;
	if ( !detail::readLe32( bytes, cursor, magic ) || !detail::readLe16( bytes, cursor, version ) ||
		 !detail::readLe16( bytes, cursor, flags ) || !detail::readLe32( bytes, cursor, entryPc ) ||
		 !detail::readLe32( bytes, cursor, insCount ) || !detail::readLe32( bytes, cursor, dataBytes ) ) {
		return engine::fx::Result<VmProgram, VmStatus>::failure( VmStatus::InvalidModule );
	}
	if ( magic != kScriptBytecodeMagic || version != kScriptBytecodeFormatVersion || flags != 0u ) {
		return engine::fx::Result<VmProgram, VmStatus>::failure( VmStatus::InvalidModule );
	}
	const uint64_t expectedBytes =
		20ull + static_cast<uint64_t>( insCount ) * 16ull + static_cast<uint64_t>( dataBytes );
	if ( expectedBytes != static_cast<uint64_t>( bytes.size() ) ) {
		return engine::fx::Result<VmProgram, VmStatus>::failure( VmStatus::InvalidModule );
	}
	VmProgram prog{};
	prog.entryPc = entryPc;
	prog.code.resize( insCount );
	for ( uint32_t i = 0u; i < insCount; ++i ) {
		VmInstruction ins{};
		ins.op = static_cast<VmOpcode>( bytes[cursor++] );
		ins.dst = bytes[cursor++];
		ins.srcA = bytes[cursor++];
		ins.srcB = bytes[cursor++];
		uint32_t aux = 0u;
		uint64_t imm = 0ull;
		if ( !detail::readLe32( bytes, cursor, aux ) || !detail::readLe64( bytes, cursor, imm ) ) {
			return engine::fx::Result<VmProgram, VmStatus>::failure( VmStatus::InvalidModule );
		}
		ins.aux = aux;
		ins.imm = static_cast<int64_t>( imm );
		prog.code[i] = ins;
	}
	prog.initialData.assign( bytes.begin() + static_cast<std::ptrdiff_t>( cursor ), bytes.end() );
	return engine::fx::Result<VmProgram, VmStatus>::success( std::move( prog ) );
}

class BytecodeBuilder {
	struct Fixup {
		size_t instructionIndex = 0u;
		uint32_t labelId = 0u;
	};
	std::vector<VmInstruction> code_{};
	std::vector<std::optional<uint32_t>> labels_{};
	std::vector<Fixup> fixups_{};

public:
	using LabelId = uint32_t;

	[[nodiscard]] LabelId createLabel() {
		const LabelId id = static_cast<LabelId>( labels_.size() );
		labels_.push_back( std::nullopt );
		return id;
	}

	void bindLabel( LabelId id ) {
		if ( id < labels_.size() ) {
			labels_[id] = static_cast<uint32_t>( code_.size() );
		}
	}

	[[nodiscard]] uint32_t currentPc() const noexcept { return static_cast<uint32_t>( code_.size() ); }

	void emit( VmInstruction ins ) { code_.push_back( ins ); }

	void emitNop() { emit( VmInstruction{ VmOpcode::Nop, 0u, 0u, 0u, 0u, 0 } ); }
	void emitHalt() { emit( VmInstruction{ VmOpcode::Halt, 0u, 0u, 0u, 0u, 0 } ); }
	void emitRet() { emit( VmInstruction{ VmOpcode::Ret, 0u, 0u, 0u, 0u, 0 } ); }
	void emitMov( uint8_t dst, uint8_t src ) { emit( VmInstruction{ VmOpcode::Mov, dst, src, 0u, 0u, 0 } ); }
	void emitPush( uint8_t src ) { emit( VmInstruction{ VmOpcode::Push, 0u, src, 0u, 0u, 0 } ); }
	void emitPop( uint8_t dst ) { emit( VmInstruction{ VmOpcode::Pop, dst, 0u, 0u, 0u, 0 } ); }
	void emitYield( uint8_t valReg = 0u ) { emit( VmInstruction{ VmOpcode::Yield, 0u, valReg, 0u, 0u, 0 } ); }
	void emitWaitSec( uint8_t secReg ) { emit( VmInstruction{ VmOpcode::WaitSec, 0u, secReg, 0u, 0u, 0 } ); }
	void emitJumpPc( uint32_t targetPc ) { emit( VmInstruction{ VmOpcode::Jump, 0u, 0u, 0u, targetPc, 0 } ); }
	void emitCallPc( uint32_t targetPc ) { emit( VmInstruction{ VmOpcode::Call, 0u, 0u, 0u, targetPc, 0 } ); }

	void emitLoadImmI64( uint8_t dst, int64_t value ) {
		emit( VmInstruction{ VmOpcode::LoadImmI64, dst, 0u, 0u, 0u, value } );
	}

	void emitLoadImmF64( uint8_t dst, double value ) {
		emit( VmInstruction{ VmOpcode::LoadImmF64, dst, 0u, 0u, 0u, std::bit_cast<int64_t>( value ) } );
	}

	void emitAlu( VmOpcode op, uint8_t dst, uint8_t srcA, uint8_t srcB = 0u, uint32_t aux = 0u ) {
		emit( VmInstruction{ op, dst, srcA, srcB, aux, 0 } );
	}

	void emitMem( VmOpcode op, uint8_t regVal, uint8_t regBase, int64_t offset = 0 ) {
		emit( VmInstruction{ op, regVal, regBase, 0u, 0u, offset } );
	}

	void emitSyscall( uint32_t syscallId, uint8_t argReg = 0u, uint8_t dstReg = 0u ) {
		emit( VmInstruction{ VmOpcode::Syscall, dstReg, argReg, 0u, syscallId, 0 } );
	}

	void emitJump( LabelId target ) {
		fixups_.push_back( Fixup{ code_.size(), target } );
		emit( VmInstruction{ VmOpcode::Jump, 0u, 0u, 0u, 0u, 0 } );
	}

	void emitJumpIfZero( uint8_t condReg, LabelId target ) {
		fixups_.push_back( Fixup{ code_.size(), target } );
		emit( VmInstruction{ VmOpcode::JumpIfZero, 0u, condReg, 0u, 0u, 0 } );
	}

	void emitJumpIfNonZero( uint8_t condReg, LabelId target ) {
		fixups_.push_back( Fixup{ code_.size(), target } );
		emit( VmInstruction{ VmOpcode::JumpIfNonZero, 0u, condReg, 0u, 0u, 0 } );
	}

	void emitCall( LabelId target ) {
		fixups_.push_back( Fixup{ code_.size(), target } );
		emit( VmInstruction{ VmOpcode::Call, 0u, 0u, 0u, 0u, 0 } );
	}

	[[nodiscard]] std::optional<VmProgram> finish( uint32_t entryPc = 0u,
												   std::vector<uint8_t> initialData = {} ) const {
		VmProgram prog{};
		prog.code = code_;
		prog.initialData = std::move( initialData );
		prog.entryPc = entryPc;
		for ( const auto& fx : fixups_ ) {
			if ( fx.labelId >= labels_.size() || !labels_[fx.labelId].has_value() ) {
				return std::nullopt;
			}
			prog.code[fx.instructionIndex].aux = *labels_[fx.labelId];
		}
		return prog;
	}
};

struct VmSyscallContext {
	std::array<uint64_t, kVmRegisterCount>& regs;
	std::span<uint8_t> linearMemory;
	uint8_t dstReg = 0u;
	uint8_t argReg = 0u;
	uint32_t grantedCapabilities = 0u;

	[[nodiscard]] int64_t getI64( uint8_t r ) const noexcept {
		return ( r < kVmRegisterCount ) ? static_cast<int64_t>( regs[r] ) : 0;
	}
	[[nodiscard]] double getF64( uint8_t r ) const noexcept {
		return ( r < kVmRegisterCount ) ? std::bit_cast<double>( regs[r] ) : 0.0;
	}
	void setI64( uint8_t r, int64_t v ) noexcept {
		if ( r < kVmRegisterCount ) {
			regs[r] = static_cast<uint64_t>( v );
		}
	}
	void setF64( uint8_t r, double v ) noexcept {
		if ( r < kVmRegisterCount ) {
			regs[r] = std::bit_cast<uint64_t>( v );
		}
	}
};

struct VmSyscallBinding {
	uint32_t syscallId = 0u;
	uint32_t requiredCapabilities = 0u;
	VmStatus ( *handler )( VmSyscallContext& ctx, void* userData ) = nullptr;
	void* userData = nullptr;
};

struct VmExecutionResult {
	VmStatus status = VmStatus::Ready;
	uint64_t gasUsed = 0ull;
	uint64_t gasRemaining = 0ull;
	uint64_t instructionsExecuted = 0ull;
	uint32_t finalPc = 0u;
	std::array<uint64_t, kVmRegisterCount> registers{};
	double waitSeconds = 0.0;

	[[nodiscard]] int64_t regI64( uint8_t r ) const noexcept {
		return ( r < kVmRegisterCount ) ? static_cast<int64_t>( registers[r] ) : 0;
	}
	[[nodiscard]] double regF64( uint8_t r ) const noexcept {
		return ( r < kVmRegisterCount ) ? std::bit_cast<double>( registers[r] ) : 0.0;
	}
};

struct VmContext {
	std::vector<uint8_t> linearMemory{};
	std::vector<uint64_t> operandStack{};
	std::vector<uint32_t> callStack{};
	std::array<uint64_t, kVmRegisterCount> registers{};
	uint32_t pc = 0u;
	VmStatus status = VmStatus::Ready;
	int64_t waitRemainingNs = 0;
	int64_t residualCarryNs = 0;
	uint64_t wakeDeadlineNs = 0ull;
	bool active = false;
	bool initialized = false;

	void initCapacity( const ScriptingVmConfig& cfg ) {
		if ( linearMemory.size() != cfg.linearMemoryBytes ) {
			linearMemory.assign( cfg.linearMemoryBytes, 0u );
		} else {
			std::fill( linearMemory.begin(), linearMemory.end(), static_cast<uint8_t>( 0u ) );
		}
		operandStack.clear();
		operandStack.reserve( std::min<uint32_t>( cfg.maxStackDepth, 65536u ) );
		callStack.clear();
		callStack.reserve( std::min<uint32_t>( cfg.maxCallDepth, 65536u ) );
		registers.fill( 0ull );
		pc = 0u;
		status = VmStatus::Ready;
		waitRemainingNs = 0;
		residualCarryNs = 0;
		wakeDeadlineNs = 0ull;
		active = false;
		initialized = true;
	}

	void loadInitialData( const VmProgram& prog ) noexcept {
		if ( !prog.initialData.empty() && prog.initialData.size() <= linearMemory.size() ) {
			std::memcpy( linearMemory.data(), prog.initialData.data(), prog.initialData.size() );
		}
	}

	void resetStacksAndRegs() noexcept {
		operandStack.clear();
		callStack.clear();
		registers.fill( 0ull );
		status = VmStatus::Ready;
	}
};

namespace detail {

[[nodiscard]] inline bool computeSafeMemoryAddress( int64_t base, int64_t offset, size_t width, size_t memSize,
													size_t& outAddr ) noexcept {
	if ( ( offset > 0 && base > std::numeric_limits<int64_t>::max() - offset ) ||
		 ( offset < 0 && base < std::numeric_limits<int64_t>::min() - offset ) ) {
		return false;
	}
	const int64_t effective = base + offset;
	if ( effective < 0 ) {
		return false;
	}
	const uint64_t uAddr = static_cast<uint64_t>( effective );
	if ( width > memSize || uAddr > static_cast<uint64_t>( memSize - width ) ) {
		return false;
	}
	outAddr = static_cast<size_t>( uAddr );
	return true;
}

[[nodiscard]] constexpr bool isMemoryOpcode( VmOpcode op ) noexcept {
	return op == VmOpcode::LoadU8 || op == VmOpcode::StoreU8 || op == VmOpcode::LoadI32 ||
		   op == VmOpcode::StoreI32 || op == VmOpcode::LoadI64 || op == VmOpcode::StoreI64 ||
		   op == VmOpcode::LoadF64 || op == VmOpcode::StoreF64;
}

} // namespace detail

class SandboxedScriptVm {
	ScriptingVmConfig cfg_{};
	uint32_t grantedCapabilities_ = 0u;
	std::vector<VmSyscallBinding> syscalls_{};
	std::vector<uint8_t> linearMemory_{};
	std::vector<uint64_t> operandStack_{};
	std::vector<uint32_t> callStack_{};

public:
	explicit SandboxedScriptVm( ScriptingVmConfig cfg = {}, uint32_t grantedCapabilities = 0u )
		: cfg_( cfg ), grantedCapabilities_( grantedCapabilities ) {
		if ( cfg_.enabled ) {
			linearMemory_.assign( cfg_.linearMemoryBytes, 0u );
			operandStack_.reserve( std::min<uint32_t>( cfg_.maxStackDepth, 65536u ) );
			callStack_.reserve( std::min<uint32_t>( cfg_.maxCallDepth, 4096u ) );
		}
	}

	[[nodiscard]] const ScriptingVmConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] uint32_t grantedCapabilities() const noexcept { return grantedCapabilities_; }
	void setGrantedCapabilities( uint32_t mask ) noexcept { grantedCapabilities_ = mask; }
	[[nodiscard]] std::span<const uint8_t> linearMemory() const noexcept { return linearMemory_; }

	void registerSyscall( VmSyscallBinding binding ) {
		for ( auto& existing : syscalls_ ) {
			if ( existing.syscallId == binding.syscallId ) {
				existing = binding;
				return;
			}
		}
		syscalls_.push_back( binding );
	}

	[[nodiscard]] VmStatus validateProgram( const VmProgram& prog ) const noexcept {
		if ( !cfg_.enabled ) {
			return VmStatus::Disabled;
		}
		if ( prog.code.empty() || prog.entryPc >= prog.code.size() ||
			 prog.initialData.size() > cfg_.linearMemoryBytes ) {
			return VmStatus::InvalidModule;
		}
		for ( const auto& ins : prog.code ) {
			if ( static_cast<uint8_t>( ins.op ) > static_cast<uint8_t>( kMaxVmOpcode ) ) {
				return VmStatus::InvalidOpcode;
			}
			if ( ins.dst >= kVmRegisterCount || ins.srcA >= kVmRegisterCount || ins.srcB >= kVmRegisterCount ) {
				return VmStatus::InvalidRegister;
			}
			if ( ins.op == VmOpcode::FmaF64 && ins.aux >= kVmRegisterCount ) {
				return VmStatus::InvalidRegister;
			}
			if ( ( ins.op == VmOpcode::Jump || ins.op == VmOpcode::JumpIfZero ||
				   ins.op == VmOpcode::JumpIfNonZero || ins.op == VmOpcode::Call ) &&
				 ins.aux >= prog.code.size() ) {
				return VmStatus::InvalidJumpTarget;
			}
			if ( ins.op == VmOpcode::LoadImmF64 && cfg_.trapOnNonFiniteFloat ) {
				const double val = std::bit_cast<double>( ins.imm );
				if ( !std::isfinite( val ) ) {
					return VmStatus::NonFiniteFloat;
				}
			}
		}
		return VmStatus::Ready;
	}

	[[nodiscard]] VmExecutionResult execute( const VmProgram& prog,
											 std::optional<uint64_t> gasLimitOverride = std::nullopt,
											 std::span<const std::pair<uint8_t, uint64_t>> initialRegs = {} ) {
		VmExecutionResult res{};
		if ( !cfg_.enabled ) {
			res.status = VmStatus::Disabled;
			return res;
		}

		const VmStatus valid = validateProgram( prog );
		if ( valid != VmStatus::Ready ) {
			res.status = valid;
			return res;
		}

		if ( linearMemory_.size() != cfg_.linearMemoryBytes ) {
			linearMemory_.assign( cfg_.linearMemoryBytes, 0u );
		} else {
			std::fill( linearMemory_.begin(), linearMemory_.end(), static_cast<uint8_t>( 0u ) );
		}
		if ( !prog.initialData.empty() ) {
			std::memcpy( linearMemory_.data(), prog.initialData.data(), prog.initialData.size() );
		}

		std::array<uint64_t, kVmRegisterCount> regs{};
		for ( const auto& [regIdx, rawVal] : initialRegs ) {
			if ( regIdx < kVmRegisterCount ) {
				regs[regIdx] = rawVal;
			}
		}

		operandStack_.clear();
		callStack_.clear();

		return runLoop( prog, regs, linearMemory_, operandStack_, callStack_, prog.entryPc,
						gasLimitOverride.value_or( cfg_.defaultGasLimit ) );
	}

	[[nodiscard]] VmExecutionResult executeInContext(
		const VmProgram& prog,
		VmContext& ctx,
		bool resetLinearMemory = false,
		std::optional<uint64_t> gasLimitOverride = std::nullopt,
		std::optional<uint32_t> startPcOverride = std::nullopt,
		std::span<const std::pair<uint8_t, uint64_t>> initialRegs = {},
		bool skipValidation = false ) {
		VmExecutionResult res{};
		if ( !cfg_.enabled ) {
			res.status = VmStatus::Disabled;
			ctx.status = res.status;
			return res;
		}
		if ( !skipValidation ) {
			const VmStatus valid = validateProgram( prog );
			if ( valid != VmStatus::Ready ) {
				res.status = valid;
				ctx.status = res.status;
				return res;
			}
		}
		if ( !ctx.initialized || ctx.linearMemory.size() != cfg_.linearMemoryBytes ) {
			ctx.initCapacity( cfg_ );
		}
		if ( resetLinearMemory ) {
			std::fill( ctx.linearMemory.begin(), ctx.linearMemory.end(), static_cast<uint8_t>( 0u ) );
			ctx.loadInitialData( prog );
		}
		ctx.resetStacksAndRegs();
		for ( const auto& [regIdx, rawVal] : initialRegs ) {
			if ( regIdx < kVmRegisterCount ) {
				ctx.registers[regIdx] = rawVal;
			}
		}
		const uint32_t startPc = startPcOverride.value_or( prog.entryPc );
		if ( startPc >= prog.code.size() ) {
			res.status = VmStatus::InvalidJumpTarget;
			ctx.status = res.status;
			return res;
		}
		res = runLoop( prog, ctx.registers, ctx.linearMemory, ctx.operandStack, ctx.callStack, startPc,
					   gasLimitOverride.value_or( cfg_.defaultGasLimit ) );
		ctx.pc = res.finalPc;
		ctx.status = res.status;
		ctx.active = ( res.status == VmStatus::SuspendedYield || res.status == VmStatus::SuspendedWait );
		return res;
	}

	[[nodiscard]] VmExecutionResult resumeContext( const VmProgram& prog,
												   VmContext& ctx,
												   std::optional<uint64_t> gasLimitOverride = std::nullopt,
												   bool skipValidation = false ) {
		VmExecutionResult res{};
		if ( !cfg_.enabled ) {
			res.status = VmStatus::Disabled;
			ctx.status = res.status;
			return res;
		}
		if ( !skipValidation ) {
			const VmStatus valid = validateProgram( prog );
			if ( valid != VmStatus::Ready ) {
				res.status = valid;
				ctx.status = res.status;
				return res;
			}
		}
		if ( !ctx.active ||
			 ( ctx.status != VmStatus::SuspendedYield && ctx.status != VmStatus::SuspendedWait ) ) {
			res.status = VmStatus::InvalidModule;
			return res;
		}
		if ( ctx.pc >= prog.code.size() ) {
			res.status = VmStatus::InvalidJumpTarget;
			ctx.status = res.status;
			ctx.active = false;
			return res;
		}
		res = runLoop( prog, ctx.registers, ctx.linearMemory, ctx.operandStack, ctx.callStack, ctx.pc,
					   gasLimitOverride.value_or( cfg_.defaultGasLimit ) );
		ctx.pc = res.finalPc;
		ctx.status = res.status;
		ctx.active = ( res.status == VmStatus::SuspendedYield || res.status == VmStatus::SuspendedWait );
		return res;
	}

private:
	[[nodiscard]] VmExecutionResult runLoop( const VmProgram& prog,
											 std::array<uint64_t, kVmRegisterCount>& regs,
											 std::vector<uint8_t>& linearMemory,
											 std::vector<uint64_t>& operandStack,
											 std::vector<uint32_t>& callStack,
											 uint32_t startPc,
											 uint64_t gasLimit ) {
		VmExecutionResult res{};
		const uint64_t gasStep = std::max<uint64_t>( 1ull, static_cast<uint64_t>( cfg_.instructionGasCost ) );
		const uint64_t memGasStep = std::max<uint64_t>( 1ull, static_cast<uint64_t>( cfg_.memoryOpGasCost ) );
		const uint64_t syscallGasStep =
			std::max<uint64_t>( 1ull, static_cast<uint64_t>( cfg_.syscallGasCost ) );

		uint32_t pc = startPc;
		uint64_t gasRemaining = gasLimit;
		uint64_t gasUsed = 0ull;
		uint64_t instructionsExecuted = 0ull;
		double waitSeconds = 0.0;
		VmStatus status = VmStatus::Ready;

		auto asI64 = [&]( uint8_t r ) noexcept -> int64_t { return static_cast<int64_t>( regs[r] ); };
		auto asF64 = [&]( uint8_t r ) noexcept -> double { return std::bit_cast<double>( regs[r] ); };
		auto setI64 = [&]( uint8_t r, int64_t v ) noexcept { regs[r] = static_cast<uint64_t>( v ); };
		auto setF64 = [&]( uint8_t r, double v ) noexcept -> bool {
			if ( cfg_.trapOnNonFiniteFloat && !std::isfinite( v ) ) {
				status = VmStatus::NonFiniteFloat;
				return false;
			}
			regs[r] = std::bit_cast<uint64_t>( v );
			return true;
		};

		while ( status == VmStatus::Ready ) {
			if ( pc >= prog.code.size() ) {
				status = VmStatus::InvalidJumpTarget;
				break;
			}

			const VmInstruction& ins = prog.code[pc];
			const uint64_t cost = detail::isMemoryOpcode( ins.op )	? memGasStep
								  : ( ins.op == VmOpcode::Syscall ) ? syscallGasStep
																	: gasStep;
			if ( gasRemaining < cost ) {
				status = VmStatus::OutOfGas;
				break;
			}
			gasRemaining -= cost;
			gasUsed += cost;
			++instructionsExecuted;

			uint32_t nextPc = pc + 1u;

			switch ( ins.op ) {
				case VmOpcode::Nop:
					break;
				case VmOpcode::Halt:
					status = VmStatus::Halted;
					nextPc = pc;
					break;
				case VmOpcode::Jump:
					nextPc = ins.aux;
					break;
				case VmOpcode::JumpIfZero:
					if ( regs[ins.srcA] == 0ull ) {
						nextPc = ins.aux;
					}
					break;
				case VmOpcode::JumpIfNonZero:
					if ( regs[ins.srcA] != 0ull ) {
						nextPc = ins.aux;
					}
					break;
				case VmOpcode::Call:
					if ( callStack.size() >= cfg_.maxCallDepth ) {
						status = VmStatus::CallDepthExceeded;
						nextPc = pc;
						break;
					}
					callStack.push_back( pc + 1u );
					nextPc = ins.aux;
					break;
				case VmOpcode::Ret:
					if ( callStack.empty() ) {
						status = VmStatus::StackUnderflow;
						nextPc = pc;
						break;
					}
					nextPc = callStack.back();
					callStack.pop_back();
					break;
				case VmOpcode::LoadImmI64:
					setI64( ins.dst, ins.imm );
					break;
				case VmOpcode::LoadImmF64:
					(void)setF64( ins.dst, std::bit_cast<double>( ins.imm ) );
					break;
				case VmOpcode::Mov:
					regs[ins.dst] = regs[ins.srcA];
					break;
				case VmOpcode::Push:
					if ( operandStack.size() >= cfg_.maxStackDepth ) {
						status = VmStatus::StackOverflow;
						nextPc = pc;
						break;
					}
					operandStack.push_back( regs[ins.srcA] );
					break;
				case VmOpcode::Pop:
					if ( operandStack.empty() ) {
						status = VmStatus::StackUnderflow;
						nextPc = pc;
						break;
					}
					regs[ins.dst] = operandStack.back();
					operandStack.pop_back();
					break;
				case VmOpcode::AddI64:
					regs[ins.dst] = regs[ins.srcA] + regs[ins.srcB];
					break;
				case VmOpcode::SubI64:
					regs[ins.dst] = regs[ins.srcA] - regs[ins.srcB];
					break;
				case VmOpcode::MulI64:
					regs[ins.dst] = regs[ins.srcA] * regs[ins.srcB];
					break;
				case VmOpcode::DivI64: {
					const int64_t lhs = asI64( ins.srcA );
					const int64_t rhs = asI64( ins.srcB );
					if ( rhs == 0 || ( lhs == std::numeric_limits<int64_t>::min() && rhs == -1 ) ) {
						status = VmStatus::DivisionByZero;
						nextPc = pc;
						break;
					}
					setI64( ins.dst, lhs / rhs );
					break;
				}
				case VmOpcode::ModI64: {
					const int64_t lhs = asI64( ins.srcA );
					const int64_t rhs = asI64( ins.srcB );
					if ( rhs == 0 || ( lhs == std::numeric_limits<int64_t>::min() && rhs == -1 ) ) {
						status = VmStatus::DivisionByZero;
						nextPc = pc;
						break;
					}
					setI64( ins.dst, lhs % rhs );
					break;
				}
				case VmOpcode::NegI64:
					regs[ins.dst] = 0ull - regs[ins.srcA];
					break;
				case VmOpcode::AndI64:
					regs[ins.dst] = regs[ins.srcA] & regs[ins.srcB];
					break;
				case VmOpcode::OrI64:
					regs[ins.dst] = regs[ins.srcA] | regs[ins.srcB];
					break;
				case VmOpcode::XorI64:
					regs[ins.dst] = regs[ins.srcA] ^ regs[ins.srcB];
					break;
				case VmOpcode::ShlI64:
					regs[ins.dst] = regs[ins.srcA] << ( regs[ins.srcB] & 63ull );
					break;
				case VmOpcode::ShrI64:
					regs[ins.dst] = regs[ins.srcA] >> ( regs[ins.srcB] & 63ull );
					break;
				case VmOpcode::CmpEqI64:
					setI64( ins.dst, asI64( ins.srcA ) == asI64( ins.srcB ) ? 1 : 0 );
					break;
				case VmOpcode::CmpNeI64:
					setI64( ins.dst, asI64( ins.srcA ) != asI64( ins.srcB ) ? 1 : 0 );
					break;
				case VmOpcode::CmpLtI64:
					setI64( ins.dst, asI64( ins.srcA ) < asI64( ins.srcB ) ? 1 : 0 );
					break;
				case VmOpcode::CmpLeI64:
					setI64( ins.dst, asI64( ins.srcA ) <= asI64( ins.srcB ) ? 1 : 0 );
					break;
				case VmOpcode::CmpGtI64:
					setI64( ins.dst, asI64( ins.srcA ) > asI64( ins.srcB ) ? 1 : 0 );
					break;
				case VmOpcode::CmpGeI64:
					setI64( ins.dst, asI64( ins.srcA ) >= asI64( ins.srcB ) ? 1 : 0 );
					break;
				case VmOpcode::AddF64:
					(void)setF64( ins.dst, asF64( ins.srcA ) + asF64( ins.srcB ) );
					break;
				case VmOpcode::SubF64:
					(void)setF64( ins.dst, asF64( ins.srcA ) - asF64( ins.srcB ) );
					break;
				case VmOpcode::MulF64:
					(void)setF64( ins.dst, asF64( ins.srcA ) * asF64( ins.srcB ) );
					break;
				case VmOpcode::DivF64: {
					const double rhs = asF64( ins.srcB );
					if ( rhs == 0.0 ) {
						status = VmStatus::DivisionByZero;
						nextPc = pc;
						break;
					}
					(void)setF64( ins.dst, asF64( ins.srcA ) / rhs );
					break;
				}
				case VmOpcode::NegF64:
					(void)setF64( ins.dst, -asF64( ins.srcA ) );
					break;
				case VmOpcode::SqrtF64: {
					const double v = asF64( ins.srcA );
					if ( v < 0.0 ) {
						status = VmStatus::NonFiniteFloat;
						nextPc = pc;
						break;
					}
					(void)setF64( ins.dst, std::sqrt( v ) );
					break;
				}
				case VmOpcode::AbsF64:
					(void)setF64( ins.dst, std::fabs( asF64( ins.srcA ) ) );
					break;
				case VmOpcode::MinF64:
					(void)setF64( ins.dst, std::min( asF64( ins.srcA ), asF64( ins.srcB ) ) );
					break;
				case VmOpcode::MaxF64:
					(void)setF64( ins.dst, std::max( asF64( ins.srcA ), asF64( ins.srcB ) ) );
					break;
				case VmOpcode::FmaF64:
					(void)setF64( ins.dst, std::fma( asF64( ins.srcA ), asF64( ins.srcB ),
													 asF64( static_cast<uint8_t>( ins.aux ) ) ) );
					break;
				case VmOpcode::I64ToF64:
					(void)setF64( ins.dst, static_cast<double>( asI64( ins.srcA ) ) );
					break;
				case VmOpcode::F64ToI64: {
					const double v = asF64( ins.srcA );
					if ( !std::isfinite( v ) || v < -9223372036854775808.0 || v >= 9223372036854775808.0 ) {
						status = VmStatus::NonFiniteFloat;
						nextPc = pc;
						break;
					}
					setI64( ins.dst, static_cast<int64_t>( v ) );
					break;
				}
				case VmOpcode::CmpLtF64:
					setI64( ins.dst, asF64( ins.srcA ) < asF64( ins.srcB ) ? 1 : 0 );
					break;
				case VmOpcode::CmpLeF64:
					setI64( ins.dst, asF64( ins.srcA ) <= asF64( ins.srcB ) ? 1 : 0 );
					break;
				case VmOpcode::CmpEqF64:
					setI64( ins.dst, asF64( ins.srcA ) == asF64( ins.srcB ) ? 1 : 0 );
					break;
				case VmOpcode::CmpGtF64:
					setI64( ins.dst, asF64( ins.srcA ) > asF64( ins.srcB ) ? 1 : 0 );
					break;
				case VmOpcode::CmpGeF64:
					setI64( ins.dst, asF64( ins.srcA ) >= asF64( ins.srcB ) ? 1 : 0 );
					break;
				case VmOpcode::LoadU8: {
					size_t addr = 0u;
					if ( !detail::computeSafeMemoryAddress( asI64( ins.srcA ), ins.imm, 1u,
															linearMemory.size(), addr ) ) {
						status = VmStatus::OutOfBounds;
						nextPc = pc;
						break;
					}
					regs[ins.dst] = static_cast<uint64_t>( linearMemory[addr] );
					break;
				}
				case VmOpcode::StoreU8: {
					size_t addr = 0u;
					if ( !detail::computeSafeMemoryAddress( asI64( ins.srcA ), ins.imm, 1u,
															linearMemory.size(), addr ) ) {
						status = VmStatus::OutOfBounds;
						nextPc = pc;
						break;
					}
					linearMemory[addr] = static_cast<uint8_t>( regs[ins.dst] & 0xFFull );
					break;
				}
				case VmOpcode::LoadI32: {
					size_t addr = 0u;
					if ( !detail::computeSafeMemoryAddress( asI64( ins.srcA ), ins.imm, 4u,
															linearMemory.size(), addr ) ) {
						status = VmStatus::OutOfBounds;
						nextPc = pc;
						break;
					}
					uint32_t raw = 0u;
					std::memcpy( &raw, linearMemory.data() + addr, 4u );
					setI64( ins.dst, static_cast<int64_t>( static_cast<int32_t>( raw ) ) );
					break;
				}
				case VmOpcode::StoreI32: {
					size_t addr = 0u;
					if ( !detail::computeSafeMemoryAddress( asI64( ins.srcA ), ins.imm, 4u,
															linearMemory.size(), addr ) ) {
						status = VmStatus::OutOfBounds;
						nextPc = pc;
						break;
					}
					const uint32_t raw = static_cast<uint32_t>( regs[ins.dst] & 0xFFFFFFFFull );
					std::memcpy( linearMemory.data() + addr, &raw, 4u );
					break;
				}
				case VmOpcode::LoadI64: {
					size_t addr = 0u;
					if ( !detail::computeSafeMemoryAddress( asI64( ins.srcA ), ins.imm, 8u,
															linearMemory.size(), addr ) ) {
						status = VmStatus::OutOfBounds;
						nextPc = pc;
						break;
					}
					uint64_t raw = 0ull;
					std::memcpy( &raw, linearMemory.data() + addr, 8u );
					regs[ins.dst] = raw;
					break;
				}
				case VmOpcode::StoreI64: {
					size_t addr = 0u;
					if ( !detail::computeSafeMemoryAddress( asI64( ins.srcA ), ins.imm, 8u,
															linearMemory.size(), addr ) ) {
						status = VmStatus::OutOfBounds;
						nextPc = pc;
						break;
					}
					const uint64_t raw = regs[ins.dst];
					std::memcpy( linearMemory.data() + addr, &raw, 8u );
					break;
				}
				case VmOpcode::LoadF64: {
					size_t addr = 0u;
					if ( !detail::computeSafeMemoryAddress( asI64( ins.srcA ), ins.imm, 8u,
															linearMemory.size(), addr ) ) {
						status = VmStatus::OutOfBounds;
						nextPc = pc;
						break;
					}
					uint64_t raw = 0ull;
					std::memcpy( &raw, linearMemory.data() + addr, 8u );
					(void)setF64( ins.dst, std::bit_cast<double>( raw ) );
					break;
				}
				case VmOpcode::StoreF64: {
					size_t addr = 0u;
					if ( !detail::computeSafeMemoryAddress( asI64( ins.srcA ), ins.imm, 8u,
															linearMemory.size(), addr ) ) {
						status = VmStatus::OutOfBounds;
						nextPc = pc;
						break;
					}
					const double v = asF64( ins.dst );
					if ( cfg_.trapOnNonFiniteFloat && !std::isfinite( v ) ) {
						status = VmStatus::NonFiniteFloat;
						nextPc = pc;
						break;
					}
					const uint64_t raw = std::bit_cast<uint64_t>( v );
					std::memcpy( linearMemory.data() + addr, &raw, 8u );
					break;
				}
				case VmOpcode::Syscall: {
					const VmSyscallBinding* binding = nullptr;
					for ( const auto& b : syscalls_ ) {
						if ( b.syscallId == ins.aux ) {
							binding = &b;
							break;
						}
					}
					if ( binding == nullptr || binding->handler == nullptr ) {
						status = VmStatus::CapabilityDenied;
						nextPc = pc;
						break;
					}
					if ( ( grantedCapabilities_ & binding->requiredCapabilities ) !=
						 binding->requiredCapabilities ) {
						status = VmStatus::CapabilityDenied;
						nextPc = pc;
						break;
					}
					VmSyscallContext ctx{ regs, linearMemory, ins.dst, ins.srcA, grantedCapabilities_ };
					const VmStatus callStatus = binding->handler( ctx, binding->userData );
					if ( callStatus != VmStatus::Ready ) {
						status = callStatus;
						nextPc = pc;
					}
					break;
				}
				case VmOpcode::SinF64:
					(void)setF64( ins.dst, std::sin( asF64( ins.srcA ) ) );
					break;
				case VmOpcode::CosF64:
					(void)setF64( ins.dst, std::cos( asF64( ins.srcA ) ) );
					break;
				case VmOpcode::FloorF64:
					(void)setF64( ins.dst, std::floor( asF64( ins.srcA ) ) );
					break;
				case VmOpcode::CeilF64:
					(void)setF64( ins.dst, std::ceil( asF64( ins.srcA ) ) );
					break;
				case VmOpcode::RoundF64:
					(void)setF64( ins.dst, std::round( asF64( ins.srcA ) ) );
					break;
				case VmOpcode::ExpF64:
					(void)setF64( ins.dst, std::exp( asF64( ins.srcA ) ) );
					break;
				case VmOpcode::LogF64: {
					const double v = asF64( ins.srcA );
					if ( v <= 0.0 ) {
						status = VmStatus::NonFiniteFloat;
						nextPc = pc;
						break;
					}
					(void)setF64( ins.dst, std::log( v ) );
					break;
				}
				case VmOpcode::PowF64:
					(void)setF64( ins.dst, std::pow( asF64( ins.srcA ), asF64( ins.srcB ) ) );
					break;
				case VmOpcode::ModF64: {
					const double rhs = asF64( ins.srcB );
					if ( rhs == 0.0 ) {
						status = VmStatus::DivisionByZero;
						nextPc = pc;
						break;
					}
					(void)setF64( ins.dst, std::fmod( asF64( ins.srcA ), rhs ) );
					break;
				}
				case VmOpcode::Yield:
					regs[0] = regs[ins.srcA];
					status = VmStatus::SuspendedYield;
					nextPc = pc + 1u;
					break;
				case VmOpcode::WaitSec: {
					const double sec = asF64( ins.srcA );
					if ( cfg_.trapOnNonFiniteFloat && !std::isfinite( sec ) ) {
						status = VmStatus::NonFiniteFloat;
						nextPc = pc;
						break;
					}
					waitSeconds = sec > 0.0 ? sec : 0.0;
					status = VmStatus::SuspendedWait;
					nextPc = pc + 1u;
					break;
				}
			}

			if ( status != VmStatus::Ready ) {
				if ( status == VmStatus::SuspendedYield || status == VmStatus::SuspendedWait ) {
					pc = nextPc;
				}
				break;
			}
			pc = nextPc;
		}

		res.status = status;
		res.gasUsed = gasUsed;
		res.gasRemaining = gasRemaining;
		res.instructionsExecuted = instructionsExecuted;
		res.finalPc = pc;
		res.registers = regs;
		res.waitSeconds = waitSeconds;
		return res;
	}
};

} // namespace engine::core::extensibility

#endif // ORRA_ENGINE_CORE_EXTENSIBILITY_CROSS_PLATFORM_I18N_REFLECTION_AND_SCRIPTING_HPP_INCLUDED
