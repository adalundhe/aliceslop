#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::graph {

struct RenderGraphConfig {
	uint32_t initialPassCapacity = 64u;
	uint32_t initialResourceCapacity = 64u;
	bool enableDeadPassCulling = true;
	bool enableHeapAliasing = true;
	bool enableMemorylessPromotion = true;
	uint32_t minHeapAlignmentBytes = 65536u;

	[[nodiscard]] static engine::core::ConfigResult<RenderGraphConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		RenderGraphConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.initialPassCapacity = r.requireUint( "initial_pass_capacity", 1u, 4096u );
		cfg.initialResourceCapacity = r.requireUint( "initial_resource_capacity", 1u, 4096u );
		cfg.enableDeadPassCulling = r.requireBool( "enable_dead_pass_culling" );
		cfg.enableHeapAliasing = r.requireBool( "enable_heap_aliasing" );
		cfg.enableMemorylessPromotion = r.requireBool( "enable_memoryless_promotion" );
		cfg.minHeapAlignmentBytes = r.requireUint( "min_heap_alignment_bytes", 256u, 16777216u );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<RenderGraphConfig>( std::move( status ).error() );
		return engine::core::configOk<RenderGraphConfig>( cfg );
	}
};

// ============================================================================
// Declarative Apple TBDR FrameGraph with Automatic Dead-Pass Culling,
// Lifetime Interval Analysis, Placement MTLHeap Aliasing & Minimal Fences
//
// Features:
//  - Fluent C++20 builder API with zero steady-state heap allocations:
//      auto hdr = graph.createTexture( "HDR", desc );
//      graph.addPass( "ClusteredPBR",
//          [&]( PassBuilder& b ) { b.write( hdr ); },
//          [&]( id<MTLCommandBuffer> cb, const PassResources& r ) { ... } );
//  - Reverse reachability dead-pass culling from exported / backbuffer targets
//  - Cycle detection & read-before-write hazard rejection via engine::fx::Result
//  - Greedy interval placement aliasing into a single MTLHeapTypePlacement heap
//  - Automatic Apple TBDR MTLStorageModeMemoryless promotion for single-pass
//    render targets + optimal MTLLoadActionDontCare / MTLStoreActionDontCare
//  - Minimal MTLFence synchronization across producer/consumer & aliased ranges
// ============================================================================

enum class RenderGraphError : uint8_t {
	InvalidHandle,
	CyclicDependency,
	ReadBeforeWrite,
	DeviceUnavailable,
	HeapAllocationFailed,
	TexturePlacementFailed,
	FenceAllocationFailed,
	NotCompiled,
	InvalidDescriptor,
};

inline constexpr std::string_view renderGraphErrorName( RenderGraphError err ) noexcept {
	switch ( err ) {
		case RenderGraphError::InvalidHandle:
			return "InvalidHandle";
		case RenderGraphError::CyclicDependency:
			return "CyclicDependency";
		case RenderGraphError::ReadBeforeWrite:
			return "ReadBeforeWrite";
		case RenderGraphError::DeviceUnavailable:
			return "DeviceUnavailable";
		case RenderGraphError::HeapAllocationFailed:
			return "HeapAllocationFailed";
		case RenderGraphError::TexturePlacementFailed:
			return "TexturePlacementFailed";
		case RenderGraphError::FenceAllocationFailed:
			return "FenceAllocationFailed";
		case RenderGraphError::NotCompiled:
			return "NotCompiled";
		case RenderGraphError::InvalidDescriptor:
			return "InvalidDescriptor";
	}
	return "Unknown";
}

struct TextureHandle {
	uint32_t id = UINT32_MAX;
	constexpr bool valid() const noexcept { return id != UINT32_MAX; }
	constexpr bool operator==( const TextureHandle& ) const noexcept = default;
};

struct PassHandle {
	uint32_t id = UINT32_MAX;
	constexpr bool valid() const noexcept { return id != UINT32_MAX; }
	constexpr bool operator==( const PassHandle& ) const noexcept = default;
};

enum class TextureFormat : uint16_t {
	RGBA16Float = 0,
	RG11B10Float,
	RGBA8Unorm,
	BGRA8Unorm,
	R32Float,
	RG16Float,
	R16Float,
	Depth32Float,
};

enum TextureUsageBits : uint32_t {
	kTexUsageNone = 0u,
	kTexUsageShaderRead = 1u << 0u,
	kTexUsageShaderWrite = 1u << 1u,
	kTexUsageRenderTarget = 1u << 2u,
};

struct TextureDesc {
	uint32_t width = 1u;
	uint32_t height = 1u;
	uint32_t depth = 1u;
	uint32_t mipLevels = 1u;
	uint32_t sampleCount = 1u;
	TextureFormat format = TextureFormat::RGBA16Float;
	uint32_t usage = kTexUsageShaderRead | kTexUsageShaderWrite | kTexUsageRenderTarget;
	bool allowMemoryless = true;
	bool is3D = false;

	constexpr bool operator==( const TextureDesc& ) const noexcept = default;

	static constexpr TextureDesc tex2D( uint32_t w, uint32_t h, TextureFormat fmt = TextureFormat::RGBA16Float,
										uint32_t usageFlags = kTexUsageShaderRead | kTexUsageShaderWrite |
															  kTexUsageRenderTarget,
										uint32_t mips = 1u, uint32_t samples = 1u ) noexcept {
		TextureDesc d{};
		d.width = w;
		d.height = h;
		d.depth = 1u;
		d.mipLevels = mips;
		d.sampleCount = samples;
		d.format = fmt;
		d.usage = usageFlags;
		d.allowMemoryless = ( ( usageFlags & ( kTexUsageShaderRead | kTexUsageShaderWrite ) ) == 0u );
		d.is3D = false;
		return d;
	}

	static constexpr TextureDesc renderTargetMemoryless( uint32_t w, uint32_t h,
														 TextureFormat fmt = TextureFormat::RGBA16Float,
														 uint32_t samples = 1u ) noexcept {
		TextureDesc d{};
		d.width = w;
		d.height = h;
		d.depth = 1u;
		d.mipLevels = 1u;
		d.sampleCount = samples;
		d.format = fmt;
		d.usage = kTexUsageRenderTarget;
		d.allowMemoryless = true;
		d.is3D = false;
		return d;
	}
};

inline constexpr size_t textureFormatBytesPerPixel( TextureFormat fmt ) noexcept {
	switch ( fmt ) {
		case TextureFormat::RGBA16Float:
			return 8u;
		case TextureFormat::RG11B10Float:
		case TextureFormat::RGBA8Unorm:
		case TextureFormat::BGRA8Unorm:
		case TextureFormat::R32Float:
		case TextureFormat::RG16Float:
		case TextureFormat::Depth32Float:
			return 4u;
		case TextureFormat::R16Float:
			return 2u;
	}
	return 4u;
}

inline constexpr size_t alignUpSize( size_t value, size_t alignment ) noexcept {
	const size_t a = ( alignment == 0u ) ? 1u : alignment;
	return ( ( value + a - 1u ) / a ) * a;
}

// Inline SBO list: zero heap allocation up to kInlineCap, dynamically spills to vector beyond kInlineCap.
template <class T, size_t kInlineCap> struct SmallList {
	std::array<T, kInlineCap> data{};
	std::vector<T> overflow{};
	uint32_t count = 0u;
	bool spilled = false;

	void clear() noexcept {
		count = 0u;
		if ( spilled ) {
			overflow.clear();
		}
	}
	uint32_t size() const noexcept { return count; }
	bool empty() const noexcept { return count == 0u; }
	T* rawData() noexcept { return spilled ? overflow.data() : data.data(); }
	const T* rawData() const noexcept { return spilled ? overflow.data() : data.data(); }
	T* begin() noexcept { return rawData(); }
	T* end() noexcept { return rawData() + count; }
	const T* begin() const noexcept { return rawData(); }
	const T* end() const noexcept { return rawData() + count; }
	const T& operator[]( size_t i ) const noexcept { return rawData()[i]; }
	T& operator[]( size_t i ) noexcept { return rawData()[i]; }

	bool pushUnique( T val ) {
		const T* ptr = rawData();
		for ( uint32_t i = 0u; i < count; ++i ) {
			if ( ptr[i] == val ) {
				return true;
			}
		}
		if ( !spilled ) {
			if ( count < kInlineCap ) {
				data[count++] = val;
				return true;
			}
			overflow.reserve( kInlineCap * 2u );
			overflow.assign( data.begin(), data.begin() + count );
			spilled = true;
		}
		overflow.push_back( val );
		++count;
		return true;
	}
};

struct TransientAllocationInfo {
	uint32_t textureId = 0u;
	uint32_t firstPass = UINT32_MAX;
	uint32_t lastPass = 0u;
	size_t heapOffset = 0u;
	size_t byteSize = 0u;
	size_t alignment = 256u;
	bool isMemoryless = false;
	bool isImported = false;
	bool isLive = false;
	bool isExported = false;
};

struct PassSyncInfo {
	uint32_t passId = 0u;
	uint32_t sortedIndex = 0u;
	uint32_t signalFenceIndex = UINT32_MAX;
	SmallList<uint32_t, 24> waitFenceIndices{};
	uint32_t waitFenceCount = 0u;
};

struct CompileReport {
	uint32_t totalPassCount = 0u;
	uint32_t executedPassCount = 0u;
	uint32_t culledPassCount = 0u;
	uint32_t liveTransientCount = 0u;
	uint32_t memorylessCount = 0u;
	uint32_t fenceCount = 0u;
	size_t unaliasedBytes = 0u;
	size_t aliasedHeapBytes = 0u;
	double peakVramSavedPercent = 0.0;
};

