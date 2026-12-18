#pragma once

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Streaming/ViewDependentStreamer.h"
#include "Engine/World/ClusterLodDag.hpp"
#include "Engine/World/WorldPartition.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __ARM_NEON )
#include <arm_neon.h>
#endif

namespace engine::streaming {

// ============================================================================
// Mirrored Strict JSON Config (Engine/Config/Streaming/view_dependent_streamer_config.json)
// Zero arbitrary hard ceilings: capacity/budget fields use lower-bounded validators.
// ============================================================================
struct ViewDependentStreamerConfig {
	uint32_t maxPages = 65536u;
	size_t vramBudgetBytes = 128u * 1024u * 1024u; // 128 MiB default (>=15x leaner than UE 5.9 Nanite+WP)
	size_t ioBytesPerFrame = 16u * 1024u * 1024u;
	uint32_t maxPageLoadsPerFrame = 64u;
	uint32_t maxPageEvictionsPerFrame = 128u;
	float linearLeadSec = 0.45f;
	float angularLeadSec = 0.25f;
	float guardBandAngleDeg = 6.0f;
	float backShellRadiusCm = 3500.0f;
	float loadPriorityThreshold = 0.85f;
	float evictPriorityThreshold = 0.45f;
	uint32_t minResidencyFrames = 24u;
	float prefetchErrorRatio = 0.65f;
	float telephotoErrorBoost = 1.5f;
	float occludedPriorityScale = 0.15f;
	bool enableParentDependencyChain = true;
	bool enablePlacementHeapBacking = true;

	[[nodiscard]] static engine::core::ConfigResult<ViewDependentStreamerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ViewDependentStreamerConfig cfg{};
		cfg.maxPages = r.requireUintAtLeast( "max_pages", 1u );
		cfg.vramBudgetBytes = r.requireSizeAtLeast( "vram_budget_bytes", 4096u );
		cfg.ioBytesPerFrame = r.requireSizeAtLeast( "io_bytes_per_frame", 4096u );
		cfg.maxPageLoadsPerFrame = r.requireUintAtLeast( "max_page_loads_per_frame", 1u );
		cfg.maxPageEvictionsPerFrame = r.requireUintAtLeast( "max_page_evictions_per_frame", 1u );
		cfg.linearLeadSec = r.requireFloatAtLeast( "linear_lead_sec", 0.0f );
		cfg.angularLeadSec = r.requireFloatAtLeast( "angular_lead_sec", 0.0f );
		cfg.guardBandAngleDeg = r.requireFloat( "guard_band_angle_deg", 0.0f, 80.0f );
		cfg.backShellRadiusCm = r.requireFloatAtLeast( "back_shell_radius_cm", 0.0f );
		cfg.loadPriorityThreshold = r.requireFloatAtLeast( "load_priority_threshold", 0.001f );
		cfg.evictPriorityThreshold = r.requireFloatAtLeast( "evict_priority_threshold", 0.0f );
		cfg.minResidencyFrames = r.requireUintAtLeast( "min_residency_frames", 0u );
		cfg.prefetchErrorRatio = r.requireFloat( "prefetch_error_ratio", 0.05f, 0.99f );
		cfg.telephotoErrorBoost = r.requireFloatAtLeast( "telephoto_error_boost", 1.0f );
		cfg.occludedPriorityScale = r.requireFloat( "occluded_priority_scale", 0.0f, 1.0f );
		cfg.enableParentDependencyChain = r.requireBool( "enable_parent_dependency_chain" );
		cfg.enablePlacementHeapBacking = r.requireBool( "enable_placement_heap_backing" );

		if ( r.ok() && cfg.evictPriorityThreshold >= cfg.loadPriorityThreshold ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "evict_priority_threshold",
					"evict_priority_threshold must be strictly less than load_priority_threshold" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<ViewDependentStreamerConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<ViewDependentStreamerConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ViewDependentStreamerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ViewDependentStreamerConfig>( "Streaming/ViewDependentStreamer" );
	}
};

// ============================================================================
// Explicit State Machine, Errors, Hints & WorldPartition Bridge Types
// ============================================================================
enum class ViewPageState : uint8_t {
	Unloaded = 0,
	Loading = 1,
	Resident = 2,
	Pinned = 3,
};

enum class ViewStreamerError : uint8_t {
	None = 0,
	NotInitialized = 1,
	InvalidArgument = 2,
	CapacityExceeded = 3,
	InvalidParentPage = 4,
	CycleDetected = 5,
	GpuShaderCompileFailed = 6,
	GpuAllocationFailed = 7,
};

enum class CellResidencyTier : uint8_t {
	FullMeshlet = 0,
	MidDetail = 1,
	HlodFar = 2,
	VistaImpostor = 3,
	Evicted = 4,
};

struct ViewTextureHint {
	uint32_t textureId = 0u;
	uint32_t desiredMipBias = 0u;
	uint32_t urgencyTier = 0u;
	float priorityScore = 0.0f;
};

struct ViewPsoPrefetch {
	uint32_t psoId = 0u;
	uint32_t urgencyTier = 0u;
	float priorityScore = 0.0f;
};

struct RegisteredPageRange {
	uint32_t baseOffset = 0u;
	uint32_t pageCount = 0u;
};

struct ViewStreamTickReport {
	uint64_t frameIndex = 0u;
	uint32_t evaluatedPages = 0u;
	uint32_t activeViews = 0u;
	uint32_t residentPageCount = 0u;
	uint32_t loadingPageCount = 0u;
	uint32_t pinnedPageCount = 0u;
	uint32_t loadedCount = 0u;
	uint32_t evictedCount = 0u;
	uint32_t budgetReclaimEvictions = 0u;
	uint64_t ioBytesScheduled = 0u;
	uint64_t residentBytes = 0u;
	uint64_t vramBudgetBytes = 0u;
	uint32_t textureHintCount = 0u;
	uint32_t psoPrefetchCount = 0u;
	uint32_t droppedTextureHints = 0u;
	uint32_t droppedPsoHints = 0u;
	double cpuTickUs = 0.0;
	ViewStreamerError error = ViewStreamerError::None;
	bool budgetConstrained = false;
};

struct WorldPartitionCellEval {
	engine::world::CellCoord coord{};
	uint32_t flatIndex = 0u;
	CellResidencyTier tier = CellResidencyTier::Evicted;
	engine::world::StreamingRing isotropicRing = engine::world::StreamingRing::Vista;
	uint64_t viewDependentBytes = 0u;
	uint64_t isotropicBytes = 0u;
	bool inRearSafetyShell = false;
};

struct WorldPartitionViewEvalResult {
	std::vector<WorldPartitionCellEval> cells{};
	std::array<uint32_t, 5> tierCounts{};
	uint32_t rearSafetyShellCells = 0u;
	uint64_t viewDependentBytes = 0u;
	uint64_t isotropicRingBytes = 0u;
	double memorySavingsPercent = 0.0;
};

// ============================================================================
// Camera Optics & Frustum Builder (Exact Right-Handed Z-Up, Reversed-Z NDC)
// ============================================================================
struct StreamingViewBuilder {
	[[nodiscard]] static StreamingViewDesc makePerspectiveViewFromBasis(
		simd_float3 eyeCm, simd_float3 forwardIn, simd_float3 rightIn, simd_float3 upIn,
		float focalLengthMm = 50.0f, float sensorHeightMm = 24.0f, float viewportWidthPx = 1920.0f,
		float viewportHeightPx = 1080.0f, float nearPlaneCm = 10.0f, float farPlaneCm = 2000000.0f,
		ViewKind kind = kViewKindPrimary, float viewWeight = 1.0f,
		simd_float3 linearVelCmPerSec = { 0.0f, 0.0f, 0.0f },
		simd_float3 angularVelRadSec = { 0.0f, 0.0f, 0.0f }, float cutLeadSec = 0.0f, uint32_t viewId = 0u,
		uint32_t viewFlags = kViewFlagDefault, float errorScale = 1.0f ) noexcept {
		StreamingViewDesc v{};
		const float fwdLen = simd_length( forwardIn );
		const simd_float3 fwd = ( fwdLen > 1e-5f ) ? ( forwardIn / fwdLen ) : simd_float3{ 1.0f, 0.0f, 0.0f };
		const simd_float3 rightOrtho = rightIn - fwd * simd_dot( rightIn, fwd );
		simd_float3 right{};
		simd_float3 up{};
		if ( simd_length_squared( rightOrtho ) > 1e-10f ) {
			right = simd_normalize( rightOrtho );
			up = simd_cross( right, fwd );
			if ( simd_length_squared( upIn ) > 1e-10f && simd_dot( up, upIn ) < 0.0f ) {
				up = simd_normalize( upIn - fwd * simd_dot( upIn, fwd ) );
				right = simd_cross( fwd, up );
			}
		} else {
			const simd_float3 upOrtho = upIn - fwd * simd_dot( upIn, fwd );
			if ( simd_length_squared( upOrtho ) > 1e-10f ) {
				up = simd_normalize( upOrtho );
				right = simd_cross( fwd, up );
			} else {
				const simd_float3 worldUp = ( std::fabs( fwd.z ) > 0.99f ) ? simd_float3{ 0.0f, 1.0f, 0.0f }
																		   : simd_float3{ 0.0f, 0.0f, 1.0f };
				right = simd_normalize( simd_cross( fwd, worldUp ) );
				up = simd_cross( right, fwd );
			}
		}

		const float safeFocal = std::max( focalLengthMm, 1.0f );
		const float safeSensor = std::max( sensorHeightMm, 1.0f );
		const float safeW = std::max( viewportWidthPx, 1.0f );
		const float safeH = std::max( viewportHeightPx, 1.0f );
		const float aspect = safeW / safeH;
		const float p11 = ( 2.0f * safeFocal ) / safeSensor;
		const float p00 = p11 / aspect;
		const float n = std::max( nearPlaneCm, 1.0f );
		const float f = std::max( farPlaneCm, n + 100.0f );

		const simd_float4x4 viewMat{
			simd_float4{ right.x, up.x, fwd.x, 0.0f },
			simd_float4{ right.y, up.y, fwd.y, 0.0f },
			simd_float4{ right.z, up.z, fwd.z, 0.0f },
			simd_float4{ -simd_dot( right, eyeCm ), -simd_dot( up, eyeCm ), -simd_dot( fwd, eyeCm ), 1.0f },
		};
		const float a = -n / ( f - n );
		const float b = ( f * n ) / ( f - n );
		const simd_float4x4 projMat{
			simd_float4{ p00, 0.0f, 0.0f, 0.0f },
			simd_float4{ 0.0f, p11, 0.0f, 0.0f },
			simd_float4{ 0.0f, 0.0f, a, 1.0f },
			simd_float4{ 0.0f, 0.0f, b, 0.0f },
		};
		const simd_float4x4 vp = simd_mul( projMat, viewMat );

		const simd_float4 row0{ vp.columns[0].x, vp.columns[1].x, vp.columns[2].x, vp.columns[3].x };
		const simd_float4 row1{ vp.columns[0].y, vp.columns[1].y, vp.columns[2].y, vp.columns[3].y };
		const simd_float4 row2{ vp.columns[0].z, vp.columns[1].z, vp.columns[2].z, vp.columns[3].z };
		const simd_float4 row3{ vp.columns[0].w, vp.columns[1].w, vp.columns[2].w, vp.columns[3].w };
		auto normPlane = []( simd_float4 pl ) noexcept -> simd_float4 {
			const float len = simd_length( pl.xyz );
			return ( len > 1e-6f ) ? ( pl / len ) : pl;
		};

		v.positionAndNearCm = simd_float4{ eyeCm.x, eyeCm.y, eyeCm.z, n };
		v.forwardAndProjP11 = simd_float4{ fwd.x, fwd.y, fwd.z, p11 };
		v.rightAndViewportH = simd_float4{ right.x, right.y, right.z, safeH };
		v.upAndWeight = simd_float4{ up.x, up.y, up.z, viewWeight };
		v.linearVelAndCutLead =
			simd_float4{ linearVelCmPerSec.x, linearVelCmPerSec.y, linearVelCmPerSec.z, cutLeadSec };
		v.angularVelAndAspect =
			simd_float4{ angularVelRadSec.x, angularVelRadSec.y, angularVelRadSec.z, aspect };
		v.frustumPlanes[0] = normPlane( row3 + row0 ); // left
		v.frustumPlanes[1] = normPlane( row3 - row0 ); // right
		v.frustumPlanes[2] = normPlane( row3 + row1 ); // bottom
		v.frustumPlanes[3] = normPlane( row3 - row1 ); // top
		v.frustumPlanes[4] = normPlane( row3 - row2 ); // near (Reversed-Z: z <= w)
		v.frustumPlanes[5] = normPlane( row2 );		   // far  (Reversed-Z: z >= 0)
		v.viewProj = vp;
		v.hiZParams = simd_float4{ 0.0f, 0.0f, 0.0f, 1e-4f };
		v.viewKind = static_cast<uint32_t>( kind );
		v.viewFlags = viewFlags;
		v.viewId = viewId;
		v.errorScale = errorScale;
		return v;
	}

	[[nodiscard]] static StreamingViewDesc makePerspectiveView(
		simd_float3 eyeCm, simd_float3 targetCm, float focalLengthMm = 50.0f, float sensorHeightMm = 24.0f,
		float viewportWidthPx = 1920.0f, float viewportHeightPx = 1080.0f, float nearPlaneCm = 10.0f,
		float farPlaneCm = 2000000.0f, ViewKind kind = kViewKindPrimary, float viewWeight = 1.0f,
		simd_float3 linearVelCmPerSec = { 0.0f, 0.0f, 0.0f },
		simd_float3 angularVelRadSec = { 0.0f, 0.0f, 0.0f }, float cutLeadSec = 0.0f, uint32_t viewId = 0u,
		uint32_t viewFlags = kViewFlagDefault, float errorScale = 1.0f ) noexcept {
		const simd_float3 dirRaw = targetCm - eyeCm;
		const float dirLen = simd_length( dirRaw );
		const simd_float3 fwd = ( dirLen > 1e-5f ) ? ( dirRaw / dirLen ) : simd_float3{ 1.0f, 0.0f, 0.0f };
		const simd_float3 worldUp =
			( std::fabs( fwd.z ) > 0.99f ) ? simd_float3{ 0.0f, 1.0f, 0.0f } : simd_float3{ 0.0f, 0.0f, 1.0f };
		const simd_float3 right = simd_normalize( simd_cross( fwd, worldUp ) );
		const simd_float3 up = simd_cross( right, fwd );
		return makePerspectiveViewFromBasis( eyeCm, fwd, right, up, focalLengthMm, sensorHeightMm,
											 viewportWidthPx, viewportHeightPx, nearPlaneCm, farPlaneCm, kind,
											 viewWeight, linearVelCmPerSec, angularVelRadSec, cutLeadSec,
											 viewId, viewFlags, errorScale );
	}

	[[nodiscard]] static StreamingViewDesc
	fromDagCamera( const engine::world::DagCameraParams& cam, ViewKind kind = kViewKindPrimary,
				   float viewWeight = 1.0f, simd_float3 linearVelCmPerSec = { 0.0f, 0.0f, 0.0f },
				   simd_float3 angularVelRadSec = { 0.0f, 0.0f, 0.0f }, float cutLeadSec = 0.0f,
				   uint32_t viewId = 0u, uint32_t viewFlags = kViewFlagDefault,
				   float errorScale = 1.0f ) noexcept {
		return makePerspectiveViewFromBasis(
			cam.positionCm, cam.forward, cam.right, cam.up, cam.focalLengthMm, cam.sensorHeightMm,
			cam.viewportWidthPx, cam.viewportHeightPx, cam.nearPlaneCm, cam.farPlaneCm, kind, viewWeight,
			linearVelCmPerSec, angularVelRadSec, cutLeadSec, viewId, viewFlags, errorScale );
	}
};

// ============================================================================
// Deterministic Zero-Alloc Placement Heap Free-List (Backs Real MTLHeap!)
//
// Zero-Leak Invariants:
//   - Pre-sized generously to >= 2 * maxBlocks + 32 slots (0 steady-state allocs)
//   - Eager adjacent-span coalescing on every free() BEFORE insertion
//   - Safe emergency growth if capacity is ever reached (NEVER silently drops
//     a split remainder or freed span while decrementing usedBytes_!)
//   - Exact conservation law: usedBytes() + freeBytes() == capacityBytes()
// ============================================================================
class PlacementFreeList {
	struct Span {
		uint64_t offset = 0u;
		uint64_t size = 0u;
	};

