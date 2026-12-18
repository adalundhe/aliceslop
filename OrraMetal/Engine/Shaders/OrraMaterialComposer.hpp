#pragma once

// ============================================================================
// OrraMaterialComposer.hpp — Pure C++20 5-Layer Orthogonal Material Composer,
// Automatic Bindless Slot Registry, Zero-Allocation 16-Byte Aligned GPU Block
// Packer, and Exact CPU Parity / White-Furnace Energy Conservation Auditor.
//
// Compiles cleanly under:
//   - C++20:         -std=c++20 -Wall -Wextra -Werror
//   - Objective-C++: -x objective-c++ -std=c++20 -Wall -Wextra -Werror
//
// 100% Engine-generic: zero game-domain includes, symbols, or identifiers.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Shaders/OrraMaterialComposer.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <vector>

namespace engine::shaders {

// ============================================================================
// 1. Mirrored Strict Engine Config Schema (Shaders/OrraMaterialComposer)
// ============================================================================

struct OrraMaterialComposerConfig {
	bool enabled = true;
	uint32_t maxMaterials = 65536u;
	uint32_t maxBindlessSlots = 262144u;
	uint32_t bindlessBaseSlotOffset = 16u;
	bool enableEnergyConservation = true;
	float whiteFurnaceMaxAlbedo = 1.005f;
	uint32_t whiteFurnaceSampleCount = 1024u;
	float cpuGpuParityTolerance = 0.0001f;
	bool enableThinFilmAiry = true;
	bool enableMicroGlints = true;
	bool enableDecayLayer = true;
	bool enableLiquidSeepage = true;
	bool enableWorldHooks = true;
	float minPerceptualRoughness = 0.01f;
	float defaultShadowAlphaThreshold = 0.5f;

	[[nodiscard]] static engine::core::ConfigResult<OrraMaterialComposerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		OrraMaterialComposerConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.maxMaterials = r.requireUint( "max_materials", 1u, 1048576u );
		c.maxBindlessSlots = r.requireUint( "max_bindless_slots", 16u, 4194304u );
		c.bindlessBaseSlotOffset = r.requireUint( "bindless_base_slot_offset", 0u, 1024u );
		c.enableEnergyConservation = r.requireBool( "enable_energy_conservation" );
		c.whiteFurnaceMaxAlbedo = r.requireFloat( "white_furnace_max_albedo", 1.0f, 1.05f );
		c.whiteFurnaceSampleCount = r.requireUint( "white_furnace_sample_count", 64u, 65536u );
		c.cpuGpuParityTolerance = r.requireFloat( "cpu_gpu_parity_tolerance", 1.0e-6f, 1.0e-2f );
		c.enableThinFilmAiry = r.requireBool( "enable_thin_film_airy" );
		c.enableMicroGlints = r.requireBool( "enable_micro_glints" );
		c.enableDecayLayer = r.requireBool( "enable_decay_layer" );
		c.enableLiquidSeepage = r.requireBool( "enable_liquid_seepage" );
		c.enableWorldHooks = r.requireBool( "enable_world_hooks" );
		c.minPerceptualRoughness = r.requireFloat( "min_perceptual_roughness", 0.005f, 0.25f );
		c.defaultShadowAlphaThreshold = r.requireFloat( "default_shadow_alpha_threshold", 0.01f, 0.99f );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<OrraMaterialComposerConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<OrraMaterialComposerConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const OrraMaterialComposerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<OrraMaterialComposerConfig>( "Shaders/OrraMaterialComposer" );
	}
};

// ============================================================================
// 2. Automatic Collision-Free Bindless Slot Registry (Zero Steady-State Allocs)
// ============================================================================

struct MaterialBindlessAllocation {
	uint32_t baseSlot = kComposerInvalidBindlessSlot;
	uint32_t slotStride = 0u;
	bool valid = false;
};

class MaterialBindlessSlotRegistry {
	uint32_t baseOffset_ = 16u;
	uint32_t capacity_ = 262144u;
	std::atomic<uint32_t> nextCursor_{ 16u };

public:
	MaterialBindlessSlotRegistry() noexcept = default;

	void initialize( uint32_t baseOffset, uint32_t maxSlots ) noexcept {
		baseOffset_ = baseOffset;
		capacity_ = maxSlots;
		nextCursor_.store( baseOffset, std::memory_order_release );
	}

	void reset() noexcept { nextCursor_.store( baseOffset_, std::memory_order_release ); }

