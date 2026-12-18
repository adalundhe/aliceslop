// Shaders: one pixel taken apart layer by layer, and the frame's faults painted over it.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Shaders/OrraPixelDebuggerAndPsoGovernance.hpp"

#include <string>
#include <vector>

using namespace engine::shaders;
using orra::bench::Picture;

namespace {

constexpr uint32_t side = 32;

// The pixel that is clicked, and a fault planted in one pixel as the engine's test plants it. The frame is the
// test's own: base colour, metalness, roughness, decay and wetness run across and down it.
struct Click {
	uint32_t targetX = 13, targetY = 19;
	PixelDebugFaultMode fault = PixelDebugFaultMode::None;
	uint32_t faultX = 7, faultY = 11;
	// Every surface's own energy scale: above one, a surface gives back more light than it takes.
	float energyScale = 1.f;
	simd_float3 keyLightDir{ .45f, .55f, .70f };
	float keyLightIntensity = 2.5f;
};

// A PixelDebugCapture and the frame's PixelOverlayCounters, by what their parts are.
struct Captured {
	simd_float3 baseColor{}, worldNormal{}, sheenLobe{}, coatLobe{}, fresnel{};
	simd_float3 diffuseIrradiance{}, specularRadiance{}, finalRadiance{};
	float nDotV = 0.f, nDotL = 0.f, directionalAlbedoEstimate = 0.f, luminance = 0.f;
	float perceptualRoughness = 0.f, metallic = 0.f, decayMask = 0.f, wetFilmDepthMm = 0.f;
	bool energyViolation = false, nanInf = false;
	uint32_t faultBits = 0;
	uint32_t totalPixelsEvaluated = 0, nanInfPixelCount = 0, energyViolationPixelCount = 0, highlightedMagentaPixelCount = 0;
	// -1 where the frame has no fault.
	int32_t firstFaultPixelX = 0, firstFaultPixelY = 0;
	// The frame as the debugger shows it: tone-mapped, with every faulty pixel in magenta.
	Picture overlay;
};

const orra::bench::Bound debugger{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Shaders/OrraPixelDebuggerAndPsoGovernance.hpp", "Per-pixel layer capture and fault overlay" )
		.config<OrraPixelDebuggerAndPsoGovernanceConfig>()
		.input<Click>()
		.limit( "targetX", 0, 63 )
		.limit( "targetY", 0, 63 )
		.limit( "faultX", 0, 31 )
		.limit( "faultY", 0, 31 )
		.limit( "energyScale", 0., 4. )
		.limit( "keyLightDir", -1., 1. )
		.limit( "keyLightIntensity", 0., 100. )
		.answer( []( const Click& in, const OrraPixelDebuggerAndPsoGovernanceConfig& config ) {
			std::vector<PixelSurfaceInput> surfaces( size_t( side ) * side );
			for ( uint32_t y = 0; y < side; ++y )
				for ( uint32_t x = 0; x < side; ++x ) {
					const float u = float( x ) / float( side - 1 ), v = float( y ) / float( side - 1 );
					PixelSurfaceInput& surface = surfaces[size_t( y ) * side + x];
					surface.baseColorMetallic = { .25f + .50f * u, .30f + .40f * v, .45f, .15f + .35f * u };
					surface.worldNormalRoughness =
						simd_make_float4( simd_normalize( simd_float3{ ( u - .5f ) * .6f, ( v - .5f ) * .6f, .85f } ), .18f + .60f * v );
					surface.sheenCoatParams = { .25f, .40f, .30f, .12f };
					surface.decayWetIorScale = { .22f * u, .65f * v, 1.50f, in.energyScale };
				}
			const PixelDebugResult told = OrraPixelDebugger( config ).capturePixelCpuReference(
				surfaces, side, side, in.targetX, in.targetY, 0x0Du, 52u, in.fault, in.faultX, in.faultY,
				simd_make_float4( in.keyLightDir, in.keyLightIntensity ) );
			if ( !told.succeeded )
				throw std::runtime_error( told.errorMessage );
			Captured out;
			const PixelDebugCapture& at = told.capture;
			out.baseColor = at.baseColor.xyz;
			out.worldNormal = at.worldNormal.xyz;
			out.sheenLobe = at.sheenLobe.xyz;
			out.coatLobe = at.coatLobe.xyz;
			out.fresnel = at.fresnel.xyz;
			out.diffuseIrradiance = at.diffuseIrradiance.xyz;
			out.specularRadiance = at.specularRadiance.xyz;
			out.finalRadiance = at.finalRadiance.xyz;
			out.nDotV = at.worldNormal.w;
			out.nDotL = at.diffuseIrradiance.w;
			out.directionalAlbedoEstimate = at.specularRadiance.w;
			out.luminance = at.finalRadiance.w;
			out.perceptualRoughness = at.perceptualRoughness;
			out.metallic = at.metallic;
			out.decayMask = at.decayMask;
			out.wetFilmDepthMm = at.wetFilmDepthMm;
			out.energyViolation = at.energyViolationFlag != 0;
			out.nanInf = at.nanInfFlag != 0;
			out.faultBits = at.faultBits;
			out.totalPixelsEvaluated = told.counters.totalPixelsEvaluated;
			out.nanInfPixelCount = told.counters.nanInfPixelCount;
			out.energyViolationPixelCount = told.counters.energyViolationPixelCount;
			out.highlightedMagentaPixelCount = told.counters.highlightedMagentaPixelCount;
			out.firstFaultPixelX = int32_t( told.counters.firstFaultPixelX );
			out.firstFaultPixelY = int32_t( told.counters.firstFaultPixelY );
			if ( told.overlayImage.size() == size_t( told.width ) * told.height ) {
				out.overlay.width = told.width;
				out.overlay.height = told.height;
				out.overlay.pixels = told.overlayImage;
			}
			return out;
		} )
		.sweep( "energyScale", .8, 2.4 );
} };

} // namespace