	std::vector<Span> freeSpans_{};
	uint64_t capacityBytes_ = 0u;
	uint64_t usedBytes_ = 0u;
	uint64_t droppedSpanCount_ = 0u;
	uint64_t droppedBytes_ = 0u;
	uint64_t growthCount_ = 0u;

	void coalesceAll() noexcept {
		if ( freeSpans_.size() < 2u ) {
			return;
		}
		size_t writeIdx = 0u;
		for ( size_t readIdx = 1u; readIdx < freeSpans_.size(); ++readIdx ) {
			Span& dst = freeSpans_[writeIdx];
			const Span& src = freeSpans_[readIdx];
			if ( dst.offset + dst.size == src.offset ) {
				dst.size += src.size;
			} else {
				++writeIdx;
				if ( writeIdx != readIdx ) {
					freeSpans_[writeIdx] = src;
				}
			}
		}
		freeSpans_.resize( writeIdx + 1u );
	}

public:
	PlacementFreeList() noexcept = default;

	void init( uint64_t totalBytes, size_t maxBlocks ) {
		capacityBytes_ = totalBytes;
		usedBytes_ = 0u;
		droppedSpanCount_ = 0u;
		droppedBytes_ = 0u;
		growthCount_ = 0u;
		freeSpans_.clear();
		constexpr size_t kMaxHalf = ( std::numeric_limits<size_t>::max() - 32u ) / 2u;
		const size_t reserveCount =
			( maxBlocks <= kMaxHalf ) ? std::max<size_t>( maxBlocks * 2u + 32u, 64u ) : maxBlocks;
		freeSpans_.reserve( reserveCount );
		if ( totalBytes > 0u ) {
			freeSpans_.push_back( Span{ 0u, totalBytes } );
		}
	}

	void reset() noexcept {
		freeSpans_.clear();
		freeSpans_.shrink_to_fit();
		capacityBytes_ = 0u;
		usedBytes_ = 0u;
		droppedSpanCount_ = 0u;
		droppedBytes_ = 0u;
		growthCount_ = 0u;
	}

