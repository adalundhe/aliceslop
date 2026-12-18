#pragma once
#ifndef ORRA_ENGINE_CORE_EXTENSIBILITY_CROSS_PLATFORM_I18N_REFLECTION_AND_SCRIPTING_H_INCLUDED
#define ORRA_ENGINE_CORE_EXTENSIBILITY_CROSS_PLATFORM_I18N_REFLECTION_AND_SCRIPTING_H_INCLUDED

// Pure C++20 POD/ABI types for cross-platform build/transcode planning, .orrapatch binary deltas,
// Unicode i18n/L10n + UAX #9 bidi runs, zero-macro compile-time reflection, and the sandboxed VM.

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace engine::core::extensibility {

// Wire format magics and standard cryptographic/architectural constants.
inline constexpr uint32_t kOrraPatchMagic = 0x5052524Fu; // 'ORRP'
inline constexpr uint16_t kOrraPatchFormatVersion = 1u;
inline constexpr uint32_t kReflectionBinaryMagic = 0x4652524Fu; // 'ORRF'
inline constexpr uint16_t kReflectionBinaryFormatVersion = 1u;
inline constexpr uint32_t kScriptBytecodeMagic = 0x4D56524Fu; // 'ORVM'
inline constexpr uint16_t kScriptBytecodeFormatVersion = 1u;
inline constexpr size_t kSha256DigestBytes = 32u;	// FIPS 180-4
inline constexpr uint32_t kBidiMaxSpecDepth = 125u; // Unicode UAX #9 max_depth
inline constexpr uint8_t kVmRegisterCount = 16u;

enum class TargetPlatform : uint8_t {
	MacOsAppleSiliconMetal31 = 0u,
	IosAstc = 1u,
	VisionOsAstc = 2u,
	LinuxVulkanBc7 = 3u,
	WindowsDx12Bc7 = 4u,
	ConsoleGen9 = 5u,
};

enum class GraphicsBackend : uint8_t {
	Metal31 = 0u,
	Vulkan13 = 1u,
	DirectX12 = 2u,
	ConsoleProprietary = 3u,
};

enum class ShaderIrFormat : uint8_t {
	MetalAir31 = 0u,
	SpirV16 = 1u,
	Dxil67 = 2u,
	ConsoleShaderBinary = 3u,
};

enum class TextureCompressionFormat : uint8_t {
	None = 0u,
	Astc4x4 = 1u,
	Astc6x6 = 2u,
	Bc7 = 3u,
	Bc5Normal = 4u,
	Bc6hHdr = 5u,
	Rgba16Float = 6u,
};

enum class AudioCodecFormat : uint8_t {
	None = 0u,
	Pcm16 = 1u,
	Opus = 2u,
	AacLc = 3u,
	HardwareAdpcm = 4u,
};

enum class AssetMediaKind : uint8_t {
	AlbedoTexture = 0u,
	NormalTexture = 1u,
	HdrCubemap = 2u,
	ShaderSource = 3u,
	MusicStream = 4u,
	SfxOneShot = 5u,
	RawBinary = 6u,
};

struct TargetProfile {
	TargetPlatform platform = TargetPlatform::MacOsAppleSiliconMetal31;
	std::string_view profileId{};
	GraphicsBackend graphics = GraphicsBackend::Metal31;
	ShaderIrFormat shaderIr = ShaderIrFormat::MetalAir31;
	TextureCompressionFormat albedoTextureFormat = TextureCompressionFormat::Astc4x4;
	TextureCompressionFormat normalTextureFormat = TextureCompressionFormat::Astc4x4;
	TextureCompressionFormat hdrTextureFormat = TextureCompressionFormat::Rgba16Float;
	AudioCodecFormat musicAudioFormat = AudioCodecFormat::Opus;
	AudioCodecFormat sfxAudioFormat = AudioCodecFormat::Pcm16;
	uint32_t maxTextureDimension = 16384u;
	uint32_t alignmentBytes = 256u;
	uint32_t musicBitrateKbps = 192u;
	uint32_t sfxBitrateKbps = 1411u;
	bool littleEndian = true;
	bool supportsRayTracing = true;
	bool supportsMeshShaders = true;
};

struct TranscodePlanEntry {
	AssetMediaKind mediaKind = AssetMediaKind::RawBinary;
	TargetPlatform platform = TargetPlatform::MacOsAppleSiliconMetal31;
	TextureCompressionFormat textureFormat = TextureCompressionFormat::None;
	ShaderIrFormat shaderFormat = ShaderIrFormat::MetalAir31;
	AudioCodecFormat audioFormat = AudioCodecFormat::None;
	uint32_t targetWidth = 0u;
	uint32_t targetHeight = 0u;
	uint32_t audioBitrateKbps = 0u;
	uint32_t alignmentBytes = 16u;
	bool srgbDecode = false;
	bool generateMipmaps = false;
};

struct Sha256Digest {
	std::array<uint8_t, kSha256DigestBytes> bytes{};

	[[nodiscard]] constexpr bool operator==( const Sha256Digest& ) const noexcept = default;
	[[nodiscard]] constexpr auto operator<=>( const Sha256Digest& ) const noexcept = default;
};
static_assert( sizeof( Sha256Digest ) == kSha256DigestBytes );
static_assert( std::is_trivially_copyable_v<Sha256Digest> && std::is_standard_layout_v<Sha256Digest> );

enum class PatchOpKind : uint8_t {
	CopyFromBase = 1u,
	InsertLiteral = 2u,
};

enum class PatchErrorCode : uint8_t {
	Ok = 0u,
	Disabled = 1u,
	InvalidMagic = 2u,
	UnsupportedVersion = 3u,
	InvalidFlags = 4u,
	TruncatedInput = 5u,
	CorruptOpcode = 6u,
	SourceSizeMismatch = 7u,
	SourceHashMismatch = 8u,
	PatchHashMismatch = 9u,
	TargetSizeMismatch = 10u,
	TargetHashMismatch = 11u,
	OutOfBoundsCopy = 12u,
	PatchExceedsLimit = 13u,
	InvalidWindowSize = 14u,
};

struct OrraPatchHeader {
	uint32_t magic = kOrraPatchMagic;
	uint16_t formatVersion = kOrraPatchFormatVersion;
	uint16_t flags = 0u;
	uint32_t windowBytes = 0u;
	uint32_t opCount = 0u;
	uint64_t sourceSize = 0u;
	uint64_t targetSize = 0u;
	uint64_t payloadBytes = 0u;
	Sha256Digest sourceSha256{};
	Sha256Digest targetSha256{};
};
static_assert( sizeof( OrraPatchHeader ) == 104u );
static_assert( std::is_trivially_copyable_v<OrraPatchHeader> && std::is_standard_layout_v<OrraPatchHeader> );

inline constexpr size_t kOrraPatchWireHeaderBytes = 104u;
inline constexpr size_t kOrraPatchWireTrailerBytes = kSha256DigestBytes;

enum class PluralCategory : uint8_t {
	Zero = 0u,
	One = 1u,
	Two = 2u,
	Few = 3u,
	Many = 4u,
	Other = 5u,
};

enum class PluralRuleSet : uint8_t {
	OneFormCjk = 0u,
	TwoFormEnglish = 1u,
	French = 2u,
	SlavicEast = 3u,
	SlavicWestPolish = 4u,
	ArabicSixForm = 5u,
	SlavicSouth = 6u,
};

enum class TextDirection : uint8_t {
	Ltr = 0u,
	Rtl = 1u,
};

enum class BidiClass : uint8_t {
	L = 0u,
	R = 1u,
	AL = 2u,
	EN = 3u,
	AN = 4u,
	ES = 5u,
	ET = 6u,
	CS = 7u,
	WS = 8u,
	ON = 9u,
	B = 10u,
	LRI = 11u,
	RLI = 12u,
	FSI = 13u,
	PDI = 14u,
	LRE = 15u,
	RLE = 16u,
	LRO = 17u,
	RLO = 18u,
	PDF = 19u,
};

enum class DateStyle : uint8_t {
	Iso8601 = 0u,
	ShortNumeric = 1u,
	MediumAbbrev = 2u,
};

struct CivilDate {
	int32_t year = 1970;
	uint8_t month = 1u;
	uint8_t day = 1u;

	[[nodiscard]] constexpr bool operator==( const CivilDate& ) const noexcept = default;
};

struct BidiRun {
	uint32_t startCodePoint = 0u;
	uint32_t codePointCount = 0u;
	uint32_t startByteOffset = 0u;
	uint32_t byteLength = 0u;
	uint8_t embeddingLevel = 0u;
	TextDirection direction = TextDirection::Ltr;
	uint16_t reserved = 0u;

	[[nodiscard]] constexpr bool operator==( const BidiRun& ) const noexcept = default;
};
static_assert( sizeof( BidiRun ) == 20u );
static_assert( std::is_trivially_copyable_v<BidiRun> && std::is_standard_layout_v<BidiRun> );

enum class ReflectedKind : uint8_t {
	Bool = 0u,
	Int64 = 1u,
	UInt64 = 2u,
	Float32 = 3u,
	Float64 = 4u,
	String = 5u,
	Enum = 6u,
	Struct = 7u,
	Array = 8u,
};

enum class ReflectionErrorCode : uint8_t {
	Ok = 0u,
	Disabled = 1u,
	InvalidMagic = 2u,
	UnsupportedVersion = 3u,
	SchemaMismatch = 4u,
	TruncatedBinary = 5u,
	TrailingBytes = 6u,
	MalformedJson = 7u,
	TypeMismatch = 8u,
	UnknownField = 9u,
	MissingField = 10u,
	DepthExceeded = 11u,
	ArraySizeExceeded = 12u,
	NonFiniteNumber = 13u,
	RangeViolation = 14u,
};

struct PropertyMetadata {
	double minValue = 0.0;
	double maxValue = 0.0;
	std::string_view units{};
	std::string_view tooltip{};
	std::string_view category{};
	bool hasRange = false;
	bool readOnly = false;

	[[nodiscard]] static constexpr PropertyMetadata range( double minVal, double maxVal,
														   std::string_view unitLabel = {},
														   std::string_view tip = {}, std::string_view cat = {},
														   bool isReadOnly = false ) noexcept {
		return PropertyMetadata{ minVal, maxVal, unitLabel, tip, cat, true, isReadOnly };
	}

	[[nodiscard]] static constexpr PropertyMetadata described( std::string_view tip,
															   std::string_view unitLabel = {},
															   std::string_view cat = {},
															   bool isReadOnly = false ) noexcept {
		return PropertyMetadata{ 0.0, 0.0, unitLabel, tip, cat, false, isReadOnly };
	}

	[[nodiscard]] constexpr bool operator==( const PropertyMetadata& ) const noexcept = default;
};

enum class VmStatus : uint8_t {
	Ready = 0u,
	Halted = 1u,
	OutOfGas = 2u,
	OutOfBounds = 3u,
	CapabilityDenied = 4u,
	StackOverflow = 5u,
	StackUnderflow = 6u,
	CallDepthExceeded = 7u,
	DivisionByZero = 8u,
	NonFiniteFloat = 9u,
	InvalidOpcode = 10u,
	InvalidRegister = 11u,
	InvalidJumpTarget = 12u,
	InvalidModule = 13u,
	Disabled = 14u,
	SuspendedYield = 15u,
	SuspendedWait = 16u,
	MissingEntity = 17u,
	MissingComponent = 18u,
	HostFault = 19u,
	InvalidEntityId = 20u,
};

enum class VmCapability : uint32_t {
	None = 0u,
	DeterministicMath = 1u << 0u,
	ReadWorldQuery = 1u << 1u,
	EmitTelemetryLog = 1u << 2u,
	WriteEntityImpulse = 1u << 3u,
	ReadLocalization = 1u << 4u,
	WriteWorldState = 1u << 5u,
	EmitGameplayEvent = 1u << 6u,
	InvokeScriptHost = 1u << 7u,
	AllGameplay = 0xFFu,
};

[[nodiscard]] constexpr uint32_t vmCapBits( VmCapability cap ) noexcept {
	return static_cast<uint32_t>( cap );
}

[[nodiscard]] constexpr uint32_t operator|( VmCapability a, VmCapability b ) noexcept {
	return vmCapBits( a ) | vmCapBits( b );
}

[[nodiscard]] constexpr uint32_t operator|( uint32_t a, VmCapability b ) noexcept {
	return a | vmCapBits( b );
}

enum class VmOpcode : uint8_t {
	Nop = 0u,
	Halt = 1u,
	Jump = 2u,
	JumpIfZero = 3u,
	JumpIfNonZero = 4u,
	Call = 5u,
	Ret = 6u,
	LoadImmI64 = 7u,
	LoadImmF64 = 8u,
	Mov = 9u,
	Push = 10u,
	Pop = 11u,
	AddI64 = 12u,
	SubI64 = 13u,
	MulI64 = 14u,
	DivI64 = 15u,
	ModI64 = 16u,
	NegI64 = 17u,
	AndI64 = 18u,
	OrI64 = 19u,
	XorI64 = 20u,
	ShlI64 = 21u,
	ShrI64 = 22u,
	CmpEqI64 = 23u,
	CmpNeI64 = 24u,
	CmpLtI64 = 25u,
	CmpLeI64 = 26u,
	CmpGtI64 = 27u,
	CmpGeI64 = 28u,
	AddF64 = 29u,
	SubF64 = 30u,
	MulF64 = 31u,
	DivF64 = 32u,
	NegF64 = 33u,
	SqrtF64 = 34u,
	AbsF64 = 35u,
	MinF64 = 36u,
	MaxF64 = 37u,
	FmaF64 = 38u,
	I64ToF64 = 39u,
	F64ToI64 = 40u,
	CmpLtF64 = 41u,
	CmpLeF64 = 42u,
	CmpEqF64 = 43u,
	CmpGtF64 = 44u,
	CmpGeF64 = 45u,
	LoadU8 = 46u,
	StoreU8 = 47u,
	LoadI32 = 48u,
	StoreI32 = 49u,
	LoadI64 = 50u,
	StoreI64 = 51u,
	LoadF64 = 52u,
	StoreF64 = 53u,
	Syscall = 54u,
	SinF64 = 55u,
	CosF64 = 56u,
	FloorF64 = 57u,
	CeilF64 = 58u,
	ModF64 = 59u,
	Yield = 60u,
	WaitSec = 61u,
	ExpF64 = 62u,
	LogF64 = 63u,
	PowF64 = 64u,
	RoundF64 = 65u,
};

inline constexpr VmOpcode kMaxVmOpcode = VmOpcode::RoundF64;

enum class GameplaySyscallId : uint32_t {
	EcsHasComponent = 0x1001u,
	EcsGet = 0x1002u,
	EcsSet = 0x1003u,
	EventEmit = 0x1004u,
	ApplyImpulse = 0x1005u,
	RaycastQuery = 0x1006u,
	PlayAnimTrigger = 0x1007u,
	CallScript = 0x1008u,
	CustomHost = 0x1009u,
	EventPoll = 0x100Au,
};

[[nodiscard]] constexpr uint32_t gameplaySyscallId( GameplaySyscallId id ) noexcept {
	return static_cast<uint32_t>( id );
}

enum class EcsAccessStatus : uint8_t {
	Ok = 0u,
	MissingEntity = 1u,
	MissingComponent = 2u,
	MissingField = 3u,
	HostUnavailable = 4u,
	InvalidEntityId = 5u,
};

struct VmInstruction {
	VmOpcode op = VmOpcode::Nop;
	uint8_t dst = 0u;
	uint8_t srcA = 0u;
	uint8_t srcB = 0u;
	uint32_t aux = 0u;
	int64_t imm = 0;

	[[nodiscard]] constexpr bool operator==( const VmInstruction& ) const noexcept = default;
};
static_assert( sizeof( VmInstruction ) == 16u );
static_assert( std::is_trivially_copyable_v<VmInstruction> && std::is_standard_layout_v<VmInstruction> );

} // namespace engine::core::extensibility

#endif // ORRA_ENGINE_CORE_EXTENSIBILITY_CROSS_PLATFORM_I18N_REFLECTION_AND_SCRIPTING_H_INCLUDED