struct ExecuteReport {
	uint32_t executedPassCount = 0u;
	uint32_t culledPassCount = 0u;
	uint32_t fencesSignaled = 0u;
};

// Fixed-capacity inline SBO callable (zero heap allocation for pass execute lambdas).
template <class Signature, size_t kCapacity = 128> class SmallCallable;

template <class R, class... Args, size_t kCapacity> class SmallCallable<R( Args... ), kCapacity> {
	static_assert( kCapacity >= sizeof( void* ) * 2u );
	alignas( std::max_align_t ) std::array<std::byte, kCapacity> storage_{};

	struct Ops {
		R ( *invoke )( const void*, Args... );
		void ( *move )( void*, void* ) noexcept;
		void ( *destroy )( void* ) noexcept;
	};
	const Ops* ops_ = nullptr;

	template <class F> static const Ops* makeOps() noexcept {
		static constexpr Ops kOps{
			[]( const void* p, Args... args ) -> R {
				return ( *static_cast<const F*>( p ) )( std::forward<Args>( args )... );
			},
			[]( void* dst, void* src ) noexcept { ::new ( dst ) F( std::move( *static_cast<F*>( src ) ) ); },
			[]( void* p ) noexcept { static_cast<F*>( p )->~F(); },
		};
		return &kOps;
	}

public:
	SmallCallable() noexcept = default;

	template <class F>
		requires( !std::is_same_v<std::remove_cvref_t<F>, SmallCallable> )
	SmallCallable( F&& fn ) {
		using Fn = std::decay_t<F>;
		static_assert( sizeof( Fn ) <= kCapacity,
					   "RenderGraph pass callback captures exceed SmallCallable inline capacity" );
		static_assert( alignof( Fn ) <= alignof( std::max_align_t ) );
		::new ( storage_.data() ) Fn( std::forward<F>( fn ) );
		ops_ = makeOps<Fn>();
	}

	SmallCallable( const SmallCallable& ) = delete;
	SmallCallable& operator=( const SmallCallable& ) = delete;

	SmallCallable( SmallCallable&& other ) noexcept {
		if ( other.ops_ != nullptr ) {
			other.ops_->move( storage_.data(), other.storage_.data() );
			ops_ = other.ops_;
			other.ops_->destroy( other.storage_.data() );
			other.ops_ = nullptr;
		}
	}

	SmallCallable& operator=( SmallCallable&& other ) noexcept {
		if ( this != &other ) {
			reset();
			if ( other.ops_ != nullptr ) {
				other.ops_->move( storage_.data(), other.storage_.data() );
				ops_ = other.ops_;
				other.ops_->destroy( other.storage_.data() );
				other.ops_ = nullptr;
			}
		}
		return *this;
	}

	~SmallCallable() { reset(); }

	void reset() noexcept {
		if ( ops_ != nullptr ) {
			ops_->destroy( storage_.data() );
			ops_ = nullptr;
		}
	}

	explicit operator bool() const noexcept { return ops_ != nullptr; }

	R operator()( Args... args ) const {
		return ops_->invoke( storage_.data(), std::forward<Args>( args )... );
	}
};

#ifdef __OBJC__

inline MTLPixelFormat toMetalPixelFormat( TextureFormat fmt ) noexcept {
	switch ( fmt ) {
		case TextureFormat::RGBA16Float:
			return MTLPixelFormatRGBA16Float;
		case TextureFormat::RG11B10Float:
			return MTLPixelFormatRG11B10Float;
		case TextureFormat::RGBA8Unorm:
			return MTLPixelFormatRGBA8Unorm;
		case TextureFormat::BGRA8Unorm:
			return MTLPixelFormatBGRA8Unorm;
		case TextureFormat::R32Float:
			return MTLPixelFormatR32Float;
		case TextureFormat::RG16Float:
			return MTLPixelFormatRG16Float;
		case TextureFormat::R16Float:
			return MTLPixelFormatR16Float;
		case TextureFormat::Depth32Float:
			return MTLPixelFormatDepth32Float;
	}
	return MTLPixelFormatRGBA16Float;
}

inline MTLTextureUsage toMetalTextureUsage( uint32_t usageFlags ) noexcept {
	MTLTextureUsage u = MTLTextureUsageUnknown;
	if ( ( usageFlags & kTexUsageShaderRead ) != 0u ) {
		u |= MTLTextureUsageShaderRead;
	}
	if ( ( usageFlags & kTexUsageShaderWrite ) != 0u ) {
		u |= MTLTextureUsageShaderWrite;
	}
	if ( ( usageFlags & kTexUsageRenderTarget ) != 0u ) {
		u |= MTLTextureUsageRenderTarget;
	}
	return u;
}

inline void fillMetalTextureDescriptor( MTLTextureDescriptor* desc, const TextureDesc& d,
										MTLStorageMode storage, MTLHazardTrackingMode hazardMode ) noexcept {
	desc.textureType =
		d.is3D ? MTLTextureType3D : ( d.sampleCount > 1u ? MTLTextureType2DMultisample : MTLTextureType2D );
	desc.pixelFormat = toMetalPixelFormat( d.format );
	desc.width = std::max( d.width, 1u );
	desc.height = std::max( d.height, 1u );
	desc.depth = d.is3D ? std::max( d.depth, 1u ) : 1u;
	desc.mipmapLevelCount = std::max( d.mipLevels, 1u );
	desc.sampleCount = d.is3D ? 1u : std::max( d.sampleCount, 1u );
	desc.storageMode = storage;
	desc.hazardTrackingMode = hazardMode;
	uint32_t usageFlags = d.usage;
	if ( d.format == TextureFormat::Depth32Float ) {
		usageFlags &= ~kTexUsageShaderWrite;
	}
	desc.usage = toMetalTextureUsage( usageFlags );
}

inline MTLTextureDescriptor* toMetalTextureDescriptor( const TextureDesc& d, MTLStorageMode storage,
													   MTLHazardTrackingMode hazardMode ) {
	MTLTextureDescriptor* desc = [MTLTextureDescriptor new];
	fillMetalTextureDescriptor( desc, d, storage, hazardMode );
	return desc;
}

inline TextureDesc fromMetalTextureDescriptor( MTLTextureDescriptor* mtlDesc ) noexcept {
	TextureDesc d{};
	if ( mtlDesc == nil ) {
		return d;
	}
	d.width = static_cast<uint32_t>( mtlDesc.width );
	d.height = static_cast<uint32_t>( mtlDesc.height );
	d.depth = static_cast<uint32_t>( mtlDesc.depth );
	d.mipLevels = static_cast<uint32_t>( mtlDesc.mipmapLevelCount );
	d.sampleCount = static_cast<uint32_t>( mtlDesc.sampleCount );
	d.is3D = ( mtlDesc.textureType == MTLTextureType3D );
	d.usage = kTexUsageNone;
	if ( ( mtlDesc.usage & MTLTextureUsageShaderRead ) != 0u ) {
		d.usage |= kTexUsageShaderRead;
	}
	if ( ( mtlDesc.usage & MTLTextureUsageShaderWrite ) != 0u ) {
		d.usage |= kTexUsageShaderWrite;
	}
	if ( ( mtlDesc.usage & MTLTextureUsageRenderTarget ) != 0u ) {
		d.usage |= kTexUsageRenderTarget;
	}
	d.allowMemoryless = ( mtlDesc.storageMode == MTLStorageModeMemoryless ) ||
						( ( d.usage & ( kTexUsageShaderRead | kTexUsageShaderWrite ) ) == 0u );

	switch ( mtlDesc.pixelFormat ) {
		case MTLPixelFormatRGBA16Float:
			d.format = TextureFormat::RGBA16Float;
			break;
		case MTLPixelFormatRG11B10Float:
			d.format = TextureFormat::RG11B10Float;
			break;
		case MTLPixelFormatRGBA8Unorm:
			d.format = TextureFormat::RGBA8Unorm;
			break;
		case MTLPixelFormatBGRA8Unorm:
			d.format = TextureFormat::BGRA8Unorm;
			break;
		case MTLPixelFormatR32Float:
			d.format = TextureFormat::R32Float;
			break;
		case MTLPixelFormatRG16Float:
			d.format = TextureFormat::RG16Float;
			break;
		case MTLPixelFormatR16Float:
			d.format = TextureFormat::R16Float;
			break;
		case MTLPixelFormatDepth32Float:
			d.format = TextureFormat::Depth32Float;
			break;
		default:
			d.format = TextureFormat::RGBA16Float;
			break;
	}
	return d;
}

#endif // __OBJC__

// Forward declaration
class RenderGraph;

// Fluent per-pass resource access & dependency builder.
class PassBuilder {
public:
	PassBuilder( SmallList<uint32_t, 16>& reads, SmallList<uint32_t, 8>& writes,
				 SmallList<uint32_t, 8>& readWrites, SmallList<uint32_t, 8>& explicitDeps, bool& sideEffects,
				 bool& invalidHandle ) noexcept
		: reads_( reads ), writes_( writes ), readWrites_( readWrites ), explicitDeps_( explicitDeps ),
		  sideEffects_( sideEffects ), invalidHandle_( invalidHandle ) {}

	PassBuilder& read( TextureHandle h ) {
		if ( !h.valid() ) {
			invalidHandle_ = true;
			return *this;
		}
		reads_.pushUnique( h.id );
		return *this;
	}