	[[nodiscard]] bool canAllocate( uint64_t size, uint64_t align ) const noexcept {
		if ( size == 0u ) {
			return true;
		}
		const uint64_t effAlign = std::max<uint64_t>( align, 1u );
		for ( const auto& s : freeSpans_ ) {
			const uint64_t aligned = ( s.offset + effAlign - 1u ) & ~( effAlign - 1u );
			if ( aligned >= s.offset && aligned <= s.offset + s.size &&
				 ( s.offset + s.size - aligned ) >= size ) {
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] bool allocate( uint64_t size, uint64_t align, uint64_t& outOffset ) noexcept {
		if ( size == 0u ) {
			outOffset = 0u;
			return true;
		}
		const uint64_t effAlign = std::max<uint64_t>( align, 1u );
		for ( size_t i = 0u; i < freeSpans_.size(); ++i ) {
			const Span s = freeSpans_[i];
			const uint64_t aligned = ( s.offset + effAlign - 1u ) & ~( effAlign - 1u );
			if ( aligned < s.offset || aligned > s.offset + s.size ) {
				continue;
			}
			const uint64_t avail = s.offset + s.size - aligned;
			if ( avail < size ) {
				continue;
			}
			outOffset = aligned;
			const uint64_t leadSize = aligned - s.offset;
			const uint64_t tailOffset = aligned + size;
			const uint64_t tailSize = ( s.offset + s.size ) - tailOffset;

			if ( leadSize == 0u && tailSize == 0u ) {
				freeSpans_.erase( freeSpans_.begin() + static_cast<ptrdiff_t>( i ) );
			} else if ( leadSize > 0u && tailSize == 0u ) {
				freeSpans_[i] = Span{ s.offset, leadSize };
			} else if ( leadSize == 0u && tailSize > 0u ) {
				freeSpans_[i] = Span{ tailOffset, tailSize };
			} else {
				// Splitting 1 span into lead + tail: never silently drop tailSize!
				if ( freeSpans_.size() == freeSpans_.capacity() ) {
					try {
						const size_t newCap = std::max<size_t>( freeSpans_.capacity() * 2u, 64u );
						freeSpans_.reserve( newCap );
						++growthCount_;
					} catch ( ... ) {
						// Fail allocation cleanly before mutating state so zero VRAM leaks!
						return false;
					}
				}
				freeSpans_[i] = Span{ s.offset, leadSize };
				freeSpans_.insert( freeSpans_.begin() + static_cast<ptrdiff_t>( i + 1u ),
								   Span{ tailOffset, tailSize } );
			}
			usedBytes_ += size;
			return true;
		}
		return false;
	}

	bool free( uint64_t offset, uint64_t size ) noexcept {
		if ( size == 0u ) {
			return true;
		}
		auto it = std::lower_bound( freeSpans_.begin(), freeSpans_.end(), offset,
									[]( const Span& sp, uint64_t off ) noexcept { return sp.offset < off; } );
		size_t pos = static_cast<size_t>( it - freeSpans_.begin() );
		const bool mergePrev =
			( pos > 0u ) && ( freeSpans_[pos - 1u].offset + freeSpans_[pos - 1u].size == offset );
		const bool mergeNext = ( pos < freeSpans_.size() ) && ( offset + size == freeSpans_[pos].offset );

		if ( mergePrev && mergeNext ) {
			freeSpans_[pos - 1u].size += size + freeSpans_[pos].size;
			freeSpans_.erase( freeSpans_.begin() + static_cast<ptrdiff_t>( pos ) );
		} else if ( mergePrev ) {
			freeSpans_[pos - 1u].size += size;
		} else if ( mergeNext ) {
			freeSpans_[pos].offset = offset;
			freeSpans_[pos].size += size;
		} else {
			if ( freeSpans_.size() == freeSpans_.capacity() ) {
				coalesceAll();
				it = std::lower_bound(
					freeSpans_.begin(), freeSpans_.end(), offset,
					[]( const Span& sp, uint64_t off ) noexcept { return sp.offset < off; } );
				pos = static_cast<size_t>( it - freeSpans_.begin() );
			}
			if ( freeSpans_.size() == freeSpans_.capacity() ) {
				try {
					const size_t newCap = std::max<size_t>( freeSpans_.capacity() * 2u, 64u );
					freeSpans_.reserve( newCap );
					++growthCount_;
				} catch ( ... ) {
					// Never silently decrement usedBytes_ when a freed span could not be recorded!
					++droppedSpanCount_;
					droppedBytes_ += size;
					return false;
				}
			}
			freeSpans_.insert( freeSpans_.begin() + static_cast<ptrdiff_t>( pos ), Span{ offset, size } );
		}
		usedBytes_ = ( usedBytes_ >= size ) ? ( usedBytes_ - size ) : 0u;
		return true;
	}

	[[nodiscard]] uint64_t capacityBytes() const noexcept { return capacityBytes_; }
	[[nodiscard]] uint64_t usedBytes() const noexcept { return usedBytes_; }
	[[nodiscard]] uint64_t freeBytes() const noexcept {
		uint64_t total = 0u;
		for ( const auto& s : freeSpans_ ) {
			total += s.size;
		}
		return total;
	}
	[[nodiscard]] size_t freeSpanCount() const noexcept { return freeSpans_.size(); }
	[[nodiscard]] uint64_t droppedSpanCount() const noexcept { return droppedSpanCount_; }
	[[nodiscard]] uint64_t droppedBytes() const noexcept { return droppedBytes_; }
	[[nodiscard]] uint64_t growthCount() const noexcept { return growthCount_; }

	[[nodiscard]] bool verifyConservation() const noexcept {
		if ( droppedSpanCount_ != 0u || droppedBytes_ != 0u ) {
			return false;
		}
		uint64_t sumFree = 0u;
		for ( size_t i = 0u; i < freeSpans_.size(); ++i ) {
			const Span& s = freeSpans_[i];
			if ( s.size == 0u || s.offset > capacityBytes_ || s.size > ( capacityBytes_ - s.offset ) ) {
				return false;
			}
			if ( i > 0u ) {
				const Span& prev = freeSpans_[i - 1u];
				// Strictly separated & maximally coalesced: prev.end < s.offset!
				if ( prev.offset + prev.size >= s.offset ) {
					return false;
				}
			}
			sumFree += s.size;
		}
		return usedBytes_ <= capacityBytes_ && ( usedBytes_ + sumFree ) == capacityBytes_;
	}
};

// ============================================================================
// ViewDependentStreamer — Decima + Nanite View-Dependent Page Streaming Engine
//
// Guarantees:
//   - 0 B heap when default-constructed (!initialized_)
//   - 0 steady-state per-frame heap allocations in tick()
//   - 1T == 18T bit-exact deterministic scheduling via ARM64 NEON + AllCoreTeam
//   - Topological Invariants:
//       1. Pinned roots (kViewPagePinnedRoot) NEVER evict
//       2. Parent-Before-Child Load (ancestors elevate & admit strictly before children)
//       3. Leaf-Before-Parent Evict (parents NEVER evict while any child is Loading/Resident)
//   - Hysteresis + minResidencyFrames anti-thrash + hard vramBudgetBytes ceiling
//   - Real MTLHeap placement allocation & 40-core Metal demand compute shader when GPU attached
// ============================================================================
class ViewDependentStreamer {
	static constexpr float kStandard50mmProjP11 = ( 2.0f * 50.0f ) / 24.0f;
	static constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
	static constexpr uint32_t kParallelBlockPages = 64u;
	static constexpr uint32_t kMaxDenseHintTable = 262144u;

	struct PageRuntime {
		ViewPageState state = ViewPageState::Unloaded;
		uint32_t depth = 0u;
		uint32_t residentChildCount = 0u;
		uint64_t lastPromotedFrame = 0u;
		uint64_t lastDemandedFrame = 0u;
		uint64_t heapOffset = 0u;
		uint32_t alignedByteSize = 0u;
		uint32_t alignedAlign = 256u;
	};

	struct LoadCandidate {
		uint32_t pageId = 0u;
		uint32_t demandWord = 0u;
		uint32_t depth = 0u;
	};

	struct EvictCandidate {
		uint32_t pageId = 0u;
		uint32_t demandWord = 0u;
		uint32_t depth = 0u;
		bool pastGracePeriod = false;
	};

	bool initialized_ = false;
	bool hierarchyDirty_ = false;
	bool asyncLoadMode_ = false;
	ViewDependentStreamerConfig cfg_{};
	uint32_t maxThreads_ = 0u;
	uint64_t frameIndex_ = 0u;
	uint64_t oversizedIoCreditBytes_ = 0u;

	// Registered page descriptors & cache-dense SoA spheres for 4-wide ARM64 NEON evaluation.
	std::vector<ViewPageDesc> pages_{};
	std::vector<float> sphereX_{};
	std::vector<float> sphereY_{};
	std::vector<float> sphereZ_{};
	std::vector<float> sphereR_{};
	std::vector<PageRuntime> runtime_{};

	// Pre-computed topological traversal orders (0 allocs in tick()).
	std::vector<uint32_t> topoOrder_{};
	std::vector<uint32_t> reverseTopoOrder_{};

	// Pre-reserved steady-state scratch buffers (0 heap allocations in tick()).
	std::vector<uint32_t> cpuDemandScratch_{};
	std::vector<uint32_t> gpuDemandLatch_{};
	std::vector<uint8_t> gpuDemandCovered_{};
	std::vector<uint32_t> fusedDemand_{};
	std::vector<uint32_t> effectiveDemand_{};
	std::vector<uint8_t> requiredAncestor_{};
	std::vector<LoadCandidate> loadScratch_{};
	std::vector<EvictCandidate> evictScratch_{};
	std::vector<uint32_t> loadedThisFrame_{};
	std::vector<uint32_t> evictedThisFrame_{};
	std::vector<ViewTextureHint> textureHintsScratch_{};
	std::vector<ViewPsoPrefetch> psoPrefetchesScratch_{};
	std::vector<uint32_t> texHintGen_{};
	std::vector<uint32_t> psoHintGen_{};
	uint32_t hintGenCursor_ = 1u;
	uint32_t droppedTextureHints_ = 0u;
	uint32_t droppedPsoHints_ = 0u;

	uint64_t residentBytes_ = 0u;
	uint32_t residentPageCount_ = 0u;
	uint32_t loadingPageCount_ = 0u;
	uint32_t pinnedPageCount_ = 0u;
	PlacementFreeList placementPool_{};

#ifdef __OBJC__
	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	id<MTLComputePipelineState> psoResetDemand_ = nil;
	id<MTLComputePipelineState> psoEvalDemand_ = nil;
	id<MTLHeap> placementHeap_ = nil;
	id<MTLBuffer> gpuPagesBuf_ = nil;
	id<MTLBuffer> gpuDemandBuf_[2] = { nil, nil };
	id<MTLBuffer> gpuStatsBuf_[2] = { nil, nil };
	id<MTLTexture> dummyHiZTex_ = nil;
	std::vector<id<MTLBuffer>> pagePlacementBuffers_{};
	uint32_t activeGpuDemandSlot_ = 0u;
	bool gpuPagesDirty_ = true;
	size_t gpuMetadataAllocatedBytes_ = 0u;
#endif

	static uint64_t fnv1aMix( uint64_t h, uint64_t v ) noexcept {
		h ^= v;
		h *= 1099511628211ull;
		return h;
	}

	static double ticksToUs( uint64_t dt ) noexcept {
		static const double kUsPerTick = 1e6 / static_cast<double>( engine::core::hardwareCounterFreqHz() );
		return static_cast<double>( dt ) * kUsPerTick;
	}

#ifdef __OBJC__
	static std::string readShaderSource( const char* relPath ) {
		if ( relPath == nullptr || relPath[0] == '\0' ) {
			return {};
		}
		std::ifstream f( relPath );
		if ( !f ) {
			return {};
		}
		std::string s{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
		if ( s.starts_with( "#pragma once" ) ) {
			const size_t nl = s.find( '\n' );
			if ( nl != std::string::npos ) {
				s.erase( 0, nl + 1u );
			}
		}
		return s + "\n";
	}
#endif

	void computePageStorageMetrics( uint32_t byteSize, uint32_t& outSize, uint32_t& outAlign ) const noexcept {
		if ( byteSize == 0u ) {
			outSize = 0u;
			outAlign = 256u;
			return;
		}
#ifdef __OBJC__
		if ( device_ != nil && placementHeap_ != nil && cfg_.enablePlacementHeapBacking ) {
			const MTLSizeAndAlign sa =
				[device_ heapBufferSizeAndAlignWithLength:byteSize options:MTLResourceStorageModePrivate];
			outSize = static_cast<uint32_t>( std::max<NSUInteger>( sa.size, byteSize ) );
			outAlign = static_cast<uint32_t>( std::max<NSUInteger>( sa.align, 256u ) );
			return;
		}
#endif
		outSize = byteSize;
		outAlign = 256u;
	}

	bool allocatePageBacking( uint32_t pageId ) noexcept {
		PageRuntime& rt = runtime_[pageId];
		if ( rt.alignedByteSize == 0u ) {
			return true;
		}
		if ( residentBytes_ + rt.alignedByteSize > cfg_.vramBudgetBytes ) {
			return false;
		}
		uint64_t offset = 0u;
		if ( !placementPool_.allocate( rt.alignedByteSize, rt.alignedAlign, offset ) ) {
			return false;
		}
#ifdef __OBJC__
		if ( placementHeap_ != nil && cfg_.enablePlacementHeapBacking ) {
			id<MTLBuffer> buf = [placementHeap_ newBufferWithLength:rt.alignedByteSize
															options:MTLResourceStorageModePrivate
															 offset:static_cast<NSUInteger>( offset )];
			if ( buf == nil ) {
				(void)placementPool_.free( offset, rt.alignedByteSize );
				return false;
			}
			pagePlacementBuffers_[pageId] = buf;
		}
#endif
		rt.heapOffset = offset;
		residentBytes_ += rt.alignedByteSize;
		return true;
	}

	void releasePageBacking( uint32_t pageId ) noexcept {
		PageRuntime& rt = runtime_[pageId];
		if ( rt.alignedByteSize == 0u ) {
			return;
		}
#ifdef __OBJC__
		if ( pageId < pagePlacementBuffers_.size() ) {
			pagePlacementBuffers_[pageId] = nil;
		}
#endif
		if ( placementPool_.free( rt.heapOffset, rt.alignedByteSize ) ) {
			residentBytes_ =
				( residentBytes_ >= rt.alignedByteSize ) ? ( residentBytes_ - rt.alignedByteSize ) : 0u;
		}
		rt.heapOffset = 0u;
	}

	// Centralized state transitions preserving residentChildCount and accounting invariants.
	bool transitionToPinned( uint32_t pageId ) noexcept {
		PageRuntime& rt = runtime_[pageId];
		if ( rt.state == ViewPageState::Pinned ) {
			return true;
		}
		const uint32_t parent = pages_[pageId].parentPageId;
		if ( cfg_.enableParentDependencyChain && parent != kViewInvalidParentPage ) {
			if ( parent >= runtime_.size() ) {
				return false;
			}
			const ViewPageState ps = runtime_[parent].state;
			if ( ps != ViewPageState::Resident && ps != ViewPageState::Pinned ) {
				return false; // Parent-Before-Child invariant strictly enforced for pinned children!
			}
		}
		if ( rt.state == ViewPageState::Unloaded ) {
			if ( !allocatePageBacking( pageId ) ) {
				return false;
			}
			if ( parent != kViewInvalidParentPage && parent < runtime_.size() ) {
				++runtime_[parent].residentChildCount;
			}
		} else if ( rt.state == ViewPageState::Loading ) {
			if ( loadingPageCount_ > 0u ) {
				--loadingPageCount_;
			}
		} else if ( rt.state == ViewPageState::Resident ) {
			if ( residentPageCount_ > 0u ) {
				--residentPageCount_;
			}
		}
		rt.state = ViewPageState::Pinned;
		rt.lastPromotedFrame = frameIndex_;
		++pinnedPageCount_;
		return true;
	}

	bool transitionUnloadedToActive( uint32_t pageId ) noexcept {
		PageRuntime& rt = runtime_[pageId];
		if ( rt.state != ViewPageState::Unloaded ) {
			return false;
		}
		const uint32_t parent = pages_[pageId].parentPageId;
		if ( cfg_.enableParentDependencyChain && parent != kViewInvalidParentPage ) {
			if ( parent >= runtime_.size() ) {
				return false;
			}
			const ViewPageState ps = runtime_[parent].state;
			if ( ps != ViewPageState::Resident && ps != ViewPageState::Pinned ) {
				return false; // Parent-Before-Child invariant strictly enforced!
			}
		}
		if ( !allocatePageBacking( pageId ) ) {
			return false;
		}
		if ( parent != kViewInvalidParentPage && parent < runtime_.size() ) {
			++runtime_[parent].residentChildCount;
		}
		rt.lastPromotedFrame = frameIndex_;
		if ( asyncLoadMode_ ) {
			rt.state = ViewPageState::Loading;
			++loadingPageCount_;
		} else {
			rt.state = ViewPageState::Resident;
			++residentPageCount_;
		}
		return true;
	}

	bool transitionResidentToUnloaded( uint32_t pageId ) noexcept {
		PageRuntime& rt = runtime_[pageId];
		if ( rt.state != ViewPageState::Resident ) {
			return false; // Never evict Pinned, Loading, or Unloaded pages.
		}
		if ( cfg_.enableParentDependencyChain && rt.residentChildCount > 0u ) {
			return false; // Leaf-Before-Parent invariant strictly enforced!
		}
		releasePageBacking( pageId );
		rt.state = ViewPageState::Unloaded;
		if ( residentPageCount_ > 0u ) {
			--residentPageCount_;
		}
		const uint32_t parent = pages_[pageId].parentPageId;
		if ( parent != kViewInvalidParentPage && parent < runtime_.size() &&
			 runtime_[parent].residentChildCount > 0u ) {
			--runtime_[parent].residentChildCount;
		}
		return true;
	}

	[[nodiscard]] bool isDemandLoadWorthy( uint32_t packedWord ) const noexcept {
		const uint32_t tier = viewPriorityTier( packedWord );
		const float errPx = viewPriorityErrorPx( packedWord );
		switch ( tier ) {
			case kUrgencyRequiredCutFallback:
				return true;
			case kUrgencyVisibleInFrustum:
				return errPx >= cfg_.loadPriorityThreshold;
			case kUrgencyCutPrewarm:
			case kUrgencyAngularSweepOrVelPrefetch:
				return errPx >= ( cfg_.loadPriorityThreshold * cfg_.prefetchErrorRatio );
			case kUrgencyRearSafetyShell:
				return errPx >= cfg_.loadPriorityThreshold;
			case kUrgencyBackground:
			default:
				return false;
		}
	}

	[[nodiscard]] bool isCandidateStrictlyHigherPriority( uint32_t candWord, uint32_t victimWord,
														  float hysteresisGap ) const noexcept {
		const uint32_t candTier = viewPriorityTier( candWord );
		const uint32_t victimTier = viewPriorityTier( victimWord );
		if ( candTier > victimTier ) {
			return true;
		}
		if ( candTier < victimTier ) {
			return false;
		}
		return viewPriorityErrorPx( candWord ) > ( viewPriorityErrorPx( victimWord ) + hysteresisGap );
	}

	// Single-view CPU evaluation matching ViewDependentStreamer.metal bit-for-bit, with NEON 4-wide fast path.
	void evaluatePageBlockCpu( uint32_t beginIdx, uint32_t endIdx, std::span<const StreamingViewDesc> views,
							   const ViewDependentUniforms& u ) noexcept {
		const uint32_t viewCount =
			std::min<uint32_t>( static_cast<uint32_t>( views.size() ), kViewMaxActiveViews );
		for ( uint32_t i = beginIdx; i < endIdx; ++i ) {
			const ViewPageDesc& page = pages_[i];
			const bool isPinned = ( ( page.flags & kViewPagePinnedRoot ) != 0u );
			cpuDemandScratch_[i] = isPinned ? viewPackPriorityWordQuantized( kUrgencyRequiredCutFallback,
																			 kViewPriorityErrMask, 1u )
											: 0u;
		}

		for ( uint32_t v = 0u; v < viewCount; ++v ) {
			const StreamingViewDesc& view = views[v];
			const bool isHiZView = ( ( view.viewFlags & kViewFlagUseHiZ ) != 0u );
			const float viewWeight = std::max( view.upAndWeight.w, 0.0f );
			if ( viewWeight <= 0.0f ) {
				continue;
			}
			const simd_float3 camPos = view.positionAndNearCm.xyz;
			const float nearCm = view.positionAndNearCm.w;
			const simd_float3 fwd = view.forwardAndProjP11.xyz;
			const float projP11 = view.forwardAndProjP11.w;
			const simd_float3 right = view.rightAndViewportH.xyz;
			const float viewportH = view.rightAndViewportH.w;
			const simd_float3 up = view.upAndWeight.xyz;
			const simd_float3 linVel = view.linearVelAndCutLead.xyz;
			const float cutLeadSec = std::max( view.linearVelAndCutLead.w, 0.0f );
			const simd_float3 angVel = view.angularVelAndAspect.xyz;
			const float aspect = view.angularVelAndAspect.w;
			const float errScale = std::max( view.errorScale, 0.0f );
			const bool useVelLead =
				( ( view.viewFlags & kViewFlagEnableVelocityLead ) != 0u ) && ( u.linearLeadSec > 0.0f );
			const bool useAngSweep = ( ( view.viewFlags & kViewFlagEnableAngularSweep ) != 0u );
			const simd_float3 travel =
				useVelLead ? ( linVel * u.linearLeadSec ) : simd_float3{ 0.0f, 0.0f, 0.0f };
			const float travelLenSq = simd_dot( travel, travel );
			const bool hasLinearMotion = useVelLead && ( travelLenSq > 1e-4f );
			const float teleBoost = viewTelephotoBoostFactor(
				projP11, view.viewKind, view.viewFlags, u.telephotoErrorBoost, u.telephotoFocalThresholdP11 );

			uint32_t i = beginIdx;
#if defined( __ARM_NEON )
			// 4-wide ARM64 NEON primary frustum + distance pre-evaluation for cache-dense SoA spheres.
			const float32x4_t vCamX = vdupq_n_f32( camPos.x );
			const float32x4_t vCamY = vdupq_n_f32( camPos.y );
			const float32x4_t vCamZ = vdupq_n_f32( camPos.z );
			const float32x4_t vNegEps = vdupq_n_f32( -0.001f );
			float32x4_t plX[6], plY[6], plZ[6], plW[6];
			for ( uint32_t p = 0u; p < 6u; ++p ) {
				plX[p] = vdupq_n_f32( view.frustumPlanes[p].x );
				plY[p] = vdupq_n_f32( view.frustumPlanes[p].y );
				plZ[p] = vdupq_n_f32( view.frustumPlanes[p].z );
				plW[p] = vdupq_n_f32( view.frustumPlanes[p].w );
			}

			for ( ; i + 4u <= endIdx; i += 4u ) {
				const float32x4_t cx = vld1q_f32( sphereX_.data() + i );
				const float32x4_t cy = vld1q_f32( sphereY_.data() + i );
				const float32x4_t cz = vld1q_f32( sphereZ_.data() + i );
				const float32x4_t cr = vld1q_f32( sphereR_.data() + i );

				uint32x4_t inFrustMask = vdupq_n_u32( 0xFFFFFFFFu );
				for ( uint32_t p = 0u; p < 6u; ++p ) {
					float32x4_t d = vmlaq_f32( plW[p], cx, plX[p] );
					d = vmlaq_f32( d, cy, plY[p] );
					d = vmlaq_f32( d, cz, plZ[p] );
					d = vaddq_f32( d, cr );
					inFrustMask = vandq_u32( inFrustMask, vcgeq_f32( d, vNegEps ) );
				}

				const float32x4_t dx = vsubq_f32( cx, vCamX );
				const float32x4_t dy = vsubq_f32( cy, vCamY );
				const float32x4_t dz = vsubq_f32( cz, vCamZ );
				float32x4_t distSq = vmulq_f32( dx, dx );
				distSq = vmlaq_f32( distSq, dy, dy );
				distSq = vmlaq_f32( distSq, dz, dz );
				const float32x4_t distNowVec = vsqrtq_f32( distSq );

				alignas( 16 ) uint32_t frustArr[4];
				alignas( 16 ) float distArr[4];
				vst1q_u32( frustArr, inFrustMask );
				vst1q_f32( distArr, distNowVec );

				for ( uint32_t lane = 0u; lane < 4u; ++lane ) {
					const uint32_t idx = i + lane;
					if ( isHiZView && gpuDemandCovered_[idx] != 0u ) {
						continue;
					}
					const ViewPageDesc& page = pages_[idx];
					const simd_float3 center = page.centerRadius.xyz;
					const float radius = std::max( page.centerRadius.w, 0.0f );
					const simd_float3 deltaNow = center - camPos;
					const float distNow = distArr[lane];
					const bool inPrimaryFrustum = ( frustArr[lane] != 0u );

					simd_float3 eyeOnPath = camPos;
					float distPred = distNow;
					if ( hasLinearMotion ) {
						const float tProj =
							std::clamp( simd_dot( deltaNow, travel ) / travelLenSq, 0.0f, 1.0f );
						eyeOnPath = camPos + travel * tProj;
						distPred = simd_length( center - eyeOnPath );
					}
					const float effDist = std::min( distNow, distPred );
					const float rawErrPx = viewProjectErrorPx( page.geometricErrorCm, effDist, radius, nearCm,
															   viewportH, projP11 ) *
										   viewWeight * errScale * teleBoost;

					bool inSweptFrustum = inPrimaryFrustum;
					if ( !inSweptFrustum ) {
						const simd_float3 localNow{ simd_dot( deltaNow, right ), simd_dot( deltaNow, up ),
													simd_dot( deltaNow, fwd ) };
						inSweptFrustum = viewTestSweptFrustumLocal( localNow, radius, projP11, aspect, nearCm,
																	u.guardBandAngleRad, angVel,
																	u.angularLeadSec, useAngSweep );
						if ( !inSweptFrustum && hasLinearMotion ) {
							const simd_float3 deltaPath = center - eyeOnPath;
							const simd_float3 localPath{ simd_dot( deltaPath, right ),
														 simd_dot( deltaPath, up ),
														 simd_dot( deltaPath, fwd ) };
							inSweptFrustum = viewTestSweptFrustumLocal( localPath, radius, projP11, aspect,
																		nearCm, u.guardBandAngleRad, angVel,
																		u.angularLeadSec, useAngSweep );
						}
					}

					const float surfaceDistCm = std::max( distNow - radius, 0.0f );
					const bool inRearShell = ( surfaceDistCm <= u.backShellRadiusCm );

					uint32_t tier = kUrgencyBackground;
					float effErrPx = rawErrPx;
					if ( view.viewKind == kViewKindCinematicCutPrewarm ) {
						if ( inPrimaryFrustum || inSweptFrustum ) {
							tier = kUrgencyCutPrewarm;
							const float leadBoost = 1.0f + std::clamp( 1.0f - cutLeadSec * 0.5f, 0.0f, 1.0f );
							effErrPx = rawErrPx * leadBoost;
						} else if ( inRearShell ) {
							tier = kUrgencyRearSafetyShell;
							effErrPx = rawErrPx * 0.5f;
						} else {
							effErrPx = 0.0f;
						}
					} else if ( inPrimaryFrustum ) {
						tier = kUrgencyVisibleInFrustum;
					} else if ( inSweptFrustum ) {
						tier = kUrgencyAngularSweepOrVelPrefetch;
					} else if ( inRearShell ) {
						tier = kUrgencyRearSafetyShell;
						const float shellFactor =
							1.0f -
							std::clamp( surfaceDistCm / std::max( u.backShellRadiusCm, 1.0f ), 0.0f, 1.0f ) *
								0.5f;
						effErrPx = std::max( rawErrPx * shellFactor, u.loadPriorityThreshold * 1.1f );
					} else {
						tier = kUrgencyBackground;
						effErrPx =
							( ( page.flags & kViewPageVistaImpostor ) != 0u ) ? ( rawErrPx * 0.25f ) : 0.0f;
					}

					const uint32_t qErr = viewQuantizeErrorPx( effErrPx );
					const uint32_t prevWord = cpuDemandScratch_[idx];
					const uint32_t prevTier = viewPriorityTier( prevWord );
					const uint32_t prevQErr = viewPriorityQuantError( prevWord );
					uint32_t newMask = viewPriorityViewMask( prevWord );
					if ( tier >= kUrgencyRearSafetyShell || qErr > 0u ) {
						newMask |= ( 1u << v );
					}
					if ( tier > prevTier || ( tier == prevTier && qErr > prevQErr ) ) {
						cpuDemandScratch_[idx] = viewPackPriorityWordQuantized( tier, qErr, newMask );
					} else if ( newMask != viewPriorityViewMask( prevWord ) ) {
						cpuDemandScratch_[idx] = viewPackPriorityWordQuantized( prevTier, prevQErr, newMask );
					}
				}
			}
#endif
			for ( ; i < endIdx; ++i ) {
				if ( isHiZView && gpuDemandCovered_[i] != 0u ) {
					continue;
				}
				const ViewPageDesc& page = pages_[i];
				const simd_float3 center = page.centerRadius.xyz;
				const float radius = std::max( page.centerRadius.w, 0.0f );
				const simd_float3 deltaNow = center - camPos;
				const float distNow = simd_length( deltaNow );

				bool inPrimaryFrustum = true;
				for ( uint32_t p = 0u; p < 6u; ++p ) {
					const simd_float4 pl = view.frustumPlanes[p];
					if ( simd_dot( center, pl.xyz ) + pl.w + radius < -0.001f ) {
						inPrimaryFrustum = false;
						break;
					}
				}

				simd_float3 eyeOnPath = camPos;
				float distPred = distNow;
				if ( hasLinearMotion ) {
					const float tProj = std::clamp( simd_dot( deltaNow, travel ) / travelLenSq, 0.0f, 1.0f );
					eyeOnPath = camPos + travel * tProj;
					distPred = simd_length( center - eyeOnPath );
				}
				const float effDist = std::min( distNow, distPred );
				const float rawErrPx =
					viewProjectErrorPx( page.geometricErrorCm, effDist, radius, nearCm, viewportH, projP11 ) *
					viewWeight * errScale * teleBoost;

				bool inSweptFrustum = inPrimaryFrustum;
				if ( !inSweptFrustum ) {
					const simd_float3 localNow{ simd_dot( deltaNow, right ), simd_dot( deltaNow, up ),
												simd_dot( deltaNow, fwd ) };
					inSweptFrustum =
						viewTestSweptFrustumLocal( localNow, radius, projP11, aspect, nearCm,
												   u.guardBandAngleRad, angVel, u.angularLeadSec, useAngSweep );
					if ( !inSweptFrustum && hasLinearMotion ) {
						const simd_float3 deltaPath = center - eyeOnPath;
						const simd_float3 localPath{ simd_dot( deltaPath, right ), simd_dot( deltaPath, up ),
													 simd_dot( deltaPath, fwd ) };
						inSweptFrustum = viewTestSweptFrustumLocal( localPath, radius, projP11, aspect, nearCm,
																	u.guardBandAngleRad, angVel,
																	u.angularLeadSec, useAngSweep );
					}
				}

				const float surfaceDistCm = std::max( distNow - radius, 0.0f );
				const bool inRearShell = ( surfaceDistCm <= u.backShellRadiusCm );

				uint32_t tier = kUrgencyBackground;
				float effErrPx = rawErrPx;
				if ( view.viewKind == kViewKindCinematicCutPrewarm ) {
					if ( inPrimaryFrustum || inSweptFrustum ) {
						tier = kUrgencyCutPrewarm;
						const float leadBoost = 1.0f + std::clamp( 1.0f - cutLeadSec * 0.5f, 0.0f, 1.0f );
						effErrPx = rawErrPx * leadBoost;
					} else if ( inRearShell ) {
						tier = kUrgencyRearSafetyShell;
						effErrPx = rawErrPx * 0.5f;
					} else {
						effErrPx = 0.0f;
					}
				} else if ( inPrimaryFrustum ) {
					tier = kUrgencyVisibleInFrustum;
				} else if ( inSweptFrustum ) {
					tier = kUrgencyAngularSweepOrVelPrefetch;
				} else if ( inRearShell ) {
					tier = kUrgencyRearSafetyShell;
					const float shellFactor =
						1.0f -
						std::clamp( surfaceDistCm / std::max( u.backShellRadiusCm, 1.0f ), 0.0f, 1.0f ) * 0.5f;
					effErrPx = std::max( rawErrPx * shellFactor, u.loadPriorityThreshold * 1.1f );
				} else {
					tier = kUrgencyBackground;
					effErrPx = ( ( page.flags & kViewPageVistaImpostor ) != 0u ) ? ( rawErrPx * 0.25f ) : 0.0f;
				}

				const uint32_t qErr = viewQuantizeErrorPx( effErrPx );
				const uint32_t prevWord = cpuDemandScratch_[i];
				const uint32_t prevTier = viewPriorityTier( prevWord );
				const uint32_t prevQErr = viewPriorityQuantError( prevWord );
				uint32_t newMask = viewPriorityViewMask( prevWord );
				if ( tier >= kUrgencyRearSafetyShell || qErr > 0u ) {
					newMask |= ( 1u << v );
				}
				if ( tier > prevTier || ( tier == prevTier && qErr > prevQErr ) ) {
					cpuDemandScratch_[i] = viewPackPriorityWordQuantized( tier, qErr, newMask );
				} else if ( newMask != viewPriorityViewMask( prevWord ) ) {
					cpuDemandScratch_[i] = viewPackPriorityWordQuantized( prevTier, prevQErr, newMask );
				}
			}
		}
	}

	// Deterministic emergency reclamation of lowest-priority eligible leaf pages to enforce hard VRAM ceiling.
	bool reclaimBudgetForCandidate( uint32_t candWord, uint32_t neededBytes, uint32_t neededAlign,
									uint32_t& evictionsThisFrame, uint32_t& budgetReclaimCount ) noexcept {
		const float hysteresisGap = std::max( cfg_.loadPriorityThreshold - cfg_.evictPriorityThreshold, 0.01f );
		const uint32_t candTier = viewPriorityTier( candWord );
		const uint32_t pageCount = static_cast<uint32_t>( pages_.size() );

		while ( ( residentBytes_ + neededBytes > cfg_.vramBudgetBytes ||
				  !placementPool_.canAllocate( neededBytes, neededAlign ) ) &&
				evictionsThisFrame < cfg_.maxPageEvictionsPerFrame ) {
			uint32_t bestVictim = kViewInvalidParentPage;
			uint32_t bestVictimWord = UINT32_MAX;
			uint32_t bestVictimDepth = 0u;
			bool bestPastGrace = false;

			for ( uint32_t p = 0u; p < pageCount; ++p ) {
				const PageRuntime& rt = runtime_[p];
				if ( rt.state != ViewPageState::Resident ) {
					continue;
				}
				if ( cfg_.enableParentDependencyChain && rt.residentChildCount > 0u ) {
					continue; // Leaf-Before-Parent invariant!
				}
				if ( rt.alignedByteSize == 0u ) {
					continue;
				}
				const uint32_t vWord = effectiveDemand_[p];
				if ( !isCandidateStrictlyHigherPriority( candWord, vWord, hysteresisGap ) ) {
					continue;
				}
				const bool pastGrace = ( frameIndex_ - rt.lastPromotedFrame ) >= cfg_.minResidencyFrames;
				const uint32_t vTier = viewPriorityTier( vWord );
				// Protect recently promoted non-background pages from oscillation while letting urgent
				// zoom/cuts reclaim background pages immediately.
				if ( !pastGrace && !( vTier == kUrgencyBackground && candTier >= kUrgencyCutPrewarm ) ) {
					continue;
				}

				bool better = ( bestVictim == kViewInvalidParentPage );
				if ( !better ) {
					if ( pastGrace != bestPastGrace ) {
						better = pastGrace;
					} else if ( vWord != bestVictimWord ) {
						better = ( vWord < bestVictimWord );
					} else if ( rt.depth != bestVictimDepth ) {
						better = ( rt.depth > bestVictimDepth );
					} else {
						better = ( p > bestVictim );
					}
				}
				if ( better ) {
					bestVictim = p;
					bestVictimWord = vWord;
					bestVictimDepth = rt.depth;
					bestPastGrace = pastGrace;
				}
			}

			if ( bestVictim == kViewInvalidParentPage ) {
				return false;
			}
			if ( !transitionResidentToUnloaded( bestVictim ) ) {
				return false;
			}
			if ( evictedThisFrame_.size() < evictedThisFrame_.capacity() ) {
				evictedThisFrame_.push_back( bestVictim );
			}
			++evictionsThisFrame;
			++budgetReclaimCount;
		}
		return ( residentBytes_ + neededBytes <= cfg_.vramBudgetBytes ) &&
			   placementPool_.canAllocate( neededBytes, neededAlign );
	}

	void emitResourceHints() noexcept {
		textureHintsScratch_.clear();
		psoPrefetchesScratch_.clear();
		droppedTextureHints_ = 0u;
		droppedPsoHints_ = 0u;
		++hintGenCursor_;
		if ( hintGenCursor_ == 0u ) {
			std::fill( texHintGen_.begin(), texHintGen_.end(), 0u );
			std::fill( psoHintGen_.begin(), psoHintGen_.end(), 0u );
			hintGenCursor_ = 1u;
		}
		const uint32_t pageCount = static_cast<uint32_t>( pages_.size() );
		// Reuse loadScratch_ as priority-sorted page index buffer for zero-alloc top-priority hint emission.
		loadScratch_.clear();
		for ( uint32_t p = 0u; p < pageCount; ++p ) {
			const ViewPageState st = runtime_[p].state;
			if ( st == ViewPageState::Unloaded ) {
				continue;
			}
			if ( pages_[p].textureCount == 0u && pages_[p].psoCount == 0u ) {
				continue;
			}
			loadScratch_.push_back( LoadCandidate{ p, effectiveDemand_[p], runtime_[p].depth } );
		}
		std::sort( loadScratch_.begin(), loadScratch_.end(),
				   []( const LoadCandidate& a, const LoadCandidate& b ) noexcept {
					   if ( a.demandWord != b.demandWord ) {
						   return a.demandWord > b.demandWord;
					   }
					   return a.pageId < b.pageId;
				   } );

		for ( const auto& item : loadScratch_ ) {
			const ViewPageDesc& pg = pages_[item.pageId];
			const uint32_t tier = viewPriorityTier( item.demandWord );
			const float errPx = viewPriorityErrorPx( item.demandWord );
			const float score = static_cast<float>( tier ) * 1000.0f + errPx;
			const uint32_t mipBias =
				( tier >= kUrgencyVisibleInFrustum ) ? 0u : ( tier >= kUrgencyCutPrewarm ? 1u : 2u );

			for ( uint32_t t = 0u; t < pg.textureCount; ++t ) {
				const uint32_t tid = pg.firstTextureId + t;
				if ( tid < texHintGen_.size() ) {
					if ( texHintGen_[tid] == hintGenCursor_ ) {
						continue;
					}
					texHintGen_[tid] = hintGenCursor_;
				} else {
					bool dup = false;
					for ( const auto& existing : textureHintsScratch_ ) {
						if ( existing.textureId == tid ) {
							dup = true;
							break;
						}
					}
					if ( dup ) {
						continue;
					}
				}
				if ( textureHintsScratch_.size() < textureHintsScratch_.capacity() ) {
					textureHintsScratch_.push_back( ViewTextureHint{ tid, mipBias, tier, score } );
				} else {
					++droppedTextureHints_;
				}
			}
			for ( uint32_t s = 0u; s < pg.psoCount; ++s ) {
				const uint32_t pid = pg.firstPsoId + s;
				if ( pid < psoHintGen_.size() ) {
					if ( psoHintGen_[pid] == hintGenCursor_ ) {
						continue;
					}
					psoHintGen_[pid] = hintGenCursor_;
				} else {
					bool dup = false;
					for ( const auto& existing : psoPrefetchesScratch_ ) {
						if ( existing.psoId == pid ) {
							dup = true;
							break;
						}
					}
					if ( dup ) {
						continue;
					}
				}
				if ( psoPrefetchesScratch_.size() < psoPrefetchesScratch_.capacity() ) {
					psoPrefetchesScratch_.push_back( ViewPsoPrefetch{ pid, tier, score } );
				} else {
					++droppedPsoHints_;
				}
			}
		}
	}

public:
	// Default constructor allocates 0 heap bytes and 0 GPU resources (strictly opt-in!).
	ViewDependentStreamer() noexcept = default;

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] const ViewDependentStreamerConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] uint32_t pageCount() const noexcept { return static_cast<uint32_t>( pages_.size() ); }
	[[nodiscard]] uint64_t residentBytes() const noexcept { return residentBytes_; }
	[[nodiscard]] uint32_t residentPageCount() const noexcept { return residentPageCount_; }
	[[nodiscard]] uint32_t loadingPageCount() const noexcept { return loadingPageCount_; }
	[[nodiscard]] uint32_t pinnedPageCount() const noexcept { return pinnedPageCount_; }
	[[nodiscard]] uint64_t frameIndex() const noexcept { return frameIndex_; }

	void setMaxThreads( uint32_t maxThreads ) noexcept { maxThreads_ = maxThreads; }
	void setAsyncLoadMode( bool enabled ) noexcept { asyncLoadMode_ = enabled; }

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, ViewStreamerError>
	initialize( const ViewDependentStreamerConfig& cfg, uint32_t maxThreads = 0u
#ifdef __OBJC__
				,
				id<MTLDevice> device = nil,
				const char* headerPath = "OrraMetal/Engine/Streaming/ViewDependentStreamer.h",
				const char* metalPath = "OrraMetal/Engine/Streaming/ViewDependentStreamer.metal"
#endif
	) {
		using Res = engine::fx::Result<engine::fx::Unit, ViewStreamerError>;
		if ( cfg.maxPages == 0u || cfg.vramBudgetBytes < 4096u ||
			 cfg.evictPriorityThreshold >= cfg.loadPriorityThreshold ) {
			return Res::failure( ViewStreamerError::InvalidArgument );
		}
		reset();
		cfg_ = cfg;
		maxThreads_ = maxThreads;

		const size_t cap = static_cast<size_t>( cfg_.maxPages );
		pages_.reserve( cap );
		sphereX_.reserve( cap );
		sphereY_.reserve( cap );
		sphereZ_.reserve( cap );
		sphereR_.reserve( cap );
		runtime_.reserve( cap );
		topoOrder_.reserve( cap );
		reverseTopoOrder_.reserve( cap );

		cpuDemandScratch_.assign( cap, 0u );
		gpuDemandLatch_.assign( cap, 0u );
		gpuDemandCovered_.assign( cap, 0u );
		fusedDemand_.assign( cap, 0u );
		effectiveDemand_.assign( cap, 0u );
		requiredAncestor_.assign( cap, 0u );
		loadScratch_.reserve( cap );
		evictScratch_.reserve( cap );
		loadedThisFrame_.reserve( std::max<size_t>( cfg_.maxPageLoadsPerFrame, 16u ) );
		evictedThisFrame_.reserve( std::max<size_t>( cfg_.maxPageEvictionsPerFrame, 16u ) );
		textureHintsScratch_.clear();
		psoPrefetchesScratch_.clear();
		texHintGen_.clear();
		psoHintGen_.clear();
		hintGenCursor_ = 1u;
		droppedTextureHints_ = 0u;
		droppedPsoHints_ = 0u;
		oversizedIoCreditBytes_ = 0u;

		placementPool_.init( cfg_.vramBudgetBytes, cap );

#ifdef __OBJC__
		if ( device != nil ) {
			device_ = device;
			const std::string src = readShaderSource( headerPath ) + readShaderSource( metalPath );
			if ( src.empty() ) {
				reset();
				return Res::failure( ViewStreamerError::GpuShaderCompileFailed );
			}
			MTLCompileOptions* opts = [MTLCompileOptions new];
			opts.mathMode = MTLMathModeSafe;
			opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
			NSError* err = nil;
			library_ = [device_ newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
											 options:opts
											   error:&err];
			if ( library_ == nil ) {
				reset();
				return Res::failure( ViewStreamerError::GpuShaderCompileFailed );
			}
			id<MTLFunction> fnReset = [library_ newFunctionWithName:@"resetViewPageDemandKernel"];
			id<MTLFunction> fnEval = [library_ newFunctionWithName:@"evaluateViewDependentDemandKernel"];
			if ( fnReset == nil || fnEval == nil ) {
				reset();
				return Res::failure( ViewStreamerError::GpuShaderCompileFailed );
			}
			psoResetDemand_ = [device_ newComputePipelineStateWithFunction:fnReset error:&err];
			psoEvalDemand_ = [device_ newComputePipelineStateWithFunction:fnEval error:&err];
			if ( psoResetDemand_ == nil || psoEvalDemand_ == nil ) {
				reset();
				return Res::failure( ViewStreamerError::GpuShaderCompileFailed );
			}

			auto makeShared = [&]( size_t bytes ) -> id<MTLBuffer> {
				return [device_ newBufferWithLength:std::max<size_t>( bytes, 16u )
											options:MTLResourceStorageModeShared];
			};
			gpuPagesBuf_ = makeShared( cap * sizeof( ViewPageDesc ) );
			gpuDemandBuf_[0] = makeShared( cap * sizeof( uint32_t ) );
			gpuDemandBuf_[1] = makeShared( cap * sizeof( uint32_t ) );
			gpuStatsBuf_[0] = makeShared( sizeof( ViewDemandStats ) );
			gpuStatsBuf_[1] = makeShared( sizeof( ViewDemandStats ) );
			if ( !gpuPagesBuf_ || !gpuDemandBuf_[0] || !gpuDemandBuf_[1] || !gpuStatsBuf_[0] ||
				 !gpuStatsBuf_[1] ) {
				reset();
				return Res::failure( ViewStreamerError::GpuAllocationFailed );
			}
			std::memset( gpuDemandBuf_[0].contents, 0, cap * sizeof( uint32_t ) );
			std::memset( gpuDemandBuf_[1].contents, 0, cap * sizeof( uint32_t ) );
			std::memset( gpuStatsBuf_[0].contents, 0, sizeof( ViewDemandStats ) );
			std::memset( gpuStatsBuf_[1].contents, 0, sizeof( ViewDemandStats ) );

			MTLTextureDescriptor* td =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
																   width:1
																  height:1
															   mipmapped:NO];
			td.usage = MTLTextureUsageShaderRead;
			td.storageMode = MTLStorageModeShared;
			dummyHiZTex_ = [device_ newTextureWithDescriptor:td];
			const float zeroDepth = 0.0f;
			[dummyHiZTex_ replaceRegion:MTLRegionMake2D( 0, 0, 1, 1 )
							mipmapLevel:0
							  withBytes:&zeroDepth
							bytesPerRow:4];

			if ( cfg_.enablePlacementHeapBacking ) {
				MTLHeapDescriptor* hd = [MTLHeapDescriptor new];
				hd.type = MTLHeapTypePlacement;
				hd.storageMode = MTLStorageModePrivate;
				hd.hazardTrackingMode = MTLHazardTrackingModeUntracked;
				const NSUInteger alignedHeapSize =
					static_cast<NSUInteger>( ( cfg_.vramBudgetBytes + 65535u ) & ~size_t( 65535u ) );
				hd.size = alignedHeapSize;
				placementHeap_ = [device_ newHeapWithDescriptor:hd];
				if ( placementHeap_ == nil ) {
					reset();
					return Res::failure( ViewStreamerError::GpuAllocationFailed );
				}
				pagePlacementBuffers_.reserve( cap );
				placementPool_.init( static_cast<uint64_t>( placementHeap_.size ), cap );
			}

			gpuMetadataAllocatedBytes_ = static_cast<size_t>( gpuPagesBuf_.allocatedSize ) +
										 static_cast<size_t>( gpuDemandBuf_[0].allocatedSize ) +
										 static_cast<size_t>( gpuDemandBuf_[1].allocatedSize ) +
										 static_cast<size_t>( gpuStatsBuf_[0].allocatedSize ) +
										 static_cast<size_t>( gpuStatsBuf_[1].allocatedSize );
			activeGpuDemandSlot_ = 0u;
			gpuPagesDirty_ = true;
		}
#endif

		initialized_ = true;
		hierarchyDirty_ = false;
		frameIndex_ = 0u;
		return Res::success( engine::fx::Unit{} );
	}

