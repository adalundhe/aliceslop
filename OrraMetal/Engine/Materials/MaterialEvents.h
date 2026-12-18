#pragma once
#ifndef ORRA_ENGINE_MATERIALS_MATERIAL_EVENTS_H_INCLUDED
#define ORRA_ENGINE_MATERIALS_MATERIAL_EVENTS_H_INCLUDED

// ============================================================================
// OrraMetal Canonical Material Pipeline EventBus Payloads
//
// Zero-heavy-dependency header defining the SINGLE canonical C++ EventBus
// payload types shared across MaterialGraphCompiler, EngineFrameRenderer,
// ApplicationShell, and all downstream systems.
//
// Because EventBus assigns one channel slot per distinct C++ payload type,
// ALL producers and consumers MUST include this header and use
// `engine::materials::MaterialPipelineReadyEvent` (and siblings) directly
// (or `using engine::materials::MaterialPipelineReadyEvent;`) rather than
// redeclaring parallel structs in another namespace!
//
// 100% Engine-generic, lockless, trivially-copyable PODs.
// ============================================================================

#include <cstddef>
#include <cstdint>
#include <type_traits>
#ifdef __OBJC__
#import <Metal/Metal.h>
#include <simd/simd.h>
#endif

namespace engine::materials {

// Flags stamped on MaterialGraphEditedEvent::flags
enum MaterialGraphEditFlags : uint32_t {
	kMatEditFlagNone = 0u,
	kMatEditFlagForceInvalidate = 1u << 0u,
	kMatEditFlagSaveBinaryArchive = 1u << 1u,
	kMatEditFlagRequireTexturesResidentNow = 1u << 2u,
};

// Feature / provenance bitmask stamped on MaterialPipelineReadyEvent::compiledFlags
enum MaterialCompiledFlags : uint32_t {
	kMatCompiledFlagNone = 0u,
	kMatCompiledFlagUsesTextures = 1u << 0u,
	kMatCompiledFlagUsesAnalyticDerivs = 1u << 1u,
	kMatCompiledFlagCacheHit = 1u << 2u,
	kMatCompiledFlagInvalidatedPrev = 1u << 3u,
};

// Pipeline stage identifier stamped on MaterialPipelineFailedEvent::stageCode
enum MaterialPipelineStageCode : uint32_t {
	kMatStageUnknown = 0u,
	kMatStageValidateAndAudit = 1u,
	kMatStageMetalCompile = 2u,
	kMatStageBinaryArchivePso = 3u,
	kMatStageTextureResidency = 4u,
	kMatStageAtomicSwap = 5u,
	kMatStageTextureRebind = 6u,
};

// Canonical EventBus notification emitted whenever a material PSO (batch +
// Primary/Overflow VisBuffer) becomes resident or its texture bindings update.
struct MaterialPipelineReadyEvent {
	static constexpr uint32_t kRingCapacity = 128u;
	uint32_t materialId = 0u;
	uint32_t editRevision = 0u;
	uint64_t generation = 0ull;
	uint64_t pipelineHash64 = 0ull;
	uint32_t compiledFlags = kMatCompiledFlagNone;
	uint8_t archiveHit = 0u;
	uint8_t texturesResident = 0u;
	uint8_t hasVisPrimary = 0u;
	uint8_t hasVisOverflow = 0u;
};
static_assert( sizeof( MaterialPipelineReadyEvent ) == 32u,
			   "MaterialPipelineReadyEvent ABI must be exactly 32 bytes" );
static_assert( std::is_trivially_copyable_v<MaterialPipelineReadyEvent>,
			   "MaterialPipelineReadyEvent must be trivially copyable for EventBus transport" );

// Canonical EventBus notification emitted whenever material validation, OSL
// rejection, White-Furnace audit, Metal compilation, or texture residency fails.
// `preservedLivePso == 1` indicates atomic rollback kept the prior PSO active.
struct MaterialPipelineFailedEvent {
	static constexpr uint32_t kRingCapacity = 128u;
	uint32_t materialId = 0u;
	uint32_t editRevision = 0u;
	uint64_t generation = 0ull;
	uint32_t errorCode = 0u;
	uint32_t stageCode = kMatStageUnknown;
	uint8_t preservedLivePso = 0u;
	uint8_t pad[7]{};
};
static_assert( sizeof( MaterialPipelineFailedEvent ) == 32u,
			   "MaterialPipelineFailedEvent ABI must be exactly 32 bytes" );
static_assert( std::is_trivially_copyable_v<MaterialPipelineFailedEvent>,
			   "MaterialPipelineFailedEvent must be trivially copyable for EventBus transport" );

// Canonical EventBus trigger requesting compilation/swap of an edited material graph.
struct MaterialGraphEditedEvent {
	static constexpr uint32_t kRingCapacity = 128u;
	uint32_t materialId = 0u;
	uint32_t flags = kMatEditFlagNone;
	uint32_t editRevision = 0u;
	uint32_t pad0 = 0u;
	uint64_t generation = 0ull;
	uint64_t graphPayloadToken = 0ull;
};
static_assert( sizeof( MaterialGraphEditedEvent ) == 32u,
			   "MaterialGraphEditedEvent ABI must be exactly 32 bytes" );
static_assert( std::is_trivially_copyable_v<MaterialGraphEditedEvent>,
			   "MaterialGraphEditedEvent must be trivially copyable for EventBus transport" );

// Canonical EventBus trigger requesting per-slot texture residency binding or unbinding.
struct MaterialTextureReboundEvent {
	static constexpr uint32_t kRingCapacity = 256u;
	uint32_t materialId = 0u;
	uint32_t textureSlot = 0u;
	uint64_t generation = 0ull;
	uint64_t rebindPayloadToken = 0ull;
	uint64_t gpuResourceId = 0ull;
	uint32_t bindingRevision = 0u;
	uint32_t arraySlice = 0xFFFFFFFFu;
	uint32_t residentMip = 0u;
	uint32_t totalMips = 0u;
	uint32_t flags = 0u;
	uint32_t pad0 = 0u;
};
static_assert( sizeof( MaterialTextureReboundEvent ) == 56u,
			   "MaterialTextureReboundEvent ABI must be exactly 56 bytes" );
static_assert( std::is_trivially_copyable_v<MaterialTextureReboundEvent>,
			   "MaterialTextureReboundEvent must be trivially copyable for EventBus transport" );

#ifdef __OBJC__
// ============================================================================
// Opt-In Compiled Material Pipeline Provider Interface
// Allows EngineFrameRenderer (Standard Geometry) and Frontier.VisBuffer to
// dispatch real compiled MaterialGraphCompiler Metal 3.1 PSOs with bound
// textures & parameters without imposing any dependency on ordinary clients.
// ============================================================================
struct CompiledMaterialFrameShadeDesc {
	id<MTLCommandBuffer> commandBuffer = nil;
	id<MTLBuffer> gpuMaterialsBuf = nil;
	uint64_t gpuMaterialsOffset = 0ull;
	uint32_t gpuMaterialCount = 0u;
	const uint32_t* activeMaterialIds = nullptr;
	const uint32_t* activeMaterialFlags = nullptr;
	uint32_t activeMaterialCount = 0u;
	id<MTLTexture> depthTex = nil;
	id<MTLTexture> matAuxTex = nil; // RGBA32Uint: (uvXBits, uvYBits, materialSlotId, castsShadow)
	id<MTLTexture> gbufATex = nil;  // RGBA8Unorm: (albedo.rgb, metallic)
	id<MTLTexture> gbufBTex = nil;  // RGBA16Float: (worldNormal.xyz, ±roughness)
	simd_float4x4 invViewProj = matrix_identity_float4x4;
	simd_float4 cameraPosCmAndTime{ 0.0f, 0.0f, 0.0f, 0.0f };
	simd_float4 sunDirAndIntensity{ 0.4f, 0.3f, 0.8660254f, 3.2f };
	uint32_t width = 0u;
	uint32_t height = 0u;
	uint32_t frameSlotIndex = 0u;
	id<MTLFence> waitFence = nil;
	id<MTLFence> signalFence = nil;
	bool* outSignaledFence = nullptr;
};

struct CompiledMaterialVisShadeDesc {
	id<MTLCommandBuffer> commandBuffer = nil;
	const void* visUniformsBytes = nullptr; // 384-byte VisBufferUniforms
	size_t visUniformsSize = 0u;
	id<MTLBuffer> visBuffer = nil;
	id<MTLBuffer> meshletsBuf = nil;
	id<MTLBuffer> verticesBuf = nil;
	id<MTLBuffer> localIndicesBuf = nil;
	id<MTLBuffer> instancesBuf = nil;
	id<MTLBuffer> meshletInstIdsBuf = nil;
	id<MTLBuffer> tileBinsBuf = nil;         // VisBuffer MaterialTileBinGpu[]
	id<MTLBuffer> tileBinCountBuf = nil;     // VisBuffer uint32_t bin count
	id<MTLBuffer> overflowCountersBuf = nil; // VisBuffer VisBufferOverflowCounters
	id<MTLBuffer> gpuMaterialsBuf = nil;
	uint64_t gpuMaterialsOffset = 0ull;
	uint32_t gpuMaterialCount = 0u;
	const uint32_t* activeMaterialIds = nullptr;
	const uint32_t* activeMaterialFlags = nullptr;
	uint32_t activeMaterialCount = 0u;
	id<MTLTexture> gbufATex = nil;
	id<MTLTexture> gbufBTex = nil;
	simd_float4 sunDirAndIntensity{ 0.4f, 0.3f, 0.8660254f, 3.2f };
	float timeSec = 0.0f;
	uint32_t viewportWidth = 0u;
	uint32_t viewportHeight = 0u;
	uint32_t maxTileBins = 0u;
	uint32_t tileSizePx = 8u;
	uint32_t frameSlotIndex = 0u;
	bool hasInstanceTable = false;
	id<MTLFence> waitFence = nil;
	id<MTLFence> signalFence = nil;
	bool* outSignaledFence = nullptr;
};

class ICompiledMaterialProvider {
public:
	virtual ~ICompiledMaterialProvider() = default;
	[[nodiscard]] virtual bool
	encodeStandardGBufferMaterials( const CompiledMaterialFrameShadeDesc& desc ) const noexcept = 0;
	[[nodiscard]] virtual bool
	encodeVisGBufferMaterials( const CompiledMaterialVisShadeDesc& desc ) const noexcept = 0;
};
#endif // __OBJC__

} // namespace engine::materials

#endif // ORRA_ENGINE_MATERIALS_MATERIAL_EVENTS_H_INCLUDED