	PassBuilder& write( TextureHandle h ) {
		if ( !h.valid() ) {
			invalidHandle_ = true;
			return *this;
		}
		writes_.pushUnique( h.id );
		return *this;
	}

	PassBuilder& readWrite( TextureHandle h ) {
		if ( !h.valid() ) {
			invalidHandle_ = true;
			return *this;
		}
		readWrites_.pushUnique( h.id );
		return *this;
	}

	PassBuilder& dependsOn( PassHandle dep ) {
		if ( !dep.valid() ) {
			invalidHandle_ = true;
			return *this;
		}
		explicitDeps_.pushUnique( dep.id );
		return *this;
	}

	PassBuilder& hasSideEffects( bool flag = true ) noexcept {
		sideEffects_ = flag;
		return *this;
	}

private:
	SmallList<uint32_t, 16>& reads_;
	SmallList<uint32_t, 8>& writes_;
	SmallList<uint32_t, 8>& readWrites_;
	SmallList<uint32_t, 8>& explicitDeps_;
	bool& sideEffects_;
	bool& invalidHandle_;
};

#ifdef __OBJC__

// Per-pass runtime view into resolved MTLTextures, optimal TBDR load/store
// actions, and minimal MTLFence synchronization.
class PassResources {
public:
	static constexpr uint32_t kMaxEventTrackedFences = 512u;

	PassResources( const std::vector<id<MTLTexture>>& textures,
				   const std::vector<TransientAllocationInfo>& allocs, const std::vector<id<MTLFence>>& fences,
				   const PassSyncInfo& sync, uint32_t currentSortedIndex,
				   std::array<uint64_t, 8>* eventSatisfiedFences = nullptr, id<MTLEvent> barrierEvent = nil,
				   uint64_t* barrierEventValue = nullptr ) noexcept
		: textures_( textures ), allocs_( allocs ), fences_( fences ), sync_( sync ),
		  sortedIndex_( currentSortedIndex ), eventSatisfiedFences_( eventSatisfiedFences ),
		  barrierEvent_( barrierEvent ), barrierEventValue_( barrierEventValue ) {}

	id<MTLTexture> texture( TextureHandle h ) const noexcept {
		if ( !h.valid() || h.id >= textures_.size() ) {
			return nil;
		}
		return textures_[h.id];
	}

	bool isMemoryless( TextureHandle h ) const noexcept {
		if ( !h.valid() || h.id >= allocs_.size() ) {
			return false;
		}
		return allocs_[h.id].isMemoryless;
	}

	MTLLoadAction recommendedLoadAction( TextureHandle h, bool wantsClear = false ) const noexcept {
		if ( !h.valid() || h.id >= allocs_.size() ) {
			return wantsClear ? MTLLoadActionClear : MTLLoadActionDontCare;
		}
		const auto& a = allocs_[h.id];
		if ( a.isMemoryless || ( !a.isImported && sortedIndex_ == a.firstPass ) ) {
			return wantsClear ? MTLLoadActionClear : MTLLoadActionDontCare;
		}
		return MTLLoadActionLoad;
	}

	MTLStoreAction recommendedStoreAction( TextureHandle h, bool isExported = false ) const noexcept {
		if ( !h.valid() || h.id >= allocs_.size() ) {
			return MTLStoreActionDontCare;
		}
		const auto& a = allocs_[h.id];
		if ( a.isMemoryless ) {
			return MTLStoreActionDontCare;
		}
		const bool exported = isExported || a.isExported;
		if ( !a.isImported && !exported && sortedIndex_ == a.lastPass ) {
			return MTLStoreActionDontCare;
		}
		return MTLStoreActionStore;
	}

	void configureColorAttachment( MTLRenderPassColorAttachmentDescriptor* att, TextureHandle h,
								   bool wantsClear = false,
								   MTLClearColor clearColor = MTLClearColorMake( 0.0, 0.0, 0.0, 1.0 ),
								   bool isExported = false ) const noexcept {
		if ( att == nil ) {
			return;
		}
		att.texture = texture( h );
		att.loadAction = recommendedLoadAction( h, wantsClear );
		if ( wantsClear ) {
			att.clearColor = clearColor;
		}
		att.storeAction = recommendedStoreAction( h, isExported );
	}

	[[nodiscard]] bool isFenceEventSatisfied( uint32_t fenceIdx ) const noexcept {
		if ( eventSatisfiedFences_ == nullptr || fenceIdx >= kMaxEventTrackedFences ) {
			return false;
		}
		return ( ( *eventSatisfiedFences_ )[fenceIdx >> 6u] & ( 1ull << ( fenceIdx & 63u ) ) ) != 0ull;
	}

	void markFenceEventSatisfied( uint32_t fenceIdx ) const noexcept {
		if ( eventSatisfiedFences_ != nullptr && fenceIdx < kMaxEventTrackedFences ) {
			( *eventSatisfiedFences_ )[fenceIdx >> 6u] |= ( 1ull << ( fenceIdx & 63u ) );
		}
	}

	// GPU-only command-buffer memory+execution barrier (MTLEvent signal+wait, 0 CPU stalls, 0 VRAM).
	// Orders ALL previously encoded commands (compute, render, blit, MetalFX) before subsequent
	// commands and flushes untracked placement MTLHeap writes to device memory.
	void encodeEventBarrier( id<MTLCommandBuffer> cmd ) const noexcept {
		if ( cmd == nil || barrierEvent_ == nil || barrierEventValue_ == nullptr ) {
			return;
		}
		const uint64_t v = ++( *barrierEventValue_ );
		[cmd encodeSignalEvent:barrierEvent_ value:v];
		[cmd encodeWaitForEvent:barrierEvent_ value:v];
	}

	void encodeEventBarrierWait( id<MTLCommandBuffer> cmd ) const noexcept {
		if ( cmd == nil || barrierEvent_ == nil || barrierEventValue_ == nullptr ) {
			return;
		}
		encodeEventBarrier( cmd );
		for ( uint32_t i = 0u; i < sync_.waitFenceCount; ++i ) {
			markFenceEventSatisfied( sync_.waitFenceIndices[i] );
		}
	}

	void encodeEventBarrierAndMarkSignaled( id<MTLCommandBuffer> cmd ) const noexcept {
		if ( cmd == nil || barrierEvent_ == nil || barrierEventValue_ == nullptr ) {
			return;
		}
		encodeEventBarrier( cmd );
		for ( uint32_t i = 0u; i < sync_.waitFenceCount; ++i ) {
			markFenceEventSatisfied( sync_.waitFenceIndices[i] );
		}
		if ( sync_.signalFenceIndex != UINT32_MAX ) {
			if ( sync_.signalFenceIndex < kMaxEventTrackedFences ) {
				markFenceEventSatisfied( sync_.signalFenceIndex );
			} else if ( sync_.signalFenceIndex < fences_.size() && fences_[sync_.signalFenceIndex] != nil ) {
				id<MTLComputeCommandEncoder> fb = [cmd computeCommandEncoder];
				if ( fb != nil ) {
					[fb updateFence:fences_[sync_.signalFenceIndex]];
					[fb endEncoding];
				}
			}
			signaled_ = true;
		}
	}

	void beginSync( id<MTLComputeCommandEncoder> enc ) const noexcept {
		if ( enc == nil ) {
			return;
		}
		for ( uint32_t i = 0u; i < sync_.waitFenceCount; ++i ) {
			const uint32_t fi = sync_.waitFenceIndices[i];
			if ( fi < fences_.size() && fences_[fi] != nil && !isFenceEventSatisfied( fi ) ) {
				[enc waitForFence:fences_[fi]];
			}
		}
	}

	void endSync( id<MTLComputeCommandEncoder> enc ) const noexcept {
		if ( enc == nil ) {
			return;
		}
		if ( sync_.signalFenceIndex != UINT32_MAX && sync_.signalFenceIndex < fences_.size() &&
			 fences_[sync_.signalFenceIndex] != nil ) {
			[enc updateFence:fences_[sync_.signalFenceIndex]];
			signaled_ = true;
		}
	}

	void beginSync( id<MTLRenderCommandEncoder> enc,
					MTLRenderStages waitStages = MTLRenderStageVertex |
												 MTLRenderStageFragment ) const noexcept {
		if ( enc == nil ) {
			return;
		}
		for ( uint32_t i = 0u; i < sync_.waitFenceCount; ++i ) {
			const uint32_t fi = sync_.waitFenceIndices[i];
			if ( fi < fences_.size() && fences_[fi] != nil && !isFenceEventSatisfied( fi ) ) {
				[enc waitForFence:fences_[fi] beforeStages:waitStages];
			}
		}
	}

	void endSync( id<MTLRenderCommandEncoder> enc,
				  MTLRenderStages afterStages = MTLRenderStageFragment ) const noexcept {
		if ( enc == nil ) {
			return;
		}
		if ( sync_.signalFenceIndex != UINT32_MAX && sync_.signalFenceIndex < fences_.size() &&
			 fences_[sync_.signalFenceIndex] != nil ) {
			[enc updateFence:fences_[sync_.signalFenceIndex] afterStages:afterStages];
			signaled_ = true;
		}
	}

	void beginSync( id<MTLBlitCommandEncoder> enc ) const noexcept {
		if ( enc == nil ) {
			return;
		}
		for ( uint32_t i = 0u; i < sync_.waitFenceCount; ++i ) {
			const uint32_t fi = sync_.waitFenceIndices[i];
			if ( fi < fences_.size() && fences_[fi] != nil && !isFenceEventSatisfied( fi ) ) {
				[enc waitForFence:fences_[fi]];
			}
		}
	}