	[[nodiscard]] MaterialBindlessAllocation allocateRange( uint32_t slotCount ) noexcept {
		const uint32_t count = ( slotCount > 0u ) ? slotCount : 1u;
		uint32_t cur = nextCursor_.load( std::memory_order_acquire );
		for ( ;; ) {
			if ( cur > capacity_ || count > ( capacity_ - cur ) ) {
				return MaterialBindlessAllocation{ kComposerInvalidBindlessSlot, 0u, false };
			}
			const uint32_t next = cur + count;
			if ( nextCursor_.compare_exchange_weak( cur, next, std::memory_order_acq_rel,
													std::memory_order_acquire ) ) {
				return MaterialBindlessAllocation{ cur, count, true };
			}
		}
	}

	[[nodiscard]] uint32_t allocatedSlots() const noexcept {
		const uint32_t cur = nextCursor_.load( std::memory_order_acquire );
		return ( cur >= baseOffset_ ) ? ( cur - baseOffset_ ) : 0u;
	}

	[[nodiscard]] uint32_t baseOffset() const noexcept { return baseOffset_; }
	[[nodiscard]] uint32_t capacity() const noexcept { return capacity_; }
};

// ============================================================================
// 3. Pure POD 5-Layer Material Authoring Description (Zero Heap Allocations)
// ============================================================================

struct ComposedMaterialDesc {
	uint32_t activeLayerMask = kComposerLayerBase;
	uint32_t requestedBindlessSlots = 4u;
	uint32_t textureBindlessIds[4] = {
		kComposerInvalidBindlessSlot,
		kComposerInvalidBindlessSlot,
		kComposerInvalidBindlessSlot,
		kComposerInvalidBindlessSlot,
	};

	// Layer 1: Base Substrate & Stratified Interior
	BaseSubstrateClass materialClass = BaseSubstrateClass::Dielectric;
	float baseColor[3] = { 0.50f, 0.48f, 0.45f };
	float roughness = 0.45f;
	float metallic = 0.0f;
	float ior = 1.50f;
	float anisotropy = 0.0f;
	float sssWeight = 0.0f;
	float subStrataColor[3] = { 0.30f, 0.22f, 0.16f };
	float subStrataExposure01 = 0.0f;
	float subStrataRoughness = 0.72f;
	float subStrataMetallic = 0.0f;
	float porosity01 = 0.25f;

	// Layer 2: Microstructure & Wave-Optics
	float microGlintWeight = 0.0f;
	float microGlintRoughness = 0.04f;
	float thinFilmNm = 0.0f;
	float thinFilmIor = 1.58f;
	float coatWeight = 0.0f;
	float coatRoughness = 0.08f;
	float sheenWeight = 0.0f;
	float sheenRoughness = 0.45f;
	float sheenColor[3] = { 0.90f, 0.90f, 0.90f };
	float polarizationStrength = 0.0f;

	// Layer 3: 48-Mode Physical Decay & Aging
	DecayModeId primaryDecayMode = DecayModeId::IronRust;
	DecayModeId secondaryDecayMode = DecayModeId::MossVelvet;
	float decaySeverity01 = 0.0f;
	float secondaryMix01 = 0.0f;
	float spalling01 = 0.0f;
	float flakingCurl01 = 0.0f;
	float mossVelvet01 = 0.0f;
	float patinaCover01 = 0.0f;
	float craquelure01 = 0.0f;
	float perforationMask01 = 0.0f;
	float patinaRoughness = 0.80f;
	float cavityAo = 1.0f;
	float patinaColor[3] = { 0.26f, 0.24f, 0.18f };
	float perforationCutoff = 0.5f;

	// Layer 4: Surface Liquid & Seepage
	float rainFilmDepthMm = 0.0f;
	float capillaryWicking01 = 0.0f;
	float meniscusRoughness = 0.04f;
	float liquidCoverage01 = 0.0f;
	float liquidIor = 1.333f;
	float beerLambertSigmaA = 0.5f;
	float stainStrength01 = 0.0f;
	float oilFilmNm = 0.0f;
	float agedStainTint[3] = { 0.48f, 0.34f, 0.24f };
	float porousDarkenPower = 1.15f;

	// Layer 5: World, Lighting & Camera Hooks
	uint32_t hookFlags = kMaterialHookNone;
	float shadowAlphaThreshold = 0.5f;
	float giRoughnessFloor = 0.0f;
	float lensDispersionAbbe = 0.0f;
	float emissiveRgb[3] = { 0.0f, 0.0f, 0.0f };
	float restirWeight = 1.0f;
};

