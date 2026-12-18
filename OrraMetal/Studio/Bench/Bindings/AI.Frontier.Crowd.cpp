// AI, frontier: the CPU half of the GPU crowd. What its buffers cost, and the heroes it hands to CPU steering
// near the camera and takes back as the camera leaves them.

#include "Studio/Bench/Bind.hpp"
#include "Engine/AI/Frontier/GpuMassiveCrowdSim.hpp"

#include <cmath>
#include <memory>
#include <vector>

using namespace engine::ai::frontier;
using engine::ai::CrowdSteeringConfig;
using engine::ai::CrowdSteeringSystem;

namespace {

// How many agents the GPU's buffers are made for.
struct Capacity {
	uint32_t agentCapacity = 100000;
};

// --- Heroes -----------------------------------------------------------------------------------------

// What the GPU's promotion pass hands over, laid out as in the engine's test: heroes evenly round the camera
// inside the hero radius, each walking outwards to a goal so far beyond where it stands.
struct Promoted {
	uint32_t heroCount = 24;
	float walkOutCm = 1500.f;
};

// Where the camera is, in metres on the ground.
struct Camera {
	simd_float2 cameraPosM{ 0.f, 0.f };
};

struct Handoff {
	CrowdSteeringSystem cpuCrowd;
	CrowdHeroBridge bridge;
	uint32_t ingested = 0, demotedThisStep = 0;
	std::vector<FrontierHeroDemotionRecord> handedBack;

	Handoff( const CrowdSteeringConfig& steering, const GpuMassiveCrowdSimConfig& config )
		: cpuCrowd( steering ), bridge( config ) {}
};

struct Hero {
	uint32_t agentId = 0;
	simd_float3 posM{};
	simd_float2 velMps{};
};

struct Heroes {
	uint32_t ingested = 0, activeHeroes = 0, demotedThisStep = 0;
	HeroExtractionDiagnostics diagnostics{};
	std::vector<Hero> onCpu;
	std::vector<FrontierHeroDemotionRecord> handedBack;
};

const orra::bench::Bound crowd{ []( orra::bench::Bindings& bind ) {
	constexpr const char* header = "OrraMetal/Engine/AI/Frontier/GpuMassiveCrowdSim.hpp";

	bind.at( header, "GPU crowd memory plan by agent capacity" )
		.config<GpuMassiveCrowdSimConfig>()
		.input<Capacity>()
		.limit( "agentCapacity", 1, 2000000 )
		.answer( []( const GpuMassiveCrowdSimConfig& config, const Capacity& in ) {
			return computeGpuCrowdMemoryFootprint( config, in.agentCapacity );
		} )
		.sweep( "agentCapacity", 1000, 200000 );

	bind.at( header, "Hero handoff between GPU crowd and CPU steering", "Heroes" )
		.config<GpuMassiveCrowdSimConfig>()
		.input<Promoted>()
		.input<Camera>()
		.limit( "heroCount", 1, 200 )
		.limit( "walkOutCm", 0., 10000. )
		.make( []( const GpuMassiveCrowdSimConfig& config, const Promoted& in ) {
			// CPU steering with the room of the engine's test.
			CrowdSteeringConfig steering;
			steering.maxAgents = 256;
			auto made = std::make_unique<Handoff>( steering, config );
			std::vector<FrontierHeroPromotionRecord> records;
			for ( uint32_t i = 0; i < in.heroCount; ++i ) {
				const float turn = 6.2831853f * float( i ) / float( in.heroCount );
				const float radiusCm = 200.f + ( config.heroRadiusCm - 450.f ) * float( i % 4 ) / 3.f;
				const CrowdFloat2 out{ std::cos( turn ), std::sin( turn ) };
				const CrowdFloat2 pos = out * radiusCm;
				FrontierHeroPromotionRecord record{};
				record.agentId = i;
				record.gpuSlot = i;
				record.distToCameraCm = radiusCm;
				record.agent = makeCrowdAgent( pos, out * 40.f, pos + out * in.walkOutCm, uint8_t( i & 3 ) );
				records.push_back( record );
			}
			made->ingested = made->bridge.ingestPromotions( records, made->cpuCrowd );
			return made;
		} )
		.step( []( Handoff& handoff, const Camera& in, float dt ) {
			handoff.cpuCrowd.step( dt, 1 );
			handoff.demotedThisStep =
				handoff.bridge.collectDemotions( in.cameraPosM * 100.f, handoff.cpuCrowd );
			// What the GPU would take back on its next tick, and the bridge clears once it is handed over.
			for ( const FrontierHeroDemotionRecord& record : handoff.bridge.pendingDemotions() )
				handoff.handedBack.push_back( record );
			handoff.bridge.clearPendingDemotions();
		} )
		.answer( []( const Handoff& handoff ) {
			Heroes out;
			out.ingested = handoff.ingested;
			out.activeHeroes = uint32_t( handoff.bridge.activeHeroes().size() );
			out.demotedThisStep = handoff.demotedThisStep;
			out.diagnostics = handoff.bridge.diagnostics();
			for ( const auto& hero : handoff.bridge.activeHeroes() )
				out.onCpu.push_back( { hero.agentId, handoff.cpuCrowd.position( hero.cpuCrowdSlot ),
									   handoff.cpuCrowd.velocity( hero.cpuCrowdSlot ) } );
			out.handedBack = handoff.handedBack;
			return out;
		} )
		// The camera stands among them for four seconds, then walks away to the east at a brisk pace.
		.over( "cameraPosM.x", { { 0., 0. }, { 4., 0. }, { 20., 28. } } )
		.during( 20., 30. );
} };

} // namespace