	void endSync( id<MTLBlitCommandEncoder> enc ) const noexcept {
		if ( enc == nil ) {
			return;
		}
		if ( sync_.signalFenceIndex != UINT32_MAX && sync_.signalFenceIndex < fences_.size() &&
			 fences_[sync_.signalFenceIndex] != nil ) {
			[enc updateFence:fences_[sync_.signalFenceIndex]];
			signaled_ = true;
		}
	}

	uint32_t waitFenceCount() const noexcept { return sync_.waitFenceCount; }
	uint32_t waitFenceIndex( uint32_t i ) const noexcept {
		return ( i < sync_.waitFenceCount ) ? sync_.waitFenceIndices[i] : UINT32_MAX;
	}
	bool hasSignalFence() const noexcept { return sync_.signalFenceIndex != UINT32_MAX; }
	uint32_t signalFenceIndex() const noexcept { return sync_.signalFenceIndex; }
	[[nodiscard]] id<MTLFence> signalFence() const noexcept {
		return ( sync_.signalFenceIndex != UINT32_MAX && sync_.signalFenceIndex < fences_.size() )
				   ? fences_[sync_.signalFenceIndex]
				   : nil;
	}
	void markSignaled() const noexcept { signaled_ = true; }
	void waitSingleFence( id<MTLComputeCommandEncoder> enc, uint32_t fenceIdx ) const noexcept {
		if ( enc != nil && fenceIdx < fences_.size() && fences_[fenceIdx] != nil &&
			 !isFenceEventSatisfied( fenceIdx ) ) {
			[enc waitForFence:fences_[fenceIdx]];
		}
	}
	[[nodiscard]] bool wasSignaled() const noexcept { return signaled_; }

private:
	const std::vector<id<MTLTexture>>& textures_;
	const std::vector<TransientAllocationInfo>& allocs_;
	const std::vector<id<MTLFence>>& fences_;
	const PassSyncInfo& sync_;
	uint32_t sortedIndex_ = 0u;
	std::array<uint64_t, 8>* eventSatisfiedFences_ = nullptr;
	id<MTLEvent> barrierEvent_ = nil;
	uint64_t* barrierEventValue_ = nullptr;
	mutable bool signaled_ = false;
};

#endif // __OBJC__

// ============================================================================
// RenderGraph: Declarative Apple TBDR FrameGraph Orchestrator
// ============================================================================
class RenderGraph {
public:
	static constexpr uint32_t kMaxFrameSlots = 3u;
#ifdef __OBJC__
	using ExecuteFn = SmallCallable<void( id<MTLCommandBuffer>, const PassResources& ), 256>;
#else
	using ExecuteFn = SmallCallable<void(), 256>;
#endif

	struct ResourceNode {
		std::array<char, 64> name{};
		TextureDesc desc{};
		bool isImported = false;
		bool isExported = false;
		bool isLive = false;
		bool isMemoryless = false;
		uint32_t firstPass = UINT32_MAX;
		uint32_t lastPass = 0u;
		size_t byteSize = 0u;
		size_t alignment = 256u;
		size_t heapOffset = 0u;
#ifdef __OBJC__
		id<MTLTexture> importedTexture = nil;
#endif
	};

	struct PassNode {
		std::array<char, 64> name{};
		SmallList<uint32_t, 16> reads;
		SmallList<uint32_t, 8> writes;
		SmallList<uint32_t, 8> readWrites;
		SmallList<uint32_t, 8> explicitDeps;
		bool hasSideEffects = false;
		bool isLive = false;
		bool invalidHandle = false;
		ExecuteFn execute;
	};

	static void copyName( std::array<char, 64>& dst, std::string_view src ) noexcept {
		const size_t n = std::min( src.size(), dst.size() - 1u );
		if ( n > 0u ) {
			std::memcpy( dst.data(), src.data(), n );
		}
		dst[n] = '\0';
	}

	RenderGraph() { reserve( cfg_.initialResourceCapacity, cfg_.initialPassCapacity ); }
	explicit RenderGraph( const RenderGraphConfig& cfg ) : cfg_( cfg ) {
		reserve( cfg_.initialResourceCapacity, cfg_.initialPassCapacity );
	}

#ifdef __OBJC__
	explicit RenderGraph( id<MTLDevice> dev, const RenderGraphConfig& cfg = RenderGraphConfig{} )
		: device_( dev ), cfg_( cfg ) {
		reserve( cfg_.initialResourceCapacity, cfg_.initialPassCapacity );
	}

	void setDevice( id<MTLDevice> dev ) noexcept {
		if ( dev != device_ ) {
			device_ = dev;
			for ( auto& slot : slotPools_ ) {
				slot.transientHeap = nil;
				slot.resolvedTextures.clear();
				slot.fencePool.clear();
				slot.materializedTextureCache.clear();
				slot.cachedHeapPtr = nullptr;
				slot.cachedTopologyHash = 0ull;
			}
			scratchTexDesc_ = nil;
			barrierEvent_ = nil;
			barrierEventValue_ = 0ull;
			sizeAlignCache_.clear();
			compiled_ = false;
		}
	}
	id<MTLDevice> device() const noexcept { return device_; }
	id<MTLHeap> transientHeap() const noexcept { return slotPools_[activeFrameSlot_].transientHeap; }
	id<MTLHeap> transientHeapForSlot( uint32_t slotIndex ) const noexcept {
		return slotIndex < kMaxFrameSlots ? slotPools_[slotIndex].transientHeap : nil;
	}
#endif

	// Selects which per-frame transient MTLHeap/MTLFence/texture-cache ring slot
	// compile() and execute() target (defaults to slot 0 for single-slot callers so
	// unused slots allocate 0 bytes of GPU VRAM).
	void setActiveFrameSlot( uint32_t slotIndex ) noexcept {
		const uint32_t nextSlot = slotIndex % kMaxFrameSlots;
		if ( nextSlot != activeFrameSlot_ ) {
			activeFrameSlot_ = nextSlot;
			compiled_ = false;
		}
	}
	[[nodiscard]] uint32_t activeFrameSlot() const noexcept { return activeFrameSlot_; }

	void setConfig( const RenderGraphConfig& cfg ) {
		cfg_ = cfg;
		reserve( cfg_.initialResourceCapacity, cfg_.initialPassCapacity );
		compiled_ = false;
	}
	const RenderGraphConfig& config() const noexcept { return cfg_; }

	void reserve( size_t maxResources, size_t maxPasses ) {
		resources_.reserve( maxResources );
		passes_.reserve( maxPasses );
		sortedLivePasses_.reserve( maxPasses );
		allocInfos_.reserve( maxResources );
		syncPlans_.reserve( maxPasses );
		adjScratch_.reserve( maxPasses );
		inDegScratch_.reserve( maxPasses );
		queueScratch_.reserve( maxPasses );
		writersScratch_.reserve( maxResources );
		readersScratch_.reserve( maxResources );
		placementOrderScratch_.reserve( maxResources );
		conflictIntervalsScratch_.reserve( maxResources );
		passIndexMapScratch_.reserve( maxPasses );
		fullTopoScratch_.reserve( maxPasses );
		placedScratch_.reserve( maxResources );
		bestOffsetsScratch_.reserve( maxResources );
		trialOffsetsScratch_.reserve( maxResources );
#ifdef __OBJC__
		for ( auto& slot : slotPools_ ) {
			slot.resolvedTextures.reserve( maxResources );
			slot.fencePool.reserve( maxPasses );
			slot.materializedTextureCache.reserve( maxResources );
		}
		sizeAlignCache_.reserve( maxResources );
#endif
	}

	// Clears graph declarations for the next frame while retaining ALL vector
	// capacities, spilled PassSyncInfo buffers, MTLHeap backing memory, and MTLFence pools (zero allocs!).
	void reset() noexcept {
		passes_.clear();
		resources_.clear();
		sortedLivePasses_.clear();
		allocInfos_.clear();
		placementOrderScratch_.clear();
		placedScratch_.clear();
		for ( size_t i = 0u; i < activeSyncCount_ && i < syncPlans_.size(); ++i ) {
			syncPlans_[i].signalFenceIndex = UINT32_MAX;
			syncPlans_[i].waitFenceIndices.clear();
			syncPlans_[i].waitFenceCount = 0u;
		}
		activeSyncCount_ = 0u;
		compiled_ = false;
		lastReport_ = CompileReport{};
#ifdef __OBJC__
		slotPools_[activeFrameSlot_].resolvedTextures.clear();
#endif
	}

	TextureHandle createTexture( std::string_view name, const TextureDesc& desc ) {
		const uint32_t id = static_cast<uint32_t>( resources_.size() );
		ResourceNode node{};
		copyName( node.name, name );
		node.desc = desc;
		node.isImported = false;
		node.isExported = false;
		resources_.push_back( std::move( node ) );
		compiled_ = false;
		return TextureHandle{ id };
	}

#ifdef __OBJC__
	TextureHandle createTexture( std::string_view name, MTLTextureDescriptor* mtlDesc ) {
		return createTexture( name, fromMetalTextureDescriptor( mtlDesc ) );
	}