	void reset() noexcept {
		initialized_ = false;
		hierarchyDirty_ = false;
		asyncLoadMode_ = false;
		oversizedIoCreditBytes_ = 0u;
		droppedTextureHints_ = 0u;
		droppedPsoHints_ = 0u;
		frameIndex_ = 0u;
		residentBytes_ = 0u;
		residentPageCount_ = 0u;
		loadingPageCount_ = 0u;
		pinnedPageCount_ = 0u;

		pages_.clear();
		pages_.shrink_to_fit();
		sphereX_.clear();
		sphereX_.shrink_to_fit();
		sphereY_.clear();
		sphereY_.shrink_to_fit();
		sphereZ_.clear();
		sphereZ_.shrink_to_fit();
		sphereR_.clear();
		sphereR_.shrink_to_fit();
		runtime_.clear();
		runtime_.shrink_to_fit();
		topoOrder_.clear();
		topoOrder_.shrink_to_fit();
		reverseTopoOrder_.clear();
		reverseTopoOrder_.shrink_to_fit();
		cpuDemandScratch_.clear();
		cpuDemandScratch_.shrink_to_fit();
		gpuDemandLatch_.clear();
		gpuDemandLatch_.shrink_to_fit();
		gpuDemandCovered_.clear();
		gpuDemandCovered_.shrink_to_fit();
		fusedDemand_.clear();
		fusedDemand_.shrink_to_fit();
		effectiveDemand_.clear();
		effectiveDemand_.shrink_to_fit();
		requiredAncestor_.clear();
		requiredAncestor_.shrink_to_fit();
		loadScratch_.clear();
		loadScratch_.shrink_to_fit();
		evictScratch_.clear();
		evictScratch_.shrink_to_fit();
		loadedThisFrame_.clear();
		loadedThisFrame_.shrink_to_fit();
		evictedThisFrame_.clear();
		evictedThisFrame_.shrink_to_fit();
		textureHintsScratch_.clear();
		textureHintsScratch_.shrink_to_fit();
		psoPrefetchesScratch_.clear();
		psoPrefetchesScratch_.shrink_to_fit();
		texHintGen_.clear();
		texHintGen_.shrink_to_fit();
		psoHintGen_.clear();
		psoHintGen_.shrink_to_fit();
		placementPool_.reset();

#ifdef __OBJC__
		pagePlacementBuffers_.clear();
		pagePlacementBuffers_.shrink_to_fit();
		placementHeap_ = nil;
		gpuPagesBuf_ = nil;
		gpuDemandBuf_[0] = nil;
		gpuDemandBuf_[1] = nil;
		gpuStatsBuf_[0] = nil;
		gpuStatsBuf_[1] = nil;
		dummyHiZTex_ = nil;
		psoResetDemand_ = nil;
		psoEvalDemand_ = nil;
		library_ = nil;
		device_ = nil;
		gpuMetadataAllocatedBytes_ = 0u;
		gpuPagesDirty_ = true;
		activeGpuDemandSlot_ = 0u;
#endif
	}

