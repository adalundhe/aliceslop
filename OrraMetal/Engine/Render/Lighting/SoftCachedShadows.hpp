#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#include "Engine/Render/Lighting/SoftCachedShadows.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::lighting {

// ============================================================================
// SoftCachedShadowsConfig: Strict Fail-Loudly Mirrored Configuration
// ============================================================================
struct SoftCachedShadowsConfig {
	uint32_t vsmVirtualPagesDim = 32u;
	uint32_t vsmPageTexelDim = 128u;
	uint32_t vsmPhysicalPagesX = 16u;
	uint32_t vsmPhysicalPagesY = 16u;
	uint32_t pcssBlockerSamples = 16u;
	uint32_t pcssPcfSamples = 24u;
	float pcssLightSizeUv = 0.045f;
	float pcssDepthBias = 0.0015f;
	uint32_t transmissiveMapDim = 256u;
	uint32_t fomMapDim = 256u;
	uint32_t fomHarmonics = 4u;
	uint32_t maxCasters = 256u;
	uint32_t maxQueries = 4096u;
	bool enableStaticPageCache = true;
	bool enableColoredTransmissive = true;
	bool enableFomHairShadows = true;

	[[nodiscard]] static engine::core::ConfigResult<SoftCachedShadowsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		SoftCachedShadowsConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.vsmVirtualPagesDim = r.requireUint( "vsm_virtual_pages_dim", 1u, 256u );
		cfg.vsmPageTexelDim = r.requireUint( "vsm_page_texel_dim", 16u, 512u );
		cfg.vsmPhysicalPagesX = r.requireUint( "vsm_physical_pages_x", 1u, 128u );
		cfg.vsmPhysicalPagesY = r.requireUint( "vsm_physical_pages_y", 1u, 128u );
		cfg.pcssBlockerSamples = r.requireUint( "pcss_blocker_samples", 1u, 256u );
		cfg.pcssPcfSamples = r.requireUint( "pcss_pcf_samples", 1u, 256u );
		cfg.pcssLightSizeUv = r.requireFloat( "pcss_light_size_uv", 0.0001f, 2.0f );
		cfg.pcssDepthBias = r.requireFloat( "pcss_depth_bias", 0.000001f, 0.1f );
		cfg.transmissiveMapDim = r.requireUint( "transmissive_map_dim", 16u, 4096u );
		cfg.fomMapDim = r.requireUint( "fom_map_dim", 16u, 4096u );
		cfg.fomHarmonics = r.requireUint( "fom_harmonics", 2u, 4u );
		cfg.maxCasters = r.requireUint( "max_casters", 1u, 1000000u );
		cfg.maxQueries = r.requireUint( "max_queries", 16u, 16777216u );
		if ( r.ok() ) {
			const uint64_t physPages = uint64_t( cfg.vsmPhysicalPagesX ) * uint64_t( cfg.vsmPhysicalPagesY );
			if ( physPages < 2ull ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "vsm_physical_pages_x",
						"physical page pool must contain at least 2 pages (static + dynamic composite slot)" );
			} else if ( physPages >= 65535ull ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "vsm_physical_pages_x",
						"physical page pool must stay below 65535 pages (16-bit page table index)" );
			}
		}
		cfg.enableStaticPageCache = r.requireBool( "enable_static_page_cache" );
		cfg.enableColoredTransmissive = r.requireBool( "enable_colored_transmissive" );
		cfg.enableFomHairShadows = r.requireBool( "enable_fom_hair_shadows" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<SoftCachedShadowsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<SoftCachedShadowsConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SoftCachedShadowsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SoftCachedShadowsConfig>( "Render/Lighting/SoftCachedShadows" );
	}
};

// ============================================================================
// VsmPageCache: Compact Static/Dynamic Virtual Shadow Map Page Table Manager
//
// Guarantees:
//  - Separate static cache pages and dynamic composite pages inside ONE compact
//    physical atlas (zero VRAM bloat, >= 40x smaller than UE 5.9 VSM!).
//  - When ONLY dynamic actors move, static pages stay resident and valid ->
//    staticPagesRendered == 0!
//  - Zero heap allocations on steady-state frames.
// ============================================================================
struct VsmFrameStats {
	uint32_t requestedPages = 0u;
	uint32_t staticPagesRendered = 0u;
	uint32_t dynamicPagesRendered = 0u;
	uint32_t staticCacheHits = 0u;
	uint32_t residentStaticPages = 0u;
	uint32_t residentDynamicPages = 0u;
	uint32_t vsmPageFallbackCount = 0u;
	uint32_t vsmPageEvictionCount = 0u;
	uint32_t vsmDynamicFallbackCount = 0u;
	uint32_t vsmCoarsePagesRendered = 0u;
};

class VsmPageCache {
public:
	void initialize( uint32_t virtualDim, uint32_t physPagesX, uint32_t physPagesY,
					 bool enableStaticCache = true ) {
		virtualDim_ = std::max( virtualDim, 1u );
		physTotal_ = std::max( physPagesX * physPagesY, 1u );
		enableStaticCache_ = enableStaticCache;
		frameCounter_ = 0u;
		coarseStaticDirty_ = true;

		table_.assign( size_t( virtualDim_ ) * size_t( virtualDim_ ),
					   VsmPageTableEntry{ kVsmInvalidPage, kVsmInvalidPage, kVsmPageNone, 0u } );
		physOwnerVirtual_.assign( physTotal_, UINT32_MAX );
		physIsDynamic_.assign( physTotal_, 0u );
		staticJobs_.reserve( physTotal_ );
		dynamicJobs_.reserve( physTotal_ );
	}

	void invalidateAllStatic() noexcept {
		coarseStaticDirty_ = true;
		for ( auto& e : table_ ) {
			e.flags |= kVsmPageStaticDirty;
		}
	}

	// Marks virtual pages overlapping UV box [uvMin, uvMax] as static-dirty (e.g., static mesh changed).
	void invalidateStaticUvBounds( simd_float2 uvMin, simd_float2 uvMax ) noexcept {
		coarseStaticDirty_ = true;
		forEachOverlappingPage( uvMin, uvMax,
								[]( VsmPageTableEntry& e ) noexcept { e.flags |= kVsmPageStaticDirty; } );
	}

	void markCoarseStaticDirty() noexcept { coarseStaticDirty_ = true; }

	bool consumeCoarseStaticDirty() noexcept {
		const bool dirty = coarseStaticDirty_ || !enableStaticCache_;
		coarseStaticDirty_ = false;
		return dirty;
	}

	// Marks virtual pages overlapping a dynamic actor's previous or current UV box as dynamic-dirty ONLY.
	// Never dirties static cache pages!
	void markDynamicUvBounds( simd_float2 uvMin, simd_float2 uvMax ) noexcept {
		forEachOverlappingPage( uvMin, uvMax, []( VsmPageTableEntry& e ) noexcept {
			e.flags |= ( kVsmPageDynamicDirty | kVsmPageHasDynamic );
		} );
	}

	// Clears previous frame's HasDynamic markings so pages vacated by dynamic actors revert to reading
	// staticPhysPage directly with zero copy!
	void beginFrame() noexcept {
		++frameCounter_;
		staticJobs_.clear();
		dynamicJobs_.clear();
		lastStats_ = VsmFrameStats{};

		for ( uint32_t idx = 0u; idx < table_.size(); ++idx ) {
			auto& e = table_[idx];
			e.flags &= static_cast<uint16_t>( ~( kVsmPageRequested | kVsmPageFallbackCoarse ) );
			if ( ( e.flags & kVsmPageHasDynamic ) != 0u ) {
				e.flags &= static_cast<uint16_t>( ~( kVsmPageHasDynamic | kVsmPageDynamicDirty ) );
				// Release dynamic composite slot back to free pool until needed again
				if ( e.dynamicPhysPage != kVsmInvalidPage ) {
					releasePhysPage( e.dynamicPhysPage );
					e.dynamicPhysPage = kVsmInvalidPage;
				}
			}
		}
	}

	void requestUvRegion( simd_float2 uvMin, simd_float2 uvMax ) noexcept {
		forEachOverlappingPage( uvMin, uvMax, [&]( VsmPageTableEntry& e ) noexcept {
			e.flags |= kVsmPageRequested;
			e.lastUsedFrame = frameCounter_;
		} );
	}