	TextureHandle importTexture( std::string_view name, id<MTLTexture> externalTex, bool markExported = true ) {
		const uint32_t id = static_cast<uint32_t>( resources_.size() );
		ResourceNode node{};
		copyName( node.name, name );
		node.isImported = true;
		node.isExported = markExported;
		node.importedTexture = externalTex;
		if ( externalTex != nil ) {
			node.desc.width = static_cast<uint32_t>( externalTex.width );
			node.desc.height = static_cast<uint32_t>( externalTex.height );
			node.desc.depth = static_cast<uint32_t>( externalTex.depth );
			node.desc.mipLevels = static_cast<uint32_t>( externalTex.mipmapLevelCount );
			node.desc.sampleCount = static_cast<uint32_t>( externalTex.sampleCount );
			node.desc.is3D = ( externalTex.textureType == MTLTextureType3D );
			node.desc.allowMemoryless = false;
		}
		resources_.push_back( std::move( node ) );
		compiled_ = false;
		return TextureHandle{ id };
	}
#endif

	void exportTexture( TextureHandle h ) noexcept {
		if ( h.valid() && h.id < resources_.size() ) {
			resources_[h.id].isExported = true;
			compiled_ = false;
		}
	}

	template <class SetupFn, class ExecFn>
	PassHandle addPass( std::string_view name, SetupFn&& setup, ExecFn&& exec ) {
		const uint32_t id = static_cast<uint32_t>( passes_.size() );
		PassNode node{};
		copyName( node.name, name );
		node.execute = ExecuteFn( std::forward<ExecFn>( exec ) );

		PassBuilder builder( node.reads, node.writes, node.readWrites, node.explicitDeps, node.hasSideEffects,
							 node.invalidHandle );
		setup( builder );

		passes_.push_back( std::move( node ) );
		compiled_ = false;
		return PassHandle{ id };
	}