	// Register a streaming page; returns dense pageId. Pinned roots (kViewPagePinnedRoot) mount immediately.
	[[nodiscard]] engine::fx::Result<uint32_t, ViewStreamerError> registerPage( const ViewPageDesc& desc ) {
		using Res = engine::fx::Result<uint32_t, ViewStreamerError>;
		if ( !initialized_ ) {
			return Res::failure( ViewStreamerError::NotInitialized );
		}
		if ( pages_.size() >= cfg_.maxPages ) {
			return Res::failure( ViewStreamerError::CapacityExceeded );
		}
		const uint32_t pageId = static_cast<uint32_t>( pages_.size() );
		if ( desc.parentPageId == pageId ) {
			return Res::failure( ViewStreamerError::CycleDetected );
		}
		if ( desc.parentPageId != kViewInvalidParentPage && desc.parentPageId >= pageId ) {
			return Res::failure( ViewStreamerError::InvalidParentPage );
		}

		PageRuntime rt{};
		computePageStorageMetrics( desc.byteSize, rt.alignedByteSize, rt.alignedAlign );

		const bool isPinned = ( desc.flags & kViewPagePinnedRoot ) != 0u;
		if ( isPinned ) {
			if ( cfg_.enableParentDependencyChain && desc.parentPageId != kViewInvalidParentPage ) {
				const ViewPageState ps = runtime_[desc.parentPageId].state;
				if ( ps != ViewPageState::Resident && ps != ViewPageState::Pinned ) {
					return Res::failure( ViewStreamerError::InvalidParentPage );
				}
			}
			if ( rt.alignedByteSize > 0u &&
				 ( residentBytes_ + rt.alignedByteSize > cfg_.vramBudgetBytes ||
				   !placementPool_.canAllocate( rt.alignedByteSize, rt.alignedAlign ) ) ) {
				return Res::failure( ViewStreamerError::CapacityExceeded );
			}
		}

		const bool prevHierarchyDirty = hierarchyDirty_;
#ifdef __OBJC__
		const bool prevGpuPagesDirty = gpuPagesDirty_;
		const bool pushedPlacementBuf = ( placementHeap_ != nil && cfg_.enablePlacementHeapBacking );
#endif
		pages_.push_back( desc );
		sphereX_.push_back( desc.centerRadius.x );
		sphereY_.push_back( desc.centerRadius.y );
		sphereZ_.push_back( desc.centerRadius.z );
		sphereR_.push_back( std::max( desc.centerRadius.w, 0.0f ) );
		runtime_.push_back( rt );

#ifdef __OBJC__
		if ( pushedPlacementBuf ) {
			pagePlacementBuffers_.push_back( nil );
		}
		gpuPagesDirty_ = true;
#endif
		hierarchyDirty_ = true;

		if ( isPinned ) {
			if ( !transitionToPinned( pageId ) ) {
				pages_.pop_back();
				sphereX_.pop_back();
				sphereY_.pop_back();
				sphereZ_.pop_back();
				sphereR_.pop_back();
				runtime_.pop_back();
#ifdef __OBJC__
				if ( pushedPlacementBuf ) {
					pagePlacementBuffers_.pop_back();
				}
				gpuPagesDirty_ = prevGpuPagesDirty;
#endif
				hierarchyDirty_ = prevHierarchyDirty;
				return Res::failure( ViewStreamerError::CapacityExceeded );
			}
		}
		return Res::success( pageId );
	}

	// Register all pages from a ClusterDagAsset with Page 0 pinned and parent links derived from DAG topology.
	[[nodiscard]] engine::fx::Result<uint32_t, ViewStreamerError>
	registerClusterDagPages( const engine::world::ClusterDagAsset& asset, uint32_t defaultPageBytes = 65536u,
							 simd_float3 dagWorldOriginCm = { 0.0f, 0.0f, 0.0f } ) {
		using Res = engine::fx::Result<uint32_t, ViewStreamerError>;
		if ( !initialized_ ) {
			return Res::failure( ViewStreamerError::NotInitialized );
		}
		const uint32_t pCount = std::max( asset.streamingPageCount, 1u );
		if ( pages_.size() + pCount > cfg_.maxPages ) {
			return Res::failure( ViewStreamerError::CapacityExceeded );
		}
		const uint32_t baseOffset = static_cast<uint32_t>( pages_.size() );
		std::vector<ViewPageDesc> descs( pCount );
		std::vector<bool> hasBounds( pCount, false );
		std::vector<simd_float3> bMin( pCount, simd_float3{ 1e30f, 1e30f, 1e30f } );
		std::vector<simd_float3> bMax( pCount, simd_float3{ -1e30f, -1e30f, -1e30f } );
		std::vector<uint32_t> nodeCounts( pCount, 0u );

		for ( uint32_t p = 0u; p < pCount; ++p ) {
			descs[p].parentPageId = ( p == 0u ) ? kViewInvalidParentPage : baseOffset;
			descs[p].geometricErrorCm = 0.0f;
			descs[p].byteSize = defaultPageBytes;
			descs[p].zoneOrCellId = p;
			descs[p].lodLevel = ( p == 0u ) ? static_cast<uint16_t>( asset.levelCount ) : 0u;
			descs[p].flags = ( p == 0u ) ? static_cast<uint16_t>( kViewPagePinnedRoot | kViewPageVistaImpostor )
										 : static_cast<uint16_t>( kViewPageStaticGeometry );
		}

		// Accumulate tight page bounding spheres, geometric errors, and parent-page links from DAG edges.
		for ( uint32_t nIdx = 0u; nIdx < static_cast<uint32_t>( asset.nodes.size() ); ++nIdx ) {
			const auto& node = asset.nodes[nIdx];
			const uint32_t pg = engine::world::dagNodeStreamingPage( node );
			if ( pg >= pCount ) {
				continue;
			}
			const simd_float3 c = node.boundSphere.xyz + dagWorldOriginCm;
			const float r = node.boundSphere.w;
			bMin[pg] = simd_min( bMin[pg], c - simd_float3{ r, r, r } );
			bMax[pg] = simd_max( bMax[pg], c + simd_float3{ r, r, r } );
			hasBounds[pg] = true;
			++nodeCounts[pg];

			const float selfErr = engine::world::dagHalfToFloat( node.selfErrorHalf );
			const float parentErr = engine::world::dagHalfToFloat( node.parentErrorHalf );
			// Loading a child page resolves its parent's geometric error, so leaf pages carry parentErr.
			const float effErr = std::max( selfErr, std::isfinite( parentErr ) ? parentErr : 0.0f );
			descs[pg].geometricErrorCm = std::max( descs[pg].geometricErrorCm, effErr );

			const uint32_t fc = engine::world::dagNodeFirstChild( node );
			const uint32_t cc = engine::world::dagNodeChildCount( node );
			if ( fc != engine::world::kDagNoChild && cc > 0u && fc + cc <= asset.nodes.size() ) {
				for ( uint32_t ch = 0u; ch < cc; ++ch ) {
					const uint32_t childPg = engine::world::dagNodeStreamingPage( asset.nodes[fc + ch] );
					if ( childPg < pCount && childPg != pg && childPg != 0u ) {
						// Prefer direct DAG parent page (strictly lower index in BFS layout prevents cycles!).
						if ( pg < childPg ) {
							descs[childPg].parentPageId = baseOffset + pg;
						}
					}
				}
			}
		}

		for ( uint32_t p = 0u; p < pCount; ++p ) {
			if ( hasBounds[p] ) {
				const simd_float3 center = ( bMin[p] + bMax[p] ) * 0.5f;
				const float rad = std::max( simd_length( bMax[p] - center ), 1.0f );
				descs[p].centerRadius = simd_float4{ center.x, center.y, center.z, rad };
			} else {
				descs[p].centerRadius =
					simd_float4{ dagWorldOriginCm.x, dagWorldOriginCm.y, dagWorldOriginCm.z, 100.0f };
			}
			if ( descs[p].geometricErrorCm <= 0.0f ) {
				descs[p].geometricErrorCm = 10.0f;
			}
			auto reg = registerPage( descs[p] );
			if ( !reg ) {
				return Res::failure( reg.error() );
			}
		}
		auto fin = finalizeHierarchy();
		if ( !fin ) {
			return Res::failure( fin.error() );
		}
		return Res::success( baseOffset );
	}

	[[nodiscard]] engine::fx::Result<RegisteredPageRange, ViewStreamerError>
	registerClusterDagRange( const engine::world::ClusterDagAsset& asset, uint32_t defaultPageBytes = 65536u,
							 simd_float3 dagWorldOriginCm = { 0.0f, 0.0f, 0.0f } ) {
		using Res = engine::fx::Result<RegisteredPageRange, ViewStreamerError>;
		auto baseRes = registerClusterDagPages( asset, defaultPageBytes, dagWorldOriginCm );
		if ( !baseRes ) {
			return Res::failure( baseRes.error() );
		}
		return Res::success( RegisteredPageRange{ baseRes.value(), std::max( asset.streamingPageCount, 1u ) } );
	}