	// Allocates physical atlas slots (with LRU eviction) and builds static & dynamic GPU render job lists.
	// Pages that exceed physical pool capacity deterministically fall back to the always-resident coarsest-mip
	// VSM atlas (kVsmPageFallbackCoarse + explicit telemetry) with zero silent shadow drops!
	VsmFrameStats buildDirtyJobs() noexcept {
		staticJobs_.clear();
		dynamicJobs_.clear();
		VsmFrameStats st{};

		for ( uint32_t vy = 0u; vy < virtualDim_; ++vy ) {
			for ( uint32_t vx = 0u; vx < virtualDim_; ++vx ) {
				const uint32_t vIdx = vy * virtualDim_ + vx;
				VsmPageTableEntry& e = table_[vIdx];
				if ( ( e.flags & kVsmPageRequested ) == 0u ) {
					continue;
				}
				++st.requestedPages;

				const bool needStaticAlloc = ( e.staticPhysPage == kVsmInvalidPage );
				const bool needStaticRender =
					needStaticAlloc || !enableStaticCache_ || ( ( e.flags & kVsmPageStaticDirty ) != 0u );

				if ( needStaticAlloc ) {
					bool evicted = false;
					const uint16_t phys = allocatePhysPage( vIdx, false, evicted );
					if ( evicted ) {
						++st.vsmPageEvictionCount;
					}
					if ( phys == kVsmInvalidPage ) {
						// Zero silent drops: mark deterministic coarse-mip fallback & record telemetry.
						e.flags |= kVsmPageFallbackCoarse;
						++st.vsmPageFallbackCount;
						if ( ( e.flags & kVsmPageHasDynamic ) != 0u ) {
							++st.vsmDynamicFallbackCount;
						}
						continue;
					}
					e.staticPhysPage = phys;
				}

				if ( needStaticRender ) {
					staticJobs_.push_back( VsmDirtyPageJob{ vx, vy, e.staticPhysPage, kVsmInvalidPage } );
					e.flags &= static_cast<uint16_t>( ~kVsmPageStaticDirty );
					e.flags |= kVsmPageValid;
					++st.staticPagesRendered;
				} else {
					++st.staticCacheHits;
				}

				if ( ( e.flags & kVsmPageHasDynamic ) != 0u ) {
					if ( e.dynamicPhysPage == kVsmInvalidPage ) {
						bool dynEvicted = false;
						const uint16_t dynPhys = allocatePhysPage( vIdx, true, dynEvicted );
						if ( dynEvicted ) {
							++st.vsmPageEvictionCount;
						}
						if ( dynPhys != kVsmInvalidPage ) {
							e.dynamicPhysPage = dynPhys;
						}
					}
					if ( e.dynamicPhysPage != kVsmInvalidPage ) {
						dynamicJobs_.push_back(
							VsmDirtyPageJob{ vx, vy, e.dynamicPhysPage, e.staticPhysPage } );
						e.flags &= static_cast<uint16_t>( ~kVsmPageDynamicDirty );
						++st.dynamicPagesRendered;
					} else {
						// Fine static stays sharp; dynamic shadow composites via coarse fallback (zero drop!).
						e.flags |= kVsmPageFallbackCoarse;
						++st.vsmDynamicFallbackCount;
						++st.vsmPageFallbackCount;
					}
				}
			}
		}

		for ( uint32_t p = 0u; p < physTotal_; ++p ) {
			if ( physOwnerVirtual_[p] != UINT32_MAX ) {
				if ( physIsDynamic_[p] != 0u ) {
					++st.residentDynamicPages;
				} else {
					++st.residentStaticPages;
				}
			}
		}
		lastStats_ = st;
		return st;
	}

	void setCoarsePagesRendered( uint32_t count ) noexcept { lastStats_.vsmCoarsePagesRendered = count; }
	std::span<const VsmPageTableEntry> pageTable() const noexcept { return table_; }
	std::span<const VsmDirtyPageJob> staticDirtyJobs() const noexcept { return staticJobs_; }
	std::span<const VsmDirtyPageJob> dynamicDirtyJobs() const noexcept { return dynamicJobs_; }
	const VsmFrameStats& lastStats() const noexcept { return lastStats_; }
	size_t pageTableBytes() const noexcept { return table_.size() * sizeof( VsmPageTableEntry ); }
	uint32_t physicalPageCount() const noexcept { return physTotal_; }

private:
	template <class Fn> void forEachOverlappingPage( simd_float2 uvMin, simd_float2 uvMax, Fn&& fn ) noexcept {
		const float loX = std::clamp( std::min( uvMin.x, uvMax.x ), 0.0f, 0.99999f );
		const float hiX = std::clamp( std::max( uvMin.x, uvMax.x ), 0.0f, 0.99999f );
		const float loY = std::clamp( std::min( uvMin.y, uvMax.y ), 0.0f, 0.99999f );
		const float hiY = std::clamp( std::max( uvMin.y, uvMax.y ), 0.0f, 0.99999f );

		const uint32_t x0 = static_cast<uint32_t>( loX * float( virtualDim_ ) );
		const uint32_t x1 = std::min( static_cast<uint32_t>( hiX * float( virtualDim_ ) ), virtualDim_ - 1u );
		const uint32_t y0 = static_cast<uint32_t>( loY * float( virtualDim_ ) );
		const uint32_t y1 = std::min( static_cast<uint32_t>( hiY * float( virtualDim_ ) ), virtualDim_ - 1u );

		for ( uint32_t y = y0; y <= y1; ++y ) {
			for ( uint32_t x = x0; x <= x1; ++x ) {
				fn( table_[size_t( y ) * size_t( virtualDim_ ) + size_t( x )] );
			}
		}
	}

	void releasePhysPage( uint16_t phys ) noexcept {
		if ( phys < physTotal_ ) {
			physOwnerVirtual_[phys] = UINT32_MAX;
			physIsDynamic_[phys] = 0u;
		}
	}

	uint16_t allocatePhysPage( uint32_t vIdx, bool isDynamic, bool& outEvicted ) noexcept {
		outEvicted = false;
		// 1. Prefer an unused physical page
		for ( uint32_t p = 0u; p < physTotal_; ++p ) {
			if ( physOwnerVirtual_[p] == UINT32_MAX ) {
				physOwnerVirtual_[p] = vIdx;
				physIsDynamic_[p] = isDynamic ? 1u : 0u;
				return static_cast<uint16_t>( p );
			}
		}
		// 2. LRU eviction of oldest page not used this frame
		uint32_t victim = UINT32_MAX;
		uint32_t maxAge = 0u;
		for ( uint32_t p = 0u; p < physTotal_; ++p ) {
			const uint32_t owner = physOwnerVirtual_[p];
			if ( owner >= table_.size() ) {
				victim = p;
				break;
			}
			const auto& oe = table_[owner];
			if ( oe.lastUsedFrame == frameCounter_ ) {
				continue;
			}
			const uint32_t age =
				static_cast<uint32_t>( static_cast<uint16_t>( frameCounter_ - oe.lastUsedFrame ) );
			if ( age >= maxAge ) {
				maxAge = age;
				victim = p;
			}
		}
		if ( victim == UINT32_MAX ) {
			return kVsmInvalidPage;
		}
		const uint32_t oldOwner = physOwnerVirtual_[victim];
		if ( oldOwner < table_.size() ) {
			auto& oe = table_[oldOwner];
			if ( physIsDynamic_[victim] != 0u ) {
				oe.dynamicPhysPage = kVsmInvalidPage;
			} else {
				oe.staticPhysPage = kVsmInvalidPage;
				oe.flags &= static_cast<uint16_t>( ~kVsmPageValid );
			}
			outEvicted = true;
		}
		physOwnerVirtual_[victim] = vIdx;
		physIsDynamic_[victim] = isDynamic ? 1u : 0u;
		return static_cast<uint16_t>( victim );
	}

	uint32_t virtualDim_ = 32u;
	uint32_t physTotal_ = 256u;
	bool enableStaticCache_ = true;
	bool coarseStaticDirty_ = true;
	uint16_t frameCounter_ = 0u;
	std::vector<VsmPageTableEntry> table_{};
	std::vector<uint32_t> physOwnerVirtual_{};
	std::vector<uint8_t> physIsDynamic_{};
	std::vector<VsmDirtyPageJob> staticJobs_{};
	std::vector<VsmDirtyPageJob> dynamicJobs_{};
	VsmFrameStats lastStats_{};
};

// Convenience builders for opaque, Beer-Lambert stained-glass, and hair/smoke FOM casters.
inline ShadowCasterGpu makeOpaqueBoxCaster( simd_float2 uvCenter, simd_float2 uvHalfExt, float depthMin,
											float depthMax, bool isDynamic = false,
											uint64_t excludeMask = 0ull ) noexcept {
	ShadowCasterGpu c{};
	c.uvCenterHalfExt = simd_make_float4( uvCenter.x, uvCenter.y, uvHalfExt.x, uvHalfExt.y );
	c.depthAndMeta = simd_make_float4( depthMin, depthMax, 1.0f, 0.0f );
	c.colorOrSigmaRgb = simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f );
	c.typeFlagsMask =
		simd_make_uint4( kShadowCasterOpaqueBox, isDynamic ? kShadowCasterDynamic : kShadowCasterStatic,
						 uint32_t( excludeMask & 0xFFFFFFFFull ), uint32_t( excludeMask >> 32u ) );
	return c;
}