	// Compiles the declarative FrameGraph:
	//   1. Validates all resource/pass handles & read-before-write hazards
	//   2. Builds dependency DAG and rejects cycles via Kahn topological sort
	//   3. Performs reverse reachability dead-pass culling from exported targets
	//   4. Computes tight [firstPass, lastPass] lifetimes & promotes eligible
	//      single-pass render targets to Apple TBDR MTLStorageModeMemoryless
	//   5. Runs greedy interval placement packing onto a single MTLHeap
	//   6. Computes minimal MTLFence wait/signal synchronization plan
	[[nodiscard]] fx::Result<CompileReport, RenderGraphError> compile() {
		compiled_ = false;
		lastReport_ = CompileReport{};
		sortedLivePasses_.clear();
		allocInfos_.clear();
		activeSyncCount_ = 0u;

		const uint32_t numRes = static_cast<uint32_t>( resources_.size() );
		const uint32_t numPasses = static_cast<uint32_t>( passes_.size() );

		// 1. Validate handles & descriptors
		for ( uint32_t r = 0u; r < numRes; ++r ) {
			auto& res = resources_[r];
			res.isLive = false;
			res.isMemoryless = false;
			res.firstPass = UINT32_MAX;
			res.lastPass = 0u;
			res.heapOffset = 0u;
			res.byteSize = 0u;
			if ( !res.isImported &&
				 ( res.desc.width == 0u || res.desc.height == 0u || res.desc.depth == 0u ) ) {
				return fx::Result<CompileReport, RenderGraphError>::failure(
					RenderGraphError::InvalidDescriptor );
			}
		}

		for ( uint32_t p = 0u; p < numPasses; ++p ) {
			auto& pass = passes_[p];
			pass.isLive = false;
			if ( pass.invalidHandle ) {
				return fx::Result<CompileReport, RenderGraphError>::failure( RenderGraphError::InvalidHandle );
			}
			for ( uint32_t r : pass.reads ) {
				if ( r >= numRes ) {
					return fx::Result<CompileReport, RenderGraphError>::failure(
						RenderGraphError::InvalidHandle );
				}
			}
			for ( uint32_t r : pass.writes ) {
				if ( r >= numRes ) {
					return fx::Result<CompileReport, RenderGraphError>::failure(
						RenderGraphError::InvalidHandle );
				}
			}
			for ( uint32_t r : pass.readWrites ) {
				if ( r >= numRes ) {
					return fx::Result<CompileReport, RenderGraphError>::failure(
						RenderGraphError::InvalidHandle );
				}
			}
			for ( uint32_t dep : pass.explicitDeps ) {
				if ( dep >= numPasses ) {
					return fx::Result<CompileReport, RenderGraphError>::failure(
						RenderGraphError::InvalidHandle );
				}
				if ( dep == p ) {
					return fx::Result<CompileReport, RenderGraphError>::failure(
						RenderGraphError::CyclicDependency );
				}
			}
		}

		// 2. Build producer/consumer lists per resource and validate ReadBeforeWrite
		writersScratch_.resize( numRes );
		readersScratch_.resize( numRes );
		for ( uint32_t r = 0u; r < numRes; ++r ) {
			writersScratch_[r].clear();
			readersScratch_[r].clear();
		}

		for ( uint32_t p = 0u; p < numPasses; ++p ) {
			const auto& pass = passes_[p];
			for ( uint32_t r : pass.writes ) {
				writersScratch_[r].push_back( p );
			}
			for ( uint32_t r : pass.readWrites ) {
				// A readWrite on a transient with NO prior writer is a read-before-write hazard!
				if ( !resources_[r].isImported && writersScratch_[r].empty() ) {
					return fx::Result<CompileReport, RenderGraphError>::failure(
						RenderGraphError::ReadBeforeWrite );
				}
				writersScratch_[r].push_back( p );
			}
			for ( uint32_t r : pass.reads ) {
				readersScratch_[r].push_back( p );
			}
		}

		for ( uint32_t r = 0u; r < numRes; ++r ) {
			if ( !resources_[r].isImported && !readersScratch_[r].empty() && writersScratch_[r].empty() ) {
				return fx::Result<CompileReport, RenderGraphError>::failure(
					RenderGraphError::ReadBeforeWrite );
			}
		}

		// 3. Build directed pass dependency graph (full graph for exact cycle detection)
		adjScratch_.resize( numPasses );
		inDegScratch_.assign( numPasses, 0u );
		for ( uint32_t p = 0u; p < numPasses; ++p ) {
			adjScratch_[p].clear();
		}

		auto addEdge = [&]( uint32_t u, uint32_t v ) {
			if ( u == v ) {
				return;
			}
			auto& list = adjScratch_[u];
			if ( std::find( list.begin(), list.end(), v ) == list.end() ) {
				list.push_back( v );
				++inDegScratch_[v];
			}
		};

		for ( uint32_t p = 0u; p < numPasses; ++p ) {
			for ( uint32_t dep : passes_[p].explicitDeps ) {
				addEdge( dep, p );
			}
		}

		for ( uint32_t r = 0u; r < numRes; ++r ) {
			const auto& ws = writersScratch_[r];
			const auto& rs = readersScratch_[r];
			const bool imported = resources_[r].isImported;

			// Chain sequential writers (WAW/RAW) in registration order
			for ( size_t i = 1u; i < ws.size(); ++i ) {
				addEdge( ws[i - 1u], ws[i] );
			}

			// Connect writers -> readers (RAW) and readers -> subsequent overwriting writers (WAR).
			// Imported resources carry an initial version prior to pass 0, so a reader registered
			// before any overwrite consumes imported contents and precedes the first overwrite.
			for ( uint32_t reader : rs ) {
				if ( ws.empty() ) {
					continue;
				}
				bool hasPriorWriter = false;
				uint32_t prod = 0u;
				for ( uint32_t w : ws ) {
					if ( w < reader ) {
						prod = w;
						hasPriorWriter = true;
					}
				}
				if ( hasPriorWriter ) {
					addEdge( prod, reader );
				} else if ( !imported ) {
					if ( ws.size() == 1u ) {
						if ( ws[0] != reader ) {
							addEdge( ws[0], reader );
						}
					} else {
						return fx::Result<CompileReport, RenderGraphError>::failure(
							RenderGraphError::ReadBeforeWrite );
					}
				}
				for ( uint32_t w : ws ) {
					if ( w > reader ) {
						if ( imported || hasPriorWriter ) {
							addEdge( reader, w );
						}
						break;
					}
				}
			}
		}

		// 4. Kahn's topological sort on full graph -> detects ANY cyclic dependency loudly!
		queueScratch_.clear();
		for ( uint32_t p = 0u; p < numPasses; ++p ) {
			if ( inDegScratch_[p] == 0u ) {
				queueScratch_.push_back( p );
			}
		}

		fullTopoScratch_.clear();
		size_t qHead = 0u;
		while ( qHead < queueScratch_.size() ) {
			const uint32_t u = queueScratch_[qHead++];
			fullTopoScratch_.push_back( u );
			for ( uint32_t v : adjScratch_[u] ) {
				if ( --inDegScratch_[v] == 0u ) {
					queueScratch_.push_back( v );
				}
			}
		}

		if ( fullTopoScratch_.size() != numPasses ) {
			return fx::Result<CompileReport, RenderGraphError>::failure( RenderGraphError::CyclicDependency );
		}

		// 5. Reverse reachability dead-pass culling from exported textures & side-effect passes
		queueScratch_.clear();
		if ( !cfg_.enableDeadPassCulling ) {
			for ( uint32_t p = 0u; p < numPasses; ++p ) {
				passes_[p].isLive = true;
				queueScratch_.push_back( p );
			}
		} else {
			for ( uint32_t p = 0u; p < numPasses; ++p ) {
				bool rootsLive = passes_[p].hasSideEffects;
				if ( !rootsLive ) {
					for ( uint32_t r : passes_[p].writes ) {
						if ( resources_[r].isExported ) {
							rootsLive = true;
							break;
						}
					}
				}
				if ( !rootsLive ) {
					for ( uint32_t r : passes_[p].readWrites ) {
						if ( resources_[r].isExported ) {
							rootsLive = true;
							break;
						}
					}
				}
				if ( rootsLive ) {
					passes_[p].isLive = true;
					queueScratch_.push_back( p );
				}
			}
		}

		qHead = 0u;
		while ( qHead < queueScratch_.size() ) {
			const uint32_t p = queueScratch_[qHead++];
			auto markResourceProducers = [&]( uint32_t r ) {
				resources_[r].isLive = true;
				const bool imported = resources_[r].isImported;
				const auto& ws = writersScratch_[r];
				const bool allowSingleLaterWriter = ( !imported && ws.size() == 1u && ws[0] != p );
				for ( uint32_t w : ws ) {
					if ( w >= p && !allowSingleLaterWriter ) {
						continue;
					}
					if ( !passes_[w].isLive ) {
						passes_[w].isLive = true;
						queueScratch_.push_back( w );
					}
				}
			};
			for ( uint32_t r : passes_[p].reads ) {
				markResourceProducers( r );
			}
			for ( uint32_t r : passes_[p].readWrites ) {
				markResourceProducers( r );
			}
			for ( uint32_t r : passes_[p].writes ) {
				resources_[r].isLive = true;
			}
			for ( uint32_t dep : passes_[p].explicitDeps ) {
				if ( !passes_[dep].isLive ) {
					passes_[dep].isLive = true;
					queueScratch_.push_back( dep );
				}
			}
		}

		// Collect live passes in topological execution order
		passIndexMapScratch_.assign( numPasses, UINT32_MAX );
		for ( uint32_t p : fullTopoScratch_ ) {
			if ( passes_[p].isLive ) {
				passIndexMapScratch_[p] = static_cast<uint32_t>( sortedLivePasses_.size() );
				sortedLivePasses_.push_back( p );
			}
		}

		// 6. Compute exact [firstPass, lastPass] lifetime interval for every live resource.
		// Exported resources remain live through graph completion (endSentinel) so two exports
		// never alias heap memory before external consumers read them.
		const uint32_t endSentinel = static_cast<uint32_t>( sortedLivePasses_.size() );
		for ( uint32_t sIdx = 0u; sIdx < sortedLivePasses_.size(); ++sIdx ) {
			const auto& pass = passes_[sortedLivePasses_[sIdx]];
			auto touch = [&]( uint32_t r ) {
				auto& res = resources_[r];
				res.isLive = true;
				res.firstPass = std::min( res.firstPass, sIdx );
				res.lastPass = std::max( res.lastPass, sIdx );
			};
			for ( uint32_t r : pass.reads ) {
				touch( r );
			}
			for ( uint32_t r : pass.writes ) {
				touch( r );
			}
			for ( uint32_t r : pass.readWrites ) {
				touch( r );
			}
		}
		for ( uint32_t r = 0u; r < numRes; ++r ) {
			auto& res = resources_[r];
			if ( res.isLive && res.isExported ) {
				res.lastPass = endSentinel;
			}
		}

		// 7. Determine Apple TBDR memoryless eligibility & query GPU texture size/alignment
		size_t unaliasedBytes = 0u;
		uint32_t liveTransientCount = 0u;
		uint32_t memorylessCount = 0u;
		placementOrderScratch_.clear();

		for ( uint32_t r = 0u; r < numRes; ++r ) {
			auto& res = resources_[r];
			if ( !res.isLive || res.isImported ) {
				continue;
			}
			++liveTransientCount;

			const bool singlePassRtOnly =
				cfg_.enableMemorylessPromotion && ( res.firstPass == res.lastPass ) && !res.isExported &&
				res.desc.allowMemoryless && ( ( res.desc.usage & kTexUsageRenderTarget ) != 0u ) &&
				( ( res.desc.usage & ( kTexUsageShaderRead | kTexUsageShaderWrite ) ) == 0u );

			size_t texSize = 0u;
			size_t texAlign = 256u;
#ifdef __OBJC__
			if ( device_ != nil ) {
				const TextureDesc normDesc = normalizeCacheDesc( res.desc );
				bool foundSa = false;
				for ( const auto& entry : sizeAlignCache_ ) {
					if ( entry.desc == normDesc ) {
						texSize = entry.size;
						texAlign = entry.align;
						foundSa = true;
						break;
					}
				}
				if ( !foundSa ) {
					if ( scratchTexDesc_ == nil ) {
						scratchTexDesc_ = [MTLTextureDescriptor new];
					}
					fillMetalTextureDescriptor( scratchTexDesc_, normDesc, MTLStorageModePrivate,
												MTLHazardTrackingModeUntracked );
					const MTLSizeAndAlign sa = [device_ heapTextureSizeAndAlignWithDescriptor:scratchTexDesc_];
					texSize = static_cast<size_t>( sa.size );
					texAlign = std::max<size_t>( static_cast<size_t>( sa.align ), 256u );
					if ( sizeAlignCache_.size() >= 256u ) {
						sizeAlignCache_.clear();
					}
					sizeAlignCache_.push_back( CachedSizeAlignEntry{ normDesc, texSize, texAlign } );
				}
			} else
#endif
			{
				const size_t bpp = textureFormatBytesPerPixel( res.desc.format );
				texSize = alignUpSize( size_t( res.desc.width ) * size_t( res.desc.height ) *
										   size_t( res.desc.depth ) * size_t( res.desc.sampleCount ) * bpp,
									   4096u );
				texAlign = 4096u;
			}

			res.byteSize = texSize;
			res.alignment = texAlign;
			unaliasedBytes += alignUpSize( texSize, texAlign );

			if ( singlePassRtOnly ) {
				res.isMemoryless = true;
				++memorylessCount;
			} else {
				res.isMemoryless = false;
				placementOrderScratch_.push_back( r );
			}
		}

		// 8. Multi-Strategy Best-Fit Interval Graph Placement Aliasing (0 steady-state allocs).
		// Evaluates general-purpose placement heuristics (Largest-First First-Fit, Largest-First
		// Best-Fit, Chronological Largest-First Best-Fit, and Lifetime-Weighted Best-Fit) and keeps
		// the placement with the strictly smallest peak aliased heap size.
		size_t aliasedHeapBytes = 0u;
		placedScratch_.clear();
		if ( !placementOrderScratch_.empty() ) {
			bestOffsetsScratch_.assign( numRes, 0u );
			trialOffsetsScratch_.assign( numRes, 0u );
			size_t bestHeapBytes = SIZE_MAX;

			auto evaluateStrategy = [&]( int orderMode, bool useBestFit ) {
				std::sort( placementOrderScratch_.begin(), placementOrderScratch_.end(),
						   [&]( uint32_t a, uint32_t b ) {
							   const auto& ra = resources_[a];
							   const auto& rb = resources_[b];
							   if ( orderMode == 1 ) {
								   if ( ra.firstPass != rb.firstPass ) {
									   return ra.firstPass < rb.firstPass;
								   }
								   if ( ra.byteSize != rb.byteSize ) {
									   return ra.byteSize > rb.byteSize;
								   }
								   return a < b;
							   }
							   if ( orderMode == 2 ) {
								   const uint64_t wa =
									   static_cast<uint64_t>( ra.lastPass - ra.firstPass + 1u ) * ra.byteSize;
								   const uint64_t wb =
									   static_cast<uint64_t>( rb.lastPass - rb.firstPass + 1u ) * rb.byteSize;
								   if ( wa != wb ) {
									   return wa > wb;
								   }
								   if ( ra.byteSize != rb.byteSize ) {
									   return ra.byteSize > rb.byteSize;
								   }
								   return ra.firstPass < rb.firstPass;
							   }
							   if ( ra.byteSize != rb.byteSize ) {
								   return ra.byteSize > rb.byteSize;
							   }
							   if ( ra.firstPass != rb.firstPass ) {
								   return ra.firstPass < rb.firstPass;
							   }
							   return a < b;
						   } );

				size_t trialHeapBytes = 0u;
				placedScratch_.clear();
				for ( uint32_t r : placementOrderScratch_ ) {
					const auto& res = resources_[r];
					conflictIntervalsScratch_.clear();
					for ( uint32_t prev : placedScratch_ ) {
						const auto& pRes = resources_[prev];
						const bool overlapsTime =
							!cfg_.enableHeapAliasing ||
							!( pRes.lastPass < res.firstPass || res.lastPass < pRes.firstPass );
						if ( overlapsTime ) {
							const size_t prevOff = trialOffsetsScratch_[prev];
							conflictIntervalsScratch_.push_back( { prevOff, prevOff + pRes.byteSize } );
						}
					}

					std::sort(
						conflictIntervalsScratch_.begin(), conflictIntervalsScratch_.end(),
						[]( const ByteInterval& x, const ByteInterval& y ) { return x.begin < y.begin; } );

					size_t chosen = 0u;
					if ( !useBestFit ) {
						size_t candidate = 0u;
						for ( const auto& iv : conflictIntervalsScratch_ ) {
							candidate = alignUpSize( candidate, res.alignment );
							if ( candidate + res.byteSize <= iv.begin ) {
								break;
							}
							if ( candidate < iv.end ) {
								candidate = iv.end;
							}
						}
						chosen = alignUpSize( candidate, res.alignment );
					} else {
						size_t cursor = 0u;
						size_t bestGapOffset = SIZE_MAX;
						size_t bestGapWaste = SIZE_MAX;
						for ( const auto& iv : conflictIntervalsScratch_ ) {
							const size_t aligned = alignUpSize( cursor, res.alignment );
							if ( aligned + res.byteSize <= iv.begin ) {
								const size_t waste = iv.begin - ( aligned + res.byteSize );
								if ( waste < bestGapWaste ) {
									bestGapWaste = waste;
									bestGapOffset = aligned;
								}
							}
							if ( cursor < iv.end ) {
								cursor = iv.end;
							}
						}
						chosen = ( bestGapOffset != SIZE_MAX ) ? bestGapOffset
															   : alignUpSize( cursor, res.alignment );
					}

					trialOffsetsScratch_[r] = chosen;
					trialHeapBytes = std::max( trialHeapBytes, chosen + res.byteSize );
					placedScratch_.push_back( r );
				}

				if ( trialHeapBytes < bestHeapBytes ) {
					bestHeapBytes = trialHeapBytes;
					for ( uint32_t r : placementOrderScratch_ ) {
						bestOffsetsScratch_[r] = trialOffsetsScratch_[r];
					}
				}
			};

			evaluateStrategy( 0, false ); // Largest-First First-Fit
			if ( cfg_.enableHeapAliasing ) {
				evaluateStrategy( 0, true ); // Largest-First Best-Fit
				evaluateStrategy( 1, true ); // Chronological Largest-First Best-Fit
				evaluateStrategy( 2, true ); // Lifetime-Span Weighted Best-Fit
			}

			aliasedHeapBytes = ( bestHeapBytes == SIZE_MAX ) ? 0u : bestHeapBytes;
			for ( uint32_t r : placementOrderScratch_ ) {
				resources_[r].heapOffset = bestOffsetsScratch_[r];
			}
		}

		if ( aliasedHeapBytes > 0u ) {
			const size_t minHeapAlign = std::max<size_t>( cfg_.minHeapAlignmentBytes, 4096u );
			aliasedHeapBytes = alignUpSize( std::max<size_t>( aliasedHeapBytes, minHeapAlign ), minHeapAlign );
		}

		// 9. Materialize GPU placement MTLHeap & aliased MTLTextures into the active frame-ring slot
		//    (reusing each slot's heap & cached MTLTexture objects across steady-state frames when
		//    heap/topology/resolution stay unchanged, enabling true N-frame GPU pipelining with 0 allocs!).
#ifdef __OBJC__
		auto& activeSlot = slotPools_[activeFrameSlot_];
		activeSlot.resolvedTextures.assign( numRes, nil );
		if ( device_ != nil ) {
			bool heapChanged = false;
			if ( aliasedHeapBytes > 0u ) {
				const bool needsGrow =
					( activeSlot.transientHeap == nil || activeSlot.transientHeap.size < aliasedHeapBytes );
				const bool needsShrink = ( activeSlot.transientHeap != nil &&
										   activeSlot.transientHeap.size > 4u * 1024u * 1024u &&
										   activeSlot.transientHeap.size > aliasedHeapBytes * 2u );
				if ( needsGrow || needsShrink ) {
					MTLHeapDescriptor* hd = [MTLHeapDescriptor new];
					hd.size = aliasedHeapBytes;
					hd.storageMode = MTLStorageModePrivate;
					hd.type = MTLHeapTypePlacement;
					hd.hazardTrackingMode = MTLHazardTrackingModeUntracked;
					activeSlot.transientHeap = [device_ newHeapWithDescriptor:hd];
					if ( activeSlot.transientHeap == nil ) {
						return fx::Result<CompileReport, RenderGraphError>::failure(
							RenderGraphError::HeapAllocationFailed );
					}
					activeSlot.transientHeap.label =
						[NSString stringWithFormat:@"OrraRenderGraph.TransientHeap.Slot%u", activeFrameSlot_];
					heapChanged = true;
				}
			} else {
				if ( activeSlot.transientHeap != nil ) {
					activeSlot.transientHeap = nil;
					heapChanged = true;
				}
			}

			// Compute topology + resolution + placement hash so the slot texture cache clears whenever
			// the heap, graph topology, or any transient resource descriptor/offset changes.
			uint64_t topoHash = 14695981039346656037ull;
			auto mixHash = [&]( uint64_t v ) noexcept {
				topoHash ^= v;
				topoHash *= 1099511628211ull;
			};
			mixHash( static_cast<uint64_t>( sortedLivePasses_.size() ) );
			mixHash( static_cast<uint64_t>( liveTransientCount ) );
			mixHash( static_cast<uint64_t>( aliasedHeapBytes ) );
			for ( uint32_t r = 0u; r < numRes; ++r ) {
				const auto& res = resources_[r];
				if ( !res.isLive || res.isImported ) {
					continue;
				}
				const TextureDesc normDesc = normalizeCacheDesc( res.desc );
				mixHash( static_cast<uint64_t>( normDesc.width ) );
				mixHash( static_cast<uint64_t>( normDesc.height ) );
				mixHash( static_cast<uint64_t>( normDesc.depth ) );
				mixHash( static_cast<uint64_t>( normDesc.mipLevels ) );
				mixHash( static_cast<uint64_t>( normDesc.sampleCount ) );
				mixHash( static_cast<uint64_t>( normDesc.format ) );
				mixHash( static_cast<uint64_t>( normDesc.usage ) );
				mixHash( normDesc.is3D ? 1ull : 0ull );
				mixHash( res.isMemoryless ? 1ull : 0ull );
				mixHash( static_cast<uint64_t>( res.isMemoryless ? 0u : res.heapOffset ) );
				mixHash( static_cast<uint64_t>( res.firstPass ) );
				mixHash( static_cast<uint64_t>( res.lastPass ) );
			}

			const void* currentHeapPtr = ( __bridge const void* )activeSlot.transientHeap;
			if ( heapChanged || currentHeapPtr != activeSlot.cachedHeapPtr ||
				 topoHash != activeSlot.cachedTopologyHash ) {
				activeSlot.materializedTextureCache.clear();
				activeSlot.cachedHeapPtr = currentHeapPtr;
				activeSlot.cachedTopologyHash = topoHash;
			} else {
				for ( auto& entry : activeSlot.materializedTextureCache ) {
					entry.claimedThisCompile = false;
				}
			}

			for ( uint32_t r = 0u; r < numRes; ++r ) {
				const auto& res = resources_[r];
				if ( !res.isLive ) {
					continue;
				}
				if ( res.isImported ) {
					activeSlot.resolvedTextures[r] = res.importedTexture;
				} else {
					const TextureDesc normDesc = normalizeCacheDesc( res.desc );
					const size_t keyOffset = res.isMemoryless ? 0u : res.heapOffset;
					const void* keyHeapPtr = res.isMemoryless ? nullptr : currentHeapPtr;

					id<MTLTexture> cachedTex = nil;
					for ( auto& entry : activeSlot.materializedTextureCache ) {
						if ( !entry.claimedThisCompile && entry.isMemoryless == res.isMemoryless &&
							 entry.heapOffset == keyOffset && entry.heapPtr == keyHeapPtr &&
							 entry.desc == normDesc ) {
							entry.claimedThisCompile = true;
							cachedTex = entry.texture;
							break;
						}
					}

					if ( cachedTex != nil ) {
						activeSlot.resolvedTextures[r] = cachedTex;
						continue;
					}

					if ( scratchTexDesc_ == nil ) {
						scratchTexDesc_ = [MTLTextureDescriptor new];
					}
					id<MTLTexture> tex = nil;
					if ( res.isMemoryless ) {
						fillMetalTextureDescriptor( scratchTexDesc_, normDesc, MTLStorageModeMemoryless,
													MTLHazardTrackingModeDefault );
						tex = [device_ newTextureWithDescriptor:scratchTexDesc_];
					} else {
						fillMetalTextureDescriptor( scratchTexDesc_, normDesc, MTLStorageModePrivate,
													MTLHazardTrackingModeUntracked );
						tex = [activeSlot.transientHeap newTextureWithDescriptor:scratchTexDesc_
																		  offset:res.heapOffset];
					}
					if ( tex == nil ) {
						return fx::Result<CompileReport, RenderGraphError>::failure(
							RenderGraphError::TexturePlacementFailed );
					}
					tex.label = [NSString stringWithUTF8String:res.name.data()];
					activeSlot.resolvedTextures[r] = tex;
					activeSlot.materializedTextureCache.push_back( MaterializedTextureEntry{
						normDesc,
						keyOffset,
						keyHeapPtr,
						res.isMemoryless,
						true,
						tex,
					} );
				}
			}
		}
#endif

		// 10. Compute minimal MTLFence synchronization plan (DAG edges + aliased-heap transitions)
		const uint32_t numLive = static_cast<uint32_t>( sortedLivePasses_.size() );
		if ( syncPlans_.size() < numLive ) {
			syncPlans_.resize( numLive );
		}
		activeSyncCount_ = numLive;
		for ( uint32_t i = 0u; i < numLive; ++i ) {
			syncPlans_[i].passId = sortedLivePasses_[i];
			syncPlans_[i].sortedIndex = i;
			syncPlans_[i].signalFenceIndex = UINT32_MAX;
			syncPlans_[i].waitFenceIndices.clear();
			syncPlans_[i].waitFenceCount = 0u;
		}

		auto addWaitEdge = [&]( uint32_t prodSorted, uint32_t consSorted, uint32_t& nextFence ) {
			if ( prodSorted >= consSorted ) {
				return;
			}
			auto& prodSync = syncPlans_[prodSorted];
			if ( prodSync.signalFenceIndex == UINT32_MAX ) {
				prodSync.signalFenceIndex = nextFence++;
			}
			auto& consSync = syncPlans_[consSorted];
			const uint32_t fi = prodSync.signalFenceIndex;
			consSync.waitFenceIndices.pushUnique( fi );
			consSync.waitFenceCount = consSync.waitFenceIndices.size();
		};

		uint32_t fenceCount = 0u;
		// Data-dependency fences between live producer -> consumer passes
		for ( uint32_t u : sortedLivePasses_ ) {
			const uint32_t uSorted = passIndexMapScratch_[u];
			for ( uint32_t v : adjScratch_[u] ) {
				const uint32_t vSorted = passIndexMapScratch_[v];
				if ( vSorted != UINT32_MAX ) {
					addWaitEdge( uSorted, vSorted, fenceCount );
				}
			}
		}

		// Heap-aliasing memory-reuse fences when two non-overlapping textures share heap bytes.
		// Fence every live pass touching `a` (writers and concurrent fan-out readers) before `b.firstPass`.
		for ( size_t i = 0u; i < placedScratch_.size(); ++i ) {
			const uint32_t resA = placedScratch_[i];
			const auto& a = resources_[resA];
			for ( size_t j = 0u; j < placedScratch_.size(); ++j ) {
				if ( i == j ) {
					continue;
				}
				const auto& b = resources_[placedScratch_[j]];
				if ( a.lastPass < b.firstPass ) {
					const bool overlapsMem = !( a.heapOffset + a.byteSize <= b.heapOffset ||
												b.heapOffset + b.byteSize <= a.heapOffset );
					if ( overlapsMem ) {
						for ( uint32_t u : writersScratch_[resA] ) {
							const uint32_t uSorted = passIndexMapScratch_[u];
							if ( uSorted != UINT32_MAX ) {
								addWaitEdge( uSorted, b.firstPass, fenceCount );
							}
						}
						for ( uint32_t u : readersScratch_[resA] ) {
							const uint32_t uSorted = passIndexMapScratch_[u];
							if ( uSorted != UINT32_MAX ) {
								addWaitEdge( uSorted, b.firstPass, fenceCount );
							}
						}
					}
				}
			}
		}

#ifdef __OBJC__
		if ( device_ != nil ) {
			if ( barrierEvent_ == nil ) {
				barrierEvent_ = [device_ newEvent];
			}
			while ( activeSlot.fencePool.size() < fenceCount ) {
				id<MTLFence> f = [device_ newFence];
				if ( f == nil ) {
					return fx::Result<CompileReport, RenderGraphError>::failure(
						RenderGraphError::FenceAllocationFailed );
				}
				activeSlot.fencePool.push_back( f );
			}
		}
#endif

		// 11. Populate diagnostics & CompileReport
		allocInfos_.resize( numRes );
		for ( uint32_t r = 0u; r < numRes; ++r ) {
			const auto& res = resources_[r];
			allocInfos_[r] = TransientAllocationInfo{
				r,
				res.firstPass,
				res.lastPass,
				res.heapOffset,
				res.byteSize,
				res.alignment,
				res.isMemoryless,
				res.isImported,
				res.isLive,
				res.isExported,
			};
		}

		lastReport_.totalPassCount = numPasses;
		lastReport_.executedPassCount = numLive;
		lastReport_.culledPassCount = numPasses - numLive;
		lastReport_.liveTransientCount = liveTransientCount;
		lastReport_.memorylessCount = memorylessCount;
		lastReport_.fenceCount = fenceCount;
		lastReport_.unaliasedBytes = unaliasedBytes;
		lastReport_.aliasedHeapBytes = aliasedHeapBytes;
		lastReport_.peakVramSavedPercent =
			( unaliasedBytes > 0u )
				? ( 100.0 *
					static_cast<double>( unaliasedBytes - std::min( aliasedHeapBytes, unaliasedBytes ) ) /
					static_cast<double>( unaliasedBytes ) )
				: 0.0;

		compiled_ = true;
		return fx::Result<CompileReport, RenderGraphError>::success( lastReport_ );
	}

#ifdef __OBJC__
	// Executes all live passes in topological order with zero heap allocations.
	[[nodiscard]] fx::Result<ExecuteReport, RenderGraphError> execute( id<MTLCommandBuffer> cmd ) const {
		if ( !compiled_ ) {
			return fx::Result<ExecuteReport, RenderGraphError>::failure( RenderGraphError::NotCompiled );
		}
		ExecuteReport report{};
		report.executedPassCount = static_cast<uint32_t>( sortedLivePasses_.size() );
		report.culledPassCount = lastReport_.culledPassCount;
		report.fencesSignaled = lastReport_.fenceCount;

		const auto& activeSlot = slotPools_[activeFrameSlot_];
		std::array<uint64_t, 8> eventSatisfiedFences{};
		for ( uint32_t sIdx = 0u; sIdx < sortedLivePasses_.size(); ++sIdx ) {
			const uint32_t passId = sortedLivePasses_[sIdx];
			const auto& pass = passes_[passId];
			const PassResources view( activeSlot.resolvedTextures, allocInfos_, activeSlot.fencePool,
									  syncPlans_[sIdx], sIdx, &eventSatisfiedFences, barrierEvent_,
									  &barrierEventValue_ );
			if ( pass.execute ) {
				pass.execute( cmd, view );
			}
			if ( view.hasSignalFence() && !view.wasSignaled() && cmd != nil ) {
				view.encodeEventBarrierAndMarkSignaled( cmd );
			}
		}
		return fx::Result<ExecuteReport, RenderGraphError>::success( report );
	}

