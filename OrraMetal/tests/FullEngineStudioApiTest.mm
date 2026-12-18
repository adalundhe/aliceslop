#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/API/AiAndGameplayStudio.hpp"
#include "Engine/API/AudioStudio.hpp"
#include "Engine/API/CharacterMindComposer.hpp"
#include "Engine/API/CharacterMotionAndBioStudio.hpp"
#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/API/OrraEngine.hpp"
#include "Engine/API/PhysicsStudio.hpp"
#include "Engine/API/VisualsAndMaterialsStudio.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/Units.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <new>
#include <string>
#include <vector>

// ============================================================================
// Scoped Global Allocation Counter (Proves Strictly 0 Steady-State Allocs!)
// ============================================================================
namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0u };

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0u, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }
	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	void* p = std::malloc( sz == 0u ? 1u : sz );
	if ( !p ) {
		throw std::bad_alloc();
	}
	return p;
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	void* p = nullptr;
	const std::size_t align = std::max<std::size_t>( static_cast<std::size_t>( al ), sizeof( void* ) );
	const std::size_t bytes = ( sz == 0u ) ? align : sz;
	if ( posix_memalign( &p, align, bytes ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _a = static_cast<double>( a );                                                            \
		const double _b = static_cast<double>( b );                                                            \
		const double _e = static_cast<double>( eps );                                                          \
		if ( std::fabs( _a - _b ) > _e ) {                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

// ============================================================================
// 1. Mirrored Config Schema Loading, Positive Overrides & Negative Controls
// ============================================================================
void testMirroredStudioConfigs() {
	using namespace engine::api;
	using namespace engine::core;

	ConfigRegistry reg;

	// Default load via ConfigBootstrap loadConfigBundle
	auto bundle = loadConfigBundle<PhysicsStudioConfig, AiAndGameplayStudioConfig,
								   CharacterMotionAndBioStudioConfig, OrraEngineConfig>( reg );
	CHECK( static_cast<bool>( bundle ) );
	if ( bundle ) {
		const auto& phys = std::get<PhysicsStudioConfig>( bundle.value() );
		const auto& ai = std::get<AiAndGameplayStudioConfig>( bundle.value() );
		const auto& bio = std::get<CharacterMotionAndBioStudioConfig>( bundle.value() );
		const auto& eng = std::get<OrraEngineConfig>( bundle.value() );

		CHECK( phys.schemaVersion == 1u );
		CHECK( phys.enableTgsSoftCcd && phys.enableSceneQueries && !phys.enableFeatherstone );
		CHECK( ai.schemaVersion == 1u );
		CHECK( ai.enableSight && ai.enableHearing && !ai.enableSmell && !ai.enableTaste );
		CHECK( bio.schemaVersion == 1u );
		CHECK( bio.enableMusculotendonBio && bio.enablePhysiologyExertion && !bio.enableCrowdAnimBatcher );
		CHECK( eng.schemaVersion == 1u );
		CHECK( eng.enableVisuals && !eng.enableAudio && !eng.enablePhysics && !eng.enableAi &&
			   !eng.enableMotionAndBio );
	}

	// Positive overrides via registered ConfigBootstrap traits
	setEngineOverrideJsonFor<PhysicsStudioConfig>( reg, R"({"default_body_reserve": 512})" );
	auto physOv = loadConfig<PhysicsStudioConfig>( reg );
	CHECK( static_cast<bool>( physOv ) && physOv.value().defaultBodyReserve == 512u );

	setEngineOverrideJsonFor<OrraEngineConfig>( reg, R"({"enable_visuals": false, "enable_physics": true})" );
	auto engOv = loadConfig<OrraEngineConfig>( reg );
	CHECK( static_cast<bool>( engOv ) && !engOv.value().enableVisuals && engOv.value().enablePhysics );

	// Negative controls: UnknownKey, RangeViolation, SchemaVersionMismatch, ParseError
	{
		ConfigRegistry negReg;
		negReg.setEngineOverrideJson( "API/PhysicsStudio", R"({"bogus_key": 1})" );
		auto rUnknown = loadConfig<PhysicsStudioConfig>( negReg );
		CHECK( !static_cast<bool>( rUnknown ) );
		CHECK( rUnknown.error().code == ConfigErrorCode::UnknownKey );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/AiAndGameplayStudio", R"({"default_agent_reserve": 0})" );
		auto rRange = loadConfig<AiAndGameplayStudioConfig>( negReg );
		CHECK( !static_cast<bool>( rRange ) );
		CHECK( rRange.error().code == ConfigErrorCode::RangeViolation );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/CharacterMotionAndBioStudio", R"({"schema_version": 99})" );
		auto rSchema = loadConfig<CharacterMotionAndBioStudioConfig>( negReg );
		CHECK( !static_cast<bool>( rSchema ) );
		CHECK( rSchema.error().code == ConfigErrorCode::SchemaVersionMismatch );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/OrraEngine", R"({"default_fixed_dt_hz": NaN})" );
		auto rParse = loadConfig<OrraEngineConfig>( negReg );
		CHECK( !static_cast<bool>( rParse ) );
		CHECK( rParse.error().code == ConfigErrorCode::ParseError );

		// Studio initialize() must reject invalid config overrides cleanly!
		PhysicsStudio badPhys;
		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/PhysicsStudio", R"({"default_substeps": 0})" );
		auto badInit = badPhys.initialize( negReg );
		CHECK( !static_cast<bool>( badInit ) );
		CHECK( badInit.error().code == StudioErrorCode::ConfigFailure );
	}

	std::cout << "[PASS] 1. Mirrored API Studio configs (bootstrap, overrides & negative controls)\n";
}

// ============================================================================
// 2. OrraEngine Default-ON Visuals, Headless Opt-Out & Lazy Opt-In Studios
// ============================================================================
void testOrraEngineComposition() {
	using namespace engine::api;

	// Default OrraEngine: visuals ON, all opt-in studios nullptr (0 B!)
	{
		OrraEngine engine;
		auto res = engine.initialize();
		CHECK( static_cast<bool>( res ) );
		CHECK( engine.isInitialized() );
		CHECK( engine.visuals() != nullptr );
		CHECK( engine.audio() == nullptr );
		CHECK( engine.physics() == nullptr );
		CHECK( engine.ai() == nullptr );
		CHECK( engine.motionAndBio() == nullptr );

		// Runtime lazy opt-in shares core().configs() cleanly
		auto physPtr = engine.enablePhysics();
		CHECK( static_cast<bool>( physPtr ) && physPtr.value() != nullptr );
		CHECK( engine.physics() == physPtr.value() );
		CHECK( engine.audio() == nullptr );
	}

	// Headless server mode: visuals opt-out (nullptr), all opt-in studios nullptr!
	{
		OrraEngine headless;
		auto res = OrraEngine::builder().headless().build( headless );
		CHECK( static_cast<bool>( res ) );
		CHECK( headless.visuals() == nullptr );
		CHECK( headless.audio() == nullptr );
		CHECK( headless.physics() == nullptr );
		CHECK( headless.ai() == nullptr );
		CHECK( headless.motionAndBio() == nullptr );
	}

	std::cout << "[PASS] 2. OrraEngine default-ON visuals, headless server opt-out & lazy opt-in\n";
}

// ============================================================================
// 3. PhysicsStudio Opt-In Isolation, Ballistics, Raycasts & Zero-Alloc Step
// ============================================================================
void testPhysicsStudio() {
	using namespace engine::api;
	using namespace engine::units;
	using namespace engine::units::literals;

	engine::core::ConfigRegistry reg;
	PhysicsStudio studio;
	auto initRes = studio.initialize( reg );
	CHECK( static_cast<bool>( initRes ) );

	// Default opt-in proof: core rigid + scene queries active, heavy opt-ins nullptr (0 B!)
	CHECK( studio.tgsSolver() != nullptr );
	CHECK( studio.parallelWorld() != nullptr );
	CHECK( studio.sceneQueries() != nullptr );
	CHECK( studio.featherstone() == nullptr );
	CHECK( studio.xpbdSoftBody() == nullptr );
	CHECK( studio.mpmBatch() == nullptr );
	CHECK( studio.ragdoll() == nullptr );
	CHECK( studio.terrainIk() == nullptr );

	// Fluent unit-safe rigid body spawn in TGS solver + Parallel solver
	auto tgsBodyRes = studio.spawnRigidBody()
						  .box( 0.5_m, 0.5_m, 0.5_m )
						  .at( Pos3Meters( 0.0_m, 0.0_m, 10.0_m ) )
						  .withMass( 5.0_kg )
						  .inTgsSolver()
						  .finish();
	CHECK( static_cast<bool>( tgsBodyRes ) && tgsBodyRes.value().valid() );

	auto parBodyRes = studio.spawnRigidBody()
						  .sphere( 0.4_m )
						  .at( Pos3Meters( 3.0_m, 0.0_m, 12.0_m ) )
						  .inParallelSolver()
						  .finish();
	CHECK( static_cast<bool>( parBodyRes ) && parBodyRes.value().valid() );

	// Add static scene-query target box at X = 6.0 m (half-extent 1.0 m -> front face at X = 5.0 m)
	const uint32_t colIdx = studio.addStaticQueryBox( Pos3Meters( 6.0_m, 0.0_m, 1.0_m ), 1.0_m, 1.0_m, 1.0_m );
	CHECK( colIdx != UINT32_MAX );
	studio.rebuildQueryIndex();

	// Warm-up 1 tick before zero-alloc steady-state probe
	const Seconds dt = Seconds( 1.0f / 60.0f );
	studio.step( dt );

	RaycastHitMeters hitForward{};
	RaycastHitMeters hitAway{};
	{
		ScopedZeroAllocProbe probe;
		for ( int i = 0; i < 15; ++i ) {
			studio.step( dt );
			hitForward = studio.raycastClosest( Pos3Meters( 0.0_m, 0.0_m, 1.0_m ),
												simd_float3{ 1.0f, 0.0f, 0.0f }, 20.0_m );
			hitAway = studio.raycastClosest( Pos3Meters( 0.0_m, 0.0_m, 1.0_m ),
											 simd_float3{ -1.0f, 0.0f, 0.0f }, 20.0_m );
		}
		CHECK( probe.allocations() == 0u );
	}

	// Verify real physics fall under Earth gravity in both solvers
	const Pos3Meters tgsPos = studio.bodyPosition( tgsBodyRes.value() );
	const Vel3Mps tgsVel = studio.bodyVelocity( tgsBodyRes.value() );
	CHECK( tgsPos.raw().z < 9.95f );
	CHECK( tgsVel.raw().z < -1.0f );

	const Pos3Meters parPos = studio.bodyPosition( parBodyRes.value() );
	const Vel3Mps parVel = studio.bodyVelocity( parBodyRes.value() );
	CHECK( parPos.raw().z < 11.95f );
	CHECK( parVel.raw().z < -1.0f );

	// Verify exact raycast hit distance (5.0 m) and negative miss
	CHECK( hitForward.hit );
	CHECK_NEAR( hitForward.distance.raw(), 5.0f, 0.05 );
	CHECK( !hitAway.hit );

	// Verify opt-in frontier overrides instantiate previously-null systems cleanly
	engine::core::ConfigRegistry optReg;
	engine::core::setEngineOverrideJsonFor<PhysicsStudioConfig>(
		optReg, R"({"enable_featherstone": true, "enable_xpbd_soft_body": true, "enable_mpm_continuum": true,
					"enable_ragdoll": true, "enable_terrain_ik": true})" );
	const auto priorProfile = studio.parallelWorld()->broadphaseTree().getConfig();
	engine::core::setEngineOverrideJsonFor<engine::physics::collision::Qbvh4Config>(
		optReg, R"({"max_worker_threads":1,"parallel_query_min_chunk":3,"default_leaf_margin_cm":0.475})" );
	PhysicsStudio optStudio;
	auto optInit = optStudio.initialize( optReg );
	CHECK( static_cast<bool>( optInit ) );
	CHECK( optStudio.parallelWorld() != nullptr );
	const auto& effective = optStudio.parallelWorld()->broadphaseTree().getConfig();
	CHECK( effective == optStudio.qbvhConfig() );
	CHECK( effective.maxWorkerThreads == 1u && effective.parallelQueryMinChunk == 3u );
	CHECK_NEAR( effective.defaultLeafMarginCm, 0.475f, 1.e-6f );
	CHECK( studio.parallelWorld()->broadphaseTree().getConfig() == priorProfile );
	CHECK( optStudio.featherstone() != nullptr );
	CHECK( optStudio.xpbdSoftBody() != nullptr );
	CHECK( optStudio.mpmBatch() != nullptr );
	CHECK( optStudio.ragdoll() != nullptr );
	CHECK( optStudio.terrainIk() != nullptr );

	std::cout << "[PASS] 3. PhysicsStudio opt-in isolation, gravity ballistics, raycasts & 0-alloc step\n";
}

// ============================================================================
// 4. CharacterMindComposer & AiAndGameplayStudio Selective Senses + 0-Alloc Tick
// ============================================================================
void testAiAndCharacterMindComposer() {
	using namespace engine::api;
	using namespace engine::units;
	using namespace engine::units::literals;
	using namespace engine::ai::senses;
	using namespace engine::ai::character;

	CoreStudio core;
	CHECK( static_cast<bool>( core.initialize() ) );

	AiAndGameplayStudio ai;
	auto initRes = ai.initialize( core );
	CHECK( static_cast<bool>( initRes ) );

	// Verify default opt-in isolation: Sight + Hearing + Cortex + Personality ON;
	// Touch / Smell / Taste / Beliefs / Drives / Relationships / CombatStyle / Presence / Squad / Nav OFF!
	CHECK( ai.mind().sight() != nullptr );
	CHECK( ai.mind().hearing() != nullptr );
	CHECK( ai.mind().cortex() != nullptr );
	CHECK( ai.mind().personality() != nullptr );
	CHECK( ai.mind().touch() == nullptr );
	CHECK( ai.mind().smell() == nullptr );
	CHECK( ai.mind().taste() == nullptr );
	CHECK( ai.mind().beliefs() == nullptr );
	CHECK( ai.mind().drives() == nullptr );
	CHECK( ai.mind().relationships() == nullptr );
	CHECK( ai.mind().combatStyle() == nullptr );
	CHECK( ai.mind().presence() == nullptr );
	CHECK( ai.squadDirector() == nullptr );
	CHECK( ai.navMesh() == nullptr );
	CHECK( ai.tagRegistry() != nullptr );
	CHECK( ai.combatSolver() != nullptr );

	// Compose selective-sense observer entity
	auto& reg = core.registry();
	const engine::ecs::Entity observer = core.spawnEntity().entity();
	const engine::ecs::Entity intruder = core.spawnEntity().entity();

	const CharacterMindHandle handle =
		ai.composeMind( reg, observer )
			.at( Pos3Meters( 0.0_m, 0.0_m, 1.6_m ), simd_float3{ 1.0f, 0.0f, 0.0f }, Vel3Mps::zero(), 1u )
			.withSight( SightProfile::humanGuard() )
			.withHearing( HearingProfile::humanGuard() )
			.withSmell() // Ignored cleanly because Smell is disabled (0 cost)!
			.withSensoryCortex( CortexProfile::humanGuard() )
			.withPersonality( PersonalityArchetype::StoicVeteran, 42u )
			.finish();
	CHECK( handle.valid() );
	CHECK( handle.personalitySlot != CharacterMindHandle::kInvalidSlot );
	CHECK( reg.has<SightSenseComponent>( observer ) );
	CHECK( reg.has<HearingSenseComponent>( observer ) );
	CHECK( reg.has<SensoryCortexComponent>( observer ) );
	CHECK( !reg.has<SmellSenseComponent>( observer ) );
	CHECK( !reg.has<TouchSenseComponent>( observer ) );
	CHECK( !reg.has<TasteSenseComponent>( observer ) );

	// Register a visible hostile target 6 m directly ahead
	SightTarget tgt{};
	tgt.entity = intruder;
	tgt.posM = simd_float3{ 6.0f, 0.0f, 1.5f };
	tgt.velMps = simd_float3{ 0.0f, 1.5f, 0.0f };
	tgt.teamId = 2u;
	tgt.active = true;
	(void)ai.mind().sight()->addTarget( tgt );

	// Verify gameplay tag registration & custom HTN relation allocation (256+)
	auto tagRes = ai.registerGameplayTag( "State.Alert.Combat" );
	CHECK( static_cast<bool>( tagRes ) && static_cast<bool>( tagRes.value() ) );
	auto customRel = ai.allocateCustomHtnRelation();
	CHECK( customRel.has_value() && *customRel == 256u );
	CHECK( ai.htnWorldState().assertFact( *customRel, 2u, observer.index, 77u ) );

	MindTickContext ctx{};
	ctx.sensoryEnv.ambientLightLux = 400.0f;
	ctx.sensoryEnv.simTimeSec = 1.0f;
	ctx.maxThreads = 1u;

	// Warm-up tick with both visual & acoustic stimuli
	(void)ai.mind().hearing()->submitEvent(
		AcousticEvent::makeFootstep( intruder, simd_float3{ 5.0f, 1.0f, 0.0f }, 68.0f, 2u ) );
	const AiStudioTickSummary warm = ai.tick( reg, Seconds( 1.0f / 60.0f ), ctx );
	CHECK( warm.mind.sightEvaluated == 1u );
	CHECK( warm.mind.hearingEvaluated == 1u );
	CHECK( warm.mind.cortexEvaluated == 1u );
	CHECK( warm.mind.personalityStepped == 1u );
	CHECK( warm.mind.activeSensoryObservations >= 1u );
	CHECK( warm.syncedToHtn );

	// Verify Bayesian cross-modal fusion belief + non-colliding HTN sync!
	const FusedBelief* belief = ai.mind().cortex()->primaryEntityBelief( reg, observer );
	CHECK( belief != nullptr && belief->sourceEntity == intruder );
	CHECK( ai.htnWorldState().containsExact<2u>( *customRel, observer.index, 77u ) );

	// Steady-state zero-allocation proof over 10 ticks!
	{
		ScopedZeroAllocProbe probe;
		for ( int i = 0; i < 10; ++i ) {
			ctx.sensoryEnv.simTimeSec += 1.0f / 60.0f;
			(void)ai.mind().hearing()->submitEvent(
				AcousticEvent::makeFootstep( intruder, simd_float3{ 5.0f, 1.0f, 0.0f }, 68.0f, 2u ) );
			const AiStudioTickSummary s = ai.tick( reg, Seconds( 1.0f / 60.0f ), ctx );
			CHECK( s.mind.cortexEvaluated == 1u );
		}
		CHECK( probe.allocations() == 0u );
	}

	// Verify blind-subterranean selective preset allocates zero Sight state
	CharacterMindComposer blindMind;
	auto blindRes = blindMind.initialize( core, MindFeatures::blindSubterranean() );
	CHECK( static_cast<bool>( blindRes ) );
	CHECK( blindMind.sight() == nullptr );
	CHECK( blindMind.hearing() != nullptr );
	CHECK( blindMind.touch() != nullptr );
	CHECK( blindMind.smell() != nullptr );
	CHECK( blindMind.taste() == nullptr );

	std::cout << "[PASS] 4. CharacterMindComposer & AiAndGameplayStudio selective senses, HTN & 0-alloc tick\n";
}

// ============================================================================
// 5. CharacterMotionAndBioStudio Opt-In Isolation, Biomechanics & 0-Alloc Step
// ============================================================================
void testCharacterMotionAndBioStudio() {
	using namespace engine::api;
	using namespace engine::units;
	using namespace engine::units::literals;

	engine::core::ConfigRegistry reg;
	CharacterMotionAndBioStudio studio;
	auto initRes = studio.initialize( reg );
	CHECK( static_cast<bool>( initRes ) );

	// Verify opt-in isolation
	CHECK( studio.musculotendonRig() != nullptr );
	CHECK( studio.physiology() != nullptr );
	CHECK( studio.facialRig() != nullptr );
	CHECK( studio.anatomicalSkeleton() != nullptr );
	CHECK( studio.fullBodyIk() != nullptr );
	CHECK( studio.footContactLocker() != nullptr );
	CHECK( studio.motionMatching() == nullptr );
	CHECK( studio.crowdAnimBatcher() == nullptr );
	CHECK( studio.controlRig() == nullptr );
	CHECK( studio.wireframeStudio() == nullptr );

	const uint32_t muscleCount = studio.musculotendonRig()->muscleCount();
	CHECK( muscleCount >= 100u );
	CHECK( studio.physiology()->compartmentCount() == muscleCount );

	std::vector<float> sprintDrive( muscleCount, 0.85f );
	engine::biomechanics::PhysiologyEnvironment bioEnv{};

	// Warm-up 1 step before zero-alloc steady-state probe
	const Seconds dt = Seconds( 1.0f / 60.0f );
	(void)studio.stepBiomechanics( dt, sprintDrive, bioEnv );
	(void)studio.evaluateFace( dt, 10.0_deg, -3.0_deg, 0.25f );

	BiomechanicsStepReport lastBio{};
	const engine::rigging::frontier::FacialRigOutput* lastFace = nullptr;
	engine::rigging::frontier::ShoulderRigResult shoulder{};
	engine::biomechanics::VocalExertionDrive vocalDrive{};
	engine::biomechanics::FacialAutonomicDrive faceDrive{};
	engine::biomechanics::SkeletonBreathDrive breathDrive{};

	{
		ScopedZeroAllocProbe probe;
		for ( int i = 0; i < 30; ++i ) {
			lastBio = studio.stepBiomechanics( dt, sprintDrive, bioEnv );
			lastFace = studio.evaluateFace( dt, 12.0_deg, -4.0_deg, 0.2f );
			shoulder = studio.solveShoulder( true, 120.0_deg, 15.0_deg, 10.0_deg );
			vocalDrive = studio.exportVocalExertionDrive();
			faceDrive = studio.exportFacialAutonomicDrive();
			breathDrive = studio.exportSkeletonBreathDrive();
		}
		CHECK( probe.allocations() == 0u );
	}

	CHECK( lastBio.physiologyStepped );
	CHECK( lastBio.muscle.totalTendonForceN > 0.0f );
	CHECK( lastBio.heartRateBpm > 50.0f );
	CHECK( lastFace != nullptr );
	CHECK( shoulder.glenohumeralAngleDeg > 60.0f && shoulder.scapulothoracicAngleDeg > 20.0f );
	CHECK( std::fabs( shoulder.ellipsoidSignedErrorCm ) < 0.05f );
	CHECK( std::isfinite( vocalDrive.exertion01 ) && std::isfinite( faceDrive.facialBlush01 ) &&
		   std::isfinite( breathDrive.ribExpansionScale ) );

	// Verify opt-in Wireframe Studio via config override
	engine::core::ConfigRegistry wfReg;
	engine::core::setEngineOverrideJsonFor<CharacterMotionAndBioStudioConfig>(
		wfReg, R"({"enable_wireframe_studio": true, "enable_control_rig": true})" );
	CharacterMotionAndBioStudio wfStudio;
	CHECK( static_cast<bool>( wfStudio.initialize( wfReg ) ) );
	CHECK( wfStudio.wireframeStudio() != nullptr );
	CHECK( wfStudio.controlRig() != nullptr );
	const auto cam = wfStudio.makeWireframeCamera( engine::tools::modeling::StudioViewKind::OrthoSide,
												   Pos3Meters( 0.0_m, 0.0_m, 0.9_m ), 16.0f / 9.0f );
	CHECK( cam.isOrthographic );

	std::cout << "[PASS] 5. CharacterMotionAndBioStudio biomechanics, facial/shoulder rigs & 0-alloc step\n";
}

// ============================================================================
// 6. Full OrraEngine All-6-Studios Composition & Zero-Alloc Frame Loop
// ============================================================================
void testFullOrraEngineFrameLoop() {
	using namespace engine::api;
	using namespace engine::units;
	using namespace engine::units::literals;

	OrraEngine engine;
	auto buildRes = OrraEngine::builder().fullStudio().build( engine );
	CHECK( static_cast<bool>( buildRes ) );
	CHECK( engine.visuals() != nullptr );
	CHECK( engine.audio() != nullptr );
	CHECK( engine.physics() != nullptr );
	CHECK( engine.ai() != nullptr );
	CHECK( engine.motionAndBio() != nullptr );

	// Spawn a live physics body + AI observer entity
	auto body = engine.physics()
					->spawnRigidBody()
					.sphere( 0.35_m )
					.at( Pos3Meters( 0.0_m, 0.0_m, 8.0_m ) )
					.withMass( 2.0_kg )
					.finish();
	CHECK( static_cast<bool>( body ) );

	const engine::ecs::Entity agent = engine.core().spawnEntity().entity();
	const auto mindHandle =
		engine.ai()
			->composeMind( engine.core().registry(), agent )
			.at( Pos3Meters( 0.0_m, 0.0_m, 1.6_m ), simd_float3{ 1.0f, 0.0f, 0.0f }, Vel3Mps::zero(), 1u )
			.withSight()
			.withHearing()
			.withSensoryCortex()
			.withPersonality( engine::ai::character::PersonalityArchetype::Balanced, 7u )
			.finish();
	CHECK( mindHandle.valid() );

	const Seconds dt = engine.defaultFixedDt();
	MindTickContext aiCtx{};
	aiCtx.sensoryEnv.ambientLightLux = 300.0f;
	aiCtx.maxThreads = 1u;

	// Warm-up 1 full-engine frame before zero-alloc steady-state probe
	const OrraFrameSummary warm = engine.stepFrame( dt, aiCtx );
	CHECK( warm.physicsStepped && warm.aiStepped );

	{
		ScopedZeroAllocProbe probe;
		for ( int i = 0; i < 10; ++i ) {
			aiCtx.sensoryEnv.simTimeSec += dt.raw();
			const OrraFrameSummary f = engine.stepFrame( dt, aiCtx );
			CHECK( f.physicsStepped && f.aiStepped );
		}
		CHECK( probe.allocations() == 0u );
	}

	CHECK( engine.physics()->bodyPosition( body.value() ).raw().z < 7.98f );

	std::cout << "[PASS] 6. Full OrraEngine 6-studio composition & 0-alloc steady-state stepFrame\n";
}

} // namespace

int main() {
	@autoreleasepool {
		testMirroredStudioConfigs();
		testOrraEngineComposition();
		testPhysicsStudio();
		testAiAndCharacterMindComposer();
		testCharacterMotionAndBioStudio();
		testFullOrraEngineFrameLoop();
	}

	if ( gFailures != 0 ) {
		std::cerr << "\n=== FullEngineStudioApiTest FAILED (" << gFailures << " failure(s)) ===\n";
		return 1;
	}
	std::cout << "\n=== FullEngineStudioApiTest ALL PASSED (0 failures) ===\n";
	return 0;
}