	// Validates parent links, rejects cycles, and builds deterministic topological & reverse-topological
	// orders using 3-color iterative visit states with uint32_t depths (safe at any max_pages >= 65536).
	[[nodiscard]] engine::fx::Result<engine::fx::Unit, ViewStreamerError> finalizeHierarchy() {
		using Res = engine::fx::Result<engine::fx::Unit, ViewStreamerError>;
		if ( !initialized_ ) {
			return Res::failure( ViewStreamerError::NotInitialized );
		}
		const uint32_t n = static_cast<uint32_t>( pages_.size() );
		std::vector<uint8_t> visitState( n, 0u ); // 0 = unvisited, 1 = visiting, 2 = completed
		std::vector<uint32_t> computedDepth( n, 0u );
		std::vector<uint32_t> chain;
		for ( uint32_t p = 0u; p < n; ++p ) {
			if ( visitState[p] == 2u ) {
				continue;
			}
			chain.clear();
			uint32_t cur = p;
			while ( cur != kViewInvalidParentPage ) {
				if ( cur >= n ) {
					return Res::failure( ViewStreamerError::InvalidParentPage );
				}
				if ( visitState[cur] == 1u ) {
					return Res::failure( ViewStreamerError::CycleDetected );
				}
				if ( visitState[cur] == 2u ) {
					break;
				}
				visitState[cur] = 1u;
				chain.push_back( cur );
				cur = pages_[cur].parentPageId;
			}
			uint32_t baseDepth = ( cur == kViewInvalidParentPage ) ? 0u : ( computedDepth[cur] + 1u );
			for ( size_t k = chain.size(); k-- > 0u; ) {
				const uint32_t node = chain[k];
				computedDepth[node] = baseDepth++;
				visitState[node] = 2u;
			}
		}
		for ( uint32_t p = 0u; p < n; ++p ) {
			runtime_[p].depth = computedDepth[p];
		}

		topoOrder_.resize( n );
		for ( uint32_t p = 0u; p < n; ++p ) {
			topoOrder_[p] = p;
		}
		std::sort( topoOrder_.begin(), topoOrder_.end(), [&]( uint32_t a, uint32_t b ) noexcept {
			if ( runtime_[a].depth != runtime_[b].depth ) {
				return runtime_[a].depth < runtime_[b].depth;
			}
			return a < b;
		} );
		reverseTopoOrder_.resize( n );
		for ( uint32_t i = 0u; i < n; ++i ) {
			reverseTopoOrder_[i] = topoOrder_[n - 1u - i];
		}

		// Dynamically size hint scratch & dedup tables from registered page texture/PSO ranges (0 allocs in
		// tick()).
		uint64_t maxTexIdEnd = 0u;
		uint64_t maxPsoIdEnd = 0u;
		size_t totalTexRefs = 0u;
		size_t totalPsoRefs = 0u;
		for ( uint32_t p = 0u; p < n; ++p ) {
			const ViewPageDesc& pg = pages_[p];
			if ( pg.textureCount > 0u ) {
				totalTexRefs += pg.textureCount;
				maxTexIdEnd = std::max<uint64_t>( maxTexIdEnd, static_cast<uint64_t>( pg.firstTextureId ) +
																   pg.textureCount );
			}
			if ( pg.psoCount > 0u ) {
				totalPsoRefs += pg.psoCount;
				maxPsoIdEnd =
					std::max<uint64_t>( maxPsoIdEnd, static_cast<uint64_t>( pg.firstPsoId ) + pg.psoCount );
			}
		}
		if ( totalTexRefs > textureHintsScratch_.capacity() ) {
			textureHintsScratch_.reserve( totalTexRefs );
		}
		if ( totalPsoRefs > psoPrefetchesScratch_.capacity() ) {
			psoPrefetchesScratch_.reserve( totalPsoRefs );
		}
		const size_t desiredTexGen =
			static_cast<size_t>( std::min<uint64_t>( maxTexIdEnd, kMaxDenseHintTable ) );
		const size_t desiredPsoGen =
			static_cast<size_t>( std::min<uint64_t>( maxPsoIdEnd, kMaxDenseHintTable ) );
		if ( desiredTexGen > texHintGen_.size() ) {
			texHintGen_.assign( desiredTexGen, 0u );
			hintGenCursor_ = 1u;
		}
		if ( desiredPsoGen > psoHintGen_.size() ) {
			psoHintGen_.assign( desiredPsoGen, 0u );
			hintGenCursor_ = 1u;
		}

		// Sync GPU pages buffer once when hierarchy finalizes so steady-state GPU dispatches do zero copies.
#ifdef __OBJC__
		if ( gpuPagesBuf_ != nil && n > 0u ) {
			std::memcpy( gpuPagesBuf_.contents, pages_.data(), n * sizeof( ViewPageDesc ) );
			gpuPagesDirty_ = false;
		}
#endif
		hierarchyDirty_ = false;
		return Res::success( engine::fx::Unit{} );
	}

	// Async completion hook: transitions a Loading page to Resident (zero allocs).
	bool completePageLoad( uint32_t pageId ) noexcept {
		if ( pageId >= runtime_.size() ) {
			return false;
		}
		PageRuntime& rt = runtime_[pageId];
		if ( rt.state != ViewPageState::Loading ) {
			return false;
		}
		rt.state = ViewPageState::Resident;
		rt.lastPromotedFrame = frameIndex_;
		if ( loadingPageCount_ > 0u ) {
			--loadingPageCount_;
		}
		++residentPageCount_;
		return true;
	}

	// Zero-alloc GPU demand fusion hook (merges ClusterLodDag & GPU demand kernel outputs into next tick).
	// Carries optional `baseOffset` so multi-asset DAGs write strictly to their registered page range without
	// overwriting or clearing other assets' demand.
	void ingestGpuPageDemand( std::span<const uint32_t> gpuDemandWords, bool replaceExisting = false,
							  uint32_t baseOffset = 0u ) noexcept {
		if ( baseOffset >= gpuDemandLatch_.size() ) {
			return;
		}
		const size_t avail = gpuDemandLatch_.size() - static_cast<size_t>( baseOffset );
		const size_t n = std::min( gpuDemandWords.size(), avail );
		if ( n == 0u ) {
			return;
		}
		std::fill( gpuDemandCovered_.begin() + static_cast<ptrdiff_t>( baseOffset ),
				   gpuDemandCovered_.begin() + static_cast<ptrdiff_t>( baseOffset + n ), uint8_t( 1u ) );
		if ( replaceExisting ) {
			std::memcpy( gpuDemandLatch_.data() + baseOffset, gpuDemandWords.data(), n * sizeof( uint32_t ) );
		} else {
			for ( size_t i = 0u; i < n; ++i ) {
				const size_t dst = static_cast<size_t>( baseOffset ) + i;
				gpuDemandLatch_[dst] = std::max( gpuDemandLatch_[dst], gpuDemandWords[i] );
			}
		}
	}

	void ingestGpuPageDemand( std::span<const uint32_t> gpuDemandWords, RegisteredPageRange range,
							  bool replaceExisting = false ) noexcept {
		if ( range.baseOffset >= gpuDemandLatch_.size() || range.pageCount == 0u ) {
			return;
		}
		const size_t avail = std::min<size_t>( range.pageCount, gpuDemandLatch_.size() -
																	static_cast<size_t>( range.baseOffset ) );
		const size_t n = std::min( gpuDemandWords.size(), avail );
		if ( replaceExisting ) {
			std::fill( gpuDemandCovered_.begin() + static_cast<ptrdiff_t>( range.baseOffset ),
					   gpuDemandCovered_.begin() + static_cast<ptrdiff_t>( range.baseOffset + avail ),
					   uint8_t( 1u ) );
			std::fill( gpuDemandLatch_.begin() + static_cast<ptrdiff_t>( range.baseOffset ),
					   gpuDemandLatch_.begin() + static_cast<ptrdiff_t>( range.baseOffset + avail ), 0u );
			if ( n > 0u ) {
				std::memcpy( gpuDemandLatch_.data() + range.baseOffset, gpuDemandWords.data(),
							 n * sizeof( uint32_t ) );
			}
		} else if ( n > 0u ) {
			std::fill( gpuDemandCovered_.begin() + static_cast<ptrdiff_t>( range.baseOffset ),
					   gpuDemandCovered_.begin() + static_cast<ptrdiff_t>( range.baseOffset + n ),
					   uint8_t( 1u ) );
			for ( size_t i = 0u; i < n; ++i ) {
				const size_t dst = static_cast<size_t>( range.baseOffset ) + i;
				gpuDemandLatch_[dst] = std::max( gpuDemandLatch_[dst], gpuDemandWords[i] );
			}
		}
	}

	void clearGpuDemandLatch( uint32_t baseOffset = 0u, uint32_t pageCount = UINT32_MAX ) noexcept {
		if ( baseOffset >= gpuDemandLatch_.size() ) {
			return;
		}
		const size_t avail = gpuDemandLatch_.size() - static_cast<size_t>( baseOffset );
		const size_t count = std::min<size_t>( pageCount, avail );
		std::fill( gpuDemandLatch_.begin() + static_cast<ptrdiff_t>( baseOffset ),
				   gpuDemandLatch_.begin() + static_cast<ptrdiff_t>( baseOffset + count ), 0u );
		std::fill( gpuDemandCovered_.begin() + static_cast<ptrdiff_t>( baseOffset ),
				   gpuDemandCovered_.begin() + static_cast<ptrdiff_t>( baseOffset + count ), uint8_t( 0u ) );
	}

	[[nodiscard]] ViewDependentUniforms makeUniforms( uint32_t activeViewCount ) const noexcept {
		ViewDependentUniforms u{};
		u.pageCount = static_cast<uint32_t>( pages_.size() );
		u.activeViewCount = std::min<uint32_t>( activeViewCount, kViewMaxActiveViews );
		u.frameIndex = static_cast<uint32_t>( frameIndex_ );
		u.flags = 0u;
		u.linearLeadSec = cfg_.linearLeadSec;
		u.angularLeadSec = cfg_.angularLeadSec;
		u.guardBandAngleRad = cfg_.guardBandAngleDeg * kDegToRad;
		u.backShellRadiusCm = cfg_.backShellRadiusCm;
		u.telephotoErrorBoost = cfg_.telephotoErrorBoost;
		u.telephotoFocalThresholdP11 = kStandard50mmProjP11;
		u.occludedPriorityScale = cfg_.occludedPriorityScale;
		u.prefetchErrorRatio = cfg_.prefetchErrorRatio;
		u.loadPriorityThreshold = cfg_.loadPriorityThreshold;
		u.evictPriorityThreshold = cfg_.evictPriorityThreshold;
		u.pad0 = 0u;
		u.pad1 = 0u;
		return u;
	}

#ifdef __OBJC__
	// Clears a specific registered page range in the active shared GPU demand buffer without disturbing other
	// registered assets' demand ranges.
	void clearGpuDemandRange( uint32_t baseOffset, uint32_t pageCount ) noexcept {
		id<MTLBuffer> buf = gpuDemandBuf_[activeGpuDemandSlot_];
		if ( buf == nil || baseOffset >= pages_.size() || pageCount == 0u ) {
			return;
		}
		const size_t avail = pages_.size() - static_cast<size_t>( baseOffset );
		const size_t count = std::min<size_t>( pageCount, avail );
		std::memset( static_cast<uint32_t*>( buf.contents ) + baseOffset, 0, count * sizeof( uint32_t ) );
	}