	id<MTLTexture> resolvedTexture( TextureHandle h ) const noexcept {
		const auto& resolved = slotPools_[activeFrameSlot_].resolvedTextures;
		if ( !h.valid() || h.id >= resolved.size() ) {
			return nil;
		}
		return resolved[h.id];
	}
#endif

	const CompileReport& report() const noexcept { return lastReport_; }
	std::span<const TransientAllocationInfo> allocations() const noexcept { return allocInfos_; }
	std::span<const PassSyncInfo> syncPlans() const noexcept {
		return std::span<const PassSyncInfo>( syncPlans_.data(), activeSyncCount_ );
	}
	std::span<const uint32_t> executionOrder() const noexcept { return sortedLivePasses_; }
	bool isCompiled() const noexcept { return compiled_; }

private:
	struct ByteInterval {
		size_t begin = 0u;
		size_t end = 0u;
	};

#ifdef __OBJC__
	struct CachedSizeAlignEntry {
		TextureDesc desc{};
		size_t size = 0u;
		size_t align = 256u;
	};

	struct MaterializedTextureEntry {
		TextureDesc desc{};
		size_t heapOffset = 0u;
		const void* heapPtr = nullptr;
		bool isMemoryless = false;
		bool claimedThisCompile = false;
		id<MTLTexture> texture = nil;
	};