[[nodiscard]] inline ComposedMaterialDesc makeComposedPresetFullFiveLayer() noexcept {
	ComposedMaterialDesc d{};
	d.activeLayerMask = kComposerLayerAll;
	d.materialClass = BaseSubstrateClass::Dielectric;
	d.baseColor[0] = 0.62f;
	d.baseColor[1] = 0.54f;
	d.baseColor[2] = 0.46f;
	d.roughness = 0.48f;
	d.metallic = 0.15f;
	d.ior = 1.54f;
	d.anisotropy = 0.20f;
	d.subStrataColor[0] = 0.38f;
	d.subStrataColor[1] = 0.24f;
	d.subStrataColor[2] = 0.18f;
	d.subStrataExposure01 = 0.25f;
	d.porosity01 = 0.45f;

	d.microGlintWeight = 0.18f;
	d.microGlintRoughness = 0.05f;
	d.thinFilmNm = 360.0f;
	d.thinFilmIor = 1.62f;
	d.coatWeight = 0.55f;
	d.coatRoughness = 0.12f;
	d.sheenWeight = 0.35f;
	d.sheenRoughness = 0.40f;
	d.polarizationStrength = 0.65f;

	d.primaryDecayMode = DecayModeId::CopperVerdigris;
	d.secondaryDecayMode = DecayModeId::MossVelvet;
	d.decaySeverity01 = 0.55f;
	d.secondaryMix01 = 0.35f;
	d.spalling01 = 0.25f;
	d.flakingCurl01 = 0.18f;
	d.mossVelvet01 = 0.30f;
	d.patinaCover01 = 0.45f;
	d.craquelure01 = 0.22f;
	d.perforationMask01 = 0.15f;
	d.cavityAo = 0.88f;

	d.rainFilmDepthMm = 0.35f;
	d.capillaryWicking01 = 0.65f;
	d.meniscusRoughness = 0.04f;
	d.liquidCoverage01 = 0.72f;
	d.liquidIor = 1.333f;
	d.beerLambertSigmaA = 1.8f;
	d.stainStrength01 = 0.30f;
	d.oilFilmNm = 0.0f;

	d.hookFlags = kMaterialHookShadowAlphaPerforation | kMaterialHookRestirGi | kMaterialHookLensDispersion;
	d.shadowAlphaThreshold = 0.50f;
	d.giRoughnessFloor = 0.02f;
	d.lensDispersionAbbe = 0.04f;
	d.restirWeight = 0.90f;
	return d;
}

// ============================================================================
// 4. Zero-Allocation 16-Byte Aligned GPU Block Packer & CPU Evaluator
// ============================================================================