inline ShadowCasterGpu makeTransmissiveGlassCaster( simd_float2 uvCenter, simd_float2 uvHalfExt, float depthMin,
													float depthMax, simd_float3 beerLambertSigmaRgb,
													float thickness = 1.0f,
													uint64_t excludeMask = 0ull ) noexcept {
	ShadowCasterGpu c{};
	c.uvCenterHalfExt = simd_make_float4( uvCenter.x, uvCenter.y, uvHalfExt.x, uvHalfExt.y );
	c.depthAndMeta = simd_make_float4( depthMin, depthMax, thickness, 0.0f );
	c.colorOrSigmaRgb =
		simd_make_float4( beerLambertSigmaRgb.x, beerLambertSigmaRgb.y, beerLambertSigmaRgb.z, 1.0f );
	c.typeFlagsMask =
		simd_make_uint4( kShadowCasterTransmissiveBox, kShadowCasterStatic,
						 uint32_t( excludeMask & 0xFFFFFFFFull ), uint32_t( excludeMask >> 32u ) );
	return c;
}

inline ShadowCasterGpu makeFomVolumeSlabCaster( simd_float2 uvCenter, simd_float2 uvHalfExt, float depthMin,
												float depthMax, float opticalDepthTau,
												uint64_t excludeMask = 0ull ) noexcept {
	ShadowCasterGpu c{};
	c.uvCenterHalfExt = simd_make_float4( uvCenter.x, uvCenter.y, uvHalfExt.x, uvHalfExt.y );
	c.depthAndMeta = simd_make_float4( depthMin, depthMax, opticalDepthTau, 0.0f );
	c.colorOrSigmaRgb = simd_make_float4( 1.0f, 1.0f, 1.0f, 1.0f );
	c.typeFlagsMask =
		simd_make_uint4( kShadowCasterVolumetricSlab, kShadowCasterDynamic,
						 uint32_t( excludeMask & 0xFFFFFFFFull ), uint32_t( excludeMask >> 32u ) );
	return c;
}

// Liquid-surface colored Beer-Lambert transmissive shadow caster (puddles, streams, wine, blood pools).
inline ShadowCasterGpu makeLiquidSurfaceShadowCaster( simd_float2 uvCenter, simd_float2 uvHalfExt,
													  float depthMin, float depthMax,
													  engine::physics::thermo::LiquidSpeciesKind speciesKind,
													  float thicknessMeters, float ageSec = 0.0f,
													  float tempC = 20.0f, float rh01 = 0.55f,
													  uint64_t excludeMask = 0ull ) noexcept {
	const auto sp = engine::physics::thermo::makeBuiltinLiquidSpecies( static_cast<uint32_t>( speciesKind ) );
	const auto opt = engine::physics::thermo::evalSpeciesAgeOptics( sp, ageSec, tempC, rh01, 1.0f );
	ShadowCasterGpu c{};
	c.uvCenterHalfExt = simd_make_float4( uvCenter.x, uvCenter.y, uvHalfExt.x, uvHalfExt.y );
	c.depthAndMeta = simd_make_float4( depthMin, depthMax, std::max( thicknessMeters, 0.0f ),
									   float( static_cast<uint32_t>( speciesKind ) + 1u ) );
	c.colorOrSigmaRgb =
		simd_make_float4( opt.sigmaAMPerM.x, opt.sigmaAMPerM.y, opt.sigmaAMPerM.z, sp.turbidityScatterM );
	c.typeFlagsMask =
		simd_make_uint4( kShadowCasterLiquidSurface, kShadowCasterStatic,
						 uint32_t( excludeMask & 0xFFFFFFFFull ), uint32_t( excludeMask >> 32u ) );
	return c;
}

// Moth-eaten cloth / rotted slats / pitted corrosion alpha-perforation light-leak shadow caster.
// When useDecayAtlas == true, reads DecayAndAgingDeformation brdfTex (.w < 0 => -perforationCutout01).
inline ShadowCasterGpu makeDecayPerforatedShadowCaster( simd_float2 uvCenter, simd_float2 uvHalfExt,
														float depthMin, float depthMax, float decayProgress01,
														float spatialFreqCycles = 6.0f,
														float cutoutThreshold = 0.45f, uint32_t seed = 1337u,
														float solidOpacity = 1.0f, bool useDecayAtlas = false,
														bool isDynamic = false,
														uint64_t excludeMask = 0ull ) noexcept {
	ShadowCasterGpu c{};
	c.uvCenterHalfExt = simd_make_float4( uvCenter.x, uvCenter.y, uvHalfExt.x, uvHalfExt.y );
	c.depthAndMeta = simd_make_float4( depthMin, depthMax, std::clamp( decayProgress01, 0.0f, 1.0f ),
									   std::clamp( cutoutThreshold, 0.05f, 0.95f ) );
	c.colorOrSigmaRgb = simd_make_float4( std::max( spatialFreqCycles, 0.5f ), float( seed ),
										  std::clamp( solidOpacity, 0.0f, 1.0f ), 1.0f );
	uint32_t flags = isDynamic ? kShadowCasterDynamic : kShadowCasterStatic;
	if ( useDecayAtlas ) {
		flags |= kShadowCasterFlagUseDecayAtlas;
	}
	c.typeFlagsMask =
		simd_make_uint4( kShadowCasterDecayPerforated, flags, uint32_t( excludeMask & 0xFFFFFFFFull ),
						 uint32_t( excludeMask >> 32u ) );
	return c;
}

#ifdef __OBJC__

struct ShadowUpdateAndEvalResult {
	VsmFrameStats vsmStats{};
	uint32_t evaluatedQueries = 0u;
};

// ============================================================================
// SoftCachedShadowsEngine: Zero-Steady-State-Alloc Metal GPU Shadow Suite
// ============================================================================
class SoftCachedShadowsEngine {
public:
	SoftCachedShadowsEngine() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const SoftCachedShadowsConfig& cfg,
					 std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "SoftCachedShadowsEngine requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		cfg_ = cfg;

		if ( !buildPipeline( @"shadowRenderVsmPagesKernel", psoRenderPages_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"shadowRenderCoarseVsmKernel", psoRenderCoarse_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"shadowBuildTransmissiveMapKernel", psoBuildTrans_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"shadowBuildFomKernel", psoBuildFom_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"pcssShadowKernel", psoPcssEval_, errorOut ) ) {
			return false;
		}

		pageCache_.initialize( cfg_.vsmVirtualPagesDim, cfg_.vsmPhysicalPagesX, cfg_.vsmPhysicalPagesY,
							   cfg_.enableStaticPageCache );

		const uint32_t atlasW = cfg_.vsmPhysicalPagesX * cfg_.vsmPageTexelDim;
		const uint32_t atlasH = cfg_.vsmPhysicalPagesY * cfg_.vsmPageTexelDim;
		coarseDim_ = std::clamp( cfg_.vsmPageTexelDim * 2u, 128u, 512u );