	static constexpr TextureDesc normalizeCacheDesc( const TextureDesc& d ) noexcept {
		TextureDesc out{};
		out.width = ( d.width > 0u ) ? d.width : 1u;
		out.height = ( d.height > 0u ) ? d.height : 1u;
		out.depth = d.is3D ? ( ( d.depth > 0u ) ? d.depth : 1u ) : 1u;
		out.mipLevels = ( d.mipLevels > 0u ) ? d.mipLevels : 1u;
		out.sampleCount = d.is3D ? 1u : ( ( d.sampleCount > 0u ) ? d.sampleCount : 1u );
		out.format = d.format;
		out.usage =
			( d.format == TextureFormat::Depth32Float ) ? ( d.usage & ~kTexUsageShaderWrite ) : d.usage;
		out.allowMemoryless = false;
		out.is3D = d.is3D;
		return out;
	}

	struct FrameSlotPool {
		id<MTLHeap> transientHeap = nil;
		std::vector<id<MTLTexture>> resolvedTextures;
		std::vector<id<MTLFence>> fencePool;
		std::vector<MaterializedTextureEntry> materializedTextureCache;
		const void* cachedHeapPtr = nullptr;
		uint64_t cachedTopologyHash = 0ull;
	};

	id<MTLDevice> device_ = nil;
	std::array<FrameSlotPool, kMaxFrameSlots> slotPools_{};
	MTLTextureDescriptor* scratchTexDesc_ = nil;
	mutable id<MTLEvent> barrierEvent_ = nil;
	mutable uint64_t barrierEventValue_ = 0ull;
	std::vector<CachedSizeAlignEntry> sizeAlignCache_;
#endif

	uint32_t activeFrameSlot_ = 0u;

	std::vector<ResourceNode> resources_;
	std::vector<PassNode> passes_;
	std::vector<uint32_t> sortedLivePasses_;
	std::vector<TransientAllocationInfo> allocInfos_;
	std::vector<PassSyncInfo> syncPlans_;
	size_t activeSyncCount_ = 0u;
	RenderGraphConfig cfg_{};
	CompileReport lastReport_{};
	bool compiled_ = false;

	// Reusable scratch buffers (retained capacity across frames -> 0 steady-state allocs)
	std::vector<std::vector<uint32_t>> adjScratch_;
	std::vector<uint32_t> inDegScratch_;
	std::vector<uint32_t> queueScratch_;
	std::vector<std::vector<uint32_t>> writersScratch_;
	std::vector<std::vector<uint32_t>> readersScratch_;
	std::vector<uint32_t> placementOrderScratch_;
	std::vector<ByteInterval> conflictIntervalsScratch_;
	std::vector<uint32_t> passIndexMapScratch_;
	std::vector<uint32_t> fullTopoScratch_;
	std::vector<uint32_t> placedScratch_;
	std::vector<size_t> bestOffsetsScratch_;
	std::vector<size_t> trialOffsetsScratch_;
};

} // namespace engine::render::graph