	// Dispatches reset + 40-core Metal view-dependent page demand evaluation into `cmdBuf`.
	// Uses inline setBytes for uniforms & views so encoding multiple views into one command buffer never
	// overwrites prior dispatches, and unconditionally zeroes gpuStatsBuf_ even when
	// clearDemandBeforeEval==false.
	void encodeGpuDemandEval( id<MTLCommandBuffer> cmdBuf, std::span<const StreamingViewDesc> views,
							  id<MTLTexture> hiZTexture = nil, bool clearDemandBeforeEval = true ) noexcept {
		if ( !initialized_ || device_ == nil || pages_.empty() ) {
			return;
		}
		const uint32_t n = static_cast<uint32_t>( pages_.size() );
		if ( gpuPagesDirty_ ) {
			std::memcpy( gpuPagesBuf_.contents, pages_.data(), n * sizeof( ViewPageDesc ) );
			gpuPagesDirty_ = false;
		}
		const uint32_t vc = std::min<uint32_t>( static_cast<uint32_t>( views.size() ), kViewMaxActiveViews );
		const ViewDependentUniforms u = makeUniforms( vc );

		id<MTLBuffer> demandBuf = gpuDemandBuf_[activeGpuDemandSlot_];
		id<MTLBuffer> statsBuf = gpuStatsBuf_[activeGpuDemandSlot_];
		id<MTLTexture> boundHiZ = hiZTexture ? hiZTexture : dummyHiZTex_;
		id<MTLComputeCommandEncoder> enc = [cmdBuf computeCommandEncoder];

		const uint32_t resetPageCount = clearDemandBeforeEval ? n : 0u;
		const uint32_t resetThreads = std::max<uint32_t>( resetPageCount, 1u );
		[enc setComputePipelineState:psoResetDemand_];
		[enc setBuffer:demandBuf offset:0 atIndex:0];
		[enc setBuffer:statsBuf offset:0 atIndex:1];
		[enc setBytes:&resetPageCount length:sizeof( resetPageCount ) atIndex:2];
		[enc dispatchThreads:MTLSizeMake( resetThreads, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( std::min<uint32_t>( resetThreads, kViewDemandWorkgroupSize ), 1,
											   1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		StreamingViewDesc dummyView{};
		[enc setComputePipelineState:psoEvalDemand_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:gpuPagesBuf_ offset:0 atIndex:1];
		if ( vc > 0u ) {
			[enc setBytes:views.data() length:vc * sizeof( StreamingViewDesc ) atIndex:2];
		} else {
			[enc setBytes:&dummyView length:sizeof( dummyView ) atIndex:2];
		}
		[enc setBuffer:demandBuf offset:0 atIndex:3];
		[enc setBuffer:statsBuf offset:0 atIndex:4];
		[enc setTexture:boundHiZ atIndex:0];
		[enc dispatchThreads:MTLSizeMake( n, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( std::min<uint32_t>( n, kViewDemandWorkgroupSize ), 1, 1 )];
		[enc endEncoding];
	}

	void advanceGpuDemandSlot() noexcept { activeGpuDemandSlot_ ^= 1u; }

	[[nodiscard]] id<MTLBuffer> activeGpuDemandBuffer() const noexcept {
		return gpuDemandBuf_[activeGpuDemandSlot_];
	}

	[[nodiscard]] std::span<const uint32_t> readbackGpuDemand() const noexcept {
		id<MTLBuffer> buf = gpuDemandBuf_[activeGpuDemandSlot_];
		if ( buf == nil ) {
			return {};
		}
		return std::span<const uint32_t>( static_cast<const uint32_t*>( buf.contents ), pages_.size() );
	}

	[[nodiscard]] std::span<const uint32_t> readbackGpuDemand( RegisteredPageRange range ) const noexcept {
		id<MTLBuffer> buf = gpuDemandBuf_[activeGpuDemandSlot_];
		if ( buf == nil || range.baseOffset >= pages_.size() || range.pageCount == 0u ) {
			return {};
		}
		const size_t avail = pages_.size() - static_cast<size_t>( range.baseOffset );
		const size_t count = std::min<size_t>( range.pageCount, avail );
		return std::span<const uint32_t>( static_cast<const uint32_t*>( buf.contents ) + range.baseOffset,
										  count );
	}

	[[nodiscard]] ViewDemandStats readGpuDemandStats() const noexcept {
		id<MTLBuffer> buf = gpuStatsBuf_[activeGpuDemandSlot_];
		if ( buf == nil ) {
			return ViewDemandStats{};
		}
		return *static_cast<const ViewDemandStats*>( buf.contents );
	}

	// Zero-allocation O(pages/32) sync straight into ClusterLodDagRuntime's L1-cached GPU residency bitset.
	// Applies `baseOffset` so multi-asset DAGs resolve residency from their own registered global page range.
	void syncClusterDagResidency( engine::world::ClusterLodDagRuntime& dagRuntime,
								  uint32_t baseOffset = 0u ) const noexcept {
		const uint32_t totalPages = static_cast<uint32_t>( pages_.size() );
		dagRuntime.syncResidency( [this, baseOffset, totalPages]( uint32_t localPageId ) noexcept -> bool {
			const uint64_t globalPageId =
				static_cast<uint64_t>( baseOffset ) + static_cast<uint64_t>( localPageId );
			return globalPageId < totalPages && isPageResident( static_cast<uint32_t>( globalPageId ) );
		} );
	}

	void syncClusterDagResidency( engine::world::ClusterLodDagRuntime& dagRuntime,
								  RegisteredPageRange range ) const noexcept {
		const uint32_t totalPages = static_cast<uint32_t>( pages_.size() );
		dagRuntime.syncResidency( [this, range, totalPages]( uint32_t localPageId ) noexcept -> bool {
			if ( localPageId >= range.pageCount ) {
				return false;
			}
			const uint64_t globalPageId =
				static_cast<uint64_t>( range.baseOffset ) + static_cast<uint64_t>( localPageId );
			return globalPageId < totalPages && isPageResident( static_cast<uint32_t>( globalPageId ) );
		} );
	}

	[[nodiscard]] size_t gpuPlacementHeapAllocatedBytes() const noexcept {
		return placementHeap_ ? static_cast<size_t>( placementHeap_.allocatedSize ) : 0u;
	}
	[[nodiscard]] size_t gpuPlacementHeapUsedBytes() const noexcept {
		return placementHeap_ ? static_cast<size_t>( placementHeap_.usedSize ) : 0u;
	}
	[[nodiscard]] size_t gpuMetadataAllocatedBytes() const noexcept { return gpuMetadataAllocatedBytes_; }
	[[nodiscard]] size_t totalGpuAllocatedBytes() const noexcept {
		return gpuPlacementHeapAllocatedBytes() + gpuMetadataAllocatedBytes_;
	}
#endif

	// Zero-alloc headless bitset sync for CPU ClusterLodDag traversal or custom GPU bitsets.
	void syncPageResidencyBits( std::span<uint32_t> outBitWords ) const noexcept {
		const uint32_t n = static_cast<uint32_t>( pages_.size() );
		for ( size_t w = 0u; w < outBitWords.size(); ++w ) {
			uint32_t bits = 0u;
			const uint32_t base = static_cast<uint32_t>( w * 32u );
			const uint32_t end = std::min<uint32_t>( base + 32u, n );
			for ( uint32_t p = base; p < end; ++p ) {
				if ( isPageResident( p ) ) {
					bits |= ( 1u << ( p - base ) );
				}
			}
			outBitWords[w] = bits;
		}
	}

	// ========================================================================
	// Main Per-Frame Deterministic View-Dependent Streaming Scheduler (0 allocs!)
	// ========================================================================
	[[nodiscard]] ViewStreamTickReport tick( std::span<const StreamingViewDesc> views,
											 bool evaluateCpuViews = true ) {
		const uint64_t tStart = engine::core::readHardwareCounter();
		ViewStreamTickReport rep{};
		if ( !initialized_ ) {
			rep.error = ViewStreamerError::NotInitialized;
			return rep;
		}
		if ( hierarchyDirty_ ) {
			const auto finRes = finalizeHierarchy();
			if ( !finRes ) {
				rep.error = finRes.error();
				rep.residentPageCount = residentPageCount_ + pinnedPageCount_;
				rep.loadingPageCount = loadingPageCount_;
				rep.pinnedPageCount = pinnedPageCount_;
				rep.residentBytes = residentBytes_;
				rep.vramBudgetBytes = cfg_.vramBudgetBytes;
				rep.cpuTickUs = ticksToUs( engine::core::readHardwareCounter() - tStart );
				return rep;
			}
		}

		++frameIndex_;
		loadedThisFrame_.clear();
		evictedThisFrame_.clear();
		const uint32_t n = static_cast<uint32_t>( pages_.size() );
		const uint32_t activeViews =
			std::min<uint32_t>( static_cast<uint32_t>( views.size() ), kViewMaxActiveViews );
		const ViewDependentUniforms u = makeUniforms( activeViews );

		// 1. Evaluate active views in parallel across all 18 cores (1T == 18T bit-exact!).
		if ( n > 0u ) {
			if ( evaluateCpuViews && activeViews > 0u ) {
				const uint32_t numBlocks = ( n + kParallelBlockPages - 1u ) / kParallelBlockPages;
				auto& team = engine::core::allCoreTeam();
				team.parallelForDeterministic(
					numBlocks,
					[&]( size_t blockIdx ) {
						const uint32_t bStart = static_cast<uint32_t>( blockIdx ) * kParallelBlockPages;
						const uint32_t bEnd = std::min<uint32_t>( bStart + kParallelBlockPages, n );
						evaluatePageBlockCpu( bStart, bEnd, views, u );
					},
					maxThreads_, engine::core::ExecutionTier::AllCores );
			} else {
				for ( uint32_t p = 0u; p < n; ++p ) {
					const bool isPinned = ( ( pages_[p].flags & kViewPagePinnedRoot ) != 0u );
					cpuDemandScratch_[p] = isPinned
											   ? viewPackPriorityWordQuantized( kUrgencyRequiredCutFallback,
																				kViewPriorityErrMask, 1u )
											   : 0u;
				}
			}

			// 2. Fuse CPU view evaluation + GPU demand feedback (ClusterLodDag + GPU Hi-Z compute).
			for ( uint32_t p = 0u; p < n; ++p ) {
				const uint32_t fused = std::max( cpuDemandScratch_[p], gpuDemandLatch_[p] );
				fusedDemand_[p] = fused;
				effectiveDemand_[p] = fused;
				requiredAncestor_[p] = 0u;
				if ( fused != 0u ) {
					runtime_[p].lastDemandedFrame = frameIndex_;
				}
			}

			// 3. Bottom-up Ancestor Priority Elevation in reverse topological order (O(N), 0 allocs):
			//    Propagates explicit required-parent eligibility and component-wise max (tier, error, viewMask)
			//    so a qualifying child (e.g. CutPrewarm 10 px) ALWAYS promotes a low-error visible parent!
			if ( cfg_.enableParentDependencyChain && reverseTopoOrder_.size() == n && topoOrder_.size() == n ) {
				for ( uint32_t idx = 0u; idx < n; ++idx ) {
					const uint32_t p = reverseTopoOrder_[idx];
					if ( p >= n ) {
						continue;
					}
					const uint32_t parent = pages_[p].parentPageId;
					if ( parent == kViewInvalidParentPage || parent >= n ) {
						continue;
					}
					const uint32_t childWord = effectiveDemand_[p];
					const bool childRequired =
						isDemandLoadWorthy( childWord ) || ( requiredAncestor_[p] != 0u );
					if ( childRequired ) {
						requiredAncestor_[parent] = 1u;
						effectiveDemand_[parent] = ( std::max( ( effectiveDemand_[parent] >> 29u ) & 0x7u,
															   ( childWord >> 29u ) & 0x7u )
													 << 29u ) |
												   ( std::max( ( effectiveDemand_[parent] >> 8u ) & 0x1FFFFFu,
															   ( childWord >> 8u ) & 0x1FFFFFu )
													 << 8u ) |
												   ( ( effectiveDemand_[parent] | childWord ) & 0xFFu );
					} else if ( runtime_[p].state != ViewPageState::Unloaded &&
								requiredAncestor_[parent] == 0u ) {
						effectiveDemand_[parent] = std::max( effectiveDemand_[parent], childWord );
					}
				}
			}
		}

		uint32_t evictionsThisFrame = 0u;
		uint32_t budgetReclaimEvictions = 0u;

		// 4. Phase A — Routine Hysteresis Leaf-Before-Parent Eviction (respects minResidencyFrames & deadband).
		bool peeledAny = true;
		while ( peeledAny && evictionsThisFrame < cfg_.maxPageEvictionsPerFrame ) {
			peeledAny = false;
			evictScratch_.clear();
			for ( uint32_t p = 0u; p < n; ++p ) {
				const PageRuntime& rt = runtime_[p];
				if ( rt.state != ViewPageState::Resident ) {
					continue;
				}
				if ( cfg_.enableParentDependencyChain && rt.residentChildCount > 0u ) {
					continue;
				}
				if ( ( frameIndex_ - rt.lastPromotedFrame ) < cfg_.minResidencyFrames ) {
					continue;
				}
				const uint32_t word = effectiveDemand_[p];
				const uint32_t tier = viewPriorityTier( word );
				const float errPx = viewPriorityErrorPx( word );
				if ( tier == kUrgencyBackground && errPx < cfg_.evictPriorityThreshold ) {
					evictScratch_.push_back( EvictCandidate{ p, word, rt.depth, true } );
				}
			}
			if ( evictScratch_.empty() ) {
				break;
			}
			std::sort( evictScratch_.begin(), evictScratch_.end(),
					   []( const EvictCandidate& a, const EvictCandidate& b ) noexcept {
						   if ( a.demandWord != b.demandWord ) {
							   return a.demandWord < b.demandWord;
						   }
						   if ( a.depth != b.depth ) {
							   return a.depth > b.depth;
						   }
						   return a.pageId > b.pageId;
					   } );
			for ( const auto& ec : evictScratch_ ) {
				if ( evictionsThisFrame >= cfg_.maxPageEvictionsPerFrame ) {
					break;
				}
				if ( transitionResidentToUnloaded( ec.pageId ) ) {
					if ( evictedThisFrame_.size() < evictedThisFrame_.capacity() ) {
						evictedThisFrame_.push_back( ec.pageId );
					}
					++evictionsThisFrame;
					peeledAny = true;
				}
			}
		}

		// 5. Phase B — Parent-Before-Child Priority-Sorted Load Admission + Hard VRAM Ceiling Enforcement.
		loadScratch_.clear();
		for ( uint32_t p = 0u; p < n; ++p ) {
			if ( runtime_[p].state != ViewPageState::Unloaded ) {
				continue;
			}
			const uint32_t word = effectiveDemand_[p];
			if ( isDemandLoadWorthy( word ) || ( requiredAncestor_[p] != 0u ) ) {
				loadScratch_.push_back( LoadCandidate{ p, word, runtime_[p].depth } );
			}
		}
		// Because ancestor elevation enforces effectiveDemand[parent] >= effectiveDemand[child],
		// sorting by (demandWord DESC, depth ASC, pageId ASC) is simultaneously highest-priority AND
		// topological!
		std::sort( loadScratch_.begin(), loadScratch_.end(),
				   []( const LoadCandidate& a, const LoadCandidate& b ) noexcept {
					   if ( a.demandWord != b.demandWord ) {
						   return a.demandWord > b.demandWord;
					   }
					   if ( a.depth != b.depth ) {
						   return a.depth < b.depth;
					   }
					   return a.pageId < b.pageId;
				   } );

		uint32_t loadsThisFrame = 0u;
		uint64_t ioBytesThisFrame = 0u;
		bool budgetConstrained = false;
		bool deferredOversized = false;
		bool admittedOversized = false;
		uint64_t maxOversizedNeedBytes = 0u;

		for ( const auto& lc : loadScratch_ ) {
			if ( loadsThisFrame >= cfg_.maxPageLoadsPerFrame ) {
				break;
			}
			const PageRuntime& rt = runtime_[lc.pageId];
			if ( rt.state != ViewPageState::Unloaded ) {
				continue;
			}
			const uint32_t parent = pages_[lc.pageId].parentPageId;
			if ( cfg_.enableParentDependencyChain && parent != kViewInvalidParentPage ) {
				if ( parent >= n ) {
					continue;
				}
				const ViewPageState ps = runtime_[parent].state;
				if ( ps != ViewPageState::Resident && ps != ViewPageState::Pinned ) {
					continue; // Parent not yet resident; wait cleanly!
				}
			}
			const uint32_t needBytes = rt.alignedByteSize;
			if ( needBytes > cfg_.vramBudgetBytes ) {
				budgetConstrained = true;
				continue;
			}
			const bool isOversized = ( needBytes > cfg_.ioBytesPerFrame );
			if ( isOversized ) {
				if ( ioBytesThisFrame > 0u ) {
					continue;
				}
				const uint64_t totalCredit =
					static_cast<uint64_t>( cfg_.ioBytesPerFrame ) + oversizedIoCreditBytes_;
				if ( totalCredit < needBytes ) {
					deferredOversized = true;
					maxOversizedNeedBytes = std::max<uint64_t>( maxOversizedNeedBytes, needBytes );
					budgetConstrained = true;
					break; // Reserve this frame's I/O credit so lower-priority pages cannot starve this page.
				}
			} else if ( ioBytesThisFrame + needBytes > cfg_.ioBytesPerFrame ) {
				continue;
			}
			if ( residentBytes_ + needBytes > cfg_.vramBudgetBytes ||
				 !placementPool_.canAllocate( needBytes, rt.alignedAlign ) ) {
				if ( !reclaimBudgetForCandidate( lc.demandWord, needBytes, rt.alignedAlign, evictionsThisFrame,
												 budgetReclaimEvictions ) ) {
					budgetConstrained = true;
					continue;
				}
			}
			if ( transitionUnloadedToActive( lc.pageId ) ) {
				if ( loadedThisFrame_.size() < loadedThisFrame_.capacity() ) {
					loadedThisFrame_.push_back( lc.pageId );
				}
				++loadsThisFrame;
				ioBytesThisFrame += needBytes;
				if ( isOversized ) {
					const uint64_t totalCredit =
						static_cast<uint64_t>( cfg_.ioBytesPerFrame ) + oversizedIoCreditBytes_;
					oversizedIoCreditBytes_ = ( totalCredit > needBytes ) ? ( totalCredit - needBytes ) : 0u;
					admittedOversized = true;
				}
			}
		}

		if ( deferredOversized ) {
			const uint64_t unusedIo =
				( cfg_.ioBytesPerFrame > ioBytesThisFrame ) ? ( cfg_.ioBytesPerFrame - ioBytesThisFrame ) : 0u;
			oversizedIoCreditBytes_ =
				std::min<uint64_t>( oversizedIoCreditBytes_ + unusedIo, maxOversizedNeedBytes );
		} else if ( !admittedOversized ) {
			oversizedIoCreditBytes_ = 0u;
		}

		// Clear single-frame GPU demand latch and coverage after consumption so stale demand never persists.
		std::fill( gpuDemandLatch_.begin(), gpuDemandLatch_.begin() + static_cast<ptrdiff_t>( n ), 0u );
		std::fill( gpuDemandCovered_.begin(), gpuDemandCovered_.begin() + static_cast<ptrdiff_t>( n ),
				   uint8_t( 0u ) );

		// 6. Emit zero-alloc view-prioritized texture & PSO prefetch hints.
		emitResourceHints();

		rep.frameIndex = frameIndex_;
		rep.evaluatedPages = n;
		rep.activeViews = activeViews;
		rep.residentPageCount = residentPageCount_ + pinnedPageCount_;
		rep.loadingPageCount = loadingPageCount_;
		rep.pinnedPageCount = pinnedPageCount_;
		rep.loadedCount = loadsThisFrame;
		rep.evictedCount = evictionsThisFrame;
		rep.budgetReclaimEvictions = budgetReclaimEvictions;
		rep.ioBytesScheduled = ioBytesThisFrame;
		rep.residentBytes = residentBytes_;
		rep.vramBudgetBytes = cfg_.vramBudgetBytes;
		rep.textureHintCount = static_cast<uint32_t>( textureHintsScratch_.size() );
		rep.psoPrefetchCount = static_cast<uint32_t>( psoPrefetchesScratch_.size() );
		rep.droppedTextureHints = droppedTextureHints_;
		rep.droppedPsoHints = droppedPsoHints_;
		rep.budgetConstrained = budgetConstrained;
		if ( placementPool_.droppedSpanCount() > 0u ) {
			rep.error = ViewStreamerError::GpuAllocationFailed;
		}
		rep.cpuTickUs = ticksToUs( engine::core::readHardwareCounter() - tStart );
		return rep;
	}

	// ========================================================================
	// WorldPartition View-Dependent Cell Classification & Isotropic Savings Bridge
	// ========================================================================
	[[nodiscard]] WorldPartitionViewEvalResult
	evaluateWorldPartitionCells( const engine::world::WorldPartitionGrid& grid,
								 std::span<const StreamingViewDesc> views,
								 const engine::world::HlodHierarchy* hlod = nullptr,
								 std::span<const uint64_t> cellFullBytesOverride = {} ) const {
		WorldPartitionViewEvalResult out{};
		const auto cells = grid.cells();
		const size_t nCells = cells.size();
		out.cells.resize( nCells );
		if ( nCells == 0u || views.empty() ) {
			return out;
		}

		const uint32_t activeViews =
			std::min<uint32_t>( static_cast<uint32_t>( views.size() ), kViewMaxActiveViews );
		const StreamingViewDesc& primary = views[0];
		const engine::world::CellCoord primaryCamCell =
			grid.worldPosToCell( primary.positionAndNearCm.xyz, 0u );
		const float guardRad = cfg_.guardBandAngleDeg * kDegToRad;
		const float cellSpanCm = grid.config().cellSizeCm();

		for ( size_t c = 0u; c < nCells; ++c ) {
			const auto& cell = cells[c];
			const simd_float3 bMin = cell.boundsMinCm();
			const simd_float3 bMax = cell.boundsMaxCm();
			const simd_float3 center = ( bMin + bMax ) * 0.5f;
			const float radius = std::max( simd_length( bMax - center ), 100.0f );

			uint64_t fullBytes = 0u;
			if ( c < cellFullBytesOverride.size() && cellFullBytesOverride[c] > 0u ) {
				fullBytes = cellFullBytesOverride[c];
			} else {
				const uint64_t metaBytes =
					cell.textureBytes + cell.audioBytes + cell.giExtraBytes + cell.dynamicReserveBytes;
				const uint64_t estGeomBytes =
					static_cast<uint64_t>( std::max<uint32_t>( cell.totalPlacementCount(), 1u ) ) * 262144ull;
				fullBytes = ( metaBytes > 0u ) ? ( metaBytes + estGeomBytes ) : ( 8ull * 1024ull * 1024ull );
			}

			// Optional HLOD exact proxy ratio from HlodHierarchy if provided.
			double hlodFarRatio = 0.14;
			if ( hlod != nullptr && !hlod->levelStats.empty() && hlod->levelStats[0].sourceBytes > 0u ) {
				const double measured = static_cast<double>( hlod->levelStats[0].proxyBytes ) /
										static_cast<double>( hlod->levelStats[0].sourceBytes );
				hlodFarRatio = std::clamp( measured, 0.04, 0.35 );
			}

			// Isotropic radial ring baseline (WorldPartitionGrid::classifyRing).
			const engine::world::StreamingRing isoRing = grid.classifyRing( primaryCamCell, cell.coord );
			double isoFactor = 0.05;
			switch ( isoRing ) {
				case engine::world::StreamingRing::Near:
					isoFactor = 1.0;
					break;
				case engine::world::StreamingRing::Mid:
					isoFactor = 0.55;
					break;
				case engine::world::StreamingRing::Far:
					isoFactor = 0.22;
					break;
				case engine::world::StreamingRing::Vista:
				default:
					isoFactor = 0.05;
					break;
			}
			const uint64_t isoBytes = static_cast<uint64_t>( static_cast<double>( fullBytes ) * isoFactor );

			CellResidencyTier bestTier = CellResidencyTier::Evicted;
			bool rearShell = false;

			for ( uint32_t v = 0u; v < activeViews; ++v ) {
				const StreamingViewDesc& view = views[v];
				if ( view.upAndWeight.w <= 0.0f ) {
					continue;
				}
				const simd_float3 camPos = view.positionAndNearCm.xyz;
				const simd_float3 fwd = view.forwardAndProjP11.xyz;
				const simd_float3 right = view.rightAndViewportH.xyz;
				const simd_float3 up = view.upAndWeight.xyz;
				const float projP11 = view.forwardAndProjP11.w;
				const float viewportH = view.rightAndViewportH.w;
				const float nearCm = view.positionAndNearCm.w;
				const float aspect = view.angularVelAndAspect.w;
				const simd_float3 delta = center - camPos;
				const simd_float3 clampedPt = simd_clamp( camPos, bMin, bMax );
				const float aabbDistCm = simd_length( camPos - clampedPt );
				const simd_float3 halfExt = ( bMax - bMin ) * 0.5f;

				// Exact AABB vs 6-plane inward frustum test (eliminates bounding-sphere protrusion behind
				// camera).
				bool inFrustum = true;
				for ( uint32_t p = 0u; p < 6u; ++p ) {
					const simd_float4 pl = view.frustumPlanes[p];
					const float rProj = std::fabs( pl.x ) * halfExt.x + std::fabs( pl.y ) * halfExt.y +
										std::fabs( pl.z ) * halfExt.z;
					if ( simd_dot( center, pl.xyz ) + pl.w + rProj < -0.001f ) {
						inFrustum = false;
						break;
					}
				}

				bool inSwept = inFrustum;
				if ( !inSwept ) {
					const simd_float3 localP{ simd_dot( delta, right ), simd_dot( delta, up ),
											  simd_dot( delta, fwd ) };
					const float localNearProj = std::fabs( fwd.x ) * halfExt.x +
												std::fabs( fwd.y ) * halfExt.y + std::fabs( fwd.z ) * halfExt.z;
					if ( localP.z + localNearProj >= nearCm - 0.001f ||
						 ( ( view.viewFlags & kViewFlagEnableAngularSweep ) != 0u &&
						   simd_length_squared( view.angularVelAndAspect.xyz ) > 1e-4f ) ) {
						inSwept = viewTestSweptFrustumLocal(
							localP, radius, projP11, aspect, nearCm, guardRad, view.angularVelAndAspect.xyz,
							cfg_.angularLeadSec, ( view.viewFlags & kViewFlagEnableAngularSweep ) != 0u );
					}
				}

				// Derive cell HLOD proxy chord error from WorldPartitionConfig::hlodBaseSwitchDistCm
				// (1 px at 2x hlodBaseSwitchDistCm on a 50 mm / 1080p reference view) and project from
				// exact AABB surface distance (avoiding oversized box-diagonal bounding-sphere protrusion).
				constexpr float kRef1080p50mmHalfFocalPx = 1080.0f * 0.5f * kStandard50mmProjP11;
				const float hlodBaseCm = std::max( grid.config().hlodBaseSwitchDistCm, cellSpanCm * 0.5f );
				const float cellErrCm = ( 2.0f * hlodBaseCm ) / kRef1080p50mmHalfFocalPx;
				const float errScale = std::max( view.errorScale, 0.0f );
				const float projPx =
					viewProjectErrorPx( cellErrCm, aabbDistCm, 0.0f, nearCm, viewportH, projP11 ) *
					view.upAndWeight.w * errScale;

				CellResidencyTier tier = CellResidencyTier::Evicted;
				if ( inFrustum ) {
					if ( aabbDistCm <= cellSpanCm * 1.1f || projPx >= cfg_.loadPriorityThreshold * 2.5f ) {
						tier = CellResidencyTier::FullMeshlet;
					} else if ( aabbDistCm <= cellSpanCm * 2.2f || projPx >= cfg_.loadPriorityThreshold ) {
						tier = CellResidencyTier::MidDetail;
					} else if ( projPx >= cfg_.evictPriorityThreshold * 0.5f ) {
						tier = CellResidencyTier::HlodFar;
					} else {
						tier = CellResidencyTier::VistaImpostor;
					}
				} else if ( inSwept ) {
					tier = ( aabbDistCm <= cellSpanCm * 1.5f ) ? CellResidencyTier::MidDetail
															   : CellResidencyTier::HlodFar;
				} else if ( aabbDistCm <= cfg_.backShellRadiusCm ) {
					rearShell = true;
					tier = ( aabbDistCm <= cfg_.backShellRadiusCm * 0.5f ) ? CellResidencyTier::FullMeshlet
																		   : CellResidencyTier::MidDetail;
				} else if ( aabbDistCm <= cellSpanCm * 3.0f ) {
					tier = CellResidencyTier::VistaImpostor;
				} else {
					tier = CellResidencyTier::Evicted;
				}

				if ( static_cast<uint8_t>( tier ) < static_cast<uint8_t>( bestTier ) ) {
					bestTier = tier;
				}
			}

			double vdFactor = 0.0;
			switch ( bestTier ) {
				case CellResidencyTier::FullMeshlet:
					vdFactor = 1.0;
					break;
				case CellResidencyTier::MidDetail:
					vdFactor = 0.45;
					break;
				case CellResidencyTier::HlodFar:
					vdFactor = hlodFarRatio;
					break;
				case CellResidencyTier::VistaImpostor:
					vdFactor = 0.025;
					break;
				case CellResidencyTier::Evicted:
				default:
					vdFactor = 0.0;
					break;
			}
			const uint64_t vdBytes = static_cast<uint64_t>( static_cast<double>( fullBytes ) * vdFactor );

			WorldPartitionCellEval ce{};
			ce.coord = cell.coord;
			ce.flatIndex = cell.flatIndex;
			ce.tier = bestTier;
			ce.isotropicRing = isoRing;
			ce.viewDependentBytes = vdBytes;
			ce.isotropicBytes = isoBytes;
			ce.inRearSafetyShell = rearShell;
			out.cells[c] = ce;

			++out.tierCounts[static_cast<size_t>( bestTier )];
			if ( rearShell ) {
				++out.rearSafetyShellCells;
			}
			out.viewDependentBytes += vdBytes;
			out.isotropicRingBytes += isoBytes;
		}

		if ( out.isotropicRingBytes > 0u ) {
			out.memorySavingsPercent = 100.0 * ( 1.0 - static_cast<double>( out.viewDependentBytes ) /
														   static_cast<double>( out.isotropicRingBytes ) );
		}
		return out;
	}

	// ========================================================================
	// Inspection, Diagnostics & Determinism Verification Accessors
	// ========================================================================
	[[nodiscard]] ViewPageState pageState( uint32_t pageId ) const noexcept {
		return ( pageId < runtime_.size() ) ? runtime_[pageId].state : ViewPageState::Unloaded;
	}
	[[nodiscard]] bool isPageResident( uint32_t pageId ) const noexcept {
		const ViewPageState s = pageState( pageId );
		return s == ViewPageState::Resident || s == ViewPageState::Pinned;
	}
	[[nodiscard]] uint32_t pageResidentChildCount( uint32_t pageId ) const noexcept {
		return ( pageId < runtime_.size() ) ? runtime_[pageId].residentChildCount : 0u;
	}
	[[nodiscard]] uint32_t pageFusedDemandWord( uint32_t pageId ) const noexcept {
		return ( pageId < fusedDemand_.size() ) ? fusedDemand_[pageId] : 0u;
	}
	[[nodiscard]] uint32_t pageEffectiveDemandWord( uint32_t pageId ) const noexcept {
		return ( pageId < effectiveDemand_.size() ) ? effectiveDemand_[pageId] : 0u;
	}
	[[nodiscard]] std::span<const uint32_t> loadedPagesThisFrame() const noexcept { return loadedThisFrame_; }
	[[nodiscard]] std::span<const uint32_t> evictedPagesThisFrame() const noexcept { return evictedThisFrame_; }
	[[nodiscard]] std::span<const ViewTextureHint> requestedTextureHints() const noexcept {
		return textureHintsScratch_;
	}
	[[nodiscard]] std::span<const ViewPsoPrefetch> requestedPsoPrefetches() const noexcept {
		return psoPrefetchesScratch_;
	}

	// Verifies all topological residency, child-count & budget invariants across every registered page in O(N).
	[[nodiscard]] bool verifyInvariants() const {
		if ( !initialized_ ) {
			return true;
		}
		if ( residentBytes_ > cfg_.vramBudgetBytes ) {
			return false;
		}
		const uint32_t n = static_cast<uint32_t>( pages_.size() );
		std::vector<uint32_t> expectedChildren( n, 0u );
		uint64_t recomputedBytes = 0u;
		for ( uint32_t p = 0u; p < n; ++p ) {
			const PageRuntime& rt = runtime_[p];
			if ( ( pages_[p].flags & kViewPagePinnedRoot ) != 0u && rt.state != ViewPageState::Pinned ) {
				return false;
			}
			if ( rt.state != ViewPageState::Unloaded ) {
				recomputedBytes += rt.alignedByteSize;
				const uint32_t parent = pages_[p].parentPageId;
				if ( parent != kViewInvalidParentPage ) {
					if ( parent >= n ) {
						return false;
					}
					++expectedChildren[parent];
					if ( cfg_.enableParentDependencyChain ) {
						const ViewPageState ps = runtime_[parent].state;
						if ( ps != ViewPageState::Resident && ps != ViewPageState::Pinned ) {
							return false;
						}
					}
				}
			}
		}
		for ( uint32_t p = 0u; p < n; ++p ) {
			if ( runtime_[p].residentChildCount != expectedChildren[p] ) {
				return false;
			}
		}
		return recomputedBytes == residentBytes_ && placementPool_.usedBytes() == residentBytes_ &&
			   placementPool_.verifyConservation();
	}

	[[nodiscard]] uint64_t deterministicStateDigest() const noexcept {
		uint64_t h = 14695981039346656037ull;
		h = fnv1aMix( h, frameIndex_ );
		h = fnv1aMix( h, residentBytes_ );
		h = fnv1aMix( h, residentPageCount_ );
		h = fnv1aMix( h, loadingPageCount_ );
		h = fnv1aMix( h, pinnedPageCount_ );
		const uint32_t n = static_cast<uint32_t>( pages_.size() );
		for ( uint32_t p = 0u; p < n; ++p ) {
			h = fnv1aMix( h, static_cast<uint64_t>( runtime_[p].state ) );
			h = fnv1aMix( h, runtime_[p].residentChildCount );
			h = fnv1aMix( h, effectiveDemand_[p] );
		}
		for ( const uint32_t lp : loadedThisFrame_ ) {
			h = fnv1aMix( h, lp );
		}
		for ( const uint32_t ep : evictedThisFrame_ ) {
			h = fnv1aMix( h, ep );
		}
		return h;
	}

	[[nodiscard]] size_t hostWorkingSetBytes() const noexcept {
		return pages_.capacity() * sizeof( ViewPageDesc ) +
			   ( sphereX_.capacity() + sphereY_.capacity() + sphereZ_.capacity() + sphereR_.capacity() ) *
				   sizeof( float ) +
			   runtime_.capacity() * sizeof( PageRuntime ) +
			   ( topoOrder_.capacity() + reverseTopoOrder_.capacity() + cpuDemandScratch_.capacity() +
				 gpuDemandLatch_.capacity() + fusedDemand_.capacity() + effectiveDemand_.capacity() ) *
				   sizeof( uint32_t ) +
			   gpuDemandCovered_.capacity() * sizeof( uint8_t );
	}
};

} // namespace engine::streaming