inline void packComposedMaterialBlock( const ComposedMaterialDesc& desc,
									   uint32_t materialId,
									   ComposedMaterialGpuBlock& outBlock,
									   const OrraMaterialComposerConfig& cfg = {},
									   MaterialBindlessSlotRegistry* slotRegistry = nullptr ) noexcept {
	using namespace mc_detail;

	std::memset( &outBlock, 0, sizeof( outBlock ) );

	uint32_t effMask = desc.activeLayerMask | kComposerLayerBase;
	if ( !cfg.enableDecayLayer ) {
		effMask &= ~kComposerLayerDecay;
	}
	if ( !cfg.enableLiquidSeepage ) {
		effMask &= ~kComposerLayerLiquid;
	}
	if ( !cfg.enableWorldHooks ) {
		effMask &= ~kComposerLayerWorldHooks;
	}

	outBlock.header.activeLayerMask = effMask;
	outBlock.header.materialId = materialId;
	if ( slotRegistry != nullptr ) {
		const MaterialBindlessAllocation alloc = slotRegistry->allocateRange( desc.requestedBindlessSlots );
		outBlock.header.bindlessBaseSlot = alloc.baseSlot;
		outBlock.header.bindlessSlotStride = alloc.slotStride;
	} else {
		outBlock.header.bindlessBaseSlot =
			cfg.bindlessBaseSlotOffset + materialId * std::max( 1u, desc.requestedBindlessSlots );
		outBlock.header.bindlessSlotStride = std::max( 1u, desc.requestedBindlessSlots );
	}
	for ( uint32_t i = 0u; i < 4u; ++i ) {
		outBlock.header.bindlessTextureSlots[i] = desc.textureBindlessIds[i];
	}

	const float minR = mcClamp( cfg.minPerceptualRoughness, 0.005f, 0.25f );

	// Layer 1
	outBlock.layer1Base.baseColorAndRoughness =
		mcF4( mcClamp( desc.baseColor[0], 0.002f, 0.985f ), mcClamp( desc.baseColor[1], 0.002f, 0.985f ),
			  mcClamp( desc.baseColor[2], 0.002f, 0.985f ), mcClamp( desc.roughness, minR, 1.0f ) );
	outBlock.layer1Base.metallicIorAnisoSss =
		mcF4( mcSaturate( desc.metallic ), mcClamp( desc.ior, 1.01f, 2.6f ),
			  mcClamp( desc.anisotropy, -0.95f, 0.95f ), mcSaturate( desc.sssWeight ) );
	outBlock.layer1Base.subStrataColorAndExposure =
		mcF4( mcClamp( desc.subStrataColor[0], 0.002f, 0.985f ),
			  mcClamp( desc.subStrataColor[1], 0.002f, 0.985f ),
			  mcClamp( desc.subStrataColor[2], 0.002f, 0.985f ), mcSaturate( desc.subStrataExposure01 ) );
	outBlock.layer1Base.materialClass = static_cast<uint32_t>( desc.materialClass );
	outBlock.layer1Base.subStrataRoughness = mcClamp( desc.subStrataRoughness, minR, 1.0f );
	outBlock.layer1Base.subStrataMetallic = mcSaturate( desc.subStrataMetallic );
	outBlock.layer1Base.porosity01 = mcSaturate( desc.porosity01 );

	// Layer 2
	const float glintW = cfg.enableMicroGlints ? mcClamp( desc.microGlintWeight, 0.0f, 0.5f ) : 0.0f;
	const float filmNm = cfg.enableThinFilmAiry ? mcClamp( desc.thinFilmNm, 0.0f, 1500.0f ) : 0.0f;
	outBlock.layer2Micro.glintAndThinFilm =
		mcF4( glintW, mcClamp( desc.microGlintRoughness, minR, 0.3f ), filmNm,
			  mcClamp( desc.thinFilmIor, 1.05f, 2.5f ) );
	outBlock.layer2Micro.coatAndSheen =
		mcF4( mcSaturate( desc.coatWeight ), mcClamp( desc.coatRoughness, minR, 0.8f ),
			  mcSaturate( desc.sheenWeight ), mcClamp( desc.sheenRoughness, 0.05f, 1.0f ) );
	outBlock.layer2Micro.sheenColorAndPolarization =
		mcF4( mcClamp( desc.sheenColor[0], 0.0f, 0.985f ), mcClamp( desc.sheenColor[1], 0.0f, 0.985f ),
			  mcClamp( desc.sheenColor[2], 0.0f, 0.985f ), mcSaturate( desc.polarizationStrength ) );

	// Layer 3
	outBlock.layer3Decay.primaryDecayMode =
		static_cast<uint32_t>( desc.primaryDecayMode ) % kComposerDecayModeCount;
	outBlock.layer3Decay.secondaryDecayMode =
		static_cast<uint32_t>( desc.secondaryDecayMode ) % kComposerDecayModeCount;
	outBlock.layer3Decay.decaySeverity01 = mcSaturate( desc.decaySeverity01 );
	outBlock.layer3Decay.secondaryMix01 = mcSaturate( desc.secondaryMix01 );
	outBlock.layer3Decay.spallFlakeMossPatina =
		mcF4( mcSaturate( desc.spalling01 ), mcSaturate( desc.flakingCurl01 ), mcSaturate( desc.mossVelvet01 ),
			  mcSaturate( desc.patinaCover01 ) );
	outBlock.layer3Decay.craquelurePerfRoughCav =
		mcF4( mcSaturate( desc.craquelure01 ), mcSaturate( desc.perforationMask01 ),
			  mcClamp( desc.patinaRoughness, 0.05f, 1.0f ), mcClamp( desc.cavityAo, 0.1f, 1.0f ) );
	outBlock.layer3Decay.patinaColorAndCutoff =
		mcF4( mcClamp( desc.patinaColor[0], 0.01f, 0.98f ), mcClamp( desc.patinaColor[1], 0.01f, 0.98f ),
			  mcClamp( desc.patinaColor[2], 0.01f, 0.98f ), mcClamp( desc.perforationCutoff, 0.01f, 0.99f ) );

	// Layer 4
	const float oilNm = cfg.enableThinFilmAiry ? mcClamp( desc.oilFilmNm, 0.0f, 1200.0f ) : 0.0f;
	outBlock.layer4Liquid.filmWickingMeniscusCov =
		mcF4( mcClamp( desc.rainFilmDepthMm, 0.0f, 10.0f ), mcSaturate( desc.capillaryWicking01 ),
			  mcClamp( desc.meniscusRoughness, minR, 0.5f ), mcSaturate( desc.liquidCoverage01 ) );
	outBlock.layer4Liquid.liquidIorSigmaStainOil =
		mcF4( mcClamp( desc.liquidIor, 1.05f, 2.0f ), mcClamp( desc.beerLambertSigmaA, 0.0f, 20.0f ),
			  mcSaturate( desc.stainStrength01 ), oilNm );
	outBlock.layer4Liquid.agedStainTintAndDarken =
		mcF4( mcClamp( desc.agedStainTint[0], 0.02f, 1.0f ), mcClamp( desc.agedStainTint[1], 0.02f, 1.0f ),
			  mcClamp( desc.agedStainTint[2], 0.02f, 1.0f ), mcClamp( desc.porousDarkenPower, 0.0f, 2.5f ) );

	// Layer 5
	const float shadowThresh = ( desc.shadowAlphaThreshold > 0.0f ) ? desc.shadowAlphaThreshold
																	: cfg.defaultShadowAlphaThreshold;
	outBlock.layer5Hooks.hookFlags = desc.hookFlags;
	outBlock.layer5Hooks.shadowAlphaThreshold = mcClamp( shadowThresh, 0.01f, 0.99f );
	outBlock.layer5Hooks.giRoughnessFloor = mcSaturate( desc.giRoughnessFloor );
	outBlock.layer5Hooks.lensDispersionAbbe = mcClamp( desc.lensDispersionAbbe, 0.0f, 0.25f );
	outBlock.layer5Hooks.emissiveAndRestirWeight =
		mcF4( mcMax( 0.0f, desc.emissiveRgb[0] ), mcMax( 0.0f, desc.emissiveRgb[1] ),
			  mcMax( 0.0f, desc.emissiveRgb[2] ), mcSaturate( desc.restirWeight ) );
}