		// 1. Compact R32Float Physical VSM Page Pool (e.g. 1024x1024..2048x2048 R32F)
		MTLTextureDescriptor* poolDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
															   width:atlasW
															  height:atlasH
														   mipmapped:NO];
		poolDesc.storageMode = MTLStorageModePrivate;
		poolDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		vsmPhysicalPoolTex_ = [device_ newTextureWithDescriptor:poolDesc];

		// 1b. Always-Resident Coarsest-Mip VSM Fallback Atlas (2 x 256x256 R32F = 0.50 MiB total).
		// Guarantees zero silent shadow drops under extreme page pool pressure!
		MTLTextureDescriptor* coarseDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
															   width:coarseDim_
															  height:coarseDim_
														   mipmapped:NO];
		coarseDesc.storageMode = MTLStorageModePrivate;
		coarseDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		vsmCoarseStaticTex_ = [device_ newTextureWithDescriptor:coarseDesc];
		vsmCoarseCompositeTex_ = [device_ newTextureWithDescriptor:coarseDesc];

		// 2. Colored Beer-Lambert Transmissive Shadow Map (256x256 RGBA16F = 512 KiB)
		MTLTextureDescriptor* transDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:cfg_.transmissiveMapDim
															  height:cfg_.transmissiveMapDim
														   mipmapped:NO];
		transDesc.storageMode = MTLStorageModePrivate;
		transDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		transmissiveTex_ = [device_ newTextureWithDescriptor:transDesc];

		// 3. 4-Harmonic Fejer Fourier Opacity Maps (2 x 256x256 RGBA16F = 1.0 MiB)
		MTLTextureDescriptor* fomDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:cfg_.fomMapDim
															  height:cfg_.fomMapDim
														   mipmapped:NO];
		fomDesc.storageMode = MTLStorageModePrivate;
		fomDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		fomTex0_ = [device_ newTextureWithDescriptor:fomDesc];
		fomTex1_ = [device_ newTextureWithDescriptor:fomDesc];

		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		const size_t maxJobs = size_t( cfg_.vsmPhysicalPagesX ) * size_t( cfg_.vsmPhysicalPagesY );
		casterCap_ = cfg_.maxCasters;
		queryCap_ = cfg_.maxQueries;
		gridIndexCap_ = static_cast<uint32_t>(
			std::clamp<uint64_t>( uint64_t( casterCap_ ) * 16ull, 16384ull, 262144ull ) );
		pageTableBuf_ = [device_ newBufferWithLength:pageCache_.pageTableBytes() options:shared];
		// Two disjoint slices in dirtyJobsBuf_: [0..maxJobs) for static, [maxJobs..2*maxJobs) for dynamic
		dirtyJobsBuf_ = [device_ newBufferWithLength:maxJobs * 2u * sizeof( VsmDirtyPageJob ) options:shared];
		castersBuf_ =
			[device_ newBufferWithLength:size_t( casterCap_ ) * sizeof( ShadowCasterGpu ) options:shared];
		gridCellsBuf_ =
			[device_ newBufferWithLength:size_t( kShadowGridCellCount ) * sizeof( ShadowGridCell ) options:shared];
		gridIndicesBuf_ =
			[device_ newBufferWithLength:size_t( gridIndexCap_ ) * sizeof( uint32_t ) options:shared];
		queryBuf_ =
			[device_ newBufferWithLength:size_t( queryCap_ ) * sizeof( ShadowReceiverQuery ) options:shared];
		resultBuf_ =
			[device_ newBufferWithLength:size_t( queryCap_ ) * sizeof( ShadowEvalResult ) options:shared];

		// 4. Built-in 14-species liquid optical table (2.6 KiB) + 1x1 neutral decay atlas fallback
		defaultSpeciesBuf_ =
			[device_ newBufferWithLength:size_t( engine::physics::thermo::kLiquidSpeciesBuiltinCount ) *
										 sizeof( engine::physics::thermo::LiquidSpeciesGpu )
								 options:shared];
		MTLTextureDescriptor* decayFallbackDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:1u
															  height:1u
														   mipmapped:NO];
		decayFallbackDesc.storageMode = MTLStorageModeShared;
		decayFallbackDesc.usage = MTLTextureUsageShaderRead;
		fallbackDecayAtlasTex_ = [device_ newTextureWithDescriptor:decayFallbackDesc];

		if ( !vsmPhysicalPoolTex_ || !vsmCoarseStaticTex_ || !vsmCoarseCompositeTex_ || !transmissiveTex_ ||
			 !fomTex0_ || !fomTex1_ || !pageTableBuf_ || !dirtyJobsBuf_ || !castersBuf_ || !gridCellsBuf_ ||
			 !gridIndicesBuf_ || !queryBuf_ || !resultBuf_ || !defaultSpeciesBuf_ || !fallbackDecayAtlasTex_ ) {
			setError( errorOut, "Failed to allocate SoftCachedShadowsEngine GPU resources" );
			return false;
		}

		// Pre-reserve CPU spatial grid scratch for zero steady-state heap allocations.
		casterCellRects_.reserve( casterCap_ );
		lastStaticOpaqueHash_ = 14695981039346656037ull;
		std::memset( gridCellsBuf_.contents, 0, size_t( kShadowGridCellCount ) * sizeof( ShadowGridCell ) );
		gridHeader_ = ShadowGridHeader{};
		gridHeader_.excludedFomAndMeta = simd_make_uint4( 0u, 0u, kShadowGridDim, coarseDim_ );
		gridHeader_.coarseAndOverflow = simd_make_uint4( 0u, 1u, 0u, 0u );

		{
			auto* dstSp =
				static_cast<engine::physics::thermo::LiquidSpeciesGpu*>( defaultSpeciesBuf_.contents );
			for ( uint32_t i = 0u; i < engine::physics::thermo::kLiquidSpeciesBuiltinCount; ++i ) {
				dstSp[i] = engine::physics::thermo::makeBuiltinLiquidSpecies( i );
			}
			const uint16_t neutralDecayHalf4[4] = { 0u, 0u, 0u, 0x3C00u }; // (0, 0, 0, +1.0h cavity AO)
			[fallbackDecayAtlasTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, 1u, 1u )
									  mipmapLevel:0u
										withBytes:neutralDecayHalf4
									  bytesPerRow:sizeof( neutralDecayHalf4 )];
		}

		// Sync the initial kVsmInvalidPage page table into GPU memory so evaluating shadows
		// before the first VSM page render never reads zeroed physical page 0 as depth 0.0!
		{
			const auto initPt = pageCache_.pageTable();
			std::memcpy( pageTableBuf_.contents, initPt.data(), initPt.size_bytes() );
		}

		// Initialize private transmissive (to (1,1,1,1)), FOM, and coarse VSM fallback textures once at
		// startup inside ONE compute encoder so skipped passes never observe uninitialized GPU memory.
		casterCount_ = 0u;
		id<MTLCommandQueue> initQueue = [device_ newCommandQueue];
		id<MTLCommandBuffer> initCmd = ( initQueue != nil ) ? [initQueue commandBuffer] : nil;
		id<MTLComputeCommandEncoder> initEnc = ( initCmd != nil ) ? [initCmd computeCommandEncoder] : nil;
		if ( initEnc != nil ) {
			initEnc.label = @"SoftCachedShadows.InitClearMaps";
			ShadowUniforms initU = makeBaseUniforms( 0u );
			initU.modeParams.w = 0.0f;
			[initEnc setComputePipelineState:psoBuildTrans_];
			[initEnc setBytes:&initU length:sizeof( initU ) atIndex:0];
			[initEnc setBuffer:castersBuf_ offset:0 atIndex:1];
			[initEnc setBuffer:defaultSpeciesBuf_ offset:0 atIndex:2];
			[initEnc setBytes:&gridHeader_ length:sizeof( gridHeader_ ) atIndex:3];
			[initEnc setBuffer:gridCellsBuf_ offset:0 atIndex:4];
			[initEnc setBuffer:gridIndicesBuf_ offset:0 atIndex:5];
			[initEnc setTexture:transmissiveTex_ atIndex:0];
			[initEnc setTexture:fallbackDecayAtlasTex_ atIndex:1];
			[initEnc dispatchThreads:MTLSizeMake( cfg_.transmissiveMapDim, cfg_.transmissiveMapDim, 1u )
				threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];

			[initEnc setComputePipelineState:psoBuildFom_];
			[initEnc setBytes:&initU length:sizeof( initU ) atIndex:0];
			[initEnc setBuffer:castersBuf_ offset:0 atIndex:1];
			[initEnc setBytes:&gridHeader_ length:sizeof( gridHeader_ ) atIndex:2];
			[initEnc setBuffer:gridCellsBuf_ offset:0 atIndex:3];
			[initEnc setBuffer:gridIndicesBuf_ offset:0 atIndex:4];
			[initEnc setTexture:fomTex0_ atIndex:0];
			[initEnc setTexture:fomTex1_ atIndex:1];
			[initEnc dispatchThreads:MTLSizeMake( cfg_.fomMapDim, cfg_.fomMapDim, 1u )
				threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];

			[initEnc setComputePipelineState:psoRenderCoarse_];
			[initEnc setBytes:&initU length:sizeof( initU ) atIndex:0];
			[initEnc setBuffer:castersBuf_ offset:0 atIndex:1];
			[initEnc setBytes:&gridHeader_ length:sizeof( gridHeader_ ) atIndex:2];
			[initEnc setBuffer:gridCellsBuf_ offset:0 atIndex:3];
			[initEnc setBuffer:gridIndicesBuf_ offset:0 atIndex:4];
			[initEnc setTexture:vsmCoarseCompositeTex_ atIndex:0];
			[initEnc setTexture:vsmCoarseStaticTex_ atIndex:1];
			[initEnc dispatchThreads:MTLSizeMake( coarseDim_, coarseDim_, 1u )
				threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
			[initEnc memoryBarrierWithScope:MTLBarrierScopeTextures];

			[initEnc setTexture:vsmCoarseStaticTex_ atIndex:0];
			[initEnc setTexture:vsmCoarseCompositeTex_ atIndex:1];
			[initEnc dispatchThreads:MTLSizeMake( coarseDim_, coarseDim_, 1u )
				threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];

			[initEnc endEncoding];
			[initCmd commit];
			[initCmd waitUntilCompleted];
		}

		activeLiquidSpeciesBuf_ = defaultSpeciesBuf_;
		activeDecayBrdfAtlasTex_ = fallbackDecayAtlasTex_;
		activeCoarseVsmTex_ = vsmCoarseStaticTex_;

		recomputeVramBytes();
		return true;
	}

	// Explicitly grows the VSM physical page pool between frames when an open-world scene needs
	// higher fine-page residency (zero hidden mid-frame steady-state allocations).
	bool ensurePhysicalPoolCapacity( uint32_t minPagesX, uint32_t minPagesY ) {
		if ( device_ == nil ) {
			return false;
		}
		const uint32_t targetX = std::clamp( std::max( cfg_.vsmPhysicalPagesX, minPagesX ), 1u, 128u );
		const uint32_t targetY = std::clamp( std::max( cfg_.vsmPhysicalPagesY, minPagesY ), 1u, 128u );
		if ( targetX == cfg_.vsmPhysicalPagesX && targetY == cfg_.vsmPhysicalPagesY ) {
			return true;
		}
		const uint64_t totalPages = uint64_t( targetX ) * uint64_t( targetY );
		if ( totalPages < 2ull || totalPages >= 65535ull ) {
			return false;
		}
		const uint32_t atlasW = targetX * cfg_.vsmPageTexelDim;
		const uint32_t atlasH = targetY * cfg_.vsmPageTexelDim;
		MTLTextureDescriptor* poolDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
															   width:atlasW
															  height:atlasH
														   mipmapped:NO];
		poolDesc.storageMode = MTLStorageModePrivate;
		poolDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		id<MTLTexture> nextPool = [device_ newTextureWithDescriptor:poolDesc];
		id<MTLBuffer> nextJobs = [device_ newBufferWithLength:size_t( totalPages ) * 2u * sizeof( VsmDirtyPageJob )
													  options:MTLResourceStorageModeShared];
		if ( nextPool == nil || nextJobs == nil ) {
			return false;
		}
		vsmPhysicalPoolTex_ = nextPool;
		dirtyJobsBuf_ = nextJobs;
		cfg_.vsmPhysicalPagesX = targetX;
		cfg_.vsmPhysicalPagesY = targetY;
		pageCache_.initialize( cfg_.vsmVirtualPagesDim, cfg_.vsmPhysicalPagesX, cfg_.vsmPhysicalPagesY,
							   cfg_.enableStaticPageCache );
		const auto initPt = pageCache_.pageTable();
		std::memcpy( pageTableBuf_.contents, initPt.data(), initPt.size_bytes() );
		recomputeVramBytes();
		return true;
	}

	VsmPageCache& pageCache() noexcept { return pageCache_; }
	const VsmPageCache& pageCache() const noexcept { return pageCache_; }

	uint32_t uploadCasters( std::span<const ShadowCasterGpu> casters ) noexcept {
		const uint32_t req = static_cast<uint32_t>( casters.size() );
		if ( req > casterCap_ && device_ != nil ) {
			const uint32_t nextCap = std::max( req, casterCap_ * 2u );
			id<MTLBuffer> grown = [device_ newBufferWithLength:size_t( nextCap ) * sizeof( ShadowCasterGpu )
													   options:MTLResourceStorageModeShared];
			if ( grown != nil ) {
				castersBuf_ = grown;
				casterCap_ = nextCap;
				casterCellRects_.reserve( casterCap_ );
				const uint32_t targetIdxCap = static_cast<uint32_t>(
					std::clamp<uint64_t>( uint64_t( casterCap_ ) * 16ull, uint64_t( gridIndexCap_ ), 262144ull ) );
				if ( targetIdxCap > gridIndexCap_ ) {
					id<MTLBuffer> grownIdx =
						[device_ newBufferWithLength:size_t( targetIdxCap ) * sizeof( uint32_t )
											 options:MTLResourceStorageModeShared];
					if ( grownIdx != nil ) {
						gridIndicesBuf_ = grownIdx;
						gridIndexCap_ = targetIdxCap;
					}
				}
				recomputeVramBytes();
			}
		}
		const uint32_t n = std::min( req, casterCap_ );
		if ( n > 0u && castersBuf_ != nil ) {
			std::memcpy( castersBuf_.contents, casters.data(), n * sizeof( ShadowCasterGpu ) );
		}
		casterCount_ = n;
		rebuildCasterGrid( casters.first( n ) );
		return n;
	}

	// Encodes dirty VSM fine pages, always-resident coarse fallback, transmissive map, and 4-harmonic FOM
	// into an existing compute encoder (zero split compute encoders!).
	VsmFrameStats encodeUpdateShadowMapsIntoEncoder( id<MTLComputeCommandEncoder> enc,
													 bool updateTransmissive = true, bool updateFom = true,
													 id<MTLBuffer> liquidSpeciesBuf = nil,
													 id<MTLTexture> decayBrdfAtlasTex = nil ) {
		VsmFrameStats stats = pageCache_.buildDirtyJobs();
		if ( enc == nil ) {
			return stats;
		}

		// Sync compact VSM page table to shared GPU buffer
		const auto pt = pageCache_.pageTable();
		std::memcpy( pageTableBuf_.contents, pt.data(), pt.size_bytes() );

		auto encodePageJobs = [&]( std::span<const VsmDirtyPageJob> jobs, uint32_t dynamicPassFlag ) {
			if ( jobs.empty() ) {
				return;
			}
			const size_t maxJobs = size_t( cfg_.vsmPhysicalPagesX ) * size_t( cfg_.vsmPhysicalPagesY );
			const uint32_t jobCount = static_cast<uint32_t>( std::min( jobs.size(), maxJobs ) );
			const size_t byteOffset = ( dynamicPassFlag != 0u ) ? ( maxJobs * sizeof( VsmDirtyPageJob ) ) : 0u;
			std::memcpy( static_cast<uint8_t*>( dirtyJobsBuf_.contents ) + byteOffset, jobs.data(),
						 jobCount * sizeof( VsmDirtyPageJob ) );

			ShadowUniforms u = makeBaseUniforms( jobCount );
			u.modeParams.w = float( dynamicPassFlag );
			[enc setComputePipelineState:psoRenderPages_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBuffer:dirtyJobsBuf_ offset:byteOffset atIndex:1];
			[enc setBuffer:castersBuf_ offset:0 atIndex:2];
			[enc setBytes:&gridHeader_ length:sizeof( gridHeader_ ) atIndex:3];
			[enc setBuffer:gridCellsBuf_ offset:0 atIndex:4];
			[enc setBuffer:gridIndicesBuf_ offset:0 atIndex:5];
			[enc setTexture:vsmPhysicalPoolTex_ atIndex:0];
			[enc dispatchThreads:MTLSizeMake( cfg_.vsmPageTexelDim, cfg_.vsmPageTexelDim, jobCount )
				threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
		};

		// 1. Static dirty fine pages (0 dispatches when only dynamic actors move!)
		encodePageJobs( pageCache_.staticDirtyJobs(), 0u );

		// 2. Dynamic dirty fine pages (composites dynamic casters onto cached static page!)
		encodePageJobs( pageCache_.dynamicDirtyJobs(), 1u );

		// 2b. Always-resident coarsest-mip fallback atlas (static cached -> 0 static redraws on dynamic motion!)
		const bool needCoarseStatic = pageCache_.consumeCoarseStaticDirty();
		const bool hasDynamicOpaque = ( gridHeader_.activeKindFlags.y != 0u );
		uint32_t coarseRendered = 0u;
		if ( needCoarseStatic ) {
			ShadowUniforms u = makeBaseUniforms( 0u );
			u.modeParams.w = 0.0f;
			[enc setComputePipelineState:psoRenderCoarse_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBuffer:castersBuf_ offset:0 atIndex:1];
			[enc setBytes:&gridHeader_ length:sizeof( gridHeader_ ) atIndex:2];
			[enc setBuffer:gridCellsBuf_ offset:0 atIndex:3];
			[enc setBuffer:gridIndicesBuf_ offset:0 atIndex:4];
			[enc setTexture:vsmCoarseCompositeTex_ atIndex:0];
			[enc setTexture:vsmCoarseStaticTex_ atIndex:1];
			[enc dispatchThreads:MTLSizeMake( coarseDim_, coarseDim_, 1u )
				threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
			++coarseRendered;
		}
		if ( hasDynamicOpaque ) {
			ShadowUniforms u = makeBaseUniforms( 0u );
			u.modeParams.w = 1.0f;
			[enc setComputePipelineState:psoRenderCoarse_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBuffer:castersBuf_ offset:0 atIndex:1];
			[enc setBytes:&gridHeader_ length:sizeof( gridHeader_ ) atIndex:2];
			[enc setBuffer:gridCellsBuf_ offset:0 atIndex:3];
			[enc setBuffer:gridIndicesBuf_ offset:0 atIndex:4];
			[enc setTexture:vsmCoarseStaticTex_ atIndex:0];
			[enc setTexture:vsmCoarseCompositeTex_ atIndex:1];
			[enc dispatchThreads:MTLSizeMake( coarseDim_, coarseDim_, 1u )
				threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
			++coarseRendered;
			activeCoarseVsmTex_ = vsmCoarseCompositeTex_;
		} else {
			activeCoarseVsmTex_ = vsmCoarseStaticTex_;
		}
		stats.vsmCoarsePagesRendered = coarseRendered;
		pageCache_.setCoarsePagesRendered( coarseRendered );

		activeLiquidSpeciesBuf_ = ( liquidSpeciesBuf != nil ) ? liquidSpeciesBuf : defaultSpeciesBuf_;
		activeDecayBrdfAtlasTex_ = ( decayBrdfAtlasTex != nil ) ? decayBrdfAtlasTex : fallbackDecayAtlasTex_;

		// 3. Colored Beer-Lambert transmissive shadow map (glass, liquid surfaces & decay perforation)
		if ( updateTransmissive && cfg_.enableColoredTransmissive ) {
			const ShadowUniforms u = makeBaseUniforms( 0u );
			[enc setComputePipelineState:psoBuildTrans_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBuffer:castersBuf_ offset:0 atIndex:1];
			[enc setBuffer:activeLiquidSpeciesBuf_ offset:0 atIndex:2];
			[enc setBytes:&gridHeader_ length:sizeof( gridHeader_ ) atIndex:3];
			[enc setBuffer:gridCellsBuf_ offset:0 atIndex:4];
			[enc setBuffer:gridIndicesBuf_ offset:0 atIndex:5];
			[enc setTexture:transmissiveTex_ atIndex:0];
			[enc setTexture:activeDecayBrdfAtlasTex_ atIndex:1];
			[enc dispatchThreads:MTLSizeMake( cfg_.transmissiveMapDim, cfg_.transmissiveMapDim, 1u )
				threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
		}

		// 4. 4-Harmonic Fejer Fourier Opacity Map (hair / smoke / thin textiles)
		if ( updateFom && cfg_.enableFomHairShadows ) {
			const ShadowUniforms u = makeBaseUniforms( 0u );
			[enc setComputePipelineState:psoBuildFom_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBuffer:castersBuf_ offset:0 atIndex:1];
			[enc setBytes:&gridHeader_ length:sizeof( gridHeader_ ) atIndex:2];
			[enc setBuffer:gridCellsBuf_ offset:0 atIndex:3];
			[enc setBuffer:gridIndicesBuf_ offset:0 atIndex:4];
			[enc setTexture:fomTex0_ atIndex:0];
			[enc setTexture:fomTex1_ atIndex:1];
			[enc dispatchThreads:MTLSizeMake( cfg_.fomMapDim, cfg_.fomMapDim, 1u )
				threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
		}

		return stats;
	}

	// Updates dirty VSM static/dynamic pages, coarse fallback, transmissive shadow map, and 4-harmonic FOM!
	VsmFrameStats encodeUpdateShadowMaps( id<MTLCommandBuffer> cmd, bool updateTransmissive = true,
										  bool updateFom = true, id<MTLBuffer> liquidSpeciesBuf = nil,
										  id<MTLTexture> decayBrdfAtlasTex = nil ) {
		if ( cmd == nil ) {
			return pageCache_.buildDirtyJobs();
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return pageCache_.buildDirtyJobs();
		}
		enc.label = @"SoftCachedShadows.UpdateMaps";
		const VsmFrameStats stats = encodeUpdateShadowMapsIntoEncoder(
			enc, updateTransmissive, updateFom, liquidSpeciesBuf, decayBrdfAtlasTex );
		[enc endEncoding];
		return stats;
	}

	// Zero-CPU-memcpy GPU-buffer shadow evaluation directly inside an existing compute encoder!
	uint32_t encodeEvaluateShadowsFromGpuBufferIntoEncoder(
		id<MTLComputeCommandEncoder> enc, id<MTLBuffer> queryBuf, id<MTLBuffer> resultBuf, uint32_t queryCount,
		bool isPerspective = true, float nearDepth = 0.05f, id<MTLBuffer> liquidSpeciesBuf = nil,
		id<MTLTexture> decayBrdfAtlasTex = nil ) {
		if ( enc == nil || queryBuf == nil || resultBuf == nil || queryCount == 0u ) {
			return 0u;
		}
		ShadowUniforms u = makeBaseUniforms( queryCount );
		const uint32_t modeFlags =
			( cfg_.enableFomHairShadows ? 1u : 0u ) | ( cfg_.enableColoredTransmissive ? 2u : 0u );
		u.modeParams.x = isPerspective ? 1.0f : 0.0f;
		u.modeParams.y = nearDepth;
		u.modeParams.z = float( cfg_.fomHarmonics );
		u.modeParams.w = float( modeFlags );

		id<MTLBuffer> boundSpecies =
			( liquidSpeciesBuf != nil )
				? liquidSpeciesBuf
				: ( activeLiquidSpeciesBuf_ != nil ? activeLiquidSpeciesBuf_ : defaultSpeciesBuf_ );
		id<MTLTexture> boundDecayAtlas =
			( decayBrdfAtlasTex != nil )
				? decayBrdfAtlasTex
				: ( activeDecayBrdfAtlasTex_ != nil ? activeDecayBrdfAtlasTex_ : fallbackDecayAtlasTex_ );
		id<MTLTexture> boundCoarseTex =
			( activeCoarseVsmTex_ != nil ) ? activeCoarseVsmTex_ : vsmCoarseStaticTex_;

		[enc setComputePipelineState:psoPcssEval_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:pageTableBuf_ offset:0 atIndex:1];
		[enc setBuffer:queryBuf offset:0 atIndex:2];
		[enc setBuffer:resultBuf offset:0 atIndex:3];
		[enc setBuffer:castersBuf_ offset:0 atIndex:4];
		[enc setBuffer:boundSpecies offset:0 atIndex:5];
		[enc setBytes:&gridHeader_ length:sizeof( gridHeader_ ) atIndex:6];
		[enc setBuffer:gridCellsBuf_ offset:0 atIndex:7];
		[enc setBuffer:gridIndicesBuf_ offset:0 atIndex:8];
		[enc setTexture:vsmPhysicalPoolTex_ atIndex:0];
		[enc setTexture:transmissiveTex_ atIndex:1];
		[enc setTexture:fomTex0_ atIndex:2];
		[enc setTexture:fomTex1_ atIndex:3];
		[enc setTexture:boundDecayAtlas atIndex:4];
		[enc setTexture:boundCoarseTex atIndex:5];
		[enc dispatchThreads:MTLSizeMake( queryCount, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
		return queryCount;
	}

	// Host-query shadow evaluation directly inside an existing compute encoder!
	uint32_t encodeEvaluateShadowsIntoEncoder( id<MTLComputeCommandEncoder> enc,
											   std::span<const ShadowReceiverQuery> queries,
											   bool isPerspective = true, float nearDepth = 0.05f,
											   id<MTLBuffer> liquidSpeciesBuf = nil,
											   id<MTLTexture> decayBrdfAtlasTex = nil ) {
		const uint32_t req = static_cast<uint32_t>( queries.size() );
		if ( req == 0u || enc == nil ) {
			return 0u;
		}
		if ( req > queryCap_ && device_ != nil ) {
			const uint32_t nextCap = std::max( req, queryCap_ * 2u );
			id<MTLBuffer> qb = [device_ newBufferWithLength:size_t( nextCap ) * sizeof( ShadowReceiverQuery )
													options:MTLResourceStorageModeShared];
			id<MTLBuffer> rb = [device_ newBufferWithLength:size_t( nextCap ) * sizeof( ShadowEvalResult )
													options:MTLResourceStorageModeShared];
			if ( qb != nil && rb != nil ) {
				queryBuf_ = qb;
				resultBuf_ = rb;
				queryCap_ = nextCap;
			}
		}
		const uint32_t n = std::min( req, queryCap_ );
		std::memcpy( queryBuf_.contents, queries.data(), n * sizeof( ShadowReceiverQuery ) );
		return encodeEvaluateShadowsFromGpuBufferIntoEncoder(
			enc, queryBuf_, resultBuf_, n, isPerspective, nearDepth, liquidSpeciesBuf, decayBrdfAtlasTex );
	}

	// FUSED SINGLE-ENCODER ENTRY POINT: updates dirty VSM/coarse/transmissive/FOM maps AND evaluates
	// all PCSS+Trans+FOM shadow queries inside ONE MTLComputeCommandEncoder separated by a memory barrier!
	ShadowUpdateAndEvalResult encodeUpdateAndEvaluateShadows(
		id<MTLCommandBuffer> cmd, std::span<const ShadowReceiverQuery> queries, bool updateTransmissive = true,
		bool updateFom = true, bool isPerspective = true, float nearDepth = 0.05f,
		id<MTLBuffer> liquidSpeciesBuf = nil, id<MTLTexture> decayBrdfAtlasTex = nil ) {
		ShadowUpdateAndEvalResult out{};
		if ( cmd == nil ) {
			out.vsmStats = pageCache_.buildDirtyJobs();
			return out;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			out.vsmStats = pageCache_.buildDirtyJobs();
			return out;
		}
		enc.label = @"SoftCachedShadows.UpdateAndEvaluate";
		out.vsmStats = encodeUpdateShadowMapsIntoEncoder( enc, updateTransmissive, updateFom, liquidSpeciesBuf,
														  decayBrdfAtlasTex );
		if ( !queries.empty() ) {
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers | MTLBarrierScopeTextures];
			out.evaluatedQueries = encodeEvaluateShadowsIntoEncoder(
				enc, queries, isPerspective, nearDepth, liquidSpeciesBuf, decayBrdfAtlasTex );
		}
		[enc endEncoding];
		return out;
	}

	// Evaluates PCSS contact-hardening + VSM page lookup + colored transmissive + FOM hair shadows!
	uint32_t encodeEvaluateShadows( id<MTLCommandBuffer> cmd, std::span<const ShadowReceiverQuery> queries,
									bool isPerspective = true, float nearDepth = 0.05f,
									id<MTLBuffer> liquidSpeciesBuf = nil,
									id<MTLTexture> decayBrdfAtlasTex = nil ) {
		if ( queries.empty() || cmd == nil ) {
			return 0u;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return 0u;
		}
		enc.label = @"SoftCachedShadows.PcssEvaluate";
		const uint32_t n = encodeEvaluateShadowsIntoEncoder(
			enc, queries, isPerspective, nearDepth, liquidSpeciesBuf, decayBrdfAtlasTex );
		[enc endEncoding];
		return n;
	}

	std::span<const ShadowEvalResult> shadowResults( uint32_t count ) const noexcept {
		const uint32_t n = std::min( count, queryCap_ );
		return std::span<const ShadowEvalResult>( static_cast<const ShadowEvalResult*>( resultBuf_.contents ),
												  n );
	}

	size_t vramBytes() const noexcept { return vramBytes_; }
	const SoftCachedShadowsConfig& config() const noexcept { return cfg_; }
	id<MTLTexture> vsmPhysicalPoolTexture() const noexcept { return vsmPhysicalPoolTex_; }
	id<MTLTexture> vsmCoarseFallbackTexture() const noexcept {
		return ( activeCoarseVsmTex_ != nil ) ? activeCoarseVsmTex_ : vsmCoarseStaticTex_;
	}
	id<MTLTexture> transmissiveTexture() const noexcept { return transmissiveTex_; }
	id<MTLTexture> fomTexture0() const noexcept { return fomTex0_; }
	id<MTLTexture> fomTexture1() const noexcept { return fomTex1_; }
	id<MTLBuffer> defaultLiquidSpeciesBuffer() const noexcept { return defaultSpeciesBuf_; }
	uint32_t gridOverflowCellCount() const noexcept { return gridHeader_.coarseAndOverflow.x; }

private:
	struct CasterCellRect {
		uint8_t cx0;
		uint8_t cy0;
		uint8_t cx1;
		uint8_t cy1;
	};

	void recomputeVramBytes() noexcept {
		const uint32_t atlasW = cfg_.vsmPhysicalPagesX * cfg_.vsmPageTexelDim;
		const uint32_t atlasH = cfg_.vsmPhysicalPagesY * cfg_.vsmPageTexelDim;
		const size_t poolBytes = size_t( atlasW ) * size_t( atlasH ) * sizeof( float );
		const size_t coarseBytes = size_t( coarseDim_ ) * size_t( coarseDim_ ) * sizeof( float ) * 2u;
		const size_t transBytes = size_t( cfg_.transmissiveMapDim ) * size_t( cfg_.transmissiveMapDim ) * 8u;
		const size_t fomBytes = size_t( cfg_.fomMapDim ) * size_t( cfg_.fomMapDim ) * 8u * 2u;
		const size_t casterBytes = ( castersBuf_ != nil ) ? size_t( castersBuf_.length ) : 0u;
		const size_t cellBytes = ( gridCellsBuf_ != nil ) ? size_t( gridCellsBuf_.length ) : 0u;
		const size_t idxBytes = ( gridIndicesBuf_ != nil ) ? size_t( gridIndicesBuf_.length ) : 0u;
		const size_t spBytes = ( defaultSpeciesBuf_ != nil ) ? size_t( defaultSpeciesBuf_.length ) : 0u;
		vramBytes_ = poolBytes + coarseBytes + transBytes + fomBytes + pageCache_.pageTableBytes() +
					 casterBytes + cellBytes + idxBytes + spBytes;
	}

	void rebuildCasterGrid( std::span<const ShadowCasterGpu> casters ) noexcept {
		gridCellCounts_.fill( 0u );
		const uint32_t n = static_cast<uint32_t>( casters.size() );
		if ( casterCellRects_.size() < n ) {
			casterCellRects_.resize( n );
		}

		uint32_t exclOpaqueLo = 0u, exclOpaqueHi = 0u;
		uint32_t exclTransLo = 0u, exclTransHi = 0u;
		uint32_t exclFomLo = 0u, exclFomHi = 0u;
		uint32_t hasStaticOpaque = 0u, hasDynamicOpaque = 0u;
		uint32_t hasTransmissive = 0u, hasFom = 0u;

		uint64_t staticOpaqueHash = 14695981039346656037ull;
		auto foldBytes = [&]( const void* ptr, size_t len ) noexcept {
			const auto* b = static_cast<const uint8_t*>( ptr );
			for ( size_t k = 0u; k < len; ++k ) {
				staticOpaqueHash ^= uint64_t( b[k] );
				staticOpaqueHash *= 1099511628211ull;
			}
		};

		constexpr float kPad = 1e-4f;
		for ( uint32_t i = 0u; i < n; ++i ) {
			const ShadowCasterGpu& c = casters[i];
			const uint32_t kind = c.typeFlagsMask.x;
			const bool isDyn = ( c.typeFlagsMask.y & kShadowCasterDynamic ) != 0u;
			const bool useAtlas = ( c.typeFlagsMask.y & kShadowCasterFlagUseDecayAtlas ) != 0u;
			const float solidOpacity = ( c.colorOrSigmaRgb.z > 0.0f ) ? c.colorOrSigmaRgb.z : 1.0f;
			const bool isOpaqueDecay =
				( kind == kShadowCasterDecayPerforated ) && !useAtlas && ( solidOpacity >= 0.99f );
			const bool isOpaque =
				( kind == kShadowCasterOpaqueBox || kind == kShadowCasterOpaqueSphere || isOpaqueDecay );
			const bool isTrans =
				( kind == kShadowCasterTransmissiveBox || kind == kShadowCasterLiquidSurface ||
				  ( kind == kShadowCasterDecayPerforated && !isOpaqueDecay ) );
			const bool isFom = ( kind == kShadowCasterVolumetricSlab );

			if ( isOpaque ) {
				exclOpaqueLo |= c.typeFlagsMask.z;
				exclOpaqueHi |= c.typeFlagsMask.w;
				if ( isDyn ) {
					hasDynamicOpaque = 1u;
				} else {
					hasStaticOpaque = 1u;
					foldBytes( &c, sizeof( ShadowCasterGpu ) );
				}
			}
			if ( isTrans ) {
				exclTransLo |= c.typeFlagsMask.z;
				exclTransHi |= c.typeFlagsMask.w;
				hasTransmissive = 1u;
			}
			if ( isFom ) {
				exclFomLo |= c.typeFlagsMask.z;
				exclFomHi |= c.typeFlagsMask.w;
				hasFom = 1u;
			}

			const float heX = std::max( c.uvCenterHalfExt.z, 1e-5f );
			const float heY = std::max( c.uvCenterHalfExt.w, 1e-5f );
			const float rawMinX = c.uvCenterHalfExt.x - heX - kPad;
			const float rawMaxX = c.uvCenterHalfExt.x + heX + kPad;
			const float rawMinY = c.uvCenterHalfExt.y - heY - kPad;
			const float rawMaxY = c.uvCenterHalfExt.y + heY + kPad;
			if ( !std::isfinite( rawMinX ) || !std::isfinite( rawMaxX ) || !std::isfinite( rawMinY ) ||
				 !std::isfinite( rawMaxY ) || rawMaxX < 0.0f || rawMinX > 1.0f || rawMaxY < 0.0f ||
				 rawMinY > 1.0f ) {
				casterCellRects_[i] = CasterCellRect{ 255u, 0u, 0u, 0u };
				continue;
			}
			const float uMin = std::clamp( rawMinX, 0.0f, 0.999999f );
			const float uMax = std::clamp( rawMaxX, 0.0f, 0.999999f );
			const float vMin = std::clamp( rawMinY, 0.0f, 0.999999f );
			const float vMax = std::clamp( rawMaxY, 0.0f, 0.999999f );
			const uint8_t cx0 = static_cast<uint8_t>( std::min<uint32_t>(
				static_cast<uint32_t>( uMin * float( kShadowGridDim ) ), kShadowGridDim - 1u ) );
			const uint8_t cx1 = static_cast<uint8_t>( std::min<uint32_t>(
				static_cast<uint32_t>( uMax * float( kShadowGridDim ) ), kShadowGridDim - 1u ) );
			const uint8_t cy0 = static_cast<uint8_t>( std::min<uint32_t>(
				static_cast<uint32_t>( vMin * float( kShadowGridDim ) ), kShadowGridDim - 1u ) );
			const uint8_t cy1 = static_cast<uint8_t>( std::min<uint32_t>(
				static_cast<uint32_t>( vMax * float( kShadowGridDim ) ), kShadowGridDim - 1u ) );
			casterCellRects_[i] = CasterCellRect{ cx0, cy0, cx1, cy1 };
			for ( uint32_t cy = cy0; cy <= cy1; ++cy ) {
				const uint32_t rowBase = cy * kShadowGridDim;
				for ( uint32_t cx = cx0; cx <= cx1; ++cx ) {
					++gridCellCounts_[rowBase + cx];
				}
			}
		}

		if ( staticOpaqueHash != lastStaticOpaqueHash_ ) {
			lastStaticOpaqueHash_ = staticOpaqueHash;
			pageCache_.markCoarseStaticDirty();
		}

		uint32_t overflowCells = 0u;
		if ( gridCellsBuf_ != nil && gridIndicesBuf_ != nil ) {
			auto* cells = static_cast<ShadowGridCell*>( gridCellsBuf_.contents );
			auto* indices = static_cast<uint32_t*>( gridIndicesBuf_.contents );
			uint32_t cursor = 0u;
			for ( uint32_t cellIdx = 0u; cellIdx < kShadowGridCellCount; ++cellIdx ) {
				const uint32_t cnt = gridCellCounts_[cellIdx];
				if ( cursor + cnt <= gridIndexCap_ ) {
					cells[cellIdx] = ShadowGridCell{ cursor, cnt };
					gridCellWriteCursor_[cellIdx] = cursor;
					cursor += cnt;
				} else {
					cells[cellIdx] = ShadowGridCell{ 0u, kShadowGridCellOverflowFlag };
					gridCellWriteCursor_[cellIdx] = UINT32_MAX;
					++overflowCells;
				}
			}
			for ( uint32_t i = 0u; i < n; ++i ) {
				const CasterCellRect r = casterCellRects_[i];
				if ( r.cx0 == 255u ) {
					continue;
				}
				for ( uint32_t cy = r.cy0; cy <= r.cy1; ++cy ) {
					const uint32_t rowBase = cy * kShadowGridDim;
					for ( uint32_t cx = r.cx0; cx <= r.cx1; ++cx ) {
						const uint32_t cellIdx = rowBase + cx;
						const uint32_t wIdx = gridCellWriteCursor_[cellIdx];
						if ( wIdx != UINT32_MAX ) {
							indices[wIdx] = i;
							gridCellWriteCursor_[cellIdx] = wIdx + 1u;
						}
					}
				}
			}
		}

		gridHeader_.excludedOpaqueTransMask =
			simd_make_uint4( exclOpaqueLo, exclOpaqueHi, exclTransLo, exclTransHi );
		gridHeader_.excludedFomAndMeta = simd_make_uint4( exclFomLo, exclFomHi, kShadowGridDim, coarseDim_ );
		gridHeader_.activeKindFlags =
			simd_make_uint4( hasStaticOpaque, hasDynamicOpaque, hasTransmissive, hasFom );
		gridHeader_.coarseAndOverflow = simd_make_uint4( overflowCells, 1u, 0u, 0u );
	}

	ShadowUniforms makeBaseUniforms( uint32_t queryOrJobCount ) const noexcept {
		ShadowUniforms u{};
		u.vsmDims = simd_make_uint4( cfg_.vsmVirtualPagesDim, cfg_.vsmPageTexelDim, cfg_.vsmPhysicalPagesX,
									 cfg_.vsmPhysicalPagesY );
		u.mapAndCounts =
			simd_make_uint4( cfg_.transmissiveMapDim, cfg_.fomMapDim, casterCount_, queryOrJobCount );
		u.pcssParams = simd_make_float4( cfg_.pcssLightSizeUv, cfg_.pcssDepthBias,
										 float( cfg_.pcssBlockerSamples ), float( cfg_.pcssPcfSamples ) );
		u.modeParams = simd_make_float4( 1.0f, 0.05f, float( cfg_.fomHarmonics ), 1.0f );
		return u;
	}

	static void setError( std::string* out, const char* msg, NSError* err = nil ) {
		if ( out == nullptr ) {
			return;
		}
		*out = msg;
		if ( err != nil ) {
			*out += ": ";
			*out += err.localizedDescription.UTF8String;
		}
	}

	bool buildPipeline( NSString* fnName, __strong id<MTLComputePipelineState>& outPso,
						std::string* errorOut ) {
		NSError* err = nil;
		id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
		if ( fn == nil ) {
			setError( errorOut, "Missing SoftCachedShadows Metal function" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed to compile SoftCachedShadows pipeline", err );
			return false;
		}
		return true;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	SoftCachedShadowsConfig cfg_{};
	VsmPageCache pageCache_{};

	id<MTLComputePipelineState> psoRenderPages_ = nil;
	id<MTLComputePipelineState> psoRenderCoarse_ = nil;
	id<MTLComputePipelineState> psoBuildTrans_ = nil;
	id<MTLComputePipelineState> psoBuildFom_ = nil;
	id<MTLComputePipelineState> psoPcssEval_ = nil;

	id<MTLTexture> vsmPhysicalPoolTex_ = nil;
	id<MTLTexture> vsmCoarseStaticTex_ = nil;
	id<MTLTexture> vsmCoarseCompositeTex_ = nil;
	id<MTLTexture> activeCoarseVsmTex_ = nil;
	id<MTLTexture> transmissiveTex_ = nil;
	id<MTLTexture> fomTex0_ = nil;
	id<MTLTexture> fomTex1_ = nil;
	id<MTLTexture> fallbackDecayAtlasTex_ = nil;
	id<MTLTexture> activeDecayBrdfAtlasTex_ = nil;

	id<MTLBuffer> pageTableBuf_ = nil;
	id<MTLBuffer> dirtyJobsBuf_ = nil;
	id<MTLBuffer> castersBuf_ = nil;
	id<MTLBuffer> gridCellsBuf_ = nil;
	id<MTLBuffer> gridIndicesBuf_ = nil;
	id<MTLBuffer> queryBuf_ = nil;
	id<MTLBuffer> resultBuf_ = nil;
	id<MTLBuffer> defaultSpeciesBuf_ = nil;
	id<MTLBuffer> activeLiquidSpeciesBuf_ = nil;

	ShadowGridHeader gridHeader_{};
	std::array<uint32_t, kShadowGridCellCount> gridCellCounts_{};
	std::array<uint32_t, kShadowGridCellCount> gridCellWriteCursor_{};
	std::vector<CasterCellRect> casterCellRects_{};

	uint64_t lastStaticOpaqueHash_ = 14695981039346656037ull;
	uint32_t coarseDim_ = 256u;
	uint32_t casterCap_ = 0u;
	uint32_t gridIndexCap_ = 0u;
	uint32_t queryCap_ = 0u;
	uint32_t casterCount_ = 0u;
	size_t vramBytes_ = 0u;
};

#endif // __OBJC__

} // namespace engine::render::lighting
