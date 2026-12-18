// Shaders: a material put together from five layers, and the table of slots its textures are handed.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Shaders/OrraMaterialComposer.hpp"

#include <cmath>
#include <numbers>

using namespace engine::shaders;

namespace {

constexpr float radians = std::numbers::pi_v<float> / 180.f;

// What somebody would change of a ComposedMaterialDesc. The rest stands as in the engine's five-layer preset.
struct Layers {
	BaseSubstrateClass materialClass = BaseSubstrateClass::Dielectric;
	bool microstructureLayer = true, decayLayer = true, liquidLayer = true, worldHooksLayer = true;
	float roughness = .48f, metallic = .15f;
	float coatWeight = .55f, sheenWeight = .35f, thinFilmNm = 360.f, microGlintWeight = .18f;
	DecayModeId primaryDecayMode = DecayModeId::CopperVerdigris;
	float decaySeverity01 = .55f, patinaCover01 = .45f, perforationMask01 = .15f;
	float rainFilmDepthMm = .35f, liquidCoverage01 = .72f, capillaryWicking01 = .65f, beerLambertSigmaA = 1.8f;
};

// A ComposedEvalQuery, by what its parts are: both directions in one plane with the normal, which is at 0.
struct Lit {
	float viewAngleDeg = 30.f, lightAngleDeg = -20.f;
	simd_float2 glintUv{ .25f, .75f };
	float glintFootprint = .01f, dispersionShift = 0.f;
};

[[nodiscard]] ComposedMaterialDesc descOf( const Layers& in ) {
	ComposedMaterialDesc out = makeComposedPresetFullFiveLayer();
	out.activeLayerMask = kComposerLayerBase | ( in.microstructureLayer ? kComposerLayerMicrostructure : 0u ) |
						  ( in.decayLayer ? kComposerLayerDecay : 0u ) | ( in.liquidLayer ? kComposerLayerLiquid : 0u ) |
						  ( in.worldHooksLayer ? kComposerLayerWorldHooks : 0u );
	out.materialClass = in.materialClass;
	out.roughness = in.roughness;
	out.metallic = in.metallic;
	out.coatWeight = in.coatWeight;
	out.sheenWeight = in.sheenWeight;
	out.thinFilmNm = in.thinFilmNm;
	out.microGlintWeight = in.microGlintWeight;
	out.primaryDecayMode = in.primaryDecayMode;
	out.decaySeverity01 = in.decaySeverity01;
	out.patinaCover01 = in.patinaCover01;
	out.perforationMask01 = in.perforationMask01;
	out.rainFilmDepthMm = in.rainFilmDepthMm;
	out.liquidCoverage01 = in.liquidCoverage01;
	out.capillaryWicking01 = in.capillaryWicking01;
	out.beerLambertSigmaA = in.beerLambertSigmaA;
	return out;
}

// A ComposedEvalResult and the white furnace of the same block, by what their parts are.
struct Composed {
	uint32_t activeLayerMask = 0;
	simd_float3 brdfRgb{};
	float opacity01 = 0.f;
	float liquidTransmittance = 0.f, decayTransmittance = 0.f, coatThinFilmTransmittance = 0.f, sheenTransmittance = 0.f;
	float combinedTransmittance = 0.f;
	simd_float3 directionalAlbedoEstimate{};
	float effectiveRoughness = 0.f;
	bool shadowClipped = false, restirGi = false;
	float lensDispersionDelta = 0.f;
	simd_float3 whiteFurnaceAlbedo{};
	float whiteFurnaceMaxChannel = 0.f, whiteFurnaceMinSample = 0.f;
	bool whiteFurnaceFinite = false;
};

// --- The table ---------------------------------------------------------------------------------------

// So many materials composed in one frame, each asking for so many texture slots.
struct Frame {
	uint32_t materials = 96, requestedBindlessSlots = 4, reserveMaterials = 256;
};
struct Table {
	size_t composedMaterials = 0;
	uint32_t allocatedSlots = 0, slotCapacity = 0, firstBaseSlot = 0, lastBaseSlot = 0, lastSlotStride = 0;
	bool lastComposed = false;
};

const orra::bench::Bound composer{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/Shaders/OrraMaterialComposer.hpp";
	bind.at( header, "Five-layer material BRDF, transmittance chain and energy" )
		.config<OrraMaterialComposerConfig>()
		.input<Layers>()
		.input<Lit>()
		.limit( "roughness", 0., 1. )
		.limit( "metallic", 0., 1. )
		.limit( "coatWeight", 0., 1. )
		.limit( "sheenWeight", 0., 1. )
		.limit( "thinFilmNm", 0., 1500. )
		.limit( "microGlintWeight", 0., .5 )
		.limit( "rainFilmDepthMm", 0., 10. )
		.limit( "beerLambertSigmaA", 0., 20. )
		.limit( "viewAngleDeg", -89., 89. )
		.limit( "lightAngleDeg", -89., 89. )
		.limit( "glintFootprint", 0., 1. )
		.limit( "dispersionShift", -1., 1. )
		.answer( []( const Layers& in, const Lit& lit, const OrraMaterialComposerConfig& config ) {
			ComposedMaterialGpuBlock block{};
			packComposedMaterialBlock( descOf( in ), 0u, block, config );
			ComposedEvalQuery asked{};
			asked.viewDirAndNdotV = { std::sin( lit.viewAngleDeg * radians ), 0.f, std::cos( lit.viewAngleDeg * radians ),
									  std::cos( lit.viewAngleDeg * radians ) };
			asked.lightDirAndNdotL = { std::sin( lit.lightAngleDeg * radians ), 0.f, std::cos( lit.lightAngleDeg * radians ),
									   std::cos( lit.lightAngleDeg * radians ) };
			asked.glintUvFootprintDisp = { lit.glintUv.x, lit.glintUv.y, lit.glintFootprint, lit.dispersionShift };
			const ComposedEvalResult told = evaluateComposedMaterialCpu( block, asked );
			const WhiteFurnaceEvalOutput furnace =
				auditComposedWhiteFurnaceCpu( block, asked.viewDirAndNdotV.w, config.whiteFurnaceSampleCount );
			Composed out;
			out.activeLayerMask = block.header.activeLayerMask;
			out.brdfRgb = told.brdfRgbAndAlpha.xyz;
			out.opacity01 = told.brdfRgbAndAlpha.w;
			out.liquidTransmittance = told.transmittanceChain.x;
			out.decayTransmittance = told.transmittanceChain.y;
			out.coatThinFilmTransmittance = told.transmittanceChain.z;
			out.sheenTransmittance = told.transmittanceChain.w;
			out.combinedTransmittance = told.hookDataAndTransmittance.w;
			out.directionalAlbedoEstimate = told.directionalAlbedoAndRough.xyz;
			out.effectiveRoughness = told.directionalAlbedoAndRough.w;
			out.shadowClipped = told.hookDataAndTransmittance.x != 0.f;
			out.restirGi = told.hookDataAndTransmittance.y != 0.f;
			out.lensDispersionDelta = told.hookDataAndTransmittance.z;
			out.whiteFurnaceAlbedo = furnace.albedoRgbAndMaxChannel.xyz;
			out.whiteFurnaceMaxChannel = furnace.albedoRgbAndMaxChannel.w;
			out.whiteFurnaceMinSample = furnace.minSampleAndTransmittance.x;
			out.whiteFurnaceFinite = furnace.minSampleAndTransmittance.w != 0.f;
			return out;
		} )
		.sweep( "decaySeverity01", 0., 1. );

	bind.at( header, "Material table and bindless slot allocation", "Slots" )
		.config<OrraMaterialComposerConfig>()
		.input<Frame>()
		.limit( "materials", 0, 4096 )
		.limit( "requestedBindlessSlots", 0, 4096 )
		.limit( "reserveMaterials", 0, 4096 )
		.answer( []( const Frame& in, const OrraMaterialComposerConfig& config ) {
			OrraMaterialComposer composer;
			composer.initialize( config, in.reserveMaterials );
			ComposedMaterialDesc desc = makeComposedPresetFullFiveLayer();
			desc.requestedBindlessSlots = in.requestedBindlessSlots;
			Table out;
			for ( uint32_t i = 0; i < in.materials; ++i ) {
				uint32_t id = 0;
				out.lastComposed = composer.composeIntoSlot( desc, id );
			}
			const auto blocks = composer.gpuBlocks();
			out.composedMaterials = blocks.size();
			out.allocatedSlots = composer.slotRegistry().allocatedSlots();
			out.slotCapacity = composer.slotRegistry().capacity();
			if ( !blocks.empty() ) {
				out.firstBaseSlot = blocks.front().header.bindlessBaseSlot;
				out.lastBaseSlot = blocks.back().header.bindlessBaseSlot;
				out.lastSlotStride = blocks.back().header.bindlessSlotStride;
			}
			return out;
		} )
		.sweep( "materials", 0, 512 );
} };

} // namespace