[[nodiscard]] inline ComposedEvalResult
evaluateComposedMaterialCpu( const ComposedMaterialGpuBlock& mat, const ComposedEvalQuery& query ) noexcept {
	return evaluateComposedMaterialCore( mat, query );
}

[[nodiscard]] inline WhiteFurnaceEvalOutput
auditComposedWhiteFurnaceCpu( const ComposedMaterialGpuBlock& mat, float cosThetaV,
							  uint32_t sampleCount = 1024u ) noexcept {
	return integrateComposedWhiteFurnace( mat, cosThetaV, sampleCount );
}

// ============================================================================
// 5. Stateful Pre-Allocated Material Composer Table (Zero Steady-State Allocs)
// ============================================================================

class OrraMaterialComposer {
	OrraMaterialComposerConfig cfg_{};
	MaterialBindlessSlotRegistry slotRegistry_{};
	std::vector<ComposedMaterialGpuBlock> blocks_{};
	uint32_t activeCount_ = 0u;

public:
	OrraMaterialComposer() = default;

	void initialize( const OrraMaterialComposerConfig& cfg, uint32_t reserveMaterials = 256u ) {
		cfg_ = cfg;
		slotRegistry_.initialize( cfg.bindlessBaseSlotOffset, cfg.maxBindlessSlots );
		const uint32_t cap = std::min( reserveMaterials, cfg.maxMaterials );
		blocks_.resize( cap );
		activeCount_ = 0u;
	}

	void resetFrame() noexcept {
		slotRegistry_.reset();
		activeCount_ = 0u;
	}

	// Strictly zero-allocation steady-state compose & pack once initialized!
	[[nodiscard]] bool composeIntoSlot( const ComposedMaterialDesc& desc, uint32_t& outMaterialId ) noexcept {
		if ( !cfg_.enabled || activeCount_ >= blocks_.size() ) {
			return false;
		}
		const uint32_t id = activeCount_++;
		packComposedMaterialBlock( desc, id, blocks_[id], cfg_, &slotRegistry_ );
		outMaterialId = id;
		return true;
	}

	[[nodiscard]] std::span<const ComposedMaterialGpuBlock> gpuBlocks() const noexcept {
		return std::span<const ComposedMaterialGpuBlock>( blocks_.data(), activeCount_ );
	}

	[[nodiscard]] const OrraMaterialComposerConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const MaterialBindlessSlotRegistry& slotRegistry() const noexcept { return slotRegistry_; }
};

} // namespace engine::shaders
