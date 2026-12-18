// Audio, acoustics: a room's reverberation and early reflections found by tracing rays on the GPU, as the room grows.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Audio/Frontier/HardwareRtAcoustics.hpp"

#include <array>
#include <memory>
#include <stdexcept>
#include <vector>

using namespace engine::audio::frontier;
using orra::bench::Gpu;

namespace {

// The engine test's small room: wood floor and ceiling, cloth on the walls, the listener and one emitter inside. The
// material ids are the engine's defaults: 0 stone, 1 wood, 2 cloth, 3 water, 4 metal.
struct Room {
	float widthM = 4.f, depthM = 5.f, heightM = 3.f;
	uint32_t floorMaterialId = kDefaultAcousticMaterialWood, wallMaterialId = kDefaultAcousticMaterialCloth;
	float emitterXM = 2.8f, emitterYM = 3.4f;
};

struct Reverberant {
	float broadbandRt60Sec = 0.f, meanFreePathM = 0.f, estimatedVolumeM3 = 0.f, estimatedSurfaceAreaM2 = 0.f;
	float outdoorOpenness01 = 0.f, directOcclusion01 = 0.f, directDistanceM = 0.f;
	uint32_t activeEarlyTapCount = 0, totalPrimaryRays = 0, totalBounceHits = 0;
	std::array<float, kAcousticBandCount> rt60Sec{}, meanAbsorption{};
};

struct Hall {
	HardwareRtAcousticsEngine engine;

	Reverberant step( const Room& in ) {
		const simd_float3 low = simd_make_float3( 0.f, 0.f, 0.f ), high = simd_make_float3( in.widthM, in.depthM, in.heightM );
		const std::vector<simd_float3> corners = {
			simd_make_float3( low.x, low.y, low.z ),	simd_make_float3( high.x, low.y, low.z ),
			simd_make_float3( high.x, high.y, low.z ), simd_make_float3( low.x, high.y, low.z ),
			simd_make_float3( low.x, low.y, high.z ),	simd_make_float3( high.x, low.y, high.z ),
			simd_make_float3( high.x, high.y, high.z ), simd_make_float3( low.x, high.y, high.z ),
		};
		// The test's box: floor, ceiling, then the four walls, two triangles each, facing in.
		const std::vector<uint32_t> triangles = { 0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
												  3, 7, 6, 3, 6, 2, 0, 4, 7, 0, 7, 3, 1, 2, 6, 1, 6, 5 };
		std::array<uint32_t, 12> materials{};
		for ( size_t i = 0; i < materials.size(); ++i )
			materials[i] = i < 4 ? in.floorMaterialId : in.wallMaterialId;
		engine.clearScene();
		const AcousticMeshHandle mesh = engine.addMesh( corners, triangles );
		(void)engine.addInstance( mesh, matrix_identity_float4x4, in.wallMaterialId, materials );
		engine.buildAccelerationStructures();

		AcousticListenerFrame listener;
		listener.positionM = simd_make_float3( 1.8f, 2.2f, 1.5f );
		AcousticEmitterGpu emitter{};
		emitter.posAndRadiusM = simd_make_float4( in.emitterXM, in.emitterYM, 1.5f, .25f );
		emitter.dirAndDirectivity = simd_make_float4( -1.f, 0.f, 0.f, 0.f );
		engine.traceAndPublish( listener, std::span<const AcousticEmitterGpu>( &emitter, 1u ) );

		const AcousticSnapshot& heard = engine.acquireAudioSnapshot();
		Reverberant out{ heard.broadbandRt60Sec,		heard.meanFreePathM, heard.estimatedVolumeM3, heard.estimatedSurfaceAreaM2,
						 heard.outdoorOpenness01,		0.f,				 0.f,					  heard.activeEarlyTapCount,
						 heard.totalPrimaryRays,		heard.totalBounceHits, heard.rt60Sec,		  heard.meanAbsorption };
		if ( heard.activeEmitterCount > 0 && !heard.emitters.empty() ) {
			out.directOcclusion01 = heard.emitters[0].directOcclusion01;
			out.directDistanceM = heard.emitters[0].directDistanceM;
		}
		return out;
	}
};

const orra::bench::Bound acoustics{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Audio/Frontier/HardwareRtAcoustics.hpp", "Ray-traced reverberation time and early reflections of a room" )
		.config<HardwareRtAcousticsConfig>()
		.input<Room>()
		.limit( "widthM", .5, 200. )
		.limit( "depthM", .5, 200. )
		.limit( "heightM", .5, 100. )
		.limit( "floorMaterialId", 0., 4. )
		.limit( "wallMaterialId", 0., 4. )
		.make( []( Gpu& gpu, const HardwareRtAcousticsConfig& config ) {
			auto made = std::make_unique<Hall>();
			orra::bench::busy( "compiling the acoustics kernels" );
			made->engine.init( gpu.device(), gpu.queue(), config, gpu.library( "OrraMetal/Engine/Audio/Frontier/HardwareRtAcoustics.metal" ) );
			return made;
		} )
		.step( []( Hall& made, const Room& in ) { return made.step( in ); } )
		// The room grows from the test's small room to a hall, and its walls turn from cloth to stone.
		.over( "widthM", { { 0., 4. }, { 1., 4. }, { 4., 16. } } )
		.over( "depthM", { { 0., 5. }, { 1., 5. }, { 4., 32. } } )
		.over( "heightM", { { 0., 3. }, { 1., 3. }, { 4., 16. } } )
		.over( "wallMaterialId", { { 5., 2. }, { 5., 0. } } )
		.during( 7., 10. );
} };

} // namespace
